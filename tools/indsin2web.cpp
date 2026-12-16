// tools/indsin2web.cpp — المترجم الرسمي لواجهات Indsin إلى الويب (HTML + CSS + JavaScript).
//
// يأخذ ملف Indsin بأي من الصيغتين (الوسوم `<Column#root>` أو `@view.Column=root … .end/view`) ويُخرج
// صفحة HTML واحدة مستقلة: بنية دلالية (header/button/input/hr/…) + أنماط + JS صغير يُعيد حساب الخصائص
// عند تغيّر أي warp، بنفس دلالات المحرّك (warp = حالة تفاعلية، التعابير تُعاد عند كل تغيّر).
//
// خط الأنابيب (نفس واجهة اللغة الرسمية، بلا محلّل ثانٍ):
//   source ──indsin::tags::desugar──▶ لهجة @view ──rin::Lexer/Parser──▶ AST ──(هذا الملف)──▶ HTML
//
// الاستخدام:   indsin2web input.rin [-o out.html] [--check] [--strict] [--title T] [--lang ar] [--dir rtl] [--desugar] (الافتراضي en/ltr كما في المحرّك)
//                         [--fragment] [--report report.json] [--no-runtime-errors]
// رموز الخروج: 0 نجاح · 1 خطأ في المصدر · 2 تحذيرات مع --strict · 64 سوء استعمال.
#include "indsin/rin_indsin_tags.h"
#include "indsin/rin_indsin_lib.h"
#include "rin_lexer.h"
#include "rin_parser.h"
#include "rin_ast.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

using namespace rin;

namespace {

// ───────────────────────────── تشخيصات ─────────────────────────────
struct Diag { std::string level, message; int line; };
std::vector<Diag> g_diags;
std::set<std::string> g_diagSeen;
void warn(const std::string& m, int line) {
    if (g_diagSeen.insert(m).second) g_diags.push_back({"warning", m, line});
}

// ───────────────────────────── مساعدات نصية ─────────────────────────────
std::string jsStr(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break; case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
            case '<': o += "\\u003c"; break; // يمنع إنهاء <script> مبكراً عبر </script>
            default:
                if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c;
        }
    }
    return o + "\"";
}
std::string htmlEsc(const std::string& s) {
    std::string o;
    for (char c : s) { if (c=='&') o+="&amp;"; else if (c=='<') o+="&lt;"; else if (c=='>') o+="&gt;"; else if (c=='"') o+="&quot;"; else o+=c; }
    return o;
}
std::string numStr(double d) {
    if (d == (long long)d) return std::to_string((long long)d);
    std::ostringstream os; os << d; return os.str();
}
bool isIdent(const std::string& s) {
    if (s.empty() || isdigit((unsigned char)s[0])) return false;
    for (unsigned char c : s) if (!(isalnum(c) || c == '_' || c >= 0x80)) return false;
    return true;
}

// ───────────────────────────── سياق الترجمة ─────────────────────────────
struct Ctx {
    std::set<std::string> warps;                 // أسماء warp (تُقرأ كـ S.name)
    std::set<std::string> globals;               // let/fun على مستوى الملف
    std::set<std::string> containers;            // حاويات يملكها الـ runtime (container.storage / container.api الحقيقية): تُقرأ كـ name.field
    std::vector<std::set<std::string>> locals;   // نطاقات محلية (معاملات/let داخل الدوال)
    std::map<std::string, ExprPtr> warpInit;
    bool isLocal(const std::string& n) const { for (auto& s : locals) if (s.count(n)) return true; return false; }
};
Ctx g;

const std::set<std::string> kActions = {
    "increment","decrement","toggle","set","show","hide","enable","disable","select","unselect","focus","blur",
    "reset","seek","scrollTo","submit","multiply","negate","swap","clamp","cycle","append","backspace","copy","seq",
    "toast","copyText","openUrl","scrollTop","share","setTheme","toggleTheme","navigate","back","downloadText","installApp"};
// إجراءات وسائطها قيم (لا أسماء خلايا warp)
const std::set<std::string> kValueActions = {"toast","copyText","openUrl","scrollTop","share","setTheme","toggleTheme","navigate","back","downloadText","installApp"};
// دوال مضمَّنة يوفّرها الـ runtime (R.*)
const std::set<std::string> kNatives = {
    "len","str","num","upper","lower","round","floor","ceil","abs","min","max","sqrt","pow","sin","cos","tan",
    "random","trim","contains","join","split","keys","values","range","push","now","time","int","sum","reverse","print",
    "startsWith","endsWith","replace","isNil","typeof","clamp","substr","indexOf","repeat","capitalize","removeAt"};
// دوال indsin.* النقية التي ينقلها الـ runtime إلى JS (نماذج/ألوان)
const std::set<std::string> kIndsinFns = {"isEmail","isPhone","isUrl","isNumber","passwordScore","passwordLabel","passwordTone",
    "maskEmail","initials","slug","fieldError","themeColor","onColor","isLight"};

std::string expr(const ExprPtr& e);

std::string opStr(TokenType t, int line) {
    switch (t) {
        case TokenType::PLUS: return "+"; case TokenType::MINUS: return "-"; case TokenType::STAR: return "*";
        case TokenType::SLASH: return "/"; case TokenType::PERCENT: return "%";
        case TokenType::EQUAL_EQUAL: return "==="; case TokenType::BANG_EQUAL: return "!==";
        case TokenType::LESS: return "<"; case TokenType::LESS_EQUAL: return "<=";
        case TokenType::GREATER: return ">"; case TokenType::GREATER_EQUAL: return ">=";
        case TokenType::AND: return "&&"; case TokenType::OR: return "||";
        case TokenType::BANG: return "!";
        case TokenType::NOT_SAME: return "!==";
        default: warn("عامل غير مدعوم في الترجمة إلى الويب", line); return "+";
    }
}

std::string varRef(const std::string& n) {
    if (g.isLocal(n)) return n;
    if (g.warps.count(n)) return "S." + n;
    return n;
}

std::string args(const std::vector<ExprPtr>& a) {
    std::string o;
    for (size_t i = 0; i < a.size(); i++) { if (i) o += ", "; o += expr(a[i]); }
    return o;
}

std::string callExpr(const std::string& callee, const std::vector<ExprPtr>& a, int line) {
    if (callee == "json.parse") return "JSON.parse(" + args(a) + ")";
    if (callee == "json.stringify") return "JSON.stringify(" + args(a) + ")";
    // حاويات الويب (storage/api): callApi(c, method, path, [body], [opts]) و container.get/set(name, field[, value])
    if (!g.isLocal(callee) && !g.globals.count(callee) && callee == "callApi") return "IN.callApi(" + args(a) + ")";
    {   // استدعاء دالة حاوية: suggest.get(...) · prefs.reset("cart") · rates.refresh()
        size_t dot = callee.find('.');
        if (dot != std::string::npos && dot > 0 && !g.isLocal(callee.substr(0, dot)) && g.containers.count(callee.substr(0, dot))) {
            std::string m = callee.substr(dot + 1);
            return callee.substr(0, dot) + (isIdent(m) ? "." + m : "[" + jsStr(m) + "]") + "(" + args(a) + ")";
        }
    }
    if (callee == "container.get") return "IN.cget(" + args(a) + ")";
    if (callee == "container.set") return "IN.cset(" + args(a) + ")";
    if (!g.isLocal(callee) && !g.globals.count(callee) && kActions.count(callee)) {
        // إجراءات المحرّك: الوسيط الأول اسم خلية warp (لا قيمتها)
        std::string o = "A." + callee + "(";
        for (size_t i = 0; i < a.size(); i++) {
            if (i) o += ", ";
            bool cellArg = !kValueActions.count(callee) && (i == 0 || (i == 1 && (callee == "copy" || callee == "swap")));
            if (cellArg && a[i]->exprKind == ExprKind::Variable && g.warps.count(static_cast<VariableExpr*>(a[i].get())->name))
                o += jsStr(static_cast<VariableExpr*>(a[i].get())->name);
            else o += expr(a[i]);
        }
        return o + ")";
    }
    if (callee.rfind("indsin.", 0) == 0 && kIndsinFns.count(callee.substr(7)))
        return callee + "(" + args(a) + ")";
    // <lib>.<fn>(…): مكتبة indsin لها مصدر js/ts محمَّل (<Use lib=…>) — الدالة تُعرَّف في الصفحة بـ Indsin.defineLibrary
    bool libCall = false;
    if (size_t dot = callee.find('.'); dot != std::string::npos) {
        const std::string pre = callee.substr(0, dot);
        for (auto& j : indsin::lib::state().webJs) if (j.lib == pre) libCall = true;
    }
    if (!libCall && !g.isLocal(callee) && !g.globals.count(callee) && !kNatives.count(callee))
        warn("الاستدعاء `" + callee + "(...)` ليس دالة معرَّفة في الملف ولا دالة مضمَّنة في مترجم الويب", line);
    std::string target = g.isLocal(callee) || g.globals.count(callee) ? callee : (kNatives.count(callee) ? "R." + callee : callee);
    return target + "(" + args(a) + ")";
}

