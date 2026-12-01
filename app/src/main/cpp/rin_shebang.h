// rin_shebang.h — «ترويسة التنفيذ» (Execution Header) في ملفات Rin.
//
// ليست تعليقاً للنظام فقط: كتلة الأسطر الأولى التي تبدأ بـ "#!" يفهمها Rin نفسه كعقد تنفيذ:
//     #!/bin/rin                         ← سطر النواة (المفسّر)
//     #!rin require 1.0                  ← أدنى إصدار
//     #!rin timeout=5s                   ← مهلة حقيقية تقتل البرنامج (exit 124)
//     #!rin arg count:int=3 "كم مرة"     ← وسيط مُعرَّف → يصير متغيّر Rin جاهزاً + --help تلقائي
//     #!rin once                         ← نسخة واحدة فقط في كل وقت (flock)
//     #!rin retry=3 / watch              ← إعادة المحاولة عند الفشل / إعادة التشغيل عند حفظ الملف
//     #!rin seal sha256:…                ← ختم سلامة: أي تعديل على الملف يمنع تشغيله
// كل الأسطر تُفرَّغ مع بقاء '\n' فتثبت أرقام الأسطر. أي توجيه غير معروف = خطأ صريح برقم السطر (لا تجاهل صامت).
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cstdlib>

namespace rin {

struct Directive { int line = 0; std::string name; std::vector<std::string> args; };
struct ArgDecl { std::string name, type = "str", def, help; bool hasDef = false; };
struct Header {
    bool present = false;
    std::string line1;                 // سطر المفسّر الأول
    std::vector<Directive> dirs;       // توجيهات #!rin
    size_t endOffset = 0;              // بايتات الترويسة كاملة (قبل أول سطر برمجي)
    std::string error; int errorLine = 0;
    std::string sealLine;              // نص سطر الختم الكامل إن وُجد
};

inline size_t bomLen(const std::string& s) { return (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) ? 3 : 0; }

inline bool hasShebang(const std::string& s, std::string* line = nullptr) {
    size_t p = bomLen(s);
    if (s.size() < p + 2 || s[p] != '#' || s[p + 1] != '!') return false;
    if (line) {
        size_t e = s.find('\n', p);
        std::string l = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
        while (!l.empty() && l.back() == '\r') l.pop_back();
        *line = l;
    }
    return true;
}

// يفرّغ كل أسطر "#!" المتتالية في أول الملف (يُبقي '\n' لكل سطر) ويعيد سطر المفسّر الأول.
inline std::string stripShebang(std::string& s) {
    std::string first;
    if (!hasShebang(s, &first)) return "";
    size_t p = bomLen(s);
    s.erase(0, p);
    size_t pos = 0;
    while (pos + 1 < s.size() + 1 && s.compare(pos, 2, "#!") == 0) {
        size_t e = s.find('\n', pos);
        if (e == std::string::npos) { s.erase(pos); break; }
        s.erase(pos, e - pos);   // يترك '\n'
        pos += 1;
    }
    return first;
}

struct ShebangInfo { std::string interpreter; std::string arg; bool viaEnv = false; bool isRin = false; };
inline ShebangInfo parseShebang(const std::string& line) {
    ShebangInfo r; size_t i = 2;
    auto skipWs = [&]() { while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i; };
    auto word = [&]() { size_t b = i; while (i < line.size() && line[i] != ' ' && line[i] != '\t') ++i; return line.substr(b, i - b); };
    skipWs(); r.interpreter = word(); skipWs();
    auto base = [](const std::string& p) { size_t k = p.find_last_of('/'); return k == std::string::npos ? p : p.substr(k + 1); };
    if (base(r.interpreter) == "env") {
        r.viaEnv = true; std::string w = word();
        if (w == "-S") { skipWs(); w = word(); }
        r.interpreter = w; skipWs();
    }
    r.arg = line.substr(i);
    r.isRin = (base(r.interpreter) == "rin");
    return r;
}

// تقطيع سطر توجيه: فراغات + "نصوص مقتبسة"
inline std::vector<std::string> shTokens(const std::string& s) {
    std::vector<std::string> t; std::string cur; bool inq = false, has = false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (inq) { if (c == '\\' && i + 1 < s.size() && (s[i + 1] == '"' || s[i + 1] == '\\')) cur += s[++i]; else if (c == '"') inq = false; else cur += c; }
        else if (c == '"') { inq = true; has = true; }
        else if (c == ' ' || c == '\t' || c == '\r') { if (!cur.empty() || has) { t.push_back(cur); cur.clear(); has = false; } }
        else cur += c;
    }
    if (!cur.empty() || has) t.push_back(cur);
    return t;
}

