// rinsyn_semantic.cpp — المرحلة الدلالية: تصنيف الرموز بحسب السياق + مخطط الرموز + الطيّ + التشخيصات.
// منطق التصنيف محمول من app/src/main/cpp/editor/rin_editor_tools.h (حلقات، مفاهيم، قوالب، رموز) ومُوسَّع
// (builtins/namespaces، تصريحات let، معاملات الدوال ونطاقها، كتل @، المعالج المسبق، OOP، تدفق).
#include "rinsyn_semantic.h"
#include <algorithm>
#include <cstring>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace rinsyn { namespace in {

namespace {

struct Sem {
    std::vector<Tok>& all;
    const std::vector<std::string>& lines;
    const Options& opt;
    SemResult& R;
    const Words& W = words();

    std::vector<int> sig;                 // فهارس في all
    std::vector<int> match;               // j → شريك القوس (فهرس sig) أو -1
    std::vector<char> braceKind;          // لكل j من نوع LBrace: 'F','C','B','O'
    size_t N = 0;

    Sem(std::vector<Tok>& a, const std::vector<std::string>& l, const Options& o, SemResult& r) : all(a), lines(l), opt(o), R(r) {}

    // ───── وصول ─────
    Tok& T(size_t j) { return all[sig[j]]; }
    TT ty(size_t j) const { return j < N ? all[sig[j]].t : TT::Semi; }
    Kind& kd(size_t j) { return all[sig[j]].k; }
    std::string_view lx(size_t j) const {
        if (j >= N) return {};
        const Tok& t = all[sig[j]];
        return std::string_view(lines[t.line]).substr(t.s, t.e - t.s);
    }
    int lnOf(size_t j) const { return j < N ? all[sig[j]].line : 0; }
    bool isId(size_t j, const char* w = nullptr) const { return j < N && ty(j) == TT::Ident && (!w || lx(j) == w); }
    bool isT(size_t j, TT t) const { return j < N && ty(j) == t; }
    bool plain(size_t j) { return kd(j) == Kind::Ident || kd(j) == Kind::Call; }
    bool nameLike(size_t j) const {
        if (j >= N || ty(j) == TT::Str || ty(j) == TT::Number) return false;
        auto w = lx(j); if (w.empty()) return false;
        unsigned char c = (unsigned char)w[0];
        return isIdStart(c);
    }
    bool afterDot(size_t j) const { return j > 0 && ty(j - 1) == TT::Dot; }
    bool adjacent(size_t a, size_t b) { return lnOf(a) == lnOf(b) && T(a).e == T(b).s; }

    std::vector<char> hdrLine;            // سطر يبدأ بترويسة كتلة (@… أو .end أو توجيه)
    bool stmt(size_t j) {
        if (j == 0) return true;
        TT p = ty(j - 1);
        if (p == TT::Semi || p == TT::LBrace || p == TT::RBrace || p == TT::Else) return true;
        if (p == TT::Colon && j >= 2 && ty(j - 2) == TT::Ident) return j < 3 || stmt(j - 2);
        // بعد سطر ترويسة (@container=x بلا ;) أو توجيه معالج
        if (lnOf(j - 1) < lnOf(j) && lnOf(j - 1) < (int)hdrLine.size() && hdrLine[lnOf(j - 1)] && lnOf(j) > lnOf(j - 1)) return true;
        if (T(j - 1).flags & F_PP) return true;
        return false;
    }

    void diag(int line, int sc, int ec, Severity sv, const char* code, std::string msg, int eline = -1) {
        Diagnostic d; d.line = line; d.startCol = sc; d.endLine = eline < 0 ? line : eline; d.endCol = ec; d.severity = sv; d.code = code; d.message = std::move(msg);
        R.diags.push_back(std::move(d));
    }
    void diagTok(size_t j, Severity sv, const char* code, std::string msg) { diag(T(j).line, T(j).s, T(j).e, sv, code, std::move(msg)); }

    // ───── 1) الأقواس ─────
    void pairBrackets() {
        match.assign(N, -1);
        std::vector<size_t> st;
        auto isOpen = [&](TT t) { return t == TT::LParen || t == TT::LBracket || t == TT::LBrace || t == TT::HashLBracket; };
        auto want = [&](TT c) { return c == TT::RParen ? TT::LParen : c == TT::RBracket ? TT::LBracket : TT::LBrace; };
        static const Kind lv[3] = {Kind::Bracket0, Kind::Bracket1, Kind::Bracket2};
        for (size_t j = 0; j < N; ++j) {
            TT t = ty(j);
            if (isOpen(t)) {
                if (opt.bracketColors) kd(j) = lv[st.size() % 3];
                st.push_back(j);
            } else if (t == TT::RParen || t == TT::RBracket || t == TT::RBrace) {
                TT w = want(t);
                auto opens = [&](size_t o) { return ty(o) == w || (w == TT::LBracket && ty(o) == TT::HashLBracket); };
                int k = (int)st.size() - 1;
                while (k >= 0 && !opens(st[k])) --k;
                if (k >= 0 && k == (int)st.size() - 1) {
                    match[j] = (int)st[k]; match[st[k]] = (int)j; kd(j) = kd(st[k]); st.pop_back();
                } else if (k >= 0) {
                    // قوس/أقواس فُتحت ولم تُغلق قبل هذا الإغلاق
                    for (int q = (int)st.size() - 1; q > k; --q) { kd(st[q]) = Kind::Error; diagTok(st[q], Severity::Error, "RS0101", "قوس غير مغلق: لا يطابقه إغلاق قبل `" + std::string(lx(j)) + "`"); }
                    match[j] = (int)st[k]; match[st[k]] = (int)j; kd(j) = kd(st[k]); st.resize(k);
                } else {
                    kd(j) = Kind::Error; diagTok(j, Severity::Error, "RS0102", "قوس إغلاق بلا فتح مطابق");
                }
            }
        }
        for (size_t q : st) { kd(q) = Kind::Error; diagTok(q, Severity::Error, "RS0101", "قوس غير مغلق"); }
    }

    // ───── 2) تصريحات + تصنيف المعرّفات ─────
    std::unordered_set<std::string> funNames, classNames, macroNames, tmplNames;

    void collectDecls() {
        for (auto w : W.nsTypes) classNames.insert(std::string(w));
        for (size_t j = 0; j + 1 < N; ++j) {
            if (ty(j) == TT::Fun && isId(j + 1) && isT(j + 2, TT::LParen)) funNames.insert(std::string(lx(j + 1)));
            if (ty(j) == TT::Ident && !afterDot(j)) {
                auto w = lx(j);
                if ((w == "class" || w == "struct" || w == "enum" || w == "interface" || w == "trait") && isId(j + 1) && (stmt(j) || isModifier(j - 1)))
                    classNames.insert(std::string(lx(j + 1)));
            }
            if (ty(j) == TT::Directive && (T(j).flags & F_PP)) {
                std::string_view d = lx(j);
                if (d.size() > 6 && d.substr(0, 6) == "RIN___") {
                    std::string r = resolveDirective(d.substr(6));
                    if ((r == "define" || r == "container") && isId(j + 1) && lnOf(j + 1) == lnOf(j)) macroNames.insert(std::string(lx(j + 1)));
                }
            }
        }
    }
    bool isModifier(size_t j) {
        if (j >= N) return false;
        auto w = lx(j);
        return ty(j) == TT::Ident && (w == "abstract" || w == "final" || w == "export" || w == "public" || w == "private" || w == "protected" || w == "static" || w == "open" || w == "sealed");
    }

