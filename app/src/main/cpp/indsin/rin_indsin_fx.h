// rin_indsin_fx.h — «Fx»: لغة التخصيص المختصرة لـ indsin   s="p16 r20 bg:primary-10 !glow:primary"
//
// سمة واحدة `s="…"` تحلّ محلّ عشر سمات. بلا وحدات ولا فاصلة منقوطة ولا محدِّدات (selectors):
//   المسافات   p16 px20 py8 pt pr pb pl · m16 mx my mt mr mb ml · g12 (gap) gx gy
//   الحجم      w200 w50% wfull wthird h80 · minw minh maxw maxh · ar16:9 · full · fill
//   الشكل      r16 · rfull · pill · round(دائرة مع w) · square
//   الألوان    bg:primary  fg:!primary  fg:auto  bd2:primary  ring:info  glow:primary  sh:lg
//   النص       fs20 · b i u · tl tc tr · up low cap · fw600 (≥600 غامق)
//   التخطيط    row col · between around evenly · ctr (توسيط) · top mid bottom · grow · hide
//   الشفافية   o60 (= 60%)
//   أنماط      اسم نمط معرَّف (<Style#card …>) يُستعمل كرمز: s="card r8"  (اللاحق يغلب السابق)
//
// حساب الألوان داخل الرمز نفسه (يُترجَم إلى دوال اللون الموجودة: lighten/darken/alpha/mix/contrast/saturate):
//   primary+20 فاتح · primary-10 داكن · primary/40 شفافية · primary^30 تشبّع (^-30 يخفّف)
//   a~b مزج 50٪ · a~b~30 حصة b = 30٪ · !c أبيض/داكن الأوضح فوق c · تسلسل: primary-10/50
//   تدرّج: bg:primary>info>#FF5FA2@135   (الزاوية بعد @)
//
// التوسيع وقت الترجمة إلى سمات indsin العادية (بلا أي تغيير في المحرّك/المُرسِم/أندرويد/الويب).
// السمات الصريحة على العنصر تغلب s=، وs= تغلب class= وافتراضيات <Style for=…>.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace indsin {
namespace fx {

using Pairs = std::vector<std::pair<std::string, std::string>>; // (مفتاح, قيمة Rin جاهزة)
using StyleLookup = std::function<const Pairs*(const std::string&)>;

// مفاتيح علامات مؤجَّلة: تُحسم عند اكتمال دمج السمات حسب نوع العنصر (انظر finalize).
inline const char* kMarkFs = "@fs";     // حجم الخط: size (أو labelSize للزر)
inline const char* kMarkGrad = "@grad"; // تدرّج: gradient (أو bg للشاشة)
inline const char* kMarkAuto = "@autofg"; // fg:auto — لون نص بتباين تلقائي فوق bg النهائي

namespace detail {

inline std::string quote(const std::string& v) {
    std::string q = "\"";
    for (char c : v) { if (c == '"' || c == '\\') q += '\\'; q += c; }
    return q + "\"";
}
inline bool isNum(const std::string& s, bool allowNeg = true) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) { if (!allowNeg) return false; ++i; }
    size_t d = 0, dots = 0;
    for (; i < s.size(); ++i) {
        if (std::isdigit((unsigned char)s[i])) ++d;
        else if (s[i] == '.' && ++dots == 1) continue;
        else return false;
    }
    return d > 0;
}
inline size_t editDistance(const std::string& a, const std::string& b) {
    std::vector<size_t> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = j;
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= b.size(); ++j)
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
        std::swap(prev, cur);
    }
    return prev[b.size()];
}
inline std::string didYouMean(const std::string& w, const std::vector<std::string>& pool) {
    std::string best; size_t bd = 3;
    for (auto& p : pool) { size_t d = editDistance(w, p); if (d < bd) { bd = d; best = p; } }
    return best.empty() ? "" : " — هل تقصد '" + best + "'؟";
}
inline const std::vector<std::string>& roles() {
    static const std::vector<std::string> r = {"primary", "secondary", "success", "danger", "warning", "info", "neutral",
                                               "surface", "background", "text", "text_muted", "border", "white", "black", "transparent"};
    return r;
}

// نسبة: «20» أو «0.3» → صيغة تقبلها دوال اللون (20% / 0.3)
inline std::string ratioArg(const std::string& n) {
    if (n.find('.') != std::string::npos && std::atof(n.c_str()) <= 1.0) return n;
    return n + "%";
}

