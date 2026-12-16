// indsin/rin_indsin_lib.h — نظام مكتبات indsin (docs/indsin_libraries.md).
//
// مكتبة indsin حزمة تُحمَّل بوسم واحد:    <Use lib="acme" />    أو    <Use src="./libs/acme.inson" />
// ملفاتها بامتدادين:
//   .inss   (Indsin Source)  نص بصيغة الوسوم: <Library/> + <Define> + <Style> + <Tokens> + <Theme> + <Effect> + <Native/>…
//   .inson  (Indsin Object Notation)  JSON (يقبل التعليقات والفاصلة الأخيرة): name/version/tokens/styles/components/themes/effects/sources…
// ويمكن أن تكتب أجزاءها بـ: indsin (.inss/.inson) · rin (.rin/.og.rin أو مكتبة Rin بالاسم) · css · cpp/C (دوال أصلية) · c# (دوال أصلية عبر .NET)
// · ts/js (دوال لصفحة الويب). كل لغة تُسهم بما تجيده — الجدول الكامل في الوثيقة.
//
// الملف header-only، لا يعتمد على المفسّر (الجسر في rin_indsin_lib_native.h) ولا على rin_indsin_tags.h
// (الأخير يستدعي expandUses قبل أي توسعة). يحفظ عدد الأسطر: الوسم المحذوف يُستبدل بأسطره الجديدة.
#pragma once

#include "rin_indsin_json.h"
#include "rin_indsin_plugin.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

#if !defined(_WIN32) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include <dlfcn.h>
#define INDSIN_LIB_DYNAMIC 1
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define INDSIN_LIB_DYNAMIC 1
#endif

