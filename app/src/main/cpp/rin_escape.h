#pragma once
// ═════════════════════════════════════════════════════════════════════════════
//  rin_escape.h — نظام رموز وحروف الهروب (escape sequences) الموحّد في لغة Rin
//
//  ملف رأسي واحد بلا أي اعتماد على بقية المحرّك، يستعمله:
//    • rin_lexer.cpp  : النصوص "..." والنصوص القالبية `...` ومواصفات التنسيق ${x:...}
//    • rinc.cpp       : مترجم Rin الأصلي (نفس القواعد حرفياً)
//    • rin_extra_natives15.cpp : الدوال unescape/escape/ansi/charByName/... وقت التشغيل
//  فلا يوجد سوى مصدر حقيقة واحد لما يعنيه كل تسلسل. التوثيق الكامل: docs/ESCAPES.md
//
//  قاعدة التوافق الخلفي (لم تتغير): أي تسلسل غير معروف أو غير صالح (مثل \q أو \xZZ أو \N{???})
//  يُترك كما كان دائماً — تُحذف الشرطة المائلة ويبقى الحرف التالي حرفياً — فلا ينكسر أي كود قديم.
//
//  ── الجدول الكامل ───────────────────────────────────────────────────────────
//  الكلاسيكية   \n سطر جديد · \t جدولة · \r CR · \0 NUL · \a جرس · \b backspace · \f صفحة جديدة
//               \v جدولة رأسية · \e و \E مفتاح ESC · \" \' \` \\ \/ \$ الحرف نفسه
//  أرقام        \xHH · \x{H H ..} · \uHHHH · \u{H H ..} · \UHHHHHHHH · \0NN (ثماني)
//               \o{..} ثماني · \d{..} عشري · \B{..} ثنائي · \X{HH HH ..} بايتات خام
//               (أزواج surrogate مثل 😀 تُدمج تلقائياً)
//  أسماء        \N{name} · \N{name, name, U+1F600} · \:name: — أكثر من ألف اسم (انظر rin_escape_names.h)
//               \:flag-sa: علم أي دولة · \:key-7: مفتاح مربع · \N{U+0627}
//  ألوان ANSI   \c{red,bold} · \c{#ff8800} · \c{bg:blue} · \c{c208} · \c{/} إعادة ضبط
//  تكرار        \R{20:=}  ← 20 علامة = · \R{3:\:star:} · \s{4} ← 4 فراغات
//  مقاطع        \C{red,bold|نص} (لون ثم إعادة ضبط تلقائية) · \^{up} \_{LOW} · \P{10:نص} \p{10:نص} \M{20,-:نص} (حشو/وسط)
//               \>{rtl} \<{ltr} \A{auto} (عزل اتجاه) · \K{url|نص} رابط الطرفية · \J{} \H{} (JSON/HTML)
//               \G{#f00,#00f|نص} تدرّج · \G{rainbow|نص} · \W{30:نص} التفاف · \I{4:نص} إزاحة · \T{10:نص} قصّ بـ…
//               \#{ar|123} أرقام عربية · \#{fa|..} فارسية · \#{en|..} لاتينية · \#{sep|1234567} فواصل آلاف
//               \Z{نص} يتوسطه خط · \F{abc} عرض كامل · \~{نص} عكس · \Q{نص} اقتباس “ ”
//  فراغ         \s فراغ حقيقي · \z يبتلع كل الفراغات والأسطر التالية · \<سطر جديد> متابعة السطر
// ═════════════════════════════════════════════════════════════════════════════
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <cstdio>
#include "rin_escape_names.h"