inline Header parseHeader(const std::string& src) {
    Header h;
    if (!hasShebang(src, &h.line1)) return h;
    h.present = true;
    size_t pos = bomLen(src); int line = 1;
    while (pos < src.size() && src.compare(pos, 2, "#!") == 0) {
        size_t e = src.find('\n', pos);
        std::string l = src.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        while (!l.empty() && l.back() == '\r') l.pop_back();
        if (line > 1) {
            if (l.compare(0, 6, "#!rin ") == 0 || l == "#!rin") {
                auto tk = shTokens(l.substr(5));
                if (tk.empty()) { h.error = "توجيه فارغ"; h.errorLine = line; return h; }
                Directive d; d.line = line;
                size_t eq = tk[0].find('=');
                if (eq != std::string::npos) { d.name = tk[0].substr(0, eq); d.args.push_back(tk[0].substr(eq + 1)); }
                else d.name = tk[0];
                for (size_t k = 1; k < tk.size(); ++k) d.args.push_back(tk[k]);
                if (d.name == "seal") h.sealLine = l;
                h.dirs.push_back(std::move(d));
            } else { h.error = "سطر '#!' بعد الأول يجب أن يبدأ بـ '#!rin ': " + l; h.errorLine = line; return h; }
        }
        ++line;
        if (e == std::string::npos) { pos = src.size(); break; }
        pos = e + 1;
    }
    h.endOffset = pos;
    return h;
}

// ---- SHA-256 (مستقل) ----
inline std::string sha256Hex(const std::string& data) {
    static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t H[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::string m = data; uint64_t bits = (uint64_t)data.size() * 8;
    m += (char)0x80; while (m.size() % 64 != 56) m += (char)0;
    for (int i = 7; i >= 0; --i) m += (char)((bits >> (i * 8)) & 0xff);
    auto rr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t off = 0; off < m.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = ((uint32_t)(unsigned char)m[off+i*4] << 24) | ((uint32_t)(unsigned char)m[off+i*4+1] << 16) | ((uint32_t)(unsigned char)m[off+i*4+2] << 8) | (uint32_t)(unsigned char)m[off+i*4+3];
        for (int i = 16; i < 64; ++i) { uint32_t s0 = rr(w[i-15],7)^rr(w[i-15],18)^(w[i-15]>>3), s1 = rr(w[i-2],17)^rr(w[i-2],19)^(w[i-2]>>10); w[i] = w[i-16]+s0+w[i-7]+s1; }
        uint32_t a=H[0],b=H[1],c=H[2],d=H[3],e=H[4],f=H[5],g=H[6],hh=H[7];
        for (int i = 0; i < 64; ++i) { uint32_t S1=rr(e,6)^rr(e,11)^rr(e,25), ch=(e&f)^(~e&g), t1=hh+S1+ch+K[i]+w[i], S0=rr(a,2)^rr(a,13)^rr(a,22), mj=(a&b)^(a&c)^(b&c), t2=S0+mj; hh=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2; }
        H[0]+=a;H[1]+=b;H[2]+=c;H[3]+=d;H[4]+=e;H[5]+=f;H[6]+=g;H[7]+=hh;
    }
    static const char* hx = "0123456789abcdef"; std::string out;
    for (int i = 0; i < 8; ++i) for (int j = 7; j >= 0; --j) out += hx[(H[i] >> (j * 4)) & 0xf];
    return out;
}

// ختم السلامة: SHA-256 لكل الملف بعد حذف سطر "#!rin seal" نفسه. (يغطّي التوجيهات والكود معاً)
inline std::string sealOf(const std::string& src) {
    std::string out; size_t pos = 0;
    while (pos < src.size()) {
        size_t e = src.find('\n', pos); size_t n = (e == std::string::npos ? src.size() : e + 1) - pos;
        if (src.compare(pos, 11, "#!rin seal ") != 0 && src.compare(pos, 10, "#!rin seal") != 0) out.append(src, pos, n);
        pos += n;
    }
    return sha256Hex(out);
}

// مدّة: 500ms | 5s | 2m | 1h | رقم (ثوانٍ). تعيد -1 إن كانت غير صالحة.
inline double parseDuration(const std::string& v) {
    if (v.empty()) return -1;
    char* end = nullptr; double n = strtod(v.c_str(), &end);
    if (end == v.c_str() || n < 0) return -1;
    std::string u = end;
    if (u.empty() || u == "s") return n;
    if (u == "ms") return n / 1000.0; if (u == "m") return n * 60; if (u == "h") return n * 3600;
    return -1;
}

}  // namespace rin