namespace indsin {
namespace lib {

struct LibError {
    std::string message;
    int line = 0;
};

struct Diag {
    int level = 0; // 0 info · 1 warn · 2 error
    std::string lib, message;
};

struct Source {
    std::string lang;   // indsin | rin | css | cpp | cs | js | ts
    std::string path;   // مسار مطلق (أو فارغ إن كان import)
    std::string import; // rin: اسم مكتبة Rin بالاسم
    std::string shared; // cpp: مكتبة مشتركة جاهزة
    std::string out;    // ts: ناتج js
    std::vector<std::string> exports; // أسماء الدوال المعلنة (للتحقق)
};

struct Dep {
    std::string ref, constraint;
};

struct Library {
    std::string name, version, title, description, license, format, file, dir;
    std::vector<std::string> authors;
    std::vector<Dep> deps;
    std::vector<Source> sources;
    std::string markup; // وسوم indsin (Define/Style/Tokens/…) قبل التسطيح
    std::vector<std::string> components, styles, tokens, themes, effects, functions; // أسماء مُصدَّرة (للأداة)
};

struct NativeFn {
    std::string lib, name;
    indsin_native_fn fn = nullptr;
    void* user = nullptr;
};

struct WebJs {
    std::string lib, code;
};

struct State {
    std::recursive_mutex mu;
    std::vector<std::string> searchPaths;
    std::string baseDir;
    bool allowNative = false;
    std::map<std::string, std::pair<long long, Library>> cache; // مسار → (mtime, مكتبة مُحلَّلة)
    std::set<std::string> processed;                              // مسارات طُبّقت آثارها الجانبية
    std::vector<NativeFn> natives;
    std::map<std::string, indsin_static_init_t> staticInits;
    std::set<std::string> staticDone;
    std::vector<void*> handles;
    std::string webCss;
    std::vector<WebJs> webJs;
    std::vector<Diag> diags;
    std::vector<std::string> loadedOrder;
    std::map<std::string, std::string> loadedVersion;
};

inline State& state() {
    static State s;
    return s;
}

// ───────────────────────────── أدوات مسارات/ملفات ─────────────────────────────
inline bool isAbs(const std::string& p) {
    return !p.empty() && (p[0] == '/' || (p.size() > 2 && p[1] == ':' && (p[2] == '/' || p[2] == '\\')));
}
inline std::string dirOf(const std::string& p) {
    size_t k = p.find_last_of("/\\");
    return k == std::string::npos ? "." : (k == 0 ? "/" : p.substr(0, k));
}
inline std::string baseName(const std::string& p) {
    size_t k = p.find_last_of("/\\");
    return k == std::string::npos ? p : p.substr(k + 1);
}
inline std::string joinPath(const std::string& a, const std::string& b) {
    if (b.empty()) return a;
    if (isAbs(b) || a.empty()) return b;
    return a.back() == '/' ? a + b : a + "/" + b;
}
inline std::string normalizePath(const std::string& p) {
    std::vector<std::string> parts;
    std::string cur;
    bool abs = !p.empty() && p[0] == '/';
    std::string q = p;
    for (auto& c : q) if (c == '\\') c = '/';
    std::stringstream ss(q);
    while (std::getline(ss, cur, '/')) {
        if (cur.empty() || cur == ".") continue;
        if (cur == ".." && !parts.empty() && parts.back() != "..") parts.pop_back();
        else parts.push_back(cur);
    }
    std::string r = abs ? "/" : "";
    for (size_t i = 0; i < parts.size(); ++i) r += (i ? "/" : "") + parts[i];
    return r.empty() ? "." : r;
}
inline bool fileExists(const std::string& p, long long* mtime = nullptr) {
    struct stat st;
    if (::stat(p.c_str(), &st) != 0 || (st.st_mode & S_IFDIR)) return false;
    if (mtime) *mtime = (long long)st.st_mtime * 1000003LL + (long long)st.st_size;
    return true;
}
inline std::string readFile(const std::string& p, bool* ok = nullptr) {
    std::ifstream in(p, std::ios::binary);
    if (!in) { if (ok) *ok = false; return ""; }
    std::ostringstream ss; ss << in.rdbuf();
    if (ok) *ok = true;
    return ss.str();
}
inline std::string extOf(const std::string& p) {
    std::string b = baseName(p);
    size_t k = b.rfind('.');
    std::string e = k == std::string::npos ? "" : b.substr(k + 1);
    for (auto& c : e) c = (char)std::tolower((unsigned char)c);
    return e;
}
inline std::string lowerStr(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline bool isLibraryFile(const std::string& p) { std::string e = extOf(p); return e == "inss" || e == "inson"; }

inline void diag(int level, const std::string& lib, const std::string& msg) { state().diags.push_back({level, lib, msg}); }

// ───────────────────────────── ضبط البيئة ─────────────────────────────
inline void setBaseDir(const std::string& d) { auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu); s.baseDir = d; }
inline void addSearchPath(const std::string& d) {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    if (std::find(s.searchPaths.begin(), s.searchPaths.end(), d) == s.searchPaths.end()) s.searchPaths.push_back(d);
}
inline void setAllowNative(bool b) { auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu); s.allowNative = b; }
inline bool nativeAllowed() {
    auto& s = state();
    if (s.allowNative) return true;
    const char* e = std::getenv("INDSIN_ALLOW_NATIVE");
    return e && *e && std::string(e) != "0";
}
inline void resetForTests() {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    s.cache.clear(); s.processed.clear(); s.webCss.clear(); s.webJs.clear(); s.diags.clear(); s.loadedOrder.clear(); s.loadedVersion.clear();
    s.natives.clear(); s.staticDone.clear();
}

// ───────────────────────────── إصدارات ─────────────────────────────
inline std::vector<int> parseVer(const std::string& v) {
    std::vector<int> r; std::stringstream ss(v); std::string t;
    while (std::getline(ss, t, '.')) r.push_back(std::atoi(t.c_str()));
    while (r.size() < 3) r.push_back(0);
    return r;
}
inline int cmpVer(const std::string& a, const std::string& b) {
    auto x = parseVer(a), y = parseVer(b);
    for (size_t i = 0; i < 3; ++i) { if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1; }
    return 0;
}
// قيود: ">=1.2" ">1" "<=2" "<2" "=1.0.0" "^1.2.0" (نفس الرئيسي) "~1.2.0" (نفس الثانوي) "*" أو فارغ؛ وعدة قيود بمسافة.
inline bool satisfies(const std::string& version, const std::string& constraint) {
    std::stringstream ss(constraint); std::string c;
    while (ss >> c) {
        if (c == "*" ) continue;
        std::string op, v;
        if (c.compare(0, 2, ">=") == 0 || c.compare(0, 2, "<=") == 0) { op = c.substr(0, 2); v = c.substr(2); }
        else if (c[0] == '>' || c[0] == '<' || c[0] == '=' || c[0] == '^' || c[0] == '~') { op = c.substr(0, 1); v = c.substr(1); }
        else { op = "="; v = c; }
        int k = cmpVer(version, v);
        if (op == ">=" && k < 0) return false;
        if (op == "<=" && k > 0) return false;
        if (op == ">" && k <= 0) return false;
        if (op == "<" && k >= 0) return false;
        if (op == "=" && k != 0) return false;
        auto a = parseVer(version), b = parseVer(v);
        if (op == "^" && (k < 0 || a[0] != b[0])) return false;
        if (op == "~" && (k < 0 || a[0] != b[0] || a[1] != b[1])) return false;
    }
    return true;
}

// ───────────────────────────── ماسح وسوم مبسّط ─────────────────────────────
struct TagHead {
    std::string name, id;
    std::vector<std::pair<std::string, std::string>> attrs;
    bool selfClose = false;
    size_t begin = 0, end = 0; // [begin,end) يشمل '<' و'>'
    std::string attr(const std::string& k, const std::string& d = "") const {
        for (auto& a : attrs) if (a.first == k) return a.second;
        return d;
    }
    bool has(const std::string& k) const { for (auto& a : attrs) if (a.first == k) return true; return false; }
};
inline bool idCh(char c) { return std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.' || (unsigned char)c >= 0x80; }

// يحلّل وسم فتح يبدأ عند s[p]=='<'. يعيد false إن لم يكن وسماً صالحاً.
inline bool parseTagHead(const std::string& s, size_t p, TagHead& t) {
    size_t n = s.size(), i = p + 1;
    if (i >= n || !(std::isalpha((unsigned char)s[i]) || s[i] == '_')) return false;
    size_t st = i;
    while (i < n && idCh(s[i]) && s[i] != '#') ++i;
    t = TagHead(); t.begin = p; t.name = s.substr(st, i - st);
    if (i < n && s[i] == '#') { ++i; size_t s2 = i; while (i < n && idCh(s[i])) ++i; t.id = s.substr(s2, i - s2); }
    while (i < n) {
        while (i < n && std::isspace((unsigned char)s[i])) ++i;
        if (i >= n) return false;
        if (s[i] == '>') { t.end = i + 1; return true; }
        if (s[i] == '/' && i + 1 < n && s[i + 1] == '>') { t.selfClose = true; t.end = i + 2; return true; }
        size_t k0 = i;
        while (i < n && !std::isspace((unsigned char)s[i]) && s[i] != '=' && s[i] != '>' && !(s[i] == '/' && i + 1 < n && s[i + 1] == '>')) ++i;
        std::string key = s.substr(k0, i - k0), val = "true";
        if (key.empty()) return false;
        if (i < n && s[i] == '=') {
            ++i;
            if (i < n && (s[i] == '"' || s[i] == '\'')) {
                char q = s[i++]; size_t v0 = i;
                while (i < n && s[i] != q) ++i;
                if (i >= n) return false;
                val = s.substr(v0, i - v0); ++i;
            } else if (i < n && s[i] == '{') {
                int d = 0; size_t v0 = i; char q = 0;
                while (i < n) {
                    char c = s[i];
                    if (q) { if (c == q) q = 0; }
                    else if (c == '"' || c == '\'') q = c;
                    else if (c == '{') ++d;
                    else if (c == '}' && --d == 0) { ++i; break; }
                    ++i;
                }
                val = s.substr(v0, i - v0);
            } else {
                size_t v0 = i;
                while (i < n && !std::isspace((unsigned char)s[i]) && s[i] != '>' && !(s[i] == '/' && i + 1 < n && s[i + 1] == '>')) ++i;
                val = s.substr(v0, i - v0);
            }
        }
        t.attrs.emplace_back(key, val);
    }
    return false;
}
inline int countNl(const std::string& s, size_t a, size_t b) { int c = 0; for (size_t i = a; i < b && i < s.size(); ++i) if (s[i] == '\n') ++c; return c; }
inline int lineAt(const std::string& s, size_t pos) { return 1 + countNl(s, 0, pos); }

// يتخطى كتل لا تُفحَص بحثاً عن وسوم رأس المكتبة: تعليق <!-- -->، <Rin>…</Rin>، <Fun>…</Fun>. يعيد الموضع بعدها أو npos إن لم تكن كتلة.
inline size_t skipOpaque(const std::string& s, size_t p) {
    if (s.compare(p, 4, "<!--") == 0) { size_t e = s.find("-->", p + 4); return e == std::string::npos ? s.size() : e + 3; }
    for (const char* nm : {"Rin", "Fun"}) {
        std::string o = std::string("<") + nm;
        if (s.compare(p, o.size(), o) == 0 && p + o.size() < s.size() && !idCh(s[p + o.size()])) {
            TagHead th;
            if (!parseTagHead(s, p, th)) return p + 1;
            if (th.selfClose) return th.end;
            size_t e = s.find(std::string("</") + nm + ">", th.end);
            return e == std::string::npos ? s.size() : e + nm[0] * 0 + std::string(nm).size() + 3;
        }
    }
    return std::string::npos;
}

// يمسح المصدر عن وسوم من الأسماء المعطاة (على المستوى الأعلى) ويستدعي cb؛ إن أعادت cb true يُحذف الوسم (تُحفَظ أسطره).
inline std::string scanTags(const std::string& s, const std::set<std::string>& names,
                            const std::function<bool(const TagHead&, int line)>& cb) {
    std::string out;
    size_t i = 0, n = s.size();
    while (i < n) {
        if (s[i] != '<') { out += s[i++]; continue; }
        size_t sk = skipOpaque(s, i);
        if (sk != std::string::npos) { out.append(s, i, sk - i); i = sk; continue; }
        TagHead th;
        if (parseTagHead(s, i, th) && names.count(th.name)) {
            if (cb(th, lineAt(s, i))) {
                out.append((size_t)countNl(s, th.begin, th.end), '\n');
                i = th.end;
                continue;
            }
        }
        out += s[i++];
    }
    return out;
}

// ───────────────────────────── تسطيح الوسوم (بلا أسطر جديدة) ─────────────────────────────
inline std::string stripComments(const std::string& s) {
    std::string t; // <!-- --> و /* */
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 4, "<!--") == 0) { size_t e = s.find("-->", i + 4); i = e == std::string::npos ? s.size() : e + 3; t += ' '; continue; }
        if (s.compare(i, 2, "/*") == 0) { size_t e = s.find("*/", i + 2); i = e == std::string::npos ? s.size() : e + 2; t += ' '; continue; }
        t += s[i++];
    }
    std::string out; // // سطرية: تُحذف إذا سبقتها مسافة/بداية سطر وكان عدد " قبلها زوجياً
    std::stringstream ss(t); std::string ln; bool first = true;
    while (std::getline(ss, ln)) {
        size_t cut = std::string::npos; int q = 0;
        for (size_t i = 0; i + 1 < ln.size(); ++i) {
            if (ln[i] == '"') ++q;
            else if (ln[i] == '/' && ln[i + 1] == '/' && q % 2 == 0 && (i == 0 || std::isspace((unsigned char)ln[i - 1]) || ln[i - 1] == ';' || ln[i - 1] == '>' || ln[i - 1] == '}')) { cut = i; break; }
        }
        if (cut != std::string::npos) ln.resize(cut);
        out += (first ? "" : "\n") + ln; first = false;
    }
    return out;
}
inline std::string flatten(const std::string& markup) {
    std::string t = stripComments(markup), o;
    o.reserve(t.size());
    bool sp = false;
    for (char c : t) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ') { if (sp) continue; sp = true; } else sp = false;
        o += c;
    }
    return o;
}

