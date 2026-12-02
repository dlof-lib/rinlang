package com.dlof.rinlang

/**
 * يحوّل [RinDiagnostic] المهيكل إلى "بطاقة Rin" — نفس الشكل الذي يرسمه المحرّك الأصلي
 * (`rin::diag::renderRich` في diagnostics/diagnostic_renderer.cpp) كي يرى المستخدم الرسالة نفسها في
 * الطرفية وفي التطبيق:
 *
 * ```
 * ╭─ ✖ error[E0001] · Undefined variable
 * │  undefined variable `x`
 * │
 * │  → main.rin:2:7
 * │
 * │    1 ┃ let a = 1;
 * │  ▸ 2 ┃ print x + a;
 * │      ┃       ━ not found in this scope
 * │    3 ┃ print 2;
 * │
 * │  ◆ reason        no variable named `x` exists in this scope
 * │  ✦ help          declare it first
 * ╰─ E0001  ·  name
 * ```
 *
 * اتفاقيات الأعمدة مطابقة لِـ `rin::diag::SourceLocation`: الأعمدة تبدأ من 1 وهي **بايتات UTF-8** (هكذا
 * يحسبها الـ Lexer)، والنهاية حصرية. لذلك نحوّل البايت إلى حرف قبل رسم السهم، وإلا انزاح السهم تحت أي
 * سطر فيه عربي. المدى متعدد الأسطر يُرسَم له سهم عند نقطة البداية حتى نهاية السطر.
 *
 * كود Kotlin صرف بلا اعتماد على Android، فيُختبر على JVM مباشرة.
 */
object RinDiagnosticRenderer {

    private const val TAB_WIDTH = 4
    private const val RAIL = "│"

    /** سطر واحد مناسب لشريط الحالة أو السجلات: `main.rin:3:7: error[E0001]: message`. */
    fun renderShort(d: RinDiagnostic): String {
        val location = if (d.line > 0) "${d.file}:${d.line}:${maxOf(d.column, 1)}: " else ""
        return location + headline(d)
    }

    /**
     * البطاقة الكاملة. [source] اختياري: إن مُرِّر وكان [RinDiagnostic.line] ضمن نطاقه يُعرض مقطع
     * المصدر مع السهم، وإلا يُكتفى بالترويسة والموقع والأقسام. [contextLines] عدد الأسطر المعروضة قبل
     * وبعد سطر الخطأ.
     */
    fun render(d: RinDiagnostic, source: String?, contextLines: Int = 1): String =
        card(d, source, contextLines, withFields = true)

    /**
     * الترويسة + الموقع + مقطع المصدر مع السهم فقط، بدون الأقسام النصية (reason/help/...) ولا التذييل.
     * يُستخدم حين تعرض الواجهة تلك الحقول بنفسها بتسميات مترجمة (مثل نافذة التفاصيل).
     */
    fun renderSnippet(d: RinDiagnostic, source: String?, contextLines: Int = 1): String =
        card(d, source, contextLines, withFields = false)

    /**
     * المصدر الصالح لمقطع التشخيص: البرنامج الرئيسي يُمرَّر للمحرّك باسم `<input>`؛ أما أخطاء الملفات
     * المستوردة فأسماؤها مسارات حقيقية، وعرض سطرها من المصدر الرئيسي سيُظهر كوداً خاطئاً — فنُرجع null.
     */
    fun snippetSource(d: RinDiagnostic, mainSource: String): String? =
        if (d.file == "<input>") mainSource else null

    // ---- internals -------------------------------------------------------------------------

    private class Row(val glyph: String, val label: String, val value: String)