    // alias مستخدم (RIN___alias d define)
    std::unordered_map<std::string, std::string> userAlias;
    std::string resolveDirective(std::string_view n) {
        std::string s(n);
        auto ua = userAlias.find(s);
        if (ua != userAlias.end()) return ua->second;
        auto sc = W.shortcut(n);
        if (!sc.empty()) { std::string r(sc); if (r == "pragma once") return "pragma"; return r; }
        return s;
    }

    void directivesPass() {
        for (size_t j = 0; j < N; ++j) {
            if (ty(j) != TT::Directive || !(T(j).flags & F_PP)) continue;
            std::string_view d = lx(j);
            if (d.size() < 6 || d.substr(0, 6) != "RIN___") { continue; }   // {{"…"}} {{%s-t%}} تبقى Preprocessor
            std::string name(d.substr(6));
            std::string r = resolveDirective(name);
            bool known = W.has(W.ppDirectives, r);
            if (name.empty() || !known) {
                kd(j) = Kind::Error;
                diagTok(j, Severity::Error, "RS0201", "توجيه معالج مسبق غير معروف: " + std::string(d));
                continue;
            }
            const int L = lnOf(j);
            if (r == "alias") {
                size_t a = j + 1;
                if (isId(a) && lnOf(a) == L) {
                    size_t b = a + 1;
                    if (isT(b, TT::Equal) && lnOf(b) == L) ++b;
                    if (b < N && lnOf(b) == L && (ty(b) == TT::Ident || ty(b) != TT::Semi)) {
                        std::string target = resolveDirective(lx(b));
                        if (W.has(W.ppDirectives, target)) userAlias[std::string(lx(a))] = target;
                    }
                    kd(a) = Kind::Macro;
                }
            } else if (r == "unalias") {
                if (isId(j + 1) && lnOf(j + 1) == L) { userAlias.erase(std::string(lx(j + 1))); kd(j + 1) = Kind::Macro; }
            } else if (r == "define" || r == "undef" || r == "ifdef" || r == "ifndef" || r == "container" || r == "make" || r == "with") {
                size_t a = j + 1;
                if (a < N && lnOf(a) == L && (ty(a) == TT::Ident || ty(a) == TT::Word || nameLike(a))) {
                    kd(a) = Kind::Macro;
                    size_t p = a + 1;
                    std::unordered_set<std::string> params;
                    if (p < N && lnOf(p) == L && adjacent(a, p) && (ty(p) == TT::LParen || ty(p) == TT::LBracket || ty(p) == TT::LBrace) && (r == "define" || r == "container" || r == "make" || r == "with")) {
                        // معاملات الماكرو/القالب (في make/with هي وسائط فعلية فلا تُلوَّن معاملات)
                        int m = match[p];
                        if (r == "define" || r == "container") {
                            for (int q = (int)p + 1; q < m && m > 0; ++q) if (ty(q) == TT::Ident && lnOf(q) == L) { kd(q) = Kind::Parameter; params.insert(std::string(lx(q))); }
                        }
                        // جسم الماكرو على نفس السطر
                        if (r == "define") for (size_t q = (m > 0 ? m + 1 : p + 1); q < N && lnOf(q) == L; ++q)
                            if (ty(q) == TT::Ident && params.count(std::string(lx(q)))) kd(q) = Kind::Parameter;
                    }
                    if (r == "make" || r == "with") {   // ... as Name [kind=K]
                        for (size_t q = a + 1; q < N && lnOf(q) == L; ++q)
                            if (isId(q, "as") && isId(q + 1) && lnOf(q + 1) == L) { kd(q) = Kind::Modifier; kd(q + 1) = Kind::Variable; break; }
                    }
                }
            }
        }
    }

    void classifyIdents() {
        for (size_t j = 0; j < N; ++j) {
            Tok& tk = T(j);
            if (tk.t == TT::Ident && tk.k == Kind::Builtin) continue;      // ?! الإدخال
            if (tk.t != TT::Ident && tk.t != TT::Word) continue;
            std::string_view w = lx(j);
            const bool dot = afterDot(j);
            const bool call = isT(j + 1, TT::LParen);
            if (tk.t == TT::Word) {
                // كلمات محجوزة (container, link, …) بعد نقطة تُقرأ أعضاء/وسوماً لا كلمات
                if (dot && j >= 2 && (ty(j - 2) == TT::Ident || ty(j - 2) == TT::RParen || ty(j - 2) == TT::RBracket)) kd(j) = call ? Kind::Call : Kind::Property;
                continue;
            }
            if (kd(j) != Kind::Ident) continue;

            if (dot) {
                if (j >= 2 && ty(j - 2) == TT::Ident && W.has(W.namespaces, lx(j - 2)) && !funNames.count(std::string(lx(j - 2)))) {
                    auto* mem = W.membersOf(lx(j - 2));
                    if (mem && W.has(*mem, w)) { kd(j) = call ? Kind::Builtin : Kind::Property; continue; }
                }
                if (call) { kd(j) = Kind::Call; continue; }
                if (j >= 2 && (ty(j - 2) == TT::Ident || ty(j - 2) == TT::RParen || ty(j - 2) == TT::RBracket || ty(j - 2) == TT::Str || ty(j - 2) == TT::Word)) kd(j) = Kind::Property;
                continue;
            }
            std::string sw(w);
            if (!w.empty() && w[0] == '#') {
                if (w == "#do" || w == "#done" || w == "#ban" || w == "#ignorance") kd(j) = Kind::Control;
                else if (w == "#to" || w == "#downto") kd(j) = Kind::Modifier;
                else if (call) kd(j) = Kind::Builtin;
                continue;
            }
            if (W.has(W.ppMacros, w) || macroNames.count(sw)) { kd(j) = Kind::Macro; continue; }
            if (classNames.count(sw)) { kd(j) = Kind::Class; continue; }
            if (call) {
                if (!funNames.count(sw) && W.has(W.builtins, w)) kd(j) = Kind::Builtin;
                else if (!w.empty() && w[0] >= 'A' && w[0] <= 'Z' && !funNames.count(sw) && false) kd(j) = Kind::Class;
                else kd(j) = Kind::Call;
                continue;
            }
            if (isT(j + 1, TT::Dot) && W.has(W.namespaces, w) && !funNames.count(sw)) { kd(j) = Kind::Namespace; continue; }
        }
    }