// ───────────────────────────── .inson → وسوم ─────────────────────────────
inline bool isHexColor(const std::string& v) {
    if (v.size() < 4 || v[0] != '#') return false;
    for (size_t i = 1; i < v.size(); ++i) if (!std::isxdigit((unsigned char)v[i])) return false;
    return true;
}
inline std::string attrVal(const json::Value& v, const std::string& ctx) {
    using T = json::Value::T;
    switch (v.t) {
        case T::Num: return json::numStr(v.n);
        case T::Bool: return v.b ? "true" : "false";
        case T::Null: return "null";
        case T::Str:
            if (v.s.size() >= 2 && v.s.front() == '{' && v.s.back() == '}') return v.s;
            if (isHexColor(v.s)) return v.s;
            if (v.s.find('"') == std::string::npos) return "\"" + v.s + "\"";
            if (v.s.find('\'') == std::string::npos) return "'" + v.s + "'";
            throw LibError{"قيمة نصية تحوي " + std::string("\"") + " و ' معاً في " + ctx + " — استعمل تعبيراً {…}", 0};
        default: throw LibError{"قيمة غير مدعومة (مصفوفة/كائن) في " + ctx, 0};
    }
}
inline std::string attrsOf(const json::Value& o, const std::set<std::string>& skip, const std::string& ctx) {
    std::string r;
    if (!o.isObj()) return r;
    for (auto& kv : o.o) {
        if (skip.count(kv.first)) continue;
        r += " " + kv.first + "=" + attrVal(kv.second, ctx + "." + kv.first);
    }
    return r;
}

inline std::vector<std::string> keysOf(const json::Value* v) {
    std::vector<std::string> r;
    if (v && v->isObj()) for (auto& kv : v->o) r.push_back(kv.first);
    return r;
}

// ───────────────────────────── CSS → وسوم indsin ─────────────────────────────
struct CssResult {
    std::string markup;
    std::vector<std::string> warnings;
};
inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}
inline std::string cssIdent(std::string s) { for (auto& c : s) if (c == '-') c = '_'; return s; }
inline bool cssPx(const std::string& v, double& out) {
    std::string t = trim(v);
    if (t == "0") { out = 0; return true; }
    char* e = nullptr; double d = std::strtod(t.c_str(), &e);
    if (e == t.c_str()) return false;
    std::string u = lowerStr(e);
    if (u == "px" || u.empty()) { out = d; return true; }
    if (u == "rem" || u == "em") { out = d * 16; return true; }
    if (u == "pt") { out = d * 4.0 / 3.0; return true; }
    return false;
}
inline std::vector<std::string> splitTop(const std::string& s, char sep) { // يحترم الأقواس
    std::vector<std::string> r; std::string cur; int d = 0;
    for (char c : s) {
        if (c == '(') ++d; else if (c == ')') --d;
        if (c == sep && d == 0) { if (!trim(cur).empty()) r.push_back(trim(cur)); cur.clear(); } else cur += c;
    }
    if (!trim(cur).empty()) r.push_back(trim(cur));
    return r;
}
inline std::vector<std::string> splitWs(const std::string& s) {
    std::vector<std::string> r; std::string cur; int d = 0;
    for (char c : s) {
        if (c == '(') ++d; else if (c == ')') --d;
        if (std::isspace((unsigned char)c) && d == 0) { if (!cur.empty()) r.push_back(cur); cur.clear(); } else cur += c;
    }
    if (!cur.empty()) r.push_back(cur);
    return r;
}
// قيمة لون/عام: var(--x) → {x}؛ #hex كما هو؛ rgb()/hsl()/اسم → نص مقتبس
inline std::string cssColor(const std::string& v0) {
    std::string v = trim(v0);
    if (v.compare(0, 4, "var(") == 0 && v.back() == ')') {
        std::string nm = trim(v.substr(4, v.size() - 5));
        size_t c = nm.find(','); if (c != std::string::npos) nm = trim(nm.substr(0, c));
        if (nm.compare(0, 2, "--") == 0) nm = nm.substr(2);
        return "{" + cssIdent(nm) + "}";
    }
    if (isHexColor(v)) return v;
    return "\"" + v + "\"";
}
inline std::string cssGradient(const std::string& v) {
    size_t p = v.find('('); size_t e = v.rfind(')');
    if (p == std::string::npos || e == std::string::npos || e < p) return "";
    auto parts = splitTop(v.substr(p + 1, e - p - 1), ',');
    if (parts.empty()) return "";
    double angle = 180; size_t from = 0;
    std::string f = lowerStr(parts[0]);
    if (f.size() > 3 && f.compare(f.size() - 3, 3, "deg") == 0) { angle = std::atof(f.c_str()); from = 1; }
    else if (f.compare(0, 3, "to ") == 0) {
        angle = f == "to right" ? 90 : f == "to left" ? 270 : f == "to top" ? 0 : f == "to bottom" ? 180 : f == "to bottom right" ? 135 : f == "to top right" ? 45 : f == "to bottom left" ? 225 : 315;
        from = 1;
    }
    std::string cs;
    for (size_t i = from; i < parts.size(); ++i) {
        std::string c = splitWs(parts[i]).empty() ? parts[i] : splitWs(parts[i])[0]; // نتجاهل مواضع التوقّف
        if (!isHexColor(c)) return ""; // ألوان مسمّاة/rgb غير مدعومة في النمط
        cs += (cs.empty() ? "" : ",") + c;
    }
    if (cs.empty()) return "";
    return "\"" + cs + "," + json::numStr(angle) + "\"";
}

