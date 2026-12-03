// ============================================================================
//  rin_rcjit_a64.h — خلفية AArch64 (arm64) لـ rc-jit: أندرويد arm64-v8a ولينكس arm64
// ============================================================================
//  ملف رأسي فقط (header-only) كي لا تتغيّر قوائم البناء (CMake/build_all/wasm...). المولِّد مستقل عن المضيف:
//  يولّد بايتات AArch64 من accel::Module على أي معمارية، ويُحمَّل وينفَّذ فقط حين تكون العملية نفسها arm64
//  (انظر rin_rcjit.cpp). هذا الفصل هو ما يسمح باختبار المولِّد على x86 (tools/a64/ : تفكيك LLVM + محاكٍ تفاضلي).
//
//  نفس التصميم والدلالات البتّية لخلفية x86-64 (docs/rcjit.md)، مع فروق المعمارية:
//   • السجلات الافتراضية (double): كلها لها «بيت» في إطار المكدّس عند [sp + 8*v]؛ أكثر 16 سجلاً استعمالاً
//     (موزونة بعمق الحلقات ×8) تُثبَّت في d16..d31 (caller-saved في AAPCS64 فلا حاجة لحفظها في الـ thunk)؛
//     d0..d2 مؤقتة. لا يُستعمل d8..d15 إطلاقاً (callee-saved) فيبقى العقد مع C سليماً.
//   • اتفاقية النداء الداخلية: x0 = مؤشر نافذة الوسائط، النتيجة في d0، وكل d (0..31) مُتلَف عبر النداء؛
//     المنادي يُفرغ المثبَّتة قبل النداء ويعيد تحميلها بعده. x19 = سياق التشغيل (callee-saved) طوال التنفيذ.
//     x9..x17 مؤقتة. x29/x30 تُحفظ في كل دالة (stp/ldp).
//   • BAIL: قفز إلى مقطع الـ thunk يعيد sp من x19 ويرجّع 0 (لا فحص لكل نداء، ولا destructors في الإطارات المولَّدة).
//   • دلالات NaN: الشروط تُستعمل بعد fcmp بحيث تكون «غير مرتَّب» خطأً دائماً في < <= > >= == وصحيحاً في != و!(..):
//        LT→MI  LE→LS  GT→GT  GE→GE  EQ→EQ  NE→NE   !LT→PL  !LE→HI  !GT→LE  !GE→LT     (لا تُستعمل lt/le/hs/lo)
//   • round بعيداً عن الصفر = frinta (تطابق std::round حرفياً)، floor=frintm، ceil=frintp، abs/neg على بتّ الإشارة،
//     sqrt لسالب BAIL، لا FMA أبداً (لا تُولَّد fmadd/fmsub).
//   • % : مسار سريع (صحيح موجب < 2^32 بقسمة udiv 32-بت) يطابق fastMod حرفياً، وغيره يُنادي fastMod.
//   • قيود: b.cond ±1MB ⇒ الوحدة التي يتجاوز كودها ~1MB تُرفَض (يبقى المنفِّذ الداخلي)؛ ldr/str بإزاحة مقيَّسة ≤ 4095
//     خانة ⇒ nregs/nInputs/outputs ≤ 4000.
// ============================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "rin_accel_core.h"

namespace rin::rcjit::a64 {

using accel::Func;
using accel::Ins;
using accel::Module;
using accel::Op;

inline double h_pow(double a, double b) { return std::pow(a, b); }
inline double h_mod(double a, double b) { return accel::fastMod(a, b); }

enum Cond { EQ = 0, NE = 1, CS = 2, CC = 3, MI = 4, PL = 5, VS = 6, VC = 7, HI = 8, LS = 9, GE = 10, LT = 11, GT = 12, LE = 13 };

constexpr int SP = 31, XZR = 31;   // في add/sub-imm و ldr/str الأساس: 31 = sp؛ كسجل بيانات: xzr

// ---- مُجمِّع AArch64 مصغَّر: ما يلزم فقط (كل تعليمة 32 بت) --------------------------------------------
struct Asm {
    std::vector<uint32_t> w;
    bool ok = true;   // يصير false عند تجاوز مدى قفزة/إزاحة
    size_t pos() const { return w.size(); }
    void u(uint32_t v) { w.push_back(v); }

