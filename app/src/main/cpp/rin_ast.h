#pragma once
#include "rin_common.h"
#include <memory>
#include <vector>

namespace rin {

// ---- Expressions ----
// وسم نوع (kind tag) لكل نوع Expr فرعي — يُضبَط مرة واحدة في مُنشئ كل نوع فرعي (أدناه) ويُستخدَم في
// Interpreter::evaluate() (rin_interpreter.cpp) لاختيار المعالج عبر switch على عدد صحيح بدلاً من
// سلسلة فحوصات dynamic_pointer_cast المتعاقبة (كل فحص RTTI مكلف، وكانت السلسلة القديمة تفحص حتى
// 18 نوعاً بالتتابع لكل عبارة evaluate() واحدة). هذا تحسين أداء بحت: كل نوع فرعي هنا يرث Expr
// مباشرة (بلا أي تفرّع متعدد المستويات)، فالوسم يطابق النوع الفعلي دوماً ولا يغيّر أي سلوك.
enum class ExprKind {
    Literal, Variable, Assign, Binary, Logical, Conditional, Unary, Call, Array, Map,
    Index, IndexSet, Get, Set, MethodCall, Lambda, CallValue, Goal,
    PatternAssign, // [a, b] = [b, a];  (let+: docs/let-plus.md)
    Unknown // للأنواع غير المُوسَّمة (لا يوجد حالياً)؛ يقع في الفرع الاحتياطي (dynamic_pointer_cast)
};

struct Expr {
    virtual ~Expr() = default;
    int line = 0;
    // اسم exprKind (وليس kind) عمداً: LiteralExpr أدناه يملك مسبقاً حقلاً باسم kind (من نوع مختلف
    // تماماً: LiteralExpr::Kind لتمييز NUMBER/STRING/BOOL/NIL) -- لو سُمِّي هذا الحقل kind لتصادم
    // مع ذلك الحقل الموروث بالاسم (يحجب أحدهما الآخر ضمن LiteralExpr) رغم اختلاف النوعين تماماً.
    ExprKind exprKind = ExprKind::Unknown;
};
using ExprPtr = std::shared_ptr<Expr>;

struct LiteralExpr : Expr {
    enum class Kind { NUMBER, STRING, BOOL, NIL } kind;
    double number = 0.0;
    std::string str;
    bool boolean = false;
    LiteralExpr() { exprKind = ExprKind::Literal; }
};

struct VariableExpr : Expr {
    std::string name;
    VariableExpr() { exprKind = ExprKind::Variable; }
};

struct AssignExpr : Expr {
    std::string name;
    ExprPtr value;
    AssignExpr() { exprKind = ExprKind::Assign; }
};

struct BinaryExpr : Expr {
    ExprPtr left;
    TokenType op;
    ExprPtr right;
    BinaryExpr() { exprKind = ExprKind::Binary; }
};

struct LogicalExpr : Expr {
    ExprPtr left;
    TokenType op; // AND / OR
    ExprPtr right;
    LogicalExpr() { exprKind = ExprKind::Logical; }
};

struct ConditionalExpr : Expr {
    ExprPtr condition;
    ExprPtr whenTrue;
    ExprPtr whenFalse;
    ConditionalExpr() { exprKind = ExprKind::Conditional; }
};

struct UnaryExpr : Expr {
    TokenType op;
    ExprPtr right;
    UnaryExpr() { exprKind = ExprKind::Unary; }
};

// ---- Generics (docs/generics.md) ----
// <T> أو <T: Bound> في ترويسة class/struct/interface/trait/fun. bound فارغ = بلا قيد.
struct TypeParam {
    std::string name;
    std::string bound;
};

struct CallExpr : Expr {
    CallExpr() { exprKind = ExprKind::Call; }
    std::string callee;
    std::vector<ExprPtr> args;
    std::vector<std::string> typeArgs; // Generics: Box<Int>(5) / identity<String>("x") — فارغة = استدلال

    // ---- RinFlow (see rin_interpreter.h: FlowGraph/FlowNode/PipelineTracer) ----
    // Set only by Parser::pipeline() when this CallExpr was produced by desugaring a `|>` stage
    // (never for an ordinary `f(x)` call written directly by the user). This does NOT change what
    // gets executed -- a piped chain still evaluates as plain nested calls exactly as before -- it
    // only lets Interpreter::evaluate() *recognize*, after the fact, that a given CallExpr chain
    // came from `|>` so it can optionally drive it through the Flow engine when a flow session is
    // active. Nothing reads these fields unless a flow session is armed (see
    // Interpreter::runProgramAsFlow), so ordinary `rin::Interpreter::run()` behaves identically to
    // before this field existed.
    bool isPipelineNode = false;
    // Set once, on the outermost CallExpr of a whole `a |> b() |> c()` chain (i.e. the Expr that
    // Parser::pipeline() ultimately returns), never on the intermediate stages nested inside it.
    bool isPipelineRoot = false;
    // Number of `|>` stages in the chain rooted at this CallExpr (only meaningful when
    // isPipelineRoot is true). Does not count the original left-most input expression itself.
    int pipelineStageCount = 0;
};

// [1, 2, 3] -> مصفوفة (array)
struct ArrayExpr : Expr {
    std::vector<ExprPtr> elements;
    ArrayExpr() { exprKind = ExprKind::Array; }
};

// { key: value, ... } -> قاموس (map)
struct MapEntry { ExprPtr key; ExprPtr value; };
struct MapExpr : Expr {
    std::vector<MapEntry> entries;
    MapExpr() { exprKind = ExprKind::Map; }
};

// object[index] -> قراءة عنصر من مصفوفة/قاموس/نص
struct IndexExpr : Expr {
    ExprPtr object;
    ExprPtr index;
    IndexExpr() { exprKind = ExprKind::Index; }
};

// object[index] = value -> كتابة/تعديل عنصر في مصفوفة أو قاموس
struct IndexSetExpr : Expr {
    ExprPtr object;
    ExprPtr index;
    ExprPtr value;
    IndexSetExpr() { exprKind = ExprKind::IndexSet; }
};

// ---- OOP: classes/structs/enums (additive expression nodes) ----
// object.name -> قراءة حقل (field) من كائن (class instance) أو قيمة من مفتاح (map) أو دالة مرتبطة
// (bound method) إن كان الاسم اسم دالة معرَّفة داخل صنف الكائن بدل حقل. انظر rin_interpreter.cpp:
// evaluate(GetExpr).
struct GetExpr : Expr {
    ExprPtr object;
    std::string name;
    GetExpr() { exprKind = ExprKind::Get; }
};

// object.name = value -> كتابة/تعديل حقل داخل كائن (class/struct instance) أو مفتاح داخل map.
struct SetExpr : Expr {
    ExprPtr object;
    std::string name;
    ExprPtr value;
    SetExpr() { exprKind = ExprKind::Set; }
};

// object.method(args...) -> نداء دالة (method) مرتبطة بكائن (self مربوطة تلقائياً بداخلها)، أو
// نداء حقل يحمل قيمة دالة (callback مخزَّن في حقل عادي). عقدة منفصلة عن CallExpr لأن callee في
// CallExpr اسم بسيط (IDENT) فقط دائماً (انظر Parser::call()) — هذه العقدة تحديداً لأشكال receiver.method(...).
struct MethodCallExpr : Expr {
    ExprPtr object;
    std::string method;
    std::vector<ExprPtr> args;
    std::vector<std::string> typeArgs; // Generics: obj.map<Int>(f)
    MethodCallExpr() { exprKind = ExprKind::MethodCall; }
};

// fun(params) { body } used as a VALUE (not a top-level/statement declaration) -> an anonymous
// function literal, e.g. `let add = fun(a, b) { return a + b; };`, `arr.push(fun(x) { return x*2; })`,
// or `{ "greet": fun(n) { return "hi " + n; } }` as a map entry. Parsed only where an expression is
// expected (Parser::primary()); `fun name(...) { ... }` at the START of a statement is still always
// the existing named FunctionStmt declaration (Parser::declaration()/functionDeclaration()), so this
// is purely additive and never changes how any existing 'fun' statement parses. Reuses FunctionStmt
// as the declaration payload so the interpreter can build the exact same Callable it already builds
// for named functions (see Interpreter::execute(FunctionStmt) vs evaluate(LambdaExpr) in
// rin_interpreter.cpp) -- only difference is the closure is captured as a VALUE right where the
// literal appears, instead of being bound to a name in the enclosing scope.
struct LambdaExpr : Expr {
    std::shared_ptr<struct FunctionStmt> decl;
    LambdaExpr() { exprKind = ExprKind::Lambda; }
};

// callee_expr(args...) where callee_expr is NOT a plain name -> calling the function VALUE an
// arbitrary expression evaluates to, e.g. `arr[0]()`, `(fun(x) { return x; })(1)`, `getFn()()`.
// A plain `name(...)` callee still always becomes the existing CallExpr (string callee, needed so
// natives/namespace calls and classes keep resolving exactly as before -- see Parser::call() in
// rin_parser.cpp); this node only exists for the case that used to be a hard parse error ("only
// functions can be called"), so it is purely additive and never changes how any previously-valid
// program parses.
struct CallValueExpr : Expr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
    CallValueExpr() { exprKind = ExprKind::CallValue; }
};

// ---- Statements ----
// وسم نوع (kind tag) لكل نوع Stmt فرعي، بنفس فلسفة ExprKind أعلاه بالضبط: يُستخدَم في
// Interpreter::execute() لاختيار المعالج عبر switch بدل سلسلة dynamic_pointer_cast متتابعة (كانت
// تصل حتى 69 فحصاً متتابعاً لعبارة واحدة). ملاحظة MakeStmt: يرث ContainerStmt (وليس Stmt مباشرة)
// وتُنفَّذه نفس حالة الـ switch الخاصة بـ ContainerStmt تماماً كما كان الفحص الأصلي
// (dynamic_pointer_cast<ContainerStmt> كان يُطابق كائنات MakeStmt أيضاً)، فلا وسم Kind خاصاً به هنا
// عمداً -- يبقى stmtKind = ContainerStmt لكائنات MakeStmt (مُنشئ MakeStmt لا يُعدِّله).
enum class StmtKind {
    ExpressionStmt, PrintStmt, LogStmt, PrintImageStmt, LetStmt, ReckonStmt, BlockStmt, IfStmt, WhileStmt,
    ForStmt, ForInStmt, PlusConditionStmt, FunctionStmt, ClassStmt, EnumStmt, MatchStmt,
    AchieveStmt, ReturnStmt, BreakStmt, ContinueStmt, TryCatchStmt, ThrowStmt, TextStmt,
    ContainerStmt, MaskStmt, LifecycleHookStmt, StateDeclStmt, SlotDeclStmt, EmitStmt,
    EventHandlerStmt, DependencyStmt, ContainerGroupStmt, VolumeStmt, ProgramStmt, StopStmt,
    SectionStmt, TranslationsStmt, TranslationStmt, LinkStmt, LinkIdDeclStmt, TyingStmt,
    MergeStmt, InstallationStmt, SaveStmt, RowStmt, StyleStmt, DocumentStmt, FileStmt,
    RouteStmt, ImportStmt, ImportSelectedStmt, ViewStmt, UiBindingStmt, WarpStmt, ThemeStmt,
    ObjectLiteralStmt, ViewPrintObjectStmt,
    LiveDeclStmt, BellStmt, TrialStmt, LiveActionStmt, // المتغيرات الحيّة (docs/living-variables.md)
    LetPatternStmt, LetGroupStmt,                       // let+ (docs/let-plus.md)
    Unknown // فرع احتياطي (dynamic_pointer_cast) لأي نوع غير موسوم -- لا يوجد حالياً
};

struct Stmt {
    virtual ~Stmt() = default;
    int line = 0;
    // Modules: 'export let/fun/class/struct/enum ...' -- انظر Parser::declaration() (فحص 'export'
    // السياقي) وInterpreter::execute(ImportStmt) في rin_interpreter.cpp. افتراضياً false لكل عبارة
    // (بما فيها كل الشيفرة الموجودة مسبقاً -- additive بحت، بلا أي تغيير سلوكي لأي برنامج لا يستخدم
    // 'export' إطلاقاً).
    bool exported = false;
    // اسم stmtKind (وليس kind) عمداً: ContainerStmt أدناه يملك مسبقاً حقلاً باسم kind (من نوع مختلف
    // تماماً: ContainerKind) -- نفس سبب exprKind أعلاه بالضبط.
    StmtKind stmtKind = StmtKind::Unknown;
};
using StmtPtr = std::shared_ptr<Stmt>;


