// ============================================================================
//  rin_accel_core.h — نواة «محرك التسريع» (Rin Accel) المشتركة
// ============================================================================
//
//  ليست محركاً مستقلاً ولا مترجماً: هي طبقة تسريع تعتمد على المترجمات الموجودة.
//
//     rin_interpreter.cpp (RinStudio — الأساس)   rinc.cpp (مترجم المضيف — مساعد)
//              │  rin_accel.cpp (AST المفسّر→IR)          │  rinc_accel.inc (AST rinc→IR)
//              └───────────────┬──────────────────────────┘
//                              ▼
//                    rin_accel_core.h  (هذا الملف: مصدر الحقيقة الوحيد للدلالات)
//                       IR مسجّلي مُنمَّط (Num/Bool) + منفِّذ + مُحقّق + مولِّد C
//
//  لماذا نواة مشتركة؟  حتى تكون دلالات «النواة العددية» (الحساب، المقارنات، القسمة على
//  صفر، حدّ العمق ...) مكتوبة مرة واحدة: المفسّر ينفّذها داخل العملية (يعمل على أندرويد
//  بلا مترجم C)، و rinc يولّد منها كود C أصلياً بنفس الدلالات حرفياً.
//
//  نموذج الأمان (transactional):
//    النواة «نقيّة»: لا طباعة، لا كتابة على أي شيء خارج سجلاتها، لا نداء لشيء غير نواة أخرى.
//    أي حالة لا يضمن المحرك مطابقتها للمفسّر (قسمة على صفر، sqrt لسالب، تجاوز عمق
//    الاستدعاء، الوصول لنهاية دالة بلا return) تُنهي التنفيذ بـ BAIL: تُهمَل كل السجلات
//    ولا يُكتب شيء، ويعيد المستدعي التنفيذ بالمسار العادي من البداية — فتظهر الأخطاء
//    والرسائل والأسطر كما هي بالضبط. المحرك لا يغيّر أي سلوك مرصود؛ يسرّعه فقط.
//
//  ملاحظة fp: يجب بناء كود C المولَّد بـ -ffp-contract=off (يمنع دمج a*b+c إلى FMA فتختلف
//  النتائج عن المفسّر في الـ ULP الأخير). المنفِّذ الداخلي آمن لأن كل عملية تعليمة مستقلة.
// ============================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace rin::accel {

enum class Ty : uint8_t { Num = 0, Bool = 1 };

// X(الاسم). الصيغة: d=الوجهة، a/b=مصادر. للقفز: d=الهدف (فهرس تعليمة).
#define RIN_ACCEL_OPS(X)                                                               \
    X(MOV) X(ADD) X(SUB) X(MUL) X(DIV) X(MOD) X(NEG) X(NOT)                            \
    X(LT) X(LE) X(GT) X(GE) X(EQ) X(NE)                                                \
    X(JMP)  /* d=هدف */                                                                \
    X(JT) X(JF)  /* a=شرط، d=هدف (الشرط عدد: ≠0 صحيح) */                               \
    X(JLT) X(JLE) X(JGT) X(JGE) X(JEQ) X(JNE) /* قفز إن تحقّقت المقارنة a?b */         \
    X(JNLT) X(JNLE) X(JNGT) X(JNGE) /* قفز إن لم تتحقّق (يحافظ على دلالة NaN) */       \
    X(CALL) /* d=وجهة a=فهرس الدالة b=أول سجل وسائط (متتالية) */                        \
    X(RET)  /* a=سجل القيمة */                                                         \
    X(BAIL) /* تخلَّ: أعد التنفيذ بالمسار العادي */                                     \
    X(ABS) X(SQRT) X(FLOOR) X(CEIL) X(ROUND) X(POW) X(MIN) X(MAX)

enum class Op : uint8_t {
#define X(n) n,
    RIN_ACCEL_OPS(X)
#undef X
    kCount
};

inline const char* opName(Op o) {
    static const char* n[] = {
#define X(n) #n,
        RIN_ACCEL_OPS(X)
#undef X
    };
    return n[static_cast<int>(o)];
}

