// ============================================================================
//  rin_mir_builder.cpp — بناء RinMIR من AST
// ============================================================================
//  يغطي النواة الإجرائية + تمثيل هيكلي للحاويات (container.begin/body/end).
//  حزمة تحسينات M1: fold / algebraic / copy-prop / DCE / jump-simplify.
//  انظر docs/mir.md و rin_mir.h.
// ============================================================================
#include "rin_mir.h"
#include "rin_lexer.h"
#include "rin_parser.h"

#include <cmath>
#include <sstream>
#include <unordered_map>

namespace rin {
namespace mir {

// ---------------------------------------------------------------------------
// أسماء للطباعة
// ---------------------------------------------------------------------------
const char* typeName(MirType t) {
    switch (t) {
        case MirType::Nil:  return "nil";
        case MirType::Bool: return "bool";
        case MirType::Num:  return "num";
        case MirType::Str:  return "str";
        default:            return "any";
    }
}

const char* opName(MirOp op) {
    switch (op) {
        case MirOp::Nop:          return "nop";
        case MirOp::Move:         return "move";
        case MirOp::LoadConst:    return "const";
        case MirOp::Add:          return "add";
        case MirOp::Sub:          return "sub";
        case MirOp::Mul:          return "mul";
        case MirOp::Div:          return "div";
        case MirOp::Mod:          return "mod";
        case MirOp::Neg:          return "neg";
        case MirOp::CmpEq:        return "cmp.eq";
        case MirOp::CmpNe:        return "cmp.ne";
        case MirOp::CmpLt:        return "cmp.lt";
        case MirOp::CmpLe:        return "cmp.le";
        case MirOp::CmpGt:        return "cmp.gt";
        case MirOp::CmpGe:        return "cmp.ge";
        case MirOp::And:          return "and";
        case MirOp::Or:           return "or";
        case MirOp::Not:          return "not";
        case MirOp::Concat:       return "concat";
        case MirOp::LoadVar:      return "load";
        case MirOp::StoreVar:     return "store";
        case MirOp::IndexGet:     return "index.get";
        case MirOp::IndexSet:     return "index.set";
        case MirOp::FieldGet:     return "field.get";
        case MirOp::FieldSet:     return "field.set";
        case MirOp::Call:         return "call";
        case MirOp::CallValue:    return "callval";
        case MirOp::InvokeNative: return "native";
        case MirOp::Br:           return "br";
        case MirOp::Jmp:          return "jmp";
        case MirOp::Ret:          return "ret";
        case MirOp::RetVoid:      return "ret.void";
        case MirOp::ExecStmt:        return "exec.stmt";
        case MirOp::ContainerBegin:  return "container.begin";
        case MirOp::ContainerEnd:    return "container.end";
        case MirOp::ContainerBody:   return "container.body";
        case MirOp::NsCall:          return "ns.call";
        case MirOp::Label:           return "label";
        case MirOp::Comment:         return "comment";
        default:                     return "?";
    }
}

std::string Operand::toString() const {
    switch (kind) {
        case OpKind::Temp: {
            std::ostringstream os;
            os << 'T' << temp;
            return os.str();
        }
        case OpKind::Name:      return "%" + name;
        case OpKind::ConstNum: {
            std::ostringstream os;
            os << num;
            return os.str();
        }
        case OpKind::ConstStr:  return "\"" + name + "\"";
        case OpKind::ConstBool: return boolean ? "true" : "false";
        case OpKind::ConstNil:  return "nil";
        default:                return "_";
    }
}

// ---------------------------------------------------------------------------
// Builder
// ---------------------------------------------------------------------------
Builder::Builder(std::string source_name) {
    unit_.source_name = std::move(source_name);
}

int32_t Builder::newTemp(MirType ty) {
    (void)ty;
    return next_temp_++;
}

int32_t Builder::newBlock(std::string name) {
    Block b;
    b.id = next_block_id_++;
    if (name.empty()) {
        std::ostringstream os;
        os << 'L' << b.id;
        b.name = os.str();
    } else {
        b.name = std::move(name);
    }
    fn_->blocks.push_back(std::move(b));
    return fn_->blocks.back().id;
}

void Builder::switchTo(int32_t block_id) {
    for (auto& b : fn_->blocks) {
        if (b.id == block_id) {
            block_ = &b;
            return;
        }
    }
    block_ = nullptr;
}

void Builder::emit(Instr ins) {
    if (!block_) return;
    block_->code.push_back(std::move(ins));
}

// ---- تعبيرات --------------------------------------------------------------
Operand Builder::emitExpr(const ExprPtr& e) {
    if (!e) return Operand::cnil();

    switch (e->exprKind) {
    case ExprKind::Literal: {
        auto* lit = static_cast<LiteralExpr*>(e.get());
        Operand c;
        switch (lit->kind) {
            case LiteralExpr::Kind::NUMBER:
                c = Operand::cnum(lit->number); break;
            case LiteralExpr::Kind::STRING:
                c = Operand::cstr(lit->str); break;
            case LiteralExpr::Kind::BOOL:
                c = Operand::cbool(lit->boolean); break;
            default:
                c = Operand::cnil(); break;
        }
        int32_t t = newTemp(c.type);
        Instr in;
        in.op = MirOp::LoadConst;
        in.dst = Operand::makeTemp(t, c.type);
        in.src1 = c;
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t, c.type);
    }

    case ExprKind::Variable: {
        auto* v = static_cast<VariableExpr*>(e.get());
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::LoadVar;
        in.dst = Operand::makeTemp(t);
        in.src1 = Operand::makeName(v->name);
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::Assign: {
        auto* a = static_cast<AssignExpr*>(e.get());
        Operand val = emitExpr(a->value);
        Instr st;
        st.op = MirOp::StoreVar;
        st.src1 = val;
        st.dst = Operand::makeName(a->name);
        st.line = e->line;
        emit(std::move(st));
        return val;
    }

    case ExprKind::Binary: {
        auto* b = static_cast<BinaryExpr*>(e.get());
        Operand L = emitExpr(b->left);
        Operand R = emitExpr(b->right);
        MirOp mop = MirOp::Add;
        MirType ty = MirType::Any;
        switch (b->op) {
            case TokenType::PLUS:    mop = MirOp::Add;    ty = MirType::Num; break;
            case TokenType::MINUS:   mop = MirOp::Sub;    ty = MirType::Num; break;
            case TokenType::STAR:    mop = MirOp::Mul;    ty = MirType::Num; break;
            case TokenType::SLASH:   mop = MirOp::Div;    ty = MirType::Num; break;
            case TokenType::PERCENT: mop = MirOp::Mod;    ty = MirType::Num; break;
            case TokenType::EQUAL_EQUAL: mop = MirOp::CmpEq; ty = MirType::Bool; break;
            case TokenType::BANG_EQUAL:  mop = MirOp::CmpNe; ty = MirType::Bool; break;
            case TokenType::LESS:        mop = MirOp::CmpLt; ty = MirType::Bool; break;
            case TokenType::LESS_EQUAL:  mop = MirOp::CmpLe; ty = MirType::Bool; break;
            case TokenType::GREATER:     mop = MirOp::CmpGt; ty = MirType::Bool; break;
            case TokenType::GREATER_EQUAL: mop = MirOp::CmpGe; ty = MirType::Bool; break;
            default: mop = MirOp::Add; break;
        }
        // PLUS قد يكون نصياً — نتركه Add ونترك النوع Any إن لم نتأكد
        if (b->op == TokenType::PLUS &&
            (L.type == MirType::Str || R.type == MirType::Str)) {
            mop = MirOp::Concat;
            ty = MirType::Str;
        }
        int32_t t = newTemp(ty);
        Instr in;
        in.op = mop;
        in.dst = Operand::makeTemp(t, ty);
        in.src1 = L;
        in.src2 = R;
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t, ty);
    }

    case ExprKind::Unary: {
        auto* u = static_cast<UnaryExpr*>(e.get());
        Operand R = emitExpr(u->right);
        MirOp mop = MirOp::Neg;
        MirType ty = MirType::Num;
        if (u->op == TokenType::BANG) {
            mop = MirOp::Not;
            ty = MirType::Bool;
        }
        int32_t t = newTemp(ty);
        Instr in;
        in.op = mop;
        in.dst = Operand::makeTemp(t, ty);
        in.src1 = R;
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t, ty);
    }