struct ExpressionStmt : Stmt { ExpressionStmt() { stmtKind = StmtKind::ExpressionStmt; } ExprPtr expr; };
// print expr1, expr2, ... [sep=expr] [end=expr] [if=expr] [level=expr] [label=expr]
//       [repeat=expr] [pretty=expr] [upper=expr] [lower=expr] [width=expr] [align=expr];
// السلوك الافتراضي (قيمة واحدة، بلا أي سمة) مطابق تماماً للسابق: قيمة واحدة + سطر جديد "\n".
// كل السمات أدناه اختيارية وإضافية بحتة (additive)، بأي ترتيب بينها، كل واحدة مرة واحدة على
// الأكثر، وتُقيَّم كتعبيرات عادية (وليست حصراً حرفاً حرفياً) لكن يجب أن تُقيَّم إلى النوع المتوقَّع
// وقت التنفيذ وإلا خطأ صريح — تماماً كبقية سمات key=value الأخرى في اللغة (document/row/route/save):
//   1) exprs : أكثر من قيمة مفصولة بفواصل في نفس أمر print الواحد (مثال: print "x=", x;)
//   2) sep   : فاصل مخصص يُطبع بين كل قيمتين متتاليتين عند تعدّد القيم (افتراضياً مسافة واحدة " ")
//   3) end   : ما يُطبع في نهاية السطر بدل "\n" الافتراضي — end="" يمنع السطر الجديد تماماً، فيسمح
//              بعدّة أوامر print متتالية تكمل بعضها على نفس السطر (عدّادات/أشرطة تقدّم console)
//   4) if    : بوابة تنفيذ (guard) — عند تقييمها إلى قيمة زائفة (falsy) يصبح أمر print بأكمله
//              no-op تماماً: لا تُقيَّم exprs ولا أي سمة أخرى إطلاقاً (مفيد لسجلّات verbose/debug
//              بلا الحاجة لتغليف print بجملة if{} منفصلة، ودون أي أثر جانبي غير مرغوب)
//   5) level : "info" | "success" | "warn" | "error" | "debug" — يضيف رمزاً مميّزاً في بداية السطر
//              يلتقطه RinConsoleFormatter.kt (تطبيق أندرويد) لتلوين/تصنيف السطر بصرياً في الكونسول
//   6) label : وسم نصي مخصّص يُطبع كـ "[LABEL] " بعد رمز level (أو في البداية إن غاب level) —
//              مفيد لتمييز مصدر رسالة التتبّع (مثال: label="AUTH")
//   7) repeat: عدد صحيح غير سالب n — يُعيد طباعة نفس السطر كاملاً (البادئة + المحتوى + end) n مرة؛
//              n=0 لا يطبع شيئاً إطلاقاً (فواصل/بانرات console: print "-", repeat=40, end="";)
//   8) pretty: عند true، أي قيمة من نوع مصفوفة (array) أو قاموس (map) ضمن exprs تُطبع بتهيئة
//              متعددة الأسطر بمسافات بادئة (2 لكل مستوى) بدل التمثيل المضغوط سطر واحد المعتاد —
//              مفيد لتفقّد بيانات متداخلة أثناء التطوير
//   9) upper/lower: يحوّل النص النهائي المُجمَّع (بعد pretty وقبل width) بالكامل لأحرف كبيرة/صغيرة؛
//              استخدام الاثنين معاً في نفس أمر print خطأ صريح
//   10) width/align: يحشو (بمسافات) النص النهائي المُجمَّع لعرض لا يقل عن width حرفاً — align
//              يحدّد جهة الحشو: "left" (افتراضي) | "right" | "center"؛ align بلا width خطأ صريح
//              (محاذاة بلا عرض هدف لا معنى لها)؛ لا يُقصَّر المحتوى أبداً إن كان أطول من width.
struct PrintStmt : Stmt { PrintStmt() { stmtKind = StmtKind::PrintStmt; }
    std::vector<ExprPtr> exprs;
    ExprPtr sep; // nullptr = افتراضي " "
    ExprPtr end; // nullptr = افتراضي "\n"
    ExprPtr ifCond;  // nullptr = يُطبع دائماً (بلا بوابة شرط)
    ExprPtr level;   // nullptr = بلا رمز تصنيف
    ExprPtr label;   // nullptr = بلا وسم
    ExprPtr repeatN; // nullptr = افتراضي 1 (مرة واحدة)
    ExprPtr pretty;  // nullptr = افتراضي false (تمثيل مضغوط سطر واحد)
    ExprPtr upper;   // nullptr = افتراضي false
    ExprPtr lower;   // nullptr = افتراضي false
    ExprPtr width;   // nullptr = بلا حشو
    ExprPtr align;   // nullptr = افتراضي "left" (فقط له معنى مع width)
    ExprPtr fx;      // nullptr = بلا تنسيق خط؛ وإلا استدعاء __fxcode(bold,italic,underline,strike,dim,reverse,blink,color,bg) → أكواد SGR
};
// print.log(...);  |  print.log.info(...);  |  print.log.warn(...);  |  print.log.error(...);  |  print.log.debug(...);
// نظام Log منظَّم (structured logging)، إضافة مستقلة تماماً عن print العادي أعلاه (لا تُعدِّل أي
// سلوك موجود). 'print' توكن محجوز (TokenType::PRINT) وليس IDENT، لذا لا يمكن أن يظهر كمستقبِل
// (receiver) في تعبير استدعاء عام receiver.method(...) — اللغة لا تملك مثل هذا التعبير أصلاً (انظر
// ملاحظة bannerConvenience في rin_interpreter.cpp). بدل ذلك، وبنفس أسلوب `view.print/object(...)`
// أعلاه بالضبط، هذه سلسلة كلمات محجوزة/سياقية خاصة يتعرّف عليها المحلل عند بداية العبارة فقط:
// PRINT '.' IDENT("log") ['.' IDENT(info|warn|error|debug)] '(' args ')' ';'
//   - `print.log(...)`         -> مستوى عام "log" (بلا تصنيف مسبق)
//   - `print.log.info(...)`    -> مستوى "info"
//   - `print.log.warn(...)`    -> مستوى "warn"
//   - `print.log.error(...)`   -> مستوى "error"
//   - `print.log.debug(...)`   -> مستوى "debug"
// داخل القوسين: رسائل (قيم عادية مفصولة بفواصل، تُجمَّع بـ sep=) وسمات key=value اختيارية، بأي
// ترتيب بينها، كل واحدة مرة على الأكثر: sep=expr (فاصل بين الرسائل، افتراضياً " ") | if=expr (بوابة
// تنفيذ، falsy = no-op تام بلا أي سجلّ) | label=expr (وسم إضافي "[LABEL] " بعد رمز المستوى) |
// source=expr (يتجاوز sourceFile الافتراضي لحقل Source فقط لهذا السجلّ). مثال:
//   print.log.info("multi", "values", sep="-", label="AUTH");
// كل استدعاء Log واحد يُنتج سجلّاً (LogEntry، انظر rin_interpreter.h) يحمل خمسة حقول دائماً:
//   Time (وقت التنفيذ الفعلي HH:MM:SS)، Level (أحد الخمسة أعلاه)، Message (exprs مُجمَّعة بـ sep)،
//   Source (اسم الملف الحالي — sourceFile، أو مصدر مخصّص عبر source=)، Line (رقم السطر في الكود).
// السجلّات تُراكَم داخلياً في Interpreter::logHistory_ (انظر logHistory()/logSave()/logClear()
// natives) — هذا ما يجعل النظام "قابلاً للتوسّع مستقبلاً إلى ملفات Log": أي ميزة لاحقة (كتابة كل
// سجلّ فور حدوثه إلى ملف، تدوير ملفات log, ...) تُبنى فوق logHistory_ الموجود بالفعل دون أي تغيير
// على شكل عبارة print.log نفسها.
struct LogStmt : Stmt { LogStmt() { stmtKind = StmtKind::LogStmt; }
    std::string level; // "log" | "info" | "warn" | "error" | "debug" — يُحدَّد وقت التحليل (ثابت)
    std::vector<ExprPtr> exprs;
    ExprPtr sep;    // nullptr = افتراضي " "
    ExprPtr ifCond; // nullptr = يُسجَّل دائماً (بلا بوابة شرط)
    ExprPtr label;  // nullptr = بلا وسم إضافي
    ExprPtr source; // nullptr = يُستخدم sourceFile الحالي للمفسِّر
};
// print.image(path [, caption=expr] [, width=expr] [, if=expr]);
// إضافة مستقلة تماماً عن print/print.log أعلاه (لا تُعدِّل أي سلوك موجود)، بنفس أسلوب print.log
// النحوي بالضبط: PRINT '.' IDENT("image") '(' args ')' ';' يتعرّف عليها المحلل عند بداية العبارة.
// الفرق الجوهري عن أي أمر print آخر: لا يُنتج سطراً نصياً بأيقونة فقط، بل صورة فعلية مُضمَّنة
// (inline thumbnail) داخل كونسول تطبيق أندرويد (انظر RinConsoleFormatter.kt / RinJobAdapter.kt) —
// أول مرة تعرض اللغة محتوى غير نصي داخل ناتج التنفيذ نفسه. 'path' مسار حقيقي على القرص (نسبي
// لمجلد المشروع المعزول، يمرّ عبر resolvePath() كبقية عمليات الملفات) لملف صورة *موجود بالفعل*؛
// على عكس save/installation، print.image لا يكتب أي شيء على القرص إطلاقاً — فقط يقرأ ويعرض. إن لم
// يكن الملف موجوداً وقت التنفيذ يُرمى خطأ تشغيل صريح (نفس فلسفة أي عملية ملف أخرى في اللغة).
//   1) path    : (الوسيطة الموضعية الوحيدة، إلزامية) مسار ملف الصورة
//   2) caption : نص اختياري يُعرض كتسمية توضيحية أسفل الصورة داخل الكونسول
//   3) width   : عرض أقصى مقترح للمصغّرة داخل الكونسول، بوحدة dp (Android فقط)؛ nullptr = عرض
//                افتراضي تحدّده الواجهة (انظر IMAGE_THUMB_DEFAULT_WIDTH_DP في RinJobAdapter.kt)
//   4) if      : بوابة تنفيذ — نفس دلالة if= في print العادي تماماً (falsy = no-op تام)
// ملاحظة عن rin_run/CLI الطرفي: خارج تطبيق أندرويد يبقى الناتج سطراً نصياً عادياً بلا صورة فعلية
// (طرفية نصية بحتة لا تعرض صوراً) — تماماً كما تتصرف بقية أسطر save/installation هناك أصلاً.
struct PrintImageStmt : Stmt { PrintImageStmt() { stmtKind = StmtKind::PrintImageStmt; }
    ExprPtr path;     // إلزامي — يُتحقَّق من وجوده وقت التحليل (خطأ Parser إن غاب)
    ExprPtr caption;  // nullptr = بلا تعليق
    ExprPtr width;    // nullptr = عرض افتراضي تحدّده واجهة Android
    ExprPtr ifCond;   // nullptr = يُطبع دائماً (بلا بوابة شرط)
};
struct LetStmt : Stmt { LetStmt() { stmtKind = StmtKind::LetStmt; }
    std::string name;
    ExprPtr initializer;
    // ---- Type System (اختياري 100%، additive بحت) ----
    // 'let name: Type = expr;' — typeName فارغ يعني "بلا نوع معلَن" (= السلوك القديم بالضبط، بلا أي
    // فحص). انظر التعليق الكبير أعلى Interpreter::checkDeclaredType في rin_interpreter.cpp لشرح
    // كامل الفلسفة (لماذا هذا أبسط ما يمكن من نظام أنواع، بلا generics/inference/nullability).
    std::string typeName;
    // let+ (docs/let-plus.md): 'let x = expr else { ... };' — إن كانت القيمة nil تُنفَّذ كتلة else، ويجب أن
    // تغادر النطاق (return/break/continue/throw/abort) وإلا E0048. nullable؛ غيابها = السلوك القديم بالضبط.
    std::shared_ptr<struct BlockStmt> elseBlock;
    // timer ✕ let (docs/TIMER.md): 'let token = "x" ttl 30s;' داخل حاوية — الحقل يصير nil بعد المدّة (= timers.expire). nullable.
    ExprPtr ttl;
};

// ---- let+ : أنماط التفكيك (destructuring) — docs/let-plus.md ----
//   [a, b = 0, _, ...rest]        نمط مصفوفة   (_ يتخطّى خانة، ...rest يجمع الباقي)
//   {name, age = 0, city: town}   نمط قاموس/كائن (key: pattern لإعادة التسمية أو التعشيش، ...rest للباقي)
// defaultValue يُطبَّق حين تكون القيمة المفقودة أو nil، ويُقيَّم عند الحاجة فقط ويرى ما رُبط قبله في النمط نفسه.
struct LetPattern {
    enum class Kind { Name, Skip, Array, Map } kind = Kind::Name;
    std::string name;                 // Name
    ExprPtr defaultValue;             // nullable
    std::vector<LetPattern> items;    // Array: العناصر بالترتيب | Map: المدخلات (كل واحدة تحمل key)
    std::string key;                  // Map: مفتاح هذا المدخل
    bool hasRest = false;             // Array/Map: وجود ...rest
    std::string restName;             // اسم rest (فارغ = يُهمَل)
    // إسناد تفكيكي فقط: هدف من نوع arr[i] أو obj.f — تعبير IndexSet/Set جاهز قيمته المتغيّر المؤقت __pa_value.
    ExprPtr assignExpr;
    int line = 0;
};
inline void letPatternNames(const LetPattern& p, std::vector<std::string>& out) {
    if (p.kind == LetPattern::Kind::Name && !p.name.empty()) out.push_back(p.name);
    for (auto& it : p.items) letPatternNames(it, out);
    if (p.hasRest && !p.restName.empty()) out.push_back(p.restName);
}
struct PatternAssignExpr : Expr {
    LetPattern pattern;
    ExprPtr value;
    PatternAssignExpr() { exprKind = ExprKind::PatternAssign; }
};
struct LetPatternStmt : Stmt { LetPatternStmt() { stmtKind = StmtKind::LetPatternStmt; }
    LetPattern pattern;
    ExprPtr initializer;
    std::shared_ptr<struct BlockStmt> elseBlock; // nullable: يُنفَّذ إن كانت القيمة nil أو لا تطابق شكل النمط
};
// let a = 1, b = a + 1, [c, d] = pair;  — تنفَّذ العناصر تتابعيًا في نفس النطاق (لا تفتح نطاقًا).
struct LetGroupStmt : Stmt { LetGroupStmt() { stmtKind = StmtKind::LetGroupStmt; }
    std::vector<StmtPtr> items;
};

