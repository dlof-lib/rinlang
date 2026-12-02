#include "diagnostic_renderer.h"
#include "diagnostic_explain.h"
#include <sstream>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <vector>
#if defined(_WIN32)
#  include <io.h>
#else
#  include <unistd.h>
#endif

namespace rin::diag {

namespace {

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

std::string jsonArray(const std::vector<std::string>& items) {
    std::ostringstream os;
    os << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) os << ",";
        os << "\"" << jsonEscape(items[i]) << "\"";
    }
    os << "]";
    return os.str();
}

// ===========================================================================================
// الأدوات الداخلية للعرض الغنيّ
// ===========================================================================================

// خليّة شاشة واحدة: حرف (مع علاماته المركِّبة) + عرضه + موضع أول بايت له في السطر الأصلي.
struct Cell {
    std::string text;
    int width = 1;
    size_t byteStart = 0;
};

std::vector<Cell> cellsOf(const std::string& line, int tabWidth) {
    std::vector<Cell> cells;
    int col = 0;
    for (size_t i = 0; i < line.size();) {
        unsigned char c = static_cast<unsigned char>(line[i]);
        size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (i + n > line.size()) n = 1;
        std::string chunk = line.substr(i, n);
        uint32_t cp = text::decodeUtf8(chunk).empty() ? c : text::decodeUtf8(chunk).front();
        if (cp == '\t') {
            int w = tabWidth - (col % tabWidth);
            cells.push_back({std::string(static_cast<size_t>(w), ' '), w, i});
            col += w;
        } else {
            int w = text::cellWidth(cp);
            if (w == 0 && !cells.empty()) {
                cells.back().text += chunk;                    // علامة مركِّبة: تلتصق بالحرف السابق
            } else {
                cells.push_back({chunk, w == 0 ? 1 : w, i});
                col += w == 0 ? 1 : w;
            }
        }
        i += n;
    }
    return cells;
}

int totalWidth(const std::vector<Cell>& cells) {
    int w = 0;
    for (auto& c : cells) w += c.width;
    return w;
}

// عمود الشاشة (0-indexed) المقابل لإزاحة بايت.
int cellColumnOfByte(const std::vector<Cell>& cells, size_t byteIdx) {
    int w = 0;
    for (auto& c : cells) {
        if (c.byteStart >= byteIdx) break;
        w += c.width;
    }
    return w;
}

// رقم العمود "الحرفي" (1-indexed) المقابل لعمود بايت (1-indexed) — هذا ما يعرضه المحرّر للمستخدم.
int charColumnOfByte(const std::string& line, int byteCol) {
    if (byteCol <= 1) return 1;
    size_t upto = std::min(line.size(), static_cast<size_t>(byteCol - 1));
    return static_cast<int>(text::decodeUtf8(line.substr(0, upto)).size()) + 1;
}

bool isWordByte(unsigned char c) {
    return std::isalnum(c) || c == '_' || c >= 0x80;
}

// أول نص بين علامتي ` في رسالة الخطأ (مثل: undefined variable `y` -> y) إن كان يشبه معرِّفاً/مساراً.
std::string focusFromMessage(const std::string& msg) {
    auto a = msg.find('`');
    if (a == std::string::npos) return "";
    auto b = msg.find('`', a + 1);
    if (b == std::string::npos || b == a + 1) return "";
    std::string f = msg.substr(a + 1, b - a - 1);
    if (f.size() > 48) return "";
    for (unsigned char c : f) if (c == ' ' || c == '\t') return "";
    return f;
}

// أخطاء وقت التشغيل تُبلَّغ بسطر فقط (العمود 1 افتراضياً). هنا نُحسّن الموضع قدر الإمكان:
//   1) إن ذُكر في الرسالة اسم بين `` ووُجد ككلمة كاملة في السطر → نشير إليه بدقة.
//   2) وإلا نُظلّل العبارة كلها (من أول حرف غير فراغ إلى آخر حرف) بدل سهم يتيم عند العمود 1.
// لا يلمس أي تشخيص جاء بموقع دقيق من الـ Lexer/Parser (عمود > 1 أو مدى أطول من حرف).
SourceLocation refineLocation(const Diagnostic& d, const std::string& line) {
    SourceLocation loc = d.location;
    const bool isPoint = loc.startCol <= 1 && (loc.endLine != loc.startLine || loc.endCol - loc.startCol <= 1);
    if (!isPoint || line.empty()) return loc;
    if (loc.endLine != loc.startLine && loc.startCol > 1) return loc;

    const std::string focus = focusFromMessage(d.message);
    if (!focus.empty()) {
        size_t pos = 0;
        while ((pos = line.find(focus, pos)) != std::string::npos) {
            bool leftOk = pos == 0 || !isWordByte(static_cast<unsigned char>(line[pos - 1])) || !isWordByte(static_cast<unsigned char>(focus.front()));
            size_t e = pos + focus.size();
            bool rightOk = e >= line.size() || !isWordByte(static_cast<unsigned char>(line[e])) || !isWordByte(static_cast<unsigned char>(focus.back()));
            if (leftOk && rightOk) {
                loc.startCol = static_cast<int>(pos) + 1;
                loc.endCol = static_cast<int>(e) + 1;
                loc.endLine = loc.startLine;
                return loc;
            }
            pos += 1;
        }
    }
    size_t first = line.find_first_not_of(" \t");
    size_t last = line.find_last_not_of(" \t");
    if (first == std::string::npos) return loc;
    loc.startCol = static_cast<int>(first) + 1;
    loc.endCol = static_cast<int>(last) + 2;
    loc.endLine = loc.startLine;
    return loc;
}

