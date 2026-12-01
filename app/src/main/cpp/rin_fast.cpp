// ============================================================================
//  rin_fast.cpp — RinFast: محرك التنفيذ السريع العام للمفسّر (docs/fast.md)
// ============================================================================
//  لماذا؟  Value في المفسّر ~140 بايت (نص + 5 مؤشرات ذكية + رقم) والمتغيّرات في جداول تجزئة، فكل `i = i + 1`
//  يبحث في خريطة وينسخ Value ضخمة. RinFast يترجم الدالة/الحلقة الساخنة مرة واحدة إلى بايتكود سجلّي:
//    * المتغيّرات المحلية = سجلات (FV، 16 بايت) بلا أي بحث بالاسم؛
//    * الأرقام/المنطقيات/nil غير مغلَّفة؛ أي قيمة أخرى (نص/مصفوفة/قاموس/...) في صندوق Box بعدّاد مراجع؛
//    * النداءات بين دوال Rin تتشارك مكدّس سجلات واحداً (نافذة المستدعى تتراكب على وسائطه: بلا نسخ)؛
//    * ما ليس رقماً في مسار حار يمرّ عبر الدوال البطيئة نفسها التي يستعملها المفسّر (vmBinary/fastIndex/...)
//      فالأخطاء ورسائلها وأكوادها وأسطرها مطابقة حرفياً.
//  ما لا يدعمه (OOP/حاويات/try/lambda/...) لا يُترجَم: تُنفَّذ الدالة/الحلقة بالمسار القديم بلا أي أثر.
//  طبقة Rin Accel (rin_accel.cpp) تأتي قبل هذه: النوى العددية النقيّة تأخذها Accel، وهذا المحرك يخدم الباقي.
// ============================================================================
#include "rin_interpreter.h"
#include "rin_bcvm.h"
#include <cmath>
#include <deque>
#include <stdexcept>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <unordered_map>
#include <unordered_set>

namespace rin {
RinError diagErr(diag::Code code, int line, std::string message);   // معرَّفة في rin_interpreter.cpp
std::string lockRedact(const std::string& text);
namespace fastimpl {

// ----------------------------------------------------------------------------
//  القيمة المضغوطة FV + الصندوق Box
// ----------------------------------------------------------------------------
enum : uint8_t { TNIL = 0, TNUM = 1, TBOOL = 2, TOBJ = 3 };

struct Box { uint32_t rc; Value v; };

struct FV {
    uint8_t t;
    union { double d; bool b; Box* o; uint64_t u; };
};
static_assert(sizeof(FV) == 16, "FV must be 16 bytes");

static inline std::vector<Box*>& boxFreeList() { static thread_local std::vector<Box*> fl; return fl; }
static inline Box* boxAlloc() {
    auto& fl = boxFreeList();
    if (!fl.empty()) { Box* b = fl.back(); fl.pop_back(); b->rc = 1; return b; }
    Box* b = new Box(); b->rc = 1; return b;
}
static inline void boxFree(Box* b) {
    b->v = Value();                                   // يُفرج الحمولة (نص/مصفوفة/...) فوراً
    auto& fl = boxFreeList();
    if (fl.size() < 8192) fl.push_back(b); else delete b;
}
static inline void retainFV(const FV& v) { if (v.t == TOBJ) v.o->rc++; }
static inline void releaseFV(FV& v) { if (v.t == TOBJ && --v.o->rc == 0) boxFree(v.o); }
static inline FV fvNil() { FV f; f.t = TNIL; f.u = 0; return f; }
static inline FV fvNum(double d) { FV f; f.t = TNUM; f.d = d; return f; }
static inline FV fvBool(bool b) { FV f; f.t = TBOOL; f.u = 0; f.b = b; return f; }

// يتملّك v (يُنقل). النتيجة تملك مرجعاً واحداً إن كانت OBJ.
static inline FV fvFromValue(Value&& v) {
    switch (v.type) {
        case Value::Type::NIL: return fvNil();
        case Value::Type::NUMBER: return fvNum(v.number);
        case Value::Type::BOOL: return fvBool(v.boolean);
        default: { Box* b = boxAlloc(); b->v = std::move(v); FV f; f.t = TOBJ; f.o = b; return f; }
    }
}
static inline FV fvFromValue(const Value& v) {
    switch (v.type) {
        case Value::Type::NIL: return fvNil();
        case Value::Type::NUMBER: return fvNum(v.number);
        case Value::Type::BOOL: return fvBool(v.boolean);
        default: { Box* b = boxAlloc(); b->v = v; FV f; f.t = TOBJ; f.o = b; return f; }
    }
}
static inline Value fvToValue(const FV& f) {
    switch (f.t) {
        case TNIL: return Value();
        case TNUM: return Value::num(f.d);
        case TBOOL: return Value::boolean_(f.b);
        default: return f.o->v;
    }
}
// يكتب في dst (يُفرج القديم). src يُنقل.
static inline void fvSet(FV& dst, FV src) { releaseFV(dst); dst = src; }
static inline void fvSetNum(FV& dst, double d) { if (dst.t == TOBJ) releaseFV(dst); dst.t = TNUM; dst.d = d; }
static inline void fvSetBool(FV& dst, bool b) { if (dst.t == TOBJ) releaseFV(dst); dst.t = TBOOL; dst.u = 0; dst.b = b; }
static inline void fvCopy(FV& dst, const FV& src) {
    if (&dst == &src) return;
    retainFV(src); releaseFV(dst); dst = src;
}
static inline bool fvTruthy(const FV& f) {
    switch (f.t) {
        case TNIL: return false;
        case TNUM: return f.d != 0.0;
        case TBOOL: return f.b;
        default: return f.o->v.isTruthy();
    }
}
// يضع قيمة Value في سجل (بلا إنشاء صندوق للبدائيات)
static inline void fvSetValue(FV& dst, const Value& v) {
    switch (v.type) {
        case Value::Type::NIL: if (dst.t == TOBJ) releaseFV(dst); dst.t = TNIL; dst.u = 0; break;
        case Value::Type::NUMBER: fvSetNum(dst, v.number); break;
        case Value::Type::BOOL: fvSetBool(dst, v.boolean); break;
        default: fvSet(dst, fvFromValue(v));
    }
}

// ----------------------------------------------------------------------------
//  البايتكود
// ----------------------------------------------------------------------------
#define FAST_CMP_JUMPS(X) \
    X(JTLT) X(JTLE) X(JTGT) X(JTGE) X(JTEQ) X(JTNE) X(JFLT) X(JFLE) X(JFGT) X(JFGE) X(JFEQ) X(JFNE) \
    X(JTLTK) X(JTLEK) X(JTGTK) X(JTGEK) X(JTEQK) X(JTNEK) X(JFLTK) X(JFLEK) X(JFGTK) X(JFGEK) X(JFEQK) X(JFNEK)
#define FAST_OPS(X) \
    X(MOV) X(LDK) X(LDNIL) X(LDTRUE) X(LDFALSE) \
    X(ADD) X(SUB) X(MUL) X(DIV) X(MOD) X(ADDK) X(SUBK) X(MULK) X(DIVK) X(MODK) \
    X(LT) X(LE) X(GT) X(GE) X(EQ) X(NE) X(NEG) X(NOT) \
    X(JMP) X(JT) X(JF) FAST_CMP_JUMPS(X) \
    X(LDG) X(STG) X(APPG) X(APPL) X(INDEX) X(INDEXG) X(SETIDX) X(NEWARR) X(NEWMAP) X(COPYB) X(CHKTYPE) X(CHKRET) \
    X(CALL) X(RET) X(RETNIL) X(END) X(PRINT) X(EXEC) X(NSSET) X(NSGET) X(GETM) X(SETM) X(EVAL) X(TRAPB) X(TRAPC)

enum Op : uint16_t {
#define X(n) OP_##n,
    FAST_OPS(X)
#undef X
    OP_COUNT
};
static const char* const kOpNames[] = {
#define X(n) #n,
    FAST_OPS(X)
#undef X
};

struct Ins { uint16_t op; uint16_t a, b, c; int32_t k; int32_t line; };   // 16 بايت

enum SiteKind : uint8_t { SK_UNRESOLVED = 0, SK_INTRINSIC, SK_NATIVE, SK_CLASS, SK_VAR };
enum Intrinsic : uint8_t { IN_NONE = 0, IN_ABS, IN_SQRT, IN_FLOOR, IN_CEIL, IN_ROUND, IN_POW, IN_SIN, IN_COS, IN_MIN, IN_MAX, IN_LEN, IN_PUSH };

struct Site {
    std::string name;
    int line = 0;
    int localReg = -1;        // الاسم متغيّر محلي (قد يحمل دالة)
    int freeIdx = -1;         // أو متغيّر حرّ (يُحلّ من النطاق)
    SiteKind kind = SK_UNRESOLVED;
    Intrinsic intr = IN_NONE;
    uint64_t stamp = ~0ull;   // (natives.size(), classes.size()) لحظة الحلّ
    const void* nat = nullptr;
    const void* owner = nullptr;
    bool dotted = false; std::string head; int headLocal = -1; int headFree = -1; std::string member; size_t clsStamp = ~size_t(0); bool isClass = false; bool plainDot = false;
    std::vector<std::pair<std::string, int>> visible;   // المحليات المرئية عند موضع النداء (لبناء بيئة مرآة)
};

constexpr int kMaxFree = 64;
constexpr int kMaxRegs = 4000;

struct Proto {
    std::string name;
    std::vector<Ins> code;
    std::vector<FV> consts;
    std::vector<std::string> frees;                       // أسماء المتغيّرات الحرّة (فهرس = k في LDG/STG)
    std::vector<Site> sites;
    std::vector<std::string> strs;                        // أسماء أنواع/سياقات لـ CHKTYPE
    std::vector<std::pair<std::string, int>> localNames; // لبناء بيئة مرآة عند الأخطاء/الأصناف
    int nparams = 0;
    int nregs = 0;
    bool isRegion = false;
    bool hasTypes = false;
    struct XSite { StmtPtr st; ExprPtr ex; std::vector<std::pair<std::string, int>> vis; std::string head, member; int headFree = -1; };
    std::vector<XSite> xsites;                            // عبارات/تعابير تُنفَّذ بالمفسّر الشجري عبر بيئة مرآة
    const void* gOwner = nullptr; Environment* gEnv = nullptr; std::weak_ptr<Environment> gEnvW; Value* gSlots[kMaxFree] = {}; bool gOwn[kMaxFree] = {}; uint32_t gEpoch = 0;
    ~Proto() { for (auto& c : consts) releaseFV(c); }
};

// ----------------------------------------------------------------------------
//  المترجم: AST -> Proto  (أي عقدة غير مدعومة => Fail => تبقى الدالة/الحلقة على المسار القديم)
// ----------------------------------------------------------------------------
struct Fail { std::string why; };
[[noreturn]] static void fail(const std::string& w) { throw Fail{w}; }

static bool containsAssign(const Expr* e, int depth = 0) {
    if (!e) return false;
    if (depth > 40) return true;
    switch (e->exprKind) {
        case ExprKind::Literal: case ExprKind::Variable: return false;
        case ExprKind::Assign: case ExprKind::IndexSet: return true;
        case ExprKind::Binary: { auto b = static_cast<const BinaryExpr*>(e); return containsAssign(b->left.get(), depth + 1) || containsAssign(b->right.get(), depth + 1); }
        case ExprKind::Logical: { auto b = static_cast<const LogicalExpr*>(e); return containsAssign(b->left.get(), depth + 1) || containsAssign(b->right.get(), depth + 1); }
        case ExprKind::Unary: return containsAssign(static_cast<const UnaryExpr*>(e)->right.get(), depth + 1);
        case ExprKind::Conditional: { auto c = static_cast<const ConditionalExpr*>(e);
            return containsAssign(c->condition.get(), depth + 1) || containsAssign(c->whenTrue.get(), depth + 1) || containsAssign(c->whenFalse.get(), depth + 1); }
        case ExprKind::Call: { for (auto& a : static_cast<const CallExpr*>(e)->args) if (containsAssign(a.get(), depth + 1)) return true; return false; }
        case ExprKind::Array: { for (auto& a : static_cast<const ArrayExpr*>(e)->elements) if (containsAssign(a.get(), depth + 1)) return true; return false; }
        case ExprKind::Map: { for (auto& a : static_cast<const MapExpr*>(e)->entries) if (containsAssign(a.key.get(), depth + 1) || containsAssign(a.value.get(), depth + 1)) return true; return false; }
        case ExprKind::Index: { auto i = static_cast<const IndexExpr*>(e); return containsAssign(i->object.get(), depth + 1) || containsAssign(i->index.get(), depth + 1); }
        default: return true;
    }
}

// نفس شرط tryAppendInPlace في المفسّر: طرف أيمن نقي (حرفي/متغيّر/سلسلة +).
static bool appendPure(const Expr* x, int depth = 0) {
    if (!x || depth > 8) return false;
    switch (x->exprKind) {
        case ExprKind::Literal: case ExprKind::Variable: return true;
        case ExprKind::Binary: { auto b = static_cast<const BinaryExpr*>(x);
            return b->op == TokenType::PLUS && appendPure(b->left.get(), depth + 1) && appendPure(b->right.get(), depth + 1); }
        default: return false;
    }
}


// ----------------------------------------------------------------------------
//  ماسح أمان للعُقد التي تُنفَّذ بالمفسّر الشجري (EXEC/EVAL): يجمع الأسماء المستعملة ويرفض كل ما قد يلتقط البيئة
//  (lambda/دوال/أصناف/...) أو يعرّف متغيّرات في النطاق المحيط، لأن البيئة المرآة مؤقتة.
// ----------------------------------------------------------------------------
struct Scan {
    std::unordered_set<std::string> names;
    bool ok = true;
    int budget = 4000;
    void use(const std::string& n) { size_t d = n.find('.'); names.insert(d == std::string::npos ? n : n.substr(0, d)); names.insert(n); }
    void ex(const ExprPtr& e) { if (e) expr(e.get()); }
    void st(const StmtPtr& s) { if (s) stmt(s.get()); }
    void blk(const std::shared_ptr<BlockStmt>& b) { if (b) for (auto& x : b->statements) st(x); }
    void expr(const Expr* e) {
        if (!ok) return;
        if (--budget < 0) { ok = false; return; }
        switch (e->exprKind) {
            case ExprKind::Literal: return;
            case ExprKind::Variable: use(static_cast<const VariableExpr*>(e)->name); return;
            case ExprKind::Assign: { auto a = static_cast<const AssignExpr*>(e); use(a->name); ex(a->value); return; }
            case ExprKind::Binary: { auto b = static_cast<const BinaryExpr*>(e); ex(b->left); ex(b->right); return; }
            case ExprKind::Logical: { auto b = static_cast<const LogicalExpr*>(e); ex(b->left); ex(b->right); return; }
            case ExprKind::Conditional: { auto c = static_cast<const ConditionalExpr*>(e); ex(c->condition); ex(c->whenTrue); ex(c->whenFalse); return; }
            case ExprKind::Unary: ex(static_cast<const UnaryExpr*>(e)->right); return;
            case ExprKind::Call: {
                auto c = static_cast<const CallExpr*>(e);
                static const char* const bad[] = {"libraryImport", "libraryImportUrl", "RINTWIST"};
                for (auto b : bad) if (c->callee == b) { ok = false; return; }
                if (c->isPipelineNode || c->isPipelineRoot) { ok = false; return; }
                use(c->callee); for (auto& a : c->args) ex(a); return;
            }
            case ExprKind::Array: for (auto& a : static_cast<const ArrayExpr*>(e)->elements) ex(a); return;
            case ExprKind::Map: for (auto& a : static_cast<const MapExpr*>(e)->entries) { ex(a.key); ex(a.value); } return;
            case ExprKind::Index: { auto i = static_cast<const IndexExpr*>(e); ex(i->object); ex(i->index); return; }
            case ExprKind::IndexSet: { auto i = static_cast<const IndexSetExpr*>(e); ex(i->object); ex(i->index); ex(i->value); return; }
            case ExprKind::Get: ex(static_cast<const GetExpr*>(e)->object); return;
            case ExprKind::Set: { auto g = static_cast<const SetExpr*>(e); ex(g->object); ex(g->value); return; }
            case ExprKind::MethodCall: { auto m = static_cast<const MethodCallExpr*>(e); ex(m->object); for (auto& a : m->args) ex(a); return; }
            case ExprKind::CallValue: { auto m = static_cast<const CallValueExpr*>(e); ex(m->callee); for (auto& a : m->args) ex(a); return; }
            default: ok = false; return;
        }
    }
    void stmt(const Stmt* s) {
        if (!ok) return;
        if (--budget < 0) { ok = false; return; }
        switch (s->stmtKind) {
            case StmtKind::ExpressionStmt: ex(static_cast<const ExpressionStmt*>(s)->expr); return;
            case StmtKind::PrintStmt: { auto p = static_cast<const PrintStmt*>(s);
                for (auto& e : p->exprs) ex(e);
                ex(p->sep); ex(p->end); ex(p->ifCond); ex(p->level); ex(p->label); ex(p->repeatN); ex(p->pretty); ex(p->upper); ex(p->lower); ex(p->width); ex(p->align); ex(p->fx);
                return; }
            case StmtKind::LetStmt: { auto l = static_cast<const LetStmt*>(s); if (l->elseBlock || l->ttl) { ok = false; return; } use(l->name); ex(l->initializer); return; }
            case StmtKind::BlockStmt: for (auto& x : static_cast<const BlockStmt*>(s)->statements) st(x); return;
            case StmtKind::IfStmt: { auto i = static_cast<const IfStmt*>(s); ex(i->condition); st(i->thenBranch); st(i->elseBranch); return; }
            case StmtKind::WhileStmt: { auto w = static_cast<const WhileStmt*>(s); ex(w->condition); st(w->body); st(w->doneBlock); return; }
            case StmtKind::ForStmt: { auto f = static_cast<const ForStmt*>(s); st(f->initializer); ex(f->condition); ex(f->increment); st(f->body); st(f->doneBlock); return; }
            case StmtKind::ForInStmt: { auto f = static_cast<const ForInStmt*>(s); if (f->pattern) { ok = false; return; } use(f->varName); ex(f->iterable); st(f->body); st(f->doneBlock); return; }
            case StmtKind::ReturnStmt: ex(static_cast<const ReturnStmt*>(s)->value); return;
            case StmtKind::BreakStmt: case StmtKind::ContinueStmt: return;
            case StmtKind::ThrowStmt: ex(static_cast<const ThrowStmt*>(s)->value); return;
            case StmtKind::TryCatchStmt: { auto t = static_cast<const TryCatchStmt*>(s);
                if (t->needsInterp) { ok = false; return; }
                blk(t->tryBranch); use(t->catchName); blk(t->catchBranch); ex(t->catchGuard);
                for (auto& c : t->moreCatches) { use(c.name); ex(c.guard); blk(c.body); }
                blk(t->finallyBranch); return; }
            default: ok = false; return;
        }
    }
};

// تعبير بلا آثار جانبية (يجوز تقييمه مرتين بأمان): حرفي/متغيّر/عمليات/فهرسة/خاصية
static bool pureExpr(const Expr* e, int depth = 0) {
    if (!e || depth > 12) return false;
    switch (e->exprKind) {
        case ExprKind::Literal: case ExprKind::Variable: return true;
        case ExprKind::Binary: { auto b = static_cast<const BinaryExpr*>(e); return pureExpr(b->left.get(), depth + 1) && pureExpr(b->right.get(), depth + 1); }
        case ExprKind::Logical: { auto b = static_cast<const LogicalExpr*>(e); return pureExpr(b->left.get(), depth + 1) && pureExpr(b->right.get(), depth + 1); }
        case ExprKind::Unary: return pureExpr(static_cast<const UnaryExpr*>(e)->right.get(), depth + 1);
        case ExprKind::Index: { auto i = static_cast<const IndexExpr*>(e); return pureExpr(i->object.get(), depth + 1) && pureExpr(i->index.get(), depth + 1); }
        case ExprKind::Get: return pureExpr(static_cast<const GetExpr*>(e)->object.get(), depth + 1);
        default: return false;
    }
}

class Comp {
public:
    std::shared_ptr<Proto> P = std::make_shared<Proto>();

