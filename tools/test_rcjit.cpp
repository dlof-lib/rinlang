// اختبار rc-jit (rin_rcjit.h): تفاضلي بتّي ضد المنفِّذ الداخلي accel::run
//   1) وحدات مكتوبة يدوياً (fib، حلقات، %، round/floor/ceil، حالات BAIL)
//   2) fuzz: وحدات IR عشوائية صالحة (حلقات، قفزات أمامية، نداءات بين النوى، قيم خاصة NaN/inf/-0 ...)
//   البناء:  g++ -std=c++17 -O2 -ffp-contract=off -Iapp/src/main/cpp tools/test_rcjit.cpp app/src/main/cpp/rin_rcjit.cpp -o test_rcjit && ./test_rcjit [عدد_وحدات_fuzz]
//   النجاح = نفس النتيجة بتّياً (NaN≡NaN)، نفس قرار BAIL، نفس المخرجات.
//
//   وضع «corpus» (-DRIN_RCJIT_A64_CORPUS، يُبنى على أي مضيف): لا ينفّذ الكود، بل يولّد كود AArch64 لكل وحدة اختبار ويكتب
//   corpus.bin + modules.jsonl + vectors.jsonl (+ enc.txt) مع النتائج المرجعية من accel::run؛ ثم tools/a64/sim_a64.py
//   يفكّك الكود بـ llvm-mc ويحاكيه ويقارنه بتّياً بالمرجع. (لأندرويد arm64: لا يلزم جهاز لفحص المولِّد.)
//     g++ -std=c++17 -O2 -ffp-contract=off -DRIN_RCJIT_A64_CORPUS -Iapp/src/main/cpp tools/test_rcjit.cpp -o gen_corpus
//     ./gen_corpus 3000 outdir && python3 tools/a64/sim_a64.py outdir
#ifdef RIN_RCJIT_A64_CORPUS
#include "rin_rcjit_a64.h"
#include <fstream>
#include <sys/stat.h>
#else
#include "rin_rcjit.h"
#endif
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>

using namespace rin;
using accel::Func;
using accel::Ins;
using accel::Module;
using accel::Op;

static int fails = 0;
static void fail(const std::string& m) { if (++fails <= 20) std::printf("FAIL: %s\n", m.c_str()); }

[[maybe_unused]] static bool same(double a, double b) {
    if (std::isnan(a) && std::isnan(b)) return true;
    uint64_t x, y; std::memcpy(&x, &a, 8); std::memcpy(&y, &b, 8);
    return x == y;
}

struct Result { bool ok; double ret; std::vector<double> out; };

// غلاف موحّد: الوضع العادي ينفّذ كود الآلة، ووضع corpus يسجّل المتّجهات فقط.
#ifdef RIN_RCJIT_A64_CORPUS
struct Jit { int id = -1; size_t bytes = 0; int pinned = 0; int call(const double*, const double*, long, double*, double*) const { return 0; } };
static std::vector<uint8_t> g_codeBin;
static std::string g_modLines, g_vecLines;
static int g_nmods = 0;
static std::string hex64(double v) { uint64_t b; std::memcpy(&b, &v, 8); char t[24]; std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b)); return t; }
static std::string hexList(const std::vector<double>& v) { std::string o = "["; for (size_t i = 0; i < v.size(); i++) { if (i) o += ","; o += "\"" + hex64(v[i]) + "\""; } return o + "]"; }
#else
struct Jit {
    std::shared_ptr<rcjit::Code> code;
    size_t bytes = 0; int pinned = 0;
    int call(const double* args, const double* in, long limit, double* ret, double* outv) const { return code->entry(args, in, limit, ret, outv); }
};
#endif
static std::shared_ptr<Jit> compileJit(const Module& m, std::string* why) {
    auto j = std::make_shared<Jit>();
#ifdef RIN_RCJIT_A64_CORPUS
    std::vector<uint8_t> bytes;
    if (!rin::rcjit::a64::generate(m, &bytes, why)) return nullptr;
    char line[160];
    std::snprintf(line, sizeof line, "{\"id\":%d,\"off\":%zu,\"len\":%zu}\n", g_nmods, g_codeBin.size(), bytes.size());
    g_modLines += line;
    g_codeBin.insert(g_codeBin.end(), bytes.begin(), bytes.end());
    j->id = g_nmods++; j->bytes = bytes.size(); j->pinned = rin::rcjit::a64::pinnedMaxOf(m);
#else
    j->code = rcjit::compile(m, why);
    if (!j->code) return nullptr;
    j->bytes = j->code->bytes; j->pinned = j->code->pinned;
#endif
    return j;
}