// تسمية قصيرة تلقائية بجانب السهم حين لا يحدّد منتج الخطأ واحدة.
std::string derivedLabel(const Diagnostic& d) {
    if (d.label && !d.label->empty()) return *d.label;
    if (d.expected && d.found) return "expected " + *d.expected + ", found " + *d.found;
    switch (d.code) {
        case Code::E0001_UndefinedVariable:  return "not found in this scope";
        case Code::E0006_UnknownFunction:    return "not a function";
        case Code::E0017_UndefinedProperty:  return "no such property";
        case Code::E0021_InvalidIndex:       return "index out of range";
        case Code::E0043_FrozenVariable:     return "frozen (stone) — cannot change";
        case Code::W0001_UnusedVariable:     return "never used";
        default: break;
    }
    return "";
}

// ---- العربية ------------------------------------------------------------------------------
std::string arabicTitle(Code c) {
    switch (c) {
        case Code::E0001_UndefinedVariable:      return "متغيّر غير معرَّف";
        case Code::E0002_DuplicateVariable:      return "متغيّر مكرَّر";
        case Code::E0003_InvalidAssignment:      return "إسناد غير صالح";
        case Code::E0004_InvalidType:            return "نوع غير صالح";
        case Code::E0005_TypeMismatch:           return "عدم تطابق الأنواع";
        case Code::E0006_UnknownFunction:        return "دالة غير معروفة";
        case Code::E0007_InvalidArguments:       return "وسائط غير صالحة";
        case Code::E0008_InvalidReturn:          return "return غير صالح";
        case Code::E0009_MissingReturn:          return "return مفقود";
        case Code::E0010_ParserError:            return "خطأ في بناء الجملة";
        case Code::E0011_UnexpectedToken:        return "رمز غير متوقَّع";
        case Code::E0012_MissingToken:           return "رمز مفقود";
        case Code::E0013_InvalidExpression:      return "تعبير غير صالح";
        case Code::E0014_InvalidContainer:       return "حاوية غير صالحة";
        case Code::E0015_UnknownContainer:       return "حاوية غير معروفة";
        case Code::E0016_InvalidProperty:        return "خاصية غير صالحة";
        case Code::E0017_UndefinedProperty:      return "خاصية غير معرَّفة";
        case Code::E0018_InvalidSchema:          return "مخطَّط غير صالح";
        case Code::E0019_SchemaViolation:        return "انتهاك المخطَّط";
        case Code::E0020_InvalidDocument:        return "مستند غير صالح";
        case Code::E0021_InvalidIndex:           return "فهرس خارج المدى";
        case Code::E0022_InvalidRelation:        return "علاقة غير صالحة";
        case Code::E0023_TransactionError:       return "خطأ في المعاملة";
        case Code::E0024_MigrationError:         return "خطأ في الترحيل";
        case Code::E0025_CacheError:             return "خطأ في الذاكرة المؤقتة";
        case Code::E0026_AsyncError:             return "خطأ غير متزامن";
        case Code::E0027_AwaitOutsideAsync:      return "await خارج async";
        case Code::E0028_ImportError:            return "خطأ في الاستيراد";
        case Code::E0029_ModuleNotFound:         return "وحدة غير موجودة";
        case Code::E0030_CircularDependency:     return "اعتمادية دائرية";
        case Code::E0031_GenericError:           return "خطأ عام";
        case Code::E0032_InvalidGenericArgument: return "وسيط generic غير صالح";
        case Code::E0033_OwnershipError:         return "خطأ في الملكية";
        case Code::E0034_BorrowError:            return "خطأ في الاستعارة";
        case Code::E0035_RuntimeError:           return "خطأ أثناء التشغيل";
        case Code::E0036_IOFailure:              return "فشل إدخال/إخراج";
        case Code::E0037_NetworkError:           return "خطأ في الشبكة";
        case Code::E0038_PackageError:           return "خطأ في الحزمة";
        case Code::E0039_InternalCompilerError:  return "خطأ داخلي في المترجم";
        case Code::E0040_UnsupportedFeature:     return "ميزة غير مدعومة";
        case Code::E0041_MissingDependency:      return "اعتمادية مفقودة";
        case Code::E0042_InvalidSql:             return "استعلام SQL غير صالح";
        case Code::E0043_FrozenVariable:         return "متغيّر مُجمَّد";
        case Code::E0044_RangeViolation:         return "قيمة خارج المدى";
        case Code::E0045_DerivedReadOnly:        return "قيمة مشتقّة للقراءة فقط";
        case Code::E0046_LiveMisuse:             return "استعمال خاطئ للمتغيّر الحيّ";
        case Code::E0047_BellLoop:               return "جرس يعيد تفعيل نفسه";
        case Code::E0048_LetElseFallthrough:     return "كتلة else لم تغادر النطاق";
        case Code::E0049_AcceptRejected:         return "قيمة مرفوضة";
        case Code::E0050_BaseMisuse:             return "استعمال خاطئ لـ base";
        case Code::E0051_ContractViolated:       return "عقد (pre/post) منقوض";
        case Code::W0001_UnusedVariable:         return "متغيّر غير مستخدَم";
        case Code::W0002_UnusedImport:           return "استيراد غير مستخدَم";
        case Code::W0003_UnreachableCode:        return "كود لا يمكن الوصول إليه";
        case Code::W0004_DeprecatedFeature:      return "ميزة مهجورة";
        case Code::W0005_ShadowedVariable:       return "متغيّر مظلَّل";
        case Code::W0006_UnnecessaryConversion:  return "تحويل غير ضروري";
        case Code::W0007_UnusedFunction:         return "دالة غير مستخدَمة";
        case Code::W0008_SuspiciousComparison:   return "مقارنة مريبة";
    }
    return "خطأ";
}

