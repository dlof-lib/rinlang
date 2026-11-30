// ============================================================================
//  rinc_accel.inc — محوِّل rinc لـ«محرك التسريع» (يُضمَّن داخل rinc.cpp قبل CodeGen)
// ============================================================================
//  يحوّل دوال Rin العددية النقيّة (بنفس قواعد rin_accel.cpp في المفسّر) إلى نوى C أصلية
//  بمتغيّرات double عبر النواة المشتركة rin_accel_core.h (emitC). الدالة الديناميكية الأصلية
//  rf_NAME تبقى كما هي: النواة تُجرَّب أولاً (عندما تكون كل الوسائط أرقاماً) وعند BAIL
//  (قسمة على صفر، sqrt سالب، عمق نداء > الحدّ، نهاية دالة بلا return) تُنفَّذ الدالة الديناميكية
//  فتظهر الأخطاء والنتائج كما كانت بالضبط. rinc ليس أساس هذا المحرك: المفسّر في RinStudio هو
//  الأساس، وهذا الملف يعطي rinc نفس الدلالات عبر نفس النواة.
//  ملاحظة: قصداً لا متغيّرات حرّة هنا (كل متغيّرات المستوى الأعلى تُعرَّف داخل main في C المولَّد).
// ============================================================================
#include "rin_accel_core.h"
#include <map>

namespace rinacc {

using rin::accel::Ty;
using rin::accel::Op;

struct Result { rin::accel::Module mod; Ty ret = Ty::Num; bool ok = false; std::string why; };

class Lower {
public:
    explicit Lower(const std::vector<std::shared_ptr<FunctionStmt>>& fns) {
        for (auto& f : fns) byName[f->name] = f;
    }
    Result run(const std::shared_ptr<FunctionStmt>& root) {
        Result r;
        int idx = fnFor(root);
        if (idx < 0 || !why.empty()) { r.why = why.empty() ? "lowering failed" : why; return r; }
        // الدالة 0 يجب أن تكون الجذر: fnFor للجذر يُنشأ أولاً فيحصل على الفهرس 0
        for (auto& F : fs) {
            if (F->assumed && F->ret != Ty::Num) { r.why = "recursive return type assumption failed"; return r; }
            finish(*F);
        }
        for (auto& F : fs) r.mod.fns.push_back(std::move(F->f));
        r.mod.nInputs = 0;
        r.ret = r.mod.fns[0].retTy;
        std::string err;
        if (!rin::accel::verify(r.mod, &err)) { r.why = "verify: " + err; return r; }
        r.ok = true; return r;
    }
private:
    static constexpr int KB = 1 << 24;
    struct Sym { int reg; Ty ty; };
    struct LoopCtx { std::vector<int> br, co; };
    struct Fn {
        rin::accel::Func f;
        std::vector<std::map<std::string, Sym>> scopes;
        std::map<std::pair<uint64_t, int>, int> kreg; std::vector<double> kvals;
        int next = 0, stable = 0, hw = 0;
        std::vector<LoopCtx> loops;
        bool retSet = false, assumed = false, inProg = false; Ty ret = Ty::Num;
    };
    std::map<std::string, std::shared_ptr<FunctionStmt>> byName;
    std::map<std::string, int> idxOf;
    std::vector<std::unique_ptr<Fn>> fs;
    std::string why;
    struct V { int reg = -1; Ty ty = Ty::Num; };

