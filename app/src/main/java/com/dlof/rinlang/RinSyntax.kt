package com.dlof.rinlang

/** فئة التلوين لكل امتداد نصّي — تُرجَّم إلى لون في [RinCodeEditorView.colorForKind]. */
object HighlightKind {
    const val DEFAULT = 0
    const val KEYWORD = 1
    const val STRING = 2
    const val NUMBER = 3
    const val IDENT = 4
    const val OPERATOR = 5
    const val BRACKET = 6
    const val AT = 7          // وسوم/زخارف/تعليقات توجيهية (@Tag, .end/x, #include...)
    const val ERROR = 8
    const val CALL = 9        // معرِّف متبوع مباشرة بـ '(' — نمط استدعاء دالة
    const val COMMENT = 10
    const val TYPE = 11       // أنواع بيانات/كلمات حاوية مبنية داخلياً
    const val PREPROCESSOR = 12

    // --- لغة passkit (13..19) — تطابق rinedit::HighlightKind في rin_editor_engine.h حرفياً ---
    const val PK_BRACKET = 13    // < </ > />
    const val PK_TAG = 14        // وسم passkit معروف
    const val PK_ATTR = 15       // اسم سمة
    const val PK_VARIABLE = 16   // $var و {var}
    const val PK_CUSTOM_TAG = 17 // وسم غير معروف (قد يُسجَّل عبر passkitRegister)
    const val PK_STRING = 18     // قيمة سمة
    const val PK_COMMENT = 19    // <!-- ... -->

    // --- مفاهيم Rin الدلالية (20..26) — تطابق rinedit::HighlightKind في rin_editor_engine.h حرفياً ---
    const val CONSTANT = 20      // true/false/nil وثوابت MAX_SIZE
    const val FUNCTION_DEF = 21  // اسم الدالة بعد fun
    const val CONTROL = 22       // if/else/while/for/return/break/continue/each/repeat/loop/retry/try/catch/throw
    const val MODIFIER = 23      // where/yield/by/window/skip/take/sorted/... و when/unless
    const val LABEL = 24         // تسمية حلقة outer: و break outer
    const val CLASS = 25         // أسماء الأصناف و Set/Env
    const val PROPERTY = 26      // obj.name
    // --- قوالب الحلقات @tmpl (27..29) — تطابق rinedit::HighlightKind في rin_editor_engine.h حرفياً ---
    const val TEMPLATE = 27      // اسم القالب (تعريف واستعمال @name()
    const val TEMPLATE_KW = 28   // @tmpl و @body
    const val PARAMETER = 29     // معاملات القالب
    // --- الرموز (30..35) — تطابق rinedit::HighlightKind في rin_editor_engine.h حرفياً ---
    const val COMPARE = 30       // == != < > <= >= =/= =/ ! و and/or
    const val PUNCT = 31         // , ; : .
    const val FLOW = 32          // |> و ?
    const val BRACKET0 = 33      // أقواس بالتناوب حسب العمق
    const val BRACKET1 = 34
    const val BRACKET2 = 35
    // --- مستندات indsin (36..47) — تطابق rinedit::HighlightKind في rin_editor_engine.h حرفياً ---
    const val IX_BRACKET = 36    // < </ > />
    const val IX_TAG = 37        // مكوّن معروف: Column Button Text …
    const val IX_TAG_CUSTOM = 38 // مكوّن مخصّص / غير معروف
    const val IX_ID = 39         // #id واسم العنصر في @view.Kind=name
    const val IX_ATTR = 40       // اسم سمة
    const val IX_EVENT = 41      // معالج حدث onTap/onLongPress/…
    const val IX_TOKEN = 42      // قيمة نظام التصميم: primary spacious pill …
    const val IX_COLOR = 43      // #RRGGBB
    const val IX_LENGTH = 44     // 16 / 120px / 250ms / 50%
    const val IX_STATE = 45      // خلية warp في أي موضع تُقرأ فيه
    const val IX_BRACE = 46      // { } و << >>
    const val IX_STRUCT = 47     // @view .end/view ووسوم التوجيه Define/Slot/If/Fun/Rin
    // --- أنواع RinSyn (48..56) — تطابق rinedit::HighlightKind و rinsyn::Kind حرفياً (rinsyn/spec/rin.spec.json) ---
    const val ESCAPE = 48        // رموز الهروب داخل النصوص: \n uXXXX
    const val INTERP = 49        // حدّا التضمين في القوالب: ${ و }
    const val FORMAT_SPEC = 50   // مواصفة تنسيق القالب: ${a:>8.2f}
    const val EMBEDDED = 51      // محتوى كتل piano ولغات مضمَّنة
    const val BUILTIN = 52       // دوال Rin المدمجة
    const val DOC_COMMENT = 53   // تعليق توثيق
    const val NAMESPACE = 54     // أسماء الوحدات/النطاقات المدمجة
    const val VARIABLE = 55      // اسم المتغير عند التصريح به
    const val MACRO = 56         // توجيهات المعالج المسبق RIN___ و ##
}

enum class SyntaxLanguage {
    RIN, CPP, KOTLIN, JAVA, PYTHON, JS, HTML, CSS, JSON, SQL, SHELL, PASSKIT, PLAIN;

    fun lineCommentPrefix(): String? = when (this) {
        RIN, CPP, KOTLIN, JAVA, JS -> "//"
        PYTHON, SHELL -> "#"
        SQL -> "--"
        HTML, CSS, JSON, PASSKIT, PLAIN -> null
    }

    companion object {
        fun forExtension(extension: String): SyntaxLanguage = when (extension.lowercase().removePrefix(".")) {
            "rin", "" -> RIN
            "c", "h", "cpp", "cc", "cxx", "hpp", "hh" -> CPP
            "kt", "kts" -> KOTLIN
            "java" -> JAVA
            "py" -> PYTHON
            "js", "mjs", "jsx", "ts", "tsx" -> JS
            "html", "htm", "xml" -> HTML
            "css" -> CSS
            "json" -> JSON
            "sql" -> SQL
            "sh", "bash" -> SHELL
            "passkit" -> PASSKIT
            else -> PLAIN
        }
    }
}

/**
 * تلوين نحوي حقيقي مبني على مسح الرموز (tokenizing) حرفاً-حرفاً لكل سطر، مع تمرير حالة بسيطة
 * (داخل تعليق كتلي؟) بين الأسطر المتتالية — بديل كامل بلغة Kotlin خالصة عن rin::Lexer/regex.
 */