struct Glyphs {
    const char *top, *rail, *bottom, *mark, *sep, *pointer, *err, *warn, *note, *help,
               *reason, *sub, *ask, *loc, *dot, *ellipsis, *heavy;
};

const Glyphs& glyphs(bool unicode) {
    static const Glyphs U = {"╭─", "│", "╰─", "━", "┃", "▸", "✖", "⚠", "ℹ", "✦",
                             "◆", "◇", "?", "→", "·", "…", "━"};
    static const Glyphs A = {",-", "|", "'-", "^", "|", ">", "x", "!", "i", "+",
                             "*", "-", "?", "->", "-", "...", "="};
    return unicode ? U : A;
}

struct Labels {
    const char *reason, *expected, *found, *note, *causedBy, *didYouMean, *help, *error, *warning, *noteSev, *helpSev,
               *errors1, *errorsN, *warnings1, *warningsN, *hidden,
               *causes, *fix, *badEx, *goodEx, *allCodes;
};

const Labels& labels(bool arabic) {
    static const Labels EN = {"reason", "expected", "found", "note", "caused by", "did you mean", "help",
                              "error", "warning", "note", "help", "error", "errors", "warning", "warnings", "more not shown",
                              "common causes", "how to fix", "wrong", "fixed", "all error codes"};
    static const Labels AR = {"السبب", "المتوقَّع", "الموجود", "ملاحظة", "ناتج عن", "هل تقصد", "مساعدة",
                              "خطأ", "تحذير", "ملاحظة", "مساعدة", "خطأ", "أخطاء", "تحذير", "تحذيرات", "أخرى مخفية",
                              "الأسباب الشائعة", "طريقة الإصلاح", "خاطئ", "مصحَّح", "كل أكواد الأخطاء"};
    return arabic ? AR : EN;
}

// ---- الألوان (ANSI الأساسي فقط: يعمل على كل طرفية) ----------------------------------------------
struct Painter {
    bool on;
    std::string paint(const std::string& s, const char* sgr) const {
        if (!on || s.empty()) return s;
        return std::string("\x1b[") + sgr + "m" + s + "\x1b[0m";
    }
    const char* sev(Severity s) const {
        switch (s) {
            case Severity::Error:   return "1;31";
            case Severity::Warning: return "1;33";
            case Severity::Note:    return "1;36";
            case Severity::Help:    return "1;32";
        }
        return "1;31";
    }
    std::string dim(const std::string& s) const { return paint(s, "90"); }
    std::string bold(const std::string& s) const { return paint(s, "1"); }
    // يلوّن المقاطع بين `` (المعرِّفات/القيم المذكورة) بالسماوي ويترك الباقي كما هو.
    std::string highlightTicks(const std::string& s, const char* base = nullptr) const {
        if (!on) return s;
        std::string out;
        size_t i = 0;
        bool open = false;
        std::string seg;
        auto flush = [&](bool isTick) {
            if (seg.empty()) return;
            if (isTick) out += paint("`" + seg + "`", "36");
            else out += base ? paint(seg, base) : seg;
            seg.clear();
        };
        for (; i < s.size(); ++i) {
            if (s[i] == '`') {
                if (!open) { flush(false); open = true; }
                else { flush(true); open = false; }
            } else seg += s[i];
        }
        if (open) { out += base ? paint("`" + seg, base) : "`" + seg; }
        else flush(false);
        return out;
    }
};

std::string repeat(const std::string& s, int n) {
    std::string o;
    for (int i = 0; i < n; ++i) o += s;
    return o;
}

std::vector<std::string> splitLinesSimple(const std::string& s) {
    std::vector<std::string> v;
    size_t st = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == '\n') { v.push_back(s.substr(st, i - st)); st = i + 1; }
    }
    while (v.size() > 1 && v.back().empty()) v.pop_back();
    return v;
}

// يرسم مقطع المصدر (سطر السياق + سطر الأسهم) ويضيفه إلى out. يعيد false إن تعذّر (لا مصدر).
struct SnippetCtx {
    const SourceManager& sm;
    const RenderStyle& style;
    const Glyphs& g;
    const Painter& pt;
};

// سطر مصدر واحد مقصوصاً بالنافذة، مع إزاحة السهم وعرضه داخل النافذة.
struct ShownLine {
    std::string text;      // النص المعروض (بعد توسيع Tab والقصّ)
    int markOffset = 0;    // عمود بداية السهم داخل النص المعروض
    int markWidth = 1;
    bool clippedLeft = false, clippedRight = false;
};

