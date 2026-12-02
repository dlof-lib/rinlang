// مولَّد آلياً من rinsyn/spec بواسطة scripts/gen.py — لا تعدّله يدوياً.
#pragma once
namespace rinsyn { namespace tables {
struct Reserved { const char* word; const char* kind; };
inline constexpr Reserved kReserved[] = {
  {"Containers", "Type"},
  {"Group", "Type"},
  {"Section", "Type"},
  {"Translations", "Type"},
  {"Volume", "Type"},
  {"and", "Compare"},
  {"break", "Control"},
  {"container", "Type"},
  {"continue", "Control"},
  {"else", "Control"},
  {"end", "Type"},
  {"false", "Constant"},
  {"file", "Type"},
  {"for", "Control"},
  {"fun", "Keyword"},
  {"if", "Control"},
  {"installation", "Type"},
  {"let", "Keyword"},
  {"link", "Type"},
  {"merge", "Type"},
  {"nil", "Constant"},
  {"or", "Compare"},
  {"pipe", "Type"},
  {"print", "Keyword"},
  {"return", "Control"},
  {"rinopen", "Keyword"},
  {"save", "Type"},
  {"show", "Keyword"},
  {"simplified", "Type"},
  {"text", "Type"},
  {"translation", "Type"},
  {"true", "Constant"},
  {"tying", "Type"},
  {"while", "Control"},
};
inline constexpr int kReservedCount = 34;
inline constexpr const char* const kBuiltins[] = {
  "Addition", "Equal", "Multiplication", "Set", "Subtraction", "abs", "acos", "adler32", "algoBench",
  "algoBracket", "algoCheck", "algoCompare", "algoComplexity", "algoDiff", "algoDijkstra", "algoFFT",
  "algoFloyd", "algoGrad", "algoGraphMatrix", "algoIntegrate", "algoInterp", "algoJacobian", "algoMinimize",
  "algoNewton", "algoOde", "algoPolyEval", "algoPolyFit", "algoPolyRoots", "algoRandom", "algoRoot",
  "algoTrapz", "all", "allDocs", "ansi", "ansiStrip", "any", "apiCall", "apiDelete", "apiGet", "apiHeader",
  "apiInfo", "apiPatch", "apiPost", "apiPut", "apiRegister", "appendFile", "appliedMigrations",
  "arabicNormalize", "arabicStripDiacritics", "argmax", "argmin", "as_error", "as_message", "asin", "assert",
  "assertEq", "atLeast", "atMost", "atan", "atan2", "attachToChat", "audit_check", "audit_clear",
  "audit_count", "audit_emit_denies", "audit_enabled", "audit_entries", "audit_last", "audit_level",
  "audit_limit", "audit_log", "audit_off", "audit_on", "audit_purge", "audit_require", "audit_summary",
  "banner", "bannerDismiss", "bannerError", "bannerInfo", "bannerSuccess", "bannerWarning", "barcode",
  "beginTransaction", "between", "bidi", "blank", "blend", "blendCook", "blendDiff", "blendFn", "blendInto",
  "blendIntoWith", "blendRecipe", "blendWith", "botReply", "botReplyCode", "botReplyMarkdown", "box",
  "buildA", "buildCom", "buildDll", "buildDylib", "buildExe", "buildLib", "buildSo", "bytesFromArray",
  "cacheClear", "cacheDelete", "cacheGet", "cacheHas", "cacheKeys", "cacheSet", "call", "callApi", "callFn",
  "candleByRelation", "candleChain", "candleCount", "candleDepth", "candleExists", "candleInfo",
  "candleLeaves", "candleRelation", "candleRoots", "candleSources", "candleTargets", "candleTree", "capture",
  "captureOutput", "cbrt", "ceil", "charAt", "charByName", "charName", "charNames", "chatHistory",
  "chatMessageCount", "childrenOf", "choose", "chr", "clamp", "clcContainerClose", "clcContainerFileCount",
  "clcContainerFileName", "clcContainerIdentity", "clcContainerMetaName", "clcContainerMetaVersion",
  "clcContainerOpen", "clearChat", "clear_messages", "clockMs", "closeChat", "closeTo", "coalesce",
  "codepoints", "colorAnsi", "colorBlend", "colorComponents", "colorContrast", "colorDarken",
  "colorGrayscale", "colorHsl", "colorHsla", "colorInvert", "colorIsLight", "colorLighten", "colorLuminance",
  "colorMix", "colorParse", "colorRgb", "colorRgba", "colorTextOn", "colorToHsl", "colorToHslaString",
  "colorToRgbaString", "colorValid", "colorWithAlpha", "commitTransaction", "compare", "complex", "concat",
  "confirm", "container", "containerImage", "containerNames", "containerTime", "containerType",
  "containerTypeInfo", "containerTypes", "containersOfType", "contains", "cos", "count", "countDocs",
  "countIf", "crc32", "create", "createIndex", "cumulativeSum", "cxAbs", "cxAdd", "cxArg", "cxConj", "cxCos",
  "cxDiv", "cxEq", "cxExp", "cxImag", "cxIsReal", "cxLog", "cxMul", "cxNeg", "cxNorm", "cxPolar", "cxPow",
  "cxReal", "cxRoots", "cxSin", "cxSqrt", "cxSub", "cxToPolar", "cxToString", "cxUnity", "dataTypes",
  "decAbs", "decAdd", "decAllocate", "decCmp", "decDiv", "decEq", "decFormat", "decIsValid", "decMul",
  "decNeg", "decNormalize", "decPercent", "decPow", "decRound", "decScale", "decSign", "decSub", "decSum",
  "decToNumber", "deepCopy", "deepMerge", "defineContainerType", "defineMigration", "defineRelation",
  "defineSchema", "deleteDoc", "deleteFile", "destroyContainer", "detectScript", "dialogAsk", "dialogClose",
  "dialogInfo", "dialogOpen", "dialogs", "displayWidth", "docFieldSet", "docIdSet", "docIds", "docsWhereIn",
  "dropIndex", "dropSchema", "emit", "empty", "entries", "escape", "every", "exactly", "exit", "exp",
  "exportChat", "extinguish", "extinguishAll", "fail", "fetchIcon", "fetchImage", "fieldTypes", "fileExists",
  "fileIsLocked", "fileLock", "fileRename", "fileSize", "fileSync", "fileUnlock", "filename", "findByIndex",
  "findByRange", "findDoc", "findIf", "findKeyIf", "findMask", "firstKey", "firstOf", "fit", "flatten",
  "floor", "fmtNumber", "fracAbs", "fracAdd", "fracCeil", "fracCmp", "fracContinued", "fracDiv", "fracEq",
  "fracFloor", "fracFromContinued", "fracFromNumber", "fracInv", "fracIsInt", "fracMediant", "fracMul",
  "fracNeg", "fracParts", "fracPow", "fracRound", "fracSub", "fracSum", "fracToNumber", "fracToString",
  "fraction", "fromArabicDigits", "fromEntries", "fullwidth", "geometricMean", "getField", "getPath",
  "getSchema", "gradient", "groupContainerCount", "groupContainers", "groupDigits", "groupHasContainer",
  "groupMembers", "groupNames", "groupParent", "groupPath", "groupSnapshot", "groupVars", "harmonicMean",
  "has", "hasContainer", "hasField", "hasGroup", "hasSection", "hasVolume", "hash", "httpDelete", "httpGet",
  "httpPatch", "httpPost", "httpPut", "httpRequest", "httpSetTimeout", "hyperlink", "imageAnsi", "imageInfo",
  "imageText", "imgAnsi", "imgCircle", "imgClear", "imgCopy", "imgCrop", "imgEllipse", "imgEncode",
  "imgFilter", "imgFlip", "imgFloodFill", "imgFree", "imgFromLog", "imgFromText", "imgGradient", "imgLine",
  "imgLoad", "imgNew", "imgPaste", "imgPixel", "imgPolygon", "imgPrint", "imgRect", "imgResize", "imgSave",
  "imgSize", "imgText", "imgTextSize", "implies", "inRange", "inTransaction", "indentLines", "indexOf",
  "input", "inputNumber", "insertDoc", "iqr", "is", "isArray", "isBool", "isChatTyping", "isContainerType",
  "isFalse", "isFunction", "isInstalled", "isInt", "isMap", "isNil", "isNot", "isNumber", "isRtl",
  "isSorted", "isString", "isTrue", "isType", "isZero", "is_audit", "is_message", "is_token", "join",
  "jsonDecode", "jsonEncode", "keyPoll", "key_conditions", "key_terms", "keys", "kindOf", "lastChatMessage",
  "lastIndexOf", "lastKey", "lastOf", "layoutText", "len", "lengthIs", "lerp", "levenshtein",
  "libraryExport", "light", "links", "listFormat", "listIndexes", "listInstalled", "listRelations", "ln",
  "loadInstalled", "log", "log10", "logClear", "logHistory", "logSave", "lower", "mask", "maskActive",
  "maskAlias", "maskAliases", "maskByNamespace", "maskByTag", "maskChildren", "maskChildrenOf",
  "maskClearRefs", "maskClearTags", "maskCompare", "maskCount", "maskDepth", "maskDescendants", "maskDetach",
  "maskDisable", "maskEnable", "maskExists", "maskHasAllTags", "maskHasAnyTag", "maskHasRef", "maskHasTag",
  "maskInfo", "maskKind", "maskKindCount", "maskKinds", "maskLock", "maskLocked", "maskMembers", "maskNames",
  "maskNamespace", "maskNote", "maskOf", "maskParent", "maskParentGet", "maskParentSet", "maskRef",
  "maskRefs", "maskResolve", "maskRoot", "maskSummary", "maskTag", "maskTags", "maskTarget", "maskUnref",
  "maskUntag", "maskVersion", "matAdd", "matApprox", "matBuild", "matCheck", "matCholesky", "matCond",
  "matDet", "matDiag", "matEig", "matEigSym", "matEigvals", "matEye", "matFormat", "matHadamard",
  "matHilbert", "matInv", "matIs", "matKron", "matLU", "matLstsq", "matMap", "matMul", "matNorm", "matNull",
  "matOnes", "matPinv", "matPow", "matPowerIter", "matQR", "matRandom", "matRank", "matRref", "matSVD",
  "matScale", "matShape", "matSolve", "matSolveIter", "matSub", "matTrace", "matTranspose", "matVandermonde",
  "matZeros", "matches", "max", "maxBy", "maxOf", "mean", "median", "mergeMaps", "mergeSorted", "message",
  "message_body", "message_code", "message_level", "message_log_limit", "message_meta", "message_min_level",
  "message_rank", "message_style", "message_ts", "messages", "min", "minBy", "minOf", "minmax", "mode",
  "movingAverage", "newContainer", "none", "noneOf", "normalize", "notNil", "now", "numVar", "numVarAdd",
  "numVarClear", "numVarConfigure", "numVarDec", "numVarDelete", "numVarDiv", "numVarGet", "numVarHas",
  "numVarHistory", "numVarInc", "numVarInfo", "numVarList", "numVarLock", "numVarMul", "numVarRatio",
  "numVarReset", "numVarRestore", "numVarSet", "numVarSnapshot", "numVarSub", "numVarSwap", "numVarText",
  "numVarUndo", "numVarUnlock", "number", "numberAbsDiff", "numberAcosh", "numberApprox", "numberArith",
  "numberAsinh", "numberAtanh", "numberBinomial", "numberBitAnd", "numberBitGet", "numberBitLength",
  "numberBitNot", "numberBitOr", "numberBitSet", "numberBitToggle", "numberBitXor", "numberBits",
  "numberCatalan", "numberCeilTo", "numberChange", "numberCheck", "numberClassify", "numberCollatz",
  "numberCompare", "numberConst", "numberConsts", "numberCopySign", "numberCosh", "numberCrt",
  "numberCumprod", "numberCumsum", "numberDegrees", "numberDerangements", "numberDiff", "numberDigitSum",
  "numberDigitalRoot", "numberDigits", "numberDigitsTo", "numberDivisors", "numberDivmod",
  "numberDoubleFactorial", "numberErf", "numberErfc", "numberExpm1", "numberExtGcd", "numberFactorial",
  "numberFactors", "numberFib", "numberFloatBits", "numberFloorTo", "numberFormat", "numberFrac",
  "numberFrexp", "numberFromBase", "numberFromBits", "numberFromFloatBits", "numberFromGray",
  "numberFromRoman", "numberFromSI", "numberGamma", "numberGcd", "numberGeoMean", "numberGeom",
  "numberGeomspace", "numberGray", "numberHarmMean", "numberHypot", "numberIcbrt", "numberInRange",
  "numberIntDiv", "numberInvLerp", "numberIsArmstrong", "numberIsCube", "numberIsEven", "numberIsFinite",
  "numberIsInfinite", "numberIsInt", "numberIsNaN", "numberIsNegZero", "numberIsNegative", "numberIsOdd",
  "numberIsPalindrome", "numberIsPerfect", "numberIsPositive", "numberIsPow2", "numberIsPowerOf",
  "numberIsPrime", "numberIsSafeInt", "numberIsSquare", "numberIsTriangular", "numberIsZero", "numberIsqrt",
  "numberKind", "numberLcm", "numberLdexp", "numberLeadingZeros", "numberLinspace", "numberLog",
  "numberLog1p", "numberLogGamma", "numberLucas", "numberMap", "numberMask", "numberMobius", "numberMod",
  "numberModInv", "numberModPow", "numberMovAvg", "numberNextDown", "numberNextPow2", "numberNextPrime",
  "numberNextUp", "numberNormalize", "numberNthPrime", "numberOrdinal", "numberParity", "numberPartitions",
  "numberParts", "numberPercent", "numberPermutations", "numberPolygonal", "numberPopcount",
  "numberPrevPrime", "numberPrimeCount", "numberPrimesBetween", "numberPrimesUpTo", "numberRadians",
  "numberRandom", "numberRandomBool", "numberRandomExp", "numberRandomInt", "numberRandomList",
  "numberRandomNormal", "numberRandomWeighted", "numberReverse", "numberReverseBits", "numberRoot",
  "numberRotl", "numberRotr", "numberRound", "numberSI", "numberSci", "numberShl", "numberShr",
  "numberSigma", "numberSigmoid", "numberSignOf", "numberSinh", "numberSmootherstep", "numberSmoothstep",
  "numberSnap", "numberStats", "numberSubscript", "numberSum", "numberSumRange", "numberSuperscript",
  "numberTanh", "numberToBase", "numberToFloat32", "numberToInt", "numberToRoman", "numberToWords",
  "numberTotient", "numberTrailingZeros", "numberTriangular", "numberTrunc", "numberUlp", "numberWrap",
  "offChat", "omitKeys", "onChat", "oneOf", "openChat", "ord", "orderBy", "outside", "padEnd", "padStart",
  "parentOf", "pattern", "pendingMigrations", "percentile", "pickKeys", "pop", "positive", "pow", "present",
  "printContainer", "printImage", "product", "programError", "programExitCode", "programFailed",
  "programTime", "publish", "push", "qr", "queryDocs", "queryOneDoc", "rainbow", "random", "range", "rank",
  "rawMode", "readFile", "regexFind", "regexFindAll", "regexGroups", "regexReplace", "regexSplit",
  "regexTest", "relate", "relatedDocs", "remove", "removeFieldType", "render", "repeat", "replace",
  "reverse", "reverseText", "rinEdition", "rinVersion", "rms", "rollbackMigration", "rollbackTransaction",
  "round", "run", "runMigration", "scale", "sectionNames", "sectionVars", "seed", "sendMessage",
  "setChatTyping", "setField", "setFieldType", "setPath", "setState", "shapeDiff", "shapeOf", "shift",
  "showSpaces", "siblingsOf", "sign", "sin", "sleepMs", "slice", "slotsOf", "some", "sort", "sortedIndex",
  "spawn", "split", "splitSentences", "sql", "sqlAvg", "sqlCount", "sqlDelete", "sqlExists", "sqlExplain",
  "sqlGroupBy", "sqlGroupSum", "sqlIds", "sqlMax", "sqlMin", "sqlOne", "sqlPluck", "sqlSum", "sqlUpdate",
  "sqlValidate", "sqrt", "stddev", "str", "streamReply", "stripInvisible", "style", "subscribe", "substr",
  "sum", "tan", "time", "timerInfo", "timerList", "toArabicDigits", "toBool", "toHex", "toNumber",
  "toString", "token", "tokenAt", "tokenCategory", "tokenCheck", "tokenCount", "tokenDump", "tokenIsKeyword",
  "tokenKeywords", "tokenKinds", "tokenLines", "tokenList", "tokenStats", "tokenType", "token_age",
  "token_clear", "token_event", "token_expired", "token_has", "token_has_all", "token_has_any", "token_id",
  "token_list", "token_load", "token_meta", "token_narrow", "token_ok", "token_purge_expired",
  "token_refresh", "token_remaining", "token_require", "token_require_ok", "token_revoke", "token_revoked",
  "token_scopes", "token_secret", "token_store", "token_subject", "tokenizeWords", "tokens", "topN", "trim",
  "trimEnd", "trimStart", "trunc", "truncateWidth", "txDepth", "type", "typeError", "typeIs", "uchr",
  "unescape", "uniqueBy", "unsubscribe", "unwatch", "uord", "updateDoc", "upper", "utf8CapFirst",
  "utf8CharAt", "utf8Len", "utf8LowFirst", "utf8Pad", "utf8Reverse", "utf8Substr", "utf8ToArray", "utf8Trim",
  "utf8TrimEnd", "utf8TrimStart", "uuid", "validateContainer", "validateDoc", "values", "variance", "vecAdd",
  "vecAngle", "vecCross", "vecDist", "vecDot", "vecLinspace", "vecNorm", "vecNormalize", "vecProject",
  "vecScale", "vecSub", "vecSum", "volumeContainerCount", "volumeContainers", "volumeHasContainer",
  "volumeMembers", "volumeNames", "volumeParent", "volumePath", "volumeSnapshot", "volumeVars", "watch",
  "weightedMean", "wrapText", "writeFile", "xor", "zlibDeflateRaw", "zlibInflate", "zlibInflateRaw",
  "zscore",
};
inline constexpr int kBuiltinsCount = 987;

inline constexpr const char* const kContextualCore[] = {
  "abort", "accept", "base", "bell", "burns", "dec", "define", "dialog", "extend", "fuse", "gauge", "inc",
  "label", "lap", "lens", "pause", "post", "pre", "rearm", "rebase", "reckon", "redo", "restart", "resume",
  "rewind", "ring", "stone", "tape", "tick", "timer", "touch", "trial", "unbell", "undo", "unval", "val",
  "where", "within",
};
inline constexpr int kContextualCoreCount = 38;

inline constexpr const char* const kOopWords[] = {
  "abstract", "class", "constructor", "enum", "extends", "final", "get", "implements", "init", "instanceof",
  "interface", "new", "override", "private", "protected", "public", "self", "set", "static", "struct",
  "super", "trait", "uses",
};
inline constexpr int kOopWordsCount = 23;

inline constexpr const char* const kFlowWords[] = {
  "achieve", "case", "catch", "defer", "each", "elif", "elseif", "finally", "goal", "ifnot", "loop", "match",
  "nobreak", "otherwise", "repeat", "rethrow", "retry", "throw", "try", "unless", "until", "when",
};
inline constexpr int kFlowWordsCount = 22;

inline constexpr const char* const kLoopModifiers[] = {
  "as", "by", "chain", "cross", "desc", "distinct", "downto", "every", "flat", "from", "in", "limit", "on",
  "pairs", "reversed", "skip", "sorted", "step", "take", "times", "to", "unique", "until", "where", "window",
  "yield", "zip",
};
inline constexpr int kLoopModifiersCount = 27;

inline constexpr const char* const kReducers[] = {
  "all", "any", "avg", "count", "first", "last", "max", "min", "product", "sum",
};
inline constexpr int kReducersCount = 10;

inline constexpr const char* const kNamespaceTypes[] = {
  "Env", "Set",
};
inline constexpr int kNamespaceTypesCount = 2;

inline constexpr const char* const kBlockTags[] = {
  "AUKT", "Containers", "Everything", "Group", "Object", "Program", "Section", "Translations", "Volume",
  "abstract", "achieve", "allow", "api", "audio", "background", "block", "body", "box", "button",
  "calculator", "card", "case", "chatbot", "checkbox", "class", "code_editor", "column", "condition",
  "container", "data", "date", "deny", "description", "direction", "distinct", "divider", "doc", "document",
  "dropdown", "each", "effect", "element", "elif", "elseif", "emit", "end", "enum", "event", "extends",
  "file", "final", "function", "get", "goal", "grid", "ifnot", "image", "implements", "import", "input",
  "installation", "instanceof", "interface", "item", "kind", "link", "list", "listitem", "loop", "make",
  "match", "merge", "modal", "need", "object", "on", "otherwise", "output", "override", "pipe", "plus",
  "popup", "portal", "private", "progress", "protected", "public", "radio", "retry", "reversed", "route",
  "row", "save", "search", "select", "self", "set", "sidebar", "simplified", "slider", "slot", "state",
  "static", "strict", "struct", "style", "super", "switch", "table", "tabs", "theme", "time", "tmpl", "top",
  "trait", "translation", "tying", "unless", "until", "use", "uses", "version", "video", "view", "warp",
  "when", "yield",
};
inline constexpr int kBlockTagsCount = 127;

inline constexpr const char* const kHashWords[] = {
  "#add", "#ban", "#diff", "#do", "#done", "#for", "#ignorance", "#in", "#return", "#sed", "#sum", "#swap",
  "#to", "#while",
};
inline constexpr int kHashWordsCount = 14;

inline constexpr const char* const kLibModules[] = {
  "animation.og.rin", "archivekit.og.rin", "astwalk.og.rin", "behaviorkit.og.rin", "boat.og.rin",
  "bob.og.rin", "cachekit.og.rin", "channel47.og.rin", "collections.og.rin", "colors.og.rin",
  "compiler_clude.og.rin", "config.og.rin", "csv.og.rin", "data.og.rin", "envkit.og.rin", "events.og.rin",
  "extdb.og.rin", "format.og.rin", "functional.og.rin", "game.og.rin", "geometry.og.rin", "gorinkit.og.rin",
  "graph.og.rin", "gridkit.og.rin", "httpkit.og.rin", "indsinicons.og.rin", "indsinweb.og.rin",
  "inputkit.og.rin", "iterkit.og.rin", "jsonkit.og.rin", "langkit.og.rin", "layout.og.rin", "lexkit.og.rin",
  "logger.og.rin", "loopkit.og.rin", "loopstats.og.rin", "maskkit.og.rin", "math.og.rin", "matrix.og.rin",
  "movingmask.og.rin", "nlpkit.og.rin", "numbers.og.rin", "objectkit.og.rin", "oglang.og.rin",
  "opskit.og.rin", "packkit.og.rin", "pagination.og.rin", "parsekit.og.rin", "passkit.og.rin",
  "passkitcrypt.og.rin", "passkitdb.og.rin", "passkitlang.og.rin", "physics.og.rin", "piano.og.rin",
  "previewkit.og.rin", "query.og.rin", "queue.og.rin", "relyRIN.og.rin", "requirekit.og.rin", "rinai.og.rin",
  "rindf.og.rin", "ringo.og.rin", "rinml.og.rin", "rintest.og.rin", "rinxg.og.rin", "rinzip.og.rin",
  "router.og.rin", "runkit.og.rin", "search.og.rin", "seqkit.og.rin", "sortkit.og.rin", "stack.og.rin",
  "stats_plus.og.rin", "strings.og.rin", "syskit.og.rin", "tree.og.rin", "units.og.rin", "urlkit.og.rin",
  "validate.og.rin", "validate_plus.og.rin", "wesscode.og.rin",
};
inline constexpr int kLibModulesCount = 81;

inline constexpr const char* const kPpDirectives[] = {
  "alias", "assert", "container", "define", "elif", "else", "endcontainer", "endif", "endrepeat", "error",
  "forge", "if", "ifdef", "ifndef", "include", "make", "pragma", "repeat", "unalias", "undef", "warning",
  "with",
};
inline constexpr int kPpDirectivesCount = 22;

struct Shortcut { const char* from; const char* to; };
inline constexpr Shortcut kPpShortcuts[] = {{"ct", "container"}, {"def", "define"}, {"ei", "elif"}, {"el", "else"}, {"endct", "endcontainer"}, {"endrep", "endrepeat"}, {"err", "error"}, {"fi", "endif"}, {"ifd", "ifdef"}, {"ifn", "ifndef"}, {"inc", "include"}, {"mk", "make"}, {"once", "pragma once"}, {"rep", "repeat"}, {"un", "undef"}, {"warn", "warning"}, {"wi", "with"}};
inline constexpr int kPpShortcutsCount = 17;
inline constexpr const char* const kPpBuiltinMacros[] = {
  "__CAT", "__CONTAINER_DEPTH__", "__CONTAINER_KIND__", "__CONTAINER__", "__COUNTER__", "__FILE__",
  "__FORGE_DESC__", "__FORGE_NAME__", "__FORGE_VERSION__", "__INDEX__", "__LINE__", "__OS__", "__RIN_PP__",
  "__STR", "__TARGET__", "__VA_ARGS__",
};
inline constexpr int kPpBuiltinMacrosCount = 16;

inline constexpr const char* kPpPrefix = "RIN___";
inline constexpr const char* const kNamespaces[] = {
  "Autoload", "Env", "Intent", "Navigation", "Services", "Set", "app", "artifact", "automation", "bytes",
  "container", "cpp", "dur", "fetch", "fs", "game", "icons", "indsin", "json", "lang", "links", "log",
  "main", "make", "message", "net", "ns", "oop", "pkg", "ring", "rinlib", "rintwist", "sec", "semver",
  "slab", "time", "timers", "url", "zip",
};
inline constexpr int kNamespacesCount = 39;

struct NsMembers { const char* ns; const char* const* members; int count; };
inline constexpr const char* const kNs_Autoload[] = {"clear", "dir", "include", "isLoaded", "load", "loaded", "loaders", "register", "unregister"};
inline constexpr const char* const kNs_Env[] = {"all", "bool", "float", "get", "has", "int", "list", "load", "loaded", "parse", "require", "set", "unset"};
inline constexpr const char* const kNs_Intent[] = {"actions", "add", "atomic", "clamp", "confirm", "core", "delete", "extra", "guard", "guards", "hidden", "hide", "pause", "remove", "resume", "reveal", "send", "total", "unguard", "unhide", "valid", "with"};
inline constexpr const char* const kNs_Navigation[] = {"back", "canBack", "clear", "confirm", "current", "guard", "guardInfo", "history", "params", "pause", "re", "reload", "replace", "resume", "unguard"};
inline constexpr const char* const kNs_Services[] = {"alias", "bind", "call", "count", "extend", "flush", "forget", "fromContainer", "get", "has", "info", "instance", "make", "names", "reset", "singleton", "tag", "tagged", "tags"};
inline constexpr const char* const kNs_Set[] = {"add", "addAll", "all", "any", "clear", "clone", "contains", "copy", "diff", "difference", "each", "empty", "equals", "every", "filter", "first", "forEach", "from", "has", "hasAll", "hasAny", "intersect", "intersection", "isDisjoint", "isEmpty", "isSubset", "isSuperset", "join", "last", "len", "length", "map", "max", "min", "of", "pop", "reduce", "remove", "removeAll", "retain", "size", "some", "sorted", "sum", "symDiff", "toArray", "union"};
inline constexpr const char* const kNs_app[] = {"bump", "changelog", "export", "fromUrin", "head", "info", "inject", "list", "manifest", "open", "pack", "pick", "robots", "sitemap", "urin", "validate"};
inline constexpr const char* const kNs_artifact[] = {"info"};
inline constexpr const char* const kNs_automation[] = {"batch", "chain", "retry", "sequence", "sleepMs", "timeIt"};
inline constexpr const char* const kNs_bytes[] = {"decode", "encode", "size"};
inline constexpr const char* const kNs_container[] = {"ancestors", "appBump", "appChangelog", "appExport", "appFromUrin", "appHead", "appInfo", "appInject", "appList", "appManifest", "appOpen", "appPack", "appPick", "appRobots", "appSitemap", "appUrin", "appValidate", "append", "artifact.info", "attempt", "avg", "blend", "byKind", "checksum", "childCount", "childrenOf", "clearFields", "clone", "contains", "cook", "copyField", "count", "countBy", "current", "decr", "defaults", "deleteField", "depth", "descendants", "diff", "distinct", "dropRecipe", "each", "empty", "ensure", "entries", "equals", "exists", "exportCsv", "exportToFile", "fieldNames", "fieldType", "fields", "fieldsOfType", "filter", "find", "findField", "fromJson", "get", "getOr", "getPath", "groupBy", "has", "hasChildren", "history", "importFromFile", "incr", "info", "isLocked", "kind", "leaves", "lock", "logEvent", "make.barcode", "make.file", "make.qr", "max", "mergeFields", "mergeFrom", "min", "moveField", "names", "omit", "pack", "paginate", "parent", "path", "pick", "pluck", "pop", "push", "query", "recipe", "recipeInfo", "recipes", "remove", "removeAll", "rename", "renameField", "requireFields", "restore", "roots", "search", "set", "setDefault", "setPath", "siblings", "size", "snapshot", "sortBy", "stats", "sum", "summary", "toCsv", "toJson", "toRows", "toggle", "top", "transaction", "tree", "unlock", "unpack", "unzip", "unzipAll", "update", "validate", "valuesOf", "zip", "zipAll", "zipInfo"};
inline constexpr const char* const kNs_cpp[] = {"call", "callNum", "compile", "enabled", "eval", "exec", "has", "header", "info", "lib", "load", "run", "unload"};
inline constexpr const char* const kNs_dur[] = {"abs", "add", "cmp", "fmt", "of", "parse", "parts", "scale", "sub", "text", "valid"};
inline constexpr const char* const kNs_fetch[] = {"clearCookies", "download", "json", "request", "text"};
inline constexpr const char* const kNs_fs[] = {"extensionStats", "find", "grep", "hash", "lineCount", "scanDir", "tail"};
inline constexpr const char* const kNs_game[] = {"active", "bell", "box", "cell", "clear", "close", "fill", "flush", "frame", "headless", "init", "isTTY", "key", "keys", "now", "put", "render", "size", "sleep", "snapshot", "title", "wait"};
inline constexpr const char* const kNs_icons[] = {"fromApi", "fromUrl", "has", "import", "importPack", "names", "path", "svg"};
inline constexpr const char* const kNs_indsin[] = {"run"};
inline constexpr const char* const kNs_json[] = {"canonical", "diff", "equals", "flatten", "get", "has", "into", "lines", "mergeDeep", "minify", "parse", "patch", "pretty", "query", "readFile", "remove", "set", "stringify", "stringifyStrict", "toLines", "tryParse", "type", "unflatten", "valid", "validate", "writeFile"};
inline constexpr const char* const kNs_lang[] = {"check", "isBuiltin", "split"};
inline constexpr const char* const kNs_links[] = {"add", "by", "clear", "count", "has", "ids", "names", "remove", "target"};
inline constexpr const char* const kNs_log[] = {"countBy", "detectSpikes", "extractIPs", "extractTimestamps", "filterLines", "levelCounts", "parseCommonLog", "parseLines", "topN"};
inline constexpr const char* const kNs_main[] = {"lock", "lock.env", "lock.get", "lock.has", "lock.mask", "lock.names", "lock.open", "lock.remove", "lock.report", "lock.reset", "lock.restore", "lock.seal", "lock.set", "lock.status", "lock.store"};
inline constexpr const char* const kNs_make[] = {"api", "api.clearCache", "api.download", "audio", "audio.info", "audio.stop", "barcode", "file", "filename", "hash", "image.removeBg", "image.text", "media.tools", "ocr", "qr", "uuid", "video", "video.info", "video.stop", "video.thumbnail"};
inline constexpr const char* const kNs_message[] = {"delete", "from_callapi", "get", "layer_bind", "layer_info", "patch", "post", "put"};
inline constexpr const char* const kNs_net[] = {"basicAuth", "buildQuery", "checkUrls", "cidrContains", "cidrInfo", "dnsQuery", "domainOf", "download", "fetch", "get", "getJson", "getTimeout", "head", "headers", "hostname", "httpStatusText", "intToIp", "ipInfo", "ipToInt", "ipVersion", "isOnline", "isPrivateIp", "isUp", "isValidDomain", "isValidEmail", "isValidIPv4", "isValidIPv6", "isValidMac", "isValidPort", "isValidUrl", "joinUrl", "localIPs", "measure", "parseHeaders", "parseQuery", "parseUrl", "portService", "post", "postJson", "publicIp", "resolve", "reverseDns", "servicePort", "setTimeout", "status", "tcpCheck", "tcpPing", "tcpSend", "urlDecode", "urlEncode", "whois"};
inline constexpr const char* const kNs_ns[] = {"call", "capabilities", "fields", "get", "has", "kind", "members", "parent", "paths", "set", "snapshot", "transaction"};
inline constexpr const char* const kNs_oop[] = {"__curryStep", "__partialCall", "abstractMethods", "access", "ancestors", "apply", "arity", "assign", "bind", "bindAll", "bindProperty", "bindTwoWay", "bindView", "boundTo", "call", "callStatic", "callWith", "children", "className", "classes", "clone", "compare", "curry", "deepClone", "delete", "descendants", "describe", "emit", "entries", "equals", "exists", "extend", "fields", "filterBy", "findBy", "freeze", "fromContainer", "fromMap", "get", "groupBy", "hasField", "hasMethod", "hasProperty", "hasSingleton", "hasStatic", "hash", "implements", "inspect", "interfaces", "is", "isAbstract", "isBound", "isClass", "isFinal", "isFrozen", "isInstance", "isInterface", "isStruct", "isSubclass", "isTrait", "listeners", "max", "methods", "min", "new", "newWith", "observe", "observers", "off", "omit", "on", "once", "params", "parent", "partial", "peek", "pick", "pluck", "poke", "properties", "resetSingleton", "same", "set", "signature", "singleton", "sort", "sortBy", "staticFields", "staticGet", "staticMethods", "staticSet", "syncLinks", "toContainer", "toMap", "toString", "traits", "typeOf", "unbind", "unobserve", "unobserveAll", "watchContainer"};
inline constexpr const char* const kNs_pkg[] = {"api", "apiFile", "checksum", "depOrder", "manifest", "parseManifest", "readManifest", "scaffold", "validateManifest"};
inline constexpr const char* const kNs_ring[] = {"add", "addAll", "at", "cap", "clear", "count", "fire", "first", "full", "items", "last", "new", "off", "on", "once", "reset", "size", "topics"};
inline constexpr const char* const kNs_rinlib[] = {"check", "discover", "exists", "files", "fingerprint", "graph", "has", "hasNative", "info", "json", "kind", "libraries", "list", "manifest", "native", "nativeInfo", "packages", "path", "read", "resolve", "scaffold", "tokens", "verify", "xml"};
inline constexpr const char* const kNs_rintwist[] = {"fmt", "get", "rsf", "stack"};
inline constexpr const char* const kNs_sec[] = {"aesGcmOpen", "aesGcmSeal", "base64Decode", "base64Encode", "constantTimeEqual", "crc32", "hexDecode", "hexEncode", "hmacSha256", "md5", "passwordStrength", "pbkdf2Sha256", "randomToken", "rot13", "sha256", "xorCipher"};
inline constexpr const char* const kNs_semver[] = {"bump", "compare", "diff", "eq", "gt", "lt", "maxSatisfying", "parse", "satisfies", "sort", "valid", "validRange"};
inline constexpr const char* const kNs_slab[] = {"args", "imports", "isImported", "main", "stack"};
inline constexpr const char* const kNs_time[] = {"add", "advance", "after", "ago", "before", "between", "config", "daysIn", "diff", "elapsed", "endOf", "format", "freeze", "fromHijri", "frozen", "hijri", "human", "is", "isLeap", "max", "measure", "min", "ms", "now", "of", "parse", "range", "same", "sleep", "span", "startOf", "stopwatch", "sub", "unfreeze", "unix", "utc", "valid", "zone", "zones"};
inline constexpr const char* const kNs_timers[] = {"after", "at", "cancel", "clear", "every", "expire", "list", "next", "pending", "persist", "run", "tick", "ttl"};
inline constexpr const char* const kNs_url[] = {"build", "decode", "encode", "join", "params", "parse", "query", "valid"};
inline constexpr const char* const kNs_zip[] = {"add", "bytes", "combine", "comment", "create", "exists", "extract", "find", "gunzip", "gunzipFile", "gzip", "gzipFile", "info", "list", "read", "readJson", "remove", "rename", "test", "unbytes"};
inline constexpr NsMembers kNsMembers[] = {
  {"Autoload", kNs_Autoload, 9},
  {"Env", kNs_Env, 13},
  {"Intent", kNs_Intent, 22},
  {"Navigation", kNs_Navigation, 15},
  {"Services", kNs_Services, 19},
  {"Set", kNs_Set, 47},
  {"app", kNs_app, 16},
  {"artifact", kNs_artifact, 1},
  {"automation", kNs_automation, 6},
  {"bytes", kNs_bytes, 3},
  {"container", kNs_container, 130},
  {"cpp", kNs_cpp, 13},
  {"dur", kNs_dur, 11},
  {"fetch", kNs_fetch, 5},
  {"fs", kNs_fs, 7},
  {"game", kNs_game, 22},
  {"icons", kNs_icons, 8},
  {"indsin", kNs_indsin, 1},
  {"json", kNs_json, 26},
  {"lang", kNs_lang, 3},
  {"links", kNs_links, 9},
  {"log", kNs_log, 9},
  {"main", kNs_main, 15},
  {"make", kNs_make, 20},
  {"message", kNs_message, 8},
  {"net", kNs_net, 51},
  {"ns", kNs_ns, 12},
  {"oop", kNs_oop, 101},
  {"pkg", kNs_pkg, 9},
  {"ring", kNs_ring, 18},
  {"rinlib", kNs_rinlib, 24},
  {"rintwist", kNs_rintwist, 4},
  {"sec", kNs_sec, 16},
  {"semver", kNs_semver, 12},
  {"slab", kNs_slab, 5},
  {"time", kNs_time, 39},
  {"timers", kNs_timers, 13},
  {"url", kNs_url, 8},
  {"zip", kNs_zip, 20},
};
inline constexpr int kNsMembersCount = 39;
}} // namespace rinsyn::tables