    case ExprKind::Logical: {
        // تقييم قصير الدائرة عبر كتل
        auto* l = static_cast<LogicalExpr*>(e.get());
        int32_t t = newTemp(MirType::Bool);
        int32_t b_rhs  = newBlock("log.rhs");
        int32_t b_end  = newBlock("log.end");
        int32_t b_true = newBlock("log.true");
        int32_t b_false= newBlock("log.false");

        Operand L = emitExpr(l->left);
        if (l->op == TokenType::AND) {
            // if !L → false; else eval R
            Instr br;
            br.op = MirOp::Br;
            br.src1 = L;
            br.label_true = b_rhs;
            br.label_false = b_false;
            br.line = e->line;
            emit(std::move(br));
        } else { // OR
            Instr br;
            br.op = MirOp::Br;
            br.src1 = L;
            br.label_true = b_true;
            br.label_false = b_rhs;
            br.line = e->line;
            emit(std::move(br));
        }

        switchTo(b_rhs);
        Operand R = emitExpr(l->right);
        Instr br2;
        br2.op = MirOp::Br;
        br2.src1 = R;
        br2.label_true = b_true;
        br2.label_false = b_false;
        br2.line = e->line;
        emit(std::move(br2));

        switchTo(b_true);
        {
            Instr mv;
            mv.op = MirOp::LoadConst;
            mv.dst = Operand::makeTemp(t, MirType::Bool);
            mv.src1 = Operand::cbool(true);
            emit(std::move(mv));
            Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
        }
        switchTo(b_false);
        {
            Instr mv;
            mv.op = MirOp::LoadConst;
            mv.dst = Operand::makeTemp(t, MirType::Bool);
            mv.src1 = Operand::cbool(false);
            emit(std::move(mv));
            Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
        }
        switchTo(b_end);
        return Operand::makeTemp(t, MirType::Bool);
    }

