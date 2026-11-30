// ============================================================================
//  rin_extra_natives15.cpp — دوال رموز الهروب والأحرف وقت التشغيل
// ----------------------------------------------------------------------------
//  يُضمَّن (#include) من rin_interpreter.cpp، ويُسجَّل عبر Interpreter::registerNativesEscape().
//  التوثيق الكامل: docs/ESCAPES.md — والمحرّك نفسه في rin_escape.h (مشترك مع المحلل المفرداتي).
//
//    unescape(s)              → نص     يفكّ كل تسلسلات الهروب داخل نص (\n \u{..} \N{name} \:name: \c{red} ...)
//                                       مفيد لنصوص قادمة من ملف/شبكة/إدخال المستخدم لا من الشيفرة.
//    escape(s[, mode])        → نص     العكس: mode = "basic" (افتراضي) | "ascii" | "json" | "named" | "invisible"
//    ansi(spec)               → نص     تسلسل ANSI من وصف سهل:  ansi("red,bold")  ansi("bg:#003,white")  ansi("/")
//    ansiStrip(s)             → نص     يحذف كل تسلسلات ANSI (للقياس والتخزين)
//    charByName(name)         → نص|nil الحرف باسمه:  charByName("heart")  charByName("flag-sa")  charByName("U+0627")
//    charName(ch)             → نص|nil أقصر اسم معروف لأول حرف في ch (nil إن لم يكن له اسم)
//    charNames([filter])      → مصفوفة كل الأسماء المعروفة (مرتّبة)، وإن أُعطي filter فالتي تحويه فقط
//    uchr(cp, ...)            → نص     نص UTF-8 من رقم/أرقام يونيكود:  uchr(128512)  uchr(72, 105)
//    uord(s)                  → رقم    رقم يونيكود لأول حرف في s (عكس uchr؛ بخلاف ord الذي يعيد البايت الأول)
//
//  دوال تجمع الهروب مع مفاهيم أخرى (عرض الطرفية · الاتجاه · الروابط · الإطارات):
//    displayWidth(s)          → رقم    عرض النص بخلايا الطرفية (يتجاهل ANSI؛ العربي المشكَّل/الخفي = 0؛ الصيني والإيموجي = 2)
//    style(text, spec)        → نص     يلفّ text بلون/نمط ثم يعيد الضبط:  style("خطأ", "red,bold")
//    fit(text, w[, align[, fill]]) → نص حشو إلى عرض w بخلايا الطرفية؛ align = "left"|"right"|"center"، fill حرف الحشو
//    bidi(text[, dir])        → نص     عزل اتجاه (Unicode isolates): dir = "rtl" | "ltr" | "auto"(افتراضي)
//    hyperlink(url, text)     → نص     رابط قابل للنقر في الطرفيات الحديثة (OSC 8)
//    box(text[, kind[, spec]])→ نص     إطار حول نص متعدد الأسطر: kind = "round"(افتراضي)|"light"|"heavy"|"double"|"ascii"، spec لون الإطار
//
//  أدوات نص إضافية (الجولة 3) — كلها تفهم عرض الطرفية وتحفظ ألوان ANSI:
//    toArabicDigits(s[, "ar"|"fa"]) → أرقام ٠١٢… (أو فارسية ۰۱۲…)    fromArabicDigits(s) → أرقام لاتينية (ويحوّل ٫ ٬ ،)
//    groupDigits(s[, sep])    → فواصل آلاف:  groupDigits("1234567") ← 1,234,567
//    truncateWidth(s, w[, ellipsis]) → قصّ بعرض الخلايا مع …    wrapText(s, w) → التفاف كلمات    indentLines(s, n[, pad]) → إزاحة الأسطر
//    gradient(text[, from, to, ...]) → تدرّج truecolor لكل حرف (بلا ألوان = قوس قزح)    rainbow(text)
//    reverseText(s) → عكس الحروف مع إبقاء التشكيل ملتصقاً    fullwidth(s) → ａｂｃ    stripInvisible(s) → يحذف rlm/lrm/zwsp/bidi...
//    isRtl(s) → true إن غلب العربي/العبري    codepoints(s) → مصفوفة أرقام يونيكود
// ============================================================================
#include "rin_interpreter.h"
#include "rin_escape.h"
#include <algorithm>

