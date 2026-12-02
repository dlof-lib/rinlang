package com.dlof.rinlang

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class RinDiagnosticColorsTest {
    private val card = listOf(
        "╭─ ✖ error[E0001] · Undefined variable",
        "│  undefined variable `y`",
        "│",
        "│  → main.rin:2:7",
        "│",
        "│  ▸ 2 ┃ print y;",
        "│      ┃       ━ not found in this scope",
        "│",
        "│  ◆ reason  no variable `y` here",
        "│  ✦ help    declare it first",
        "╰─ E0001  ·  name",
    ).joinToString("\n")

    private fun slice(s: RinDiagnosticColors.Span) = card.substring(s.start, s.end)

    @Test fun errorHeaderIsRed() {
        val s = RinDiagnosticColors.spans(card).first { it.color == RinDiagnosticColors.RED && it.bold }
        assertEquals("✖ error[E0001]", slice(s))
    }

    @Test fun warningHeaderIsYellow() {
        val w = card.replace("✖ error[E0001]", "⚠ warning[W0001]")
        assertEquals(RinDiagnosticColors.YELLOW, RinDiagnosticColors.severityColor(w))
    }

    @Test fun markAndLabelUseSeverityColor() {
        val s = RinDiagnosticColors.spans(card).first { it.color == RinDiagnosticColors.RED && slice(it).startsWith("━") }
        assertEquals("━ not found in this scope", slice(s))
    }

    @Test fun backtickedNamesAreCyanAndReasonIsMagenta() {
        val spans = RinDiagnosticColors.spans(card)
        assertTrue(spans.any { it.color == RinDiagnosticColors.CYAN && slice(it) == "`y`" })
        assertTrue(spans.any { it.color == RinDiagnosticColors.MAGENTA && slice(it) == "◆ reason" })
        assertTrue(spans.any { it.color == RinDiagnosticColors.GREEN && slice(it) == "✦ help" })
    }
}
