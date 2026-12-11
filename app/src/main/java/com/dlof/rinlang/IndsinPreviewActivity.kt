package com.dlof.rinlang

import android.content.Intent
import android.net.Uri
import android.provider.OpenableColumns
import android.os.Bundle
import android.view.ContextThemeWrapper
import android.view.View
import android.widget.Button
import android.widget.ImageButton
import android.widget.PopupMenu
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import com.google.android.material.R as MaterialR
import org.json.JSONObject

/**
 * Rin's Live Preview screen for the Indsintime rendering engine ("Mirror Indsin"): shows a
 * `@view.<Kind>=name ... .end/view` tree exactly as the native C++ Indsin engine laid it out,
 * inside a phone-shaped device frame, and keeps it live — every keystroke back in [MainActivity]
 * hot-updates the very same [IndsinPreviewManager] session (preserving Warp state, e.g. a tapped
 * counter), and a tap on a Button here really runs its `onTap` handler through the engine.
 *
 * Nothing drawn here is simulated: the Fabric tree, its geometry, the strand/cache-hit counters
 * in the footer and every Snag error message all come straight from [RinEngine.IndsinSession].
 */
class IndsinPreviewActivity : RinBaseActivity(), IndsinPreviewManager.Listener {

    companion object {
        /** Rin source to render — a fresh "Run" always restarts the session with this. */
        const val EXTRA_CODE = "indsin_preview_code"
        /** Optional: the project-relative file name [EXTRA_CODE] came from (defaults to
         * "main.rin"). Used as the starting point for real page navigation below. */
        const val EXTRA_FILE_NAME = "indsin_preview_file_name"
        internal val DEVICE_WIDTHS = listOf(360, 390, 414, 428, 768)
        internal const val BG_MENU_ID = 1000
        private const val BROWSER_MENU_ID = 900
        /** Default-background presets (label, color literal) offered in the device menu. */
        internal val BACKGROUND_PRESETS = listOf(
            R.string.indsin_background_black to "#000000",
            R.string.indsin_background_midnight to "#0D0E18",
            R.string.indsin_background_slate to "#1E1E2E",
            R.string.indsin_background_paper to "#F5F5F8",
            R.string.indsin_background_white to "#FFFFFF",
            R.string.indsin_background_aurora to "#0B1020,#4B2A8A,160",   // gradients: "c1,c2[,c3…][,angle]"
            R.string.indsin_background_ocean to "#021B33,#0A6E8A,180",
        )
        /** القيمة الافتراضية قبل أن نقيس عرض سطح المعاينة الفعلي على الشاشة (أول تخطيط فقط). */
        private const val DEFAULT_DEVICE_WIDTH = 390
    }

    private lateinit var fabricView: IndsinFabricView
    private lateinit var txtTitle: TextView
    private lateinit var previewSurface: View
    private lateinit var errorBanner: View
    private lateinit var txtError: TextView
    private lateinit var inspectorPanel: View
    /** لوحة to2b Live — تظهر فقط حين يُربط مصدر indsin بمكتبة to2b. */
    private var to2bDock: To2bIndsinDock? = null
    /** لوحة 3d Live — تظهر فقط حين يُربط مصدر indsin بمكتبة 3d (@import "3d" أو <View3D>/<Player3D>). */
    private var d3Dock: D3IndsinDock? = null
    private lateinit var txtInspectorTitle: TextView
    private lateinit var txtInspectorBody: TextView
    private lateinit var txtStats: TextView
    private lateinit var txtZoom: TextView
    private lateinit var btnDevice: Button
    private lateinit var btnGrid: ImageButton

    private var currentDeviceWidth = DEFAULT_DEVICE_WIDTH