    struct Scope { std::unordered_map<std::string, int> names; int base; };
    std::vector<Scope> scopes;
    int next = 0;
    struct Loop { std::vector<int> brk, cont; };
    std::vector<Loop> loops;
    std::unordered_map<std::string, int> freeMap;
    std::unordered_map<uint64_t, int> numK;
    std::string returnType;
    std::string fnName;

    // ---- أدوات ----
    int here() const { return static_cast<int>(P->code.size()); }
    int emit(Op op, int a = 0, int b = 0, int c = 0, int k = 0, int line = 0) {
        Ins in; in.op = op; in.a = static_cast<uint16_t>(a); in.b = static_cast<uint16_t>(b); in.c = static_cast<uint16_t>(c);
        in.k = k; in.line = line;
        P->code.push_back(in);
        if (P->code.size() > 200000) fail("function too large");
        return here() - 1;
    }
    void patch(int idx, int target) { P->code[idx].k = target; }
    void patchAll(std::vector<int>& v, int target) { for (int i : v) patch(i, target); v.clear(); }
    int alloc() {
        if (next >= kMaxRegs) fail("too many registers");
        int r = next++;
        if (next > P->nregs) P->nregs = next;
        return r;
    }
    void pushScope() { scopes.push_back({{}, next}); }
    void popScope() { next = scopes.back().base; scopes.pop_back(); }
    int lookupLocal(const std::string& n) const {
        for (int i = static_cast<int>(scopes.size()) - 1; i >= 0; i--) {
            auto it = scopes[i].names.find(n);
            if (it != scopes[i].names.end()) return it->second;
        }
        return -1;
    }
    void declare(const std::string& n, int reg) {
        scopes.back().names[n] = reg;
        P->localNames.push_back({n, reg});
    }
    int freeIndex(const std::string& n) {
        auto it = freeMap.find(n);
        if (it != freeMap.end()) return it->second;
        if (static_cast<int>(P->frees.size()) >= kMaxFree) fail("too many free variables");
        int i = static_cast<int>(P->frees.size());
        P->frees.push_back(n); freeMap[n] = i;
        return i;
    }
    int constNum(double d) {
        uint64_t key; std::memcpy(&key, &d, 8);
        auto it = numK.find(key);
        if (it != numK.end()) return it->second;
        if (P->consts.size() >= 60000) fail("too many constants");
        int i = static_cast<int>(P->consts.size());
        P->consts.push_back(fvNum(d)); numK[key] = i;
        return i;
    }
    int constStr(const std::string& s) {
        if (P->consts.size() >= 60000) fail("too many constants");
        int i = static_cast<int>(P->consts.size());
        P->consts.push_back(fvFromValue(Value::string(s)));
        return i;
    }
    int strIndex(const std::string& s) {
        for (size_t i = 0; i < P->strs.size(); i++) if (P->strs[i] == s) return static_cast<int>(i);
        P->strs.push_back(s); return static_cast<int>(P->strs.size()) - 1;
    }
    static bool isNumLit(const Expr* e) {
        return e && e->exprKind == ExprKind::Literal && static_cast<const LiteralExpr*>(e)->kind == LiteralExpr::Kind::NUMBER;
    }

    // ---- التعابير ----
    int dst(int want) { return want >= 0 ? want : alloc(); }