object RinSyntax {

    fun computeHighlights(lines: List<String>, language: SyntaxLanguage): List<RinEditorEngine.Highlight> {
        return when (language) {
            SyntaxLanguage.RIN -> RinLexer.tokenize(lines)
            SyntaxLanguage.CPP -> CFamilyLexer.tokenize(lines, cppKeywords, cppTypes, hashPreprocessor = true, jsTemplate = false)
            SyntaxLanguage.KOTLIN -> CFamilyLexer.tokenize(lines, kotlinKeywords, kotlinTypes, hashPreprocessor = false, jsTemplate = false)
            SyntaxLanguage.JAVA -> CFamilyLexer.tokenize(lines, javaKeywords, javaTypes, hashPreprocessor = false, jsTemplate = false)
            SyntaxLanguage.JS -> CFamilyLexer.tokenize(lines, jsKeywords, jsTypes, hashPreprocessor = false, jsTemplate = true)
            SyntaxLanguage.PYTHON -> PythonLexer.tokenize(lines)
            SyntaxLanguage.SQL -> SimpleLexer.tokenizeLineComment(lines, sqlKeywords, "--", caseInsensitive = true)
            SyntaxLanguage.SHELL -> SimpleLexer.tokenizeLineComment(lines, shellKeywords, "#", caseInsensitive = false)
            SyntaxLanguage.JSON -> SimpleLexer.tokenizeLineComment(lines, setOf("true", "false", "null"), null, caseInsensitive = false)
            SyntaxLanguage.CSS -> CssLexer.tokenize(lines)
            SyntaxLanguage.HTML -> HtmlLexer.tokenize(lines)
            // المحرر الإنتاجي يلوّن passkit في C++ (rin_passkit_highlight.h)؛ هذا المسار القديم
            // (RinEditorEngine المُهمَل) يكتفي بتلوين الوسوم والسمات والتعليقات كـ XML.
            SyntaxLanguage.PASSKIT -> HtmlLexer.tokenize(lines)
            SyntaxLanguage.PLAIN -> emptyList()
        }
    }

    fun keywordsFor(language: SyntaxLanguage): List<String> = when (language) {
        SyntaxLanguage.RIN -> (RinLexer.coreKeywords + RinLexer.containerKeywords + RinLexer.builtins).toList()
        SyntaxLanguage.CPP -> (cppKeywords + cppTypes).toList()
        SyntaxLanguage.KOTLIN -> (kotlinKeywords + kotlinTypes).toList()
        SyntaxLanguage.JAVA -> (javaKeywords + javaTypes).toList()
        SyntaxLanguage.JS -> (jsKeywords + jsTypes).toList()
        SyntaxLanguage.PYTHON -> (PythonLexer.keywords + PythonLexer.types).toList()
        SyntaxLanguage.SQL -> sqlKeywords.toList()
        SyntaxLanguage.SHELL -> shellKeywords.toList()
        else -> emptyList()
    }

    // ------------------------------------------------------------------------------
    // قوائم الكلمات المفتاحية/الأنواع للغات نمط-C (تُشارَك بين CFamilyLexer وkeywordsFor)
    // ------------------------------------------------------------------------------

    private val cppKeywords = setOf(
        "alignas", "alignof", "asm", "auto", "bool", "break", "case", "catch", "char", "char8_t",
        "char16_t", "char32_t", "class", "concept", "const", "consteval", "constexpr", "constinit",
        "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype", "default",
        "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "export", "extern",
        "false", "final", "float", "for", "friend", "goto", "if", "inline", "int", "long",
        "mutable", "namespace", "new", "noexcept", "nullptr", "operator", "override", "private",
        "protected", "public", "register", "reinterpret_cast", "requires", "return", "short",
        "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "switch",
        "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid",
        "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t",
        "while", "NULL"
    )
    private val cppTypes = setOf(
        "size_t", "ssize_t", "string", "wstring", "vector", "map", "unordered_map", "set",
        "unordered_set", "pair", "shared_ptr", "unique_ptr", "int8_t", "int16_t", "int32_t",
        "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "std", "nullptr_t"
    )

    private val kotlinKeywords = setOf(
        "fun", "val", "var", "if", "else", "when", "for", "while", "do", "return", "break",
        "continue", "class", "object", "interface", "companion", "init", "constructor", "try",
        "catch", "finally", "throw", "is", "as", "as?", "!is", "in", "!in", "null", "true",
        "false", "this", "super", "override", "open", "abstract", "sealed", "data", "enum",
        "annotation", "private", "protected", "public", "internal", "lateinit", "lazy", "suspend",
        "inline", "vararg", "import", "package", "by", "get", "set", "typealias", "reified",
        "crossinline", "noinline", "const", "external", "actual", "expect", "infix", "operator",
        "tailrec", "out", "where", "dynamic", "field", "param", "receiver", "setparam"
    )
    private val kotlinTypes = setOf(
        "Int", "String", "Boolean", "Double", "Float", "Long", "Short", "Byte", "Char", "Unit",
        "Any", "List", "MutableList", "Map", "MutableMap", "Set", "MutableSet", "Array",
        "Nothing", "Pair", "Triple", "Sequence"
    )

    private val javaKeywords = setOf(
        "if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue",
        "return", "class", "interface", "enum", "extends", "implements", "new", "try", "catch",
        "finally", "throw", "throws", "public", "private", "protected", "static", "final",
        "abstract", "synchronized", "volatile", "transient", "native", "this", "super",
        "package", "import", "instanceof", "true", "false", "null", "void", "record", "var"
    )
    private val javaTypes = setOf(
        "int", "float", "double", "char", "boolean", "long", "short", "byte",
        "String", "Integer", "Double", "Float", "Boolean", "Long", "Object", "List", "Map", "Set"
    )

    private val jsKeywords = setOf(
        "function", "var", "let", "const", "if", "else", "for", "while", "do", "return", "class",
        "extends", "new", "this", "typeof", "instanceof", "try", "catch", "finally", "throw",
        "switch", "case", "default", "break", "continue", "import", "export", "from", "as",
        "async", "await", "yield", "null", "undefined", "true", "false", "in", "of", "void",
        "delete", "static", "get", "set", "super", "interface", "type", "implements", "enum",
        "public", "private", "protected", "readonly", "namespace", "declare"
    )
    private val jsTypes = setOf("string", "number", "boolean", "any", "void", "never", "unknown", "object", "symbol", "bigint")