namespace rin {
namespace esc {

// ─────────────────────────────── أدوات أساسية ───────────────────────────────

inline void putUtf8(std::string& o, uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}

inline int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
inline bool isWs(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
inline char lowerCh(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

// يفكّ بيانات الكيان: "1F600 200D" → UTF-8 (الجدول يخزّن الرموز كـ hex مفصولة بفراغ)
inline void appendCpString(std::string& out, const char* cps) {
    const char* p = cps;
    while (*p) {
        while (*p == ' ') ++p;
        uint32_t v = 0; bool any = false;
        while (hexVal(*p) >= 0) { v = v * 16 + (uint32_t)hexVal(*p); ++p; any = true; }
        if (any) putUtf8(out, v); else if (*p) ++p;
    }
}

// تطبيع الاسم: أحرف صغيرة، و `_` والفراغ → `-`، وحذف الأطراف
inline std::string normName(const std::string& raw) {
    size_t b = 0, e = raw.size();
    while (b < e && isWs(raw[b])) ++b;
    while (e > b && isWs(raw[e - 1])) --e;
    std::string n;
    for (size_t i = b; i < e; ++i) {
        char c = raw[i];
        if (c == '_' || c == ' ' || c == '\t') c = '-';
        n += lowerCh(c);
    }
    return n;
}

// يحوّل رمزاً مفرداً U+XXXX / 0xXXXX / uXXXX إلى قيمة
inline bool parseUPlus(const std::string& tok, uint32_t& cp) {
    size_t i = 0;
    if (tok.size() > 2 && (tok[0] == 'U' || tok[0] == 'u') && tok[1] == '+') i = 2;
    else if (tok.size() > 2 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) i = 2;
    else return false;
    if (i >= tok.size() || tok.size() - i > 8) return false;
    uint64_t v = 0;
    for (; i < tok.size(); ++i) { int h = hexVal(tok[i]); if (h < 0) return false; v = v * 16 + (uint64_t)h; }
    if (v > 0x10FFFF) return false;
    cp = (uint32_t)v;
    return true;
}

// ───────────────────────────── البحث بالاسم ─────────────────────────────────

// يبحث عن اسم حرف. يدعم: الجدول · U+XXXX · flag-xx (أعلام الدول) · key-N (مفاتيح مربعة)
inline bool lookupName(const std::string& raw, std::string& out) {
    std::string n = normName(raw);
    if (n.empty()) return false;
    uint32_t cp;
    {
        size_t b = 0, e = raw.size();
        while (b < e && isWs(raw[b])) ++b;
        while (e > b && isWs(raw[e - 1])) --e;
        if (parseUPlus(raw.substr(b, e - b), cp)) { putUtf8(out, cp); return true; }
    }
    unsigned lo = 0, hi = kNameTableSize;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        int c = std::strcmp(n.c_str(), kNameTable[mid].name);
        if (c == 0) { appendCpString(out, kNameTable[mid].cps); return true; }
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    // flag-sa → 🇸🇦  (مؤشّران إقليميان)
    if (n.size() == 7 && n.compare(0, 5, "flag-") == 0 && n[5] >= 'a' && n[5] <= 'z' && n[6] >= 'a' && n[6] <= 'z') {
        putUtf8(out, 0x1F1E6 + (uint32_t)(n[5] - 'a'));
        putUtf8(out, 0x1F1E6 + (uint32_t)(n[6] - 'a'));
        return true;
    }
    // key-7 / key-hash / key-star → 7️⃣ #️⃣ *️⃣
    if (n.compare(0, 4, "key-") == 0) {
        std::string k = n.substr(4);
        uint32_t base = 0;
        if (k.size() == 1 && k[0] >= '0' && k[0] <= '9') base = (uint32_t)k[0];
        else if (k == "hash") base = '#';
        else if (k == "star") base = '*';
        if (base) { putUtf8(out, base); putUtf8(out, 0xFE0F); putUtf8(out, 0x20E3); return true; }
    }
    return false;
}

// ───────────────────────────── ألوان وتنسيق ANSI ────────────────────────────

struct Rgb { const char* name; int r, g, b; };
static const Rgb kRgbNames[] = {
    {"orange",255,165,0},{"pink",255,105,180},{"purple",160,32,240},{"brown",150,75,0},{"teal",0,128,128},
    {"gold",255,215,0},{"lime",50,205,50},{"navy",0,0,128},{"maroon",128,0,0},{"olive",128,128,0},
    {"silver",192,192,192},{"coral",255,127,80},{"salmon",250,128,114},{"indigo",75,0,130},{"violet",238,130,238},
    {"crimson",220,20,60},{"turquoise",64,224,208},{"sky",135,206,235},{"mint",152,255,152},{"lavender",230,230,250},
    {"beige",245,245,220},{"khaki",240,230,140},{"tan",210,180,140},{"plum",221,160,221},{"rose",255,0,127},
};

inline bool ansiColorToken(std::string tok, std::vector<std::string>& codes) {
    bool bg = false, bright = false;
    auto strip = [&](const char* pre, bool& flag) {
        size_t l = std::strlen(pre);
        if (tok.compare(0, l, pre) == 0 && tok.size() > l) { tok = tok.substr(l); flag = true; return true; }
        return false;
    };
    bool fgForced = false;
    if (!(strip("bg:", bg) || strip("bg-", bg) || strip("on:", bg) || strip("on-", bg))) strip("fg:", fgForced) || strip("fg-", fgForced);
    if (strip("bright-", bright) || strip("light-", bright) || strip("hi-", bright) || strip("bold-", bright)) {}
    const int base = bg ? 40 : 30;
    // #rgb / #rrggbb
    if (tok.size() > 1 && tok[0] == '#') {
        std::string h = tok.substr(1);
        int r, g, b;
        if (h.size() == 3) { for (char c : h) if (hexVal(c) < 0) return false; r = hexVal(h[0]) * 17; g = hexVal(h[1]) * 17; b = hexVal(h[2]) * 17; }
        else if (h.size() == 6) { for (char c : h) if (hexVal(c) < 0) return false; r = hexVal(h[0]) * 16 + hexVal(h[1]); g = hexVal(h[2]) * 16 + hexVal(h[3]); b = hexVal(h[4]) * 16 + hexVal(h[5]); }
        else return false;
        codes.push_back(std::to_string(bg ? 48 : 38)); codes.push_back("2");
        codes.push_back(std::to_string(r)); codes.push_back(std::to_string(g)); codes.push_back(std::to_string(b));
        return true;
    }
    // c208  → لون 256
    if (tok.size() > 1 && tok[0] == 'c' && tok.size() <= 4) {
        int v = 0; for (size_t i = 1; i < tok.size(); ++i) { if (tok[i] < '0' || tok[i] > '9') { v = -1; break; } v = v * 10 + (tok[i] - '0'); }
        if (v >= 0 && v <= 255) { codes.push_back(std::to_string(bg ? 48 : 38)); codes.push_back("5"); codes.push_back(std::to_string(v)); return true; }
    }
    static const char* basic[] = {"black","red","green","yellow","blue","magenta","cyan","white"};
    for (int i = 0; i < 8; ++i)
        if (tok == basic[i]) { codes.push_back(std::to_string(base + i + (bright ? 60 : 0))); return true; }
    if (tok == "gray" || tok == "grey") { codes.push_back(std::to_string(base + 60)); return true; }
    if (tok == "purple-basic") { codes.push_back(std::to_string(base + 5)); return true; }
    for (const Rgb& c : kRgbNames)
        if (tok == c.name) {
            codes.push_back(std::to_string(bg ? 48 : 38)); codes.push_back("2");
            codes.push_back(std::to_string(c.r)); codes.push_back(std::to_string(c.g)); codes.push_back(std::to_string(c.b));
            return true;
        }
    return false;
}

// "red,bold,bg:#003" → "\x1b[31;1;48;2;0;0;51m"
inline bool ansiSpec(const std::string& spec, std::string& out) {
    std::vector<std::string> codes;
    std::vector<std::string> toks;
    std::string cur;
    for (char ch : spec) {
        if (ch == ',' || ch == ';' || ch == '+' || ch == ' ' || ch == '\t') { if (!cur.empty()) { toks.push_back(cur); cur.clear(); } }
        else cur += lowerCh(ch);
    }
    if (!cur.empty()) toks.push_back(cur);
    if (toks.empty()) { out += "\x1b[0m"; return true; }
    struct St { const char* n; int on, off; };
    static const St styles[] = {
        {"bold",1,22},{"b",1,22},{"dim",2,22},{"faint",2,22},{"italic",3,23},{"i",3,23},{"underline",4,24},{"u",4,24},
        {"blink",5,25},{"rapid",6,25},{"reverse",7,27},{"inverse",7,27},{"invert",7,27},{"hidden",8,28},{"conceal",8,28},
        {"strike",9,29},{"strikethrough",9,29},{"s",9,29},{"double-underline",21,24},{"overline",53,55},{"frame",51,54},
    };
    for (std::string t : toks) {
        if (t == "/" || t == "reset" || t == "r" || t == "0" || t == "off" || t == "end") { codes.push_back("0"); continue; }
        bool off = false;
        if (t.size() > 1 && (t[0] == '/' || t[0] == '!')) { off = true; t = t.substr(1); }
        else if (t.compare(0, 3, "no-") == 0 && t.size() > 3) { off = true; t = t.substr(3); }
        if (off && (t == "fg" || t == "color" || t == "foreground")) { codes.push_back("39"); continue; }
        if (off && (t == "bg" || t == "background")) { codes.push_back("49"); continue; }
        bool hit = false;
        for (const St& s : styles) if (t == s.n) { codes.push_back(std::to_string(off ? s.off : s.on)); hit = true; break; }
        if (hit) continue;
        if (off) return false;
        if (!ansiColorToken(t, codes)) return false;
    }
    out += "\x1b[";
    for (size_t i = 0; i < codes.size(); ++i) { if (i) out += ';'; out += codes[i]; }
    out += 'm';
    return true;
}

// يزيل كل تسلسلات ANSI: CSI (ESC [ ... حرف نهائي) و OSC (ESC ] ... BEL أو ESC \\ — الروابط والعناوين)
inline std::string stripAnsi(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\x1b' && i + 1 < s.size() && s[i + 1] == '[') {
            size_t j = i + 2;
            while (j < s.size() && (unsigned char)s[j] >= 0x20 && (unsigned char)s[j] <= 0x3F) ++j;
            if (j < s.size() && (unsigned char)s[j] >= 0x40 && (unsigned char)s[j] <= 0x7E) { i = j; continue; }
        } else if (s[i] == '\x1b' && i + 1 < s.size() && s[i + 1] == ']') {
            size_t j = i + 2;
            while (j < s.size() && s[j] != '\a' && !(s[j] == '\x1b' && j + 1 < s.size() && s[j + 1] == '\\')) ++j;
            if (j < s.size()) { i = (s[j] == '\a') ? j : j + 1; continue; }
        }
        o += s[i];
    }
    return o;
}

// ───────────── عرض النص في الطرفية: عرض الخلايا الحقيقي (عربي/مركّب/صيني/إيموجي) ─────────────
inline bool decodeUtf8At(const std::string& s, size_t& i, uint32_t& cp);  // تعريفه أدناه

inline int cpWidth(uint32_t cp) {
    if (cp == 0) return 0;
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return 0;
    if ((cp >= 0x300 && cp <= 0x36F) || (cp >= 0x483 && cp <= 0x489) || (cp >= 0x591 && cp <= 0x5BD) ||
        (cp >= 0x610 && cp <= 0x61A) || (cp >= 0x64B && cp <= 0x65F) || cp == 0x670 || (cp >= 0x6D6 && cp <= 0x6DC) ||
        (cp >= 0x6DF && cp <= 0x6E4) || cp == 0x6E7 || cp == 0x6E8 || (cp >= 0x6EA && cp <= 0x6ED) ||
        (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x2069) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0xFEFF || cp == 0x61C || cp == 0xAD || cp == 0x34F || (cp >= 0x1F3FB && cp <= 0x1F3FF))
        return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE6F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1F9FF) ||
        (cp >= 0x1F680 && cp <= 0x1F6FF) || (cp >= 0x20000 && cp <= 0x3FFFD) || cp == 0x2705 || cp == 0x274C ||
        cp == 0x2B50 || cp == 0x26A1 || cp == 0x2728)
        return 2;
    return 1;
}

// عرض النص بخلايا الطرفية (يتجاهل تسلسلات ANSI والأحرف الخفية؛ الإيموجي والصيني = 2)
inline int displayWidth(const std::string& text) {
    std::string s = stripAnsi(text);
    int w = 0;
    for (size_t i = 0; i < s.size();) { uint32_t cp; decodeUtf8At(s, i, cp); w += cpWidth(cp); }
    return w;
}

// حشو إلى عرض معيّن بالمحاذاة: 'l' يسار(بداية) · 'r' · 'c' وسط. لا يقصّ إن كان النص أعرض.
inline std::string fitText(const std::string& s, int width, char align, const std::string& fill) {
    int w = displayWidth(s);
    if (width <= w || fill.empty()) return s;
    int fw = displayWidth(fill); if (fw <= 0) fw = 1;
    int total = width - w;
    int left = align == 'r' ? total : align == 'c' ? total / 2 : 0;
    int right = total - left;
    std::string L, Rr;
    for (int k = 0; k + fw <= left; k += fw) L += fill;
    for (int k = 0; k + fw <= right; k += fw) Rr += fill;
    // إن لم يقبل الحشو القسمة (عرض fill=2) أكمل بفراغات
    for (int k = displayWidth(L); k < left; ++k) L += ' ';
    for (int k = displayWidth(Rr); k < right; ++k) Rr += ' ';
    return L + s + Rr;
}

inline std::string asciiCase(std::string s, bool up) {
    for (char& c : s) { if (up && c >= 'a' && c <= 'z') c = (char)(c - 32); else if (!up && c >= 'A' && c <= 'Z') c = (char)(c + 32); }
    return s;
}
inline std::string htmlEscape(const std::string& s) {
    std::string o;
    for (char c : s) { switch (c) { case '&': o += "&amp;"; break; case '<': o += "&lt;"; break; case '>': o += "&gt;"; break;
        case '"': o += "&quot;"; break; case '\'': o += "&#39;"; break; default: o += c; } }
    return o;
}

// ملفوف نص ببداية ونهاية (عزل اتجاه · رابط ...) — يُستعمل في دوال وقت التشغيل والهروب معاً
inline std::string bidiWrap(const std::string& s, const std::string& dir) {
    std::string o;
    putUtf8(o, dir == "rtl" ? 0x2067 : dir == "ltr" ? 0x2066 : 0x2068);
    o += s; putUtf8(o, 0x2069);
    return o;
}
inline std::string hyperlink(const std::string& url, const std::string& text) {
    return "\x1b]8;;" + url + "\x1b\\" + text + "\x1b]8;;\x1b\\";
}

inline std::string escapeText(const std::string& s, const std::string& mode = "basic");   // تعريفه أدناه

// ───────────────────────── محوِّلات نص إضافية (الجولة 3) ─────────────────────────

// يقسّم النص إلى «عناقيد»: حرف أساس + ما يتبعه من علامات عرضها 0 (تشكيل/دمج)؛ و تسلسلات ANSI عناقيد مستقلة بعرض 0
struct Cluster { std::string text; int width; bool ansi; };
inline std::vector<Cluster> clusters(const std::string& s) {
    std::vector<Cluster> v;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '\x1b' && i + 1 < s.size() && (s[i + 1] == '[' || s[i + 1] == ']')) {
            size_t j = i + 2;
            if (s[i + 1] == '[') {
                while (j < s.size() && (unsigned char)s[j] >= 0x20 && (unsigned char)s[j] <= 0x3F) ++j;
                if (j < s.size() && (unsigned char)s[j] >= 0x40 && (unsigned char)s[j] <= 0x7E) { v.push_back({s.substr(i, j + 1 - i), 0, true}); i = j + 1; continue; }
            } else {
                while (j < s.size() && s[j] != '\a' && !(s[j] == '\x1b' && j + 1 < s.size() && s[j + 1] == '\\')) ++j;
                if (j < s.size()) { size_t e = (s[j] == '\a') ? j + 1 : j + 2; v.push_back({s.substr(i, e - i), 0, true}); i = e; continue; }
            }
        }
        size_t at = i; uint32_t cp; decodeUtf8At(s, i, cp);
        int w = cpWidth(cp);
        if (w == 0 && !v.empty() && !v.back().ansi) { v.back().text.append(s, at, i - at); continue; }   // علامة تلتصق بما قبلها
        v.push_back({s.substr(at, i - at), w, false});
    }
    return v;
}