static Result runInterp(const Module& m, const std::vector<double>& args, const std::vector<double>& in, long limit) {
    accel::RunScratch S;
    Result r; r.ok = false; r.ret = 0;
    std::vector<double> frame0(static_cast<size_t>(m.fns[0].nregs) + m.outputs.size() + 8, 0.0);
    r.ok = accel::run(m, args.empty() ? nullptr : args.data(), static_cast<int>(args.size()), in.data(), limit, &r.ret, frame0.data(), S);
    if (r.ok) for (auto& o : m.outputs) r.out.push_back(frame0[static_cast<size_t>(o.second)]);
    return r;
}

static Result runJit(const Jit& c, const Module& m, const std::vector<double>& args, const std::vector<double>& in, long limit) {
#ifdef RIN_RCJIT_A64_CORPUS
    (void)c;
    return runInterp(m, args, in, limit);   // لا تنفيذ: المقارنة تتمّ في sim_a64.py
#else
    Result r; r.ret = 0;
    std::vector<double> outv(m.outputs.size() + 1, 0.0);
    r.ok = c.call(args.empty() ? nullptr : args.data(), in.data(), limit, &r.ret, outv.data()) != 0;
    if (r.ok) for (size_t i = 0; i < m.outputs.size(); i++) r.out.push_back(outv[i]);
    return r;
#endif
}

static bool compare(const Module& m, const Jit& c, const std::vector<double>& args, const std::vector<double>& in,
                    long limit, const std::string& tag) {
#ifdef RIN_RCJIT_A64_CORPUS
    (void)tag;
    Result ref = runInterp(m, args, in, limit);
    g_vecLines += "{\"m\":" + std::to_string(c.id) + ",\"a\":" + hexList(args) + ",\"i\":" + hexList(in) + ",\"l\":" + std::to_string(limit) +
                  ",\"ok\":" + (ref.ok ? "1" : "0") + ",\"r\":\"" + hex64(ref.ret) + "\",\"o\":" + hexList(ref.out) + "}\n";
    return true;
#else
    Result a = runInterp(m, args, in, limit), b = runJit(c, m, args, in, limit);
    if (a.ok != b.ok) { fail(tag + ": bail mismatch interp=" + std::to_string(a.ok) + " jit=" + std::to_string(b.ok)); return false; }
    if (!a.ok) return true;
    if (!same(a.ret, b.ret)) { char buf[160]; std::snprintf(buf, sizeof buf, ": ret %.17g vs %.17g", a.ret, b.ret); fail(tag + buf); return false; }
    for (size_t i = 0; i < a.out.size(); i++)
        if (!same(a.out[i], b.out[i])) { char buf[160]; std::snprintf(buf, sizeof buf, ": out[%zu] %.17g vs %.17g", i, a.out[i], b.out[i]); fail(tag + buf); return false; }
    return true;
#endif
}

static std::shared_ptr<Jit> jitOrDie(const Module& m, const char* name) {
    std::string err;
    if (!accel::verify(m, &err)) { std::printf("verify failed (%s): %s\n", name, err.c_str()); std::exit(2); }
    std::string why;
    auto c = compileJit(m, &why);
    if (!c) { std::printf("compile failed (%s): %s\n", name, why.c_str()); std::exit(2); }
    return c;
}

static Ins I(Op op, int d, int a = 0, int b = 0) { Ins i; i.op = op; i.d = d; i.a = a; i.b = b; return i; }

