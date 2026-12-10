// ============================================================================
//  rin_preproc.h — «المعالج المسبق» للغة Rin (RinPP)
// ============================================================================
//  مرحلة نصّ→نصّ تعمل قبل التحليل اللغوي (Lexer). ترويسة واحدة (header-only) بلا أي اعتماد على
//  بقية المحرّك، فيستعملها المفسّر (CLI/RinStudio) و rinc بنفس الدلالات حرفياً.
//
//  التوجيهات تبدأ بـ `RIN___` في أول السطر (يسبقها فراغ اختياري) ثم اسم التوجيه مباشرة (RIN___define ...).
//  لا تعارض مع Rin: `#` عائلة كلمات #do/#done/#sed...، و`RIN___` بادئة محجوزة لا يستعملها كود عادي.
//
//      RIN___define NAME            RIN___define NAME قيمة            RIN___define SQR(x) ((x) * (x))
//      RIN___undef NAME
//      RIN___ifdef NAME   RIN___ifndef NAME   RIN___if EXPR   RIN___elif EXPR   RIN___else   RIN___endif
//      RIN___include "ملف.rin"       RIN___include <اسم>   (يبحث في مجلدات -I)
//      RIN___pragma once            RIN___error نص          RIN___warning نص
//
//  EXPR: أعداد، نصوص "..."، defined(X)، ! && || == != < <= > >= + - * / % ( )، true/false؛
//        الماكروات تُوسَّع أولاً؛ المعرَّف غير المعرَّف = 0.
//  ماكروات مدمجة: __LINE__  __FILE__  __OS__  __RIN_PP__  __CONTAINER__  __CONTAINER_KIND__  __CONTAINER_DEPTH__
//  حاويات (انظر docs/PREPROCESSOR.md): RIN___container T(p) ... RIN___endcontainer ثم RIN___make T(args) as Name [kind=K] أو RIN___with T(args)
//  أقواس الاستدعاء: RIN___define F(a, b) | F[a, b] | F{a, b} (يُستدعى بالقوس نفسه)؛ معاملات مفصولة بـ `;` ← استدعاء بـ `;`: MAX2(a; b)
//  تطوير المكتبات: RIN___repeat V in 1..N | a, b, c ... RIN___endrepeat (توليد متكرّر، مع __INDEX__) · RIN___forge name x.y.z [وصف] (بيانات مكتبة libforge)
//                  · RIN___assert EXPR[, "رسالة"] · __COUNTER__ · __TARGET__ ("host" افتراضي؛ libforge يضبطها "bytecode")
//  اختصارات التوجيهات: def un ifd ifn ei el fi inc ct endct mk wi err warn once ؛ ولك: RIN___alias SHORT DIRECTIVE / RIN___unalias SHORT
//
//  الضمانات:
//   • أرقام الأسطر محفوظة: كل توجيه/منطقة متجاوَزة تُستبدل بأسطر فارغة بالعدد نفسه، واستدعاء ماكرو
//     متعدد الأسطر يُتبَع بأسطر فارغة. لذلك تبقى رسائل الأخطاء (سطر N) صحيحة لملفك الرئيسي.
//   • RIN___include يُسطَّح في سطر التوجيه نفسه (تُحذف تعليقات الملف المضمَّن وتتحوّل أسطره إلى مسافات) فلا
//     يزحزح أرقام أسطر الملف الرئيسي؛ الأخطاء داخل الملف المضمَّن تُنسب لسطر RIN___include.
//     (إن احتوى الملف المضمَّن نصاً متعدد الأسطر يُحفَظ كما هو مع تحذير بالإزاحة.)
//   • لا توسيع داخل النصوص ولا نصّ القوالب ولا التعليقات ولا بعد `#` أو `.` (فـ `#done` و `obj.NAME` لا تُمَسّ)،
//     لكن التعابير داخل `${ ... }` شيفرة عادية فتُوسَّع.
//   • الدالّية: الوسائط تُوسَّع ثم تُستبدل نصياً (استعمل الأقواس في الجسم كما في C)؛ آخر معامل `...` يُلتقط في __VA_ARGS__.
//     بدائل اللصق/stringify: `__CAT(a, b)` تلصق نصَّي a و b ثم توسّع الناتج، و`__STR(x)` تعيد نص x بين علامتي اقتباس.
// ============================================================================
#pragma once
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace rin::pp {

struct Message {
    bool isError = true;
    std::string file;
    int line = 0;
    std::string text;
};

struct Options {
    std::map<std::string, std::string> defines;      // -D NAME[=قيمة]  (بلا قيمة = "1")
    std::vector<std::string> undefs;                 // -U NAME
    std::vector<std::string> includeDirs;            // -I dir
    std::function<bool(const std::string&, std::string&)> readFile; // اختياري (الافتراضي: ifstream)
    int maxIncludeDepth = 64;
};

struct Result {
    bool ok = true;
    std::string text;
    std::vector<Message> messages;
    std::vector<std::string> includes;               // الملفات المضمَّنة فعلياً بالترتيب
    std::map<std::string, std::string> forge;        // بيانات RIN___forge: name · version · description (فارغة إن لم تُستعمل)
};

// فحص رخيص: هل في المصدر سطر توجيه `RIN___`؟ (يتجاهل ما داخل النصوص المتعددة الأسطر تقريبياً — الفحص الدقيق في process)
inline bool needsPreprocess(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        size_t j = i;
        while (j < s.size() && (s[j] == ' ' || s[j] == '\t' || s[j] == '\r')) j++;
        if (s.compare(j, 6, "RIN___") == 0) return true;
        size_t nl = s.find('\n', j);
        if (nl == std::string::npos) break;
        i = nl + 1;
    }
    return false;
}


// ---- ملف ماكرو `.rinm` (docs/FILE_EXTENSIONS.md) ----
// امتداد لغوي لملفات «ماكروات فقط»: توجيهات RIN___ وتعليقات وأسطر فارغة، بلا أي شيفرة Rin.
// يُضمَّن بـ `RIN___include "x.rinm"`؛ وعند تضمينه يفحصه المعالج بهذه الدالة (وتفحصه `rin check x.rinm`).
// يعيد قائمة (سطر، رسالة) لكل مخالفة؛ فارغة = الملف سليم.
inline std::vector<std::pair<int, std::string>> macroFileProblems(const std::string& text) {
    static const char* const allowed[] = {"define", "undef", "if", "ifdef", "ifndef", "elif", "else", "endif", "include",
                                          "pragma", "error", "warning", "assert", "container", "endcontainer", "alias", "unalias",
                                          "def", "un", "ifd", "ifn", "ei", "el", "fi", "inc", "ct", "endct", "err", "warn"};
    std::vector<std::pair<int, std::string>> out;
    bool inContainer = false, continued = false;
    int line = 0;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        std::string ln = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? text.size() + 1 : nl + 1;
        ++line;
        size_t a = 0, b = ln.size();
        while (a < b && (ln[a] == ' ' || ln[a] == '\t' || ln[a] == '\r')) a++;
        while (b > a && (ln[b - 1] == ' ' || ln[b - 1] == '\t' || ln[b - 1] == '\r')) b--;
        std::string t = ln.substr(a, b - a);
        const bool wasContinued = continued;
        continued = !t.empty() && t.back() == '\\';
        if (t.empty() || wasContinued) continue;
        if (t.compare(0, 6, "RIN___") == 0) {
            size_t e = 6;
            while (e < t.size() && (std::isalnum((unsigned char)t[e]) || t[e] == '_')) e++;
            std::string d = t.substr(6, e - 6);
            if (d == "endcontainer" || d == "endct") { inContainer = false; continue; }
            if (inContainer) continue;
            if (d == "container" || d == "ct") { inContainer = true; continue; }
            bool ok = false;
            for (const char* x : allowed) if (d == x) { ok = true; break; }
            if (!ok) out.push_back({line, "directive `RIN___" + d + "` generates code and is not allowed in a .rinm macro file"});
            continue;
        }
        if (inContainer) continue;                       // جسم قالب RIN___container: نص خام
        if (t.compare(0, 2, "//") == 0) continue;         // تعليق
        out.push_back({line, "Rin code outside a RIN___ directive: a .rinm file may contain only macro directives and comments"});
    }
    if (inContainer) out.push_back({line, "RIN___container without RIN___endcontainer"});
    return out;
}