    private fun card(d: RinDiagnostic, source: String?, contextLines: Int, withFields: Boolean): String {
        val ctx = contextLines.coerceAtLeast(0)
        val srcLines: List<String> = source?.lines() ?: emptyList()
        val hasSnippet = source != null && d.line >= 1 && d.line <= srcLines.size
        val sb = StringBuilder()

        sb.append("╭─ ").append(headlineGlyph(d)).append(' ').append(d.severity).append(codeTag(d))
            .append(" · ").append(titleOf(d)).append('\n')
        for (ln in d.message.lines()) sb.append(RAIL).append("  ").append(ln).append('\n')

        val cps: IntArray = if (hasSnippet) srcLines[d.line - 1].codePoints().toArray() else IntArray(0)
        val range = if (hasSnippet) markRange(d, cps) else 0 to 0

        if (d.line > 0) {
            val col = if (hasSnippet) range.first + 1 else maxOf(d.column, 1)
            sb.append(RAIL).append('\n')
            sb.append(RAIL).append("  → ").append(d.file).append(':').append(d.line).append(':').append(col).append('\n')
        }

        if (hasSnippet) {
            val first = maxOf(1, d.line - ctx)
            val last = minOf(srcLines.size, d.line + ctx)
            val width = last.toString().length
            sb.append(RAIL).append('\n')
            for (n in first..last) {
                val isMain = n == d.line
                val text = expandTabs(srcLines[n - 1].codePoints().toArray()).trimEnd()
                sb.append(RAIL).append("  ").append(if (isMain) "▸" else " ").append(' ')
                    .append(n.toString().padStart(width)).append(" ┃")
                if (text.isNotEmpty()) sb.append(' ').append(text)
                sb.append('\n')
                if (isMain) {
                    val offset = displayWidth(cps, 0, range.first)
                    val rawWidth = maxOf(1, displayWidth(cps, range.first, range.second))
                    val remaining = displayWidth(cps, 0, cps.size) - offset
                    val marks = minOf(rawWidth, maxOf(1, remaining))
                    sb.append(RAIL).append("    ").append(" ".repeat(width)).append(" ┃ ")
                        .append(" ".repeat(offset)).append("━".repeat(marks))
                    val label = labelOf(d)
                    if (label.isNotEmpty()) sb.append(' ').append(label)
                    sb.append('\n')
                }
            }
        }

        if (!withFields) return sb.toString().trimEnd()

        val rows = ArrayList<Row>()
        d.reason?.takeIf { it.isNotBlank() }?.let { rows += Row("◆", "reason", it) }
        d.expected?.takeIf { it.isNotBlank() }?.let { rows += Row("◆", "expected", it) }
        d.found?.takeIf { it.isNotBlank() }?.let { rows += Row("◆", "found", it) }
        d.causedBy.forEach { rows += Row("◇", "caused by", it) }
        d.notes.forEach { rows += Row("◇", "note", it) }
        if (d.suggestions.isNotEmpty()) {
            rows += Row("?", "did you mean", d.suggestions.joinToString("  ·  ") { "`$it`" })
        }
        if (d.causes.isNotEmpty()) {
            rows += Row("◇", "common causes", d.causes.take(3).joinToString("\n") { "· $it" })
        }
        d.hints.forEach {
            // "did you mean `x`?" مكرَّرة مع قسم الاقتراحات: لا حاجة لتكرارها.
            if (d.suggestions.isNotEmpty() && it.startsWith("did you mean")) return@forEach
            rows += Row("✦", "help", it)
        }
        if (d.hints.isEmpty() && d.fixes.isNotEmpty()) rows += Row("✦", "help", d.fixes.first())
        val labelWidth = rows.maxOfOrNull { it.label.length } ?: 0
        if (rows.isNotEmpty()) sb.append(RAIL).append('\n')
        for (r in rows) {
            val valueLines = r.value.trim().lines()
            valueLines.forEachIndexed { i, vl ->
                sb.append(RAIL).append("  ")
                if (i == 0) {
                    sb.append(r.glyph).append(' ').append(r.label.padEnd(labelWidth)).append("  ").append(vl)
                } else {
                    sb.append("  ").append(" ".repeat(labelWidth)).append("  ").append(vl)
                }
                sb.append('\n')
            }
        }

        sb.append("╰─ ").append(d.code.ifEmpty { "—" })
        if (d.category.isNotEmpty()) sb.append("  ·  ").append(d.category)
        return sb.toString()
    }

    private fun headlineGlyph(d: RinDiagnostic): String = when (d.severity) {
        "warning" -> "⚠"
        "note" -> "ℹ"
        "help" -> "✦"
        else -> "✖"
    }

    private fun codeTag(d: RinDiagnostic): String = if (d.code.isNotEmpty()) "[${d.code}]" else ""

    private fun headline(d: RinDiagnostic): String = "${d.severity}${codeTag(d)}: ${d.message}"

    /** عنوان بشري للنوع: من المحرّك إن وُجد، وإلا يُشتقّ من اسم الكود ("UndefinedVariable" → "Undefined variable"). */
    private fun titleOf(d: RinDiagnostic): String {
        if (d.title.isNotEmpty()) return d.title
        if (d.codeName.isEmpty()) return d.severity
        val spaced = d.codeName.replace(Regex("(?<=[a-z0-9])(?=[A-Z])"), " ")
        return spaced.lowercase().replaceFirstChar { it.uppercase() }
    }

    /** نص قصير بجانب السهم: الصريح من المحرّك، وإلا "expected X, found Y"، وإلا تسمية افتراضية للكود الشائع. */
    private fun labelOf(d: RinDiagnostic): String {
        d.label?.takeIf { it.isNotBlank() }?.let { return it }
        if (d.expected != null && d.found != null) return "expected ${d.expected}, found ${d.found}"
        return when (d.code) {
            "E0001" -> "not found in this scope"
            "E0006" -> "not a function"
            "E0017" -> "no such property"
            "E0021" -> "index out of range"
            "E0043" -> "frozen (stone) — cannot change"
            "W0001" -> "never used"
            else -> ""
        }
    }