inline std::string reverseText(const std::string& s) {
    auto cl = clusters(s);
    std::string o;
    for (size_t k = cl.size(); k-- > 0;) o += cl[k].text;
    return o;
}

// يقصّ إلى عرض w بخلايا الطرفية ويضيف ellipsis؛ تسلسلات ANSI تُحفظ وتُغلق بإعادة ضبط إن قُصّ النص
inline std::string truncateWidth(const std::string& s, int w, const std::string& ell) {
    if (displayWidth(s) <= w) return s;
    int ew = displayWidth(ell);
    int room = w - ew; if (room < 0) room = 0;
    std::string o; int used = 0; bool anyAnsi = false;
    for (auto& c : clusters(s)) {
        if (c.ansi) { o += c.text; anyAnsi = true; continue; }
        if (used + c.width > room) break;
        o += c.text; used += c.width;
    }
    if (anyAnsi) o += "\x1b[0m";
    return o + (w >= ew ? ell : std::string());
}

inline std::string indentText(const std::string& s, int n, const std::string& pad = " ") {
    std::string pre; for (int k = 0; k < n; ++k) pre += pad;
    std::string o; size_t b = 0;
    while (true) {
        size_t e = s.find('\n', b);
        std::string line = s.substr(b, e == std::string::npos ? std::string::npos : e - b);
        o += (line.empty() ? line : pre + line);
        if (e == std::string::npos) break;
        o += '\n'; b = e + 1;
    }
    return o;
}