    // يُترجم e؛ إن أُعطي want تكون النتيجة فيه، وإلا يُعيد السجل الحاوي (قد يكون محلياً دون نسخ).
    int expr(const Expr* e, int want = -1) {
        if (!e) fail("null expr");
        switch (e->exprKind) {
            case ExprKind::Literal: {
                auto l = static_cast<const LiteralExpr*>(e);
                int mark = next; next = mark;
                int d = dst(want);
                switch (l->kind) {
                    case LiteralExpr::Kind::NUMBER: emit(OP_LDK, d, 0, 0, constNum(l->number), e->line); break;
                    case LiteralExpr::Kind::STRING: emit(OP_LDK, d, 0, 0, constStr(l->str), e->line); break;
                    case LiteralExpr::Kind::BOOL: emit(l->boolean ? OP_LDTRUE : OP_LDFALSE, d, 0, 0, 0, e->line); break;
                    case LiteralExpr::Kind::NIL: emit(OP_LDNIL, d, 0, 0, 0, e->line); break;
                }
                return d;
            }
            case ExprKind::Variable: {
                auto v = static_cast<const VariableExpr*>(e);
                int r = lookupLocal(v->name);
                if (r >= 0) {
                    if (want < 0 || want == r) return r;
                    emit(OP_MOV, want, r, 0, 0, e->line); return want;
                }
                int d = dst(want);
                emit(OP_LDG, d, 0, 0, freeIndex(v->name), e->line);
                return d;
            }
            case ExprKind::Assign: return assignExpr(static_cast<const AssignExpr*>(e), want);
            case ExprKind::Binary: return binary(static_cast<const BinaryExpr*>(e), want);
            case ExprKind::Logical: {
                auto l = static_cast<const LogicalExpr*>(e);
                int mark = next;
                int t = alloc();
                expr(l->left.get(), t);
                int j = emit(l->op == TokenType::AND ? OP_JF : OP_JT, t, 0, 0, 0, e->line);
                expr(l->right.get(), t);
                patch(j, here());
                next = mark;
                if (want >= 0) { if (want != t) emit(OP_MOV, want, t, 0, 0, e->line); return want; }
                int d = alloc(); (void)d; return t;     // d == t == mark
            }
            case ExprKind::Conditional: {
                auto c = static_cast<const ConditionalExpr*>(e);
                int mark = next;
                int d = want >= 0 ? want : alloc();
                int m2 = next;
                std::vector<int> toElse; jumpIf(c->condition.get(), false, toElse);
                expr(c->whenTrue.get(), d); next = m2;
                int jend = emit(OP_JMP, 0, 0, 0, 0, e->line);
                patchAll(toElse, here());
                expr(c->whenFalse.get(), d); next = m2;
                patch(jend, here());
                if (want < 0) next = mark + 1; else next = mark;
                return d;
            }
            case ExprKind::Unary: {
                auto u = static_cast<const UnaryExpr*>(e);
                if (u->op != TokenType::MINUS && u->op != TokenType::BANG) fail("unary op");
                int mark = next;
                int a = expr(u->right.get());
                next = mark;
                int d = dst(want);
                emit(u->op == TokenType::MINUS ? OP_NEG : OP_NOT, d, a, 0, 0, e->line);
                return d;
            }
            case ExprKind::Call: return call(static_cast<const CallExpr*>(e), want);
            case ExprKind::Array: {
                auto a = static_cast<const ArrayExpr*>(e);
                int mark = next; int base = next;
                for (auto& el : a->elements) { int r = alloc(); expr(el.get(), r); next = r + 1; }
                next = mark;
                int d = dst(want);
                emit(OP_NEWARR, d, base, static_cast<int>(a->elements.size()), 0, e->line);
                return d;
            }
            case ExprKind::Map: {
                auto m = static_cast<const MapExpr*>(e);
                int mark = next; int base = next;
                for (auto& en : m->entries) {
                    int rk = alloc(); expr(en.key.get(), rk); next = rk + 1;
                    int rv = alloc(); expr(en.value.get(), rv); next = rv + 1;
                }
                next = mark;
                int d = dst(want);
                emit(OP_NEWMAP, d, base, static_cast<int>(m->entries.size()), 0, e->line);
                return d;
            }
            case ExprKind::Index: {
                auto i = static_cast<const IndexExpr*>(e);
                int mark = next;
                if (i->object->exprKind == ExprKind::Variable && lookupLocal(static_cast<const VariableExpr*>(i->object.get())->name) < 0 &&
                    !containsAssign(i->index.get())) {
                    int fi = freeIndex(static_cast<const VariableExpr*>(i->object.get())->name);
                    int x = expr(i->index.get());
                    next = mark;
                    int d = dst(want);
                    emit(OP_INDEXG, d, 0, x, fi, e->line);
                    return d;
                }
                int o = expr(i->object.get());
                if (o < mark && containsAssign(i->index.get())) { int t = alloc(); emit(OP_MOV, t, o, 0, 0, e->line); o = t; }
                int x = expr(i->index.get());
                next = mark;
                int d = dst(want);
                emit(OP_INDEX, d, o, x, 0, e->line);
                return d;
            }
            case ExprKind::IndexSet: {
                auto s = static_cast<const IndexSetExpr*>(e);
                int mark = next;
                int o = expr(s->object.get());
                bool later = containsAssign(s->index.get()) || containsAssign(s->value.get());
                if (o < mark && later) { int t = alloc(); emit(OP_MOV, t, o, 0, 0, e->line); o = t; }
                int x = expr(s->index.get());
                if (x < mark && containsAssign(s->value.get())) { int t = alloc(); emit(OP_MOV, t, x, 0, 0, e->line); x = t; }
                int v = expr(s->value.get());
                emit(OP_SETIDX, o, x, v, 0, e->line);
                // قيمة التعبير = القيمة المُسندة (في السجل v)
                if (want >= 0) { if (want != v) emit(OP_MOV, want, v, 0, 0, e->line); next = mark; return want; }
                if (v < mark) { next = mark; return v; }
                next = mark + 1; if (v != mark) emit(OP_MOV, mark, v, 0, 0, e->line);
                return mark;
            }
            case ExprKind::Get: {
                auto g = static_cast<const GetExpr*>(e);
                if (g->object && g->object->exprKind == ExprKind::Variable) {
                    const std::string& hn = static_cast<const VariableExpr*>(g->object.get())->name;
                    int hl = lookupLocal(hn);
                    if (hn != "super") {
                        Scan sc; sc.expr(e);
                        if (!sc.ok) fail("expression not safe for fallback");
                        int d = dst(want);
                        int xi = addXSite(nullptr, alias(e), sc);
                        P->xsites[xi].head = hn; P->xsites[xi].member = g->name;
                        if (hl >= 0) emit(OP_GETM, d, hl, 0, xi, e->line);                      // كائن/خريطة محلية
                        else { P->xsites[xi].headFree = freeIndex(hn); emit(OP_NSGET, d, 0, 0, xi, e->line); }   // متغيّر حرّ (self...) أو مساحة أسماء
                        return d;
                    }
                }
                return fallbackExpr(e, want);
            }
            case ExprKind::Set: {
                auto g = static_cast<const SetExpr*>(e);
                if (g->object && g->object->exprKind == ExprKind::Variable && pureExpr(g->value.get())) {
                    const std::string& hn = static_cast<const VariableExpr*>(g->object.get())->name;
                    if (hn != "super") {      // Head.field = v: كائن/خريطة/مساحة أسماء؛ وإلا يُعاد تقييمه (نقي) بالمفسّر
                        Scan sc; sc.expr(e);
                        if (!sc.ok) fail("expression not safe for fallback");
                        int mark = next;
                        int v = expr(g->value.get());
                        next = mark;
                        int d = dst(want);
                        int xi = addXSite(nullptr, alias(e), sc);
                        P->xsites[xi].head = hn; P->xsites[xi].member = g->name;
                        int hl = lookupLocal(hn);
                        if (hl >= 0) emit(OP_SETM, d, v, hl, xi, e->line);
                        else { P->xsites[xi].headFree = freeIndex(hn); emit(OP_NSSET, d, v, 0, xi, e->line); }
                        return d;
                    }
                }
                return fallbackExpr(e, want);
            }
            case ExprKind::MethodCall: case ExprKind::CallValue: return fallbackExpr(e, want);
            default: fail("unsupported expression kind #" + std::to_string(static_cast<int>(e->exprKind)));
        }
    }

    static bool needsBindCopy(const Expr* e) {
        switch (e->exprKind) {
            case ExprKind::Literal: case ExprKind::Array: case ExprKind::Map: case ExprKind::Binary: case ExprKind::Unary: return false;
            default: return true;
        }
    }

    int assignExpr(const AssignExpr* a, int want) {
        int r = lookupLocal(a->name);
        if (r >= 0) {
            int mark = next;
            expr(a->value.get(), r);
            next = mark;
            if (needsBindCopy(a->value.get())) emit(OP_COPYB, r, 0, 0, 0, a->line);
            if (want >= 0 && want != r) { emit(OP_MOV, want, r, 0, 0, a->line); return want; }
            return r;
        }
        int mark = next;
        int t = alloc();
        expr(a->value.get(), t);
        if (needsBindCopy(a->value.get())) emit(OP_COPYB, t, 0, 0, 0, a->line);
        emit(OP_STG, 0, t, 0, freeIndex(a->name), a->line);
        next = mark;
        if (want >= 0) { if (want != t) emit(OP_MOV, want, t, 0, 0, a->line); return want; }
        next = mark + 1; return t;
    }

    static int arithOp(TokenType t) {
        switch (t) {
            case TokenType::PLUS: return OP_ADD; case TokenType::MINUS: return OP_SUB; case TokenType::STAR: return OP_MUL;
            case TokenType::SLASH: return OP_DIV; case TokenType::PERCENT: return OP_MOD;
            case TokenType::LESS: return OP_LT; case TokenType::LESS_EQUAL: return OP_LE;
            case TokenType::GREATER: return OP_GT; case TokenType::GREATER_EQUAL: return OP_GE;
            case TokenType::EQUAL_EQUAL: return OP_EQ; case TokenType::BANG_EQUAL: return OP_NE;
            default: return -1;
        }
    }
    static int kOp(int op) {
        switch (op) { case OP_ADD: return OP_ADDK; case OP_SUB: return OP_SUBK; case OP_MUL: return OP_MULK;
                      case OP_DIV: return OP_DIVK; case OP_MOD: return OP_MODK; default: return -1; }
    }

    int binary(const BinaryExpr* b, int want) {
        int op = arithOp(b->op);
        if (op < 0) fail("binary operator");
        int mark = next;
        int a = expr(b->left.get());
        if (a < mark && containsAssign(b->right.get())) { int t = alloc(); emit(OP_MOV, t, a, 0, 0, b->line); a = t; }
        if (isNumLit(b->right.get()) && kOp(op) >= 0) {
            int k = constNum(static_cast<const LiteralExpr*>(b->right.get())->number);
            next = mark; int d = dst(want);
            emit(static_cast<Op>(kOp(op)), d, a, k, 0, b->line);
            return d;
        }
        int c = expr(b->right.get());
        next = mark; int d = dst(want);
        emit(static_cast<Op>(op), d, a, c, 0, b->line);
        return d;
    }

    // يُصدر قفزة عند كون truthiness(e) == sense، ويُسقِط عند العكس.
    void jumpIf(const Expr* e, bool sense, std::vector<int>& out) {
        if (e->exprKind == ExprKind::Logical) {
            auto l = static_cast<const LogicalExpr*>(e);
            bool isAnd = l->op == TokenType::AND;
            if (isAnd == !sense) {           // and + jump-if-false  |  or + jump-if-true
                jumpIf(l->left.get(), sense, out); jumpIf(l->right.get(), sense, out);
            } else {
                std::vector<int> skip;
                jumpIf(l->left.get(), !sense, skip);
                jumpIf(l->right.get(), sense, out);
                patchAll(skip, here());
            }
            return;
        }
        if (e->exprKind == ExprKind::Unary && static_cast<const UnaryExpr*>(e)->op == TokenType::BANG) {
            jumpIf(static_cast<const UnaryExpr*>(e)->right.get(), !sense, out); return;
        }
        if (e->exprKind == ExprKind::Binary) {
            auto b = static_cast<const BinaryExpr*>(e);
            int cmp = -1;
            switch (b->op) {
                case TokenType::LESS: cmp = 0; break; case TokenType::LESS_EQUAL: cmp = 1; break;
                case TokenType::GREATER: cmp = 2; break; case TokenType::GREATER_EQUAL: cmp = 3; break;
                case TokenType::EQUAL_EQUAL: cmp = 4; break; case TokenType::BANG_EQUAL: cmp = 5; break;
                default: break;
            }
            if (cmp >= 0) {
                int mark = next;
                int a = expr(b->left.get());
                if (a < mark && containsAssign(b->right.get())) { int t = alloc(); emit(OP_MOV, t, a, 0, 0, b->line); a = t; }
                bool k = isNumLit(b->right.get());
                int c = k ? constNum(static_cast<const LiteralExpr*>(b->right.get())->number) : expr(b->right.get());
                next = mark;
                int base = sense ? OP_JTLT : OP_JFLT;
                int opc = base + cmp + (k ? (OP_JTLTK - OP_JTLT) : 0);
                out.push_back(emit(static_cast<Op>(opc), a, c, 0, 0, b->line));
                return;
            }
        }
        int mark = next;
        int r = expr(e);
        next = mark;
        out.push_back(emit(sense ? OP_JT : OP_JF, r, 0, 0, 0, e->line));
    }