    /**
     * مدى السهم كفهارس نقاط ترميز [من، إلى). أخطاء وقت التشغيل تأتي بسطر فقط (عمود 1)، فنحسّن الموضع:
     * اسم بين `` في الرسالة يُعثر عليه ككلمة كاملة في السطر، وإلا نُظلّل العبارة كلها. أما المواقع
     * الدقيقة القادمة من الـ Lexer/Parser فتُحوَّل من بايتات إلى حروف كما هي.
     */
    private fun markRange(d: RinDiagnostic, cps: IntArray): Pair<Int, Int> {
        val isPoint = d.column <= 1 && (d.endLine != d.line || d.endColumn - d.column <= 1)
        if (isPoint && cps.isNotEmpty()) {
            val line = String(cps, 0, cps.size)
            focusOf(d.message)?.let { focus ->
                var from = 0
                while (true) {
                    val at = line.indexOf(focus, from)
                    if (at < 0) break
                    val end = at + focus.length
                    val leftOk = at == 0 || !isWordChar(line[at - 1]) || !isWordChar(focus.first())
                    val rightOk = end >= line.length || !isWordChar(line[end]) || !isWordChar(focus.last())
                    if (leftOk && rightOk) {
                        val s = line.codePointCount(0, at)
                        return s to s + line.codePointCount(at, end)
                    }
                    from = at + 1
                }
            }
            val firstIdx = cps.indexOfFirst { it != ' '.code && it != '\t'.code }
            val lastIdx = cps.indexOfLast { it != ' '.code && it != '\t'.code }
            if (firstIdx >= 0) return firstIdx to lastIdx + 1
        }
        val start = cpIndexOfByteColumn(cps, d.column)
        val end = if (d.endLine == d.line) cpIndexOfByteColumn(cps, d.endColumn) else cps.size
        return start to maxOf(end, start)
    }

    private fun focusOf(message: String): String? {
        val a = message.indexOf('`')
        if (a < 0) return null
        val b = message.indexOf('`', a + 1)
        if (b < 0 || b == a + 1) return null
        val f = message.substring(a + 1, b)
        return if (f.length > 48 || f.any { it == ' ' || it == '\t' }) null else f
    }

    private fun isWordChar(c: Char): Boolean = c.isLetterOrDigit() || c == '_' || c.code >= 0x80

    private fun utf8Len(cp: Int): Int = when {
        cp < 0x80 -> 1
        cp < 0x800 -> 2
        cp < 0x10000 -> 3
        else -> 4
    }

    /** يحوّل عموداً بالبايتات (1-indexed) إلى فهرس نقطة ترميز (0-indexed) داخل السطر. */
    private fun cpIndexOfByteColumn(cps: IntArray, byteCol: Int): Int {
        val target = maxOf(byteCol, 1) - 1
        var bytes = 0
        for (i in cps.indices) {
            if (bytes >= target) return i
            bytes += utf8Len(cps[i])
        }
        return cps.size
    }

    private fun cellWidth(cp: Int): Int = when {
        (cp in 0x0300..0x036F) || (cp in 0x064B..0x065F) || cp == 0x0670 ||
            (cp in 0x06D6..0x06DC) || (cp in 0x06DF..0x06E4) || (cp in 0x200B..0x200F) ||
            (cp in 0x202A..0x202E) || (cp in 0x2066..0x2069) || (cp in 0xFE00..0xFE0F) || cp == 0xFEFF -> 0
        (cp in 0x1100..0x115F) || (cp in 0x2E80..0xA4CF) || (cp in 0xAC00..0xD7A3) ||
            (cp in 0xF900..0xFAFF) || (cp in 0xFE30..0xFE6F) || (cp in 0xFF00..0xFF60) ||
            (cp in 0xFFE0..0xFFE6) || (cp in 0x1F300..0x1F64F) || (cp in 0x1F900..0x1F9FF) ||
            (cp in 0x20000..0x3FFFD) -> 2
        else -> 1
    }

    /** عرض الحروف [from, to) بالخانات، مع توسيع Tab إلى أقرب نقطة توقّف (مثل المحرّك الأصلي). */
    private fun displayWidth(cps: IntArray, from: Int, to: Int): Int {
        var col = 0
        var startCol = 0
        for (i in 0 until minOf(to, cps.size)) {
            if (i == from) startCol = col
            col += if (cps[i] == '\t'.code) TAB_WIDTH - (col % TAB_WIDTH) else cellWidth(cps[i])
        }
        if (from >= minOf(to, cps.size)) startCol = col
        return col - startCol
    }

    private fun expandTabs(cps: IntArray): String {
        val sb = StringBuilder()
        var col = 0
        for (cp in cps) {
            if (cp == '\t'.code) {
                val w = TAB_WIDTH - (col % TAB_WIDTH)
                sb.append(" ".repeat(w)); col += w
            } else {
                sb.appendCodePoint(cp); col += cellWidth(cp)
            }
        }
        return sb.toString()
    }
}
