// ============================================================================
//  rin_game_natives.cpp — محرّك الألعاب النصّية: game.*
// ----------------------------------------------------------------------------
//  يُضمَّن (#include) من rin_interpreter.cpp ويُسجَّل عبر Interpreter::registerNativesGame().
//  التوثيق الكامل: docs/games.md  ·  المكتبة العليا: lib/gamekit.og.rin  ·  أمثلة: examples/games/
//
//  لماذا هذا الملف؟  لعبة مثل الدودة تحتاج ثلاثة أشياء لا تستطيعها print/input وحدهما:
//    1) إدخال لحظي بلا انتظار ولا Enter ولا صدى (أسهم، WASD، مسافة).
//    2) رسم على الشاشة بإحداثيات وألوان بلا وميض (مخزن إطار مزدوج: يُرسَل الفرق فقط).
//    3) توقيت دقيق: معدّل إطارات ثابت، وانتظار يوقظه ضغط المفتاح فوراً.
//
//  الدوال (كلها تحت اسم game.):
//    دورة الحياة :  init([opts]) · close() · active() · headless() · isTTY() · size() · title(s)
//    الشاشة      :  clear([bg]) · put(x,y,text[,fg[,bg[,style]]]) · fill(x,y,w,h[,ch[,fg[,bg]]])
//                   box(x,y,w,h[,kind[,fg[,bg]]]) · render() · snapshot() · cell(x,y) · bell()
//    الإدخال     :  key() · keys() · wait(ms) · flush()
//    الزمن       :  now() · sleep(ms) · frame(fps)
//
//  الإحداثيات 0-based: x = العمود، y = السطر، والزاوية العليا اليسرى (0,0).
//  الألوان: nil (الافتراضي) · رقم 0..255 · اسم ("red","bright_green","gray"...) · "#rrggbb".
//  النمط: "bold" "dim" "italic" "underline" "reverse" (يُجمَع بفاصل أو مسافة: "bold underline").
//
//  وضع بلا طرفية (headless) للاختبار والـ CI:
//    game.init({"headless": true, "cols": 40, "rows": 20, "keys": {"3": "left", "8": ["up", "q"]}})
//    مفاتيح كل إطار: المفتاح = رقم الإطار (عدد استدعاءات render حتى الآن) فيصير متاحاً منه فصاعداً.
//    الساعة افتراضية (sleep/frame لا تنام فعلاً) فالنتائج حتمية؛ و game.snapshot() يعيد نص الشاشة.
//
//  الأمان: يُستعاد وضع الطرفية دائماً — game.close() · نهاية البرنامج (atexit) · Ctrl+C/kill ·
//  وخطأ تشغيل غير ملتقَط (CLI يستدعي rin::gamex::shutdown() قبل طباعة الخطأ ليظهر على الشاشة العادية).
// ============================================================================
#include "rin_interpreter.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <deque>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#if defined(__unix__) || defined(__APPLE__) || defined(__linux__)
#  define RIN_GAME_POSIX 1
#  include <poll.h>
#  include <signal.h>
#  include <sys/ioctl.h>
#  include <termios.h>
#  include <unistd.h>
#endif