    // ───── 3) الحلقات والمفاهيم (محمول من rin_editor_tools.h) ─────
    long findBodyBrace(size_t from) {
        int depth = 0;
        for (size_t j = from; j < N && j < from + 96; ++j) {
            TT t = ty(j);
            if (t == TT::LParen || t == TT::LBracket || t == TT::HashLBracket) depth++;
            else if (t == TT::RParen || t == TT::RBracket) { if (--depth < 0) return -1; }
            else if (depth == 0) { if (t == TT::LBrace) return (long)j; if (t == TT::Semi) return -1; }
        }
        return -1;
    }
    bool headerHasIn(size_t from, size_t to) {
        int depth = 0;
        for (size_t j = from; j < to && j < N; ++j) {
            TT t = ty(j);
            if (t == TT::LParen || t == TT::LBracket) depth++;
            else if (t == TT::RParen || t == TT::RBracket) depth--;
            else if (depth == 0 && t == TT::Ident && lx(j) == "in") return true;
        }
        return false;
    }
    void markHeader(size_t from, bool exprForm) {
        int depth = 0;
        for (size_t j = from; j < N && j < from + 160; ++j) {
            TT t = ty(j);
            if (t == TT::LParen || t == TT::LBracket) { depth++; continue; }
            if (t == TT::RParen || t == TT::RBracket) { if (--depth < 0) return; continue; }
            if (t == TT::Semi) return;
            if (t == TT::LBrace) { if (exprForm) { depth++; continue; } if (depth == 0) return; depth++; continue; }
            if (t == TT::RBrace) { if (--depth < 0) return; continue; }
            if (t != TT::Ident) continue;
            if (afterDot(j)) continue;
            if (isT(j + 1, TT::LParen) || isT(j + 1, TT::Dot)) continue;
            if (depth == 0 && W.has(W.loopMods, lx(j))) kd(j) = Kind::Modifier;
        }
    }

    void loops() {
        for (size_t i = 0; i < N; ++i) {
            TT t = ty(i);
            if (t == TT::While || t == TT::For) {
                long body = findBodyBrace(i + 1);
                if (body >= 0) {
                    bool paren = isT(i + 1, TT::LParen);
                    if (!paren || t == TT::While) {
                        if (!paren && !headerHasIn(i + 1, (size_t)body)) continue;
                        markHeader(i + 1, false);
                    } else {
                        int depth = 0; size_t j = i + 1;
                        for (; j < (size_t)body; ++j) {
                            if (ty(j) == TT::LParen) depth++;
                            else if (ty(j) == TT::RParen && --depth == 0) { ++j; break; }
                        }
                        if (j < (size_t)body) markHeader(j, false);
                    }
                }
                continue;
            }
            if (t == TT::Break || t == TT::Continue) {
                size_t j = i + 1;
                if (isId(j) && lnOf(j) == lnOf(i) && lx(j) != "when" && lx(j) != "unless") { kd(j) = Kind::Label; ++j; }
                if (isId(j, "when") || isId(j, "unless")) kd(j) = Kind::Modifier;
                continue;
            }
            if (t != TT::Ident) continue;
            std::string_view w = lx(i);
            if (isT(i + 1, TT::Colon) && stmt(i)) {
                size_t j = i + 2;
                bool loopNext = isT(j, TT::For) || isT(j, TT::While) || isId(j, "each") || isId(j, "repeat") || isId(j, "loop") || isId(j, "retry") || isId(j, "#do");
                if (loopNext) kd(i) = Kind::Label;
                continue;
            }
            if (w == "nobreak" && isT(i + 1, TT::LBrace) && i > 0 && ty(i - 1) == TT::RBrace) { kd(i) = Kind::Control; continue; }
            if (W.has(W.reducers, w) && isId(i + 1, "each") && !afterDot(i)) {
                kd(i) = Kind::Modifier; kd(i + 1) = Kind::Control; markHeader(i + 2, true); ++i; continue;
            }
            if (w != "each" && w != "repeat" && w != "loop" && w != "retry") continue;
            if (isT(i + 1, TT::Equal) || isT(i + 1, TT::Dot) || isT(i + 1, TT::Comma) || isT(i + 1, TT::RParen) || isT(i + 1, TT::Semi) || isT(i + 1, TT::Colon)) continue;
            if (afterDot(i)) continue;
            if (i > 0 && (ty(i - 1) == TT::Let || ty(i - 1) == TT::Fun)) continue;
            bool st = stmt(i);
            bool expr = i > 0 && (ty(i - 1) == TT::LBracket || ty(i - 1) == TT::LBrace || ty(i - 1) == TT::Comma || ty(i - 1) == TT::LParen) && w == "each";
            if (w == "each") {
                if (st) {
                    long body = findBodyBrace(i + 1);
                    if (body < 0 || !headerHasIn(i + 1, (size_t)body)) continue;
                    kd(i) = Kind::Control; markHeader(i + 1, false);
                } else if (expr) {
                    size_t end = std::min(N, i + 96); bool hasIn = false;
                    for (size_t j = i + 1; j < end; ++j) if (isId(j, "in")) { hasIn = true; break; }
                    if (!hasIn) continue;
                    kd(i) = Kind::Control; markHeader(i + 1, true);
                }
                continue;
            }
            if (!st) continue;
            long body = findBodyBrace(i + 1);
            if (body < 0) continue;
            if (w == "repeat" || w == "retry") { kd(i) = Kind::Control; markHeader(i + 1, false); }
            else {
                bool ok = isT(i + 1, TT::LBrace) || isT(i + 1, TT::LParen) || isId(i + 1, "until") || isId(i + 1, "limit");
                if (!ok) continue;
                kd(i) = Kind::Control; markHeader(i + 1, false);
                if (isId(i + 1, "until")) kd(i + 1) = Kind::Modifier;
            }
        }
    }

    static bool allCaps(std::string_view s) {
        if (s.size() < 2) return false;
        bool letter = false;
        for (char c : s) { if (c >= 'A' && c <= 'Z') letter = true; else if (!((c >= '0' && c <= '9') || c == '_')) return false; }
        return letter;
    }

