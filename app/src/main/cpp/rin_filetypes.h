// rin_filetypes.h — امتدادات ملفات لغة Rin ذات الأدوار (docs/FILE_EXTENSIONS.md)
//
// كما أن `main.rin` برنامج و`x.og.rin` مكتبة و`x.zpp` جزء مكتبة و`x.rinz` ملف تشغيل، فهذه أربعة امتدادات
// أخرى هي **جزء من اللغة نفسها** (ملفات نصية بلغة Rin، يعرفها المحمّل والمعالج المسبق والـ CLI)، لا أدوات خارجية:
//
//   .rint  اختبارات  — ملف اختبارات: test()/suite()/expect_*() متاحة تلقائياً، ويُشغَّل بـ `rin run x.rint` أو `rin test`.
//   .rinh  إعلانات   — «ترويسة»: let/enum/fun/class فقط، بلا أي أثر جانبي أعلى المستوى؛ تُستورَد بـ @import.
//   .rinm  ماكرو     — توجيهات RIN___ وتعليقات فقط؛ تُضمَّن بـ RIN___include (يفحصها المعالج المسبق عند التضمين).
//   .rind  بيانات    — حرفيات Rin فقط (خريطة بمفاتيح بلا اقتباس، تعليقات، فاصلة أخيرة في الخرائط)؛ تُستورَد كـ JSON: @import "x.rind" as cfg;
//
// الترويسة بلا اعتماد على المفسّر: تعتمد على rin_ast.h وrin_preproc.h فقط، فيستعملها المفسّر والـ CLI والاختبارات.
#pragma once

#include "rin_ast.h"
#include "rin_preproc.h"

#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace rin::ft {

inline constexpr const char* kTestExt   = ".rint";
inline constexpr const char* kHeaderExt = ".rinh";
inline constexpr const char* kMacroExt  = ".rinm";
inline constexpr const char* kDataExt   = ".rind";

enum class Role { None, Test, Header, Macro, Data };

inline bool endsWithCI(const std::string& s, const char* ext) {
    const size_t n = std::char_traits<char>::length(ext);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(s[s.size() - n + i])) != ext[i]) return false;
    return true;
}

// دور الملف من امتداده. الروابط البعيدة (http/https) لا دور لها هنا.
inline Role roleOf(const std::string& path) {
    if (path.rfind("http://", 0) == 0 || path.rfind("https://", 0) == 0) return Role::None;
    if (endsWithCI(path, kTestExt)) return Role::Test;
    if (endsWithCI(path, kHeaderExt)) return Role::Header;
    if (endsWithCI(path, kMacroExt)) return Role::Macro;
    if (endsWithCI(path, kDataExt)) return Role::Data;
    return Role::None;
}
inline bool isRoleFile(const std::string& path) { return roleOf(path) != Role::None; }

inline const char* roleName(Role r) {
    switch (r) {
        case Role::Test: return "test";
        case Role::Header: return "header";
        case Role::Macro: return "macro";
        case Role::Data: return "data";
        default: return "";
    }
}

struct Problem {
    int line = 0;
    std::string message;
    std::string hint;
};