    case ExprKind::Conditional: {
        auto* c = static_cast<ConditionalExpr*>(e.get());
        int32_t t = newTemp();
        int32_t b_then = newBlock("cond.then");
        int32_t b_else = newBlock("cond.else");
        int32_t b_end  = newBlock("cond.end");

        Operand cond = emitExpr(c->condition);
        Instr br;
        br.op = MirOp::Br;
        br.src1 = cond;
        br.label_true = b_then;
        br.label_false = b_else;
        br.line = e->line;
        emit(std::move(br));

        switchTo(b_then);
        Operand vthen = emitExpr(c->whenTrue);
        {
            Instr mv; mv.op = MirOp::Move; mv.dst = Operand::makeTemp(t); mv.src1 = vthen; emit(std::move(mv));
            Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
        }
        switchTo(b_else);
        Operand velse = emitExpr(c->whenFalse);
        {
            Instr mv; mv.op = MirOp::Move; mv.dst = Operand::makeTemp(t); mv.src1 = velse; emit(std::move(mv));
            Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
        }
        switchTo(b_end);
        return Operand::makeTemp(t);
    }

    case ExprKind::Call: {
        auto* c = static_cast<CallExpr*>(e.get());
        std::vector<Operand> args;
        for (auto& a : c->args) args.push_back(emitExpr(a));
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::Call;
        in.dst = Operand::makeTemp(t);
        in.str_arg = c->callee;
        in.extra = std::move(args);
        in.line = e->line;
        in.expr_ref = e;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::Index: {
        auto* ix = static_cast<IndexExpr*>(e.get());
        Operand base = emitExpr(ix->object);
        Operand idx  = emitExpr(ix->index);
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::IndexGet;
        in.dst = Operand::makeTemp(t);
        in.src1 = base;
        in.src2 = idx;
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::Get: {
        auto* g = static_cast<GetExpr*>(e.get());
        Operand obj = emitExpr(g->object);
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::FieldGet;
        in.dst = Operand::makeTemp(t);
        in.src1 = obj;
        in.str_arg = g->name;
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::MethodCall: {
        auto* m = static_cast<MethodCallExpr*>(e.get());
        Operand obj = emitExpr(m->object);
        std::vector<Operand> args;
        args.push_back(obj);
        for (auto& a : m->args) args.push_back(emitExpr(a));
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::Call;
        in.dst = Operand::makeTemp(t);
        in.str_arg = m->method;
        in.extra = std::move(args);
        in.line = e->line;
        in.expr_ref = e;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::Array: {
        auto* a = static_cast<ArrayExpr*>(e.get());
        std::vector<Operand> els;
        for (auto& el : a->elements) els.push_back(emitExpr(el));
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::InvokeNative;
        in.dst = Operand::makeTemp(t);
        in.str_arg = "array";
        in.extra = std::move(els);
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    case ExprKind::IndexSet: {
        auto* ix = static_cast<IndexSetExpr*>(e.get());
        Operand base = emitExpr(ix->object);
        Operand idx  = emitExpr(ix->index);
        Operand val  = emitExpr(ix->value);
        Instr in;
        in.op = MirOp::IndexSet;
        in.src1 = base;
        in.src2 = idx;
        in.src3 = val;
        in.line = e->line;
        emit(std::move(in));
        return val;
    }

    case ExprKind::CallValue: {
        auto* c = static_cast<CallValueExpr*>(e.get());
        Operand fn = emitExpr(c->callee);
        std::vector<Operand> args;
        for (auto& a : c->args) args.push_back(emitExpr(a));
        int32_t t = newTemp();
        Instr in;
        in.op = MirOp::CallValue;
        in.dst = Operand::makeTemp(t);
        in.src1 = fn;
        in.extra = std::move(args);
        in.line = e->line;
        emit(std::move(in));
        return Operand::makeTemp(t);
    }

    default: {
        Instr cmt;
        cmt.op = MirOp::Comment;
        cmt.str_arg = "unsupported expr kind";
        cmt.line = e->line;
        cmt.expr_ref = e;
        emit(std::move(cmt));
        return Operand::cnil();
    }
    }
}

// ---- عبارات ---------------------------------------------------------------
void Builder::emitStmt(const StmtPtr& s) {
    if (!s) return;

    switch (s->stmtKind) {
    case StmtKind::PrintStmt: {
        auto* p = static_cast<PrintStmt*>(s.get());
        std::vector<Operand> args;
        for (auto& e : p->exprs) args.push_back(emitExpr(e));
        Instr in;
        in.op = MirOp::InvokeNative;
        in.str_arg = "print";
        in.extra = std::move(args);
        in.line = s->line;
        in.stmt_ref = s;
        emit(std::move(in));
        return;
    }
    case StmtKind::LetStmt: {
        auto* p = static_cast<LetStmt*>(s.get());
        Operand v = p->initializer ? emitExpr(p->initializer) : Operand::cnil();
        Instr st;
        st.op = MirOp::StoreVar;
        st.dst = Operand::makeName(p->name);
        st.src1 = v;
        st.line = s->line;
        emit(std::move(st));
        return;
    }
    case StmtKind::ExpressionStmt: {
        auto* p = static_cast<ExpressionStmt*>(s.get());
        (void)emitExpr(p->expr);
        return;
    }
    case StmtKind::IfStmt:
        emitIf(s);
        return;
    case StmtKind::WhileStmt:
        emitWhile(s);
        return;
    case StmtKind::ForStmt:
        emitFor(s);
        return;
    case StmtKind::ReturnStmt:
        emitReturn(s);
        return;
    case StmtKind::FunctionStmt: {
        auto* p = static_cast<FunctionStmt*>(s.get());
        std::vector<StmtPtr> body_stmts;
        if (p->body) body_stmts = p->body->statements;
        Function child = buildFunction(p->name, p->params, body_stmts, s->line);
        unit_.functions.push_back(std::move(child));
        return;
    }
    case StmtKind::BlockStmt: {
        auto* p = static_cast<BlockStmt*>(s.get());
        for (auto& st : p->statements) emitStmt(st);
        return;
    }
    case StmtKind::BreakStmt:
        emitBreak(s);
        return;
    case StmtKind::ContinueStmt:
        emitContinue(s);
        return;
    case StmtKind::ContainerStmt: {
        auto* c = static_cast<ContainerStmt*>(s.get());
        // container.begin "name" ("kind")
        Instr begin;
        begin.op = MirOp::ContainerBegin;
        begin.str_arg = c->name.empty() ? std::string("<anon>") : c->name;
        begin.line = s->line;
        begin.stmt_ref = s;
        // kind as string operand in extra
        {
            const char* k = "plain";
            switch (c->kind) {
                case ContainerKind::PIPE:       k = "pipe"; break;
                case ContainerKind::DATA:       k = "data"; break;
                case ContainerKind::API:        k = "api"; break;
                case ContainerKind::IMPORT:     k = "import"; break;
                case ContainerKind::TABLE:      k = "table"; break;
                case ContainerKind::DOC:        k = "doc"; break;
                case ContainerKind::OBJECT:     k = "object"; break;
                case ContainerKind::PORTAL:     k = "portal"; break;
                case ContainerKind::BLOCK:      k = "block"; break;
                case ContainerKind::STICKER:    k = "sticker"; break;
                case ContainerKind::AUKT:       k = "aukt"; break;
                case ContainerKind::CHATBOT:    k = "chatbot"; break;
                case ContainerKind::EVERYTHING: k = "everything"; break;
                case ContainerKind::SQL:        k = "sql"; break;
                case ContainerKind::DATALIST:   k = "datalist"; break;
                case ContainerKind::APP:        k = "app"; break;
                case ContainerKind::STORAGE:    k = "storage"; break;
                default:                       k = "plain"; break;
            }
            begin.extra.push_back(Operand::cstr(k));
            if (!c->easyKey.empty()) begin.extra.push_back(Operand::cstr(c->easyKey));
        }
        emit(std::move(begin));
        {
            Instr body; body.op = MirOp::ContainerBody; body.str_arg = begin.str_arg; body.line = s->line; emit(std::move(body));
        }
        for (auto& st : c->body) emitStmt(st);
        Instr end;
        end.op = MirOp::ContainerEnd;
        end.str_arg = c->name.empty() ? std::string("<anon>") : c->name;
        end.line = s->line;
        end.stmt_ref = s;
        emit(std::move(end));
        return;
    }
    default:
        break;
    }

    // باقي العبارات (view/route/…) → تفويض
    Instr in;
    in.op = MirOp::ExecStmt;
    in.line = s->line;
    in.stmt_ref = s;
    in.str_arg = "delegated";
    emit(std::move(in));
}

void Builder::emitIf(const StmtPtr& s) {
    auto* p = static_cast<IfStmt*>(s.get());
    int32_t b_then = newBlock("if.then");
    int32_t b_else = newBlock("if.else");
    int32_t b_end  = newBlock("if.end");

    Operand cond = emitExpr(p->condition);
    Instr br;
    br.op = MirOp::Br;
    br.src1 = cond;
    br.label_true = b_then;
    br.label_false = (p->elseBranch ? b_else : b_end);
    br.line = s->line;
    emit(std::move(br));

    switchTo(b_then);
    emitStmt(p->thenBranch);
    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
    }

    if (p->elseBranch) {
        switchTo(b_else);
        emitStmt(p->elseBranch);
        Instr j; j.op = MirOp::Jmp; j.label_true = b_end; emit(std::move(j));
    }
    switchTo(b_end);
}

void Builder::emitWhile(const StmtPtr& s) {
    auto* p = static_cast<WhileStmt*>(s.get());
    int32_t b_cond = newBlock("while.cond");
    int32_t b_body = newBlock("while.body");
    int32_t b_end  = newBlock("while.end");

    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_cond; emit(std::move(j));
    }
    switchTo(b_cond);
    Operand cond = emitExpr(p->condition);
    {
        Instr br;
        br.op = MirOp::Br;
        br.src1 = cond;
        br.label_true = b_body;
        br.label_false = b_end;
        br.line = s->line;
        emit(std::move(br));
    }
    loop_stack_.push_back({b_end, b_cond});
    switchTo(b_body);
    emitStmt(p->body);
    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_cond; emit(std::move(j));
    }
    loop_stack_.pop_back();
    switchTo(b_end);
    if (p->doneBlock) emitStmt(p->doneBlock);
}

void Builder::emitFor(const StmtPtr& s) {
    auto* p = static_cast<ForStmt*>(s.get());
    if (p->initializer) emitStmt(p->initializer);

    int32_t b_cond = newBlock("for.cond");
    int32_t b_body = newBlock("for.body");
    int32_t b_incr = newBlock("for.incr");
    int32_t b_end  = newBlock("for.end");

    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_cond; emit(std::move(j));
    }
    switchTo(b_cond);
    if (p->condition) {
        Operand cond = emitExpr(p->condition);
        Instr br;
        br.op = MirOp::Br;
        br.src1 = cond;
        br.label_true = b_body;
        br.label_false = b_end;
        br.line = s->line;
        emit(std::move(br));
    } else {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_body; emit(std::move(j));
    }