namespace detail {

inline bool idStart(unsigned char c) { return std::isalpha(c) || c == '_' || c >= 0x80; }
inline bool idChar(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

struct Macro {
    bool fn = false, variadic = false;   // variadic: آخر معامل `...` يُلتقط في __VA_ARGS__
    std::vector<std::string> params;
    std::string body;
    char open = '(';                     // قوس الاستدعاء كما عُرِّف: ( ) أو [ ] أو { }
    char sep = ',';                      // فاصل الوسائط: ',' (الافتراضي) أو ';' إن كُتبت المعاملات مفصولة بـ ;
};

struct Val {
    bool isStr = false;
    double n = 0;
    std::string s;
    bool truthy() const { return isStr ? !s.empty() : n != 0; }
};

class Processor {
public:
    explicit Processor(const Options& o) : opt(o) {
        macros["__RIN_PP__"] = {false, false, {}, "1"};
        macros["__TARGET__"] = {false, false, {}, "\"host\""};
#if defined(__ANDROID__)
        macros["__OS__"] = {false, false, {}, "\"android\""};
#elif defined(__EMSCRIPTEN__)
        macros["__OS__"] = {false, false, {}, "\"wasm\""};
#elif defined(_WIN32)
        macros["__OS__"] = {false, false, {}, "\"windows\""};
#elif defined(__APPLE__)
        macros["__OS__"] = {false, false, {}, "\"macos\""};
#else
        macros["__OS__"] = {false, false, {}, "\"linux\""};
#endif
        for (auto& d : o.defines) macros[d.first] = {false, false, {}, d.second.empty() ? "1" : d.second};
        for (auto& u : o.undefs) macros.erase(u);
    }

    Result run(const std::string& src, const std::string& name) {
        Result r;
        std::string out = file(src, name, 0);
        r.ok = !failed;
        r.text = std::move(out);
        r.messages = std::move(msgs);
        r.includes = std::move(included);
        r.forge = forgeMeta;
        return r;
    }

private:
    const Options& opt;
    std::unordered_map<std::string, Macro> macros;
    std::unordered_map<std::string, Macro> templates;   // قوالب RIN___container (جسم + معاملات)
    std::vector<std::pair<std::string, std::string>> cstack;   // حاويات @container=Name المفتوحة (اسم، نوع)
    std::vector<Message> msgs;
    std::vector<std::string> included;
    std::set<std::string> once;
    std::vector<std::string> stack;
    bool failed = false;
    std::string curFile;
    std::map<std::string, std::string> forgeMeta;
    long counter = 0;        // __COUNTER__
    long budget = 4000000;   // سقف حجم التوسيع (يمنع الانفجار)

    void err(int line, const std::string& t) { failed = true; msgs.push_back({true, curFile, line, t}); }
    void warn(int line, const std::string& t) { msgs.push_back({false, curFile, line, t}); }

    static std::string trim(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
        while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
        return s.substr(a, b - a);
    }
    static std::string quote(const std::string& s) {
        std::string o = "\"";
        for (char c : s) { if (c == '\\' || c == '"') o += '\\'; o += c; }
        return o + "\"";
    }
    static std::string dirOf(const std::string& p) {
        size_t k = p.find_last_of("/\\");
        return k == std::string::npos ? std::string() : p.substr(0, k + 1);
    }
    static std::string canon(const std::string& p) {
        // تطبيع خفيف: إزالة ./ و a/../
        std::vector<std::string> parts; std::string cur; bool abs = !p.empty() && p[0] == '/';
        for (size_t i = 0; i <= p.size(); i++) {
            if (i == p.size() || p[i] == '/' || p[i] == '\\') {
                if (cur == "..") { if (!parts.empty() && parts.back() != "..") parts.pop_back(); else if (!abs) parts.push_back(cur); }
                else if (!cur.empty() && cur != ".") parts.push_back(cur);
                cur.clear();
            } else cur += p[i];
        }
        std::string o = abs ? "/" : "";
        for (size_t i = 0; i < parts.size(); i++) { if (i) o += '/'; o += parts[i]; }
        return o;
    }
    bool readAny(const std::string& path, std::string& out) {
        if (opt.readFile) return opt.readFile(path, out);
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        std::ostringstream ss; ss << f.rdbuf(); out = ss.str(); return true;
    }

    // ---- تخطّي النصوص/التعليقات داخل سلسلة (للتوسيع النصي) ----
    static size_t skipString(const std::string& s, size_t i) { // s[i] = " أو `
        const char q = s[i++];
        while (i < s.size() && s[i] != q) { if (s[i] == '\\' && i + 1 < s.size()) i++; i++; }
        return i < s.size() ? i + 1 : i;
    }

    static std::string collapseNewlines(const std::string& a) {
        std::string o;
        for (size_t i = 0; i < a.size();) {
            if (a[i] == '"' || a[i] == '`') { size_t e = skipString(a, i); o.append(a, i, e - i); i = e; continue; }
            if (a[i] == '\n') o += ' '; else if (a[i] != '\r') o += a[i];
            i++;
        }
        return o;
    }

    // ---- اختصارات التوجيهات ----
    // مدمجة: def un ifd ifn ei el fi inc ct endct mk wi err warn once ؛ ومعرَّفة من المستخدم: RIN___alias SHORT FULL
    std::map<std::string, std::string> dirAlias;
    static bool isCanonicalDirective(const std::string& d) {
        static const char* const k[] = {"define", "undef", "if", "ifdef", "ifndef", "elif", "else", "endif", "include", "pragma",
                                        "error", "warning", "container", "endcontainer", "make", "with", "alias", "unalias",
                                        "repeat", "endrepeat", "forge", "assert"};
        for (const char* x : k) if (d == x) return true;
        return false;
    }
    static const char* builtinAlias(const std::string& d) {
        static const char* const t[][2] = {{"def", "define"}, {"un", "undef"}, {"ifd", "ifdef"}, {"ifn", "ifndef"}, {"ei", "elif"}, {"el", "else"},
                                           {"fi", "endif"}, {"inc", "include"}, {"ct", "container"}, {"endct", "endcontainer"}, {"mk", "make"},
                                           {"wi", "with"}, {"err", "error"}, {"warn", "warning"},
                                           {"rep", "repeat"}, {"endrep", "endrepeat"}};
        for (auto& e : t) if (d == e[0]) return e[1];
        return nullptr;
    }
    std::string canonDirective(const std::string& d) const {
        if (const char* b = builtinAlias(d)) return b;
        auto it = dirAlias.find(d);
        return it == dirAlias.end() ? d : it->second;
    }

    static char closerOf(char o) { return o == '(' ? ')' : o == '[' ? ']' : '}'; }
    static bool isOpen(char c) { return c == '(' || c == '[' || c == '{'; }
    static bool isClose(char c) { return c == ')' || c == ']' || c == '}'; }

    // يقرأ قائمة وسائط ماكرو: s[k..] تبدأ بمسافات اختيارية ثم قوس فتح.
    //  want: القوس المطلوب ( '(' '[' '{' ) أو 0 = أي منها؛ sep: فاصل الوسائط (',' أو ';').
    //  الأقواس المتداخلة من الأنواع الثلاثة تُحمي الفواصل بداخلها، ويجب أن تتطابق (خلط ")" و"]" و"}" خطأ).
    //  يعيد false إن لم يوجد القوس المطلوب (اسم بلا استدعاء) أو الأقواس غير مغلقة/غير متطابقة (خطأ).
    bool parseArgs(const std::string& s, size_t& k, int line, const std::string& name, std::vector<std::string>& args, int& nls,
                   char want = 0, char sep = ',') {
        nls = 0;
        while (k < s.size() && (s[k] == ' ' || s[k] == '\t' || s[k] == '\n' || s[k] == '\r')) { if (s[k] == '\n') nls++; k++; }
        if (k >= s.size() || !isOpen(s[k]) || (want && s[k] != want)) return false;
        const char open0 = s[k];
        k++;
        std::string cur; std::vector<char> st; bool closed = false;
        while (k < s.size()) {
            char c = s[k];
            if (c == '"' || c == '`') { size_t e = skipString(s, k); for (size_t q = k; q < e; q++) if (s[q] == '\n') nls++; cur += s.substr(k, e - k); k = e; continue; }
            if (c == '\n') nls++;
            if (isOpen(c)) st.push_back(closerOf(c));
            else if (isClose(c)) {
                if (st.empty()) {
                    if (c == closerOf(open0)) { closed = true; k++; break; }
                    err(line, std::string("mismatched `") + c + "` in argument list of macro `" + name + "` (expected `" + closerOf(open0) + "`)");
                    return false;
                }
                if (st.back() != c) { err(line, std::string("mismatched `") + c + "` in argument list of macro `" + name + "` (expected `" + st.back() + "`)"); return false; }
                st.pop_back();
            }
            if (c == sep && st.empty()) { args.push_back(cur); cur.clear(); k++; continue; }
            cur += c; k++;
        }
        if (!closed) { err(line, "unterminated argument list for macro `" + name + "`"); return false; }
        if (!(args.empty() && trim(cur).empty())) args.push_back(cur);
        return true;
    }

    // يحلّل قائمة معاملات (ماكرو/قالب): الفاصل ';' إن وُجد في القائمة وإلا ','. آخر معامل `...` = متغيّر الوسائط.
    bool parseParams(const std::string& pl, Macro& m, int line, const std::string& what) {
        m.sep = pl.find(';') != std::string::npos ? ';' : ',';
        std::string cur;
        for (size_t k = 0; k <= pl.size(); k++) {
            if (k == pl.size() || pl[k] == m.sep) {
                cur = trim(cur);
                if (cur == "...") { if (k != pl.size()) { err(line, "`...` must be the last " + what + " parameter"); return false; } m.variadic = true; m.params.push_back("__VA_ARGS__"); }
                else if (!cur.empty()) m.params.push_back(cur);
                else if (k < pl.size()) { err(line, "empty " + what + " parameter"); return false; }
                cur.clear();
            } else cur += pl[k];
        }
        return true;
    }

    // يطبّق ماكرو دالّياً على وسائط جاهزة (يتحقق من العدد، يوسّع الوسائط، يستبدل المعاملات، يعيد توسيع الناتج).
    bool applyMacro(const Macro& m, const std::string& name, std::vector<std::string> args, std::set<std::string>& hide, std::set<std::string>& h2, int line, std::string& out) {
        if (m.variadic) {
            const size_t fixed = m.params.size() - 1;   // آخر معامل هو "..."
            if (args.size() < fixed) { err(line, "macro `" + name + "` expects at least " + std::to_string(fixed) + " argument(s), got " + std::to_string(args.size())); return false; }
            std::string va;
            for (size_t q = fixed; q < args.size(); q++) { if (q > fixed) va += ", "; va += trim(args[q]); }
            args.resize(fixed); args.push_back(va);
        } else if (args.size() != m.params.size()) {
            err(line, "macro `" + name + "` expects " + std::to_string(m.params.size()) + " argument(s), got " + std::to_string(args.size()));
            return false;
        }
        for (auto& a : args) a = expandString(collapseNewlines(trim(a)), hide, line);   // الأسطر المستهلكة تُعاد كأسطر فارغة بعد الاستدعاء (nl)
        std::string body; const std::string& b = m.body;
        for (size_t p = 0; p < b.size();) {
            if (b[p] == '"' || b[p] == '`') { size_t e = skipString(b, p); body += b.substr(p, e - p); p = e; continue; }
            if (idStart((unsigned char)b[p])) {
                size_t q = p; while (q < b.size() && idChar((unsigned char)b[q])) q++;
                std::string w = b.substr(p, q - p); bool sub = false;
                for (size_t a = 0; a < m.params.size(); a++) if (m.params[a] == w) { body += args[a]; sub = true; break; }
                if (!sub) body += w;
                p = q; continue;
            }
            body += b[p++];
        }
        out = expandString(body, h2, line);
        return true;
    }

    // ---- توسيع ماكرو عند s[i] (بداية معرّف) ----
    // يعيد true إن وُسِّع: out = النص، i بعد الاستدعاء، nl = عدد الأسطر المستهلكة داخل الاستدعاء.
    bool tryExpand(const std::string& s, size_t& i, std::set<std::string>& hide, int line, std::string& out, int& nl) {
        size_t j = i;
        while (j < s.size() && idChar((unsigned char)s[j])) j++;
        const std::string name = s.substr(i, j - i);
        if (name == "__COUNTER__") { out = std::to_string(counter++); i = j; return true; }
        if (name == "__LINE__") { out = std::to_string(line); i = j; return true; }
        if (name == "__FILE__") { out = quote(curFile); i = j; return true; }
        if (name == "__CONTAINER__") { out = quote(cstack.empty() ? std::string() : cstack.back().first); i = j; return true; }
        if (name == "__CONTAINER_KIND__") { out = quote(cstack.empty() ? std::string() : cstack.back().second); i = j; return true; }
        if (name == "__CONTAINER_DEPTH__") { out = std::to_string(cstack.size()); i = j; return true; }
        if (name == "__STR" || name == "__CAT") {   // بدائل stringify (#) ولصق الرموز (RIN___) بلا صياغة خاصة
            size_t k = j; int nls0 = 0; std::vector<std::string> a;
            if (!parseArgs(s, k, line, name, a, nls0)) return false;
            if (name == "__STR") {
                if (a.size() != 1) { err(line, "__STR expects exactly 1 argument"); return false; }
                out = quote(collapseNewlines(trim(a[0])));
            } else {
                if (a.size() != 2) { err(line, "__CAT expects exactly 2 arguments"); return false; }
                out = expandString(trim(a[0]), hide, line) + expandString(trim(a[1]), hide, line);
                std::set<std::string> h3 = hide; out = expandString(out, h3, line);
            }
            i = k; nl = nls0; return true;
        }
        auto it = macros.find(name);
        if (it == macros.end() || hide.count(name)) return false;
        if ((budget -= 1) < 0) { err(line, "macro expansion limit exceeded"); return false; }
        const Macro m = it->second;
        std::set<std::string> h2 = hide; h2.insert(name);
        if (!m.fn) { out = expandString(m.body, h2, line); i = j; return true; }
        size_t k = j; int nls = 0;
        std::vector<std::string> args;
        if (!parseArgs(s, k, line, name, args, nls, m.open, m.sep)) return false;
        if (!applyMacro(m, name, args, hide, h2, line, out)) return false;
        i = k; nl = nls; return true;
    }

    std::string expandString(const std::string& s, std::set<std::string>& hide, int line) {
        std::string out; out.reserve(s.size());
        for (size_t i = 0; i < s.size();) {
            char c = s[i];
            if (c == '"' || c == '`') { size_t e = skipString(s, i); out += s.substr(i, e - i); i = e; continue; }
            if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') { out += s.substr(i); break; }
            if (c == '#' || c == '.') {
                out += c; i++;
                if (i < s.size() && idStart((unsigned char)s[i])) { size_t q = i; while (q < s.size() && idChar((unsigned char)s[q])) q++; out += s.substr(i, q - i); i = q; }
                continue;
            }
            if (std::isdigit((unsigned char)c)) {
                size_t q = i; while (q < s.size() && (idChar((unsigned char)s[q]) || (s[q] == '.' && q + 1 < s.size() && std::isdigit((unsigned char)s[q + 1])))) q++;
                out += s.substr(i, q - i); i = q; continue;
            }
            if (idStart((unsigned char)c)) {
                std::string ex; int nl = 0;
                if (tryExpand(s, i, hide, line, ex, nl)) { out += ex; out.append((size_t)nl, '\n'); continue; }
                size_t q = i; while (q < s.size() && idChar((unsigned char)s[q])) q++;
                out += s.substr(i, q - i); i = q; continue;
            }
            out += c; i++;
        }
        return out;
    }
    std::string expand(const std::string& s, int line) { std::set<std::string> h; return expandString(s, h, line); }

    // ---- تعبيرات RIN___if ----
    struct Tok { enum K { Num, Str, Op, End } k = End; double n = 0; std::string s; };
    std::vector<Tok> toks; size_t tp = 0; bool exprErr = false; std::string exprMsg;

    std::string resolveDefined(const std::string& t) {
        std::string o;
        for (size_t i = 0; i < t.size();) {
            if (idStart((unsigned char)t[i])) {
                size_t j = i; while (j < t.size() && idChar((unsigned char)t[j])) j++;
                std::string w = t.substr(i, j - i);
                if (w == "defined") {
                    size_t k = j; while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++;
                    bool par = k < t.size() && t[k] == '(';
                    if (par) { k++; while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++; }
                    size_t a = k; while (k < t.size() && idChar((unsigned char)t[k])) k++;
                    std::string id = t.substr(a, k - a);
                    if (par) { while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++; if (k < t.size() && t[k] == ')') k++; }
                    o += macros.count(id) ? "1" : "0"; i = k; continue;
                }
                o += w; i = j; continue;
            }
            o += t[i++];
        }
        return o;
    }
    void lex(const std::string& t) {
        toks.clear(); tp = 0; exprErr = false;
        for (size_t i = 0; i < t.size();) {
            char c = t[i];
            if (c == ' ' || c == '\t' || c == '\r') { i++; continue; }
            if (c == '/' && i + 1 < t.size() && t[i + 1] == '/') break;
            Tok k;
            if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < t.size() && std::isdigit((unsigned char)t[i + 1]))) {
                char* e = nullptr; k.n = std::strtod(t.c_str() + i, &e); k.k = Tok::Num; i = (size_t)(e - t.c_str());
            } else if (c == '"') {
                size_t e = skipString(t, i); k.k = Tok::Str;
                std::string raw = t.substr(i + 1, (e > i + 1 && t[e - 1] == '"') ? e - i - 2 : e - i - 1);
                for (size_t q = 0; q < raw.size(); q++) { if (raw[q] == '\\' && q + 1 < raw.size()) { q++; char x = raw[q]; k.s += x == 'n' ? '\n' : x == 't' ? '\t' : x; } else k.s += raw[q]; }
                i = e;
            } else if (idStart((unsigned char)c)) {
                size_t j = i; while (j < t.size() && idChar((unsigned char)t[j])) j++;
                std::string w = t.substr(i, j - i);
                k.k = Tok::Num; k.n = (w == "true") ? 1 : 0; i = j;   // معرّف متبقٍّ بعد التوسيع = غير معرَّف = 0
            } else {
                k.k = Tok::Op;
                static const char* two[] = {"&&", "||", "==", "!=", "<=", ">="};
                bool m2 = false;
                for (auto* o : two) if (t.compare(i, 2, o) == 0) { k.s = o; i += 2; m2 = true; break; }
                if (!m2) { k.s = std::string(1, c); i++; }
            }
            toks.push_back(k);
        }
        toks.push_back(Tok{});
    }
    Tok& cur() { return toks[tp]; }
    bool isOp(const char* o) { return cur().k == Tok::Op && cur().s == o; }
    Val primary() {
        Tok t = cur();
        if (t.k == Tok::Num) { tp++; Val v; v.n = t.n; return v; }
        if (t.k == Tok::Str) { tp++; Val v; v.isStr = true; v.s = t.s; return v; }
        if (isOp("(")) { tp++; Val v = binary(0); if (isOp(")")) tp++; else { exprErr = true; exprMsg = "missing ')'"; } return v; }
        if (isOp("!")) { tp++; Val x = primary(); Val v; v.n = x.truthy() ? 0 : 1; return v; }
        if (isOp("-")) { tp++; Val x = primary(); Val v; v.n = -x.n; return v; }
        if (isOp("+")) { tp++; return primary(); }
        exprErr = true; exprMsg = "unexpected token in expression"; tp++; return Val{};
    }
    static int prec(const std::string& o) {
        if (o == "||") return 1;
        if (o == "&&") return 2;
        if (o == "==" || o == "!=") return 3;
        if (o == "<" || o == "<=" || o == ">" || o == ">=") return 4;
        if (o == "+" || o == "-") return 5;
        if (o == "*" || o == "/" || o == "%") return 6;
        return 0;
    }
    Val binary(int minp) {
        Val l = primary();
        for (;;) {
            if (cur().k != Tok::Op) break;
            int p = prec(cur().s);
            if (p == 0 || p < minp) break;
            std::string op = cur().s; tp++;
            Val r = binary(p + 1);
            Val v;
            if (op == "&&") v.n = l.truthy() && r.truthy();
            else if (op == "||") v.n = l.truthy() || r.truthy();
            else if (l.isStr || r.isStr) {
                if (l.isStr && r.isStr) {
                    int c = l.s.compare(r.s);
                    if (op == "==") v.n = c == 0; else if (op == "!=") v.n = c != 0; else if (op == "<") v.n = c < 0;
                    else if (op == "<=") v.n = c <= 0; else if (op == ">") v.n = c > 0; else if (op == ">=") v.n = c >= 0;
                    else if (op == "+") { v.isStr = true; v.s = l.s + r.s; }
                    else { exprErr = true; exprMsg = "operator `" + op + "` on strings"; }
                } else { if (op == "==") v.n = 0; else if (op == "!=") v.n = 1; else { exprErr = true; exprMsg = "mixed string/number operands"; } }
            } else {
                double a = l.n, b = r.n;
                if (op == "==") v.n = a == b; else if (op == "!=") v.n = a != b; else if (op == "<") v.n = a < b;
                else if (op == "<=") v.n = a <= b; else if (op == ">") v.n = a > b; else if (op == ">=") v.n = a >= b;
                else if (op == "+") v.n = a + b; else if (op == "-") v.n = a - b; else if (op == "*") v.n = a * b;
                else if (op == "/") { if (b == 0) { exprErr = true; exprMsg = "division by zero"; } else v.n = a / b; }
                else if (op == "%") { if (b == 0) { exprErr = true; exprMsg = "division by zero"; } else v.n = std::fmod(a, b); }
            }
            l = v;
        }
        return l;
    }
    bool evalCond(const std::string& text, int line) {
        std::string t = expand(resolveDefined(text), line);
        lex(t);
        Val v = binary(0);
        if (!exprErr && cur().k != Tok::End) { exprErr = true; exprMsg = "trailing tokens in expression"; }
        if (exprErr) { err(line, "bad RIN___if expression: " + exprMsg); return false; }
        return v.truthy();
    }

