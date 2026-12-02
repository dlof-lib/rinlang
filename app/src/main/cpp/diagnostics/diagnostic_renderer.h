#pragma once
// Rin Diagnostics - diagnostic_renderer.h
//
// يحوّل Diagnostic (بيانات بنيوية بحتة) إلى نص معروض للمستخدم، بعدة أشكال:
//   rich    -> "بطاقة Rin": إطار بسكة يسار (╭─ │ ╰─) + ترويسة بأيقونة وكود وعنوان بشري + مقطع المصدر
//              بسهم عريض وتسمية بجانبه + أقسام مرتّبة (reason/expected/found/note/help) — الشكل الافتراضي
//              حين يكون الإخراج لطرفية أو لتطبيق أندرويد. يدعم ألواناً اختيارية، وUTF-8 (سهم صحيح تحت العربية)،
//              وبديل ASCII كاملاً. انظر docs/ERROR_SYSTEM.md §«شكل الرسالة».
//   classic -> النمط القديم (rustc-like) حرفياً — يبقى للتوافق مع الأدوات والاختبارات (golden) والتحليل الآلي.
//   plain   -> يختار تلقائياً بين rich وclassic حسب البيئة (defaultStyle()): rich على الطرفية/أندرويد،
//              وclassic عند التوجيه إلى ملف/أنبوب. لذلك كل مستهلكي renderPlain القدامى يستفيدون دون تعديل.
//   short   -> سطر واحد "file:line:col: error[E0001]: message" (لمخرجات IDE/grep)
//   json    -> كائن JSON لكل Diagnostic (rin check --format=json)
//   lsp     -> Diagnostic بصيغة Language Server Protocol (severity/range/message/code/...)
//
// متغيّرات البيئة (كلها اختيارية):
//   RIN_ERR_STYLE = rich | classic | auto (الافتراضي auto)
//   RIN_COLOR     = always | never | auto     (NO_COLOR و CLICOLOR_FORCE محترمان)
//   RIN_ERR_ASCII = 1   -> رموز ASCII بدل رموز الرسم Unicode
//   RIN_ERR_LANG  = ar  -> عناوين الأقسام وأنواع الأخطاء بالعربية
//   RIN_ERR_EXPLAIN = 0 -> إخفاء قسم «الأسباب الشائعة»
//   RIN_ERR_CONTEXT = N -> عدد الأسطر المعروضة قبل/بعد سطر الخطأ (الافتراضي 1)
#include <string>
#include "diagnostic.h"
#include "source_manager.h"
#include "diagnostic_engine.h"

namespace rin::diag {

enum class OutputFormat { Plain, Short, Json, Lsp, Rich, Classic };

// إعدادات العرض الغنيّ.
struct RenderStyle {
    bool rich = true;          // false => النمط الكلاسيكي القديم
    bool color = false;        // ألوان ANSI (تُفعَّل فقط حين نتأكد أن الوجهة طرفية)
    bool unicode = true;       // رموز الرسم Unicode؛ false => ASCII
    bool arabic = false;       // عناوين عربية
    int contextLines = 1;      // أسطر السياق قبل/بعد سطر الخطأ
    bool explain = true;       // قسم «الأسباب الشائعة» من قاعدة المعرفة (diagnostic_explain.h)؛ RIN_ERR_EXPLAIN=0 يعطّله
    int tabWidth = 4;          // عرض Tab عند الرسم
    int maxLineCells = 110;    // أقصى عرض لسطر المصدر المعروض؛ الأطول يُقصّ حول موضع الخطأ بـ «…»
};

// النمط الافتراضي للعملية: يُحسب مرة من البيئة (انظر أعلاه) ويُخزَّن. على أندرويد: rich بلا ألوان دائماً.
RenderStyle defaultStyle();
// تجاوز صريح (مثلاً من jni/اختبارات). resetDefaultStyle() يعيد الحساب من البيئة.
void setDefaultStyle(const RenderStyle& s);
void resetDefaultStyle();

// النمط القديم حرفياً (error[E0005]: ... / reason: / found: / expected: ...).
std::string renderClassic(const Diagnostic& d, const SourceManager& sm);

// بطاقة Rin الغنيّة بالنمط المعطى (لا تقرأ البيئة؛ حتميّة تماماً — مناسبة للاختبارات).
std::string renderRich(const Diagnostic& d, const SourceManager& sm, const RenderStyle& style);

// الشرح الكامل لكود (الملخّص + الأسباب + الإصلاح + مثال خاطئ/صحيح) — خلف الأمر `rin explain E0001`.
std::string renderExplain(Code c, const RenderStyle& style);
// فهرس كل الأكواد وعناوينها (`rin explain` بلا وسائط).
std::string renderExplainIndex(const RenderStyle& style);

// يعرض Diagnostic واحداً بحسب defaultStyle(): rich أو classic.
std::string renderPlain(const Diagnostic& d, const SourceManager& sm);

// سطر واحد فقط، بلا سياق كود — مناسب لعرض قوائم مطوّلة من الأخطاء بسرعة.
std::string renderShort(const Diagnostic& d);

// تمثيل JSON لِـ Diagnostic واحد (كائن واحد {...}؛ ليس مصفوفة). يضيف title/category/label/related
// فوق الحقول القديمة (لا يحذف ولا يغيّر شيئاً منها).
std::string renderJson(const Diagnostic& d);

// تمثيل متوافق مع LSP Diagnostic: severity/range/message/code/source/relatedInformation.
std::string renderLsp(const Diagnostic& d);

// سطر الخلاصة بالنمط الغنيّ: "━━ ✖ 2 errors · ⚠ 1 warning ━━" (+ عدد الأخطاء المخفية بسبب الحدّ).
std::string renderSummary(int errors, int warnings, int suppressed, const RenderStyle& style);

// يعرض كل Diagnostics المُجمَّعة في DiagnosticEngine، بالتنسيق المطلوب،
// ويضيف سطر الخلاصة النهائي ("N errors emitted" أو "N errors, M warnings emitted").
// لـ json/lsp تكون النتيجة مصفوفة JSON واحدة (لا خلاصة نصية بعدها).
std::string renderAll(const DiagnosticEngine& engine, const SourceManager& sm, OutputFormat fmt);

} // namespace rin::diag