    loop_stack_.push_back({b_end, b_incr});
    switchTo(b_body);
    emitStmt(p->body);
    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_incr; emit(std::move(j));
    }
    loop_stack_.pop_back();

    switchTo(b_incr);
    if (p->increment) (void)emitExpr(p->increment);
    {
        Instr j; j.op = MirOp::Jmp; j.label_true = b_cond; emit(std::move(j));
    }
    switchTo(b_end);
    if (p->doneBlock) emitStmt(p->doneBlock);
}

void Builder::emitBreak(const StmtPtr& s) {
    if (loop_stack_.empty()) {
        Instr in; in.op = MirOp::Comment; in.str_arg = "break (no loop)"; in.line = s->line; emit(std::move(in));
        return;
    }
    Instr j; j.op = MirOp::Jmp; j.label_true = loop_stack_.back().first; j.line = s->line; emit(std::move(j));
}

void Builder::emitContinue(const StmtPtr& s) {
    if (loop_stack_.empty()) {
        Instr in; in.op = MirOp::Comment; in.str_arg = "continue (no loop)"; in.line = s->line; emit(std::move(in));
        return;
    }
    Instr j; j.op = MirOp::Jmp; j.label_true = loop_stack_.back().second; j.line = s->line; emit(std::move(j));
}