ShownLine windowLine(const std::string& raw, const SourceLocation& loc, bool hasMark, const RenderStyle& st, const Glyphs& g) {
    auto cells = cellsOf(raw, st.tabWidth);
    const int total = totalWidth(cells);
    int s = 0, w = 1;
    if (hasMark) {
        s = cellColumnOfByte(cells, static_cast<size_t>(std::max(loc.startCol, 1) - 1));
        int e = (loc.endLine == loc.startLine)
                    ? cellColumnOfByte(cells, static_cast<size_t>(std::max(loc.endCol, 1) - 1))
                    : total;
        w = std::max(1, e - s);
        if (loc.endLine == loc.startLine && loc.endCol <= loc.startCol) w = 1;
    }
    const int maxW = std::max(40, st.maxLineCells);
    int winStart = 0;
    if (total > maxW) {
        if (hasMark && s + w > maxW - 4) winStart = std::max(0, s - 30);
    }
    ShownLine out;
    int col = 0;
    std::string body;
    int shownEnd = winStart;
    for (auto& c : cells) {
        if (col + c.width <= winStart) { col += c.width; continue; }
        if (col < winStart) { col += c.width; continue; }
        if (col - winStart + c.width > maxW) { out.clippedRight = true; break; }
        body += c.text;
        col += c.width;
        shownEnd = col;
    }
    (void)shownEnd;
    out.clippedLeft = winStart > 0;
    std::string pre = out.clippedLeft ? g.ellipsis : "";
    std::string post = out.clippedRight ? g.ellipsis : "";
    out.text = pre + body + post;
    const int preW = out.clippedLeft ? 1 : 0;
    out.markOffset = std::max(0, s - winStart) + preW;
    out.markWidth = w;
    int room = (text::displayWidth(body) + preW) - out.markOffset;
    if (hasMark && s >= total) room = 1;                       // نهاية السطر: سهم واحد بعد آخر حرف
    if (out.markWidth > std::max(1, room)) out.markWidth = std::max(1, room);
    return out;
}

} // namespace

// ===========================================================================================
// النمط الافتراضي من البيئة
// ===========================================================================================
namespace {
bool g_styleOverridden = false;
RenderStyle g_style;
bool g_styleInit = false;

bool envIs(const char* name, const char* v) {
    const char* e = std::getenv(name);
    return e && std::string(e) == v;
}

RenderStyle computeStyleFromEnv() {
    RenderStyle s;
#if defined(__ANDROID__)
    s.rich = true; s.color = false; s.unicode = true;
#else
#if defined(_WIN32)
    const bool outTty = _isatty(_fileno(stdout)) != 0, errTty = _isatty(_fileno(stderr)) != 0;
    s.unicode = std::getenv("WT_SESSION") != nullptr;           // طرفية ويندوز الحديثة فقط
#else
    const bool outTty = isatty(1) != 0, errTty = isatty(2) != 0;
    const char* term = std::getenv("TERM");
    s.unicode = !(term && std::string(term) == "dumb") && !(term && std::string(term) == "linux");
#endif
    const char* mode = std::getenv("RIN_ERR_STYLE");
    const std::string m = mode ? mode : "auto";
    if (m == "classic") s.rich = false;
    else if (m == "rich") s.rich = true;
    else s.rich = outTty || errTty;                              // auto: كلاسيكي عند التوجيه لملف/أنبوب
    // الألوان: يجب أن تكون الوجهتان (الخرج والخطأ) طرفيتين، فنص الخطأ قد يُطبع على أيٍّ منهما.
    const char* col = std::getenv("RIN_COLOR");
    const std::string c = col ? col : "auto";
    if (c == "always" || std::getenv("CLICOLOR_FORCE")) s.color = true;
    else if (c == "never" || std::getenv("NO_COLOR")) s.color = false;
    else {
        const char* term2 = std::getenv("TERM");
        s.color = outTty && errTty && !(term2 && std::string(term2) == "dumb");
#if defined(_WIN32)
        s.color = false;
#endif
    }
    if (std::getenv("NO_COLOR") && c != "always") s.color = false;
    if (!s.rich) s.color = false;
    if (envIs("RIN_ERR_ASCII", "1")) s.unicode = false;
#endif
    if (envIs("RIN_ERR_LANG", "ar")) s.arabic = true;
    if (envIs("RIN_ERR_EXPLAIN", "0")) s.explain = false;
    if (const char* ctx = std::getenv("RIN_ERR_CONTEXT")) {
        int n = std::atoi(ctx);
        if (n >= 0 && n <= 10) s.contextLines = n;
    }
    return s;
}
} // namespace

RenderStyle defaultStyle() {
    if (!g_styleOverridden && !g_styleInit) { g_style = computeStyleFromEnv(); g_styleInit = true; }
    return g_style;
}

void setDefaultStyle(const RenderStyle& s) { g_style = s; g_styleOverridden = true; g_styleInit = true; }

void resetDefaultStyle() { g_styleOverridden = false; g_styleInit = false; }