inline void cssDecl(const std::string& prop0, const std::string& val0, std::string& attrs, std::vector<std::string>& warn, const std::string& sel) {
    std::string prop = lowerStr(trim(prop0)), val = trim(val0);
    if (!val.empty() && val.find("!important") != std::string::npos) val = trim(val.substr(0, val.find("!important")));
    auto add = [&](const std::string& k, const std::string& v) { attrs += " " + k + "=" + v; };
    auto unsupported = [&]() { warn.push_back(sel + ": الخاصية `" + prop + "` غير مدعومة في indsin أصلياً (تبقى في CSS الويب)"); };
    double px;
    if (prop == "background" || prop == "background-color") {
        if (val.find("gradient(") != std::string::npos) { std::string g = cssGradient(val); if (g.empty()) unsupported(); else add("gradient", g); }
        else add("bg", cssColor(val));
    } else if (prop == "background-image") {
        std::string g = cssGradient(val); if (g.empty()) unsupported(); else add("gradient", g);
    } else if (prop == "color") add("color", cssColor(val));
    else if (prop == "border-radius") {
        auto p = splitWs(val);
        if (!p.empty() && cssPx(p[0], px)) add("radius", json::numStr(px));
        else if (!p.empty() && p[0].back() == '%') add("radius", "999");
        else unsupported();
    } else if (prop == "padding") {
        auto p = splitWs(val); double a = 0;
        if (!p.empty() && cssPx(p[0], a)) {
            add("padding", json::numStr(a));
            if (p.size() > 1) warn.push_back(sel + ": padding بقيم متعددة قُرِّب إلى القيمة الأولى");
        } else unsupported();
    } else if (prop == "gap" || prop == "row-gap" || prop == "column-gap") {
        auto p = splitWs(val); double a = 0;
        if (!p.empty() && cssPx(p[0], a)) add("gap", json::numStr(a)); else unsupported();
    } else if (prop == "width" || prop == "height" || prop == "min-width" || prop == "min-height") {
        std::string key = prop.compare(0, 4, "min-") == 0 ? "" : prop;
        if (key.empty()) { unsupported(); return; }
        if (val == "100%") add(key, "full");
        else if (cssPx(val, px)) add(key, json::numStr(px));
        else if (!val.empty() && val.back() == '%') add(key, "\"" + val + "\"");
        else unsupported();
    } else if (prop == "font-size") { if (cssPx(val, px)) add("size", json::numStr(px)); else unsupported(); }
    else if (prop == "font-weight") {
        std::string w = lowerStr(val);
        add("weight", (w == "bold" || w == "normal") ? "\"" + w + "\"" : val);
    } else if (prop == "text-align") add("align", "\"" + (val == "start" ? std::string("left") : val == "end" ? std::string("right") : val) + "\"");
    else if (prop == "opacity") add("opacity", val);
    else if (prop == "border") {
        auto p = splitWs(val);
        for (auto& x : p) { if (cssPx(x, px)) add("border", json::numStr(px)); else if (x != "solid" && x != "dashed" && x != "dotted" && x != "none") add("borderColor", cssColor(x)); }
    } else if (prop == "border-color") add("borderColor", cssColor(val));
    else if (prop == "border-width") { if (cssPx(val, px)) add("border", json::numStr(px)); else unsupported(); }
    else if (prop == "box-shadow") {
        if (lowerStr(val) == "none") { add("elevation", "none"); return; }
        double blur = 0; auto p = splitWs(val); int k = 0;
        for (auto& x : p) { double d; if (cssPx(x, d)) { if (++k == 3) blur = d; } }
        add("elevation", blur <= 2 ? "xs" : blur <= 5 ? "sm" : blur <= 12 ? "md" : blur <= 20 ? "lg" : "xl");
    } else unsupported();
}