// سلسلة لون واحدة: أساس + عمليات متتالية (+N -N /N ^N ^-N) — تُطبَّق من اليسار لليمين.
inline bool colorChain(const std::string& t, std::string& out, std::string& err) {
    if (t.empty()) { err = "لون فارغ"; return false; }
    size_t i = 0, n = t.size();
    std::string cur;
    if (t[0] == '#') {
        size_t j = 1;
        while (j < n && std::isxdigit((unsigned char)t[j])) ++j;
        size_t len = j - 1;
        if (len != 3 && len != 4 && len != 6 && len != 8) { err = "لون hex غير صالح '" + t.substr(0, j) + "'"; return false; }
        cur = t.substr(0, j); i = j;
    } else if (std::isalpha((unsigned char)t[0]) || t[0] == '_') {
        size_t j = 0;
        while (j < n && (std::isalnum((unsigned char)t[j]) || t[j] == '_')) ++j;
        cur = t.substr(0, j); i = j;
        if (cur == "white") cur = "#FFFFFF"; else if (cur == "black") cur = "#000000";
        else if (std::find(roles().begin(), roles().end(), cur) == roles().end()) {
            // اسم غير معروف: قد يكون اسم لون CSS يعرفه المحرّك؛ نُنبّه فقط إن كان قريباً من دور ثيم (خطأ إملائي غالباً).
            std::string hint = didYouMean(cur, roles());
            if (!hint.empty()) { err = "لون غير معروف '" + cur + "'" + hint; return false; }
        }
    } else { err = std::string("لون يبدأ بحرف غير متوقّع '") + t[0] + "' في '" + t + "'"; return false; }
    while (i < n) {
        char op = t[i++];
        if (op != '+' && op != '-' && op != '/' && op != '^') { err = std::string("عملية لون غير معروفة '") + op + "' في '" + t + "'"; return false; }
        bool neg = false;
        if (op == '^' && i < n && t[i] == '-') { neg = true; ++i; }
        size_t b = i;
        while (i < n && (std::isdigit((unsigned char)t[i]) || t[i] == '.')) ++i;
        std::string num = t.substr(b, i - b);
        if (!isNum(num)) { err = std::string("بعد '") + op + "' لازم رقم، في '" + t + "'"; return false; }
        const std::string a = ratioArg(num);
        if (op == '+') cur = "lighten(" + cur + "," + a + ")";
        else if (op == '-') cur = "darken(" + cur + "," + a + ")";
        else if (op == '/') cur = "alpha(" + cur + "," + a + ")";
        else cur = std::string(neg ? "desaturate(" : "saturate(") + cur + "," + a + ")";
    }
    out = cur;
    return true;
}

// تعبير لون كامل: [!] سلسلة [~ سلسلة [~ نسبة]]
inline bool colorExpr(std::string t, std::string& out, std::string& err) {
    if (!t.empty() && t[0] == '!') {
        std::string inner;
        if (!colorExpr(t.substr(1), inner, err)) return false;
        out = "contrast(" + inner + ")";
        return true;
    }
    std::vector<std::string> parts(1);
    for (char c : t) { if (c == '~') parts.emplace_back(); else parts.back() += c; }
    if (parts.size() == 1) return colorChain(t, out, err);
    if (parts.size() > 3) { err = "مزج الألوان: a~b أو a~b~نسبة فقط، في '" + t + "'"; return false; }
    std::string a, b, share = "50%";
    if (!colorChain(parts[0], a, err) || !colorChain(parts[1], b, err)) return false;
    if (parts.size() == 3) {
        if (!isNum(parts[2], false)) { err = "نسبة المزج لازم تكون رقماً في '" + t + "'"; return false; }
        share = ratioArg(parts[2]);
    }
    out = "mix(" + a + "," + b + "," + share + ")";
    return true;
}

// تدرّج: a>b[>c…][@زاوية]  → "a,b,c,135" (الصيغة التي يقبلها gradient=)
inline bool gradientExpr(const std::string& t, std::string& out, std::string& err) {
    std::string stops = t, angle;
    size_t at = t.rfind('@');
    if (at != std::string::npos) {
        stops = t.substr(0, at); angle = t.substr(at + 1);
        if (!isNum(angle)) { err = "زاوية التدرّج لازم تكون رقماً بعد @، في '" + t + "'"; return false; }
    }
    std::vector<std::string> parts(1);
    for (char c : stops) { if (c == '>') parts.emplace_back(); else parts.back() += c; }
    if (parts.size() < 2 || parts.size() > 16) { err = "التدرّج من لونين إلى 16 لوناً: a>b>c"; return false; }
    out.clear();
    for (auto& p : parts) {
        std::string c;
        if (!colorExpr(p, c, err)) return false;
        out += (out.empty() ? "" : ",") + c;
    }
    if (!angle.empty()) out += "," + angle;
    return true;
}