std::string expr(const ExprPtr& e) {
    if (!e) return "null";
    switch (e->exprKind) {
        case ExprKind::Literal: {
            auto* l = static_cast<LiteralExpr*>(e.get());
            switch (l->kind) {
                case LiteralExpr::Kind::NUMBER: return numStr(l->number);
                case LiteralExpr::Kind::STRING: return jsStr(l->str);
                case LiteralExpr::Kind::BOOL: return l->boolean ? "true" : "false";
                default: return "null";
            }
        }
        case ExprKind::Variable: return varRef(static_cast<VariableExpr*>(e.get())->name);
        case ExprKind::Assign: {
            auto* a = static_cast<AssignExpr*>(e.get());
            return "(" + varRef(a->name) + " = " + expr(a->value) + ")";
        }
        case ExprKind::Binary: {
            auto* b = static_cast<BinaryExpr*>(e.get());
            if (b->op == TokenType::COPY_OF) return "R.copyOf(" + expr(b->left) + ", " + expr(b->right) + ")";
            if (b->op == TokenType::SAME_SHAPE) { warn("المعامل =::= غير مدعوم في الويب (يُعامل كـ ==)", e->line); return "(" + expr(b->left) + " === " + expr(b->right) + ")"; }
            return "(" + expr(b->left) + " " + opStr(b->op, e->line) + " " + expr(b->right) + ")";
        }
        case ExprKind::Logical: {
            auto* b = static_cast<LogicalExpr*>(e.get());
            return "(" + expr(b->left) + (b->op == TokenType::AND ? " && " : " || ") + expr(b->right) + ")";
        }
        case ExprKind::Conditional: {
            auto* c = static_cast<ConditionalExpr*>(e.get());
            return "(" + expr(c->condition) + " ? " + expr(c->whenTrue) + " : " + expr(c->whenFalse) + ")";
        }
        case ExprKind::Unary: {
            auto* u = static_cast<UnaryExpr*>(e.get());
            return "(" + std::string(u->op == TokenType::MINUS ? "-" : "!") + expr(u->right) + ")";
        }
        case ExprKind::Call: {
            auto* c = static_cast<CallExpr*>(e.get());
            return callExpr(c->callee, c->args, e->line);
        }
        case ExprKind::Array: {
            auto* a = static_cast<ArrayExpr*>(e.get());
            return "[" + args(a->elements) + "]";
        }
        case ExprKind::Map: {
            auto* m = static_cast<MapExpr*>(e.get());
            std::string o = "{";
            for (size_t i = 0; i < m->entries.size(); i++) {
                if (i) o += ", ";
                o += "[" + expr(m->entries[i].key) + "]: " + expr(m->entries[i].value);
            }
            return o + "}";
        }
        case ExprKind::Index: {
            auto* x = static_cast<IndexExpr*>(e.get());
            return expr(x->object) + "[" + expr(x->index) + "]";
        }
        case ExprKind::IndexSet: {
            auto* x = static_cast<IndexSetExpr*>(e.get());
            return "(" + expr(x->object) + "[" + expr(x->index) + "] = " + expr(x->value) + ")";
        }
        case ExprKind::Get: {
            auto* x = static_cast<GetExpr*>(e.get());
            return expr(x->object) + (isIdent(x->name) ? "." + x->name : "[" + jsStr(x->name) + "]");
        }
        case ExprKind::Set: {
            auto* x = static_cast<SetExpr*>(e.get());
            return "(" + expr(x->object) + (isIdent(x->name) ? "." + x->name : "[" + jsStr(x->name) + "]") + " = " + expr(x->value) + ")";
        }
        case ExprKind::MethodCall: {
            auto* x = static_cast<MethodCallExpr*>(e.get());
            return "R.method(" + expr(x->object) + ", " + jsStr(x->method) + (x->args.empty() ? "" : ", " + args(x->args)) + ")";
        }
        case ExprKind::CallValue: {
            auto* x = static_cast<CallValueExpr*>(e.get());
            return expr(x->callee) + "(" + args(x->args) + ")";
        }
        case ExprKind::Lambda: {
            warn("دالة مجهولة (fun) داخل تعبير: تُترجَم كما هي", e->line);
            return "undefined /* lambda غير مدعومة */";
        }
        default:
            warn("نوع تعبير غير مدعوم في الترجمة إلى الويب", e->line);
            return "undefined";
    }
}

// ───────────────────────────── العبارات (جسم الدوال) ─────────────────────────────
std::string stmt(const StmtPtr& s, int ind);
std::string block(const StmtPtr& s, int ind) {
    std::string pad(ind * 2, ' ');
    if (!s) return "{}";
    if (s->stmtKind == StmtKind::BlockStmt) {
        g.locals.emplace_back();
        std::string o = "{\n";
        for (auto& st : static_cast<BlockStmt*>(s.get())->statements) o += stmt(st, ind + 1);
        g.locals.pop_back();
        return o + pad + "}";
    }
    g.locals.emplace_back();
    std::string o = "{\n" + stmt(s, ind + 1) + pad + "}";
    g.locals.pop_back();
    return o;
}
std::string stmt(const StmtPtr& s, int ind) {
    std::string pad(ind * 2, ' ');
    if (!s) return "";
    switch (s->stmtKind) {
        case StmtKind::ExpressionStmt: return pad + expr(static_cast<ExpressionStmt*>(s.get())->expr) + ";\n";
        case StmtKind::PrintStmt: {
            auto* p = static_cast<PrintStmt*>(s.get());
            std::string o = pad + "console.log(" + args(p->exprs) + ");\n";
            return o;
        }
        case StmtKind::LetStmt: {
            auto* l = static_cast<LetStmt*>(s.get());
            std::string init = l->initializer ? expr(l->initializer) : "null";
            if (!g.locals.empty()) g.locals.back().insert(l->name);
            return pad + "let " + l->name + " = " + init + ";\n";
        }
        case StmtKind::BlockStmt: return pad + block(s, ind) + "\n";
        case StmtKind::IfStmt: {
            auto* i = static_cast<IfStmt*>(s.get());
            std::string o = pad + "if (" + expr(i->condition) + ") " + block(i->thenBranch, ind);
            if (i->elseBranch) {
                if (i->elseBranch->stmtKind == StmtKind::IfStmt) o += " else " + stmt(i->elseBranch, ind).substr(pad.size());
                else o += " else " + block(i->elseBranch, ind) + "\n";
            } else o += "\n";
            return o;
        }
        case StmtKind::WhileStmt: {
            auto* w = static_cast<WhileStmt*>(s.get());
            if (w->doneBlock) warn("كتلة #done لحلقة while غير مدعومة في الويب وستُهمَل", s->line);
            return pad + "while (" + expr(w->condition) + ") " + block(w->body, ind) + "\n";
        }
        case StmtKind::ForStmt: {
            auto* f = static_cast<ForStmt*>(s.get());
            if (f->doneBlock) warn("كتلة #done لحلقة for غير مدعومة في الويب وستُهمَل", s->line);
            g.locals.emplace_back();
            std::string init = f->initializer ? stmt(f->initializer, 0) : ";";
            while (!init.empty() && (init.back() == '\n' || init.back() == ';')) init.pop_back();
            std::string o = pad + "for (" + init + "; " + (f->condition ? expr(f->condition) : "") + "; " + (f->increment ? expr(f->increment) : "") + ") " + block(f->body, ind) + "\n";
            g.locals.pop_back();
            return o;
        }
        case StmtKind::ForInStmt: {
            auto* f = static_cast<ForInStmt*>(s.get());
            if (f->pattern) warn("تفكيك let+ داخل for…in غير مدعوم في الويب", s->line);
            g.locals.emplace_back(); g.locals.back().insert(f->varName);
            std::string o = pad + "for (const " + f->varName + " of R.iter(" + expr(f->iterable) + ")) " + block(f->body, ind) + "\n";
            g.locals.pop_back();
            return o;
        }
        case StmtKind::ReturnStmt: {
            auto* r = static_cast<ReturnStmt*>(s.get());
            return pad + "return" + (r->value ? " " + expr(r->value) : "") + ";\n";
        }
        case StmtKind::BreakStmt: return pad + "break;\n";
        case StmtKind::ContinueStmt: return pad + "continue;\n";
        case StmtKind::FunctionStmt: {
            auto* f = static_cast<FunctionStmt*>(s.get());
            if (!g.locals.empty()) g.locals.back().insert(f->name);
            g.locals.emplace_back();
            std::string ps;
            for (size_t i = 0; i < f->params.size(); i++) { if (i) ps += ", "; ps += f->params[i]; g.locals.back().insert(f->params[i]); }
            std::string o = pad + "function " + f->name + "(" + ps + ") " + block(f->body, ind) + "\n";
            g.locals.pop_back();
            return o;
        }
        default:
            warn("عبارة غير مدعومة داخل الدوال عند الترجمة إلى الويب (تُحوَّل إلى تعليق)", s->line);
            return pad + "/* عبارة غير مدعومة (سطر " + std::to_string(s->line) + ") */\n";
    }
}