    // ذاكرة (إزاحات مقيَّسة ×8)
    void ldrD(int d, int base, int off) { chk(off, 8); u(0xFD400000u | (uint32_t(off / 8) << 10) | (uint32_t(base) << 5) | uint32_t(d)); }
    void strD(int d, int base, int off) { chk(off, 8); u(0xFD000000u | (uint32_t(off / 8) << 10) | (uint32_t(base) << 5) | uint32_t(d)); }
    void ldrX(int x, int base, int off) { chk(off, 8); u(0xF9400000u | (uint32_t(off / 8) << 10) | (uint32_t(base) << 5) | uint32_t(x)); }
    void strX(int x, int base, int off) { chk(off, 8); u(0xF9000000u | (uint32_t(off / 8) << 10) | (uint32_t(base) << 5) | uint32_t(x)); }
    void stpX(int a, int b, int base, int off) { chkp(off); u(0xA9000000u | (uint32_t((off / 8) & 0x7F) << 15) | (uint32_t(b) << 10) | (uint32_t(base) << 5) | uint32_t(a)); }
    void ldpX(int a, int b, int base, int off) { chkp(off); u(0xA9400000u | (uint32_t((off / 8) & 0x7F) << 15) | (uint32_t(b) << 10) | (uint32_t(base) << 5) | uint32_t(a)); }
    void stpFpLrPre() { u(0xA9BF7BFDu); }    // stp x29, x30, [sp, #-16]!
    void ldpFpLrPost() { u(0xA8C17BFDu); }   // ldp x29, x30, [sp], #16

    // fp عددية (double)
    void fmovDD(int d, int n) { u(0x1E604000u | (uint32_t(n) << 5) | uint32_t(d)); }
    void fmovDX(int d, int x) { u(0x9E670000u | (uint32_t(x) << 5) | uint32_t(d)); }
    void fop(uint32_t base, int d, int n, int m) { u(base | (uint32_t(m) << 16) | (uint32_t(n) << 5) | uint32_t(d)); }
    void fadd(int d, int n, int m) { fop(0x1E602800u, d, n, m); }
    void fsub(int d, int n, int m) { fop(0x1E603800u, d, n, m); }
    void fmul(int d, int n, int m) { fop(0x1E600800u, d, n, m); }
    void fdiv(int d, int n, int m) { fop(0x1E601800u, d, n, m); }
    void f1(uint32_t base, int d, int n) { u(base | (uint32_t(n) << 5) | uint32_t(d)); }
    void fneg(int d, int n) { f1(0x1E614000u, d, n); }
    void fabs_(int d, int n) { f1(0x1E60C000u, d, n); }
    void fsqrt(int d, int n) { f1(0x1E61C000u, d, n); }
    void frintm(int d, int n) { f1(0x1E654000u, d, n); }   // floor
    void frintp(int d, int n) { f1(0x1E64C000u, d, n); }   // ceil
    void frinta(int d, int n) { f1(0x1E664000u, d, n); }   // round half away from zero (= std::round)
    void fcmp(int n, int m) { u(0x1E602000u | (uint32_t(m) << 16) | (uint32_t(n) << 5)); }
    void fcmpZero(int n) { u(0x1E602008u | (uint32_t(n) << 5)); }
    void fcsel(int d, int n, int m, int cond) { u(0x1E600C00u | (uint32_t(m) << 16) | (uint32_t(cond) << 12) | (uint32_t(n) << 5) | uint32_t(d)); }
    void fcvtzsX(int x, int d) { u(0x9E780000u | (uint32_t(d) << 5) | uint32_t(x)); }
    void scvtfX(int d, int x) { u(0x9E620000u | (uint32_t(x) << 5) | uint32_t(d)); }
    void ucvtfW(int d, int w) { u(0x1E630000u | (uint32_t(w) << 5) | uint32_t(d)); }