    int call(const CallExpr* c, int want) {
        const std::string& n = c->callee;
        if (c->isPipelineNode || c->isPipelineRoot) fail("pipeline call");
        static const char* const bad[] = {"Addition", "Subtraction", "Multiplication", "Equal", "libraryImport", "libraryImportUrl", "time", "Set", "RINTWIST"};
        for (auto b : bad) if (n == b) fail("special callee `" + n + "`");
        if (c->args.size() > 200) fail("too many args");
        int mark = next; int base = next;
        for (auto& a : c->args) { int r = alloc(); expr(a.get(), r); next = r + 1; }
        Site s; s.name = n; s.line = c->line;
        s.localReg = n.find('.') == std::string::npos ? lookupLocal(n) : -1;
        if (s.localReg < 0 && n.find('.') == std::string::npos) s.freeIdx = freeIndex(n);
        { std::unordered_map<std::string, int> vis;
          for (auto& sc : scopes) for (auto& kv : sc.names) vis[kv.first] = kv.second;   // الأعمق يغلب بترتيب الاستبدال أدناه
          for (size_t si = 0; si < scopes.size(); si++) for (auto& kv : scopes[si].names) vis[kv.first] = kv.second;
          for (auto& kv : vis) s.visible.push_back(kv); }
        if (n.find('.') == std::string::npos) {     // نداء غير منقّط: لا يحتاج بيئة النداء من المحليات إلا اسم الدالة نفسه
            s.visible.clear(); if (s.localReg >= 0) s.visible.push_back({n, s.localReg});
        }
        if (n.find('.') != std::string::npos) {     // نداء منقّط: لا يحتاج من المحليات إلا رأس المسار
            s.dotted = true; s.head = n.substr(0, n.find('.')); s.headLocal = lookupLocal(s.head);
            if (s.headLocal < 0 && s.head != "super") s.headFree = freeIndex(s.head);
            s.plainDot = n.find('.', s.head.size() + 1) == std::string::npos && s.head != "super" && s.head != "time" && s.head != "Set";
            if (s.plainDot) s.member = n.substr(s.head.size() + 1);
            s.visible.clear(); if (s.headLocal >= 0) s.visible.push_back({s.head, s.headLocal});
        }
        P->sites.push_back(s);
        next = mark;
        int d = dst(want);
        emit(OP_CALL, d, base, static_cast<int>(c->args.size()), static_cast<int>(P->sites.size()) - 1, c->line);
        if (P->nregs < base + static_cast<int>(c->args.size())) P->nregs = base + static_cast<int>(c->args.size());
        return d;
    }

    // ---- مسار بديل: تنفيذ عقدة بالمفسّر الشجري عبر بيئة مرآة ----
    int addXSite(const StmtPtr& st, const ExprPtr& ex, const Scan& sc) {
        Proto::XSite x; x.st = st; x.ex = ex;
        std::unordered_map<std::string, int> vis;
        for (size_t si = 0; si < scopes.size(); si++) for (auto& kv : scopes[si].names) vis[kv.first] = kv.second;
        for (auto& kv : vis) if (sc.names.count(kv.first)) x.vis.push_back(kv);
        P->xsites.push_back(std::move(x));
        return static_cast<int>(P->xsites.size()) - 1;
    }
    static StmtPtr alias(const Stmt* s) { return StmtPtr(std::shared_ptr<Stmt>(), const_cast<Stmt*>(s)); }
    static ExprPtr alias(const Expr* e) { return ExprPtr(std::shared_ptr<Expr>(), const_cast<Expr*>(e)); }
    int fallbackExpr(const Expr* e, int want) {
        Scan sc; sc.expr(e);
        if (!sc.ok) fail("expression not safe for fallback");
        int mark = next;
        int d = dst(want);
        emit(OP_EVAL, d, 0, 0, addXSite(nullptr, alias(e), sc), e->line);
        (void)mark;
        return d;
    }
    void fallbackStmt(const Stmt* s) {
        Scan sc; sc.stmt(s);
        if (!sc.ok) fail("statement not safe for fallback");
        int mark = next;
        int t = alloc();
        int skip = 3 + (returnType.empty() ? 0 : 1);
        emit(OP_EXEC, t, skip, 0, addXSite(alias(s), nullptr, sc), s->line);
        if (loops.empty()) { emit(OP_TRAPB, 0, 0, 0, 0, s->line); emit(OP_TRAPC, 0, 0, 0, 0, s->line); }
        else { loops.back().brk.push_back(emit(OP_JMP, 0, 0, 0, 0, s->line)); loops.back().cont.push_back(emit(OP_JMP, 0, 0, 0, 0, s->line)); }
        if (!returnType.empty()) emit(OP_CHKRET, t, 0, 0, 0, s->line);
        emit(OP_RET, t, 0, 0, 0, s->line);
        next = mark;
    }

    // ---- العبارات ----
    void exprStmt(const Expr* e) {
        int mark = next;
        if (e->exprKind == ExprKind::Assign) {
            auto a = static_cast<const AssignExpr*>(e);
            int lr = lookupLocal(a->name);
            if (lr >= 0 && a->value && a->value->exprKind == ExprKind::Binary) {
                auto b = static_cast<const BinaryExpr*>(a->value.get());
                if (b->op == TokenType::PLUS && b->left && b->left->exprKind == ExprKind::Variable &&
                    static_cast<const VariableExpr*>(b->left.get())->name == a->name && !isNumLit(b->right.get()) && !containsAssign(b->right.get())) {   // المحلي لا يستطيع أي نداء تغييره (لا lambdas) فلا حاجة لنقاء الطرف الأيمن
                    int r = expr(b->right.get());
                    emit(OP_APPL, lr, r, 0, 0, e->line);
                    next = mark; return;
                }
            }
            if (lr < 0 && a->value && a->value->exprKind == ExprKind::Binary) {
                auto b = static_cast<const BinaryExpr*>(a->value.get());
                if (b->op == TokenType::PLUS && b->left && b->left->exprKind == ExprKind::Variable &&
                    static_cast<const VariableExpr*>(b->left.get())->name == a->name && appendPure(b->right.get())) {
                    int r = expr(b->right.get());
                    emit(OP_APPG, 0, r, 0, freeIndex(a->name), e->line);
                    next = mark; return;
                }
            }
        }
        expr(e);
        next = mark;
    }

    void block(const std::vector<StmtPtr>& v) {
        pushScope();
        for (auto& s : v) stmt(s.get());
        popScope();
    }

    void stmt(const Stmt* s) {
        if (!s) return;
        switch (s->stmtKind) {
            case StmtKind::ExpressionStmt: exprStmt(static_cast<const ExpressionStmt*>(s)->expr.get()); return;
            case StmtKind::BlockStmt: block(static_cast<const BlockStmt*>(s)->statements); return;
            case StmtKind::LetStmt: {
                auto l = static_cast<const LetStmt*>(s);
                if (l->elseBlock || l->ttl) fail("let with else/ttl");
                auto it = scopes.back().names.find(l->name);
                bool existing = it != scopes.back().names.end();
                int r = existing ? it->second : alloc();
                int keep = next;
                if (l->initializer) {
                    expr(l->initializer.get(), r);
                    next = keep;
                    if (needsBindCopy(l->initializer.get())) emit(OP_COPYB, r, 0, 0, 0, s->line);
                } else emit(OP_LDNIL, r, 0, 0, 0, s->line);
                if (!l->typeName.empty()) {
                    P->hasTypes = true;
                    emit(OP_CHKTYPE, r, strIndex(l->typeName), strIndex("variable `" + l->name + "`"), 0, s->line);
                }
                if (!existing) declare(l->name, r);
                return;
            }
            case StmtKind::IfStmt: {
                auto i = static_cast<const IfStmt*>(s);
                std::vector<int> toElse; jumpIf(i->condition.get(), false, toElse);
                stmt(i->thenBranch.get());
                if (i->elseBranch) {
                    int j = emit(OP_JMP, 0, 0, 0, 0, s->line);
                    patchAll(toElse, here());
                    stmt(i->elseBranch.get());
                    patch(j, here());
                } else patchAll(toElse, here());
                return;
            }
            case StmtKind::WhileStmt: {
                auto w = static_cast<const WhileStmt*>(s);
                loops.push_back({});
                int jcond = emit(OP_JMP, 0, 0, 0, 0, s->line);
                int body = here();
                stmt(w->body.get());
                int condPos = here();
                patch(jcond, condPos);
                std::vector<int> back; jumpIf(w->condition.get(), true, back); patchAll(back, body);
                Loop lp = std::move(loops.back()); loops.pop_back();
                for (int j : lp.cont) patch(j, condPos);
                if (w->doneBlock) stmt(w->doneBlock.get());
                for (int j : lp.brk) patch(j, here());
                return;
            }
            case StmtKind::ForStmt: {
                auto f = static_cast<const ForStmt*>(s);
                pushScope();
                if (f->initializer) stmt(f->initializer.get());
                loops.push_back({});
                int jcond = emit(OP_JMP, 0, 0, 0, 0, s->line);
                int body = here();
                stmt(f->body.get());
                int contPos = here();
                if (f->increment) exprStmt(f->increment.get());
                int condPos = here();
                patch(jcond, condPos);
                if (f->condition) { std::vector<int> back; jumpIf(f->condition.get(), true, back); patchAll(back, body); }
                else emit(OP_JMP, 0, 0, 0, body, s->line);
                Loop lp = std::move(loops.back()); loops.pop_back();
                for (int j : lp.cont) patch(j, contPos);
                if (f->doneBlock) stmt(f->doneBlock.get());
                for (int j : lp.brk) patch(j, here());
                popScope();
                return;
            }
            case StmtKind::BreakStmt: if (loops.empty()) fail("break outside loop"); loops.back().brk.push_back(emit(OP_JMP, 0, 0, 0, 0, s->line)); return;
            case StmtKind::ContinueStmt: if (loops.empty()) fail("continue outside loop"); loops.back().cont.push_back(emit(OP_JMP, 0, 0, 0, 0, s->line)); return;
            case StmtKind::ReturnStmt: {
                auto r = static_cast<const ReturnStmt*>(s);
                int mark = next;
                int reg;
                if (r->value) reg = expr(r->value.get());
                else { reg = alloc(); emit(OP_LDNIL, reg, 0, 0, 0, s->line); }
                if (!returnType.empty()) emit(OP_CHKRET, reg, 0, 0, 0, s->line);
                emit(OP_RET, reg, 0, 0, 0, s->line);
                next = mark;
                return;
            }
            case StmtKind::PrintStmt: {
                auto p = static_cast<const PrintStmt*>(s);
                if (p->sep || p->end || p->ifCond || p->level || p->label || p->repeatN || p->pretty || p->upper || p->lower || p->width || p->align || p->fx) {
                    fallbackStmt(s); return;
                }
                int mark = next; int base = next;
                for (auto& e : p->exprs) { int r = alloc(); expr(e.get(), r); next = r + 1; }
                emit(OP_PRINT, 0, base, static_cast<int>(p->exprs.size()), 0, s->line);
                next = mark;
                return;
            }
            case StmtKind::ForInStmt: case StmtKind::TryCatchStmt: case StmtKind::ThrowStmt: fallbackStmt(s); return;
            default: fail(std::string("unsupported statement kind #") + std::to_string(static_cast<int>(s->stmtKind)));
        }
    }

    std::shared_ptr<Proto> compileFunction(const FunctionStmt& d) {
        if (!d.body) fail("no body");
        if (d.minArgs >= 0 || !d.access.empty() || d.isStatic || d.isAbstract || d.accessorKind != 0) fail("method/default-params");
        if (d.params.size() > 200) fail("too many params");
        P->name = d.name; fnName = d.name; returnType = d.returnType;
        P->nparams = static_cast<int>(d.params.size());
        for (auto& t : d.paramTypes) if (!t.empty()) P->hasTypes = true;
        pushScope();
        for (auto& p : d.params) { int r = alloc(); declare(p, r); }
        for (auto& s : d.body->statements) stmt(s.get());
        if (!returnType.empty()) { int t = alloc(); emit(OP_LDNIL, t, 0, 0, 0, d.line); emit(OP_CHKRET, t, 0, 0, 0, d.line); emit(OP_RET, t, 0, 0, 0, d.line); }
        else emit(OP_RETNIL, 0, 0, 0, 0, d.line);
        popScope();
        return P;
    }
    std::shared_ptr<Proto> compileRegion(const Stmt* loop) {
        P->isRegion = true; P->name = "<loop>";
        pushScope();
        stmt(loop);
        emit(OP_END, 0, 0, 0, 0, loop->line);
        popScope();
        return P;
    }
};

} // namespace fastimpl
} // namespace rin