// fib(n) بنداء ذاتي
static Module fibModule() {
    Module m; Func f; f.name = "fib"; f.nparams = 1; f.nregs = 8;
    f.consts = {{1, 2.0}, {2, 1.0}};
    f.code = {
        I(Op::JGE, 3, 0, 1),         // 0: if n >= 2 goto 3
        I(Op::RET, 0, 0),            // 1: return n
        I(Op::BAIL, 0),              // 2: (غير مصل إليه)
        I(Op::SUB, 3, 0, 2),         // 3: r3 = n-1
        I(Op::CALL, 4, 0, 3),        // 4: r4 = fib(r3)
        I(Op::SUB, 5, 0, 1),         // 5: r5 = n-2
        I(Op::CALL, 6, 0, 5),        // 6: r6 = fib(r5)
        I(Op::ADD, 7, 4, 6),
        I(Op::RET, 0, 7),
    };
    m.fns.push_back(f);
    return m;
}

// عدّاد collatz: عدد الخطوات لـ n (حلقة + % + /)
static Module collatzModule() {
    Module m; Func f; f.name = "collatz"; f.nparams = 1; f.nregs = 8;
    // r0=n r1=steps r2=one r3=two r4=three r5=zero r6=tmp
    f.consts = {{2, 1.0}, {3, 2.0}, {4, 3.0}, {5, 0.0}};
    f.code = {
        I(Op::MOV, 1, 5),            // 0 steps = 0
        I(Op::JLE, 9, 0, 2),         // 1 while n > 1
        I(Op::MOD, 6, 0, 3),         // 2 tmp = n % 2
        I(Op::JNE, 6 + 0, 6, 5),     // 3 if tmp != 0 goto odd (patched below)
        I(Op::DIV, 0, 0, 3),         // 4 n = n / 2
        I(Op::JMP, 8),               // 5
        I(Op::BAIL, 0),              // 6 (unused)
        I(Op::BAIL, 0),              // 7 (unused)
        I(Op::ADD, 1, 1, 2),         // 8 steps++  (even path continues here)
        I(Op::RET, 0, 1),            // 9 return steps   <- placeholder, fixed below
    };
    // برنامج صحيح: نبنيه بمنطق واضح
    f.code = {
        I(Op::MOV, 1, 5),            // 0
        I(Op::JLE, 10, 0, 2),        // 1  if n <= 1 goto end
        I(Op::MOD, 6, 0, 3),         // 2
        I(Op::JNE, 7, 6, 5),         // 3  odd → 7
        I(Op::DIV, 0, 0, 3),         // 4
        I(Op::ADD, 1, 1, 2),         // 5
        I(Op::JMP, 1),               // 6
        I(Op::MUL, 0, 0, 4),         // 7  n = n*3
        I(Op::ADD, 0, 0, 2),         // 8  n = n+1
        I(Op::JMP, 5),               // 9
        I(Op::RET, 0, 1),            // 10
    };
    m.fns.push_back(f);
    return m;
}

static const double kSpecial[] = {0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, 3.0, 7.0, 10.0, 1e10, 4294967296.0, 4294967295.0,
    9007199254740992.0, 9007199254740993.0, 1e300, -1e300, 1e-300, std::nan(""), INFINITY, -INFINITY,
    0.49999999999999994, -0.49999999999999994, 1.5, 2.5, -1.5, -2.5, 123456789.0, 4503599627370497.5, 4503599627370496.5,
    2147483648.0, 9223372036854775808.0, -9223372036854775808.0, 65536.0, 100.0, 97.0, 0.1, 1e-7};

struct Rng {
    std::mt19937_64 g;
    explicit Rng(uint64_t s) : g(s) {}
    int pick(int n) { return static_cast<int>(g() % static_cast<uint64_t>(n)); }
    double value() {
        const int k = pick(10);
        if (k < 5) return kSpecial[pick(static_cast<int>(sizeof kSpecial / sizeof *kSpecial))];
        if (k < 8) return static_cast<double>(static_cast<int>(pick(2000)) - 1000);
        if (k < 9) return static_cast<double>(pick(1000000));
        return (static_cast<double>(g() % 2000001) - 1000000.0) / 997.0;
    }
};