namespace rin {

// ---- دوال الألعاب الفورية (docs/GAME.md): sleepMs · clockMs · rawMode · keyPoll ----------------
// تُستعمل من lib/game.og.rin لتشغيل لعبة حيّة في الطرفية: حلقة بزمن ثابت + قراءة مفاتيح بلا انتظار.
// على غير POSIX (ويب/ويندوز) تبقى sleepMs/clockMs تعملان وتُرجع keyPoll() القيمة nil دائماً.
#include <chrono>
#include <thread>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <termios.h>
#include <unistd.h>
#include <poll.h>
#include <cstdlib>
namespace rin_game_term {
    inline termios& saved() { static termios t; return t; }
    inline bool& active() { static bool a = false; return a; }
    inline void restore() {
        if (active()) { tcsetattr(STDIN_FILENO, TCSANOW, &saved()); active() = false; }
    }
    inline bool enable() {
        if (active()) return true;
        if (!isatty(STDIN_FILENO)) return false;
        if (tcgetattr(STDIN_FILENO, &saved()) != 0) return false;
        termios raw = saved();
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0; raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) return false;
        active() = true;
        static bool hooked = false;
        if (!hooked) { std::atexit(restore); hooked = true; }
        return true;
    }
    // يقرأ مفتاحاً واحداً إن وُجد (بلا انتظار) ويُرجع اسمه؛ فارغ = لا شيء.
    inline std::string poll1() {
        pollfd pf{STDIN_FILENO, POLLIN, 0};
        if (::poll(&pf, 1, 0) <= 0) return "";
        unsigned char c;
        if (::read(STDIN_FILENO, &c, 1) != 1) return "";
        if (c == 27) {
            pollfd p2{STDIN_FILENO, POLLIN, 0};
            if (::poll(&p2, 1, 5) <= 0) return "esc";
            unsigned char b1 = 0, b2 = 0;
            if (::read(STDIN_FILENO, &b1, 1) != 1) return "esc";
            if (b1 != '[' && b1 != 'O') return "esc";
            if (::read(STDIN_FILENO, &b2, 1) != 1) return "esc";
            switch (b2) { case 'A': return "up"; case 'B': return "down"; case 'C': return "right"; case 'D': return "left"; default: return ""; }
        }
        if (c == ' ') return "space";
        if (c == '\n' || c == '\r') return "enter";
        if (c == 3) return "ctrl-c";
        std::string r(1, (char)c);
        if (c >= 'A' && c <= 'Z') r[0] = (char)(c - 'A' + 'a');
        return r;
    }
}
#endif