    private val sqlKeywords = setOf(
        "select", "from", "where", "insert", "into", "values", "update", "set", "delete",
        "create", "table", "alter", "drop", "join", "inner", "left", "right", "outer", "on",
        "group", "by", "order", "having", "and", "or", "not", "null", "as", "distinct", "limit",
        "union", "all", "in", "like", "between", "case", "when", "then", "end", "else"
    )
    private val shellKeywords = setOf(
        "if", "then", "else", "elif", "fi", "for", "while", "do", "done", "case", "esac",
        "function", "return", "export", "local", "echo", "in", "select", "until"
    )
}

/** حالة صغيرة تُنقَل بين سطر وتاليه (تعليق كتلي مفتوح لم يُغلق بعد ضمن نفس السطر). */
private data class LineState(val inBlockComment: Boolean = false)

// ====================================================================================
// لغة Rin — الماسح الأغنى (كلمات اللغة الأساسية + لغة الحاويات + دوال مدمجة + وسوم @).
// ====================================================================================
private object RinLexer {
    // <rin-keywords:begin> — مُولَّد بـ scripts/gen_keywords.py من المحرّك (rin_lexer.cpp + natives)؛ لا تعدّل يدوياً
    val coreKeywords = setOf(
        "if", "else", "while", "for", "return", "break", "continue", "rinopen", "and", "or", "let",
        "fun", "text", "print", "show", "true", "false", "nil", "reckon", "where",
        // Living Variables (docs/living-variables.md): contextual words, highlighted like `reckon`.
        "stone", "gauge", "tape", "lens", "fuse", "bell", "trial", "undo", "redo", "rearm", "unbell", "abort", "val", "touch", "unval", "dialog",
        // timer (docs/TIMER.md): مؤقّت حيّ — كلمات سياقية
        "timer", "tick", "ring", "pause", "resume", "restart", "lap", "extend",
        // base/accept (docs/base-accept.md): variables that help `if`, plus their actions
        "base", "accept", "inc", "dec", "rebase", "rewind",
        // pre/post (docs/pre-post.md): ما قبل / ما بعد — عقد انتقال حول الإسناد
        "pre", "post",
        // label/define (docs/label-define.md): تسمية وتعريف
        "label", "define"
    )
    // عائلة # (docs/hash-family.md)
    val hashKeywords = setOf("#for", "#while", "#return", "#in", "#to", "#do", "#done", "#ban", "#ignorance")
    val hashFunctions = setOf("#sed", "#sum", "#diff", "#add", "#swap", "#to")
    val containerKeywords = setOf(
        "make", "warp", "container", "Containers", "Group", "Volume", "Section", "Translations",
        "translation", "link", "tying", "merge", "installation", "simplified", "save", "file", "end",
        "pipe", "document", "route", "row", "table", "style", "data", "api", "import", "doc", "portal",
        "block", "object", "kind", "use", "need", "allow", "deny", "strict", "input", "output",
        "public", "private", "version", "description", "plus", "condition", "loop", "function", "view",
        "chatbot", "element", "on", "button", "search", "image", "video", "audio", "progress",
        "checkbox", "radio", "switch", "slider", "select", "list", "column", "box", "card", "sidebar",
        "popup", "modal", "tabs", "code_editor", "calculator", "divider", "date", "time", "dropdown",
        "listitem", "direction", "background", "state", "theme", "slot", "emit", "event", "class",
        "struct", "interface", "trait", "enum", "extends", "implements", "uses", "instanceof",
        "abstract", "final", "override", "static", "protected", "get", "set", "self", "super", "when",
        "otherwise", "unless", "elif", "elseif", "ifnot", "until", "match", "case", "goal", "achieve", "item", "finally", "defer", "rethrow",
        // حلقات Rin v2 (docs/loops.md)
        "each", "loop", "retry", "reversed", "yield", "distinct",
        // أنواع/مساحات أسماء أساسية: Set (docs/set.md) و Env (docs/env.md)
        "Set", "Env"
    )
    val builtins = setOf(
        "Addition", "Equal", "Multiplication", "Subtraction", "abs", "acos", "adler32", "all",
        "allDocs", "any", "apiCall", "apiDelete", "apiGet", "apiHeader", "apiPatch", "apiPost",
        "apiPut", "apiRegister", "appendFile", "appliedMigrations", "arabicNormalize",
        "arabicStripDiacritics", "asin", "assert", "assertEq", "atan", "atan2", "attachToChat",
        "bannerDismiss", "bannerError", "bannerInfo", "bannerSuccess", "bannerWarning", "barcode",
        "beginTransaction", "between", "botReply", "botReplyCode", "botReplyMarkdown", "buildA",
        "buildCom", "buildDll", "buildDylib", "buildExe", "buildLib", "buildSo", "bytesFromArray",
        "cacheClear", "cacheDelete", "cacheGet", "cacheHas", "cacheKeys", "cacheSet", "call",
        "callApi", "callFn", "candleByRelation", "candleChain", "candleCount", "candleDepth",
        "candleExists", "candleInfo", "candleLeaves", "candleRelation", "candleRoots", "candleSources",
        "candleTargets", "candleTree", "cbrt", "ceil", "charAt", "chatHistory", "chatMessageCount",
        "childrenOf", "choose", "chr", "clamp", "clcContainerClose", "clcContainerFileCount",
        "clcContainerFileName", "clcContainerMetaName", "clcContainerMetaVersion", "clcContainerOpen",
        "clearChat", "closeChat", "coalesce", "colorAnsi", "colorBlend", "colorComponents",
        "colorContrast", "colorDarken", "colorGrayscale", "colorHsl", "colorHsla", "colorInvert",
        "colorIsLight", "colorLighten", "colorLuminance", "colorMix", "colorParse", "colorRgb",
        "colorRgba", "colorTextOn", "colorToHsl", "colorToHslaString", "colorToRgbaString",
        "colorValid", "colorWithAlpha", "commitTransaction", "concat", "confirm", "containerNames",
        "containerImage", "containerType", "containerTypeInfo", "containerTypes", "containersOfType", "contains", "cos", "count", "countDocs", "crc32", "create", "createIndex", "cumulativeSum",
        "dataTypes", "deepCopy", "deepMerge", "defineContainerType", "defineMigration", "defineRelation", "defineSchema", "deleteDoc",
        "deleteFile", "destroyContainer", "detectScript", "docFieldSet", "docIdSet", "docIds", "docsWhereIn", "dropIndex", "dropSchema", "empty",
        "entries", "exp", "exportChat", "extinguish", "extinguishAll", "fail", "fetchIcon",
        "fetchImage", "fileExists", "filename", "findByIndex", "findDoc", "findMask", "flatten",
        "floor", "fromEntries", "geometricMean", "getField", "getPath", "getSchema",
        "groupContainerCount", "groupContainers", "groupHasContainer", "groupMembers", "groupNames",
        "groupParent", "groupPath", "groupSnapshot", "groupVars", "harmonicMean", "has",
        "hasContainer", "hasField", "hasGroup", "hasSection", "hasVolume", "hash", "httpDelete",
        "httpGet", "httpPatch", "httpPost", "httpPut", "httpRequest", "httpSetTimeout",
        "inTransaction", "indexOf", "inputNumber", "insertDoc", "iqr", "is", "isArray", "isBool",
        "isChatTyping", "isFunction", "isInstalled", "isMap", "isNil", "isNot", "isNumber", "isString",
        // متغيّرات الشروط الموسّعة (rin_conditions.cpp)
        "notNil", "present", "blank", "isTrue", "isFalse", "xor", "implies", "oneOf", "noneOf", "exactly", "atLeast", "atMost", "lengthIs", "outside", "isInt", "isZero", "closeTo", "matches", "key_conditions", "every", "some", "countIf", "findIf",
        "join", "jsonDecode", "jsonEncode", "key_terms", "keys", "kindOf", "lastChatMessage",
        "lastIndexOf", "len", "lerp", "levenshtein", "libraryExport", "light", "listIndexes",
        "listInstalled", "listRelations", "ln", "loadInstalled", "log", "log10", "logClear",
        "logHistory", "logSave", "lower", "mask", "maskActive", "maskAlias", "maskAliases",
        "maskByNamespace", "maskByTag", "maskChildren", "maskChildrenOf", "maskClearRefs",
        "maskClearTags", "maskCompare", "maskCount", "maskDepth", "maskDescendants", "maskDetach",
        "maskDisable", "maskEnable", "maskExists", "maskHasAllTags", "maskHasAnyTag", "maskHasRef",
        "maskHasTag", "maskInfo", "maskKind", "maskKindCount", "maskKinds", "maskLock", "maskLocked",
        "maskMembers", "maskNames", "maskNamespace", "maskNote", "maskOf", "maskParent",
        "maskParentGet", "maskParentSet", "maskRef", "maskRefs", "maskResolve", "maskRoot",
        "maskSummary", "maskTag", "maskTags", "maskTarget", "maskUnref", "maskUntag", "maskVersion",
        "max", "maxOf", "mean", "median", "mergeMaps", "min", "minOf", "mode", "movingAverage", "none",
        "normalize", "now", "offChat", "omitKeys", "onChat", "openChat", "ord", "padEnd", "padStart",
        "parentOf", "pattern", "pendingMigrations", "percentile", "pickKeys", "pop", "pow", "product",
        "publish", "push", "qr", "queryDocs", "queryOneDoc", "random", "range", "readFile",
        "regexFind", "regexFindAll", "regexGroups", "regexReplace", "regexSplit", "regexTest",
        "relatedDocs", "remove", "repeat", "replace", "reverse", "rinEdition", "rinVersion", "rms",
        "rollbackMigration", "rollbackTransaction", "round", "run", "runMigration", "scale",
        "sectionNames", "sectionVars", "seed", "sendMessage", "setChatTyping", "setField", "setPath",
        "setState", "shift", "siblingsOf", "sign", "sin", "slice", "slotsOf", "sort", "spawn", "split",
        "splitSentences", "sql", "sqlAvg", "sqlCount", "sqlDelete", "sqlExists", "sqlExplain",
        "sqlGroupBy", "sqlGroupSum", "sqlIds", "sqlMax", "sqlMin", "sqlOne", "sqlPluck", "sqlSum",
        "sqlUpdate", "sqlValidate", "sqrt", "stddev", "str", "streamReply", "subscribe", "substr",
        "sum", "tan", "validateContainer", "printContainer", "newContainer", "isContainerType", "isType", "typeError", "setFieldType", "removeFieldType", "fieldTypes", "txDepth", "toBool", "toHex", "toNumber", "toString", "tokenType", "tokenizeWords",
        "tokens",
        "number", "numberApprox", "numberChange", "numberCheck", "numberDigits", "numberDivisors", "numberFactors", "numberFormat", "numberFromBase", "numberGcd", "numberIsPrime", "numberKind", "numberLcm", "numberMap", "numberParts", "numberPercent", "numberRound", "numberStats", "numberSum", "numberToBase", "complex", "cxAbs", "cxAdd", "cxArg", "cxConj", "cxCos", "cxDiv", "cxEq", "cxExp", "cxImag", "cxIsReal", "cxLog", "cxMul", "cxNeg", "cxNorm", "cxPolar", "cxPow", "cxReal", "cxRoots", "cxSin", "cxSqrt", "cxSub", "cxToPolar", "cxToString", "cxUnity", "decAbs", "decAdd", "decAllocate", "decCmp", "decDiv", "decEq", "decFormat", "decIsValid", "decMul", "decNeg", "decNormalize", "decPercent", "decPow", "decRound", "decScale", "decSign", "decSub", "decSum", "decToNumber", "fracAbs", "fracAdd", "fracCeil", "fracCmp", "fracContinued", "fracDiv", "fracEq", "fracFloor", "fracFromContinued", "fracFromNumber", "fracInv", "fracIsInt", "fracMediant", "fracMul", "fracNeg", "fracParts", "fracPow", "fracRound", "fracSub", "fracSum", "fracToNumber", "fracToString", "fraction", "numVar", "numVarAdd", "numVarClear", "numVarConfigure", "numVarDec", "numVarDelete", "numVarDiv", "numVarGet", "numVarHas", "numVarHistory", "numVarInc", "numVarInfo", "numVarList", "numVarLock", "numVarMul", "numVarRatio", "numVarReset", "numVarRestore", "numVarSet", "numVarSnapshot", "numVarSub", "numVarSwap", "numVarText", "numVarUndo", "numVarUnlock", "numberAbsDiff", "numberAcosh", "numberArith", "numberAsinh", "numberAtanh", "numberBinomial", "numberBitAnd", "numberBitGet", "numberBitLength", "numberBitNot", "numberBitOr", "numberBitSet", "numberBitToggle", "numberBitXor", "numberBits", "numberCatalan", "numberCeilTo", "numberClassify", "numberCollatz", "numberCompare", "numberConst", "numberConsts", "numberCopySign", "numberCosh", "numberCrt", "numberCumprod", "numberCumsum", "numberDegrees", "numberDerangements", "numberDiff", "numberDigitSum", "numberDigitalRoot", "numberDigitsTo", "numberDivmod", "numberDoubleFactorial", "numberErf", "numberErfc", "numberExpm1", "numberExtGcd", "numberFactorial", "numberFib", "numberFloatBits", "numberFloorTo", "numberFrac", "numberFrexp", "numberFromBits", "numberFromFloatBits", "numberFromGray", "numberFromRoman", "numberFromSI", "numberGamma", "numberGeoMean", "numberGeom", "numberGeomspace", "numberGray", "numberHarmMean", "numberHypot", "numberIcbrt", "numberInRange", "numberIntDiv", "numberInvLerp", "numberIsArmstrong", "numberIsCube", "numberIsEven", "numberIsFinite", "numberIsInfinite", "numberIsInt", "numberIsNaN", "numberIsNegZero", "numberIsNegative", "numberIsOdd", "numberIsPalindrome", "numberIsPerfect", "numberIsPositive", "numberIsPow2", "numberIsPowerOf", "numberIsSafeInt", "numberIsSquare", "numberIsTriangular", "numberIsZero", "numberIsqrt", "numberLdexp", "numberLeadingZeros", "numberLinspace", "numberLog", "numberLog1p", "numberLogGamma", "numberLucas", "numberMask", "numberMobius", "numberMod", "numberModInv", "numberModPow", "numberMovAvg", "numberNextDown", "numberNextPow2", "numberNextPrime", "numberNextUp", "numberNormalize", "numberNthPrime", "numberOrdinal", "numberParity", "numberPartitions", "numberPermutations", "numberPolygonal", "numberPopcount", "numberPrevPrime", "numberPrimeCount", "numberPrimesBetween", "numberPrimesUpTo", "numberRadians", "numberRandom", "numberRandomBool", "numberRandomExp", "numberRandomInt", "numberRandomList", "numberRandomNormal", "numberRandomWeighted", "numberReverse", "numberReverseBits", "numberRoot", "numberRotl", "numberRotr", "numberSI", "numberSci", "numberShl", "numberShr", "numberSigma", "numberSigmoid", "numberSignOf", "numberSinh", "numberSmootherstep", "numberSmoothstep", "numberSnap", "numberSubscript", "numberSumRange", "numberSuperscript", "numberTanh", "numberToFloat32", "numberToInt", "numberToRoman", "numberToWords", "numberTotient", "numberTrailingZeros", "numberTriangular", "numberTrunc", "numberUlp", "numberWrap",
        "matZeros", "matOnes", "matEye", "matDiag", "matBuild", "matRandom", "matHilbert", "matVandermonde", "matShape", "matCheck", "matIs", "matAdd", "matSub", "matHadamard", "matScale", "matMul", "matTranspose", "matTrace", "matPow", "matKron", "matMap", "matNorm", "matApprox", "matFormat", "matLU", "matQR", "matCholesky", "matEig", "matEigSym", "matEigvals", "matSVD", "matSolve", "matInv", "matDet", "matRank", "matCond", "matPinv", "matLstsq", "matNull", "matRref", "matSolveIter", "matPowerIter", "vecDot", "vecNorm", "vecCross", "vecNormalize", "vecAngle", "vecProject", "vecAdd", "vecSub", "vecScale", "vecDist", "vecLinspace", "vecSum", "algoRoot", "algoBracket", "algoMinimize", "algoNewton", "algoDiff", "algoGrad", "algoJacobian", "algoIntegrate", "algoTrapz", "algoOde", "algoInterp", "algoPolyFit", "algoPolyEval", "algoPolyRoots", "algoFFT", "algoRandom", "algoBench", "algoComplexity", "algoCompare", "algoCheck", "algoGraphMatrix", "algoDijkstra", "algoFloyd",
        "tokenAt", "tokenCategory", "tokenCheck", "tokenCount", "tokenDump", "tokenIsKeyword", "tokenKeywords", "tokenKinds", "tokenLines", "tokenList", "tokenStats",
        "trim", "trimEnd", "trimStart", "trunc", "type", "typeIs", "unsubscribe", "unwatch",
        "updateDoc", "upper", "utf8CharAt", "utf8Len", "utf8Reverse", "utf8Substr", "utf8ToArray",
        "uuid", "validateDoc", "values", "variance", "volumeContainerCount", "volumeContainers",
        "volumeHasContainer", "volumeMembers", "volumeNames", "volumeParent", "volumePath",
        "volumeSnapshot", "volumeVars", "watch", "weightedMean", "writeFile", "zlibDeflateRaw",
        "zlibInflate", "zlibInflateRaw", "zscore"
    )
    // <rin-keywords:end>