namespace rin {
namespace gamex {

// ---------------------------------------------------------------------------
// الحالة العامة (عملية واحدة = طرفية واحدة)
// ---------------------------------------------------------------------------
struct Cell {
    std::string ch = " ";   // حرف UTF-8 واحد؛ نص فارغ = خلية امتداد لحرف عريض قبلها
    int fg = -1;            // -1 افتراضي · 0..255 لوحة · >=256 : 256 + 0xRRGGBB
    int bg = -1;
    unsigned char st = 0;   // 1 bold · 2 dim · 4 italic · 8 underline · 16 reverse
    bool operator==(const Cell& o) const { return fg == o.fg && bg == o.bg && st == o.st && ch == o.ch; }
    bool operator!=(const Cell& o) const { return !(*this == o); }
};

struct GameState {
    bool active = false;
    bool headless = false;
    bool rawOn = false;
    bool altScreen = true;
    int cols = 80, rows = 24;
    std::vector<Cell> back, front;
    bool forceFull = true;
    long long frameNo = 0;                         // عدد render() حتى الآن
    double vclock = 0.0;                           // الساعة الافتراضية (headless) بالميلي ثانية
    double lastFrameMs = -1.0;
    std::string inbuf;                             // بايتات خام لم تُحلَّل بعد
    std::deque<std::string> keyq;                  // مفاتيح محلَّلة بانتظار القراءة
    std::vector<std::pair<long long, std::string>> mock;  // headless: (إطار، مفتاح) مرتّبة
    size_t mockPos = 0;
};
static GameState g;

#ifdef RIN_GAME_POSIX
static struct termios g_saved;
static bool g_savedValid = false;
static char g_restoreSeq[96];
static size_t g_restoreLen = 0;
static bool g_hooksInstalled = false;
#endif

// ---------------------------------------------------------------------------
// أخطاء ومساعدات وسائط
// ---------------------------------------------------------------------------
[[noreturn]] static void fail(int line, const std::string& m) { throw diagErr(diag::Code::E0035_RuntimeError, line, m); }
[[noreturn]] static void badArg(int line, const std::string& m) { throw diagErr(diag::Code::E0007_InvalidArguments, line, m); }

static void need(const char* fn, const std::vector<Value>& a, size_t lo, size_t hi, int line) {
    if (a.size() < lo || a.size() > hi) {
        std::string want = lo == hi ? std::to_string(lo) : std::to_string(lo) + "-" + std::to_string(hi);
        badArg(line, std::string("'") + fn + "' expects " + want + " argument(s) but got " + std::to_string(a.size()));
    }
}
static double numArg(const Value& v, const char* fn, const char* what, int line) {
    if (v.type != Value::Type::NUMBER) badArg(line, std::string("'") + fn + "': " + what + " must be a number but got " + v.typeName());
    return v.number;
}
static int intArg(const Value& v, const char* fn, const char* what, int line) {
    double d = numArg(v, fn, what, line);
    if (std::isnan(d)) badArg(line, std::string("'") + fn + "': " + what + " is not a number");
    if (d > 1e7) d = 1e7;
    if (d < -1e7) d = -1e7;
    return static_cast<int>(std::floor(d));
}
static std::string strArg(const Value& v, const char* fn, const char* what, int line) {
    if (v.type == Value::Type::STRING) return v.str;
    if (v.type == Value::Type::NUMBER || v.type == Value::Type::BOOL) return v.toDisplayString();
    badArg(line, std::string("'") + fn + "': " + what + " must be text but got " + v.typeName());
}
static const Value* optGet(const Value& opts, const char* key) {
    if (opts.type != Value::Type::MAP || !opts.map) return nullptr;
    return opts.map->findValue(Value::string(key));
}
static Value mkArr2(double a, double b) {
    auto arr = std::make_shared<ArrayData>();
    arr->push_back(Value::num(a));
    arr->push_back(Value::num(b));
    return Value::makeArray(arr);
}

// ---------------------------------------------------------------------------
// ألوان ونمط
// ---------------------------------------------------------------------------
static int parseColor(const Value& v, int line) {
    if (v.type == Value::Type::NIL) return -1;
    if (v.type == Value::Type::NUMBER) {
        int n = static_cast<int>(v.number);
        return std::max(0, std::min(255, n));
    }
    if (v.type != Value::Type::STRING) badArg(line, std::string("color must be nil, a number 0-255, a name or \"#rrggbb\" but got ") + v.typeName());
    std::string s = v.str;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (s.empty() || s == "default") return -1;
    if (s[0] == '#') {
        if (s.size() != 7) badArg(line, "color \"" + v.str + "\": use #rrggbb");
        char* end = nullptr;
        long rgb = std::strtol(s.c_str() + 1, &end, 16);
        if (*end != '\0') badArg(line, "color \"" + v.str + "\": use #rrggbb");
        return 256 + static_cast<int>(rgb);
    }
    static const struct { const char* n; int c; } names[] = {
        {"black", 0}, {"red", 1}, {"green", 2}, {"yellow", 3}, {"blue", 4}, {"magenta", 5}, {"cyan", 6}, {"white", 7},
        {"gray", 8}, {"grey", 8}, {"bright_black", 8}, {"bright_red", 9}, {"bright_green", 10}, {"bright_yellow", 11},
        {"bright_blue", 12}, {"bright_magenta", 13}, {"bright_cyan", 14}, {"bright_white", 15},
        {"orange", 208}, {"pink", 213}, {"purple", 93}, {"brown", 130}, {"lime", 118}, {"teal", 30}, {"gold", 220},
    };
    for (auto& e : names) if (s == e.n) return e.c;
    badArg(line, "unknown color name \"" + v.str + "\" (use 0-255, \"#rrggbb\" or red/green/blue/yellow/magenta/cyan/white/black/gray/bright_*/orange/pink/purple)");
}
static unsigned char parseStyle(const Value& v, int line) {
    if (v.type == Value::Type::NIL) return 0;
    if (v.type != Value::Type::STRING) badArg(line, std::string("style must be text like \"bold underline\" but got ") + v.typeName());
    unsigned char st = 0;
    std::string tok;
    auto flush = [&]() {
        if (tok.empty()) return;
        if (tok == "bold") st |= 1;
        else if (tok == "dim") st |= 2;
        else if (tok == "italic") st |= 4;
        else if (tok == "underline") st |= 8;
        else if (tok == "reverse" || tok == "invert") st |= 16;
        else badArg(line, "unknown style \"" + tok + "\" (bold dim italic underline reverse)");
        tok.clear();
    };
    for (char c : v.str) {
        if (c == ' ' || c == ',' || c == '+') flush();
        else tok.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    flush();
    return st;
}
static void appendSgr(std::string& out, const Cell& c) {
    out += "\x1b[0";
    if (c.st & 1) out += ";1";
    if (c.st & 2) out += ";2";
    if (c.st & 4) out += ";3";
    if (c.st & 8) out += ";4";
    if (c.st & 16) out += ";7";
    auto color = [&](int col, bool isFg) {
        if (col < 0) return;
        if (col < 256) out += std::string(isFg ? ";38;5;" : ";48;5;") + std::to_string(col);
        else {
            int rgb = col - 256;
            out += std::string(isFg ? ";38;2;" : ";48;2;") + std::to_string((rgb >> 16) & 255) + ";" +
                   std::to_string((rgb >> 8) & 255) + ";" + std::to_string(rgb & 255);
        }
    };
    color(c.fg, true);
    color(c.bg, false);
    out += "m";
}

// ---------------------------------------------------------------------------
// UTF-8: فكّ حرف واحد وعرضه في الأعمدة
// ---------------------------------------------------------------------------
static uint32_t decodeCp(const std::string& s, size_t& i) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    size_t n = 1;
    uint32_t cp = c;
    if (c >= 0xF0 && c < 0xF8) { n = 4; cp = c & 0x07; }
    else if (c >= 0xE0) { n = 3; cp = c & 0x0F; }
    else if (c >= 0xC0) { n = 2; cp = c & 0x1F; }
    else if (c >= 0x80) { i += 1; return 0xFFFD; }     // بايت تتابع يتيم
    if (i + n > s.size()) { i = s.size(); return 0xFFFD; }
    for (size_t k = 1; k < n; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
    i += n;
    return cp;
}
static int cpWidth(uint32_t cp) {
    if (cp == 0) return 0;
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x0610 && cp <= 0x061A) || (cp >= 0x064B && cp <= 0x065F) ||
        cp == 0x0670 || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0x20E3)
        return 0;                                       // علامات دامجة وتشكيل: بلا عرض
    if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE6F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1FAFF) ||
        (cp >= 0x20000 && cp <= 0x3FFFD))
        return 2;
    return 1;
}
static int strWidth(const std::string& s) {
    int w = 0;
    for (size_t i = 0; i < s.size();) w += cpWidth(decodeCp(s, i));
    return w;
}