static const Op kValueOps[] = {Op::MOV, Op::ADD, Op::SUB, Op::MUL, Op::DIV, Op::MOD, Op::NEG, Op::NOT, Op::LT, Op::LE, Op::GT,
    Op::GE, Op::EQ, Op::NE, Op::ABS, Op::SQRT, Op::FLOOR, Op::CEIL, Op::ROUND, Op::POW, Op::MIN, Op::MAX};
static const Op kJumpOps[] = {Op::JT, Op::JF, Op::JLT, Op::JLE, Op::JGT, Op::JGE, Op::JEQ, Op::JNE, Op::JNLT, Op::JNLE, Op::JNGT, Op::JNGE, Op::JMP};

static bool isUnary(Op o) { return o == Op::MOV || o == Op::NEG || o == Op::NOT || o == Op::ABS || o == Op::SQRT || o == Op::FLOOR || o == Op::CEIL || o == Op::ROUND; }

static Module randomModule(Rng& R, std::vector<double>& args, std::vector<double>& inputs) {
    Module m;
    const int nfn = 1 + R.pick(3);
    m.nInputs = R.pick(4);
    for (int i = 0; i < m.nInputs; i++) inputs.push_back(R.value());
    std::vector<int> nparams(static_cast<size_t>(nfn));
    for (int i = 0; i < nfn; i++) nparams[static_cast<size_t>(i)] = R.pick(4);
    for (int fi = 0; fi < nfn; fi++) {
        Func f; f.name = "f" + std::to_string(fi);
        f.nparams = nparams[static_cast<size_t>(fi)];
        const int nreg = f.nparams + 4 + 3 + R.pick(R.pick(4) == 0 ? 22 : 10);   // أحياناً أكثر من 13 سجلاً (يختبر التثبيت الجزئي)
        f.nregs = nreg;
        const int rOne = nreg - 1, rZero = nreg - 2, rCnt = nreg - 3, rN = nreg - 4;   // محجوزة، لا تُكتب
        const int writable = nreg - 4;
        f.consts.push_back({rOne, 1.0}); f.consts.push_back({rZero, 0.0}); f.consts.push_back({rN, static_cast<double>(2 + R.pick(14))});
        const int nconst = R.pick(5);
        for (int k = 0; k < nconst; k++) f.consts.push_back({R.pick(writable), R.value()});
        if (m.nInputs > 0) { const int nf = R.pick(3); for (int k = 0; k < nf; k++) f.freeIn.push_back({R.pick(writable), R.pick(m.nInputs)}); }
        std::vector<Ins> code;
        std::vector<size_t> jumps;   // مواضع قفزات تحتاج هدفاً
        auto src = [&]() { return R.pick(nreg); };
        auto dst = [&]() { return R.pick(writable); };
        auto emitRandom = [&](int count) {
            for (int k = 0; k < count; k++) {
                const int kind = R.pick(12);
                if (kind < 8) {
                    const Op op = kValueOps[R.pick(static_cast<int>(sizeof kValueOps / sizeof *kValueOps))];
                    code.push_back(I(op, dst(), src(), isUnary(op) ? 0 : src()));
                } else if (kind < 10) {
                    code.push_back(I(kJumpOps[R.pick(static_cast<int>(sizeof kJumpOps / sizeof *kJumpOps))], 0, src(), src()));
                    jumps.push_back(code.size() - 1);
                } else if (kind == 10 && fi + 1 < nfn) {
                    const int callee = fi + 1 + R.pick(nfn - fi - 1);
                    const int np = nparams[static_cast<size_t>(callee)];
                    if (np <= nreg) code.push_back(I(Op::CALL, dst(), callee, R.pick(nreg - np + 1)));
                } else code.push_back(I(Op::MOV, dst(), src()));
            }
        };
        emitRandom(2 + R.pick(10));
        int loopHead = -1, loopSub = -1;
        if (R.pick(3) > 0) {   // حلقة عدّادية
            code.push_back(I(Op::MOV, rCnt, rN));
            const int head = static_cast<int>(code.size());
            loopHead = head;
            emitRandom(1 + R.pick(14));
            loopSub = static_cast<int>(code.size());
            code.push_back(I(Op::SUB, rCnt, rCnt, rOne));
            Ins back = I(Op::JGT, head, rCnt, rZero);
            code.push_back(back);
        }
        emitRandom(R.pick(10));
        code.push_back(I(Op::RET, 0, src()));
        const int n = static_cast<int>(code.size());
        for (size_t j : jumps) {
            code[j].d = static_cast<int>(j) + 1 + R.pick(n - static_cast<int>(j) - 1);   // أمامية فقط → ≤ RET
            // قفزة من داخل جسم الحلقة لا تتجاوز SUB العدّاد (وإلا حلقة لانهائية في المرجع والـ JIT معاً)
            if (loopHead >= 0 && static_cast<int>(j) >= loopHead && static_cast<int>(j) < loopSub && code[j].d > loopSub) code[j].d = loopSub;
        }
        f.code = std::move(code);
        m.fns.push_back(std::move(f));
    }
    if (m.nInputs > 0 && R.pick(2)) {
        const int no = 1 + R.pick(3);
        for (int k = 0; k < no; k++) m.outputs.push_back({R.pick(m.nInputs), R.pick(m.fns[0].nregs)});
    }
    for (int i = 0; i < m.fns[0].nparams; i++) args.push_back(R.value());
    return m;
}

