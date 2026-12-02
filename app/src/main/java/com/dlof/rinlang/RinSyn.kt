package com.dlof.rinlang

/**
 * RinSyn — محرّك التلوين والرموز الرسمي لـ Rin (C++ عبر JNI). كل الأعمدة UTF-16 (تناسب Editable/Spannable مباشرة).
 *
 *   val doc = RinSyn(legacy = true)          // legacy=true: أنواع 0..47 فقط → colorForKind الحالي في RinCodeEditorView يعمل دون تعديل
 *   doc.setText(editable.toString())
 *   doc.spans(firstLine, lastLine).forEach { s -> apply color for s.kind on (line, startCol..endCol) }
 *   // عند الكتابة (TextWatcher): doc.applyEdit(startLine, startCol, endLine, endCol, newText) ← تزايدي
 */
class RinSyn(flags: Int = 0) : AutoCloseable {
    constructor(legacy: Boolean, semantic: Boolean = true, bracketColors: Boolean = true) :
        this((if (legacy) LEGACY_KINDS else 0) or (if (semantic) 0 else NO_SEMANTIC) or (if (bracketColors) 0 else NO_BRACKET_COL))

    data class Span(val line: Int, val startCol: Int, val endCol: Int, val kind: Int, val mods: Int)
    data class Match(val line: Int, val col: Int, val line0: Int, val col0: Int, val opening: Boolean)
    data class Fold(val startLine: Int, val endLine: Int, val kind: Int)

    private var h: Long = nativeCreate(flags)

    fun setText(text: String) = nativeSetText(h, text)
    /** يستبدل [(sl,sc) → (el,ec)] بـ text (أعمدة UTF-16). */
    fun applyEdit(sl: Int, sc: Int, el: Int, ec: Int, text: String) = nativeApplyEdit(h, sl, sc, el, ec, text)
    val lineCount: Int get() = nativeLineCount(h)
    val isIndsin: Boolean get() = nativeIsIndsin(h)

    fun spans(firstLine: Int = 0, lastLine: Int = -1): List<Span> {
        val a = nativeSpans(h, firstLine, lastLine)
        return List(a.size / 5) { i -> Span(a[i * 5], a[i * 5 + 1], a[i * 5 + 2], a[i * 5 + 3], a[i * 5 + 4]) }
    }
    /** مصفوفة {line,start,end,kind,mods}* مسطّحة بلا تخصيص كائنات — للمسار الساخن أثناء الرسم. */
    fun spansRaw(firstLine: Int = 0, lastLine: Int = -1): IntArray = nativeSpans(h, firstLine, lastLine)
    fun lspTokens(): IntArray = nativeLspTokens(h)
    fun matchBracket(line: Int, col: Int): Match? {
        val a = nativeMatchBracket(h, line, col); return if (a.size < 5) null else Match(a[0], a[1], a[2], a[3], a[4] == 1)
    }
    fun folds(): List<Fold> { val a = nativeFolds(h); return List(a.size / 3) { Fold(a[it * 3], a[it * 3 + 1], a[it * 3 + 2]) } }
    /** JSON: [{name,detail,kind,line,col,endCol,startLine,endLine,parent,depth}] */
    fun symbolsJson(): String = nativeSymbolsJson(h)
    /** JSON: [{line,col,endLine,endCol,severity(0=error..),code,message}] */
    fun diagnosticsJson(): String = nativeDiagnosticsJson(h)

    override fun close() { if (h != 0L) { nativeDestroy(h); h = 0 } }
    protected fun finalize() { close() }

    companion object {
        const val LEGACY_KINDS = 1; const val NO_SEMANTIC = 2; const val NO_BRACKET_COL = 4
        const val LANG_RIN = 16; const val LANG_INDSIN = 32
        init { System.loadLibrary("rinengine") }   // نفس المكتبة التي تحمّلها RinNativeEditor (يُترجَم rinsyn_jni.cpp ضمنها)
        @JvmStatic fun version(): String = nativeVersion()
        @JvmStatic fun kindName(k: Int): String = nativeKindName(k)

        @JvmStatic private external fun nativeCreate(flags: Int): Long
        @JvmStatic private external fun nativeDestroy(h: Long)
        @JvmStatic private external fun nativeSetText(h: Long, t: String)
        @JvmStatic private external fun nativeApplyEdit(h: Long, sl: Int, sc: Int, el: Int, ec: Int, t: String)
        @JvmStatic private external fun nativeLineCount(h: Long): Int
        @JvmStatic private external fun nativeIsIndsin(h: Long): Boolean
        @JvmStatic private external fun nativeSpans(h: Long, first: Int, last: Int): IntArray
        @JvmStatic private external fun nativeLspTokens(h: Long): IntArray
        @JvmStatic private external fun nativeMatchBracket(h: Long, line: Int, col: Int): IntArray
        @JvmStatic private external fun nativeSymbolsJson(h: Long): String
        @JvmStatic private external fun nativeDiagnosticsJson(h: Long): String
        @JvmStatic private external fun nativeFolds(h: Long): IntArray
        @JvmStatic private external fun nativeVersion(): String
        @JvmStatic private external fun nativeKindName(k: Int): String
    }
}
