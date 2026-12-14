package com.dlof.rinlang

import android.content.Context

/**
 * Kotlin gateway into the native Rin language engine written in C++.
 * The C++ implementation lives under app/src/main/cpp and is compiled
 * into libRinengine.so via CMake / the Android NDK.
 *
 * منذ إضافة الحفظ/التثبيت الحقيقيَّين على القرص (save / installation / file / writeFile / readFile...
 * داخل لغة الحاويات)، يحتاج المحرّك C++ جذر مسار حقيقي تُبنى فوقه كل هذه العمليات. [init] يمرّر
 * مجلد التطبيق الخاص (filesDir) — وهو تخزين معزول لا يحتاج أذونات — ليُستخدم كجذر لكل ذلك.
 * استدعِ [init] مرة واحدة مبكراً (مثلاً في أول onCreate يُنفَّذ) قبل أي [runSource].
 */
object RinEngine {

    /** null إذا حُمِّلت المكتبة الأصلية بنجاح؛ وإلا سبب الفشل (ABI غير مدعوم، ملف تالف...). */
    @Volatile
    var nativeLoadError: Throwable? = null
        private set

    val isNativeAvailable: Boolean get() = nativeLoadError == null

    init {
        // فشل التحميل لا يُسقط التطبيق عند أول لمس لـ RinEngine؛ تعيد الدوال العامة أدناه نتيجة خطأ واضحة.
        try {
            System.loadLibrary("rinengine")
        } catch (t: Throwable) {
            nativeLoadError = t
            android.util.Log.e("RinEngine", "تعذّر تحميل المكتبة الأصلية rinengine", t)
        }
    }

    private fun failureText(t: Throwable): String =
        "[Engine error]: " + (t.message ?: t.javaClass.simpleName)

    private fun failureResult(t: Throwable): RinExecutionResult =
        RinExecutionResult(false, "", null, null, failureText(t), 0)

    /** يشغّل استدعاءً أصلياً بحماية: أي استثناء Java/JNI يتحوّل إلى [fallback] بدل انهيار التطبيق. */
    private inline fun <T> safeNative(fallback: (Throwable) -> T, block: () -> T): T {
        nativeLoadError?.let { return fallback(it) }
        return try {
            block()
        } catch (t: Throwable) {
            if (t is OutOfMemoryError || t is StackOverflowError) android.util.Log.e("RinEngine", "native call failed", t)
            fallback(t)
        }
    }

    @Volatile
    private var baseDir: String = ""

    /** يُستدعى مرة واحدة (عادة من MainActivity.onCreate) لتفعيل تخزين حقيقي فعلي لـ save/installation/file. */
    fun init(context: Context) {
        baseDir = context.filesDir.absolutePath
    }

    /**
     * نفس [init] لكن مع تجاوز الجذر بمسار مشروع محدد (انظر [ProjectManager])، بحيث تعمل
     * save/installation/file لهذا المشروع فقط داخل مجلده الخاص بدل filesDir العام للتطبيق.
     */
    fun init(context: Context, projectBasePath: String) {
        baseDir = projectBasePath
    }

    /**
     * الجذر الحقيقي على القرص الذي تُبنى فوقه كل مسارات save/installation/file النسبية
     * (نفس المسار الممرَّر لـ runSourceNative). يُستخدم لتحديد موقع الملفات الفعلية
     * التي أنتجها آخر تشغيل حتى يمكن تنزيلها إلى مجلد Downloads العام بالجهاز.
     */
    fun currentBaseDir(): String = baseDir

    /** Lexes, parses and interprets [source]; returns everything the program printed. */
    fun runSource(source: String): String =
        safeNative({ failureText(it) }) { runSourceNative(source, baseDir) }

    private external fun runSourceNative(source: String, baseDir: String): String

    /**
     * جلسة RinHTML حيّة: تُشغِّل container.rin مرة واحدة وتُبقي المفسِّر وقيم المتغيّرات العامة حيّة،
     * فتستدعي صفحة index.html (داخل WebView) دوال Rin الحقيقية باسمها [call] وتقرأ الحالة الجديدة.
     * نظير web/rinhtml_bridge.cpp (WASM) لكن على JNI. القفل يمنع سباق close() مع call().
     */
    class HtmlSession private constructor(private var handle: Long, val bootOutput: String) {
        private val lock = Any()
        @Volatile private var closed = false