inline CssResult cssToMarkup(const std::string& cssIn, const std::string& libName) {
    CssResult R;
    // إزالة التعليقات
    std::string css;
    for (size_t i = 0; i < cssIn.size();) {
        if (cssIn.compare(i, 2, "/*") == 0) { size_t e = cssIn.find("*/", i + 2); i = e == std::string::npos ? cssIn.size() : e + 2; css += ' '; }
        else css += cssIn[i++];
    }
    size_t i = 0, n = css.size();
    std::string tokens, styles;
    while (i < n) {
        while (i < n && std::isspace((unsigned char)css[i])) ++i;
        if (i >= n) break;
        if (css[i] == '@') { // @media/@font-face/@keyframes… تُتجاوَز بكتلتها
            size_t b = css.find('{', i), semi = css.find(';', i);
            if (semi != std::string::npos && (b == std::string::npos || semi < b)) { R.warnings.push_back("قاعدة @ بلا كتلة تُجوهلت: " + trim(css.substr(i, semi - i))); i = semi + 1; continue; }
            if (b == std::string::npos) break;
            std::string head = trim(css.substr(i, b - i)); int d = 0; size_t j = b;
            for (; j < n; ++j) { if (css[j] == '{') ++d; else if (css[j] == '}' && --d == 0) { ++j; break; } }
            R.warnings.push_back("`" + head + "` غير مدعومة أصلياً (تبقى في CSS الويب)");
            i = j; continue;
        }
        size_t b = css.find('{', i);
        if (b == std::string::npos) break;
        std::string sel = trim(css.substr(i, b - i));
        size_t e = css.find('}', b);
        if (e == std::string::npos) { R.warnings.push_back("كتلة CSS غير مغلقة عند `" + sel + "`"); break; }
        std::string body = css.substr(b + 1, e - b - 1);
        i = e + 1;
        if (sel == ":root") {
            for (auto& d : splitTop(body, ';')) {
                size_t c = d.find(':'); if (c == std::string::npos) continue;
                std::string k = trim(d.substr(0, c)), v = trim(d.substr(c + 1));
                if (k.compare(0, 2, "--") != 0) continue;
                double px;
                if (isHexColor(v)) tokens += " " + cssIdent(k.substr(2)) + "=" + v;
                else if (cssPx(v, px) && v.find_first_not_of("0123456789.pxremt-") == std::string::npos) tokens += " " + cssIdent(k.substr(2)) + "=" + json::numStr(px);
                else tokens += " " + cssIdent(k.substr(2)) + "=\"" + v + "\"";
            }
            continue;
        }
        // محدِّدات مفصولة بفاصلة: .a, .b { … }
        std::string attrs;
        for (auto& d : splitTop(body, ';')) {
            size_t c = d.find(':'); if (c == std::string::npos) continue;
            cssDecl(d.substr(0, c), d.substr(c + 1), attrs, R.warnings, sel);
        }
        for (auto& one : splitTop(sel, ',')) {
            if (one.find(':') != std::string::npos || one.find(' ') != std::string::npos || one.find('>') != std::string::npos || one.find('[') != std::string::npos || one.find('#') != std::string::npos || one.find('+') != std::string::npos) {
                R.warnings.push_back("المحدّد `" + one + "` غير مدعوم أصلياً (يدعم indsin: .class وعناصر button/input/p/span/label/h1-h6 فقط؛ يبقى في CSS الويب)");
                continue;
            }
            if (one[0] == '.') {
                std::string nm = one.substr(1);
                if (nm.find('.') != std::string::npos) { R.warnings.push_back("المحدّد `" + one + "` (فئات متعددة) غير مدعوم"); continue; }
                styles += "<Style#" + cssIdent(nm) + attrs + " /> ";
            } else {
                static const std::map<std::string, std::string> el = {{"button", "Button"}, {"input", "Input"}, {"p", "Text"}, {"span", "Text"}, {"label", "Text"},
                    {"h1", "Text"}, {"h2", "Text"}, {"h3", "Text"}, {"h4", "Text"}, {"h5", "Text"}, {"h6", "Text"}};
                auto it = el.find(lowerStr(one));
                if (it == el.end()) { R.warnings.push_back("المحدّد `" + one + "` غير مدعوم أصلياً"); continue; }
                styles += "<Style for=\"" + it->second + "\"" + attrs + " /> ";
            }
        }
    }
    (void)libName;
    if (!tokens.empty()) R.markup += "<Tokens" + tokens + " /> ";
    R.markup += styles;
    return R;
}

// ───────────────────────────── مكتبات Native (cpp/c#) ─────────────────────────────
inline int hostRegisterFn(IndsinHost*, const char* lib, const char* name, indsin_native_fn fn, void* user) {
    if (!lib || !name || !fn) return 1;
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    for (auto& n : s.natives) if (n.lib == lib && n.name == name) { n.fn = fn; n.user = user; return 0; }
    s.natives.push_back({lib, name, fn, user});
    return 0;
}
inline void hostLog(IndsinHost*, int level, const char* msg) { diag(level, "native", msg ? msg : ""); }
inline const IndsinHostApi* hostApi() {
    static const IndsinHostApi api = {INDSIN_PLUGIN_ABI, (uint32_t)sizeof(IndsinHostApi), &hostRegisterFn, &hostLog};
    return &api;
}
inline bool activateStatic(const std::string& lib) {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    auto it = s.staticInits.find(lib);
    if (it == s.staticInits.end()) return false;
    if (s.staticDone.insert(lib).second) it->second(hostApi(), nullptr);
    return true;
}
inline bool loadShared(const std::string& path, std::string& err) {
#ifdef INDSIN_LIB_DYNAMIC
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
#ifdef _WIN32
    HMODULE h = LoadLibraryA(path.c_str());
    if (!h) { err = "LoadLibrary failed: " + path; return false; }
    auto init = (indsin_plugin_init_t)GetProcAddress(h, INDSIN_PLUGIN_INIT_SYMBOL);
#else
    void* h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) { err = dlerror() ? dlerror() : "dlopen failed"; return false; }
    auto init = (indsin_plugin_init_t)dlsym(h, INDSIN_PLUGIN_INIT_SYMBOL);
#endif
    if (!init) { err = "الرمز " INDSIN_PLUGIN_INIT_SYMBOL " غير مصدَّر من " + path; return false; }
    if (init(hostApi(), nullptr) != 0) { err = "فشلت تهيئة الـ plugin: " + path; return false; }
    s.handles.push_back((void*)h);
    return true;
#else
    (void)path; err = "التحميل الديناميكي غير متاح على هذه المنصة — استعمل INDSIN_PLUGIN_STATIC وابنِ الـ plugin مع التطبيق";
    return false;
#endif
}

// ───────────────────────────── تحليل المكتبة ─────────────────────────────
inline std::string sourceLang(const std::string& l) {
    std::string x = lowerStr(l);
    if (x == "c" || x == "c++" || x == "cxx") return "cpp";
    if (x == "c#" || x == "csharp" || x == "cs") return "cs";
    if (x == "javascript") return "js";
    if (x == "typescript") return "ts";
    if (x == "indsin" || x == "inss" || x == "inson") return "indsin";
    return x;
}
inline std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> r; std::string cur;
    for (char c : s) { if (c == ',' || std::isspace((unsigned char)c)) { if (!cur.empty()) r.push_back(cur); cur.clear(); } else cur += c; }
    if (!cur.empty()) r.push_back(cur);
    return r;
}
inline Source mkSource(const std::string& lang, const std::string& path, const std::string& dir) {
    Source s; s.lang = sourceLang(lang);
    s.path = path.empty() ? "" : normalizePath(joinPath(dir, path));
    return s;
}