// ===========================================================================================
// بطاقة Rin
// ===========================================================================================
std::string renderRich(const Diagnostic& d, const SourceManager& sm, const RenderStyle& style) {
    const Glyphs& g = glyphs(style.unicode);
    const Labels& L = labels(style.arabic);
    Painter pt{style.color};
    const std::string rail = pt.dim(g.rail);
    std::ostringstream os;

    auto sevWord = [&](Severity s) -> std::string {
        switch (s) {
            case Severity::Error:   return L.error;
            case Severity::Warning: return L.warning;
            case Severity::Note:    return L.noteSev;
            case Severity::Help:    return L.helpSev;
        }
        return L.error;
    };
    auto sevGlyph = [&](Severity s) -> std::string {
        switch (s) {
            case Severity::Error:   return g.err;
            case Severity::Warning: return g.warn;
            case Severity::Note:    return g.note;
            case Severity::Help:    return g.help;
        }
        return g.err;
    };
    const char* sevColor = pt.sev(d.severity);

    // ---- الترويسة: ╭─ ✖ error[E0001] · Undefined variable ------------------------------------
    const std::string title = style.arabic ? arabicTitle(d.code) : codeTitle(d.code);
    os << pt.dim(g.top) << ' '
       << pt.paint(sevGlyph(d.severity) + " " + sevWord(d.severity) + "[" + codeString(d.code) + "]", sevColor)
       << ' ' << pt.dim(g.dot) << ' ' << pt.bold(title) << "\n";
    for (const auto& ln : splitLinesSimple(d.message))
        os << rail << "  " << pt.highlightTicks(ln, "1") << "\n";

    // ---- الموقع + مقطع المصدر ---------------------------------------------------------------
    const bool hasLoc = d.location.startLine > 0;
    std::string mainLine;
    bool snippet = false;
    if (hasLoc && sm.hasFile(d.location.file)) {
        const int count = sm.lineCount(d.location.file);
        snippet = d.location.startLine >= 1 && d.location.startLine <= count;
        if (snippet) mainLine = sm.getLine(d.location.file, d.location.startLine);
    }
    SourceLocation loc = snippet ? refineLocation(d, mainLine) : d.location;

    if (hasLoc) {
        const int charCol = snippet ? charColumnOfByte(mainLine, std::max(loc.startCol, 1)) : std::max(loc.startCol, 1);
        os << rail << "\n";
        os << rail << "  " << pt.paint(g.loc, "36") << ' '
           << pt.bold(d.location.file + ":" + std::to_string(d.location.startLine) + ":" + std::to_string(charCol)) << "\n";
    }

    // مقطع واحد (رئيسي أو ثانوي): أسطر السياق + سطر الأسهم.
    auto emitSnippet = [&](const std::string& file, const SourceLocation& at, int ctx, const std::string& label,
                           const char* markColor, bool primary) {
        const int count = sm.lineCount(file);
        const int first = std::max(1, at.startLine - ctx);
        const int last = std::min(count, at.startLine + ctx);
        const int width = static_cast<int>(std::to_string(last).size());
        os << rail << "\n";
        for (int n = first; n <= last; ++n) {
            const std::string raw = sm.getLine(file, n);
            const bool isMain = n == at.startLine;
            ShownLine sl = windowLine(raw, at, isMain, style, g);
            std::string num = std::to_string(n);
            num = std::string(static_cast<size_t>(width) - num.size(), ' ') + num;
            os << rail << "  " << (isMain ? pt.paint(g.pointer, markColor) : std::string(" ")) << ' '
               << (isMain ? pt.bold(num) : pt.dim(num)) << ' ' << pt.dim(g.sep);
            if (!sl.text.empty()) os << ' ' << (isMain ? sl.text : pt.dim(sl.text));
            os << "\n";
            if (isMain) {
                os << rail << "    " << std::string(static_cast<size_t>(width), ' ') << ' ' << pt.dim(g.sep) << ' '
                   << std::string(static_cast<size_t>(sl.markOffset), ' ')
                   << pt.paint(repeat(g.mark, sl.markWidth), markColor);
                if (!label.empty() && text::displayWidth(label) <= 90) os << ' ' << pt.paint(label, markColor);
                os << "\n";
            }
        }
        (void)primary;
    };

    if (snippet) {
        emitSnippet(d.location.file, loc, style.contextLines, derivedLabel(d), sevColor, true);
    }

    // ---- مواقع ثانوية ("عُرِّف أول مرة هنا") --------------------------------------------------
    for (const auto& r : d.related) {
        if (r.location.startLine <= 0) continue;
        const bool ok = sm.hasFile(r.location.file) && r.location.startLine <= sm.lineCount(r.location.file);
        const std::string where = r.location.file + ":" + std::to_string(r.location.startLine) + ":" +
                                  std::to_string(std::max(r.location.startCol, 1));
        os << rail << "\n";
        os << rail << "  " << pt.paint(g.sub, "1;36") << ' ' << pt.highlightTicks(r.message) << "  "
           << pt.dim("(" + where + ")") << "\n";
        if (ok) {
            SourceLocation rl = refineLocation(Diagnostic(d.code, r.message, r.location), sm.getLine(r.location.file, r.location.startLine));
            emitSnippet(r.location.file, rl, 0, "", "1;36", false);
        }
    }

    // ---- الأقسام النصية ------------------------------------------------------------------------
    struct Row { std::string glyph; const char* color; std::string label; std::string value; };
    std::vector<Row> rows;
    if (d.reason)   rows.push_back({g.reason, "1;35", L.reason, *d.reason});
    if (d.expected) rows.push_back({g.reason, "1;32", L.expected, *d.expected});
    if (d.found)    rows.push_back({g.reason, "1;31", L.found, *d.found});
    for (const auto& c : d.causedBy) rows.push_back({g.sub, "1;36", L.causedBy, c});
    for (const auto& n : d.notes)    rows.push_back({g.sub, "1;36", L.note, n});
    if (!d.suggestions.empty()) {
        std::string v;
        for (size_t i = 0; i < d.suggestions.size(); ++i) {
            if (i) v += std::string("  ") + g.dot + "  ";
            v += "`" + d.suggestions[i] + "`";
        }
        rows.push_back({g.ask, "1;33", L.didYouMean, v});
    }
    // الأسباب الشائعة (من قاعدة المعرفة): أعلى 3، بنقاط. وإن لم يضع المنتج أي help نضيف أول طريقة إصلاح.
    const Explanation* ex = style.explain ? explanationFor(d.code) : nullptr;
    if (ex) {
        const auto& causes = style.arabic ? ex->causesAr : ex->causesEn;
        if (!causes.empty()) {
            std::string v;
            for (size_t i = 0; i < causes.size() && i < 3; ++i) {
                if (i) v += "\n";
                v += std::string(g.dot) + " " + causes[i];
            }
            rows.push_back({g.sub, "1;33", L.causes, v});
        }
    }
    for (const auto& h : d.hints) {
        // "did you mean `x`?" مكرَّرة مع قسم الاقتراحات: لا حاجة لتكرارها.
        if (!d.suggestions.empty() && h.rfind("did you mean", 0) == 0) continue;
        rows.push_back({g.help, "1;32", L.help, h});
    }
    if (ex && d.hints.empty()) {
        const auto& fixes = style.arabic ? ex->fixesAr : ex->fixesEn;
        if (!fixes.empty()) rows.push_back({g.help, "1;32", L.help, fixes.front()});
    }
    // أعمدة محاذاة: عرض أطول تسمية.
    int labelW = 0;
    for (auto& r : rows) labelW = std::max(labelW, text::displayWidth(r.label));
    if (!rows.empty()) os << rail << "\n";
    for (auto& r : rows) {
        const auto vlines = splitLinesSimple(r.value);
        const int pad = labelW - text::displayWidth(r.label);
        for (size_t i = 0; i < vlines.size(); ++i) {
            os << rail << "  ";
            if (i == 0) {
                os << pt.paint(r.glyph, r.color) << ' ' << pt.paint(r.label, r.color) << std::string(static_cast<size_t>(pad), ' ')
                   << "  " << pt.highlightTicks(vlines[i]) << "\n";
            } else {
                os << "  " << std::string(static_cast<size_t>(labelW), ' ') << "  " << pt.highlightTicks(vlines[i]) << "\n";
            }
        }
    }

    // ---- التذييل ------------------------------------------------------------------------------
    os << pt.dim(g.bottom) << ' ' << pt.dim(codeString(d.code) + "  " + g.dot + "  " + codeCategory(d.code)) << "\n";
    return os.str();
}