// ---------------------------------------------------------------------------
// الطرفية: وضع خام + استعادة مضمونة
// ---------------------------------------------------------------------------
static void writeAll(const std::string& s) {
#ifdef RIN_GAME_POSIX
    size_t off = 0;
    while (off < s.size()) {
        ssize_t n = ::write(STDOUT_FILENO, s.data() + off, s.size() - off);
        if (n < 0) { if (errno == EINTR) continue; break; }
        off += static_cast<size_t>(n);
    }
#else
    std::fwrite(s.data(), 1, s.size(), stdout);
    std::fflush(stdout);
#endif
}

static void queryTermSize(int& cols, int& rows) {
    cols = 80; rows = 24;
#ifdef RIN_GAME_POSIX
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        cols = ws.ws_col; rows = ws.ws_row;
        return;
    }
#endif
    if (const char* c = std::getenv("COLUMNS")) { int v = std::atoi(c); if (v > 0) cols = v; }
    if (const char* r = std::getenv("LINES")) { int v = std::atoi(r); if (v > 0) rows = v; }
}

#ifdef RIN_GAME_POSIX
// آمنة داخل معالج الإشارة: write وtcsetattr وsignal وraise فقط.
static void restoreTerminalRaw() {
    if (!g.rawOn) return;
    g.rawOn = false;
    if (g_restoreLen) { ssize_t r = ::write(STDOUT_FILENO, g_restoreSeq, g_restoreLen); (void)r; }
    if (g_savedValid) tcsetattr(STDIN_FILENO, TCSANOW, &g_saved);
}
static void onFatalSignal(int sig) {
    restoreTerminalRaw();
    signal(sig, SIG_DFL);
    raise(sig);
}
static void onExit() { restoreTerminalRaw(); }
#endif

static void resizeBuffers(int cols, int rows) {
    g.cols = std::max(1, cols);
    g.rows = std::max(1, rows);
    g.back.assign(static_cast<size_t>(g.cols) * static_cast<size_t>(g.rows), Cell{});
    g.front.assign(g.back.size(), Cell{});
    g.forceFull = true;
}

} // namespace gamex

// يُستدعى من الـ CLI قبل طباعة أي ناتج/خطأ نهائي، فتعود الطرفية لحالتها حتى لو انتهى البرنامج بخطأ.
namespace gamex {
void shutdown() {
#ifdef RIN_GAME_POSIX
    restoreTerminalRaw();
#endif
    g.active = false;
    g.keyq.clear();
    g.inbuf.clear();
}
} // namespace gamex