    // ───── 4) OOP + تدفق + سياقيات + تصريحات ─────
    void concepts() {
        for (size_t i = 0; i < N; ++i) {
            TT t = ty(i);
            if (t == TT::Fun) {
                size_t j = i + 1;
                if (isId(j) && isT(j + 1, TT::LParen)) kd(j) = Kind::FunctionDef;
                continue;
            }
            if ((t == TT::Let) && nameLike(i + 1) && ty(i + 1) == TT::Ident && plain(i + 1)) { kd(i + 1) = allCaps(lx(i + 1)) ? Kind::Constant : Kind::Variable; continue; }   // MAX_SIZE يبقى ثابتاً حتى عند التصريح (كما في محرر RinStudio)
            if (t != TT::Ident || !plain(i)) continue;
            std::string_view w = lx(i);
            const bool dot = afterDot(i);
            if (dot) continue;
            // class / struct / enum / interface / trait
            if ((w == "class" || w == "struct" || w == "enum" || w == "interface" || w == "trait") && isId(i + 1) && (stmt(i) || isModifier(i - 1))) {
                kd(i) = Kind::Keyword; kd(i + 1) = Kind::Class; continue;
            }
            if ((w == "extends" || w == "implements" || w == "uses") && isId(i + 1) && i > 0) {
                kd(i) = Kind::Keyword;
                for (size_t j = i + 1; j < N && (ty(j) == TT::Ident || ty(j) == TT::Comma) && lnOf(j) == lnOf(i); ++j) if (ty(j) == TT::Ident) kd(j) = Kind::Class;
                continue;
            }
            if (w == "new" && isId(i + 1) && !isT(i + 1, TT::Equal)) { kd(i) = Kind::Keyword; kd(i + 1) = Kind::Class; continue; }
            if (w == "instanceof" && isId(i + 1)) { kd(i) = Kind::Keyword; kd(i + 1) = Kind::Class; continue; }
            if ((w == "self" || w == "super") && !isT(i + 1, TT::Equal)) { kd(i) = Kind::Keyword; continue; }
            if (isModifier(i) && (stmt(i) || isModifier(i - 1)) && (nameLike(i + 1) || isT(i + 1, TT::Fun) || isT(i + 1, TT::Let))) { kd(i) = Kind::Modifier; continue; }
            if ((w == "constructor" || w == "init") && isT(i + 1, TT::LParen) && stmt(i)) { kd(i) = Kind::FunctionDef; continue; }
            if (w == "try" && isT(i + 1, TT::LBrace) && stmt(i)) { kd(i) = Kind::Control; continue; }
            if (w == "catch" && i > 0 && ty(i - 1) == TT::RBrace && (isT(i + 1, TT::LParen) || isT(i + 1, TT::LBrace) || isId(i + 1))) {
                kd(i) = Kind::Control;
                if (isT(i + 1, TT::LParen) && isId(i + 2)) kd(i + 2) = Kind::Parameter;
                else if (isId(i + 1)) kd(i + 1) = Kind::Parameter;
                continue;
            }
            if (w == "throw" && stmt(i) && !isT(i + 1, TT::Equal) && !isT(i + 1, TT::Dot) && !isT(i + 1, TT::Semi)) { kd(i) = Kind::Control; continue; }
            if ((w == "finally" || w == "defer" || w == "rethrow" || w == "otherwise") && (stmt(i) || (i > 0 && ty(i - 1) == TT::RBrace)) && !isT(i + 1, TT::Equal) && !isT(i + 1, TT::Dot) && !isT(i + 1, TT::Comma)) { kd(i) = Kind::Control; continue; }
            if ((w == "when" || w == "unless") && !isT(i + 1, TT::Equal) && !isT(i + 1, TT::Dot) && !isT(i + 1, TT::Comma) && !isT(i + 1, TT::Semi) && !isT(i + 1, TT::RParen)) {
                kd(i) = stmt(i) ? Kind::Control : Kind::Modifier; continue;
            }
            if ((w == "elif" || w == "elseif" || w == "ifnot" || w == "match" || w == "goal" || w == "achieve") && stmt(i) && (isT(i + 1, TT::LParen) || isT(i + 1, TT::LBrace))) { kd(i) = Kind::Control; continue; }
            if ((w == "until") && stmt(i) && isT(i + 1, TT::LParen)) { kd(i) = Kind::Control; continue; }
            if (w == "case" && stmt(i) && !isT(i + 1, TT::Equal) && !isT(i + 1, TT::Dot) && !isT(i + 1, TT::Semi)) { kd(i) = Kind::Control; continue; }
            // الكلمات السياقية للغة (reckon/stone/gauge/…): تصريح على بداية عبارة يتبعه اسم
            if (stmt(i) && W.has(W.contextual, w) && (isId(i + 1) || isT(i + 1, TT::Str)) && lnOf(i + 1) == lnOf(i) && !isT(i + 1, TT::Equal)) {
                kd(i) = Kind::Keyword;
                if (isId(i + 1) && plain(i + 1)) kd(i + 1) = Kind::Variable;
                continue;
            }
            if ((w == "state" || w == "const" || w == "var" || w == "val") && stmt(i) && isId(i + 1) && plain(i + 1) && isT(i + 2, TT::Equal)) {
                kd(i) = Kind::Keyword; kd(i + 1) = allCaps(lx(i + 1)) ? Kind::Constant : Kind::Variable; continue;
            }
            if (kd(i) == Kind::Ident && allCaps(w)) kd(i) = Kind::Constant;
        }
    }

    // ───── 5) قوالب @tmpl ─────
    size_t matchIdx(size_t open) { return match[open] >= 0 ? (size_t)match[open] : N; }
    void templates() {
        std::unordered_set<std::string> names;
        for (size_t i = 0; i + 3 < N; ++i) {
            if (ty(i) != TT::At || !isId(i + 1, "tmpl") || !nameLike(i + 2) || ty(i + 3) != TT::LParen) continue;
            kd(i) = kd(i + 1) = Kind::TemplateKw; kd(i + 2) = Kind::Template;
            names.insert(std::string(lx(i + 2)));
            size_t close = matchIdx(i + 3);
            if (close >= N) continue;
            std::unordered_set<std::string> params;
            int depth = 0; bool expectName = true;
            for (size_t j = i + 4; j < close; ++j) {
                TT y = ty(j);
                if (y == TT::LParen || y == TT::LBracket || y == TT::LBrace) depth++;
                else if (y == TT::RParen || y == TT::RBracket || y == TT::RBrace) depth--;
                else if (depth == 0 && y == TT::Comma) { expectName = true; continue; }
                if (depth == 0 && expectName && nameLike(j)) { kd(j) = Kind::Parameter; params.insert(std::string(lx(j))); }
                expectName = false;
            }
            size_t k = close + 1;
            if (isId(k, "as")) {
                kd(k) = Kind::Modifier;
                for (++k; k < N && (nameLike(k) || ty(k) == TT::Comma); ++k)
                    if (ty(k) != TT::Comma && ty(k) != TT::LBrace) { kd(k) = Kind::Parameter; params.insert(std::string(lx(k))); }
            }
            size_t end = k;
            if (k < N && ty(k) == TT::LBrace) end = matchIdx(k);
            else {
                size_t j = k;
                while (j < N) {
                    if (ty(j) == TT::LParen || ty(j) == TT::LBracket) { j = matchIdx(j); if (j >= N) break; ++j; continue; }
                    if (ty(j) == TT::Semi) { end = j; break; }
                    if (ty(j) == TT::LBrace) { end = matchIdx(j); break; }
                    ++j;
                }
                if (j >= N) end = N - 1;
            }
            for (size_t j = close + 1; j <= end && j < N; ++j) {
                if (ty(j) == TT::At && isId(j + 1, "body")) { kd(j) = kd(j + 1) = Kind::TemplateKw; ++j; continue; }
                if (ty(j) == TT::Ident && params.count(std::string(lx(j))) && !afterDot(j) &&
                    (kd(j) == Kind::Ident || kd(j) == Kind::Call || kd(j) == Kind::Modifier)) kd(j) = Kind::Parameter;
            }
        }
        for (size_t i = 0; i + 2 < N; ++i)
            if (ty(i) == TT::At && nameLike(i + 1) && ty(i + 2) == TT::LParen && names.count(std::string(lx(i + 1))) && kd(i) != Kind::TemplateKw)
                kd(i) = kd(i + 1) = Kind::Template;
        tmplNames = std::move(names);
    }

