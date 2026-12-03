// ============================================================================
//  rin_accel.cpp — محوِّل «محرك التسريع» لمفسّر Rin (RinStudio)
// ============================================================================
//  يقرأ AST المفسّر (rin_ast.h) ويحوّل الدوال والحلقات «العددية النقيّة» إلى IR مسجّلي
//  (rin_accel_core.h) ثم ينفّذه بالمنفِّذ المشترك. لا يستبدل المفسّر: هو يُستدعى من
//  Interpreter::callFunction ومن حلقات while/for، وعند أي شك يعيد false فيكمل المفسّر
//  كما كان تماماً (انظر docs/accel.md).
//
//  ما يُسرَّع (النواة): أرقام/منطقيات، let/إسناد لمتغيّرات محلية، if/else/plus.condition،
//  while/for/break/continue/#done، return، ?: و and/or، نداء دوال المستخدم النقيّة (حتى
//  التكرارية) ودوال الرياضيات abs sqrt floor ceil round pow min max.
//  ما يبقى للمفسّر: أي شيء آخر (نصوص، مصفوفات، كائنات، print، نداء أصلي ...). الدالة أو الحلقة
//  التي تحتوي شيئاً منها لا تُسرَّع (لا تُسرَّع جزئياً: النواة تبقى نقيّة).
// ============================================================================
#include "rin_interpreter.h"
#include "rin_accel_core.h"
#include "rin_rcjit.h"
#include <cstdlib>
#include <cstdio>
#include <map>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#if (defined(__unix__) || defined(__APPLE__)) && !defined(__ANDROID__)
#include <dlfcn.h>
#include <unistd.h>
#include <filesystem>   // الطبقة الأصلية للمضيف فقط (ليست على أندرويد: لا يلزم std::filesystem هناك)
#include <fstream>
#define RIN_ACCEL_HAS_NATIVE 1
#endif

namespace rin {

bool accelDefaultOn() {
    const char* e = std::getenv("RIN_ACCEL");
    if (!e) return true;
    std::string s(e);
    return !(s == "0" || s == "off" || s == "false" || s == "no"); // "native" يفعّل أيضاً (انظر buildNative)
}

namespace {

using accel::Ty;
using accel::Op;

constexpr int kKBase = 1 << 24;   // سجلات الثوابت الرمزية قبل التخطيط النهائي
constexpr int kFBase = 1 << 25;   // سجلات المتغيّرات الحرة الرمزية
constexpr int kMaxFns = 24;
constexpr size_t kMaxCode = 6000;
constexpr int kMaxExprDepth = 160;

struct Input {
    std::string name;
    Environment* env = nullptr;   // بيئة الحل (للدالة 0 في نواة حلقة: بيئة الدخول الحالية — تُعاد قراءتها عند كل دخول)
    bool fromEntryEnv = false;    // true: يُحلّ من بيئة الدخول الحالية
    Ty ty = Ty::Num;
    bool written = false;
    bool readByCallee = false;
    Environment* owner = nullptr; // مالك الاسم لحظة الترجمة (لفحص التداخل)
};

struct Dep { Environment* env; bool fromEntryEnv; std::string name; const FunctionStmt* decl; Environment* closure; };

struct Compiled {
    accel::Module mod;
    std::vector<Input> inputs;
    std::vector<Dep> deps;
    std::vector<Ty> argTy;
    Ty retTy = Ty::Num;
    EnvPtr closure;                              // بيئة الدالة الداخلة (للنواة الدالّية)
    std::vector<EnvPtr> keep;                    // يحفظ بيئات الحل حيّة (يمنع إعادة استعمال العناوين)
    std::shared_ptr<FunctionStmt> keepDecl;
    StmtPtr keepStmt;
    bool hasWritten = false, hasCalleeInputs = false;
    using NativeFn = int (*)(const double*, const double*, long, double*, double*);
    NativeFn native = nullptr; bool nativeTried = false;   // طبقة C الأصلية (RIN_ACCEL=native)
    std::shared_ptr<rcjit::Code> jit; bool jitTried = false;   // rc-jit: كود آلة مولَّد داخل العملية (الافتراضي حيث يُدعَم)
    uint64_t runs = 0, bails = 0;   // إن تخلّى دائماً تقريباً (مثلاً تكرار أعمق من الحدّ) يُعطَّل
};

struct Entry {
    int attempts = 0;
    bool never = false;
    std::vector<std::shared_ptr<Compiled>> variants;
};

} // namespace

struct AccelState {
    std::unordered_map<const FunctionStmt*, Entry> fns;
    std::unordered_map<const Stmt*, Entry> loops;
    accel::RunScratch scratch;
    std::vector<double> inVals, frame0;
    bool trace = std::getenv("RIN_ACCEL_TRACE") != nullptr;
    bool nativeMode = [] { const char* e = std::getenv("RIN_ACCEL"); return e && std::string(e) == "native"; }();
    uint64_t nativeRuns = 0, nativeBuilt = 0;
    uint64_t jitRuns = 0, jitBuilt = 0;
    uint64_t calls = 0, loopsRun = 0, bails = 0, compiled = 0, rejected = 0;
};

namespace {

// ---------------------------------------------------------------------------
// المُنزِّل: AST → accel::Module
// ---------------------------------------------------------------------------
struct Lower {
    Interpreter& I;
    Compiled& C;
    std::string why;   // سبب الرفض (للتتبّع)

    struct Sym { int reg; Ty ty; };
    struct LoopCtx { std::vector<int> breaks, conts; };
    struct Fn {
        accel::Func f;
        Environment* env = nullptr;
        bool entryEnv = false;     // البيئة هي بيئة الدخول (نواة حلقة)
        bool isEntry = false, loopKernel = false;
        std::vector<std::unordered_map<std::string, Sym>> scopes;
        std::unordered_map<std::string, Sym> freeSyms;   // اسم → سجل رمزي F
        std::map<std::pair<uint64_t, int>, int> kreg;    // (bits,ty) → سجل رمزي K
        int nextReg = 0, stableTop = 0, hw = 0;
        std::vector<std::pair<int, double>> kvals;       // سجل K → قيمة
        std::vector<std::pair<int, int>> fvals;          // (سجل F, فهرس مدخل)
        std::vector<LoopCtx> loops;
        bool retSet = false; Ty ret = Ty::Num;
        bool assumedRet = false, inProgress = false;
    };
    std::vector<std::unique_ptr<Fn>> fns;
    struct Key { const FunctionStmt* decl; Environment* closure; std::vector<Ty> args; bool operator<(const Key& o) const {
        if (decl != o.decl) return decl < o.decl; if (closure != o.closure) return closure < o.closure; return args < o.args; } };
    std::map<Key, int> index;
    std::vector<std::shared_ptr<FunctionStmt>> declKeep;