namespace gamex {

// ---------------------------------------------------------------------------
// الرسم على المخزن الخلفي
// ---------------------------------------------------------------------------
static void setCell(int x, int y, const std::string& glyph, int w, int fg, int bg, unsigned char st) {
    if (y < 0 || y >= g.rows || x < 0 || x >= g.cols) return;
    if (w == 2 && x + 1 >= g.cols) { w = 1; }          // لا مكان للنصف الثاني: ارسم فراغاً بدلاً من القطع
    auto at = [&](int xx) -> Cell& { return g.back[static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(xx)]; };
    // كتابة فوق نصف حرف عريض: أعد النصف الآخر فراغاً
    if (at(x).ch.empty() && x > 0) { Cell& h = at(x - 1); h.ch = " "; }
    if (x + 1 < g.cols && at(x).ch.size() && x + 1 < g.cols && at(x + 1).ch.empty() && w == 1) { Cell& t = at(x + 1); t.ch = " "; }
    Cell& c = at(x);
    c.ch = (w == 2 && x + 1 >= g.cols) ? std::string(" ") : glyph;
    c.fg = fg; c.bg = bg; c.st = st;
    if (w == 2) {
        Cell& t = at(x + 1);
        if (x + 2 < g.cols && at(x + 2).ch.empty()) at(x + 2).ch = " ";
        t.ch.clear(); t.fg = fg; t.bg = bg; t.st = st;
    }
}

static void putText(int x, int y, const std::string& text, int fg, int bg, unsigned char st) {
    int cx = x, cy = y;
    for (size_t i = 0; i < text.size();) {
        size_t start = i;
        uint32_t cp = decodeCp(text, i);
        if (cp == '\n') { cx = x; ++cy; continue; }
        if (cp == '\r') continue;
        if (cp < 32 || cp == 0x7F) continue;
        int w = cpWidth(cp);
        if (w == 0) {                                   // دامج: أضفه للخلية السابقة
            if (cy >= 0 && cy < g.rows && cx - 1 >= 0 && cx - 1 < g.cols) {
                Cell& prev = g.back[static_cast<size_t>(cy) * static_cast<size_t>(g.cols) + static_cast<size_t>(cx - 1)];
                if (!prev.ch.empty() && prev.ch != " ") prev.ch += text.substr(start, i - start);
            }
            continue;
        }
        setCell(cx, cy, text.substr(start, i - start), w, fg, bg, st);
        cx += w;
    }
}

// ---------------------------------------------------------------------------
// الإدخال: قراءة خام ثم تحليل إلى أسماء مفاتيح
// ---------------------------------------------------------------------------
#ifdef RIN_GAME_POSIX
static void readRaw() {
    char buf[256];
    for (;;) {
        ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
        if (n <= 0) break;
        g.inbuf.append(buf, static_cast<size_t>(n));
        if (static_cast<size_t>(n) < sizeof buf) break;
    }
}
#endif

static std::string modPrefix(int mod) {
    switch (mod) {
        case 2: return "shift+";
        case 3: return "alt+";
        case 4: return "alt+shift+";
        case 5: return "ctrl+";
        case 6: return "ctrl+shift+";
        case 7: return "ctrl+alt+";
        default: return "";
    }
}

// يحلّل ما أمكن من g.inbuf إلى g.keyq ويُبقي في inbuf أي تسلسل غير مكتمل.
static void parseInput(bool flushIncomplete) {
    const std::string& b = g.inbuf;
    size_t i = 0, n = b.size();
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(b[i]);
        if (c == 0x1b) {
            if (i + 1 >= n) {
                if (!flushIncomplete) break;
                g.keyq.push_back("esc"); ++i; continue;
            }
            unsigned char d = static_cast<unsigned char>(b[i + 1]);
            if (d == '[') {
                size_t j = i + 2;
                while (j < n && !(static_cast<unsigned char>(b[j]) >= 0x40 && static_cast<unsigned char>(b[j]) <= 0x7E)) ++j;
                if (j >= n) {
                    if (!flushIncomplete) break;
                    g.keyq.push_back("esc"); ++i; continue;
                }
                std::string params = b.substr(i + 2, j - (i + 2));
                char fin = b[j];
                int p1 = 0, mod = 0;
                size_t semi = params.find(';');
                p1 = std::atoi(params.substr(0, semi).c_str());
                if (semi != std::string::npos) mod = std::atoi(params.substr(semi + 1).c_str());
                std::string name;
                switch (fin) {
                    case 'A': name = "up"; break;
                    case 'B': name = "down"; break;
                    case 'C': name = "right"; break;
                    case 'D': name = "left"; break;
                    case 'H': name = "home"; break;
                    case 'F': name = "end"; break;
                    case 'Z': name = "shift+tab"; break;
                    case '~':
                        switch (p1) {
                            case 1: case 7: name = "home"; break;
                            case 2: name = "insert"; break;
                            case 3: name = "delete"; break;
                            case 4: case 8: name = "end"; break;
                            case 5: name = "pageup"; break;
                            case 6: name = "pagedown"; break;
                            case 11: name = "f1"; break;
                            case 12: name = "f2"; break;
                            case 13: name = "f3"; break;
                            case 14: name = "f4"; break;
                            case 15: name = "f5"; break;
                            case 17: name = "f6"; break;
                            case 18: name = "f7"; break;
                            case 19: name = "f8"; break;
                            case 20: name = "f9"; break;
                            case 21: name = "f10"; break;
                            case 23: name = "f11"; break;
                            case 24: name = "f12"; break;
                            default: break;
                        }
                        break;
                    default: break;
                }
                if (!name.empty()) g.keyq.push_back((fin == 'Z' ? std::string() : modPrefix(mod)) + name);
                i = j + 1;
                continue;
            }
            if (d == 'O') {
                if (i + 2 >= n) {
                    if (!flushIncomplete) break;
                    g.keyq.push_back("alt+o"); i += 2; continue;
                }
                char f = b[i + 2];
                std::string name;
                switch (f) {
                    case 'A': name = "up"; break; case 'B': name = "down"; break;
                    case 'C': name = "right"; break; case 'D': name = "left"; break;
                    case 'H': name = "home"; break; case 'F': name = "end"; break;
                    case 'P': name = "f1"; break; case 'Q': name = "f2"; break;
                    case 'R': name = "f3"; break; case 'S': name = "f4"; break;
                    default: break;
                }
                if (!name.empty()) g.keyq.push_back(name);
                i += 3;
                continue;
            }
            // ESC + حرف = Alt+حرف
            if (d >= 0x20 && d < 0x7F) { g.keyq.push_back(std::string("alt+") + static_cast<char>(d)); i += 2; continue; }
            g.keyq.push_back("esc"); ++i; continue;
        }
        if (c == '\r' || c == '\n') { g.keyq.push_back("enter"); ++i; continue; }
        if (c == ' ') { g.keyq.push_back("space"); ++i; continue; }
        if (c == 0x7F || c == 0x08) { g.keyq.push_back("backspace"); ++i; continue; }
        if (c == '\t') { g.keyq.push_back("tab"); ++i; continue; }
        if (c < 32) { g.keyq.push_back(std::string("ctrl+") + static_cast<char>(c + 96)); ++i; continue; }
        // حرف UTF-8 كامل
        size_t len = 1;
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        if (i + len > n) { if (!flushIncomplete) break; ++i; continue; }
        g.keyq.push_back(b.substr(i, len));
        i += len;
    }
    g.inbuf.erase(0, i);
}