    // ───── 6) معاملات الدوال ونطاقها ─────
    void functionParams() {
        for (size_t i = 0; i < N; ++i) {
            if (ty(i) != TT::Fun) continue;
            size_t p = isId(i + 1) ? i + 2 : i + 1;
            if (!isT(p, TT::LParen)) continue;
            size_t close = matchIdx(p);
            if (close >= N) continue;
            std::unordered_set<std::string> params;
            int depth = 0; bool expect = true;
            for (size_t j = p + 1; j < close; ++j) {
                TT y = ty(j);
                if (y == TT::LParen || y == TT::LBracket || y == TT::LBrace) depth++;
                else if (y == TT::RParen || y == TT::RBracket || y == TT::RBrace) depth--;
                else if (depth == 0 && y == TT::Comma) { expect = true; continue; }
                if (depth == 0 && expect && ty(j) == TT::Ident && !isT(j + 1, TT::Dot)) {
                    // type:name أو name:type أو name=default
                    kd(j) = Kind::Parameter; params.insert(std::string(lx(j)));
                    if (isT(j + 1, TT::Colon) && isId(j + 2)) kd(j + 2) = Kind::Type;
                }
                expect = false;
            }
            size_t k = close + 1;
            while (k < N && ty(k) != TT::LBrace && ty(k) != TT::Semi && k < close + 12) ++k;
            size_t end = (k < N && ty(k) == TT::LBrace) ? matchIdx(k) : close;
            if (end >= N) end = N - 1;
            if (params.empty()) continue;
            for (size_t j = close + 1; j <= end; ++j)
                if (ty(j) == TT::Ident && !afterDot(j) && params.count(std::string(lx(j))) && (kd(j) == Kind::Ident || kd(j) == Kind::Call || kd(j) == Kind::Constant || kd(j) == Kind::Variable))
                    if (!(isT(j - 1, TT::Let))) kd(j) = Kind::Parameter;
        }
    }

    // ───── 7) كتل @ و .end/ ─────
    struct Frame { int sym; std::string head; size_t hdr; bool tag; std::string full; };
    static std::string lastComp(const std::string& s) { size_t p = s.rfind('.'); return p == std::string::npos ? s : s.substr(p + 1); }
    size_t lastCloser = (size_t)-2;
    static bool compMatch(const std::string& full, const std::string& head) {   // users.doc ← .end/doc ، container.data ← .end/container
        size_t a = 0;
        while (a <= full.size()) { size_t b = full.find('.', a); if (b == std::string::npos) b = full.size(); if (full.compare(a, b - a, head) == 0 && b - a == head.size()) return true; a = b + 1; }
        return false;
    }
    std::vector<Frame> tagStack;
    std::vector<Symbol>& S() { return R.symbols; }

    int addSym(const std::string& name, SymKind k, size_t nameTok, size_t startTok, const std::string& detail = "") {
        Symbol s; s.name = name; s.kind = k; s.detail = detail;
        Tok& n = T(nameTok); s.line = n.line; s.col = n.s; s.endCol = n.e;
        Tok& a = T(startTok); s.rangeStartLine = a.line; s.rangeStartCol = a.s;
        s.rangeEndLine = n.line; s.rangeEndCol = n.e;
        S().push_back(std::move(s));
        return (int)S().size() - 1;
    }
    void setEnd(int sym, size_t endTok) { if (sym < 0) return; Tok& t = T(endTok); S()[sym].rangeEndLine = t.line; S()[sym].rangeEndCol = t.e; }
    std::string text(size_t from, size_t to) {   // نص السطر بين رمزين على سطر واحد
        Tok& a = T(from); Tok& b = T(to);
        if (a.line != b.line) return std::string(lx(from));
        return lines[a.line].substr(a.s, b.e - a.s);
    }

    // نص حرفية كاملة تبدأ برمز Str (مفتوح) ضمن السطر نفسه، بلا علامات الاقتباس.
    std::string strValue(size_t j) {
        const Tok& o = T(j);
        const std::string& ln = lines[o.line];
        size_t a = (size_t)o.s + 1, e = a;
        for (size_t q = (size_t)sig[j] + 1; q < all.size() && all[q].line == o.line; ++q) {
            if (all[q].flags & F_STREND) { e = (size_t)all[q].e - 1; return ln.substr(a, e > a ? e - a : 0); }
            e = (size_t)all[q].e;
        }
        return ln.substr(a, e > a ? e - a : 0);
    }
    static std::string unquote(std::string_view v) {
        if (v.size() >= 2 && (v.front() == '"' || v.front() == '`')) { v.remove_prefix(1); if (!v.empty() && (v.back() == '"' || v.back() == '`')) v.remove_suffix(1); }
        return std::string(v);
    }