void Builder::emitReturn(const StmtPtr& s) {
    auto* p = static_cast<ReturnStmt*>(s.get());
    if (p->value) {
        Operand v = emitExpr(p->value);
        Instr in;
        in.op = MirOp::Ret;
        in.src1 = v;
        in.line = s->line;
        emit(std::move(in));
    } else {
        Instr in;
        in.op = MirOp::RetVoid;
        in.line = s->line;
        emit(std::move(in));
    }
}

// ---- بناء دالة / وحدة -----------------------------------------------------
Function Builder::buildFunction(const std::string& name,
                                const std::vector<std::string>& params,
                                const std::vector<StmtPtr>& body,
                                int line) {
    Function fn;
    fn.name = name;
    fn.params = params;
    fn.line = line;

    Function* prev_fn = fn_;
    Block* prev_block = block_;
    int32_t prev_temp = next_temp_;
    int32_t prev_bid = next_block_id_;

    fn_ = &fn;
    next_temp_ = 0;
    next_block_id_ = 0;
    fn.entry = newBlock("entry");
    switchTo(fn.entry);

    // تحميل المعاملات إلى خانات (اختيارياً — هنا نتركها كأسماء مصدر)
    for (auto& st : body) emitStmt(st);

    // إن لم ينتهِ بـ ret نُضيف ret.void
    if (block_ && (block_->code.empty() ||
                   (block_->code.back().op != MirOp::Ret &&
                    block_->code.back().op != MirOp::RetVoid &&
                    block_->code.back().op != MirOp::Jmp &&
                    block_->code.back().op != MirOp::Br))) {
        Instr in; in.op = MirOp::RetVoid; emit(std::move(in));
    }

    fn.temp_count = next_temp_;

    fn_ = prev_fn;
    block_ = prev_block;
    next_temp_ = prev_temp;
    next_block_id_ = prev_bid;
    return fn;
}