// الشرح الكامل لكود واحد (rin explain E0001).
std::string renderExplain(Code c, const RenderStyle& style) {
    const Glyphs& g = glyphs(style.unicode);
    const Labels& L = labels(style.arabic);
    Painter pt{style.color};
    const Explanation* ex = explanationFor(c);
    const Severity sev = defaultSeverity(c);
    std::ostringstream os;
    os << pt.dim(g.top) << ' ' << pt.paint(codeString(c), pt.sev(sev)) << ' ' << pt.dim(g.dot) << ' '
       << pt.bold(style.arabic ? arabicTitle(c) : codeTitle(c)) << "\n";
    if (!ex) {
        os << pt.dim(g.rail) << "  " << (style.arabic ? "لا يوجد شرح مفصّل لهذا الكود بعد؛ رسالة الخطأ نفسها تحوي السبب والحل." : "No detailed explanation for this code yet; the error message itself carries the reason and fix.") << "\n";
        os << pt.dim(g.bottom) << ' ' << pt.dim(codeCategory(c)) << "\n";
        return os.str();
    }
    const std::string rail = pt.dim(g.rail);
    auto section = [&](const char* glyph, const char* color, const std::string& label, const std::vector<std::string>& items) {
        if (items.empty()) return;
        os << rail << "\n" << rail << "  " << pt.paint(std::string(glyph) + " " + label, color) << "\n";
        for (const auto& it : items) {
            const auto lines = splitLinesSimple(it);
            for (size_t i = 0; i < lines.size(); ++i)
                os << rail << "    " << (i == 0 ? std::string(g.dot) + " " : "  ") << pt.highlightTicks(lines[i]) << "\n";
        }
    };
    os << rail << "  " << (style.arabic ? ex->summaryAr : ex->summaryEn) << "\n";
    section(g.sub, "1;33", L.causes, style.arabic ? ex->causesAr : ex->causesEn);
    section(g.help, "1;32", L.fix, style.arabic ? ex->fixesAr : ex->fixesEn);
    auto code = [&](const char* glyph, const char* color, const std::string& label, const std::string& src) {
        if (src.empty()) return;
        os << rail << "\n" << rail << "  " << pt.paint(std::string(glyph) + " " + label, color) << "\n";
        for (const auto& ln : splitLinesSimple(src)) os << rail << "    " << pt.dim(g.sep) << ' ' << ln << "\n";
    };
    code(g.err, "1;31", L.badEx, ex->bad);
    code(g.reason, "1;32", L.goodEx, ex->good);
    os << pt.dim(g.bottom) << ' ' << pt.dim(codeString(c) + "  " + g.dot + "  " + codeCategory(c)) << "\n";
    return os.str();
}