static double secs() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

#ifdef RIN_RCJIT_A64_CORPUS
// عيّنات مشفّر AArch64: (تعليمة، نصّ التجميع كما يطبعه llvm-mc) — sim_a64.py يتحقق أن كل ترميز يُفكَّك إلى المقصود
static void writeEncSamples(const std::string& dir) {
    using rin::rcjit::a64::Asm;
    std::vector<std::pair<uint32_t, std::string>> v;
    auto add = [&](Asm& a, const char* txt) { v.push_back({a.w.back(), txt}); };
    Asm a;
    a.ldrD(16, 31, 8);      add(a, "ldr d16, [sp, #8]");
    a.ldrD(0, 0, 32760);    add(a, "ldr d0, [x0, #32760]");
    a.strD(3, 31, 16);      add(a, "str d3, [sp, #16]");
    a.ldrX(9, 19, 40);      add(a, "ldr x9, [x19, #40]");
    a.strX(31, 31, 24);     add(a, "str xzr, [sp, #24]");
    a.stpX(29, 30, 31, 64); add(a, "stp x29, x30, [sp, #64]");
    a.ldpX(29, 30, 31, 64); add(a, "ldp x29, x30, [sp, #64]");
    a.stpFpLrPre();         add(a, "stp x29, x30, [sp, #-16]!");
    a.ldpFpLrPost();        add(a, "ldp x29, x30, [sp], #16");
    a.fmovDD(17, 3);        add(a, "fmov d17, d3");
    a.fmovDX(18, 9);        add(a, "fmov d18, x9");
    a.fmovDX(18, 31);       add(a, "fmov d18, xzr");
    a.fadd(1, 2, 3);        add(a, "fadd d1, d2, d3");
    a.fsub(20, 21, 22);     add(a, "fsub d20, d21, d22");
    a.fmul(31, 30, 29);     add(a, "fmul d31, d30, d29");
    a.fdiv(0, 16, 17);      add(a, "fdiv d0, d16, d17");
    a.fneg(4, 5);           add(a, "fneg d4, d5");
    a.fabs_(4, 5);          add(a, "fabs d4, d5");
    a.fsqrt(4, 5);          add(a, "fsqrt d4, d5");
    a.frintm(4, 5);         add(a, "frintm d4, d5");
    a.frintp(4, 5);         add(a, "frintp d4, d5");
    a.frinta(4, 5);         add(a, "frinta d4, d5");
    a.fcmp(6, 7);           add(a, "fcmp d6, d7");
    a.fcmpZero(8);          add(a, "fcmp d8, #0.0");
    a.fcsel(1, 2, 3, 4);    add(a, "fcsel d1, d2, d3, mi");
    a.fcsel(1, 2, 3, 12);   add(a, "fcsel d1, d2, d3, gt");
    a.fcvtzsX(9, 0);        add(a, "fcvtzs x9, d0");
    a.scvtfX(2, 10);        add(a, "scvtf d2, x10");
    a.ucvtfW(0, 11);        add(a, "ucvtf d0, w11");
    a.movz(9, 0x1234, 0);   add(a, "mov x9, #4660");
    a.movk(9, 0xBEEF, 2);   add(a, "movk x9, #48879, lsl #32");
    a.movRR(2, 9);          add(a, "mov x2, x9");
    a.movFromSp(29);        add(a, "mov x29, sp");
    a.movToSp(29);          add(a, "mov sp, x29");
    a.movToSp(19);          add(a, "mov sp, x19");
    a.movFromSp(19);        add(a, "mov x19, sp");
    a.addImm12(0, 31, 80, false); add(a, "add x0, sp, #80");
    a.subImm12(31, 31, 96, false); add(a, "sub sp, sp, #96");
    a.addImm12(9, 9, 1, false);   add(a, "add x9, x9, #1");
    a.subImm12(9, 9, 1, false);   add(a, "sub x9, x9, #1");
    a.cmpRR(9, 10);         add(a, "cmp x9, x10");
    a.cmpImm(2, 1);         add(a, "cmp x2, #1");
    a.csel(2, 9, 2, 12);    add(a, "csel x2, x9, x2, gt");
    a.cset(9, 4);           add(a, "cset w9, mi");
    a.cset(9, 0);           add(a, "cset w9, eq");
    a.cset(9, 13);          add(a, "cset w9, le");
    a.lsr32(11, 9);         add(a, "lsr x11, x9, #32");
    a.udivW(11, 9, 10);     add(a, "udiv w11, w9, w10");
    a.msubW(11, 11, 10, 9); add(a, "msub w11, w11, w10, w9");
    a.blr(16);              add(a, "blr x16");
    a.ret();                add(a, "ret");
    std::ofstream f(dir + "/enc.txt");
    for (auto& e : v) { char t[16]; std::snprintf(t, sizeof t, "%08x", e.first); f << t << "\t" << e.second << "\n"; }
}
#endif