    bool fail(const std::string& s) { if (why.empty()) why = s; return false; }
    int tmp(Fn& F, int n = 1) { int r = F.next; F.next += n; if (F.next > F.hw) F.hw = F.next; return r; }
    int emit(Fn& F, Op op, int d = 0, int a = 0, int b = 0) { rin::accel::Ins i; i.op = op; i.d = d; i.a = a; i.b = b; F.f.code.push_back(i); return (int)F.f.code.size() - 1; }
    int here(Fn& F) { return (int)F.f.code.size(); }
    void patch(Fn& F, int at, int t) { F.f.code[at].d = t; }
    void patchAll(Fn& F, std::vector<int>& v, int t) { for (int a : v) patch(F, a, t); v.clear(); }
    int konst(Fn& F, double v, Ty t) {
        uint64_t bits; std::memcpy(&bits, &v, 8);
        auto key = std::make_pair(bits, (int)t); auto it = F.kreg.find(key);
        if (it != F.kreg.end()) return it->second;
        int r = KB + (int)F.kvals.size(); F.kvals.push_back(v); F.kreg[key] = r; return r;
    }
    bool local(Fn& F, const std::string& n, Sym& o) {
        for (size_t i = F.scopes.size(); i-- > 0;) { auto it = F.scopes[i].find(n); if (it != F.scopes[i].end()) { o = it->second; return true; } }
        return false;
    }
    static bool hasAssign(const Expr* e, int d = 0) {
        if (!e || d > 40) return true;
        if (dynamic_cast<const NumberExpr*>(e) || dynamic_cast<const BoolExpr*>(e) || dynamic_cast<const VarExpr*>(e)) return false;
        if (dynamic_cast<const AssignExpr*>(e)) return true;
        if (auto b = dynamic_cast<const BinaryExpr*>(e)) return hasAssign(b->left.get(), d + 1) || hasAssign(b->right.get(), d + 1);
        if (auto b = dynamic_cast<const LogicalExpr*>(e)) return hasAssign(b->left.get(), d + 1) || hasAssign(b->right.get(), d + 1);
        if (auto u = dynamic_cast<const UnaryExpr*>(e)) return hasAssign(u->right.get(), d + 1);
        if (auto c = dynamic_cast<const CallExpr*>(e)) { for (auto& a : c->args) if (hasAssign(a.get(), d + 1)) return true; return false; }
        return true;
    }

    int fnFor(const std::shared_ptr<FunctionStmt>& fn) {
        auto it = idxOf.find(fn->name);
        if (it != idxOf.end()) { Fn& G = *fs[it->second]; if (G.inProg && !G.retSet) G.assumed = true; return it->second; }
        if (fs.size() >= 24) { fail("too many functions"); return -1; }
        auto F = std::make_unique<Fn>();
        F->f.name = fn->name; F->f.nparams = (int)fn->params.size();
        F->scopes.emplace_back();
        for (size_t i = 0; i < fn->params.size(); i++) F->scopes.back()[fn->params[i]] = {(int)i, Ty::Num}; // وسائط أرقام فقط
        F->next = F->stable = F->hw = F->f.nparams;
        int idx = (int)fs.size(); fs.push_back(std::move(F)); idxOf[fn->name] = idx;
        Fn& G = *fs[idx]; G.inProg = true;
        for (auto& st : fn->body->statements) if (!stmt(G, st)) return -1;
        emit(G, Op::BAIL);
        G.inProg = false;
        if (!G.retSet) { fail("function `" + fn->name + "` has no return"); return -1; }
        return idx;
    }