        /** كل المتغيرات العامة كـ JSON مسطّح {name: value} (الدوال مستثناة). */
        fun globalsJson(): String = synchronized(lock) { if (closed) "{}" else htmlGlobalsNative(handle) }

        /** يستدعي دالة Rin علوية؛ يعيد {"ok":..,"error"?:..,"globals":{..}}. */
        fun call(fn: String, argsJson: String): String = synchronized(lock) {
            if (closed) "{\"ok\":false,\"error\":\"closed\",\"globals\":{}}"
            else htmlCallNative(handle, fn, argsJson)
        }

        /** يضبط متغيراً عاماً محلياً (لربط حقول الإدخال rin-model) بلا تشغيل أي كود Rin. */
        fun setGlobal(name: String, valueJson: String) = synchronized(lock) {
            if (!closed) htmlSetGlobalNative(handle, name, valueJson)
        }

        fun close() = synchronized(lock) {
            if (!closed) { closed = true; htmlFreeNative(handle); handle = 0L }
        }

        companion object {
            /** يُنشئ جلسة من نص container.rin، أو يرمي IllegalStateException برسالة الخطأ. */
            fun create(source: String, baseDir: String): HtmlSession {
                val h = htmlCreateNative(source, baseDir)
                if (h == 0L) throw IllegalStateException(htmlLastErrorNative().ifBlank { "تعذّر تشغيل container.rin" })
                return HtmlSession(h, htmlBootOutputNative(h))
            }
        }
    }

    private external fun htmlCreateNative(source: String, baseDir: String): Long
    private external fun htmlLastErrorNative(): String
    private external fun htmlBootOutputNative(handle: Long): String
    private external fun htmlGlobalsNative(handle: Long): String
    private external fun htmlCallNative(handle: Long, fn: String, argsJson: String): String
    private external fun htmlSetGlobalNative(handle: Long, name: String, valueJson: String)
    private external fun htmlFreeNative(handle: Long)

    /**
     * Structured sibling of [runSource]: same lexer/parser/interpreter pipeline, but the
     * SUCCESS/ERROR outcome comes from the engine's own execution state (see
     * `Interpreter::hadError()` in rin_interpreter.h) instead of being guessed from the text of
     * the output -- so `print ["hello", "world"];` (output starting with '[') is correctly
     * SUCCESS, and a runtime error that happens after some `print`s have already run is
     * correctly ERROR even though "[" isn't the first character of the combined output.
     *
     * [runSource] is untouched and keeps working exactly as before; this is purely additive.
     */
    fun runSourceStructured(source: String): RinExecutionResult =
        safeNative({ failureResult(it) }) { RinExecutionResult.parse(runSourceStructuredNative(source, baseDir)) }

    private external fun runSourceStructuredNative(source: String, baseDir: String): String

    /**
     * Receives live output as [runSourceStructuredStreaming] executes. [onChunk] is invoked
     * synchronously, on the calling thread, once per top-level Rin statement that produced new
     * output — real incremental delivery straight out of `Interpreter::run`'s execution loop
     * (see rin_interpreter.cpp), not a replay or a timed animation of an already-finished run.
     * [sequence] starts at 1 and increases by 1 per call for this run.
     *
     * Implementations must be fast and must not block: this callback runs *inside* the native
     * call, on whatever thread invoked [runSourceStructuredStreaming] — the Rin program's own
     * execution is paused between statements while [onChunk] runs. Do not touch Android UI
     * directly from here; hop back to the main thread first (see how [RinJobScheduler] batches
     * updates before posting to its `mainHandler`).
     */
    fun interface RinStreamListener {
        fun onChunk(sequence: Int, chunk: String)
    }