    void blocksAndSymbols() {
        std::vector<char> stack;               // نوع كل { مفتوحة
        std::vector<int> braceSym;             // رمز مرتبط بكل { مفتوحة (-1 لا شيء)
        braceKind.assign(N, 'O');
        std::vector<int> pendingKind(N, 0);
        std::unordered_map<size_t, int> braceToSym;
        std::vector<int> enumFrames;           // فهارس رموز enum المفتوحة
        std::vector<std::pair<std::string, int>> ppStack;   // container/endcontainer (اسم القالب، رمز)

        auto inFn = [&]() { for (char c : stack) if (c == 'F' || c == 'O') return true; return false; };
        auto inClass = [&]() { return !stack.empty() && stack.back() == 'C'; };

        for (size_t j = 0; j < N; ++j) {
            TT t = ty(j);
            if (t == TT::LBrace) {
                char kind = braceKind[j];
                stack.push_back(kind);
                continue;
            }
            if (t == TT::RBrace) {
                if (!stack.empty()) stack.pop_back();
                if (match[j] >= 0) { auto it = braceToSym.find((size_t)match[j]); if (it != braceToSym.end()) { setEnd(it->second, j); } }
                // الإغلاق المسمّى: }=name
                if (isT(j + 1, TT::Equal) && isId(j + 2) && lnOf(j + 1) == lnOf(j)) kd(j + 2) = Kind::Variable;
                continue;
            }
            // ─ fun ─
            if (t == TT::Fun && isId(j + 1) && isT(j + 2, TT::LParen)) {
                size_t close = matchIdx(j + 2);
                std::string sig = (close < N) ? text(j + 2, close) : "()";
                if (close < N && lnOf(j + 2) != lnOf(close)) sig = "(…)";
                int sym = addSym(std::string(lx(j + 1)), inClass() ? SymKind::Method : SymKind::Function, j + 1, j, sig);
                size_t k = close < N ? close + 1 : N;
                while (k < N && ty(k) != TT::LBrace && ty(k) != TT::Semi && k < close + 12) ++k;
                if (k < N && ty(k) == TT::LBrace) { braceKind[k] = 'F'; braceToSym[k] = sym; if (matchIdx(k) < N) setEnd(sym, matchIdx(k)); }
                else if (close < N) setEnd(sym, close);
                continue;
            }
            if (t == TT::Fun && isT(j + 1, TT::LParen)) {      // دالة مجهولة
                size_t close = matchIdx(j + 1);
                size_t k = close < N ? close + 1 : N;
                while (k < N && ty(k) != TT::LBrace && ty(k) != TT::Semi && k < close + 12) ++k;
                if (k < N && ty(k) == TT::LBrace) braceKind[k] = 'F';
                continue;
            }
            // ─ let ─
            if (t == TT::Let && isId(j + 1) && !inFn()) {
                std::string nm(lx(j + 1));
                SymKind sk = inClass() ? SymKind::Property : (allCaps(nm) ? SymKind::Constant : SymKind::Variable);
                int sym = addSym(nm, sk, j + 1, j);
                size_t e = j + 1; int dp = 0;
                while (e + 1 < N && !(dp == 0 && ty(e + 1) == TT::Semi)) { TT y = ty(e + 1); if (y == TT::LParen || y == TT::LBracket || y == TT::LBrace) dp++; else if (y == TT::RParen || y == TT::RBracket || y == TT::RBrace) { if (--dp < 0) break; } ++e; if (e - j > 400) break; }
                setEnd(sym, e);
                // let f = fun(...) { }  → دالة مجهولة تُسمّى
                continue;
            }
            if (t == TT::Let && isId(j + 1) && inFn()) {
                // داخل جسم دالة: دالة مجهولة تُسند لمتغيّر → تبقى متغيراً محلياً (لا رمز)
                continue;
            }
            if (t == TT::Ident && !afterDot(j)) {
                std::string_view w = lx(j);
                // ─ class/struct/enum/interface/trait ─
                if ((w == "class" || w == "struct" || w == "enum" || w == "interface" || w == "trait") && isId(j + 1) && kd(j + 1) == Kind::Class) {
                    SymKind sk = w == "class" ? SymKind::Class : w == "struct" ? SymKind::Struct : w == "enum" ? SymKind::Enum : SymKind::Interface;
                    std::string detail;
                    size_t k = j + 2;
                    while (k < N && ty(k) != TT::LBrace && ty(k) != TT::Semi && lnOf(k) == lnOf(j + 1)) ++k;
                    if (k > j + 2) detail = text(j + 2, k - 1);
                    size_t startTok = j;
                    while (startTok > 0 && isModifier(startTok - 1) && lnOf(startTok - 1) == lnOf(j)) --startTok;
                    int sym = addSym(std::string(lx(j + 1)), sk, j + 1, startTok, detail);
                    if (k < N && ty(k) == TT::LBrace) {
                        braceKind[k] = (sk == SymKind::Enum) ? 'E' : 'C'; braceToSym[k] = sym;
                        if (matchIdx(k) < N) setEnd(sym, matchIdx(k));
                        if (sk == SymKind::Enum) {         // أعضاء enum
                            size_t cl = matchIdx(k);
                            for (size_t q = k + 1; q < cl && q < N; ++q)
                                if (ty(q) == TT::Ident && (ty(q - 1) == TT::LBrace || ty(q - 1) == TT::Comma)) { kd(q) = Kind::Constant; addSym(std::string(lx(q)), SymKind::Constant, q, q); }
                        }
                    }
                    continue;
                }
                if (w == "state" && stmt(j) && isId(j + 1) && isT(j + 2, TT::Equal) && !inFn()) { addSym(std::string(lx(j + 1)), SymKind::Property, j + 1, j); continue; }
                // ─ تسمية حلقة ─
                if (kd(j) == Kind::Label && isT(j + 1, TT::Colon)) { addSym(std::string(w), SymKind::Label, j, j); continue; }
            }
            // ─ Section=name / Translations / Volume … بلا @ : كتل وسوم بصياغة الكلمة ─
            if (t == TT::Word && !afterDot(j) && stmt(j)) {
                std::string_view w = lx(j);
                static const char* openers[] = {"Section", "Translations", "Volume", "Group", "Containers"};
                bool op = false; for (const char* o : openers) if (w == o) op = true;
                size_t e = j; while (e + 1 < N && lnOf(e + 1) == lnOf(j)) ++e;
                if (op && ty(e) != TT::Semi && ty(e) != TT::LBrace && !isT(j + 1, TT::LParen)) {
                    std::string nm(w);
                    if (isT(j + 1, TT::Equal) && j + 2 < N && lnOf(j + 2) == lnOf(j) && (ty(j + 2) == TT::Ident || ty(j + 2) == TT::Str || ty(j + 2) == TT::Word)) {
                        nm = ty(j + 2) == TT::Str ? strValue(j + 2) : std::string(lx(j + 2));
                        if (ty(j + 2) == TT::Ident) kd(j + 2) = Kind::Variable;
                    }
                    int sym = addSym(nm, (w == "Volume" || w == "Group" || w == "Containers") ? SymKind::Container : SymKind::Block, isT(j + 1, TT::Equal) ? j + 2 : j, j, std::string(w));
                    tagStack.push_back({sym, std::string(w), j, false, std::string(w)});
                    continue;
                }
            }
            // ─ .object("id") … .end/object ─
            if (t == TT::Dot && isId(j + 1, "object") && isT(j + 2, TT::LParen) && stmt(j) && adjacent(j, j + 1)) {
                size_t cl = matchIdx(j + 2);
                size_t e = j; while (e + 1 < N && lnOf(e + 1) == lnOf(j)) ++e;
                if (cl < N && ty(e) != TT::Semi && ty(e) != TT::LBrace) {
                    std::string nm = (j + 3 < N && ty(j + 3) == TT::Str) ? strValue(j + 3) : "object";
                    int sym = addSym(nm, SymKind::Container, (j + 3 < N && ty(j + 3) == TT::Str) ? j + 3 : j + 1, j, "object");
                    kd(j + 1) = Kind::Type;
                    tagStack.push_back({sym, "object", j, false, "object"});
                    continue;
                }
            }
            // ─ @… ─
            if (t == TT::At && j + 1 < N && ty(j + 1) != TT::Str && nameLike(j + 1) && adjacent(j, j + 1)) {
                std::string_view head = lx(j + 1);
                if (head == "tmpl" && nameLike(j + 2) && isT(j + 3, TT::LParen)) {
                    size_t close = matchIdx(j + 3);
                    addSym(std::string(lx(j + 2)), SymKind::Template, j + 2, j, close < N && lnOf(close) == lnOf(j) ? text(j + 3, close) : "(…)");
                    continue;
                }
                if (head == "body") continue;
                if (kd(j) == Kind::Template) continue;          // استعمال @name(
                if (head == "import") {
                    size_t a = j + 2;
                    if (a < N && ty(a) == TT::Str) { addSym(strValue(a), SymKind::Import, a, j); }
                    kd(j + 1) = Kind::At; continue;
                }
                // ترويسة كتلة: @kind[.sub]*[=name]
                size_t k = j + 1;
                std::string kindStr(lx(k)); kd(k) = Kind::At; ++k;
                while (k + 1 < N && ty(k) == TT::Dot && nameLike(k + 1) && adjacent(k, k + 1) && lnOf(k) == lnOf(j)) { kindStr += "."; kindStr += std::string(lx(k + 1)); kd(k) = Kind::At; kd(k + 1) = Kind::At; k += 2; }
                // الاستدعاء @name(args) ليس كتلة
                if (isT(k, TT::LParen) && adjacent(k - 1, k)) { continue; }
                std::string nm; size_t nameTok = j + 1;
                if (isT(k, TT::Equal) && lnOf(k) == lnOf(j) && k + 1 < N && lnOf(k + 1) == lnOf(j) && (ty(k + 1) == TT::Ident || ty(k + 1) == TT::Str || ty(k + 1) == TT::Word)) {
                    nameTok = k + 1; nm = ty(k + 1) == TT::Str ? strValue(k + 1) : std::string(lx(k + 1));
                    if (ty(k + 1) != TT::Str) kd(k + 1) = Kind::Variable;
                    kd(k) = Kind::Punct; ++k;
                    // اسم مركّب container.x
                    ++k;
                } else { nm = kindStr; }
                std::string headWord = kindStr.substr(0, kindStr.find('.'));
                // أول سطر الترويسة: هل ينتهي بـ { ؟ (إطار أقواس) أم وسم؟
                size_t lastOnLine = j;
                while (lastOnLine + 1 < N && lnOf(lastOnLine + 1) == lnOf(j)) ++lastOnLine;
                bool braceForm = ty(lastOnLine) == TT::LBrace;
                size_t braceAt = lastOnLine;
                if (!braceForm && isT(k, TT::LBrace) && lnOf(k) == lnOf(j)) { braceForm = true; braceAt = k; }
                bool semiEnded = ty(lastOnLine) == TT::Semi;
                SymKind sk = (headWord == "container" || headWord == "Containers" || headWord == "Volume" || headWord == "Object" || headWord == "object" || headWord == "AUKT" || headWord == "Everything" || headWord == "element") ? SymKind::Container
                           : headWord == "Program" ? SymKind::Program : SymKind::Block;
                bool known = W.has(W.blockTags, headWord) && headWord != "make";
                if (semiEnded && !braceForm) {                 // عبارة @name; لا كتلة
                    if (known) addSym(nm, sk, nameTok, j, kindStr);
                    continue;
                }
                int sym = addSym(nm, sk, nameTok, j, kindStr);
                if (braceForm) { braceKind[braceAt] = 'B'; braceToSym[braceAt] = sym; if (matchIdx(braceAt) < N) setEnd(sym, matchIdx(braceAt)); }
                else if (known || sk != SymKind::Block) tagStack.push_back({sym, headWord, j, true, kindStr});
                else tagStack.push_back({sym, headWord, j, false, kindStr});
                continue;
            }
            // ─ .end/kind[.sub][=name]  أو  .end; ─
            if (t == TT::Dot && isT(j + 1, TT::End) && adjacent(j, j + 1) && (stmt(j) || lnOf(j) > lnOf(j > 0 ? j - 1 : 0) || j == 0 || (lastCloser + 1 == j))) {
                size_t k = j + 2;
                std::string head, full;
                kd(j) = Kind::At; kd(j + 1) = Kind::At;
                if (isT(k, TT::Slash) && adjacent(j + 1, k)) {
                    kd(k) = Kind::At; ++k;
                    if (k < N && (ty(k) == TT::Ident || ty(k) == TT::Word) && adjacent(k - 1, k)) {
                        head = std::string(lx(k)); full = head; kd(k) = Kind::At; ++k;
                        while (k + 1 < N && ty(k) == TT::Dot && nameLike(k + 1) && adjacent(k, k + 1)) { full += "." + std::string(lx(k + 1)); kd(k) = Kind::At; kd(k + 1) = Kind::At; k += 2; }
                        if (isT(k, TT::Equal) && lnOf(k) == lnOf(j) && isId(k + 1)) { kd(k + 1) = Kind::Variable; k += 2; }
                    }
                }
                size_t last = k > j ? k - 1 : j;
                lastCloser = last;
                int found = -1;
                for (int q = (int)tagStack.size() - 1; q >= 0; --q)
                    if (head.empty() || tagStack[q].head == head || compMatch(tagStack[q].full, head) || lastComp(tagStack[q].full) == lastComp(full)) { found = q; break; }
                if (found >= 0) {
                    setEnd(tagStack[found].sym, last);
                    for (size_t q = tagStack.size(); q-- > (size_t)found + 1;) {
                        // كتل داخلية لم تُغلق قبل إغلاق أبيها
                        if (tagStack[q].tag) diag(T(tagStack[q].hdr).line, T(tagStack[q].hdr).s, T(tagStack[q].hdr).e, Severity::Error, "RS0301", "كتلة @" + tagStack[q].head + " لم تُغلق بـ .end/" + tagStack[q].head);
                        setEnd(tagStack[q].sym, last);
                    }
                    tagStack.resize(found);
                } else {
                    for (size_t q = j; q <= last; ++q) kd(q) = Kind::Error;
                    diag(T(j).line, T(j).s, T(last).e, Severity::Error, "RS0302", head.empty() ? "‎.end بلا كتلة مفتوحة" : "‎.end/" + head + " بلا كتلة @" + head + " مفتوحة");
                }
                continue;
            }
            // ─ RIN___container T … RIN___endcontainer ─
            if (t == TT::Directive && (T(j).flags & F_PP) && lx(j).size() > 6 && lx(j).substr(0, 6) == "RIN___") {
                std::string r = resolveDirective(lx(j).substr(6));
                if (r == "define" && isId(j + 1) && lnOf(j + 1) == lnOf(j)) {
                    size_t k = j + 2; std::string detail;
                    if (k < N && adjacent(j + 1, k) && (ty(k) == TT::LParen || ty(k) == TT::LBracket || ty(k) == TT::LBrace) && match[k] > 0 && lnOf(match[k]) == lnOf(j)) detail = text(k, (size_t)match[k]);
                    size_t last = j + 1; while (last + 1 < N && lnOf(last + 1) == lnOf(j)) ++last;
                    int sym = addSym(std::string(lx(j + 1)), SymKind::Macro, j + 1, j, detail); setEnd(sym, last);
                } else if (r == "container" && isId(j + 1) && lnOf(j + 1) == lnOf(j)) {
                    size_t k = j + 2; std::string detail;
                    if (k < N && adjacent(j + 1, k) && match[k] > 0 && lnOf(match[k]) == lnOf(j)) detail = text(k, (size_t)match[k]);
                    ppStack.push_back({std::string(lx(j + 1)), addSym(std::string(lx(j + 1)), SymKind::Template, j + 1, j, detail)});
                } else if (r == "endcontainer") {
                    if (!ppStack.empty()) { setEnd(ppStack.back().second, j); ppStack.pop_back(); }
                    else diagTok(j, Severity::Error, "RS0203", "RIN___endcontainer بلا RIN___container");
                }
            }
        }
        for (auto& f : tagStack)
            if (f.tag) diag(T(f.hdr).line, T(f.hdr).s, T(f.hdr).e, Severity::Error, "RS0301", "كتلة @" + f.head + " فُتحت هنا ولم تُغلق بـ .end/" + f.head);
        for (auto& p : ppStack) {
            Symbol& s = S()[p.second];
            diag(s.line, s.col, s.endCol, Severity::Error, "RS0204", "RIN___container " + p.first + " بلا RIN___endcontainer");
        }
        // ربط الآباء من المدى
        std::vector<int> st;
        for (int i = 0; i < (int)S().size(); ++i) {
            Symbol& s = S()[i];
            auto ends = [&](const Symbol& a) { return std::make_pair(a.rangeEndLine, a.rangeEndCol); };
            while (!st.empty() && ends(S()[st.back()]) < std::make_pair(s.rangeStartLine, s.rangeStartCol)) st.pop_back();
            if (!st.empty() && s.kind != SymKind::Import) { s.parent = st.back(); s.depth = S()[st.back()].depth + 1; }
            else if (!st.empty()) { s.parent = st.back(); s.depth = S()[st.back()].depth + 1; }
            st.push_back(i);
        }
    }

