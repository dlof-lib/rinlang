// ============================================================================
//  rin_rcjit.h — «rc-jit»: مولّد كود آلة أصلي لنواة Rin Accel العددية
// ============================================================================
//  يأخذ accel::Module (بعد accel::verify) ويولّد كود آلة حقيقياً (x86-64 أو AArch64) في ذاكرة تنفيذية.
//  الدلالات مطابقة بتّياً لـ accel::run (نفس النتائج، نفس قرار BAIL، نفس المخرجات).
//
//  الاستعمال:
//      auto code = rin::rcjit::compile(module, &why);      // nullptr إن لم يُدعَم
//      if (code && code->entry(args, inputs, limit, &ret, outv)) { /* نجاح */ }
//      else { /* BAIL: أعد التنفيذ بالمسار العادي */ }
//
//  التوقيع مطابق لـ <prefix>_entry الذي يولّده accel::emitC.
//  التحكم: متغيّر البيئة RC_JIT=0|off|false|no يعطّله. المعماريات غير x86-64/AArch64 (armv7، wasm ...): supported()=false.
// ============================================================================
#pragma once
#include <cstddef>
#include <memory>
#include <string>

#include "rin_accel_core.h"

namespace rin::rcjit {

// 1 = نجاح، 0 = BAIL. args: nparams قيمة للدالة 0؛ in: المدخلات العامة؛ outv: مخرجات Module::outputs (يجوز null).
using EntryFn = int (*)(const double* args, const double* in, long limit, double* ret, double* outv);

class Code {
public:
    Code() = default;
    Code(const Code&) = delete;
    Code& operator=(const Code&) = delete;
    ~Code();

    EntryFn entry = nullptr;
    size_t bytes = 0;     // حجم الكود المولَّد
    int pinned = 0;       // أقصى عدد سجلات مثبَّتة في xmm عبر الدوال

private:
    friend std::shared_ptr<Code> compile(const accel::Module&, std::string*);
    void* mem_ = nullptr;
    size_t cap_ = 0;
};

const char* backendName();   // "x86-64" أو "aarch64" أو "none"
bool supported();            // هل يعمل rc-jit على هذا الجهاز/البيئة؟

// يعيد nullptr (ويملأ why) إن لم يمكن التوليد؛ المنادي يرجع حينها للمنفِّذ الداخلي accel::run.
std::shared_ptr<Code> compile(const accel::Module& m, std::string* why = nullptr);

} // namespace rin::rcjit
