// مولَّد آلياً من rinsyn/spec بواسطة scripts/gen.py — لا تعدّله يدوياً.
package com.dlof.rinlang

/** ثوابت Kind لمحرّك RinSyn. 0..35 تطابق HighlightKind القديم حرفياً؛ 48+ جديدة. */
object RinSynKind {
    const val DEFAULT = 0
    const val KEYWORD = 1
    const val STRING = 2
    const val NUMBER = 3
    const val IDENT = 4
    const val OPERATOR = 5
    const val BRACKET = 6
    const val AT = 7
    const val ERROR = 8
    const val CALL = 9
    const val COMMENT = 10
    const val TYPE = 11
    const val PREPROCESSOR = 12
    const val CONSTANT = 20
    const val FUNCTION_DEF = 21
    const val CONTROL = 22
    const val MODIFIER = 23
    const val LABEL = 24
    const val CLASS = 25
    const val PROPERTY = 26
    const val TEMPLATE = 27
    const val TEMPLATE_KW = 28
    const val PARAMETER = 29
    const val COMPARE = 30
    const val PUNCT = 31
    const val FLOW = 32
    const val BRACKET0 = 33
    const val BRACKET1 = 34
    const val BRACKET2 = 35
    const val IX_BRACKET = 36
    const val IX_TAG = 37
    const val IX_TAG_CUSTOM = 38
    const val IX_ID = 39
    const val IX_ATTR = 40
    const val IX_EVENT = 41
    const val IX_TOKEN = 42
    const val IX_COLOR = 43
    const val IX_LENGTH = 44
    const val IX_STATE = 45
    const val IX_BRACE = 46
    const val IX_STRUCT = 47
    const val ESCAPE = 48
    const val INTERP = 49
    const val FORMAT_SPEC = 50
    const val EMBEDDED = 51
    const val BUILTIN = 52
    const val DOC_COMMENT = 53
    const val NAMESPACE = 54
    const val VARIABLE = 55
    const val MACRO = 56
    /** يحوّل النوع الجديد إلى أقرب نوع قديم يعرفه colorForKind الحالي. */
    fun legacy(kind: Int): Int = when (kind) {
        48 -> 20
        49 -> 31
        50 -> 2
        51 -> 2
        52 -> 9
        53 -> 10
        54 -> 25
        55 -> 4
        56 -> 12
        else -> kind
    }
}