// ───────────────────────────── شجرة الواجهة ─────────────────────────────
struct Binding { std::string id, key; std::string value; bool dynamic; };
struct Handler { std::string id, event, code; };
struct Out {
    std::string html;
    std::vector<Binding> bindings;
    std::vector<Handler> handlers;
    std::map<std::string, std::string> theme;   // role -> color
    std::string rootBg; int canvasW = 0, canvasH = 0; std::string screen;
    std::set<std::string> usedIds;
    int anon = 0;
} out;

// خصائص يعرفها الـ runtime (يجب أن تطابق جدول P في JS؛ يتحقق منها سكربت الاختبار)
const std::set<std::string> kProps = {
    "text","label","title","value","placeholder","type","src","url","href","alt","fit","checked","open","visible","enabled",
    "width","height","min_width","max_width","min_height","max_height","aspect","weight","flex",
    "padding","padding_left","padding_right","padding_top","padding_bottom","padding_x","padding_y",
    "margin","margin_left","margin_right","margin_top","margin_bottom","margin_x","margin_y",
    "gap","row_gap","column_gap","align","valign","justify","direction","columns","wrap",
    "background","bg","fill","color","textColor","radius","border","border_color","borderColor","opacity","elevation","shadow","shadowColor","shadowY","z",
    "size","bold","italic","underline","font","family","line_height","letter_spacing","transform","text_transform","labelSize","max_lines","variant","min","max","step",
    "ratio","icon","name","id","class","role","autofocus","readonly","multiline","rows","cursor","overflow","position","left","top","right","bottom","rotate","scale","display",
    "ariaLabel","aria_label","description","tooltip","lang","dir",
    "canvas","tone","gradient","message","initials","maxlength","secure","loading","error",
    // Pro: تخطيط ومظهر وحالات وحركة ومكوّنات
    "col_span","row_span","columns_min","align_self","order","sticky","inset","center","overflow_x","overflow_y","snap",
    "border_top","border_bottom","border_left","border_right","blur","filter","backdrop_blur","glass","outline","outline_color","ring",
    "text_gradient","clip","truncate","nowrap","text_align","select","pointer_events",
    "border_style","bg_opacity","pattern","pattern_color","pattern_size","decoration","maxLines",
    "font_weight","text_shadow","translate_x","translate_y",
    "hover_bg","hover_color","hover_scale","hover_opacity","hover_elevation","hover_lift","active_scale","focus_ring","transition",
    "animate","duration","delay","repeat","stagger","selected","active","level","items","current","total","pages","page",
    // Pro 2
    "tip","tip_pos","hover_border","focus_bg","focus_border","scrim","dismissible","reveal","scroll_progress",
    "object_position","duotone","parallax","inview","slide_interval","slide_zoom","shimmer","media_scrim","lazy","lightbox","before","after","split","before_label","after_label","compare_alt","link_title","link_desc","link_image","embed","images","captions","gallery_min","gallery_ratio","track","artist","cover",
    "count_to","count_prefix","count_suffix","count_decimals","hotkey","route","go","delta","data","labels","page_size","speed","diameter","values"};
// لواحق الاستجابة/الوضع الداكن: padding_md · bg_dark · width_lg …  (mobile-first، نفس نقاط توقف المحرّك)
const char* kSuffixes[] = {"_sm","_md","_lg","_xl","_dark","_print"};
bool splitSuffix(const std::string& k, std::string& base, std::string& sfx) {
    for (const char* x : kSuffixes) { std::string t = x; if (k.size() > t.size() && k.compare(k.size() - t.size(), t.size(), t) == 0) { base = k.substr(0, k.size() - t.size()); sfx = t; return true; } }
    return false;
}
const std::set<std::string> kEventProps = {"onTap","onClick","onChange","onInput","onSubmit","onFocus","onBlur","onHover","onPress","onLongPress","onKey","onVisible","onClose","onSwipeLeft","onSwipeRight"};
// خصائص تخص الجذر/الشاشة وتُعالَج خارج جدول P
const std::set<std::string> kRootProps = {"screen","canvas_width","canvas_height","canvas","bg","background","canvas_bg","dark","theme","mask","style","class","extends"};

struct KindInfo { const char* tag; const char* cls; bool voidEl; };
KindInfo kindInfo(const std::string& tag) {
    static const std::map<std::string, KindInfo> m = {
        {"column",{"div","col",false}},{"container",{"div","box",false}},{"row",{"div","row",false}},{"stack",{"div","stack",false}},{"box",{"div","box",false}},
        {"panel",{"div","box",false}},{"frame",{"div","box",false}},{"card",{"div","card",false}},
        {"grid",{"div","grid",false}},{"wrap",{"div","wrap",false}},{"spacer",{"div","spacer",false}},{"scaffold",{"div","scaffold",false}},
        {"splash",{"div","splash",false}},{"header",{"header","header",false}},{"topbar",{"header","topbar",false}},
        {"bottombar",{"footer","bottombar",false}},{"drawer",{"aside","drawer",false}},{"menu",{"nav","menu",false}},
        {"menuitem",{"button","menuitem",false}},{"table",{"div","table",false}},{"tablerow",{"div","tablerow",false}},
        {"text",{"p","text",false}},{"button",{"button","button",false}},{"iconbutton",{"button","button",false}},
        {"image",{"img","image",true}},{"input",{"input","input",true}},{"textfield",{"input","input",true}},
        {"textarea",{"textarea","input",false}},{"checkbox",{"input","checkbox",true}},{"switch",{"input","switch",true}},
        {"divider",{"hr","divider",true}},{"progress",{"progress","progress",false}},{"link",{"a","link",false}},
        {"video",{"video","video",false}},{"audio",{"audio","audio",false}},{"webview",{"iframe","webview",false}},
        {"dialog",{"div","dialog",false}},{"modal",{"div","dialog",false}},{"badge",{"span","badge",false}},{"tag",{"span","tag",false}},
        {"chip",{"span","tag",false}},{"kbd",{"kbd","kbd",false}},{"avatar",{"div","avatar",false}},{"select",{"select","input",false}},
        {"slider",{"input","slider",true}},{"radio",{"input","radio",true}},{"list",{"ul","list",false}},{"listitem",{"li","listitem",false}},
        {"icon",{"span","icon",false}},{"search",{"input","input",true}},{"date",{"input","input",true}},{"time",{"input","input",true}},
        {"banner",{"div","banner",false}},{"tabs",{"div","tabs",false}},{"tabitem",{"button","tabitem",false}},{"tooltip",{"span","tooltip",false}},
        {"skeleton",{"div","skeleton",false}},{"spinner",{"div","spinner",false}},
        {"accordion",{"details","accordion",false}},{"section",{"section","section",false}},{"main",{"main","main",false}},
        {"article",{"article","article",false}},{"sidebar",{"aside","sidebar",false}},{"aside",{"aside","sidebar",false}},
        {"footer",{"footer","footer",false}},{"nav",{"nav","nav",false}},{"form",{"form","form",false}},{"label",{"label","label",false}},
        {"heading",{"h2","text",false}},{"paragraph",{"p","text",false}},{"code",{"code","code",false}},{"codeblock",{"pre","code",false}},
        {"quote",{"blockquote","quote",false}},{"center",{"div","center",false}},{"page",{"div","container",false}},{"hero",{"section","hero",false}},
        {"emptystate",{"div","empty",false}},{"carousel",{"div","carousel",false}},{"timeline",{"ol","timeline",false}},{"timelineitem",{"li","timelineitem",false}},
        {"sheet",{"div","sheet",false}},{"fab",{"button","fab",false}},{"meter",{"meter","meter",false}},{"rating",{"div","rating",false}},
        {"steps",{"ol","steps",false}},{"breadcrumb",{"nav","breadcrumb",false}},{"pagination",{"nav","pagination",false}},{"alert",{"div","banner",false}},
        {"tabpanel",{"div","box",false}},
        {"stat",{"div","stat",false}},{"progressring",{"div","progressring",false}},{"sparkline",{"div","sparkline",false}},{"barchart",{"div","barchart",false}},
        {"donut",{"div","donut",false}},{"datatable",{"div","datatable",false}},{"dropdown",{"details","dropdown",false}},{"marquee",{"div","marquee",false}},{"compare",{"div","compare",false}},{"linkcard",{"div","linkcard",false}},{"gallery",{"div","gallery",false}},{"slideshow",{"div","slideshow",false}},{"audioplayer",{"div","audioplayer",false}},{"loop",{"div","box",false}},{"view",{"div","box",false}}};
    std::string k; for (char c : tag) k += (char)tolower((unsigned char)c);
    auto it = m.find(k);
    if (it != m.end()) return it->second;
    return {"div", "custom", false};
}
bool isKnownKind(const std::string& tag) {
    std::string k; for (char c : tag) k += (char)tolower((unsigned char)c);
    return std::string(kindInfo(tag).cls) != "custom" || k == "custom";
}

