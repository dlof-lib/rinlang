#pragma once
// Rin Diagnostics - diagnostic_engine.h
//
// المُجمِّع المركزي: كل مرحلة (Lexer/Parser/Interpreter) تستدعي emit() بدل
// throw مباشرة عندما يكون آمناً الاستمرار بعد الخطأ (error recovery)، بحيث
// يمكن الإبلاغ عن عدة أخطاء دفعة واحدة بدل التوقف عند أول خطأ فقط.
//
// أخطاء لا يمكن معها الاستمنار بأمان (مثل فشل قراءة ملف، أو حالة parser لا
// يمكن معها إيجاد نقطة synchronization) تبقى تُرفَع كـ RinError (استثناء C++
// عادي يحمل Diagnostic كامل) — انظر rin_common.h.
#include <vector>
#include <string>
#include "diagnostic.h"

namespace rin::diag {

class DiagnosticEngine {
public:
    // يضيف تشخيصاً. يعيد false إن أُسقط: (1) مكرَّر حرفياً (نفس الكود والموقع والرسالة — يحدث حين
    // يلتقط الـ parser الخطأ نفسه من مسارين)، أو (2) بعد بلوغ حدّ الأخطاء (يُحصى في suppressed()).
    bool emit(Diagnostic d) {
        for (const auto& e : entries) {
            if (e.code == d.code && e.message == d.message &&
                e.location.file == d.location.file && e.location.startLine == d.location.startLine &&
                e.location.startCol == d.location.startCol) return false;
        }
        if (limit_ > 0 && errorCount() >= static_cast<int>(limit_) && d.isError()) { suppressed_++; return false; }
        entries.push_back(std::move(d));
        return true;
    }

    const std::vector<Diagnostic>& all() const { return entries; }
    void clear() { entries.clear(); suppressed_ = 0; }

    // حدّ أقصى للأخطاء المعروضة (0 = بلا حدّ). بعده تُحصى الأخطاء الإضافية فقط ويُذكر عددها في الملخّص،
    // كي لا يُغرق خطأ واحد في بداية الملف الشاشة بمئة خطأ تابع له.
    void setErrorLimit(size_t n) { limit_ = n; }
    size_t errorLimit() const { return limit_; }
    int suppressed() const { return suppressed_; }

    // نسخة مرتّبة حسب (الملف، السطر، العمود، الخطورة) — ترتيب القراءة الطبيعي لا ترتيب الاكتشاف.
    std::vector<Diagnostic> sorted() const;

    bool hasErrors() const {
        for (auto& d : entries) if (d.isError()) return true;
        return false;
    }

    int errorCount() const {
        int n = 0; for (auto& d : entries) if (d.isError()) n++; return n;
    }

    int warningCount() const {
        int n = 0; for (auto& d : entries) if (d.severity == Severity::Warning) n++; return n;
    }

    size_t size() const { return entries.size(); }

private:
    std::vector<Diagnostic> entries;
    size_t limit_ = 0;
    int suppressed_ = 0;
};

// ------------------------------------------------------------------------
// Suggestion engine: مسافة Levenshtein + إيجاد أقرب الأسماء المرشّحة
// (يُستخدم لـ "did you mean `x`?" في المتغيرات/الدوال/الخصائص غير المعرَّفة).
// ------------------------------------------------------------------------

// مسافة التحرير (إدراج/حذف/استبدال/تبديل حرفين متجاورين) بين سلسلتين، محسوبة على الحروف (UTF-8) لا على
// البايتات، فتعمل بدقة مع الأسماء العربية. التبديل ("ptrin" ↔ "print") يُعدّ خطوة واحدة.
int levenshteinDistance(const std::string& a, const std::string& b);

// يعيد أفضل maxResults مرشّح من candidates، مرتّبة من الأقرب فالأبعد. القواعد:
//  - المطابقة تتجاهل حالة الأحرف اللاتينية (Print ↔ print مسافتها 0 لكنها اقتراح صالح).
//  - الأسماء القصيرة جداً (حرف/حرفان) لا يُقترح لها شيء إلا إن اختلفت بالحالة فقط، لأن "y" ↔ "x" ليس
//    تصحيحاً بل ضجيجاً.
//  - العتبة تكبر مع طول الاسم: max(maxDistance، طول/3) للأسماء الطويلة، و1 للأسماء 3-4 أحرف.
//  - المرشّح الذي يبدأ بالاسم المكتوب (أو العكس) ويشاركه 3 أحرف فأكثر يُقبل ولو بعدت المسافة.
// يتجاهل target نفسه تماماً (بنفس الحالة) إن ظهر ضمن candidates.
std::vector<std::string> nearestMatches(const std::string& target,
                                         const std::vector<std::string>& candidates,
                                         int maxDistance = 2,
                                         size_t maxResults = 3);

// اختصار شائع: أول مرشّح فقط (أو فارغ إن لم يوجد)، لبناء رسالة
// "did you mean `x`?" مباشرة.
std::string bestMatch(const std::string& target,
                       const std::vector<std::string>& candidates,
                       int maxDistance = 2);

} // namespace rin::diag