    fun tokenize(lines: List<String>): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        var state = LineState()
        for ((li, text) in lines.withIndex()) {
            state = tokenizeLine(li, text, out, state)
        }
        return out
    }

    private fun tokenizeLine(li: Int, text: String, out: MutableList<RinEditorEngine.Highlight>, state: LineState): LineState {
        var i = 0
        val n = text.length
        var inBlockComment = state.inBlockComment
        while (i < n) {
            val loopStart = i
            if (inBlockComment) {
                val end = text.indexOf("*/", i)
                if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2; inBlockComment = false }
            } else {
                val c = text[i]
                when {
                    c == '/' && i + 1 < n && text[i + 1] == '/' -> { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                    c == '/' && i + 1 < n && text[i + 1] == '*' -> {
                        val end = text.indexOf("*/", i + 2)
                        if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n; inBlockComment = true }
                        else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2 }
                    }
                    c == '"' -> { val end = scanQuoted(text, i, '"'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    // معاملات المقارنة (docs/compare_ops.md): =/= (ليس نفس الكائن) · =/ (نسخة) · /= (≠)
                    // `=//` تبقى = ثم تعليقاً، و `=/*` كذلك (لا تُعدّ =/)
                    text.startsWith("=::=", i) -> { out.add(hl(li, i, i + 4, HighlightKind.OPERATOR)); i += 4 } // =::= نفس الشكل
                    // الأسهم (docs/arrows.md): <== ==> <=>  و {{"[, ]"}} (شكل طباعة القوائم)
                    text.startsWith("<==", i) || text.startsWith("==>", i) || text.startsWith("<=>", i) -> { out.add(hl(li, i, i + 3, HighlightKind.OPERATOR)); i += 3 }
                    text.startsWith("{{\"", i) && text.indexOf("\"}}", i + 3).let { it != -1 && text.indexOf('\n', i).let { nl -> nl == -1 || it < nl } } ->
                        { val e = text.indexOf("\"}}", i + 3) + 3; out.add(hl(li, i, e, HighlightKind.OPERATOR)); i = e }
                    text.startsWith("=/=", i) -> { out.add(hl(li, i, i + 3, HighlightKind.OPERATOR)); i += 3 }
                    c == '=' && i + 1 < n && text[i + 1] == '/' && (i + 2 >= n || (text[i + 2] != '/' && text[i + 2] != '*')) ->
                        { out.add(hl(li, i, i + 2, HighlightKind.OPERATOR)); i += 2 }
                    c == '/' && i + 1 < n && text[i + 1] == '=' -> { out.add(hl(li, i, i + 2, HighlightKind.OPERATOR)); i += 2 }
                    (c == '=' || c == '!' || c == '<' || c == '>') && i + 1 < n && text[i + 1] == '=' ->
                        { out.add(hl(li, i, i + 2, HighlightKind.OPERATOR)); i += 2 }
                    c == '@' -> {
                        val start = i; i++
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_' || text[i] == '.')) i++
                        val word = text.substring(start, i)
                        when {
                            // @tmpl name(params) / @body — قوالب الحلقات (المحرك الأصلي يلوّن المعاملات أيضاً)
                            word == "@tmpl" || word == "@body" -> {
                                out.add(hl(li, start, i, HighlightKind.TEMPLATE_KW))
                                if (word == "@tmpl") {
                                    var j = i
                                    while (j < n && text[j] == ' ') j++
                                    var e = j
                                    while (e < n && (text[e].isLetterOrDigit() || text[e] == '_')) e++
                                    if (e > j) { out.add(hl(li, j, e, HighlightKind.TEMPLATE)); i = e }
                                }
                            }
                            // استعمال @name(...) — اسم متبوع مباشرة بقوس (لا توجّه @container ونحوها قوساً)
                            i < n && text[i] == '(' && word.length > 1 && !word.contains('.') ->
                                out.add(hl(li, start, i, HighlightKind.TEMPLATE))
                            else -> out.add(hl(li, start, i, HighlightKind.AT))
                        }
                    }
                    c == '.' && text.startsWith(".end", i) -> {
                        val start = i; i += 4
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_' || text[i] == '/' || text[i] == '.')) i++
                        out.add(hl(li, start, i, HighlightKind.AT))
                    }
                    // `#[` = مجموعة Set حرفية (docs/shorthand.md)
                    c == '#' && i + 1 < n && text[i + 1] == '[' -> { out.add(hl(li, i, i + 2, HighlightKind.TYPE)); i += 2 }
                    // عائلة # (docs/hash-family.md): #sed #for #in #done #while #sum #do #swap #return #diff #add #ban #to #ignorance
                    c == '#' && i + 1 < n && (text[i + 1].isLetter() || text[i + 1] == '_') -> {
                        val start = i; i++
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        val word = text.substring(start, i)
                        val kind = when {
                            word in hashKeywords -> HighlightKind.KEYWORD
                            word in hashFunctions -> HighlightKind.CALL
                            else -> HighlightKind.IDENT
                        }
                        out.add(hl(li, start, i, kind))
                    }
                    // `!?` = throw · `?!` = input (docs/shorthand.md) — `?!` لا تُلوَّن بعد قيمة (ذاك شرط ثلاثي `cond ?!x : y`)
                    c == '!' && i + 1 < n && text[i + 1] == '?' -> { out.add(hl(li, i, i + 2, HighlightKind.KEYWORD)); i += 2 }
                    c == '?' && i + 1 < n && text[i + 1] == '!' &&
                        text.substring(0, i).trimEnd().lastOrNull().let { p -> p == null || !(p.isLetterOrDigit() || p == '_' || p == ')' || p == ']' || p == '"') } ->
                        { out.add(hl(li, i, i + 2, HighlightKind.CALL)); i += 2 }
                    // `^` = return · `&` = let (docs/shorthand.md)
                    c == '^' || c == '&' -> { out.add(hl(li, i, i + 1, HighlightKind.KEYWORD)); i++ }
                    // `$` = مرادف print (docs/shorthand.md)
                    c == '$' -> { out.add(hl(li, i, i + 1, HighlightKind.KEYWORD)); i++ }
                    c.isDigit() -> { val end = scanNumber(text, i); out.add(hl(li, i, end, HighlightKind.NUMBER)); i = end }
                    c.isLetter() || c == '_' -> {
                        val start = i
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        val word = text.substring(start, i)
                        val kind = when {
                            word in coreKeywords -> HighlightKind.KEYWORD
                            word in builtins && followedByOpenParen(text, i) -> HighlightKind.CALL
                            word in builtins -> HighlightKind.CALL
                            word in containerKeywords -> HighlightKind.TYPE
                            followedByOpenParen(text, i) -> HighlightKind.CALL
                            else -> HighlightKind.IDENT
                        }
                        out.add(hl(li, start, i, kind))
                    }
                    else -> i++
                }
            }
            // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
            if (i <= loopStart) i = loopStart + 1
        }
        return LineState(inBlockComment)
    }
}