// باقي القسمة: fmod كثيرة الكلفة (~10ns)؛ للأعداد الصحيحة الموجبة (الحالة الغالبة) % الصحيحة تعطي النتيجة نفسها بالضبط.
// (a>0 يستبعد ±0 كي تبقى إشارة الصفر كما في fmod.)
inline double fastMod(double a, double b) {
    if (a > 0 && a < 9007199254740992.0 && b > 0 && b < 9007199254740992.0) {
        if (a < 4294967296.0 && b < 4294967296.0) { // قسمة 32-بت أسرع بكثير من 64-بت
            const uint32_t ua = static_cast<uint32_t>(a), ub = static_cast<uint32_t>(b);
            if (static_cast<double>(ua) == a && static_cast<double>(ub) == b) return static_cast<double>(ua % ub);
        }
        const int64_t ia = static_cast<int64_t>(a), ib = static_cast<int64_t>(b);
        if (static_cast<double>(ia) == a && static_cast<double>(ib) == b) return static_cast<double>(ia % ib);
    }
    return std::fmod(a, b);
}

struct Ins {
    Op op = Op::BAIL;
    int32_t d = 0, a = 0, b = 0;
};

struct Func {
    std::string name;
    int nparams = 0;                          // السجلات [0..nparams) = الوسائط
    int nregs = 0;                            // حجم الإطار
    std::vector<Ins> code;
    std::vector<std::pair<int, double>> consts;   // (سجل، قيمة) تُحمَّل عند دخول الإطار
    std::vector<std::pair<int, int>> freeIn;      // (سجل، فهرس مدخل عام) متغيّرات حرة تُقرأ عند الدخول
    std::vector<Ty> regTy;
    Ty retTy = Ty::Num;
};

struct Module {
    std::vector<Func> fns;                    // الدالة 0 = نقطة الدخول
    int nInputs = 0;                          // عدد المدخلات العامة (متغيّرات حرة)
    std::vector<std::pair<int, int>> outputs; // (فهرس مدخل، سجل في إطار الدالة 0) — تُكتب عند النجاح (نواة حلقة)
};

// ---------------------------------------------------------------------------
// المُحقّق: يضمن أن أي IR (من أي واجهة أمامية) سليم قبل التنفيذ/التوليد.
// ---------------------------------------------------------------------------
inline bool verify(const Module& m, std::string* err = nullptr) {
    auto fail = [&](const std::string& s) { if (err) *err = s; return false; };
    if (m.fns.empty()) return fail("empty module");
    for (size_t fi = 0; fi < m.fns.size(); fi++) {
        const Func& f = m.fns[fi];
        auto reg = [&](int r) { return r >= 0 && r < f.nregs; };
        if (f.nparams > f.nregs) return fail("nparams > nregs");
        const int n = static_cast<int>(f.code.size());
        if (n == 0) return fail("empty function " + f.name);
        for (auto& c : f.consts) if (!reg(c.first)) return fail("const reg out of range");
        for (auto& c : f.freeIn) if (!reg(c.first) || c.second < 0 || c.second >= m.nInputs) return fail("freeIn out of range");
        for (int pc = 0; pc < n; pc++) {
            const Ins& in = f.code[static_cast<size_t>(pc)];
            const std::string at = f.name + "@" + std::to_string(pc) + " " + opName(in.op);
            switch (in.op) {
            case Op::MOV: case Op::NEG: case Op::NOT: case Op::ABS: case Op::SQRT: case Op::FLOOR: case Op::CEIL: case Op::ROUND:
                if (!reg(in.d) || !reg(in.a)) return fail("bad reg: " + at);
                break;
            case Op::ADD: case Op::SUB: case Op::MUL: case Op::DIV: case Op::MOD:
            case Op::LT: case Op::LE: case Op::GT: case Op::GE: case Op::EQ: case Op::NE:
            case Op::POW: case Op::MIN: case Op::MAX:
                if (!reg(in.d) || !reg(in.a) || !reg(in.b)) return fail("bad reg: " + at);
                break;
            case Op::JMP: if (in.d < 0 || in.d >= n) return fail("bad target: " + at); break;
            case Op::JT: case Op::JF:
                if (!reg(in.a) || in.d < 0 || in.d >= n) return fail("bad jump: " + at);
                break;
            case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
            case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE:
                if (!reg(in.a) || !reg(in.b) || in.d < 0 || in.d >= n) return fail("bad jump: " + at);
                break;
            case Op::CALL: {
                if (in.a < 0 || in.a >= static_cast<int>(m.fns.size())) return fail("bad callee: " + at);
                const Func& cf = m.fns[static_cast<size_t>(in.a)];
                if (!reg(in.d)) return fail("bad dst: " + at);
                if (cf.nparams > 0 && (in.b < 0 || in.b + cf.nparams > f.nregs)) return fail("bad arg window: " + at);
                break; }
            case Op::RET: if (!reg(in.a)) return fail("bad ret: " + at); break;
            case Op::BAIL: break;
            default: return fail("unknown op");
            }
        }
        const Op last = f.code.back().op;
        if (last != Op::RET && last != Op::JMP && last != Op::BAIL) return fail("function " + f.name + " may fall off its end");
    }
    return true;
}