// ============================================================================
//  الجزء الثاني: المنفّذ + نقاط الدخول
// ============================================================================
namespace rin {
namespace fastimpl {

struct Frame {
    Proto* p = nullptr;
    const Ins* pc = nullptr;
    FV* base = nullptr;
    FV* retDst = nullptr;
    Environment* env0 = nullptr;
    std::shared_ptr<Callable> fn;
    Value** slots = nullptr;
    Value* own[kMaxFree];
    bool prevMain = true;
    bool counted = false;      // زاد callDepth لهذا الإطار
    uint32_t epoch = 0;
    int callLine = 0;          // سطر موضع النداء (يستعمله فحص نوع الإرجاع كما في callFunction)
};

} // namespace fastimpl

struct Interpreter::Fast {
    using Frame = fastimpl::Frame;
    fastimpl::FV* stack = nullptr;
    size_t cap = 0, top = 0, hi = 0;
    std::deque<Frame> frames;
    std::unordered_map<const Stmt*, std::shared_ptr<fastimpl::Proto>> regions;   // nullptr = غير مؤهَّلة
    Value tmp;                       // قيمة مؤقتة (RINTWIST)
    int entryLine = 0;
    bool trace = false;
    long nCalls = 0, nFnCompiled = 0, nFnSkipped = 0, nRegionRuns = 0, nRegionCompiled = 0, nRegionSkipped = 0;
    std::vector<std::string> skipReasons;

    Fast() {
        cap = 1u << 20;
        stack = static_cast<fastimpl::FV*>(std::calloc(cap, sizeof(fastimpl::FV)));   // 0 = TNIL
        const char* t = std::getenv("RIN_FAST_TRACE");
        trace = t && t[0] == '1';
    }
    ~Fast() {
        if (const char* st = std::getenv("RIN_FAST_STATS")) if (st[0] == '1')
            std::fprintf(stderr, "RinFast: functions compiled=%ld skipped=%ld | loops compiled=%ld skipped=%ld runs=%ld | calls=%ld\n",
                         nFnCompiled, nFnSkipped, nRegionCompiled, nRegionSkipped, nRegionRuns, nCalls);
        for (size_t i = 0; i < hi && i < cap; i++) fastimpl::releaseFV(stack[i]);
        std::free(stack);
    }

    // ---------- بوابة الأمان: كل ما يغيّر دلالات القراءة/الإسناد/النداء يُعطّل المحرك ----------
    static Fast* ensure(std::shared_ptr<Fast>& slot, bool& enabled) {
        if (!slot) {
            const char* e = std::getenv("RIN_FAST");
            if (e && e[0] == '0') { enabled = false; return nullptr; }
            slot = std::make_shared<Fast>();
        }
        return slot.get();
    }
    static bool gate(Interpreter* I) {
        // الحاويات/المساحات الاسمية مسموحة: الإسناد لحقولها يمرّ عبر assignStateAware (state/hooks/ttl) والنداء المنقّط عبر invokeCallee.
        return !I->liveActive_ && !I->autoloadActive_ && !I->magicActive_ && !I->linksExist_ && !I->vmEnabled_ &&
               !I->activeFlowSession_ && !I->depTracker_ && I->execBudget_ == 0;
    }

    void note(const std::string& s) {
        if (trace) std::fprintf(stderr, "[rin-fast] %s\n", s.c_str());
        if (skipReasons.size() < 64) skipReasons.push_back(s);
    }

    fastimpl::Proto* protoFor(const FunctionStmt* d) {
        if (d->fastState == 1) return static_cast<fastimpl::Proto*>(d->fastProto.get());
        if (d->fastState == 2) return nullptr;
        try {
            fastimpl::Comp c;
            auto pr = c.compileFunction(*d);
            d->fastProto = pr; d->fastState = 1; nFnCompiled++;
            if (trace) std::fprintf(stderr, "[rin-fast] compiled fn %s (%zu ins, %d regs)\n", d->name.c_str(), pr->code.size(), pr->nregs);
            return pr.get();
        } catch (fastimpl::Fail& f) {
            d->fastState = 2; nFnSkipped++; note("skip fn " + d->name + ": " + f.why);
        } catch (std::exception& e) {
            d->fastState = 2; nFnSkipped++; note("skip fn " + d->name + ": " + e.what());
        }
        return nullptr;
    }

    // ---------- أدوات بطيئة ----------
    EnvPtr mirror(Environment* env0, const std::vector<std::pair<std::string, int>>& vis, fastimpl::FV* R) {
        auto e = std::make_shared<Environment>(env0->shared_from_this());
        for (auto& kv : vis) e->define(kv.first, fastimpl::fvToValue(R[kv.second]));
        return e;
    }

    [[noreturn]] void depthError(Interpreter* I, int line) {
        auto d = diagErr(diag::Code::E0035_RuntimeError, line,
                         "maximum function call depth exceeded (" + std::to_string(I->maxCallDepth_) + ")");
        d.diagnostic->withReason("this is almost always unbounded recursion (a missing base case)")
         .withHint("check that every recursive path in this function eventually returns without calling itself again");
        throw d;
    }

    static void resolveSite(Interpreter* I, fastimpl::Site& s) {
        using namespace fastimpl;
        s.owner = I; s.stamp = I->natives.size(); s.nat = nullptr; s.intr = IN_NONE;
        bool special = s.name.compare(0, 4, "time") == 0 || s.name.compare(0, 3, "Set") == 0;
        auto it = I->natives.find(s.name);
        if (it != I->natives.end() && !special) {
            s.kind = SK_NATIVE; s.nat = &it->second;
            const std::string& n = s.name;
            if (n == "abs") s.intr = IN_ABS; else if (n == "sqrt") s.intr = IN_SQRT; else if (n == "floor") s.intr = IN_FLOOR;
            else if (n == "ceil") s.intr = IN_CEIL; else if (n == "round") s.intr = IN_ROUND; else if (n == "pow") s.intr = IN_POW;
            else if (n == "sin") s.intr = IN_SIN; else if (n == "cos") s.intr = IN_COS; else if (n == "min") s.intr = IN_MIN;
            else if (n == "max") s.intr = IN_MAX; else if (n == "len") s.intr = IN_LEN; else if (n == "push") s.intr = IN_PUSH;
        } else s.kind = SK_VAR;
    }

    Value* findFree(Frame* f, int k) {
        fastimpl::Proto* P = f->p;
        const std::string& name = P->frees[k];
        if (f->own[k]) return f->own[k];
        Value* p = nullptr; bool direct = false;
        { auto it = f->env0->values.find(name); if (it != f->env0->values.end()) { p = &it->second; direct = true; } }
        if (!p) p = f->env0->lookup(name);
        if (!p) return nullptr;
        if (direct) { f->slots[k] = p; P->gOwn[k] = true; } else f->own[k] = p;
        return p;
    }
    Value* resolveFree(Interpreter* I, Frame* f, int k, int line, bool forWrite) {
        using namespace fastimpl;
        Proto* P = f->p;
        const std::string& name = P->frees[k];
        Value* p = findFree(f, k);
        if (!p) {
            if (!forWrite && name == "RINTWIST") { tmp = I->rintwistValue(); return &tmp; }
            auto e = mirror(f->env0, P->localNames, f->base);
            throw I->undefinedVariableErr(name, line, e);
        }
        return p;
    }

    // إسناد متغيّر حرّ: بلا حاويات => كتابة مباشرة؛ معها => assignStateAware نفسها التي يستعملها المفسّر (state/fixed/on update/ttl).
    static void storeFree(Interpreter* I, Frame* f, Value* sp, int k, const Value& nv, int line) {
        const bool direct = f->p->gOwn[k] && f->slots[k] == sp;      // الحقل في بيئة الدالة نفسها (المالك = env0)
        if (direct) {
            if (I->containers.empty()) *sp = nv; else I->assignStateAware(f->env0, f->p->frees[k], nv, line);
            return;
        }
        // نفس مسار تقييم Assign في المفسّر: findOwner (محلي ← link ← أب) ثم assignStateAware؛ ولا مالك مع وجود القراءة = link للقراءة فقط
        const std::string& name = f->p->frees[k];
        std::string on;
        Environment* owner = f->env0->findOwner(name, &on);
        if (!owner && f->env0->lookup(name)) {
            throw I->errWithReason(diag::Code::E0035_RuntimeError, line,
                                   "cannot assign `" + name + "`: it comes from a read-only link",
                                   "the container was linked with `readonly`; use `link to=...;` (without `readonly`) to allow writes");
        }
        if (!owner) { auto e = f->env0->shared_from_this(); throw I->undefinedVariableErr(name, line, e); }
        if (I->containers.empty() && owner == f->env0) { *sp = nv; return; }
        I->assignStateAware(owner, on, nv, line);
    }
    // هل يجب تجنّب الإلحاق في المكان؟ (حقل حاوية، أو لا مالك قابل للكتابة) — مثل tryAppendInPlace
    static bool ownerIsContainer(Interpreter* I, Frame* f, int k) {
        Environment* owner = (f->p->gOwn[k] && f->slots[k]) ? f->env0 : f->env0->findOwner(f->p->frees[k]);
        if (!owner) return true;
        for (auto& kv : I->containers) if (kv.second.get() == owner) return true;
        return false;
    }

    // قراءة/كتابة عضو على كائن أو خريطة بنفس منطق evaluate(Get/Set) بعد أن عُرف أن الرأس متغيّر حقيقي
    bool getMember(Interpreter* I, Frame* f, Value& obj, const std::string& member, int line, fastimpl::FV& dst) {
        if (obj.type == Value::Type::INSTANCE) {
            Value cp = obj;
            Value r = I->readMember(cp, member, f->env0->shared_from_this(), line);
            fastimpl::fvSet(dst, fastimpl::fvFromValue(std::move(r)));
            return true;
        }
        if (obj.type == Value::Type::MAP) {
            for (auto& kv : *obj.map)
                if (kv.first.type == Value::Type::STRING && kv.first.str == member) { fastimpl::fvSetValue(dst, kv.second); return true; }
            fastimpl::fvSetValue(dst, Value::nil());
            return true;
        }
        return false;
    }
    bool setMember(Interpreter* I, Frame* f, Value& obj, const std::string& member, const Value& val, int line, fastimpl::FV& dst) {
        if (obj.type == Value::Type::INSTANCE) {
            Value cp = obj, v = val;
            Value wr = I->writeMember(cp, member, v, f->env0->shared_from_this(), line);
            fastimpl::fvSet(dst, fastimpl::fvFromValue(std::move(wr)));
            return true;
        }
        if (obj.type == Value::Type::MAP) {
            bool done = false;
            for (auto& kv : *obj.map)
                if (kv.first.type == Value::Type::STRING && kv.first.str == member) { kv.second = val; done = true; break; }
            if (!done) obj.map->push_back({Value::string(member), val});
            fastimpl::fvSetValue(dst, val);
            return true;
        }
        return false;
    }

    static bool slowCmp(Interpreter* I, vm::Op op, const fastimpl::FV& a, const fastimpl::FV& b, int line) {
        Value l = fastimpl::fvToValue(a), r = fastimpl::fvToValue(b);
        return I->vmBinary(static_cast<int>(op), l, r, line).isTruthy();
    }
    static void slowBin(Interpreter* I, vm::Op op, fastimpl::FV& dst, const fastimpl::FV& a, const fastimpl::FV& b, int line) {
        Value l = fastimpl::fvToValue(a), r = fastimpl::fvToValue(b);
        Value res = I->vmBinary(static_cast<int>(op), l, r, line);
        fastimpl::fvSet(dst, fastimpl::fvFromValue(std::move(res)));
    }