    // ───── 8) الرموز (مقارنة/تدفق/فواصل) ─────
    void punctuation() {
        for (size_t j = 0; j < N; ++j) {
            switch (ty(j)) {
                case TT::Comma: case TT::Semi: case TT::Colon: case TT::Dot:
                    { if (kd(j) == Kind::Operator || kd(j) == Kind::Punct) kd(j) = Kind::Punct; } break;
                default: break;
            }
        }
    }

    // ───── 9) المعالج المسبق: توجيهات مطابقة if/endif ─────
    void preprocPairs() {
        std::vector<size_t> st;
        for (size_t j = 0; j < N; ++j) {
            if (ty(j) != TT::Directive || !(T(j).flags & F_PP) || lx(j).size() < 6 || lx(j).substr(0, 6) != "RIN___") continue;
            std::string r = resolveDirective(lx(j).substr(6));
            if (r == "if" || r == "ifdef" || r == "ifndef") st.push_back(j);
            else if (r == "elif" || r == "else") {
                if (st.empty()) { kd(j) = Kind::Error; diagTok(j, Severity::Error, "RS0202", "RIN___" + std::string(lx(j).substr(6)) + " بلا RIN___if مطابق"); }
                else R.folds.push_back({T(st.back()).line, T(j).line - 1, FoldKind::Preproc}), st.back() = j;
            } else if (r == "endif") {
                if (st.empty()) { kd(j) = Kind::Error; diagTok(j, Severity::Error, "RS0202", "RIN___endif بلا RIN___if مطابق"); }
                else { R.folds.push_back({T(st.back()).line, T(j).line - 1, FoldKind::Preproc}); st.pop_back(); }
            }
        }
        for (size_t q : st) diagTok(q, Severity::Error, "RS0205", "RIN___if بلا RIN___endif");
    }