inline std::string disasm(const Module& m) {
    std::string o;
    char buf[160];
    for (size_t fi = 0; fi < m.fns.size(); fi++) {
        const Func& f = m.fns[fi];
        std::snprintf(buf, sizeof buf, "fn#%zu %s  params=%d regs=%d ret=%s\n", fi, f.name.c_str(), f.nparams, f.nregs,
                      f.retTy == Ty::Bool ? "bool" : "num");
        o += buf;
        for (auto& c : f.consts) { std::snprintf(buf, sizeof buf, "  const r%d = %.17g\n", c.first, c.second); o += buf; }
        for (auto& c : f.freeIn) { std::snprintf(buf, sizeof buf, "  free  r%d <- in[%d]\n", c.first, c.second); o += buf; }
        for (size_t pc = 0; pc < f.code.size(); pc++) {
            const Ins& i = f.code[pc];
            std::snprintf(buf, sizeof buf, "  %4zu  %-6s d=%d a=%d b=%d\n", pc, opName(i.op), i.d, i.a, i.b);
            o += buf;
        }
    }
    return o;
}

// ---------------------------------------------------------------------------
// المنفِّذ: حلقة dispatch واحدة، إطارات صريحة (النداء بين النوى لا يستهلك مكدّس C++).
//   limit      : أقصى عمق نداء مسموح (يُحسب من حدّ المفسّر: maxCallDepth - عمقه الحالي).
//                CALL رقم k يفشل (BAIL) إن k >= limit — مطابقة لفحص «تجاوز عمق الاستدعاء».
//   frame0out  : (اختياري) يُنسَخ إليه إطار الدالة 0 عند النجاح — لقراءة المخرجات.
//  يعيد false عند BAIL (لا أثر لأي شيء).
// ---------------------------------------------------------------------------
struct RunScratch {
    struct Frame { const Func* f; const Ins* pc; size_t base; int dst; };
    std::vector<double> regs;
    std::vector<Frame> frames;
};