// التفاف الكلمات بحسب عرض الطرفية (الكلمة الأطول من w تُكسر بين الأحرف)
inline std::string wrapText(const std::string& s, int w) {
    if (w < 1) w = 1;
    std::string out; size_t b = 0;
    while (true) {
        size_t e = s.find('\n', b);
        std::string para = s.substr(b, e == std::string::npos ? std::string::npos : e - b);
        std::string line; int lw = 0;
        size_t i = 0;
        auto flush = [&]() { out += line; line.clear(); lw = 0; };
        while (i <= para.size()) {
            size_t sp = para.find(' ', i);
            if (sp == std::string::npos) sp = para.size();
            std::string word = para.substr(i, sp - i);
            int ww = displayWidth(word);
            if (!word.empty() || sp < para.size()) {
                if (ww > w) {   // كلمة أطول من السطر: اكسرها
                    if (lw) { flush(); out += '\n'; }
                    for (auto& c : clusters(word)) {
                        if (lw + c.width > w && lw) { flush(); out += '\n'; }
                        line += c.text; lw += c.width;
                    }
                } else if (lw == 0) { line = word; lw = ww; }
                else if (lw + 1 + ww <= w) { line += ' '; line += word; lw += 1 + ww; }
                else { flush(); out += '\n'; line = word; lw = ww; }
            }
            i = sp + 1;
        }
        flush();
        if (e == std::string::npos) break;
        out += '\n'; b = e + 1;
    }
    return out;
}

// ── الأرقام ──
inline std::string mapDigits(const std::string& s, uint32_t base) {   // ASCII → عربية-هندية (0x660) أو فارسية (0x6F0)
    std::string o;
    for (char c : s) { if (c >= '0' && c <= '9') putUtf8(o, base + (uint32_t)(c - '0')); else o += c; }
    return o;
}
inline std::string toAsciiDigits(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        uint32_t cp; size_t at = i; decodeUtf8At(s, i, cp);
        if (cp >= 0x660 && cp <= 0x669) o += (char)('0' + (cp - 0x660));
        else if (cp >= 0x6F0 && cp <= 0x6F9) o += (char)('0' + (cp - 0x6F0));
        else if (cp == 0x66B) o += '.';
        else if (cp == 0x66C) o += ',';
        else if (cp == 0x60C) o += ',';
        else o.append(s, at, i - at);
    }
    return o;
}
// يدرج فاصل الآلاف في كل سلسلة أرقام ASCII طولها ≥ 4 (الجزء الكسري بعد '.' يُترك)
inline std::string groupThousands(const std::string& s, const std::string& sep) {
    std::string o; size_t i = 0;
    while (i < s.size()) {
        if (s[i] >= '0' && s[i] <= '9' && !(i > 0 && s[i - 1] == '.')) {
            size_t j = i; while (j < s.size() && s[j] >= '0' && s[j] <= '9') ++j;
            std::string run = s.substr(i, j - i);
            if (run.size() >= 4) {
                std::string g; int cnt = 0;
                for (size_t k = run.size(); k-- > 0;) { g = run[k] + g; if (++cnt % 3 == 0 && k > 0) g = sep + g; }
                o += g;
            } else o += run;
            i = j;
        } else if (s[i] == '.' ) {   // أرقام كسر: انسخها كما هي
            o += s[i++];
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') o += s[i++];
        } else o += s[i++];
    }
    return o;
}

// ── تدرّج وألوان قوس قزح (truecolor لكل حرف) ──
struct Col { int r, g, b; };
inline bool parseRgb(const std::string& tok, Col& c) {
    std::string t = tok; for (char& ch : t) ch = lowerCh(ch);
    if (t.size() > 1 && t[0] == '#') {
        std::string h = t.substr(1);
        for (char ch : h) if (hexVal(ch) < 0) return false;
        if (h.size() == 3) { c = {hexVal(h[0]) * 17, hexVal(h[1]) * 17, hexVal(h[2]) * 17}; return true; }
        if (h.size() == 6) { c = {hexVal(h[0]) * 16 + hexVal(h[1]), hexVal(h[2]) * 16 + hexVal(h[3]), hexVal(h[4]) * 16 + hexVal(h[5])}; return true; }
        return false;
    }
    static const Rgb basic[] = {{"black",0,0,0},{"red",255,0,0},{"green",0,170,0},{"yellow",255,255,0},{"blue",0,0,255},{"magenta",255,0,255},{"cyan",0,255,255},{"white",255,255,255},{"gray",128,128,128},{"grey",128,128,128}};
    for (const Rgb& x : basic) if (t == x.name) { c = {x.r, x.g, x.b}; return true; }
    for (const Rgb& x : kRgbNames) if (t == x.name) { c = {x.r, x.g, x.b}; return true; }
    return false;
}
inline Col hsv(double h, double sv, double v) {   // h بالدرجات
    h = h - 360.0 * (int)(h / 360.0); if (h < 0) h += 360;
    double hh = h / 60.0; int i = (int)hh; double f = hh - i;
    double p = v * (1 - sv), q = v * (1 - sv * f), t = v * (1 - sv * (1 - f)), r, g, b;
    switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break;
                     case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
    return {(int)(r * 255 + 0.5), (int)(g * 255 + 0.5), (int)(b * 255 + 0.5)};
}
// stops: ألوان التدرّج (≥2) أو فارغ = قوس قزح. يلوّن كل حرف مرئي بلون مستقل.
inline std::string gradientText(const std::string& text, const std::vector<Col>& stops, bool bg = false) {
    auto cl = clusters(text);
    int n = 0; for (auto& c : cl) if (!c.ansi && c.width > 0) ++n;
    std::string o; int idx = 0;
    char buf[40];
    for (auto& c : cl) {
        if (c.ansi || c.width == 0 || c.text == " ") { o += c.text; if (!c.ansi && c.width > 0) ++idx; continue; }
        double t = n > 1 ? (double)idx / (double)(n - 1) : 0.0;
        Col col;
        if (stops.empty()) col = hsv(t * 300.0, 0.85, 1.0);
        else if (stops.size() == 1) col = stops[0];
        else {
            double pos = t * (double)(stops.size() - 1); size_t a = (size_t)pos; if (a >= stops.size() - 1) a = stops.size() - 2;
            double f = pos - (double)a;
            col = {(int)(stops[a].r + (stops[a + 1].r - stops[a].r) * f + 0.5), (int)(stops[a].g + (stops[a + 1].g - stops[a].g) * f + 0.5), (int)(stops[a].b + (stops[a + 1].b - stops[a].b) * f + 0.5)};
        }
        snprintf(buf, sizeof buf, "\x1b[%d;2;%d;%d;%dm", bg ? 48 : 38, col.r, col.g, col.b);
        o += buf; o += c.text; ++idx;
    }
    return o + "\x1b[0m";
}
// "#f00,#00f" أو "red blue" أو "rainbow"/"" → stops
inline bool parseStops(const std::string& spec, std::vector<Col>& stops) {
    stops.clear();
    std::string cur; std::vector<std::string> toks;
    for (char ch : spec) { if (ch == ',' || ch == ' ' || ch == ';') { if (!cur.empty()) { toks.push_back(cur); cur.clear(); } } else cur += ch; }
    if (!cur.empty()) toks.push_back(cur);
    if (toks.empty() || (toks.size() == 1 && normName(toks[0]) == "rainbow")) return true;
    for (auto& t : toks) { Col c; if (!parseRgb(t, c)) return false; stops.push_back(c); }
    return true;
}

