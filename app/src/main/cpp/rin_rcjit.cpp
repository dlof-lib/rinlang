// ============================================================================
//  rin_rcjit.cpp — «rc-jit»: مولّد كود آلة (x86-64 هنا، وAArch64 في rin_rcjit_a64.h) لنواة Accel العددية (انظر rin_rcjit.h)
// ============================================================================
//
//  التصميم (باختصار — التفاصيل في docs/rcjit.md):
//   • كل دالة نواة (accel::Func) ← دالة آلة حقيقية. السجلات الافتراضية (double) كلها لها «بيت» في إطار المكدّس،
//     وأكثر 13 سجلاً استعمالاً (موزونة بعمق الحلقات) تُثبَّت في xmm3..xmm15؛ xmm0..xmm2 مؤقتة.
//   • اتفاقية النداء الداخلية بين الدوال: rdi = مؤشر لنافذة الوسائط (double متتالية في إطار المنادي)، النتيجة في xmm0.
//     كل xmm يُعدّ «مُتلَفاً» عبر النداء، لذا يُحفظ المنادي كل السجلات المثبَّتة في بيوتها قبله ويعيد تحميلها بعده.
//   • r12 = مؤشر سياق التشغيل (in, limit, depth, outv, ret) طوال التنفيذ؛ لا يمسّه أي كود مولَّد.
//   • BAIL (قسمة/باقي على صفر، sqrt لسالب، تجاوز العمق) = قفز إلى مقطع يستعيد rsp من r12 ويعيد 0 مباشرة
//     (لا فحص لكل نداء، ولا destructors في الإطارات المولَّدة).
//   • الدلالات مطابقة بتّياً لـ accel::run: ucomisd يحفظ دلالة NaN في كل المقارنات والقفزات، و%‏ لها مسار سريع
//     (أعداد صحيحة موجبة < 2^32 بقسمة 32-بت) يعطي نتيجة fastMod نفسها حرفياً، وما سواه يُنادي fastMod نفسها.
// ============================================================================
#include "rin_rcjit.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#if defined(__x86_64__) && (defined(__linux__) || defined(__APPLE__))
#define RIN_RCJIT_X64 1
#elif defined(__aarch64__) && defined(__linux__)   // أندرويد arm64-v8a (يعرّف __linux__) ولينكس arm64
#define RIN_RCJIT_A64 1
#include "rin_rcjit_a64.h"
#endif
#if defined(RIN_RCJIT_X64) || defined(RIN_RCJIT_A64)
#define RIN_RCJIT_MMAP 1
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace rin::rcjit {

Code::~Code() {
#ifdef RIN_RCJIT_MMAP
    if (mem_) munmap(mem_, cap_);
#endif
}

#if !defined(RIN_RCJIT_X64) && !defined(RIN_RCJIT_A64)
// ---------------------------------------------------------------------------
// معماريات غير مدعومة بعد (armv7 على أندرويد، x86 32-بت، wasm، ويندوز ...): rc-jit غير متاح، ويبقى المنفِّذ الداخلي.
// ---------------------------------------------------------------------------
const char* backendName() { return "none"; }
bool supported() { return false; }
std::shared_ptr<Code> compile(const accel::Module&, std::string* why) {
    if (why) *why = "rc-jit has no backend for this architecture";
    return nullptr;
}
#elif defined(RIN_RCJIT_X64)

namespace {

using accel::Func;
using accel::Ins;
using accel::Module;
using accel::Op;

double h_pow(double a, double b) { return std::pow(a, b); }
double h_mod(double a, double b) { return accel::fastMod(a, b); }

// ---- مُجمِّع x86-64 مصغَّر: ما يلزم فقط ------------------------------------------------------------
enum Gpr { RAX = 0, RCX = 1, RDX = 2, RBX = 3, RSP = 4, RBP = 5, RSI = 6, RDI = 7, R8 = 8, R12 = 12 };
enum Cc { CC_B = 2, CC_AE = 3, CC_E = 4, CC_NE = 5, CC_BE = 6, CC_A = 7, CC_P = 0xA, CC_NP = 0xB, CC_L = 0xC, CC_GE = 0xD, CC_LE = 0xE };

struct Rm { bool mem; int r; int32_t disp; };
inline Rm R(int r) { return {false, r, 0}; }
inline Rm M(int base, int32_t d) { return {true, base, d}; }

struct Asm {
    std::vector<uint8_t> b;
    size_t pos() const { return b.size(); }
    void u8(uint8_t v) { b.push_back(v); }
    void u32(uint32_t v) { for (int i = 0; i < 4; i++) u8(static_cast<uint8_t>(v >> (8 * i))); }
    void u64(uint64_t v) { for (int i = 0; i < 8; i++) u8(static_cast<uint8_t>(v >> (8 * i))); }
    void patch32(size_t at, int32_t v) { std::memcpy(&b[at], &v, 4); }

    // [بادئة إلزامية] [REX] opcode modrm [sib] [disp]
    void emit(std::initializer_list<uint8_t> pfx, bool w, std::initializer_list<uint8_t> opc, int reg, Rm rm) {
        for (uint8_t p : pfx) u8(p);
        const uint8_t rex = static_cast<uint8_t>(0x40 | (w ? 8 : 0) | (((reg >> 3) & 1) << 2) | ((rm.r >> 3) & 1));
        if (rex != 0x40) u8(rex);
        for (uint8_t o : opc) u8(o);
        if (!rm.mem) { u8(static_cast<uint8_t>(0xC0 | ((reg & 7) << 3) | (rm.r & 7))); return; }
        const bool sib = (rm.r & 7) == 4;
        const int mod = (rm.disp >= -128 && rm.disp <= 127) ? 1 : 2;
        u8(static_cast<uint8_t>((mod << 6) | ((reg & 7) << 3) | (sib ? 4 : (rm.r & 7))));
        if (sib) u8(0x24);
        if (mod == 1) u8(static_cast<uint8_t>(static_cast<int8_t>(rm.disp))); else u32(static_cast<uint32_t>(rm.disp));
    }

    // SSE2 عددية
    void movsdLoad(int x, Rm m) { emit({0xF2}, false, {0x0F, 0x10}, x, m); }
    void movsdStore(Rm m, int x) { emit({0xF2}, false, {0x0F, 0x11}, x, m); }
    void movaps(int d, int s) { emit({}, false, {0x0F, 0x28}, d, R(s)); }
    void xorps(int d, int s) { emit({}, false, {0x0F, 0x57}, d, R(s)); }
    void sd(uint8_t op, int d, Rm s) { emit({0xF2}, false, {0x0F, op}, d, s); }          // add 58 mul 59 sub 5C min 5D div 5E max 5F sqrt 51
    void ucomisd(int x, Rm s) { emit({0x66}, false, {0x0F, 0x2E}, x, s); }
    void roundsd(int d, Rm s, uint8_t imm) { emit({0x66}, false, {0x0F, 0x3A, 0x0B}, d, s); u8(imm); }
    void movqToX(int x, int g) { emit({0x66}, true, {0x0F, 0x6E}, x, R(g)); }
    void movqFromX(int g, int x) { emit({0x66}, true, {0x0F, 0x7E}, x, R(g)); }
    void cvttsd2si(int g, int x) { emit({0xF2}, true, {0x0F, 0x2C}, g, R(x)); }
    void cvtsi2sd(int x, int g) { emit({0xF2}, true, {0x0F, 0x2A}, x, R(g)); }

    // صحيحة
    void movImm64(int g, uint64_t v) { u8(static_cast<uint8_t>(0x48 | ((g >> 3) & 1))); u8(static_cast<uint8_t>(0xB8 + (g & 7))); u64(v); }
    void movLoad(int g, Rm m) { emit({}, true, {0x8B}, g, m); }
    void movStore(Rm m, int g) { emit({}, true, {0x89}, g, m); }
    void movRR(int d, int s) { emit({}, true, {0x89}, s, R(d)); }
    void lea(int g, Rm m) { emit({}, true, {0x8D}, g, m); }
    void andRR(int d, int s) { emit({}, true, {0x21}, s, R(d)); }
    void orRR(int d, int s) { emit({}, true, {0x09}, s, R(d)); }
    void xorRR(int d, int s) { emit({}, true, {0x31}, s, R(d)); }
    void xor32(int d, int s) { emit({}, false, {0x31}, s, R(d)); }
    void testRR(int a, int c) { emit({}, true, {0x85}, c, R(a)); }
    void shlImm(int g, uint8_t n) { emit({}, true, {0xC1}, 4, R(g)); u8(n); }
    void shrImm(int g, uint8_t n) { emit({}, true, {0xC1}, 5, R(g)); u8(n); }
    void neg(int g) { emit({}, true, {0xF7}, 3, R(g)); }
    void div32(int g) { emit({}, false, {0xF7}, 6, R(g)); }
    void cmpRR(int a, int c) { emit({}, true, {0x39}, c, R(a)); }             // cmp a, c
    void cmpLoad(int g, Rm m) { emit({}, true, {0x3B}, g, m); }               // cmp g, [m]
    void cmpImm8(int g, int8_t v) { emit({}, true, {0x83}, 7, R(g)); u8(static_cast<uint8_t>(v)); }
    void cmovg(int d, int s) { emit({}, true, {0x0F, 0x4F}, d, R(s)); }
    void incMem(Rm m) { emit({}, true, {0xFF}, 0, m); }
    void decMem(Rm m) { emit({}, true, {0xFF}, 1, m); }
    void movMemImm0(Rm m) { emit({}, true, {0xC7}, 0, m); u32(0); }
    void setcc(int cc, int g8) { emit({}, false, {0x0F, static_cast<uint8_t>(0x90 + cc)}, 0, R(g8)); }
    void movzx8(int g, int g8) { emit({}, false, {0x0F, 0xB6}, g, R(g8)); }
    void and8(int d, int s) { emit({}, false, {0x20}, s, R(d)); }
    void or8(int d, int s) { emit({}, false, {0x08}, s, R(d)); }
    void subRspImm(int32_t v) { emit({}, true, {0x81}, 5, R(RSP)); u32(static_cast<uint32_t>(v)); }
    void addRspImm(int32_t v) { emit({}, true, {0x81}, 0, R(RSP)); u32(static_cast<uint32_t>(v)); }
    void pushRbp() { u8(0x55); }
    void popRbp() { u8(0x5D); }
    void pushR12() { u8(0x41); u8(0x54); }
    void popR12() { u8(0x41); u8(0x5C); }
    void leave() { u8(0xC9); }
    void ret() { u8(0xC3); }
    void callRax() { u8(0xFF); u8(0xD0); }
    // قفزات rel32 — تعيد موضع الإزاحة للترقيع لاحقاً
    size_t callRel() { u8(0xE8); size_t p = pos(); u32(0); return p; }
    size_t jmpRel() { u8(0xE9); size_t p = pos(); u32(0); return p; }
    size_t jcc(int cc) { u8(0x0F); u8(static_cast<uint8_t>(0x80 + cc)); size_t p = pos(); u32(0); return p; }
    void jpShort(uint8_t n) { u8(0x7A); u8(n); }
    void bind(size_t at, size_t target) { patch32(at, static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(at + 4))); }
};

constexpr int kScratch = 3;       // xmm0..xmm2 مؤقتة
constexpr int kMaxPinned = 13;    // xmm3..xmm15
constexpr uint64_t kBits1 = 0x3FF0000000000000ULL;   // 1.0
constexpr uint64_t kSign = 0x8000000000000000ULL;
constexpr uint64_t kHalfMinusUlp = 0x3FDFFFFFFFFFFFFFULL;   // 0.49999999999999994

// سياق التشغيل (r12): الإزاحات ثابتة مع الـ thunk
constexpr int kCtxIn = 0, kCtxLimit = 8, kCtxDepth = 16, kCtxOutv = 32, kCtxRet = 40;
constexpr int kCtxBytes = 56;

struct Gen {
    const Module& m;
    Asm a;
    size_t bailPos = 0;
    std::vector<size_t> fnPos;
    std::vector<std::pair<size_t, int>> callFix;   // (rel32, callee)

    // حالة الدالة الحالية
    const Func* f = nullptr;
    int fi = 0, F = 0;
    std::vector<int> xm;
    std::vector<size_t> pcPos;
    std::vector<std::pair<size_t, int>> jfix;      // (rel32, pc)
    struct Slow { std::vector<size_t> jumps; size_t done; };
    std::vector<Slow> slows;
    int pinnedCount = 0;

    explicit Gen(const Module& mod) : m(mod) {}

    int32_t disp(int v) const { return -F + 8 * v; }
    Rm slot(int v) const { return M(RBP, disp(v)); }
    Rm loc(int v) const { return xm[static_cast<size_t>(v)] >= 0 ? R(xm[static_cast<size_t>(v)]) : slot(v); }
    int px(int v) const { return xm[static_cast<size_t>(v)]; }

    void ld(int x, int v) {
        if (px(v) >= 0) { if (px(v) != x) a.movaps(x, px(v)); }
        else a.movsdLoad(x, slot(v));
    }
    void st(int v, int x) {
        if (px(v) >= 0) { if (px(v) != x) a.movaps(px(v), x); }
        else a.movsdStore(slot(v), x);
    }
    int xr(int v, int scratch) { if (px(v) >= 0) return px(v); ld(scratch, v); return scratch; }
    void spillAll() { for (int v = 0; v < f->nregs; v++) if (px(v) >= 0) a.movsdStore(slot(v), px(v)); }
    void reloadAll() { for (int v = 0; v < f->nregs; v++) if (px(v) >= 0) a.movsdLoad(px(v), slot(v)); }
    void jmpBail(int cc) { size_t p = a.jcc(cc); a.bind(p, bailPos); }

    // rax = (cond الموجودة في al) ? bits(1.0) : 0  ثم xmm0 ← ذلك، ثم d ← xmm0
    void boolOut(int d) {
        a.movzx8(RAX, RAX);
        a.neg(RAX);
        a.movImm64(RCX, kBits1);
        a.andRR(RAX, RCX);
        a.movqToX(0, RAX);
        st(d, 0);
    }

    // ---- اختيار السجلات المثبَّتة -------------------------------------------------------------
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
        for (int r : order) { if (pinnedCount >= kMaxPinned) break; xm[static_cast<size_t>(r)] = kScratch + pinnedCount++; }
    }

    // ---- العمليات ----------------------------------------------------------------------------
    void arith(uint8_t op, const Ins& in) {
        const int T = (px(in.d) >= 0 && in.d != in.b) ? px(in.d) : 0;
        ld(T, in.a);
        a.sd(op, T, loc(in.b));
        if (T == 0) st(in.d, 0);
    }

    void zeroCmpFlags(int v) {         // ucomisd v, 0.0  (xmm2 = 0)
        a.xorps(2, 2);
        a.ucomisd(xr(v, 1), R(2));
    }

    // الجسم نفسه لقفزات المقارنة وبناء قيمة منطقية: X/rm حسب الجدول في الأعلى
    void cmpValue(const Ins& in) {
        auto ux = [&](int xv, int rv) { a.ucomisd(xr(xv, 0), loc(rv)); };
        switch (in.op) {
        case Op::LT: ux(in.b, in.a); a.setcc(CC_A, RAX); break;
        case Op::LE: ux(in.b, in.a); a.setcc(CC_AE, RAX); break;
        case Op::GT: ux(in.a, in.b); a.setcc(CC_A, RAX); break;
        case Op::GE: ux(in.a, in.b); a.setcc(CC_AE, RAX); break;
        case Op::EQ: ux(in.a, in.b); a.setcc(CC_E, RAX); a.setcc(CC_NP, RCX); a.and8(RAX, RCX); break;
        case Op::NE: ux(in.a, in.b); a.setcc(CC_NE, RAX); a.setcc(CC_P, RCX); a.or8(RAX, RCX); break;
        default: break;
        }
        boolOut(in.d);
    }

    void jumpTo(int cc, int pc) { jfix.push_back({a.jcc(cc), pc}); }

    void cmpJump(const Ins& in) {
        auto ux = [&](int xv, int rv) { a.ucomisd(xr(xv, 0), loc(rv)); };
        switch (in.op) {
        case Op::JLT: ux(in.b, in.a); jumpTo(CC_A, in.d); break;
        case Op::JLE: ux(in.b, in.a); jumpTo(CC_AE, in.d); break;
        case Op::JGT: ux(in.a, in.b); jumpTo(CC_A, in.d); break;
        case Op::JGE: ux(in.a, in.b); jumpTo(CC_AE, in.d); break;
        case Op::JEQ: ux(in.a, in.b); a.jpShort(6); jumpTo(CC_E, in.d); break;
        case Op::JNE: ux(in.a, in.b); jumpTo(CC_P, in.d); jumpTo(CC_NE, in.d); break;
        case Op::JNLT: ux(in.b, in.a); jumpTo(CC_BE, in.d); break;
        case Op::JNLE: ux(in.b, in.a); jumpTo(CC_B, in.d); break;
        case Op::JNGT: ux(in.a, in.b); jumpTo(CC_BE, in.d); break;
        case Op::JNGE: ux(in.a, in.b); jumpTo(CC_B, in.d); break;
        default: break;
        }
    }

    void callHelper(const void* fn) {
        spillAll();
        a.movImm64(RAX, reinterpret_cast<uint64_t>(fn));
        a.callRax();
        reloadAll();
    }

    void emitMod(const Ins& in) {
        ld(0, in.a); ld(1, in.b);
        a.xorps(2, 2); a.ucomisd(1, R(2));
        a.jpShort(6); jmpBail(CC_E);                       // b == 0 → BAIL (NaN لا يتخلّى)
        Slow s;
        a.cvttsd2si(RAX, 0); a.cvttsd2si(RCX, 1);
        a.cvtsi2sd(2, RAX); a.ucomisd(2, R(0)); s.jumps.push_back(a.jcc(CC_NE)); s.jumps.push_back(a.jcc(CC_P));
        a.cvtsi2sd(2, RCX); a.ucomisd(2, R(1)); s.jumps.push_back(a.jcc(CC_NE)); s.jumps.push_back(a.jcc(CC_P));
        a.testRR(RAX, RAX); s.jumps.push_back(a.jcc(CC_LE));
        a.testRR(RCX, RCX); s.jumps.push_back(a.jcc(CC_LE));
        a.movRR(RDX, RAX); a.shrImm(RDX, 32); s.jumps.push_back(a.jcc(CC_NE));
        a.movRR(RDX, RCX); a.shrImm(RDX, 32); s.jumps.push_back(a.jcc(CC_NE));
        a.xor32(RDX, RDX); a.div32(RCX);
        a.cvtsi2sd(0, RDX);
        s.done = a.pos();
        st(in.d, 0);
        slows.push_back(std::move(s));
    }

    void flushSlows() {
        for (auto& s : slows) {
            for (size_t j : s.jumps) a.bind(j, a.pos());
            callHelper(reinterpret_cast<const void*>(&h_mod));
            size_t p = a.jmpRel(); a.bind(p, s.done);
        }
        slows.clear();
    }

    void emitCall(const Ins& in) {
        a.movLoad(RAX, M(R12, kCtxDepth)); a.emit({}, true, {0xFF}, 0, R(RAX));      // inc rax
        a.cmpLoad(RAX, M(R12, kCtxLimit)); jmpBail(CC_GE);                              // jge → BAIL (depth+1 >= limit)
        a.movStore(M(R12, kCtxDepth), RAX);
        spillAll();
        const Func& cf = m.fns[static_cast<size_t>(in.a)];
        a.lea(RDI, slot(cf.nparams > 0 ? in.b : 0));
        callFix.push_back({a.callRel(), in.a});
        a.decMem(M(R12, kCtxDepth));
        reloadAll();
        st(in.d, 0);
    }

    void emitIns(const Ins& in) {
        switch (in.op) {
        case Op::MOV:
            if (px(in.d) >= 0) ld(px(in.d), in.a);
            else st(in.d, xr(in.a, 0));
            break;
        case Op::ADD: arith(0x58, in); break;
        case Op::SUB: arith(0x5C, in); break;
        case Op::MUL: arith(0x59, in); break;
        case Op::DIV:
            a.xorps(2, 2); a.ucomisd(xr(in.b, 1), R(2));
            a.jpShort(6); jmpBail(CC_E);
            arith(0x5E, in);
            break;
        case Op::MOD: emitMod(in); break;
        case Op::NEG:
            a.movqFromX(RAX, xr(in.a, 0)); a.movImm64(RCX, kSign); a.xorRR(RAX, RCX); a.movqToX(0, RAX); st(in.d, 0);
            break;
        case Op::NOT:
            zeroCmpFlags(in.a);
            a.setcc(CC_E, RAX); a.setcc(CC_NP, RCX); a.and8(RAX, RCX);
            boolOut(in.d);
            break;
        case Op::LT: case Op::LE: case Op::GT: case Op::GE: case Op::EQ: case Op::NE: cmpValue(in); break;
        case Op::JMP: jfix.push_back({a.jmpRel(), in.d}); break;
        case Op::JT:
            zeroCmpFlags(in.a); jumpTo(CC_P, in.d); jumpTo(CC_NE, in.d);
            break;
        case Op::JF:
            zeroCmpFlags(in.a); a.jpShort(6); jumpTo(CC_E, in.d);
            break;
        case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
        case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: cmpJump(in); break;
        case Op::ABS:
            a.movqFromX(RAX, xr(in.a, 0)); a.emit({}, true, {0xD1}, 4, R(RAX)); a.emit({}, true, {0xD1}, 5, R(RAX));   // shl/shr rax,1
            a.movqToX(0, RAX); st(in.d, 0);
            break;
        case Op::SQRT: {
            a.xorps(2, 2); a.ucomisd(2, loc(in.a));
            jmpBail(CC_A);                                  // 0 > a → BAIL
            const int T = px(in.d) >= 0 ? px(in.d) : 0;
            a.sd(0x51, T, loc(in.a));
            if (T == 0) st(in.d, 0);
            break; }
        case Op::FLOOR: case Op::CEIL: {
            const int T = px(in.d) >= 0 ? px(in.d) : 0;
            a.roundsd(T, loc(in.a), in.op == Op::FLOOR ? 0x09 : 0x0A);
            if (T == 0) st(in.d, 0);
            break; }
        case Op::ROUND:   // round() بعيداً عن الصفر: trunc(x + copysign(0.5-ulp, x))
            a.movqFromX(RAX, xr(in.a, 0)); a.movImm64(RCX, kSign); a.andRR(RAX, RCX);
            a.movImm64(RCX, kHalfMinusUlp); a.orRR(RAX, RCX); a.movqToX(1, RAX);
            a.sd(0x58, 1, loc(in.a));
            a.roundsd(0, R(1), 0x0B);
            st(in.d, 0);
            break;
        case Op::POW:
            ld(0, in.a); ld(1, in.b);
            callHelper(reinterpret_cast<const void*>(&h_pow));
            st(in.d, 0);
            break;
        case Op::MIN: ld(0, in.b); a.sd(0x5D, 0, loc(in.a)); st(in.d, 0); break;   // (b<a)?b:a
        case Op::MAX: ld(0, in.b); a.sd(0x5F, 0, loc(in.a)); st(in.d, 0); break;   // (b>a)?b:a
        case Op::CALL: emitCall(in); break;
        case Op::RET:
            if (fi == 0 && !m.outputs.empty()) {
                a.movLoad(RAX, M(R12, kCtxOutv));
                for (size_t k = 0; k < m.outputs.size(); k++)
                    a.movsdStore(M(RAX, static_cast<int32_t>(8 * k)), xr(m.outputs[k].second, 1));
            }
            ld(0, in.a);
            a.leave(); a.ret();
            break;
        case Op::BAIL: { size_t p = a.jmpRel(); a.bind(p, bailPos); break; }
        default: { size_t p = a.jmpRel(); a.bind(p, bailPos); break; }
        }
    }

    void emitFunction(int idx) {
        f = &m.fns[static_cast<size_t>(idx)];
        fi = idx;
        F = ((8 * f->nregs) + 15) & ~15;
        choosePinned();
        fnPos[static_cast<size_t>(idx)] = a.pos();
        a.pushRbp(); a.movRR(RBP, RSP); if (F) a.subRspImm(F);
        // تصفير (مثل emitC) ثم الوسائط ثم الثوابت ثم المتغيّرات الحرة
        a.xor32(RAX, RAX);
        for (int v = f->nparams; v < f->nregs; v++) {
            if (px(v) >= 0) a.xorps(px(v), px(v)); else a.movStore(slot(v), RAX);
        }
        for (int i = 0; i < f->nparams; i++) {
            if (px(i) >= 0) a.movsdLoad(px(i), M(RDI, 8 * i));
            else { a.movsdLoad(0, M(RDI, 8 * i)); a.movsdStore(slot(i), 0); }
        }
        for (auto& c : f->consts) {
            uint64_t bits; std::memcpy(&bits, &c.second, 8);
            a.movImm64(RAX, bits); a.movqToX(0, RAX); st(c.first, 0);
        }
        if (!f->freeIn.empty()) {
            a.movLoad(RAX, M(R12, kCtxIn));
            for (auto& c : f->freeIn) { a.movsdLoad(0, M(RAX, 8 * c.second)); st(c.first, 0); }
        }
        pcPos.assign(f->code.size() + 1, 0);
        jfix.clear();
        for (size_t pc = 0; pc < f->code.size(); pc++) { pcPos[pc] = a.pos(); emitIns(f->code[pc]); }
        pcPos[f->code.size()] = a.pos();
        flushSlows();
        for (auto& j : jfix) a.bind(j.first, pcPos[static_cast<size_t>(j.second)]);
    }

    // الـ thunk: توقيع C (rdi=args rsi=in rdx=limit rcx=ret r8=outv) → سياق على المكدّس، r12 = السياق
    void emitEntry(uint64_t depthCap, size_t* f0call) {
        a.pushRbp(); a.pushR12(); a.subRspImm(kCtxBytes);
        a.movImm64(RAX, depthCap); a.cmpRR(RDX, RAX); a.cmovg(RDX, RAX);
        a.cmpImm8(RDX, 1);
        size_t failJ = a.jcc(CC_L);
        a.movStore(M(RSP, kCtxIn), RSI);
        a.movStore(M(RSP, kCtxLimit), RDX);
        a.movMemImm0(M(RSP, kCtxDepth));
        a.movStore(M(RSP, kCtxOutv), R8);
        a.movStore(M(RSP, kCtxRet), RCX);
        a.movRR(R12, RSP);
        *f0call = a.callRel();
        a.movLoad(RAX, M(R12, kCtxRet));
        a.movsdStore(M(RAX, 0), 0);
        a.movImm64(RAX, 1);
        size_t okJ = a.jmpRel();
        // BAIL: rsp ← السياق، ثم إرجاع 0
        bailPos = a.pos();
        a.movRR(RSP, R12);
        size_t failPos = a.pos();
        a.bind(failJ, failPos);
        a.xor32(RAX, RAX);
        a.bind(okJ, a.pos());
        a.addRspImm(kCtxBytes); a.popR12(); a.popRbp(); a.ret();
    }
};