    // صحيحة
    void movz(int x, uint16_t imm, int hw) { u(0xD2800000u | (uint32_t(hw) << 21) | (uint32_t(imm) << 5) | uint32_t(x)); }
    void movk(int x, uint16_t imm, int hw) { u(0xF2800000u | (uint32_t(hw) << 21) | (uint32_t(imm) << 5) | uint32_t(x)); }
    void movImm64(int x, uint64_t v) {
        movz(x, uint16_t(v & 0xFFFF), 0);
        for (int hw = 1; hw < 4; hw++) { const uint16_t c = uint16_t((v >> (16 * hw)) & 0xFFFF); if (c) movk(x, c, hw); }
    }
    void movRR(int d, int m) { u(0xAA0003E0u | (uint32_t(m) << 16) | uint32_t(d)); }                     // mov xd, xm (m≠sp)
    void movFromSp(int d) { u(0x910003E0u | uint32_t(d)); }                                               // mov xd, sp
    void movToSp(int n) { u(0x9100001Fu | (uint32_t(n) << 5)); }                                          // mov sp, xn
    void addImm12(int d, int n, uint32_t imm, bool sh) { u(0x91000000u | (sh ? 1u << 22 : 0) | (imm << 10) | (uint32_t(n) << 5) | uint32_t(d)); }
    void subImm12(int d, int n, uint32_t imm, bool sh) { u(0xD1000000u | (sh ? 1u << 22 : 0) | (imm << 10) | (uint32_t(n) << 5) | uint32_t(d)); }
    void addImm(int d, int n, uint32_t v) {   // v < 2^24
        if (v >= (1u << 24)) { ok = false; return; }
        const uint32_t hi = v >> 12, lo = v & 0xFFF;
        if (hi) { addImm12(d, n, hi, true); if (lo) addImm12(d, d, lo, false); }
        else addImm12(d, n, lo, false);
    }
    void subImm(int d, int n, uint32_t v) {
        if (v >= (1u << 24)) { ok = false; return; }
        const uint32_t hi = v >> 12, lo = v & 0xFFF;
        if (hi) { subImm12(d, n, hi, true); if (lo) subImm12(d, d, lo, false); }
        else subImm12(d, n, lo, false);
    }
    void cmpRR(int n, int m) { u(0xEB00001Fu | (uint32_t(m) << 16) | (uint32_t(n) << 5)); }               // cmp xn, xm
    void cmpImm(int n, uint32_t imm) { u(0xF100001Fu | (imm << 10) | (uint32_t(n) << 5)); }               // cmp xn, #imm12
    void csel(int d, int n, int m, int cond) { u(0x9A800000u | (uint32_t(m) << 16) | (uint32_t(cond) << 12) | (uint32_t(n) << 5) | uint32_t(d)); }
    void cset(int w, int cond) { u(0x1A9F07E0u | (uint32_t(cond ^ 1) << 12) | uint32_t(w)); }               // cset wd, cond
    void lsr32(int d, int n) { u(0xD340FC00u | (32u << 16) | (uint32_t(n) << 5) | uint32_t(d)); }          // lsr xd, xn, #32
    void udivW(int d, int n, int m) { u(0x1AC00800u | (uint32_t(m) << 16) | (uint32_t(n) << 5) | uint32_t(d)); }
    void msubW(int d, int n, int m, int ra) { u(0x1B008000u | (uint32_t(m) << 16) | (uint32_t(ra) << 10) | (uint32_t(n) << 5) | uint32_t(d)); }
    void blr(int x) { u(0xD63F0000u | (uint32_t(x) << 5)); }
    void ret() { u(0xD65F03C0u); }

