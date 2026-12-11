// ============================================================================
//  rin_3d_preproc.h — كتل المجسّمات لمكتبة 3d:   @make.<شكل> "<اسم>" … .end;
//
//  تعمل قبل التحليل المفرداتي (يستدعيها Lexer بعد piano)، وفقط إن كان المصدر يستورد 3d:
//      @import "3d";   أو   @import "lib/3d.og.rin";
//
//  كل سطر يتحوّل في مكانه (عدد الأسطر محفوظ ⇒ أرقام الأخطاء صحيحة):
//      @make.cube "Box"          ⇒  let Box = d3_begin("cube", "Box");
//          size: 2               ⇒      d3_set(nil, "size", 2);
//          position: (0, 1, 0)   ⇒      d3_set(nil, "position", [0, 1, 0]);
//          rotation: (a, b * 2, 0)⇒     d3_set(nil, "rotation", [a, b * 2, 0]);
//      .end;                     ⇒  d3_end();
//
//  - القيم تعابير Rin كاملة (متغيرات، دوال مثل d3_hsl(...))، والصف (a, b, c) يصير قائمة.
//  - الكتل تتداخل: @make.cube داخل @make.group يصير ابناً لها (يتتبّعه d3_begin).
//  - أي سطر آخر داخل الكتلة (مثل let x = 2;) يمرّ كما هو: كود Rin عادي.
//  - الأسماء العربية للأشكال والخصائص مقبولة (@make.مكعب "صندوق" · حجم: 2).
//  - لا يلمس @make.Name / @make.(name) الخاصة بالحاويات: الشكل يجب أن يكون من القائمة أدناه
//    ويتبعه اسم بين علامتي تنصيص أو نهاية السطر.
//  - الربط بـ let يحدث فقط إن كان الاسم معرّفاً لاتينياً صالحاً وليس كلمة محجوزة.
// ============================================================================
#pragma once
#include <cctype>
#include <string>
#include <vector>

namespace rin3d {

inline bool idCh(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

inline bool isKind(const std::string& k) {
    static const char* kinds[] = {
        "cube", "box", "sphere", "ball", "cylinder", "cone", "pyramid", "plane", "floor", "torus", "ring",
        "group", "camera", "light", "scene",
        "مكعب", "صندوق", "كرة", "أسطوانة", "اسطوانة", "مخروط", "هرم", "مستوى", "أرضية", "حلقة",
        "مجموعة", "كاميرا", "ضوء", "مشهد"};
    for (const char* x : kinds) if (k == x) return true;
    return false;
}

inline bool isRinKeyword(const std::string& w) {
    static const char* kw[] = {"let", "fun", "if", "else", "while", "for", "in", "return", "break", "continue",
                               "true", "false", "nil", "and", "or", "not", "print", "class", "new", "this",
                               "import", "warp", "match", "case", "try", "catch", "throw", "const", "var"};
    for (const char* x : kw) if (w == x) return true;
    return false;
}

inline bool isAsciiIdent(const std::string& w) {
    if (w.empty() || std::isdigit((unsigned char)w[0])) return false;
    for (unsigned char c : w) if (!(std::isalnum(c) || c == '_')) return false;
    return !isRinKeyword(w);
}

inline std::string esc(const std::string& v) {
    std::string o;
    for (char ch : v) { if (ch == '\\' || ch == '"') o += '\\'; o += ch; }
    return o;
}

inline std::string rtrim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    return s;
}

// نهاية سلسلة نصية تبدأ عند i (علامة " أو ')
inline size_t skipString(const std::string& s, size_t i) {
    char q = s[i++];
    while (i < s.size() && s[i] != q) { if (s[i] == '\\') ++i; ++i; }
    return i < s.size() ? i + 1 : s.size();
}

// يحذف تعليق // في آخر السطر (خارج النصوص) والفواصل الختامية ; أو ,
inline std::string cleanValue(const std::string& v0) {
    std::string v;
    for (size_t i = 0; i < v0.size();) {
        if (v0[i] == '"' || v0[i] == '\'') { size_t e = skipString(v0, i); v.append(v0, i, e - i); i = e; continue; }
        if (v0[i] == '/' && i + 1 < v0.size() && v0[i + 1] == '/') break;
        v += v0[i++];
    }
    v = rtrim(v);
    while (!v.empty() && (v.back() == ';' || v.back() == ',')) v = rtrim(v.substr(0, v.size() - 1));
    size_t a = v.find_first_not_of(" \t");
    return a == std::string::npos ? std::string() : v.substr(a);
}

// (a, b, c) ⇒ [a, b, c] إن كان القوس يغلّف القيمة كلها وفيه فاصلة على مستواه الأعلى
inline std::string tupleToList(const std::string& v) {
    if (v.size() < 2 || v.front() != '(') return v;
    int depth = 0;
    bool topComma = false;
    for (size_t i = 0; i < v.size();) {
        char c = v[i];
        if (c == '"' || c == '\'') { i = skipString(v, i); continue; }
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') {
            --depth;
            if (depth == 0 && i != v.size() - 1) return v;  // القوس الأول يُغلق قبل النهاية
        } else if (c == ',' && depth == 1) topComma = true;
        ++i;
    }
    if (!topComma) return v;
    return "[" + v.substr(1, v.size() - 2) + "]";
}