Unit Builder::build(const std::vector<StmtPtr>& statements) {
    unit_.functions.clear();
    Function script = buildFunction("<script>", {}, statements, 0);
    unit_.functions.push_back(std::move(script));
    unit_.script_index = 0;
    return unit_;
}

Unit buildFromAst(const std::vector<StmtPtr>& statements,
                  const std::string& source_name) {
    Builder b(source_name);
    return b.build(statements);
}

// ---------------------------------------------------------------------------
// طباعة
// ---------------------------------------------------------------------------
static void dumpInstr(const Instr& in, std::ostream& out) {
    out << "    " << opName(in.op);
    if (!in.dst.isNone()) out << " " << in.dst.toString();
    if (!in.src1.isNone()) out << (in.dst.isNone() ? " " : ", ") << in.src1.toString();
    if (!in.src2.isNone()) out << ", " << in.src2.toString();
    if (!in.src3.isNone()) out << ", " << in.src3.toString();
    if (!in.str_arg.empty()) out << " \"" << in.str_arg << "\"";
    if (!in.extra.empty()) {
        out << " (";
        for (size_t i = 0; i < in.extra.size(); ++i) {
            if (i) out << ", ";
            out << in.extra[i].toString();
        }
        out << ")";
    }
    if (in.label_true >= 0)  out << " ->L" << in.label_true;
    if (in.label_false >= 0) out << ", L" << in.label_false;
    if (in.line > 0) out << "  ; line " << in.line;
    out << "\n";
}

