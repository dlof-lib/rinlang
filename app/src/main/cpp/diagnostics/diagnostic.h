#pragma once
// Rin Diagnostics - diagnostic.h
//
// تعريف Diagnostic نفسه: كائن موحّد يمثّل أي خطأ/تحذير/ملاحظة يصدر عن أي
// مرحلة من مراحل معالجة Rin (Lexer, Parser, Interpreter/TypeChecker،
// وطبقة قاعدة البيانات المدمجة: schema/index/relation/transaction/...).
//
// انظر docs/ERROR_SYSTEM.md لجدول كامل بكل الأكواد ومتى تُستخدم.
#include <string>
#include <vector>
#include <optional>
#include "source_location.h"

namespace rin::diag {

enum class Severity { Error, Warning, Note, Help };

inline const char* severityName(Severity s) {
    switch (s) {
        case Severity::Error:   return "error";
        case Severity::Warning: return "warning";
        case Severity::Note:    return "note";
        case Severity::Help:    return "help";
    }
    return "error";
}

// ------------------------------------------------------------------------
// جدول أكواد الأخطاء (E-codes) والتحذيرات (W-codes). أضف هنا أولاً أي كود
// جديد قبل استخدامه في أي مرحلة، حتى يبقى مصدراً وحيداً للحقيقة (single
// source of truth) ويظهر تلقائياً في --format=json وdocs.
// ------------------------------------------------------------------------
enum class Code {
    E0001_UndefinedVariable,
    E0002_DuplicateVariable,
    E0003_InvalidAssignment,
    E0004_InvalidType,
    E0005_TypeMismatch,
    E0006_UnknownFunction,
    E0007_InvalidArguments,
    E0008_InvalidReturn,
    E0009_MissingReturn,
    E0010_ParserError,
    E0011_UnexpectedToken,
    E0012_MissingToken,
    E0013_InvalidExpression,
    E0014_InvalidContainer,
    E0015_UnknownContainer,
    E0016_InvalidProperty,
    E0017_UndefinedProperty,
    E0018_InvalidSchema,
    E0019_SchemaViolation,
    E0020_InvalidDocument,
    E0021_InvalidIndex,
    E0022_InvalidRelation,
    E0023_TransactionError,
    E0024_MigrationError,
    E0025_CacheError,
    E0026_AsyncError,
    E0027_AwaitOutsideAsync,
    E0028_ImportError,
    E0029_ModuleNotFound,
    E0030_CircularDependency,
    E0031_GenericError,
    E0032_InvalidGenericArgument,
    E0033_OwnershipError,
    E0034_BorrowError,
    E0035_RuntimeError,
    E0036_IOFailure,
    E0037_NetworkError,
    E0038_PackageError,
    E0039_InternalCompilerError,
    E0040_UnsupportedFeature,
    E0041_MissingDependency, // RCS-1.0 §3.14 Dependency: 'requires X;' حيث X غير موجودة في الشجرة وقت الفحص
    E0042_InvalidSql, // RIN CONTAINER SQL: خطأ تركيبي في نص استعلام RCSQL، أو رمز خارج القائمة المسموحة (/ : & () #)
    // ---- المتغيرات الحيّة (Living Variables): stone/gauge/tape/lens/fuse/bell/trial — docs/living-variables.md ----
    E0043_FrozenVariable,   // إسناد/تعديل لمتغيّر stone (مُجمَّد عند التصريح)
    E0044_RangeViolation,   // gauge ... strict: قيمة خارج المدى المسموح (أو gauge يحمل غير الأرقام)
    E0045_DerivedReadOnly,  // إسناد إلى lens (مشتق للقراءة فقط) أو lens يعتمد على نفسه
    E0046_LiveMisuse,       // استعمال خاطئ: undo بلا tape، bell على lens، abort خارج trial، خاصية لا تخص هذا النوع
    E0047_BellLoop,         // جرس (bell) يعيد تفعيل نفسه بلا نهاية (عمق التداخل > 16)
    E0048_LetElseFallthrough, // let ... else { ... }: كتلة else انتهت دون مغادرة النطاق (return/break/continue/throw/abort)
    E0049_AcceptRejected,   // accept ... strict: قيمة رفضها شرط القبول (أو القيمة الابتدائية لم تُقبل ولا بديل else)
    E0050_BaseMisuse,       // base: inc/dec على غير رقم، أو rebase/rewind على متغيّر ليس base
    E0051_ContractViolated, // pre/post ... strict: شرط «قبل» أو «بعد» كُذِّب (أو القيمة الابتدائية لا تحقّق شرط «بعد»)