inline bool sizeValue(const std::string& v, std::string& out) {
    static const char* words[] = {"full", "half", "third", "two-thirds", "quarter", "fill", "auto"};
    for (auto w : words) if (v == w) { out = quote(v); return true; }
    if (isNum(v, false)) { out = v; return true; }
    size_t t = v.find_first_not_of("0123456789.");
    if (t != std::string::npos && isNum(v.substr(0, t), false)) {
        std::string u = v.substr(t);
        if (u == "px") { out = v.substr(0, t); return true; }
        if (u == "%" || u == "vw" || u == "vh" || u == "vmin" || u == "vmax") { out = quote(v); return true; }
    }
    return false;
}

struct KeyDef { const char* key; const char* kind; const char* target; };
// kind: n=رقم (يقبل السالب للهوامش) · s=حجم · c=لون · special=معالجة خاصة
inline const std::vector<KeyDef>& valueKeys() {
    static const std::vector<KeyDef> k = {
        {"p", "n", "padding"}, {"px", "n", "padding_x"}, {"py", "n", "padding_y"}, {"pt", "n", "padding_top"},
        {"pr", "n", "padding_right"}, {"pb", "n", "padding_bottom"}, {"pl", "n", "padding_left"},
        {"m", "n", "margin"}, {"mx", "n", "margin_x"}, {"my", "n", "margin_y"}, {"mt", "n", "margin_top"},
        {"mr", "n", "margin_right"}, {"mb", "n", "margin_bottom"}, {"ml", "n", "margin_left"},
        {"g", "n", "gap"}, {"gx", "n", "column_gap"}, {"gy", "n", "row_gap"},
        {"w", "s", "width"}, {"h", "s", "height"}, {"minw", "s", "min_width"}, {"minh", "s", "min_height"},
        {"maxw", "s", "max_width"}, {"maxh", "s", "max_height"},
        {"r", "special", "radius"}, {"fs", "special", "fs"}, {"fw", "special", "fw"}, {"o", "special", "o"},
        {"bg", "special", "bg"}, {"fg", "special", "fg"}, {"bd", "special", "bd"}, {"ring", "special", "ring"},
        {"glow", "special", "glow"}, {"sh", "special", "sh"}, {"ar", "special", "ar"},
    };
    return k;
}
inline const std::vector<std::string>& flagNames() {
    static const std::vector<std::string> f = {"b", "i", "u", "tl", "tc", "tr", "up", "low", "cap", "row", "col", "between", "around",
                                                "evenly", "ctr", "top", "mid", "bottom", "hide", "pill", "round", "square", "full", "grow"};
    return f;
}

inline void put(Pairs& out, const std::string& k, const std::string& v) {
    for (auto& p : out) if (p.first == k) { p.second = v; return; }
    out.emplace_back(k, v);
}

inline bool applyFlag(const std::string& t, Pairs& out) {
    if (t == "b") put(out, "bold", "true");
    else if (t == "i") put(out, "italic", "true");
    else if (t == "u") put(out, "underline", "true");
    else if (t == "tl") put(out, "text_align", quote("left"));
    else if (t == "tc") put(out, "text_align", quote("center"));
    else if (t == "tr") put(out, "text_align", quote("right"));
    else if (t == "up") put(out, "text_transform", quote("uppercase"));
    else if (t == "low") put(out, "text_transform", quote("lowercase"));
    else if (t == "cap") put(out, "text_transform", quote("capitalize"));
    else if (t == "row") put(out, "direction", quote("row"));
    else if (t == "col") put(out, "direction", quote("column"));
    else if (t == "between" || t == "around" || t == "evenly") put(out, "justify", quote(t));
    else if (t == "ctr") { put(out, "justify", quote("center")); put(out, "align", quote("center")); }
    else if (t == "top") put(out, "valign", quote("top"));
    else if (t == "mid") put(out, "valign", quote("center"));
    else if (t == "bottom") put(out, "valign", quote("bottom"));
    else if (t == "hide") put(out, "visible", "false");
    else if (t == "pill") put(out, "radius", "999");
    else if (t == "round") { put(out, "radius", "999"); put(out, "aspect", "1"); } // دائرة: يلزم عرض (w48) فيتبعه الارتفاع
    else if (t == "square") put(out, "radius", "0");
    else if (t == "full") put(out, "width", quote("full"));
    else if (t == "grow") put(out, "weight", "1"); // يتمدّد في Row/Column (flex-grow)
    else return false;
    return true;
}