// reckon <name>(<collection>)
//     [where <condition>] |> <function>() [|> <function>() ...];
// See docs/RECKON.md. Always exactly two lines in source; parsed as a single statement by
// Parser::reckonDeclaration(). `collection` is the array/collection expression from the header.
// `whereCond` (nullable) is a boolean expression evaluated once per element with the implicit
// binding `item`; elements for which it is falsy are skipped. `stages` is the `|>` chain that
// follows -- each entry only stores the *extra* arguments written after the function name (e.g.
// `scale(2)` -> args=[2]); Interpreter::execute(ReckonStmt) prepends the running value as the
// first argument at runtime and dispatches through the same invokeCallee() used for ordinary
// pipelines, so every native or user-defined pipeline-compatible function works here unchanged.
struct ReckonStmt : Stmt { ReckonStmt() { stmtKind = StmtKind::ReckonStmt; }
    std::string name;
    ExprPtr collection;
    ExprPtr whereCond; // nullable
    std::vector<std::shared_ptr<CallExpr>> stages;
};

// ============================================================================
// المتغيرات الحيّة (Living Variables) — عائلة من سبع كلمات سياقية غير محجوزة (تُقرأ IDENT عادي):
//   stone  x = v;                         ثابت: يُمنع الإسناد إليه.
//   gauge  x = v within A to B [strict|wrap] [keep N];   مقياس محصور في مدى.
//   tape   x = v [keep N];                متغيّر بذاكرة: undo/redo وx.past.
//   lens   x = expr;                      مشتق: يُحسب من جديد عند كل قراءة، للقراءة فقط.
//   fuse   x = v [burns N];               فتيل: يحترق (nil) بعد N قراءة.
//   bell   x (old, new) { ... }           جرس: يرنّ بعد كل تغيّر فعلي لقيمة x.
//   trial { ... } [else { ... }]          تجربة: كل إسناد داخلها يُتراجَع عنه عند الفشل/abort.
//   undo x [n]; redo x [n]; rearm x; unbell x; abort;     أفعال.
// كلها additive بحت: برنامج Rin لا يستعملها يعمل حرفياً كما كان (كلفة صفر؛ انظر Interpreter::liveActive_).
// ============================================================================
//   --- عائلة الشروط (docs/base-accept.md): متغيّران يخدمان if وما يشبهه ---
//   base   x = v [to GOAL] [step N];      متغيّر بخط أساس: يتذكّر قيمته الأولى ويقيس البعد عنها (x.up/x.down/x.delta...).
//   accept x = v if RULE [else FB] [strict];   متغيّر بحارس: لا تدخله إلا القيم التي يقبلها الشرط (x.ok/x.refused...).
//   inc x [by n]; dec x [by n]; rebase x; rewind x;   أفعال base (inc/dec تعمل على أي متغيّر رقمي).
//   --- pre/post (docs/pre-post.md): عقد انتقال حول الإسناد: ما قبل (يُسأل قبل الكتابة) وما بعد (يُسأل بعد الكتابة) ---
//   pre  x = v if RULE [post RULE2] [strict];   حارس «قبل»: يرى القيمة القديمة (x = old) والمرشّحة (new)؛ إن كُذِّب الشرط لا تُكتب.
//   post x = v if RULE [pre RULE2] [strict];    حارس «بعد»: يرى القيمة الجديدة (x = new) والقديمة (old)؛ إن كُذِّب الشرط يُتراجَع عنها.
//   --- label/define (docs/label-define.md): متغيّران للتسمية والتعريف — بيانات وصفية لا تغيّر سلوك الإسناد ---
//   label  x = v as TITLE [about TEXT] [unit TEXT];    تسمية: اسم عرض للمتغيّر (x.label) إلى جانب معرّفه الحقيقي (x.id).
//   define x = v as TEXT  [label TITLE] [unit TEXT];   تعريف: وصف المتغيّر (x.about) ووحدته (x.unit)، وتسمية اختيارية.
//   --- val (docs/val.md): قيمة تفاعلية (reactive) — مشتقّ مخزَّن يُحدَّث دفعياً عند تغيّر ما يقرؤه ---
//   val x = expr [lazy] [when COND] [keep N] [within A to B [strict|wrap]] [as TITLE] [about TEXT] [unit TEXT];
//   touch x;  unval x;     أفعال val (إعادة حساب قسرية / فكّ التفاعل وإبقاء القيمة كمتغيّر عادي).
//   --- dialog (docs/dialog.md): حوار متغيّر للـ container — رسالته val تتحدّث مع حقول الحاوية، وله حالة (مفتوح/مغلق) ونتيجة ---
//   dialog x = MESSAGE [title T] [buttons LIST] [tone T] [focus N] [lazy] [when COND] [keep N];
//   open x;  close x [RESULT];  ask x;  reply x (r) { ... }     (x قد يكون مساراً: shop.confirm)
enum class LiveKind { Stone, Gauge, Tape, Lens, Fuse, Base, Accept, Pre, Post, Label, Define, Val, Dialog, Timer };
struct LiveDeclStmt : Stmt { LiveDeclStmt() { stmtKind = StmtKind::LiveDeclStmt; }
    LiveKind kind = LiveKind::Stone;
    std::string name;
    ExprPtr initializer;      // إلزامي لكل الأنواع عدا tape (nil إن غاب)
    ExprPtr lo, hi;           // gauge: within lo to hi
    std::string rangeMode;    // gauge: "clamp" (افتراضي) | "strict" | "wrap"
    ExprPtr keep;             // tape/gauge: عمق الذاكرة (nullable؛ tape الافتراضي 10)
    ExprPtr burns;            // fuse: عدد القراءات قبل الاحتراق (nullable؛ الافتراضي 1)
    ExprPtr goal;             // base: الهدف (to GOAL) — nullable
    ExprPtr step;             // base: خطوة inc/dec الافتراضية (step N) — nullable = 1
    ExprPtr rule;             // accept: شرط القبول (if RULE) — اسم المتغيّر نفسه يرى القيمة المرشّحة
    ExprPtr fallback;         // accept: بديل عند الرفض (else FB) — nullable
    bool strictAccept = false; // accept/pre/post: الرفض خطأ بدل تجاهل الإسناد بصمت (E0049 لـ accept، E0051 لـ pre/post)
    ExprPtr metaLabel, metaAbout, metaUnit; // label/define: التسمية والوصف والوحدة (نصوص؛ nullable)
    bool lazy = false;        // val: لا يُحسب إلا عند القراءة (ويُعلَّم stale عند تغيّر الاعتماد)
    ExprPtr when;             // val: شرط التحديث — ما دام كاذباً تبقى القيمة كما هي (held)
    ExprPtr dTrigger;         // dialog: `opens when COND` — يُفتح الحوار تلقائياً كلما انتقل الشرط من كاذب إلى صادق
    ExprPtr dTitle, dButtons, dTone, dFocus; // dialog: العنوان/الأزرار (قائمة نصوص)/النغمة (info|warn|error|success|ask)/الزر المؤشَّر عليه — تُقيَّم عند القراءة (متغيّرة)
    // ---- timer (docs/TIMER.md): مؤقّت حيّ — `timer t = 30s every 1s after 2s times 3 until COND [up] [loop] [idle];` ----
    //   initializer = المدّة الكلّية (ms؛ الصيغة `30s`/`1h30m` تُحوَّل في المحلّل)، tEvery = خطوة tick، tAfter = تأخير البدء، tTimes = عدد الدورات،
    //   tUntil = شرط إنهاء مبكر (يُفحص عند كل tick)، tUp = عدّ تصاعدي، tLoop = تكرار بلا نهاية، tIdle = لا يبدأ تلقائياً (انتظر `start`)
    ExprPtr tEvery, tAfter, tTimes, tUntil; bool tUp = false, tLoop = false, tIdle = false;
    ExprPtr dTimeout;         // dialog: `timeout DUR` — يُغلق الحوار المفتوح تلقائياً (بلا اختيار) بعد هذه المدّة
    ExprPtr preRule, postRule; // pre/post: شرط «قبل» (x = القديمة) وشرط «بعد» (x = الجديدة)؛ كلاهما يرى old و new — يكفي واحد منهما
};
struct BellStmt : Stmt { BellStmt() { stmtKind = StmtKind::BellStmt; }
    std::string target;
    bool reply = false;       // `reply DIALOG (r) { ... }`: معالج إغلاق حوار dialog (وسيط واحد = النتيجة) بدل جرس تغيّر القيمة
    std::string role;         // "bell" | "reply" | "tick" | "ring" — tick/ring معالجا timer (docs/TIMER.md): tick (n, value) كل خطوة، ring (info) عند الاكتمال
    std::shared_ptr<struct FunctionStmt> handler; // يُبنى داخلياً كدالة عادية (0 وسائط، 1 = new، 2 = old,new)
};
struct TrialStmt : Stmt { TrialStmt() { stmtKind = StmtKind::TrialStmt; }
    StmtPtr body;
    StmtPtr elseBranch;       // nullable: يُنفَّذ بعد التراجع إن فشلت التجربة أو أُجهضت
};
struct LiveActionStmt : Stmt { LiveActionStmt() { stmtKind = StmtKind::LiveActionStmt; }
    std::string action;       // "undo" | "redo" | "rearm" | "unbell" | "abort" | "ban" | "inc" | "dec" | "rebase" | "rewind" | "touch" | "unval" | "open" | "close" | "ask" | "start" | "pause" | "resume" | "stop" | "reset" | "restart" | "lap" | "extend"
    std::string target;       // اسم المتغيّر (فارغ لـ abort)
    ExprPtr count;            // undo/redo/inc/dec فقط (nullable = 1، أو step الخاص بـ base)؛ و close: نتيجة الحوار (رقم الزر أو نصه)؛ و extend: المدّة المُضافة للمؤقّت
};

