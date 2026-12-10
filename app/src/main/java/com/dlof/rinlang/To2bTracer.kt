package com.dlof.rinlang

/**
 * يقرّر أيّ معاينة تُفتح بعد تشغيل ملف يستخدم to2b (مكتبة تصادم الأجسام والتباعد):
 *  - ملف to2b وحده (بلا واجهة indsin) ⇒ شاشة «to2b Live» الخاصة ([To2bPreviewActivity]).
 *  - ملف فيه واجهة indsin (أي root حقيقي، ومنه <To2bView>) ⇒ معاينة indsin نفسها، لا شاشة to2b.
 */
object To2bTracer {
    private val importRe = Regex("""@import\s+"(?:to2b|lib/to2b\.og\.rin)"""")
    private val callRe = Regex("""\btb_(?:world|scene|demo|fromJson|load)\s*\(""")

    fun usesTo2b(source: String): Boolean =
        importRe.containsMatchIn(source) && callRe.containsMatchIn(source)

    /** شاشة to2b الخاصة تُفتح فقط حين لا تكون to2b مربوطة بواجهة indsin. */
    fun shouldOpenTo2bPreview(source: String): Boolean =
        usesTo2b(source) && !IndsinViewTracer.containsView(source)

    const val BEGIN = "@@TO2B_LIVE@@"
    const val END = "@@TO2B_END@@"

    /** سطر يُلحَق بنهاية الكود في شاشة المعاينة: يطبع الصفحة كاملة (html=true) أو بياناتها فقط (لإعادة التحميل دون فقد الحالة). */
    fun epilogue(html: Boolean, title: String): String {
        val t = title.replace("\\", "\\\\").replace("\"", "\\\"")
        val body = if (html) "tb_html(nil, {title: \"$t\"})" else "tb_liveJson(nil, {title: \"$t\"})"
        return "\nprint(TB_LIVE_BEGIN + $body + TB_LIVE_END);\n"
    }

    /** يفصل مخرجات المستخدم عن حمولة المعاينة (آخر حمولة إن وُجد أكثر من واحدة). */
    fun split(output: String): Pair<String, String?> {
        val e = output.lastIndexOf(END)
        val b = if (e >= 0) output.lastIndexOf(BEGIN, e) else -1
        if (b < 0 || e < 0) return output to null
        val payload = output.substring(b + BEGIN.length, e)
        val rest = (output.substring(0, b) + output.substring(e + END.length)).trimEnd()
        return rest to payload
    }
}