inline Library parseInss(const std::string& text, const std::string& file) {
    Library L; L.format = "inss"; L.file = file; L.dir = dirOf(file);
    bool sawHeader = false;
    L.markup = scanTags(text, {"Library", "Require", "Native", "Use"}, [&](const TagHead& t, int line) {
        if (t.name == "Library") {
            if (sawHeader) throw LibError{"<Library> مكرَّر في " + baseName(file), line};
            sawHeader = true;
            L.name = !t.id.empty() ? t.id : t.attr("name");
            L.version = t.attr("version", "0.0.0"); L.title = t.attr("title"); L.description = t.attr("description");
            L.license = t.attr("license"); if (t.has("author")) L.authors.push_back(t.attr("author"));
        } else if (t.name == "Require" || t.name == "Use") {
            std::string r = t.attr("lib", t.attr("src"));
            if (r.empty()) throw LibError{"<" + t.name + "> يحتاج lib=\"…\" أو src=\"…\"", line};
            L.deps.push_back({r, t.attr("version")});
        } else { // Native
            std::string lang = sourceLang(t.attr("lang"));
            if (lang.empty() || lang == "true") throw LibError{"<Native> يحتاج lang=\"rin|css|cpp|cs|js|ts|indsin\"", line};
            Source s = mkSource(lang, t.attr("src"), L.dir);
            s.import = t.attr("import"); s.shared = t.has("shared") ? normalizePath(joinPath(L.dir, t.attr("shared"))) : "";
            s.out = t.has("out") ? normalizePath(joinPath(L.dir, t.attr("out"))) : "";
            s.exports = splitList(t.attr("exports"));
            L.sources.push_back(s);
        }
        return true;
    });
    if (!sawHeader) throw LibError{"الملف " + baseName(file) + " لا يحوي <Library#name version=\"…\" /> (مطلوب في .inss)", 1};
    if (L.name.empty()) throw LibError{"<Library> بلا اسم (استعمل <Library#name …/>)", 1};
    // أسماء المُصدَّرات (للأداة)
    scanTags(L.markup, {"Define", "Style", "Tokens", "Theme", "Effect", "Fun"}, [&](const TagHead& t, int) {
        if (t.name == "Define") L.components.push_back(t.id);
        else if (t.name == "Style" && !t.id.empty()) L.styles.push_back(t.id);
        else if (t.name == "Tokens") for (auto& a : t.attrs) L.tokens.push_back(a.first);
        else if (t.name == "Theme") L.themes.push_back(t.id);
        else if (t.name == "Effect") L.effects.push_back(t.id);
        else if (t.name == "Fun") L.functions.push_back(t.id);
        return false;
    });
    return L;
}

inline void srcFromJson(const json::Value& e, Library& L) {
    if (!e.isObj()) throw LibError{"عنصر في sources يجب أن يكون كائناً {lang, path}", 0};
    std::string lang = sourceLang(e.strOr("lang"));
    if (lang.empty()) throw LibError{"عنصر في sources بلا lang", 0};
    Source s = mkSource(lang, e.strOr("path"), L.dir);
    s.import = e.strOr("import");
    if (!e.strOr("shared").empty()) s.shared = normalizePath(joinPath(L.dir, e.strOr("shared")));
    if (!e.strOr("out").empty()) s.out = normalizePath(joinPath(L.dir, e.strOr("out")));
    if (const json::Value* ex = e.get("exports")) { if (ex->isArr()) for (auto& x : ex->a) if (x.isStr()) s.exports.push_back(x.s); }
    L.sources.push_back(s);
}

inline Library parseInson(const std::string& text, const std::string& file) {
    Library L; L.format = "inson"; L.file = file; L.dir = dirOf(file);
    json::Value root;
    try { root = json::parse(text); }
    catch (const json::ParseError& e) { throw LibError{std::string("JSON غير صالح في ") + baseName(file) + ": " + e.what(), e.line}; }
    if (!root.isObj()) throw LibError{"جذر .inson يجب أن يكون كائناً { … }", 1};
    L.name = root.strOr("name");
    if (L.name.empty()) throw LibError{"الحقل name مطلوب في " + baseName(file), 1};
    L.version = root.strOr("version", "0.0.0"); L.title = root.strOr("title"); L.description = root.strOr("description"); L.license = root.strOr("license");
    if (const json::Value* a = root.get("authors")) { if (a->isArr()) for (auto& x : a->a) if (x.isStr()) L.authors.push_back(x.s); }
    if (const json::Value* a = root.get("author")) { if (a->isStr()) L.authors.push_back(a->s); }
    if (const json::Value* r = root.get("requires")) {
        if (r->isObj()) for (auto& kv : r->o) L.deps.push_back({kv.first, kv.second.isStr() ? kv.second.s : ""});
        else if (r->isArr()) for (auto& x : r->a) if (x.isStr()) L.deps.push_back({x.s, ""});
    }
    std::string m;
    auto ctx = [&](const std::string& what) { return baseName(file) + ":" + what; };
    if (const json::Value* t = root.get("tokens")) {
        if (!t->isObj()) throw LibError{"tokens يجب أن يكون كائناً", 0};
        m += "<Tokens" + attrsOf(*t, {}, ctx("tokens")) + " /> ";
        L.tokens = keysOf(t);
    }
    if (const json::Value* st = root.get("styles")) {
        if (!st->isObj()) throw LibError{"styles يجب أن يكون كائناً", 0};
        for (auto& kv : st->o) {
            if (!kv.second.isObj()) throw LibError{"النمط " + kv.first + " يجب أن يكون كائناً", 0};
            const bool forType = kv.first.compare(0, 4, "for:") == 0;
            std::string head = forType ? "<Style for=\"" + kv.first.substr(4) + "\"" : "<Style#" + cssIdent(kv.first);
            m += head + attrsOf(kv.second, {}, ctx("styles." + kv.first)) + " /> ";
            if (!forType) L.styles.push_back(cssIdent(kv.first));
        }
    }
    if (const json::Value* cs = root.get("components")) {
        if (!cs->isObj()) throw LibError{"components يجب أن يكون كائناً", 0};
        for (auto& kv : cs->o) {
            const json::Value& c = kv.second;
            if (!c.isObj()) throw LibError{"المكوّن " + kv.first + " يجب أن يكون كائناً {props, body}", 0};
            std::string body = c.strOr("body");
            if (body.empty()) throw LibError{"المكوّن " + kv.first + " بلا body", 0};
            std::string head = "<Define#" + kv.first, rules;
            if (const json::Value* p = c.get("props")) {
                if (!p->isObj()) throw LibError{"props للمكوّن " + kv.first + " يجب أن يكون كائناً", 0};
                for (auto& pv : p->o) {
                    if (pv.second.isObj()) { // {default, required, type, enum}
                        const json::Value* d = pv.second.get("default");
                        head += " " + pv.first + "=" + (d ? attrVal(*d, ctx(kv.first + "." + pv.first)) : "\"\"");
                        std::string r = "<Prop name=\"" + pv.first + "\"";
                        if (const json::Value* q = pv.second.get("required")) if (q->isBool() && q->b) r += " required";
                        if (!pv.second.strOr("type").empty()) r += " type=" + pv.second.strOr("type");
                        if (!pv.second.strOr("enum").empty()) r += " enum=\"" + pv.second.strOr("enum") + "\"";
                        rules += r + " />";
                    } else head += " " + pv.first + "=" + attrVal(pv.second, ctx(kv.first + "." + pv.first));
                }
            }
            m += head + ">" + rules + body + "</Define> ";
            L.components.push_back(kv.first);
        }
    }
    if (const json::Value* th = root.get("themes")) {
        if (!th->isObj()) throw LibError{"themes يجب أن يكون كائناً", 0};
        for (auto& kv : th->o) {
            m += "<Theme#" + kv.first + attrsOf(kv.second, {}, ctx("themes." + kv.first)) + " /> ";
            L.themes.push_back(kv.first);
        }
    }
    if (const json::Value* ef = root.get("effects")) {
        if (!ef->isObj()) throw LibError{"effects يجب أن يكون كائناً", 0};
        for (auto& kv : ef->o) {
            m += "<Effect#" + kv.first + attrsOf(kv.second, {}, ctx("effects." + kv.first)) + " /> ";
            L.effects.push_back(kv.first);
        }
    }
    if (const json::Value* fs = root.get("functions")) { // دوال Rin مضمّنة: { name: {params, body} }
        if (!fs->isObj()) throw LibError{"functions يجب أن يكون كائناً", 0};
        for (auto& kv : fs->o) {
            m += "<Fun#" + kv.first + " params=\"" + kv.second.strOr("params") + "\">" + kv.second.strOr("body") + "</Fun> ";
            L.functions.push_back(kv.first);
        }
    }
    if (const json::Value* r = root.get("rin")) { if (r->isStr()) m += "<Rin>" + r->s + "</Rin> "; }
    L.markup = m;
    if (const json::Value* s = root.get("sources")) {
        if (!s->isArr()) throw LibError{"sources يجب أن يكون مصفوفة", 0};
        for (auto& e : s->a) srcFromJson(e, L);
    }
    return L;
}

