package com.dlof.rinlang

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

// يتطلب في build.gradle.kts: testImplementation("junit:junit:4.13.2") و testImplementation("org.json:json:20240303")
// الشكل المتوقَّع هنا مطابق لما يرسمه المحرّك الأصلي (rin::diag::renderRich) — انظر docs/ERROR_SYSTEM.md.
class RinDiagnosticRendererTest {

    private fun diag(
        line: Int = 2, column: Int = 7, endLine: Int = line, endColumn: Int = column + 1,
        hints: List<String> = listOf("declare it first"),
    ) = RinDiagnostic(
        severity = "error", code = "E0001", codeName = "UndefinedVariable",
        message = "undefined variable 'x'", file = "main.rin",
        line = line, column = column, endLine = endLine, endColumn = endColumn,
        reason = null, expected = null, found = null,
        notes = emptyList(), hints = hints, suggestions = emptyList(), causedBy = emptyList(),
    )

    private val src = "let a = 1;\nprint x + a;\nprint 2;"

    @Test fun rendersCardWithCaretUnderExactColumn() {
        val expected = listOf(
            "╭─ ✖ error[E0001] · Undefined variable",
            "│  undefined variable 'x'",
            "│",
            "│  → main.rin:2:7",
            "│",
            "│    1 ┃ let a = 1;",
            "│  ▸ 2 ┃ print x + a;",
            "│      ┃       ━ not found in this scope",
            "│    3 ┃ print 2;",
            "│",
            "│  ✦ help  declare it first",
            "╰─ E0001",
        ).joinToString("\n")
        assertEquals(expected, RinDiagnosticRenderer.render(diag(), src))
    }

    @Test fun tabsAreExpandedSoCaretStaysAligned() {
        val out = RinDiagnosticRenderer.render(diag(column = 2, endColumn = 4), "a\n\tfoo bar\nz")
        val lines = out.lines()
        assertEquals("│  ▸ 2 ┃     foo bar", lines[6])
        assertEquals("│      ┃     ━━ not found in this scope", lines[7])
    }

    @Test fun caretIsClampedToEndOfLine() {
        val out = RinDiagnosticRenderer.render(diag(column = 11, endColumn = 40), src)
        assertEquals("│      ┃           ━━ not found in this scope", out.lines()[7])
    }

    @Test fun multiLineSpanIsMarkedToEndOfFirstLine() {
        val out = RinDiagnosticRenderer.render(diag(column = 7, endLine = 3, endColumn = 3), src)
        assertEquals("│      ┃       ━━━━━━ not found in this scope", out.lines()[7])
    }

    @Test fun lineOutOfRangeOrNoSourceFallsBackToHeaderOnly() {
        val noLoc = diag(line = 0, column = 0, endLine = 0, endColumn = 0)
        assertEquals(
            listOf(
                "╭─ ✖ error[E0001] · Undefined variable",
                "│  undefined variable 'x'",
                "│",
                "│  ✦ help  declare it first",
                "╰─ E0001",
            ).joinToString("\n"),
            RinDiagnosticRenderer.render(noLoc, null),
        )
        val out = RinDiagnosticRenderer.render(diag(line = 99), src)
        assertFalse(out.contains(" ┃"))
    }

    @Test fun shortFormIsSingleLine() {
        assertEquals(
            "main.rin:2:7: error[E0001]: undefined variable 'x'",
            RinDiagnosticRenderer.renderShort(diag()),
        )
    }

    @Test fun snippetOmitsTextFieldsAndFooterButKeepsCaret() {
        val expected = listOf(
            "╭─ ✖ error[E0001] · Undefined variable",
            "│  undefined variable 'x'",
            "│",
            "│  → main.rin:2:7",
            "│",
            "│    1 ┃ let a = 1;",
            "│  ▸ 2 ┃ print x + a;",
            "│      ┃       ━ not found in this scope",
            "│    3 ┃ print 2;",
        ).joinToString("\n")
        assertEquals(expected, RinDiagnosticRenderer.renderSnippet(diag(), src))
    }

    @Test fun snippetSourceIsOnlyUsedForTheMainInput() {
        assertEquals(src, RinDiagnosticRenderer.snippetSource(diag().copy(file = "<input>"), src))
        assertEquals(null, RinDiagnosticRenderer.snippetSource(diag().copy(file = "lib/math.og.rin"), src))
    }

    // الـ Lexer يحسب الأعمدة بالبايتات؛ حرف عربي = بايتان. السهم يجب أن يقع تحت `=` لا قبله بثلاث خانات.
    @Test fun utf8ByteColumnsAreConvertedToCharacterColumns() {
        val out = RinDiagnosticRenderer.render(diag(line = 1, column = 12, endColumn = 13, hints = emptyList()), "let اسم = 1;")
        val lines = out.lines()
        assertEquals("│  → main.rin:1:9", lines[3])
        assertEquals("│  ▸ 1 ┃ let اسم = 1;", lines[5])
        assertEquals("│      ┃         ━ not found in this scope", lines[6])
    }

    // أخطاء وقت التشغيل تصل بسطر فقط (عمود 1): نجد الاسم المذكور بين `` داخل السطر ونشير إليه.
    @Test fun runtimeErrorsPointAtTheNamedIdentifier() {
        val d = diag(line = 2, column = 1, endColumn = 2).copy(message = "undefined variable `x`")
        val lines = RinDiagnosticRenderer.render(d, src).lines()
        assertEquals("│  → main.rin:2:7", lines[3])
        assertEquals("│      ┃       ━ not found in this scope", lines[7])
    }

    @Test fun runtimeErrorsWithoutANameUnderlineTheWholeStatement() {
        val d = diag(line = 2, column = 1, endColumn = 2).copy(message = "boom", code = "E0035", codeName = "RuntimeError")
        val lines = RinDiagnosticRenderer.render(d, src).lines()
        assertEquals("│  → main.rin:2:1", lines[3])
        assertEquals("│      ┃ ━━━━━━━━━━━━", lines[7])
    }

    @Test fun engineProvidedTitleLabelAndCategoryAreUsed() {
        val d = diag().copy(title = "Custom title", label = "right here", category = "name")
        val out = RinDiagnosticRenderer.render(d, src)
        assertTrue(out.startsWith("╭─ ✖ error[E0001] · Custom title"))
        assertTrue(out.contains("━ right here"))
        assertTrue(out.endsWith("╰─ E0001  ·  name"))
    }

    @Test fun suggestionsReplaceRedundantDidYouMeanHints() {
        val d = diag(hints = listOf("did you mean `y`?")).copy(suggestions = listOf("y", "z"))
        val out = RinDiagnosticRenderer.render(d, src)
        assertTrue(out.contains("│  ? did you mean  `y`  ·  `z`"))
        assertFalse(out.contains("✦ help"))
    }

    @Test fun commonCausesAndFixAreShownWhenTheEngineProvidesThem() {
        val d = diag(hints = emptyList()).copy(causes = listOf("misspelled name", "declared later"), fixes = listOf("declare it first"))
        val out = RinDiagnosticRenderer.render(d, src)
        assertTrue(out.contains("│  ◇ common causes  · misspelled name"))
        assertTrue(out.contains("│                   · declared later"))
        assertTrue(out.contains("│  ✦ help           declare it first"))
    }
}