    /**
     * Same lexer/parser/interpreter pipeline and same final [RinExecutionResult] shape as
     * [runSourceStructured] — [listener] just additionally receives each statement's output the
     * moment it's produced, instead of only seeing the fully assembled [RinExecutionResult.output]
     * once the whole program has finished. [runSource] and [runSourceStructured] are both
     * untouched; this is purely additive.
     */
    fun runSourceStructuredStreaming(source: String, listener: RinStreamListener): RinExecutionResult =
        safeNative({ failureResult(it) }) {
            RinExecutionResult.parse(runSourceStructuredStreamingNative(source, baseDir, listener))
        }

    private external fun runSourceStructuredStreamingNative(
        source: String,
        baseDir: String,
        listener: RinStreamListener
    ): String

    /**
     * يستلم طلبات الإدخال من برنامج Rin (input / inputNumber / confirm / choose). يُستدعى
     * متزامناً داخل النداء الأصلي على ترد التشغيل نفسه، وله أن يحجب الترد حتى يجيب المستخدم.
     * يعيد null إذا ألغى المستخدم (يُوقَف البرنامج حينها بخطأ تشغيل واضح).
     */
    fun interface RinInputHandler {
        fun onInput(prompt: String): String?
    }

    /**
     * نفس [runSourceStructuredStreaming] تماماً، مع دعم دوال الإدخال عبر [inputHandler].
     * الدالتان القديمتان لم تتغيّرا؛ هذه إضافة فقط.
     */
    fun runSourceInteractive(
        source: String,
        listener: RinStreamListener?,
        inputHandler: RinInputHandler?
    ): RinExecutionResult =
        safeNative({ failureResult(it) }) {
            RinExecutionResult.parse(runSourceInteractiveNative(source, baseDir, listener, inputHandler))
        }

    private external fun runSourceInteractiveNative(
        source: String,
        baseDir: String,
        listener: RinStreamListener?,
        inputHandler: RinInputHandler?
    ): String

    /** Returns a human readable version string for the native engine. */
    external fun engineVersion(): String

    // ---- RinFlow: Execution Flow Engine (see rin_interpreter.h: namespace rin::flow) ----
    // Turns any top-level `a |> b() |> c()` chain in [source] into a real Flow Graph, executed
    // once (not re-run per stage like the older [PipelineTracer] probing technique still used for
    // `@container.pipe` blocks — see that file's kdoc), with live per-node events and a final
    // graph/metrics snapshot. [timeoutMs] <= 0 means no timeout. [listener], if given, receives
    // every node/flow event synchronously as they happen (same calling-thread contract as
    // [RinStreamListener] above — do not touch Android UI directly from it).
    fun interface RinFlowListener {
        fun onFlowEvent(eventJson: String)
    }

    fun runSourceAsFlow(source: String, timeoutMs: Long = 0L, listener: RinFlowListener? = null): RinFlowRunResult =
        safeNative({ RinFlowRunResult.parse("{\"parseError\":\"" + failureText(it).replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\"}") }) {
            RinFlowRunResult.parse(runFlowNative(source, baseDir, timeoutMs, listener))
        }

    private external fun runFlowNative(source: String, baseDir: String, timeoutMs: Long, listener: RinFlowListener?): String

    /** Requests cooperative cancellation of a still-RUNNING flow session (see
     *  `rin::flow::FlowSession::cancelFlag`); the flow only actually stops at the next `|>` stage
     *  boundary — same cooperative model [RinJobScheduler] already documents for whole-program
     *  timeouts. Returns false if the session id is unknown or already finished. */
    fun cancelFlow(sessionId: String): Boolean = safeNative({ false }) { cancelFlowNative(sessionId) }

    private external fun cancelFlowNative(sessionId: String): Boolean

    /** Re-executes the last `|>` chain [previousSessionId] ran, in a brand-new session — the
     *  original session is never modified (section 11: Replay). Returns a result whose
     *  [RinFlowRunResult.parseError] is set instead of a graph if [previousSessionId] is unknown
     *  (already pruned — the engine only keeps a bounded number of recent flow sessions — or never
     *  ran a `|>` chain at all). */
    fun replayFlow(previousSessionId: String, timeoutMs: Long = 0L, listener: RinFlowListener? = null): RinFlowRunResult =
        safeNative({ RinFlowRunResult.parse("{\"parseError\":\"" + failureText(it).replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\"}") }) {
            RinFlowRunResult.parse(replayFlowNative(previousSessionId, timeoutMs, listener))
        }