    /** Real page-to-page navigation: the file name currently loaded, and the stack of (name,
     * source) pairs to return to on system Back — see [navigateTo]/[navigateBack]. Reading the
     * target straight off disk under [RinEngine.currentBaseDir] (same root save/installation/file
     * already use) is what makes `onTap="navigate:mu.rin"` and a splash's `navigate=`/`duration=`
     * actually switch pages instead of [IndsinFabricView.onNavigate] firing into nothing. */
    private var currentPageName: String = "main.rin"
    private val pageStack = ArrayDeque<Pair<String, String>>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_indsin_preview)
        onBackPressedDispatcher.addCallback(this, backCallback)
        // ملاحظة: لا نستدعي RinEngine.init(...) هنا عمداً — هذه الشاشة تُفتح دائماً بعد أن يكون
        // المحرر (MainActivity) قد هيّأ الجذر الصحيح (عام أو خاص بمشروع) لكائن RinEngine الوحيد
        // المشترك في العملية؛ استدعاء init مجدداً هنا قد يعيده خطأً إلى الجذر العام في منتصف الجلسة.

        fabricView = findViewById(R.id.indsinFabricView)
        txtTitle = findViewById(R.id.txtIndsinTitle)
        previewSurface = findViewById(R.id.indsinHScroll)
        errorBanner = findViewById(R.id.indsinErrorBanner)
        txtError = findViewById(R.id.txtIndsinError)
        inspectorPanel = findViewById(R.id.indsinInspectorPanel)
        (inspectorPanel.parent as? android.view.ViewGroup)?.let { to2bDock = To2bIndsinDock(this, it, inspectorPanel); d3Dock = D3IndsinDock(this, it, inspectorPanel) }
        txtInspectorTitle = findViewById(R.id.txtInspectorTitle)
        txtInspectorBody = findViewById(R.id.txtInspectorBody)
        txtStats = findViewById(R.id.txtIndsinStats)
        txtZoom = findViewById(R.id.txtIndsinZoom)
        btnDevice = findViewById(R.id.btnIndsinDevice)
        btnGrid = findViewById(R.id.btnIndsinGrid)

        val btnClose: ImageButton = findViewById(R.id.btnIndsinClose)
        val btnZoomOut: ImageButton = findViewById(R.id.btnIndsinZoomOut)
        val btnZoomIn: ImageButton = findViewById(R.id.btnIndsinZoomIn)
        val btnRefresh: ImageButton = findViewById(R.id.btnIndsinRefresh)
        val btnInspectorClose: ImageButton = findViewById(R.id.btnInspectorClose)

        btnClose.setOnClickListener { finish() }

        btnGrid.alpha = 0.55f
        btnGrid.setOnClickListener {
            fabricView.showGrid = !fabricView.showGrid
            btnGrid.alpha = if (fabricView.showGrid) 1f else 0.55f
        }

        btnZoomOut.setOnClickListener { setZoom(fabricView.zoom - 0.1f) }
        btnZoomIn.setOnClickListener { setZoom(fabricView.zoom + 0.1f) }
        btnRefresh.setOnClickListener { restartSession(showToast = true) }
        btnDevice.setOnClickListener { showDeviceMenu(it) }

        btnInspectorClose.setOnClickListener {
            inspectorPanel.visibility = View.GONE
            fabricView.clearInspection()
        }

        fabricView.onTap = { x, y -> IndsinPreviewManager.tap(x, y) }
        fabricView.onInlineEdit = { bind, text -> IndsinPreviewManager.setInput(bind, text) }
        val btnInline: ImageButton = findViewById(R.id.btnIndsinInline)
        fun paintInline() { btnInline.alpha = if (inlineInputEnabled()) 1f else 0.55f }
        paintInline()
        btnInline.setOnClickListener {
            val on = !inlineInputEnabled()
            getSharedPreferences("indsin_prefs", MODE_PRIVATE).edit().putBoolean("inline_input", on).apply()
            fabricView.endInlineEdit(); paintInline()
            android.widget.Toast.makeText(this, if (on) R.string.indsin_inline_on else R.string.indsin_inline_off, android.widget.Toast.LENGTH_SHORT).show()
        }
        fabricView.onInspect = { node -> showInspector(node) }
        // Events (spec §events): onLongPress=/onDoubleTap=/onHoverEnter=/onHoverExit= handlers --
        // same fire-and-forget pattern as onTap above, just against the matching gesture endpoint.
        fabricView.onLongPressHandler = { x, y -> IndsinPreviewManager.longPress(x, y) }
        fabricView.onDoubleTapHandler = { x, y -> IndsinPreviewManager.doubleTap(x, y) }
        fabricView.onHoverHandler = { x, y, entering -> IndsinPreviewManager.hover(x, y, entering) }
        fabricView.onNavigate = { target -> navigateTo(target) }
        // Link concepts (docs/link.md): an external `href`/`onTap="open:..."` hands us a real
        // URL rather than an in-project route, so it leaves the preview entirely via a normal
        // ACTION_VIEW intent — same pattern already used for opening an exported APK/file
        // (see ApkExportActivity/FilesActivity) — instead of being treated as page navigation.
        fabricView.onOpenUrl = { url ->
            try {
                startActivity(Intent(Intent.ACTION_VIEW, android.net.Uri.parse(url)))
            } catch (_: Exception) {
                Toast.makeText(this, getString(R.string.indsin_link_open_failed, url), Toast.LENGTH_SHORT).show()
            }
        }
        // Real pinch-to-zoom on the canvas keeps this label in sync too, not just the toolbar
        // +/- buttons (setZoom already updates it for those — this covers the gesture path).
        fabricView.onZoomChanged = { z -> txtZoom.text = getString(R.string.indsin_zoom_percent_format, (z * 100).toInt()) }

        // Overlay Engine (Dialog centering / Tooltip clamping — see [IndsinPreviewManager.setViewport]):
        // keeps the native side's notion of "screen height" synced to the preview surface's real
        // measured height in dp, same unit as currentDeviceWidth. Fires on the very first layout
        // and again on every later resize (e.g. rotation, splitting the screen) — each call is
        // cheap on the native side and a no-op unless the height actually changed.
        previewSurface.addOnLayoutChangeListener { _, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom ->
            val heightPx = bottom - top
            // Always publish the measured viewport, including the first layout pass. The native
            // session may have been created just before this callback and must never fall back to
            // its 844dp default (or the 1e9 unbounded sentinel used by layout internals).
            if (heightPx > 0) {
                val viewportDp = pxToDp(heightPx).coerceAtLeast(120)
                IndsinPreviewManager.setViewport(viewportDp)
            }
        }

        currentPageName = incomingFileName(intent) ?: currentPageName
        txtTitle.text = currentPageName

        // نسجّل كمستمع أولاً — قبل أي start() — حتى لا نفوّت أول إطار (سباق مع خيط الجلسة بالخلفية).
        IndsinPreviewManager.attach(this)

        currentDeviceWidth = if (IndsinPreviewManager.isRunning) IndsinPreviewManager.rootWidth else DEFAULT_DEVICE_WIDTH
        btnDevice.text = getString(R.string.indsin_device_width_format, currentDeviceWidth)

        // savedInstanceState != null يعني أن هذه إعادة إنشاء (مثل تدوير الشاشة) لنفس الجلسة الحيّة —
        // لا نعيد التشغيل حتى لا نفقد حالة Warp (كعدّاد تم الضغط عليه)؛ نكتفي بإعادة رسم آخر إطار
        // معروف، وهو ما توفّره attach() أعلاه تلقائياً من الذاكرة المؤقتة.
        if (savedInstanceState == null) {
            val incomingCode = readIncomingCode(intent)
            if (incomingCode != null) {
                // الجلسة الحيّة القادمة من لوحة المحرر المدمجة (panelVisible) بعرض اللوحة الضيّق: نعيد قياسها
                // بعرض هذه الشاشة الكاملة بدل أن تُرسم بعرض اللوحة داخل إطار أعرض.
                if (IndsinPreviewManager.isRunning && !IndsinPreviewManager.panelVisible) {
                    IndsinPreviewManager.start(incomingCode, currentDeviceWidth)
                } else {
                    // جلسة جديدة تماماً: ننتظر أول تخطيط لسطح المعاينة لنقيس عرضه الفعلي على
                    // الشاشة (بالـ dp) ونبدأ الجلسة بهذا العرض، بدل عرض جهاز افتراضي ثابت (390) قد
                    // يترك فراغاً على الجانبين أو يفيض عن الشاشة — فتملأ المعاينة العرض كاملاً فعلياً.
                    previewSurface.post {
                        currentDeviceWidth = fitDeviceWidth()
                        btnDevice.text = getString(R.string.indsin_device_width_format, currentDeviceWidth)
                        IndsinPreviewManager.start(incomingCode, currentDeviceWidth)
                    }
                }
            }
        }
    }

    // ---------------------------------------------------------------------------------------
    // Opening a .indsin document from outside the app (file association — see the
    // IndsinFileViewer activity-alias in AndroidManifest.xml).
    // ---------------------------------------------------------------------------------------

    /** Largest .indsin document accepted from another app, in bytes (guards memory use). */
    private val maxExternalBytes = 2 * 1024 * 1024

    private fun isExternalView(i: Intent): Boolean = i.action == Intent.ACTION_VIEW && i.data != null

    /**
     * The source to render. In-app launches pass [EXTRA_CODE]; an external ACTION_VIEW (a tapped
     * .indsin file) is read from its document URI instead, and its extras are never trusted.
     */
    private fun readIncomingCode(i: Intent): String? {
        if (!isExternalView(i)) return i.getStringExtra(EXTRA_CODE)
        val uri = i.data ?: return null
        return try {
            contentResolver.openInputStream(uri)?.use { input ->
                val bytes = input.readBytes()
                if (bytes.size > maxExternalBytes) null else String(bytes, Charsets.UTF_8)
            }
        } catch (_: Exception) {
            Toast.makeText(this, getString(R.string.indsin_link_open_failed, uri.toString()), Toast.LENGTH_SHORT).show()
            null
        }
    }

    /** Display name for the title bar and as the root page name (`main.rin` when unknown). */
    private fun incomingFileName(i: Intent): String? {
        if (!isExternalView(i)) return i.getStringExtra(EXTRA_FILE_NAME)?.takeIf { it.isNotBlank() }
        val uri: Uri = i.data ?: return null
        var name: String? = null
        if (uri.scheme == "content") {
            try {
                contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
                    if (c.moveToFirst()) name = c.getString(0)
                }
            } catch (_: Exception) { }
        }
        return (name ?: uri.lastPathSegment?.substringAfterLast('/'))?.takeIf { it.isNotBlank() }
    }

    /** يحوّل قيمة بكسل فعلية إلى dp — نفس وحدة rootWidth/viewportHeight الممرَّرة للمحرّك الأصلي. */
    private fun pxToDp(px: Int): Int = (px / resources.displayMetrics.density).toInt()

    /** يحوّل عرض سطح المعاينة الحالي (بكسل فعلي) إلى dp — هذا هو "عرض الجهاز" الذي يملأ الشاشة تماماً. */
    private fun fitDeviceWidth(): Int {
        val widthPx = previewSurface.width
        if (widthPx <= 0) return DEFAULT_DEVICE_WIDTH
        return pxToDp(widthPx).coerceAtLeast(200)
    }

    /** يُستدعى عند ضغط "تشغيل" مجدداً من المحرر بينما هذه الشاشة (singleTask) ما تزال في المهمّة. */
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        val code = readIncomingCode(intent) ?: return
        // A fresh "Run" from the editor restarts at the root page — any pages navigated into
        // during the previous session no longer apply.
        pageStack.clear()
        currentPageName = incomingFileName(intent) ?: "main.rin"
        txtTitle.text = currentPageName
        inspectorPanel.visibility = View.GONE
        fabricView.clearInspection()
        IndsinPreviewManager.start(code, currentDeviceWidth)
    }

    /** Real page navigation: reads [target] off disk under the current project's root (same root
     * save/installation/file already write to) and switches the live session to it, pushing the
     * page we came from onto [pageStack] for system Back. Fired by [IndsinFabricView.onNavigate] —
     * either a tapped `onTap="navigate:...".` or a splash's timed `navigate=`/`duration=`. */
    private fun navigateTo(target: String) {
        val base = RinEngine.currentBaseDir()
        if (base.isBlank()) return
        var file = java.io.File(base, target)
        if (!file.isFile && !target.endsWith(".rin")) file = java.io.File(base, "$target.rin")
        val newSource = if (file.isFile) {
            try { file.readText() } catch (t: Throwable) { null }
        } else null

        if (newSource == null) {
            Toast.makeText(this, getString(R.string.indsin_navigate_missing_toast, target), Toast.LENGTH_SHORT).show()
            return
        }

        pageStack.addLast(currentPageName to IndsinPreviewManager.lastSource)
        currentPageName = file.name
        txtTitle.text = currentPageName
        inspectorPanel.visibility = View.GONE
        fabricView.clearInspection()
        IndsinPreviewManager.start(newSource, currentDeviceWidth)
    }

    /** Pops [pageStack] back to the previous page, if any. Returns false (does nothing) once the
     * stack is empty, so the caller can fall back to the normal system-Back behavior (closing). */
    private fun navigateBack(): Boolean {
        val (name, source) = pageStack.removeLastOrNull() ?: return false
        currentPageName = name
        txtTitle.text = currentPageName
        inspectorPanel.visibility = View.GONE
        fabricView.clearInspection()
        IndsinPreviewManager.start(source, currentDeviceWidth)
        return true
    }

    /** Android 16 (targetSdk 36) لا يستدعي onBackPressed() — نستخدم OnBackPressedCallback بدلاً منه. */
    private val backCallback = object : androidx.activity.OnBackPressedCallback(true) {
        override fun handleOnBackPressed() {
            if (!navigateBack()) {
                isEnabled = false
                onBackPressedDispatcher.onBackPressed()
            }
        }
    }

    override fun onDestroy() {
        to2bDock?.stop()
        d3Dock?.stop()
        super.onDestroy()
        stopEffectsTicking()
        cancelClockTick()
        IndsinPreviewManager.detach(this)
    }

    /** Media (docs/indsin_media.md): منتقي الوسائط + الرفع. حقل ليُسجَّل launcher قبل STARTED. */
    private val mediaHost = IndsinMediaHost(this)

    override fun onFabricUpdated(resultJson: String, elapsedMs: Long) {
        renderResult(resultJson, elapsedMs)
        to2bDock?.update(IndsinPreviewManager.lastSource)
        d3Dock?.update(IndsinPreviewManager.lastSource)
        // pickMedia()/uploadMedia() تُخرج طلباً في حقل "media" — المضيف وحده يفتح المنتقي/الشبكة.
        try { JSONObject(resultJson).optJSONObject("media")?.let { mediaHost.handle(it) } } catch (_: Throwable) {}
        // حقل نصّي تحت اللمسة ("focus"): نافذة تحرير ثم set_input يكتب في الخلية المرتبطة.
        try {
            val env = JSONObject(resultJson)
            val focus = env.optJSONObject("focus")
            if (focus != null) handleFocus(focus)
            else if (env.has("targetId")) fabricView.endInlineEdit() // لمسة خارج أي حقل: أنهِ الكتابة المباشرة
        } catch (_: Throwable) {}
        // Effects (spec §effects): every result envelope carries "animating" (see
        // rin_indsin_session_tick's doc comment) -- true means at least one Strand's effect=
        // transition is still short of its duration=, so schedule another per-frame tick; false
        // means everything has settled and it's safe to stop (no idle polling loop otherwise).
        val animating = try { JSONObject(resultJson).optBoolean("animating", false) } catch (t: Throwable) { false }
        if (animating) startEffectsTicking() else stopEffectsTicking()
        // ساعة time الحيّة (docs/TIME.md): "ticking":true يعني أن المصدر يعرّف `warp clock` فنكرّر tick كل ثانية.
        val ticking = try { JSONObject(resultJson).optBoolean("ticking", false) } catch (t: Throwable) { false }
        if (ticking && !animating) scheduleClockTick() else cancelClockTick()
    }

    /** الكتابة المباشرة داخل الحقل (افتراضي) أو النافذة المنبثقة (اختياري) — يُحفظ الاختيار بين الجلسات. */
    private fun inlineInputEnabled() = getSharedPreferences("indsin_prefs", MODE_PRIVATE).getBoolean("inline_input", true)

    private fun handleFocus(focus: JSONObject) {
        when (focus.optString("inputType")) {
            "date" -> { fabricView.endInlineEdit(); showDatePicker(focus); return }
            "time" -> { fabricView.endInlineEdit(); showTimePicker(focus); return }
        }
        if (inlineInputEnabled()) fabricView.beginInlineEdit(focus) else showInputDialog(focus)
    }

    private fun showDatePicker(focus: JSONObject) {
        val bind = focus.optString("bind"); if (bind.isEmpty()) return
        val cal = java.util.Calendar.getInstance()
        Regex("^(\\d{4})-(\\d{2})-(\\d{2})$").find(focus.optString("value"))?.let {
            cal.set(it.groupValues[1].toInt(), it.groupValues[2].toInt() - 1, it.groupValues[3].toInt()) }
        android.app.DatePickerDialog(this, { _, y, m, d ->
            IndsinPreviewManager.setInput(bind, String.format(java.util.Locale.US, "%04d-%02d-%02d", y, m + 1, d))
        }, cal.get(java.util.Calendar.YEAR), cal.get(java.util.Calendar.MONTH), cal.get(java.util.Calendar.DAY_OF_MONTH)).show()
    }

    private fun showTimePicker(focus: JSONObject) {
        val bind = focus.optString("bind"); if (bind.isEmpty()) return
        var h = 9; var m = 0
        Regex("^(\\d{2}):(\\d{2})").find(focus.optString("value"))?.let { h = it.groupValues[1].toInt(); m = it.groupValues[2].toInt() }
        android.app.TimePickerDialog(this, { _, hh, mm ->
            IndsinPreviewManager.setInput(bind, String.format(java.util.Locale.US, "%02d:%02d", hh, mm))
        }, h, m, true).show()
    }

    /** يحرّر Input/TextArea مرتبطاً بخلية: password → نقاط، multiline → أسطر متعددة. */
    private fun showInputDialog(focus: JSONObject) {
        val bind = focus.optString("bind")
        if (bind.isEmpty()) return // غير مرتبط بخلية: لا شيء نكتب فيه
        val edit = android.widget.EditText(this)
        val secure = focus.optBoolean("secure")
        val multiline = focus.optBoolean("multiline")
        edit.hint = focus.optString("placeholder")
        edit.setText(focus.optString("value"))
        edit.inputType = when {
            secure -> android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD
            multiline -> android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE
            focus.optString("inputType") == "email" -> android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS
            focus.optString("inputType") == "number" ->
                android.text.InputType.TYPE_CLASS_NUMBER or android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL or android.text.InputType.TYPE_NUMBER_FLAG_SIGNED
            focus.optString("inputType") == "tel" -> android.text.InputType.TYPE_CLASS_PHONE
            focus.optString("inputType") == "url" -> android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_VARIATION_URI
            focus.optString("inputType") == "search" -> android.text.InputType.TYPE_CLASS_TEXT
            else -> android.text.InputType.TYPE_CLASS_TEXT
        }
        if (focus.optString("inputType") == "search") edit.imeOptions = android.view.inputmethod.EditorInfo.IME_ACTION_SEARCH
        val maxLen = focus.optInt("maxLength", 0)
        if (maxLen > 0) edit.filters = arrayOf<android.text.InputFilter>(android.text.InputFilter.LengthFilter(maxLen))
        edit.setSelection(edit.text.length)
        androidx.appcompat.app.AlertDialog.Builder(this)
            .setView(edit)
            .setPositiveButton(android.R.string.ok) { _, _ -> IndsinPreviewManager.setInput(bind, edit.text.toString()) }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    // ---- ساعة time: tick واحد كل ثانية (لا حاجة لتردد الإطارات؛ الخلية clock بدقة الثانية) ----
    private val clockHandler = android.os.Handler(android.os.Looper.getMainLooper())
    private var clockTickScheduled = false
    private val clockTickRunnable = Runnable {
        clockTickScheduled = false
        IndsinPreviewManager.tick() // نتيجته تعود عبر onFabricUpdated فتعيد الجدولة إن بقي "ticking"
    }
    private fun scheduleClockTick() {
        if (clockTickScheduled) return
        clockTickScheduled = true
        clockHandler.postDelayed(clockTickRunnable, 1000L)
    }
    private fun cancelClockTick() {
        if (!clockTickScheduled) return
        clockTickScheduled = false
        clockHandler.removeCallbacks(clockTickRunnable)
    }

    // ---- Effects Engine per-frame driver: a Choreographer callback that calls
    // IndsinPreviewManager.tick() once per display frame while an enter transition is in progress,
    // and re-arms itself from the NEXT onFabricUpdated's "animating" flag above -- so this loop
    // is entirely self-terminating and never spins once every Strand has settled. ----
    private var effectsTickScheduled = false
    private val effectsFrameCallback = android.view.Choreographer.FrameCallback {
        effectsTickScheduled = false
        IndsinPreviewManager.tick() // its result flows back through onFabricUpdated, which re-arms if still animating
    }
    private fun startEffectsTicking() {
        if (effectsTickScheduled) return
        effectsTickScheduled = true
        android.view.Choreographer.getInstance().postFrameCallback(effectsFrameCallback)
    }
    private fun stopEffectsTicking() {
        if (!effectsTickScheduled) return
        effectsTickScheduled = false
        android.view.Choreographer.getInstance().removeFrameCallback(effectsFrameCallback)
    }

    // ---- rendering the engine's result JSON ----

    private fun renderResult(resultJson: String, elapsedMs: Long) {
        val result = try { JSONObject(resultJson) } catch (t: Throwable) { null }
        if (result == null) {
            showError(getString(R.string.indsin_internal_error))
            return
        }

        val fabric = result.optJSONObject("fabric")
        if (fabric == null) {
            // فشل كامل: لم تتوفر شجرة Fabric صالحة إطلاقاً بعد (لا إطار سابق سليم لعرضه).
            fabricView.setFabric(null, currentDeviceWidth, 640)
            showError(formatError(result))
            txtStats.text = getString(R.string.indsin_stats_error_only)
            return
        }

        // UI-side safety net: older/native layouts can expose the internal 1e9 "unbounded"
        // constraint as a real geometry value. Never let that sentinel reach Android Canvas; it
        // makes the preview effectively invisible and produces the h=1000000000 inspector value.
        sanitizePreviewGeometry(fabric)
        val h = fabric.optDouble("h", 640.0).toInt().coerceAtLeast(120)
        // Design canvas: a `<Screen size=…>` / `screen=` in the source may declare its own width (any device size).
        val canvasInfo = result.optJSONObject("canvas")
        val canvasW = canvasInfo?.optInt("width", currentDeviceWidth)?.takeIf { it > 0 } ?: currentDeviceWidth
        fabricView.setFabric(fabric, canvasW, h, result.optJSONArray("overlays"), canvasInfo)

        val hasSnag = result.has("snag") || result.has("error")
        if (hasSnag) showError(formatError(result)) else hideError()

        val measured = result.optInt("strandsMeasured", -1)
        val cache = result.optInt("cacheHits", -1)
        txtStats.text = if (measured >= 0) {
            getString(R.string.indsin_stats_format, measured, elapsedMs, cache)
        } else {
            getString(R.string.indsin_stats_idle)
        }
    }

    /**
     * Defensive renderer-side clamp for the native layout's unbounded sentinel. Normal large
     * pages remain untouched; only values at/above the known 1e9 sentinel are corrected.
     */
    private fun sanitizePreviewGeometry(node: JSONObject) {
        val viewport = IndsinPreviewManager.viewportHeight.coerceAtLeast(120)
        val kind = node.optString("kind", "")
        val rawH = node.optDouble("h", 0.0)
        val rawW = node.optDouble("w", 0.0)

        if (rawH >= 900_000_000.0) {
            node.put("h", if (kind == "Drawer" || kind == "Sidebar") viewport else viewport)
        }
        if (rawW >= 900_000_000.0) {
            node.put("w", currentDeviceWidth.toDouble())
        }

        val children = node.optJSONArray("children")
        if (children != null) {
            for (i in 0 until children.length()) {
                children.optJSONObject(i)?.let(::sanitizePreviewGeometry)
            }
        }
    }

    private fun formatError(result: JSONObject): String {
        val line = result.optInt("line", 0)
        val message = result.optString("error", getString(R.string.indsin_unknown_error))
        return if (line > 0) getString(R.string.indsin_error_line_format, line, message)
        else getString(R.string.indsin_error_format, message)
    }

    private fun showError(message: String) {
        txtError.text = message
        errorBanner.visibility = View.VISIBLE
    }

    private fun hideError() {
        errorBanner.visibility = View.GONE
    }

    // ---- Inspector (long-press on the canvas) ----

    private fun showInspector(node: JSONObject?) {
        if (node == null) {
            inspectorPanel.visibility = View.GONE
            return
        }
        val kind = node.optString("kind", "?")
        val name = node.optString("name", "")
        val line = node.optInt("line", 0)
        txtInspectorTitle.text = getString(R.string.indsin_inspector_title_format, kind, name, line)

        val x = node.optDouble("x", 0.0).toInt()
        val y = node.optDouble("y", 0.0).toInt()
        val w = node.optDouble("w", 0.0).toInt()
        val h = node.optDouble("h", 0.0).toInt()
        val sb = StringBuilder()
        sb.append("x: ").append(x).append("   y: ").append(y)
            .append("   w: ").append(w).append("   h: ").append(h)

        val attrs = node.optJSONObject("attrs")
        if (attrs != null) {
            val keys = attrs.keys()
            while (keys.hasNext()) {
                val key = keys.next()
                sb.append('\n').append(key).append(": ").append(attrs.optString(key))
            }
        }
        txtInspectorBody.text = sb.toString()
        inspectorPanel.visibility = View.VISIBLE
    }

    // ---- toolbar actions ----

    private fun setZoom(value: Float) {
        fabricView.zoom = value
        val pct = (fabricView.zoom * 100).toInt()
        txtZoom.text = getString(R.string.indsin_zoom_percent_format, pct)
    }

    private fun restartSession(showToast: Boolean) {
        val source = IndsinPreviewManager.lastSource
        IndsinPreviewManager.start(source, currentDeviceWidth)
        inspectorPanel.visibility = View.GONE
        fabricView.clearInspection()
        if (showToast) {
            Toast.makeText(this, getString(R.string.indsin_session_restarted_toast), Toast.LENGTH_SHORT).show()
        }
    }

    /**
     * «فتح في المتصفح»: معاينة حقيقية في متصفح الجهاز فوق جلسة المحرّك الأصلية ([IndsinLiveServer]) — لمس وإدخال وتنقّل ووسائط
     * فعلية. مشروع المحرر يُخدَم كاملاً؛ ملف خارجي (ACTION_VIEW) يُنسخ مع نصه الحالي إلى مجلد مؤقت.
     */
    private fun openInBrowser() {
        val source = IndsinPreviewManager.lastSource
        if (source.isBlank()) { Toast.makeText(this, R.string.indsin_browser_nothing, Toast.LENGTH_SHORT).show(); return }
        val dir = IndsinPreviewManager.browserProjectDir
        val page = IndsinPreviewManager.browserPage?.takeIf { dir != null && it.substringAfterLast('/') == currentPageName } ?: currentPageName
        IndsinLiveServer.openInBrowser(this, dir, page, source)
    }

    private fun showDeviceMenu(anchor: View) {
        val themedContext = ContextThemeWrapper(this, MaterialR.style.ThemeOverlay_MaterialComponents_Dark)
        val popup = PopupMenu(themedContext, anchor)
        popup.menu.add(0, BROWSER_MENU_ID, 200, getString(R.string.indsin_open_in_browser))
        popup.menu.add(0, -1, 0, getString(R.string.indsin_device_fit_screen))
        DEVICE_WIDTHS.forEachIndexed { index, width ->
            popup.menu.add(0, index, index + 1, getString(R.string.indsin_device_width_format, width))
        }
        // Default screen background (design freedom): theme default or a preset; `<Screen bg=…>` in the source still wins.
        val bgMenu = popup.menu.addSubMenu(0, BG_MENU_ID, 100, getString(R.string.indsin_background_menu))
        bgMenu.add(0, BG_MENU_ID + 1, 0, getString(R.string.indsin_background_theme))
        BACKGROUND_PRESETS.forEachIndexed { i, (nameRes, _) -> bgMenu.add(0, BG_MENU_ID + 2 + i, i + 1, getString(nameRes)) }
        popup.setOnMenuItemClickListener { item ->
            if (item.itemId == BROWSER_MENU_ID) { openInBrowser(); return@setOnMenuItemClickListener true }
            if (item.itemId > BG_MENU_ID) {
                val idx = item.itemId - BG_MENU_ID - 2
                val color = BACKGROUND_PRESETS.getOrNull(idx)?.second ?: ""
                IndsinPreviewManager.setDefaultBackground(color)
                Toast.makeText(this, getString(R.string.indsin_background_changed_toast), Toast.LENGTH_SHORT).show()
                return@setOnMenuItemClickListener true
            }
            val width = if (item.itemId == -1) fitDeviceWidth() else DEVICE_WIDTHS.getOrNull(item.itemId)
            if (width != null && width != currentDeviceWidth) {
                currentDeviceWidth = width
                btnDevice.text = getString(R.string.indsin_device_width_format, width)
                // تغيير عرض الجهاز يستلزم إعادة تخطيط (layout) كاملة من المحرّك الأصلي بعرض جديد،
                // لذا هذا الإجراء الوحيد الذي يعيد تشغيل الجلسة (ويُفقد حالة Warp) بخلاف زر "تحديث".
                restartSession(showToast = false)
                Toast.makeText(this, getString(R.string.indsin_device_changed_toast, width), Toast.LENGTH_SHORT).show()
            }
            true
        }
        popup.show()
    }
}
