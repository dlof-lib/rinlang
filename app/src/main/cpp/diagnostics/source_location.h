#pragma once
// Rin Diagnostics - source_location.h
//
// موقع دقيق داخل ملف مصدر Rin: سطر/عمود البداية والنهاية، بالإضافة إلى
// إزاحتين (offsets) اختياريتين ضمن نص الملف الكامل. يُستخدم من قِبَل كل
// Diagnostic لعرض السهم (^^^^) تحت المقطع الصحيح من السطر بالضبط، بدل
// معرفة رقم السطر فقط.
//
// ملاحظة: الأعمدة 1-indexed (أول حرف بالسطر = عمود 1) بما يطابق تعارف
// المحررات وLSP (بعد تحويل بسيط) ورسائل compilers مثل rustc/clang.
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>

namespace rin::diag {

struct SourceLocation {
    std::string file;      // اسم/مسار الملف كما مُرِّر إلى Lexer (أو "<stdin>"/"<inline>")
    int startLine = 0;     // 1-indexed
    int startCol = 0;      // 1-indexed
    int endLine = 0;       // 1-indexed (عادة == startLine لمعظم الرموز البسيطة)
    int endCol = 0;        // 1-indexed، حصري النهاية (أي يشير إلى ما بعد آخر حرف)

    SourceLocation() = default;

    SourceLocation(std::string f, int sLine, int sCol, int eLine, int eCol)
        : file(std::move(f)), startLine(sLine), startCol(sCol), endLine(eLine), endCol(eCol) {}

    // موقع نقطة واحدة (بدون مدى)؛ يُستخدم عندما لا يُعرف طول الرمز المخالف
    static SourceLocation point(std::string f, int line, int col) {
        return SourceLocation(std::move(f), line, col, line, col + 1);
    }

    bool isValid() const { return startLine > 0 && startCol > 0; }

    // عدد الأحرف التي يغطيها المدى على نفس السطر (لرسم ^^^^ بالطول الصحيح).
    // لا يقل عن 1 حتى لو كانت البيانات ناقصة.
    int caretWidth() const {
        if (endLine != startLine) return 1; // مدى متعدد الأسطر: نكتفي بسهم عند نقطة البداية
        return std::max(1, endCol - startCol);
    }
};


// ------------------------------------------------------------------------
// أدوات UTF-8 صغيرة: أعمدة Lexer بالبايت (offset - lineStart + 1)، أما الشاشة فتعدّ حروفاً. بدون
// تحويل، يُرسَم السهم في غير موضعه تحت أي سطر فيه عربي/رموز (حرف عربي = بايتان). تُستخدم من الـ
// renderer ومن محرّك الاقتراحات (مسافة التحرير تُحسب على الحروف لا على البايتات).
// ------------------------------------------------------------------------
namespace text {

// يفكّ سلسلة UTF-8 إلى نقاط ترميز؛ البايتات غير الصالحة تُعامَل كحرف واحد لكل بايت (لا تعطّل العرض).
inline std::vector<uint32_t> decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (i + n > s.size()) n = 1;
        uint32_t cp = n == 1 ? c : (c & (0xFFu >> (n + 1)));
        bool ok = true;
        for (size_t k = 1; k < n; ++k) {
            unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) { ok = false; break; }
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (!ok) { cp = c; n = 1; }
        out.push_back(cp);
        i += n;
    }
    return out;
}

// عرض الحرف بالخانات: 0 للحروف المركِّبة (تشكيل عربي، علامات اتجاه)، 2 للحروف العريضة (CJK/إيموجي)، وإلا 1.
inline int cellWidth(uint32_t cp) {
    if (cp == 0) return 0;
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 ||
        (cp >= 0x06D6 && cp <= 0x06DC) || (cp >= 0x06DF && cp <= 0x06E4) ||
        (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) ||
        (cp >= 0x2066 && cp <= 0x2069) || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0xFEFF) return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE6F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1F9FF) ||
        (cp >= 0x20000 && cp <= 0x3FFFD)) return 2;
    return 1;
}

inline int displayWidth(const std::string& s) {
    int w = 0;
    for (uint32_t cp : decodeUtf8(s)) w += cellWidth(cp);
    return w;
}

} // namespace text

} // namespace rin::diag