    private external fun replayFlowNative(previousSessionId: String, timeoutMs: Long, listener: RinFlowListener?): String


    /**
     * Indsintime rendering engine: parses a `@view.<Kind>=name ... .end/view` root out of [source],
     * lays it out at [rootWidth] px via the native Indsin engine, and returns a JSON dump of the
     * Fabric (kind/name/source line/geometry/resolved attributes, recursively) for a Compose/
     * Canvas layer to draw. On a parse/semantic error, returns {"error": "...", "line": N}
     * instead of throwing — callers should keep showing their last-good frame in that case
     * (see the Snag containment model in the Indsintime architecture doc).
     */
    fun renderView(source: String, rootWidth: Int = 390): String =
        safeNative({ errJson(it) }) { renderViewNative(source, rootWidth.coerceIn(1, 8192)) }

    private external fun renderViewNative(source: String, rootWidth: Int): String

    /**
     * Container-scoped counterpart of [renderView]: builds the Fabric from the `@view` root that
     * lives *inside* the named `@container` (rather than the top-level program). This is the
     * piece that ties Indsintime to `container`: any `@container` carrying its own `@view`/`warp`/
     * `@theme` becomes an independently renderable screen/component, scoped to that container's
     * own warp state, addressable by the container's name. Returns
     * `{"error": "...", "line": N}` if no container with that name exists, or it has no `@view`
     * root inside it.
     */
    fun renderContainerView(source: String, containerName: String, rootWidth: Int = 390): String =
        safeNative({ errJson(it) }) { renderContainerViewNative(source, containerName, rootWidth.coerceIn(1, 8192)) }

    private external fun renderContainerViewNative(source: String, containerName: String, rootWidth: Int): String

    // ---- Indsintime session (Needle) ----
    // Unlike [renderView] (a stateless one-shot render), a session keeps its Fabric + Warp state
    // alive natively across calls, so [IndsinSession.tap] can run a Strand's `onTap` handler for
    // real -- including a top-level `fun` with an actual `while` loop -- and see the Warp cells it
    // mutated reflected back in the next Fabric snapshot. This is what makes a "Tap to increment"
    // button in the live preview actually do something, instead of the tap being silently ignored.
    //
    // Usage from whatever draws the preview (Canvas/Compose):
    //   val session = RinEngine.IndsinSession(source, rootWidthPx)
    //   ...or, scoped to one @container's own @view/warp/@theme...
    //   val session = RinEngine.IndsinSession(source, rootWidthPx, containerName = "Home")
    //   ...on each pointer-down at (x, y) in that same pixel space...
    //   val resultJson = session.tap(x, y)   // re-render the canvas from resultJson's "fabric"
    //   ...on each keystroke in the editor...
    //   val resultJson = session.updateSource(newSource) // keeps existing Warp state (e.g. a
    //                                                     // tapped counter) across the hot edit
    //   ...when the preview is closed/backgrounded...
    //   session.close()
    class IndsinSession(source: String, rootWidth: Int = 390, containerName: String? = null) {
        private var handle: Long = try {
            if (nativeLoadError != null) 0L
            else if (containerName == null) indsinSessionCreateNative(source, rootWidth.coerceIn(1, 8192))
            else indsinSessionCreateForContainerNative(source, containerName, rootWidth.coerceIn(1, 8192))
        } catch (t: Throwable) { 0L }
        private val lock = Any()
        // مقبض صفري = فشل الإنشاء: الجلسة تُعدّ مغلقة فلا يصل أي نداء أصلي إلى مؤشر null.
        @Volatile private var closed = handle == 0L

