// مولَّد بواسطة scripts/vendor_indsin.py — بديل مصغَّر لـ rin_editor_engine.h (أنواع HighlightKind/HighlightSpan فقط).
#pragma once
namespace rinedit {
enum class HighlightKind { Default = 0, Keyword = 1, String = 2, Number = 3, Ident = 4, Operator = 5, Bracket = 6, At = 7, Error = 8, Call = 9, Comment = 10, Type = 11, Preprocessor = 12, PkBracket = 13, PkTagName = 14, PkAttr = 15, PkVariable = 16, PkCustomTag = 17, PkString = 18, PkComment = 19, Constant = 20, FunctionDef = 21, Control = 22, Modifier = 23, Label = 24, Class = 25, Property = 26, Template = 27, TemplateKw = 28, Parameter = 29, Compare = 30, Punct = 31, Flow = 32, Bracket0 = 33, Bracket1 = 34, Bracket2 = 35, IxBracket = 36, IxTag = 37, IxTagCustom = 38, IxId = 39, IxAttr = 40, IxEvent = 41, IxToken = 42, IxColor = 43, IxLength = 44, IxState = 45, IxBrace = 46, IxStruct = 47, Escape = 48, Interp = 49, FormatSpec = 50, Embedded = 51, Builtin = 52, DocComment = 53, Namespace = 54, Variable = 55, Macro = 56, };
struct HighlightSpan { int line; int startCol; int endCol; HighlightKind kind; };
}