    Lower(Interpreter& i, Compiled& c) : I(i), C(c) {}

    bool fail(const std::string& s) { if (why.empty()) why = s; return false; }

    // ---- سجلات ----
    int newTemp(Fn& F, int n = 1) { int r = F.nextReg; F.nextReg += n; if (F.nextReg > F.hw) F.hw = F.nextReg; return r; }
    int emit(Fn& F, Op op, int d = 0, int a = 0, int b = 0) {
        accel::Ins in; in.op = op; in.d = d; in.a = a; in.b = b;
        F.f.code.push_back(in); return static_cast<int>(F.f.code.size()) - 1;
    }
    int here(Fn& F) { return static_cast<int>(F.f.code.size()); }
    void patch(Fn& F, int at, int target) { F.f.code[static_cast<size_t>(at)].d = target; }
    void patchAll(Fn& F, std::vector<int>& v, int target) { for (int at : v) patch(F, at, target); v.clear(); }

    int konst(Fn& F, double v, Ty t) {
        uint64_t bits; std::memcpy(&bits, &v, 8);
        auto key = std::make_pair(bits, static_cast<int>(t));
        auto it = F.kreg.find(key);
        if (it != F.kreg.end()) return it->second;
        int r = kKBase + static_cast<int>(F.kvals.size());
        F.kvals.push_back({r, v});
        F.kreg[key] = r; return r;
    }

    // ---- متغيّرات ----
    bool findLocal(Fn& F, const std::string& n, Sym& out) {
        for (size_t i = F.scopes.size(); i-- > 0;) { auto it = F.scopes[i].find(n); if (it != F.scopes[i].end()) { out = it->second; return true; } }
        return false;
    }
    int inputIndex(const std::string& name, Environment* env, bool entryEnv, Ty ty, Environment* owner) {
        for (size_t i = 0; i < C.inputs.size(); i++) {
            Input& in = C.inputs[i];
            if (in.owner && owner && in.owner == owner && in.name == name) return static_cast<int>(i);
        }
        Input in; in.name = name; in.env = env; in.fromEntryEnv = entryEnv; in.ty = ty; in.owner = owner;
        C.inputs.push_back(in); return static_cast<int>(C.inputs.size()) - 1;
    }
    // متغيّر حر: يقرأ نوعه الحالي من بيئة الحل.
    bool freeVar(Fn& F, const std::string& name, Sym& out) {
        auto it = F.freeSyms.find(name);
        if (it != F.freeSyms.end()) { out = it->second; return true; }
        std::string own;
        Environment* owner = F.env->findOwner(name, &own);
        Value* p = owner ? owner->lookup(own) : nullptr;
        if (!p) return fail("free variable `" + name + "` not found");
        Ty t;
        if (p->type == Value::Type::NUMBER) t = Ty::Num;
        else if (p->type == Value::Type::BOOL) t = Ty::Bool;
        else return fail("free variable `" + name + "` is not number/bool");
        int idx = inputIndex(name, F.env, F.entryEnv, t, owner);
        if (C.inputs[static_cast<size_t>(idx)].ty != t) return fail("free variable type conflict");
        if (!F.isEntry) { C.inputs[static_cast<size_t>(idx)].readByCallee = true; C.hasCalleeInputs = true; }
        int r = kFBase + static_cast<int>(F.fvals.size());
        F.fvals.push_back({r, idx});
        Sym s{r, t};
        F.freeSyms[name] = s; out = s; return true;
    }
    bool lookupVar(Fn& F, const std::string& n, Sym& out) { return findLocal(F, n, out) || freeVar(F, n, out); }

    static bool hasAssign(const Expr* e, int depth = 0) {
        if (!e || depth > 40) return true;
        switch (e->exprKind) {
        case ExprKind::Assign: return true;
        case ExprKind::Literal: case ExprKind::Variable: return false;
        case ExprKind::Binary: { auto* b = static_cast<const BinaryExpr*>(e); return hasAssign(b->left.get(), depth + 1) || hasAssign(b->right.get(), depth + 1); }
        case ExprKind::Logical: { auto* b = static_cast<const LogicalExpr*>(e); return hasAssign(b->left.get(), depth + 1) || hasAssign(b->right.get(), depth + 1); }
        case ExprKind::Unary: return hasAssign(static_cast<const UnaryExpr*>(e)->right.get(), depth + 1);
        case ExprKind::Conditional: { auto* c = static_cast<const ConditionalExpr*>(e);
            return hasAssign(c->condition.get(), depth + 1) || hasAssign(c->whenTrue.get(), depth + 1) || hasAssign(c->whenFalse.get(), depth + 1); }
        case ExprKind::Call: { for (auto& a : static_cast<const CallExpr*>(e)->args) if (hasAssign(a.get(), depth + 1)) return true; return false; }
        default: return true;
        }
    }

    struct V { int reg = -1; Ty ty = Ty::Num; };