bool isConstExpr(const ExprPtr& e) {
    if (!e) return true;
    switch (e->exprKind) {
        case ExprKind::Literal: return true;
        case ExprKind::Unary: return isConstExpr(static_cast<UnaryExpr*>(e.get())->right);
        case ExprKind::Array: for (auto& x : static_cast<ArrayExpr*>(e.get())->elements) if (!isConstExpr(x)) return false; return true;
        default: return false;
    }
}
bool literalString(const ExprPtr& e, std::string& s) {
    if (!e || e->exprKind != ExprKind::Literal) return false;
    auto* l = static_cast<LiteralExpr*>(e.get());
    if (l->kind == LiteralExpr::Kind::STRING) { s = l->str; return true; }
    if (l->kind == LiteralExpr::Kind::NUMBER) { s = numStr(l->number); return true; }
    if (l->kind == LiteralExpr::Kind::BOOL) { s = l->boolean ? "true" : "false"; return true; }
    return false;
}

// ── اشتقاق ثيم من لون بذرة (تقريب مبسّط لـ <Palette seed=…>: المحرّك يستعمل لوحة tonal كاملة مع فحص WCAG) ──
bool parseHex(const std::string& h, int rgb[3]) {
    std::string x = h; if (!x.empty() && x[0] == '#') x = x.substr(1);
    if (x.size() == 3) x = std::string{x[0],x[0],x[1],x[1],x[2],x[2]};
    if (x.size() != 6) return false;
    for (int i = 0; i < 3; i++) { char* e; rgb[i] = (int)strtol(x.substr(i * 2, 2).c_str(), &e, 16); if (*e) return false; }
    return true;
}
std::string mixHex(const int a[3], const int b[3], double t) {
    char buf[8]; int c[3]; for (int i = 0; i < 3; i++) c[i] = (int)(a[i] * (1 - t) + b[i] * t + .5);
    snprintf(buf, sizeof buf, "#%02X%02X%02X", c[0], c[1], c[2]); return buf;
}
double lumOf(const int c[3]) {
    double f[3]; for (int i = 0; i < 3; i++) { double v = c[i] / 255.0; f[i] = v <= .03928 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); }
    return .2126 * f[0] + .7152 * f[1] + .0722 * f[2];
}
void deriveFromSeed(const std::string& seed, bool dark, std::map<std::string, std::string>& t) {
    int s[3], white[3] = {255,255,255}, black[3] = {0,0,0}, ink[3] = {30,30,46};
    if (!parseHex(seed, s)) { warn("seed غير صالح في <Palette>: " + seed, 0); return; }
    auto setIf = [&](const char* k, const std::string& v) { if (!t.count(k)) t[k] = v; };
    setIf("primary", mixHex(s, s, 0));
    if (dark) {
        int bg[3]; parseHex(mixHex(s, black, .88), bg); int sf[3]; parseHex(mixHex(s, black, .8), sf);
        setIf("background", mixHex(s, black, .9)); setIf("surface", mixHex(s, black, .8));
        setIf("text", "#F2F2FA"); setIf("text_muted", mixHex(s, white, .65)); setIf("border", mixHex(s, black, .6));
    } else {
        setIf("background", mixHex(s, white, .94)); setIf("surface", "#FFFFFF");
        setIf("text", mixHex(s, ink, .8)); setIf("text_muted", mixHex(ink, white, .45)); setIf("border", mixHex(s, white, .8));
    }
    setIf("secondary", mixHex(s, white, .35));
}
std::string uniqueId(const std::string& name) {
    std::string base = name.empty() ? "n" + std::to_string(++out.anon) : name;
    std::string id = "i-" + base, cand = id; int k = 2;
    while (!out.usedIds.insert(cand).second) cand = id + "-" + std::to_string(k++);
    return cand;
}

// يحوّل تعبير معالج حدث إلى جسم دالة JS
std::string handlerCode(const ExprPtr& e) {
    if (e && e->exprKind == ExprKind::Variable) {            // onTap=increment;  → اسم دالة بلا استدعاء
        std::string n = static_cast<VariableExpr*>(e.get())->name;
        if (g.globals.count(n)) return n + "(ev)";
        if (kActions.count(n)) { warn("الإجراء `" + n + "` يحتاج وسائط (مثل " + n + "(cell))", e->line); return "";}
        warn("معالج الحدث `" + n + "` غير معرَّف", e->line); return "";
    }
    return expr(e);
}

void emitView(const std::shared_ptr<ViewStmt>& v, int depth, bool isRoot);
// <Each list={xs} item="p" index="i"> … </Each> (ناتج <<each xs as p, i>> على بيانات حيّة): الجسم يُترجَم مرة واحدة كقالب (HTML + ربط + معالجات
// كدوال في (p, i)) ويكرّره runtime الصفحة لكل عنصر عندما تتغيّر القائمة؛ بقية الصفحة لا تُلمَس.
void emitEach(const std::shared_ptr<ViewStmt>& v, int depth) {
    std::string listCode = "[]", item = "it", idx = "i";
    for (auto& a : v->attrs) {
        if (a.key == "list") listCode = expr(a.value);
        else if (a.key == "item") literalString(a.value, item);
        else if (a.key == "index") literalString(a.value, idx);
    }
    std::string id = uniqueId(v->name), pad((size_t)depth * 2, ' ');
    out.html += pad + "<div id=\"" + id + "\" class=\"in-each\" style=\"display:contents\"></div>\n";
    std::string saveHtml = std::move(out.html);
    auto saveB = std::move(out.bindings); auto saveH = std::move(out.handlers);
    out.html.clear(); out.bindings.clear(); out.handlers.clear();
    g.locals.emplace_back(); g.locals.back().insert(item); g.locals.back().insert(idx);
    for (auto& c : v->children) emitView(c, 0, false);
    g.locals.pop_back();
    std::string tpl = std::move(out.html), bs, hs;
    for (auto& b : out.bindings) bs += (bs.empty() ? "" : ",") + std::string("[") + jsStr(b.id) + "," + jsStr(b.key) + "," + b.value + "]";
    for (auto& h : out.handlers) {
        if (h.event == "__bind__" || h.event == "__bindc__") hs += (hs.empty() ? "" : ",") + std::string("[") + jsStr(h.id) + "," + jsStr(h.event) + "," + h.code + "]";
        else hs += (hs.empty() ? "" : ",") + std::string("[") + jsStr(h.id) + "," + jsStr(h.event) + ",(ev)=>{ " + h.code + "; }]";
    }
    out.html = std::move(saveHtml); out.bindings = std::move(saveB); out.handlers = std::move(saveH);
    std::string params = "(" + item + "," + idx + ")=>";
    out.bindings.push_back({id, "__each__", "[()=>(" + listCode + "), " + jsStr(tpl) + ", " + params + "[" + bs + "], " + params + "[" + hs + "]]", false});
}