// فهرس كل الأكواد (rin explain بلا وسائط).
std::string renderExplainIndex(const RenderStyle& style) {
    const Labels& L = labels(style.arabic);
    std::ostringstream os;
    os << L.allCodes << ":\n";
    for (int i = static_cast<int>(Code::E0001_UndefinedVariable); i <= static_cast<int>(Code::W0008_SuspiciousComparison); ++i) {
        Code c = static_cast<Code>(i);
        os << "  " << codeString(c) << "  " << (style.arabic ? arabicTitle(c) : codeTitle(c)) << "\n";
    }
    return os.str();
}

std::string renderPlain(const Diagnostic& d, const SourceManager& sm) {
    const RenderStyle st = defaultStyle();
    return st.rich ? renderRich(d, sm, st) : renderClassic(d, sm);
}

std::string renderSummary(int errors, int warnings, int suppressed, const RenderStyle& style) {
    const Glyphs& g = glyphs(style.unicode);
    const Labels& L = labels(style.arabic);
    Painter pt{style.color};
    std::vector<std::string> parts;
    if (errors > 0)
        parts.push_back(pt.paint(std::string(g.err) + " " + std::to_string(errors) + " " + (errors == 1 ? L.errors1 : L.errorsN), "1;31"));
    if (warnings > 0)
        parts.push_back(pt.paint(std::string(g.warn) + " " + std::to_string(warnings) + " " + (warnings == 1 ? L.warnings1 : L.warningsN), "1;33"));
    if (suppressed > 0)
        parts.push_back(pt.dim("+" + std::to_string(suppressed) + " " + L.errorsN + " " + L.hidden));
    if (parts.empty()) return "";
    std::string line;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) line += std::string(" ") + pt.dim(g.dot) + " ";
        line += parts[i];
    }
    return pt.dim(repeat(g.heavy, 2)) + " " + line + " " + pt.dim(repeat(g.heavy, 2)) + "\n";
}

std::string renderClassic(const Diagnostic& d, const SourceManager& sm) {
    std::ostringstream os;
    const std::string code = codeString(d.code);
    const std::string& loc = d.location.file;

    // العنوان: error[E0005]: type mismatch
    os << severityName(d.severity) << "[" << code << "]: " << d.message << "\n";
    os << "  --> " << loc << ":" << d.location.startLine << ":" << d.location.startCol << "\n";

    std::string lineText = sm.getLine(loc, d.location.startLine);
    if (!lineText.empty() || sm.hasFile(loc)) {
        std::string numStr = std::to_string(d.location.startLine);
        size_t gutter = std::max<size_t>(numStr.size(), 1);
        std::string pad(gutter, ' ');

        os << "\n";
        os << " " << numStr << " | " << lineText << "\n";
        os << " " << pad << " | ";
        int col = std::max(1, d.location.startCol);
        for (int i = 1; i < col; ++i) os << ' ';
        int width = d.location.caretWidth();
        for (int i = 0; i < width; ++i) os << '^';
        os << "\n";
    }

    if (d.reason) {
        os << "\nreason:\n  " << *d.reason << "\n";
    }
    if (d.found) {
        os << "\nfound:\n  " << *d.found << "\n";
    }
    if (d.expected) {
        os << "\nexpected:\n  " << *d.expected << "\n";
    }
    for (const auto& cause : d.causedBy) {
        os << "\nCaused by:\n  " << cause << "\n";
    }
    for (const auto& note : d.notes) {
        os << "\nnote:\n  " << note << "\n";
    }
    if (!d.suggestions.empty()) {
        os << "\n" << (d.suggestions.size() > 1 ? "possible matches:\n" : "did you mean:\n");
        for (const auto& s : d.suggestions) os << "  `" << s << "`\n";
    }
    for (const auto& hint : d.hints) {
        os << "\nhelp:\n  " << hint << "\n";
    }
    return os.str();
}

std::string renderShort(const Diagnostic& d) {
    std::ostringstream os;
    os << d.location.file << ":" << d.location.startLine << ":" << d.location.startCol
       << ": " << severityName(d.severity) << "[" << codeString(d.code) << "]: " << d.message;
    return os.str();
}