    // نتيجة التعبير في سجل (قد يكون سجل متغيّر مباشرة). dst>=0: يُجبر وضع النتيجة فيه.
    bool expr(Fn& F, const ExprPtr& ep, V& out, int dst = -1, int depth = 0) {
        if (!ep) return fail("null expr");
        if (depth > kMaxExprDepth) return fail("expression too deep");
        if (F.f.code.size() > kMaxCode) return fail("function too large");
        const Expr* e = ep.get();
        auto place = [&](V v) -> bool { // يضمن dst
            if (dst >= 0 && v.reg != dst) emit(F, Op::MOV, dst, v.reg);
            out = v; if (dst >= 0) out.reg = dst; return true; };
        switch (e->exprKind) {
        case ExprKind::Literal: {
            auto* l = static_cast<const LiteralExpr*>(e);
            if (l->kind == LiteralExpr::Kind::NUMBER) return place({konst(F, l->number, Ty::Num), Ty::Num});
            if (l->kind == LiteralExpr::Kind::BOOL) return place({konst(F, l->boolean ? 1.0 : 0.0, Ty::Bool), Ty::Bool});
            return fail("string/nil literal");
        }
        case ExprKind::Variable: {
            Sym s; if (!lookupVar(F, static_cast<const VariableExpr*>(e)->name, s)) return false;
            return place({s.reg, s.ty});
        }
        case ExprKind::Assign: {
            auto* a = static_cast<const AssignExpr*>(e);
            Sym s;
            if (findLocal(F, a->name, s)) {
                const bool direct = a->value && (a->value->exprKind == ExprKind::Binary || a->value->exprKind == ExprKind::Unary);
                V v; if (!expr(F, a->value, v, direct ? s.reg : -1, depth + 1)) return false;
                if (v.ty != s.ty) return fail("assignment type change");
                if (v.reg != s.reg) emit(F, Op::MOV, s.reg, v.reg);
                return place({s.reg, s.ty});
            }
            if (!(F.isEntry && F.loopKernel)) return fail("assignment to outer variable in function kernel");
            if (!freeVar(F, a->name, s)) return false;
            const bool direct = a->value && (a->value->exprKind == ExprKind::Binary || a->value->exprKind == ExprKind::Unary);
            V v; if (!expr(F, a->value, v, direct ? s.reg : -1, depth + 1)) return false;
            if (v.ty != s.ty) return fail("assignment type change");
            if (v.reg != s.reg) emit(F, Op::MOV, s.reg, v.reg);
            for (auto& fv : F.fvals) if (fv.first == s.reg) { C.inputs[static_cast<size_t>(fv.second)].written = true; C.hasWritten = true; }
            return place({s.reg, s.ty});
        }
        case ExprKind::Unary: {
            auto* u = static_cast<const UnaryExpr*>(e);
            V r; if (!expr(F, u->right, r, -1, depth + 1)) return false;
            int d = dst >= 0 ? dst : newTemp(F);
            if (u->op == TokenType::MINUS) { if (r.ty != Ty::Num) return fail("neg of bool"); emit(F, Op::NEG, d, r.reg); out = {d, Ty::Num}; return true; }
            if (u->op == TokenType::BANG) { emit(F, Op::NOT, d, r.reg); out = {d, Ty::Bool}; return true; }
            return fail("unary op");
        }
        case ExprKind::Binary: {
            auto* b = static_cast<const BinaryExpr*>(e);
            Op op; bool cmp = false, eq = false;
            switch (b->op) {
            case TokenType::PLUS: op = Op::ADD; break;   case TokenType::MINUS: op = Op::SUB; break;
            case TokenType::STAR: op = Op::MUL; break;   case TokenType::SLASH: op = Op::DIV; break;
            case TokenType::PERCENT: op = Op::MOD; break;
            case TokenType::LESS: op = Op::LT; cmp = true; break;          case TokenType::LESS_EQUAL: op = Op::LE; cmp = true; break;
            case TokenType::GREATER: op = Op::GT; cmp = true; break;       case TokenType::GREATER_EQUAL: op = Op::GE; cmp = true; break;
            case TokenType::EQUAL_EQUAL: op = Op::EQ; eq = true; break;    case TokenType::BANG_EQUAL: op = Op::NE; eq = true; break;
            default: return fail("binary operator");
            }
            V l, r;
            if (!expr(F, b->left, l, -1, depth + 1)) return false;
            if (hasAssign(b->right.get()) && l.reg < kKBase) { // يحمي القيمة اليسرى من إسناد في اليمين
                int t = newTemp(F); emit(F, Op::MOV, t, l.reg); l.reg = t; }
            if (!expr(F, b->right, r, -1, depth + 1)) return false;
            if (eq) { if (l.ty != r.ty) return fail("== across types"); }
            else if (l.ty != Ty::Num || r.ty != Ty::Num) return fail("arithmetic/comparison on bool");
            int d = dst >= 0 ? dst : newTemp(F);
            emit(F, op, d, l.reg, r.reg);
            out = {d, (cmp || eq) ? Ty::Bool : Ty::Num}; return true;
        }
        case ExprKind::Logical: { // يعيد قيمة أحد الطرفين (مثل المفسّر): a or b → a إن صحيح وإلا b
            auto* lg = static_cast<const LogicalExpr*>(e);
            V l; if (!expr(F, lg->left, l, -1, depth + 1)) return false;
            int d = dst >= 0 ? dst : newTemp(F);
            if (l.reg != d) emit(F, Op::MOV, d, l.reg);
            int j = emit(F, lg->op == TokenType::OR ? Op::JT : Op::JF, 0, d);
            V r; if (!expr(F, lg->right, r, d, depth + 1)) return false;
            if (r.ty != l.ty) return fail("and/or across types");
            patch(F, j, here(F)); out = {d, l.ty}; return true;
        }
        case ExprKind::Conditional: {
            auto* c = static_cast<const ConditionalExpr*>(e);
            V cv; if (!expr(F, c->condition, cv, -1, depth + 1)) return false;
            int d = dst >= 0 ? dst : newTemp(F);
            int jf = emit(F, Op::JF, 0, cv.reg);
            V a; if (!expr(F, c->whenTrue, a, d, depth + 1)) return false;
            int jend = emit(F, Op::JMP);
            patch(F, jf, here(F));
            V bb; if (!expr(F, c->whenFalse, bb, d, depth + 1)) return false;
            if (a.ty != bb.ty) return fail("?: across types");
            patch(F, jend, here(F)); out = {d, a.ty}; return true;
        }
        case ExprKind::Call: return call(F, static_cast<const CallExpr*>(e), out, dst, depth);
        default: return fail("unsupported expression kind");
        }
    }