void Interpreter::registerNativesEscape() {
    natives["unescape"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("unescape", a, 1, line);
        return Value::string(esc::unescape(asString(a[0], "unescape", line)));
    };
    natives["escape"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("escape", a, 1, 2, line);
        std::string mode = a.size() > 1 ? asString(a[1], "escape", line) : std::string("basic");
        if (mode != "basic" && mode != "ascii" && mode != "json" && mode != "named" && mode != "invisible")
            throw diagErr(diag::Code::E0007_InvalidArguments, line, "'escape': mode must be one of basic | ascii | json | named | invisible (got '" + mode + "')");
        return Value::string(esc::escapeText(asString(a[0], "escape", line), mode));
    };
    natives["ansi"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("ansi", a, 1, line);
        std::string spec = asString(a[0], "ansi", line), out;
        if (!esc::ansiSpec(spec, out))
            throw diagErr(diag::Code::E0007_InvalidArguments, line, "'ansi': unknown style or color in '" + spec + "' (examples: red, bold, bg:blue, #ff8800, c208, /)");
        return Value::string(out);
    };
    natives["ansiStrip"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("ansiStrip", a, 1, line);
        return Value::string(esc::stripAnsi(asString(a[0], "ansiStrip", line)));
    };
    natives["charByName"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("charByName", a, 1, line);
        std::string out;
        if (!esc::lookupName(asString(a[0], "charByName", line), out)) return Value();
        return Value::string(out);
    };
    natives["charName"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("charName", a, 1, line);
        std::string s = asString(a[0], "charName", line);
        if (s.empty()) return Value();
        size_t i = 0; uint32_t cp = 0;
        esc::decodeUtf8At(s, i, cp);
        std::string nm = esc::shortestNameOf(cp);
        if (nm.empty()) return Value();
        return Value::string(nm);
    };
    natives["charNames"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("charNames", a, 0, 1, line);
        std::string filter = a.size() ? esc::normName(asString(a[0], "charNames", line)) : std::string();
        auto out = std::make_shared<ArrayData>();
        for (unsigned k = 0; k < esc::kNameTableSize; ++k) {
            std::string nm = esc::kNameTable[k].name;
            if (filter.empty() || nm.find(filter) != std::string::npos) out->push_back(Value::string(nm));
        }
        return Value::makeArray(out);
    };
    natives["uchr"] = [](std::vector<Value>& a, int line) -> Value {
        if (a.empty()) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'uchr' expects at least 1 argument");
        std::string out;
        for (auto& v : a) {
            double n = asNumber(v, "uchr", line);
            if (n < 0 || n > 0x10FFFF || (n >= 0xD800 && n <= 0xDFFF))
                throw diagErr(diag::Code::E0004_InvalidType, line, "'uchr': invalid Unicode code point " + std::to_string((long long)n));
            esc::putUtf8(out, (uint32_t)n);
        }
        return Value::string(out);
    };
    natives["displayWidth"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("displayWidth", a, 1, line);
        return Value::num((double)esc::displayWidth(asString(a[0], "displayWidth", line)));
    };
    natives["style"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("style", a, 2, line);
        std::string spec = asString(a[1], "style", line), out;
        if (!esc::ansiSpec(spec, out))
            throw diagErr(diag::Code::E0007_InvalidArguments, line, "'style': unknown style or color in '" + spec + "'");
        return Value::string(out + asString(a[0], "style", line) + "\x1b[0m");
    };
    natives["fit"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("fit", a, 2, 4, line);
        std::string text = asString(a[0], "fit", line);
        double w = asNumber(a[1], "fit", line);
        std::string al = a.size() > 2 ? asString(a[2], "fit", line) : std::string("left");
        std::string fill = a.size() > 3 ? asString(a[3], "fit", line) : std::string(" ");
        char c = al == "right" ? 'r' : al == "center" ? 'c' : 'l';
        if (al != "left" && al != "right" && al != "center")
            throw diagErr(diag::Code::E0007_InvalidArguments, line, "'fit': align must be left | right | center (got '" + al + "')");
        if (w < 0 || w > 100000) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'fit': invalid width");
        return Value::string(esc::fitText(text, (int)w, c, fill));
    };
    natives["bidi"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("bidi", a, 1, 2, line);
        std::string dir = a.size() > 1 ? asString(a[1], "bidi", line) : std::string("auto");
        if (dir != "rtl" && dir != "ltr" && dir != "auto")
            throw diagErr(diag::Code::E0007_InvalidArguments, line, "'bidi': dir must be rtl | ltr | auto (got '" + dir + "')");
        return Value::string(esc::bidiWrap(asString(a[0], "bidi", line), dir));
    };
    natives["hyperlink"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("hyperlink", a, 2, line);
        return Value::string(esc::hyperlink(asString(a[0], "hyperlink", line), asString(a[1], "hyperlink", line)));
    };
    natives["box"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("box", a, 1, 3, line);
        std::string text = asString(a[0], "box", line);
        std::string kind = a.size() > 1 ? asString(a[1], "box", line) : std::string("round");
        std::string spec = a.size() > 2 ? asString(a[2], "box", line) : std::string();
        const char *h, *v, *tl, *tr, *bl, *br;
        if (kind == "round")       { h = "\u2500"; v = "\u2502"; tl = "\u256D"; tr = "\u256E"; bl = "\u2570"; br = "\u256F"; }
        else if (kind == "light")  { h = "\u2500"; v = "\u2502"; tl = "\u250C"; tr = "\u2510"; bl = "\u2514"; br = "\u2518"; }
        else if (kind == "heavy")  { h = "\u2501"; v = "\u2503"; tl = "\u250F"; tr = "\u2513"; bl = "\u2517"; br = "\u251B"; }
        else if (kind == "double") { h = "\u2550"; v = "\u2551"; tl = "\u2554"; tr = "\u2557"; bl = "\u255A"; br = "\u255D"; }
        else if (kind == "ascii")  { h = "-"; v = "|"; tl = "+"; tr = "+"; bl = "+"; br = "+"; }
        else throw diagErr(diag::Code::E0007_InvalidArguments, line, "'box': kind must be round | light | heavy | double | ascii (got '" + kind + "')");
        std::string pre, post;
        if (!spec.empty()) { if (!esc::ansiSpec(spec, pre)) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'box': unknown color '" + spec + "'"); post = "\x1b[0m"; }
        std::vector<std::string> lines;
        { size_t b = 0; while (true) { size_t e = text.find('\n', b); if (e == std::string::npos) { lines.push_back(text.substr(b)); break; } lines.push_back(text.substr(b, e - b)); b = e + 1; } }
        int w = 0; for (auto& l : lines) w = std::max(w, esc::displayWidth(l));
        auto rep = [](const char* u, int n) { std::string o; for (int k = 0; k < n; ++k) o += u; return o; };
        std::string o = pre + tl + rep(h, w + 2) + tr + post + "\n";
        for (auto& l : lines) o += pre + v + post + " " + esc::fitText(l, w, 'l', " ") + " " + pre + v + post + "\n";
        o += pre + bl + rep(h, w + 2) + br + post;
        return Value::string(o);
    };
    natives["toArabicDigits"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("toArabicDigits", a, 1, 2, line);
        std::string kind = a.size() > 1 ? asString(a[1], "toArabicDigits", line) : std::string("ar");
        if (kind != "ar" && kind != "fa") throw diagErr(diag::Code::E0007_InvalidArguments, line, "'toArabicDigits': kind must be ar | fa");
        return Value::string(esc::mapDigits(esc::toAsciiDigits(asString(a[0], "toArabicDigits", line)), kind == "ar" ? 0x660 : 0x6F0));
    };
    natives["fromArabicDigits"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("fromArabicDigits", a, 1, line);
        return Value::string(esc::toAsciiDigits(asString(a[0], "fromArabicDigits", line)));
    };
    natives["groupDigits"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("groupDigits", a, 1, 2, line);
        return Value::string(esc::groupThousands(esc::toAsciiDigits(asString(a[0], "groupDigits", line)), a.size() > 1 ? asString(a[1], "groupDigits", line) : std::string(",")));
    };
    natives["truncateWidth"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("truncateWidth", a, 2, 3, line);
        double w = asNumber(a[1], "truncateWidth", line);
        if (w < 0 || w > 100000) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'truncateWidth': invalid width");
        return Value::string(esc::truncateWidth(asString(a[0], "truncateWidth", line), (int)w, a.size() > 2 ? asString(a[2], "truncateWidth", line) : std::string("\xE2\x80\xA6")));
    };
    natives["wrapText"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("wrapText", a, 2, line);
        double w = asNumber(a[1], "wrapText", line);
        if (w < 1 || w > 100000) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'wrapText': width must be >= 1");
        return Value::string(esc::wrapText(asString(a[0], "wrapText", line), (int)w));
    };
    natives["indentLines"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgsRange("indentLines", a, 2, 3, line);
        double n = asNumber(a[1], "indentLines", line);
        if (n < 0 || n > 1000) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'indent': invalid count");
        return Value::string(esc::indentText(asString(a[0], "indentLines", line), (int)n, a.size() > 2 ? asString(a[2], "indentLines", line) : std::string(" ")));
    };
    natives["gradient"] = [](std::vector<Value>& a, int line) -> Value {
        if (a.empty()) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'gradient' expects text and optional colors");
        std::vector<esc::Col> stops;
        for (size_t k = 1; k < a.size(); ++k) {
            esc::Col c; std::string t = asString(a[k], "gradient", line);
            if (!esc::parseRgb(t, c)) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'gradient': unknown color '" + t + "' (use #rrggbb or a name)");
            stops.push_back(c);
        }
        return Value::string(esc::gradientText(asString(a[0], "gradient", line), stops));
    };
    natives["rainbow"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("rainbow", a, 1, line);
        return Value::string(esc::gradientText(asString(a[0], "rainbow", line), {}));
    };
    natives["reverseText"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("reverseText", a, 1, line);
        return Value::string(esc::reverseText(asString(a[0], "reverseText", line)));
    };
    natives["fullwidth"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("fullwidth", a, 1, line);
        return Value::string(esc::fullwidthText(asString(a[0], "fullwidth", line)));
    };
    natives["stripInvisible"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("stripInvisible", a, 1, line);
        return Value::string(esc::stripInvisible(asString(a[0], "stripInvisible", line)));
    };
    natives["isRtl"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("isRtl", a, 1, line);
        return Value::boolean_(esc::isRtlText(asString(a[0], "isRtl", line)));
    };
    natives["codepoints"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("codepoints", a, 1, line);
        std::string s = asString(a[0], "codepoints", line);
        auto out = std::make_shared<ArrayData>();
        for (size_t i = 0; i < s.size();) { uint32_t cp; esc::decodeUtf8At(s, i, cp); out->push_back(Value::num((double)cp)); }
        return Value::makeArray(out);
    };
    natives["uord"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("uord", a, 1, line);
        std::string s = asString(a[0], "uord", line);
        if (s.empty()) throw diagErr(diag::Code::E0004_InvalidType, line, "'uord': النص فارغ");
        size_t i = 0; uint32_t cp = 0;
        esc::decodeUtf8At(s, i, cp);
        return Value::num((double)cp);
    };
    // ---- ألعاب: sleepMs(ms) · clockMs() · rawMode(on) · keyPoll() ----
    natives["sleepMs"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("sleepMs", a, 1, line);
        double ms = asNumber(a[0], "sleepMs", line);
        if (ms > 0) std::this_thread::sleep_for(std::chrono::microseconds((long long)(ms * 1000.0)));
        return Value::nil();
    };
    natives["clockMs"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("clockMs", a, 0, line);
        auto t = std::chrono::steady_clock::now().time_since_epoch();
        return Value::num((double)std::chrono::duration_cast<std::chrono::microseconds>(t).count() / 1000.0);
    };
    natives["rawMode"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("rawMode", a, 1, line);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        bool on = a[0].type == Value::Type::BOOL ? a[0].boolean : (a[0].type == Value::Type::NUMBER && a[0].number != 0);
        if (on) return Value::boolean_(rin_game_term::enable());
        rin_game_term::restore();
        return Value::boolean_(true);
#else
        return Value::boolean_(false);
#endif
    };
    natives["keyPoll"] = [](std::vector<Value>& a, int line) -> Value {
        expectArgs("keyPoll", a, 0, line);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        if (!rin_game_term::active()) return Value::nil();
        std::string k = rin_game_term::poll1();
        if (k.empty()) return Value::nil();
        return Value::string(k);
#else
        return Value::nil();
#endif
    };
}
} // namespace rin