struct BlockStmt : Stmt { BlockStmt() { stmtKind = StmtKind::BlockStmt; } std::vector<StmtPtr> statements; };
struct IfStmt : Stmt { IfStmt() { stmtKind = StmtKind::IfStmt; }
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch; // may be null
};
struct WhileStmt : Stmt { WhileStmt() { stmtKind = StmtKind::WhileStmt; }
    ExprPtr condition;
    StmtPtr body;
    StmtPtr doneBlock; // #done { ... } — يُنفَّذ إذا انتهت الحلقة طبيعياً (لا break)؛ nullable
};
// for (initializer; condition; increment) body -> حلقة for على طراز C (إضافة جديدة additive بحتة،
// نفس روح إضافة AUKT: لا تغيير على أي عقدة/سلوك موجود مسبقاً). الثلاثة أجزاء اختيارية تماماً كـ C:
//   - initializer: قد تكون 'let x = ...;' أو عبارة تعبير (expression;) أو فارغة (';' فقط)
//   - condition: تعبير منطقي يُقيَّم قبل كل تكرار؛ فارغ يعني true دائماً (حلقة لا نهائية إلا بـ break)
//   - increment: تعبير يُنفَّذ بعد كل تكرار (حتى بعد continue)؛ فارغ يعني لا شيء
// break/continue تعمل بالضبط كما في while (تُحسب ضمن loopDepth في المحلل النحوي).
struct ForStmt : Stmt { ForStmt() { stmtKind = StmtKind::ForStmt; }
    StmtPtr initializer; // may be null
    ExprPtr condition;   // may be null -> يُعامل كـ true
    ExprPtr increment;   // may be null
    StmtPtr body;
    StmtPtr doneBlock;   // #done { ... } — يُنفَّذ إذا انتهت الحلقة طبيعياً (لا break)؛ nullable
    // Rin For+: false = المحلل أثبت أن الحلقة لا تُنشئ closures (لا fun/bell/hooks...)، فيُنفَّذ الجسم في forEnv
    // مباشرة بلا نسخ بيئة لكل دورة (أسرع). الافتراضي true = السلوك القديم الآمن (per-iteration scope).
    bool freshIterScope = true;
};
// for (let NAME in iterable) { body } -> حلقة تكرار حقيقية (لم تكن موجودة سابقاً؛ الوسيلة الوحيدة
// للتكرار على مصفوفة/قاموس كانت for القياسية على طراز C مع فهرس عددي يدوي). iterable: مصفوفة (كل
// عنصر بدوره)، أو قاموس (كل مفتاح بدوره، بنفس ترتيب `keys(map)` الموجودة أصلاً)، أو نص (كل حرف
// بدوره كنص من محرف واحد). كل تكرار يحصل على بيئة/نطاق (Environment) خاصة به مع NAME معرَّفة فيها
// من الصفر (نفس فكرة إصلاح per-iteration closures في ForStmt العادية -- انظر
// Interpreter::execute(ForInStmt) في rin_interpreter.cpp)، فأي closure تُنشأ داخل الجسم تلتقط قيمة
// تلك التكرارة تحديداً بشكل صحيح. break/continue يعملان بداخلها بنفس دلالة for/while العادية.
struct ForInStmt : Stmt { ForInStmt() { stmtKind = StmtKind::ForInStmt; }
    std::string varName;
    std::shared_ptr<LetPattern> pattern; // let+: for (let [k, v] in pairs) — nullable؛ إن وُجد يُهمَل varName
    ExprPtr iterable;
    StmtPtr body;
    StmtPtr doneBlock;   // #done { ... } — يُنفَّذ إذا انتهت الحلقة طبيعياً (لا break)؛ nullable
};
// plus.condition (condition) { trueBranch } / { falseBranch } -> "شرط ثلاثي" عام على مستوى
// العبارات (statement-level ternary)، إضافة جديدة additive بحتة فوق if/else الموجودة أصلاً.
// الفرق الجوهري عن if/else:
//   1) الكتلتان (true/false) **إلزاميتان دائماً** (بخلاف else الاختيارية في IfStmt) — لأن الفكرة
//      تعبيرية/ثلاثية بطبيعتها: يجب أن يكون هناك مسار واضح لكل من الحالتين.
//   2) الكلمة المفتاحية "plus.condition" (مثل "container.pipe") كلمة مركّبة سياقية غير محجوزة
//      عالمياً — لا تتعارض مع أي متغيّر موجود اسمه "plus" إلا إذا ظهر تماماً بصيغة plus.condition
//      في بداية عبارة (نفس أسلوب route/row/style/document/warp).
//   3) عام تماماً: تُبنى كتلتاه عبر block()، أي تدعم أي عبارة عادية (print, let, ...) وأيضاً أي
//      إعلان حاوية (@container, @Containers.Group, ...) بداخلها، تماماً كجسم أي دالة أو حلقة.
// الفاصل بين الكتلتين هو '/' (يُعاد استخدام توكن SLASH الموجود أصلاً لعامل القسمة — لا حاجة لتوكن
// جديد، ولا تعارض لأن '/' هنا يظهر حصراً بين '}' الأولى و'{' الثانية داخل بنية plus.condition).
struct PlusConditionStmt : Stmt { PlusConditionStmt() { stmtKind = StmtKind::PlusConditionStmt; }
    ExprPtr condition;
    std::shared_ptr<BlockStmt> trueBranch;  // ينفَّذ إذا كان condition صحيحاً (truthy)
    std::shared_ptr<BlockStmt> falseBranch; // ينفَّذ إذا كان condition خاطئاً
};
struct FunctionStmt : Stmt { FunctionStmt() { stmtKind = StmtKind::FunctionStmt; }
    std::string name;
    std::vector<std::string> params;
    std::shared_ptr<BlockStmt> body;
    // ---- Type System (اختياري 100%، additive بحت) ----
    // 'fun f(a: Type, b): ReturnType { ... }' — paramTypes مصفوفة موازية لـ params بنفس الطول
    // بالضبط (سلسلة فارغة "" في أي فتحة تعني ذلك الوسيط بلا نوع معلَن)؛ عُزِلت عن params نفسها
    // (بدل تحويلها لـ vector<Param>) عمداً حتى لا يتأثر أي كود موجود مسبقاً يقرأ/يبني params كسلاسل
    // خام (خصوصاً callFunction/bindMethod اللذان يربطان القيم بالاسم فقط). returnType فارغ = بلا
    // نوع إرجاع معلَن. انظر checkDeclaredType في rin_interpreter.cpp.
    std::vector<std::string> paramTypes;
    std::string returnType;
    // ---- Generics ----
    std::vector<TypeParam> typeParams;  // fun f<T, U: Bound>(...)
    bool usesGenerics = false;          // دالة عامة، أو دالة داخل صنف عام (تُعطَّل مساراتها السريعة)
    int minArgs = -1;          // قيم افتراضية للمعاملات: أقل عدد وسائط مقبول (-1 = كل المعاملات إلزامية). fun f(a, b = 2)
    // ---- OOP modifiers (Rin 1.0 — كلها اختيارية وافتراضيتها "لا شيء" فلا تغيّر أي كود قديم) ----
    // تُملأ فقط عند تحليل دالة داخل جسم class/struct/interface/trait. انظر Parser::classDeclaration.
    std::string access;        // "" (= public) | "private" | "protected"
    bool isStatic = false;     // static fun: تُنادى على الصنف نفسه (ClassName.f()) بلا self
    bool isAbstract = false;   // abstract fun f(a);  أو توقيع داخل interface (بلا جسم)
    bool isFinal = false;      // final fun: لا يجوز إعادة تعريفها في صنف فرعي
    bool isOverride = false;   // override fun: يجب أن تُعيد تعريف دالة موجودة في الأب
    int accessorKind = 0;      // 0 = دالة عادية، 1 = getter (get name() {...})، 2 = setter (set name(v) {...})
    // ---- RinVM: بايتكود متن الدالة (rin_vm.h)، يُملأ كسولاً عند أول نداء؛ لا يغيّر أي سلوك موجود ----
    mutable std::shared_ptr<void> vmProto;
    mutable bool vmProtoTicks = false;
    // RinFast: بايتكود السجلات. fastState: 0 لم تُحاوَل · 1 مؤهَّلة · 2 غير مؤهَّلة.
    mutable std::shared_ptr<void> fastProto;
    mutable signed char fastState = 0;
};

// ---- OOP: class / struct / enum declarations (additive language layer) ----
// class Name [extends Base] { let field = expr; ... fun method(...) { ... } ... }
// struct Name { ... }  -> نفس صياغة class تماماً، الفرق الوحيد دلالي وقت التشغيل: struct لها
// دلالة "قيمة" (value semantics: نسخ عند الإسناد/تمرير كوسيط) بدل دلالة "مرجع" الافتراضية لـ class
// (انظر Interpreter::copyForBinding في rin_interpreter.cpp). 'class'/'struct'/'extends' كلمات
// سياقية غير محجوزة (بنفس أسلوب route/row/document/warp/state/... أعلاه)، فلا تتعارض مع استخدامها
// أسماء متغيرات عادية في أي سياق آخر.
struct ClassFieldDecl {
    std::string name;
    ExprPtr initializer; // قد تكون فارغة (nullptr) => القيمة الافتراضية nil
    // ---- Rin 1.0: معدِّلات الحقل (اختيارية) ----
    std::string access;     // "" (= public) | "private" | "protected"
    bool isStatic = false;  // static let x = ...;  -> حقل مشترك على الصنف نفسه
    bool isFinal = false;   // final let x = ...;   -> للقراءة فقط خارج init
    std::string typeName;   // let items: List<T> = [];  (اختياري؛ يُفحص عند كل إسناد للحقل)
};
// نوع التصريح: class/struct (الأساس القديم) + interface (عقد: توقيعات فقط) + trait (سمة: كود قابل لإعادة الاستخدام).
enum class ClassKind { Class, Interface, Trait };
struct ClassStmt : Stmt { ClassStmt() { stmtKind = StmtKind::ClassStmt; }
    std::string name;
    std::string superclass; // فارغ = بلا وراثة
    std::vector<TypeParam> typeParams;          // Generics: class Box<T>
    std::vector<std::string> superTypeArgs;     // Generics: class IntBox extends Box<Int>
    bool isStruct = false;
    std::vector<ClassFieldDecl> fields;
    std::vector<std::shared_ptr<FunctionStmt>> methods; // تتضمن 'init' إن عُرِّفت (المُنشئ/constructor)
    // ---- Rin 1.0 ----
    ClassKind kind = ClassKind::Class;
    bool isAbstract = false;              // abstract class X { ... }  -> لا يمكن إنشاء نسخة منه مباشرة
    bool isFinal = false;                 // final class X { ... }     -> لا يمكن الوراثة منه
    std::vector<std::string> interfaces;  // class X implements A, B   |  interface I extends A, B
    std::vector<std::string> traits;      // class X uses T1, T2       |  trait T uses U
};

// enum Name { CaseA, CaseB = expr, ... }
// كل حالة (case) قيمتها الفعلية وقت التشغيل هي map ثابتة الشكل {__enum__, name, value} (انظر
// Interpreter::execute(EnumStmt)) — يُصل إليها عبر GetExpr العادية (Name.CaseA)، لأن 'Name' نفسها
// تُعرَّف كمتغيّر عادي من نوع map يضم كل الحالات. 'value' اختيارية (expr بعد '=')؛ nil إن غابت.
struct EnumCase {
    std::string name;
    ExprPtr value; // قد تكون فارغة (nullptr) => nil
    int line = 0;
};
struct EnumStmt : Stmt { EnumStmt() { stmtKind = StmtKind::EnumStmt; }
    std::string name;
    std::vector<EnumCase> cases;
};

// match (subject) { case v1, v2 { ... } case v3 { ... } else { ... } } -> مطابقة أنماط (pattern
// matching) على مستوى العبارات، امتداد إضافي بحت فوق if/else الموجودة أصلاً (نفس روح
// PlusConditionStmt أعلاه: بنية جديدة كلياً، بلا أي تغيير على أي عقدة/سلوك موجود مسبقاً).
// الفكرة: يُقيَّم subject مرة واحدة فقط، ثم يُقارَن (بنفس دلالة == أي valuesEqual تماماً، انظر
// Interpreter::execute(MatchStmt)) بكل قيمة في كل case بالترتيب؛ أول case تُطابق فيه أي واحدة من
// قيمه (يمكن أن تحمل الحالة الواحدة أكثر من قيمة مفصولة بفواصل: 'case 1, 2, 3 { ... }' تعني "إن
// كانت القيمة تساوي 1 أو 2 أو 3") يُنفَّذ جسمها فقط ثم يتوقف المطابقة (لا "fallthrough" كما في C).
// 'else' اختيارية تماماً (تُنفَّذ فقط إن لم تُطابق أي حالة)، ويجب أن تكون آخر شيء إن وُجدت.
// 'match'/'case' كلمتان سياقيتان غير محجوزتَين (بنفس أسلوب route/row/document/warp/plus.condition
// أعلاه بالضبط)، فلا تتعارضان مع استخدامهما اسم متغيّر عادي في أي سياق آخر. 'else' هنا هي نفس
// TokenType::ELSE المحجوزة أصلاً (تماماً كما في if/else)، وليست كلمة سياقية جديدة.
struct MatchCase {
    std::vector<ExprPtr> values;         // قيمة واحدة أو أكثر (مفصولة بفواصل) لهذه الحالة
    ExprPtr guard;                       // case A when (cond) { } — شرط إضافي (nullable): إن كان خاطئاً تُتخطى الحالة
    std::shared_ptr<BlockStmt> body;
    int line = 0;
};
struct MatchStmt : Stmt { MatchStmt() { stmtKind = StmtKind::MatchStmt; }
    ExprPtr subject;
    std::vector<MatchCase> cases;
    std::shared_ptr<BlockStmt> elseBranch; // قد تكون فارغة (nullptr)
};

// goal { ... } -> "كتلة هدف": تعبير (Expr وليس Stmt) يشبه أي كتلة {} عادية في تنفيذها التتابعي
// خطوة بخطوة، لكنه بالإضافة لذلك *قيمة* يمكن استخدامها في أي مكان يُتوقَّع فيه تعبير (let x = goal
// {...}; أو تمريرها وسيطاً لدالة، أو حتى كعبارة قائمة بذاتها 'goal { ... };'). داخلها، عبارة
// 'achieve expr;' (انظر AchieveStmt أدناه) تُوقف تنفيذ أقرب كتلة goal محيطة فوراً وتجعل قيمتها هي
// expr تلك -- تماماً كما تُوقف 'return' أقرب دالة محيطة وتجعل قيمتها قيمة الإرجاع. إن اكتمل تنفيذ
// جسم goal بالكامل دون أي 'achieve' (بلا "تحقيق هدف")، تكون قيمة التعبير nil تلقائياً. هذا يفصل
// مفهومين كانا مدمجين سابقاً فقط داخل الدوال (return) إلى مفهوم عام أصغر (هدف/غاية داخل أي تدفق
// منطقي، بلا الحاجة لتعريف دالة كاملة فقط للخروج المبكر من منطق متداخل). 'goal' كلمة سياقية غير
// محجوزة، تُميَّز فقط عند ظهورها IDENT("goal") متبوعة مباشرة بـ '{' (انظر Parser::primary()).
struct GoalExpr : Expr {
    std::shared_ptr<BlockStmt> body;
    GoalExpr() { exprKind = ExprKind::Goal; }
};