    // ---- تسطيح نص مضمَّن في سطر واحد ----
    // يحذف تعليقات // ويحوّل الأسطر خارج النصوص إلى مسافات. يعيد عدد الأسطر التي بقيت (داخل نصوص متعددة الأسطر).
    static std::string flatten(const std::string& s, int& keptNewlines) {
        std::string o; keptNewlines = 0;
        std::vector<char> st; std::vector<int> depth;
        for (size_t i = 0; i < s.size();) {
            char c = s[i];
            bool code = st.empty() || st.back() == 'X';
            if (code && c == '/' && i + 1 < s.size() && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') i++; continue; }
            if (code && c == '"') { st.push_back('S'); depth.push_back(0); o += c; i++; continue; }
            if (code && c == '`') { st.push_back('T'); depth.push_back(0); o += c; i++; continue; }
            if (!st.empty() && st.back() == 'X') {
                if (c == '{') depth.back()++;
                else if (c == '}') { if (depth.back() == 0) { st.pop_back(); depth.pop_back(); } else depth.back()--; }
            } else if (!st.empty() && st.back() == 'S') {
                if (c == '\\' && i + 1 < s.size()) { o += c; o += s[i + 1]; if (s[i + 1] == '\n') keptNewlines++; i += 2; continue; }
                if (c == '"') { st.pop_back(); depth.pop_back(); }
            } else if (!st.empty() && st.back() == 'T') {
                if (c == '\\' && i + 1 < s.size()) { o += c; o += s[i + 1]; if (s[i + 1] == '\n') keptNewlines++; i += 2; continue; }
                if (c == '`') { st.pop_back(); depth.pop_back(); }
                else if (c == '$' && i + 1 < s.size() && s[i + 1] == '{') { st.push_back('X'); depth.push_back(0); o += "${"; i += 2; continue; }
            }
            if (c == '\n') {
                if (st.empty() || st.back() == 'X') { o += ' '; i++; continue; }
                keptNewlines++;
            }
            if (c == '\r' && (st.empty() || st.back() == 'X')) { i++; continue; }
            o += c; i++;
        }
        return o;
    }

    struct Cond { bool parentActive; bool active; bool taken; bool sawElse; int line; };

    std::string file(const std::string& src, const std::string& name, int depth) {
        const std::string savedFile = curFile;
        curFile = name;
        std::string out; out.reserve(src.size());
        std::vector<Cond> conds;
        auto active = [&] { return conds.empty() || conds.back().active; };
        std::vector<char> st; std::vector<int> sdepth;   // 'S' "..." · 'T' `...` · 'X' ${...}
        int line = 1; bool lineStart = true;
        const size_t n = src.size();
        for (size_t i = 0; i < n;) {
            char c = src[i];
            if (lineStart && st.empty()) {
                size_t j = i; while (j < n && (src[j] == ' ' || src[j] == '\t' || src[j] == '\r')) j++;
                if (src.compare(j, 6, "RIN___") == 0) {
                    // سطر توجيه (مع دعم متابعة السطر بـ \ في آخره)
                    std::string text; int consumed = 1; size_t k = j + 6;
                    while (k < n) {
                        if (src[k] == '\n') break;
                        if (src[k] == '\\' && k + 1 < n && (src[k + 1] == '\n' || (src[k + 1] == '\r' && k + 2 < n && src[k + 2] == '\n'))) {
                            k += (src[k + 1] == '\r') ? 3 : 2; consumed++; text += ' '; continue;
                        }
                        text += src[k++];
                    }
                    const int dline = line;
                    i = (k < n) ? k + 1 : n;
                    {   // RIN___container NAME(params) ... RIN___endcontainer : قالب حاوية — يُلتقط جسمه خاماً حتى RIN___endcontainer
                        std::string t0 = trim(text);
                        size_t pw = 0; while (pw < t0.size() && idChar((unsigned char)t0[pw])) pw++;
                        if (canonDirective(t0.substr(0, pw)) == "container" && active()) {
                            std::string body; bool closed = false; int taken = 0;
                            while (i < n) {
                                size_t e = src.find('\n', i); if (e == std::string::npos) e = n;
                                std::string ln = src.substr(i, e - i);
                                i = (e < n) ? e + 1 : n; taken++;
                                std::string tl = trim(ln);
                                if (tl.compare(0, 6, "RIN___") == 0) {
                                    std::string dn = trim(tl.substr(6));
                                    size_t dw = 0; while (dw < dn.size() && idChar((unsigned char)dn[dw])) dw++;
                                    if (canonDirective(dn.substr(0, dw)) == "endcontainer") { closed = true; break; }
                                    err(dline + taken, "directives are not allowed inside a RIN___container template (found `" + tl + "`)");
                                }
                                body += ln; body += '\n';
                            }
                            if (!closed) err(dline, "RIN___container without RIN___endcontainer");
                            defineTemplate(trim(t0.substr(pw)), body, dline);
                            out.append((size_t)(consumed + taken), '\n');
                            line += consumed + taken; lineStart = true;
                            continue;
                        }
                    }
                    {   // RIN___repeat VAR in LIST ... RIN___endrepeat : توليد متكرّر؛ الجسم خام (بلا توجيهات) ويُسطَّح في سطر التوجيه
                        std::string t0 = trim(text);
                        size_t pw = 0; while (pw < t0.size() && idChar((unsigned char)t0[pw])) pw++;
                        if (canonDirective(t0.substr(0, pw)) == "repeat" && active()) {
                            std::string body; bool closed = false; int taken = 0;
                            while (i < n) {
                                size_t e = src.find('\n', i); if (e == std::string::npos) e = n;
                                std::string ln = src.substr(i, e - i);
                                i = (e < n) ? e + 1 : n; taken++;
                                std::string tl = trim(ln);
                                if (tl.compare(0, 6, "RIN___") == 0) {
                                    std::string dn = trim(tl.substr(6));
                                    size_t dw = 0; while (dw < dn.size() && idChar((unsigned char)dn[dw])) dw++;
                                    if (canonDirective(dn.substr(0, dw)) == "endrepeat") { closed = true; break; }
                                    err(dline + taken, "directives are not allowed inside a RIN___repeat body (found `" + tl + "`)");
                                }
                                body += ln; body += '\n';
                            }
                            if (!closed) err(dline, "RIN___repeat without RIN___endrepeat");
                            std::string gen = repeatBody(trim(t0.substr(pw)), body, dline);
                            int extra = 0; for (char gc : gen) if (gc == '\n') extra++;
                            if (extra) warn(dline, "RIN___repeat output has multi-line strings: line numbers after it shift by " + std::to_string(extra));
                            out += gen;
                            out.append((size_t)(consumed + taken), '\n');
                            line += consumed + taken + extra; lineStart = true;
                            continue;
                        }
                    }
                    directive(trim(text), dline, conds, out, depth);
                    out.append((size_t)consumed, '\n');
                    line += consumed; lineStart = true;
                    continue;
                }
            }
            if (!active()) {
                if (c == '\n') { out += '\n'; line++; lineStart = true; }
                else if (c != ' ' && c != '\t' && c != '\r') lineStart = false;
                i++; continue;
            }
            const bool code = st.empty() || st.back() == 'X';
            if (c == '\n') { out += c; line++; lineStart = true; i++; continue; }
            if (c != ' ' && c != '\t' && c != '\r') lineStart = false;
            if (code) {
                if (c == '/' && i + 1 < n && src[i + 1] == '/') { size_t e = src.find('\n', i); if (e == std::string::npos) e = n; out.append(src, i, e - i); i = e; continue; }
                if (c == '"') { st.push_back('S'); sdepth.push_back(0); out += c; i++; continue; }
                if (c == '`') { st.push_back('T'); sdepth.push_back(0); out += c; i++; continue; }
                if (!st.empty() && (c == '{' || c == '}')) {   // داخل ${ ... }: تتبّع الأقواس (والباقي شيفرة عادية تُوسَّع)
                    if (c == '{') sdepth.back()++;
                    else if (sdepth.back() == 0) { st.pop_back(); sdepth.pop_back(); } else sdepth.back()--;
                    out += c; i++; continue;
                }
                if (c == '@' && src.compare(i + 1, 9, "container") == 0 && !(i > 0 && idChar((unsigned char)src[i - 1]))) {   // @container[.kind]=Name
                    size_t q = i + 10; std::string kind;
                    if (q < n && src[q] == '.') { size_t r = ++q; while (r < n && idChar((unsigned char)src[r])) r++; kind = src.substr(q, r - q); q = r; }
                    while (q < n && (src[q] == ' ' || src[q] == '\t')) q++;
                    if (q < n && src[q] == '=') {
                        q++; while (q < n && (src[q] == ' ' || src[q] == '\t')) q++;
                        size_t r = q; while (r < n && idChar((unsigned char)src[r])) r++;
                        if (r > q) cstack.push_back({src.substr(q, r - q), kind});
                    }
                    out += c; i++; continue;
                }
                if (c == '.' && src.compare(i, 14, ".end/container") == 0) { if (!cstack.empty()) cstack.pop_back(); }
                if (c == '#' || c == '.') {
                    out += c; i++;
                    if (i < n && idStart((unsigned char)src[i])) { size_t q = i; while (q < n && idChar((unsigned char)src[q])) q++; out.append(src, i, q - i); i = q; }
                    continue;
                }
                if (std::isdigit((unsigned char)c)) {
                    size_t q = i; while (q < n && (idChar((unsigned char)src[q]) || (src[q] == '.' && q + 1 < n && std::isdigit((unsigned char)src[q + 1])))) q++;
                    out.append(src, i, q - i); i = q; continue;
                }
                if (idStart((unsigned char)c)) {
                    std::string ex; int nl = 0; std::set<std::string> hide;
                    if (tryExpand(src, i, hide, line, ex, nl)) { out += ex; out.append((size_t)nl, '\n'); line += nl; continue; }
                    size_t q = i; while (q < n && idChar((unsigned char)src[q])) q++;
                    out.append(src, i, q - i); i = q; continue;
                }
                out += c; i++; continue;
            }
            // داخل نص أو قالب
            if (c == '\\' && i + 1 < n) { out += c; out += src[i + 1]; if (src[i + 1] == '\n') { line++; lineStart = true; } i += 2; continue; }
            if (st.back() == 'S' && c == '"') { st.pop_back(); sdepth.pop_back(); }
            else if (st.back() == 'T') {
                if (c == '`') { st.pop_back(); sdepth.pop_back(); }
                else if (c == '$' && i + 1 < n && src[i + 1] == '{') { st.push_back('X'); sdepth.push_back(0); out += "${"; i += 2; continue; }
            }
            out += c; i++;
        }
        if (!conds.empty()) err(conds.back().line, "unterminated RIN___if (missing RIN___endif)");
        curFile = savedFile;
        return out;
    }

    void directive(const std::string& text, int line, std::vector<Cond>& conds, std::string& out, int depth) {
        size_t p = 0; while (p < text.size() && idChar((unsigned char)text[p])) p++;
        const std::string d0 = text.substr(0, p);
        std::string d = canonDirective(d0);
        std::string rest = trim(text.substr(p));
        if (d0 == "once") { d = "pragma"; rest = "once"; }   // اختصار RIN___pragma once
        auto active = [&] { return conds.empty() || conds.back().active; };
        if (d == "if" || d == "ifdef" || d == "ifndef") {
            Cond c; c.parentActive = active(); c.line = line; c.sawElse = false;
            if (!c.parentActive) { c.active = false; c.taken = true; conds.push_back(c); return; }
            bool v;
            if (d == "if") v = evalCond(rest, line);
            else { std::string id = trim(rest); size_t q = 0; while (q < id.size() && idChar((unsigned char)id[q])) q++; id = id.substr(0, q);
                   if (id.empty()) err(line, "RIN___" + d + " needs a name");
                   v = macros.count(id) != 0;
                   if (d == "ifndef") v = !v; }
            c.active = v; c.taken = v; conds.push_back(c); return;
        }
        if (d == "elif") {
            if (conds.empty()) { err(line, "RIN___elif without RIN___if"); return; }
            Cond& c = conds.back();
            if (c.sawElse) { err(line, "RIN___elif after RIN___else"); return; }
            if (!c.parentActive || c.taken) { c.active = false; return; }
            bool v = evalCond(rest, line); c.active = v; c.taken = v; return;
        }
        if (d == "else") {
            if (conds.empty()) { err(line, "RIN___else without RIN___if"); return; }
            Cond& c = conds.back();
            if (c.sawElse) { err(line, "duplicate RIN___else"); return; }
            c.sawElse = true;
            c.active = c.parentActive && !c.taken; c.taken = true; return;
        }
        if (d == "endif") {
            if (conds.empty()) { err(line, "RIN___endif without RIN___if"); return; }
            conds.pop_back(); return;
        }
        if (!active()) return;
        if (d == "alias") {   // RIN___alias SHORT FULL   (أو SHORT = FULL)
            size_t q = 0; while (q < rest.size() && idChar((unsigned char)rest[q])) q++;
            const std::string sh = rest.substr(0, q);
            std::string full = trim(rest.substr(q));
            if (!full.empty() && full[0] == '=') full = trim(full.substr(1));
            if (sh.empty() || !idStart((unsigned char)sh[0]) || full.empty()) { err(line, "RIN___alias expects: RIN___alias SHORT DIRECTIVE"); return; }
            if (isCanonicalDirective(sh) || builtinAlias(sh) || sh == "once") { err(line, "RIN___alias: `" + sh + "` is already a directive name"); return; }
            const std::string target = canonDirective(full);
            if (!isCanonicalDirective(target) || target == "alias" || target == "unalias") { err(line, "RIN___alias: unknown or non-aliasable directive `" + full + "`"); return; }
            auto old = dirAlias.find(sh);
            if (old != dirAlias.end() && old->second != target) warn(line, "alias `" + sh + "` redefined");
            dirAlias[sh] = target; return;
        }
        if (d == "unalias") { dirAlias.erase(trim(rest)); return; }
        if (d == "define") {
            size_t i = 0; while (i < rest.size() && idChar((unsigned char)rest[i])) i++;
            std::string name = rest.substr(0, i);
            if (name.empty() || !idStart((unsigned char)name[0])) { err(line, "RIN___define needs a valid name"); return; }
            if (name == "defined" || name == "__LINE__" || name == "__FILE__") { err(line, "cannot redefine `" + name + "`"); return; }
            Macro m;
            size_t b = i;
            if (i < rest.size() && isOpen(rest[i])) {   // ( ) أو [ ] أو { } ملاصق للاسم = ماكرو بوسائط
                m.fn = true; m.open = rest[i]; const char cl = closerOf(m.open);
                size_t e = rest.find(cl, i);
                if (e == std::string::npos) { err(line, "RIN___define " + name + ": missing '" + std::string(1, cl) + "' in parameter list"); return; }
                if (!parseParams(rest.substr(i + 1, e - i - 1), m, line, "macro")) return;
                b = e + 1;
            }
            std::string body = trim(rest.substr(b));
            // احذف تعليق // الختامي خارج النصوص
            for (size_t k = 0; k < body.size();) {
                if (body[k] == '"' || body[k] == '`') { k = skipString(body, k); continue; }
                if (body[k] == '/' && k + 1 < body.size() && body[k + 1] == '/') { body = trim(body.substr(0, k)); break; }
                k++;
            }
            m.body = body;
            auto old = macros.find(name);
            if (old != macros.end() && (old->second.body != m.body || old->second.fn != m.fn || old->second.open != m.open || old->second.sep != m.sep)) warn(line, "`" + name + "` redefined");
            macros[name] = m; return;
        }
        if (d == "make") { makeContainer(rest, line, out, false); return; }
        if (d == "with") { makeContainer(rest, line, out, true); return; }
        if (d == "endcontainer") { err(line, "RIN___endcontainer without RIN___container"); return; }
        if (d == "undef") { macros.erase(trim(rest)); return; }
        if (d == "error") { err(line, "RIN___error " + expand(rest, line)); return; }
        if (d == "warning") { warn(line, "RIN___warning " + expand(rest, line)); return; }
        if (d == "pragma") {
            if (rest == "once") { once.insert(canon(curFile)); return; }
            warn(line, "unknown RIN___pragma `" + rest + "` ignored"); return;
        }
        if (d == "include") { include(expand(rest, line), line, out, depth); return; }
        if (d == "forge") { forgeDirective(rest, line); return; }
        if (d == "assert") { assertDirective(rest, line); return; }
        if (d == "endrepeat") { err(line, "RIN___endrepeat without RIN___repeat"); return; }
        err(line, "unknown directive `RIN___" + d + "`");
    }

    // RIN___forge name x.y.z [وصف…] : بيانات المكتبة. تُعرِّف __FORGE_NAME__ __FORGE_VERSION__ __FORGE_DESC__ وتُرجَع في Result::forge (يقرؤها libforge).
    void forgeDirective(const std::string& rest, int line) {
        size_t i = 0; while (i < rest.size() && rest[i] != ' ' && rest[i] != '\t') i++;
        const std::string name = rest.substr(0, i);
        std::string r2 = trim(rest.substr(i));
        size_t j = 0; while (j < r2.size() && r2[j] != ' ' && r2[j] != '\t') j++;
        const std::string ver = r2.substr(0, j);
        std::string desc = trim(r2.substr(j));
        bool okName = !name.empty() && name[0] >= 'a' && name[0] <= 'z' && name.size() <= 64;
        for (char c : name) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) okName = false;
        if (!okName) { err(line, "RIN___forge: invalid library name `" + name + "` (a-z 0-9 _ - ; must start with a letter)"); return; }
        int dots = 0; bool okVer = !ver.empty();
        for (size_t k = 0; k < ver.size(); k++) {
            if (ver[k] == '.') { dots++; if (k == 0 || ver[k - 1] == '.' || k + 1 == ver.size()) okVer = false; }
            else if (!std::isdigit((unsigned char)ver[k])) okVer = false;
        }
        if (!okVer || dots != 2) { err(line, "RIN___forge: invalid version `" + ver + "` (expected x.y.z)"); return; }
        if (desc.size() >= 2 && desc.front() == '"' && desc.back() == '"') desc = desc.substr(1, desc.size() - 2);
        if (!forgeMeta.empty()) warn(line, "RIN___forge declared more than once; the last one wins");
        forgeMeta["name"] = name; forgeMeta["version"] = ver; forgeMeta["description"] = desc;
        macros["__FORGE_NAME__"] = {false, false, {}, quote(name)};
        macros["__FORGE_VERSION__"] = {false, false, {}, quote(ver)};
        macros["__FORGE_DESC__"] = {false, false, {}, quote(desc)};
    }