    bool expr(Fn& F, const ExprPtr& ep, V& out, int dst = -1, int depth = 0) {
        if (!ep) return fail("null expr");
        if (depth > 150 || F.f.code.size() > 6000) return fail("too large");
        const Expr* e = ep.get();
        auto place = [&](V v) { if (dst >= 0 && v.reg != dst) emit(F, Op::MOV, dst, v.reg); out = v; if (dst >= 0) out.reg = dst; return true; };
        if (auto n = dynamic_cast<const NumberExpr*>(e)) return place({konst(F, n->value, Ty::Num), Ty::Num});
        if (auto b = dynamic_cast<const BoolExpr*>(e)) return place({konst(F, b->value ? 1.0 : 0.0, Ty::Bool), Ty::Bool});
        if (auto v = dynamic_cast<const VarExpr*>(e)) { Sym s; if (!local(F, v->name, s)) return fail("free variable `" + v->name + "`"); return place({s.reg, s.ty}); }
        if (auto a = dynamic_cast<const AssignExpr*>(e)) {
            Sym s; if (!local(F, a->name, s)) return fail("assignment to non-local");
            bool direct = dynamic_cast<const BinaryExpr*>(a->value.get()) || dynamic_cast<const UnaryExpr*>(a->value.get());
            V v; if (!expr(F, a->value, v, direct ? s.reg : -1, depth + 1)) return false;
            if (v.ty != s.ty) return fail("assignment type change");
            if (v.reg != s.reg) emit(F, Op::MOV, s.reg, v.reg);
            return place({s.reg, s.ty});
        }
        if (auto u = dynamic_cast<const UnaryExpr*>(e)) {
            V r; if (!expr(F, u->right, r, -1, depth + 1)) return false;
            int d = dst >= 0 ? dst : tmp(F);
            if (u->op == Tok::MINUS) { if (r.ty != Ty::Num) return fail("neg bool"); emit(F, Op::NEG, d, r.reg); out = {d, Ty::Num}; return true; }
            if (u->op == Tok::BANG) { emit(F, Op::NOT, d, r.reg); out = {d, Ty::Bool}; return true; }
            return fail("unary");
        }
        if (auto b = dynamic_cast<const BinaryExpr*>(e)) {
            Op op; bool cmp = false, eq = false;
            switch (b->op) {
            case Tok::PLUS: op = Op::ADD; break; case Tok::MINUS: op = Op::SUB; break; case Tok::STAR: op = Op::MUL; break;
            case Tok::SLASH: op = Op::DIV; break; case Tok::PERCENT: op = Op::MOD; break;
            case Tok::LESS: op = Op::LT; cmp = true; break; case Tok::LESS_EQUAL: op = Op::LE; cmp = true; break;
            case Tok::GREATER: op = Op::GT; cmp = true; break; case Tok::GREATER_EQUAL: op = Op::GE; cmp = true; break;
            case Tok::EQUAL_EQUAL: op = Op::EQ; eq = true; break; case Tok::BANG_EQUAL: op = Op::NE; eq = true; break;
            default: return fail("binary op");
            }
            V l, r; if (!expr(F, b->left, l, -1, depth + 1)) return false;
            if (hasAssign(b->right.get()) && l.reg < KB) { int t = tmp(F); emit(F, Op::MOV, t, l.reg); l.reg = t; }
            if (!expr(F, b->right, r, -1, depth + 1)) return false;
            if (eq) { if (l.ty != r.ty) return fail("== types"); } else if (l.ty != Ty::Num || r.ty != Ty::Num) return fail("bool arithmetic");
            int d = dst >= 0 ? dst : tmp(F); emit(F, op, d, l.reg, r.reg);
            out = {d, (cmp || eq) ? Ty::Bool : Ty::Num}; return true;
        }
        if (auto lg = dynamic_cast<const LogicalExpr*>(e)) {
            V l; if (!expr(F, lg->left, l, -1, depth + 1)) return false;
            int d = dst >= 0 ? dst : tmp(F); if (l.reg != d) emit(F, Op::MOV, d, l.reg);
            int j = emit(F, lg->op == Tok::OR ? Op::JT : Op::JF, 0, d);
            V r; if (!expr(F, lg->right, r, d, depth + 1)) return false;
            if (r.ty != l.ty) return fail("and/or types");
            patch(F, j, here(F)); out = {d, l.ty}; return true;
        }
        if (auto c = dynamic_cast<const CallExpr*>(e)) return call(F, c, out, dst, depth);
        return fail("unsupported expression");
    }

    bool call(Fn& F, const CallExpr* c, V& out, int dst, int depth) {
        struct M { const char* n; int argc; Op op; };
        static const M math[] = {{"abs",1,Op::ABS},{"sqrt",1,Op::SQRT},{"floor",1,Op::FLOOR},{"ceil",1,Op::CEIL},
                                 {"round",1,Op::ROUND},{"pow",2,Op::POW},{"min",-2,Op::MIN},{"max",-2,Op::MAX}};
        for (auto& m : math) {
            if (c->callee != m.n) continue;
            if (byName.count(c->callee)) return fail("math name shadowed");
            size_t n = c->args.size();
            if (m.argc > 0 ? n != (size_t)m.argc : n < 2) return fail("math arity");
            std::vector<V> av(n);
            for (size_t i = 0; i < n; i++) { if (!expr(F, c->args[i], av[i], -1, depth + 1)) return false; if (av[i].ty != Ty::Num) return fail("math bool arg");
                if (i + 1 < n && hasAssign(c->args[i + 1].get()) && av[i].reg < KB) { int t = tmp(F); emit(F, Op::MOV, t, av[i].reg); av[i].reg = t; } }
            int d = dst >= 0 ? dst : tmp(F);
            if (n == 1) emit(F, m.op, d, av[0].reg); else { emit(F, m.op, d, av[0].reg, av[1].reg); for (size_t i = 2; i < n; i++) emit(F, m.op, d, d, av[i].reg); }
            out = {d, Ty::Num}; return true;
        }
        auto it = byName.find(c->callee);
        if (it == byName.end()) return fail("call to non-user function `" + c->callee + "`");
        if (it->second->params.size() != c->args.size()) return fail("arity");
        size_t n = c->args.size();
        int w = n ? tmp(F, (int)n) : F.next;
        for (size_t i = 0; i < n; i++) { V a; if (!expr(F, c->args[i], a, w + (int)i, depth + 1)) return false; if (a.ty != Ty::Num) return fail("bool arg to user fn"); }
        int fi = fnFor(it->second); if (fi < 0) return false;
        int d = dst >= 0 ? dst : tmp(F);
        emit(F, Op::CALL, d, fi, w);
        out = {d, fs[fi]->ret}; return true;
    }