// ───────────────────────────── البحث والتحميل ─────────────────────────────
inline std::vector<std::string> searchRoots(const std::string& fromDir) {
    auto& s = state();
    std::vector<std::string> roots;
    auto add = [&](const std::string& d) { if (!d.empty() && std::find(roots.begin(), roots.end(), d) == roots.end()) roots.push_back(d); };
    add(fromDir);
    add(s.baseDir);
    for (auto& p : s.searchPaths) add(p);
    if (const char* e = std::getenv("INDSIN_LIB_PATH")) {
        std::string v = e, cur;
#ifdef _WIN32
        const char sep = ';';
#else
        const char sep = ':';
#endif
        for (char c : v) { if (c == sep) { add(cur); cur.clear(); } else cur += c; }
        add(cur);
    }
    return roots;
}
inline std::string resolve(const std::string& ref, const std::string& fromDir, std::vector<std::string>* tried = nullptr) {
    auto probe = [&](const std::string& p) { if (tried) tried->push_back(p); return fileExists(p); };
    const bool pathLike = ref.find('/') != std::string::npos || ref.find('\\') != std::string::npos || isLibraryFile(ref);
    std::vector<std::string> cands;
    if (isAbs(ref)) cands.push_back(ref);
    else for (auto& r : searchRoots(fromDir.empty() ? "." : fromDir)) {
        if (pathLike) cands.push_back(joinPath(r, ref));
        else for (const char* sub : {"", "libs/", "indsin_libs/", "lib/"}) {
            std::string b = joinPath(r, std::string(sub) + ref);
            cands.push_back(b + ".inson"); cands.push_back(b + ".inss");
            cands.push_back(b + "/index.inson"); cands.push_back(b + "/index.inss");
            cands.push_back(b + "/" + ref + ".inson"); cands.push_back(b + "/" + ref + ".inss");
        }
    }
    for (auto& c : cands) if (probe(c)) return normalizePath(c);
    return "";
}

inline const Library& parseFile(const std::string& path) {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    long long mt = 0;
    if (!fileExists(path, &mt)) throw LibError{"المكتبة غير موجودة: " + path, 0};
    auto it = s.cache.find(path);
    if (it != s.cache.end() && it->second.first == mt) return it->second.second;
    bool ok = false; std::string text = readFile(path, &ok);
    if (!ok) throw LibError{"تعذّرت قراءة " + path, 0};
    Library L = extOf(path) == "inson" ? parseInson(text, path) : parseInss(text, path);
    s.cache[path] = {mt, std::move(L)};
    return s.cache[path].second;
}

struct Bundle {
    std::string markup;                  // مسطَّح، جاهز للحقن قبل مصدر المستخدم (بلا أسطر جديدة)
    std::vector<std::string> names;      // أسماء المكتبات بترتيب التحميل
};

inline std::string rinImportMarkup(const std::string& what) { return "<Rin>@import \"" + what + "\";</Rin> "; }

// يطبّق مصادر المكتبة (كل لغة بدورها): يعيد وسوماً إضافية، وآثار جانبية (CSS/JS للويب، دوال أصلية).
inline std::string applySources(const Library& L) {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    std::string extra;
    const bool first = s.processed.insert(L.file).second;
    for (const Source& src : L.sources) {
        const std::string& lg = src.lang;
        if (lg == "indsin") {
            if (src.path.empty()) throw LibError{"مصدر indsin بلا path في " + L.name, 0};
            if (!isLibraryFile(src.path)) {
                bool ok = false; std::string t = readFile(src.path, &ok);
                if (!ok) throw LibError{"تعذّرت قراءة " + src.path, 0};
                extra += t + " "; // قطعة وسوم خام
            } // الأجزاء .inss/.inson تُحمَّل كاعتماديات (انظر load)
        } else if (lg == "rin") {
            if (!src.import.empty()) extra += rinImportMarkup(src.import);
            else if (!src.path.empty()) {
                if (!fileExists(src.path)) throw LibError{"ملف Rin غير موجود: " + src.path + " (المكتبة " + L.name + ")", 0};
                extra += rinImportMarkup(src.path);
            } else throw LibError{"مصدر rin يحتاج path أو import في " + L.name, 0};
        } else if (lg == "css") {
            bool ok = false; std::string t = readFile(src.path, &ok);
            if (!ok) throw LibError{"ملف CSS غير موجود: " + src.path + " (المكتبة " + L.name + ")", 0};
            CssResult r = cssToMarkup(t, L.name);
            extra += r.markup + " ";
            if (first) {
                for (auto& w : r.warnings) diag(1, L.name, baseName(src.path) + ": " + w);
                s.webCss += "/* " + L.name + ": " + baseName(src.path) + " */\n" + t + "\n";
            }
        } else if (lg == "js" || lg == "ts") {
            std::string p = lg == "ts" ? (!src.out.empty() ? src.out : [&] { std::string q = src.path; size_t k = q.rfind('.'); return (k == std::string::npos ? q : q.substr(0, k)) + ".js"; }()) : src.path;
            bool ok = false; std::string t = readFile(p, &ok);
            if (!ok) {
                if (lg == "ts") throw LibError{"لم يُوجَد ناتج TypeScript المبني: " + p + " — شغّل `indsinlib build " + L.dir + "` (يستدعي tsc) أو حدّد out=", 0};
                throw LibError{"ملف JS غير موجود: " + p + " (المكتبة " + L.name + ")", 0};
            }
            if (first) s.webJs.push_back({L.name, t});
        } else if (lg == "cpp") {
            if (!first) continue;
            bool done = activateStatic(L.name);
            if (!done) {
                std::vector<std::string> cands;
                if (!src.shared.empty()) cands.push_back(src.shared);
                else if (!src.path.empty()) {
                    std::string stem = src.path.substr(0, src.path.rfind('.'));
                    std::string d = dirOf(src.path), b = baseName(stem);
                    for (const char* ext : {".so", ".dylib", ".dll"}) { cands.push_back(stem + ext); cands.push_back(joinPath(d, "lib" + b + ext)); }
                }
                std::string found;
                for (auto& c : cands) if (fileExists(c)) { found = c; break; }
                if (found.empty()) diag(1, L.name, "دوال cpp غير متاحة: لا plugin ساكن مسجَّل باسم `" + L.name + "` ولا مكتبة مشتركة مبنية (ابنِها بـ `indsinlib build`)");
                else if (!nativeAllowed()) diag(1, L.name, "تجاهل المكتبة المشتركة " + baseName(found) + ": تحميل الشيفرة الأصلية يحتاج INDSIN_ALLOW_NATIVE=1 أو --allow-native");
                else { std::string err; if (!loadShared(found, err)) diag(2, L.name, err); }
            }
        } else if (lg == "cs") {
            if (first) diag(0, L.name, "دوال c# تُسجَّل من مضيف .NET عبر IndsinLibrary (bindings/dotnet) قبل إنشاء الجلسة");
        } else throw LibError{"لغة مصدر غير معروفة `" + lg + "` في المكتبة " + L.name + " (المدعوم: indsin rin css cpp cs js ts)", 0};
    }
    return extra;
}