// ====================================================================================
// عائلة لغات نمط-C (C/C++، Kotlin، Java، JS/TS) — ماسح واحد مُشترَك بمعاملات لكل لغة.
// ====================================================================================
private object CFamilyLexer {
    fun tokenize(
        lines: List<String>,
        keywords: Set<String>,
        types: Set<String>,
        hashPreprocessor: Boolean,
        jsTemplate: Boolean
    ): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        var state = LineState()
        for ((li, text) in lines.withIndex()) {
            state = tokenizeLine(li, text, keywords, types, hashPreprocessor, jsTemplate, out, state)
        }
        return out
    }

    private fun tokenizeLine(
        li: Int, text: String, keywords: Set<String>, types: Set<String>,
        hashPreprocessor: Boolean, jsTemplate: Boolean,
        out: MutableList<RinEditorEngine.Highlight>, state: LineState
    ): LineState {
        var i = 0
        val n = text.length
        var inBlockComment = state.inBlockComment
        if (hashPreprocessor) {
            val trimmed = text.trimStart()
            if (!inBlockComment && trimmed.startsWith("#")) {
                val start = text.indexOf('#')
                out.add(hl(li, start, n, HighlightKind.PREPROCESSOR))
                return LineState(false)
            }
        }
        while (i < n) {
            val loopStart = i
            if (inBlockComment) {
                val end = text.indexOf("*/", i)
                if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2; inBlockComment = false }
            } else {
                val c = text[i]
                when {
                    c == '/' && i + 1 < n && text[i + 1] == '/' -> { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                    c == '/' && i + 1 < n && text[i + 1] == '*' -> {
                        val end = text.indexOf("*/", i + 2)
                        if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n; inBlockComment = true }
                        else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2 }
                    }
                    c == '"' -> { val end = scanQuoted(text, i, '"'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    c == '\'' -> { val end = scanQuoted(text, i, '\''); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    jsTemplate && c == '`' -> { val end = scanQuoted(text, i, '`'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    c == '@' -> {
                        val start = i; i++
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        out.add(hl(li, start, i, HighlightKind.AT))
                    }
                    c.isDigit() -> { val end = scanNumber(text, i); out.add(hl(li, i, end, HighlightKind.NUMBER)); i = end }
                    c.isLetter() || c == '_' -> {
                        val start = i
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        val word = text.substring(start, i)
                        val kind = when {
                            word in keywords -> HighlightKind.KEYWORD
                            word in types -> HighlightKind.TYPE
                            followedByOpenParen(text, i) -> HighlightKind.CALL
                            else -> HighlightKind.IDENT
                        }
                        out.add(hl(li, start, i, kind))
                    }
                    else -> i++
                }
            }
            // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
            if (i <= loopStart) i = loopStart + 1
        }
        return LineState(inBlockComment)
    }
}

// ====================================================================================
// Python — بلا تعليقات كتلية، مع دعم النصوص الثلاثية '''/""" ممتدة عبر الأسطر.
// ====================================================================================
private object PythonLexer {
    val keywords = setOf(
        "def", "class", "if", "elif", "else", "for", "while", "return", "import", "from", "as",
        "try", "except", "finally", "with", "lambda", "pass", "break", "continue", "global",
        "nonlocal", "yield", "assert", "raise", "in", "is", "not", "and", "or", "None", "True",
        "False", "self", "async", "await", "del"
    )
    val types = setOf("int", "str", "float", "bool", "list", "dict", "set", "tuple", "bytes", "object")

    fun tokenize(lines: List<String>): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        var inTriple: String? = null
        for ((li, text) in lines.withIndex()) {
            inTriple = tokenizeLine(li, text, out, inTriple)
        }
        return out
    }

    private fun tokenizeLine(li: Int, text: String, out: MutableList<RinEditorEngine.Highlight>, tripleState: String?): String? {
        var i = 0
        val n = text.length
        var inTriple = tripleState
        if (inTriple != null) {
            val end = text.indexOf(inTriple, i)
            if (end == -1) { out.add(hl(li, 0, n, HighlightKind.STRING)); return inTriple }
            out.add(hl(li, 0, end + 3, HighlightKind.STRING)); i = end + 3; inTriple = null
        }
        while (i < n) {
            val loopStart = i
            val c = text[i]
            when {
                c == '#' -> { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                (text.startsWith("'''", i) || text.startsWith("\"\"\"", i)) -> {
                    val quote = text.substring(i, i + 3)
                    val end = text.indexOf(quote, i + 3)
                    if (end == -1) { out.add(hl(li, i, n, HighlightKind.STRING)); i = n; inTriple = quote }
                    else { out.add(hl(li, i, end + 3, HighlightKind.STRING)); i = end + 3 }
                }
                c == '"' -> { val end = scanQuoted(text, i, '"'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                c == '\'' -> { val end = scanQuoted(text, i, '\''); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                c == '@' && text.substring(0, i).isBlank() -> { out.add(hl(li, i, n, HighlightKind.AT)); i = n }
                c.isDigit() -> { val end = scanNumber(text, i); out.add(hl(li, i, end, HighlightKind.NUMBER)); i = end }
                c.isLetter() || c == '_' -> {
                    val start = i
                    while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                    val word = text.substring(start, i)
                    val kind = when {
                        word in keywords -> HighlightKind.KEYWORD
                        word in types -> HighlightKind.TYPE
                        followedByOpenParen(text, i) -> HighlightKind.CALL
                        else -> HighlightKind.IDENT
                    }
                    out.add(hl(li, start, i, kind))
                }
                else -> i++
            }
            // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
            if (i <= loopStart) i = loopStart + 1
        }
        return inTriple
    }
}

// ====================================================================================
// ماسح مبسّط للغات الأبسط بنيوياً (SQL/Shell/JSON): كلمات مفتاحية + نصوص + تعليق سطر واحد فقط.
// ====================================================================================
private object SimpleLexer {
    fun tokenizeLineComment(
        lines: List<String>, keywords: Set<String>, lineComment: String?, caseInsensitive: Boolean
    ): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        val kwSet = if (caseInsensitive) keywords.map { it.lowercase() }.toSet() else keywords
        for ((li, text) in lines.withIndex()) {
            var i = 0
            val n = text.length
            while (i < n) {
                val loopStart = i
                val c = text[i]
                when {
                    lineComment != null && text.startsWith(lineComment, i) -> { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                    c == '"' -> { val end = scanQuoted(text, i, '"'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    c == '\'' -> { val end = scanQuoted(text, i, '\''); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                    c == '$' -> {
                        val start = i; i++
                        val braced = i < n && text[i] == '{'
                        if (braced) i++
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        if (braced && i < n && text[i] == '}') i++
                        out.add(hl(li, start, i, HighlightKind.AT))
                    }
                    c.isDigit() -> { val end = scanNumber(text, i); out.add(hl(li, i, end, HighlightKind.NUMBER)); i = end }
                    c.isLetter() || c == '_' -> {
                        val start = i
                        while (i < n && (text[i].isLetterOrDigit() || text[i] == '_')) i++
                        val word = text.substring(start, i)
                        val key = if (caseInsensitive) word.lowercase() else word
                        out.add(hl(li, start, i, if (key in kwSet) HighlightKind.KEYWORD else HighlightKind.IDENT))
                    }
                    else -> i++
                }
                // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
                if (i <= loopStart) i = loopStart + 1
            }
        }
        return out
    }
}

// ====================================================================================
// CSS — قواعد @ + نصوص + أرقام + تعليقات كتلية فقط (لا تعليق سطر واحد في CSS).
// ====================================================================================
private object CssLexer {
    fun tokenize(lines: List<String>): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        var state = LineState()
        for ((li, text) in lines.withIndex()) {
            var i = 0
            val n = text.length
            var inBlockComment = state.inBlockComment
            while (i < n) {
                val loopStart = i
                if (inBlockComment) {
                    val end = text.indexOf("*/", i)
                    if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                    else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2; inBlockComment = false }
                } else {
                    val c = text[i]
                    when {
                        c == '/' && i + 1 < n && text[i + 1] == '*' -> {
                            val end = text.indexOf("*/", i + 2)
                            if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n; inBlockComment = true }
                            else { out.add(hl(li, i, end + 2, HighlightKind.COMMENT)); i = end + 2 }
                        }
                        c == '"' -> { val end = scanQuoted(text, i, '"'); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                        c == '\'' -> { val end = scanQuoted(text, i, '\''); out.add(hl(li, i, end, HighlightKind.STRING)); i = end }
                        c == '@' -> {
                            val start = i; i++
                            while (i < n && (text[i].isLetter() || text[i] == '-')) i++
                            out.add(hl(li, start, i, HighlightKind.AT))
                        }
                        c.isDigit() || (c == '-' && i + 1 < n && text[i + 1].isDigit()) -> {
                            val end = scanNumber(text, if (c == '-') i + 1 else i)
                            out.add(hl(li, i, end, HighlightKind.NUMBER)); i = end
                        }
                        else -> i++
                    }
                }
                // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
                if (i <= loopStart) i = loopStart + 1
            }
            state = LineState(inBlockComment)
        }
        return out
    }
}

// ====================================================================================
// HTML/XML — وسوم <...> بلون At، وسمات نصّية بلون String، تعليقات <!-- -->.
// ====================================================================================
private object HtmlLexer {
    fun tokenize(lines: List<String>): List<RinEditorEngine.Highlight> {
        val out = ArrayList<RinEditorEngine.Highlight>()
        var inComment = false
        for ((li, text) in lines.withIndex()) {
            var i = 0
            val n = text.length
            while (i < n) {
                val loopStart = i
                if (inComment) {
                    val end = text.indexOf("-->", i)
                    if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n }
                    else { out.add(hl(li, i, end + 3, HighlightKind.COMMENT)); i = end + 3; inComment = false }
                } else {
                    val c = text[i]
                    when {
                        text.startsWith("<!--", i) -> {
                            val end = text.indexOf("-->", i + 4)
                            if (end == -1) { out.add(hl(li, i, n, HighlightKind.COMMENT)); i = n; inComment = true }
                            else { out.add(hl(li, i, end + 3, HighlightKind.COMMENT)); i = end + 3 }
                        }
                        c == '<' -> {
                            val end = text.indexOf('>', i)
                            val tagEnd = if (end == -1) n else end + 1
                            out.add(hl(li, i, tagEnd, HighlightKind.AT))
                            // نصوص السمات (attr="value") داخل الوسم بلون منفصل
                            var j = i
                            while (j < tagEnd) {
                                val jStart = j
                                if (text[j] == '"') {
                                    val strEnd = scanQuoted(text, j, '"').coerceAtMost(tagEnd)
                                    out.add(hl(li, j, strEnd, HighlightKind.STRING))
                                    j = strEnd
                                } else j++
                                // حاجز أمان قاطع لحلقة مسح السمات الداخلية أيضًا.
                                if (j <= jStart) j = jStart + 1
                            }
                            i = tagEnd
                        }
                        else -> i++
                    }
                }
                // حاجز أمان قاطع: تقدّم إجباري لكل تكرار مهما كان السبب — يمنع أي تجمّد نهائيًا.
                if (i <= loopStart) i = loopStart + 1
            }
        }
        return out
    }
}

// ------------------------------------------------------------------------------------
// أدوات مسح مشتركة
// ------------------------------------------------------------------------------------

private fun hl(line: Int, start: Int, end: Int, kind: Int) = RinEditorEngine.Highlight(line, start, end, kind)

/** يمسح نصاً محاطاً بـ[quote] بدءاً من [start] (حيث text[start]==quote)، بدعم تهريب `\x`،
 *  ويُرجع الفهرس مباشرة بعد علامة الإغلاق (أو نهاية السطر إن لم يُغلق النص). */
private fun scanQuoted(text: String, start: Int, quote: Char): Int {
    var i = start + 1
    val n = text.length
    while (i < n) {
        val c = text[i]
        if (c == '\\' && i + 1 < n) { i += 2; continue }
        if (c == quote) return i + 1
        i++
    }
    return n
}

private fun scanNumber(text: String, start: Int): Int {
    var i = start
    val n = text.length
    while (i < n && (text[i].isDigit() || text[i] == '.' || text[i] == '_' ||
            text[i] == 'x' || text[i] == 'X' || text[i] == 'b' || text[i] == 'B' ||
            (text[i] in 'a'..'f') || (text[i] in 'A'..'F') ||
            text[i] == 'e' || text[i] == 'E' ||
            ((text[i] == '+' || text[i] == '-') && i > start && (text[i - 1] == 'e' || text[i - 1] == 'E')) ||
            text[i] == 'f' || text[i] == 'F' || text[i] == 'L' || text[i] == 'u' || text[i] == 'U')) i++
    return i
}

private fun followedByOpenParen(text: String, fromIndex: Int): Boolean {
    var j = fromIndex
    val n = text.length
    while (j < n && text[j] == ' ') j++
    return j < n && text[j] == '('
}