inline bool applyValue(const KeyDef& kd, const std::string& val, Pairs& out, std::string& err) {
    const std::string kind = kd.kind, target = kd.target;
    if (kind == "n") {
        if (!isNum(val)) { err = std::string("بعد '") + kd.key + "' لازم رقم (مثل " + kd.key + "16)"; return false; }
        put(out, target, val); return true;
    }
    if (kind == "s") {
        std::string v;
        if (!sizeValue(val, v)) { err = std::string("قيمة حجم غير صالحة '") + val + "' بعد '" + kd.key + "' (رقم · 50% · 60vw · full half third quarter)"; return false; }
        put(out, target, v); return true;
    }
    if (target == "radius") {
        if (val == "full") put(out, "radius", "999");
        else if (isNum(val, false)) put(out, "radius", val);
        else { err = "بعد 'r' لازم رقم أو full (r16 · rfull)"; return false; }
        return true;
    }
    if (target == "fs") {
        if (!isNum(val, false)) { err = "بعد 'fs' لازم رقم (fs20)"; return false; }
        put(out, kMarkFs, val); return true;
    }
    if (target == "fw") {
        if (!isNum(val, false)) { err = "بعد 'fw' لازم رقم (fw600)"; return false; }
        put(out, "bold", std::atoi(val.c_str()) >= 600 ? "true" : "false"); return true; // المحرّك: عادي/غامق
    }
    if (target == "o") {
        if (!isNum(val, false)) { err = "بعد 'o' لازم رقم (o60 = 60%)"; return false; }
        put(out, "opacity", quote(val + "%")); return true;
    }
    if (target == "ar") {
        if (isNum(val, false)) put(out, "aspect", val);
        else if (val.find(':') != std::string::npos) put(out, "aspect", quote(val));
        else { err = "بعد 'ar' لازم نسبة (ar16:9 أو ar1.5)"; return false; }
        return true;
    }
    if (target == "sh") {
        static const char* lv[] = {"none", "xs", "sm", "md", "lg", "xl", "0", "1", "2", "3", "4", "5"};
        for (auto l : lv) if (val == l) { put(out, "elevation", isNum(val) ? val : quote(val)); return true; }
        err = "ظلّ غير معروف '" + val + "' (none xs sm md lg xl أو 0..5)"; return false;
    }
    // ألوان: bg fg bd ring glow
    std::string c;
    if (target == "bd") {
        std::string w = "1", col = val;
        size_t cp = val.find(':');
        if (cp != std::string::npos) { w = val.substr(0, cp); col = val.substr(cp + 1); }
        else if (isNum(val, false)) { w = val; col.clear(); }
        if (!isNum(w, false)) { err = "حدّ: bd2 أو bd2:primary أو bd:primary"; return false; }
        put(out, "border", w);
        if (!col.empty()) { if (!colorExpr(col, c, err)) return false; put(out, "borderColor", quote(c)); }
        return true;
    }
    if (val.empty()) { err = std::string("'") + kd.key + "' يحتاج لوناً (" + kd.key + ":primary)"; return false; }
    if (target == "bg") {
        if (val.find('>') != std::string::npos) {
            if (!gradientExpr(val, c, err)) return false;
            put(out, kMarkGrad, quote(c)); return true;
        }
        if (!colorExpr(val, c, err)) return false;
        put(out, "bg", quote(c)); return true;
    }
    if (target == "fg") {
        if (val == "auto") { put(out, kMarkAuto, "true"); return true; }
        if (!colorExpr(val, c, err)) return false;
        put(out, "color", quote(c)); return true;
    }
    if (target == "ring") {
        if (!colorExpr(val, c, err)) return false;
        put(out, "outline", "2"); put(out, "outline_color", quote(c)); return true;
    }
    if (target == "glow") { // توهّج ملوّن: ظلّ كبير بلون
        if (!colorExpr(val, c, err)) return false;
        put(out, "elevation", quote("lg")); put(out, "shadowColor", quote(c)); return true;
    }
    err = "مفتاح غير معالَج"; return false;
}

} // namespace detail

