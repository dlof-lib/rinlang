// rinsyn_internal.h — أنواع داخلية مشتركة بين الماسح والمرحلة الدلالية (ليست جزءاً من الواجهة العامة).
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "rinsyn/rinsyn.h"

namespace rinsyn { namespace in {

enum class TT : uint8_t {
    // قيم وكلمات
    Ident, Number, Str, StrCont, Escape, InterpOpen, InterpClose, FmtSpec, Comment, DocComment,
    Directive, Embedded, Error, Raw,
    // محجوزات يحتاجها المحلل السياقي بالاسم
    Let, Print, If, Else, While, Fun, Return, True, False, Nil, And, Or, Break, Continue, For, End,
    Word,                // أي محجوزة أخرى (container, link, Group …) — النوع من tables::kReserved
    // عوامل وفواصل
    Plus, Minus, Star, Slash, Percent, Equal, EqEq, Bang, BangEq, NotSame, CopyOf, SameShape, ArrowR, Swap,
    Less, LessEq, Greater, GreaterEq, Compare3, Positive,
    LParen, RParen, LBrace, RBrace, LBracket, RBracket, HashLBracket,
    Colon, Comma, Semi, At, Dot, Pipe, Question, Backslash
};

enum : uint8_t { F_SIG = 1, F_BADESC = 2, F_UNTERM = 4, F_STRSTART = 8, F_TPL = 16, F_PP = 32, F_STREND = 64 };

struct Tok {
    int32_t line = 0, s = 0, e = 0;
    TT t = TT::Error;
    Kind k = Kind::Default;
    uint8_t mods = 0;
    uint8_t flags = 0;
};

enum ModeT : uint8_t { M_STR = 1, M_TPL, M_EXPR, M_FMT, M_PIANO };
struct Mode {
    uint8_t t = 0;
    uint16_t depth = 0;   // M_EXPR: عمق ([{ ؛ M_PIANO: عمق {}
    uint16_t tern = 0;    // M_EXPR: عدد ? المعلّقة
    int32_t openLine = 0, openCol = 0;   // موضع الفتح (للتشخيص)
    bool operator==(const Mode& o) const { return t == o.t && depth == o.depth && tern == o.tern; }
};
struct LState {
    std::vector<Mode> modes;
    TT lastSig = TT::Semi;       // آخر رمز مؤثّر (لتمييز ?! وبداية العبارة)
    bool ppCont = false;         // السطر السابق توجيه RIN___ منتهٍ بـ \ .
    bool operator==(const LState& o) const { return modes == o.modes && lastSig == o.lastSig && ppCont == o.ppCont; }
    bool operator!=(const LState& o) const { return !(*this == o); }
};

void lexLine(const std::string& s, int lineNo, LState& st, std::vector<Tok>& out);

// معرّفات
inline bool isIdStart(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }
inline bool isIdChar(unsigned char c) { return isIdStart(c) || (c >= '0' && c <= '9'); }

// جداول الكلمات (تُبنى مرة واحدة)
struct Words;
const Words& words();
bool inSet(const std::vector<std::string_view>& v, std::string_view w);

struct Words {
    std::vector<std::string_view> builtins, contextual, oop, flow, loopMods, reducers, nsTypes, blockTags,
        hash, ppDirectives, ppMacros, namespaces;
    struct Res { std::string_view w; Kind k; };
    std::vector<Res> reserved;
    struct Sc { std::string_view from, to; };
    std::vector<Sc> shortcuts;
    struct Ns { std::string_view ns; std::vector<std::string_view> members; };
    std::vector<Ns> nsMembers;
    bool has(const std::vector<std::string_view>& v, std::string_view w) const;   // بحث ثنائي
    const Res* findReserved(std::string_view w) const;
    const std::vector<std::string_view>* membersOf(std::string_view ns) const;
    std::string_view shortcut(std::string_view w) const;
};

} } // namespace