    static void indexInto(Interpreter* I, fastimpl::FV& dst, Value& obj, const fastimpl::FV& idx, int line) {
        using namespace fastimpl;
        if (idx.t == TNUM) {
            if (obj.type == Value::Type::ARRAY) {
                long i = static_cast<long>(idx.d);
                if (i >= 0 && static_cast<size_t>(i) < obj.array->size()) { fvSetValue(dst, (*obj.array)[static_cast<size_t>(i)]); return; }
            } else if (obj.type == Value::Type::STRING) {
                long i = static_cast<long>(idx.d);
                if (i >= 0 && static_cast<size_t>(i) < obj.str.size()) {
                    fvSet(dst, fvFromValue(Value::string(std::string(1, obj.str[static_cast<size_t>(i)])))); return;
                }
            }
        }
        Value iv = fvToValue(idx);
        Value r = I->fastIndex(obj, iv, line);
        fvSet(dst, fvFromValue(std::move(r)));
    }

    static void callNative(Interpreter* I, const Interpreter::NativeFn& fn, const std::string& name, std::vector<Value>& av, int line, Value& out) {
        try {
            out = fn(av, line);
        } catch (const std::bad_alloc&) {
            throw I->errWithReason(diag::Code::E0035_RuntimeError, line, "out of memory in `" + name + "`",
                                   "the requested size is too large to allocate");
        } catch (const std::exception& ex) {
            throw I->errWithReason(diag::Code::E0035_RuntimeError, line, "internal error in `" + name + "`: " + ex.what(),
                                   "a built-in function failed on these arguments");
        }
    }

    // ---------- المنفّذ ----------
    // يشغّل p بدءاً من الإطار الأول (base: السجلات؛ الوسائط موضوعة مسبقاً). يعيد: 0 = انتهى بلا قيمة (END/RETNIL)، 1 = أعاد قيمة في out.
    int run(Interpreter* I, fastimpl::Proto* p0, Environment* env0, const std::shared_ptr<Callable>& fn0, fastimpl::FV* base0, fastimpl::FV& out);

    int execAndFinish(Interpreter* I, fastimpl::Proto* p, Environment* env0, const std::shared_ptr<Callable>& fn, size_t baseIdx, fastimpl::FV& out) {
        FastGuard guard(I);
        size_t savedTop = top;
        size_t savedFrames = frames.size();
        int savedDepth = I->callDepth;
        bool savedMain = g_codeInMain;
        fastimpl::FV* base = stack + baseIdx;
        try {
            int r = run(I, p, env0, fn, base, out);
            top = savedTop; g_codeInMain = savedMain; I->callDepth = savedDepth;
            return r;
        } catch (...) {
            // فكّ الإطارات المتبقية وتنظيف سجلاتها
            while (frames.size() > savedFrames) {
                Frame& f = frames.back();
                for (int i = 0; i < f.p->nregs; i++) if (f.base[i].t == fastimpl::TOBJ) { fastimpl::releaseFV(f.base[i]); f.base[i] = fastimpl::fvNil(); }
                frames.pop_back();
            }
            top = savedTop; g_codeInMain = savedMain; I->callDepth = savedDepth;
            throw;
        }
    }
};

namespace fastimpl {
// (يُستعمل داخل run فقط)
static inline void clearRegs(FV* R, int n) {
    for (int i = 0; i < n; i++) if (R[i].t == TOBJ) { releaseFV(R[i]); R[i] = fvNil(); }
}
} // namespace fastimpl

int Interpreter::Fast::run(Interpreter* I, fastimpl::Proto* p0, Environment* env0, const std::shared_ptr<Callable>& fn0, fastimpl::FV* base0, fastimpl::FV& out) {
    using namespace fastimpl;
    const size_t entryFrames = frames.size();
    Frame* f; const Ins* code; const Ins* pc; FV* R; Proto* P; FV* Kc; Value** slots;

    auto initFrame = [&](Frame& fr, Proto* p, Environment* env, const std::shared_ptr<Callable>& fn, FV* base) {
        fr.epoch = I->fastEpoch_;
        fr.p = p; fr.pc = p->code.data(); fr.base = base; fr.retDst = nullptr; fr.env0 = env; fr.fn = fn;
        size_t endIdx = static_cast<size_t>(base - stack) + static_cast<size_t>(p->nregs) + 8;
        if (endIdx > hi) hi = endIdx;
        // ذاكرة تخزين مشتركة للدوال العامة (بيئتها الجذر): تجنّب البحث بالاسم في كل نداء
        // (يُخزَّن في p->gSlots كل حقل وُجد مباشرةً في بيئة الدالة نفسها: لا يمكن أن يظلّله تعريف أقرب؛ والحذف يُبطل عبر fastEpoch_)
        if (env && !p->frees.empty()) {
            if (p->gOwner != this || p->gEnv != env || p->gEpoch != I->fastEpoch_ || p->gEnvW.expired()) {
                p->gOwner = this; p->gEnv = env; p->gEnvW = env->weak_from_this(); p->gEpoch = I->fastEpoch_;
                for (int i = 0; i < kMaxFree; i++) { p->gSlots[i] = nullptr; p->gOwn[i] = false; }
            }
            fr.slots = p->gSlots;
        } else fr.slots = p->gSlots;
        for (size_t i = 0; i < p->frees.size(); i++) fr.own[i] = nullptr;
    };
#define EPOCHCHK() do { if (f->epoch != I->fastEpoch_) { f->epoch = I->fastEpoch_; \
        for (size_t i_ = 0; i_ < P->frees.size(); i_++) { f->own[i_] = nullptr; P->gSlots[i_] = nullptr; P->gOwn[i_] = false; } P->gEpoch = I->fastEpoch_; } } while (0)
#define LOADF() do { P = f->p; code = P->code.data(); pc = f->pc; R = f->base; Kc = P->consts.data(); slots = f->slots; \
                     top = static_cast<size_t>(R - stack) + static_cast<size_t>(P->nregs); EPOCHCHK(); } while (0)

    frames.emplace_back();
    f = &frames.back();
    initFrame(*f, p0, env0, fn0, base0);
    f->callLine = entryLine;
    LOADF();

    for (;;) {
        const Ins& in = *pc++;
        switch (in.op) {
        case OP_MOV: fvCopy(R[in.a], R[in.b]); break;
        case OP_LDK: fvCopy(R[in.a], Kc[in.k]); break;
        case OP_LDNIL: { FV& d = R[in.a]; if (d.t == TOBJ) releaseFV(d); d.t = TNIL; d.u = 0; break; }
        case OP_LDTRUE: fvSetBool(R[in.a], true); break;
        case OP_LDFALSE: fvSetBool(R[in.a], false); break;

#define ARITH(NAME, EXPR, VMOP) \
        case OP_##NAME: { const FV& x = R[in.b]; const FV& y = R[in.c]; \
            if (x.t == TNUM && y.t == TNUM) { double r = EXPR; fvSetNum(R[in.a], r); } \
            else slowBin(I, vm::Op::VMOP, R[in.a], x, y, in.line); break; } \
        case OP_##NAME##K: { const FV& x = R[in.b]; const FV& y = Kc[in.c]; \
            if (x.t == TNUM) { double r = EXPR; fvSetNum(R[in.a], r); } \
            else slowBin(I, vm::Op::VMOP, R[in.a], x, y, in.line); break; }
#define DIVLIKE(NAME, EXPR, VMOP) \
        case OP_##NAME: { const FV& x = R[in.b]; const FV& y = R[in.c]; \
            if (x.t == TNUM && y.t == TNUM && y.d != 0.0) { double r = EXPR; fvSetNum(R[in.a], r); } \
            else slowBin(I, vm::Op::VMOP, R[in.a], x, y, in.line); break; } \
        case OP_##NAME##K: { const FV& x = R[in.b]; const FV& y = Kc[in.c]; \
            if (x.t == TNUM && y.d != 0.0) { double r = EXPR; fvSetNum(R[in.a], r); } \
            else slowBin(I, vm::Op::VMOP, R[in.a], x, y, in.line); break; }
        ARITH(ADD, x.d + y.d, Add)
        ARITH(SUB, x.d - y.d, Sub)
        ARITH(MUL, x.d * y.d, Mul)
        DIVLIKE(DIV, x.d / y.d, Div)
        DIVLIKE(MOD, std::fmod(x.d, y.d), Mod)

#define CMPV(NAME, OPX, VMOP) \
        case OP_##NAME: { const FV& x = R[in.b]; const FV& y = R[in.c]; \
            if (x.t == TNUM && y.t == TNUM) fvSetBool(R[in.a], x.d OPX y.d); \
            else { bool t = slowCmp(I, vm::Op::VMOP, x, y, in.line); fvSetBool(R[in.a], t); } break; }
        CMPV(LT, <, Lt) CMPV(LE, <=, Le) CMPV(GT, >, Gt) CMPV(GE, >=, Ge) CMPV(EQ, ==, Eq) CMPV(NE, !=, Ne)

        case OP_NEG: {
            const FV& x = R[in.b];
            if (x.t == TNUM) fvSetNum(R[in.a], -x.d);
            else { Value v = fvToValue(x); Value r = I->fastNeg(v, in.line); fvSet(R[in.a], fvFromValue(std::move(r))); }
            break;
        }
        case OP_NOT: { bool t = !fvTruthy(R[in.b]); fvSetBool(R[in.a], t); break; }
        case OP_JMP: pc = code + in.k; break;
        case OP_JT: if (fvTruthy(R[in.a])) pc = code + in.k; break;
        case OP_JF: if (!fvTruthy(R[in.a])) pc = code + in.k; break;