void dump(const Function& fn, std::ostream& out) {
    out << "fun " << (fn.name.empty() ? "<anon>" : fn.name) << "(";
    for (size_t i = 0; i < fn.params.size(); ++i) {
        if (i) out << ", ";
        out << fn.params[i];
    }
    out << ")  ; temps=" << fn.temp_count << "\n";
    for (auto& b : fn.blocks) {
        out << "  " << b.name << ":\n";
        for (auto& in : b.code) dumpInstr(in, out);
    }
    out << "\n";
}

void dump(const Unit& unit, std::ostream& out) {
    out << "; RinMIR unit";
    if (!unit.source_name.empty()) out << " — " << unit.source_name;
    out << "\n";
    for (auto& fn : unit.functions) dump(fn, out);
}

// ---------------------------------------------------------------------------
// تحسينات خفيفة (مدمجة هنا لتبسيط المرحلة الأولى؛ يمكن فصلها لاحقاً)
// ---------------------------------------------------------------------------


// ---------------------------------------------------------------------------
// واجهة عالية المستوى
// ---------------------------------------------------------------------------
std::string dumpMirFromSource(const std::string& source,
                              const std::string& source_name,
                              bool optimize) {
    try {
        Lexer lexer(source);
        auto tokens = lexer.scanTokens();
        Parser parser(tokens);
        auto statements = parser.parse();
        Unit unit = buildFromAst(statements, source_name);
        if (optimize) opt::runAll(unit);
        std::ostringstream os;
        dump(unit, os);
        return os.str();
    } catch (const RinError& e) {
        return std::string("ERROR: ") + e.message +
               (e.line > 0 ? (" (line " + std::to_string(e.line) + ")") : "");
    } catch (const std::exception& e) {
        return std::string("ERROR: ") + e.what();
    } catch (...) {
        return "ERROR: unknown failure while building MIR";
    }
}

std::string dumpMirFromSourceWithStats(const std::string& source,
                                       const std::string& source_name,
                                       bool optimize) {
    try {
        Lexer lexer(source);
        auto tokens = lexer.scanTokens();
        Parser parser(tokens);
        auto statements = parser.parse();
        Unit unit = buildFromAst(statements, source_name);
        OptStats before = opt::analyze(unit);
        if (optimize) opt::runAll(unit);
        OptStats after = opt::analyze(unit);
        std::ostringstream os;
        dump(unit, os);
        os << "; stats"
           << (optimize ? " after M1" : " (raw)")
           << ": funcs=" << after.functions
           << " blocks=" << after.blocks
           << " insns=" << after.instructions
           << " temps=" << after.temps
           << " consts=" << after.consts
           << " moves=" << after.moves
           << " jumps=" << after.jumps
           << " sidefx=" << after.sideEffects;
        if (optimize) {
            os << " | before_insns=" << before.instructions
               << " delta=" << (before.instructions - after.instructions);
        }
        os << "\n";
        return os.str();
    } catch (const RinError& e) {
        return std::string("ERROR: ") + e.message +
               (e.line > 0 ? (" (line " + std::to_string(e.line) + ")") : "");
    } catch (const std::exception& e) {
        return std::string("ERROR: ") + e.what();
    } catch (...) {
        return "ERROR: unknown failure while building MIR";
    }
}

} // namespace mir
} // namespace rin
