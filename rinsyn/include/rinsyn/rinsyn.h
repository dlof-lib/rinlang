// rinsyn.h — RinSyn: المحرّك الرسمي الموحّد لتلوين الكود والرموز (symbols) للغة Rin.
//
//  * نواة C++17 واحدة بلا أي اعتماد (لا STL غير القياسية، لا JNI، لا Android) تعمل في:
//    أندرويد (JNI) · ويندوز/لينكس/ماك (مكتبة + CLI + LSP) · الويب (WASM) · VS Code وأي محرر LSP ·
//    Visual Studio (P/Invoke) · Python/Go/Swift/… عبر واجهة C (rinsyn_c.h).
//  * لا يرمي استثناءات أبداً: كود ناقص أثناء الكتابة (نص غير مغلق، قوس مفقود…) يُلوَّن بأفضل ما يمكن،
//    بخلاف rin::Lexer الذي يرمي عند أول خطأ فيُفقد التلوين كله.
//  * بلا تقريب بـ regex: ماسح حرفياً يعكس قواعد rin_lexer.cpp (أرقام بأسس/فواصل/لواحق، عائلة #،
//    `$ ^ &` المختصرة، `?! !?`، عوامل `=[×]= <!=g=?> ==> <=>`، النصوص والقوالب `${}` المتداخلة وتنسيقاتها،
//    رموز الهروب، المعالج المسبق RIN___ واختصاراته وaliases، كتل piano، ترويسة #!rin) + تعليقات تُحفَظ.
//  * تزايدي (incremental): applyEdit يعيد مسح الأسطر المتأثرة فقط ويتوقف حين تتطابق حالة نهاية السطر.
//
// الإحداثيات: line = سطر صفري، col = إزاحة بايت UTF-8 صفرية داخل السطر (اصطلاح rinedit نفسه).
// دوال *Utf16 تُحوّل الأعمدة لوحدات UTF-16 (Kotlin/JS/C#/LSP).
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "rinsyn_kinds.gen.h"

#define RINSYN_VERSION "1.0.0"

namespace rinsyn {

struct Span {
    int line = 0;
    int startCol = 0;   // بايت
    int endCol = 0;     // بايت، حصري
    Kind kind = Kind::Default;
    uint8_t mods = 0;   // bit i = kLspModifiers[i]
};

enum class SymKind : uint8_t {
    Function = 0, Method, Class, Struct, Enum, Interface, Variable, Constant, Property,
    Container, Block, Template, Label, Import, Macro, Namespace, Program
};
const char* symKindName(SymKind);
int symKindToLsp(SymKind);     // قيم LSP SymbolKind (1-based)

struct Symbol {
    std::string name;
    std::string detail;        // توقيع/نوع فرعي: "(a, b)" · "extends Base" · "container.data"
    SymKind kind = SymKind::Variable;
    int line = 0, col = 0, endCol = 0;                  // موضع الاسم (selectionRange)
    int rangeStartLine = 0, rangeStartCol = 0;          // مدى التصريح كاملاً
    int rangeEndLine = 0, rangeEndCol = 0;
    int parent = -1;                                    // فهرس الأب في symbols() أو -1
    int depth = 0;
};

enum class Severity : uint8_t { Error = 0, Warning = 1, Info = 2, Hint = 3 };
struct Diagnostic {
    int line = 0, startCol = 0, endLine = 0, endCol = 0;
    Severity severity = Severity::Error;
    std::string code;          // RS0001…
    std::string message;
};

enum class FoldKind : uint8_t { Region = 0, Comment = 1, String = 2, Block = 3, Preproc = 4, Embedded = 5 };
struct Fold { int startLine = 0, endLine = 0; FoldKind kind = FoldKind::Region; };

struct BracketMatch {
    bool found = false;
    int line = 0, col = 0;         // القوس المطابق
    int line0 = 0, col0 = 0;       // القوس الأصلي (فتح أو إغلاق)
    bool opening = false;
};

enum class Language : uint8_t { Auto = 0, Rin = 1, Indsin = 2 };

struct Options {
    Language language = Language::Auto;   // Auto: يكتشف مستندات indsin (<Column#id …>) داخل ملفات .rin كما يفعل المحرر الحالي
    bool semantic = true;          // مرحلة السياق (دوال/أصناف/حلقات/قوالب/معاملات/builtins)
    bool bracketColors = true;     // Bracket0/1/2 بحسب العمق بدل Bracket
    bool legacyKinds = false;      // يحصر الأنواع في 0..35 لمحرّر أندرويد الحالي دون تعديل colorForKind
};

struct Stats { int relexedLines = 0; int totalLines = 0; int tokens = 0; };

class Document {
public:
    explicit Document(Options o = Options());
    ~Document();
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    void setText(std::string_view text);
    // يستبدل المدى [(sl,sc) → (el,ec)] بالنص الجديد (أعمدة بايت). يعيد مسح الأسطر المتأثرة فقط.
    void applyEdit(int sl, int sc, int el, int ec, std::string_view text);
    // نفس الشيء لكن الأعمدة UTF-16 (من Kotlin/JS/LSP).
    void applyEditUtf16(int sl, int sc16, int el, int ec16, std::string_view text);

    int lineCount() const;
    const std::string& line(int i) const;
    std::string text() const;

    const std::vector<Span>& spans();                        // مرتّبة (line,startCol)، متعددة الأسطر مجزّأة
    std::vector<Span> spansInLines(int first, int last);     // [first,last] شاملة
    const std::vector<Symbol>& symbols();
    const std::vector<Fold>& folds();
    const std::vector<Diagnostic>& diagnostics();
    BracketMatch matchBracket(int line, int col);
    // مصفوفة LSP semantic tokens (delta) بأعمدة UTF-16؛ كل 5 أعداد = token.
    std::vector<uint32_t> lspSemanticTokens();
    // أقرب رمز يحيط بالموضع (فهرس أو -1)
    int symbolAt(int line, int col);
    // الكلمة تحت المؤشر (UTF-8)
    std::string wordAt(int line, int col, int* startCol = nullptr, int* endCol = nullptr) const;

    int utf16Col(int line, int byteCol) const;
    int byteCol(int line, int utf16Col) const;

    // رموز مفرداتية خام بلا دمج (للاختبار/التشخيص): كل رمز مؤثّر بنوعه الدلالي النهائي.
    std::vector<Span> rawTokens();
    bool isIndsin();                 // هل عولج المستند كصياغة وسوم indsin (لا رموز/تشخيصات Rin)؟
    const Stats& stats() const;
    const Options& options() const;
    void setOptions(const Options&);

    struct Impl;
private:
    Impl* d_;
};

// ───── مساعدات أحادية الاستدعاء ─────
std::vector<Span> highlight(std::string_view source, const Options& o = Options());
std::string toHtml(std::string_view source, const Options& o = Options());     // <pre class="rinsyn"><span class="rs-keyword">…
std::string toAnsi(std::string_view source, const Options& o = Options());     // ألوان 24-bit للطرفية
std::string toJson(std::string_view source, const Options& o = Options());     // {spans,symbols,folds,diagnostics}

const char* kindName(Kind);
const char* kindScope(Kind);
Kind legacyKind(Kind);
bool isReservedWord(std::string_view);
bool isBuiltin(std::string_view);
std::vector<std::string> completionWords();    // محجوزة + سياقية + builtins + namespaces (للإكمال)
const char* version();

} // namespace rinsyn