inline std::string strikeText(const std::string& s) {   // خط يتوسط كل حرف (U+0336 دامج)
    std::string o;
    for (auto& c : clusters(s)) { o += c.text; if (!c.ansi && c.width > 0 && c.text != " ") putUtf8(o, 0x336); }
    return o;
}
inline std::string fullwidthText(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        uint32_t cp; size_t at = i; decodeUtf8At(s, i, cp);
        if (cp >= 0x21 && cp <= 0x7E) putUtf8(o, cp + 0xFEE0);
        else if (cp == 0x20) putUtf8(o, 0x3000);
        else o.append(s, at, i - at);
    }
    return o;
}
// اتجاه غالب: true إن كانت الحروف العربية/العبرية أكثر من اللاتينية
inline bool isRtlText(const std::string& s) {
    int rtl = 0, ltr = 0;
    for (size_t i = 0; i < s.size();) {
        uint32_t cp; decodeUtf8At(s, i, cp);
        if ((cp >= 0x590 && cp <= 0x8FF) || (cp >= 0xFB1D && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF)) ++rtl;
        else if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= 0xC0 && cp <= 0x24F) || (cp >= 0x370 && cp <= 0x58F)) ++ltr;
    }
    return rtl > ltr;
}
// يحذف علامات الاتجاه والأحرف الخفية (rlm lrm alm isolates embeddings zwsp wj bom shy)
inline std::string stripInvisible(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        uint32_t cp; size_t at = i; decodeUtf8At(s, i, cp);
        bool inv = (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x2069) || cp == 0xFEFF || cp == 0x61C || cp == 0xAD;
        if (!inv) o.append(s, at, i - at);
    }
    return o;
}


// ───────────────────────── المفكّك الرئيسي (decode) ─────────────────────────

struct Result {
    int newlines = 0;        // عدد الأسطر الجديدة التي استهلكها التسلسل (\z · \<سطر>) — ليحدّث الـ lexer عدّاد الأسطر
    size_t lastNlEnd = 0;    // إزاحة ما بعد آخر سطر جديد استُهلك (لحساب الأعمدة)
};

namespace detail {

// يجد '}' المطابقة لـ '{' الواقعة عند s[open]. يفشل عند سطر جديد أو نهاية الملف أو إغلاق النص نفسه
// (term) أو بداية ${ داخل قالب — حتى لا يبتلع التسلسل ما لا يخصّه.
inline bool findClose(const std::string& s, size_t open, char term, size_t& close) {
    int depth = 0;
    for (size_t k = open; k < s.size(); ++k) {
        char c = s[k];
        if (c == '\n') return false;
        if (c == '\\' && k + 1 < s.size()) { if (s[k + 1] == '\n') return false; ++k; continue; }
        if ((term == '"' || term == '`') && c == term) return false;
        if (term == '`' && c == '$' && k + 1 < s.size() && s[k + 1] == '{') return false;
        if (c == '{') ++depth;
        else if (c == '}') { if (--depth == 0) { close = k; return true; } }
    }
    return false;
}

// "41 1F600,42" → رموز بالأساس base. يفشل عند أي رمز غير صالح / surrogate / > 10FFFF.
inline bool parseCpList(const std::string& body, int base, std::string& out) {
    std::string res;
    size_t i = 0, n = body.size();
    bool any = false;
    while (i < n) {
        while (i < n && (isWs(body[i]) || body[i] == ',' || body[i] == ';')) ++i;
        if (i >= n) break;
        size_t b = i;
        while (i < n && !isWs(body[i]) && body[i] != ',' && body[i] != ';') ++i;
        std::string tok = body.substr(b, i - b);
        if (base == 16) {
            if (tok.size() > 2 && (tok[0] == 'U' || tok[0] == 'u') && tok[1] == '+') tok = tok.substr(2);
            else if (tok.size() > 2 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) tok = tok.substr(2);
        }
        if (tok.empty() || tok.size() > 10) return false;
        uint64_t v = 0;
        for (char c : tok) {
            int d = (base == 16) ? hexVal(c) : (c >= '0' && c <= '9') ? c - '0' : -1;
            if (d < 0 || d >= base) return false;
            v = v * (uint64_t)base + (uint64_t)d;
            if (v > 0x10FFFF) return false;
        }
        if (v >= 0xD800 && v <= 0xDFFF) return false;
        putUtf8(res, (uint32_t)v);
        any = true;
    }
    if (!any) return false;
    out += res;
    return true;
}

inline bool parseByteList(const std::string& body, std::string& out) {
    std::string res;
    size_t i = 0, n = body.size();
    bool any = false;
    while (i < n) {
        while (i < n && (isWs(body[i]) || body[i] == ',' || body[i] == ';')) ++i;
        if (i >= n) break;
        size_t b = i;
        while (i < n && !isWs(body[i]) && body[i] != ',' && body[i] != ';') ++i;
        std::string tok = body.substr(b, i - b);
        if (tok.size() > 2 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) tok = tok.substr(2);
        if (tok.empty() || tok.size() % 2 != 0 || tok.size() > 64) return false;
        for (size_t k = 0; k < tok.size(); k += 2) {
            int h = hexVal(tok[k]), l = hexVal(tok[k + 1]);
            if (h < 0 || l < 0) return false;
            res += (char)((h << 4) | l);
        }
        any = true;
    }
    if (!any) return false;
    out += res;
    return true;
}

inline bool parseNameList(const std::string& body, std::string& out) {
    std::string res;
    size_t b = 0;
    bool any = false;
    while (b <= body.size()) {
        size_t e = body.find(',', b);
        if (e == std::string::npos) e = body.size();
        std::string item = body.substr(b, e - b);
        bool blank = true; for (char c : item) if (!isWs(c)) { blank = false; break; }
        if (!blank) { if (!lookupName(item, res)) return false; any = true; }
        b = e + 1;
    }
    if (!any) return false;
    out += res;
    return true;
}

} // namespace detail