// achieve expr; / achieve; -> ينهي أقرب كتلة `goal { ... }` محيطة فوراً، وتصبح قيمة تلك الكتلة هي
// expr (أو nil إن غابت). خطأ وقت التشغيل إن استُخدمت خارج أي goal محيطة (تماماً كخطأ break/continue
// خارج حلقة). 'achieve' كلمة سياقية غير محجوزة (انظر تمييزها في Parser::declaration()).
struct AchieveStmt : Stmt { AchieveStmt() { stmtKind = StmtKind::AchieveStmt; }
    ExprPtr value; // قد تكون فارغة (nullptr) => nil
};
struct ReturnStmt : Stmt { ReturnStmt() { stmtKind = StmtKind::ReturnStmt; }
    ExprPtr value; // may be null
};
// break; -> يخرج فوراً من أقرب حلقة while محيطة
struct BreakStmt : Stmt { BreakStmt() { stmtKind = StmtKind::BreakStmt; }};
// continue; -> يقفز مباشرة إلى فحص شرط أقرب حلقة while محيطة (يتجاوز باقي جسم الحلقة)
struct ContinueStmt : Stmt { ContinueStmt() { stmtKind = StmtKind::ContinueStmt; }};

// ---- Scope Guarantees (ضمانات النطاق) -- إضافة بحتة فوق try/catch الأصلية ----
// try { } catch (e) { }                          -> كما كان تماماً (catchName/catchBranch)
// try { } catch (e) when (cond) { } catch (f) { } -> عدّة بنود catch بحارس اختياري `when`؛ البند الأول
//                                                    يُخزَّن في catchName/catchBranch/catchGuard والبقية في moreCatches.
//                                                    لو لم يطابق أي بند يُعاد رمي الخطأ الأصلي كما هو.
// try { } finally { }  /  try { } catch { } finally { } -> finallyBranch يُنفَّذ دائماً (طبيعي/return/break/continue/throw).
// defer <stmt>;                                   -> يُختزَل وقت التحليل إلى try { rest } finally { stmt } (LIFO طبيعي).
// rethrow;                                        -> ThrowStmt::rethrow: يعيد رمي الخطأ الذي يعالجه أقرب catch.
// needsInterp: الـVM يُفوِّض هذه العبارة للمفسِّر بدل ترجمتها لبايتكود (انظر rin_bcvm_compiler.cpp).
struct CatchClause {
    std::string name;
    ExprPtr guard;                       // `when (cond)` اختياري، يُقيَّم والمتغيّر مُعرَّف
    std::shared_ptr<BlockStmt> body;
};
struct TryCatchStmt : Stmt { TryCatchStmt() { stmtKind = StmtKind::TryCatchStmt; }
    std::shared_ptr<BlockStmt> tryBranch;
    std::string catchName;
    std::shared_ptr<BlockStmt> catchBranch;     // null = لا يوجد catch (try/finally فقط)
    ExprPtr catchGuard;                          // حارس البند الأول
    std::vector<CatchClause> moreCatches;        // البنود بعد الأول
    std::shared_ptr<BlockStmt> finallyBranch;    // null = بلا finally
    bool needsInterp = false;
    bool fromDefer = false;                      // ناتج اختزال `defer` (للتشخيص فقط)
};

struct ThrowStmt : Stmt { ThrowStmt() { stmtKind = StmtKind::ThrowStmt; }
    ExprPtr value;
    bool rethrow = false;                        // `rethrow;` بلا قيمة
};

// ---- Data-container language statements (container / Containers.Group / Volume / Section ...) ----

// text name = "..."; -> إعلان قيمة من نوع نصي (text)
struct TextStmt : Stmt { TextStmt() { stmtKind = StmtKind::TextStmt; }
    std::string name;
    ExprPtr initializer;
};

// @container=name  <body>  .end/container
// @container.pipe=name  <body>  .end/container.pipe   -> خط أنابيب بيانات/إحصاء
// @container.data=name  <body>  .end/container.data    -> حاوية بيانات نقية (لا دوال ولا حاويات متداخلة)
// @container.api=name   <body>  .end/container.api     -> حاوية تُعرِّف نقاط API وهمية (route ...) ويمكن استدعاؤها عبر call()
// @container.import=name  file path="..."; .end/container.import -> يستورد فعليًا محتوى ملف .rin آخر وينفّذه
// @container.table=name  <body>  .end/container.table   -> حاوية جدول (مدمجة داخل container): صفوف row + style اختياري
// @table=name             <body>  .end/table              -> نفس مفهوم الجدول، لكن بشكل مستقل (بلا بادئة container.)
//                                                             كلا الشكلين ينتجان نفس ContainerKind::TABLE
// @container.doc=name    <body>  .end/container.doc      -> حاوية NoSQL (مدمجة داخل container): مستندات document
// @doc=name               <body>  .end/doc                 -> نفس مفهوم قاعدة البيانات اللاعلاقية، بشكل مستقل
//                                                             كلا الشكلين ينتجان نفس ContainerKind::DOC.
//                                                             container هنا يمثّل "مجموعة مستندات" (collection)،
//                                                             و Containers.Group التي تحتويها تمثّل "قاعدة بيانات" (database)
//                                                             كاملة من عدّة مجموعات مستندات.
//
// ---- مفاهيم التنسيق والستايل (formatting/style) ----
// الفكرة: كائن مسمّى بحقول حرة (name/color/re/...) عبر text/let عادية، ونمط عرض اختياري عبر
// عبارة 'style' (المشتركة أصلاً مع container.table)، مع كتل واجهة جاهزة (شريط علوي/سفلي/زر).
//
// @container.object=name  <body>  .end/container.object   -> "كائن" ببيانات نقية (حقول حرة + style اختياري)
// @Object=name            <body>  .end/Object              -> نفس الشيء، بشكل مستقل (بلا بادئة container.)
//                                                              كلا الشكلين ينتجان نفس ContainerKind::OBJECT.
//                                                              مثال حقول الكائن: text name = "..."; text color = "#3498db";
//
// @container.portal=name  <body>  .end/container.portal    -> "بوابة/حاوية تنسيق" غرضها حمل نمط (style) عام
// @portal=name             <body>  .end/portal               -> نفس الشيء، بشكل مستقل. كلاهما ContainerKind::PORTAL.
//                                                               مثال: @portal=theme  style value="style://dark";  .end/portal
//
// @container.block=name    <body>  .end/container.block     -> كتلة واجهة جاهزة (شريط علوي/سفلي/زر...)
// @block=name              <body>  .end/block                -> نفس الشيء، بشكل مستقل. كلاهما ContainerKind::BLOCK.
//                                                               الاسم يحدّد نوع الكتلة، مثال:
//                                                               @block="top.bar"     ... .end/block
//                                                               @block="bottom.bar"  ... .end/block
//                                                               @block="btn"         ... .end/block
//
// object/portal/block الثلاثة تخضع لنفس قيود "البيانات النقية" الخاصة بـ container.data/container.table
// (بلا دوال وبلا حاويات متداخلة)، ويجوز استخدام عبارة 'style' بداخل أيٍّ منها (وليس فقط container.table).
//
// @container.sticker=name  <body>  .end/container.sticker  -> "ملصق" (sticker): بطاقة هوية بصرية جاهزة
// @sticker=name             <body>  .end/sticker             -> نفس الشيء، بشكل مستقل. كلاهما ContainerKind::STICKER.
//                                                               حقول حرة نموذجية (كلها اختيارية، عبر text/let):
//                                                                 text icon        = "img.png";        // الأيقونة
//                                                                 text colors      = "#7C5CFF,#00C2A8"; // colors()
//                                                                 text edges       = "rounded:16";       // edges()
//                                                                 text background  = "banner.png";       // background/banner
//                                                                 text transparent = "true";              // شفافية
//                                                                 text barrier     = "false";              // حاجز/قفل
//                                                                 text animation   = "fade-in:300ms";      // animation
//                                                                 text xml         = "layout.xml";         // xml()
//                                                                 text css         = "sticker.css";        // css()
//                                                               ثم بداخل نفس الملصق:
//                                                                 link to=otherContainer;   // links() -> ربط بلا نسخ
//                                                                 file path="license.rin";  // transition.file (مثال: ترخيص)
//                                                               ويقبل 'style' مثل object/portal/block تماماً.
//
// @container.chatbot=name  <body>  .end/container.chatbot  -> حاوية "روبوت محادثة" (chatbot). ContainerKind::CHATBOT.
// @chatbot=name             <body>  .end/chatbot             -> نفس الشيء، بشكل مستقل. كلاهما ContainerKind::CHATBOT.
//                                                               تسمح بمنطق حقيقي بداخلها (fun/دوال واستدعاءات)،
//                                                               تماماً كـ container/container.api، وليست مقيَّدة
//                                                               بقيود "البيانات النقية" (فهي بحاجة لتسجيل معالجات
//                                                               أحداث عبر onChat() ودوال Rin عادية).
//                                                               حقول متعارف عليها (عبر text/let عادي، اختيارية):
//                                                                 text model  = "rin-chat-1"; // اسم المحرّك/النموذج
//                                                                 text system = "...";        // تعليمات النظام
//                                                                 warp memory = {};           // سياق/ذاكرة حيّة
//                                                               دوال native مرتبطة (تعمل من أي مكان بذكر اسم الحاوية):
//                                                                 sendMessage(name, role, text) / botReply(name, text)
//                                                                 chatHistory(name) / lastChatMessage(name) / chatMessageCount(name)
//                                                                 clearChat(name)
//                                                                 attachToChat(name, role, fileRef, caption)
//                                                                 setChatTyping(name, true|false) / isChatTyping(name)
//                                                                 openChat(name) / closeChat(name)
//                                                                 onChat(name, "message"|"open"|"close"|"typing", fn)
//                                                               (انظر التوثيق الكامل أعلى دوال هذه الحاوية في .cpp)

enum class ObjectStyleFieldKind { Text, Image, File, Fonts, Background, Css3 };

enum class ContainerKind { PLAIN, PIPE, DATA, API, IMPORT, TABLE, DOC, OBJECT, PORTAL, BLOCK, STICKER, AUKT, CHATBOT, EVERYTHING, SQL, DATALIST, APP, STORAGE };
// STORAGE: @container.storage / @storage — «تخزين محلي»: حاوية بيانات نقية (let فقط) تُحفَظ قيمها في تخزين المتصفح
// (localStorage/sessionStorage) وتُستعاد عند فتح الصفحة من جديد. تُفهَم في مترجم الويب indsin2web؛ وفي المفسّر الأصلي
// تعمل كحاوية بيانات عادية (في الذاكرة). انظر docs/container_storage.md.
// APP: @container.app / @container.site (والاختصار @name.app / @name.site) — «هوية» تطبيق أو موقع: الاسم، الإصدار،
// الأيقونات، الوصف، ونصوص محركات البحث (SEO). حاوية بيانات نقية (let فقط، بلا دوال) تُقرأ بدوال app.* (info/validate/
// head/manifest/robots/sitemap/bump/pack/open) وتُحفَظ داخل ملف .rcl في Metadata. انظر docs/container_app.md.
// DATALIST: @container.datalist / @datalist — قائمة بيانات مرتّبة من السجلات (مستندات بمعرّفات تلقائية)،
// مخزَّنة في docStore فتعمل معها كل دوال المستندات وRCSQL بلا أي دالة جديدة.

// ---- RIN CONTAINER SQL (RCSQL) — استعلام مُعرَّف/مُسمّى (انظر rin_container_sql.h للصياغة الكاملة) ----
// @container.sql=name  text query = "..."; .end/container.sql
// @sql=name             text query = "..."; .end/sql
//   كلا الشكلين ينتجان نفس ContainerKind::SQL. حاوية بيانات نقية (تخضع لنفس قيود
//   validateDataContainerBody الخاصة بـ container.data/table/doc/... -- بلا دوال ولا حاويات متداخلة)
//   حقلها الوحيد المتوقَّع هو 'text query = "...";' يحمل نص استعلام RCSQL خام (الرموز المسموحة فيه
//   حصراً: / : & () #). عند تنفيذ الحاوية يُقرأ هذا الحقل ويُخزَّن في Interpreter::sqlViews[name]
//   (انظر تنفيذ ContainerStmt في rin_interpreter.cpp) بحيث يمكن استدعاؤه لاحقاً بقناع (mask) هذه
//   الحاوية عبر sql(mask)/sqlOne(mask)/sqlCount(mask) بدل تكرار نص الاستعلام الخام في كل استدعاء —
//   هذا بالضبط معنى "استدعاء RIN CONTAINER SQL بالأقنعة". استدعاء sql() بنص RCSQL خام مباشرة (بلا
//   قناع مُعرَّف مسبقاً) يبقى مدعوماً أيضاً لأي استعلام فوري لا يحتاج تسمية/إعادة استخدام.