void emitView(const std::shared_ptr<ViewStmt>& v, int depth, bool isRoot) {
    if (v->kindTag == "Each") { emitEach(v, depth); return; }
    std::string tagName = v->kindTag.empty() ? (v->role == UiRole::LOOP ? "loop" : "box") : v->kindTag;
    if (v->role == UiRole::LOOP) tagName = "loop";
    KindInfo ki = kindInfo(tagName);
    if (!isKnownKind(tagName))
        warn("المكوّن `" + tagName + "` غير معروف لمترجم الويب: يُترجَم إلى <div> عام مع data-indsin-kind", v->line);
    std::string id = uniqueId(v->name);
    std::string tag = ki.tag;

    // text/label كابن ثابت (للقراءة بدون JS ولمحركات البحث)
    std::string staticText, staticSrc;
    std::string tc = (std::string(ki.cls) == "button" || std::string(ki.cls) == "menuitem" || std::string(ki.cls) == "tabitem") ? "label" : "text";
    bool boolInputLike = false;
    for (auto& a : v->attrs) {
        if (a.key == tc && literalString(a.value, staticText)) {}
        if ((a.key == "src" || a.key == "url") && literalString(a.value, staticSrc)) {}
    }
    (void)boolInputLike;

    // سمات خاصة بالوسم الأصلي
    std::string attrs = " id=\"" + id + "\" class=\"in-" + ki.cls + "\" data-indsin-kind=\"" + htmlEsc(tagName) + "\"";
    if (std::string(ki.cls) == "checkbox") attrs += " type=\"checkbox\"";
    if (std::string(ki.cls) == "switch") attrs += " type=\"checkbox\" role=\"switch\"";
    if (std::string(ki.cls) == "radio") attrs += " type=\"radio\"";
    if (std::string(ki.cls) == "slider") attrs += " type=\"range\"";
    if (std::string(ki.cls) == "button" || std::string(ki.cls) == "menuitem" || std::string(ki.cls) == "tabitem") attrs += " type=\"button\"";
    if (std::string(ki.cls) == "dialog") attrs += " role=\"dialog\" aria-modal=\"true\"";
    if (std::string(ki.cls) == "table") attrs += " role=\"table\"";
    if (std::string(ki.cls) == "tablerow") attrs += " role=\"row\"";
    if (std::string(ki.cls) == "banner") attrs += " role=\"status\"";
    if (std::string(ki.cls) == "fab") attrs += " type=\"button\"";
    if (std::string(ki.cls) == "sheet") attrs += " role=\"dialog\" aria-modal=\"true\"";
    if (std::string(ki.cls) == "carousel") attrs += " role=\"region\" aria-roledescription=\"carousel\"";
    if (std::string(tagName.size() ? tagName : "") == "TabPanel" || tagName == "tabpanel") attrs += " role=\"tabpanel\"";
    if (std::string(ki.cls) == "tabs") attrs += " role=\"tablist\"";
    if (std::string(ki.cls) == "tabitem") attrs += " role=\"tab\"";
    if (std::string(ki.cls) == "heading") {}
    if (std::string(ki.cls) == "image" && !staticSrc.empty()) attrs += " src=\"" + htmlEsc(staticSrc) + "\"";
    if (std::string(ki.cls) == "image") attrs += " alt=\"\"";
    if (std::string(ki.cls) == "text") {
        std::string size; for (auto& a : v->attrs) if (a.key == "size") literalString(a.value, size);
        if (size == "heading") tag = "h1"; else if (size == "title") tag = "h2"; else if (size == "subtitle") tag = "h3";
    }
    if (std::string(ki.cls) == "input" && tag == "input") {
        for (auto& a : v->attrs) if (a.key == "type") { std::string t; if (literalString(a.value, t)) attrs += " type=\"" + htmlEsc(t) + "\""; }
        if (tagName == "Search" || tagName == "search") attrs += " type=\"search\"";
        if (tagName == "Date" || tagName == "date") attrs += " type=\"date\"";
        if (tagName == "Time" || tagName == "time") attrs += " type=\"time\"";
    }

    if (std::string(ki.tag) == "h2" && std::string(ki.cls) == "text" && (tagName == "Heading" || tagName == "heading")) {   // <Heading level=1..6>
        for (auto& a : v->attrs) if (a.key == "level") { std::string lv; if (literalString(a.value, lv) && lv.size() == 1 && lv[0] >= '1' && lv[0] <= '6') tag = "h" + lv; }
    }
    std::string pad((size_t)depth * 2, ' ');
    out.html += pad + "<" + tag + attrs + ">";
    if (std::string(ki.cls) == "accordion" || std::string(ki.cls) == "dropdown") {   // <Accordion title="…"> → <details><summary>
        std::string t; for (auto& a : v->attrs) if (a.key == "title") literalString(a.value, t);
        out.html += (std::string(ki.cls) == "accordion" ? std::string("<summary class=\"in-summary\">") : std::string("<summary>")) + htmlEsc(t) + "</summary>";
    }

    // الخصائص
    for (auto& a : v->attrs) {
        const std::string& k = a.key;
        if (kEventProps.count(k)) {
            std::string ev = (k == "onTap" || k == "onClick" || k == "onPress") ? "click" : (k == "onChange") ? "change" :
                (k == "onInput") ? "input" : (k == "onSubmit") ? "submit" : (k == "onFocus") ? "focus" : (k == "onBlur") ? "blur" :
                (k == "onHover") ? "mouseenter" : (k == "onLongPress") ? "contextmenu" :
                (k == "onVisible") ? "in-visible" : (k == "onClose") ? "in-close" : (k == "onSwipeLeft") ? "in-swipel" : (k == "onSwipeRight") ? "in-swiper" : "keydown";
            std::string code = handlerCode(a.value);
            if (!code.empty()) out.handlers.push_back({id, ev, code});
            continue;
        }
        if (isRoot && kRootProps.count(k) && !kProps.count(k) && k != "canvas") continue;
        if (isRoot && (k == "screen" || k == "canvas_width" || k == "canvas_height" || k == "canvas" || k == "canvas_bg")) {
            std::string s; literalString(a.value, s);
            if (k == "screen") out.screen = s; else if (k == "canvas_width") out.canvasW = atoi(s.c_str());
            else if (k == "canvas_height") out.canvasH = atoi(s.c_str());
            else { bool dynC = !isConstExpr(a.value); out.bindings.push_back({"indsin-root", "canvas", dynC ? "()=>" + expr(a.value) : expr(a.value), dynC}); }
            continue;
        }
        if (k == "mask" || k == "extends" || k == "style") continue;
        std::string sBase, sSfx;
        if (!kProps.count(k) && splitSuffix(k, sBase, sSfx) && kProps.count(sBase)) {
            bool hasBase = false; for (auto& o : v->attrs) if (o.key == sBase) hasBase = true;
            if (!hasBase) warn("`" + k + "` على `" + tagName + "` بلا قيمة أساسية `" + sBase + "`: عند عدم تحقق الشرط لن تُستعاد قيمة افتراضية", a.line);
        } else if (!kProps.count(k)) {
            warn("الخاصية `" + k + "` على `" + tagName + "` غير مدعومة في الترجمة إلى الويب (تُحفَظ كـ data-in-" + k + ")", a.line);
        }
        bool dyn = !isConstExpr(a.value);
        std::string code = expr(a.value);
        out.bindings.push_back({id, k, dyn ? "()=>" + code : code, dyn});
        // ربط ثنائي الاتجاه للحقول: value=cell / checked=cell
        bool field = std::string(ki.cls) == "rating" || std::string(ki.cls) == "pagination" || std::string(ki.cls) == "input" || std::string(ki.cls) == "checkbox" || std::string(ki.cls) == "switch" ||
                     std::string(ki.cls) == "slider" || std::string(ki.cls) == "radio";
        if (field && (k == "value" || k == "checked" || k == "page" || (k == "current" && std::string(ki.cls) == "pagination")) && a.value && a.value->exprKind == ExprKind::Variable) {
            const std::string& n = static_cast<VariableExpr*>(a.value.get())->name;
            if (g.warps.count(n) && !g.isLocal(n))
                out.handlers.push_back({id, "__bind__", jsStr(n) + "," + jsStr(k)});
        }
        // ربط ثنائي الاتجاه لحقل حاوية: value={prefs.name} / checked={prefs.dark}  (container.storage / container.api)
        if (field && (k == "value" || k == "checked") && a.value && a.value->exprKind == ExprKind::Get) {
            auto* ge = static_cast<GetExpr*>(a.value.get());
            if (ge->object && ge->object->exprKind == ExprKind::Variable) {
                const std::string& cn = static_cast<VariableExpr*>(ge->object.get())->name;
                if (g.containers.count(cn) && !g.isLocal(cn))
                    out.handlers.push_back({id, "__bindc__", jsStr(cn) + "," + jsStr(ge->name) + "," + jsStr(k)});
            }
        }
    }
    for (auto& b : v->attrs) (void)b;
    if (!staticText.empty() && (tc == "text" || tc == "label")) out.html += htmlEsc(staticText);
    if (ki.voidEl) { out.html += "\n"; return; }
    if (!v->children.empty()) out.html += "\n";
    for (auto& c : v->children) emitView(c, depth + 1, false);
    out.html += (v->children.empty() ? "" : pad) + "</" + tag + ">\n";
}