    // قفزات — تعيد موضع التعليمة للترقيع لاحقاً (bind)
    size_t b() { u(0x14000000u); return pos() - 1; }
    size_t bl() { u(0x94000000u); return pos() - 1; }
    size_t bcond(int cond) { u(0x54000000u | uint32_t(cond)); return pos() - 1; }
    size_t cbnzX(int x) { u(0xB5000000u | uint32_t(x)); return pos() - 1; }
    // يرقّع قفزة في الموضع at لتصل إلى الهدف (مواضع بالكلمات). b/bl: imm26، b.cond/cbnz: imm19 في [23:5]
    void bind(size_t at, size_t target) {
        const int64_t off = int64_t(target) - int64_t(at);
        const uint32_t ins = w[at];
        if ((ins & 0x7C000000u) == 0x14000000u) {   // b / bl
            if (off < -(1 << 25) || off >= (1 << 25)) { ok = false; return; }
            w[at] = (ins & 0xFC000000u) | (uint32_t(off) & 0x03FFFFFFu);
        } else {                                      // b.cond / cbnz
            if (off < -(1 << 18) || off >= (1 << 18)) { ok = false; return; }
            w[at] = (ins & 0xFF00001Fu) | ((uint32_t(off) & 0x7FFFFu) << 5);
        }
    }

private:
    void chk(int off, int scale) { if (off < 0 || off % scale || off / scale > 4095) ok = false; }
    void chkp(int off) { if (off % 8 || off / 8 < -64 || off / 8 > 63) ok = false; }
};

constexpr int kScratch = 3;                       // d0..d2 مؤقتة (d0 = قيمة العودة)
constexpr int kFirstPinned = 16;                  // d16..d31
constexpr int kMaxPinned = 16;
// سياق التشغيل (x19): نفس تخطيط خلفية x86
constexpr int kCtxIn = 0, kCtxLimit = 8, kCtxDepth = 16, kCtxOutv = 32, kCtxRet = 40;
constexpr int kThunkFrame = 96, kThunkSaveFpLr = 64, kThunkSaveX19 = 80;
constexpr int kMaxSlots = 4000;                   // حد nregs/nInputs/outputs (إزاحة ldr/str المقيَّسة)
constexpr size_t kMaxCodeBytes = 1000000;         // b.cond مداه ±1MB

struct Gen {
    const Module& m;
    Asm a;
    size_t bailPos = 0;
    std::vector<size_t> fnPos;
    std::vector<std::pair<size_t, int>> callFix;   // (موضع bl، callee)

    const Func* f = nullptr;
    int fi = 0, F = 0;
    std::vector<int> xm;
    std::vector<size_t> pcPos;
    std::vector<std::pair<size_t, int>> jfix;      // (موضع القفزة، pc)
    struct Slow { std::vector<size_t> jumps; size_t done; };
    std::vector<Slow> slows;
    int pinnedCount = 0;

    explicit Gen(const Module& mod) : m(mod) {}

    int32_t off(int v) const { return 8 * v; }
    int px(int v) const { return xm[static_cast<size_t>(v)]; }
    void ld(int x, int v) { if (px(v) >= 0) { if (px(v) != x) a.fmovDD(x, px(v)); } else a.ldrD(x, SP, off(v)); }
    void st(int v, int x) { if (px(v) >= 0) { if (px(v) != x) a.fmovDD(px(v), x); } else a.strD(x, SP, off(v)); }
    int xr(int v, int scratch) { if (px(v) >= 0) return px(v); a.ldrD(scratch, SP, off(v)); return scratch; }
    int dr(int v) const { return px(v) >= 0 ? px(v) : 0; }                 // سجل الوجهة (المثبَّت أو d0)
    void fin(int v) { if (px(v) < 0) a.strD(0, SP, off(v)); }               // أنهِ الكتابة: إن لم يكن مثبَّتاً خزّن d0
    void spillAll() { for (int v = 0; v < f->nregs; v++) if (px(v) >= 0) a.strD(px(v), SP, off(v)); }
    void reloadAll() { for (int v = 0; v < f->nregs; v++) if (px(v) >= 0) a.ldrD(px(v), SP, off(v)); }
    void jmpBail(int cc) { size_t p = a.bcond(cc); a.bind(p, bailPos); }

    template <class Fn> void forRegs(const Ins& in, Fn fn) const {
        switch (in.op) {
        case Op::MOV: case Op::NEG: case Op::NOT: case Op::ABS: case Op::SQRT: case Op::FLOOR: case Op::CEIL: case Op::ROUND:
            fn(in.d); fn(in.a); break;
        case Op::ADD: case Op::SUB: case Op::MUL: case Op::DIV: case Op::MOD: case Op::LT: case Op::LE: case Op::GT:
        case Op::GE: case Op::EQ: case Op::NE: case Op::POW: case Op::MIN: case Op::MAX:
            fn(in.d); fn(in.a); fn(in.b); break;
        case Op::JT: case Op::JF: fn(in.a); break;
        case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
        case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: fn(in.a); fn(in.b); break;
        case Op::CALL: {
            fn(in.d);
            const int np = m.fns[static_cast<size_t>(in.a)].nparams;
            for (int i = 0; i < np; i++) fn(in.b + i);
            break; }
        case Op::RET: fn(in.a); break;
        default: break;
        }
    }