// ---------------------------------------------------------------------------------------------
// .rinh — إعلانات فقط
// ---------------------------------------------------------------------------------------------
namespace detail {

// تعبير بلا أثر جانبي عند الاستيراد: لا نداءات ولا إسناد ولا كتابة. الدوال المجهولة (Lambda) إعلان فلا تُفحص أجسامها.
inline bool pureExpr(const ExprPtr& e, std::string& why) {
    if (!e) return true;
    switch (e->exprKind) {
        case ExprKind::Literal:
        case ExprKind::Variable:
        case ExprKind::Lambda: return true;
        case ExprKind::Unary: return pureExpr(std::static_pointer_cast<UnaryExpr>(e)->right, why);
        case ExprKind::Binary: { auto b = std::static_pointer_cast<BinaryExpr>(e); return pureExpr(b->left, why) && pureExpr(b->right, why); }
        case ExprKind::Logical: { auto b = std::static_pointer_cast<LogicalExpr>(e); return pureExpr(b->left, why) && pureExpr(b->right, why); }
        case ExprKind::Conditional: {
            auto c = std::static_pointer_cast<ConditionalExpr>(e);
            return pureExpr(c->condition, why) && pureExpr(c->whenTrue, why) && pureExpr(c->whenFalse, why);
        }
        case ExprKind::Array: {
            for (auto& x : std::static_pointer_cast<ArrayExpr>(e)->elements) if (!pureExpr(x, why)) return false;
            return true;
        }
        case ExprKind::Map: {
            for (auto& kv : std::static_pointer_cast<MapExpr>(e)->entries) if (!pureExpr(kv.key, why) || !pureExpr(kv.value, why)) return false;
            return true;
        }
        case ExprKind::Index: { auto i = std::static_pointer_cast<IndexExpr>(e); return pureExpr(i->object, why) && pureExpr(i->index, why); }
        case ExprKind::Get: return pureExpr(std::static_pointer_cast<GetExpr>(e)->object, why);
        case ExprKind::Call:
        case ExprKind::MethodCall:
        case ExprKind::CallValue: why = "a function call runs code when the header is imported"; return false;
        case ExprKind::Assign:
        case ExprKind::Set:
        case ExprKind::IndexSet:
        case ExprKind::PatternAssign: why = "an assignment is a side effect"; return false;
        default: why = "this expression is not a pure declaration value"; return false;
    }
}

inline const char* stmtLabel(StmtKind k) {
    switch (k) {
        case StmtKind::PrintStmt: return "print";
        case StmtKind::ExpressionStmt: return "an expression statement";
        case StmtKind::IfStmt: case StmtKind::PlusConditionStmt: return "if";
        case StmtKind::WhileStmt: return "while";
        case StmtKind::ForStmt: case StmtKind::ForInStmt: return "a loop";
        case StmtKind::MatchStmt: return "match";
        case StmtKind::TryCatchStmt: return "try/catch";
        case StmtKind::ThrowStmt: return "throw";
        case StmtKind::ContainerStmt: return "@container";
        case StmtKind::SaveStmt: return "save";
        case StmtKind::BlockStmt: return "a bare block";
        default: return "executable code";
    }
}

} // namespace detail