    W0001_UnusedVariable,
    W0002_UnusedImport,
    W0003_UnreachableCode,
    W0004_DeprecatedFeature,
    W0005_ShadowedVariable,
    W0006_UnnecessaryConversion,
    W0007_UnusedFunction,
    W0008_SuspiciousComparison,
};

// "E0001" / "W0001" ...
std::string codeString(Code c);
// اسم الكود المختصر بالإنجليزية (UndefinedVariable ...)، يُستخدم في JSON/LSP كـ source/name.
std::string codeName(Code c);
Severity defaultSeverity(Code c); // W-codes -> Warning افتراضياً، E-codes -> Error
// عنوان بشري قصير للكود ("Undefined variable"، "Type mismatch"...) يظهر في ترويسة الرسالة الغنيّة
// بجانب الكود نفسه، فيفهم القارئ نوع الخطأ قبل أن يقرأ الرسالة. مشتقّ من codeName بفصل الكلمات.
std::string codeTitle(Code c);
// "E0021" -> Code (يعيد false إن لم يوجد). يُستخدم لتحويل رسائل الأخطاء القديمة "[E0021] ..." إلى Diagnostic.
bool codeFromString(const std::string& s, Code& out);
// الفئة العامة للكود: "syntax" / "name" / "type" / "runtime" / "module" / "data" / "live" / "lint".
// تُستخدم لاختيار أيقونة/لون الترويسة وللتجميع في الملخّص.
std::string codeCategory(Code c);

// موقع ثانوي مرتبط بالتشخيص الرئيسي ("عُرِّف أول مرة هنا"، "فُتحت هذه الكتلة هنا"...). يُعرض كمقطع
// مصدر مصغَّر تحت المقطع الرئيسي، فيرى المستخدم السبب والنتيجة معاً دون أن يفتّش في الملف.
struct RelatedSpan {
    SourceLocation location;
    std::string message;
};

// ------------------------------------------------------------------------
// Diagnostic: التمثيل الموحّد لأي خطأ/تحذير عبر كل مراحل Rin.
// ------------------------------------------------------------------------
struct Diagnostic {
    Severity severity = Severity::Error;
    Code code;
    std::string message;                 // العنوان المختصر: "type mismatch", "undefined variable `x`"
    std::optional<std::string> reason;    // "لماذا حدث؟" — سطر reason:
    std::optional<std::string> expected;  // لأخطاء النوع/التوكن: القيمة المتوقعة
    std::optional<std::string> found;     // القيمة الفعلية الموجودة
    SourceLocation location;

    std::vector<std::string> notes;       // أسطر note: إضافية
    std::vector<std::string> hints;       // أسطر help: (قد تحوي أمثلة كود على أسطر متعددة)
    std::vector<std::string> suggestions; // "did you mean `x`?" / "possible matches"
    std::vector<std::string> causedBy;    // سلسلة Caused by: (الأقدم أولاً أو الأحدث أولاً حسب الاستدعاء)
    std::optional<std::string> label;     // نص قصير يُكتب بجانب السهم مباشرةً ("لم يُعرَّف هنا")؛ إن غاب يُشتقّ من expected/found
    std::vector<RelatedSpan> related;     // مواقع ثانوية ("defined here") تُعرض كمقاطع مصغَّرة

    Diagnostic() : code(Code::E0031_GenericError) {}
    Diagnostic(Code c, std::string msg, SourceLocation loc)
        : severity(defaultSeverity(c)), code(c), message(std::move(msg)), location(std::move(loc)) {}

    Diagnostic& withReason(std::string r) { reason = std::move(r); return *this; }
    Diagnostic& withExpectedFound(std::string exp, std::string fnd) {
        expected = std::move(exp); found = std::move(fnd); return *this;
    }
    Diagnostic& withHint(std::string h) { hints.push_back(std::move(h)); return *this; }
    Diagnostic& withNote(std::string n) { notes.push_back(std::move(n)); return *this; }
    Diagnostic& withSuggestion(std::string s) { suggestions.push_back(std::move(s)); return *this; }
    Diagnostic& withCause(std::string c) { causedBy.push_back(std::move(c)); return *this; }
    Diagnostic& withLabel(std::string l) { label = std::move(l); return *this; }
    Diagnostic& withRelated(SourceLocation loc, std::string msg) {
        related.push_back({std::move(loc), std::move(msg)}); return *this;
    }
    Diagnostic& asWarning() { severity = Severity::Warning; return *this; }

    bool isError() const { return severity == Severity::Error; }
};


// يحوّل خطأً قديماً بلا Diagnostic (رسالة نصية + سطر، وقد تبدأ بـ "[E0021] ") إلى Diagnostic كامل حتى
// يظهر بنفس البطاقة الغنيّة. البادئة "[Exxxx] " تُستخرج كوداً وتُحذف من الرسالة؛ وبدونها يُستعمل
// [fallback]. الموقع: (file, line, 1) وتُحسَّن دقته وقت العرض.
Diagnostic fromLegacy(const std::string& message, int line, const std::string& file,
                      Code fallback = Code::E0035_RuntimeError);

} // namespace rin::diag