constexpr size_t kMaxRepeatCount = 65536;
constexpr size_t kMaxExpanded = 1u << 20; // سقف ناتج \R الواحد: 1MB

// يفكّ تسلسل تهريب واحد.
//   s[i]  = الحرف الذي يلي الشرطة المائلة '\' مباشرة (الشرطة نفسها استُهلكت قبل الاستدعاء)
//   term  = حرف إغلاق السياق ('"' أو '`' أو '}' أو '\0' للنص الحرّ) — لا يتجاوزه أي تسلسل ذي أقواس
// عند النجاح: يُلحق الناتج بـ out، ويقدّم i إلى ما بعد التسلسل، ويُرجع true.
// عند الفشل (تسلسل غير معروف/غير صالح): لا يغيّر i ولا out ويُرجع false → المستدعي يطبّق السلوك القديم.
inline bool decode(const std::string& s, size_t& i, std::string& out, char term, Result* r = nullptr, int depth = 0) {
    if (i >= s.size()) return false;
    const char c = s[i];
    const size_t n = s.size();
    auto simple = [&](uint32_t cp) { putUtf8(out, cp); ++i; return true; };
    auto group = [&](size_t& closeIdx) -> bool { return i + 1 < n && s[i + 1] == '{' && detail::findClose(s, i + 1, term, closeIdx); };

    switch (c) {
        // ── الكلاسيكية ──
        case 'n': return simple('\n');
        case 't': return simple('\t');
        case 'r': return simple('\r');
        case 'a': return simple(0x07);
        case 'b': return simple(0x08);
        case 'f': return simple(0x0C);
        case 'v': return simple(0x0B);
        case 'e': case 'E': return simple(0x1B);
        case '"': case '\'': case '`': case '\\': case '/': case '$': return simple((uint32_t)(unsigned char)c);

        // ── فراغ ──
        case 's': {   // \s = فراغ ·  \s{4} = 4 فراغات
            size_t cl;
            if (group(cl)) {
                std::string num = s.substr(i + 2, cl - (i + 2));
                bool ok = !num.empty() && num.size() <= 5;
                size_t cnt = 0;
                for (char d : num) { if (d < '0' || d > '9') { ok = false; break; } cnt = cnt * 10 + (size_t)(d - '0'); }
                if (ok && cnt <= kMaxRepeatCount) { out.append(cnt, ' '); i = cl + 1; return true; }
            }
            return simple(' ');
        }
        case 'z': {   // \z يبتلع كل الفراغات والأسطر التالية (يسمح بتقسيم نص طويل على أسطر بلا فراغات زائدة)
            ++i;
            while (i < n && isWs(s[i])) {
                if (s[i] == '\n') { if (r) { r->newlines++; r->lastNlEnd = i + 1; } }
                ++i;
            }
            return true;
        }
        case '\n': { ++i; if (r) { r->newlines++; r->lastNlEnd = i; } return true; }          // متابعة السطر
        case '\r': {                                                                           // متابعة السطر (CRLF)
            if (i + 1 < n && s[i + 1] == '\n') { i += 2; if (r) { r->newlines++; r->lastNlEnd = i; } return true; }
            return false;
        }

        // ── NUL والثماني \0NN ──
        case '0': {
            uint32_t v = 0; size_t k = i; int cnt = 0;
            while (k < n && cnt < 3 && s[k] >= '0' && s[k] <= '7') { v = v * 8 + (uint32_t)(s[k] - '0'); ++k; ++cnt; }
            if (v > 0xFF) return false;
            putUtf8(out, v);   // \0 = NUL ، \033 = ESC ، \0101 غير صالح (>3 أرقام لا تُقرأ)
            i = k;
            return true;
        }

        // ── hex ──
        case 'x': {
            size_t cl;
            if (group(cl)) {
                std::string tmp;
                if (detail::parseCpList(s.substr(i + 2, cl - (i + 2)), 16, tmp)) { out += tmp; i = cl + 1; return true; }
                return false;
            }
            if (i + 2 < n) {
                int h = hexVal(s[i + 1]), l = hexVal(s[i + 2]);
                if (h >= 0 && l >= 0) { putUtf8(out, (uint32_t)(h * 16 + l)); i += 3; return true; }
            }
            return false;
        }
        case 'X': {   // بايتات خام: \X{E2 82 AC}
            size_t cl;
            if (group(cl)) {
                std::string tmp;
                if (detail::parseByteList(s.substr(i + 2, cl - (i + 2)), tmp)) { out += tmp; i = cl + 1; return true; }
            }
            return false;
        }
        case 'u': {
            size_t cl;
            if (group(cl)) {
                std::string tmp;
                if (detail::parseCpList(s.substr(i + 2, cl - (i + 2)), 16, tmp)) { out += tmp; i = cl + 1; return true; }
                return false;
            }
            {
                size_t k = i + 1;
                if (k + 4 > n) return false;
                uint32_t v = 0;
                for (int d = 0; d < 4; ++d) { int h = hexVal(s[k + d]); if (h < 0) return false; v = v * 16 + (uint32_t)h; }
                size_t next = k + 4;
                if (v >= 0xD800 && v <= 0xDBFF) {   // نصف أول لزوج surrogate: ابحث عن \uDC00..DFFF
                    if (next + 6 <= n && s[next] == '\\' && s[next + 1] == 'u') {
                        uint32_t lo = 0; bool ok2 = true;
                        for (int d = 0; d < 4; ++d) { int h = hexVal(s[next + 2 + d]); if (h < 0) { ok2 = false; break; } lo = lo * 16 + (uint32_t)h; }
                        if (ok2 && lo >= 0xDC00 && lo <= 0xDFFF) {
                            putUtf8(out, 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00));
                            i = next + 6;
                            return true;
                        }
                    }
                    putUtf8(out, 0xFFFD); i = next; return true;
                }
                if (v >= 0xDC00 && v <= 0xDFFF) { putUtf8(out, 0xFFFD); i = next; return true; }
                putUtf8(out, v); i = next; return true;
            }
            return false;
        }
        case 'U': {
            size_t k = i + 1;
            if (k + 8 > n) return false;
            uint64_t v = 0;
            for (int d = 0; d < 8; ++d) { int h = hexVal(s[k + d]); if (h < 0) return false; v = v * 16 + (uint64_t)h; }
            if (v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) return false;
            putUtf8(out, (uint32_t)v); i = k + 8; return true;
        }

        // ── ثماني / عشري / ثنائي بين أقواس ──
        case 'o': case 'd': case 'B': {
            size_t cl;
            if (!group(cl)) return false;
            int base = c == 'o' ? 8 : c == 'd' ? 10 : 2;
            std::string tmp;
            if (!detail::parseCpList(s.substr(i + 2, cl - (i + 2)), base, tmp)) return false;
            out += tmp; i = cl + 1; return true;
        }

        // ── الأسماء ──
        case 'N': {
            size_t cl;
            if (!group(cl)) return false;
            std::string tmp;
            if (!detail::parseNameList(s.substr(i + 2, cl - (i + 2)), tmp)) return false;
            out += tmp; i = cl + 1; return true;
        }
        case ':': {   // \:name:
            size_t k = i + 1;
            while (k < n && k - i <= 40) {
                char ch = s[k];
                bool okc = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '+';
                if (!okc) break;
                ++k;
            }
            if (k < n && s[k] == ':' && k > i + 1) {
                std::string tmp;
                if (lookupName(s.substr(i + 1, k - (i + 1)), tmp)) { out += tmp; i = k + 1; return true; }
            }
            return false;
        }

        // ── ألوان ANSI ──
        case 'c': {
            size_t cl;
            if (!group(cl)) return false;
            std::string tmp;
            if (!ansiSpec(s.substr(i + 2, cl - (i + 2)), tmp)) return false;
            out += tmp; i = cl + 1; return true;
        }

        // ── التكرار \R{n:text} ──
        case 'R': {
            size_t cl;
            if (!group(cl) || depth >= 3) return false;
            std::string body = s.substr(i + 2, cl - (i + 2));
            size_t colon = body.find(':');
            if (colon == std::string::npos || colon == 0 || colon > 5) return false;
            size_t cnt = 0;
            for (size_t k = 0; k < colon; ++k) { if (body[k] < '0' || body[k] > '9') return false; cnt = cnt * 10 + (size_t)(body[k] - '0'); }
            if (cnt > kMaxRepeatCount) return false;
            std::string raw = body.substr(colon + 1), unit;
            for (size_t k = 0; k < raw.size();) {       // الوحدة المكرَّرة نفسها قد تحوي تهريباً
                if (raw[k] == '\\' && k + 1 < raw.size()) {
                    ++k;
                    size_t kk = k;
                    if (decode(raw, kk, unit, '\0', nullptr, depth + 1)) k = kk; else unit += raw[k++];
                } else unit += raw[k++];
            }
            if (unit.size() * cnt > kMaxExpanded) return false;
            for (size_t k = 0; k < cnt; ++k) out += unit;
            i = cl + 1; return true;
        }

        // ── مقاطع منسَّقة ومحوِّلات نص: \C{style|text} \^{} \_{} \P{w:text} \p{w:text} \M{w:text} \>{} \<{} \A{} \K{url|text} \J{} \H{} ──
        // النص الداخلي يُفكّ هو نفسه (تداخل حتى عمق 3): \C{red,bold|\N{warn} \^{خطر}}
        case 'C': case '^': case '_': case 'P': case 'p': case 'M': case '>': case '<': case 'A': case 'K': case 'J': case 'H':
        case 'W': case 'I': case 'T': case 'G': case 'Z': case 'F': case 'Q': case '~': case '#': {
            size_t cl;
            if (depth >= 3 || !group(cl)) return false;
            std::string body = s.substr(i + 2, cl - (i + 2));
            auto expand = [&](const std::string& raw) {
                std::string u;
                for (size_t k = 0; k < raw.size();) {
                    if (raw[k] == '\\' && k + 1 < raw.size()) {
                        ++k; size_t kk = k;
                        if (decode(raw, kk, u, '\0', nullptr, depth + 1)) k = kk; else u += raw[k++];
                    } else u += raw[k++];
                }
                return u;
            };
            std::string res;
            if (c == 'G' || c == '#') {
                size_t bar = body.find('|');
                if (bar == std::string::npos && c == '#') return false;
                std::string head = bar == std::string::npos ? std::string() : body.substr(0, bar);
                std::string text = expand(bar == std::string::npos ? body : body.substr(bar + 1));
                if (c == 'G') {
                    bool bg = false;
                    if (head.compare(0, 3, "bg:") == 0) { bg = true; head = head.substr(3); }
                    std::vector<Col> stops;
                    if (!parseStops(head, stops)) return false;
                    res = gradientText(text, stops, bg);
                } else {   // \#{ar,sep|123456}
                    bool ar = false, fa = false, en = false, sep = false; size_t b2 = 0;
                    while (b2 <= head.size()) {
                        size_t e2 = head.find(',', b2); if (e2 == std::string::npos) e2 = head.size();
                        std::string t = normName(head.substr(b2, e2 - b2));
                        if (t == "ar" || t == "arabic") ar = true; else if (t == "fa" || t == "persian") fa = true;
                        else if (t == "en" || t == "ascii") en = true; else if (t == "sep" || t == "group") sep = true; else return false;
                        b2 = e2 + 1;
                    }
                    res = toAsciiDigits(text);
                    if (sep) res = groupThousands(res, ",");
                    if (ar) res = mapDigits(res, 0x660); else if (fa) res = mapDigits(res, 0x6F0); else if (!en && !sep) res = text;
                }
            } else if (c == 'W' || c == 'I' || c == 'T') {
                size_t colon = body.find(':');
                if (colon == std::string::npos || colon == 0) return false;
                std::string spec = body.substr(0, colon), arg;
                size_t comma = spec.find(',');
                if (comma != std::string::npos) { arg = spec.substr(comma + 1); spec = spec.substr(0, comma); }
                if (spec.empty() || spec.size() > 4) return false;
                int w = 0; for (char d : spec) { if (d < '0' || d > '9') return false; w = w * 10 + (d - '0'); }
                std::string text = expand(body.substr(colon + 1));
                if (c == 'W') res = wrapText(text, w);
                else if (c == 'I') res = indentText(text, w, arg.empty() ? std::string(" ") : arg);
                else res = truncateWidth(text, w, arg.empty() ? std::string("\xE2\x80\xA6") : expand(arg));
            } else if (c == 'Z' || c == 'F' || c == 'Q' || c == '~') {
                std::string text = expand(body);
                if (c == 'Z') res = strikeText(text);
                else if (c == 'F') res = fullwidthText(text);
                else if (c == '~') res = reverseText(text);
                else { putUtf8(res, 0x201C); res += text; putUtf8(res, 0x201D); }
            } else if (c == 'C' || c == 'K') {
                size_t bar = body.find('|');
                if (bar == std::string::npos) return false;
                std::string head = body.substr(0, bar), text = expand(body.substr(bar + 1));
                if (c == 'C') { if (!ansiSpec(head, res)) return false; res += text; res += "\x1b[0m"; }
                else { if (head.empty()) return false; res = hyperlink(head, text); }
            } else if (c == 'P' || c == 'p' || c == 'M') {
                size_t colon = body.find(':');
                if (colon == std::string::npos || colon == 0) return false;
                std::string spec = body.substr(0, colon), fill = " ";
                size_t comma = spec.find(',');
                if (comma != std::string::npos) { fill = spec.substr(comma + 1); spec = spec.substr(0, comma); if (fill.empty()) return false; }
                if (spec.empty() || spec.size() > 4) return false;
                int w = 0; for (char d : spec) { if (d < '0' || d > '9') return false; w = w * 10 + (d - '0'); }
                res = fitText(expand(body.substr(colon + 1)), w, c == 'p' ? 'r' : c == 'M' ? 'c' : 'l', fill);
            } else {
                std::string text = expand(body);
                switch (c) {
                    case '^': res = asciiCase(text, true); break;
                    case '_': res = asciiCase(text, false); break;
                    case '>': res = bidiWrap(text, "rtl"); break;
                    case '<': res = bidiWrap(text, "ltr"); break;
                    case 'A': res = bidiWrap(text, "auto"); break;
                    case 'J': { std::string j = escapeText(text, "json"); res = j; break; }
                    case 'H': res = htmlEscape(text); break;
                }
            }
            if (res.size() > kMaxExpanded) return false;
            out += res; i = cl + 1; return true;
        }
        default: return false;
    }
}

