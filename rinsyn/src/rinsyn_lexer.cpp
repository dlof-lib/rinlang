// rinsyn_lexer.cpp — الماسح المفرداتي الحرفي لـ Rin (لا يرمي أبداً، يحفظ التعليقات، يمرّر حالة بين الأسطر).
// يعكس قواعد app/src/main/cpp/rin_lexer.cpp؛ كل اختلاف مقصود موثَّق بجانبه.
#include "rinsyn_internal.h"
#include <cstring>

namespace rinsyn { namespace in {

namespace {

int u8len(unsigned char c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool isSp(char c) { return c == ' ' || c == '\t' || c == '\r'; }

// طول تسلسل هروب يبدأ عند i (على '\\')؛ 0 = غير صالح. 1 = شرطة مائلة في آخر السطر (متابعة سطر).
size_t escLen(const std::string& s, size_t i) {
    const size_t n = s.size();
    if (i + 1 >= n) return 1;
    const char c = s[i + 1];
    auto group = [&](size_t at) -> size_t {      // s[at]=='{' → طول حتى '}' على السطر نفسه
        if (at >= n || s[at] != '{') return 0;
        size_t e = s.find('}', at + 1);
        return e == std::string::npos ? 0 : e - i + 1;
    };
    switch (c) {
        case 'n': case 't': case 'r': case 'a': case 'b': case 'f': case 'v': case 'e': case 'E':
        case '"': case '\'': case '`': case '\\': case '/': case '$': case 'z': case '}':
            return 2;
        case 's': { size_t g = group(i + 2); return g ? g : 2; }
        case '0': { size_t k = i + 1; int cnt = 0; while (k < n && cnt < 3 && s[k] >= '0' && s[k] <= '7') { ++k; ++cnt; } return k - i; }
        case 'x': { size_t g = group(i + 2); if (g) return g; return (i + 3 < n && isHex(s[i + 2]) && isHex(s[i + 3])) ? 4 : 0; }
        case 'u': { size_t g = group(i + 2); if (g) return g;
                    if (i + 5 < n && isHex(s[i + 2]) && isHex(s[i + 3]) && isHex(s[i + 4]) && isHex(s[i + 5])) { return 6; }
                    return 0; }
        case 'U': { for (int d = 0; d < 8; ++d) if (i + 2 + d >= n || !isHex(s[i + 2 + d])) return 0; return 10; }
        case 'o': case 'd': case 'B': case 'X': case 'N': case 'c': case 'R': return group(i + 2);
        case ':': { size_t k = i + 2; while (k < n && k < i + 40 && s[k] != ':' && !isSp(s[k])) ++k;
                    return (k < n && s[k] == ':' && k > i + 2) ? k - i + 1 : 0; }
        default: return 0;
    }
}

struct Lx {
    const std::string& s; int ln; LState& st; std::vector<Tok>& out; size_t n;
    Lx(const std::string& s_, int l, LState& st_, std::vector<Tok>& o) : s(s_), ln(l), st(st_), out(o), n(s_.size()) {}

    void add(TT t, Kind k, size_t a, size_t b, uint8_t fl = F_SIG) {
        if (b <= a) return;
        Tok x; x.line = ln; x.s = (int)a; x.e = (int)b; x.t = t; x.k = k; x.flags = fl;
        out.push_back(x);
        if (fl & F_SIG) st.lastSig = t;
    }
    Mode* top() { return st.modes.empty() ? nullptr : &st.modes.back(); }
    void push(uint8_t t, size_t col) { Mode m; m.t = t; m.openLine = ln; m.openCol = (int)col; st.modes.push_back(m); }

    bool prevEndsValue() const {
        switch (st.lastSig) {
            case TT::Ident: case TT::Number: case TT::Str: case TT::RParen: case TT::RBracket:
            case TT::True: case TT::False: case TT::Nil: return true;
            default: return false;
        }
    }

    // ───── نص "..." ─────
    void strBody(size_t& i, char term, bool tpl) {
        size_t ps = i;
        auto flush = [&](size_t e) { if (e > ps) add(TT::StrCont, Kind::String, ps, e, 0); };
        while (i < n) {
            char c = s[i];
            if (c == term) {
                size_t e = i + 1;
                add(TT::StrCont, Kind::String, ps, e, F_STREND);
                i = e; st.modes.pop_back(); st.lastSig = TT::Str;
                return;
            }
            if (c == '\\') {
                flush(i);
                size_t L = escLen(s, i);
                if (L == 0) { add(TT::StrCont, Kind::String, i, i + 2 > n ? n : i + 2, F_BADESC); i = i + 2 > n ? n : i + 2; ps = i; continue; }
                add(TT::Escape, Kind::Escape, i, i + L, 0);
                i += L; ps = i; continue;
            }
            if (tpl && c == '$' && i + 1 < n && s[i + 1] == '{') {
                flush(i);
                add(TT::InterpOpen, Kind::Interp, i, i + 2, 0);
                i += 2; ps = i;
                push(M_EXPR, i - 2);
                return;
            }
            ++i;
        }
        flush(n);
        i = n;
    }

    // مواصفة التنسيق داخل ${expr:spec}
    void fmtBody(size_t& i) {
        size_t ps = i;
        auto flush = [&](size_t e) { if (e > ps) add(TT::FmtSpec, Kind::FormatSpec, ps, e, 0); };
        while (i < n) {
            char c = s[i];
            if (c == '}') {
                flush(i);
                add(TT::InterpClose, Kind::Interp, i, i + 1, 0);
                ++i;
                st.modes.pop_back();                                   // M_FMT
                if (!st.modes.empty() && st.modes.back().t == M_EXPR) st.modes.pop_back();
                return;
            }
            if (c == '\\') {
                flush(i);
                size_t L = escLen(s, i);
                if (L < 2) L = std::min<size_t>(2, n - i);
                add(TT::Escape, Kind::Escape, i, i + L, 0);
                i += L; ps = i; continue;
            }
            if (c == '$' && i + 1 < n && s[i + 1] == '{') {
                flush(i);
                add(TT::InterpOpen, Kind::Interp, i, i + 2, 0);
                i += 2; ps = i; push(M_EXPR, i - 2); return;
            }
            ++i;
        }
        flush(n);
        // مواصفة التنسيق لا تمتد عبر الأسطر: نتعافى بإغلاقها وإغلاق التعبير الحاوي.
        st.modes.pop_back();
        if (!st.modes.empty() && st.modes.back().t == M_EXPR) st.modes.pop_back();
    }

    // جسم كتلة piano.X { … } — محتوى لغة رسم مدمجة: نلوّنه Embedded مع التعليقات والنصوص.
    void pianoBody(size_t& i) {
        Mode& m = st.modes.back();
        size_t ps = i;
        auto flush = [&](size_t e) { if (e > ps) add(TT::Embedded, Kind::Embedded, ps, e, 0); };
        while (i < n) {
            char c = s[i];
            if (c == '/' && i + 1 < n && s[i + 1] == '/') { flush(i); add(TT::Comment, Kind::Comment, i, n, 0); i = n; ps = n; break; }
            if (c == '"' || c == '\'') {
                flush(i);
                size_t j = i + 1;
                while (j < n && s[j] != c) { if (s[j] == '\\') ++j; ++j; }
                j = j < n ? j + 1 : n;
                add(TT::Str, Kind::String, i, j, 0);
                i = j; ps = j; continue;
            }
            if (c == '{') { ++m.depth; ++i; continue; }
            if (c == '}') {
                if (m.depth == 0) {
                    flush(i);
                    add(TT::RBrace, Kind::Bracket, i, i + 1, F_SIG);
                    ++i; st.modes.pop_back(); return;
                }
                --m.depth; ++i; continue;
            }
            ++i;
        }
        flush(n);
    }

    // ───── أرقام ─────
    void number(size_t& i) {
        size_t a = i;
        if (s[i] == '0' && i + 1 < n && (s[i + 1] == 'x' || s[i + 1] == 'X' || s[i + 1] == 'b' || s[i + 1] == 'B' || s[i + 1] == 'o' || s[i + 1] == 'O')) {
            char k = (char)(s[i + 1] | 0x20);
            int base = k == 'x' ? 16 : k == 'b' ? 2 : 8;
            auto dv = [&](char c) { int d = isDigit(c) ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1; return d >= 0 && d < base ? d : -1; };
            if (i + 2 < n && dv(s[i + 2]) >= 0) {
                i += 2;
                while (i < n) {
                    if (s[i] == '_' && i + 1 < n && dv(s[i + 1]) >= 0) { ++i; continue; }
                    if (dv(s[i]) < 0) break;
                    ++i;
                }
                add(TT::Number, Kind::Number, a, i); return;
            }
        }
        auto digits = [&]() { while (i < n && (isDigit(s[i]) || (s[i] == '_' && i + 1 < n && isDigit(s[i + 1])))) ++i; };
        digits();
        if (i + 1 < n && s[i] == '.' && isDigit(s[i + 1])) { ++i; digits(); }
        bool hasExp = false;
        if (i < n && (s[i] == 'e' || s[i] == 'E')) {
            size_t save = i; ++i;
            if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
            if (i < n && isDigit(s[i])) { while (i < n && isDigit(s[i])) ++i; hasExp = true; } else i = save;
        }
        if (!hasExp && i < n && (s[i] == 'k' || s[i] == 'K' || s[i] == 'M' || s[i] == 'B' || s[i] == 'T')) {
            char nx = i + 1 < n ? s[i + 1] : '\0';
            if (!(isIdChar((unsigned char)nx))) ++i;       // لاحقة المقدار 5k 2.5M 3B 1T
        }
        add(TT::Number, Kind::Number, a, i);
    }

    // ───── كلمة # ─────
    void hash(size_t& i) {
        size_t a = i;
        if (i + 1 < n && s[i + 1] == '[') { i += 2; add(TT::HashLBracket, Kind::Bracket, a, i); bump(1); return; }
        if (i + 1 < n && isIdStart((unsigned char)s[i + 1]) && (unsigned char)s[i + 1] < 0x80) {
            ++i; while (i < n && isIdChar((unsigned char)s[i])) ++i;
            std::string_view w(s.data() + a + 1, i - a - 1);
            TT t = w == "for" ? TT::For : w == "while" ? TT::While : w == "return" ? TT::Return : TT::Ident;
            Kind k = (t == TT::Ident) ? Kind::Ident : Kind::Control;
            add(t, k, a, i);
            return;
        }
        ++i; add(TT::Error, Kind::Error, a, i);
    }

    void bump(int d) {                       // عمق الأقواس داخل ${ }
        Mode* m = top();
        if (m && m->t == M_EXPR) { if (d > 0) ++m->depth; else if (m->depth > 0) --m->depth; }
    }

    // ───── رمز كود واحد ─────
    void code(size_t& i, bool ppLine, bool& pianoPending) {
        const char c = s[i];
        const size_t a = i;
        Mode* m = top();
        const bool inExpr = m && m->t == M_EXPR;

        if (isSp(c)) { ++i; return; }
        if (c == '/' && i + 1 < n && s[i + 1] == '/') {
            bool doc = i + 2 < n && (s[i + 2] == '/' || s[i + 2] == '!');
            add(TT::Comment, doc ? Kind::DocComment : Kind::Comment, a, n, 0);
            i = n; return;
        }
        if (isDigit(c)) { number(i); return; }
        if (isIdStart((unsigned char)c)) {
            ++i;
            while (i < n && isIdChar((unsigned char)s[i])) ++i;
            std::string_view w(s.data() + a, i - a);
            const Words& W = words();
            if (const Words::Res* r = W.findReserved(w)) {
                TT t = TT::Word;
                if (w == "let") t = TT::Let; else if (w == "print" || w == "show") t = TT::Print;
                else if (w == "if") t = TT::If; else if (w == "else") t = TT::Else; else if (w == "while") t = TT::While;
                else if (w == "fun") t = TT::Fun; else if (w == "return") t = TT::Return; else if (w == "true") t = TT::True;
                else if (w == "false") t = TT::False; else if (w == "nil") t = TT::Nil; else if (w == "and") t = TT::And;
                else if (w == "or") t = TT::Or; else if (w == "break") t = TT::Break; else if (w == "continue") t = TT::Continue;
                else if (w == "for") t = TT::For; else if (w == "end") t = TT::End;
                add(t, r->k, a, i);
                return;
            }
            // piano.Name { … }  (بداية عبارة)
            if (w == "piano" && i < n && s[i] == '.' && (st.lastSig == TT::Semi || st.lastSig == TT::LBrace || st.lastSig == TT::RBrace)) {
                size_t k = i + 1;
                size_t ns = k;
                while (k < n && isIdChar((unsigned char)s[k])) ++k;
                if (k > ns && !isDigit(s[ns])) {
                    size_t q = k;
                    while (q < n && isSp(s[q])) ++q;
                    int dp = 0; size_t pe = q;
                    if (q < n && s[q] == '(') { for (; pe < n; ++pe) { if (s[pe] == '(') ++dp; else if (s[pe] == ')' && --dp == 0) break; } q = pe < n ? pe + 1 : n; while (q < n && isSp(s[q])) ++q; }
                    if (q < n && s[q] == '{') {
                        add(TT::Word, Kind::Type, a, i);
                        add(TT::Dot, Kind::Punct, i, i + 1);
                        add(TT::Ident, Kind::Variable, ns, k);
                        i = k; pianoPending = true; return;
                    }
                }
            }
            add(TT::Ident, Kind::Ident, a, i);
            return;
        }
        auto two = [&](char x) { return i + 1 < n && s[i + 1] == x; };
        switch (c) {
            case '(': ++i; add(TT::LParen, Kind::Bracket, a, i); bump(1); return;
            case ')': ++i; add(TT::RParen, Kind::Bracket, a, i); bump(-1); return;
            case '[': ++i; add(TT::LBracket, Kind::Bracket, a, i); bump(1); return;
            case ']': ++i; add(TT::RBracket, Kind::Bracket, a, i); bump(-1); return;
            case '{':
                // {{"…"}} : شكل طباعة القوائم ؛ {{%s-t … %}} : بطاقة الحاوية (توجيهان نصّيان)
                if (two('{') && i + 2 < n && s[i + 2] == '"') {
                    size_t e = s.find("\"}}", i + 3);
                    if (e != std::string::npos) {
                        add(TT::Directive, Kind::Preprocessor, a, a + 2, F_SIG | F_PP);
                        add(TT::Str, Kind::String, a + 2, e + 1, 0);
                        add(TT::Directive, Kind::Preprocessor, e + 1, e + 3, F_SIG | F_PP);
                        st.lastSig = TT::Semi; i = e + 3; return;
                    }
                }
                if (two('{') && s.compare(i + 2, 4, "%s-t") == 0) {
                    size_t e = s.find("%}}", i + 6);
                    if (e != std::string::npos) {
                        add(TT::Directive, Kind::Preprocessor, a, a + 6, F_SIG | F_PP);
                        size_t p = a + 6;
                        while (p < e) {
                            while (p < e && isSp(s[p])) ++p;
                            if (p >= e) break;
                            size_t q = p; bool inq = false;
                            while (q < e && (inq || !isSp(s[q]))) { if (s[q] == '"') inq = !inq; ++q; }
                            size_t eq = s.find('=', p);
                            if (eq != std::string::npos && eq < q) {
                                add(TT::Ident, Kind::Parameter, p, eq, 0);
                                add(TT::Equal, Kind::Operator, eq, eq + 1, 0);
                                bool num = eq + 1 < q && (isDigit(s[eq + 1]) || s[eq + 1] == '-');
                                std::string_view v(s.data() + eq + 1, q - eq - 1);
                                add(num ? TT::Number : (v == "true" || v == "false") ? TT::Word : TT::Str,
                                    num ? Kind::Number : (v == "true" || v == "false") ? Kind::Constant : Kind::String, eq + 1, q, 0);
                            } else add(TT::Str, Kind::String, p, q, 0);
                            p = q;
                        }
                        add(TT::Directive, Kind::Preprocessor, e, e + 3, F_SIG | F_PP);
                        st.lastSig = TT::Semi; i = e + 3; return;
                    }
                }
                ++i; add(TT::LBrace, Kind::Bracket, a, i); bump(1);
                if (pianoPending && (!inExpr || m->depth == 1)) {
                    // الجسم يبدأ بعد هذا القوس
                    if (inExpr) --m->depth;      // الكتلة ليست تعبيراً: لا تُحتسب في عمق ${}
                    push(M_PIANO, i - 1); pianoPending = false;
                }
                return;
            case '}':
                if (inExpr && m->depth == 0) {            // نهاية ${ … }
                    add(TT::InterpClose, Kind::Interp, a, a + 1, 0);
                    ++i; st.modes.pop_back(); return;
                }
                ++i; add(TT::RBrace, Kind::Bracket, a, i); bump(-1); return;
            case ':':
                ++i;
                if (inExpr && m->depth == 0) {
                    if (m->tern > 0) { --m->tern; add(TT::Colon, Kind::Punct, a, i); return; }
                    add(TT::Colon, Kind::Punct, a, i);
                    push(M_FMT, a); return;
                }
                add(TT::Colon, Kind::Punct, a, i); return;
            case ',': ++i; add(TT::Comma, Kind::Punct, a, i); return;
            case ';': ++i; add(TT::Semi, Kind::Punct, a, i); pianoPending = false; return;
            case '+': ++i; add(TT::Plus, Kind::Operator, a, i); return;
            case '-': ++i; add(TT::Minus, Kind::Operator, a, i); return;
            case '*': ++i; add(TT::Star, Kind::Operator, a, i); return;
            case '%': ++i; add(TT::Percent, Kind::Operator, a, i); return;
            case '#': hash(i); return;
            case '$': ++i; add(TT::Print, Kind::Keyword, a, i); return;
            case '^': ++i; add(TT::Return, Kind::Control, a, i); return;
            case '&':
                if (ppLine && two('&')) { i += 2; add(TT::And, Kind::Compare, a, i); return; }   // تعابير RIN___if
                ++i; add(TT::Let, Kind::Keyword, a, i); return;
            case '@': ++i; add(TT::At, Kind::At, a, i); return;
            case '.': ++i; add(TT::Dot, Kind::Punct, a, i); return;
            case '?':
                if (two('!') && !prevEndsValue()) { i += 2; add(TT::Ident, Kind::Builtin, a, i); return; }   // ?! ≡ input
                ++i; add(TT::Question, Kind::Flow, a, i);
                if (inExpr && m->depth == 0) { if (i < n && s[i] == '?') { ++i; add(TT::Question, Kind::Flow, i - 1, i); } else ++m->tern; }
                return;
            case '|':
                if (two('>')) { i += 2; add(TT::Pipe, Kind::Flow, a, i); return; }
                if (ppLine && two('|')) { i += 2; add(TT::Or, Kind::Compare, a, i); return; }
                ++i; add(TT::Error, Kind::Error, a, i); return;
            case '/':
                if (two('=')) { i += 2; add(TT::BangEq, Kind::Compare, a, i); return; }
                ++i; add(TT::Slash, Kind::Operator, a, i); return;
            case '=': {
                if (two('=')) { if (i + 2 < n && s[i + 2] == '>') { i += 3; add(TT::ArrowR, Kind::Operator, a, i); return; } i += 2; add(TT::EqEq, Kind::Compare, a, i); return; }
                if (i + 1 < n && s[i + 1] == '[') {
                    static const char* keys[] = {"[\xC3\x97]=", "[x]=", "[X]=", "[*]="};
                    for (const char* k : keys) { size_t L = std::strlen(k); if (s.compare(i + 1, L, k) == 0) { i += 1 + L; add(TT::Positive, Kind::Flow, a, i); return; } }
                }
                if (i + 3 < n && s[i + 1] == ':' && s[i + 2] == ':' && s[i + 3] == '=') { i += 4; add(TT::SameShape, Kind::Compare, a, i); return; }
                if (i + 2 < n && s[i + 1] == '/' && s[i + 2] == '=') { i += 3; add(TT::NotSame, Kind::Compare, a, i); return; }
                if (two('/') && !(i + 2 < n && s[i + 2] == '/')) { i += 2; add(TT::CopyOf, Kind::Compare, a, i); return; }
                ++i; add(TT::Equal, Kind::Operator, a, i); return;
            }
            case '!':
                if (two('?')) { i += 2; add(TT::Ident, Kind::Control, a, i); return; }            // !? ≡ throw
                if (two('=')) { i += 2; add(TT::BangEq, Kind::Compare, a, i); return; }
                ++i; add(TT::Bang, Kind::Compare, a, i); return;
            case '<':
                if (s.compare(i, 7, "<!=g=?>") == 0) { i += 7; add(TT::Compare3, Kind::Compare, a, i); return; }
                if (two('=') && i + 2 < n && s[i + 2] == '>') { i += 3; add(TT::Swap, Kind::Operator, a, i); return; }
                if (two('=') && i + 2 < n && s[i + 2] == '=') { i += 3; add(TT::Equal, Kind::Operator, a, i); return; }
                if (two('=')) { i += 2; add(TT::LessEq, Kind::Compare, a, i); return; }
                ++i; add(TT::Less, Kind::Compare, a, i); return;
            case '>':
                if (two('=')) { i += 2; add(TT::GreaterEq, Kind::Compare, a, i); return; }
                ++i; add(TT::Greater, Kind::Compare, a, i); return;
            case '"': ++i; add(TT::Str, Kind::String, a, i, F_SIG | F_STRSTART); push(M_STR, a); return;
            case '`': ++i; add(TT::Str, Kind::String, a, i, F_SIG | F_STRSTART | F_TPL); push(M_TPL, a); return;
            case '\\':
                if (ppLine) { ++i; add(TT::Backslash, Kind::Punct, a, i, 0); return; }
                break;
            default: break;
        }
        i += u8len((unsigned char)c); if (i > n) i = n;
        add(TT::Error, Kind::Error, a, i);
    }
};

// ترويسة التنفيذ #!/bin/rin و #!rin directive args…
void shebangLine(Lx& L, size_t i) {
    const std::string& s = L.s; size_t n = s.size();
    if (s.compare(i, 5, "#!rin") != 0 || (i + 5 < n && !isSp(s[i + 5]))) { L.add(TT::Raw, Kind::Preprocessor, i, n, 0); return; }
    L.add(TT::Raw, Kind::At, i, i + 5, 0);
    size_t p = i + 5;
    bool first = true;
    while (p < n) {
        while (p < n && isSp(s[p])) ++p;
        if (p >= n) break;
        size_t q = p;
        if (s[p] == '"') { ++q; while (q < n && s[q] != '"') { if (s[q] == '\\') ++q; ++q; } q = q < n ? q + 1 : n; L.add(TT::Raw, Kind::String, p, q, 0); p = q; first = false; continue; }
        while (q < n && !isSp(s[q])) ++q;
        std::string_view w(s.data() + p, q - p);
        if (first) { L.add(TT::Raw, Kind::Control, p, q, 0); first = false; }
        else if (isDigit(w[0]) || (w[0] == '-' && w.size() > 1 && isDigit(w[1]))) L.add(TT::Raw, Kind::Number, p, q, 0);
        else {
            size_t eq = w.find('=');
            size_t co = w.find(':');
            if (co != std::string_view::npos && (eq == std::string_view::npos || co < eq)) {
                L.add(TT::Raw, Kind::Parameter, p, p + co, 0);
                L.add(TT::Raw, Kind::Punct, p + co, p + co + 1, 0);
                size_t te = eq == std::string_view::npos ? q : p + eq;
                L.add(TT::Raw, Kind::Type, p + co + 1, te, 0);
                if (eq != std::string_view::npos) { L.add(TT::Raw, Kind::Operator, te, te + 1, 0); L.add(TT::Raw, Kind::Constant, te + 1, q, 0); }
            } else if (eq != std::string_view::npos) {
                L.add(TT::Raw, Kind::Parameter, p, p + eq, 0); L.add(TT::Raw, Kind::Operator, p + eq, p + eq + 1, 0);
                bool num = eq + 1 < w.size() && isDigit(w[eq + 1]);
                L.add(TT::Raw, num ? Kind::Number : Kind::Constant, p + eq + 1, q, 0);
            } else L.add(TT::Raw, Kind::Constant, p, q, 0);
        }
        p = q;
    }
}

} // namespace

void lexLine(const std::string& s, int lineNo, LState& st, std::vector<Tok>& out) {
    Lx L(s, lineNo, st, out);
    size_t i = 0;
    if (lineNo == 0 && s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) i = 3;
    if (lineNo == 0 && s.compare(i, 2, "#!") == 0) { shebangLine(L, i); return; }

    // توجيه معالج مسبق؟ (RIN___name في أول السطر وخارج أي نص)
    bool ppLine = st.ppCont;
    size_t ws = i; while (ws < s.size() && isSp(s[ws])) ++ws;
    bool ppStart = st.modes.empty() && s.compare(ws, 6, "RIN___") == 0;
    size_t ppArgFrom = 0; std::string_view ppName;
    if (ppStart) {
        ppLine = true;
        size_t k = ws + 6; while (k < s.size() && isIdChar((unsigned char)s[k])) ++k;
        L.add(TT::Directive, Kind::Preprocessor, ws, k, F_SIG | F_PP);
        ppName = std::string_view(s.data() + ws + 6, k - ws - 6);
        ppArgFrom = k; i = k;
        st.lastSig = TT::Semi;
        auto rest = [&](size_t from) { size_t a = from; while (a < s.size() && isSp(s[a])) ++a; return a; };
        if (ppName == "error" || ppName == "err" || ppName == "warning" || ppName == "warn") {
            size_t a = rest(k); size_t e = s.size(); while (e > a && isSp(s[e - 1])) --e;
            L.add(TT::Raw, Kind::String, a, e, 0); i = s.size(); ppLine = false;   // نص حر
        } else if (ppName == "include" || ppName == "inc") {
            size_t a = rest(k);
            if (a < s.size() && s[a] == '<') { size_t e = s.find('>', a); e = e == std::string::npos ? s.size() : e + 1; L.add(TT::Raw, Kind::String, a, e, 0); i = e; }
        }
    }
    (void)ppArgFrom;

    bool pianoPending = false;
    bool contFound = false;
    while (i < s.size()) {
        Mode* m = L.top();
        if (!m || m->t == M_EXPR) {
            if (ppLine && s[i] == '\\') { size_t j = i + 1; while (j < s.size() && isSp(s[j])) ++j; if (j >= s.size()) contFound = true; }
            L.code(i, ppLine, pianoPending);
        }
        else if (m->t == M_STR) L.strBody(i, '"', false);
        else if (m->t == M_TPL) L.strBody(i, '`', true);
        else if (m->t == M_FMT) L.fmtBody(i);
        else L.pianoBody(i);
    }
    st.ppCont = ppLine && contFound;
    // سطر فارغ داخل نص: لا رموز، والحالة تبقى
}

} } // namespace