#define JC(NAME, SENSE, KB, CMP, VMOP) \
        case OP_##NAME: { const FV& x = R[in.a]; const FV& y = (KB) ? Kc[in.b] : R[in.b]; bool t; \
            if (x.t == TNUM && y.t == TNUM) t = (x.d CMP y.d); else t = slowCmp(I, vm::Op::VMOP, x, y, in.line); \
            if (t == (SENSE)) pc = code + in.k; break; }
        JC(JTLT, true, false, <, Lt) JC(JTLE, true, false, <=, Le) JC(JTGT, true, false, >, Gt) JC(JTGE, true, false, >=, Ge) JC(JTEQ, true, false, ==, Eq) JC(JTNE, true, false, !=, Ne)
        JC(JFLT, false, false, <, Lt) JC(JFLE, false, false, <=, Le) JC(JFGT, false, false, >, Gt) JC(JFGE, false, false, >=, Ge) JC(JFEQ, false, false, ==, Eq) JC(JFNE, false, false, !=, Ne)
        JC(JTLTK, true, true, <, Lt) JC(JTLEK, true, true, <=, Le) JC(JTGTK, true, true, >, Gt) JC(JTGEK, true, true, >=, Ge) JC(JTEQK, true, true, ==, Eq) JC(JTNEK, true, true, !=, Ne)
        JC(JFLTK, false, true, <, Lt) JC(JFLEK, false, true, <=, Le) JC(JFGTK, false, true, >, Gt) JC(JFGEK, false, true, >=, Ge) JC(JFEQK, false, true, ==, Eq) JC(JFNEK, false, true, !=, Ne)

        case OP_LDG: {
            Value* sp = slots[in.k];
            if (!sp) sp = resolveFree(I, f, in.k, in.line, false);
            fvSetValue(R[in.a], *sp);
            break;
        }
        case OP_STG: {
            Value* sp = slots[in.k];
            if (!sp) sp = resolveFree(I, f, in.k, in.line, true);
            const FV& v = R[in.b];
            if (!(f->p->gOwn[in.k] && I->containers.empty() && f->slots[in.k] == sp)) { Value nv = fvToValue(v); storeFree(I, f, sp, in.k, nv, in.line); break; }
            if (v.t == TNUM) { if (sp->type == Value::Type::NUMBER) sp->number = v.d; else *sp = Value::num(v.d); }
            else *sp = fvToValue(v);
            break;
        }
        case OP_APPG: {
            Value* sp = slots[in.k];
            if (!sp) sp = resolveFree(I, f, in.k, in.line, true);
            const FV& v = R[in.b];
            if (!(f->p->gOwn[in.k] && I->containers.empty() && f->slots[in.k] == sp) && ownerIsContainer(I, f, in.k)) {      // حقل حاوية: لا إلحاق في المكان (مثل tryAppendInPlace)
                Value l = *sp, r = fvToValue(v);
                Value res = I->vmBinary(static_cast<int>(vm::Op::Add), l, r, in.line);
                storeFree(I, f, sp, in.k, res, in.line);
                break;
            }
            if (sp->type == Value::Type::STRING) {
                if (v.t == TOBJ && v.o->v.type == Value::Type::STRING) sp->str += v.o->v.str;
                else sp->str += fvToValue(v).toDisplayString();
            } else {
                Value l = *sp, r = fvToValue(v);
                *sp = I->vmBinary(static_cast<int>(vm::Op::Add), l, r, in.line);
            }
            break;
        }
        case OP_APPL: {
            FV& d = R[in.a]; const FV& v = R[in.b];
            if (d.t == TNUM && v.t == TNUM) { d.d += v.d; break; }
            if (d.t == TOBJ && d.o->v.type == Value::Type::STRING) {
                if (v.t == TOBJ && v.o->v.type == Value::Type::STRING) {
                    if (v.o == d.o) { std::string cp = v.o->v.str; if (d.o->rc == 1) d.o->v.str += cp; else fvSet(d, fvFromValue(Value::string(d.o->v.str + cp))); }
                    else if (d.o->rc == 1) d.o->v.str += v.o->v.str;
                    else fvSet(d, fvFromValue(Value::string(d.o->v.str + v.o->v.str)));
                } else {
                    std::string add = fvToValue(v).toDisplayString();
                    if (d.o->rc == 1) d.o->v.str += add; else fvSet(d, fvFromValue(Value::string(d.o->v.str + add)));
                }
                break;
            }
            slowBin(I, vm::Op::Add, d, d, v, in.line);
            break;
        }
        case OP_INDEX: {
            FV& o = R[in.b];
            if (o.t == TOBJ) {
                Box* keep = o.o; keep->rc++;
                try { indexInto(I, R[in.a], keep->v, R[in.c], in.line); } catch (...) { if (--keep->rc == 0) boxFree(keep); throw; }
                if (--keep->rc == 0) boxFree(keep);
            } else { Value ov = fvToValue(o); indexInto(I, R[in.a], ov, R[in.c], in.line); }
            break;
        }
        case OP_INDEXG: {
            Value* sp = slots[in.k];
            if (!sp) sp = resolveFree(I, f, in.k, in.line, false);
            indexInto(I, R[in.a], *sp, R[in.c], in.line);
            break;
        }
        case OP_SETIDX: {
            FV& o = R[in.a]; const FV& x = R[in.b]; const FV& v = R[in.c];
            if (o.t == TOBJ && o.o->v.type == Value::Type::ARRAY && x.t == TNUM) {
                ArrayData& arr = *o.o->v.array;
                long i = static_cast<long>(x.d);
                if (i >= 0 && static_cast<size_t>(i) < arr.size()) {
                    Value& slot = arr[static_cast<size_t>(i)];
                    if (v.t == TNUM) { if (slot.type == Value::Type::NUMBER) slot.number = v.d; else slot = Value::num(v.d); }
                    else slot = fvToValue(v);
                    break;
                }
                if (static_cast<size_t>(i) == arr.size() && i >= 0) { arr.push_back(fvToValue(v)); break; }
            }
            Value ov = fvToValue(o), iv = fvToValue(x), vv = fvToValue(v);
            I->fastIndexSet(ov, iv, vv, in.line);
            break;
        }
        case OP_NEWARR: {
            auto arr = std::make_shared<ArrayData>();
            arr->reserve(in.c);
            for (int i = 0; i < in.c; i++) arr->push_back(fvToValue(R[in.b + i]));
            fvSet(R[in.a], fvFromValue(Value::makeArray(arr)));
            break;
        }
        case OP_NEWMAP: {
            auto m = std::make_shared<MapData>();
            for (int i = 0; i < in.c; i++) { Value k = fvToValue(R[in.b + 2 * i]); Value v = fvToValue(R[in.b + 2 * i + 1]); m->put(k, v); }
            fvSet(R[in.a], fvFromValue(Value::makeMap(m)));
            break;
        }
        case OP_COPYB: {          // struct بدلالة قيمة: نسخة عند الربط (copyForBinding لا تغيّر غير instances)
            FV& r = R[in.a];
            if (r.t == TOBJ && r.o->v.type == Value::Type::INSTANCE) {
                Value c = I->copyForBinding(r.o->v);
                fvSet(r, fvFromValue(std::move(c)));
            }
            break;
        }
        case OP_CHKTYPE: {
            Value v = fvToValue(R[in.a]);
            I->checkDeclaredType(v, P->strs[in.b], P->strs[in.c], in.line);
            break;
        }
        case OP_CHKRET: {
            Value v = fvToValue(R[in.a]);
            I->checkDeclaredType(v, f->fn->declaration->returnType, "return value of `" + f->fn->declaration->name + "`", f->callLine);
            break;
        }
        case OP_PRINT: {
            std::vector<Value> vals; vals.reserve(in.c);
            for (int i = 0; i < in.c; i++) vals.push_back(fvToValue(R[in.b + i]));
            I->fastPrint(vals);
            break;
        }
        case OP_CALL: {
            Site& s = P->sites[in.k];
            FV* args = R + in.b; const int n = in.c;
            if (s.kind == SK_UNRESOLVED || s.owner != I || s.stamp != I->natives.size()) resolveSite(I, s);
            nCalls++;
            bool nsHit = false; std::shared_ptr<NsNode> nsn;
            if (s.dotted && !I->nsRoots.empty() && s.headLocal < 0 && !f->env0->lookup(s.head)) {
                nsn = I->nsResolveHead(s.head, f->env0->shared_from_this());      // مساحة أسماء: invokeCallee أولاً (nsTryCallDotted قبل natives)
                nsHit = nsn != nullptr;
            }
            if (s.kind == SK_NATIVE && !nsHit) {
                // مسارات مضمّنة للدوال الساخنة (تعود للأصل عند أي نوع غير متوقَّع)
                switch (s.intr) {
                    case IN_ABS: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::fabs(args[0].d)); goto call_done; } break;
                    case IN_SQRT: if (n == 1 && args[0].t == TNUM && args[0].d >= 0) { fvSetNum(R[in.a], std::sqrt(args[0].d)); goto call_done; } break;
                    case IN_FLOOR: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::floor(args[0].d)); goto call_done; } break;
                    case IN_CEIL: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::ceil(args[0].d)); goto call_done; } break;
                    case IN_ROUND: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::round(args[0].d)); goto call_done; } break;
                    case IN_SIN: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::sin(args[0].d)); goto call_done; } break;
                    case IN_COS: if (n == 1 && args[0].t == TNUM) { fvSetNum(R[in.a], std::cos(args[0].d)); goto call_done; } break;
                    case IN_POW: if (n == 2 && args[0].t == TNUM && args[1].t == TNUM) { fvSetNum(R[in.a], std::pow(args[0].d, args[1].d)); goto call_done; } break;
                    case IN_MIN: if (n == 2 && args[0].t == TNUM && args[1].t == TNUM && args[0].d < args[1].d) { fvSetNum(R[in.a], args[0].d); goto call_done; }
                                 if (n == 2 && args[0].t == TNUM && args[1].t == TNUM && args[1].d < args[0].d) { fvSetNum(R[in.a], args[1].d); goto call_done; } break;
                    case IN_MAX: if (n == 2 && args[0].t == TNUM && args[1].t == TNUM && args[0].d > args[1].d) { fvSetNum(R[in.a], args[0].d); goto call_done; }
                                 if (n == 2 && args[0].t == TNUM && args[1].t == TNUM && args[1].d > args[0].d) { fvSetNum(R[in.a], args[1].d); goto call_done; } break;
                    case IN_LEN: if (n == 1 && args[0].t == TOBJ) {
                                     const Value& v = args[0].o->v;
                                     if (v.type == Value::Type::STRING) { fvSetNum(R[in.a], static_cast<double>(v.str.size())); goto call_done; }
                                     if (v.type == Value::Type::ARRAY) { fvSetNum(R[in.a], static_cast<double>(v.array->size())); goto call_done; }
                                     if (v.type == Value::Type::MAP) { fvSetNum(R[in.a], static_cast<double>(v.map->size())); goto call_done; }
                                 } break;
                    case IN_PUSH: if (n == 2 && args[0].t == TOBJ && args[0].o->v.type == Value::Type::ARRAY) {
                                      auto& arr = *args[0].o->v.array; arr.push_back(fvToValue(args[1]));
                                      fvSetNum(R[in.a], static_cast<double>(arr.size())); goto call_done; } break;
                    default: break;
                }
                std::vector<Value> av; av.reserve(n);
                for (int i = 0; i < n; i++) av.push_back(fvToValue(args[i]));
                Value r; callNative(I, *static_cast<const Interpreter::NativeFn*>(s.nat), s.name, av, in.line, r);
                EPOCHCHK();
                fvSet(R[in.a], fvFromValue(std::move(r)));
                goto call_done;
            }
            {
                // دالة Rin عبر متغيّر (محلي أو حرّ)؟
                if (!I->classes.empty() && !s.dotted) {          // ClassName(args...): الصنف يغلب المتغيّر كما في invokeCallee
                    if (s.clsStamp != I->classes.size()) { s.clsStamp = I->classes.size(); s.isClass = I->classes.count(s.name) > 0; }
                    if (s.isClass) {
                        std::vector<Value> av; av.reserve(n);
                        for (int i = 0; i < n; i++) av.push_back(fvToValue(args[i]));
                        Value r = I->instantiateClass(s.name, av, in.line, f->env0->shared_from_this());
                        EPOCHCHK();
                        fvSet(R[in.a], fvFromValue(std::move(r)));
                        goto call_done;
                    }
                }
                if (s.plainDot && !nsHit) {                      // obj.method(args...) على كائن: callMethodOn مباشرة
                    const Value* rootp = nullptr; Value rootv;
                    if (s.headLocal >= 0) { const FV& l = R[s.headLocal]; if (l.t == TOBJ && l.o->v.type == Value::Type::INSTANCE) { rootv = l.o->v; rootp = &rootv; } }
                    else if (s.headFree >= 0) { Value* hp = slots[s.headFree]; if (!hp) hp = findFree(f, s.headFree);
                                                if (hp && hp->type == Value::Type::INSTANCE) { rootv = *hp; rootp = &rootv; } }
                    if (rootp) {
                        std::vector<Value> av; av.reserve(n);
                        for (int i = 0; i < n; i++) av.push_back(fvToValue(args[i]));
                        Value r = I->callMethodOn(*rootp, s.member, av, f->env0->shared_from_this(), in.line);
                        EPOCHCHK();
                        fvSet(R[in.a], fvFromValue(std::move(r)));
                        goto call_done;
                    }
                }
                const Value* fvp = nullptr;
                Value nsFn;
                if (nsHit && s.head.size() + 1 + 0 < s.name.size() && s.name.find('.', s.head.size() + 1) == std::string::npos) {
                    // Head.fn(...) على حاوية: نفس منطق nsTryCallDotted/nsCall ثم نداء مباشر بلا invokeCallee
                    if (auto nn = nsn) {
                        std::string rn; const std::string member = s.name.substr(s.head.size() + 1);
                        if (nn->canCall()) {
                            Environment* own = nn->env->findReadOwnerLinked(member, &rn);
                            if (own) { auto it = own->values.find(rn); if (it->second.type == Value::Type::FUNCTION) { nsFn = it->second; fvp = &nsFn; } }
                        }
                    }
                }
                else if (s.localReg >= 0) { const FV& l = R[s.localReg]; if (l.t == TOBJ) fvp = &l.o->v; }
                else if (s.freeIdx >= 0) {
                    Value* sp = slots[s.freeIdx];
                    if (!sp) sp = findFree(f, s.freeIdx);
                    fvp = sp;
                }
                if (fvp && fvp->type == Value::Type::FUNCTION && fvp->function) {
                    const std::shared_ptr<Callable> callee = fvp->function;     // نسخة: قد يُعاد إسناد المتغيّر أثناء النداء
                    const FunctionStmt* d = callee->declaration.get();
                    if (static_cast<size_t>(n) == d->params.size()) {
                        Proto* cp = protoFor(d);
                        if (cp) {
                            if (I->callDepth >= I->maxCallDepth_) depthError(I, in.line);
                            FV* nb = R + in.b;
                            if (static_cast<size_t>(nb - stack) + static_cast<size_t>(cp->nregs) + 16 >= cap) depthError(I, in.line);
                            if (cp->hasTypes) {
                                for (int i = 0; i < n && i < static_cast<int>(d->paramTypes.size()); i++)
                                    if (!d->paramTypes[i].empty()) {
                                        Value bv = fvToValue(nb[i]);
                                        I->checkDeclaredType(bv, d->paramTypes[i], "parameter `" + d->params[i] + "` of `" + d->name + "`", in.line);
                                    }
                            }
                            for (int i = 0; i < n; i++)
                                if (nb[i].t == TOBJ && nb[i].o->v.type == Value::Type::INSTANCE) { Value c = I->copyForBinding(nb[i].o->v); fvSet(nb[i], fvFromValue(std::move(c))); }
                            f->pc = pc;
                            FV* dstp = &R[in.a];
                            frames.emplace_back();
                            Frame* nf = &frames.back();
                            initFrame(*nf, cp, callee->closure.get(), callee, nb);
                            nf->retDst = dstp; nf->prevMain = g_codeInMain; nf->counted = true; nf->callLine = in.line;
                            I->callDepth++;
                            g_codeInMain = callee->originMain;
                            f = nf; LOADF();
                            break;                       // متابعة التنفيذ داخل الإطار الجديد
                        }
                    }
                    // مسار بطيء: المفسّر يتولّى النداء (يرمي الأخطاء الأصلية أو ينفّذ الدالة غير المؤهَّلة)
                    std::vector<Value> av; av.reserve(n);
                    for (int i = 0; i < n; i++) av.push_back(fvToValue(args[i]));
                    Value r = I->callFunction(callee, av, in.line);
                    EPOCHCHK();
                    fvSet(R[in.a], fvFromValue(std::move(r)));
                    goto call_done;
                }
                // ليست دالة معروفة: invokeCallee (أصناف/دوال مضمَّنة/أخطاء "unknown function"/استدعاءات منقّطة...)
                std::vector<Value> av; av.reserve(n);
                for (int i = 0; i < n; i++) av.push_back(fvToValue(args[i]));
                EnvPtr m = s.visible.empty() ? f->env0->shared_from_this() : mirror(f->env0, s.visible, R);
                Value r = I->invokeCallee(s.name, av, in.line, m);
                EPOCHCHK();
                fvSet(R[in.a], fvFromValue(std::move(r)));
            }
        call_done:
            break;
        }
        case OP_NSSET: {
            Proto::XSite& xs = P->xsites[in.k];
            { Value* hp = slots[xs.headFree]; if (!hp) hp = findFree(f, xs.headFree);
              if (hp) {
                  Value cp = *hp;
                  if (setMember(I, f, cp, xs.member, fvToValue(R[in.b]), in.line, R[in.a])) { EPOCHCHK(); break; }
                  goto do_eval;
              } }
            if (!I->nsRoots.empty() && !f->env0->lookup(xs.head)) {
                if (auto nn = I->nsResolveHead(xs.head, f->env0->shared_from_this())) {
                    Value nv = fvToValue(R[in.b]);
                    Value r = I->nsSet(nn, xs.member, nv, in.line);
                    EPOCHCHK();
                    fvSet(R[in.a], fvFromValue(std::move(r)));
                    break;
                }
            }
            goto do_eval;
        }
        case OP_GETM: {
            Proto::XSite& xs = P->xsites[in.k];
            const FV& l = R[in.b];
            if (l.t == TOBJ) {
                Box* keep = l.o; keep->rc++;
                bool ok;
                try { ok = getMember(I, f, keep->v, xs.member, in.line, R[in.a]); } catch (...) { if (--keep->rc == 0) boxFree(keep); throw; }
                if (--keep->rc == 0) boxFree(keep);
                EPOCHCHK();
                if (ok) break;
            }
            goto do_eval;
        }
        case OP_SETM: {
            Proto::XSite& xs = P->xsites[in.k];
            const FV& l = R[in.c];
            if (l.t == TOBJ) {
                Box* keep = l.o; keep->rc++;
                bool ok;
                try { ok = setMember(I, f, keep->v, xs.member, fvToValue(R[in.b]), in.line, R[in.a]); } catch (...) { if (--keep->rc == 0) boxFree(keep); throw; }
                if (--keep->rc == 0) boxFree(keep);
                EPOCHCHK();
                if (ok) break;
            }
            goto do_eval;
        }
        case OP_NSGET: {
            Proto::XSite& xs = P->xsites[in.k];
            { Value* hp = slots[xs.headFree]; if (!hp) hp = findFree(f, xs.headFree);
              if (hp) {                      // متغيّر حقيقي يظلّل أي مساحة أسماء/صنف
                  Value cp = *hp;
                  if (getMember(I, f, cp, xs.member, in.line, R[in.a])) { EPOCHCHK(); break; }
                  goto do_eval;
              } }
            if (!I->nsRoots.empty() && !f->env0->lookup(xs.head)) {
                if (auto nn = I->nsResolveHead(xs.head, f->env0->shared_from_this())) {
                    if (!nn->child(xs.member)) {
                        std::string rn;
                        Environment* own = nn->env->findReadOwnerLinked(xs.member, &rn);
                        if (own) { auto it = own->values.find(rn); fvSetValue(R[in.a], it->second); break; }
                    }
                }
            }
        }
        /* fallthrough */
        case OP_EVAL: case OP_EXEC: do_eval: {
            Proto::XSite& xs = P->xsites[in.k];
            EnvPtr m;
            if (xs.vis.empty()) m = f->env0->shared_from_this();
            else { m = std::make_shared<Environment>(f->env0->shared_from_this()); for (auto& kv : xs.vis) m->define(kv.first, fvToValue(R[kv.second])); }
            Flow fl = Flow::None; Value rv;
            if (in.op != OP_EXEC) rv = I->evaluate(xs.ex, m);
            else fl = I->exec(xs.st, m, rv);
            EPOCHCHK();
            for (auto& kv : xs.vis) {                       // أعد القيم المعدَّلة إلى السجلات
                auto it = m->values.find(kv.first);
                if (it == m->values.end()) continue;
                FV& r = R[kv.second]; const Value& nv = it->second;
                if (r.t == TOBJ && r.o->v.type == nv.type) {
                    const Value& ov = r.o->v;
                    bool same = (nv.type == Value::Type::ARRAY && nv.array == ov.array) || (nv.type == Value::Type::MAP && nv.map == ov.map) ||
                                (nv.type == Value::Type::STRING && nv.str == ov.str);
                    if (same) continue;
                }
                fvSetValue(r, nv);
            }
            if (in.op != OP_EXEC) { fvSet(R[in.a], fvFromValue(std::move(rv))); break; }
            if (fl == Flow::None) pc += in.b;
            else if (fl == Flow::Continue) pc += 1;
            else if (fl == Flow::Return) { fvSet(R[in.a], fvFromValue(std::move(rv))); pc += 2; }
            break;                                          // Flow::Break: تنفَّذ قفزة break التالية
        }
        case OP_TRAPB: throw BreakSignal{};
        case OP_TRAPC: throw ContinueSignal{};
        case OP_RET: case OP_RETNIL: {
            FV v;
            if (in.op == OP_RET) { v = R[in.a]; R[in.a] = fvNil(); } else v = fvNil();
            clearRegs(R, P->nregs);
            if (frames.size() - 1 == entryFrames) {
                frames.pop_back();
                out = v;
                return 1;
            }
            FV* dstp = f->retDst;
            if (f->counted) { I->callDepth--; g_codeInMain = f->prevMain; }
            f->fn.reset();
            frames.pop_back();
            f = &frames.back(); LOADF();
            fvSet(*dstp, v);
            break;
        }
        case OP_END: {
            clearRegs(R, P->nregs);
            frames.pop_back();
            return 0;
        }
        default:
            throw std::runtime_error(std::string("rin-fast: bad opcode ") + (in.op < OP_COUNT ? kOpNames[in.op] : "?"));
        }
    }