// ---- AUKT: Automated Knowledge Tables (جداول المعرفة الآلية) ----
// @container.aukt=name  <body>  .end/container.aukt
// @AUKT=name             <body>  .end/AUKT
//   كلا الشكلين ينتجان نفس ContainerKind::AUKT. على عكس container.table/doc/object/portal/block/
//   sticker، فإن AUKT حاوية "مُجمِّعة" (composite) — لا تخضع لقيود validateDataContainerBody،
//   أي يُسمح بالتعشيش الكامل بداخلها تماماً كـ container العادية/Containers.Group. الغرض منها هو
//   تجميع عدة مفاهيم موجودة أصلاً معاً تحت مظلّة واحدة باسم/امتداد ملف مميّزين (.aak.rin):
//     - جدول(جداول) معرفة:      @table=... / @container.table=...   (row cells=[...]; style ...)
//     - قاموس/قواميس (NoSQL):   @doc=... / @container.doc=...        (document id=... fields={...})
//     - نمط عرض عام:            @portal=theme  style value="style://dark";  .end/portal
//     - مكتبة خطوط:             @Object=fonts  text family="Cairo"; text fallback="sans-serif"; .end/Object
//     - أيقونات:                @sticker=icons  text icon="table.png"; text colors="#3498db"; .end/sticker
//     - شريط أدوات قابل للتخصيص: @block="toolbar"  text items="new,delete,sort,filter,export"; .end/block
//   أي عدد وأي ترتيب من هذه الكتل الفرعية مقبول بداخل AUKT واحدة؛ 'style' مباشرة بداخل AUKT (خارج أي
//   جدول فرعي) تضبط النمط العام الافتراضي لكل الجداول/القواميس التابعة لها ما لم تُخصَّص محلياً.
//   الامتداد الموصى به لحفظ/تصدير حاوية AUKT هو "name.aak.rin" (بدل "name.rin" الافتراضي)؛ الترميز/
//   البنية الداخلية للملف تبقى نص Rin عادياً تماماً (لا صيغة ثنائية جديدة) — فقط الامتداد يُميِّزه
//   بصرياً وللتطبيق (يفتحه محرِّر AUKT المخصص تلقائياً بدل المحرِّر النصي العادي).

// ---- make (سابقاً "Everything"): المفهوم الجامع — "أنشئ شيئًا قابلًا للتنفيذ أو الاستخدام" ----
// @make=name                    <body>  .end/make               (الشكل الموصى به، الأقصر)
// @Rin.make=name                <body>  .end/Rin.make           (بمساحة اسم صريحة)
// @container.make=name          <body>  .end/container.make     (بنفس أسلوب container.xxx الأخرى)
//   الأسماء القديمة التالية ما زالت مقبولة بالكامل للتوافق العكسي (alias)، بلا أي خطة لإزالتها:
// @container.everything=name    <body>  .end/container.everything
// @Everything=name              <body>  .end/Everything
//   كل الأشكال الخمسة أعلاه تنتج بالضبط نفس ContainerKind::EVERYTHING. هي نقطة الدخول العليا/العامة في اللغة:
//   لا قيود إطلاقاً على جسمها (بالضبط كـ container العادية وAUKT) — يجوز أن تحوي بأي عدد وأي ترتيب:
//     - منطق إجرائي كامل:            fun/متغيرات let/شروط if/حلقات for، while، return...
//     - أي حاوية بيانات أو منطق أخرى متداخلة: container/container.pipe/container.api/container.import
//     - أي مفهوم تنسيق/تجميع آخر:    table/doc/Object/portal/block/sticker/chatbot/AUKT، بأي تعشيش
//     - واجهة Indsintime كاملة:        عبارات view.* (نفس المسموح بداخل container العادية)
//   الفكرة الجوهرية: "make" لا تُنفَّذ بمنطق خاص بها إطلاقاً — فهي تستدعي (تفوّض إلى) نفس آلية
//   container القياسية حرفياً: نفس تحليل الجسم (نفس مسار الشجرة النحوية لـ @container)، ونفس تنفيذ
//   الجسم عبر executeBlock للحاوية القياسية. أي أن فهم/تعلّم "container" أولاً شرط لفهم make،
//   لأنها في الجوهر مجرد اسم/غلاف مميّز فوق نفس المفهوم — غرضها فقط تسمية نقطة دخول "تطبيق/عالم" جامع
//   يمكن أن يحوي أي شيء آخر في اللغة تحت مظلة واحدة، دون أي تقييد بيانات نقية (validateDataContainerBody
//   لا تُطبَّق عليها، تماماً كـ container/AUKT/chatbot).
//   مثال (بالصياغة الإنجليزية المبسّطة الجديدة المرافقة: make بدل let، show بدل print):
//     @make=myApp
//         fun greet(name) { return "Hello " + name; }
//         @table=users  row cells=["1","Sara"]; .end/table
//         @chatbot=bot  text model="rin-chat-1"; .end/chatbot
//         make msg = greet("World");
//         show msg;
//     .end/make
//   عائلة الكلمات الإنجليزية المبسّطة السهلة التعلّم المرافقة لمفهوم make (كل واحدة مرادف كامل بلا
//   أي فرق في السلوك عن مقابلها القديم، فيرث كل ميزاته): make (بدل let)، show (بدل print، حتى
//   show.log(...))، create(kind, name?) (بدل spawn) و run(fn, args?) (بدل callFn) أدناه.
//   إضافة تكميلية: دوال قياسية ديناميكية (تعمل من أي مكان في البرنامج، ليست حصرية على make)
//   تسمح بإنشاء/قراءة/كتابة/استدعاء أي حاوية أو حقل بالاسم *وقت التشغيل* (اسم/نوع محسوبَين، لا
//   يلزم معرفتهما وقت الكتابة): spawn(kind, name?)/create(kind, name?)، destroyContainer(name)،
//   hasContainer(name)، setField(container, key, value)، getField(container, key)،
//   hasField(container, key)، kindOf(name)، containerNames()، callFn(fn, args?)/run(fn, args?).
//   انظر التوثيق الكامل والأمثلة في
//   registerNatives() داخل rin_interpreter.cpp وفي docs/containers.md.

struct ContainerStmt : Stmt { ContainerStmt() { stmtKind = StmtKind::ContainerStmt; }
    std::string name; // قد تكون فارغة إن لم يُحدَّد اسم
    std::string easyKey; // Easy_key المكتوب: easy_key = "main"; — مفتاح بديل فريد يُحلّ به اسم الحاوية في دوال container.* (الافتراضي: مفتاحها الداخلي)
    std::string mask; // قناع: هوية منطقية مستقرة للحاوية، مستقلة عن الاسم
    std::vector<StmtPtr> body;
    ContainerKind kind = ContainerKind::PLAIN;
    bool isSite = false; // APP: كُتبت كـ @container.site / @name.site ⇒ kind="site" افتراضياً في الهوية (docs/container_app.md)

    // ---- Policy block (RCS-1.0 §3.13 Security) ----
    // مُعمَّمة من @make.(name) (انظر MakeStmt أدناه) إلى أي @container: نفس الكلمات الأربع
    // (use/need/allow/deny) + strict/version/description، لكن هنا **اختيارية تماماً** —
    // hasPolicy تبقى false ما لم تُستخدم فعلياً كلمة واحدة منها داخل جسم الحاوية، وعندها فقط
    // يُطبَّق التحقق (validateContainerPolicy في rin_make.cpp) بنفس آلية Make Unit تماماً، بلا
    // أي قوائم افتراضية (تلك حصراً لـ makeDefaultAllows حسب kind الخاص بـ Make). لا كسر توافق
    // عكسي: حاوية لا تستخدم أياً من هذه الكلمات تسلك تماماً كما تسلك اليوم (permissive).
    std::vector<std::string> uses;
    std::vector<std::string> needs;
    std::vector<std::string> allows;
    std::vector<std::string> denies;
    std::string version;
    std::string description;
    bool strict = false;
    bool hasPolicy = false;
};

// قناع (Mask): هوية منطقية قابلة لإعادة الاستخدام للحاويات/المجموعات/Volume.
// داخل @view/@element/@loop يُكتب كـ mask=...; ويُخزّن كخاصية. داخل @container/Group/Volume
// يُحوّل parser إلى هذا البيان حتى يربطه المفسّر بالنطاق الحاوي الحالي.
struct MaskStmt : Stmt { MaskStmt() { stmtKind = StmtKind::MaskStmt; }
    ExprPtr value;
    bool easyKey = false; // easy_key = "..."; (نفس الشكل، يحمله MaskStmt ويلتقطه parser ويضعه في ContainerStmt::easyKey)
};

// ---- Lifecycle (RCS-1.0 §3.2) ----
// on init/mount/update/destroy/error(params) { body }  -- داخل جسم أي @container.
// نُبقي "body" على شكل FunctionStmt جاهز (اسمه = "on " + hook فقط لأغراض رسائل الخطأ) بدل عقدة
// BlockStmt مجرّدة، حتى يُستخدَم المفسِّر Interpreter::callFunction الموجود فعلاً لاستدعاء الخُطّاف
// بلا أي آلية استدعاء موازية جديدة (نفس فحص عدد الوسائط، نفس حارس عمق الاستدعاء، إلخ).
struct LifecycleHookStmt : Stmt { LifecycleHookStmt() { stmtKind = StmtKind::LifecycleHookStmt; }
    std::string hook; // "init" | "mount" | "update" | "destroy" | "error"
    std::shared_ptr<FunctionStmt> asFunction; // params + body، يُبنى مباشرة عند التحليل
};

// ---- State (RCS-1.0 §3.3) ----
// state IDENT = expr; -- إعلان حقل "حالة" قابل للمراقبة داخل جسم حاوية. الفرق الوحيد عن `let`:
// أي إسناد لاحق لهذا الاسم (من داخل الحاوية أو من دالة مُعرَّفة بداخلها) يُطلق تلقائياً خُطّاف
// on update(prevState) إن كان معرَّفاً لنفس الحاوية (انظر Interpreter::evaluate على AssignExpr).
struct StateDeclStmt : Stmt { StateDeclStmt() { stmtKind = StmtKind::StateDeclStmt; }
    std::string name;
    ExprPtr initializer;
    bool fixed = false; // state fixed x = v;  -> يُهيَّأ مرة واحدة فقط؛ أي إسناد لاحق يُرفض بخطأ واضح (docs/EXTRA13.md)
};

// ---- Tree (RCS-1.0 §3.5, Phase 2) ----
// slot IDENT; -- مكان محجوز داخل جسم حاوية يُتوقَّع أن يملأه أب لاحقاً بحاوية ابن. Phase 2 تسجّل
// الاسم فقط (عبر Interpreter::containerSlots، لأجل الاستقصاء عبر native جديدة slotsOf) بلا فرض
// أي ربط فعلي لحاوية ابن حقيقية بكل slot وقت التحليل -- ذلك الربط (بناء نحو استدعاء يمرّر حاوية
// لكل slot صراحة، كما في مثال RCS-1.0 §3.5 الكامل) مؤجَّل لمرحلة لاحقة، تماماً كما توثّق المواصفة.
struct SlotDeclStmt : Stmt { SlotDeclStmt() { stmtKind = StmtKind::SlotDeclStmt; }
    std::string name;
};

// ---- Events (RCS-1.0 §3.6, Phase 2) ----
// emit STRING ("," expr)? ("bubbles")? ";"
// ملاحظة: EBNF الأصلية في RCS-1.0 §3.6 تكتب "emit IDENT"، لكن كل الأمثلة الفعلية في نفس القسم
// تستخدم اسم حدث كنص حرفي (STRING) دائماً، مثل "form:submitted" أو "cart:changed" أو
// "router:blocked" -- لا يصلح IDENT أصلاً لاحتواء ':'. التنفيذ هنا يتبع الأمثلة الفعلية حرفياً
// (STRING)، لا صياغة الـ EBNF المختصرة.
struct EmitStmt : Stmt { EmitStmt() { stmtKind = StmtKind::EmitStmt; }
    std::string eventName;
    ExprPtr nameExpr;     // اسم الحدث كقالب ديناميكي emit `chat:${room}` (يُقيَّم وقت التنفيذ؛ eventName فارغ حينها)
    ExprPtr payload;      // قد تكون nullptr (بلا payload) -- المعالج المطابق يُستدعى حينها بلا وسائط
    bool bubbles = false; // 'emit ... bubbles;' -- الصعود عبر كل مستويات الشجرة، لا الأب المباشر فقط
};

// on.event STRING (params) { body } -- معالج حدث يصعد إليه emit من أبناء هذه الحاوية المباشرين
// (أو أي جدّ إن استُخدمت 'bubbles' في emit). نفس أسلوب LifecycleHookStmt تماماً: الجسم يُبنى
// كـ FunctionStmt عادي جاهز للاستدعاء عبر Interpreter::callFunction الموجودة فعلاً.
struct EventHandlerStmt : Stmt { EventHandlerStmt() { stmtKind = StmtKind::EventHandlerStmt; }
    std::string eventName;
    ExprPtr nameExpr;     // on.event `chat:${room}` -- يُقيَّم عند تسجيل المعالج
    std::shared_ptr<FunctionStmt> asFunction;
};