// يفحص عبارات ملف .rinh: مسموح فقط let/let+/text/fun/class/struct/enum/@import. كل ما عداها (print، حلقات، شروط،
// نداءات…) أثر جانبي لا مكان له في ملف إعلانات.
inline std::vector<Problem> checkHeader(const std::vector<StmtPtr>& stmts) {
    std::vector<Problem> out;
    for (auto& st : stmts) {
        if (!st) continue;
        std::string why;
        switch (st->stmtKind) {
            case StmtKind::FunctionStmt: case StmtKind::ClassStmt: case StmtKind::EnumStmt:
            case StmtKind::ImportStmt: case StmtKind::ImportSelectedStmt:
                break;
            case StmtKind::LetStmt:
                if (!detail::pureExpr(std::static_pointer_cast<LetStmt>(st)->initializer, why))
                    out.push_back({st->line, "`let` initializer is not a pure declaration: " + why,
                                   "use a literal/constant expression; move the call into a .rin or .rinz file"});
                break;
            case StmtKind::TextStmt:
                if (!detail::pureExpr(std::static_pointer_cast<TextStmt>(st)->initializer, why))
                    out.push_back({st->line, "`text` initializer is not a pure declaration: " + why, "use a literal string"});
                break;
            case StmtKind::LetPatternStmt:
                if (!detail::pureExpr(std::static_pointer_cast<LetPatternStmt>(st)->initializer, why))
                    out.push_back({st->line, "destructuring initializer is not a pure declaration: " + why, ""});
                break;
            case StmtKind::LetGroupStmt:
                for (auto& it : std::static_pointer_cast<LetGroupStmt>(st)->items) {
                    if (it && it->stmtKind == StmtKind::LetStmt &&
                        !detail::pureExpr(std::static_pointer_cast<LetStmt>(it)->initializer, why))
                        out.push_back({it->line, "`let` initializer is not a pure declaration: " + why, ""});
                }
                break;
            default:
                out.push_back({st->line, std::string("a .rinh header may only contain declarations, but found ") + detail::stmtLabel(st->stmtKind),
                               "allowed: let, text, fun, class/struct, enum, @import — put executable code in a .rin file"});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
// .rinm — ماكروات فقط (المنطق في rin_preproc.h كي يستعمله المعالج المسبق عند RIN___include)
// ---------------------------------------------------------------------------------------------
inline std::vector<Problem> checkMacroText(const std::string& text) {
    std::vector<Problem> out;
    for (auto& p : pp::macroFileProblems(text)) out.push_back({p.first, p.second, "keep .rinm to RIN___define/if/include/container… directives"});
    return out;
}

// ---------------------------------------------------------------------------------------------
// .rind — بيانات بحرفيات Rin فقط
// ---------------------------------------------------------------------------------------------
namespace detail {
inline bool dataExpr(const ExprPtr& e, std::string& why) {
    if (!e) return true;
    switch (e->exprKind) {
        case ExprKind::Literal: return true;
        case ExprKind::Unary: return dataExpr(std::static_pointer_cast<UnaryExpr>(e)->right, why);
        case ExprKind::Binary: { auto b = std::static_pointer_cast<BinaryExpr>(e); return dataExpr(b->left, why) && dataExpr(b->right, why); }
        case ExprKind::Array: {
            for (auto& x : std::static_pointer_cast<ArrayExpr>(e)->elements) if (!dataExpr(x, why)) return false;
            return true;
        }
        case ExprKind::Map: {
            for (auto& kv : std::static_pointer_cast<MapExpr>(e)->entries) if (!dataExpr(kv.key, why) || !dataExpr(kv.value, why)) return false;
            return true;
        }
        case ExprKind::Variable: why = "names/variables are not data (quote strings, or use true/false/nil)"; return false;
        case ExprKind::Call: case ExprKind::MethodCall: case ExprKind::CallValue:
            why = "function calls are code, not data"; return false;
        case ExprKind::Lambda: why = "functions are code, not data"; return false;
        default: why = "only literals, arrays, maps and simple arithmetic are allowed in .rind data"; return false;
    }
}
} // namespace detail

// يلفّ نص .rind كتصريح واحد كي يمرّ على Lexer/Parser الحقيقيين بلا أي تغيير فيهما. البادئة على نفس السطر الأول
// فتبقى أرقام الأسطر صحيحة؛ و«;» الأخيرة (إن وُجدت) تُزال.
inline std::string dataWrap(const std::string& text) {
    size_t b = text.size();
    while (b > 0 && (std::isspace(static_cast<unsigned char>(text[b - 1])) || text[b - 1] == ';')) --b;
    return "let __rind__ = " + text.substr(0, b) + ";\n";
}
inline constexpr const char* kDataVar = "__rind__";

// يفحص جذر الملف بعد التحليل: يجب أن يكون تصريحاً واحداً initializer-ه بيانات صرفة.
inline std::vector<Problem> checkDataStatements(const std::vector<StmtPtr>& stmts) {
    std::vector<Problem> out;
    if (stmts.size() != 1 || !stmts[0] || stmts[0]->stmtKind != StmtKind::LetStmt) {
        out.push_back({stmts.empty() ? 1 : stmts.back()->line, "a .rind file must contain exactly one value (usually a { ... } map)",
                       "write the data once: { name: \"x\", ports: [80, 443] }"});
        return out;
    }
    auto let = std::static_pointer_cast<LetStmt>(stmts[0]);
    std::string why;
    if (!detail::dataExpr(let->initializer, why)) out.push_back({let->initializer ? let->initializer->line : stmts[0]->line, why, "a .rind file is data only"});
    else if (!let->initializer || let->initializer->exprKind != ExprKind::Map)
        out.push_back({stmts[0]->line, "the root of a .rind file must be a { ... } map", "each top-level key becomes a variable on import"});
    return out;
}

// ---------------------------------------------------------------------------------------------
// .rint — مُشغِّل الاختبارات (يُحقَن قبل الملف وبعده؛ مكتوب بـ Rin نفسها)
// ---------------------------------------------------------------------------------------------
inline const char* testPreludeRaw() {
    return R"RINT(
let __rint = {tests: [], before: [], after: [], prefix: "", pass: 0, fail: 0, skip: 0, only: false};
fun __rint_show(v) { if (type(v) == "string") { return "\"" + v + "\""; } return str(v); }
fun __rint_msg(msg, fallback) { if (msg == nil) { return fallback; } return msg + " — " + fallback; }
fun test(name, f) { push(__rint["tests"], {name: __rint["prefix"] + name, fn: f, skip: false, only: false}); }
fun skip(name, f) { push(__rint["tests"], {name: __rint["prefix"] + name, fn: f, skip: true, only: false}); }
fun only(name, f) { __rint["only"] = true; push(__rint["tests"], {name: __rint["prefix"] + name, fn: f, skip: false, only: true}); }
fun suite(name, f) { let old = __rint["prefix"]; __rint["prefix"] = old + name + " › "; f(); __rint["prefix"] = old; }
fun before_each(f) { push(__rint["before"], f); }
fun after_each(f) { push(__rint["after"], f); }
fun expect(cond, msg = nil) { if (!cond) { throw __rint_msg(msg, "assertion failed"); } }
fun expect_true(v, msg = nil) { if (v != true) { throw __rint_msg(msg, "expected true, got " + __rint_show(v)); } }
fun expect_false(v, msg = nil) { if (v != false) { throw __rint_msg(msg, "expected false, got " + __rint_show(v)); } }
fun expect_nil(v, msg = nil) { if (v != nil) { throw __rint_msg(msg, "expected nil, got " + __rint_show(v)); } }
fun expect_eq(actual, expected, msg = nil) { if (actual != expected) { throw __rint_msg(msg, "expected " + __rint_show(expected) + ", got " + __rint_show(actual)); } }
fun expect_ne(actual, other, msg = nil) { if (actual == other) { throw __rint_msg(msg, "expected a value different from " + __rint_show(other)); } }
fun expect_near(actual, expected, eps = nil, msg = nil) { let e = eps; if (e == nil) { e = 0.000001; } if (abs(actual - expected) > e) { throw __rint_msg(msg, "expected " + str(expected) + " ± " + str(e) + ", got " + str(actual)); } }
fun expect_contains(hay, needle, msg = nil) { if (!contains(hay, needle)) { throw __rint_msg(msg, __rint_show(hay) + " does not contain " + __rint_show(needle)); } }
fun expect_len(v, n, msg = nil) { if (len(v) != n) { throw __rint_msg(msg, "expected length " + str(n) + ", got " + str(len(v))); } }
fun expect_throws(f, needle = nil, msg = nil) {
    let threw = false; let etxt = "";
    try { f(); } catch (e) { threw = true; etxt = str(e.message); }
    if (!threw) { throw __rint_msg(msg, "expected an error, but nothing was thrown"); }
    if (needle != nil && !contains(etxt, needle)) { throw __rint_msg(msg, "error " + __rint_show(etxt) + " does not contain " + __rint_show(needle)); }
}
fun test_fail(msg = nil) { throw __rint_msg(msg, "explicit failure"); }
fun __rint_run() {
    for t in __rint["tests"] {
        if (t["skip"] || (__rint["only"] && !t["only"])) { __rint["skip"] += 1; print "○ " + t["name"]; continue; }
        let err = nil;
        try {
            for b in __rint["before"] { b(); }
            t["fn"]();
        } catch (e) { err = str(e.message); }
        try { for a in __rint["after"] { a(); } } catch (e2) { if (err == nil) { err = "after_each: " + str(e2.message); } }
        if (err == nil) { __rint["pass"] += 1; print "✓ " + t["name"]; }
        else { __rint["fail"] += 1; print "✗ " + t["name"]; print "    " + err; }
    }
    print "─ " + str(__rint["pass"]) + " ناجح، " + str(__rint["fail"]) + " فاشل، " + str(__rint["skip"]) + " متخطّى";
    if (__rint["fail"] > 0) { exit(1); }
}
)RINT";
}

// المقدمة على سطر واحد (تُحذف الأسطر الجديدة) كي لا تُزاح أرقام أسطر ملف المستخدم في رسائل الأخطاء —
// نفس حيلة rinzPrelude في الـ CLI.
inline std::string testPrelude() {
    std::string s = testPreludeRaw(), o;
    o.reserve(s.size());
    for (char c : s) o += (c == '\n' ? ' ' : c);
    return o;
}
inline std::string testPostlude() { return "\n__rint_run();\n"; }

// يلفّ مصدر ملف .rint: [مقدمة على السطر الأول] + المصدر + [تشغيل المُشغِّل]. لغير .rint يعيد المصدر كما هو.
inline std::string wrapSource(const std::string& path, const std::string& source) {
    if (roleOf(path) != Role::Test) return source;
    return testPrelude() + source + testPostlude();
}

} // namespace rin::ft