// يجمع عناصر المستوى الأعلى (داخل الحاويات أيضاً): warp/let/fun/theme/view
std::vector<std::shared_ptr<ViewStmt>> g_roots;
std::string g_userJs;
std::string g_containerJs;   // تعريفات حاويات الويب (تُكتب قبل كود المستخدم كي لا يصطدم أي استدعاء مبكر بـ TDZ)

// ── حاويات الويب: container.storage (تخزين محلي دائم) و container.api (جلب في الخلفية) ──
// حقول الإعداد المحجوزة (لا تصير حقولاً تفاعلية بل تُمرَّر للـ runtime كإعداد).
const std::set<std::string> kStorageCfg = {"store", "storeKey", "version", "ttl", "sync"};
const std::set<std::string> kApiCfg = {"baseUrl", "path", "method", "headers", "token", "timeout", "retry", "backoff", "cache", "every",
                                       "autoload", "debounce", "persist", "pauseHidden", "query", "pick", "body", "credentials", "mock",
                                       "append", "dedupe", "maxItems", "stream", "streamMode"};
bool bodyHasLet(const std::vector<StmtPtr>& body, const char* name) {
    for (auto& st : body) if (st && st->stmtKind == StmtKind::LetStmt && static_cast<LetStmt*>(st.get())->name == name) return true;
    return false;
}
// storage دائماً حقيقية. api حقيقية فقط عند وجود baseUrl (كما في المفسّر الأصلي)؛ بدونها تبقى محاكاة route كما كانت.
bool isWebContainer(ContainerStmt* c) {
    if (c->name.empty() || !isIdent(c->name)) return false;
    if (c->kind == ContainerKind::STORAGE) return true;
    return c->kind == ContainerKind::API && bodyHasLet(c->body, "baseUrl");
}
void emitWebContainer(ContainerStmt* c) {
    const bool isStorage = c->kind == ContainerKind::STORAGE;
    const auto& cfgNames = isStorage ? kStorageCfg : kApiCfg;
    std::string fields, cfg;
    for (auto& st : c->body) {
        if (!st) continue;
        if (st->stmtKind == StmtKind::LetStmt) {
            auto* l = static_cast<LetStmt*>(st.get());
            std::string init = l->initializer ? expr(l->initializer) : "null";
            (cfgNames.count(l->name) ? cfg : fields) += jsStr(l->name) + ": " + init + ", ";
        } else if (st->stmtKind == StmtKind::RouteStmt) {
            warn("`route` (محاكاة) داخل `" + c->name + "` لا تُنفَّذ في الويب: الطلبات تذهب إلى baseUrl الحقيقي", st->line);
        } else if (st->stmtKind == StmtKind::MaskStmt) {
        } else {
            warn(std::string("عبارة غير مدعومة داخل ") + (isStorage ? "container.storage" : "container.api") + " `" + c->name + "` (المسموح: let فقط)", st->line);
        }
    }
    g_containerJs += "const " + c->name + " = IN." + (isStorage ? "storage" : "api") + "(" + jsStr(c->name) + ", {" + fields + "}, {" + cfg + "});\n";
}
std::vector<std::string> g_warpInitJs;

void collectDecls(const std::vector<StmtPtr>& body);
bool isWebContainer(ContainerStmt* c);
void handleStmt(const StmtPtr& s) {
    switch (s->stmtKind) {
        case StmtKind::WarpStmt: {
            auto* w = static_cast<WarpStmt*>(s.get());
            g.warps.insert(w->name); g.warpInit[w->name] = w->initializer;
            break;
        }
        case StmtKind::LetStmt: g.globals.insert(static_cast<LetStmt*>(s.get())->name); break;
        case StmtKind::FunctionStmt: g.globals.insert(static_cast<FunctionStmt*>(s.get())->name); break;
        case StmtKind::ContainerStmt: {
            auto* c = static_cast<ContainerStmt*>(s.get());
            if (isWebContainer(c)) { g.containers.insert(c->name); g.globals.insert(c->name); }
            else collectDecls(c->body);
            break;
        }
        default: break;
    }
}
void collectDecls(const std::vector<StmtPtr>& body) { for (auto& s : body) handleStmt(s); }

void translateTop(const std::vector<StmtPtr>& body) {
    for (auto& s : body) {
        switch (s->stmtKind) {
            case StmtKind::ViewStmt: g_roots.push_back(std::static_pointer_cast<ViewStmt>(s)); break;
            case StmtKind::ContainerStmt: {
                auto* c = static_cast<ContainerStmt*>(s.get());
                if (isWebContainer(c)) emitWebContainer(c); else translateTop(c->body);
                break;
            }
            case StmtKind::WarpStmt: {
                auto* w = static_cast<WarpStmt*>(s.get());
                g_warpInitJs.push_back(jsStr(w->name) + ": " + expr(w->initializer));
                break;
            }
            case StmtKind::LetStmt: {
                auto* l = static_cast<LetStmt*>(s.get());
                g_userJs += "var " + l->name + " = " + (l->initializer ? expr(l->initializer) : "null") + ";\n";
                break;
            }
            case StmtKind::FunctionStmt: g_userJs += stmt(s, 0); break;
            case StmtKind::ThemeStmt: {
                auto* t = static_cast<ThemeStmt*>(s.get());
                bool active = false, dark = false; std::map<std::string, std::string> vals;
                for (auto& a : t->attrs) {
                    std::string v;
                    if (a.key == "active") { if (literalString(a.value, v)) active = v == "true"; }
                    else if (a.key == "dark") { if (literalString(a.value, v)) dark = v == "true"; }
                    else if (a.key == "mode") { if (literalString(a.value, v)) dark = v == "dark"; }
                    else if (literalString(a.value, v)) vals[a.key] = v;
                }
                if (vals.count("seed")) { std::string sd = vals["seed"]; vals.erase("seed"); deriveFromSeed(sd, dark, vals); }
                if (active || out.theme.empty()) for (auto& kv : vals) out.theme[kv.first] = kv.second;
                break;
            }
            case StmtKind::ImportStmt: warn("@import غير مدعوم في الترجمة إلى الويب: مكتبات Rin لا تُضمَّن", s->line); break;
            case StmtKind::ExpressionStmt: case StmtKind::PrintStmt: case StmtKind::IfStmt:
                g_userJs += stmt(s, 0); break;
            default: warn("عبارة على مستوى الملف غير مدعومة في الترجمة إلى الويب وتم تجاهلها", s->line); break;
        }
    }
}

// ───────────────────────────── Runtime + CSS (جزء ثابت) ─────────────────────────────
#include "indsin2web_runtime.inc"

std::string readAll(const std::string& p, bool& ok) {
    std::ifstream f(p, std::ios::binary); ok = (bool)f;
    std::stringstream ss; ss << f.rdbuf(); return ss.str();
}

} // namespace

// js/ts من مكتبات indsin: تُنفَّذ مرة واحدة (Indsin = IN)، ثم تُعرَّف كل مكتبة كمتغيّر عام بنفس اسمها ليصل إليها acme.fn(...)
static std::string libWebJs(const indsin::lib::WebAssets& w) {
    std::string r = w.js;
    for (auto& n : w.libs) r += "const " + n + " = IN.libs[" + jsStr(n) + "];\n";
    if (!w.libs.empty()) r += "IN.libsReady();\n";
    return r;
}