    // RIN___assert EXPR  أو  RIN___assert EXPR, "رسالة"
    void assertDirective(const std::string& rest, int line) {
        std::string expr = rest, msg;
        if (rest.size() >= 2 && rest.back() == '"') {
            size_t q = rest.rfind('"', rest.size() - 2);
            if (q != std::string::npos && q > 0) {
                size_t c = q; while (c > 0 && (rest[c - 1] == ' ' || rest[c - 1] == '\t')) c--;
                if (c > 0 && rest[c - 1] == ',') { expr = trim(rest.substr(0, c - 1)); msg = rest.substr(q + 1, rest.size() - q - 2); }
            }
        }
        if (trim(expr).empty()) { err(line, "RIN___assert needs an expression"); return; }
        if (!evalCond(expr, line)) err(line, "RIN___assert failed: " + (msg.empty() ? trim(expr) : msg));
    }

    // ---- RIN___repeat ----
    static std::string stripComments(const std::string& body) {   // يحذف // خارج النصوص، ويضمّ الأسطر بمسافة
        std::string o; size_t i = 0;
        while (i < body.size()) {
            size_t e = body.find('\n', i); if (e == std::string::npos) e = body.size();
            std::string ln = body.substr(i, e - i); i = e + 1;
            for (size_t k = 0; k < ln.size();) {
                if (ln[k] == '"' || ln[k] == '`') { k = skipString(ln, k); continue; }
                if (ln[k] == '/' && k + 1 < ln.size() && ln[k + 1] == '/') { ln = ln.substr(0, k); break; }
                k++;
            }
            ln = trim(ln);
            if (!ln.empty()) { if (!o.empty()) o += ' '; o += ln; }
        }
        return o;
    }
    static std::string subst(const std::string& s, const std::string& var, const std::string& val, const std::string& idx) {
        std::string o; size_t i = 0;
        while (i < s.size()) {
            char c = s[i];
            if (c == '"' || c == '`') { size_t e = skipString(s, i); o.append(s, i, e - i); i = e; continue; }
            if (c == '#' || c == '.') { o += c; i++; if (i < s.size() && idStart((unsigned char)s[i])) { size_t q = i; while (q < s.size() && idChar((unsigned char)s[q])) q++; o.append(s, i, q - i); i = q; } continue; }
            if (std::isdigit((unsigned char)c)) { size_t q = i; while (q < s.size() && (idChar((unsigned char)s[q]) || (s[q] == '.' && q + 1 < s.size() && std::isdigit((unsigned char)s[q + 1])))) q++; o.append(s, i, q - i); i = q; continue; }
            if (idStart((unsigned char)c)) {
                size_t q = i; while (q < s.size() && idChar((unsigned char)s[q])) q++;
                std::string w = s.substr(i, q - i);
                o += (w == var) ? val : (w == "__INDEX__") ? idx : w;
                i = q; continue;
            }
            o += c; i++;
        }
        return o;
    }
    std::string repeatBody(const std::string& header, const std::string& rawBody, int line) {
        size_t i = 0; while (i < header.size() && idChar((unsigned char)header[i])) i++;
        const std::string var = header.substr(0, i);
        std::string r2 = trim(header.substr(i));
        if (var.empty() || !idStart((unsigned char)var[0]) || r2.compare(0, 2, "in") != 0 || r2.size() < 3 || !(r2[2] == ' ' || r2[2] == '\t')) {
            err(line, "RIN___repeat expects: RIN___repeat VAR in A..B   |   RIN___repeat VAR in a, b, c"); return "";
        }
        std::string list = trim(r2.substr(2));
        std::vector<std::string> vals;
        size_t dd = list.find("..");
        if (dd != std::string::npos && list.find('"') == std::string::npos && list.find(',') == std::string::npos) {
            // الحدّان يُوسَّعان كلٌّ على حدة (لأن `..COUNT` يبدو كخاصية بعد نقطة فلا يُوسَّع في نص واحد)
            std::string a = trim(expand(trim(list.substr(0, dd)), line)), b = trim(expand(trim(list.substr(dd + 2)), line));
            auto isInt = [](const std::string& x) { if (x.empty()) return false; size_t k = (x[0] == '-') ? 1 : 0; if (k == x.size()) return false; for (; k < x.size(); k++) if (!std::isdigit((unsigned char)x[k])) return false; return x.size() < 10; };
            if (!isInt(a) || !isInt(b)) { err(line, "RIN___repeat: range bounds must be integers (A..B)"); return ""; }
            long lo = std::stol(a), hi = std::stol(b);
            if (hi - lo > 4095 || hi < lo) { err(line, hi < lo ? "RIN___repeat: empty range" : "RIN___repeat: range too large (max 4096)"); return ""; }
            for (long v = lo; v <= hi; v++) vals.push_back(std::to_string(v));
        } else {
            list = trim(expand(list, line));
            if (list.size() >= 2 && list.front() == '[' && list.back() == ']') list = list.substr(1, list.size() - 2);
            std::string cur; std::vector<char> st;
            for (size_t k = 0; k < list.size();) {
                char c = list[k];
                if (c == '"' || c == '`') { size_t e = skipString(list, k); cur += list.substr(k, e - k); k = e; continue; }
                if (isOpen(c)) st.push_back(closerOf(c)); else if (isClose(c) && !st.empty()) st.pop_back();
                if (c == ',' && st.empty()) { vals.push_back(trim(cur)); cur.clear(); k++; continue; }
                cur += c; k++;
            }
            if (!trim(cur).empty() || !vals.empty()) vals.push_back(trim(cur));
            for (auto& v : vals) if (v.empty()) { err(line, "RIN___repeat: empty item in list"); return ""; }
            if (vals.size() > 4096) { err(line, "RIN___repeat: list too large (max 4096)"); return ""; }
        }
        if (vals.empty()) { err(line, "RIN___repeat: empty list"); return ""; }
        const std::string body = stripComments(rawBody);
        std::string all;
        for (size_t k = 0; k < vals.size(); k++) {
            std::set<std::string> hide;
            std::string piece = expandString(subst(body, var, vals[k], std::to_string(k)), hide, line);
            if (k) all += ' ';
            all += piece;
        }
        return all;
    }