    void choosePinned() {
        const int n = static_cast<int>(f->code.size());
        std::vector<int> depth(static_cast<size_t>(n), 0);
        for (int pc = 0; pc < n; pc++) {
            const Ins& in = f->code[static_cast<size_t>(pc)];
            bool isJ = false;
            switch (in.op) {
            case Op::JMP: case Op::JT: case Op::JF: case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ:
            case Op::JNE: case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: isJ = true; break;
            default: break;
            }
            if (isJ && in.d <= pc) for (int k = in.d; k <= pc; k++) depth[static_cast<size_t>(k)]++;
        }
        std::vector<double> w(static_cast<size_t>(f->nregs), 0.0);
        for (int pc = 0; pc < n; pc++) {
            const double wt = std::pow(8.0, std::min(depth[static_cast<size_t>(pc)], 5));
            forRegs(f->code[static_cast<size_t>(pc)], [&](int r) { w[static_cast<size_t>(r)] += wt; });
        }
        if (fi == 0) for (auto& o : m.outputs) w[static_cast<size_t>(o.second)] += 1.0;
        for (int i = 0; i < f->nparams; i++) w[static_cast<size_t>(i)] += 1.0;
        std::vector<int> order;
        for (int r = 0; r < f->nregs; r++) if (w[static_cast<size_t>(r)] > 0) order.push_back(r);
        std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return w[static_cast<size_t>(x)] > w[static_cast<size_t>(y)]; });
        xm.assign(static_cast<size_t>(f->nregs), -1);
        pinnedCount = 0;
        for (int r : order) { if (pinnedCount >= kMaxPinned) break; xm[static_cast<size_t>(r)] = kFirstPinned + pinnedCount++; }
    }

    // ---- العمليات -----------------------------------------------------------------------------------
    void jumpTo(int cc, int pc) { jfix.push_back({a.bcond(cc), pc}); }

    // d ← (cond بعد fcmp) ? 1.0 : 0.0   (cset ثم ucvtf: 0.0 موجب دائماً، كما في المرجع)
    void boolOut(int d, int cc) { a.cset(9, cc); a.ucvtfW(dr(d), 9); fin(d); }

    void cmpValue(const Ins& in) {
        const int x = xr(in.a, 0), y = xr(in.b, 1);
        a.fcmp(x, y);
        int cc = EQ;
        switch (in.op) {
        case Op::LT: cc = MI; break; case Op::LE: cc = LS; break; case Op::GT: cc = GT; break;
        case Op::GE: cc = GE; break; case Op::EQ: cc = EQ; break; default: cc = NE; break;
        }
        boolOut(in.d, cc);
    }

    void cmpJump(const Ins& in) {
        const int x = xr(in.a, 0), y = xr(in.b, 1);
        a.fcmp(x, y);
        int cc = EQ;
        switch (in.op) {
        case Op::JLT: cc = MI; break;  case Op::JLE: cc = LS; break;  case Op::JGT: cc = GT; break;  case Op::JGE: cc = GE; break;
        case Op::JEQ: cc = EQ; break;  case Op::JNE: cc = NE; break;
        case Op::JNLT: cc = PL; break; case Op::JNLE: cc = HI; break; case Op::JNGT: cc = LE; break; case Op::JNGE: cc = LT; break;
        default: break;
        }
        jumpTo(cc, in.d);
    }

    void callHelper(const void* fn) {
        spillAll();
        a.movImm64(16, reinterpret_cast<uint64_t>(fn));
        a.blr(16);
        reloadAll();
    }

    void emitMod(const Ins& in) {
        ld(0, in.a); ld(1, in.b);
        a.fcmpZero(1); jmpBail(EQ);                           // b == 0 → BAIL (NaN: EQ كاذب فلا يتخلّى)
        Slow s;
        a.fcvtzsX(9, 0); a.fcvtzsX(10, 1);
        a.scvtfX(2, 9);  a.fcmp(2, 0); s.jumps.push_back(a.bcond(NE));    // غير مرتَّب (NaN) ⇒ NE صحيح ⇒ المسار البطيء
        a.scvtfX(2, 10); a.fcmp(2, 1); s.jumps.push_back(a.bcond(NE));
        a.cmpImm(9, 0);  s.jumps.push_back(a.bcond(LE));
        a.cmpImm(10, 0); s.jumps.push_back(a.bcond(LE));
        a.lsr32(11, 9);  s.jumps.push_back(a.cbnzX(11));
        a.lsr32(11, 10); s.jumps.push_back(a.cbnzX(11));
        a.udivW(11, 9, 10); a.msubW(11, 11, 10, 9);           // w11 = a - (a/b)*b
        a.ucvtfW(0, 11);
        s.done = a.pos();
        st(in.d, 0);
        slows.push_back(std::move(s));
    }

    void flushSlows() {
        for (auto& s : slows) {
            for (size_t j : s.jumps) a.bind(j, a.pos());
            callHelper(reinterpret_cast<const void*>(&h_mod));
            size_t p = a.b(); a.bind(p, s.done);
        }
        slows.clear();
    }

    void emitCall(const Ins& in) {
        const Func& cf = m.fns[static_cast<size_t>(in.a)];
        a.ldrX(9, 19, kCtxDepth); a.addImm12(9, 9, 1, false);
        a.ldrX(10, 19, kCtxLimit); a.cmpRR(9, 10); jmpBail(GE);          // depth+1 >= limit → BAIL
        a.strX(9, 19, kCtxDepth);
        spillAll();
        a.addImm(0, SP, static_cast<uint32_t>(off(cf.nparams > 0 ? in.b : 0)));
        callFix.push_back({a.bl(), in.a});
        a.ldrX(9, 19, kCtxDepth); a.subImm12(9, 9, 1, false); a.strX(9, 19, kCtxDepth);
        reloadAll();
        st(in.d, 0);
    }

    void emitEpilogue() { a.movToSp(29); a.ldpFpLrPost(); a.ret(); }

    void emitIns(const Ins& in) {
        auto bin = [&](void (Asm::*op)(int, int, int)) {
            const int x = xr(in.a, 0), y = xr(in.b, 1);
            (a.*op)(dr(in.d), x, y); fin(in.d);
        };
        auto un = [&](void (Asm::*op)(int, int)) { const int x = xr(in.a, 0); (a.*op)(dr(in.d), x); fin(in.d); };
        switch (in.op) {
        case Op::MOV: if (px(in.d) >= 0) ld(px(in.d), in.a); else a.strD(xr(in.a, 0), SP, off(in.d)); break;
        case Op::ADD: bin(&Asm::fadd); break;
        case Op::SUB: bin(&Asm::fsub); break;
        case Op::MUL: bin(&Asm::fmul); break;
        case Op::DIV: {
            const int y = xr(in.b, 1);
            a.fcmpZero(y); jmpBail(EQ);
            const int x = xr(in.a, 0);
            a.fdiv(dr(in.d), x, y); fin(in.d);
            break; }
        case Op::MOD: emitMod(in); break;
        case Op::NEG: un(&Asm::fneg); break;
        case Op::NOT: a.fcmpZero(xr(in.a, 0)); boolOut(in.d, EQ); break;
        case Op::LT: case Op::LE: case Op::GT: case Op::GE: case Op::EQ: case Op::NE: cmpValue(in); break;
        case Op::JMP: jfix.push_back({a.b(), in.d}); break;
        case Op::JT: a.fcmpZero(xr(in.a, 0)); jumpTo(NE, in.d); break;     // NaN ≠ 0 ⇒ يقفز (كما R != 0)
        case Op::JF: a.fcmpZero(xr(in.a, 0)); jumpTo(EQ, in.d); break;
        case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
        case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: cmpJump(in); break;
        case Op::ABS: un(&Asm::fabs_); break;
        case Op::SQRT: {
            const int x = xr(in.a, 0);
            a.fcmpZero(x); jmpBail(MI);                                    // a < 0 → BAIL (NaN و-0 لا يتخلّيان)
            a.fsqrt(dr(in.d), x); fin(in.d);
            break; }
        case Op::FLOOR: un(&Asm::frintm); break;
        case Op::CEIL: un(&Asm::frintp); break;
        case Op::ROUND: un(&Asm::frinta); break;
        case Op::POW:
            ld(0, in.a); ld(1, in.b);
            callHelper(reinterpret_cast<const void*>(&h_pow));
            st(in.d, 0);
            break;
        case Op::MIN: {   // (b<a)?b:a
            const int x = xr(in.a, 0), y = xr(in.b, 1);
            a.fcmp(y, x); a.fcsel(dr(in.d), y, x, MI); fin(in.d);
            break; }
        case Op::MAX: {   // (b>a)?b:a
            const int x = xr(in.a, 0), y = xr(in.b, 1);
            a.fcmp(y, x); a.fcsel(dr(in.d), y, x, GT); fin(in.d);
            break; }
        case Op::CALL: emitCall(in); break;
        case Op::RET:
            if (fi == 0 && !m.outputs.empty()) {
                a.ldrX(9, 19, kCtxOutv);
                for (size_t k = 0; k < m.outputs.size(); k++) a.strD(xr(m.outputs[k].second, 1), 9, static_cast<int>(8 * k));
            }
            ld(0, in.a);
            emitEpilogue();
            break;
        case Op::BAIL: { size_t p = a.b(); a.bind(p, bailPos); break; }
        default: { size_t p = a.b(); a.bind(p, bailPos); break; }
        }
    }

    void emitFunction(int idx) {
        f = &m.fns[static_cast<size_t>(idx)];
        fi = idx;
        F = ((8 * f->nregs) + 15) & ~15;
        choosePinned();
        fnPos[static_cast<size_t>(idx)] = a.pos();
        a.stpFpLrPre(); a.movFromSp(29);
        if (F) a.subImm(SP, SP, static_cast<uint32_t>(F));
        for (int v = f->nparams; v < f->nregs; v++) {            // تصفير (مثل emitC و x86) ثم الوسائط ثم الثوابت ثم الحرة
            if (px(v) >= 0) a.fmovDX(px(v), XZR); else a.strX(XZR, SP, off(v));
        }
        for (int i = 0; i < f->nparams; i++) {
            if (px(i) >= 0) a.ldrD(px(i), 0, 8 * i);
            else { a.ldrD(0, 0, 8 * i); a.strD(0, SP, off(i)); }
        }
        for (auto& c : f->consts) {
            uint64_t bits; std::memcpy(&bits, &c.second, 8);
            a.movImm64(9, bits); a.fmovDX(dr(c.first), 9); fin(c.first);
        }
        if (!f->freeIn.empty()) {
            a.ldrX(9, 19, kCtxIn);
            for (auto& c : f->freeIn) { a.ldrD(dr(c.first), 9, 8 * c.second); fin(c.first); }
        }
        pcPos.assign(f->code.size() + 1, 0);
        jfix.clear();
        for (size_t pc = 0; pc < f->code.size(); pc++) { pcPos[pc] = a.pos(); emitIns(f->code[pc]); }
        pcPos[f->code.size()] = a.pos();
        flushSlows();
        for (auto& j : jfix) a.bind(j.first, pcPos[static_cast<size_t>(j.second)]);
    }

    // الـ thunk: توقيع C (x0=args x1=in x2=limit x3=ret x4=outv) → سياق على المكدّس، x19 = السياق
    void emitEntry(uint64_t depthCap, size_t* f0call) {
        a.subImm(SP, SP, kThunkFrame);
        a.stpX(29, 30, SP, kThunkSaveFpLr);
        a.strX(19, SP, kThunkSaveX19);
        a.movImm64(9, depthCap); a.cmpRR(2, 9); a.csel(2, 9, 2, GT);      // limit = min(limit, cap)
        a.cmpImm(2, 1);
        size_t failJ = a.bcond(LT);
        a.strX(1, SP, kCtxIn);
        a.strX(2, SP, kCtxLimit);
        a.strX(XZR, SP, kCtxDepth);
        a.strX(4, SP, kCtxOutv);
        a.strX(3, SP, kCtxRet);
        a.movFromSp(19);
        *f0call = a.bl();                                                   // x0 (args) لم يُمسّ
        a.ldrX(9, 19, kCtxRet);
        a.strD(0, 9, 0);
        a.movz(0, 1, 0);
        size_t okJ = a.b();
        bailPos = a.pos();                                                  // BAIL: sp ← السياق، ثم إرجاع 0
        a.movToSp(19);
        size_t failPos = a.pos();
        a.bind(failJ, failPos);
        a.movz(0, 0, 0);
        a.bind(okJ, a.pos());
        a.ldrX(19, SP, kThunkSaveX19);
        a.ldpX(29, 30, SP, kThunkSaveFpLr);
        a.addImm(SP, SP, kThunkFrame);
        a.ret();
    }
};