std::string renderJson(const Diagnostic& d) {
    std::ostringstream os;
    os << "{"
       << "\"severity\":\"" << severityName(d.severity) << "\","
       << "\"code\":\"" << codeString(d.code) << "\","
       << "\"codeName\":\"" << codeName(d.code) << "\","
       << "\"title\":\"" << jsonEscape(codeTitle(d.code)) << "\","
       << "\"category\":\"" << codeCategory(d.code) << "\","
       << "\"message\":\"" << jsonEscape(d.message) << "\","
       << "\"file\":\"" << jsonEscape(d.location.file) << "\","
       << "\"line\":" << d.location.startLine << ","
       << "\"column\":" << d.location.startCol << ","
       << "\"endLine\":" << d.location.endLine << ","
       << "\"endColumn\":" << d.location.endCol;
    if (d.reason)   os << ",\"reason\":\""   << jsonEscape(*d.reason)   << "\"";
    if (d.expected) os << ",\"expected\":\"" << jsonEscape(*d.expected) << "\"";
    if (d.found)    os << ",\"found\":\""    << jsonEscape(*d.found)    << "\"";
    if (d.label)    os << ",\"label\":\""    << jsonEscape(*d.label)    << "\"";
    os << ",\"notes\":" << jsonArray(d.notes);
    os << ",\"help\":" << jsonArray(d.hints);
    os << ",\"suggestions\":" << jsonArray(d.suggestions);
    os << ",\"causedBy\":" << jsonArray(d.causedBy);
    if (const Explanation* ex = explanationFor(d.code)) {
        os << ",\"causes\":" << jsonArray(ex->causesEn) << ",\"causesAr\":" << jsonArray(ex->causesAr)
           << ",\"fixes\":" << jsonArray(ex->fixesEn) << ",\"fixesAr\":" << jsonArray(ex->fixesAr);
    }
    if (!d.related.empty()) {
        os << ",\"related\":[";
        for (size_t i = 0; i < d.related.size(); ++i) {
            if (i) os << ",";
            const auto& r = d.related[i];
            os << "{\"message\":\"" << jsonEscape(r.message) << "\",\"file\":\"" << jsonEscape(r.location.file)
               << "\",\"line\":" << r.location.startLine << ",\"column\":" << r.location.startCol
               << ",\"endLine\":" << r.location.endLine << ",\"endColumn\":" << r.location.endCol << "}";
        }
        os << "]";
    }
    os << "}";
    return os.str();
}

std::string renderLsp(const Diagnostic& d) {
    // LSP: severity 1=Error,2=Warning,3=Information,4=Hint
    int sev = 1;
    switch (d.severity) {
        case Severity::Error:   sev = 1; break;
        case Severity::Warning: sev = 2; break;
        case Severity::Note:    sev = 3; break;
        case Severity::Help:    sev = 4; break;
    }
    std::ostringstream os;
    os << "{"
       << "\"range\":{"
       <<   "\"start\":{\"line\":" << (d.location.startLine - 1) << ",\"character\":" << (d.location.startCol - 1) << "},"
       <<   "\"end\":{\"line\":" << (d.location.endLine - 1) << ",\"character\":" << (d.location.endCol - 1) << "}"
       << "},"
       << "\"severity\":" << sev << ","
       << "\"code\":\"" << codeString(d.code) << "\","
       << "\"source\":\"rin\","
       << "\"message\":\"" << jsonEscape(d.message + (d.reason ? (" - " + *d.reason) : "")) << "\"";
    if (!d.hints.empty()) {
        os << ",\"relatedInformation\":[";
        for (size_t i = 0; i < d.hints.size(); ++i) {
            if (i) os << ",";
            os << "{\"message\":\"" << jsonEscape(d.hints[i]) << "\"}";
        }
        os << "]";
    }
    os << "}";
    return os.str();
}

std::string renderAll(const DiagnosticEngine& engine, const SourceManager& sm, OutputFormat fmt) {
    std::ostringstream os;
    const auto& items = engine.all();

    if (fmt == OutputFormat::Json || fmt == OutputFormat::Lsp) {
        os << "[";
        for (size_t i = 0; i < items.size(); ++i) {
            if (i) os << ",";
            os << (fmt == OutputFormat::Json ? renderJson(items[i]) : renderLsp(items[i]));
        }
        os << "]";
        return os.str();
    }

    // Plain يتبع defaultStyle() (rich على الطرفية، classic عند التوجيه)؛ Rich/Classic يفرضان الشكل.
    RenderStyle st = defaultStyle();
    if (fmt == OutputFormat::Rich) st.rich = true;
    if (fmt == OutputFormat::Classic) st.rich = false;
    const bool rich = (fmt == OutputFormat::Short) ? false : st.rich;

    if (rich) {
        // الشكل الغنيّ: بترتيب القراءة (ملف/سطر/عمود) مع فاصل بين البطاقات وخلاصة في النهاية.
        const auto ordered = engine.sorted();
        for (size_t i = 0; i < ordered.size(); ++i) {
            if (i) os << "\n";
            os << renderRich(ordered[i], sm, st);
        }
        const std::string sum = renderSummary(engine.errorCount(), engine.warningCount(), engine.suppressed(), st);
        if (!sum.empty()) os << "\n" << sum;
        return os.str();
    }

    for (size_t i = 0; i < items.size(); ++i) {
        if (fmt == OutputFormat::Short) os << renderShort(items[i]) << "\n";
        else os << renderClassic(items[i], sm) << "\n";
    }

    if (fmt != OutputFormat::Short) {
        int errs = engine.errorCount();
        int warns = engine.warningCount();
        if (errs > 0 && warns > 0) {
            os << errs << (errs == 1 ? " error" : " errors") << ", "
               << warns << (warns == 1 ? " warning" : " warnings") << " emitted\n";
        } else if (errs > 0) {
            os << errs << (errs == 1 ? " error" : " errors") << " emitted\n";
        } else if (warns > 0) {
            os << warns << (warns == 1 ? " warning" : " warnings") << " emitted\n";
        }
        if (engine.suppressed() > 0) os << "(+" << engine.suppressed() << " more errors not shown)\n";
    }
    return os.str();
}

} // namespace rin::diag