    bool call(Fn& F, const CallExpr* c, V& out, int dst, int depth) {
        const std::string& name = c->callee;
        if (name.find('.') != std::string::npos) return fail("dotted call");
        if (c->isPipelineNode) return fail("pipeline");
        struct M { const char* n; int argc; Op op; };
        static const M math[] = {{"abs",1,Op::ABS},{"sqrt",1,Op::SQRT},{"floor",1,Op::FLOOR},{"ceil",1,Op::CEIL},
                                 {"round",1,Op::ROUND},{"pow",2,Op::POW},{"min",-2,Op::MIN},{"max",-2,Op::MAX}};
        for (auto& m : math) {
            if (name != m.n) continue;
            if (!I.accelIsNative(name) || F.env->lookup(name)) return fail("math name shadowed");
            const size_t n = c->args.size();
            if (m.argc > 0 ? n != static_cast<size_t>(m.argc) : n < 2) return fail("math arity");
            std::vector<V> av(n);
            for (size_t i = 0; i < n; i++) { if (!expr(F, c->args[i], av[i], -1, depth + 1)) return false; if (av[i].ty != Ty::Num) return fail("math arg bool");
                if (i + 1 < n && hasAssign(c->args[i + 1].get()) && av[i].reg < kKBase) { int t = newTemp(F); emit(F, Op::MOV, t, av[i].reg); av[i].reg = t; } }
            int d = dst >= 0 ? dst : newTemp(F);
            if (n == 1) emit(F, m.op, d, av[0].reg);
            else { // min/max/pow: سلسلة يسار-إلى-يمين (extremumOf)
                emit(F, m.op, d, av[0].reg, av[1].reg);
                for (size_t i = 2; i < n; i++) emit(F, m.op, d, d, av[i].reg);
            }
            out = {d, Ty::Num}; return true;
        }
        static const std::unordered_set<std::string> bops = {"Addition", "Subtraction", "Multiplication", "Equal", "libraryImport", "libraryImportUrl"};
        if (bops.count(name) || I.accelIsNative(name) || I.accelIsClass(name)) return fail("native/class call `" + name + "`");
        Value* v = F.env->lookup(name);
        if (!v || v->type != Value::Type::FUNCTION || !v->function) return fail("callee `" + name + "` is not a function");
        std::shared_ptr<Callable> cal = v->function;
        FunctionStmt* decl = cal->declaration.get();
        if (!decl->returnType.empty()) return fail("typed function");
        for (auto& pt : decl->paramTypes) if (!pt.empty()) return fail("typed params");
        if (decl->params.size() != c->args.size()) return fail("arity mismatch");
        if (!cal->closure) return fail("no closure");
        if (decl->isStatic || !decl->access.empty()) return fail("method");
        // وسائط في نافذة متتالية
        const size_t n = c->args.size();
        int w = n ? newTemp(F, static_cast<int>(n)) : F.nextReg;
        std::vector<Ty> at(n);
        for (size_t i = 0; i < n; i++) { V a; if (!expr(F, c->args[i], a, w + static_cast<int>(i), depth + 1)) return false; at[i] = a.ty; }
        int fi = fnFor(cal, at);
        if (fi < 0) return false;
        C.deps.push_back({F.env, F.entryEnv, name, decl, cal->closure.get()});
        bool seen = false; for (auto& k : C.keep) if (k.get() == cal->closure.get()) seen = true; if (!seen) C.keep.push_back(cal->closure);
        int d = dst >= 0 ? dst : newTemp(F);
        emit(F, Op::CALL, d, fi, w);
        Fn& G = *fns[static_cast<size_t>(fi)];
        out = {d, G.ret}; // قد يكون مفترضاً (تكرار) — يُتحقَّق منه عند الانتهاء
        return true;
    }

    int fnFor(const std::shared_ptr<Callable>& cal, const std::vector<Ty>& at) {
        Key k{cal->declaration.get(), cal->closure.get(), at};
        auto it = index.find(k);
        if (it != index.end()) { Fn& G = *fns[static_cast<size_t>(it->second)]; if (G.inProgress && !G.retSet) G.assumedRet = true; return it->second; }
        if (static_cast<int>(fns.size()) >= kMaxFns) { fail("too many functions"); return -1; }
        auto F = std::make_unique<Fn>();
        F->f.name = cal->declaration->name; F->f.nparams = static_cast<int>(cal->declaration->params.size());
        F->env = cal->closure.get(); F->entryEnv = false;
        F->scopes.emplace_back();
        for (size_t i = 0; i < at.size(); i++) F->scopes.back()[cal->declaration->params[i]] = {static_cast<int>(i), at[i]};
        F->nextReg = F->stableTop = F->hw = F->f.nparams;
        int idx = static_cast<int>(fns.size());
        fns.push_back(std::move(F));
        index[k] = idx;
        declKeep.push_back(cal->declaration);
        if (!lowerBody(idx, cal->declaration.get())) return -1;   // تنزيل فوري (يعرف نوع الإرجاع قبل استعماله)
        return idx;
    }
    bool lowerBody(int idx, const FunctionStmt* decl) {
        Fn& F = *fns[static_cast<size_t>(idx)];
        F.inProgress = true;
        for (auto& st : decl->body->statements) if (!stmt(F, st)) return false;
        emit(F, Op::BAIL); // نهاية الدالة بلا return ⇒ تخلَّ (المفسّر يعيد nil بنفسه)
        F.inProgress = false;
        if (!F.retSet) return fail("function `" + F.f.name + "` has no return");
        return true;
    }

    // ---- شروط: قفز إن كان الشرط خاطئاً (يدمج المقارنات) ----
    bool condFalse(Fn& F, const ExprPtr& cond, std::vector<int>& falseJ) {
        if (cond && cond->exprKind == ExprKind::Binary) {
            auto* b = static_cast<const BinaryExpr*>(cond.get());
            Op jop = Op::BAIL; bool ok = true;
            switch (b->op) {
            case TokenType::LESS: jop = Op::JNLT; break;       case TokenType::LESS_EQUAL: jop = Op::JNLE; break;
            case TokenType::GREATER: jop = Op::JNGT; break;    case TokenType::GREATER_EQUAL: jop = Op::JNGE; break;
            case TokenType::EQUAL_EQUAL: jop = Op::JNE; break; case TokenType::BANG_EQUAL: jop = Op::JEQ; break;
            default: ok = false;
            }
            if (ok) {
                V l, r;
                if (!expr(F, b->left, l)) return false;
                if (hasAssign(b->right.get()) && l.reg < kKBase) { int t = newTemp(F); emit(F, Op::MOV, t, l.reg); l.reg = t; }
                if (!expr(F, b->right, r)) return false;
                const bool eq = b->op == TokenType::EQUAL_EQUAL || b->op == TokenType::BANG_EQUAL;
                if (eq) { if (l.ty != r.ty) return fail("== across types"); }
                else if (l.ty != Ty::Num || r.ty != Ty::Num) return fail("comparison on bool");
                falseJ.push_back(emit(F, jop, 0, l.reg, r.reg)); return true;
            }
        }
        V v; if (!expr(F, cond, v)) return false;
        falseJ.push_back(emit(F, Op::JF, 0, v.reg)); return true;
    }

    // ---- عبارات ----
    void beginScope(Fn& F) { F.scopes.emplace_back(); }
    void endScope(Fn& F, int topBefore) { F.scopes.pop_back(); F.stableTop = topBefore; F.nextReg = topBefore; }