// يولّد كود AArch64 للوحدة. true عند النجاح (out = بايتات little-endian، حجمها مضاعف 4، نقطة الدخول عند الصفر).
// الكود يستدعي h_pow/h_mod بعنوانيهما في هذه العملية (movz/movk + blr): لذا لا يصحّ نقل البايتات لعملية أخرى
// إلا للاختبار (المحاكي يستبدل العنوانين: انظر helperAddrs).
inline void helperAddrs(uint64_t* pow, uint64_t* mod) {
    *pow = reinterpret_cast<uint64_t>(&h_pow);
    *mod = reinterpret_cast<uint64_t>(&h_mod);
}
inline bool generate(const Module& m, std::vector<uint8_t>* out, std::string* why) {
    auto fail = [&](const char* s) { if (why) *why = s; return false; };
    if (m.fns.empty()) return fail("empty module");
    if (m.nInputs > kMaxSlots || m.outputs.size() > static_cast<size_t>(kMaxSlots)) return fail("too many inputs/outputs for rc-jit arm64");
    size_t maxFrame = 64;
    for (auto& fn : m.fns) {
        if (fn.nregs > kMaxSlots) return fail("function too large for rc-jit arm64 (nregs)");
        maxFrame = std::max(maxFrame, static_cast<size_t>(((8 * fn.nregs + 15) & ~15) + 16));
    }
    // سقف عمق النداء الأصلي: لا نستهلك أكثر من ~384KB من مكدّس C (BAIL آمن دائماً: يُعاد التنفيذ بالمسار العادي)
    const uint64_t depthCap = std::max<uint64_t>(8, (384u * 1024u) / maxFrame);

    Gen g(m);
    g.fnPos.assign(m.fns.size(), 0);
    size_t f0call = 0;
    g.emitEntry(depthCap, &f0call);
    for (size_t i = 0; i < m.fns.size(); i++) {
        g.emitFunction(static_cast<int>(i));
        if (g.a.pos() * 4 > kMaxCodeBytes) return fail("module too large for rc-jit arm64 (branch range)");
    }
    g.a.bind(f0call, g.fnPos[0]);
    for (auto& c : g.callFix) g.a.bind(c.first, g.fnPos[static_cast<size_t>(c.second)]);
    if (!g.a.ok) return fail("rc-jit arm64: offset/branch out of range");
    out->resize(g.a.w.size() * 4);
    for (size_t i = 0; i < g.a.w.size(); i++) {   // little-endian بغضّ النظر عن المضيف
        const uint32_t v = g.a.w[i];
        for (int k = 0; k < 4; k++) (*out)[i * 4 + static_cast<size_t>(k)] = static_cast<uint8_t>(v >> (8 * k));
    }
    return true;
}

// أقصى عدد سجلات مثبَّتة (للإحصاء فقط)
inline int pinnedMaxOf(const Module& m) {
    Gen g(m);
    int mx = 0;
    for (size_t i = 0; i < m.fns.size(); i++) {
        g.f = &m.fns[i]; g.fi = static_cast<int>(i);
        g.choosePinned();
        mx = std::max(mx, g.pinnedCount);
    }
    return mx;
}

} // namespace rin::rcjit::a64