inline bool run(const Module& m, const double* args, int nargs, const double* inputs, long limit,
                double* ret, double* frame0out, RunScratch& S) {
    const Func* fn = &m.fns[0];
    if (nargs != fn->nparams || limit < 1) return false;
    size_t maxFrame = 0;
    for (auto& f : m.fns) if (static_cast<size_t>(f.nregs) > maxFrame) maxFrame = static_cast<size_t>(f.nregs);
    auto& regs = S.regs; auto& frames = S.frames;
    frames.clear();
    if (regs.size() < maxFrame * 4 + 64) regs.resize(maxFrame * 4 + 64);
    size_t base = 0;
    double* R = regs.data();
    std::fill(R, R + fn->nregs, 0.0);   // تصفير الإطار (مثل emitC و rc-jit): لا قيم قديمة من نداءات/تشغيلات سابقة
    for (int i = 0; i < nargs; i++) R[i] = args[i];
    for (auto& c : fn->consts) R[c.first] = c.second;
    for (auto& c : fn->freeIn) R[c.first] = inputs[c.second];
    const Ins* pc = fn->code.data();

    for (;;) {
        const Ins& in = *pc++;
        switch (in.op) {
        case Op::MOV: R[in.d] = R[in.a]; break;
        case Op::ADD: R[in.d] = R[in.a] + R[in.b]; break;
        case Op::SUB: R[in.d] = R[in.a] - R[in.b]; break;
        case Op::MUL: R[in.d] = R[in.a] * R[in.b]; break;
        case Op::DIV: if (R[in.b] == 0) return false; R[in.d] = R[in.a] / R[in.b]; break;
        case Op::MOD: if (R[in.b] == 0) return false; R[in.d] = fastMod(R[in.a], R[in.b]); break;
        case Op::NEG: R[in.d] = -R[in.a]; break;
        case Op::NOT: R[in.d] = (R[in.a] == 0) ? 1.0 : 0.0; break;
        case Op::LT: R[in.d] = R[in.a] <  R[in.b] ? 1.0 : 0.0; break;
        case Op::LE: R[in.d] = R[in.a] <= R[in.b] ? 1.0 : 0.0; break;
        case Op::GT: R[in.d] = R[in.a] >  R[in.b] ? 1.0 : 0.0; break;
        case Op::GE: R[in.d] = R[in.a] >= R[in.b] ? 1.0 : 0.0; break;
        case Op::EQ: R[in.d] = R[in.a] == R[in.b] ? 1.0 : 0.0; break;
        case Op::NE: R[in.d] = R[in.a] != R[in.b] ? 1.0 : 0.0; break;
        case Op::JMP: pc = fn->code.data() + in.d; break;
        case Op::JT:  if (R[in.a] != 0) pc = fn->code.data() + in.d; break;
        case Op::JF:  if (R[in.a] == 0) pc = fn->code.data() + in.d; break;
        case Op::JLT: if (R[in.a] <  R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JLE: if (R[in.a] <= R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JGT: if (R[in.a] >  R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JGE: if (R[in.a] >= R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JEQ: if (R[in.a] == R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JNE: if (R[in.a] != R[in.b]) pc = fn->code.data() + in.d; break;
        case Op::JNLT: if (!(R[in.a] <  R[in.b])) pc = fn->code.data() + in.d; break;
        case Op::JNLE: if (!(R[in.a] <= R[in.b])) pc = fn->code.data() + in.d; break;
        case Op::JNGT: if (!(R[in.a] >  R[in.b])) pc = fn->code.data() + in.d; break;
        case Op::JNGE: if (!(R[in.a] >= R[in.b])) pc = fn->code.data() + in.d; break;
        case Op::ABS:   R[in.d] = std::fabs(R[in.a]); break;
        case Op::SQRT:  if (R[in.a] < 0) return false; R[in.d] = std::sqrt(R[in.a]); break;
        case Op::FLOOR: R[in.d] = std::floor(R[in.a]); break;
        case Op::CEIL:  R[in.d] = std::ceil(R[in.a]); break;
        case Op::ROUND: R[in.d] = std::round(R[in.a]); break;
        case Op::POW:   R[in.d] = std::pow(R[in.a], R[in.b]); break;
        case Op::MIN:   R[in.d] = (R[in.b] < R[in.a]) ? R[in.b] : R[in.a]; break; // الأول يفوز عند التعادل (extremumOf)
        case Op::MAX:   R[in.d] = (R[in.b] > R[in.a]) ? R[in.b] : R[in.a]; break;
        case Op::CALL: {
            if (static_cast<long>(frames.size()) + 1 >= limit) return false;
            const Func* cf = &m.fns[static_cast<size_t>(in.a)];
            const size_t nb = base + static_cast<size_t>(fn->nregs);
            if (nb + static_cast<size_t>(cf->nregs) + maxFrame > regs.size()) {
                regs.resize((nb + static_cast<size_t>(cf->nregs) + maxFrame) * 2);
                R = regs.data() + base;
            } else R = regs.data() + base;
            double* N = regs.data() + nb;
            for (int i = cf->nparams; i < cf->nregs; i++) N[i] = 0.0;   // السجلات غير الوسائط (الوسائط تُنسخ بعدها)
            for (int i = 0; i < cf->nparams; i++) N[i] = R[in.b + i];
            for (auto& c : cf->consts) N[c.first] = c.second;
            for (auto& c : cf->freeIn) N[c.first] = inputs[c.second];
            frames.push_back({fn, pc, base, in.d});
            fn = cf; base = nb; R = N; pc = fn->code.data();
            break; }
        case Op::RET: {
            if (frames.empty()) {
                *ret = R[in.a];
                if (frame0out) std::memcpy(frame0out, R, static_cast<size_t>(fn->nregs) * sizeof(double));
                return true;
            }
            const double v = R[in.a];
            auto fr = frames.back(); frames.pop_back();
            fn = fr.f; base = fr.base; pc = fr.pc;
            R = regs.data() + base;
            R[fr.dst] = v;
            break; }
        case Op::BAIL: return false;
        default: return false;
        }
    }
}

// ---------------------------------------------------------------------------
// مولِّد C (للـ rinc ولطبقة المضيف الأصلية). كل دالة نواة ← دالة C بمتغيّرات double محلية
// (يستطيع مترجم C تخصيص سجلات حقيقية لها) + goto لتدفق التحكم.
//   الاستدعاء:  int <prefix>_entry(const double* args, const double* in, long limit, double* ret, double* outv)
//   outv: مخرجات نواة الحلقة بترتيب Module::outputs (يجوز null إن لم توجد مخرجات)
//   يعيد 1 عند النجاح و 0 عند BAIL (يجب على المستدعي حينها تنفيذ المسار الديناميكي العادي).
//   ابنِ بـ  -O2 -ffp-contract=off  و -lm.
// ---------------------------------------------------------------------------
inline std::string cdouble(double v) {
    char b[64];
    if (std::isnan(v)) return "(0.0/0.0)";
    if (std::isinf(v)) return v < 0 ? "(-1.0/0.0)" : "(1.0/0.0)";
    std::snprintf(b, sizeof b, "%a", v);
    return b;
}

inline std::string emitC(const Module& m, const std::string& prefix) {
    std::string o;
    char b[256];
    o += "#include <math.h>\n";
    o += "#include <stdint.h>\n";
    o += "static inline double " + prefix + "_fm(double a, double b) {\n"
         "  if (a > 0 && a < 9007199254740992.0 && b > 0 && b < 9007199254740992.0) {\n"
         "    if (a < 4294967296.0 && b < 4294967296.0) {\n"
         "      uint32_t ua = (uint32_t)a, ub = (uint32_t)b;\n"
         "      if ((double)ua == a && (double)ub == b) return (double)(ua % ub);\n    }\n"
         "    int64_t ia = (int64_t)a, ib = (int64_t)b;\n"
         "    if ((double)ia == a && (double)ib == b) return (double)(ia % ib);\n  }\n  return fmod(a, b);\n}\n";
    o += "#define " + prefix + "_BAILOUT do { *bail = 1; return 0.0; } while (0)\n";
    for (size_t fi = 0; fi < m.fns.size(); fi++) {
        std::snprintf(b, sizeof b, "static double %s_f%zu(", prefix.c_str(), fi);
        o += b;
        for (int i = 0; i < m.fns[fi].nparams; i++) { std::snprintf(b, sizeof b, "double r%d, ", i); o += b; }
        o += "const double* in, int* bail, long depth, long limit";
        if (fi == 0 && !m.outputs.empty()) o += ", double* outv";
        o += ");\n";
    }
    for (size_t fi = 0; fi < m.fns.size(); fi++) {
        const Func& f = m.fns[fi];
        std::snprintf(b, sizeof b, "static double %s_f%zu(", prefix.c_str(), fi);
        o += b;
        for (int i = 0; i < f.nparams; i++) { std::snprintf(b, sizeof b, "double r%d, ", i); o += b; }
        o += "const double* in, int* bail, long depth, long limit";
        if (fi == 0 && !m.outputs.empty()) o += ", double* outv";
        o += ") {\n";
        if (f.nregs > f.nparams) {
            o += "  double ";
            for (int i = f.nparams; i < f.nregs; i++) { std::snprintf(b, sizeof b, "%sr%d = 0.0", i == f.nparams ? "" : ", ", i); o += b; }
            o += ";\n";
        }
        for (auto& c : f.consts) { std::snprintf(b, sizeof b, "  r%d = ", c.first); o += b; o += cdouble(c.second) + ";\n"; }
        for (auto& c : f.freeIn) { std::snprintf(b, sizeof b, "  r%d = in[%d];\n", c.first, c.second); o += b; }
        std::vector<char> isTarget(f.code.size(), 0);
        for (auto& in : f.code) {
            switch (in.op) {
            case Op::JMP: case Op::JT: case Op::JF: case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE:
            case Op::JEQ: case Op::JNE: case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE:
                isTarget[static_cast<size_t>(in.d)] = 1; break;
            default: break;
            }
        }
        auto L = [&](int t) { std::snprintf(b, sizeof b, "goto L%d;", t); return std::string(b); };
        for (size_t pc = 0; pc < f.code.size(); pc++) {
            const Ins& in = f.code[pc];
            if (isTarget[pc]) { std::snprintf(b, sizeof b, " L%zu:;\n", pc); o += b; }
            auto bin = [&](const char* sym) { std::snprintf(b, sizeof b, "  r%d = r%d %s r%d;\n", in.d, in.a, sym, in.b); o += b; };
            auto cmp = [&](const char* sym) { std::snprintf(b, sizeof b, "  r%d = (r%d %s r%d) ? 1.0 : 0.0;\n", in.d, in.a, sym, in.b); o += b; };
            auto jc  = [&](const char* sym, bool neg) {
                std::snprintf(b, sizeof b, "  if (%sr%d %s r%d%s) %s\n", neg ? "!(" : "", in.a, sym, in.b, neg ? ")" : "", L(in.d).c_str()); o += b; };
            switch (in.op) {
            case Op::MOV: std::snprintf(b, sizeof b, "  r%d = r%d;\n", in.d, in.a); o += b; break;
            case Op::ADD: bin("+"); break;
            case Op::SUB: bin("-"); break;
            case Op::MUL: bin("*"); break;
            case Op::DIV: std::snprintf(b, sizeof b, "  if (r%d == 0) %s_BAILOUT;\n  r%d = r%d / r%d;\n", in.b, prefix.c_str(), in.d, in.a, in.b); o += b; break;
            case Op::MOD: std::snprintf(b, sizeof b, "  if (r%d == 0) %s_BAILOUT;\n  r%d = %s_fm(r%d, r%d);\n", in.b, prefix.c_str(), in.d, prefix.c_str(), in.a, in.b); o += b; break;
            case Op::NEG: std::snprintf(b, sizeof b, "  r%d = -r%d;\n", in.d, in.a); o += b; break;
            case Op::NOT: std::snprintf(b, sizeof b, "  r%d = (r%d == 0) ? 1.0 : 0.0;\n", in.d, in.a); o += b; break;
            case Op::LT: cmp("<"); break;  case Op::LE: cmp("<="); break;
            case Op::GT: cmp(">"); break;  case Op::GE: cmp(">="); break;
            case Op::EQ: cmp("=="); break; case Op::NE: cmp("!="); break;
            case Op::JMP: o += "  " + L(in.d) + "\n"; break;
            case Op::JT: std::snprintf(b, sizeof b, "  if (r%d != 0) %s\n", in.a, L(in.d).c_str()); o += b; break;
            case Op::JF: std::snprintf(b, sizeof b, "  if (r%d == 0) %s\n", in.a, L(in.d).c_str()); o += b; break;
            case Op::JLT: jc("<", false); break;  case Op::JLE: jc("<=", false); break;
            case Op::JGT: jc(">", false); break;  case Op::JGE: jc(">=", false); break;
            case Op::JEQ: jc("==", false); break; case Op::JNE: jc("!=", false); break;
            case Op::JNLT: jc("<", true); break;  case Op::JNLE: jc("<=", true); break;
            case Op::JNGT: jc(">", true); break;  case Op::JNGE: jc(">=", true); break;
            case Op::ABS:   std::snprintf(b, sizeof b, "  r%d = fabs(r%d);\n", in.d, in.a); o += b; break;
            case Op::SQRT:  std::snprintf(b, sizeof b, "  if (r%d < 0) %s_BAILOUT;\n  r%d = sqrt(r%d);\n", in.a, prefix.c_str(), in.d, in.a); o += b; break;
            case Op::FLOOR: std::snprintf(b, sizeof b, "  r%d = floor(r%d);\n", in.d, in.a); o += b; break;
            case Op::CEIL:  std::snprintf(b, sizeof b, "  r%d = ceil(r%d);\n", in.d, in.a); o += b; break;
            case Op::ROUND: std::snprintf(b, sizeof b, "  r%d = round(r%d);\n", in.d, in.a); o += b; break;
            case Op::POW:   std::snprintf(b, sizeof b, "  r%d = pow(r%d, r%d);\n", in.d, in.a, in.b); o += b; break;
            case Op::MIN:   std::snprintf(b, sizeof b, "  r%d = (r%d < r%d) ? r%d : r%d;\n", in.d, in.b, in.a, in.b, in.a); o += b; break;
            case Op::MAX:   std::snprintf(b, sizeof b, "  r%d = (r%d > r%d) ? r%d : r%d;\n", in.d, in.b, in.a, in.b, in.a); o += b; break;
            case Op::CALL: {
                const Func& cf = m.fns[static_cast<size_t>(in.a)];
                std::snprintf(b, sizeof b, "  if (depth + 1 >= limit) %s_BAILOUT;\n  r%d = %s_f%d(", prefix.c_str(), in.d, prefix.c_str(), in.a);
                o += b;
                for (int i = 0; i < cf.nparams; i++) { std::snprintf(b, sizeof b, "r%d, ", in.b + i); o += b; }
                o += "in, bail, depth + 1, limit);\n  if (*bail) return 0.0;\n";
                break; }
            case Op::RET:
                if (fi == 0) for (size_t k = 0; k < m.outputs.size(); k++) { std::snprintf(b, sizeof b, "  outv[%zu] = r%d;\n", k, m.outputs[k].second); o += b; }
                std::snprintf(b, sizeof b, "  return r%d;\n", in.a); o += b; break;
            case Op::BAIL: std::snprintf(b, sizeof b, "  %s_BAILOUT;\n", prefix.c_str()); o += b; break;
            default: break;
            }
        }
        o += "}\n";
    }
    std::snprintf(b, sizeof b, "int %s_entry(const double* args, const double* in, long limit, double* ret, double* outv) {\n  int bail = 0;\n  if (limit < 1) return 0;\n  double v = %s_f0(", prefix.c_str(), prefix.c_str());
    o += b;
    for (int i = 0; i < m.fns[0].nparams; i++) { std::snprintf(b, sizeof b, "args[%d], ", i); o += b; }
    o += "in, &bail, 0, limit";
    if (!m.outputs.empty()) o += ", outv";
    o += ");\n  if (bail) return 0;\n  *ret = v;\n  return 1;\n}\n";
    return o;
}

} // namespace rin::accel