bool probeOnce() {
    const char* e = std::getenv("RC_JIT");
    if (e) {
        std::string s = e;
        if (s == "0" || s == "off" || s == "false" || s == "no") return false;
    }
    if (!__builtin_cpu_supports("sse4.1")) return false;
    const long pg = sysconf(_SC_PAGESIZE);
    void* p = mmap(nullptr, static_cast<size_t>(pg), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return false;
    static_cast<uint8_t*>(p)[0] = 0xC3;
    const bool ok = mprotect(p, static_cast<size_t>(pg), PROT_READ | PROT_EXEC) == 0;
    munmap(p, static_cast<size_t>(pg));
    return ok;
}

bool probe() {   // static محلي: تهيئته آمنة للخيوط (C++11)
    static const bool ok = probeOnce();
    return ok;
}

} // namespace

const char* backendName() { return "x86-64"; }
bool supported() { return probe(); }

std::shared_ptr<Code> compile(const Module& m, std::string* why) {
    auto fail = [&](const char* s) -> std::shared_ptr<Code> { if (why) *why = s; return nullptr; };
    if (!probe()) return fail("rc-jit unavailable (disabled, no SSE4.1, or executable memory refused)");
    if (m.fns.empty()) return fail("empty module");

    // سقف عمق النداء الأصلي: لا نستهلك أكثر من ~384KB من مكدّس C (BAIL آمن دائماً: يُعاد التنفيذ بالمسار العادي)
    size_t maxFrame = 64;
    for (auto& fn : m.fns) maxFrame = std::max(maxFrame, static_cast<size_t>(((8 * fn.nregs + 15) & ~15) + 16));
    const uint64_t depthCap = std::max<uint64_t>(8, (384u * 1024u) / maxFrame);

    Gen g(m);
    g.fnPos.assign(m.fns.size(), 0);
    size_t f0call = 0;
    g.emitEntry(depthCap, &f0call);
    int pinnedMax = 0;
    for (size_t i = 0; i < m.fns.size(); i++) {
        g.emitFunction(static_cast<int>(i));
        pinnedMax = std::max(pinnedMax, g.pinnedCount);
    }
    g.a.bind(f0call, g.fnPos[0]);
    for (auto& c : g.callFix) g.a.bind(c.first, g.fnPos[static_cast<size_t>(c.second)]);

    const long pg = sysconf(_SC_PAGESIZE);
    const size_t cap = (g.a.b.size() + static_cast<size_t>(pg) - 1) / static_cast<size_t>(pg) * static_cast<size_t>(pg);
    void* mem = mmap(nullptr, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) return fail("mmap failed");
    std::memcpy(mem, g.a.b.data(), g.a.b.size());
    if (mprotect(mem, cap, PROT_READ | PROT_EXEC) != 0) { munmap(mem, cap); return fail("mprotect failed"); }
    auto code = std::make_shared<Code>();
    code->mem_ = mem; code->cap_ = cap; code->bytes = g.a.b.size(); code->pinned = pinnedMax;
    code->entry = reinterpret_cast<EntryFn>(mem);
    return code;
}