// ---- Dependency (RCS-1.0 §3.14, Phase 3) ----
// requires IDENT ("," IDENT)* ";"  -- داخل جسم أي @container. تُفحَص فوراً وقت تنفيذها (بترتيبها
// النصّي داخل جسم الحاوية -- وضعها كأول عبارة، كما في كل أمثلة RCS-1.0 §3.14، يحقّق حرفياً معنى
// "تُفحَص عند on init() تلقائياً قبل أي كود آخر"، بلا الحاجة لآلية تأجيل منفصلة أو ربط ضمني بخُطّاف
// init). كل اسم يُفحَص عبر containers.count(name) (نفس آلية native hasContainer الموجودة فعلاً)؛
// أول اسم غير موجود يرمي RinError بكود E0041_MissingDependency فوراً (لا استمرار جزئي، ولا خيار
// لتعطيل الفحص -- "الهدف أمان مبكر لا مرونة" كما تنص المواصفة حرفياً).
struct DependencyStmt : Stmt { DependencyStmt() { stmtKind = StmtKind::DependencyStmt; }
    std::vector<std::string> names;
};

// ---- Make Unit: وحدة صناعة/بناء عامة وقابلة للسياسة ----
// @make.(name)
//     kind app;
//     use container;
//     use loop;
//     need container;
//     allow function;
//     deny import;
//     input source;
//     output result;
//     strict;
//     ...
// .end/make=name
//
// MakeUnit يظل Stmt مستقلًا (ويُنشأ كـ ContainerStmt عند التسجيل) حتى نحتفظ بتوافق
// الحاويات القديم، مع طبقة سياسة حقيقية تتحقق من القدرات المستخدمة داخل الجسم.
struct MakeStmt : ContainerStmt {
    std::string makeType = "app";
    // uses/needs/allows/denies/version/description/strict انتقلت إلى ContainerStmt الأساسية
    // (انظر §3.13 أعلاه) بما أنها الآن مُعمَّمة لأي حاوية، لا حصراً لـ Make Unit — MakeStmt
    // يرثها كما هي بلا أي تغيير في الاستخدام (make->uses ما زالت تعمل تماماً كالسابق).
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    std::vector<std::string> publics;
    std::vector<std::string> privates;
};

// @Containers.Group=name  <body>  .end/Containers.Group
struct ContainerGroupStmt : Stmt { ContainerGroupStmt() { stmtKind = StmtKind::ContainerGroupStmt; }
    std::string name;
    std::string mask;
    std::string easyKey; // easy_key = "..."; (مفتاح مكتوب بديل للمجموعة/الحجم)
    std::vector<StmtPtr> body;

    // ---- Policy block (RCS-1.0 §3.13 Security) ----
    // مُعمَّمة الآن أيضاً إلى @Containers.Group (سابقاً @container/@make.(name) حصراً): نفس
    // الكلمات الأربع (use/need/allow/deny) + strict/version/description، اختيارية تماماً تماماً
    // كما في ContainerStmt (انظر حقولها أعلاه لشرح كامل) -- hasPolicy تبقى false ما لم تُستخدم
    // فعلياً كلمة واحدة منها مباشرة داخل جسم المجموعة (لا داخل حاوية/مجموعة فرعية بداخلها؛ تلك
    // تُطبَّق سياستها الخاصة بها بشكل مستقل تماماً)، وعندها فقط يُطبَّق التحقق
    // (validateContainerGroupPolicy في rin_make.cpp، بنفس آلية enforcePolicy المشتركة). القدرات
    // المفحوصة (makeCapabilities) تُجمَع من كامل شجرة المجموعة (بما فيها كل الحاويات/المجموعات
    // الفرعية المتداخلة بداخلها، مثل الحاويات نفسها)، فيمكن لسياسة مجموعة أن تمنع/تفرض قدرة
    // (مثل "api" أو "import") على مستوى المجموعة كاملة دفعة واحدة، بدل تكرارها على كل حاوية
    // بداخلها على حدة. مجموعة لا تستخدم أياً من هذه الكلمات تسلك تماماً كما تسلك اليوم (permissive،
    // بلا كسر أي توافق عكسي).
    std::vector<std::string> uses;
    std::vector<std::string> needs;
    std::vector<std::string> allows;
    std::vector<std::string> denies;
    std::string version;
    std::string description;
    bool strict = false;
    bool hasPolicy = false;
};

// @Volume=name  <body>  .end/Volume
struct VolumeStmt : Stmt { VolumeStmt() { stmtKind = StmtKind::VolumeStmt; }
    std::string name;
    std::string mask;
    std::string easyKey; // easy_key = "..."; (مفتاح مكتوب بديل للمجموعة/الحجم)
    std::vector<StmtPtr> body;
};

// @Program=name  <body>  .end/Program
// بداية/نهاية صريحتان لبرنامج Rin بأكمله (أو لجزء رئيسي منه)، على نمط Containers.Group/Volume
// تماماً لكن على مستوى البرنامج نفسه لا مستوى حاوية واحدة: تطبع علامة بداية عند الدخول وعلامة
// نهاية (مع مدة التنفيذ) عند الخروج، بصرف النظر عن أي @Containers.Group/@Volume داخلية. اختيارية
// تماماً — الملفات التي لا تستخدمها تعمل كما كانت دائماً بلا أي تغيير.
//
// نقطة دخول حقيقية: أقرب @Program إلى سطح الملف (غير المتعشِّشة داخل أي @Program أخرى) تحصل
// تلقائياً على متغيّر "args" (مصفوفة نصوص = وسائط سطر الأوامر، أو فارغة) مُعرَّفاً في بيئتها —
// انظر Interpreter::execute(ProgramStmt) وsetProgramArgs() في rin_interpreter.h/.cpp.
//
// الاسترداد (recover): عبارة اختيارية `recover (err) { ... }` أو `recover { ... }` تُكتَب مباشرة
// قبل `.end/Program` (بنفس مكان `catch` بعد `try`) -- إن وُجدت، أي خطأ غير مُدار يحدث أثناء تنفيذ
// جسم Program (RinError أو throw صريح) لا يُعاد رميه بعد الآن، بل يُلتَقط هنا ويُنفَّذ جسم
// recover بدلاً منه، فيستمر البرنامج بعده بشكل طبيعي (تماماً كأن @Program كانت كتلة try/catch
// كاملة حول جسمها). المتغير err (إن سُمِّي) هو map بنفس شكل متغير catch في try/catch تماماً:
// {message, line} دائماً، و{code} إن كان خطأ تشخيصياً، و{value} إن كان throw صريحاً بقيمة. بلا
// recover، السلوك كما كان: طباعة علامة "❌ .end/Program ... فشل" ثم إعادة رمي الخطأ كما هو.
//
// الإنهاء المضمون (finally): عبارة اختيارية `finally { ... }` تُكتَب أيضاً مباشرة قبل `.end/Program`
// (بأي ترتيب مع recover). إن وُجدت، جسمها يُنفَّذ دائماً مرة واحدة بالضبط قبل نهاية هذه Program
// فعلياً — نجحت الـ Program، استُرِدَّت (recover)، أُوقفت يدوياً (@stop، انظر StopStmt أدناه)، أو
// فشلت بلا recover (وحتى في هذه الحالة الأخيرة finally تُنفَّذ *قبل* إعادة رمي الخطأ للأعلى). لا
// تصل قيمة/متغيّر خطأ إليها (على عكس recover) — دورها التنظيف/الإغلاق الحتمي فقط، بنفس معنى
// finally في لغات أخرى.
struct ProgramStmt : Stmt { ProgramStmt() { stmtKind = StmtKind::ProgramStmt; }
    std::string name;
    std::string mask;
    std::vector<StmtPtr> body;
    std::string recoverName;                // اسم متغير الخطأ داخل recover (اختياري، قد يبقى فارغاً)
    std::shared_ptr<BlockStmt> recoverBody;  // nullptr = لا يوجد recover لهذه الـ Program (السلوك الافتراضي: إعادة الرمي)
    std::shared_ptr<BlockStmt> finallyBody;  // nullptr = لا توجد finally لهذه الـ Program
};

// '@stop;' أو '@stop expr;' -- إنهاء نظيف وفوري لأقرب @Program مفتوحة حالياً (وليس كامل البرنامج
// ولا الدالة الحالية: هذه ليست 'return' ولا 'break'). يقفز مباشرة إلى finally (إن وُجدت لهذه
// الـ Program) ثم علامة نهاية النجاح المعتادة 🏁، ثم يستمر تنفيذ البرنامج بعد `.end/Program`
// الخاصة بها كالمعتاد — تماماً كأن جسمها انتهى طبيعياً عند هذه النقطة. غير مسموح خارج أي @Program
// (خطأ تنفيذ صريح، بنفس أسلوب 'return' خارج دالة -- انظر Interpreter::run()). القيمة الاختيارية
// (إن وُجدت) تصبح "نتيجة" هذه الـ Program، تُقرَأ لاحقاً عبر الدالة المدمجة الجديدة programResult()
// (انظر StopProgramSignal في rin_interpreter.h).
struct StopStmt : Stmt { StopStmt() { stmtKind = StmtKind::StopStmt; }
    ExprPtr value; // قد تكون null (يعادل '@stop;' بلا قيمة -> نتيجة nil)
};

// Section=name  <body>  .end/Section
struct SectionStmt : Stmt { SectionStmt() { stmtKind = StmtKind::SectionStmt; }
    std::string name;
    std::vector<StmtPtr> body;
};

// Translations  <body: translation...>  .end/Translations
struct TranslationsStmt : Stmt { TranslationsStmt() { stmtKind = StmtKind::TranslationsStmt; }
    std::vector<StmtPtr> body;
};

// translation lang="ar" text="مرحبا";
struct TranslationStmt : Stmt { TranslationStmt() { stmtKind = StmtKind::TranslationStmt; }
    std::string lang;
    std::string text;
    ExprPtr langExpr;     // translation lang=`..${}..` (قالب ديناميكي، يُقيَّم وقت التنفيذ)
    ExprPtr textExpr;     // translation text=`مرحباً ${name}`
};

// link to=name;               -> ربط بلا نسخ عبر اسم الحاوية (كما كان)
// link id="X";                -> نفس الشيء، لكن الهدف يُحلّ عبر معرّف ربط عام (link.id) بدل الاسم؛
//                                 هذا هو الشكل الذي يجعل الربط يعمل عبر الملفات (rin/html/js/cpp)
//                                 لأن المعرّف "X" يبقى ثابتاً حتى لو اختلف اسم الحاوية من ملف لآخر.
struct LinkStmt : Stmt { LinkStmt() { stmtKind = StmtKind::LinkStmt; }
    std::string target; // فارغ إن استُخدم byId
    std::string byId;   // فارغ إن استُخدم target (link to=)
    bool readOnly = false; // link to=X readonly;  -> قراءة فقط: الكتابة عبر الربط تُرفض بخطأ واضح
    std::string filePath; // link file="./x.rin" [as=ns];  -> يربط ملفاً كاملاً (يُحمَّل كنطاق معزول ثم يُربط حياً)
    std::string alias;    // اسم نطاق الملف (افتراضياً اسم الملف بلا الامتداد)
    std::vector<std::string> only;   // link to=X only=a,b;   -> يكشف هذه الأسماء فقط من X
    std::vector<std::string> except; // link to=X except=a,b;  -> يكشف كل شيء عدا هذه الأسماء
    bool unlink = false;   // unlink to=X;          -> يفكّ ربطاً سابقاً (الحاوية الحالية فقط)
    std::vector<std::pair<std::string, std::string>> rename; // (محلي, اسم الهدف): link a as x from X;  /  only=a as x
    std::string prefix;    // link to=X prefix=cfg_;  -> أسماء الهدف تظهر محلياً بهذه البادئة
};

// link.id="X";  (بداخل جسم حاوية) -> يسجّل "X" كـ"معرّف ربط" عام (container.link.id) لهذه الحاوية،
// بحيث يمكن لاحقاً استهدافها من أي مكان عبر 'link id="X";' بدل تكرار اسمها، ويمكن لملفات خارج
// Rin (html/js/cpp) أن تُشير لنفس "X" عبر اتفاقية بسيطة (انظر tools/rin_link_index.py) لتُعتبر
// "مرتبطة" منطقياً بنفس الحاوية دون أن ينفّذها مفسّر Rin مباشرة.
struct LinkIdDeclStmt : Stmt { LinkIdDeclStmt() { stmtKind = StmtKind::LinkIdDeclStmt; }
    std::string id;
};

// tying with=name;
struct TyingStmt : Stmt { TyingStmt() { stmtKind = StmtKind::TyingStmt; }
    std::string target;
};

// merge with=name;
struct MergeStmt : Stmt { MergeStmt() { stmtKind = StmtKind::MergeStmt; }
    std::string target;
};

// installation name; / simplified installation name; / installation name format=zip;
struct InstallationStmt : Stmt { InstallationStmt() { stmtKind = StmtKind::InstallationStmt; }
    std::string target;
    bool simplified = false;
    std::string format; // فارغ = الصيغة النصية الافتراضية (.rin) ؛ "zip" = أرشيف zip حقيقي على القرص
};

// save; / save path="..."; / simplified save path="..."; / save format=png; / save path="..." format=zip;
struct SaveStmt : Stmt { SaveStmt() { stmtKind = StmtKind::SaveStmt; }
    ExprPtr path; // قد تكون فارغة (nullptr)
    bool simplified = false;
    std::string format; // فارغ = ".rin" نصي افتراضي ؛ "png" (حصراً لـ container.table/table) ؛ "zip"
};