    bool stmt(Fn& F, const StmtPtr& sp, int depth = 0) {
        if (!sp) return true;
        if (depth > 80) return fail("nesting too deep");
        if (F.f.code.size() > kMaxCode) return fail("function too large");
        const Stmt* s = sp.get();
        switch (s->stmtKind) {
        case StmtKind::ExpressionStmt: {
            auto* es = static_cast<const ExpressionStmt*>(s);
            V v; if (!expr(F, es->expr, v)) return false;
            F.nextReg = F.stableTop; return true;
        }
        case StmtKind::LetStmt: {
            auto* l = static_cast<const LetStmt*>(s);
            if (!l->initializer || l->elseBlock || l->ttl || !l->typeName.empty()) return fail("let form");
            int r = F.stableTop; F.stableTop++; F.nextReg = F.stableTop; if (F.nextReg > F.hw) F.hw = F.nextReg;
            V v; if (!expr(F, l->initializer, v, r)) return false;
            F.scopes.back()[l->name] = {r, v.ty};
            F.nextReg = F.stableTop; return true;
        }
        case StmtKind::BlockStmt: {
            int top = F.stableTop; beginScope(F);
            for (auto& st : static_cast<const BlockStmt*>(s)->statements) if (!stmt(F, st, depth + 1)) return false;
            endScope(F, top); return true;
        }
        case StmtKind::IfStmt: {
            auto* i = static_cast<const IfStmt*>(s);
            return branch(F, i->condition, i->thenBranch, i->elseBranch, depth);
        }
        case StmtKind::PlusConditionStmt: {
            auto* i = static_cast<const PlusConditionStmt*>(s);
            return branch(F, i->condition, i->trueBranch, i->falseBranch, depth);
        }
        case StmtKind::WhileStmt: {
            auto* w = static_cast<const WhileStmt*>(s);
            std::vector<int> falseJ;
            int top = here(F);
            if (!condFalse(F, w->condition, falseJ)) return false;
            F.nextReg = F.stableTop;
            F.loops.emplace_back();
            if (!stmt(F, w->body, depth + 1)) return false;
            LoopCtx lc = std::move(F.loops.back()); F.loops.pop_back();
            patchAll(F, lc.conts, top);
            emit(F, Op::JMP, top);
            int done = here(F);
            patchAll(F, falseJ, done);
            if (w->doneBlock && !stmt(F, w->doneBlock, depth + 1)) return false;
            patchAll(F, lc.breaks, here(F));
            return true;
        }
        case StmtKind::ForStmt: {
            auto* f = static_cast<const ForStmt*>(s);
            int top0 = F.stableTop; beginScope(F);
            if (f->initializer && !stmt(F, f->initializer, depth + 1)) return false;
            std::vector<int> falseJ;
            int top = here(F);
            if (f->condition && !condFalse(F, f->condition, falseJ)) return false;
            F.nextReg = F.stableTop;
            F.loops.emplace_back();
            if (!stmt(F, f->body, depth + 1)) return false;
            LoopCtx lc = std::move(F.loops.back()); F.loops.pop_back();
            patchAll(F, lc.conts, here(F));
            if (f->increment) { V v; if (!expr(F, f->increment, v)) return false; F.nextReg = F.stableTop; }
            emit(F, Op::JMP, top);
            patchAll(F, falseJ, here(F));
            if (f->doneBlock && !stmt(F, f->doneBlock, depth + 1)) return false;
            patchAll(F, lc.breaks, here(F));
            endScope(F, top0); return true;
        }
        case StmtKind::BreakStmt:
            if (F.loops.empty()) return fail("break outside loop");
            F.loops.back().breaks.push_back(emit(F, Op::JMP)); return true;
        case StmtKind::ContinueStmt:
            if (F.loops.empty()) return fail("continue outside loop");
            F.loops.back().conts.push_back(emit(F, Op::JMP)); return true;
        case StmtKind::ReturnStmt: {
            if (F.loopKernel && F.isEntry) return fail("return inside loop kernel");
            auto* r = static_cast<const ReturnStmt*>(s);
            if (!r->value) return fail("bare return");
            V v; if (!expr(F, r->value, v)) return false;
            if (F.retSet && F.ret != v.ty) return fail("return type differs");
            F.retSet = true; F.ret = v.ty;
            emit(F, Op::RET, 0, v.reg); F.nextReg = F.stableTop; return true;
        }
        default: return fail("unsupported statement kind");
        }
    }
    bool branch(Fn& F, const ExprPtr& cond, const StmtPtr& thenB, const StmtPtr& elseB, int depth) {
        std::vector<int> falseJ;
        if (!condFalse(F, cond, falseJ)) return false;
        F.nextReg = F.stableTop;
        if (!stmt(F, thenB, depth + 1)) return false;
        if (elseB) {
            int jend = emit(F, Op::JMP);
            patchAll(F, falseJ, here(F));
            if (!stmt(F, elseB, depth + 1)) return false;
            patch(F, jend, here(F));
        } else patchAll(F, falseJ, here(F));
        return true;
    }