// يفكّ سلسلة الرموز إلى سمات. look: بحث عن نمط مسمّى (اختياري). يعيد false مع رسالة في err.
inline bool expand(const std::string& specIn, const StyleLookup& look, Pairs& out, std::string& err, int depth = 0) {
    using namespace detail;
    if (depth > 8) { err = "تداخل أنماط أعمق من اللازم"; return false; }
    std::string spec = specIn;
    if (spec.size() >= 2 && (spec.front() == '"' || spec.front() == '\'') && spec.back() == spec.front()) spec = spec.substr(1, spec.size() - 2);
    std::vector<std::string> toks(1);
    for (char c : spec) {
        if (std::isspace((unsigned char)c) || c == ',') { if (!toks.back().empty()) toks.emplace_back(); }
        else toks.back() += c;
    }
    for (auto& t : toks) {
        if (t.empty()) continue;
        if (look) if (const Pairs* st = look(t)) { for (auto& p : *st) put(out, p.first, p.second); continue; }
        if (applyFlag(t, out)) continue;
        bool done = false, keyMatched = false;
        std::string lastErr;
        // الأطول أولاً: minw قبل m، bd قبل b…
        std::vector<const KeyDef*> byLen;
        for (auto& kd : valueKeys()) byLen.push_back(&kd);
        std::stable_sort(byLen.begin(), byLen.end(), [](const KeyDef* a, const KeyDef* b) { return std::string(a->key).size() > std::string(b->key).size(); });
        for (auto kd : byLen) {
            const std::string k = kd->key;
            if (t.size() < k.size() || t.compare(0, k.size(), k) != 0) continue;
            std::string rest = t.substr(k.size());
            if (!rest.empty() && rest[0] == ':') rest = rest.substr(1);
            const std::string kind = kd->kind;
            bool needsVal = !(std::string(kd->target) == "bd"); // bd يقبل بلا قيمة
            if (rest.empty() && needsVal) { keyMatched = true; lastErr = "'" + k + "' يحتاج قيمة"; continue; }
            std::string e;
            Pairs tmp = out;
            if (applyValue(*kd, rest, tmp, e)) { out = tmp; done = true; break; }
            keyMatched = true; lastErr = e;
        }
        if (done) continue;
        std::vector<std::string> pool = flagNames();
        for (auto& kd : valueKeys()) pool.push_back(kd.key);
        size_t hl = 0; while (hl < t.size() && std::isalpha((unsigned char)t[hl])) ++hl;
        const std::string head = t.substr(0, hl);
        const bool headKnown = std::find(pool.begin(), pool.end(), head) != pool.end();
        if (keyMatched) { err = "'" + t + "': " + lastErr + (headKnown ? "" : didYouMean(head, pool)); return false; }
        err = "رمز غير معروف '" + t + "' في s=" + didYouMean(head.empty() ? t : head, pool);
        return false;
    }
    return true;
}

// تُستدعى بعد دمج كل السمات (عنصر + class + for): تحسم العلامات المؤجَّلة حسب نوع العنصر (الاسم بحروف صغيرة).
// attrs: قائمة (مفتاح, قيمة) بصيغة المترجم نفسها؛ المفاتيح الصريحة تغلب المشتقّة من s=.
inline void finalize(const std::string& tagLower, std::vector<std::pair<std::string, std::string>>& attrs) {
    auto find = [&](const std::string& k) -> int {
        for (size_t i = 0; i < attrs.size(); ++i) if (attrs[i].first == k) return (int)i;
        return -1;
    };
    bool any = false;
    for (auto& a : attrs) if (!a.first.empty() && a.first[0] == '@') { any = true; break; }
    if (!any) return;
    auto take = [&](const char* mark, std::string& val) {
        int i = find(mark);
        if (i < 0) return false;
        val = attrs[i].second; attrs.erase(attrs.begin() + i); return true;
    };
    std::string v;
    if (take(kMarkFs, v)) {
        const char* key = (tagLower == "button" || tagLower == "iconbutton") ? "labelSize" : "size";
        if (find(key) < 0) attrs.emplace_back(key, v);
    }
    if (take(kMarkGrad, v)) {
        const char* key = (tagLower == "screen") ? "bg" : "gradient";
        if (find(key) < 0 && !(std::string(key) == "gradient" && find("gradient") >= 0)) attrs.emplace_back(key, v);
    }
    if (take(kMarkAuto, v)) {
        // أساس التباين: bg الصريح، وإلا أول محطة في التدرّج.
        std::string base;
        int ib = find("bg"), ig = find("gradient");
        auto unq = [](std::string s) { if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2); return s; };
        if (ib >= 0) base = unq(attrs[ib].second);
        else if (ig >= 0) {
            std::string g = unq(attrs[ig].second); int lvl = 0; size_t e = 0;
            for (; e < g.size(); ++e) { if (g[e] == '(') lvl++; else if (g[e] == ')') lvl--; else if (g[e] == ',' && lvl == 0) break; }
            base = g.substr(0, e);
        }
        if (!base.empty() && find("color") < 0) attrs.emplace_back("color", detail::quote("contrast(" + base + ")"));
    }
}

} // namespace fx
} // namespace indsin