// row cells=[v1, v2, ...];  -> يُضيف صفاً واحداً إلى الجدول الحالي (داخل container.table أو table فقط)
struct RowStmt : Stmt { RowStmt() { stmtKind = StmtKind::RowStmt; }
    ExprPtr cells; // يُتوقَّع أن يكون تعبير مصفوفة (ArrayExpr) لكن أي تعبير يُقيَّم إلى Value::ARRAY مقبول
};

// style value="style://<theme>";  -> يضبط نمط عرض الجدول الحالي (داخل container.table أو table فقط)
// الصيغة تتبع مخطط شبيه بالـ URI: "style://dark" / "style://light" / "style://grid" ...
struct StyleStmt : Stmt { StyleStmt() { stmtKind = StmtKind::StyleStmt; }
    ExprPtr value;
};

// document id="u1" fields={ name: "Ali", age: 30 };  -> يُدرج (أو يُحدّث إن كان الـ id موجوداً مسبقاً)
// مستنداً واحداً داخل حاوية NoSQL الحالية (container.doc أو doc فقط). 'fields' كائن/قاموس حر البنية
// (schema-less)، تماماً كمستندات JSON في قواعد البيانات اللاعلاقية.
struct DocumentStmt : Stmt { DocumentStmt() { stmtKind = StmtKind::DocumentStmt; }
    ExprPtr id;     // معرِّف المستند (نص)
    ExprPtr fields; // حقول المستند (map)
};

// file path="...";
struct FileStmt : Stmt { FileStmt() { stmtKind = StmtKind::FileStmt; }
    ExprPtr path;
};

// route method="GET" path="/users/1" status=200 body={...};  -> تُستخدم فقط داخل @container.api
struct RouteStmt : Stmt { RouteStmt() { stmtKind = StmtKind::RouteStmt; }
    ExprPtr method;
    ExprPtr path;
    ExprPtr status;
    ExprPtr body;
};

// @import "lib/data.og.rin";           -> يدمج كل عبارات المكتبة مباشرة داخل النطاق الحالي (بلا حاوية)
// @import "lib/data.og.rin" as data;   -> يسجّل الاستيراد كحاوية باسم 'data' (نفس آلية container.import)
//                                          بحيث يمكن لاحقاً ربطها بـ link/tying/merge كأي حاوية عادية.
// يُحلَّل المسار أولاً ضمن سجل المكتبات المدمجة داخل المفسّر (rin_stdlib_libs.h)، وإن لم يوجد
// يُقرأ كملف فعلي على القرص (نسبةً إلى basePath) — تماماً بكافة عمليات الملفات في اللغة.
//
// Modules (additive): لو استخدمت المكتبة المستورَدة 'export' على أي تصريح أعلى مستوى فيها ولو
// مرة واحدة (انظر Stmt::exported أعلاه)، يتحول الدمج المباشر (@import بلا 'as') من "كل شيء" إلى
// "المُصدَّر فقط" تلقائياً -- بلا أي صياغة إضافية مطلوبة، وبتوافقية كاملة للخلف: أي مكتبة موجودة
// مسبقاً لا تحتوي 'export' إطلاقاً تستمر بالدمج الكامل تماماً كما كانت دائماً. انظر شرح كامل
// الفلسفة (ولماذا class/struct استثناء) في Interpreter::execute(ImportStmt) بـ rin_interpreter.cpp.
struct ImportStmt : Stmt { ImportStmt() { stmtKind = StmtKind::ImportStmt; }
    ExprPtr path;      // مسار/اسم المكتبة (نص)
    std::string alias; // فارغ = دمج مباشر في النطاق الحالي
    bool reexportAll = false;                     // export * from "path";  (يُصدّر كل ما تُصدّره تلك الوحدة)
    std::vector<std::string> reexportedNames;     // تُملأ وقت التنفيذ: الأسماء التي أضافها هذا الاستيراد
};

// import { a, b, c } from "path";  -> استيراد انتقائي صريح (بلا '@'، صياغة جديدة كلياً، لا تتقاطع
// مع '@import' أعلاه إطلاقاً). يتطلّب أن يكون كل اسم مطلوب مُصدَّراً فعلاً عبر 'export' في الملف
// المستورَد (بلا استثناء توافقية للخلف هنا؛ صياغة جديدة كلياً لا يعتمد عليها أي برنامج قديم) --
// وإلا خطأ واضح فوراً (اسم غير مُصدَّر، أو غير موجود إطلاقاً). كل اسم يُدرَج مباشرة في النطاق
// الحالي بنفس اسمه (لا alias فردي لكل عنصر -- أبسط ما يمكن، طبقة تسمية واحدة لا أكثر).
// إعادة التسمية: import { a as b, c } from "path";  -> aliases[i] = الاسم المحلي لـ names[i] (فارغ = نفس الاسم).
struct ImportSelectedStmt : Stmt { ImportSelectedStmt() { stmtKind = StmtKind::ImportSelectedStmt; }
    std::vector<std::string> names;
    std::vector<std::string> aliases; // موازٍ لـ names
    ExprPtr path;
    ExprPtr fallback; // nullable: `let a, b from "p" else {"a": 1, "b": 2};` -- قيم بديلة (قاموس) إن لم تُوجد الوحدة (E0029)
};

// ---- Indsintime rendering engine: view strands + reactive state (Warp) ----
// هذا امتداد إضافي بحت (additive) فوق لغة الحاويات أعلاه — لا يُعدِّل أي عقدة موجودة.
// يمنح RIN مفردات واجهة كاملة (Text/Image/Button/Card/Column/Row/Stack/...) بجانب
// container.object/portal/block/sticker الموجودة أصلاً (والتي تبقى صالحة تماماً كما هي).
//
// @view.<Kind>=name   key=expr; ...   [<@view... متداخلة>]   .end/view
//   مثال:
//     @view.Column=root
//       gap=16; padding=20;
//       @view.Text=title text="Welcome to Rin"; size=22; .end/view
//     .end/view
//
// warp name = expr;   -> خلية حالة تفاعلية (reactive state cell)، يُعاد تقييم أي وصلة
//   Strand تقرأ منها تلقائياً عبر محرّك Shuttle (انظر indsin/rin_indsin_shuttle.h) كلما تغيّرت،
//   سواء كان التغيير من محرِّر المستخدم (Hot Reload) أو وقت التشغيل (نقرة زر مثلاً).

// key=expr;  سمة واحدة داخل كتلة @view (القيمة أي تعبير RIN عادي: نص/رقم/متغيّر warp/نداء دالة)
struct ViewAttr {
    std::string key;
    ExprPtr value;
    int line = 0;
};

enum class UiRole { VIEW, ELEMENT, LOOP };

struct ViewStmt : Stmt { ViewStmt() { stmtKind = StmtKind::ViewStmt; }
    std::string name;                          // قد يكون فارغاً (Strand مجهول الاسم)
    std::string kindTag;                       // "Column" / "Text" / "Button" / ... أو وسم مخصَّص (Bolt plugin)
    UiRole role = UiRole::VIEW;                // VIEW قديم؛ ELEMENT وظيفة جاهزة؛ LOOP قماش/Canvas
    std::vector<ViewAttr> attrs;
    std::vector<std::shared_ptr<ViewStmt>> children;
};

// Binding declared by a Container. The container owns behavior; the Element owns no styling.
// Syntax: on.<element>.<event> = handler(...);
struct UiBindingStmt : Stmt { UiBindingStmt() { stmtKind = StmtKind::UiBindingStmt; }
    std::string target;
    std::string event;
    ExprPtr handler;
};

// warp name = expr;
struct WarpStmt : Stmt { WarpStmt() { stmtKind = StmtKind::WarpStmt; }
    std::string name;
    ExprPtr initializer;
};

// ---- Rin Indsin: Theme (Pattern Book) declaration ----
// @theme=<Name>   key=expr; ...   .end/theme
//   مثال:
//     @theme=Midnight
//       active=true;
//       primary="#7C5CFF";
//       danger="#D14545";
//     .end/theme
//
// امتداد إضافي فوق Indsintime تماماً كـ @view/warp أعلاه: لا كتل متداخلة، فقط سمات key=expr
// مسطّحة. كل مفتاح إما اسم دور لوني دلالي (primary/secondary/success/danger/warning/info/
// neutral/surface/background/text/text_muted/border) بقيمة نصية "#RRGGBB"، أو المفتاح الخاص
// "active" (قيمة منطقية) الذي يجعل هذا الـTheme هو النشط فور تسجيله. انظر
// indsin/rin_indsin_tokens.h لمنطق التسجيل والتحليل (registerThemesFromProgram).
struct ThemeStmt : Stmt { ThemeStmt() { stmtKind = StmtKind::ThemeStmt; }
    std::string name;
    std::vector<ViewAttr> attrs; // يعاد استخدام ViewAttr (key/value/line) نفسه بدل بنية مكررة
};

// ---- Rin Indsin: Effect declaration (Effects Studio) ----
// @effect=<Name>  key=expr; ...  .end/effect   — نفس شكل @theme (سمات مسطّحة)، لذلك يرث ThemeStmt.
//   مثال:
//     @effect=wobble
//       duration=900; easing="easeInOut"; iterations="infinite"; direction="alternate";
//       from="x:-6"; at50="x:6,opacity:.8"; to="x:0";
//     .end/effect
// المفاتيح: duration/delay/easing/iterations/direction/fill/base/frames/from/to/atNN + معادلات x_fn/y_fn/scale_fn/…
// انظر indsin/rin_indsin_effects.h (registerEffectsFromProgram).
struct EffectStmt : ThemeStmt { EffectStmt() {} };

// ---- Rin Indsin: Font declaration (CustomFont / FontLoad) ----
// @font=<Family>  src="fonts/brand.woff2"; weight="100 900"; style="normal"; display="swap"; axes="wght 100 900"; .end/font
// نفس شكل @theme/@effect (سمات مسطّحة) فيرث ThemeStmt؛ يُسجَّل في FontRegistry (indsin/rin_indsin_typography.h).
struct FontStmt : ThemeStmt { FontStmt() {} };

// ---- Call-style object literal ----
// .object("user01")
//     name("ABOO");
//     age(19);
//     online(true);
//     image:("img.png");     -> الشكل المُنمَّط (typed) `field:(value)` مطابق وظيفياً لـ `field(value)`
//     number:();              -> بلا وسيطة => قيمة الحقل تكون nil
//     container.();            -> (اختياري) يربط هذا الكائن بسجل عام (objectRegistry في المفسّر)
//                                  بحيث يمكن الوصول إليه لاحقاً من أي مكان عبر نفس المعرّف، تماماً
//                                  كآلية link.id للحاويات، وهو ما يجعل view.print/object("user01")
//                                  قادراً على إيجاده حتى خارج النطاق الذي أُنشئ فيه.
// .end/object
//
// ملاحظة: هذا شكل مختلف تماماً عن `.object=text` (انظر أعلاه، لا يزال صالحاً بلا أي تغيير)؛
// التمييز بينهما يحدث في المحلل النحوي عبر التوكن التالي مباشرة بعد `.object`: '=' للشكل القديم،
// '(' لهذا الشكل الجديد.
//
// وقت التنفيذ: يُبنى كائن من نوع Value::MAP من كل أزواج (field, value) بالترتيب المكتوب، ويُعرَّف
// كمتغيّر باسم المعرّف (id) في النطاق الحالي (تماماً كـ let)، بحيث `print user01;` يعمل مباشرة بعد
// `.object("user01") ... .end/object` في نفس الملف/النطاق.
struct ObjectFieldCall {
    std::string name;   // اسم الحقل، مثال: "name", "age", "image", "number"
    bool typed = false;  // true عند الكتابة بصيغة `field:(value)` بدل `field(value)` (بلا فرق دلالي)
    ExprPtr value;        // قد تكون فارغة (nullptr) لصيغة `field();` بلا وسيطة => قيمة الحقل nil
    int line = 0;
};
struct ObjectLiteralStmt : Stmt { ObjectLiteralStmt() { stmtKind = StmtKind::ObjectLiteralStmt; }
    std::string id;                       // النص الذي مُرِّر إلى .object("...")
    std::vector<ObjectFieldCall> fields;
    bool linkToContainer = false;         // true إن ظهرت `container.();` داخل الجسم
};

// view.print/object(expr);
// معاينة حيّة (live preview) لكائن في الكونسول: يقبل expr إما نصاً (معرّف id سُجِّل مسبقاً عبر
// `container.();` داخل `.object("id") ... .end/object`) أو قيمة MAP مباشرة (مثال: نتيجة
// `.object(...)` مُعرَّفة كمتغيّر، أو أي قاموس آخر). لا يُنشئ كائناً جديداً بذاته؛ فقط يعرض ما هو
// موجود بالفعل بتهيئة بطاقة معاينة متعددة الأسطر، مسبوقة برمز 🖼️ يلتقطه RinConsoleFormatter.kt.
struct ViewPrintObjectStmt : Stmt { ViewPrintObjectStmt() { stmtKind = StmtKind::ViewPrintObjectStmt; }
    ExprPtr target;
};

} // namespace rin