    // ---- التخطيط النهائي: [محلية][ثوابت][حرّة] ----
    bool finish(Fn& F) {
        const int nLoc = F.hw, nK = static_cast<int>(F.kvals.size()), nF = static_cast<int>(F.fvals.size());
        auto map = [&](int r) { return r >= kFBase ? nLoc + nK + (r - kFBase) : (r >= kKBase ? nLoc + (r - kKBase) : r); };
        for (auto& in : F.f.code) {
            switch (in.op) {
            case Op::MOV: case Op::NEG: case Op::NOT: case Op::ABS: case Op::SQRT: case Op::FLOOR: case Op::CEIL: case Op::ROUND:
                in.d = map(in.d); in.a = map(in.a); break;
            case Op::ADD: case Op::SUB: case Op::MUL: case Op::DIV: case Op::MOD: case Op::LT: case Op::LE: case Op::GT: case Op::GE:
            case Op::EQ: case Op::NE: case Op::POW: case Op::MIN: case Op::MAX:
                in.d = map(in.d); in.a = map(in.a); in.b = map(in.b); break;
            case Op::JT: case Op::JF: in.a = map(in.a); break;
            case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
            case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: in.a = map(in.a); in.b = map(in.b); break;
            case Op::CALL: in.d = map(in.d); break;
            case Op::RET: in.a = map(in.a); break;
            default: break;
            }
        }
        for (auto& k : F.kvals) F.f.consts.push_back({map(k.first), k.second});
        for (auto& f : F.fvals) F.f.freeIn.push_back({map(f.first), f.second});
        F.f.nregs = nLoc + nK + nF;
        if (F.f.nregs < 1) F.f.nregs = 1;
        F.f.regTy.assign(static_cast<size_t>(F.f.nregs), Ty::Num);
        F.f.retTy = F.ret;
        return true;
    }
    void remapOutputs(Fn& F) { // (فهرس مدخل، سجل رمزي F) → سجل نهائي
        const int nLoc = F.hw, nK = static_cast<int>(F.kvals.size());
        for (auto& f : F.fvals) {
            if (!C.inputs[static_cast<size_t>(f.second)].written) continue;
            C.mod.outputs.push_back({f.second, nLoc + nK + (f.first - kFBase)});
        }
    }
};

// تحميل/تفعيل: يبني Compiled من دالة (هدف نداء) أو من حلقة.
std::shared_ptr<Compiled> compileFunction(Interpreter& I, const std::shared_ptr<Callable>& cal, const std::vector<Ty>& argTy, std::string& why) {
    auto C = std::make_shared<Compiled>();
    Lower L(I, *C);
    C->argTy = argTy; C->closure = cal->closure; C->keepDecl = cal->declaration;
    C->keep.push_back(cal->closure);
    auto root = std::make_unique<Lower::Fn>();
    root->f.name = cal->declaration->name; root->f.nparams = static_cast<int>(cal->declaration->params.size());
    root->env = cal->closure.get(); root->isEntry = true;
    root->scopes.emplace_back();
    for (size_t i = 0; i < argTy.size(); i++) root->scopes.back()[cal->declaration->params[i]] = {static_cast<int>(i), argTy[i]};
    root->nextReg = root->stableTop = root->hw = root->f.nparams;
    L.fns.push_back(std::move(root));
    L.index[{cal->declaration.get(), cal->closure.get(), argTy}] = 0;
    if (!L.lowerBody(0, cal->declaration.get())) { why = L.why; return nullptr; }
    for (size_t i = 0; i < L.fns.size(); i++) {
        auto& F = *L.fns[i];
        if (!F.retSet) { why = "function `" + F.f.name + "` has no return"; return nullptr; }
        if (F.assumedRet && F.ret != Ty::Num) { why = "recursive return type assumption failed"; return nullptr; }
        L.finish(F);
    }
    C->retTy = L.fns[0]->ret;
    for (auto& F : L.fns) C->mod.fns.push_back(std::move(F->f));
    C->mod.nInputs = static_cast<int>(C->inputs.size());
    C->keepDecl = cal->declaration;
    std::string err;
    if (!accel::verify(C->mod, &err)) { why = "verify: " + err; return nullptr; }
    return C;
}

std::shared_ptr<Compiled> compileLoop(Interpreter& I, const StmtPtr& loop, const EnvPtr& env, std::string& why) {
    auto C = std::make_shared<Compiled>();
    Lower L(I, *C);
    C->keepStmt = loop; C->keep.push_back(env);
    auto root = std::make_unique<Lower::Fn>();
    root->f.name = "<loop>"; root->f.nparams = 0;
    root->env = env.get(); root->entryEnv = true; root->isEntry = true; root->loopKernel = true;
    root->scopes.emplace_back();
    L.fns.push_back(std::move(root));
    auto& F0 = *L.fns[0];
    if (!L.stmt(F0, loop)) { why = L.why; return nullptr; }
    int zero = L.konst(F0, 0.0, Ty::Num);
    L.emit(F0, Op::RET, 0, zero);
    for (size_t i = 0; i < L.fns.size(); i++) {
        auto& F = *L.fns[i];
        if (i > 0) {
            if (!F.retSet) { why = "function `" + F.f.name + "` has no return"; return nullptr; }
            if (F.assumedRet && F.ret != Ty::Num) { why = "recursive return type assumption failed"; return nullptr; }
        }
        L.finish(F);
    }
    L.remapOutputs(F0);
    C->mod.nInputs = static_cast<int>(C->inputs.size());
    if (C->hasWritten && C->hasCalleeInputs) {
        for (auto& in : C->inputs) if (in.written && in.readByCallee) { why = "callee reads a variable the loop writes"; return nullptr; }
    }
    if (!C->hasWritten) { why = "loop writes no outer variable (nothing observable)"; return nullptr; }
    for (auto& F : L.fns) C->mod.fns.push_back(std::move(F->f));
    std::string err;
    if (!accel::verify(C->mod, &err)) { why = "verify: " + err; return nullptr; }
    return C;
}

} // namespace

// ---------------------------------------------------------------------------
// التفعيل داخل المفسّر
// ---------------------------------------------------------------------------
namespace {

bool isContainerEnv(Interpreter&, const std::unordered_map<std::string, EnvPtr>& containers, Environment* e) {
    for (auto& kv : containers) if (kv.second.get() == e) return true;
    return false;
}

} // namespace

// ---------------------------------------------------------------------------
// rc-jit: يولّد كود آلة من نفس النواة (rin_rcjit.cpp). مطابق بتّياً لـ accel::run (اختبار تفاضلي: test_rcjit).
// يُعطَّل بـ RC_JIT=0 أو RIN_ACCEL=native (حيث تتولّى طبقة C ذلك). أي فشل ⇒ يبقى المنفِّذ الداخلي.
// ---------------------------------------------------------------------------
static void buildJit(Compiled& C, AccelState& A) {
    C.jitTried = true;
    if (A.nativeMode || !rcjit::supported()) return;
    std::string why;
    C.jit = rcjit::compile(C.mod, &why);
    if (C.jit) A.jitBuilt++;
    else if (A.trace) std::fprintf(stderr, "[accel] rc-jit unavailable: %s\n", why.c_str());
}

// ---------------------------------------------------------------------------
// الطبقة الأصلية (مضيف فقط: لينكس/ماك — ليست على أندرويد): تولّد C من نفس النواة (emitC)، تترجمه بمترجم
// النظام (cc) إلى مكتبة مشتركة، وتحمّلها. كاش بالتجزئة: لا تُعاد الترجمة بين التشغيلات. أي فشل ⇒ يبقى المنفِّذ الداخلي.
// ---------------------------------------------------------------------------
static void buildNative(Compiled& C, AccelState& A) {
    C.nativeTried = true;
#ifdef RIN_ACCEL_HAS_NATIVE
    namespace fs = std::filesystem;
    try {
        const std::string src = accel::emitC(C.mod, "rk");
        const char* ccE = std::getenv("CC");
        const std::string cc = ccE && *ccE ? ccE : "cc";
        const std::string flags = "-O3 -shared -fPIC -ffp-contract=off -w";   // -O3: أسرع بـ4.5× من -O2 على حلقات % (قياس)
        uint64_t h = 1469598103934665603ULL;
        for (unsigned char ch : src + "|" + cc + "|" + flags) { h ^= ch; h *= 1099511628211ULL; }
        fs::path dir;
        if (const char* d = std::getenv("RIN_ACCEL_CACHE")) dir = d;
        else if (const char* home = std::getenv("HOME")) dir = fs::path(home) / ".cache" / "rin" / "accel";
        else dir = fs::temp_directory_path() / ("rin-accel-" + std::to_string(static_cast<long>(getuid())));
        fs::create_directories(dir);
        char hb[32]; std::snprintf(hb, sizeof hb, "%016llx", (unsigned long long)h);
        fs::path so = dir / (std::string(hb) + ".so");
        if (!fs::exists(so)) {
            fs::path c = dir / (std::string(hb) + ".c"), tmp = dir / (std::string(hb) + ".tmp" + std::to_string(static_cast<long>(getpid())));
            { std::ofstream f(c, std::ios::binary); f << src; }
            std::string cmd = cc + " " + flags + " -o '" + tmp.string() + "' '" + c.string() + "' -lm 2>/dev/null";
            if (std::system(cmd.c_str()) != 0 || !fs::exists(tmp)) { std::error_code ec; fs::remove(tmp, ec); if (A.trace) std::fprintf(stderr, "[accel] native build failed (cc=%s)\n", cc.c_str()); return; }
            fs::rename(tmp, so);
        }
        void* hnd = dlopen(so.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!hnd) return;
        void* sym = dlsym(hnd, "rk_entry");
        if (!sym) return;
        C.native = reinterpret_cast<Compiled::NativeFn>(sym);
        A.nativeBuilt++;
        if (A.trace) std::fprintf(stderr, "[accel] native kernel ready: %s\n", so.c_str());
    } catch (...) { /* يبقى المنفِّذ الداخلي */ }
#else
    (void)A;
#endif
}

bool Interpreter::accelCall(const std::shared_ptr<Callable>& fn, std::vector<Value>& args, Value& out) {
    if (!accelOn_ || liveActive_ || execBudget_ != 0) return false;
    FunctionStmt* decl = fn->declaration.get();
    if (!decl || !decl->body || args.size() != decl->params.size() || !fn->closure) return false;
    if (!decl->returnType.empty() || decl->isStatic || !decl->access.empty()) return false;
    for (auto& pt : decl->paramTypes) if (!pt.empty()) return false;
    const long limit = static_cast<long>(maxCallDepth_) - static_cast<long>(callDepth);
    if (limit < 1) return false;
    std::vector<Ty> argTy(args.size());
    double a[16];
    if (args.size() > 16) return false;
    for (size_t i = 0; i < args.size(); i++) {
        if (args[i].type == Value::Type::NUMBER) { argTy[i] = Ty::Num; a[i] = args[i].number; }
        else if (args[i].type == Value::Type::BOOL) { argTy[i] = Ty::Bool; a[i] = args[i].boolean ? 1.0 : 0.0; }
        else return false;
    }
    if (!accel_) accel_ = std::make_shared<AccelState>();
    AccelState& A = *accel_;
    if (A.fns.size() > 4000) A.fns.clear();
    Entry& E = A.fns[decl];
    if (E.never) return false;

    auto validate = [&](Compiled& C) -> bool {
        if (C.closure.get() != fn->closure.get() || C.argTy != argTy) return false;
        for (auto& d : C.deps) {
            Environment* env = d.env;
            Value* v = env->lookup(d.name);
            if (!v || v->type != Value::Type::FUNCTION || !v->function) return false;
            if (v->function->declaration.get() != d.decl || v->function->closure.get() != d.closure) return false;
        }
        A.inVals.assign(static_cast<size_t>(C.mod.nInputs), 0.0);
        for (size_t i = 0; i < C.inputs.size(); i++) {
            Input& in = C.inputs[i];
            std::string own; Environment* o = in.env->findOwner(in.name, &own);
            Value* p = o ? o->lookup(own) : nullptr;
            if (!p) return false;
            if (in.ty == Ty::Num) { if (p->type != Value::Type::NUMBER) return false; A.inVals[i] = p->number; }
            else { if (p->type != Value::Type::BOOL) return false; A.inVals[i] = p->boolean ? 1.0 : 0.0; }
        }
        return true;
    };

    std::shared_ptr<Compiled> use;
    for (auto& v : E.variants) if (validate(*v)) { use = v; break; }
    if (!use) {
        if (E.attempts >= 4) { if (E.variants.empty()) E.never = true; return false; }
        E.attempts++;
        std::string why;
        auto C = compileFunction(*this, fn, argTy, why);
        if (!C) {
            A.rejected++;
            if (A.trace) std::fprintf(stderr, "[accel] reject fn `%s`: %s\n", decl->name.c_str(), why.c_str());
            if (E.variants.empty() && E.attempts >= 2) E.never = true;
            return false;
        }
        A.compiled++;
        if (A.trace) std::fprintf(stderr, "[accel] compiled fn `%s` (%zu fn, %d inputs)\n", decl->name.c_str(), C->mod.fns.size(), C->mod.nInputs);
        if (E.variants.size() >= 4) E.variants.erase(E.variants.begin());
        E.variants.push_back(C);
        if (!validate(*C)) return false;
        use = C;
    }
    double ret = 0;
    if (A.nativeMode && !use->nativeTried) buildNative(*use, A);
    if (!use->native && !use->jitTried) buildJit(*use, A);
    bool ok;
    if (use->native) { ok = use->native(a, A.inVals.data(), limit, &ret, nullptr) != 0; if (ok) A.nativeRuns++; }
    else if (use->jit) { ok = use->jit->entry(a, A.inVals.data(), limit, &ret, nullptr) != 0; if (ok) A.jitRuns++; }
    else ok = accel::run(use->mod, a, static_cast<int>(args.size()), A.inVals.data(), limit, &ret, nullptr, A.scratch);
    if (!ok) {
        A.bails++; use->bails++;
        if (A.trace) std::fprintf(stderr, "[accel] bail fn `%s` (fallback to interpreter)\n", decl->name.c_str());
        if (use->bails >= 16 && use->bails > 4 * use->runs) { E.variants.clear(); E.never = true; }
        return false;
    }
    use->runs++; A.calls++;
    out = use->retTy == Ty::Bool ? Value::boolean_(ret != 0) : Value::num(ret);
    return true;
}

bool Interpreter::accelLoop(const StmtPtr& loop, const EnvPtr& env) {
    if (!accelOn_ || liveActive_ || execBudget_ != 0 || !env) return false;
    if (!accel_) accel_ = std::make_shared<AccelState>();
    AccelState& A = *accel_;
    if (A.loops.size() > 4000) A.loops.clear();
    Entry& E = A.loops[loop.get()];
    if (E.never) return false;

    auto validate = [&](Compiled& C) -> bool {
        for (auto& d : C.deps) {
            Value* v = (d.fromEntryEnv ? env.get() : d.env)->lookup(d.name);
            if (!v || v->type != Value::Type::FUNCTION || !v->function) return false;
            if (v->function->declaration.get() != d.decl || v->function->closure.get() != d.closure) return false;
        }
        A.inVals.assign(static_cast<size_t>(C.mod.nInputs), 0.0);
        for (size_t i = 0; i < C.inputs.size(); i++) {
            Input& in = C.inputs[i];
            Environment* e = in.fromEntryEnv ? env.get() : in.env;
            std::string own; Environment* o = e->findOwner(in.name, &own);
            Value* p = o ? o->lookup(own) : nullptr;
            if (!p) return false;
            if (in.ty == Ty::Num) { if (p->type != Value::Type::NUMBER) return false; A.inVals[i] = p->number; }
            else { if (p->type != Value::Type::BOOL) return false; A.inVals[i] = p->boolean ? 1.0 : 0.0; }
            if (in.written && isContainerEnv(*this, containers, o)) return false; // الحاويات: كتابة state-aware فلا تُسرَّع
        }
        if (C.hasWritten && C.hasCalleeInputs) { // لا تداخل بين متغيّر مكتوب وآخر تقرؤه دالة مستدعاة
            for (auto& w : C.inputs) if (w.written) { std::string own; Environment* wo = (w.fromEntryEnv ? env.get() : w.env)->findOwner(w.name, &own);
                for (auto& r : C.inputs) if (r.readByCallee) { std::string o2; Environment* ro = (r.fromEntryEnv ? env.get() : r.env)->findOwner(r.name, &o2);
                    if (ro == wo && o2 == own) return false; } }
        }
        return true;
    };

    std::shared_ptr<Compiled> use;
    for (auto& v : E.variants) if (validate(*v)) { use = v; break; }
    if (!use) {
        if (E.attempts >= 4) { if (E.variants.empty()) E.never = true; return false; }
        E.attempts++;
        std::string why;
        auto C = compileLoop(*this, loop, env, why);
        if (!C) {
            A.rejected++;
            if (A.trace) std::fprintf(stderr, "[accel] reject loop @line %d: %s\n", loop->line, why.c_str());
            if (E.variants.empty() && E.attempts >= 2) E.never = true;
            return false;
        }
        A.compiled++;
        if (A.trace) std::fprintf(stderr, "[accel] compiled loop @line %d (%d inputs)\n", loop->line, C->mod.nInputs);
        if (E.variants.size() >= 4) E.variants.erase(E.variants.begin());
        E.variants.push_back(C);
        if (!validate(*C)) return false;
        use = C;
    }
    const long limit = static_cast<long>(maxCallDepth_) - static_cast<long>(callDepth);
    double ret = 0;
    if (A.nativeMode && !use->nativeTried) buildNative(*use, A);
    if (!use->native && !use->jitTried) buildJit(*use, A);
    A.frame0.assign(static_cast<size_t>(use->mod.fns[0].nregs) + use->mod.outputs.size(), 0.0);
    bool ok;
    const bool viaJit = !use->native && use->jit != nullptr;
    const bool viaNative = use->native != nullptr || viaJit;   // نفس تخطيط المخرجات: outv[k] بترتيب Module::outputs
    if (use->native) { ok = use->native(nullptr, A.inVals.data(), limit, &ret, A.frame0.data()) != 0; if (ok) A.nativeRuns++; }
    else if (viaJit) { ok = use->jit->entry(nullptr, A.inVals.data(), limit, &ret, A.frame0.data()) != 0; if (ok) A.jitRuns++; }
    else ok = accel::run(use->mod, nullptr, 0, A.inVals.data(), limit, &ret, A.frame0.data(), A.scratch);
    if (!ok) {
        A.bails++; use->bails++;
        if (A.trace) std::fprintf(stderr, "[accel] bail loop @line %d (fallback to interpreter)\n", loop->line);
        if (use->bails >= 16 && use->bails > 4 * use->runs) { E.variants.clear(); E.never = true; }
        return false;
    }
    use->runs++; A.loopsRun++;
    if (A.trace) std::fprintf(stderr, "[accel] loop ran via %s\n", viaJit ? "rc-jit" : (viaNative ? "native" : "vm"));
    for (size_t oi = 0; oi < use->mod.outputs.size(); oi++) {
        auto& o = use->mod.outputs[oi];
        Input& in = use->inputs[static_cast<size_t>(o.first)];
        Environment* e = in.fromEntryEnv ? env.get() : in.env;
        std::string own; Environment* owner = e->findOwner(in.name, &own);
        if (!owner) continue; // لا يحدث: تحقّق في validate
        Value* p = owner->lookup(own);
        if (!p) continue;
        const double r = viaNative ? A.frame0[oi] : A.frame0[static_cast<size_t>(o.second)];
        if (in.ty == Ty::Bool) { p->type = Value::Type::BOOL; p->boolean = r != 0; }
        else { p->type = Value::Type::NUMBER; p->number = r; }
    }
    return true;
}

std::string Interpreter::accelReport() const {
    if (!accel_) return "accel: idle (no kernels)";
    const AccelState& A = *accel_;
    char b[280];
    std::snprintf(b, sizeof b, "accel: compiled=%llu rejected=%llu fn-calls=%llu loops=%llu bails=%llu native=%llu/%llu rc-jit=%llu/%llu",
                  (unsigned long long)A.compiled, (unsigned long long)A.rejected, (unsigned long long)A.calls,
                  (unsigned long long)A.loopsRun, (unsigned long long)A.bails, (unsigned long long)A.nativeRuns, (unsigned long long)A.nativeBuilt,
                  (unsigned long long)A.jitRuns, (unsigned long long)A.jitBuilt);
    return b;
}

} // namespace rin