        /**
         * كل نداء أصلي يمرّ من هنا: القفل يمنع سباق close() مع tap()/tick() من خيطين مختلفين
         * (use-after-free على المؤشر الأصلي)، ومن أُغلقت جلسته يحصل على JSON خطأ آمن بدل انهيار.
         */
        private inline fun guarded(block: (Long) -> String): String =
            synchronized(lock) {
                if (closed) CLOSED_SESSION_JSON
                else try { block(handle) } catch (t: Throwable) { errJson(t) }
            }

        /** True once [close] ran; every call afterwards returns a `session closed` error envelope. */
        val isClosed: Boolean get() = closed

        /** Current Fabric snapshot -- same JSON shape [renderView] returns. */
        fun currentJson(): String = guarded { indsinSessionRenderJsonNative(it) }

        /**
         * Dispatches a tap at ([x], [y]) in the same pixel space as [rootWidth]. Returns
         * `{"ok":true,"handled":bool,"targetId":N,"changed":[...],"fabric":{...}}` (plus an
         * `"error"` field if a handler was found but failed at runtime).
         */
        fun tap(x: Double, y: Double): String = guarded { indsinSessionTapNative(it, x, y) }

        /** Text entry for a bound Input: writes [text] into warp cell [name] (the tap envelope's `focus.bind`). */
        fun setInput(name: String, text: String): String = guarded { indsinSessionSetInputNative(it, name, text) }

        /**
         * Events (spec §events): long-press / double-tap / hover, same envelope shape [tap]
         * returns. The gesture itself (hold duration, double-tap timing window, pointer-in/out) is
         * the caller's job to detect (e.g. a GestureDetector) -- these only resolve *what* to run
         * once told a gesture landed at ([x], [y]). A Strand with no matching `onLongPress=`/
         * `onDoubleTap=`/`onHoverEnter=`/`onHoverExit=` simply reports `"handled":false`, so it's
         * always safe to call these on every detected gesture without checking first.
         */
        fun longPress(x: Double, y: Double): String = guarded { indsinSessionLongPressNative(it, x, y) }
        fun doubleTap(x: Double, y: Double): String = guarded { indsinSessionDoubleTapNative(it, x, y) }

        /** [entering] true = pointer just entered this Strand, false = it just left. */
        fun hover(x: Double, y: Double, entering: Boolean): String = guarded { indsinSessionHoverNative(it, x, y, entering) }

        /** Media: the host's answer to a `pickMedia()` request — [itemsJson] is `[{"path","name","mime","size","kind"}]`
         * with project-relative paths. Re-validated natively (kind/size/path). Returns the usual tap envelope. */
        fun mediaPicked(cell: String, itemsJson: String, kind: String, multiple: Boolean, maxMb: Double, append: Boolean): String =
            guarded { indsinSessionMediaPickedNative(it, cell, itemsJson, kind, multiple, maxMb, append) }

        /** Media: upload progress for `uploadMedia()`. [status] = uploading|done|error; [detail] = server response (done) or error text. */
        fun mediaProgress(cell: String, status: String, progress: Double, detail: String): String =
            guarded { indsinSessionMediaProgressNative(it, cell, status, progress, detail) }

        /**
         * Effects (spec §effects): advances the session's animation clock to "now" and re-applies
         * every in-progress `effect=` transition's current opacity/translate/scale, with no gesture
         * dispatch. Call this from a per-frame callback (e.g. `Choreographer.postFrameCallback`)
         * while the last result's `"animating"` field was `true`; stop scheduling once it comes
         * back `false` -- nothing is left mid-animation at that point. Same envelope shape as
         * [tap]/[longPress]/etc (with `"handled":false`), plus that `"animating":bool` field.
         */
        fun tick(): String = guarded { indsinSessionTickNative(it) }

        /** Re-parses [newSource] and diffs it in place, preserving current Warp state. */
        fun updateSource(newSource: String): String = guarded { indsinSessionUpdateSourceNative(it, newSource) }

