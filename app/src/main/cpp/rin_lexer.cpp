#include <vector>
#include "rin_lexer.h"
#include <cstdio>
#include "diagnostics/source_manager.h"
#include "rin_escape.h"   // نظام رموز الهروب الموحّد (docs/ESCAPES.md)
#include "rin_3d_preproc.h" // مكتبة 3d: كتل @make.<شكل> "<اسم>" … .end;  (تعمل فقط مع @import "3d")
#include "rin_preproc.h"   // المعالج المسبق (RIN___define/RIN___if/RIN___include ...) — docs/PREPROCESSOR.md
#include <cctype>
#include <unordered_map>

namespace rin {

static const std::unordered_map<std::string, TokenType> keywords = {
    {"let", TokenType::LET},       {"print", TokenType::PRINT},
    // 'show' مرادف إنجليزي مبسّط كامل لـ 'print' (نفس TokenType::PRINT حرفياً، فيرث كل صيغه وسماته
    // sep=/end=/level=/... وحتى show.log(...) بلا أي كود إضافي) — جزء من عائلة الكلمات السهلة
    // المرافقة لمفهوم make (انظر container.everything/make في rin_ast.h و atBlock() في rin_parser.cpp).
    {"show", TokenType::PRINT},
    {"if", TokenType::IF},         {"else", TokenType::ELSE},
    {"while", TokenType::WHILE},   {"fun", TokenType::FUN},
    {"return", TokenType::RETURN}, {"true", TokenType::TRUE},
    {"false", TokenType::FALSE},   {"nil", TokenType::NIL},
    {"and", TokenType::AND},       {"or", TokenType::OR},
    {"break", TokenType::BREAK},   {"continue", TokenType::CONTINUE}, {"rinopen", TokenType::RINOPEN},
    {"for", TokenType::FOR}, // حلقة for على طراز C: for (init; condition; increment) { ... }

    // مفاهيم لغة الحاويات/البيانات (data container language) - حساسة لحالة الأحرف
    {"text", TokenType::TEXT},
    {"container", TokenType::CONTAINER},
    {"Containers", TokenType::CONTAINERS},
    {"Group", TokenType::GROUP},
    {"Volume", TokenType::VOLUME},
    {"Section", TokenType::SECTION},
    {"Translations", TokenType::TRANSLATIONS},
    {"translation", TokenType::TRANSLATION},
    {"link", TokenType::LINK},
    {"tying", TokenType::TYING},
    {"merge", TokenType::MERGE},
    {"installation", TokenType::INSTALLATION},
    {"simplified", TokenType::SIMPLIFIED},
    {"save", TokenType::SAVE},
    {"file", TokenType::FILE_KW},
    {"end", TokenType::END},
    {"pipe", TokenType::PIPE_KW}, // container.pipe -> خط أنابيب بيانات/إحصاء (كلمة محجوزة تاريخياً)
    // "data" / "api" / "import" / "route" ليست هنا عمداً: تُقرأ كـ IDENT عادي، ويُتعامل معها
    // سياقياً فقط في المحلل النحوي، حتى لا تصبح كلمات محجوزة تتعارض مع أسماء متغيرات المستخدم.
};

std::vector<std::string> keywordList() {
    std::vector<std::string> out;
    out.reserve(keywords.size());
    for (const auto& kv : keywords) out.push_back(kv.first);
    return out;
}


// ---------------------------------------------------------------------------
//  piano: كتل لغة الرسم  piano.<الاسم> { … };
//  تُحوَّل قبل التحليل المفرداتي إلى:  let <الاسم> = pn_dsl_at("<الاسم>", "<نص الكتلة>", <سطر البداية>);
//  (يتطلب @import "piano"). عدد الأسطر محفوظ فلا تتغير أرقام الأخطاء.
// ---------------------------------------------------------------------------
namespace {
bool pianoIdCh(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

// أنماط تعليقات piano/pia (تُغلق من الطرفين):  *// تعليق //*  ·  //تعليق//  ·  ++ تعليق ++
// mode: 1 = مستوى ملف .pia/.piano الخارجي · 2 = داخل كتلة piano.X { … }
// غير المغلق ينتهي بنهاية السطر. يُرجع نهاية التعليق أو i إن لم يبدأ تعليق عند i.
size_t pianoNewComment(const std::string& s, size_t i, int mode) {
    size_t n = s.size();
    auto close = [&](size_t from, const char* cl, size_t cll, bool multi) -> size_t {
        for (size_t k = from; k < n; ++k) {
            if (s[k] == '\n') { if (!multi) return k; continue; }
            if (s.compare(k, cll, cl) == 0) return k + cll;
        }
        size_t k = from;
        while (k < n && s[k] != '\n') ++k;
        return k;
    };
    if (s.compare(i, 3, "*//") == 0) return close(i + 3, "//*", 3, true);
    if (s.compare(i, 2, "//") == 0) return close(i + 2, "//", 2, false);
    if (s[i] == '+' && i + 1 < n && s[i + 1] == '+') {
        if (mode == 1) {  // في الكود الخارجي «++» عامل زيادة: لا يُعدّ تعليقاً إلا بعد فراغ وقبل فراغ
            bool prevOk = i == 0 || std::isspace((unsigned char)s[i - 1]) || s[i - 1] == ';' || s[i - 1] == '{' || s[i - 1] == '}';
            bool nextOk = i + 2 >= n || std::isspace((unsigned char)s[i + 2]);
            if (!prevOk || !nextOk) return i;
        }
        return close(i + 2, "++", 2, true);
    }
    return i;
}

// يتجاوز نصاً/تعليقاً يبدأ عند i إن وُجد، ويُرجع الفهرس التالي؛ وإلا i نفسه
size_t pianoSkipLiteral(const std::string& s, size_t i) {
    size_t n = s.size();
    char c = s[i];
    if (c == '/' && i + 1 < n && s[i + 1] == '/') { while (i < n && s[i] != '\n') ++i; return i; }
    if (c == '/' && i + 1 < n && s[i + 1] == '*') {
        i += 2;
        while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) ++i;
        return i + 2 < n ? i + 2 : n;
    }
    if (c == '"' || c == '\'' || c == '`') {
        char q = c; ++i;
        while (i < n && s[i] != q) { if (s[i] == '\\' && i + 1 < n) ++i; ++i; }
        return i < n ? i + 1 : n;
    }
    return i;
}

bool pianoExtIs(const std::string& f, const char* ext) {
    size_t l = std::char_traits<char>::length(ext);
    return f.size() >= l && f.compare(f.size() - l, l, ext) == 0;
}

std::string expandPianoBlocks(const std::string& s, const std::string& filename) {
    const bool piaFile = pianoExtIs(filename, ".pia") || pianoExtIs(filename, ".piano");
    if (!piaFile && s.find("piano.") == std::string::npos) return s;
    std::string out;
    out.reserve(s.size() + 64);
    size_t i = 0, n = s.size();
    char lastSig = 0;  // آخر محرف مؤثّر (خارج الفراغات والتعليقات)
    while (i < n) {
        if (piaFile) {
            size_t c = pianoNewComment(s, i, 1);
            if (c != i) {  // نُمحي التعليق بفراغات (مع حفظ الأسطر) فيمرّ الباقي على مُحلّل Rin كما هو
                for (size_t x = i; x < c; ++x) out += (s[x] == '\n') ? '\n' : ' ';
                i = c; continue;
            }
        }
        size_t j = pianoSkipLiteral(s, i);
        if (j != i) {
            bool isComment = s[i] == '/';
            out.append(s, i, j - i);
            if (!isComment) lastSig = '"';
            i = j; continue;
        }
        if (s[i] == 'p' && s.compare(i, 6, "piano.") == 0 && (i == 0 || (!pianoIdCh((unsigned char)s[i - 1]) && s[i - 1] != '.'))) {
            // بداية جملة؟ آخر محرف مؤثّر سابق ;  {  }  أو لا شيء
            bool stmtStart = lastSig == 0 || lastSig == ';' || lastSig == '{' || lastSig == '}';
            size_t k = i + 6, ns = k;
            while (k < n && pianoIdCh((unsigned char)s[k])) ++k;
            std::string name = s.substr(ns, k - ns);
            size_t m = k;
            while (m < n && std::isspace((unsigned char)s[m])) ++m;
            // معاملات اختيارية: piano.Name(a, b = expr) { … } تُمرَّر كمتغيّرات $a و$b داخل الكتلة
            std::string varsMap;
            if (stmtStart && !name.empty() && m < n && s[m] == '(') {
                size_t depthP = 0, pe = m;
                for (; pe < n; ++pe) {
                    size_t sk = pianoSkipLiteral(s, pe);
                    if (sk != pe) { pe = sk - 1; continue; }
                    if (s[pe] == '(' || s[pe] == '[' || s[pe] == '{') ++depthP;
                    else if (s[pe] == ')' || s[pe] == ']' || s[pe] == '}') { if (--depthP == 0) break; }
                }
                size_t after = pe + 1;
                while (after < n && std::isspace((unsigned char)s[after])) ++after;
                if (pe < n && after < n && s[after] == '{') {
                    std::string inner = s.substr(m + 1, pe - m - 1);
                    for (char& ch : inner) if (ch == '\n' || ch == '\r') ch = ' ';
                    std::vector<std::string> items;
                    std::string cur;
                    int d = 0;
                    for (size_t x = 0; x < inner.size(); ++x) {
                        size_t sk = pianoSkipLiteral(inner, x);
                        if (sk != x) { cur.append(inner, x, sk - x); x = sk - 1; continue; }
                        char ch = inner[x];
                        if (ch == '(' || ch == '[' || ch == '{') ++d;
                        else if (ch == ')' || ch == ']' || ch == '}') --d;
                        if (ch == ',' && d == 0) { items.push_back(cur); cur.clear(); } else cur += ch;
                    }
                    if (!cur.empty()) items.push_back(cur);
                    auto trim = [](std::string t) {
                        size_t a = 0, b = t.size();
                        while (a < b && std::isspace((unsigned char)t[a])) ++a;
                        while (b > a && std::isspace((unsigned char)t[b - 1])) --b;
                        return t.substr(a, b - a);
                    };
                    varsMap = "{";
                    bool okVars = true, first = true;
                    for (auto& it : items) {
                        std::string key, expr = trim(it);
                        size_t eq = std::string::npos;
                        int d2 = 0;
                        for (size_t x = 0; x < expr.size(); ++x) {
                            size_t sk = pianoSkipLiteral(expr, x);
                            if (sk != x) { x = sk - 1; continue; }
                            char ch = expr[x];
                            if (ch == '(' || ch == '[' || ch == '{') ++d2;
                            else if (ch == ')' || ch == ']' || ch == '}') --d2;
                            else if (ch == '=' && d2 == 0 && (x + 1 >= expr.size() || expr[x + 1] != '=') && (x == 0 || (expr[x - 1] != '=' && expr[x - 1] != '!' && expr[x - 1] != '<' && expr[x - 1] != '>'))) { eq = x; break; }
                        }
                        if (eq != std::string::npos) { key = trim(expr.substr(0, eq)); expr = trim(expr.substr(eq + 1)); }
                        else key = expr;
                        if (key.empty() || expr.empty() || std::isdigit((unsigned char)key[0])) { okVars = false; break; }
                        for (char ch : key) if (!pianoIdCh((unsigned char)ch)) okVars = false;
                        if (!okVars) break;
                        if (!first) varsMap += ", ";
                        first = false;
                        varsMap += "\"" + key + "\": " + expr;
                    }
                    varsMap += "}";
                    if (!okVars) varsMap.clear();
                    else { m = after; }
                }
            }
            if (stmtStart && !name.empty() && !std::isdigit((unsigned char)name[0]) && m < n && s[m] == '{') {
                size_t depth = 0, e = m;
                for (; e < n; ++e) {
                    size_t sk = pianoNewComment(s, e, 2);
                    if (sk == e) sk = pianoSkipLiteral(s, e);
                    if (sk != e) { e = sk - 1; continue; }
                    if (s[e] == '{') ++depth;
                    else if (s[e] == '}') { if (--depth == 0) break; }
                }
                if (e < n) {
                    std::string body = s.substr(m + 1, e - m - 1), esc;
                    for (char ch : body) {
                        if (ch == '\\') esc += "\\\\";
                        else if (ch == '"') esc += "\\\"";
                        else if (ch == '\n') esc += "\\n";
                        else if (ch == '\t') esc += "\\t";
                        else if (ch != '\r') esc += ch;
                    }
                    size_t after = e + 1, q = after;
                    while (q < n && (s[q] == ' ' || s[q] == '\t')) ++q;
                    if (q < n && s[q] == ';') after = q + 1;
                    size_t nl = 0;
                    for (size_t x = i; x < after; ++x) if (s[x] == '\n') ++nl;
                    size_t line0 = 1;
                    for (size_t x = 0; x < m; ++x) if (s[x] == '\n') ++line0;
                    if (varsMap.empty()) out += "let " + name + " = pn_dsl_at(\"" + name + "\", \"" + esc + "\", " + std::to_string(line0) + ");";
                    else out += "let " + name + " = pn_dsl_with(\"" + name + "\", \"" + esc + "\", " + std::to_string(line0) + ", " + varsMap + ");";
                    out.append(nl, '\n');
                    lastSig = ';';
                    i = after;
                    continue;
                }
            }
        }
        if (!std::isspace((unsigned char)s[i])) lastSig = s[i];
        out += s[i++];
    }
    return out;
}
}  // namespace

// ---------------------------------------------------------------------------
//  compiler_clude: السطر  @inlr.compiler_clude.main[ "spec.txt" ];  (في بداية سطر) يصير في السطر نفسه:
//      @import "compiler_clude"; let cc_spec = cc_attach("spec.txt", "<الملف>", <سطر>);
//  والوسيط اختياري (الافتراضي ccludelike.txt). عدد الأسطر محفوظ.
// ---------------------------------------------------------------------------
namespace {
std::string cludeEsc(const std::string& v) {
    std::string o;
    for (char ch : v) { if (ch == '\\' || ch == '"') o += '\\'; if (ch != '\n' && ch != '\r') o += ch; }
    return o;
}
std::string expandCludeDirective(const std::string& s, const std::string& filename) {
    static const char* kTag = "@inlr.compiler_clude.main[";
    if (s.find(kTag) == std::string::npos) return s;
    const size_t tl = std::char_traits<char>::length(kTag);
    std::string out;
    out.reserve(s.size() + 96);
    size_t i = 0, n = s.size(), line = 1;
    while (i < n) {
        size_t ls = i;                       // بداية السطر
        size_t k = ls;
        while (k < n && (s[k] == ' ' || s[k] == '\t')) ++k;
        size_t le = s.find('\n', ls);
        if (le == std::string::npos) le = n;
        bool done = false;
        if (s.compare(k, tl, kTag) == 0) {
            size_t close = s.find(']', k + tl);
            if (close != std::string::npos && close <= le) {
                std::string arg = s.substr(k + tl, close - (k + tl));
                std::string spec;
                size_t a = arg.find_first_not_of(" \t");
                if (a != std::string::npos && (arg[a] == '"' || arg[a] == '\'')) {
                    size_t b = arg.find(arg[a], a + 1);
                    if (b != std::string::npos) spec = arg.substr(a + 1, b - a - 1);
                }
                if (spec.empty()) spec = "ccludelike.txt";
                size_t tail = close + 1;
                while (tail < le && (s[tail] == ' ' || s[tail] == '\t')) ++tail;
                if (tail < le && s[tail] == ';') ++tail;
                out.append(s, ls, k - ls);
                out += "@import \"compiler_clude\"; let cc_spec = cc_attach(\"" + cludeEsc(spec) + "\", \"" + cludeEsc(filename) +
                       "\", " + std::to_string(line) + ");";
                out.append(s, tail, le - tail);
                done = true;
            }
        }
        if (!done) out.append(s, ls, le - ls);
        if (le < n) { out += '\n'; ++line; }
        i = le + 1;
        if (le >= n) break;
    }
    return out;
}
}  // namespace

namespace {
// المعالج المسبق: يعمل أولاً على المصدر الخام. بلا توجيهات `##` وبلا -D فهو لا يكلّف شيئاً (فحص خطّي واحد).
std::string rinPreprocess(std::string s, const std::string& filename) {
    auto& g = pp::global();
    if (g.disabled || (!pp::needsPreprocess(s) && g.opts.defines.empty() && g.opts.undefs.empty())) return s;
    pp::Result r = pp::process(s, filename, g.opts);
    for (auto& m : r.messages) {
        if (!m.isError) std::fprintf(stderr, "%s\n", pp::format(m).c_str());
    }
    if (!r.ok) {
        for (auto& m : r.messages) {
            if (!m.isError) continue;
            diag::globalSourceManager().addFile(filename, s);
            diag::Diagnostic d(diag::Code::E0011_UnexpectedToken, "preprocessor: " + m.text,
                               diag::SourceLocation::point(m.file == filename || m.file.empty() ? filename : m.file, m.line, 1));
            d.withReason("raised by the Rin preprocessor (RIN___ directives); see docs/PREPROCESSOR.md");
            throw RinError(std::move(d));
        }
    }
    return std::move(r.text);
}
}  // namespace

Lexer::Lexer(std::string source, std::string filename) : src(rin3d::expandBlocks(expandCludeDirective(expandPianoBlocks(rinPreprocess(std::move(source), filename), filename), filename))), file(std::move(filename)) {
    diag::globalSourceManager().addFile(file, src);
}

bool Lexer::isAtEnd() const { return current >= src.size(); }

char Lexer::advance() { return src[current++]; }

char Lexer::peek() const { return isAtEnd() ? '\0' : src[current]; }

size_t Lexer::positiveKeyLen() const {
    // current يشير إلى '[' بعد '='. المفتاح الأساسي × (UTF-8: C3 97)، والمفاتيح السهلة x X *.
    static const char* keys[] = {"[\xC3\x97]=", "[x]=", "[X]=", "[*]="};
    for (const char* k : keys) {
        size_t n = std::char_traits<char>::length(k);
        if (current + n <= src.size() && src.compare(current, n, k) == 0) return n;
    }
    return 0;
}

char Lexer::peekNext() const {
    return (current + 1 >= src.size()) ? '\0' : src[current + 1];
}

bool Lexer::match(char expected) {
    if (isAtEnd() || src[current] != expected) return false;
    current++;
    return true;
}

void Lexer::addToken(TokenType type) {
    addToken(type, src.substr(start, current - start));
}

void Lexer::addToken(TokenType type, const std::string& lexeme) {
    Token t;
    t.type = type;
    t.lexeme = lexeme;
    t.line = line;
    t.col = columnOf(start);
    t.endCol = columnOf(current);
    tokens.push_back(t);
}

void Lexer::scanString() {
    std::string value;
    while (peek() != '"' && !isAtEnd()) {
        char c = peek();
        if (c == '\n') { line++; value += advance(); continue; }
        // رموز الهروب (escape sequences) — المحرّك الموحّد rin_escape.h: n t r 0 a b f v e " ' والشرطة المائلة نفسها
        // \xHH \uHHHH \u{..} \UHHHHHHHH \o{} \d{} \B{} \X{} \N{name} \:name: \c{color} \R{n:text} \s \s{n} \z
        // وهي أيضاً سبب أن النصوص المحفوظة فعلياً عبر save/installation (التي قد تحتوي " أو أسطراً جديدة) قابلة لإعادة القراءة.
        // تسلسل غير معروف/غير صالح: يبقى الحرف التالي حرفياً كما كان دائماً (توافق خلفي كامل).
        if (c == '\\') {
            advance(); // استهلاك '\'
            if (isAtEnd()) break;
            size_t pos = current;
            esc::Result er;
            if (esc::decode(src, pos, value, '"', &er)) {
                current = pos;
                if (er.newlines) { line += er.newlines; }
            } else {
                char e = advance();
                if (e == '\n') line++;   // لا يصل هنا عملياً (decode يتولّاه)؛ احتياط
                else value += e;
            }
            continue;
        }
        value += advance();
    }
    if (isAtEnd()) {
        diag::Diagnostic d(diag::Code::E0011_UnexpectedToken, "unterminated string literal",
                            diag::SourceLocation::point(file, line, columnOf(start)));
        d.withReason("a `\"` was opened here but never closed before the end of the file")
         .withHint("close the string with a matching `\"`");
        throw RinError(std::move(d));
    }
    advance(); // closing quote
    Token t;
    t.type = TokenType::STRING;
    t.lexeme = value;
    t.line = line;
    t.col = columnOf(start);
    t.endCol = columnOf(current);
    tokens.push_back(t);
}

void Lexer::pushToken(TokenType type, const std::string& lexeme, int ln, int col, int endCol) {
    Token t;
    t.type = type;
    t.lexeme = lexeme;
    t.line = ln;
    t.col = col;
    t.endCol = endCol;
    tokens.push_back(t);
}

// ─────────────────────────────────────────────────────────────────────────────
// النصوص القالبية (Template strings):   `مرحباً ${name}، عمرك ${age + 1}`
//
//   ${تعبير}                 أي تعبير Rin (متغيّر، حساب، دالة، قالب متداخل ...)
//   ${تعبير:تنسيق}           تنسيق القيمة  (.2f  ,d  05  >8  *^10  x  upper  trim|upper ...)
//   ${تعبير:.${n}f}          التنسيق نفسه قالب: يقبل ${} متداخلة (دقة/عرض ديناميكي)
//   ${تعبير ?? بديل}         بديل إن كانت القيمة nil
//   ${تعبير=}                وضع التصحيح: يطبع  تعبير=قيمة
//   ${#date} ${#version} ...  قيم جاهزة
//
//   - تبدأ وتنتهي بعلامة backtick (`) — لم تكن صالحة سابقاً (E0011)، فلا تعارض مع أي كود قديم،
//     والنصوص العادية "..." تبقى حرفية تماماً.
//   - التهريب: نفس محرّك النصوص العادية الكامل (rin_escape.h) + \` \$ \}  (انظر docs/ESCAPES.md).
//
// التنفيذ "desugaring" داخل الـ Lexer فقط: يُحوَّل القالب إلى رموز عادية
//     ( "نص" + #str(تعبير) + #fmt(تعبير, "تنسيق") + ... )
// فلا يحتاج المحلل النحوي ولا المفسِّر لأي تعديل، ويعمل في CLI وأندرويد والويب.
// يبدأ التعبير دائماً بنص (ولو فارغ) لضمان أن `+` دمج نصوص وليست جمع أرقام.
// ─────────────────────────────────────────────────────────────────────────────
void Lexer::scanTemplate() {
    scanTemplateParts('`');
}

// term == '`' : قالب كامل.   term == '}' : نص مواصفة التنسيق داخل ${expr:...} (يقبل ${} متداخلة).
void Lexer::scanTemplateParts(char term) {
    const int openLine = line;
    const int openCol = columnOf(start);

    auto unterminated = [&]() {
        diag::Diagnostic d(diag::Code::E0011_UnexpectedToken,
                            term == '`' ? "unterminated template string" : "unterminated format in template string",
                            diag::SourceLocation::point(file, openLine, openCol));
        d.withReason(term == '`' ? "a backtick ` was opened here but never closed before the end of the file"
                                 : "a `${` ... `:` format was opened here but its closing `}` is missing")
         .withHint(term == '`' ? "close the template with a matching backtick `" : "close the format with `}`");
        throw RinError(std::move(d));
    };

    const size_t openIdx = tokens.size();
    bool hadExpr = false;
    pushToken(TokenType::LPAREN, "(", openLine, openCol, openCol + 1);
    bool needPlus = false;
    bool emittedAnyText = false;

    auto flushText = [&](const std::string& text, bool force) {
        if (text.empty() && !force) return;
        if (needPlus) pushToken(TokenType::PLUS, "+", line, columnOf(current), columnOf(current));
        pushToken(TokenType::STRING, text, line, openCol, columnOf(current));
        needPlus = true;
        emittedAnyText = true;
    };

    std::string text;
    while (true) {
        if (isAtEnd()) unterminated();
        char c = peek();
        if (c == term) { advance(); break; }
        if (c == '\n') {
            if (term == '}') unterminated();
            line++;
            text += advance();
            lineStartOffset = current;
            continue;
        }
        if (c == '\\') {
            advance();
            if (isAtEnd()) unterminated();
            // نفس المحرّك الموحّد لكل النصوص (rin_escape.h)؛ فوقه تهريبات خاصة بالقوالب: \` \$ \} (تُعالَج في decode: ` $ ) و \}
            size_t pos = current;
            esc::Result er;
            if (peek() == '}') { text += advance(); continue; }
            if (esc::decode(src, pos, text, term, &er)) {
                current = pos;
                if (er.newlines) { line += er.newlines; lineStartOffset = er.lastNlEnd; }
            } else {
                char e = advance();
                text += e;   // تسلسل غير معروف: الحرف نفسه (كالسابق)
            }
            continue;
        }
        if (c == '$' && peekNext() == '{') {
            const int exprLine = line;
            const int exprCol = columnOf(current);
            advance(); advance(); // ${
            hadExpr = true;
            flushText(text, /*force=*/!emittedAnyText);
            text.clear();
            if (needPlus) pushToken(TokenType::PLUS, "+", exprLine, exprCol, exprCol + 2);

            // مسح التعبير بنفس scanToken() حتى } المطابقة، مع تتبّع:
            //   depth : عمق ( [ { ؛  ternary : عدد ? المعلّقة (لتمييز : الشرط عن : التنسيق)
            //   ??    : علامتا ? متجاورتان = قيمة افتراضية ؛  = أخيرة قبل } أو : = وضع التصحيح
            const size_t exprBeginOffset = current;
            const size_t exprStart = tokens.size();
            int depth = 0, ternary = 0;
            bool hasSpec = false, closed = false;
            size_t eqOffset = std::string::npos;
            std::vector<Token> specToks;
            while (!closed) {
                if (isAtEnd()) unterminated();
                start = current;
                const size_t before = tokens.size();
                scanToken();
                for (size_t k = before; k < tokens.size() && !closed; k++) {
                    TokenType tt = tokens[k].type;
                    if (tt == TokenType::LBRACE || tt == TokenType::LPAREN || tt == TokenType::LBRACKET) depth++;
                    else if (tt == TokenType::RPAREN || tt == TokenType::RBRACKET) depth--;
                    else if (tt == TokenType::RBRACE) {
                        if (depth == 0) { tokens.erase(tokens.begin() + k); closed = true; }
                        else depth--;
                    } else if (tt == TokenType::EQUAL && depth == 0 && k + 1 == tokens.size()) {
                        eqOffset = start;
                    } else if (tt == TokenType::QUESTION && depth == 0) {
                        bool pair = k > 0 && tokens[k - 1].type == TokenType::QUESTION &&
                                    tokens[k - 1].line == tokens[k].line && tokens[k - 1].endCol == tokens[k].col;
                        if (pair) ternary--; else ternary++;
                    } else if (tt == TokenType::COLON && depth == 0) {
                        if (ternary > 0) ternary--;
                        else {
                            tokens.erase(tokens.begin() + k);
                            const size_t specStart = tokens.size();
                            start = current; // لحساب موضع الخطأ عند عدم الإغلاق
                            scanTemplateParts('}');
                            specToks.assign(tokens.begin() + specStart, tokens.end());
                            tokens.resize(specStart);
                            hasSpec = true;
                            closed = true;
                        }
                    }
                }
            }
            std::vector<Token> ex(tokens.begin() + exprStart, tokens.end());
            tokens.resize(exprStart);

            // وضع التصحيح  ${x=}  ->  "x=" + قيمة x
            std::string debugLabel;
            if (!ex.empty() && ex.back().type == TokenType::EQUAL && eqOffset != std::string::npos && eqOffset >= exprBeginOffset) {
                std::string lab = src.substr(exprBeginOffset, eqOffset - exprBeginOffset);
                size_t b0 = lab.find_first_not_of(" \t\r\n"), b1 = lab.find_last_not_of(" \t\r\n");
                debugLabel = (b0 == std::string::npos ? "" : lab.substr(b0, b1 - b0 + 1)) + "=";
                ex.pop_back();
            }
            if (ex.empty()) {
                diag::Diagnostic d(diag::Code::E0011_UnexpectedToken, "empty `${}` in template string",
                                    diag::SourceLocation::point(file, exprLine, exprCol));
                d.withReason("nothing was written between `${` and `}`")
                 .withHint("put a variable or expression inside, e.g. `${name}`");
                throw RinError(std::move(d));
            }

            auto tk = [&](TokenType ty, const std::string& lx) {
                Token t; t.type = ty; t.lexeme = lx; t.line = exprLine; t.col = exprCol; t.endCol = exprCol + 2;
                return t;
            };

            // القيم الجاهزة: ${#date} ${#time} ${#datetime} ${#year} ${#month} ${#day} ${#hour}
            //                ${#minute} ${#second} ${#weekday} ${#version} ${#line} ${#file}
            static const char* const kBuiltin[] = {"date", "time", "datetime", "year", "month", "day",
                                                    "hour", "minute", "second", "weekday", "version"};
            if (ex.size() == 1 && ex[0].type == TokenType::IDENT && ex[0].lexeme.size() > 1 && ex[0].lexeme[0] == '#') {
                const std::string nm = ex[0].lexeme.substr(1);
                if (nm == "line") {
                    Token t = tk(TokenType::NUMBER, std::to_string(exprLine)); t.number = exprLine; ex = {t};
                } else if (nm == "file") {
                    ex = {tk(TokenType::STRING, file)};
                } else {
                    for (const char* bn : kBuiltin) if (nm == bn) {
                        ex = {tk(TokenType::IDENT, "#now"), tk(TokenType::LPAREN, "("),
                              tk(TokenType::STRING, nm), tk(TokenType::RPAREN, ")")};
                        break;
                    }
                }
            }

            // القيمة الافتراضية: A ?? B  ->  #default(A, B)   (على العمق 0 وخارج أي شرط ثلاثي)
            {
                int dp = 0, tern = 0;
                for (size_t k = 0; k + 1 < ex.size(); k++) {
                    TokenType tt = ex[k].type;
                    if (tt == TokenType::LBRACE || tt == TokenType::LPAREN || tt == TokenType::LBRACKET) dp++;
                    else if (tt == TokenType::RBRACE || tt == TokenType::RPAREN || tt == TokenType::RBRACKET) dp--;
                    else if (dp == 0 && tt == TokenType::QUESTION) {
                        bool pair = ex[k + 1].type == TokenType::QUESTION && ex[k + 1].line == ex[k].line &&
                                    ex[k + 1].col == ex[k].endCol;
                        if (pair && tern == 0) {
                            std::vector<Token> out{tk(TokenType::IDENT, "#default"), tk(TokenType::LPAREN, "(")};
                            out.insert(out.end(), ex.begin(), ex.begin() + k);
                            out.push_back(tk(TokenType::COMMA, ","));
                            out.insert(out.end(), ex.begin() + k + 2, ex.end());
                            out.push_back(tk(TokenType::RPAREN, ")"));
                            ex = std::move(out);
                            break;
                        }
                        if (pair) k++; else tern++;
                    } else if (dp == 0 && tt == TokenType::COLON && tern > 0) tern--;
                }
            }

            if (!debugLabel.empty()) {
                pushToken(TokenType::STRING, debugLabel, exprLine, exprCol, exprCol + 2);
                pushToken(TokenType::PLUS, "+", exprLine, exprCol, exprCol + 2);
            }
            pushToken(TokenType::IDENT, hasSpec ? "#fmt" : "#str", exprLine, exprCol, exprCol + 2);
            pushToken(TokenType::LPAREN, "(", exprLine, exprCol, exprCol + 2);
            tokens.insert(tokens.end(), ex.begin(), ex.end());
            if (hasSpec) {
                pushToken(TokenType::COMMA, ",", exprLine, exprCol, exprCol + 2);
                tokens.insert(tokens.end(), specToks.begin(), specToks.end());
            }
            pushToken(TokenType::RPAREN, ")", line, columnOf(current) - 1, columnOf(current));
            needPlus = true;
            continue;
        }
        text += advance();
    }
    flushText(text, /*force=*/!emittedAnyText);
    if (!hadExpr) {
        // قالب بلا ${}: نص ثابت عادي -> رمز STRING واحد، فيصلح في كل المواضع التي تشترط نصاً ثابتاً
        // (translation / link.id / @import / .object("id") / on.event ...) ويدعم أسطراً متعددة وعلامات " بلا تهريب.
        std::string only = tokens[openIdx + 1].lexeme;
        tokens.resize(openIdx);
        pushToken(TokenType::STRING, only, openLine, openCol, columnOf(current));
        return;
    }
    pushToken(TokenType::RPAREN, ")", line, columnOf(current) - 1, columnOf(current));
    if (term == '`') tokens[openIdx].tpl = true; // ( افتتاحية قالب ديناميكي: يتعرّف عليها المحلل في emit / on.event / translation
}

void Lexer::scanNumber() {
    auto push = [&](const std::string& text, double value) {
        Token t;
        t.type = TokenType::NUMBER;
        t.lexeme = text;
        t.number = value;
        t.line = line;
        t.col = columnOf(start);
        t.endCol = columnOf(current);
        tokens.push_back(t);
    };
    // أرقام بأسس: 0xFF · 0b1010 · 0o17 (مع _ فواصل: 0xFF_FF) — docs/NUMBER_PLUS.md
    if (src[start] == '0' && (peek() == 'x' || peek() == 'X' || peek() == 'b' || peek() == 'B' || peek() == 'o' || peek() == 'O')) {
        const char k = static_cast<char>(std::tolower(static_cast<unsigned char>(peek())));
        const int base = k == 'x' ? 16 : (k == 'b' ? 2 : 8);
        auto dv = [&](char c) -> int {
            int d = (c >= '0' && c <= '9') ? c - '0' : ((c >= 'a' && c <= 'f') ? c - 'a' + 10 : ((c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1));
            return d >= 0 && d < base ? d : -1;
        };
        if (dv(peekNext()) >= 0) {
            advance(); // x / b / o
            long double v = 0;
            for (;;) {
                const char c = peek();
                if (c == '_' && dv(peekNext()) >= 0) { advance(); continue; }
                const int d = dv(c);
                if (d < 0) break;
                v = v * base + d; advance();
            }
            char buf[64]; std::snprintf(buf, sizeof buf, "%.0Lf", v);
            push(buf, static_cast<double>(v));
            return;
        }
    }
    // فواصل الأرقام: 1_000_000 (يُشترط رقم بعد _)
    while (isdigit((unsigned char)peek()) || (peek() == '_' && isdigit((unsigned char)peekNext()))) advance();
    if (peek() == '.' && isdigit((unsigned char)peekNext())) {
        advance();
        while (isdigit((unsigned char)peek()) || (peek() == '_' && isdigit((unsigned char)peekNext()))) advance();
    }
    // الصيغة العلمية: 1e18 · 2.5E-3 · 4e+2 — تُستهلك فقط إن تبعها رقم فعلاً (فلا تتأثر الأسماء بعد الأرقام)
    bool hasExp = false;
    if (peek() == 'e' || peek() == 'E') {
        size_t save = current;
        advance();
        if (peek() == '+' || peek() == '-') advance();
        if (isdigit((unsigned char)peek())) { while (isdigit((unsigned char)peek())) advance(); hasExp = true; }
        else current = save;
    }
    std::string text;
    for (size_t i = start; i < current; ++i) if (src[i] != '_') text += src[i];
    // لواحق المقدار: 5k = 5000 · 2.5M · 3B (مليار) · 1T (تريليون) — فقط إن لم يتبعها حرف/رقم/_ (فلا تتأثر الأسماء)
    if (!hasExp) {
        const char s = peek();
        const int ex = s == 'k' || s == 'K' ? 3 : (s == 'M' ? 6 : (s == 'B' ? 9 : (s == 'T' ? 12 : 0)));
        if (ex) {
            const char nx = peekNext();
            if (!(isalnum((unsigned char)nx) || nx == '_')) {
                advance();
                text += "e" + std::to_string(ex);
            }
        }
    }
    push(text, std::stod(text));
}

void Lexer::scanIdentifier() {
    while (isalnum((unsigned char)peek()) || peek() == '_') advance();
    std::string text = src.substr(start, current - start);
    auto it = keywords.find(text);
    if (it != keywords.end()) {
        addToken(it->second, text);
    } else {
        addToken(TokenType::IDENT, text);
    }
}

// عائلة `#` — كل مفهوم/متغيّر/دالة جديدة تبدأ بعلامة `#` (مثل #sed #do #done #swap #ban ...).
// `#` وحدها لم تكن صالحة سابقاً (كانت خطأ E0011)، فلا تعارض مع أي كود موجود.
//   - #for / #while / #return  -> نفس توكنات for / while / return حرفياً (مرادفات كاملة).
//   - #in / #to                 -> تُقرأ كالكلمتين السياقيتين in / to (IDENT بنصّ in / to).
//   - أي #name آخر              -> IDENT يحتفظ بعلامة # في نصّه ("#sed", "#do", "#ban", "#x1" ...)،
//                                 فيمكن استعماله اسم دالة أصلية أو كلمة سياقية في المحلل النحوي
//                                 أو اسم متغيّر عادي (let #total = 0;).
void Lexer::scanHashWord() {
    // `#[ ... ]` = مجموعة Set حرفية (docs/shorthand.md): تُفكَّك إلى Set([ ... ]) فتعمل كل مزايا القوائم الحرفية
    // (فاصلة اختيارية، تداخل) و`Set(...)` نفسها. `#` متبوعة مباشرة بـ `[` كانت خطأ E0011، فلا تعارض.
    if (peek() == '[') {
        advance(); // '['
        pushToken(TokenType::IDENT, "Set", line, columnOf(start), columnOf(start) + 1);
        pushToken(TokenType::LPAREN, "(", line, columnOf(start), columnOf(start) + 1);
        pushToken(TokenType::LBRACKET, "[", line, columnOf(start) + 1, columnOf(current));
        brkStack.push_back('S');
        return;
    }
    // `msg#` = رسالة مستوى debug (docs/message.md): `#` ملاصقة لمعرّف `msg` وبعدها فراغ/نص → يصبح المعرّف "msg#"
    // ويتعرّف عليه المحلل. كانت `#` هنا خطأ E0011، فلا تعارض مع أي كود صالح.
    if (!(isalpha((unsigned char)peek()) || peek() == '_') && !tokens.empty() &&
        tokens.back().type == TokenType::IDENT && tokens.back().lexeme == "msg" &&
        tokens.back().line == line && tokens.back().endCol == columnOf(start)) {
        tokens.back().lexeme = "msg#";
        tokens.back().endCol = columnOf(start) + 1;
        return;
    }
    if (!(isalpha((unsigned char)peek()) || peek() == '_')) {
        diag::Diagnostic d(diag::Code::E0011_UnexpectedToken, "unexpected character `#`",
                            diag::SourceLocation::point(file, line, columnOf(start)));
        d.withReason("`#` must be followed directly by a name, e.g. `#sed`, `#do`, `#swap`")
         .withHint("write the name right after `#` with no space");
        throw RinError(std::move(d));
    }
    while (isalnum((unsigned char)peek()) || peek() == '_') advance();
    std::string text = src.substr(start, current - start); // يشمل '#'
    const std::string word = text.substr(1);
    if (word == "for")        { addToken(TokenType::FOR, text); return; }
    if (word == "while")      { addToken(TokenType::WHILE, text); return; }
    if (word == "return")     { addToken(TokenType::RETURN, text); return; }
    if (word == "in") { addToken(TokenType::IDENT, word); return; } // #to يبقى "#to" (دالة أصلية + كلمة المدى في for ... in)
    addToken(TokenType::IDENT, text);
}

// هل ينتهي التوكن السابق بقيمة (فيكون `?` التالية معامل شرط ثلاثي/افتراضي لا بداية تعبير)؟
bool Lexer::prevEndsValue() const {
    if (tokens.empty()) return false;
    switch (tokens.back().type) {
        case TokenType::IDENT: case TokenType::NUMBER: case TokenType::STRING:
        case TokenType::RPAREN: case TokenType::RBRACKET:
        case TokenType::TRUE: case TokenType::FALSE: case TokenType::NIL:
            return true;
        default: return false;
    }
}

void Lexer::scanToken() {
    char c = advance();
    switch (c) {
        case '(': addToken(TokenType::LPAREN); break;
        case ')': addToken(TokenType::RPAREN); break;
        // توجيه `{{%s-t%}}` : يرسم صورة بطاقة للحاوية ثم يطبعها فوراً (docs/container_image.md).
        //   {{%s-t%}}                    الحاوية المفتوحة حالياً          {{%s-t users%}}   حاوية بالاسم (معرّف أو "نص")
        //   {{%s-t users cols=60 save="u.png"%}}  خيارات (key=قيمة رقم/نص/true/false) — تُمرَّر كخريطة خيارات
        // يُختزل إلى `printContainer(name?, {opts});` بتوكنات عادية. لا تعارض: `{{%` لم تكن تركيباً صالحاً.
        case '{':
            // توجيه `{{"[, ]"}}` : يضبط شكل طباعة القوائم (فتح، فاصل، إغلاق) ≡ `listFormat("[, ]");` (docs/arrows.md).
            if (peek() == '{' && peekNext() == '"') {
                size_t endPos = src.find("\"}}", current + 2);
                size_t nl = src.find('\n', current);
                if (endPos != std::string::npos && (nl == std::string::npos || endPos < nl)) {
                    const int ln = line, c0 = columnOf(start), c1 = columnOf(endPos + 3);
                    std::string body = src.substr(current + 2, endPos - (current + 2));
                    current = endPos + 3;
                    pushToken(TokenType::IDENT, "listFormat", ln, c0, c1); pushToken(TokenType::LPAREN, "(", ln, c0, c1);
                    pushToken(TokenType::STRING, body, ln, c0, c1); pushToken(TokenType::RPAREN, ")", ln, c0, c1);
                    pushToken(TokenType::SEMICOLON, ";", ln, c0, c1);
                    break;
                }
            }
            if (peek() == '{' && peekNext() == '%' && src.compare(current + 2, 3, "s-t") == 0) {
                size_t endPos = src.find("%}}", current + 5);
                size_t nl = src.find('\n', current);
                if (endPos != std::string::npos && (nl == std::string::npos || endPos < nl)) {
                    const int ln = line, c0 = columnOf(start), c1 = columnOf(endPos + 3);
                    std::string body = src.substr(current + 5, endPos - (current + 5));
                    current = endPos + 3;
                    auto P = [&](TokenType t, const std::string& lx) { pushToken(t, lx, ln, c0, c1); };
                    P(TokenType::IDENT, "printContainer"); P(TokenType::LPAREN, "(");
                    // رموز الجسم مفصولة بمسافات (نص بين "..." قد يحوي مسافات)
                    std::vector<std::string> parts; size_t i = 0;
                    while (i < body.size()) {
                        while (i < body.size() && (body[i] == ' ' || body[i] == '\t')) ++i;
                        if (i >= body.size()) break;
                        size_t j = i; bool q = false;
                        while (j < body.size() && (q || (body[j] != ' ' && body[j] != '\t'))) { if (body[j] == '"') q = !q; ++j; }
                        parts.push_back(body.substr(i, j - i)); i = j;
                    }
                    bool first = true, openedMap = false;
                    auto comma = [&]() { if (!first) P(TokenType::COMMA, ","); first = false; };
                    auto emitVal = [&](const std::string& v) {
                        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') P(TokenType::STRING, v.substr(1, v.size() - 2));
                        else if (v == "true") P(TokenType::TRUE, "true");
                        else if (v == "false") P(TokenType::FALSE, "false");
                        else if (!v.empty() && (std::isdigit(static_cast<unsigned char>(v[0])) || v[0] == '-' || v[0] == '.')) { P(TokenType::NUMBER, v); tokens.back().number = std::atof(v.c_str()); }
                        else P(TokenType::STRING, v);
                    };
                    for (auto& part : parts) {
                        size_t eq = part.find('=');
                        if (eq == std::string::npos) {                       // اسم الحاوية
                            if (openedMap) continue;
                            comma(); emitVal(part.size() >= 2 && part.front() == '"' ? part : "\"" + part + "\"");
                        } else {                                             // key=value
                            if (!openedMap) { comma(); P(TokenType::LBRACE, "{"); openedMap = true; first = true; }
                            comma(); P(TokenType::IDENT, part.substr(0, eq)); P(TokenType::COLON, ":"); emitVal(part.substr(eq + 1));
                        }
                    }
                    if (openedMap) P(TokenType::RBRACE, "}");
                    P(TokenType::RPAREN, ")"); P(TokenType::SEMICOLON, ";");
                    break;
                }
            }
            addToken(TokenType::LBRACE);
            break;
        case '}': addToken(TokenType::RBRACE); break;
        case '[': addToken(TokenType::LBRACKET); brkStack.push_back('L'); break;
        case ']':
            addToken(TokenType::RBRACKET);
            if (!brkStack.empty()) {
                char k = brkStack.back(); brkStack.pop_back();
                if (k == 'S') pushToken(TokenType::RPAREN, ")", line, columnOf(current) - 1, columnOf(current));
            }
            break;
        case ':': addToken(TokenType::COLON); break;
        case ',': addToken(TokenType::COMMA); break;
        case ';': addToken(TokenType::SEMICOLON); break;
        case '+': addToken(TokenType::PLUS); break;
        case '-': addToken(TokenType::MINUS); break;
        case '*': addToken(TokenType::STAR); break;
        case '%': addToken(TokenType::PERCENT); break;
        case '#': scanHashWord(); break;
        // عائلة الرموز المختصرة (docs/shorthand.md): `$` = مرادف حرفي كامل لـ print/show (نفس TokenType::PRINT)،
        // فيرث كل صيغه: `$ x, y sep="-";` · `$.log.info(..)` · `$.image(..)` · `$ x if=cond;`.
        // `$` وحدها كانت خطأ E0011 خارج النصوص (و`${...}` داخل القوالب تُعالَج في scanString/scanTemplate قبل الوصول هنا)،
        // فلا تعارض مع أي كود موجود.
        case '$': addToken(TokenType::PRINT); break;
        // `^` = مرادف return · `&` = مرادف let (docs/shorthand.md). كلاهما كان خطأ E0011 خارج النصوص — لا تعارض.
        case '^': addToken(TokenType::RETURN); break;
        case '&':
            if (match('&')) addToken(TokenType::AND);   // `&&` = and (كانت LET LET بلا معنى)
            else addToken(TokenType::LET);
            break;
        case '@': addToken(TokenType::AT); break;
        case '.': addToken(TokenType::DOT); break;
        // `?!` = مرادف input (إدخال المستخدم): `let n = ?!("اسمك؟ ");` ≡ `input("اسمك؟ ")` — يمرّ كاستدعاء دالة عادي
        // فيرث كل توقيعاته (prompt, validator, target, key). لا يُفسَّر كذلك إلا حيث لا يمكن أن يكون الشرط الثلاثي
        // `cond ?!x : y` (أي عندما لا يسبقه توكن ينتهي بقيمة)، فلا يتغيّر أي كود موجود.
        case '?':
            if (peek() == '!' && !prevEndsValue()) { advance(); addToken(TokenType::IDENT, "input"); break; }
            addToken(TokenType::QUESTION);
            break;
        case '|':
            if (match('>')) {
                addToken(TokenType::PIPE);
            } else if (match('|')) {
                addToken(TokenType::OR);   // `||` = or (كان E0011)
            } else {
                diag::Diagnostic d(diag::Code::E0011_UnexpectedToken, "unexpected character `|`",
                                    diag::SourceLocation::point(file, line, columnOf(start)));
                d.withReason("a lone `|` is not a valid operator in Rin")
                 .withHint("did you mean the pipe operator `|>` ?");
                throw RinError(std::move(d));
            }
            break;
        case '/':
            if (match('/')) {
                while (peek() != '\n' && !isAtEnd()) advance();
            } else if (match('=')) {
                addToken(TokenType::BANG_EQUAL); // `/=` مرادف `!=` (لا يوجد إسناد مركّب في Rin)
            } else {
                addToken(TokenType::SLASH);
            }
            break;
        case '=':
            if (match('=')) {
                if (peek() == '>') { advance(); addToken(TokenType::ARROW_R); break; } // `==>`  (كانت `== >` خطأ بناء)
                addToken(TokenType::EQUAL_EQUAL);
            } else if (peek() == '[' && positiveKeyLen() > 0) {
                for (size_t k = positiveKeyLen(); k > 0; --k) advance();
                addToken(TokenType::POSITIVE);   // =[×]=  (مفتاح سهل: =[x]= =[X]= =[*]=)
            } else if (peek() == ':' && peekNext() == ':' && (current + 2 < src.size() && src[current + 2] == '=')) {
                advance(); advance(); advance();
                addToken(TokenType::SAME_SHAPE); // =::=  (نفس الشكل)
            } else if (peek() == '/' && peekNext() == '=') {
                advance(); advance();
                addToken(TokenType::NOT_SAME);   // =/=
            } else if (peek() == '/' && peekNext() != '/') {
                advance();
                addToken(TokenType::COPY_OF);    // =/   (لا يلتقط `=//` تعليقاً)
            } else {
                addToken(TokenType::EQUAL);
            }
            break;
        case '!':
            // `!?` = مرادف throw: `!? "خطأ";` · `!? err when (c);` — `!` متبوعة مباشرة بـ `?` لم تكن صالحة أصلاً
            // (`?` لا تبدأ تعبيراً)، فلا تعارض مع أي كود موجود. تُنتج نفس توكن throw السياقي (IDENT "throw").
            if (peek() == '?') { advance(); addToken(TokenType::IDENT, "throw"); break; }
            addToken(match('=') ? TokenType::BANG_EQUAL : TokenType::BANG);
            break;
        case '<':
            // `<=>` تبديل · `<==` مرادف حرفي لـ `=` (إسناد من اليمين إلى اليسار). كلاهما كان خطأ بناء (`<= =` / `<= >`) فلا تعارض.
            // `<!=g=?>` = المقارنة الشاملة الثلاثية (-1/0/1): تسلسل حرفي من 7 محارف لم يكن صالحاً أصلاً (`<` ثم `!=` ثم معرّف `g`) فلا تعارض.
            if (src.compare(start, 7, "<!=g=?>") == 0) { for (int k = 0; k < 6; ++k) advance(); addToken(TokenType::COMPARE3, "<!=g=?>"); break; }
            if (peek() == '=' && peekNext() == '>') { advance(); advance(); addToken(TokenType::SWAP); break; }
            if (peek() == '=' && peekNext() == '=') { advance(); advance(); addToken(TokenType::EQUAL, "<=="); break; }
            addToken(match('=') ? TokenType::LESS_EQUAL : TokenType::LESS);
            break;
        case '>':
            addToken(match('=') ? TokenType::GREATER_EQUAL : TokenType::GREATER);
            break;
        case ' ':
        case '\r':
        case '\t':
            break;
        case '\n':
            line++;
            lineStartOffset = current;
            break;
        case '"':
            scanString();
            break;
        case '`':
            scanTemplate();
            break;
        default:
            if (isdigit((unsigned char)c)) {
                scanNumber();
            } else if (isalpha((unsigned char)c) || c == '_') {
                scanIdentifier();
            } else {
                diag::Diagnostic d(diag::Code::E0011_UnexpectedToken,
                                    std::string("unexpected character `") + c + "`",
                                    diag::SourceLocation::point(file, line, columnOf(start)));
                d.withReason("this character does not start any valid token in Rin");
                throw RinError(std::move(d));
            }
    }
}

std::vector<Token> Lexer::scanTokens() {
    while (!isAtEnd()) {
        start = current;
        scanToken();
    }
    Token eof;
    eof.type = TokenType::END_OF_FILE;
    eof.line = line;
    eof.col = columnOf(current);
    eof.endCol = eof.col + 1;
    tokens.push_back(eof);
    return tokens;
}

} // namespace rin