// السلوك القديم الموحّد لأي تسلسل غير معروف: تُحذف '\' ويبقى الحرف التالي (بكل بايتاته الـ UTF-8 تلقائياً
// لأن المستدعي يضيف حرفاً بحرف). يُستعمل عبر decodeOrLegacy أدناه.
inline void legacyAppend(const std::string& s, size_t& i, std::string& out) {
    if (i < s.size()) out += s[i++];
}

// يفكّ كل تسلسلات الهروب في نص كامل (دالة unescape وقت التشغيل). s[i]=='\\' يُعالَج؛ '\' الأخيرة تبقى.
inline std::string unescape(const std::string& s) {
    std::string o;
    o.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s[i] != '\\') { o += s[i++]; continue; }
        if (i + 1 >= s.size()) { o += '\\'; ++i; continue; }
        ++i;
        size_t j = i;
        if (decode(s, j, o, '\0')) i = j; else legacyAppend(s, i, o);
    }
    return o;
}

// ─────────────────────── الاتجاه المعاكس: escape ────────────────────────────
// الأنماط:
//   "basic"  : \\ \" \n \t \r \0 \a \b \f \v \e والتحكّم الباقي \xHH ؛ يترك UTF-8 كما هو
//   "ascii"  : basic + كل ما فوق ASCII يصبح \u{HEX}
//   "json"   : JSON صالح (\uXXXX مع surrogate pairs لما فوق ASCII)
//   "named"  : basic + ما له اسم في الجدول يصبح \:name: (الاسم الأقصر)
//   "invisible": basic + الأحرف الخفية/الاتجاهية فقط (zwsp/rlm/lrm/...) تصبح \:name:
inline bool decodeUtf8At(const std::string& s, size_t& i, uint32_t& cp) {
    unsigned char c = (unsigned char)s[i];
    size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (!len || i + len > s.size()) { cp = c; ++i; return false; }
    cp = len == 1 ? c : (c & (0xFF >> (len + 1)));
    for (size_t k = 1; k < len; ++k) {
        unsigned char d = (unsigned char)s[i + k];
        if ((d & 0xC0) != 0x80) { cp = c; ++i; return false; }
        cp = (cp << 6) | (d & 0x3F);
    }
    i += len;
    return true;
}

