package com.dlof.rinlang

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.BackgroundColorSpan
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.text.style.UnderlineSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.EditText
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.PopupMenu
import android.widget.ScrollView
import android.widget.TextView
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * صفحة طرفية Linux المستقلة في RinStudio — بشكل طرفية Ubuntu (GNOME Terminal): شريط عنوان
 * `user@host: ~/path` بأزرار النافذة، شريط قوائم (File Edit View Search Terminal Help)، خلفية
 * aubergine، موجِّه `user@host:~/path$`، وصف مفاتيح إضافية (Esc Tab Ctrl ↑ ↓ ← → | / ~ -).
 *
 * تشغّل نفس جلسة `cli/linux` المضمَّنة ([RinNativeTerminal]) لكن بمخرجاتها الخاصة (عبر
 * [RinNativeTerminal.Sink]) فلا تختلط بطرفية المحرّر. الأوامر: `:cmd` و`$ cmd` وشيفرة Rin.
 * للراحة تُحوَّل أسماء أوامر شائعة (ls, cd, cat, cp, grep …) تلقائياً إلى `:` أو `$`.
 */
class LinuxTerminalActivity : RinBaseActivity() {

    // ---- الألوان (تُضبط من نمط الإعدادات في applyTheme) ----
    private var cBg = 0
    private var cTitle = 0
    private var cMenu = 0
    private var cFg = 0
    private var cDim = 0
    private var cUser = 0
    private var cPath = 0
    private var cClose = 0xFFE95420.toInt()       // برتقالي Ubuntu

    private fun applyTheme() {
        // bg, titlebar, menu, fg, dim, user, path
        val t: LongArray = when (LinuxTerminalPrefs.theme(this)) {
            "classic" -> longArrayOf(0xFF000000, 0xFF1C1C1C, 0xFF262626, 0xFFE5E5E5, 0xFF7F7F7F, 0xFF00FF00, 0xFF5C5CFF)
            "solarized" -> longArrayOf(0xFF002B36, 0xFF073642, 0xFF0B3C49, 0xFF93A1A1, 0xFF586E75, 0xFF859900, 0xFF268BD2)
            "dracula" -> longArrayOf(0xFF282A36, 0xFF21222C, 0xFF343746, 0xFFF8F8F2, 0xFF6272A4, 0xFF50FA7B, 0xFFBD93F9)
            else -> longArrayOf(0xFF300A24, 0xFF2B2B2B, 0xFF353535, 0xFFEEEEEC, 0xFF888A85, 0xFF8AE234, 0xFF729FCF)
        }
        cBg = t[0].toInt(); cTitle = t[1].toInt(); cMenu = t[2].toInt(); cFg = t[3].toInt()
        cDim = t[4].toInt(); cUser = t[5].toInt(); cPath = t[6].toInt()
    }

    private val user = "rin"
    private val host = "rinstudio"

    private val ui = Handler(Looper.getMainLooper())
    private val mono: Typeface = Typeface.MONOSPACE
    private var fontSp = 13f

    private lateinit var titleView: TextView
    private lateinit var scroll: ScrollView
    private lateinit var out: TextView
    private lateinit var promptView: TextView
    private lateinit var field: EditText

    private val buf = SpannableStringBuilder()
    private val pendingChunks = StringBuilder()
    private var flushPosted = false

    private val history = ArrayList<String>()
    private var historyIdx = -1
    private var ctrlSticky = false
    private var ctrlBtn: TextView? = null

    /** مسار العرض في الموجِّه (يُتتبَّع من أوامر cd؛ الجلسة نفسها لا تُخبر Kotlin بمجلدها). */
    private val home: File = File(RinEngine.currentBaseDir())
    private var cwd: File = home

    /** سؤال input() ينتظر إجابة (الخيط العامل محجوب على [answerLatch]). */
    @Volatile private var inputPrompt: String? = null
    @Volatile private var answer: String? = null
    private var answerLatch: CountDownLatch? = null
    @Volatile private var continuing = false