    // RIN___container NAME(p1, p2 = ...) : header = "NAME(params)" ; body = نص خام متعدد الأسطر
    void defineTemplate(const std::string& header, const std::string& body, int line) {
        size_t i = 0; while (i < header.size() && idChar((unsigned char)header[i])) i++;
        std::string name = header.substr(0, i);
        if (name.empty() || !idStart((unsigned char)name[0])) { err(line, "RIN___container needs a template name"); return; }
        Macro m; m.fn = true;
        size_t b = i;
        if (i < header.size() && isOpen(header[i])) {
            m.open = header[i]; const char cl = closerOf(m.open);
            size_t e = header.find(cl, i);
            if (e == std::string::npos) { err(line, "RIN___container " + name + ": missing '" + std::string(1, cl) + "' in parameter list"); return; }
            if (!parseParams(header.substr(i + 1, e - i - 1), m, line, "template")) return;
            b = e + 1;
        }
        if (!trim(header.substr(b)).empty()) { err(line, "unexpected text after RIN___container header"); return; }
        int kept = 0;
        m.body = flatten(body, kept);
        if (kept > 0) warn(line, "template `" + name + "` has multi-line strings: line numbers after its instantiation shift by " + std::to_string(kept));
        if (templates.count(name)) warn(line, "template `" + name + "` redefined");
        templates[name] = m;
    }