int main(int argc, char** argv) {
#ifdef RIN_RCJIT_A64_CORPUS
    const long iters = argc > 1 ? std::atol(argv[1]) : 3000;
    const std::string outDir = argc > 2 ? argv[2] : "a64_corpus";
    mkdir(outDir.c_str(), 0755);
    std::printf("rc-jit AArch64 corpus generator (host: no execution)\n");
#else
    std::printf("rc-jit backend: %s, supported=%d\n", rcjit::backendName(), rcjit::supported());
    if (!rcjit::supported()) { std::printf("skipped (unsupported)\n"); return 0; }
    const long iters = argc > 1 ? std::atol(argv[1]) : 20000;
#endif

    // ---- وحدات يدوية ----
    {
        Module m = fibModule(); auto c = jitOrDie(m, "fib");
        for (int n = 0; n <= 20; n++) compare(m, *c, {static_cast<double>(n)}, {}, 1000, "fib(" + std::to_string(n) + ")");
        Result r = runJit(*c, m, {20.0}, {}, 1000);
        if (!r.ok || r.ret != 6765.0) fail("fib(20) != 6765");
        // حدّ العمق: fib(20) يلزمه عمق 20 → limit 10 يتخلّى؛ ويتطابق مع المنفِّذ
        compare(m, *c, {20.0}, {}, 10, "fib depth limit 10");
        compare(m, *c, {20.0}, {}, 21, "fib depth limit 21");
        compare(m, *c, {20.0}, {}, 20, "fib depth limit 20");
        compare(m, *c, {5.0}, {}, 0, "limit 0");
        compare(m, *c, {5.0}, {}, 1, "limit 1");
        std::printf("fib module: %zu bytes, pinned=%d\n", c->bytes, c->pinned);
    }
    {
        Module m = collatzModule(); auto c = jitOrDie(m, "collatz");
        #ifdef RIN_RCJIT_A64_CORPUS
        const int kCollatzMax = 150;
#else
        const int kCollatzMax = 3000;
#endif
        for (int n = 1; n <= kCollatzMax; n++) compare(m, *c, {static_cast<double>(n)}, {}, 100, "collatz(" + std::to_string(n) + ")");
        Result r = runJit(*c, m, {27.0}, {}, 100);
        if (!r.ok || r.ret != 111.0) fail("collatz(27) != 111");
    }
    // round/floor/ceil على قيم خاصة وحدودية
    for (Op op : {Op::ROUND, Op::FLOOR, Op::CEIL, Op::SQRT, Op::ABS, Op::NEG, Op::NOT}) {
        Module m; Func f; f.name = "u"; f.nparams = 1; f.nregs = 2;
        f.code = {I(op, 1, 0), I(Op::RET, 0, 1)};
        m.fns.push_back(f);
        auto c = jitOrDie(m, accel::opName(op));
        for (double v : kSpecial) compare(m, *c, {v}, {}, 10, std::string(accel::opName(op)) + "(special)");
        std::mt19937_64 g(7);
#ifdef RIN_RCJIT_A64_CORPUS
        const int kRandBits = 1500;
        const int kStep = 31;
#else
        const int kRandBits = 200000;
        const int kStep = 1;
#endif
        for (int i = 0; i < kRandBits; i++) {
            uint64_t bits = g(); double v; std::memcpy(&v, &bits, 8);
            compare(m, *c, {v}, {}, 10, std::string(accel::opName(op)) + "(random bits)");
            if (fails) break;
        }
        for (int k = -4000; k <= 4000; k += kStep) { compare(m, *c, {k / 8.0}, {}, 10, std::string(accel::opName(op)) + "(k/8)"); }
    }
    // كل ثنائي × كل أزواج القيم الخاصة
    for (Op op : kValueOps) {
        if (isUnary(op)) continue;
        Module m; Func f; f.name = "b"; f.nparams = 2; f.nregs = 3;
        f.code = {I(op, 2, 0, 1), I(Op::RET, 0, 2)};
        m.fns.push_back(f);
        auto c = jitOrDie(m, accel::opName(op));
        for (double a : kSpecial) for (double b : kSpecial) compare(m, *c, {a, b}, {}, 10, std::string(accel::opName(op)) + "(pairs)");
    }
    // كل قفزات المقارنة × أزواج خاصة
    for (Op op : kJumpOps) {
        if (op == Op::JMP) continue;
        Module m; Func f; f.name = "j"; f.nparams = 2; f.nregs = 4; f.consts = {{2, 1.0}, {3, 0.0}};
        f.code = {I(op, 3, 0, 1), I(Op::RET, 0, 3), I(Op::BAIL, 0), I(Op::RET, 0, 2)};
        m.fns.push_back(f);
        auto c = jitOrDie(m, accel::opName(op));
        for (double a : kSpecial) for (double b : kSpecial) compare(m, *c, {a, b}, {}, 10, std::string(accel::opName(op)) + "(pairs)");
    }
    std::printf("unit tests: %s\n", fails ? "FAILED" : "ok");

    // ---- fuzz ----
    long bailsI = 0, runs = 0;
    for (long it = 0; it < iters && fails == 0; it++) {
        Rng R(0x9E3779B97F4A7C15ULL ^ static_cast<uint64_t>(it) * 1315423911ULL);
        std::vector<double> args, inputs;
        Module m = randomModule(R, args, inputs);
        std::string err;
        if (!accel::verify(m, &err)) { std::printf("fuzz produced invalid module (it=%ld): %s\n", it, err.c_str()); return 2; }
        auto c = compileJit(m, nullptr);
        if (!c) { fail("compile failed in fuzz it=" + std::to_string(it)); break; }
        for (int rep = 0; rep < 3; rep++) {
            std::vector<double> a2 = args, in2 = inputs;
            if (rep) { for (auto& v : a2) v = R.value(); for (auto& v : in2) v = R.value(); }
            const long limit = rep == 2 ? 2 : 20;
            Result ri = runInterp(m, a2, in2, limit);
            bailsI += !ri.ok; runs++;
            if (!compare(m, *c, a2, in2, limit, "fuzz it=" + std::to_string(it) + " rep=" + std::to_string(rep))) {
                std::printf("%s\nargs:", accel::disasm(m).c_str());
                for (double v : a2) std::printf(" %.17g", v);
                std::printf("\ninputs:");
                for (double v : in2) std::printf(" %.17g", v);
                std::printf("\nlimit=%ld\n", limit);
                break;
            }
        }
    }
    std::printf("fuzz: %ld modules, %ld runs (%ld bails in reference): %s\n", iters, runs, bailsI, fails ? "FAILED" : "ok");

#ifdef RIN_RCJIT_A64_CORPUS
    if (!fails) {
        std::ofstream(outDir + "/corpus.bin", std::ios::binary).write(reinterpret_cast<const char*>(g_codeBin.data()), static_cast<std::streamsize>(g_codeBin.size()));
        std::ofstream(outDir + "/modules.jsonl") << g_modLines;
        std::ofstream(outDir + "/vectors.jsonl") << g_vecLines;
        uint64_t pw, md; rin::rcjit::a64::helperAddrs(&pw, &md);
        char meta[160]; std::snprintf(meta, sizeof meta, "{\"pow\":%llu,\"mod\":%llu}\n", static_cast<unsigned long long>(pw), static_cast<unsigned long long>(md));
        std::ofstream(outDir + "/meta.json") << meta;
        writeEncSamples(outDir);
        std::printf("corpus: %d modules, %zu code bytes -> %s\n", g_nmods, g_codeBin.size(), outDir.c_str());
    }
    return fails ? 1 : 0;
#endif
    // ---- قياس ----
    if (!fails) {
        Module m = fibModule(); auto c = jitOrDie(m, "fib");
        accel::RunScratch S; double ret = 0;
        double t0 = secs(); accel::run(m, std::vector<double>{32}.data(), 1, nullptr, 100000, &ret, nullptr, S); double t1 = secs();
        double r2 = 0; c->call(std::vector<double>{32}.data(), nullptr, 100000, &r2, nullptr); double t2 = secs();
        std::printf("fib(32): interp %.3fs  rc-jit %.3fs  (x%.1f)  result %s\n", t1 - t0, t2 - t1, (t1 - t0) / (t2 - t1), ret == r2 ? "same" : "DIFFERENT");
        Module cm = collatzModule(); auto cc = jitOrDie(cm, "collatz");
        t0 = secs(); double s1 = 0; for (int n = 1; n < 300000; n++) { double r; accel::run(cm, std::vector<double>{static_cast<double>(n)}.data(), 1, nullptr, 100, &r, nullptr, S); s1 += r; } t1 = secs();
        double s2 = 0; for (int n = 1; n < 300000; n++) { double r; cc->call(std::vector<double>{static_cast<double>(n)}.data(), nullptr, 100, &r, nullptr); s2 += r; } t2 = secs();
        std::printf("collatz 1..300000: interp %.3fs  rc-jit %.3fs  (x%.1f)  sum %s\n", t1 - t0, t2 - t1, (t1 - t0) / (t2 - t1), s1 == s2 ? "same" : "DIFFERENT");
    }
    std::printf(fails ? "FAILED (%d)\n" : "all rc-jit tests passed\n", fails);
    return fails ? 1 : 0;
}