int main(int argc, char** argv) {
    std::string in, outPath, title, lang = "en", dir = "", report, desc, themeColor, iconPath, ogImage, embedNative, appDir; bool noApp = false;
    bool langExplicit = false;
    bool pwa = false;
    bool check = false, strict = false, fragment = false, desugarOnly = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto need = [&](const char* n) -> std::string { if (i + 1 >= argc) { fprintf(stderr, "الخيار %s يحتاج قيمة\n", n); exit(64); } return argv[++i]; };
        if (a == "-o") outPath = need("-o"); else if (a == "--check") check = true; else if (a == "--strict") strict = true;
        else if (a == "--title") title = need("--title"); else if (a == "--lang") { lang = need("--lang"); langExplicit = true; } else if (a == "--dir") dir = need("--dir");
        else if (a == "--description") desc = need("--description"); else if (a == "--theme-color") themeColor = need("--theme-color");
        else if (a == "--pwa") pwa = true; else if (a == "--icon") iconPath = need("--icon"); else if (a == "--og-image") ogImage = need("--og-image");
        else if (a == "--embed-native") embedNative = need("--embed-native");
        else if (a == "--app-dir") appDir = need("--app-dir");
        else if (a == "--no-app") noApp = true;
        else if (a == "--lib-path") indsin::lib::addSearchPath(need("--lib-path"));
        else if (a == "--allow-native") indsin::lib::setAllowNative(true);
        else if (a == "--fragment") fragment = true; else if (a == "--desugar") desugarOnly = true; else if (a == "--report") report = need("--report");
        else if (a == "-h" || a == "--help") {
            puts("  [--embed-native draw.json]  يضمّن DrawList المحرّك الأصلي مع راسم canvas وزرّ تبديل (web/native/split)\n");
            puts("indsin2web — مترجم Indsin إلى HTML/CSS/JS\n  indsin2web input.rin [-o out.html] [--check] [--strict] [--title T] [--lang ar] [--dir rtl|ltr] [--fragment] [--report r.json]\n    [--description T] [--theme-color #RRGGBB] [--og-image URL]   وسوم SEO/OpenGraph\n    [--no-app]   تعطيل الاكتشاف التلقائي\n    [--app-dir D]   هوية التطبيق من container.app (container.appExport): head.html + app.json + manifest\n    [--pwa [--icon icon.png]]   يكتب manifest.webmanifest + sw.js بجوار الناتج ويسجّل العامل (يعمل بلا اتصال)");
            return 0;
        } else if (!a.empty() && a[0] == '-') { fprintf(stderr, "خيار غير معروف: %s\n", a.c_str()); return 64; }
        else in = a;
    }
    if (in.empty()) { fprintf(stderr, "usage: indsin2web input.rin [-o out.html]\n"); return 64; }
    bool ok; std::string src = readAll(in, ok);
    if (!ok) { fprintf(stderr, "%s: تعذّرت القراءة\n", in.c_str()); return 1; }
    indsin::lib::setBaseDir(indsin::lib::dirOf(in)); // <Use lib="…" /> تُحَل نسبةً لمجلد الملف ثم --lib-path/INDSIN_LIB_PATH
    const bool dirExplicit = !dir.empty();   // --dir صريح يتقدّم على هوية --app-dir
    if (dir.empty()) dir = (lang == "ar" || lang == "he" || lang == "fa" || lang == "ur") ? "rtl" : "ltr";

    std::vector<StmtPtr> program;
    try {
        std::string desugared = indsin::tags::desugarWeb(src);
        if (desugarOnly) { std::cout << desugared; return 0; }
        Lexer lexer(desugared, in);
        Parser parser(lexer.scanTokens(), in);
        program = parser.parse();
    } catch (const indsin::tags::TagError& e) {
        fprintf(stderr, "%s:%d: error: %s\n", in.c_str(), e.line, e.message.c_str()); return 1;
    } catch (const RinError& e) {
        fprintf(stderr, "%s:%d: error: %s\n", in.c_str(), e.line, e.message.c_str()); return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "%s: error: %s\n", in.c_str(), e.what()); return 1;
    }

    collectDecls(program);
    translateTop(program);
    if (g_roots.empty()) { fprintf(stderr, "%s: error: لا يوجد جذر واجهة (@view/@loop/وسم) في الملف\n", in.c_str()); return 1; }
    for (auto& r : g_roots) emitView(r, 2, true);

    // خصائص الجذر: bg → خلفية الصفحة
    for (auto& b : out.bindings)
        if (b.id == "i-" + g_roots[0]->name && (b.key == "bg" || b.key == "background") && !b.dynamic) { /* يبقى على العنصر نفسه */ }

    for (auto& d : g_diags) fprintf(stderr, "%s:%d: warning: %s\n", in.c_str(), d.line, d.message.c_str());
    if (!report.empty()) {
        std::ofstream r(report);
        r << "{\n  \"file\": " << jsStr(in) << ",\n  \"elements\": " << out.usedIds.size() << ",\n  \"bindings\": " << out.bindings.size()
          << ",\n  \"handlers\": " << out.handlers.size() << ",\n  \"warnings\": [";
        for (size_t i = 0; i < g_diags.size(); i++) r << (i ? "," : "") << "\n    {\"line\": " << g_diags[i].line << ", \"message\": " << jsStr(g_diags[i].message) << "}";
        r << (g_diags.empty() ? "" : "\n  ") << "]\n}\n";
    }
    if (check) { fprintf(stderr, "%s: OK (%zu عنصر، %zu ربط، %zu معالج، %zu تحذير)\n", in.c_str(), out.usedIds.size(), out.bindings.size(), out.handlers.size(), g_diags.size());
                 return (strict && !g_diags.empty()) ? 2 : 0; }

    // ── التجميع ──
    std::string themeCss = ":root{";
    for (auto& kv : out.theme) themeCss += "--in-" + kv.first + ":" + kv.second + ";";
    {   // لون النص فوق primary (تباين WCAG تقريباً)
        auto it = out.theme.find("primary"); int c[3];
        if (it != out.theme.end() && parseHex(it->second, c)) themeCss += "--in-on-primary:" + std::string(lumOf(c) > .179 ? "#000000" : "#FFFFFF") + ";";
    }
    themeCss += "}";
    std::string screenCss;
    {
        int w = out.canvasW, h = out.canvasH;
        static const std::map<std::string, std::pair<int,int>> presets = {{"watch",{184,224}},{"phone_small",{360,640}},{"phone",{390,844}},
            {"phone_large",{430,932}},{"foldable",{673,841}},{"square",{600,600}},{"tablet",{768,1024}}};
        if (!out.screen.empty()) { auto it = presets.find(out.screen); if (it != presets.end()) { w = it->second.first; h = it->second.second; } }
        if (w) screenCss += ".in-screen{max-width:" + std::to_string(w) + "px;margin-inline:auto}";
        if (h) screenCss += ".in-screen{min-height:" + std::to_string(h) + "px}";
    }
    std::string js = "\"use strict\";\n" + std::string(kRuntimeJs) + "\n";
    const indsin::lib::WebAssets libWeb = indsin::lib::webAssets();
    js += "const S = IN.state({" ;
    for (size_t i = 0; i < g_warpInitJs.size(); i++) js += (i ? ", " : "") + g_warpInitJs[i];
    js += "});\nconst A = IN.actions(S), R = IN.natives, indsin = IN.indsin;\n" + libWebJs(libWeb) + g_containerJs + g_userJs;
    js += "IN.boot(S, [\n";
    for (size_t i = 0; i < out.bindings.size(); i++) {
        auto& b = out.bindings[i];
        js += "  [" + jsStr(b.id) + ", " + jsStr(b.key) + ", " + b.value + "]" + (i + 1 < out.bindings.size() ? ",\n" : "\n");
    }
    js += "], [\n";
    for (size_t i = 0; i < out.handlers.size(); i++) {
        auto& h = out.handlers[i];
        if (h.event == "__bind__" || h.event == "__bindc__") js += "  [" + jsStr(h.id) + ", " + jsStr(h.event) + ", " + h.code + "]";
        else js += "  [" + jsStr(h.id) + ", " + jsStr(h.event) + ", (ev)=>{ " + h.code + "; }]";
        js += i + 1 < out.handlers.size() ? ",\n" : "\n";
    }
    js += "]);\n";

    std::string page;
    if (title.empty()) { title = in; auto p = title.find_last_of("/\\"); if (p != std::string::npos) title = title.substr(p + 1); auto d = title.rfind('.'); if (d != std::string::npos) title = title.substr(0, d); }
    std::string headExtra;
    std::string appJson;        // app.json الخام ⇒ يُضمَّن في الصفحة كمصدر للمتصفح (window.APP)
    if (appDir.empty() && !noApp) {   // اكتشاف تلقائي: app.json + head.html بجوار الملف المصدر ⇒ هوية التطبيق بلا --app-dir
        std::string idir = in.find_last_of("/\\") == std::string::npos ? "." : in.substr(0, in.find_last_of("/\\"));
        bool a1 = false, a2 = false; readAll(idir + "/app.json", a1); readAll(idir + "/head.html", a2);
        if (a1 && a2) appDir = idir;
    }
    std::string appSfx;         // لاحقة لغة head/manifest عند اختيار نسخة لغة
    std::string appHead;        // --app-dir: <head> كامل من container.appExport (title/SEO/OG/أيقونات/manifest/JSON-LD)
    if (!appDir.empty()) {
        bool hok = false, jok = false;
        // --lang صريح + وجود head.<lang>.html (container.appExport مع locales) ⇒ نستعمل نسخة تلك اللغة
        std::string sfx;
        if (langExplicit) { bool lok = false; readAll(appDir + "/head." + lang + ".html", lok); if (lok) sfx = "." + lang; }
        appSfx = sfx;
        std::string hh = readAll(appDir + "/head" + sfx + ".html", hok), js_ = readAll(appDir + "/app.json", jok);
        if (!hok) { fprintf(stderr, "--app-dir: لا يوجد %s/head.html (شغّل container.appExport أولاً)\n", appDir.c_str()); return 64; }
        // نحذف charset/viewport (نكتبهما بأنفسنا) ونُبقي الباقي كما هو
        std::istringstream hs(hh); std::string ln;
        while (std::getline(hs, ln)) { if (ln.find("<meta charset") != std::string::npos || ln.find("name=\"viewport\"") != std::string::npos) continue; appHead += ln + "\n"; }
        auto field = [&](const char* k) { std::string key = std::string("\"") + k + "\":\""; size_t p = js_.find(key); if (p == std::string::npos) return std::string(); p += key.size(); size_t e = js_.find('"', p); return e == std::string::npos ? std::string() : js_.substr(p, e - p); };
        if (jok) appJson = js_;
        if (jok) { std::string l = field("lang"), d = field("dir"); if (!l.empty() && sfx.empty()) lang = l; if (!d.empty() && !dirExplicit && sfx.empty()) dir = d; }
        if (title.empty()) { size_t a1 = appHead.find("<title>"), a2 = appHead.find("</title>"); if (a1 != std::string::npos && a2 != std::string::npos && a2 > a1) title = appHead.substr(a1 + 7, a2 - a1 - 7); }
    }
    if (themeColor.empty()) { auto it = out.theme.find("primary"); themeColor = it != out.theme.end() ? it->second : "#6C5CE7"; }
    headExtra += "<meta name=\"theme-color\" content=\"" + htmlEsc(themeColor) + "\">\n";
    if (!desc.empty()) headExtra += "<meta name=\"description\" content=\"" + htmlEsc(desc) + "\">\n<meta property=\"og:description\" content=\"" + htmlEsc(desc) + "\">\n";
    headExtra += "<meta property=\"og:title\" content=\"" + htmlEsc(title) + "\">\n<meta property=\"og:type\" content=\"website\">\n";
    if (!ogImage.empty()) headExtra += "<meta property=\"og:image\" content=\"" + htmlEsc(ogImage) + "\">\n";
    std::string pwaJs;
    if (pwa) {
        if (outPath.empty() || outPath == "-" || fragment) { fprintf(stderr, "--pwa يحتاج -o ملف.html (وليس --fragment)\n"); return 64; }
        std::string dirp = outPath.find_last_of("/\\") == std::string::npos ? "." : outPath.substr(0, outPath.find_last_of("/\\"));
        std::string base = outPath.find_last_of("/\\") == std::string::npos ? outPath : outPath.substr(outPath.find_last_of("/\\") + 1);
        auto bgIt = out.theme.find("background"); std::string bgc = bgIt != out.theme.end() ? bgIt->second : "#FFFFFF";
        std::string icon = iconPath.empty() ? "" : iconPath.substr(iconPath.find_last_of("/\\") == std::string::npos ? 0 : iconPath.find_last_of("/\\") + 1);
        std::ofstream m(dirp + "/manifest.webmanifest", std::ios::binary);
        m << "{\n  \"name\": " << jsStr(title) << ",\n  \"short_name\": " << jsStr(title.substr(0, 12)) << ",\n  \"start_url\": " << jsStr("./" + base)
          << ",\n  \"display\": \"standalone\",\n  \"lang\": " << jsStr(lang) << ",\n  \"dir\": " << jsStr(dir) << ",\n  \"background_color\": " << jsStr(bgc)
          << ",\n  \"theme_color\": " << jsStr(themeColor) << ",\n  \"icons\": [" << (icon.empty() ? "" : "{\"src\": " + jsStr(icon) + ", \"sizes\": \"any\", \"purpose\": \"any\"}") << "]\n}\n";
        std::ofstream w(dirp + "/sw.js", std::ios::binary);
        w << "// service worker: شبكة أولاً ثم الكاش (يعمل بلا اتصال بعد أول زيارة)\nconst C = \"indsin-v1\", F = [\"./\", " << jsStr("./" + base) << ", \"./manifest.webmanifest\"" << (icon.empty() ? "" : ", " + jsStr("./" + icon)) << "];\n"
          << "self.addEventListener(\"install\", e => { e.waitUntil(caches.open(C).then(c => c.addAll(F)).then(() => self.skipWaiting())); });\n"
          << "self.addEventListener(\"activate\", e => { e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k !== C).map(k => caches.delete(k)))).then(() => self.clients.claim())); });\n"
          << "self.addEventListener(\"fetch\", e => { if (e.request.method !== \"GET\") return; e.respondWith(fetch(e.request).then(r => { const c = r.clone(); caches.open(C).then(x => x.put(e.request, c)); return r; }).catch(() => caches.match(e.request))); });\n";
        if (!w || !m) { fprintf(stderr, "تعذّرت كتابة ملفات PWA في %s\n", dirp.c_str()); return 1; }
        headExtra += "<link rel=\"manifest\" href=\"manifest.webmanifest\">\n";
        if (!icon.empty()) headExtra += "<link rel=\"apple-touch-icon\" href=\"" + htmlEsc(icon) + "\">\n";
        pwaJs = "if (\"serviceWorker\" in navigator && /^https?:$/.test(location.protocol)) navigator.serviceWorker.register(\"sw.js\").catch(() => {});\n";
    }
    if (!appDir.empty()) {   // هوية container.app تحلّ محلّ وسوم title/theme/description/og/manifest المولَّدة أعلاه
        headExtra = appHead;
        if (!appJson.empty()) {   // الهوية مصدر للمتصفح أيضاً: <script type=application/json id=app-identity> + window.APP
            std::string j; for (size_t k = 0; k < appJson.size(); k++) { if (appJson[k] == '<') j += "\\u003c"; else j += appJson[k]; }
            while (!j.empty() && (j.back() == '\n' || j.back() == ' ')) j.pop_back();
            headExtra += "<script type=\"application/json\" id=\"app-identity\">" + j + "</script>\n<script>try{window.APP=JSON.parse(document.getElementById(\"app-identity\").textContent);Object.freeze(window.APP)}catch(e){}</script>\n";
        }
        if (!fragment && !outPath.empty() && outPath != "-") {   // manifest التطبيق يُنسخ بجوار الناتج (بدل manifest --pwa المبسّط)
            std::string dirp = outPath.find_last_of("/\\") == std::string::npos ? "." : outPath.substr(0, outPath.find_last_of("/\\"));
            bool mok = false; std::string mf = readAll(appDir + "/manifest" + appSfx + ".webmanifest", mok);
            if (mok) { std::ofstream mo(dirp + "/manifest.webmanifest", std::ios::binary); mo << mf; }
        }
    }
    std::string nativeBlock;
    if (!embedNative.empty() && !fragment) {   // جسر المحرّك الأصلي: JSON الـ DrawList + راسم canvas + زرّ تبديل العرض
        bool nok; std::string nj = readAll(embedNative, nok);
        if (!nok) { fprintf(stderr, "%s: تعذّرت القراءة\n", embedNative.c_str()); return 1; }
        for (size_t q = 0; (q = nj.find("</", q)) != std::string::npos; q += 2) nj.replace(q, 2, "<\\/");
        nativeBlock = "<script type=\"application/json\" id=\"indsin-native\">" + nj + "</script>\n<script>\n" + kHybridJs + "</script>\n";
    }
    if (fragment) {
        page = "<style>" + std::string(kBaseCss) + themeCss + screenCss + libWeb.css + "</style>\n<div class=\"in-screen\" id=\"indsin-root\">\n" + out.html + "</div>\n<script>\n" + js + "</script>\n";
    } else {
        page = "<!doctype html>\n<html lang=\"" + htmlEsc(lang) + "\" dir=\"" + htmlEsc(dir) + "\">\n<head>\n<meta charset=\"utf-8\">\n"
               "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<meta name=\"generator\" content=\"indsin2web\">\n" + (appDir.empty() ? "<title>" + htmlEsc(title) + "</title>\n" : std::string()) + headExtra + "<style>\n" +
               kBaseCss + themeCss + screenCss + libWeb.css + "\n</style>\n</head>\n<body>\n<div class=\"in-screen\" id=\"indsin-root\">\n" + out.html +
               "</div>\n<noscript>هذه الصفحة تحتاج JavaScript لتطبيق الأنماط والتفاعل.</noscript>\n<script>\n" + js + pwaJs + "</script>\n" + nativeBlock + "</body>\n</html>\n";
    }
    if (outPath.empty() || outPath == "-") std::cout << page;
    else { std::ofstream f(outPath, std::ios::binary); f << page; if (!f) { fprintf(stderr, "تعذّرت الكتابة إلى %s\n", outPath.c_str()); return 1; } }
    if (strict && !g_diags.empty()) return 2;
    return 0;
}