    // RIN___make T(args) as Name [kind=K]   → @container[.K]=Name <جسم القالب> .end/container[.K]
    // RIN___with T(args)                    → جسم القالب فقط (يُدرَج داخل حاوية موجودة)
    void makeContainer(const std::string& rest, int line, std::string& out, bool withOnly) {
        size_t i = 0; while (i < rest.size() && idChar((unsigned char)rest[i])) i++;
        const std::string tname = rest.substr(0, i);
        auto it = templates.find(tname);
        if (it == templates.end()) { err(line, std::string("RIN___") + (withOnly ? "with" : "make") + ": unknown container template `" + tname + "`"); return; }
        const Macro& m = it->second;
        std::vector<std::string> args; size_t k = i; int nls = 0;
        std::string tail;
        if (k < rest.size() && isOpen(rest[k])) {
            if (rest[k] != m.open) { err(line, "template `" + tname + "` must be invoked with `" + std::string(1, m.open) + closerOf(m.open) + "`"); return; }
            if (!parseArgs(rest, k, line, tname, args, nls, m.open, m.sep)) return;
            tail = trim(rest.substr(k));
        } else tail = trim(rest.substr(k));
        if (m.variadic) {
            const size_t fixed = m.params.size() - 1;
            if (args.size() < fixed) { err(line, "template `" + tname + "` expects at least " + std::to_string(fixed) + " argument(s)"); return; }
            std::string va; for (size_t q = fixed; q < args.size(); q++) { if (q > fixed) va += ", "; va += trim(args[q]); }
            args.resize(fixed); args.push_back(va);
        } else if (args.size() != m.params.size()) {
            err(line, "template `" + tname + "` expects " + std::to_string(m.params.size()) + " argument(s), got " + std::to_string(args.size())); return;
        }
        std::string name, kind;
        if (!withOnly) {
            if (tail.compare(0, 2, "as") != 0 || tail.size() < 3 || !(tail[2] == ' ' || tail[2] == '\t')) { err(line, "RIN___make expects: RIN___make Template(args) as Name [kind=K]"); return; }
            tail = trim(tail.substr(2));
            size_t q = 0; while (q < tail.size() && idChar((unsigned char)tail[q])) q++;
            name = tail.substr(0, q);
            if (name.empty()) { err(line, "RIN___make: missing container name after `as`"); return; }
            std::string opt = trim(tail.substr(q));
            if (!opt.empty()) {
                if (opt.compare(0, 5, "kind=") != 0) { err(line, "RIN___make: unexpected `" + opt + "` (expected kind=K)"); return; }
                kind = trim(opt.substr(5));
            }
        } else if (!tail.empty()) { err(line, "RIN___with: unexpected text `" + tail + "`"); return; }
        std::set<std::string> hide, h2; hide.insert("__tpl_" + tname); h2 = hide;
        std::string body;
        if (!withOnly) cstack.push_back({name, kind});   // __CONTAINER__ داخل الجسم = اسم الحاوية المُنشأة
        const bool okApply = applyMacro(m, tname, args, hide, h2, line, body);
        if (!withOnly) cstack.pop_back();
        if (!okApply) return;
        if (withOnly) { out += body; return; }
        const std::string k2 = kind.empty() ? "" : "." + kind;
        out += "@container" + k2 + "=" + name + " " + body + " .end/container" + k2;
    }

