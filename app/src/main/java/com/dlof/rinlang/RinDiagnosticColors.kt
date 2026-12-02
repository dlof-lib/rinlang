package com.dlof.rinlang

/**
 * تلوين بطاقة Rin (ناتج [RinDiagnosticRenderer]) — منطق صرف بلا Android فيُختبر على JVM.
 * يحدّد مقاطع [Span] (بداية/نهاية/لون/عريض) فوق النص؛ والتحويل إلى SpannableString في [RinDiagnosticSpannable].
 *
 * الألوان: الخطأ أحمر، التحذير أصفر، الملاحظة سماوي، المساعدة أخضر؛ السكّة والأرقام رمادي؛ ما بين `` سماوي؛
 * السهم ━ ونص التسمية بلون الخطورة؛ reason بنفسجي، expected أخضر، found أحمر، did you mean أصفر.
 */
object RinDiagnosticColors {

    const val RED = 0xFFFF5252.toInt()
    const val YELLOW = 0xFFFFC107.toInt()
    const val CYAN = 0xFF4DD0E1.toInt()
    const val GREEN = 0xFF69F0AE.toInt()
    const val MAGENTA = 0xFFE040FB.toInt()
    const val GRAY = 0xFF7E8A97.toInt()

    data class Span(val start: Int, val end: Int, val color: Int?, val bold: Boolean = false)

    fun severityColor(card: String): Int = when {
        card.startsWith("╭─ ⚠") -> YELLOW
        card.startsWith("╭─ ℹ") -> CYAN
        card.startsWith("╭─ ✦") -> GREEN
        else -> RED
    }

    private val rowRegex = Regex("^│  ([◆◇?✦]) (.+?)  (.*)$")

    fun spans(card: String): List<Span> {
        val out = ArrayList<Span>()
        val sev = severityColor(card)
        var offset = 0
        var inMessage = false
        for (line in card.split("\n")) {
            val base = offset
            offset += line.length + 1
            fun add(from: Int, to: Int, color: Int?, bold: Boolean = false) {
                if (to > from) out += Span(base + from, base + to, color, bold)
            }
            fun ticks(from: Int, bold: Boolean = false) {
                var i = line.indexOf('`', from)
                while (i >= 0) {
                    val j = line.indexOf('`', i + 1)
                    if (j < 0) break
                    add(i, j + 1, CYAN, bold)
                    i = line.indexOf('`', j + 1)
                }
            }
            when {
                line.startsWith("╭─") -> {
                    add(0, 2, GRAY)
                    val dot = line.indexOf(" · ")
                    if (dot > 0) {
                        add(3, dot, sev, true)
                        add(dot + 1, dot + 2, GRAY)
                        add(dot + 3, line.length, null, true)
                    }
                    inMessage = true
                }
                line.startsWith("╰─") -> add(0, line.length, GRAY)
                line.startsWith("│") -> {
                    add(0, 1, GRAY)
                    val body = line.substring(1)
                    if (body.isEmpty()) { inMessage = false; continue }
                    val mark = body.indexOf('━')
                    val sep = body.indexOf('┃')
                    when {
                        inMessage -> { add(1, line.length, null, true); ticks(1, true) }
                        body.startsWith("  →") -> { add(3, 4, CYAN); add(5, line.length, null, true) }
                        sep >= 0 && mark > sep && body.substring(sep + 1, mark).isBlank() -> {
                            add(1 + sep, 2 + sep, GRAY)
                            add(1 + mark, line.length, sev, true)
                        }
                        sep >= 0 -> {
                            add(1, 1 + sep + 1, GRAY)
                            val ptr = body.indexOf('▸')
                            if (ptr in 0 until sep) add(1 + ptr, 2 + ptr, sev, true)
                        }
                        body.startsWith("  ◇ ") && body.contains("(") && !rowRegex.matches(line) -> {
                            add(3, 4, CYAN, true); ticks(5)
                        }
                        else -> rowRegex.find(line)?.let { m ->
                            val glyph = m.groups[1]!!.range.first
                            val label = m.groups[2]!!
                            val color = when {
                                label.value.startsWith("reason") -> MAGENTA
                                label.value.startsWith("expected") -> GREEN
                                label.value.startsWith("found") -> RED
                                label.value.startsWith("did you mean") || label.value.startsWith("common causes") -> YELLOW
                                label.value.startsWith("help") -> GREEN
                                else -> CYAN
                            }
                            add(glyph, label.range.last + 1, color, true)
                            ticks(m.groups[3]!!.range.first)
                        }
                    }
                }
            }
        }
        return out
    }
}
