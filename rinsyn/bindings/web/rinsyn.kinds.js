// مولَّد آلياً من rinsyn/spec بواسطة scripts/gen.py — لا تعدّله يدوياً.
'use strict';
const KINDS = {
 "0": {
  "name": "Default",
  "scope": "source.rin",
  "lsp": null
 },
 "1": {
  "name": "Keyword",
  "scope": "keyword.other.rin",
  "lsp": "keyword"
 },
 "2": {
  "name": "String",
  "scope": "string.quoted.double.rin",
  "lsp": "string"
 },
 "3": {
  "name": "Number",
  "scope": "constant.numeric.rin",
  "lsp": "number"
 },
 "4": {
  "name": "Ident",
  "scope": "variable.other.rin",
  "lsp": "variable"
 },
 "5": {
  "name": "Operator",
  "scope": "keyword.operator.rin",
  "lsp": "operator"
 },
 "6": {
  "name": "Bracket",
  "scope": "punctuation.section.brackets.rin",
  "lsp": null
 },
 "7": {
  "name": "At",
  "scope": "entity.name.tag.block.rin",
  "lsp": "decorator"
 },
 "8": {
  "name": "Error",
  "scope": "invalid.illegal.rin",
  "lsp": null
 },
 "9": {
  "name": "Call",
  "scope": "entity.name.function.call.rin",
  "lsp": "function"
 },
 "10": {
  "name": "Comment",
  "scope": "comment.line.double-slash.rin",
  "lsp": "comment"
 },
 "11": {
  "name": "Type",
  "scope": "storage.type.container.rin",
  "lsp": "type"
 },
 "12": {
  "name": "Preprocessor",
  "scope": "meta.preprocessor.rin",
  "lsp": "macro"
 },
 "20": {
  "name": "Constant",
  "scope": "constant.language.rin",
  "lsp": "enumMember"
 },
 "21": {
  "name": "FunctionDef",
  "scope": "entity.name.function.rin",
  "lsp": "function"
 },
 "22": {
  "name": "Control",
  "scope": "keyword.control.rin",
  "lsp": "keyword"
 },
 "23": {
  "name": "Modifier",
  "scope": "storage.modifier.rin",
  "lsp": "modifier"
 },
 "24": {
  "name": "Label",
  "scope": "entity.name.label.rin",
  "lsp": "label"
 },
 "25": {
  "name": "Class",
  "scope": "entity.name.type.class.rin",
  "lsp": "class"
 },
 "26": {
  "name": "Property",
  "scope": "variable.other.property.rin",
  "lsp": "property"
 },
 "27": {
  "name": "Template",
  "scope": "entity.name.function.template.rin",
  "lsp": "function"
 },
 "28": {
  "name": "TemplateKw",
  "scope": "keyword.control.template.rin",
  "lsp": "keyword"
 },
 "29": {
  "name": "Parameter",
  "scope": "variable.parameter.rin",
  "lsp": "parameter"
 },
 "30": {
  "name": "Compare",
  "scope": "keyword.operator.comparison.rin",
  "lsp": "operator"
 },
 "31": {
  "name": "Punct",
  "scope": "punctuation.separator.rin",
  "lsp": null
 },
 "32": {
  "name": "Flow",
  "scope": "keyword.operator.flow.rin",
  "lsp": "operator"
 },
 "33": {
  "name": "Bracket0",
  "scope": "punctuation.section.brackets.level0.rin",
  "lsp": null
 },
 "34": {
  "name": "Bracket1",
  "scope": "punctuation.section.brackets.level1.rin",
  "lsp": null
 },
 "35": {
  "name": "Bracket2",
  "scope": "punctuation.section.brackets.level2.rin",
  "lsp": null
 },
 "36": {
  "name": "IxBracket",
  "scope": "punctuation.definition.tag.indsin",
  "lsp": null
 },
 "37": {
  "name": "IxTag",
  "scope": "entity.name.tag.indsin",
  "lsp": "class"
 },
 "38": {
  "name": "IxTagCustom",
  "scope": "entity.name.tag.custom.indsin",
  "lsp": "class"
 },
 "39": {
  "name": "IxId",
  "scope": "entity.other.attribute-name.id.indsin",
  "lsp": "label"
 },
 "40": {
  "name": "IxAttr",
  "scope": "entity.other.attribute-name.indsin",
  "lsp": "property"
 },
 "41": {
  "name": "IxEvent",
  "scope": "entity.other.attribute-name.event.indsin",
  "lsp": "event"
 },
 "42": {
  "name": "IxToken",
  "scope": "support.constant.token.indsin",
  "lsp": "enumMember"
 },
 "43": {
  "name": "IxColor",
  "scope": "constant.other.color.indsin",
  "lsp": "string"
 },
 "44": {
  "name": "IxLength",
  "scope": "constant.numeric.length.indsin",
  "lsp": "number"
 },
 "45": {
  "name": "IxState",
  "scope": "variable.other.state.indsin",
  "lsp": "variable"
 },
 "46": {
  "name": "IxBrace",
  "scope": "punctuation.section.embedded.indsin",
  "lsp": null
 },
 "47": {
  "name": "IxStruct",
  "scope": "keyword.control.structure.indsin",
  "lsp": "keyword"
 },
 "48": {
  "name": "Escape",
  "scope": "constant.character.escape.rin",
  "lsp": "regexp"
 },
 "49": {
  "name": "Interp",
  "scope": "punctuation.definition.template-expression.rin",
  "lsp": null
 },
 "50": {
  "name": "FormatSpec",
  "scope": "constant.other.format-spec.rin",
  "lsp": "string"
 },
 "51": {
  "name": "Embedded",
  "scope": "meta.embedded.block.piano.rin",
  "lsp": "string"
 },
 "52": {
  "name": "Builtin",
  "scope": "support.function.builtin.rin",
  "lsp": "function"
 },
 "53": {
  "name": "DocComment",
  "scope": "comment.line.documentation.rin",
  "lsp": "comment"
 },
 "54": {
  "name": "Namespace",
  "scope": "support.class.namespace.rin",
  "lsp": "namespace"
 },
 "55": {
  "name": "Variable",
  "scope": "variable.other.readwrite.declaration.rin",
  "lsp": "variable"
 },
 "56": {
  "name": "Macro",
  "scope": "entity.name.function.preprocessor.rin",
  "lsp": "macro"
 }
};
const LSP_TYPES = ["keyword", "string", "number", "variable", "operator", "decorator", "function", "comment", "type", "macro", "enumMember", "modifier", "label", "class", "property", "parameter", "event", "regexp", "namespace"];
const LSP_MODIFIERS = ["declaration", "defaultLibrary", "documentation", "readonly"];
if (typeof module !== 'undefined') module.exports = { KINDS, LSP_TYPES, LSP_MODIFIERS }; else { globalThis.RinSynKinds = { KINDS, LSP_TYPES, LSP_MODIFIERS }; }