    void include(const std::string& spec, int line, std::string& out, int depth) {
        if (spec.size() < 2 || !((spec.front() == '"' && spec.back() == '"') || (spec.front() == '<' && spec.back() == '>'))) {
            err(line, "RIN___include expects \"file\" or <file>"); return;
        }
        const bool angle = spec.front() == '<';
        const std::string rel = spec.substr(1, spec.size() - 2);
        if (depth + 1 > opt.maxIncludeDepth) { err(line, "RIN___include nested too deeply"); return; }
        std::vector<std::string> cands;
        if (!angle) cands.push_back(canon(dirOf(curFile) + rel));
        for (auto& d : opt.includeDirs) cands.push_back(canon((d.empty() || d.back() == '/' ? d : d + "/") + rel));
        if (angle || cands.empty()) cands.push_back(canon(rel));
        std::string text, found;
        for (auto& c : cands) if (readAny(c, text)) { found = c; break; }
        if (found.empty()) { err(line, "cannot open include file `" + rel + "`"); return; }
        if (once.count(found)) return;
        if (found.size() > 5 && found.compare(found.size() - 5, 5, ".rinm") == 0) {   // ملف ماكرو: ماكروات فقط
            auto bad = macroFileProblems(text);
            if (!bad.empty()) { err(line, "`" + rel + "` line " + std::to_string(bad[0].first) + ": " + bad[0].second); return; }
        }
        for (auto& s : stack) if (s == found) { err(line, "recursive RIN___include of `" + rel + "`"); return; }
        stack.push_back(found);
        included.push_back(found);
        std::string sub = file(text, found, depth + 1);
        stack.pop_back();
        int kept = 0;
        std::string flat = flatten(sub, kept);
        out += flat;
        if (kept > 0) warn(line, "included file `" + rel + "` has multi-line strings: line numbers after this RIN___include shift by " + std::to_string(kept));
        // (المحافظة على أرقام الأسطر: الأسطر المحفوظة تُضاف إلى out كأسطر فعلية؛ المستدعي يضيف سطر التوجيه نفسه)
    }
};

} // namespace detail