inline void loadInto(const std::string& ref, const std::string& fromDir, std::vector<std::string>& chain, std::set<std::string>& done, Bundle& B, int line) {
    std::vector<std::string> tried;
    std::string path = resolve(ref, fromDir, &tried);
    if (path.empty()) {
        std::string msg = "المكتبة `" + ref + "` غير موجودة. جرّبتُ:";
        size_t k = 0; for (auto& t : tried) { if (++k > 6) { msg += " …"; break; } msg += "\n  " + t; }
        throw LibError{msg, line};
    }
    if (std::find(chain.begin(), chain.end(), path) != chain.end()) {
        std::string c; for (auto& p : chain) c += baseName(p) + " → ";
        throw LibError{"اعتماد دائري بين المكتبات: " + c + baseName(path), line};
    }
    if (done.count(path)) return;
    const Library* Lp;
    try { Lp = &parseFile(path); }
    catch (LibError& e) { if (!e.line) e.line = line; throw; }
    Library L = *Lp; // نسخة: الذاكرة المخبَّأة قد تتغيّر
    chain.push_back(path);
    try {
        for (auto& d : L.deps) {
            loadInto(d.ref, L.dir, chain, done, B, line);
            if (!d.constraint.empty()) {
                std::string dpath = resolve(d.ref, L.dir);
                const Library& D = parseFile(dpath);
                if (!satisfies(D.version, d.constraint))
                    throw LibError{"المكتبة `" + L.name + "` تتطلّب `" + D.name + "` " + d.constraint + " لكن المثبَّتة " + D.version, line};
            }
        }
        // أجزاء indsin (.inss/.inson) المذكورة في sources تُحمَّل كاعتماديات
        for (auto& sc : L.sources) if (sc.lang == "indsin" && isLibraryFile(sc.path)) loadInto(sc.path, L.dir, chain, done, B, line);
        std::string extra;
        try { extra = applySources(L); }
        catch (LibError& e) { if (!e.line) e.line = line; throw; }
        B.markup += flatten(L.markup) + " " + flatten(extra) + " ";
    } catch (...) { chain.pop_back(); throw; }
    chain.pop_back();
    done.insert(path);
    B.names.push_back(L.name);
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    if (!s.loadedVersion.count(L.name)) s.loadedOrder.push_back(L.name);
    s.loadedVersion[L.name] = L.version;
}

// يوسّع <Use lib="…" /> و<Import src="x.inss|x.inson" /> في مصدر المستخدم: يحذف الوسوم (محافظاً على الأسطر) ويعيد المصدر
// مسبوقاً بوسوم المكتبات (مسطّحة بلا '\n'). يرمي LibError(message, line).
inline std::string expandUses(const std::string& source) {
    if (source.find("<Use") == std::string::npos && source.find(".inss") == std::string::npos && source.find(".inson") == std::string::npos) return source;
    Bundle B; std::vector<std::string> chain; std::set<std::string> done;
    std::string out = scanTags(source, {"Use", "Import"}, [&](const TagHead& t, int line) {
        std::string ref;
        if (t.name == "Use") {
            ref = t.attr("lib", t.attr("src"));
            if (ref.empty() || ref == "true") throw LibError{"<Use> يحتاج lib=\"اسم\" أو src=\"مسار\"", line};
        } else {
            ref = t.attr("src");
            if (!isLibraryFile(ref)) return false; // استيراد Rin عادي: يبقى كما هو
        }
        loadInto(ref, state().baseDir.empty() ? "." : state().baseDir, chain, done, B, line);
        return true;
    });
    if (B.markup.empty()) return out;
    return B.markup + out;
}

// ───────────────────────────── مخرجات الويب ─────────────────────────────
struct WebAssets {
    std::string css, js;
    std::vector<std::string> libs; // أسماء المكتبات التي لها JS (تُعرَّف كمتغيّرات عامة في الصفحة)
};
inline WebAssets webAssets() {
    auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu);
    WebAssets w; w.css = s.webCss;
    for (auto& j : s.webJs) {
        w.js += "(function(Indsin){\n" + j.code + "\n})(IN);\n";
        if (std::find(w.libs.begin(), w.libs.end(), j.lib) == w.libs.end()) w.libs.push_back(j.lib);
    }
    return w;
}

} // namespace lib
} // namespace indsin

// تعريف دالة التسجيل الساكن (C ABI) — يستدعيها INDSIN_PLUGIN_STATIC وقت بدء البرنامج.
extern "C" inline void indsin_plugin_register_static(const char* lib, indsin_static_init_t init) {
    auto& s = indsin::lib::state();
    std::lock_guard<std::recursive_mutex> g(s.mu);
    if (lib && init) s.staticInits[lib] = init;
}