        /**
         * Tells the Overlay Engine (Dialog centering / Tooltip clamping — see
         * `rin_indsin_session_set_viewport`'s own doc comment in rin_indsin_c_api.h/.cpp) the real
         * on-screen viewport height in the same pixel space as [rootWidth], so an open `@Dialog`
         * re-centers and an anchored `@Tooltip` re-clamps against the *actual* device instead of
         * the native side's 844px fallback. Cheap: re-runs layout's second (Overlay) pass only,
         * not a full re-render -- safe to call on every rotation/resize. No-op if no overlay is
         * currently open (nothing to re-home yet); the next [currentJson]/[tap]/[updateSource]
         * result will simply reflect it once one is.
         */
        fun setViewport(viewportHeight: Int) {
            synchronized(lock) { if (!closed) try { indsinSessionSetViewportNative(handle, viewportHeight.coerceIn(1, 20000)) } catch (_: Throwable) {} }
        }

        /**
         * Default screen background ("" clears it back to the theme's `background`). Any color literal the
         * engine knows (#RGB, #RRGGBB, rgb(), hsl(), CSS names). Returns false if the value is not a color.
         * A `<Screen bg=…>` in the source still wins. Takes effect on the next [currentJson]/tap result.
         */
        fun setDefaultBackground(color: String): Boolean =
            synchronized(lock) { if (closed) false else try { indsinSessionSetDefaultBackgroundNative(handle, color) } catch (_: Throwable) { false } }

        /** تغيير عرض/ارتفاع الجلسة وإعادة التخطيط فوراً مع بقاء حالة Warp (ارتفاع 0 = إبقاء الحالي). */
        fun resize(width: Int, viewportHeight: Int) {
            synchronized(lock) { if (!closed) try { indsinSessionResizeNative(handle, width.coerceIn(1, 8192), viewportHeight.coerceIn(0, 20000)) } catch (_: Throwable) {} }
        }

        /** يصدّر الإطار الحالي كـ PNG إلى [path] بالرسّام الأصلي (ASCII فقط للنص). false عند الفشل أو بعد الإغلاق. */
        fun exportPng(path: String): Boolean =
            synchronized(lock) { if (closed) false else try { indsinSessionExportPngNative(handle, path) } catch (_: Throwable) { false } }

        // ---- Design System v2 / Audit / Introspection (docs/indsin_expansion.md §8) ----
        // الدوال الثلاث أدناه لا تلمس المؤشر الأصلي بعد [close] (تفادياً لـ use-after-free) بل تُعيد
        // JSON خطأ آمناً يفهمه المحلّل المطبَّع في IndsinDesignSystem.kt.

        /** Raw JSON of the a11y + layout audit of the current Fabric. Prefer the typed [audit] extension. */
        fun auditJson(): String = guarded { indsinSessionAuditJsonNative(it) }

        /** Raw JSON of node/depth/kind/category statistics. Prefer the typed [stats] extension. */
        fun statsJson(): String = guarded { indsinSessionStatsJsonNative(it) }

        /** Plain-text indented outline of the current Fabric (debug / CI logs). Empty once closed. */
        fun outline(): String = synchronized(lock) { if (closed) "" else try { indsinSessionOutlineNative(handle) } catch (_: Throwable) { "" } }

        /** Releases the native session. Safe to call more than once. */
        fun close() {
            synchronized(lock) { if (!closed) { closed = true; try { indsinSessionFreeNative(handle) } catch (_: Throwable) {} ; handle = 0L } }
        }

        protected fun finalize() { close() }
    }

    private fun errJson(t: Throwable): String =
        "{\"ok\":false,\"error\":\"" + (t.message ?: t.javaClass.simpleName)
            .replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\",\"line\":0}"

    private const val CLOSED_SESSION_JSON = "{\"ok\":false,\"error\":\"session closed\"}"

    // ---- Design System v2: stateless introspection (no session needed) ----
    // JSON خام؛ الواجهة المطبَّعة (data classes) في IndsinDesignSystem.kt -- استخدم IndsinDesign
    // من كود الواجهة بدل هذه الدوال مباشرة.

    /** Every token scale + active theme + registered theme names. */
    fun designTokensJson(): String = indsinTokensJsonNative()

    /** Component taxonomy (kind / category / role / interactive / overlay), as a JSON array. */
    fun componentCatalogJson(): String = indsinCatalogJsonNative()