// يملأ keyq بكل ما وصل؛ waitMs>0 ينتظر أول بايت حتى المهلة.
static void pollKeys(double waitMs) {
    if (g.headless) {
        while (g.mockPos < g.mock.size() && g.mock[g.mockPos].first <= g.frameNo) {
            g.keyq.push_back(g.mock[g.mockPos].second);
            ++g.mockPos;
        }
        return;
    }
#ifdef RIN_GAME_POSIX
    if (waitMs > 0) {
        struct pollfd p { STDIN_FILENO, POLLIN, 0 };
        int ms = static_cast<int>(std::min(waitMs, 3.6e6));
        ::poll(&p, 1, ms);
    }
    readRaw();
    // ESC وحيد أو تسلسل مقطوع: امنح الباقي لحظة ليصل قبل أن نحكم أنه زر Esc
    if (!g.inbuf.empty() && g.inbuf.back() == '\x1b') {
        struct pollfd p { STDIN_FILENO, POLLIN, 0 };
        ::poll(&p, 1, 25);
        readRaw();
    } else if (g.inbuf.size() >= 2 && g.inbuf[0] == '\x1b' && (g.inbuf[1] == '[' || g.inbuf[1] == 'O')) {
        parseInput(false);
        if (!g.inbuf.empty()) {
            struct pollfd p { STDIN_FILENO, POLLIN, 0 };
            ::poll(&p, 1, 25);
            readRaw();
        }
    }
    parseInput(true);
#else
    (void)waitMs;
#endif
}

static double gxNowMs() {
    if (g.headless) return g.vclock;
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------------------
// render(): يرسل الفرق فقط بين الإطار السابق والحالي
// ---------------------------------------------------------------------------
static void renderFrame() {
    ++g.frameNo;
    if (g.headless) {
        g.front = g.back;
        g.forceFull = false;
        return;
    }
    int cols, rows;
    queryTermSize(cols, rows);
    std::string out;
    if (cols != g.cols || rows != g.rows) {
        // تغيّر حجم النافذة: أعد البناء مع الإبقاء على ما يمكن من المحتوى
        std::vector<Cell> old = g.back;
        int oc = g.cols, orr = g.rows;
        resizeBuffers(cols, rows);
        for (int y = 0; y < std::min(orr, g.rows); ++y)
            for (int x = 0; x < std::min(oc, g.cols); ++x)
                g.back[static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(x)] =
                    old[static_cast<size_t>(y) * static_cast<size_t>(oc) + static_cast<size_t>(x)];
#ifdef RIN_GAME_POSIX
        if (g.rawOn) {
            int n = std::snprintf(g_restoreSeq, sizeof g_restoreSeq, "\x1b[0m\x1b[?25h%s\x1b[%d;1H\r\n",
                                  g.altScreen ? "\x1b[?1049l" : "", g.rows);
            g_restoreLen = n > 0 ? static_cast<size_t>(n) : 0;
        }
#endif
    }
    if (g.forceFull) out += "\x1b[0m\x1b[2J";
    int curX = -1, curY = -1;
    Cell cur; cur.fg = -2; cur.bg = -2; cur.st = 255;   // حالة SGR مجهولة => تُرسَل عند أول خلية
    bool sgrKnown = false;
    for (int y = 0; y < g.rows; ++y) {
        for (int x = 0; x < g.cols; ++x) {
            size_t i = static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(x);
            Cell& b = g.back[i];
            Cell& f = g.front[i];
            if (!g.forceFull && b == f) continue;
            if (b.ch.empty()) {                          // امتداد حرف عريض: يرسمه الرأس
                // إن تغيّر الامتداد وحده (صار الرأس سليماً) فالرأس نفسه تغيّر أيضاً؛ لا شيء هنا
                f = b;
                continue;
            }
            if (curY != y || curX != x) {
                out += "\x1b[" + std::to_string(y + 1) + ";" + std::to_string(x + 1) + "H";
                curY = y; curX = x;
            }
            if (!sgrKnown || b.fg != cur.fg || b.bg != cur.bg || b.st != cur.st) {
                appendSgr(out, b);
                cur.fg = b.fg; cur.bg = b.bg; cur.st = b.st; sgrKnown = true;
            }
            out += b.ch;
            int w = strWidth(b.ch);
            if (w <= 0) w = 1;
            curX += w;
            f = b;
        }
    }
    if (sgrKnown && (cur.fg != -1 || cur.bg != -1 || cur.st != 0)) out += "\x1b[0m";
    if (!out.empty()) {
        out += "\x1b[" + std::to_string(g.rows) + ";1H";    // اركن المؤشر أسفل الشاشة (الخطأ يظهر هناك)
        std::cout.flush();
        std::fflush(stdout);
        writeAll(out);
    }
    g.forceFull = false;
}

static std::string snapshotText() {
    std::string out;
    for (int y = 0; y < g.rows; ++y) {
        std::string line;
        for (int x = 0; x < g.cols; ++x) {
            const Cell& c = g.back[static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(x)];
            if (c.ch.empty()) continue;
            line += c.ch;
        }
        // قصّ الفراغات اليمنى
        size_t e = line.size();
        while (e > 0 && line[e - 1] == ' ') --e;
        line.erase(e);
        out += line;
        if (y + 1 < g.rows) out += "\n";
    }
    // قصّ الأسطر الفارغة في النهاية
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

} // namespace gamex

// ===========================================================================
//  تسجيل الدوال
// ===========================================================================
void Interpreter::registerNativesGame() {
    using namespace gamex;
    using Args = std::vector<Value>;

    auto needActive = [](const char* fn, int line) {
        if (!g.active) fail(line, std::string("'") + fn + "': call game.init() first");
    };

    // ---- دورة الحياة --------------------------------------------------------------
    natives["game.isTTY"] = [](Args& a, int line) -> Value {
        need("game.isTTY", a, 0, 0, line);
#ifdef RIN_GAME_POSIX
        return Value::boolean_(isatty(STDIN_FILENO) && isatty(STDOUT_FILENO));
#else
        return Value::boolean_(false);
#endif
    };

    natives["game.init"] = [](Args& a, int line) -> Value {
        need("game.init", a, 0, 1, line);
        Value opts = a.empty() ? Value::nil() : a[0];
        if (opts.type != Value::Type::NIL && opts.type != Value::Type::MAP)
            badArg(line, std::string("'game.init': options must be a map like {\"headless\": true} but got ") + opts.typeName());
        auto flag = [&](const char* k, bool dflt) {
            const Value* v = optGet(opts, k);
            return v ? v->isTruthy() : dflt;
        };
        bool headless = flag("headless", false);
        bool alt = flag("altScreen", true);

        if (g.active && g.rawOn) shutdown();             // إعادة تهيئة نظيفة
        g = GameState{};
        g.altScreen = alt;

        if (headless) {
            g.headless = true;
            int cols = 40, rows = 20;
            if (const Value* v = optGet(opts, "cols")) cols = intArg(*v, "game.init", "cols", line);
            if (const Value* v = optGet(opts, "rows")) rows = intArg(*v, "game.init", "rows", line);
            if (cols < 1 || rows < 1 || cols > 1000 || rows > 1000) badArg(line, "'game.init': cols/rows must be between 1 and 1000");
            resizeBuffers(cols, rows);
            if (const Value* kv = optGet(opts, "keys")) {
                if (kv->type == Value::Type::ARRAY && kv->array) {
                    for (auto& e : *kv->array) g.mock.emplace_back(0, strArg(e, "game.init", "keys[]", line));
                } else if (kv->type == Value::Type::MAP && kv->map) {
                    for (auto& pr : *kv->map) {
                        long long fr = pr.first.type == Value::Type::NUMBER ? static_cast<long long>(pr.first.number)
                                                                         : std::atoll(pr.first.toDisplayString().c_str());
                        if (pr.second.type == Value::Type::ARRAY && pr.second.array) {
                            for (auto& e : *pr.second.array) g.mock.emplace_back(fr, strArg(e, "game.init", "keys[frame]", line));
                        } else {
                            g.mock.emplace_back(fr, strArg(pr.second, "game.init", "keys[frame]", line));
                        }
                    }
                    std::stable_sort(g.mock.begin(), g.mock.end(), [](auto& x, auto& y) { return x.first < y.first; });
                } else if (kv->type != Value::Type::NIL) {
                    badArg(line, "'game.init': keys must be an array or a map {frame: key}");
                }
            }
            g.active = true;
            return Value::boolean_(true);
        }

#ifdef RIN_GAME_POSIX
        if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))
            fail(line, "'game.init': a real terminal is required (stdin/stdout are not a TTY). "
                       "Run the game from a terminal with `rin run game.rin`, or use game.init({\"headless\": true}) for tests.");
        if (tcgetattr(STDIN_FILENO, &g_saved) != 0) fail(line, "'game.init': cannot read terminal settings");
        g_savedValid = true;
        struct termios raw = g_saved;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);   // ISIG يبقى: Ctrl+C يُنهي اللعبة وتُستعاد الطرفية
        raw.c_iflag &= ~static_cast<tcflag_t>(IXON | ICRNL | INLCR);