#endif // RIN_RCJIT_X64 / unsupported

#ifdef RIN_RCJIT_A64
// ---------------------------------------------------------------------------
// AArch64 (أندرويد arm64-v8a ولينكس arm64): المولِّد في rin_rcjit_a64.h، وهنا التحميل والتنفيذ فقط.
// ---------------------------------------------------------------------------
namespace {

bool probeOnce() {
    const char* e = std::getenv("RC_JIT");
    if (e) {
        std::string s = e;
        if (s == "0" || s == "off" || s == "false" || s == "no") return false;
    }
    // ARMv8-A الأساسي يكفي (fp double، frint*، fcvtzs، udiv): لا فحص لميزات. نتحقق فقط أن النظام يسمح بذاكرة تنفيذية
    // (قد ترفضها سياسات SELinux/W^X على بعض الأجهزة ⇒ يبقى المنفِّذ الداخلي).
    const long pg = sysconf(_SC_PAGESIZE);
    if (pg <= 0) return false;
    void* p = mmap(nullptr, static_cast<size_t>(pg), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return false;
    *static_cast<uint32_t*>(p) = 0xD65F03C0u;   // ret
    __builtin___clear_cache(static_cast<char*>(p), static_cast<char*>(p) + 4);
    const bool ok = mprotect(p, static_cast<size_t>(pg), PROT_READ | PROT_EXEC) == 0;
    munmap(p, static_cast<size_t>(pg));
    return ok;
}

bool probe() {   // static محلي: تهيئته آمنة للخيوط (C++11)
    static const bool ok = probeOnce();
    return ok;
}

} // namespace

const char* backendName() { return "aarch64"; }
bool supported() { return probe(); }

std::shared_ptr<Code> compile(const accel::Module& m, std::string* why) {
    auto fail = [&](const char* s) -> std::shared_ptr<Code> { if (why) *why = s; return nullptr; };
    if (!probe()) return fail("rc-jit unavailable (disabled or executable memory refused)");
    std::vector<uint8_t> bytes;
    std::string err;
    if (!a64::generate(m, &bytes, &err)) { if (why) *why = err; return nullptr; }

    const long pg = sysconf(_SC_PAGESIZE);
    const size_t cap = (bytes.size() + static_cast<size_t>(pg) - 1) / static_cast<size_t>(pg) * static_cast<size_t>(pg);
    void* mem = mmap(nullptr, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) return fail("mmap failed");
    std::memcpy(mem, bytes.data(), bytes.size());
    // ذاكرة التعليمات وذاكرة البيانات منفصلتان على ARM: لا بدّ من مزامنتهما قبل التنفيذ (وإلا قد يُنفَّذ محتوى قديم)
    __builtin___clear_cache(static_cast<char*>(mem), static_cast<char*>(mem) + bytes.size());
    if (mprotect(mem, cap, PROT_READ | PROT_EXEC) != 0) { munmap(mem, cap); return fail("mprotect failed"); }
    auto code = std::make_shared<Code>();
    code->mem_ = mem; code->cap_ = cap; code->bytes = bytes.size(); code->pinned = a64::pinnedMaxOf(m);
    code->entry = reinterpret_cast<EntryFn>(mem);
    return code;
}
#endif // RIN_RCJIT_A64

} // namespace rin::rcjit