inline Result process(const std::string& source, const std::string& fileName, const Options& opt = Options()) {
    detail::Processor p(opt);
    return p.run(source, fileName);
}

// إعدادات عامة للعملية (يضبطها CLI: -D -U -I --no-preprocess، أو المتغيّرات RIN_PP_DEFINE="A=1;B" و RIN_PP_INCLUDE="d1:d2").
// يقرؤها مُنشئ Lexer فيعمل المعالج على كل مصدر (ملف رئيسي، import، مكتبات) بلا تعديل أي نقطة دخول أخرى.
struct Global { Options opts; bool disabled = false; };
inline Global& global() {
    static Global g = [] {
        Global x;
        if (const char* d = std::getenv("RIN_PP_DEFINE")) {
            std::string all = d; size_t i = 0;
            while (i <= all.size()) {
                size_t e = all.find(';', i); if (e == std::string::npos) e = all.size();
                std::string item = all.substr(i, e - i);
                if (!item.empty()) { size_t q = item.find('='); if (q == std::string::npos) x.opts.defines[item] = "1"; else x.opts.defines[item.substr(0, q)] = item.substr(q + 1); }
                i = e + 1;
            }
        }
        if (const char* inc = std::getenv("RIN_PP_INCLUDE")) {
            std::string all = inc; size_t i = 0;
            while (i <= all.size()) {
                size_t e = all.find(':', i); if (e == std::string::npos) e = all.size();
                if (e > i) x.opts.includeDirs.push_back(all.substr(i, e - i));
                i = e + 1;
            }
        }
        if (const char* off = std::getenv("RIN_NO_PP")) x.disabled = std::string(off) != "0";
        return x;
    }();
    return g;
}

// صيغة نص لرسالة (للطباعة في CLI): file:line: error|warning: text
inline std::string format(const Message& m) {
    return m.file + ":" + std::to_string(m.line) + ": " + (m.isError ? "error" : "warning") + ": " + m.text;
}

} // namespace rin::pp