    private val sink = object : RinNativeTerminal.Sink {
        override fun onChunk(chunk: String) {
            synchronized(pendingChunks) { pendingChunks.append(chunk) }
            if (!flushPosted) { flushPosted = true; ui.post { flush() } }
        }

        override fun onInput(prompt: String): String? {
            val latch = CountDownLatch(1)
            answerLatch = latch
            answer = null
            ui.post {
                flush()
                inputPrompt = prompt
                append(prompt)
                refreshPrompt()
            }
            latch.await(10, TimeUnit.MINUTES)
            answerLatch = null
            return answer
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // الميزة حزمة: بلا تثبيت/تفعيل لا تُفتح الصفحة.
        if (!LinuxTerminalPack.isReady(this)) { finish(); return }
        supportActionBar?.hide()
        applyTheme()
        fontSp = LinuxTerminalPrefs.fontSp(this)
        if (LinuxTerminalPrefs.keepScreenOn(this)) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (LinuxTerminalPrefs.saveHistory(this)) history.addAll(LinuxTerminalPack.loadHistory(this))
        window.statusBarColor = cTitle
        window.navigationBarColor = cBg
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
        setContentView(buildUi())

        RinNativeTerminal.sink = sink
        refreshPrompt()
        if (LinuxTerminalPrefs.banner(this)) banner()
        startupFile()
        // زر Run في مشروع «تطبيق طرفية»: ينفّذ `panda run "<name>"` بعد انتهاء rinrc
        intent.getStringExtra(EXTRA_INITIAL_LINE)?.let { first ->
            fun tryRun(n: Int) {
                if (isFinishing) return
                if (RinNativeTerminal.isBusy() && n < 40) ui.postDelayed({ tryRun(n + 1) }, 150) else runLine(first)
            }
            ui.postDelayed({ tryRun(0) }, 400)
        }
        field.requestFocus()
        ui.postDelayed({ showKeyboard() }, 250)
    }

    override fun onDestroy() {
        if (LinuxTerminalPrefs.saveHistory(this)) LinuxTerminalPack.saveHistory(this, history)
        if (RinNativeTerminal.sink === sink) RinNativeTerminal.sink = null
        answerLatch?.countDown()
        super.onDestroy()
    }

    // ====================================================================
    //  الواجهة
    // ====================================================================

    private fun buildUi(): View {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(cBg)
            fitsSystemWindows = true
        }

        // ---- شريط العنوان (headerbar) ----
        val bar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setBackgroundColor(cTitle)
            setPadding(dp(12), 0, dp(10), 0)
            layoutDirection = View.LAYOUT_DIRECTION_LTR
        }
        titleView = TextView(this).apply {
            setTextColor(cFg)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
            setTypeface(typeface, Typeface.BOLD)
            gravity = Gravity.CENTER
            maxLines = 1
            ellipsize = android.text.TextUtils.TruncateAt.MIDDLE
            textDirection = View.TEXT_DIRECTION_LTR
        }
        bar.addView(View(this), ViewGroup.LayoutParams(dp(1), dp(1)))
        bar.addView(titleView, LinearLayout.LayoutParams(0, dp(40), 1f))
        if (LinuxTerminalPrefs.windowButtons(this)) {
            bar.addView(windowButton("–", cMenu) { moveTaskToBack(true) }, wbParams())
            bar.addView(windowButton("▢", cMenu) { toggleFont() }, wbParams())
            bar.addView(windowButton("✕", cClose) { finish() }, wbParams())
        } else {
            bar.addView(View(this), LinearLayout.LayoutParams(dp(1), dp(1)))
        }
        root.addView(bar, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))

        // ---- شريط القوائم ----
        val menu = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            setBackgroundColor(cMenu)
            setPadding(dp(4), 0, dp(4), 0)
            layoutDirection = View.LAYOUT_DIRECTION_LTR
        }
        fun menuItem(label: String, items: List<Pair<String, () -> Unit>>) {
            val t = TextView(this).apply {
                text = label
                setTextColor(cFg)
                setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
                gravity = Gravity.CENTER
                setPadding(dp(10), 0, dp(10), 0)
                isClickable = true
                setOnClickListener { v ->
                    val pm = PopupMenu(this@LinuxTerminalActivity, v)
                    items.forEachIndexed { i, (name, _) -> pm.menu.add(0, i, i, name) }
                    pm.setOnMenuItemClickListener { mi -> items[mi.itemId].second(); true }
                    pm.show()
                }
            }
            menu.addView(t, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(30)))
        }
        menuItem("File", listOf("Close Terminal" to { finish() }))
        menuItem("Edit", listOf(
            "Copy All" to { copyAll() },
            "Clear Screen" to { clearScreen() }
        ))
        menuItem("View", listOf(
            "Zoom In" to { setFont(fontSp + 1f) },
            "Zoom Out" to { setFont(fontSp - 1f) },
            "Normal Size" to { setFont(13f) }
        ))
        menuItem("Search", listOf("Find in history (:history)" to { runLine(":history") }))
        menuItem("Terminal", listOf(
            "Reset" to { resetSession() },
            "Reset and Clear" to { resetSession(); clearScreen() },
            "Set Title (:cd)" to { runLine(":pwd") }
        ))
        menuItem("Help", listOf(
            ":help" to { runLine(":help") },
            "Keys (:help keys)" to { runLine(":help keys") }
        ))
        if (LinuxTerminalPrefs.menuBar(this)) {
            root.addView(menu, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }

        // ---- الجسم: المخرجات + الموجِّه داخل نفس التمرير (كطرفية حقيقية) ----
        scroll = ScrollView(this).apply { isFillViewport = true; isVerticalScrollBarEnabled = true }
        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(8), dp(6), dp(8), dp(6))
            layoutDirection = View.LAYOUT_DIRECTION_LTR
        }
        out = TextView(this).apply {
            typeface = mono
            setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
            setTextColor(cFg)
            setTextIsSelectable(true)
            textDirection = View.TEXT_DIRECTION_LTR
            setLineSpacing(0f, 1.05f)
        }
        content.addView(out, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))

        val inputRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.TOP
            layoutDirection = View.LAYOUT_DIRECTION_LTR
        }
        promptView = TextView(this).apply {
            typeface = mono
            setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
            setTextColor(cFg)
            textDirection = View.TEXT_DIRECTION_LTR
        }
        field = EditText(this).apply {
            typeface = mono
            setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
            setTextColor(cFg)
            setHintTextColor(cDim)
            background = null
            setPadding(dp(2), 0, 0, 0)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS or
                    InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
            imeOptions = EditorInfo.IME_ACTION_SEND or EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_FLAG_NO_FULLSCREEN
            isSingleLine = true
            textDirection = View.TEXT_DIRECTION_LTR
            highlightColor = 0x55FFFFFF
            val cur = GradientDrawable().apply { setColor(cFg); setSize(dp(2), dp(16)) }
            if (android.os.Build.VERSION.SDK_INT >= 29) setTextCursorDrawable(cur)
            setOnEditorActionListener { _, _, _ -> submitLine(); true }
            setOnKeyListener { _, code, ev ->
                if (ev.action == KeyEvent.ACTION_DOWN) {
                    when {
                        code == KeyEvent.KEYCODE_ENTER -> { submitLine(); true }
                        ev.isCtrlPressed && code == KeyEvent.KEYCODE_C -> { ctrl('c'); true }
                        ev.isCtrlPressed && code == KeyEvent.KEYCODE_L -> { ctrl('l'); true }
                        ev.isCtrlPressed && code == KeyEvent.KEYCODE_U -> { ctrl('u'); true }
                        code == KeyEvent.KEYCODE_DPAD_UP -> { stepHistory(+1); true }
                        code == KeyEvent.KEYCODE_DPAD_DOWN -> { stepHistory(-1); true }
                        else -> false
                    }
                } else false
            }
        }
        inputRow.addView(promptView, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        inputRow.addView(field, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        content.addView(inputRow, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        scroll.addView(content, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        // لمس المساحة الفارغة = تركيز الحقل (كالنقر داخل طرفية حقيقية)
        out.setOnClickListener { focusField() }
        root.addView(scroll, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        // ---- صف المفاتيح الإضافية ----
        val keys = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            setPadding(dp(4), dp(3), dp(4), dp(3))
            layoutDirection = View.LAYOUT_DIRECTION_LTR
        }
        fun key(label: String, action: () -> Unit): TextView = TextView(this).apply {
            text = label
            typeface = mono
            setTextColor(cFg)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
            gravity = Gravity.CENTER
            minWidth = dp(44)
            setPadding(dp(8), 0, dp(8), 0)
            background = GradientDrawable().apply { setColor(cMenu); cornerRadius = dp(5).toFloat() }
            isClickable = true
            isFocusable = false     // لا يسرق التركيز فتبقى لوحة المفاتيح
            setOnClickListener {
                if (LinuxTerminalPrefs.haptic(this@LinuxTerminalActivity)) performHapticFeedback(android.view.HapticFeedbackConstants.KEYBOARD_TAP)
                action()
            }
            keys.addView(this, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(34)).apply { marginEnd = dp(4) })
        }
        key("ESC") { field.setText(""); setCtrl(false) }
        key("TAB") { complete() }
        ctrlBtn = key("CTRL") { setCtrl(!ctrlSticky) }
        key("↑") { stepHistory(+1) }
        key("↓") { stepHistory(-1) }
        key("←") { field.setSelection((field.selectionStart - 1).coerceAtLeast(0)) }
        key("→") { field.setSelection((field.selectionStart + 1).coerceAtMost(field.length())) }
        for (c in listOf("|", "/", "~", "-", ":", "$", "*", ".")) key(c) { typeKey(c) }
        val keysScroll = HorizontalScrollView(this).apply {
            isHorizontalScrollBarEnabled = false
            setBackgroundColor(cTitle)
            addView(keys)
        }
        if (LinuxTerminalPrefs.extraKeys(this)) {
            root.addView(keysScroll, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
        return root
    }

    private fun windowButton(glyph: String, bg: Int, action: () -> Unit): TextView = TextView(this).apply {
        text = glyph
        setTextColor(cFg)
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
        gravity = Gravity.CENTER
        background = GradientDrawable().apply { shape = GradientDrawable.OVAL; setColor(bg) }
        isClickable = true
        setOnClickListener { action() }
    }

    private fun wbParams() = LinearLayout.LayoutParams(dp(24), dp(24)).apply { marginStart = dp(8) }

    // ====================================================================
    //  الموجِّه والمخرجات
    // ====================================================================

    private fun displayPath(): String {
        val p = try { cwd.canonicalPath } catch (_: Throwable) { cwd.path }
        val h = try { home.canonicalPath } catch (_: Throwable) { home.path }
        return when {
            p == h -> "~"
            p.startsWith("$h/") -> "~" + p.substring(h.length)
            else -> p
        }
    }

    private fun promptSpan(): SpannableStringBuilder = SpannableStringBuilder().apply {
        fun part(t: String, color: Int, bold: Boolean) {
            val s = length
            append(t)
            setSpan(ForegroundColorSpan(color), s, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (bold) setSpan(StyleSpan(Typeface.BOLD), s, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        when (LinuxTerminalPrefs.prompt(this@LinuxTerminalActivity)) {
            "minimal" -> part("$ ", cUser, true)
            "short" -> { part(displayPath(), cPath, true); part(" $ ", cFg, false) }
            else -> {
                part("$user@$host", cUser, true)
                part(":", cFg, false)
                part(displayPath(), cPath, true)
                part("$ ", cFg, false)
            }
        }
    }

    private fun refreshPrompt() {
        titleView.text = "$user@$host: ${displayPath()}"
        promptView.text = when {
            inputPrompt != null -> ""                                  // السؤال مكتوب في المخرجات
            continuing -> SpannableStringBuilder("> ").also {
                it.setSpan(ForegroundColorSpan(0xFFFCE94F.toInt()), 0, 1, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            }
            else -> promptSpan()
        }
    }

    private fun banner() {
        val en = !java.util.Locale.getDefault().language.startsWith("ar")
        append(
            "\u001b[1;32mRin Linux Terminal\u001b[0m  ·  cli/linux  ·  RinStudio\n" +
            (if (en) "Persistent session: let/fun/class survive between commands.\n"
             else "جلسة دائمة الحالة: let/fun/class تبقى بين الأوامر.\n") +
            "\u001b[90m:help  ·  \$ cmd  ·  ls cd cat cp grep …  ·  Ctrl-C  Ctrl-L\u001b[0m\n\n"
        )
        val motd = LinuxTerminalPack.motd(this)
        if (motd.isNotEmpty()) append("\u001b[90m$motd\u001b[0m\n\n")
        if (!RinNativeTerminal.isAvailable()) {
            append("\u001b[31m" + getString(R.string.terminal_native_unavailable) + "\u001b[0m\n")
        }
    }

    /** يشغّل أسطر `rinrc` من الحزمة بصمت، سطراً بعد سطر، قبل أن يبدأ المستخدم. */
    private fun startupFile() {
        if (!LinuxTerminalPrefs.runRc(this) || !RinNativeTerminal.isAvailable()) return
        val lines = LinuxTerminalPack.rcLines(this)
        if (lines.isEmpty()) return
        fun step(i: Int) {
            if (i >= lines.size || isFinishing) return
            val ok = RinNativeTerminal.submitWithStatus(translate(lines[i])) { _ -> flush(); step(i + 1) }
            if (!ok) ui.postDelayed({ step(i) }, 150)
        }
        step(0)
    }

    private fun flush() {
        flushPosted = false
        val s: String
        synchronized(pendingChunks) { s = pendingChunks.toString(); pendingChunks.setLength(0) }
        if (s.isNotEmpty()) append(s)
    }

    /** يضيف نصاً (بأكواد ANSI) إلى الشاشة. على الخيط الرئيسي فقط. */
    private fun append(raw: String) {
        val text = raw.replace("\r\n", "\n").replace("\r", "")
        for (run in RinAnsi.parse(text)) {
            val start = buf.length
            buf.append(run.text)
            val end = buf.length
            if (end == start) continue
            run.fg?.let { buf.setSpan(ForegroundColorSpan(it), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE) }
            run.bg?.let { buf.setSpan(BackgroundColorSpan(it), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE) }
            if (run.bold) buf.setSpan(StyleSpan(Typeface.BOLD), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.italic) buf.setSpan(StyleSpan(Typeface.ITALIC), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.underline) buf.setSpan(UnderlineSpan(), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        if (buf.length > MAX_CHARS) {
            val cut = buf.indexOf('\n', buf.length - MAX_CHARS / 2).let { if (it < 0) buf.length - MAX_CHARS / 2 else it + 1 }
            buf.delete(0, cut)
        }
        out.text = buf
        scroll.post { scroll.fullScroll(View.FOCUS_DOWN) }
    }

    private fun echoCommand(line: String) {
        // يُكتب الموجِّه + السطر كما في الطرفية الحقيقية
        val start = buf.length
        val pr = if (inputPrompt != null) SpannableStringBuilder() else (if (continuing) SpannableStringBuilder("> ") else promptSpan())
        buf.append(pr).append(line).append('\n')
        if (buf.length > start) out.text = buf
        scroll.post { scroll.fullScroll(View.FOCUS_DOWN) }
    }

    // ====================================================================
    //  الإدخال
    // ====================================================================

    private fun submitLine() {
        val line = field.text.toString()
        field.setText("")
        historyIdx = -1
        setCtrl(false)

        // جواب input() معلّق
        val latch = answerLatch
        if (latch != null && inputPrompt != null) {
            echoCommand(line)
            answer = line
            inputPrompt = null
            refreshPrompt()
            latch.countDown()
            return
        }
        if (line.isBlank() && !continuing) { echoCommand(""); return }
        runLine(line, echo = true)
    }

    /** ينفّذ [line] كما لو كتبها المستخدم. */
    private fun runLine(line: String, echo: Boolean = true) {
        if (RinNativeTerminal.isBusy()) {
            append("\u001b[31m" + getString(R.string.terminal_native_busy) + "\u001b[0m\n")
            return
        }
        if (echo) echoCommand(line)

        if (!continuing) {
            val t = line.trim()
            if (t.isNotEmpty() && (history.isEmpty() || history.last() != t)) history.add(t)
            when (t) {
                "clear", "cls", ":clear" -> { clearScreen(); return }
                "reset" -> { resetSession(); return }
                "exit", "logout", ":exit", ":quit", "quit" -> { finish(); return }
            }
            trackCd(t)
            // Panda rin: panda list | panda run <name> [args] — تطبيقات الطرفية
            val pandaPlan = PandaTerminalApps.plan(this, t, cwd)
            if (pandaPlan != null) { runPandaPlan(pandaPlan); return }
        }
        val toSend = if (continuing) line else translate(line)

        if (!RinNativeTerminal.isAvailable()) {
            append("\u001b[31m" + getString(R.string.terminal_native_unavailable) + "\u001b[0m\n")
            return
        }
        RinNativeTerminal.columns = measureColumns()
        val ok = RinNativeTerminal.submitWithStatus(toSend) { status ->
            // 2 = أمر ناقص (قوس/نص مفتوح) → موجِّه المتابعة
            continuing = status == 2
            if (status == 3) { finish(); return@submitWithStatus }
            flush()
            refreshPrompt()
        }
        if (!ok) append("\u001b[31m" + getString(R.string.terminal_native_busy) + "\u001b[0m\n")
    }

    /** ينفّذ خطة [PandaTerminalApps]: رسالة تُعرَض، أو أسطر تُرسَل للجلسة بالتتابع (cd ← تمهيد ← تشغيل ← عودة). */
    private fun runPandaPlan(plan: PandaTerminalApps.Plan) {
        when (plan) {
            is PandaTerminalApps.Plan.Message -> {
                append((if (plan.error) "\u001b[31m" else "") + plan.text + (if (plan.error) "\u001b[0m" else "") + "\n")
                refreshPrompt()
            }
            is PandaTerminalApps.Plan.Lines -> {
                if (!RinNativeTerminal.isAvailable()) {
                    append("\u001b[31m" + getString(R.string.terminal_native_unavailable) + "\u001b[0m\n")
                    return
                }
                RinNativeTerminal.columns = measureColumns()
                fun step(i: Int) {
                    if (i >= plan.lines.size || isFinishing) { flush(); refreshPrompt(); return }
                    val ok = RinNativeTerminal.submitWithStatus(plan.lines[i]) { status ->
                        flush()
                        if (status == 3) { finish(); return@submitWithStatus }
                        step(i + 1)
                    }
                    if (!ok) ui.postDelayed({ step(i) }, 150)
                }
                step(0)
            }
        }
    }

    /** أسماء أوامر لينكس الشائعة ← أوامر الجلسة (`:` أو `$`) كي تعمل كما يتوقع من يعرف bash. */
    private fun translate(line: String): String {
        if (!LinuxTerminalPrefs.translate(this)) return line
        val t = line.trim()
        if (t.isEmpty() || t.startsWith(":") || t.startsWith("$") || t.startsWith("!")) return line
        val parts = t.split(Regex("\\s+"), limit = 2)
        val cmd = parts[0]
        val rest = parts.getOrNull(1).orEmpty()
        if (rest.startsWith("=") || rest.startsWith("(")) return line      // شيفرة Rin: ls = 5
        return when (cmd) {
            "ls", "cd", "pwd", "tree", "history", "help" -> ":$t"
            "cat", "cp", "mv", "rm", "mkdir", "rmdir", "touch", "grep", "find", "head", "tail", "wc",
            "seq", "sha256", "md5sum", "sort", "uniq", "diff", "stat", "du", "basename", "dirname" -> "$ $t"
            else -> line
        }
    }

    /** يتتبّع cd لعرض المسار في الموجِّه وعنوان النافذة. */
    private fun trackCd(t: String) {
        val m = Regex("^(?::|\\$\\s*)?cd(?:\\s+(.*))?$").matchEntire(t) ?: return
        val arg = m.groupValues[1].trim().trim('"', '\'')
        val target = when {
            arg.isEmpty() || arg == "~" -> home
            arg.startsWith("~/") -> File(home, arg.substring(2))
            arg.startsWith("/") -> File(arg)
            else -> File(cwd, arg)
        }
        val canon = try { target.canonicalFile } catch (_: Throwable) { target }
        if (canon.isDirectory) { cwd = canon; refreshPrompt() }
    }

    private fun clearScreen() {
        buf.clear(); buf.clearSpans()
        out.text = buf
    }

    private fun resetSession() {
        if (RinNativeTerminal.isBusy()) {
            append("\u001b[31m" + getString(R.string.terminal_native_busy) + "\u001b[0m\n")
            return
        }
        RinNativeTerminal.reset()
        continuing = false
        cwd = home
        refreshPrompt()
        append("\u001b[90msession reset\u001b[0m\n")
    }

    private fun copyAll() {
        val cm = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
        cm.setPrimaryClip(ClipData.newPlainText("terminal", buf.toString()))
        append("\u001b[90mcopied\u001b[0m\n")
    }

    // ---- مفاتيح ----

    private fun typeKey(c: String) {
        val s = field.selectionStart.coerceAtLeast(0)
        field.text.insert(s, c)
    }

    private fun setCtrl(on: Boolean) {
        ctrlSticky = on
        ctrlBtn?.background = GradientDrawable().apply {
            setColor(if (on) cClose else cMenu); cornerRadius = dp(5).toFloat()
        }
    }

    /** اختصارات Ctrl: C إلغاء الأمر الناقص/السطر، L مسح الشاشة، U مسح السطر. */
    private fun ctrl(k: Char) {
        when (k) {
            'c' -> {
                if (answerLatch != null && inputPrompt != null) {
                    echoCommand("^C"); answer = null; inputPrompt = null; answerLatch?.countDown()
                } else if (continuing) {
                    RinNativeTerminal.cancelPending(); continuing = false; echoCommand("^C")
                } else if (RinNativeTerminal.isBusy()) {
                    append("\u001b[31m" + getString(R.string.terminal_native_busy) + "\u001b[0m\n")
                } else { echoCommand(field.text.toString() + "^C") }
                field.setText("")
                refreshPrompt()
            }
            'l' -> clearScreen()
            'u' -> field.setText("")
        }
    }

    private fun stepHistory(dir: Int) {
        if (history.isEmpty()) return
        historyIdx = (historyIdx + dir).coerceIn(-1, history.size - 1)
        val t = if (historyIdx < 0) "" else history[history.size - 1 - historyIdx]
        field.setText(t)
        field.setSelection(t.length)
    }

    /** Tab: إكمال اسم ملف من المجلد الحالي لآخر كلمة. */
    private fun complete() {
        if (ctrlSticky) { setCtrl(false); return }
        if (!LinuxTerminalPrefs.tabComplete(this)) { typeKey("  "); return }
        val text = field.text.toString()
        val cut = text.lastIndexOf(' ') + 1
        val word = text.substring(cut)
        val slash = word.lastIndexOf('/')
        val dirPart = if (slash >= 0) word.substring(0, slash + 1) else ""
        val namePart = word.substring(slash + 1)
        val dir = when {
            dirPart.isEmpty() -> cwd
            dirPart.startsWith("~/") -> File(home, dirPart.substring(2))
            dirPart.startsWith("/") -> File(dirPart)
            else -> File(cwd, dirPart)
        }
        val hits = (dir.list() ?: return).filter { it.startsWith(namePart) }.sorted()
        when {
            hits.isEmpty() -> return
            hits.size == 1 -> {
                val full = File(dir, hits[0])
                val r = text.substring(0, cut) + dirPart + hits[0] + if (full.isDirectory) "/" else " "
                field.setText(r); field.setSelection(r.length)
            }
            else -> {
                val common = hits.reduce { a, b -> a.commonPrefixWith(b) }
                if (common.length > namePart.length) {
                    val r = text.substring(0, cut) + dirPart + common
                    field.setText(r); field.setSelection(r.length)
                } else {
                    echoCommand(text)
                    append(hits.joinToString("  ") { if (File(dir, it).isDirectory) "\u001b[1;34m$it/\u001b[0m" else it } + "\n")
                }
            }
        }
    }

    // ---- متفرقات ----

    private fun toggleFont() = setFont(if (fontSp >= 16f) 13f else fontSp + 1f)

    private fun setFont(sp: Float) {
        fontSp = sp.coerceIn(8f, 24f)
        out.setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
        promptView.setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
        field.setTextSize(TypedValue.COMPLEX_UNIT_SP, fontSp)
    }

    private fun measureColumns(): Int {
        val usable = out.width - out.paddingLeft - out.paddingRight
        val cell = out.paint.measureText("M")
        return if (usable > 0 && cell > 0f) (usable / cell).toInt().coerceIn(20, 200) else 0
    }

    private fun focusField() { field.requestFocus(); showKeyboard() }

    private fun showKeyboard() {
        (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager)
            .showSoftInput(field, InputMethodManager.SHOW_IMPLICIT)
    }

    private fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()

    companion object {
        private const val MAX_CHARS = 200_000

        /** سطر يُنفَّذ تلقائياً عند فتح الشاشة (زر Run لمشروع «تطبيق طرفية»). */
        const val EXTRA_INITIAL_LINE = "extra_initial_line"

        fun open(context: Context) {
            context.startActivity(Intent(context, LinuxTerminalActivity::class.java))
        }
    }
}