    bool condFalse(Fn& F, const ExprPtr& cond, std::vector<int>& fj) {
        if (auto b = dynamic_cast<const BinaryExpr*>(cond.get())) {
            Op j = Op::BAIL; bool ok = true;
            switch (b->op) {
            case Tok::LESS: j = Op::JNLT; break; case Tok::LESS_EQUAL: j = Op::JNLE; break;
            case Tok::GREATER: j = Op::JNGT; break; case Tok::GREATER_EQUAL: j = Op::JNGE; break;
            case Tok::EQUAL_EQUAL: j = Op::JNE; break; case Tok::BANG_EQUAL: j = Op::JEQ; break;
            default: ok = false;
            }
            if (ok) {
                V l, r; if (!expr(F, b->left, l)) return false;
                if (hasAssign(b->right.get()) && l.reg < KB) { int t = tmp(F); emit(F, Op::MOV, t, l.reg); l.reg = t; }
                if (!expr(F, b->right, r)) return false;
                bool eq = b->op == Tok::EQUAL_EQUAL || b->op == Tok::BANG_EQUAL;
                if (eq) { if (l.ty != r.ty) return fail("== types"); } else if (l.ty != Ty::Num || r.ty != Ty::Num) return fail("bool compare");
                fj.push_back(emit(F, j, 0, l.reg, r.reg)); return true;
            }
        }
        V v; if (!expr(F, cond, v)) return false;
        fj.push_back(emit(F, Op::JF, 0, v.reg)); return true;
    }