// أقصر اسم لرمز وحيد (للأنماط named/invisible). يرجع "" إن لم يوجد.
inline std::string shortestNameOf(uint32_t cp) {
    std::string best;
    std::string want; putUtf8(want, cp);
    for (unsigned k = 0; k < kNameTableSize; ++k) {
        std::string t; appendCpString(t, kNameTable[k].cps);
        if (t != want) continue;
        std::string nm = kNameTable[k].name;
        if (best.empty() || nm.size() < best.size()) best = nm;
    }
    return best;
}

inline std::string escapeText(const std::string& s, const std::string& mode) {
    const bool ascii = mode == "ascii", json = mode == "json", named = mode == "named", invis = mode == "invisible";
    std::string o;
    char buf[16];
    for (size_t i = 0; i < s.size();) {
        uint32_t cp; size_t at = i;
        bool valid = decodeUtf8At(s, i, cp);
        if (!valid) { snprintf(buf, sizeof buf, "\\x%02X", (unsigned)(cp & 0xFF)); o += buf; continue; }
        switch (cp) {
            case '\\': o += "\\\\"; continue;
            case '"': o += "\\\""; continue;
            case '\n': o += "\\n"; continue;
            case '\t': o += "\\t"; continue;
            case '\r': o += "\\r"; continue;
        }
        if (cp < 0x20 || cp == 0x7F) {
            if (json) { snprintf(buf, sizeof buf, "\\u%04X", (unsigned)cp); o += buf; continue; }
            switch (cp) {
                case 0x00: o += "\\0"; break; case 0x07: o += "\\a"; break; case 0x08: o += "\\b"; break;
                case 0x0C: o += "\\f"; break; case 0x0B: o += "\\v"; break; case 0x1B: o += "\\e"; break;
                default: snprintf(buf, sizeof buf, "\\x%02X", (unsigned)cp); o += buf;
            }
            continue;
        }
        if (cp >= 0x80) {
            bool invisible = cp == 0xA0 || cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x2028 && cp <= 0x202F) ||
                             (cp >= 0x2060 && cp <= 0x2069) || cp == 0xFEFF || cp == 0x61C || cp == 0x640 || cp == 0x3000;
            const bool arLetter = cp >= 0x621 && cp <= 0x64A;   // الحروف العربية تبقى حروفاً لا أسماء
            if ((named && !arLetter) || (invis && invisible)) {
                std::string nm = shortestNameOf(cp);
                if (!nm.empty()) { o += "\\:" + nm + ":"; continue; }
            }
            if (json) {
                if (cp >= 0x10000) { uint32_t v = cp - 0x10000; snprintf(buf, sizeof buf, "\\u%04X\\u%04X", 0xD800 + (v >> 10), 0xDC00 + (v & 0x3FF)); }
                else snprintf(buf, sizeof buf, "\\u%04X", (unsigned)cp);
                o += buf; continue;
            }
            if (ascii || (invis && invisible)) { snprintf(buf, sizeof buf, "\\u{%X}", (unsigned)cp); o += buf; continue; }
        }
        o.append(s, at, i - at);
    }
    return o;
}

} // namespace esc
} // namespace rin