#ifdef VSUSP
        raw.c_cc[VSUSP] = _POSIX_VDISABLE;                      // Ctrl+Z لا يوقف العملية والطرفية خام
#endif
#ifdef VQUIT
        raw.c_cc[VQUIT] = _POSIX_VDISABLE;
#endif
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) fail(line, "'game.init': cannot switch the terminal to raw mode");
        g.rawOn = true;
        int cols, rows;
        queryTermSize(cols, rows);
        resizeBuffers(cols, rows);
        int n = std::snprintf(g_restoreSeq, sizeof g_restoreSeq, "\x1b[0m\x1b[?25h%s\x1b[%d;1H\r\n",
                              alt ? "\x1b[?1049l" : "", g.rows);
        g_restoreLen = n > 0 ? static_cast<size_t>(n) : 0;
        if (!g_hooksInstalled) {
            g_hooksInstalled = true;
            std::atexit(onExit);
            struct sigaction sa;
            std::memset(&sa, 0, sizeof sa);
            sa.sa_handler = onFatalSignal;
            sigemptyset(&sa.sa_mask);
            for (int s : {SIGINT, SIGTERM, SIGHUP}) sigaction(s, &sa, nullptr);
        }
        std::cout.flush();
        std::fflush(stdout);
        writeAll(std::string(alt ? "\x1b[?1049h" : "") + "\x1b[?25l\x1b[0m\x1b[2J\x1b[H");
        g.active = true;
        return Value::boolean_(true);
#else
        fail(line, "'game.init': interactive games need a POSIX terminal (Linux/macOS). Use game.init({\"headless\": true}) here.");