    /** Built-in composed components (the `<Define>` library incl. Nasij pack): name / group / slot / props, as a JSON array. */
    fun builtinComponentsJson(): String = indsinComponentsJsonNative()

    /** Tonal palette 50..900 around [seed] (`#RRGGBB`); `{"error":...}` for an invalid color. */
    fun tonalPaletteJson(seed: String): String = indsinPaletteJsonNative(seed)

    /** `{"theme":{...},"report":{...}}` generated from [seed]; `{"error":...}` for an invalid color. */
    fun themeFromSeedJson(seed: String, dark: Boolean): String = indsinThemeFromSeedJsonNative(seed, dark)

    /** WCAG report for a registered theme name; `{"error":"unknown theme"}` otherwise. */
    fun validateThemeJson(themeName: String): String = indsinValidateThemeJsonNative(themeName)

    private external fun indsinSessionAuditJsonNative(handle: Long): String
    private external fun indsinSessionStatsJsonNative(handle: Long): String
    private external fun indsinSessionOutlineNative(handle: Long): String
    private external fun indsinTokensJsonNative(): String
    private external fun indsinCatalogJsonNative(): String
    private external fun indsinComponentsJsonNative(): String
    private external fun indsinPaletteJsonNative(seed: String): String
    private external fun indsinThemeFromSeedJsonNative(seed: String, dark: Boolean): String
    private external fun indsinValidateThemeJsonNative(themeName: String): String

    private external fun indsinSessionCreateNative(source: String, rootWidth: Int): Long
    private external fun indsinSessionCreateForContainerNative(source: String, containerName: String, rootWidth: Int): Long
    private external fun indsinSessionRenderJsonNative(handle: Long): String
    private external fun indsinSessionTapNative(handle: Long, x: Double, y: Double): String
    private external fun indsinSessionSetInputNative(handle: Long, name: String, text: String): String
    private external fun indsinSessionLongPressNative(handle: Long, x: Double, y: Double): String
    private external fun indsinSessionDoubleTapNative(handle: Long, x: Double, y: Double): String
    private external fun indsinSessionHoverNative(handle: Long, x: Double, y: Double, entering: Boolean): String
    private external fun indsinSessionMediaPickedNative(handle: Long, cell: String, itemsJson: String, kind: String, multiple: Boolean, maxMb: Double, append: Boolean): String
    private external fun indsinSessionMediaProgressNative(handle: Long, cell: String, status: String, progress: Double, detail: String): String
    private external fun indsinSessionTickNative(handle: Long): String
    private external fun indsinSessionUpdateSourceNative(handle: Long, newSource: String): String
    private external fun indsinSessionSetViewportNative(handle: Long, viewportHeight: Int)
    private external fun indsinSessionSetDefaultBackgroundNative(handle: Long, color: String): Boolean
    private external fun indsinSessionResizeNative(handle: Long, width: Int, viewportHeight: Int)
    private external fun indsinSessionExportPngNative(handle: Long, path: String): Boolean
    private external fun indsinSessionFreeNative(handle: Long)

    // -------------------------------------------------------------------------
    // RinMIR — التمثيل الوسيط المتوسط (docs/mir.md)
    // -------------------------------------------------------------------------
    /**
     * يبني التمثيل الوسيط (RinMIR) لمصدر Rin ويُعيده كنص قابل للقراءة.
     * عند الفشل تُعاد رسالة تبدأ بـ `ERROR:`.
     * @param optimize طيّ الثوابت وحذف النقل الميت (افتراضي true)
     */
    fun dumpMir(source: String, optimize: Boolean = true): String =
        safeNative({ "ERROR: " + (it.message ?: it.toString()) }) {
            dumpMirNative(source, optimize)
        }

    /** MIR مع سطر إحصاءات في النهاية (insns قبل/بعد M1). */
    fun dumpMirWithStats(source: String, optimize: Boolean = true): String =
        safeNative({ "ERROR: " + (it.message ?: it.toString()) }) {
            dumpMirWithStatsNative(source, optimize)
        }

    private external fun dumpMirNative(source: String, optimize: Boolean): String
    private external fun dumpMirWithStatsNative(source: String, optimize: Boolean): String


}