#undef LOADF
}

// ----------------------------------------------------------------------------
//  نقاط الدخول من المفسّر
// ----------------------------------------------------------------------------

bool Interpreter::fastTryCall(const std::shared_ptr<Callable>& fn, std::vector<Value>& args, int line, Value& out) {
    const FunctionStmt* d = fn->declaration.get();
    if (d->fastState == 2) return false;
    if (args.size() != d->params.size()) return false;           // الأخطاء الأصلية تُرمى من المسار القديم
    if (!Fast::gate(this)) return false;
    Fast* F = Fast::ensure(fast_, fastEnabled_);
    if (!F) return false;
    fastimpl::Proto* p = F->protoFor(d);
    if (!p) return false;
    if (callDepth >= maxCallDepth_) return false;                // المسار القديم يرمي خطأ العمق الأصلي
    const size_t baseIdx = F->top;
    if (baseIdx + static_cast<size_t>(p->nregs) + 16 >= F->cap) return false;
    fastimpl::FV* base = F->stack + baseIdx;
    if (baseIdx + static_cast<size_t>(p->nregs) + 8 > F->hi) F->hi = baseIdx + static_cast<size_t>(p->nregs) + 8;
    // الوسائط (تُنسخ كما في callFunction؛ copyForBinding لا أثر له بلا structs)
    if (p->hasTypes) {
        for (size_t i = 0; i < args.size() && i < d->paramTypes.size(); i++)
            if (!d->paramTypes[i].empty())
                checkDeclaredType(args[i], d->paramTypes[i], "parameter `" + d->params[i] + "` of `" + d->name + "`", line);
    }
    for (size_t i = 0; i < args.size(); i++) {
        if (args[i].type == Value::Type::INSTANCE) { Value c = copyForBinding(args[i]); fastimpl::fvSetValue(base[i], c); }
        else fastimpl::fvSetValue(base[i], args[i]);
    }
    callDepth++;
    struct DG { int& d; ~DG() { d--; } } dg{callDepth};
    bool savedMain = g_codeInMain;
    g_codeInMain = fn->originMain;
    F->entryLine = line;
    fastimpl::FV res = fastimpl::fvNil();
    int r;
    try {
        r = F->execAndFinish(this, p, fn->closure.get(), fn, baseIdx, res);
    } catch (...) { g_codeInMain = savedMain; throw; }
    g_codeInMain = savedMain;
    if (r == 1) { out = fastimpl::fvToValue(res); fastimpl::releaseFV(res); }
    else out = Value::nil();
    return true;
}

bool Interpreter::fastTryLoop(const StmtPtr& stmt, const EnvPtr& env, Value& ret, Flow& flow) {
    if (!Fast::gate(this)) return false;
    Fast* F = Fast::ensure(fast_, fastEnabled_);
    if (!F) return false;
    auto it = F->regions.find(stmt.get());
    fastimpl::Proto* p = nullptr;
    if (it == F->regions.end()) {
        try {
            fastimpl::Comp c;
            auto pr = c.compileRegion(stmt.get());
            F->regions[stmt.get()] = pr; p = pr.get(); F->nRegionCompiled++;
            if (F->trace) std::fprintf(stderr, "[rin-fast] compiled loop at line %d (%zu ins, %d regs)\n", stmt->line, pr->code.size(), pr->nregs);
        } catch (fastimpl::Fail& fl) {
            F->regions[stmt.get()] = nullptr; F->nRegionSkipped++;
            F->note("skip loop @" + std::to_string(stmt->line) + ": " + fl.why);
        } catch (std::exception& e) {
            F->regions[stmt.get()] = nullptr; F->nRegionSkipped++;
            F->note("skip loop @" + std::to_string(stmt->line) + ": " + e.what());
        }
    } else p = it->second.get();
    if (!p) return false;
    const size_t baseIdx = F->top;
    if (baseIdx + static_cast<size_t>(p->nregs) + 16 >= F->cap) return false;
    if (baseIdx + static_cast<size_t>(p->nregs) + 8 > F->hi) F->hi = baseIdx + static_cast<size_t>(p->nregs) + 8;
    F->nRegionRuns++;
    fastimpl::FV res = fastimpl::fvNil();
    std::shared_ptr<Callable> none;
    int r = F->execAndFinish(this, p, env.get(), none, baseIdx, res);
    if (r == 1) { ret = fastimpl::fvToValue(res); fastimpl::releaseFV(res); flow = Flow::Return; }
    else flow = Flow::None;
    return true;
}

std::string Interpreter::fastStatsText() const {
    if (!fast_) return "";
    char buf[512];
    std::snprintf(buf, sizeof buf, "RinFast: functions compiled=%ld skipped=%ld | loops compiled=%ld skipped=%ld runs=%ld | calls=%ld\n",
                  fast_->nFnCompiled, fast_->nFnSkipped, fast_->nRegionCompiled, fast_->nRegionSkipped, fast_->nRegionRuns, fast_->nCalls);
    std::string s = buf;
    for (auto& r : fast_->skipReasons) s += "  " + r + "\n";
    return s;
}

} // namespace rin