// ترويسة كتلة؟  @make.<kind> ["<name>"]  — يُرجع true ويملأ kind/name
inline bool parseHeader(const std::string& line, size_t k, std::string& kind, std::string& name) {
    static const std::string tag = "@make.";
    if (line.compare(k, tag.size(), tag) != 0) return false;
    size_t p = k + tag.size(), q = p;
    while (q < line.size() && idCh((unsigned char)line[q])) ++q;
    kind = line.substr(p, q - p);
    if (!isKind(kind)) return false;
    while (q < line.size() && (line[q] == ' ' || line[q] == '\t')) ++q;
    if (q < line.size() && line[q] == '"') {
        size_t e = skipString(line, q);
        name = line.substr(q + 1, e - q - 2);
        q = e;
    } else {
        name = kind;
    }
    while (q < line.size() && (line[q] == ' ' || line[q] == '\t' || line[q] == '{' || line[q] == ':' || line[q] == '\r')) ++q;
    if (q < line.size() && !(line[q] == '/' && q + 1 < line.size() && line[q + 1] == '/')) return false;  // بقية غير متوقعة
    return true;
}

inline bool usesLib(const std::string& s) {
    return (s.find("@import \"3d\"") != std::string::npos || s.find("@import \"lib/3d.og.rin\"") != std::string::npos) &&
           s.find("@make.") != std::string::npos;
}

inline std::string expandBlocks(const std::string& s) {
    if (!usesLib(s)) return s;
    std::string out;
    out.reserve(s.size() + 256);
    int depth = 0;
    size_t i = 0, n = s.size();
    while (i <= n) {
        size_t le = s.find('\n', i);
        if (le == std::string::npos) le = n;
        std::string line = s.substr(i, le - i);
        size_t k = line.find_first_not_of(" \t");
        std::string indent = k == std::string::npos ? line : line.substr(0, k);
        std::string kind, name, emitted;
        bool done = false;
        if (k != std::string::npos) {
            if (parseHeader(line, k, kind, name)) {
                std::string call = "d3_begin(\"" + esc(kind) + "\", \"" + esc(name) + "\");";
                emitted = indent + (isAsciiIdent(name) ? "let " + name + " = " + call : call);
                ++depth;
                done = true;
            } else if (depth > 0) {
                std::string rest = rtrim(line.substr(k));
                if (rest == ".end" || rest == ".end;" || rest.compare(0, 6, ".end; ") == 0 || rest.compare(0, 7, ".end //") == 0 ||
                    rest.compare(0, 7, ".end;//") == 0) {
                    emitted = indent + "d3_end();";
                    --depth;
                    done = true;
                } else if (rest.compare(0, 2, "//") != 0) {
                    size_t q = k;
                    while (q < line.size() && idCh((unsigned char)line[q])) ++q;
                    size_t c = q;
                    while (c < line.size() && (line[c] == ' ' || line[c] == '\t')) ++c;
                    if (q > k && c < line.size() && line[c] == ':' && (c + 1 >= line.size() || line[c + 1] != ':')) {
                        std::string key = line.substr(k, q - k);
                        std::string val = tupleToList(cleanValue(line.substr(c + 1)));
                        if (val.empty()) val = "true";
                        emitted = indent + "d3_set(nil, \"" + esc(key) + "\", " + val + ");";
                        done = true;
                    }
                }
            }
        }
        out += done ? emitted : line;
        if (le >= n) break;
        out += '\n';
        i = le + 1;
    }
    return out;
}

}  // namespace rin3d