    bool stmt(Fn& F, const StmtPtr& sp, int depth = 0) {
        if (!sp) return true;
        if (depth > 80 || F.f.code.size() > 6000) return fail("too large");
        if (auto s = std::dynamic_pointer_cast<ExpressionStmt>(sp)) { V v; if (!expr(F, s->expr, v)) return false; F.next = F.stable; return true; }
        if (auto s = std::dynamic_pointer_cast<LetStmt>(sp)) {
            if (!s->initializer) return fail("let without init");
            int r = F.stable++; F.next = F.stable; if (F.next > F.hw) F.hw = F.next;
            V v; if (!expr(F, s->initializer, v, r)) return false;
            F.scopes.back()[s->name] = {r, v.ty}; F.next = F.stable; return true;
        }
        if (auto s = std::dynamic_pointer_cast<BlockStmt>(sp)) {
            int top = F.stable; F.scopes.emplace_back();
            for (auto& st : s->statements) if (!stmt(F, st, depth + 1)) return false;
            F.scopes.pop_back(); F.stable = F.next = top; return true;
        }
        if (auto s = std::dynamic_pointer_cast<IfStmt>(sp)) return branch(F, s->condition, s->thenBranch, s->elseBranch, depth);
        if (auto s = std::dynamic_pointer_cast<PlusConditionStmt>(sp)) return branch(F, s->condition, s->trueBranch, s->falseBranch, depth);
        if (auto s = std::dynamic_pointer_cast<WhileStmt>(sp)) {
            std::vector<int> fj; int top = here(F);
            if (!condFalse(F, s->condition, fj)) return false;
            F.next = F.stable; F.loops.emplace_back();
            if (!stmt(F, s->body, depth + 1)) return false;
            LoopCtx lc = std::move(F.loops.back()); F.loops.pop_back();
            patchAll(F, lc.co, top); emit(F, Op::JMP, top);
            patchAll(F, fj, here(F)); patchAll(F, lc.br, here(F)); return true;
        }
        if (auto s = std::dynamic_pointer_cast<ForStmt>(sp)) {
            int top0 = F.stable; F.scopes.emplace_back();
            if (s->initializer && !stmt(F, s->initializer, depth + 1)) return false;
            std::vector<int> fj; int top = here(F);
            if (s->condition && !condFalse(F, s->condition, fj)) return false;
            F.next = F.stable; F.loops.emplace_back();
            if (!stmt(F, s->body, depth + 1)) return false;
            LoopCtx lc = std::move(F.loops.back()); F.loops.pop_back();
            patchAll(F, lc.co, here(F));
            if (s->increment) { V v; if (!expr(F, s->increment, v)) return false; F.next = F.stable; }
            emit(F, Op::JMP, top);
            patchAll(F, fj, here(F)); patchAll(F, lc.br, here(F));
            F.scopes.pop_back(); F.stable = F.next = top0; return true;
        }
        if (std::dynamic_pointer_cast<BreakStmt>(sp)) { if (F.loops.empty()) return fail("break"); F.loops.back().br.push_back(emit(F, Op::JMP)); return true; }
        if (std::dynamic_pointer_cast<ContinueStmt>(sp)) { if (F.loops.empty()) return fail("continue"); F.loops.back().co.push_back(emit(F, Op::JMP)); return true; }
        if (auto s = std::dynamic_pointer_cast<ReturnStmt>(sp)) {
            if (!s->value) return fail("bare return");
            V v; if (!expr(F, s->value, v)) return false;
            if (F.retSet && F.ret != v.ty) return fail("return types differ");
            F.retSet = true; F.ret = v.ty; emit(F, Op::RET, 0, v.reg); F.next = F.stable; return true;
        }
        return fail("unsupported statement");
    }
    bool branch(Fn& F, const ExprPtr& c, const StmtPtr& t, const StmtPtr& e, int depth) {
        std::vector<int> fj; if (!condFalse(F, c, fj)) return false;
        F.next = F.stable; if (!stmt(F, t, depth + 1)) return false;
        if (e) { int je = emit(F, Op::JMP); patchAll(F, fj, here(F)); if (!stmt(F, e, depth + 1)) return false; patch(F, je, here(F)); }
        else patchAll(F, fj, here(F));
        return true;
    }
    void finish(Fn& F) {
        int nl = F.hw, nk = (int)F.kvals.size();
        auto map = [&](int r) { return r >= KB ? nl + (r - KB) : r; };
        for (auto& in : F.f.code) {
            switch (in.op) {
            case Op::MOV: case Op::NEG: case Op::NOT: case Op::ABS: case Op::SQRT: case Op::FLOOR: case Op::CEIL: case Op::ROUND: in.d = map(in.d); in.a = map(in.a); break;
            case Op::ADD: case Op::SUB: case Op::MUL: case Op::DIV: case Op::MOD: case Op::LT: case Op::LE: case Op::GT: case Op::GE:
            case Op::EQ: case Op::NE: case Op::POW: case Op::MIN: case Op::MAX: in.d = map(in.d); in.a = map(in.a); in.b = map(in.b); break;
            case Op::JT: case Op::JF: in.a = map(in.a); break;
            case Op::JLT: case Op::JLE: case Op::JGT: case Op::JGE: case Op::JEQ: case Op::JNE:
            case Op::JNLT: case Op::JNLE: case Op::JNGT: case Op::JNGE: in.a = map(in.a); in.b = map(in.b); break;
            case Op::CALL: in.d = map(in.d); break;
            case Op::RET: in.a = map(in.a); break;
            default: break;
            }
        }
        for (int i = 0; i < nk; i++) F.f.consts.push_back({nl + i, F.kvals[i]});
        F.f.nregs = std::max(1, nl + nk); F.f.regTy.assign(F.f.nregs, Ty::Num); F.f.retTy = F.ret;
    }
};

// يبني كود C لنواة الدالة + غلاف يجرّبها. يعيد "" إن لم تكن الدالة قابلة للتسريع.
inline std::string emitKernel(const std::vector<std::shared_ptr<FunctionStmt>>& fns, const std::shared_ptr<FunctionStmt>& fn,
                              Ty* retTy, std::string* why) {
    Lower L(fns);
    Result r = L.run(fn);
    if (!r.ok) { if (why) *why = r.why; return ""; }
    if (retTy) *retTy = r.ret;
    return rin::accel::emitC(r.mod, "rk_" + fn->name);
}

} // namespace rinacc