    // ───── 10) طيّ + أزواج الأقواس ─────
    void foldsAndPairs() {
        for (size_t j = 0; j < N; ++j) {
            TT t = ty(j);
            if ((t == TT::LBrace || t == TT::LBracket || t == TT::LParen || t == TT::HashLBracket) && match[j] > (int)j) {
                int sl = lnOf(j), el = lnOf(match[j]);
                if (el - 1 > sl) R.folds.push_back({sl, el - 1, FoldKind::Block});
                else if (el > sl) R.folds.push_back({sl, el - 1, FoldKind::Block});
            }
            if (t == TT::LParen || t == TT::LBracket || t == TT::LBrace || t == TT::HashLBracket || t == TT::RParen || t == TT::RBracket || t == TT::RBrace)
                if (match[j] >= 0) R.brackets.push_back({T(j).line, T(j).s, lnOf(match[j]), T(match[j]).s});
        }
        for (auto& s : S()) if ((s.kind == SymKind::Container || s.kind == SymKind::Block || s.kind == SymKind::Program || s.kind == SymKind::Template) && s.rangeEndLine > s.rangeStartLine)
            R.folds.push_back({s.rangeStartLine, s.rangeEndLine - (s.rangeEndLine > s.rangeStartLine + 1 ? 0 : 1), FoldKind::Block});
        std::sort(R.brackets.begin(), R.brackets.end(), [](const BrEntry& a, const BrEntry& b) { return a.line != b.line ? a.line < b.line : a.col < b.col; });
    }

    void errorTokens() {
        for (size_t j = 0; j < N; ++j) {
            Tok& t = T(j);
            if (t.t == TT::Error && t.k == Kind::Error) {
                std::string_view w = lx(j);
                if (w == "|" && j + 1 < N && lx(j + 1) == "|" && adjacent(j, j + 1)) diagTok(j, Severity::Error, "RS0001", "`||` غير مدعوم في Rin — استعمل `or` (وكذلك `and` بدل `&&`)");
                else if (w == "|" && j > 0 && lx(j - 1) == "|" && adjacent(j - 1, j)) {}
                else if (w == "|") diagTok(j, Severity::Error, "RS0001", "`|` وحدها غير صالحة — هل تقصد عامل الأنابيب `|>` ؟");
                else if (w == "#") diagTok(j, Severity::Error, "RS0002", "`#` يجب أن يليها اسم مباشرة (#sed) أو `[` (#[…])");
                else if (!w.empty() && (unsigned char)w[0] < 0x80 && w[0] != ')' && w[0] != ']' && w[0] != '}') diagTok(j, Severity::Error, "RS0003", "محرف غير متوقّع `" + std::string(w) + "`");
                else if (!w.empty() && (unsigned char)w[0] >= 0x80) diagTok(j, Severity::Error, "RS0003", "محرف غير متوقّع خارج النصوص: " + std::string(w));
            }
        }
        for (const Tok& t : all) if (t.flags & F_BADESC) diag(t.line, t.s, t.e, Severity::Warning, "RS0401", "تسلسل هروب غير معروف — سيُقرأ الحرف حرفياً");
    }

    void run() {
        for (size_t i = 0; i < all.size(); ++i) if (all[i].flags & F_SIG) sig.push_back((int)i);
        N = sig.size();
        hdrLine.assign(lines.size() + 1, 0);
        for (size_t j = 0; j < N; ++j) {
            int L = lnOf(j);
            bool first = (j == 0 || lnOf(j - 1) != L);
            if (first && (ty(j) == TT::At || ty(j) == TT::Directive || (ty(j) == TT::Dot && isT(j + 1, TT::End)))) hdrLine[L] = 1;
        }
        // خطّ الترويسة المنتهية بـ { لا تبدأ عبارة جديدة بدون ; لكن { نفسها تُغطّيها stmt()
        for (size_t j = 0; j < N; ++j) if (ty(j) == TT::At && (j == 0 || lnOf(j - 1) != lnOf(j))) {
            size_t e = j; while (e + 1 < N && lnOf(e + 1) == lnOf(j)) ++e;
            if (ty(e) == TT::LBrace || ty(e) == TT::Semi) hdrLine[lnOf(j)] = 0;       // ‎تنتهي بحدّ صريح
        }
        pairBrackets();
        if (!opt.semantic) { errorTokens(); foldsAndPairs(); return; }
        directivesPass();
        collectDecls();
        classifyIdents();
        loops();
        concepts();
        templates();
        functionParams();
        blocksAndSymbols();
        preprocPairs();
        punctuation();
        errorTokens();
        foldsAndPairs();
    }
};

} // namespace

void analyze(std::vector<Tok>& all, const std::vector<std::string>& lines, const Options& opt, SemResult& out) {
    Sem s(all, lines, opt, out);
    s.run();
}

} } // namespace
