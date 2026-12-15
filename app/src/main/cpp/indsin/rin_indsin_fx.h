// rin_indsin_fx.h — «Fx»: لغة التخصيص الحر المختصرة لـ indsin     s="p16 r20 bg:primary-10 md:p24 hover:lift4"
//
// سمة واحدة `s="…"` تحلّ محلّ عشر سمات. بلا وحدات ولا فاصلة منقوطة ولا محدِّدات (selectors).
// رمز = [متغيّر:]مفتاح[قيمة] — القيمة ملصوقة (p16) أو بنقطتين (bg:primary). اللاحق يغلب السابق.
//
//   المسافات   p16 px20 py8 pt pr pb pl · m16 mx my mt mr mb ml (تقبل السالب) · g12 (gap) gx gy
//   الحجم      w200 w50% w60vw wfull wthird h80 · minw minh maxw maxh · sq48 (عرض=ارتفاع) · ar16:9 · full wfull hfull
//   الشكل      r16 rfull · pill round square · clip
//   الألوان    bg:primary  fg:!primary  fg:auto  bd2:primary  bt/br/bb/bl2:info (حدّ لجهة)  ring:info  glow:primary
//              sh:lg  sh:lg:primary (ظلّ بلون)  o60 (شفافية العنصر)  bgo40 (شفافية الخلفية فقط)
//   النص       fs20 fw600 lh1.5 ls1 lines2 · b i u strike · tl tc tr · up low cap · mono serif font:اسم · trunc · tg:a>b (نص متدرّج)
//   التخطيط    row col wrap · between around evenly start end · ctr hctr vctr · top mid bottom · grow · hide show
//   شبكة       cols3 · span2 rspan2 · grid160 (أعمدة تتكيّف بحدّ أدنى 160)
//   مظهر       blur8 bblur12 glass · rot45 scale1.1 · z10 · dashed dotted · pat:dots patc:info pats:8 · cur:pointer
//   حركة       anim:fade-in dur400 delay100 loop · trans200 (انتقال)
//   موضع       abs rel sticky inset8 · self:center · scroll scrollx scrolly
//
// متغيّرات الحالة والشاشة (بادئة قبل أي رمز، وتتركّب):
//   md:p24 lg:cols3 xl:hide dark:bg:#101018       ← نقاط توقف (sm md lg xl) ووضع (dark print)
//   hover:bg:primary+10 hover:lift4 hover:scale1.04 hover:sh:lg  ← مرور     press:scale.96  ← ضغط     focus:ring:info ← تركيز
//
// حساب الألوان داخل الرمز (يُترجَم إلى lighten/darken/alpha/mix/contrast/saturate فيتبع الثيم):
//   primary+20 فاتح · primary-10 داكن · primary/40 شفافية · primary^30 تشبّع (^-30 يخفّف)
//   a~b مزج 50٪ · a~b~30 حصة b = 30٪ · !c أبيض/داكن الأوضح فوق c · تسلسل: primary-10/50 · دالة جاهزة: mix(a,b,30)
//   تدرّج: bg:primary>info>#FF5FA2@135   (الزاوية بعد @)
//
// متغيّرات وأنماط (في <Styles>):
//   $brand : #6C5CE7                 ← متغيّر نصّي يُستعمل في أي رمز:  bg:$brand-10  fg:$brand+40
//   card   : p16 r20 bg:surface      ← نمط مسمّى (يُستعمل كرمز، ويقبل متغيّراً:  md:card)
//   chip($c) : px12 py6 pill bg:$c/25 fg:$c+30    ← نمط بوسائط:  s="chip(success)"  s="chip(#FF5FA2)"
//   Button : r24 fs16                ← حرف كبير = افتراضي لكل عناصر النوع
//
// التوسيع وقت الترجمة إلى سمات indsin العادية (بلا أي تغيير في المحرّك/المُرسِم/أندرويد).
// السمات الصريحة على العنصر تغلب s=، وs= تغلب class= وافتراضيات <Style for=…>.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace indsin {
namespace fx {

using Pairs = std::vector<std::pair<std::string, std::string>>; // (مفتاح, قيمة Rin جاهزة)
using StyleLookup = std::function<const Pairs*(const std::string&)>;

struct Macro {                       // نمط بوسائط: chip($c) : bg:$c/25 …
    std::vector<std::string> params; // بلا $
    std::string body;                // نص الرموز الخام
};
struct Env {
    StyleLookup look;                                                    // نمط مسمّى جاهز
    std::function<const Macro*(const std::string&)> macro;               // نمط بوسائط
    std::function<const std::string*(const std::string&)> var;           // متغيّر $name
};

// مفاتيح علامات مؤجَّلة: تُحسم عند اكتمال دمج السمات حسب نوع العنصر (انظر finalize). قد تحمل لاحقة «_md» للمتغيّرات.
inline const char* kMarkFs = "@fs";       // حجم الخط: size (أو labelSize للزر)
inline const char* kMarkGrad = "@grad";   // تدرّج: gradient (أو bg للشاشة)
inline const char* kMarkAuto = "@autofg"; // fg:auto — لون نص بتباين تلقائي فوق bg النهائي

namespace detail {

inline std::string quote(const std::string& v) {
    std::string q = "\"";
    for (char c : v) { if (c == '"' || c == '\\') q += '\\'; q += c; }
    return q + "\"";
}
inline std::string unquote(std::string s) {
    if (s.size() >= 2 && (s.front() == '"' || s.front() == '\'') && s.back() == s.front()) s = s.substr(1, s.size() - 2);
    return s;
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

// «.96» → «0.96» و«+5» → «5» (الرقم يصير تعبير Rin في RinWeb فلا يقبل البدء بنقطة)
inline std::string normNum(std::string v) {
    if (!v.empty() && v[0] == '+') v = v.substr(1);
    if (!v.empty() && v[0] == '.') v = "0" + v;
    else if (v.size() > 1 && v[0] == '-' && v[1] == '.') v = "-0" + v.substr(1);
    return v;
}

// ألوان مسمّاة جاهزة (hex ثابت فتعمل في كل المضيفين): bg:pink · fg:teal/50 · bg:blue+20
inline const char* namedColor(const std::string& n) {
    static const std::map<std::string, const char*> m = {
        {"red", "#E53935"}, {"orange", "#FB8C00"}, {"amber", "#FFB300"}, {"yellow", "#FDD835"}, {"lime", "#C0CA33"}, {"green", "#43A047"},
        {"mint", "#26A69A"}, {"teal", "#00897B"}, {"cyan", "#00ACC1"}, {"sky", "#29B6F6"}, {"blue", "#1E88E5"}, {"indigo", "#3949AB"},
        {"violet", "#7E57C2"}, {"purple", "#8E24AA"}, {"pink", "#EC407A"}, {"rose", "#F43F5E"}, {"brown", "#6D4C41"}, {"gold", "#D4AF37"},
        {"navy", "#1A237E"}, {"slate", "#607D8B"}, {"gray", "#9E9E9E"}, {"grey", "#9E9E9E"}, {"silver", "#CFD8DC"}, {"coral", "#FF7F50"}};
    auto i = m.find(n); return i == m.end() ? nullptr : i->second;
}
// قيم مسمّاة للحشو/الهامش/التباعد/الزوايا (تمرّ كنص للمحرّك)
inline bool namedSpace(const std::string& v) { return v == "compact" || v == "normal" || v == "comfortable" || v == "spacious"; }
inline bool namedRadius(const std::string& v) { return v == "sharp" || v == "soft" || v == "round" || v == "pill"; }

// نسبة: «20» أو «0.3» → صيغة تقبلها دوال اللون (20% / 0.3)
inline std::string ratioArg(const std::string& n) {
    if (n.find('.') != std::string::npos && std::atof(n.c_str()) <= 1.0) return n;
    return n + "%";
}

// يقسم على فاصل خارج الأقواس
inline std::vector<std::string> splitTop(const std::string& s, char sep) {
    std::vector<std::string> out(1); int lvl = 0;
    for (char c : s) {
        if (c == '(') ++lvl; else if (c == ')') --lvl;
        if (c == sep && lvl == 0) out.emplace_back(); else out.back() += c;
    }
    return out;
}

// سلسلة لون واحدة: أساس + عمليات متتالية (+N -N /N ^N ^-N) — تُطبَّق من اليسار لليمين.
// الأساس: #hex · اسم (دور/لون CSS) · دالة جاهزة name(...)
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
        if (i < n && t[i] == '(') { // دالة جاهزة: mix(a,b,30) · rgb(1,2,3) · hsl(…)
            int lvl = 0; size_t k = i;
            for (; k < n; ++k) { if (t[k] == '(') ++lvl; else if (t[k] == ')' && --lvl == 0) break; }
            if (k >= n) { err = "قوس غير مغلق في '" + t + "'"; return false; }
            cur = t.substr(0, k + 1); i = k + 1;
        } else if (cur == "white") cur = "#FFFFFF"; else if (cur == "black") cur = "#000000";
        else if (const char* nc = namedColor(cur)) cur = nc;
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
    std::vector<std::string> parts = splitTop(t, '~');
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
    std::vector<std::string> parts = splitTop(stops, '>');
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

inline bool isWord(const std::string& v) {
    if (v.empty()) return false;
    for (char c : v) if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == ' ')) return false;
    return true;
}

// kind: n=رقم (يقبل السالب) · u=رقم موجب/عشري · s=حجم · w=كلمة (نص) · sp=معالجة خاصة
struct KeyDef { const char* key; const char* kind; const char* target; };
inline const std::vector<KeyDef>& valueKeys() {
    static const std::vector<KeyDef> k = {
        {"p", "n", "padding"}, {"px", "n", "padding_x"}, {"py", "n", "padding_y"}, {"pt", "n", "padding_top"},
        {"pr", "n", "padding_right"}, {"pb", "n", "padding_bottom"}, {"pl", "n", "padding_left"},
        {"m", "n", "margin"}, {"mx", "n", "margin_x"}, {"my", "n", "margin_y"}, {"mt", "n", "margin_top"},
        {"mr", "n", "margin_right"}, {"mb", "n", "margin_bottom"}, {"ml", "n", "margin_left"},
        {"g", "n", "gap"}, {"gx", "n", "column_gap"}, {"gy", "n", "row_gap"},
        {"w", "s", "width"}, {"h", "s", "height"}, {"minw", "s", "min_width"}, {"minh", "s", "min_height"},
        {"maxw", "s", "max_width"}, {"maxh", "s", "max_height"}, {"sq", "s", "width,height"},
        {"r", "sp", "radius"}, {"fs", "sp", "fs"}, {"fw", "sp", "fw"}, {"o", "sp", "o"}, {"bgo", "sp", "bgo"},
        {"bg", "sp", "bg"}, {"fg", "sp", "fg"}, {"bd", "sp", "bd"}, {"ring", "sp", "ring"},
        {"bt", "sp", "border_top"}, {"br", "sp", "border_right"}, {"bb", "sp", "border_bottom"}, {"bl", "sp", "border_left"},
        {"glow", "sp", "glow"}, {"sh", "sp", "sh"}, {"ar", "sp", "ar"}, {"tg", "sp", "tg"},
        // أسماء طويلة مقروءة (مرادفات)
        {"pad", "n", "padding"}, {"padx", "n", "padding_x"}, {"pady", "n", "padding_y"}, {"margin", "n", "margin"}, {"gap", "n", "gap"},
        {"radius", "sp", "radius"}, {"width", "s", "width"}, {"height", "s", "height"}, {"color", "sp", "fg"}, {"opacity", "sp", "o"},
        {"border", "sp", "bd"}, {"shadow", "sp", "sh"}, {"size", "sp", "fs"}, {"weight", "sp", "fw"}, {"background", "sp", "bg"},
        // نص
        {"lh", "u", "line_height"}, {"ls", "n", "letter_spacing"}, {"lines", "u", "max_lines,maxLines"}, {"font", "w", "font"},
        // شبكة
        {"cols", "u", "columns"}, {"span", "u", "col_span"}, {"rspan", "u", "row_span"}, {"grid", "u", "columns_min"},
        // مظهر
        {"blur", "u", "blur"}, {"bblur", "u", "backdrop_blur"}, {"rot", "n", "rotate"}, {"scale", "u", "scale"},
        {"z", "n", "z"}, {"inset", "n", "inset"}, {"lift", "u", "lift"},
        {"pat", "w", "pattern"}, {"patc", "sp", "pattern_color"}, {"pats", "u", "pattern_size"},
        {"cur", "w", "cursor"}, {"fit", "w", "fit"}, {"self", "w", "align_self"},
        // حركة
        {"anim", "w", "animate"}, {"dur", "u", "duration"}, {"delay", "u", "delay"}, {"trans", "u", "transition"},
    };
    return k;
}
inline const std::vector<std::string>& flagNames() {
    static const std::vector<std::string> f = {
        "b", "i", "u", "strike", "tl", "tc", "tr", "up", "low", "cap", "mono", "serif", "trunc",
        "row", "col", "wrap", "nowrap", "between", "around", "evenly", "start", "end", "ctr", "hctr", "vctr", "top", "mid", "bottom",
        "grow", "hide", "show", "pill", "round", "square", "clip", "glass", "full", "wfull", "hfull",
        "bold", "italic", "underline", "uppercase", "lowercase", "capitalize", "center", "hidden", "ellipsis", "relative", "absolute", "rtl", "ltr", "mxauto",
        "dashed", "dotted", "solid", "abs", "rel", "sticky", "noselect", "pointer", "scroll", "scrollx", "scrolly", "loop"};
    return f;
}
// المتغيّرات المسموحة كبادئة
inline bool isBreakpoint(const std::string& v) { return v == "sm" || v == "md" || v == "lg" || v == "xl" || v == "dark" || v == "print"; }
inline bool isState(const std::string& v) { return v == "hover" || v == "press" || v == "focus"; }

inline void put(Pairs& out, const std::string& k, const std::string& v) {
    for (auto& p : out) if (p.first == k) { p.second = v; return; }
    out.emplace_back(k, v);
}

inline bool applyFlag(const std::string& tin, Pairs& out) {
    static const std::map<std::string, std::string> alias = {{"bold", "b"}, {"italic", "i"}, {"underline", "u"}, {"uppercase", "up"}, {"lowercase", "low"},
        {"capitalize", "cap"}, {"center", "ctr"}, {"hidden", "hide"}, {"ellipsis", "trunc"}, {"relative", "rel"}, {"absolute", "abs"}};
    auto al = alias.find(tin); const std::string t = al == alias.end() ? tin : al->second;
    if (t == "rtl") { put(out, "dir", quote("rtl")); return true; }
    if (t == "ltr") { put(out, "dir", quote("ltr")); return true; }
    if (t == "mxauto") { put(out, "center", "true"); return true; }
    if (t == "b") put(out, "bold", "true");
    else if (t == "i") put(out, "italic", "true");
    else if (t == "u") put(out, "underline", "true");
    else if (t == "strike") put(out, "decoration", quote("line-through"));
    else if (t == "tl") put(out, "text_align", quote("left"));
    else if (t == "tc") put(out, "text_align", quote("center"));
    else if (t == "tr") put(out, "text_align", quote("right"));
    else if (t == "up") put(out, "text_transform", quote("uppercase"));
    else if (t == "low") put(out, "text_transform", quote("lowercase"));
    else if (t == "cap") put(out, "text_transform", quote("capitalize"));
    else if (t == "mono") put(out, "font", quote("mono"));
    else if (t == "serif") put(out, "font", quote("serif"));
    else if (t == "trunc") { put(out, "truncate", "true"); put(out, "maxLines", "1"); }
    else if (t == "row") put(out, "direction", quote("row"));
    else if (t == "col") put(out, "direction", quote("column"));
    else if (t == "wrap") put(out, "wrap", "true");
    else if (t == "nowrap") put(out, "wrap", "false");
    else if (t == "between" || t == "around" || t == "evenly" || t == "start" || t == "end") put(out, "justify", quote(t));
    else if (t == "ctr") { put(out, "justify", quote("center")); put(out, "align", quote("center")); }
    else if (t == "hctr") put(out, "align", quote("center"));
    else if (t == "vctr") put(out, "valign", quote("center"));
    else if (t == "top") put(out, "valign", quote("top"));
    else if (t == "mid") put(out, "valign", quote("center"));
    else if (t == "bottom") put(out, "valign", quote("bottom"));
    else if (t == "hide") put(out, "visible", "false");
    else if (t == "show") put(out, "visible", "true");
    else if (t == "pill") put(out, "radius", "999");
    else if (t == "round") { put(out, "radius", "999"); put(out, "aspect", "1"); } // دائرة: يلزم عرض (w48) فيتبعه الارتفاع
    else if (t == "square") put(out, "radius", "0");
    else if (t == "clip") put(out, "clip", "true");
    else if (t == "glass") put(out, "glass", "true");
    else if (t == "full" || t == "wfull") put(out, "width", quote("full"));
    else if (t == "hfull") put(out, "height", quote("full"));
    else if (t == "grow") put(out, "weight", "1"); // يتمدّد في Row/Column (flex-grow)
    else if (t == "dashed" || t == "dotted" || t == "solid") put(out, "border_style", quote(t));
    else if (t == "abs") put(out, "position", quote("absolute"));
    else if (t == "rel") put(out, "position", quote("relative"));
    else if (t == "sticky") put(out, "sticky", "true");
    else if (t == "noselect") put(out, "select", "false");
    else if (t == "pointer") put(out, "cursor", quote("pointer"));
    else if (t == "scroll") put(out, "overflow", quote("scroll"));
    else if (t == "scrollx") put(out, "overflow_x", quote("scroll"));
    else if (t == "scrolly") put(out, "overflow_y", quote("scroll"));
    else if (t == "loop") put(out, "repeat", "true");
    else return false;
    return true;
}

// «2» أو «2:primary» → عرض + لون (للحدود)
inline bool widthColor(const std::string& val, const char* name, std::string& w, std::string& col, std::string& err) {
    w = "1"; col = val;
    size_t cp = val.find(':');
    if (cp != std::string::npos) { w = val.substr(0, cp); col = val.substr(cp + 1); }
    else if (isNum(val, false)) { w = val; col.clear(); }
    if (!isNum(w, false)) { err = std::string(name) + ": الشكل " + name + "2 أو " + name + "2:primary أو " + name + ":primary"; return false; }
    if (!col.empty()) { std::string c; if (!colorExpr(col, c, err)) return false; col = c; }
    return true;
}

inline bool applyValue(const KeyDef& kd, const std::string& val, Pairs& out, std::string& err) {
    const std::string kind = kd.kind, target = kd.target;
    auto each = [&](const std::string& list, const std::string& v) {
        for (size_t p = 0; p <= list.size();) {
            size_t e = list.find(',', p); std::string one = list.substr(p, e == std::string::npos ? std::string::npos : e - p);
            put(out, one, v); if (e == std::string::npos) break; p = e + 1;
        }
    };
    if (kind == "n" && namedSpace(val) && (target.compare(0, 7, "padding") == 0 || target.compare(0, 6, "margin") == 0 || target.find("gap") != std::string::npos)) { put(out, target, quote(val)); return true; }
    if (kind == "n" || kind == "u") {
        if (!isNum(val, kind == "n")) { err = std::string("بعد '") + kd.key + "' لازم رقم" + (kind == "n" ? "" : " موجب") + " (مثل " + kd.key + "16)"; return false; }
        each(target, normNum(val)); return true;
    }
    if (kind == "s") {
        std::string v;
        if (!sizeValue(val, v)) { err = std::string("قيمة حجم غير صالحة '") + val + "' بعد '" + kd.key + "' (رقم · 50% · 60vw · full half third quarter)"; return false; }
        each(target, v); return true;
    }
    if (kind == "w") {
        if (!isWord(val)) { err = std::string("بعد '") + kd.key + "' لازم كلمة (مثل " + kd.key + ":اسم)"; return false; }
        put(out, target, quote(val)); return true;
    }
    if (target == "radius") {
        if (val == "full") put(out, "radius", "999");
        else if (namedRadius(val)) put(out, "radius", quote(val));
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
    if (target == "o" || target == "bgo") {
        if (!isNum(val, false)) { err = std::string("بعد '") + kd.key + "' لازم رقم (" + kd.key + "60 = 60%)"; return false; }
        put(out, target == "o" ? "opacity" : "bg_opacity", quote(val + "%")); return true;
    }
    if (target == "ar") {
        if (isNum(val, false)) put(out, "aspect", val);
        else if (val.find(':') != std::string::npos) put(out, "aspect", quote(val));
        else { err = "بعد 'ar' لازم نسبة (ar16:9 أو ar1.5)"; return false; }
        return true;
    }
    if (target == "sh") { // مستوى[:لون]
        std::string lvl = val, col;
        size_t cp = val.find(':');
        if (cp != std::string::npos) { lvl = val.substr(0, cp); col = val.substr(cp + 1); }
        static const char* lv[] = {"none", "xs", "sm", "md", "lg", "xl", "0", "1", "2", "3", "4", "5"};
        bool ok = false;
        for (auto l : lv) if (lvl == l) ok = true;
        if (!ok) { err = "ظلّ غير معروف '" + lvl + "' (none xs sm md lg xl أو 0..5)"; return false; }
        put(out, "elevation", isNum(lvl) ? lvl : quote(lvl));
        if (!col.empty()) { std::string c; if (!colorExpr(col, c, err)) return false; put(out, "shadowColor", quote(c)); }
        return true;
    }
    std::string c;
    if (target == "bd") {
        std::string w, col;
        if (!widthColor(val, "bd", w, col, err)) return false;
        put(out, "border", w);
        if (!col.empty()) put(out, "borderColor", quote(col));
        return true;
    }
    if (target.compare(0, 7, "border_") == 0) { // bt/br/bb/bl: «3 primary»
        std::string w, col;
        if (!widthColor(val, kd.key, w, col, err)) return false;
        put(out, target, quote(w + (col.empty() ? "" : " " + col)));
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
    if (target == "tg") { // نص متدرّج (ويب)
        if (val.find('>') == std::string::npos) { err = "tg: تدرّج لازم (tg:primary>info@90)"; return false; }
        if (!gradientExpr(val, c, err)) return false;
        put(out, "text_gradient", quote(c)); return true;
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
    if (target == "pattern_color") {
        if (!colorExpr(val, c, err)) return false;
        put(out, "pattern_color", quote(c)); return true;
    }
    if (target == "glow") { // توهّج ملوّن: ظلّ كبير بلون
        if (!colorExpr(val, c, err)) return false;
        put(out, "elevation", quote("lg")); put(out, "shadowColor", quote(c)); return true;
    }
    err = "مفتاح غير معالَج"; return false;
}

// ── المتغيّرات: بادئة قبل الرمز ──────────────────────────────────────────────────────────────────────
// bp: sm md lg xl dark print ⇒ لاحقة _bp على كل مفتاح (يطبّقها المحرّك الأصلي والويب)
// hover/press/focus ⇒ سمات حالة الويب (hover_bg · hover_color · hover_opacity · hover_elevation · hover_scale · hover_lift · active_scale · focus_ring)
inline bool applyVariants(const std::vector<std::string>& vars, Pairs& tmp, std::string& err) {
    if (vars.empty()) return true;
    std::string bp, st;
    for (auto& v : vars) {
        if (isBreakpoint(v)) { if (!bp.empty() && bp != v) { err = "نقطة توقف واحدة فقط في الرمز الواحد ('" + bp + "' و'" + v + "')"; return false; } bp = v; }
        else { if (!st.empty() && st != v) { err = "حالة واحدة فقط في الرمز الواحد ('" + st + "' و'" + v + "')"; return false; } st = v; }
    }
    if (!bp.empty() && !st.empty()) { err = "لا يُجمع '" + bp + ":' مع '" + st + ":' في رمز واحد"; return false; }
    Pairs res;
    if (!bp.empty()) {
        for (auto& p : tmp) put(res, p.first + "_" + bp, p.second);
        tmp = res; return true;
    }
    static const char* hint = "hover: يدعم bg · fg · o · sh · scale · lift";
    for (auto& p : tmp) {
        const std::string& k = p.first;
        std::string nk;
        if (st == "hover") {
            if (k == "bg") nk = "hover_bg"; else if (k == kMarkGrad) nk = "hover_bg";
            else if (k == "color") nk = "hover_color"; else if (k == "opacity") nk = "hover_opacity";
            else if (k == "elevation") nk = "hover_elevation"; else if (k == "scale") nk = "hover_scale"; else if (k == "lift") nk = "hover_lift";
            else if (k == "shadowColor") nk = "shadowColor";
            else { err = std::string(hint); return false; }
        } else if (st == "press") {
            if (k == "scale") nk = "active_scale";
            else { err = "press: يدعم scale فقط (press:scale.96)"; return false; }
        } else { // focus
            if (k == "outline") continue;
            if (k == "outline_color") { nk = "focus_ring"; }
            else { err = "focus: يدعم ring فقط (focus:ring:info)"; return false; }
        }
        put(res, nk, p.second);
    }
    tmp = res; return true;
}

// استبدال $name: وسائط النمط أولاً ثم متغيّرات <Styles>
inline bool substituteVars(const std::string& in, const std::map<std::string, std::string>& locals, const Env& env, std::string& out, std::string& err) {
    out.clear();
    for (size_t i = 0; i < in.size();) {
        if (in[i] != '$') { out += in[i++]; continue; }
        size_t j = i + 1;
        while (j < in.size() && (std::isalnum((unsigned char)in[j]) || in[j] == '_')) ++j;
        const std::string name = in.substr(i + 1, j - i - 1);
        if (name.empty()) { err = "'$' بلا اسم متغيّر"; return false; }
        auto it = locals.find(name);
        if (it != locals.end()) out += it->second;
        else if (const std::string* v = env.var ? env.var(name) : nullptr) out += *v;
        else { err = "متغيّر غير معرَّف '$" + name + "' (عرّفه في <Styles>:  $" + name + " : قيمة)"; return false; }
        i = j;
    }
    return true;
}

} // namespace detail

// يفكّ سلسلة الرموز إلى سمات. يعيد false مع رسالة في err.
inline bool expand(const std::string& specIn, const Env& env, Pairs& out, std::string& err, int depth = 0,
                   const std::map<std::string, std::string>& locals = {}) {
    using namespace detail;
    if (depth > 8) { err = "تداخل أنماط أعمق من اللازم"; return false; }
    std::string spec = unquote(specIn);
    if (spec.find('$') != std::string::npos) { std::string s2; if (!substituteVars(spec, locals, env, s2, err)) return false; spec = s2; }
    // الرموز تُفصل بمسافة أو فاصلة خارج الأقواس
    std::vector<std::string> toks(1); int lvl = 0;
    for (char c : spec) {
        if (c == '(') ++lvl; else if (c == ')') --lvl;
        if (lvl == 0 && (std::isspace((unsigned char)c) || c == ',')) { if (!toks.back().empty()) toks.emplace_back(); }
        else toks.back() += c;
    }
    std::vector<const KeyDef*> byLen;
    for (auto& kd : valueKeys()) byLen.push_back(&kd);
    std::stable_sort(byLen.begin(), byLen.end(), [](const KeyDef* a, const KeyDef* b) { return std::string(a->key).size() > std::string(b->key).size(); });

    for (auto& tokRaw : toks) {
        if (tokRaw.empty()) continue;
        std::string t = tokRaw;
        // بادئات المتغيّرات: md: hover: dark: …
        std::vector<std::string> variants;
        for (;;) {
            size_t c = t.find(':');
            if (c == std::string::npos) break;
            const std::string pre = t.substr(0, c);
            if (!isBreakpoint(pre) && !isState(pre)) break;
            variants.push_back(pre); t = t.substr(c + 1);
        }
        if (t.empty()) { err = "'" + tokRaw + "': بعد '" + variants.back() + ":' لازم رمز"; return false; }
        Pairs tmp;
        bool done = false;
        // نمط بوسائط: name(args)
        size_t lp = t.find('(');
        if (lp != std::string::npos && lp > 0 && t.back() == ')' && env.macro) {
            const std::string name = t.substr(0, lp);
            if (const Macro* m = env.macro(name)) {
                std::vector<std::string> args = splitTop(t.substr(lp + 1, t.size() - lp - 2), ',');
                if (args.size() == 1 && args[0].empty()) args.clear();
                if (args.size() != m->params.size()) { err = "النمط '" + name + "' يحتاج " + std::to_string(m->params.size()) + " وسيط/وسائط لا " + std::to_string(args.size()); return false; }
                std::map<std::string, std::string> loc = locals;
                for (size_t k = 0; k < args.size(); ++k) {
                    std::string a; // الوسيط نفسه قد يحوي $var
                    if (!substituteVars(args[k], locals, env, a, err)) return false;
                    size_t b = a.find_first_not_of(" \t"), e = a.find_last_not_of(" \t");
                    loc[m->params[k]] = b == std::string::npos ? "" : a.substr(b, e - b + 1);
                }
                std::string e2;
                if (!expand(m->body, env, tmp, e2, depth + 1, loc)) { err = "في النمط '" + name + "': " + e2; return false; }
                done = true;
            }
        }
        if (!done && env.look) if (const Pairs* st = env.look(t)) { tmp = *st; done = true; }
        if (!done && applyFlag(t, tmp)) done = true;
        if (!done) {
            bool keyMatched = false;
            std::string firstErr;
            // الأطول أولاً: minw قبل m، bgo قبل bg، bd قبل b…
            for (auto kd : byLen) {
                const std::string k = kd->key;
                if (t.size() < k.size() || t.compare(0, k.size(), k) != 0) continue;
                std::string rest = t.substr(k.size());
                if (!rest.empty() && rest[0] == ':') rest = rest.substr(1);
                const bool needsVal = !(std::string(kd->target) == "bd");
                if (rest.empty() && needsVal) { if (!keyMatched) firstErr = "'" + k + "' يحتاج قيمة"; keyMatched = true; continue; }
                std::string e;
                Pairs one;
                if (applyValue(*kd, rest, one, e)) { tmp = one; done = true; break; }
                if (!keyMatched) firstErr = e;
                keyMatched = true;
            }
            if (!done) {
                std::vector<std::string> pool = flagNames();
                for (auto& kd : valueKeys()) pool.push_back(kd.key);
                size_t hl = 0; while (hl < t.size() && std::isalpha((unsigned char)t[hl])) ++hl;
                const std::string head = t.substr(0, hl);
                const bool headKnown = std::find(pool.begin(), pool.end(), head) != pool.end();
                if (keyMatched) { err = "'" + t + "': " + firstErr + (headKnown ? "" : didYouMean(head, pool)); return false; }
                err = "رمز غير معروف '" + t + "' في s=" + didYouMean(head.empty() ? t : head, pool);
                return false;
            }
        }
        std::string ve;
        if (!applyVariants(variants, tmp, ve)) { err = "'" + tokRaw + "': " + ve; return false; }
        for (auto& p : tmp) {
            if (p.first == "lift") { err = "'" + tokRaw + "': lift يعمل مع hover: فقط (hover:lift4)"; return false; }
            put(out, p.first, p.second);
        }
    }
    return true;
}

// توافق: بلا بيئة كاملة (أنماط مسمّاة فقط)
inline bool expand(const std::string& specIn, const StyleLookup& look, Pairs& out, std::string& err, int depth = 0) {
    Env env; env.look = look;
    return expand(specIn, env, out, err, depth);
}

// تُستدعى بعد دمج كل السمات (عنصر + class + for): تحسم العلامات المؤجَّلة حسب نوع العنصر (الاسم بحروف صغيرة).
// attrs: قائمة (مفتاح, قيمة) بصيغة المترجم نفسها؛ المفاتيح الصريحة تغلب المشتقّة من s=. العلامة قد تحمل لاحقة (@fs_md).
inline void finalize(const std::string& tagLower, std::vector<std::pair<std::string, std::string>>& attrs) {
    auto find = [&](const std::string& k) -> int {
        for (size_t i = 0; i < attrs.size(); ++i) if (attrs[i].first == k) return (int)i;
        return -1;
    };
    bool any = false;
    for (auto& a : attrs) if (!a.first.empty() && a.first[0] == '@') { any = true; break; }
    if (!any) return;
    auto unq = [](std::string s) { if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2); return s; };
    // نجمع العلامات أولاً (لا نعدّل القائمة أثناء المرور)
    std::vector<std::pair<std::string, std::string>> marks;
    for (size_t i = 0; i < attrs.size();) {
        if (!attrs[i].first.empty() && attrs[i].first[0] == '@') { marks.push_back(attrs[i]); attrs.erase(attrs.begin() + i); }
        else ++i;
    }
    const bool isBtn = (tagLower == "button" || tagLower == "iconbutton");
    // الحجم والتدرّج أولاً ثم التباين (لأنه يقرأ bg/gradient الناتجين)
    for (auto& m : marks) {
        const std::string name = m.first.substr(0, m.first.find('_')), sfx = m.first.find('_') == std::string::npos ? "" : m.first.substr(m.first.find('_'));
        if (name == kMarkFs) { std::string key = std::string(isBtn ? "labelSize" : "size") + sfx; if (find(key) < 0) attrs.emplace_back(key, m.second); }
        else if (name == kMarkGrad) { std::string key = std::string(tagLower == "screen" ? "bg" : "gradient") + sfx; if (find(key) < 0) attrs.emplace_back(key, m.second); }
    }
    for (auto& m : marks) {
        const std::string name = m.first.substr(0, m.first.find('_')), sfx = m.first.find('_') == std::string::npos ? "" : m.first.substr(m.first.find('_'));
        if (name != kMarkAuto) continue;
        // أساس التباين: bg الصريح، وإلا أول محطة في التدرّج (بنفس اللاحقة، وإلا الأساسية).
        std::string base;
        for (int pass = 0; pass < 2 && base.empty(); ++pass) {
            const std::string s2 = pass == 0 ? sfx : "";
            int ib = find("bg" + s2), ig = find("gradient" + s2);
            if (ib >= 0) base = unq(attrs[ib].second);
            else if (ig >= 0) {
                std::string g = unq(attrs[ig].second); int lvl = 0; size_t e = 0;
                for (; e < g.size(); ++e) { if (g[e] == '(') lvl++; else if (g[e] == ')') lvl--; else if (g[e] == ',' && lvl == 0) break; }
                base = g.substr(0, e);
            }
            if (sfx.empty()) break;
        }
        const std::string key = "color" + sfx;
        if (!base.empty() && find(key) < 0) attrs.emplace_back(key, detail::quote("contrast(" + base + ")"));
    }
}

} // namespace fx
} // namespace indsin