#endif
    };

    natives["game.close"] = [](Args& a, int line) -> Value {
        need("game.close", a, 0, 0, line);
        shutdown();
        return Value::nil();
    };
    natives["game.active"] = [](Args& a, int line) -> Value { need("game.active", a, 0, 0, line); return Value::boolean_(g.active); };

    natives["game.size"] = [needActive](Args& a, int line) -> Value {
        need("game.size", a, 0, 0, line);
        needActive("game.size", line);
        if (!g.headless) {
            int cols, rows;
            queryTermSize(cols, rows);
            if (cols != g.cols || rows != g.rows) {
                std::vector<Cell> old = g.back; int oc = g.cols, orr = g.rows;
                resizeBuffers(cols, rows);
                for (int y = 0; y < std::min(orr, g.rows); ++y)
                    for (int x = 0; x < std::min(oc, g.cols); ++x)
                        g.back[static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(x)] =
                            old[static_cast<size_t>(y) * static_cast<size_t>(oc) + static_cast<size_t>(x)];
            }
        }
        return mkArr2(g.cols, g.rows);
    };

    natives["game.title"] = [needActive](Args& a, int line) -> Value {
        need("game.title", a, 1, 1, line);
        needActive("game.title", line);
        if (!g.headless) writeAll("\x1b]0;" + strArg(a[0], "game.title", "title", line) + "\x07");
        return Value::nil();
    };
    natives["game.bell"] = [needActive](Args& a, int line) -> Value {
        need("game.bell", a, 0, 0, line);
        needActive("game.bell", line);
        if (!g.headless) writeAll("\x07");
        return Value::nil();
    };

    // ---- الشاشة -------------------------------------------------------------------
    natives["game.clear"] = [needActive](Args& a, int line) -> Value {
        need("game.clear", a, 0, 1, line);
        needActive("game.clear", line);
        Cell c;
        if (!a.empty()) c.bg = parseColor(a[0], line);
        std::fill(g.back.begin(), g.back.end(), c);
        return Value::nil();
    };

    natives["game.put"] = [needActive](Args& a, int line) -> Value {
        need("game.put", a, 3, 6, line);
        needActive("game.put", line);
        int x = intArg(a[0], "game.put", "x", line), y = intArg(a[1], "game.put", "y", line);
        std::string text = strArg(a[2], "game.put", "text", line);
        int fg = a.size() > 3 ? parseColor(a[3], line) : -1;
        int bg = a.size() > 4 ? parseColor(a[4], line) : -1;
        unsigned char st = a.size() > 5 ? parseStyle(a[5], line) : 0;
        putText(x, y, text, fg, bg, st);
        return Value::nil();
    };

    natives["game.fill"] = [needActive](Args& a, int line) -> Value {
        need("game.fill", a, 4, 7, line);
        needActive("game.fill", line);
        int x = intArg(a[0], "game.fill", "x", line), y = intArg(a[1], "game.fill", "y", line);
        int w = intArg(a[2], "game.fill", "w", line), h = intArg(a[3], "game.fill", "h", line);
        std::string ch = a.size() > 4 && a[4].type != Value::Type::NIL ? strArg(a[4], "game.fill", "char", line) : std::string(" ");
        int fg = a.size() > 5 ? parseColor(a[5], line) : -1;
        int bg = a.size() > 6 ? parseColor(a[6], line) : -1;
        // حرف واحد (أو أكثر: يُكرَّر تتابعاً)
        std::vector<std::pair<std::string, int>> glyphs;
        for (size_t i = 0; i < ch.size();) {
            size_t s0 = i;
            uint32_t cp = decodeCp(ch, i);
            int cw = cpWidth(cp);
            if (cw > 0 && cp >= 32) glyphs.emplace_back(ch.substr(s0, i - s0), cw);
        }
        if (glyphs.empty()) glyphs.emplace_back(" ", 1);
        for (int yy = y; yy < y + h; ++yy) {
            if (yy < 0 || yy >= g.rows) continue;
            size_t gi = 0;
            for (int xx = x; xx < x + w;) {
                auto& gl = glyphs[gi++ % glyphs.size()];
                setCell(xx, yy, gl.first, gl.second, fg, bg, 0);
                xx += gl.second;
            }
        }
        return Value::nil();
    };

    natives["game.box"] = [needActive](Args& a, int line) -> Value {
        need("game.box", a, 4, 7, line);
        needActive("game.box", line);
        int x = intArg(a[0], "game.box", "x", line), y = intArg(a[1], "game.box", "y", line);
        int w = intArg(a[2], "game.box", "w", line), h = intArg(a[3], "game.box", "h", line);
        std::string kind = a.size() > 4 && a[4].type != Value::Type::NIL ? strArg(a[4], "game.box", "kind", line) : std::string("single");
        int fg = a.size() > 5 ? parseColor(a[5], line) : -1;
        int bg = a.size() > 6 ? parseColor(a[6], line) : -1;
        if (w < 2 || h < 2) return Value::nil();
        const char *tl, *tr, *bl, *br, *hz, *vt;
        if (kind == "double") { tl = "╔"; tr = "╗"; bl = "╚"; br = "╝"; hz = "═"; vt = "║"; }
        else if (kind == "round") { tl = "╭"; tr = "╮"; bl = "╰"; br = "╯"; hz = "─"; vt = "│"; }
        else if (kind == "heavy") { tl = "┏"; tr = "┓"; bl = "┗"; br = "┛"; hz = "━"; vt = "┃"; }
        else if (kind == "ascii") { tl = "+"; tr = "+"; bl = "+"; br = "+"; hz = "-"; vt = "|"; }
        else if (kind == "single") { tl = "┌"; tr = "┐"; bl = "└"; br = "┘"; hz = "─"; vt = "│"; }
        else badArg(line, "'game.box': kind must be single/double/round/heavy/ascii but got \"" + kind + "\"");
        setCell(x, y, tl, 1, fg, bg, 0);
        setCell(x + w - 1, y, tr, 1, fg, bg, 0);
        setCell(x, y + h - 1, bl, 1, fg, bg, 0);
        setCell(x + w - 1, y + h - 1, br, 1, fg, bg, 0);
        for (int i = 1; i < w - 1; ++i) { setCell(x + i, y, hz, 1, fg, bg, 0); setCell(x + i, y + h - 1, hz, 1, fg, bg, 0); }
        for (int j = 1; j < h - 1; ++j) { setCell(x, y + j, vt, 1, fg, bg, 0); setCell(x + w - 1, y + j, vt, 1, fg, bg, 0); }
        return Value::nil();
    };

    natives["game.render"] = [needActive](Args& a, int line) -> Value {
        need("game.render", a, 0, 0, line);
        needActive("game.render", line);
        renderFrame();
        return Value::nil();
    };

    natives["game.snapshot"] = [needActive](Args& a, int line) -> Value {
        need("game.snapshot", a, 0, 0, line);
        needActive("game.snapshot", line);
        return Value::string(snapshotText());
    };

    natives["game.cell"] = [needActive](Args& a, int line) -> Value {
        need("game.cell", a, 2, 2, line);
        needActive("game.cell", line);
        int x = intArg(a[0], "game.cell", "x", line), y = intArg(a[1], "game.cell", "y", line);
        if (x < 0 || y < 0 || x >= g.cols || y >= g.rows) return Value::nil();
        const Cell& c = g.back[static_cast<size_t>(y) * static_cast<size_t>(g.cols) + static_cast<size_t>(x)];
        return Value::string(c.ch.empty() ? std::string() : c.ch);
    };

    // ---- الإدخال ------------------------------------------------------------------
    natives["game.key"] = [needActive](Args& a, int line) -> Value {
        need("game.key", a, 0, 0, line);
        needActive("game.key", line);
        if (g.keyq.empty()) pollKeys(0);
        if (g.keyq.empty()) return Value::string("");
        std::string k = g.keyq.front();
        g.keyq.pop_front();
        return Value::string(k);
    };

    natives["game.keys"] = [needActive](Args& a, int line) -> Value {
        need("game.keys", a, 0, 0, line);
        needActive("game.keys", line);
        pollKeys(0);
        auto arr = std::make_shared<ArrayData>();
        for (auto& k : g.keyq) arr->push_back(Value::string(k));
        g.keyq.clear();
        return Value::makeArray(arr);
    };

    natives["game.flush"] = [needActive](Args& a, int line) -> Value {
        need("game.flush", a, 0, 0, line);
        needActive("game.flush", line);
        if (!g.headless) pollKeys(0);   // headless: المفاتيح المبرمجة تبقى (وإلا ضاع ما كتبه الاختبار)
        g.keyq.clear();
        g.inbuf.clear();
        return Value::nil();
    };

    natives["game.headless"] = [](Args& a, int line) -> Value {
        need("game.headless", a, 0, 0, line);
        return Value::boolean_(g.active && g.headless);
    };

    // wait(ms): ينتظر حتى ms أو حتى يُضغط مفتاح (أيّهما أسبق) ويعيد المفتاح أو "".
    natives["game.wait"] = [needActive](Args& a, int line) -> Value {
        need("game.wait", a, 1, 1, line);
        needActive("game.wait", line);
        double ms = numArg(a[0], "game.wait", "ms", line);
        if (std::isnan(ms) || ms < 0) badArg(line, "'game.wait': ms cannot be negative");
        if (ms > 3.6e6) ms = 3.6e6;
        if (g.keyq.empty()) {
            if (g.headless) {
                pollKeys(0);
                if (g.keyq.empty()) g.vclock += ms;
            } else {
                pollKeys(ms);
            }
        }
        if (g.keyq.empty()) return Value::string("");
        std::string k = g.keyq.front();
        g.keyq.pop_front();
        return Value::string(k);
    };

    // ---- الزمن --------------------------------------------------------------------
    natives["game.now"] = [](Args& a, int line) -> Value {
        need("game.now", a, 0, 0, line);
        return Value::num(gxNowMs());
    };

    natives["game.sleep"] = [](Args& a, int line) -> Value {
        need("game.sleep", a, 1, 1, line);
        double ms = numArg(a[0], "game.sleep", "ms", line);
        if (std::isnan(ms) || ms < 0) badArg(line, "'game.sleep': ms cannot be negative");
        if (ms > 600000.0) badArg(line, "'game.sleep': the maximum is 10 minutes (600000 ms)");
        if (g.active && g.headless) g.vclock += ms;
        else std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(ms));
        return Value::nil();
    };

    // frame(fps): ينام الباقي من زمن الإطار ويعيد الزمن المنقضي منذ الاستدعاء السابق (ms).
    natives["game.frame"] = [](Args& a, int line) -> Value {
        need("game.frame", a, 1, 1, line);
        double fps = numArg(a[0], "game.frame", "fps", line);
        if (std::isnan(fps) || fps < 1 || fps > 1000) badArg(line, "'game.frame': fps must be between 1 and 1000");
        double target = 1000.0 / fps;
        if (g.headless) {
            g.vclock += target;
            g.lastFrameMs = g.vclock;
            return Value::num(target);
        }
        double t = gxNowMs();
        if (g.lastFrameMs < 0) { g.lastFrameMs = t; return Value::num(target); }
        double elapsed = t - g.lastFrameMs;
        if (elapsed < target) {
            std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(target - elapsed));
            t = gxNowMs();
            elapsed = t - g.lastFrameMs;
        }
        g.lastFrameMs = t;
        return Value::num(elapsed);
    };
}

} // namespace rin
