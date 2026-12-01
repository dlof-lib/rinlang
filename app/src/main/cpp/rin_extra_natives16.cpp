// ============================================================================
//  rin_extra_natives16.cpp — «الأرقام الموسَّعة» (number+): مفاهيم وميزات ومتغيّرات ودوال للأرقام حصراً
// ----------------------------------------------------------------------------
//  دفعة سادسة عشرة فوق rin_extra_natives*.cpp دون تعديل أي منها (مفهوم number في الدفعة 9 يبقى كما هو).
//  تُسجَّل من Interpreter::registerNativesNumberPlus() وتُضمَّن في نهاية rin_interpreter.cpp.
//  الشرح الكامل والأمثلة: docs/NUMBER_PLUS.md  ·  الاختبار: tests/verification/number_plus.rin
//
//  المحاور (كلها أسماؤها مسطّحة وبادئة واضحة كي لا تتعارض مع متغيّراتك):
//    1) ثوابت رقمية جاهزة (متغيّرات عامة): INF NAN EPSILON SQRT2 LN2 MAX_SAFE_INT ... + numberConst/numberConsts
//    2) فحوص وتصنيف:      numberIsInt/IsFinite/IsNaN/IsEven/IsOdd/IsPositive/IsNegative/IsZero/IsSafeInt ...
//    3) حساب مساعد:       numberTrunc/Frac/Snap/FloorTo/CeilTo/InRange/Smoothstep/Root/Log/Hypot/Mod/Divmod/IntDiv ...
//    4) نظرية الأعداد:    numberModPow/ModInv/ExtGcd/Crt/Totient/Sigma/Classify/PrimesUpTo/NextPrime/NthPrime ...
//    5) التوافقيات:       numberFactorial/Binomial/Permutations/Fib/Lucas/Catalan/Collatz/Triangular ...
//    6) البتّات:          numberBits/BitAnd/Or/Xor/Not/Shl/Shr/BitGet/BitSet/Popcount/Rotl/Rotr/Gray ...
//    7) IEEE-754:         numberFloatBits/FromFloatBits/Frexp/Ldexp/Ulp/NextUp/NextDown/ToFloat32
//    8) المتغيّرات الرقمية (numVar): متغيّر رقمي بحدود ووضع (clamp|wrap|error|bounce) وخطوة وتاريخ وتراجع
//    9) المتتاليات والنطاقات: numberLinspace/Geomspace/Arith/Geom/Cumsum/Diff/Product/Normalize/SumRange ...
//   10) العشوائية:        numberRandomInt/Float/Normal/List/Pick (تحترم seed(n))
//   11) العرض والأسماء:   numberToWords(en|ar) numberOrdinal numberToRoman/FromRoman numberSI/FromSI numberSci numberDigitsTo
//   12) الكسور الدقيقة:   fraction/fracAdd/Sub/Mul/Div/Pow/Cmp/ToString/FromNumber/Floor/Ceil/Round ...
//   13) الأعداد المركّبة: complex/cxAdd/Sub/Mul/Div/Pow/Abs/Arg/Conj/Exp/Log/Sqrt/Sin/Cos/Roots/ToString ...
//   14) العشرية الدقيقة:  decAdd/Sub/Mul/Div/Round/Cmp/Sum/Pow/Format (حساب مالي بلا أخطاء الفاصلة العائمة)
//
//  القواعد المشتركة: كلها نقية (لا تعدّل مدخلاتها) إلا numVar* فهي حالة مسمّاة عمداً؛ الأعداد الصحيحة تُقبل حتى 2^53
//  وما فوقه يُرمى بخطأ واضح بدل نتيجة خاطئة صامتة؛ الأخطاء أخطاء Rin عادية قابلة للالتقاط بـ try/catch.
// ============================================================================
#include "rin_interpreter.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <sstream>

namespace rin {
namespace extra16 {

using Args = std::vector<Value>;
using u64 = unsigned long long;
using i64 = long long;

// ---------------------------------------------------------------------------
// Portable 128-bit integers.
// Native __int128 is available on most 64-bit targets (x86_64, aarch64, ...)
// but is NOT supported by Clang/NDK for 32-bit ARM (armeabi-v7a). We provide
// a two-limb software implementation for those targets so the same source
// builds for every ABI requested by the Android release pipeline.
// ---------------------------------------------------------------------------
#if defined(__SIZEOF_INT128__)
using u128 = unsigned __int128;
using i128 = __int128;
#else
// ---- software u128 / i128 (two 64-bit limbs, little-endian value layout) ----
struct u128 {
    u64 lo = 0, hi = 0;
    constexpr u128() = default;
    constexpr u128(u64 v) : lo(v), hi(0) {}
    constexpr u128(unsigned v) : lo(v), hi(0) {}
    constexpr u128(int v) : lo(static_cast<u64>(v)), hi(v < 0 ? ~0ull : 0) {}
    constexpr u128(u64 h, u64 l) : lo(l), hi(h) {}
    explicit constexpr operator u64() const { return lo; }
    explicit constexpr operator bool() const { return lo || hi; }
    friend constexpr bool operator==(u128 a, u128 b) { return a.lo == b.lo && a.hi == b.hi; }
    friend constexpr bool operator!=(u128 a, u128 b) { return !(a == b); }
    friend constexpr bool operator<(u128 a, u128 b)  { return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo); }
    friend constexpr bool operator>(u128 a, u128 b)  { return b < a; }
    friend constexpr bool operator<=(u128 a, u128 b) { return !(b < a); }
    friend constexpr bool operator>=(u128 a, u128 b) { return !(a < b); }
    friend constexpr u128 operator+(u128 a, u128 b) {
        u128 r; r.lo = a.lo + b.lo; r.hi = a.hi + b.hi + (r.lo < a.lo); return r;
    }
    friend constexpr u128 operator-(u128 a, u128 b) {
        u128 r; r.lo = a.lo - b.lo; r.hi = a.hi - b.hi - (a.lo < b.lo); return r;
    }
    friend u128 operator*(u128 a, u128 b) {
        // schoolbook 32-bit limbs for the low 64 x low 64, then cross terms
        const u64 a0 = a.lo & 0xffffffffull, a1 = a.lo >> 32;
        const u64 b0 = b.lo & 0xffffffffull, b1 = b.lo >> 32;
        const u64 p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
        u64 mid = (p00 >> 32) + (p01 & 0xffffffffull) + (p10 & 0xffffffffull);
        u64 lo  = (p00 & 0xffffffffull) | (mid << 32);
        u64 hi  = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
        hi += a.lo * b.hi + a.hi * b.lo; // discard 2^128 and higher
        return u128(hi, lo);
    }
    friend u128 operator/(u128 a, u128 b);
    friend u128 operator%(u128 a, u128 b);
    u128& operator+=(u128 o) { return *this = *this + o; }
    u128& operator-=(u128 o) { return *this = *this - o; }
    u128& operator*=(u128 o) { return *this = *this * o; }
    u128& operator/=(u128 o) { return *this = *this / o; }
    u128& operator%=(u128 o) { return *this = *this % o; }
    // mixed with built-in integers
    friend u128 operator+(u128 a, u64 b) { return a + u128(b); }
    friend u128 operator-(u128 a, u64 b) { return a - u128(b); }
    friend u128 operator*(u128 a, u64 b) { return a * u128(b); }
    friend u128 operator/(u128 a, u64 b) { return a / u128(b); }
    friend u128 operator%(u128 a, u64 b) { return a % u128(b); }
};

struct i128 {
    u128 raw; // two's complement
    constexpr i128() = default;
    constexpr i128(i64 v) : raw(v < 0 ? u128(~0ull, static_cast<u64>(v)) : u128(static_cast<u64>(v))) {}
    constexpr i128(u64 v) : raw(v) {}
    constexpr i128(int v) : i128(static_cast<i64>(v)) {}
    constexpr i128(long v) : i128(static_cast<i64>(v)) {}
    constexpr i128(unsigned v) : i128(static_cast<u64>(v)) {}
    constexpr i128(unsigned long v) : i128(static_cast<u64>(v)) {}
    constexpr i128(u128 r) : raw(r) {}
    constexpr i128(u64 h, u64 l) : raw(h, l) {}
    // from double (trunc toward zero) — used by fraction / decimal helpers
    i128(double v) {
        if (!(v == v) || v == 0.0) { raw = u128(0); return; } // NaN / ±0 → 0
        bool neg = v < 0;
        if (neg) v = -v;
        // split at 2^64
        const double two64 = 18446744073709551616.0;
        double hi_d = std::floor(v / two64);
        double lo_d = v - hi_d * two64;
        raw = u128(static_cast<u64>(hi_d), static_cast<u64>(lo_d));
        if (neg) raw = u128(0) - raw;
    }
    explicit constexpr operator i64() const { return static_cast<i64>(raw.lo); }
    explicit constexpr operator u64() const { return raw.lo; }
    explicit constexpr operator int() const { return static_cast<int>(raw.lo); }
    explicit constexpr operator long() const { return static_cast<long>(static_cast<i64>(raw.lo)); }
    explicit constexpr operator bool() const { return static_cast<bool>(raw); }
    // أي نوع صحيح آخر (size_t على armeabi-v7a هو unsigned int ...): تحويل صريح غير ملتبس (الأفضلية للمُحوِّلات غير القالبية عند التساوي)
    template <class T, class = std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>>
    explicit constexpr operator T() const { return static_cast<T>(raw.lo); }
    // Needed by N16(static_cast<double>(i128)) and similar call sites throughout this file.
    explicit operator double() const {
        if (!is_neg()) {
            return static_cast<double>(raw.hi) * 18446744073709551616.0 + static_cast<double>(raw.lo);
        }
        u128 mag = u128(0) - raw;
        double v = static_cast<double>(mag.hi) * 18446744073709551616.0 + static_cast<double>(mag.lo);
        return -v;
    }
    constexpr bool is_neg() const { return (raw.hi >> 63) != 0; }
    // pre/post decrement used by fraction helpers
    i128& operator--() { *this = *this - i128(1); return *this; }
    i128  operator--(int) { i128 t = *this; --(*this); return t; }
    i128& operator++() { *this = *this + i128(1); return *this; }
    i128  operator++(int) { i128 t = *this; ++(*this); return t; }

    friend constexpr bool operator==(i128 a, i128 b) { return a.raw == b.raw; }
    friend constexpr bool operator!=(i128 a, i128 b) { return !(a == b); }
    friend constexpr bool operator<(i128 a, i128 b) {
        if (a.is_neg() != b.is_neg()) return a.is_neg();
        return a.raw < b.raw;
    }
    friend constexpr bool operator>(i128 a, i128 b)  { return b < a; }
    friend constexpr bool operator<=(i128 a, i128 b) { return !(b < a); }
    friend constexpr bool operator>=(i128 a, i128 b) { return !(a < b); }

    friend constexpr i128 operator-(i128 a) { return i128(u128(0) - a.raw); }
    friend constexpr i128 operator+(i128 a, i128 b) { return i128(a.raw + b.raw); }
    friend constexpr i128 operator-(i128 a, i128 b) { return i128(a.raw - b.raw); }
    friend i128 operator*(i128 a, i128 b) {
        bool neg = a.is_neg() != b.is_neg();
        u128 ua = a.is_neg() ? (u128(0) - a.raw) : a.raw;
        u128 ub = b.is_neg() ? (u128(0) - b.raw) : b.raw;
        u128 p = ua * ub;
        return neg ? i128(u128(0) - p) : i128(p);
    }
    friend i128 operator/(i128 a, i128 b);
    friend i128 operator%(i128 a, i128 b);
    i128& operator+=(i128 o) { return *this = *this + o; }
    i128& operator-=(i128 o) { return *this = *this - o; }
    i128& operator*=(i128 o) { return *this = *this * o; }
    i128& operator/=(i128 o) { return *this = *this / o; }
    i128& operator%=(i128 o) { return *this = *this % o; }
    // mixed with built-in integers
    friend i128 operator+(i128 a, i64 b) { return a + i128(b); }
    friend i128 operator-(i128 a, i64 b) { return a - i128(b); }
    friend i128 operator*(i128 a, i64 b) { return a * i128(b); }
    friend i128 operator/(i128 a, i64 b) { return a / i128(b); }
    friend i128 operator%(i128 a, i64 b) { return a % i128(b); }
    friend i128 operator+(i64 a, i128 b) { return i128(a) + b; }
    friend i128 operator-(i64 a, i128 b) { return i128(a) - b; }
    friend i128 operator*(i64 a, i128 b) { return i128(a) * b; }
};

// Binary restoring division for u128
inline void udivmod128(u128 n, u128 d, u128& q, u128& r) {
    if (d.hi == 0 && d.lo == 0) { q = r = u128(0); return; } // undefined; avoid crash
    q = u128(0); r = u128(0);
    for (int i = 127; i >= 0; --i) {
        // r <<= 1
        r.hi = (r.hi << 1) | (r.lo >> 63);
        r.lo = (r.lo << 1);
        // bring in bit i of n
        const u64 bit = (i >= 64) ? ((n.hi >> (i - 64)) & 1ull) : ((n.lo >> i) & 1ull);
        r.lo |= bit;
        if (r >= d) {
            r = r - d;
            if (i >= 64) q.hi |= (1ull << (i - 64));
            else         q.lo |= (1ull << i);
        }
    }
}
inline u128 operator/(u128 a, u128 b) { u128 q, r; udivmod128(a, b, q, r); return q; }
inline u128 operator%(u128 a, u128 b) { u128 q, r; udivmod128(a, b, q, r); return r; }

// C++ toward-zero division / remainder for signed
inline i128 operator/(i128 a, i128 b) {
    bool neg = a.is_neg() != b.is_neg();
    u128 ua = a.is_neg() ? (u128(0) - a.raw) : a.raw;
    u128 ub = b.is_neg() ? (u128(0) - b.raw) : b.raw;
    u128 q = ua / ub;
    return neg ? i128(u128(0) - q) : i128(q);
}
inline i128 operator%(i128 a, i128 b) {
    return a - (a / b) * b; // toward-zero remainder
}

// Software overflow helpers (same contract as GCC/Clang __builtin_*_overflow).
static inline bool rin_mul_overflow128(i128 a, i128 b, i128* r) {
    bool neg = a.is_neg() != b.is_neg();
    u128 ua = a.is_neg() ? (u128(0) - a.raw) : a.raw;
    u128 ub = b.is_neg() ? (u128(0) - b.raw) : b.raw;
    // Domain of this file is magnitudes ≤ ~10^37; both high limbs non-zero ⇒ overflow.
    if (ua.hi && ub.hi) { *r = i128(0); return true; }
    u128 p = ua * ub;
    if (p.hi > 0x7fffffffffffffffull) { *r = i128(0); return true; }
    *r = neg ? i128(u128(0) - p) : i128(p);
    return false;
}
static inline bool rin_add_overflow128(i128 a, i128 b, i128* r) {
    i128 s = a + b;
    bool ov = (a.is_neg() == b.is_neg()) && (s.is_neg() != a.is_neg());
    *r = s;
    return ov;
}
#endif // !__SIZEOF_INT128__


static const double kExact16 = 9007199254740992.0; // 2^53

static Value S16(const std::string& s) { return Value::string(s); }
static Value N16(double n) { return Value::num(n); }
static Value B16(bool b) { return Value::boolean_(b); }
static void put16(const std::shared_ptr<MapData>& m, const char* k, Value v) { m->push_back({S16(k), std::move(v)}); }

[[noreturn]] static void failType16(const std::string& fn, const std::string& msg, int line) {
    throw diagErr(diag::Code::E0004_InvalidType, line, "'" + fn + "': " + msg);
}
[[noreturn]] static void failArg16(const std::string& fn, const std::string& msg, int line) {
    throw diagErr(diag::Code::E0007_InvalidArguments, line, "'" + fn + "': " + msg);
}
[[noreturn]] static void failRun16(const std::string& fn, const std::string& msg, int line) {
    throw diagErr(diag::Code::E0035_RuntimeError, line, "'" + fn + "': " + msg);
}

static double needNum16(const Value& v, const char* fn, const char* what, int line) {
    if (v.type != Value::Type::NUMBER) failType16(fn, std::string("'") + what + "' expects a number but got " + v.typeName(), line);
    return v.number;
}
static std::string needStr16(const Value& v, const char* fn, const char* what, int line) {
    if (v.type != Value::Type::STRING) failType16(fn, std::string("'") + what + "' expects a string but got " + v.typeName(), line);
    return v.str;
}
// عدد صحيح بإشارة، |n| ≤ 2^53
static i64 needI16(const Value& v, const char* fn, const char* what, int line) {
    const double d = needNum16(v, fn, what, line);
    if (!std::isfinite(d) || d != std::floor(d)) failArg16(fn, std::string("'") + what + "' expects an integer but got " + v.toDisplayString(), line);
    if (std::fabs(d) > kExact16) failArg16(fn, std::string("'") + what + "' exceeds 2^53 (not exactly representable)", line);
    return static_cast<i64>(d);
}
static u64 needU16(const Value& v, const char* fn, const char* what, int line) {
    const i64 n = needI16(v, fn, what, line);
    if (n < 0) failArg16(fn, std::string("'") + what + "' must not be negative", line);
    return static_cast<u64>(n);
}
static const Value* get16(const Value& m, const char* key) {
    if (m.type != Value::Type::MAP || !m.map) return nullptr;
    return m.map->findValue(Value::string(key));
}
static bool optBool16(const Value* v, bool def = false) { return v ? v->isTruthy() : def; }
static double optNum16(const Value* v, const char* fn, const char* what, double def, int line) {
    return (v && v->type != Value::Type::NIL) ? needNum16(*v, fn, what, line) : def;
}
static std::string optStr16(const Value* v, const char* fn, const char* what, const std::string& def, int line) {
    return (v && v->type != Value::Type::NIL) ? needStr16(*v, fn, what, line) : def;
}
static const Value* optMap16(const Args& a, size_t i, const char* fn, int line) {
    if (a.size() <= i || a[i].type == Value::Type::NIL) return nullptr;
    if (a[i].type != Value::Type::MAP) failType16(fn, "options must be a map but got " + a[i].typeName(), line);
    return &a[i];
}
static std::vector<double> numList16(const Value& v, const char* fn, const char* what, int line) {
    if (v.type != Value::Type::ARRAY || !v.array) failType16(fn, std::string("'") + what + "' expects an array but got " + v.typeName(), line);
    std::vector<double> out;
    out.reserve(v.array->size());
    for (size_t i = 0; i < v.array->size(); ++i) {
        const Value& e = (*v.array)[i];
        if (e.type != Value::Type::NUMBER) failType16(fn, std::string("'") + what + "[" + std::to_string(i) + "]' expects a number but got " + e.typeName(), line);
        out.push_back(e.number);
    }
    return out;
}
static Value arrOf16(const std::vector<double>& v) {
    auto arr = std::make_shared<ArrayData>();
    for (double d : v) arr->push_back(N16(d));
    return Value::makeArray(arr);
}
// تنسيق رقم كما يعرضه Rin (أقصر تمثيل يعيد نفس القيمة)
static std::string fmt16(double v) {
    if (std::isnan(v)) return "nan";
    if (std::isinf(v)) return v < 0 ? "-inf" : "inf";
    if (v == 0) return std::signbit(v) ? "-0" : "0";
    if (v == std::floor(v) && std::fabs(v) < 1e15) { char b[40]; std::snprintf(b, sizeof b, "%.0f", v); return b; }
    char b[48];
    for (int p = 1; p <= 17; ++p) { std::snprintf(b, sizeof b, "%.*g", p, v); if (std::strtod(b, nullptr) == v) break; }
    return b;
}

// ------------------------------------------------------------------ أدوات الأعداد الصحيحة
static u64 mulmod16(u64 a, u64 b, u64 m) { return static_cast<u64>((static_cast<u128>(a) * b) % m); }
static u64 powmod16(u64 b, u64 e, u64 m) {
    if (m == 1) return 0;
    u64 r = 1; b %= m;
    while (e) { if (e & 1) r = mulmod16(r, b, m); b = mulmod16(b, b, m); e >>= 1; }
    return r;
}
static bool isPrime16(u64 n) {
    if (n < 2) return false;
    static const u64 sp[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    for (u64 p : sp) { if (n == p) return true; if (n % p == 0) return false; }
    u64 d = n - 1; int s = 0;
    while ((d & 1) == 0) { d >>= 1; ++s; }
    for (u64 a : sp) {
        u64 x = powmod16(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool comp = true;
        for (int i = 1; i < s; ++i) { x = mulmod16(x, x, n); if (x == n - 1) { comp = false; break; } }
        if (comp) return false;
    }
    return true;
}
static std::vector<std::pair<u64, int>> factorize16(u64 n) {
    std::vector<std::pair<u64, int>> f;
    for (u64 p = 2; p * p <= n; p += (p == 2 ? 1 : 2)) {
        if (n % p) continue;
        int c = 0; while (n % p == 0) { n /= p; ++c; }
        f.push_back({p, c});
    }
    if (n > 1) f.push_back({n, 1});
    return f;
}
static i128 egcd16(i128 a, i128 b, i128& x, i128& y) {
    i128 x0 = 1, y0 = 0, x1 = 0, y1 = 1;
    while (b != 0) { i128 q = a / b, t = a - q * b; a = b; b = t; t = x0 - q * x1; x0 = x1; x1 = t; t = y0 - q * y1; y0 = y1; y1 = t; }
    x = x0; y = y0;
    if (a < 0) { a = -a; x = -x; y = -y; }
    return a;
}
static std::vector<bool> sieve16(u64 n) {
    std::vector<bool> comp(n + 1, false);
    if (n >= 0) { comp[0] = true; if (n >= 1) comp[1] = true; }
    for (u64 i = 2; i * i <= n; ++i) if (!comp[i]) for (u64 j = i * i; j <= n; j += i) comp[j] = true;
    return comp; // true = غير أولي
}
static std::string toBase16(u64 n, int base, bool upper = false) {
    if (n == 0) return "0";
    const char* dg = upper ? "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" : "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string s; while (n) { s += dg[n % base]; n /= base; }
    std::reverse(s.begin(), s.end()); return s;
}
static u64 isqrt16(u64 n) {
    u64 r = static_cast<u64>(std::sqrt(static_cast<long double>(n)));
    while (r * r > n) --r;
    while ((r + 1) * (r + 1) <= n) ++r;
    return r;
}
static u64 icbrt16(u64 n) {
    u64 r = static_cast<u64>(std::cbrt(static_cast<long double>(n)));
    while (r * r * r > n) --r;
    while ((r + 1) * (r + 1) * (r + 1) <= n) ++r;
    return r;
}
static u64 sigma16(u64 n, int k, int line, const char* fn) {
    long double total = 1;
    for (auto& pe : factorize16(n)) {
        long double term = 0, pw = 1;
        for (int i = 0; i <= pe.second; ++i) { term += (k == 0 ? 1.0L : std::pow(static_cast<long double>(pe.first), static_cast<long double>(k) * i)); pw = pw; }
        total *= term;
    }
    if (total > kExact16) failRun16(fn, "result exceeds 2^53 (not exactly representable)", line);
    return static_cast<u64>(total + 0.5L);
}
static bool checkWidth16(const Value& v, const char* fn, int line, int& w) {
    w = static_cast<int>(needI16(v, fn, "width", line));
    if (w < 1 || w > 53) failArg16(fn, "'width' must be between 1 and 53", line);
    return true;
}
static u64 maskOf16(int w) { return w >= 64 ? ~0ULL : ((1ULL << w) - 1ULL); }

} // namespace extra16
} // namespace rin

namespace rin {
namespace extra16 {

using Fn16 = std::function<Value(Args&, int)>;
static Fn16 unary16(const char* name, double (*f)(double), bool allowNonFinite = true) {
    return [name, f, allowNonFinite](Args& a, int line) -> Value {
        expectArgs(name, a, 1, line);
        const double x = needNum16(a[0], name, "x", line);
        const double r = f(x);
        if (!allowNonFinite && !std::isfinite(r)) failRun16(name, "result is not finite for input " + fmt16(x), line);
        return N16(r);
    };
}
struct Const16 { const char* name; double value; const char* about; };
static const std::vector<Const16>& consts16() {
    static const std::vector<Const16> t = {
        {"PI", 3.14159265358979323846, "pi — ratio of circumference to diameter"},
        {"E", 2.71828182845904523536, "Euler's number"},
        {"TAU", 6.28318530717958647692, "2*pi"},
        {"PHI", 1.61803398874989484820, "golden ratio (1+sqrt5)/2"},
        {"PI_2", 1.57079632679489661923, "pi/2"},
        {"PI_4", 0.78539816339744830962, "pi/4"},
        {"INV_PI", 0.31830988618379067154, "1/pi"},
        {"SQRT2", 1.41421356237309504880, "square root of 2"},
        {"SQRT3", 1.73205080756887729353, "square root of 3"},
        {"SQRT5", 2.23606797749978969641, "square root of 5"},
        {"SILVER", 2.41421356237309504880, "silver ratio 1+sqrt2"},
        {"LN2", 0.69314718055994530942, "natural log of 2"},
        {"LN10", 2.30258509299404568402, "natural log of 10"},
        {"LOG2E", 1.44269504088896340736, "log2(e)"},
        {"LOG10E", 0.43429448190325182765, "log10(e)"},
        {"EULER_GAMMA", 0.57721566490153286061, "Euler-Mascheroni constant"},
        {"GOLDEN_ANGLE", 2.39996322972865332223, "golden angle in radians"},
        {"CATALAN_G", 0.91596559417721901505, "Catalan's constant"},
        {"APERY", 1.20205690315959428540, "Apery's constant zeta(3)"},
        {"INF", HUGE_VAL, "positive infinity"},
        {"NEG_INF", -HUGE_VAL, "negative infinity"},
        {"NAN", NAN, "not-a-number"},
        {"EPSILON", DBL_EPSILON, "machine epsilon (2^-52)"},
        {"MAX_NUMBER", DBL_MAX, "largest finite number"},
        {"MIN_NUMBER", DBL_MIN, "smallest positive normal number"},
        {"MIN_DENORM", 4.9406564584124654e-324, "smallest positive subnormal number"},
        {"MAX_SAFE_INT", 9007199254740991.0, "largest integer exactly representable (2^53-1)"},
        {"MIN_SAFE_INT", -9007199254740991.0, "smallest safe integer"},
    };
    return t;
}

// أرقام عشرية: عدد الخانات العشرية في التمثيل الأقصر
static int decimalsOf16(double v) {
    if (!std::isfinite(v) || v == std::floor(v)) return 0;
    auto d = extra9::decompose9(v);
    return std::max(0, static_cast<int>(d.digits.size()) - d.point);
}
static double cleanTo16(double v, int places) {
    if (!std::isfinite(v)) return v;
    if (places < 0) places = 0;
    if (places > 17) return v;
    char b[400]; std::snprintf(b, sizeof b, "%.*f", places, v);
    double r = std::strtod(b, nullptr);
    return r == 0 ? 0.0 : r;
}
static double truncPlaces16(double v, int p) {
    if (!std::isfinite(v) || v == 0) return v;
    auto d = extra9::decompose9(v);
    long keep = static_cast<long>(d.point) + p;
    if (keep <= 0) return d.neg ? -0.0 : 0.0;
    if (keep >= static_cast<long>(d.digits.size())) return v;
    return extra9::fromDec9(d.digits.substr(0, static_cast<size_t>(keep)), static_cast<long>(d.point) - keep, d.neg);
}
static double snapTo16(double n, double step, double off, int mode /*0 round,1 floor,2 ceil*/) {
    const double q = (n - off) / step;
    double k = mode == 0 ? std::round(q) : mode == 1 ? std::floor(q + 1e-12) : std::ceil(q - 1e-12);
    return cleanTo16(k * step + off, std::max(decimalsOf16(step), decimalsOf16(off)));
}
static double floorMod16(double a, double b) { double r = std::fmod(a, b); if (r != 0 && ((r < 0) != (b < 0))) r += b; return r; }

} // namespace extra16

void Interpreter::registerNumPlusCore() {
    using namespace extra16;

    // ---- ثوابت: متغيّرات عامة جاهزة (PI/E/TAU/PHI موجودة أصلاً فلا تُمسّ)
    for (const auto& c : consts16()) {
        const std::string nm = c.name;
        if (nm == "PI" || nm == "E" || nm == "TAU" || nm == "PHI") continue;
        globals->define(nm, N16(c.value));
    }
    // numberConst(name) -> رقم (بلا حساسية لحالة الأحرف)
    natives["numberConst"] = [](Args& a, int line) -> Value {
        expectArgs("numberConst", a, 1, line);
        std::string k = needStr16(a[0], "numberConst", "name", line);
        std::string up; for (char ch : k) up += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        for (const auto& c : consts16()) if (up == c.name) return N16(c.value);
        failArg16("numberConst", "unknown constant '" + k + "' (see numberConsts())", line);
    };
    // numberConsts([detail]) -> {NAME: value} أو مصفوفة {name,value,about} مع detail=true
    natives["numberConsts"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberConsts", a, 0, 1, line);
        const bool detail = a.size() == 1 && a[0].isTruthy();
        if (detail) {
            auto arr = std::make_shared<ArrayData>();
            for (const auto& c : consts16()) {
                auto m = std::make_shared<MapData>();
                put16(m, "name", S16(c.name)); put16(m, "value", N16(c.value)); put16(m, "about", S16(c.about));
                arr->push_back(Value::makeMap(m));
            }
            return Value::makeArray(arr);
        }
        auto m = std::make_shared<MapData>();
        for (const auto& c : consts16()) put16(m, c.name, N16(c.value));
        return Value::makeMap(m);
    };

    // ---- فحوص (لا ترمي أبداً: غير الرقم ← false)
    natives["numberIsInt"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsInt", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && std::isfinite(a[0].number) && a[0].number == std::floor(a[0].number));
    };
    natives["numberIsSafeInt"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsSafeInt", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && std::isfinite(a[0].number) && a[0].number == std::floor(a[0].number) && std::fabs(a[0].number) <= 9007199254740991.0);
    };
    natives["numberIsFinite"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsFinite", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && std::isfinite(a[0].number));
    };
    natives["numberIsNaN"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsNaN", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && std::isnan(a[0].number));
    };
    natives["numberIsInfinite"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsInfinite", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && std::isinf(a[0].number));
    };
    natives["numberIsEven"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsEven", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || !std::isfinite(a[0].number) || a[0].number != std::floor(a[0].number)) return B16(false);
        return B16(std::fmod(a[0].number, 2.0) == 0.0);
    };
    natives["numberIsOdd"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsOdd", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || !std::isfinite(a[0].number) || a[0].number != std::floor(a[0].number)) return B16(false);
        return B16(std::fabs(std::fmod(a[0].number, 2.0)) == 1.0);
    };
    natives["numberIsPositive"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsPositive", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && a[0].number > 0);
    };
    natives["numberIsNegative"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsNegative", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && a[0].number < 0);
    };
    natives["numberIsZero"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsZero", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && a[0].number == 0);
    };
    natives["numberIsNegZero"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsNegZero", a, 1, line);
        return B16(a[0].type == Value::Type::NUMBER && a[0].number == 0 && std::signbit(a[0].number));
    };
    // numberSignOf(n) -> "positive" | "negative" | "zero" | "negzero" | "nan"
    natives["numberSignOf"] = [](Args& a, int line) -> Value {
        expectArgs("numberSignOf", a, 1, line);
        const double x = needNum16(a[0], "numberSignOf", "n", line);
        if (std::isnan(x)) return S16("nan");
        if (x == 0) return S16(std::signbit(x) ? "negzero" : "zero");
        return S16(x > 0 ? "positive" : "negative");
    };
    // numberCompare(a, b[, eps]) -> -1 | 0 | 1 (eps: تسامح مطلق؛ NaN يُرمى)
    natives["numberCompare"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberCompare", a, 2, 3, line);
        const double x = needNum16(a[0], "numberCompare", "a", line), y = needNum16(a[1], "numberCompare", "b", line);
        const double eps = a.size() == 3 ? needNum16(a[2], "numberCompare", "eps", line) : 0.0;
        if (std::isnan(x) || std::isnan(y)) failArg16("numberCompare", "cannot compare NaN", line);
        if (std::fabs(x - y) <= eps) return N16(0);
        return N16(x < y ? -1 : (x > y ? 1 : 0));
    };
    // numberToInt(x[, mode="trunc"]) -> عدد صحيح؛ mode: trunc|floor|ceil|round|exact
    natives["numberToInt"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberToInt", a, 1, 2, line);
        const double x = needNum16(a[0], "numberToInt", "x", line);
        const std::string mode = a.size() == 2 ? needStr16(a[1], "numberToInt", "mode", line) : "trunc";
        if (!std::isfinite(x)) failArg16("numberToInt", "cannot convert " + fmt16(x) + " to an integer", line);
        if (mode == "trunc") return N16(std::trunc(x));
        if (mode == "floor") return N16(std::floor(x));
        if (mode == "ceil") return N16(std::ceil(x));
        if (mode == "round") return N16(std::round(x));
        if (mode == "exact") { if (x != std::floor(x)) failArg16("numberToInt", fmt16(x) + " is not an integer", line); return N16(x); }
        failArg16("numberToInt", "'mode' must be trunc|floor|ceil|round|exact", line);
    };

    // ---- حساب مساعد
    natives["numberTrunc"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberTrunc", a, 1, 2, line);
        const double x = needNum16(a[0], "numberTrunc", "n", line);
        const int p = a.size() == 2 ? static_cast<int>(needI16(a[1], "numberTrunc", "places", line)) : 0;
        if (p < -300 || p > 300) failArg16("numberTrunc", "'places' must be between -300 and 300", line);
        if (p >= 0) return N16(truncPlaces16(x, p));
        const double s = std::pow(10.0, -p);
        return N16(std::trunc(x / s) * s);
    };
    natives["numberFrac"] = [](Args& a, int line) -> Value {
        expectArgs("numberFrac", a, 1, line);
        const double x = needNum16(a[0], "numberFrac", "n", line);
        if (!std::isfinite(x)) return N16(NAN);
        const double ip = std::trunc(x);
        return N16(cleanTo16(x - ip, decimalsOf16(x)));
    };
    natives["numberSnap"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberSnap", a, 2, 3, line);
        const double n = needNum16(a[0], "numberSnap", "n", line), st = needNum16(a[1], "numberSnap", "step", line);
        const double off = a.size() == 3 ? needNum16(a[2], "numberSnap", "offset", line) : 0.0;
        if (st <= 0 || !std::isfinite(st)) failArg16("numberSnap", "'step' must be a positive finite number", line);
        return N16(snapTo16(n, st, off, 0));
    };
    natives["numberFloorTo"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberFloorTo", a, 2, 3, line);
        const double n = needNum16(a[0], "numberFloorTo", "n", line), st = needNum16(a[1], "numberFloorTo", "step", line);
        const double off = a.size() == 3 ? needNum16(a[2], "numberFloorTo", "offset", line) : 0.0;
        if (st <= 0 || !std::isfinite(st)) failArg16("numberFloorTo", "'step' must be a positive finite number", line);
        return N16(snapTo16(n, st, off, 1));
    };
    natives["numberCeilTo"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberCeilTo", a, 2, 3, line);
        const double n = needNum16(a[0], "numberCeilTo", "n", line), st = needNum16(a[1], "numberCeilTo", "step", line);
        const double off = a.size() == 3 ? needNum16(a[2], "numberCeilTo", "offset", line) : 0.0;
        if (st <= 0 || !std::isfinite(st)) failArg16("numberCeilTo", "'step' must be a positive finite number", line);
        return N16(snapTo16(n, st, off, 2));
    };
    // numberInRange(n, lo, hi[, mode="[]"]) — الأقواس: [ مغلق ، ( مفتوح
    natives["numberInRange"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberInRange", a, 3, 4, line);
        const double n = needNum16(a[0], "numberInRange", "n", line), lo = needNum16(a[1], "numberInRange", "lo", line), hi = needNum16(a[2], "numberInRange", "hi", line);
        const std::string m = a.size() == 4 ? needStr16(a[3], "numberInRange", "mode", line) : "[]";
        if (m != "[]" && m != "[)" && m != "(]" && m != "()") failArg16("numberInRange", "'mode' must be one of [] [) (] ()", line);
        const bool okLo = m[0] == '[' ? n >= lo : n > lo, okHi = m[1] == ']' ? n <= hi : n < hi;
        return B16(okLo && okHi);
    };
    natives["numberInvLerp"] = [](Args& a, int line) -> Value {
        expectArgs("numberInvLerp", a, 3, line);
        const double x = needNum16(a[0], "numberInvLerp", "a", line), y = needNum16(a[1], "numberInvLerp", "b", line), v = needNum16(a[2], "numberInvLerp", "value", line);
        if (x == y) failArg16("numberInvLerp", "'a' and 'b' must differ", line);
        return N16((v - x) / (y - x));
    };
    natives["numberSmoothstep"] = [](Args& a, int line) -> Value {
        expectArgs("numberSmoothstep", a, 3, line);
        const double e0 = needNum16(a[0], "numberSmoothstep", "edge0", line), e1 = needNum16(a[1], "numberSmoothstep", "edge1", line), x = needNum16(a[2], "numberSmoothstep", "x", line);
        if (e0 == e1) failArg16("numberSmoothstep", "edges must differ", line);
        double t = std::min(1.0, std::max(0.0, (x - e0) / (e1 - e0)));
        return N16(t * t * (3 - 2 * t));
    };
    natives["numberSmootherstep"] = [](Args& a, int line) -> Value {
        expectArgs("numberSmootherstep", a, 3, line);
        const double e0 = needNum16(a[0], "numberSmootherstep", "edge0", line), e1 = needNum16(a[1], "numberSmootherstep", "edge1", line), x = needNum16(a[2], "numberSmootherstep", "x", line);
        if (e0 == e1) failArg16("numberSmootherstep", "edges must differ", line);
        double t = std::min(1.0, std::max(0.0, (x - e0) / (e1 - e0)));
        return N16(t * t * t * (t * (t * 6 - 15) + 10));
    };
    // numberRoot(n, k) — الجذر النوني (k صحيح ≠ 0؛ الجذر الفردي يقبل السالب)
    natives["numberRoot"] = [](Args& a, int line) -> Value {
        expectArgs("numberRoot", a, 2, line);
        const double n = needNum16(a[0], "numberRoot", "n", line);
        const i64 k = needI16(a[1], "numberRoot", "k", line);
        if (k == 0) failArg16("numberRoot", "'k' must not be zero", line);
        if (n < 0 && (k % 2 == 0)) failArg16("numberRoot", "even root of a negative number", line);
        double r = n < 0 ? -std::pow(-n, 1.0 / static_cast<double>(k)) : std::pow(n, 1.0 / static_cast<double>(k));
        const double rr = std::round(r);
        if (std::fabs(r - rr) < 1e-9 * std::max(1.0, std::fabs(rr)) && std::pow(rr, static_cast<double>(k)) == n) r = rr; // جذر تام ← قيمة تامة
        return N16(r);
    };
    natives["numberLog"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberLog", a, 1, 2, line);
        const double n = needNum16(a[0], "numberLog", "n", line);
        const double b = a.size() == 2 ? needNum16(a[1], "numberLog", "base", line) : 2.718281828459045;
        if (n <= 0) failArg16("numberLog", "'n' must be positive", line);
        if (b <= 0 || b == 1) failArg16("numberLog", "'base' must be positive and not 1", line);
        double r = std::log(n) / std::log(b);
        const double rr = std::round(r);
        if (std::fabs(r - rr) < 1e-12 && std::pow(b, rr) == n) r = rr;
        return N16(r);
    };
    natives["numberHypot"] = [](Args& a, int line) -> Value {
        if (a.empty()) failArg16("numberHypot", "expects at least one number", line);
        std::vector<double> v;
        if (a.size() == 1 && a[0].type == Value::Type::ARRAY) v = numList16(a[0], "numberHypot", "values", line);
        else for (auto& x : a) v.push_back(needNum16(x, "numberHypot", "value", line));
        double mx = 0; for (double d : v) mx = std::max(mx, std::fabs(d));
        if (mx == 0 || !std::isfinite(mx)) return N16(mx);
        long double s = 0; for (double d : v) { long double t = d / mx; s += t * t; }
        return N16(mx * static_cast<double>(std::sqrt(s)));
    };
    // numberMod(a, b) — باقٍ بإشارة المقسوم عليه (floor-mod)؛ numberIntDiv — قسمة صحيحة بالأرض
    natives["numberMod"] = [](Args& a, int line) -> Value {
        expectArgs("numberMod", a, 2, line);
        const double x = needNum16(a[0], "numberMod", "a", line), y = needNum16(a[1], "numberMod", "b", line);
        if (y == 0) failArg16("numberMod", "division by zero", line);
        return N16(cleanTo16(floorMod16(x, y), std::max(decimalsOf16(x), decimalsOf16(y))));
    };
    natives["numberIntDiv"] = [](Args& a, int line) -> Value {
        expectArgs("numberIntDiv", a, 2, line);
        const double x = needNum16(a[0], "numberIntDiv", "a", line), y = needNum16(a[1], "numberIntDiv", "b", line);
        if (y == 0) failArg16("numberIntDiv", "division by zero", line);
        return N16(std::floor(x / y));
    };
    natives["numberDivmod"] = [](Args& a, int line) -> Value {
        expectArgs("numberDivmod", a, 2, line);
        const double x = needNum16(a[0], "numberDivmod", "a", line), y = needNum16(a[1], "numberDivmod", "b", line);
        if (y == 0) failArg16("numberDivmod", "division by zero", line);
        const double r = cleanTo16(floorMod16(x, y), std::max(decimalsOf16(x), decimalsOf16(y)));
        auto arr = std::make_shared<ArrayData>();
        arr->push_back(N16(std::round((x - r) / y))); arr->push_back(N16(r));
        return Value::makeArray(arr);
    };
    natives["numberAbsDiff"] = [](Args& a, int line) -> Value {
        expectArgs("numberAbsDiff", a, 2, line);
        const double x = needNum16(a[0], "numberAbsDiff", "a", line), y = needNum16(a[1], "numberAbsDiff", "b", line);
        return N16(cleanTo16(std::fabs(x - y), std::max(decimalsOf16(x), decimalsOf16(y))));
    };
    natives["numberCopySign"] = [](Args& a, int line) -> Value {
        expectArgs("numberCopySign", a, 2, line);
        return N16(std::copysign(needNum16(a[0], "numberCopySign", "magnitude", line), needNum16(a[1], "numberCopySign", "sign", line)));
    };
    natives["numberRadians"] = unary16("numberRadians", [](double x) { return x * 3.14159265358979323846 / 180.0; });
    natives["numberDegrees"] = unary16("numberDegrees", [](double x) { return x * 180.0 / 3.14159265358979323846; });
    natives["numberSinh"] = unary16("numberSinh", [](double x) { return std::sinh(x); });
    natives["numberCosh"] = unary16("numberCosh", [](double x) { return std::cosh(x); });
    natives["numberTanh"] = unary16("numberTanh", [](double x) { return std::tanh(x); });
    natives["numberAsinh"] = unary16("numberAsinh", [](double x) { return std::asinh(x); });
    natives["numberAcosh"] = unary16("numberAcosh", [](double x) { return std::acosh(x); }, false);
    natives["numberAtanh"] = unary16("numberAtanh", [](double x) { return std::atanh(x); }, false);
    natives["numberGamma"] = unary16("numberGamma", [](double x) { return std::tgamma(x); }, false);
    natives["numberLogGamma"] = unary16("numberLogGamma", [](double x) { return std::lgamma(x); }, false);
    natives["numberErf"] = unary16("numberErf", [](double x) { return std::erf(x); });
    natives["numberErfc"] = unary16("numberErfc", [](double x) { return std::erfc(x); });
    natives["numberSigmoid"] = unary16("numberSigmoid", [](double x) { return 1.0 / (1.0 + std::exp(-x)); });
    natives["numberExpm1"] = unary16("numberExpm1", [](double x) { return std::expm1(x); });
    natives["numberLog1p"] = unary16("numberLog1p", [](double x) { return std::log1p(x); }, false);
}

void Interpreter::registerNumPlusTheory() {
    using namespace extra16;

    natives["numberModPow"] = [](Args& a, int line) -> Value {
        expectArgs("numberModPow", a, 3, line);
        const i64 b = needI16(a[0], "numberModPow", "base", line);
        const i64 e = needI16(a[1], "numberModPow", "exp", line);
        const i64 m = needI16(a[2], "numberModPow", "mod", line);
        if (m < 1) failArg16("numberModPow", "'mod' must be at least 1", line);
        if (e < 0) failArg16("numberModPow", "'exp' must not be negative (use numberModInv first)", line);
        const i128 bb = ((static_cast<i128>(b) % m) + m) % m;
        return N16(static_cast<double>(powmod16(static_cast<u64>(bb), static_cast<u64>(e), static_cast<u64>(m))));
    };
    // numberModInv(a, m) -> المقلوب بالقياس m أو nil إن لم يوجد
    natives["numberModInv"] = [](Args& a, int line) -> Value {
        expectArgs("numberModInv", a, 2, line);
        const i64 x = needI16(a[0], "numberModInv", "a", line), m = needI16(a[1], "numberModInv", "m", line);
        if (m < 2) failArg16("numberModInv", "'m' must be at least 2", line);
        i128 s, t; const i128 g = egcd16(((static_cast<i128>(x) % m) + m) % m, m, s, t);
        if (g != 1) return Value::nil();
        return N16(static_cast<double>(((s % m) + m) % m));
    };
    // numberExtGcd(a, b) -> {g, x, y}: a*x + b*y = g
    natives["numberExtGcd"] = [](Args& a, int line) -> Value {
        expectArgs("numberExtGcd", a, 2, line);
        const i64 x = needI16(a[0], "numberExtGcd", "a", line), y = needI16(a[1], "numberExtGcd", "b", line);
        i128 s, t; const i128 g = egcd16(x, y, s, t);
        auto m = std::make_shared<MapData>();
        put16(m, "g", N16(static_cast<double>(g))); put16(m, "x", N16(static_cast<double>(s))); put16(m, "y", N16(static_cast<double>(t)));
        return Value::makeMap(m);
    };
    // numberCrt(remainders, moduli) -> {value, modulus} أو nil إن لم يوجد حل
    natives["numberCrt"] = [](Args& a, int line) -> Value {
        expectArgs("numberCrt", a, 2, line);
        auto rs = numList16(a[0], "numberCrt", "remainders", line), ms = numList16(a[1], "numberCrt", "moduli", line);
        if (rs.size() != ms.size() || rs.empty()) failArg16("numberCrt", "remainders and moduli must be non-empty and of equal length", line);
        i128 r = 0, M = 1;
        for (size_t i = 0; i < rs.size(); ++i) {
            Value rv = N16(rs[i]), mv = N16(ms[i]);
            const i64 ri = needI16(rv, "numberCrt", "remainder", line), mi = needI16(mv, "numberCrt", "modulus", line);
            if (mi < 1) failArg16("numberCrt", "moduli must be positive", line);
            const i128 r2 = ((static_cast<i128>(ri) % mi) + mi) % mi;
            i128 s, t; const i128 g = egcd16(M, mi, s, t);
            if ((r2 - r) % g != 0) return Value::nil();
            const i128 mg = mi / g;
            i128 k = (((r2 - r) / g) % mg * (((s % mg) + mg) % mg)) % mg; if (k < 0) k += mg;
            const i128 L = M / g * mi;
            if (L > static_cast<i128>(kExact16)) failRun16("numberCrt", "combined modulus exceeds 2^53", line);
            r = ((r + M * k) % L + L) % L; M = L;
        }
        auto m = std::make_shared<MapData>();
        put16(m, "value", N16(static_cast<double>(r))); put16(m, "modulus", N16(static_cast<double>(M)));
        return Value::makeMap(m);
    };
    natives["numberTotient"] = [](Args& a, int line) -> Value {
        expectArgs("numberTotient", a, 1, line);
        const u64 n = needU16(a[0], "numberTotient", "n", line);
        if (n < 1) failArg16("numberTotient", "'n' must be at least 1", line);
        u64 r = n; for (auto& pe : factorize16(n)) r = r / pe.first * (pe.first - 1);
        return N16(static_cast<double>(r));
    };
    natives["numberMobius"] = [](Args& a, int line) -> Value {
        expectArgs("numberMobius", a, 1, line);
        const u64 n = needU16(a[0], "numberMobius", "n", line);
        if (n < 1) failArg16("numberMobius", "'n' must be at least 1", line);
        int r = 1; for (auto& pe : factorize16(n)) { if (pe.second > 1) return N16(0); r = -r; }
        return N16(r);
    };
    // numberSigma(n[, k=1]) — مجموع قوى القواسم (k=0 عدد القواسم، k=1 مجموعها)
    natives["numberSigma"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberSigma", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberSigma", "n", line);
        const int k = a.size() == 2 ? static_cast<int>(needI16(a[1], "numberSigma", "k", line)) : 1;
        if (n < 1) failArg16("numberSigma", "'n' must be at least 1", line);
        if (k < 0 || k > 3) failArg16("numberSigma", "'k' must be between 0 and 3", line);
        return N16(static_cast<double>(sigma16(n, k, line, "numberSigma")));
    };
    natives["numberClassify"] = [](Args& a, int line) -> Value {
        expectArgs("numberClassify", a, 1, line);
        const u64 n = needU16(a[0], "numberClassify", "n", line);
        if (n < 1) failArg16("numberClassify", "'n' must be at least 1", line);
        const u64 s = sigma16(n, 1, line, "numberClassify") - n; // مجموع القواسم الفعلية
        return S16(s == n ? "perfect" : (s > n ? "abundant" : "deficient"));
    };
    natives["numberIsPerfect"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsPerfect", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 2 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        const u64 n = static_cast<u64>(a[0].number);
        return B16(sigma16(n, 1, line, "numberIsPerfect") == 2 * n);
    };
    natives["numberPrimesUpTo"] = [](Args& a, int line) -> Value {
        expectArgs("numberPrimesUpTo", a, 1, line);
        const u64 n = needU16(a[0], "numberPrimesUpTo", "n", line);
        if (n > 10000000ULL) failArg16("numberPrimesUpTo", "'n' must be at most 10,000,000", line);
        auto arr = std::make_shared<ArrayData>();
        if (n >= 2) { auto c = sieve16(n); for (u64 i = 2; i <= n; ++i) if (!c[i]) arr->push_back(N16(static_cast<double>(i))); }
        return Value::makeArray(arr);
    };
    natives["numberPrimesBetween"] = [](Args& a, int line) -> Value {
        expectArgs("numberPrimesBetween", a, 2, line);
        const u64 lo = needU16(a[0], "numberPrimesBetween", "lo", line), hi = needU16(a[1], "numberPrimesBetween", "hi", line);
        if (hi < lo) failArg16("numberPrimesBetween", "'hi' must not be less than 'lo'", line);
        if (hi - lo > 2000000ULL) failArg16("numberPrimesBetween", "range wider than 2,000,000", line);
        auto arr = std::make_shared<ArrayData>();
        for (u64 i = std::max<u64>(lo, 2); i <= hi; ++i) if (isPrime16(i)) arr->push_back(N16(static_cast<double>(i)));
        return Value::makeArray(arr);
    };
    natives["numberPrimeCount"] = [](Args& a, int line) -> Value {
        expectArgs("numberPrimeCount", a, 1, line);
        const u64 n = needU16(a[0], "numberPrimeCount", "n", line);
        if (n > 100000000ULL) failArg16("numberPrimeCount", "'n' must be at most 100,000,000", line);
        if (n < 2) return N16(0);
        auto c = sieve16(n); u64 k = 0; for (u64 i = 2; i <= n; ++i) if (!c[i]) ++k;
        return N16(static_cast<double>(k));
    };
    natives["numberNextPrime"] = [](Args& a, int line) -> Value {
        expectArgs("numberNextPrime", a, 1, line);
        const i64 n = needI16(a[0], "numberNextPrime", "n", line);
        u64 x = n < 2 ? 2 : static_cast<u64>(n) + 1;
        while (!isPrime16(x)) { ++x; if (x > static_cast<u64>(kExact16)) failRun16("numberNextPrime", "result exceeds 2^53", line); }
        return N16(static_cast<double>(x));
    };
    natives["numberPrevPrime"] = [](Args& a, int line) -> Value {
        expectArgs("numberPrevPrime", a, 1, line);
        const i64 n = needI16(a[0], "numberPrevPrime", "n", line);
        if (n <= 2) return Value::nil();
        u64 x = static_cast<u64>(n) - 1;
        while (x >= 2 && !isPrime16(x)) --x;
        return x < 2 ? Value::nil() : N16(static_cast<double>(x));
    };
    natives["numberNthPrime"] = [](Args& a, int line) -> Value {
        expectArgs("numberNthPrime", a, 1, line);
        const u64 k = needU16(a[0], "numberNthPrime", "k", line);
        if (k < 1) failArg16("numberNthPrime", "'k' must be at least 1", line);
        if (k > 5000000ULL) failArg16("numberNthPrime", "'k' must be at most 5,000,000", line);
        const double kd = static_cast<double>(k);
        const u64 bound = k < 6 ? 15 : static_cast<u64>(kd * (std::log(kd) + std::log(std::log(kd)))) + 10;
        auto c = sieve16(bound); u64 cnt = 0;
        for (u64 i = 2; i <= bound; ++i) if (!c[i] && ++cnt == k) return N16(static_cast<double>(i));
        failRun16("numberNthPrime", "internal bound too small", line);
    };
    natives["numberIsSquare"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsSquare", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 0 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        const u64 n = static_cast<u64>(a[0].number); const u64 r = isqrt16(n); return B16(r * r == n);
    };
    natives["numberIsCube"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsCube", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || !std::isfinite(a[0].number) || a[0].number != std::floor(a[0].number) || std::fabs(a[0].number) > kExact16) return B16(false);
        const u64 n = static_cast<u64>(std::fabs(a[0].number)); const u64 r = icbrt16(n); return B16(r * r * r == n);
    };
    natives["numberIsPowerOf"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsPowerOf", a, 2, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 1 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        const u64 b = needU16(a[1], "numberIsPowerOf", "base", line);
        if (b < 2) failArg16("numberIsPowerOf", "'base' must be at least 2", line);
        u64 n = static_cast<u64>(a[0].number);
        while (n % b == 0) n /= b;
        return B16(n == 1);
    };
    natives["numberIsPalindrome"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberIsPalindrome", a, 1, 2, line);
        const int base = a.size() == 2 ? static_cast<int>(needI16(a[1], "numberIsPalindrome", "base", line)) : 10;
        if (base < 2 || base > 36) failArg16("numberIsPalindrome", "'base' must be between 2 and 36", line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 0 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        std::string s = toBase16(static_cast<u64>(a[0].number), base), r = s; std::reverse(r.begin(), r.end());
        return B16(s == r);
    };
    natives["numberIsArmstrong"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsArmstrong", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 0 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        const u64 n = static_cast<u64>(a[0].number); const std::string s = std::to_string(n);
        long double t = 0; for (char c : s) t += std::pow(static_cast<long double>(c - '0'), static_cast<long double>(s.size()));
        return B16(t == static_cast<long double>(n));
    };
    natives["numberDigitSum"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberDigitSum", a, 1, 2, line);
        const u64 n = static_cast<u64>(std::llabs(needI16(a[0], "numberDigitSum", "n", line)));
        const int base = a.size() == 2 ? static_cast<int>(needI16(a[1], "numberDigitSum", "base", line)) : 10;
        if (base < 2 || base > 36) failArg16("numberDigitSum", "'base' must be between 2 and 36", line);
        u64 x = n, s = 0; while (x) { s += x % base; x /= base; }
        return N16(static_cast<double>(s));
    };
    natives["numberDigitalRoot"] = [](Args& a, int line) -> Value {
        expectArgs("numberDigitalRoot", a, 1, line);
        const u64 n = needU16(a[0], "numberDigitalRoot", "n", line);
        return N16(n == 0 ? 0 : static_cast<double>(1 + (n - 1) % 9));
    };
    natives["numberReverse"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberReverse", a, 1, 2, line);
        const i64 n = needI16(a[0], "numberReverse", "n", line);
        const int base = a.size() == 2 ? static_cast<int>(needI16(a[1], "numberReverse", "base", line)) : 10;
        if (base < 2 || base > 36) failArg16("numberReverse", "'base' must be between 2 and 36", line);
        u64 x = static_cast<u64>(std::llabs(n)), r = 0;
        while (x) { if (r > static_cast<u64>(kExact16) / base) failRun16("numberReverse", "result exceeds 2^53", line); r = r * base + x % base; x /= base; }
        if (r > static_cast<u64>(kExact16)) failRun16("numberReverse", "result exceeds 2^53", line);
        return N16(n < 0 ? -static_cast<double>(r) : static_cast<double>(r));
    };
    natives["numberIsqrt"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsqrt", a, 1, line);
        return N16(static_cast<double>(isqrt16(needU16(a[0], "numberIsqrt", "n", line))));
    };
    natives["numberIcbrt"] = [](Args& a, int line) -> Value {
        expectArgs("numberIcbrt", a, 1, line);
        const i64 n = needI16(a[0], "numberIcbrt", "n", line);
        const double r = static_cast<double>(icbrt16(static_cast<u64>(std::llabs(n))));
        return N16(n < 0 ? -r : r);
    };

    // ---- التوافقيات والمتتاليات
    natives["numberFactorial"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberFactorial", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberFactorial", "n", line);
        const bool exact = a.size() == 2 && a[1].isTruthy();
        if (n > 170) failArg16("numberFactorial", "'n' must be at most 170 (result exceeds the largest double)", line);
        if (exact && n > 18) failArg16("numberFactorial", "exact result only up to 18! (use big_fact from the bigint library)", line);
        long double r = 1; for (u64 i = 2; i <= n; ++i) r *= static_cast<long double>(i);
        return N16(static_cast<double>(r));
    };
    natives["numberDoubleFactorial"] = [](Args& a, int line) -> Value {
        expectArgs("numberDoubleFactorial", a, 1, line);
        const u64 n = needU16(a[0], "numberDoubleFactorial", "n", line);
        if (n > 300) failArg16("numberDoubleFactorial", "'n' must be at most 300", line);
        long double r = 1; for (i64 i = static_cast<i64>(n); i > 1; i -= 2) r *= static_cast<long double>(i);
        return N16(static_cast<double>(r));
    };
    // numberBinomial(n, k[, approx]) — دقيق حتى 2^53 وإلا خطأ (approx=true يعطي تقريباً)
    natives["numberBinomial"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberBinomial", a, 2, 3, line);
        const u64 n = needU16(a[0], "numberBinomial", "n", line);
        i64 kk = needI16(a[1], "numberBinomial", "k", line);
        const bool approx = a.size() == 3 && a[2].isTruthy();
        if (kk < 0 || static_cast<u64>(kk) > n) return N16(0);
        u64 k = std::min<u64>(static_cast<u64>(kk), n - static_cast<u64>(kk));
        i128 r = 1; bool over = false;
        for (u64 i = 1; i <= k; ++i) {
            r = r * static_cast<i128>(n - k + i) / static_cast<i128>(i);
            if (r > static_cast<i128>(kExact16)) { over = true; break; }
        }
        if (!over) return N16(static_cast<double>(r));
        if (!approx) failRun16("numberBinomial", "result exceeds 2^53 (pass true as third argument for an approximation)", line);
        return N16(std::round(std::exp(std::lgamma(static_cast<double>(n) + 1) - std::lgamma(static_cast<double>(k) + 1) - std::lgamma(static_cast<double>(n - k) + 1))));
    };
    natives["numberPermutations"] = [](Args& a, int line) -> Value {
        expectArgs("numberPermutations", a, 2, line);
        const u64 n = needU16(a[0], "numberPermutations", "n", line);
        const i64 k = needI16(a[1], "numberPermutations", "k", line);
        if (k < 0 || static_cast<u64>(k) > n) return N16(0);
        i128 r = 1;
        for (u64 i = 0; i < static_cast<u64>(k); ++i) { r *= static_cast<i128>(n - i); if (r > static_cast<i128>(kExact16)) failRun16("numberPermutations", "result exceeds 2^53", line); }
        return N16(static_cast<double>(r));
    };
    natives["numberDerangements"] = [](Args& a, int line) -> Value {
        expectArgs("numberDerangements", a, 1, line);
        const u64 n = needU16(a[0], "numberDerangements", "n", line);
        if (n > 18) failArg16("numberDerangements", "'n' must be at most 18 (larger results exceed 2^53)", line);
        i128 d0 = 1, d1 = 0; if (n == 0) return N16(1); if (n == 1) return N16(0);
        for (u64 i = 2; i <= n; ++i) { i128 d = static_cast<i128>(i - 1) * (d0 + d1); d0 = d1; d1 = d; }
        return N16(static_cast<double>(d1));
    };
    natives["numberFib"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberFib", a, 1, 2, line);
        i64 n = needI16(a[0], "numberFib", "n", line);
        const bool approx = a.size() == 2 && a[1].isTruthy();
        const bool neg = n < 0; if (neg) n = -n;
        if (n > 1476 || (n > 78 && !approx)) failArg16("numberFib", n > 1476 ? "'n' must be at most 1476" : "exact result only up to F(78) (pass true for an approximation, or use big_fib)", line);
        long double x = 0, y = 1; for (i64 i = 0; i < n; ++i) { long double t = x + y; x = y; y = t; }
        double r = static_cast<double>(x);
        if (neg && n % 2 == 0 && n != 0) r = -r;
        return N16(r);
    };
    natives["numberLucas"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberLucas", a, 1, 2, line);
        const i64 n = needI16(a[0], "numberLucas", "n", line);
        const bool approx = a.size() == 2 && a[1].isTruthy();
        if (n < 0) failArg16("numberLucas", "'n' must not be negative", line);
        if (n > 1475 || (n > 76 && !approx)) failArg16("numberLucas", n > 1475 ? "'n' must be at most 1475" : "exact result only up to L(76) (pass true for an approximation)", line);
        long double x = 2, y = 1; for (i64 i = 0; i < n; ++i) { long double t = x + y; x = y; y = t; }
        return N16(static_cast<double>(x));
    };
    natives["numberCatalan"] = [](Args& a, int line) -> Value {
        expectArgs("numberCatalan", a, 1, line);
        const u64 n = needU16(a[0], "numberCatalan", "n", line);
        if (n > 30) failArg16("numberCatalan", "'n' must be at most 30 (larger results exceed 2^53)", line);
        i128 c = 1; for (u64 i = 0; i < n; ++i) c = c * 2 * static_cast<i128>(2 * i + 1) / static_cast<i128>(i + 2);
        return N16(static_cast<double>(c));
    };
    natives["numberPartitions"] = [](Args& a, int line) -> Value {
        expectArgs("numberPartitions", a, 1, line);
        const u64 n = needU16(a[0], "numberPartitions", "n", line);
        if (n > 290) failArg16("numberPartitions", "'n' must be at most 290 (larger results exceed 2^53)", line);
        std::vector<i128> p(n + 1, 0); p[0] = 1;
        for (u64 i = 1; i <= n; ++i) for (i64 k = 1;; ++k) {
            const i64 g1 = k * (3 * k - 1) / 2, g2 = k * (3 * k + 1) / 2;
            if (g1 > static_cast<i64>(i)) break;
            const i128 s = (k % 2) ? 1 : -1;
            p[i] += s * p[i - g1]; if (g2 <= static_cast<i64>(i)) p[i] += s * p[i - g2];
        }
        return N16(static_cast<double>(p[n]));
    };
    natives["numberTriangular"] = [](Args& a, int line) -> Value {
        expectArgs("numberTriangular", a, 1, line);
        const u64 n = needU16(a[0], "numberTriangular", "n", line);
        if (n > 134217727ULL) failArg16("numberTriangular", "'n' must be at most 134,217,727", line);
        return N16(static_cast<double>(n) * static_cast<double>(n + 1) / 2.0);
    };
    natives["numberIsTriangular"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsTriangular", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 0 || a[0].number != std::floor(a[0].number) || a[0].number > 1e15) return B16(false);
        const u64 s = 8 * static_cast<u64>(a[0].number) + 1, r = isqrt16(s); return B16(r * r == s);
    };
    // numberPolygonal(sides, n) — العدد المضلّعي: مثلثي 3، مربّع 4، مخمّس 5 ...
    natives["numberPolygonal"] = [](Args& a, int line) -> Value {
        expectArgs("numberPolygonal", a, 2, line);
        const i64 s = needI16(a[0], "numberPolygonal", "sides", line); const u64 n = needU16(a[1], "numberPolygonal", "n", line);
        if (s < 3) failArg16("numberPolygonal", "'sides' must be at least 3", line);
        const long double v = (static_cast<long double>(s - 2) * n * n - static_cast<long double>(s - 4) * n) / 2.0L;
        if (v > kExact16) failRun16("numberPolygonal", "result exceeds 2^53", line);
        return N16(static_cast<double>(v));
    };
    // numberCollatz(n[, {path:true}]) -> {steps, peak[, path]}
    natives["numberCollatz"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberCollatz", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberCollatz", "n", line);
        if (n < 1) failArg16("numberCollatz", "'n' must be at least 1", line);
        const Value* o = optMap16(a, 1, "numberCollatz", line);
        const bool wantPath = o && optBool16(get16(*o, "path"));
        u64 x = n, steps = 0, peak = n; auto path = std::make_shared<ArrayData>();
        if (wantPath) path->push_back(N16(static_cast<double>(x)));
        while (x != 1) {
            if (x & 1) { if (x > (static_cast<u64>(kExact16) - 1) / 3) failRun16("numberCollatz", "sequence exceeds 2^53", line); x = 3 * x + 1; } else x >>= 1;
            ++steps; peak = std::max(peak, x);
            if (wantPath) path->push_back(N16(static_cast<double>(x)));
            if (steps > 1000000) failRun16("numberCollatz", "more than 1,000,000 steps", line);
        }
        auto m = std::make_shared<MapData>();
        put16(m, "steps", N16(static_cast<double>(steps))); put16(m, "peak", N16(static_cast<double>(peak)));
        if (wantPath) put16(m, "path", Value::makeArray(path));
        return Value::makeMap(m);
    };
}

void Interpreter::registerNumPlusBits() {
    using namespace extra16;

    // numberBits(n[, width[, opts]]) -> نص ثنائي؛ opts: {group:4, prefix:true}
    natives["numberBits"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberBits", a, 1, 3, line);
        const i64 n = needI16(a[0], "numberBits", "n", line);
        int w = 0;
        if (a.size() >= 2 && a[1].type != Value::Type::NIL) checkWidth16(a[1], "numberBits", line, w);
        const Value* o = optMap16(a, 2, "numberBits", line);
        u64 x;
        if (n < 0) { if (!w) w = 32; x = static_cast<u64>(n) & maskOf16(w); } // مكمّل الاثنين
        else x = static_cast<u64>(n);
        std::string s = toBase16(x, 2);
        if (w && static_cast<int>(s.size()) > w) failArg16("numberBits", "value does not fit in " + std::to_string(w) + " bits", line);
        while (static_cast<int>(s.size()) < w) s = "0" + s;
        const int g = o ? static_cast<int>(optNum16(get16(*o, "group"), "numberBits", "group", 0, line)) : 0;
        if (g > 0) { std::string t; for (size_t i = 0; i < s.size(); ++i) { if (i && (s.size() - i) % static_cast<size_t>(g) == 0) t += '_'; t += s[i]; } s = t; }
        if (o && optBool16(get16(*o, "prefix"))) s = "0b" + s;
        return S16(s);
    };
    auto variadicBit = [](const char* nm, int op) -> Fn16 {
        return [nm, op](Args& a, int line) -> Value {
            if (a.size() < 2) failArg16(nm, "expects at least two integers", line);
            u64 r = needU16(a[0], nm, "value", line);
            for (size_t i = 1; i < a.size(); ++i) { const u64 v = needU16(a[i], nm, "value", line); r = op == 0 ? (r & v) : op == 1 ? (r | v) : (r ^ v); }
            return N16(static_cast<double>(r));
        };
    };
    natives["numberBitAnd"] = variadicBit("numberBitAnd", 0);
    natives["numberBitOr"] = variadicBit("numberBitOr", 1);
    natives["numberBitXor"] = variadicBit("numberBitXor", 2);
    natives["numberBitNot"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberBitNot", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberBitNot", "n", line); int w = 32;
        if (a.size() == 2) checkWidth16(a[1], "numberBitNot", line, w);
        if (n > maskOf16(w)) failArg16("numberBitNot", "value does not fit in " + std::to_string(w) + " bits", line);
        return N16(static_cast<double>(~n & maskOf16(w)));
    };
    natives["numberShl"] = [](Args& a, int line) -> Value {
        expectArgs("numberShl", a, 2, line);
        const u64 n = needU16(a[0], "numberShl", "n", line); const i64 k = needI16(a[1], "numberShl", "k", line);
        if (k < 0 || k > 62) failArg16("numberShl", "'k' must be between 0 and 62", line);
        if (n != 0 && (k >= 53 || (n << k) > static_cast<u64>(kExact16) || (n << k) >> k != n)) failRun16("numberShl", "result exceeds 2^53", line);
        return N16(static_cast<double>(n << k));
    };
    natives["numberShr"] = [](Args& a, int line) -> Value {
        expectArgs("numberShr", a, 2, line);
        const u64 n = needU16(a[0], "numberShr", "n", line); const i64 k = needI16(a[1], "numberShr", "k", line);
        if (k < 0) failArg16("numberShr", "'k' must not be negative", line);
        return N16(k >= 64 ? 0.0 : static_cast<double>(n >> k));
    };
    natives["numberBitGet"] = [](Args& a, int line) -> Value {
        expectArgs("numberBitGet", a, 2, line);
        const u64 n = needU16(a[0], "numberBitGet", "n", line); const i64 i = needI16(a[1], "numberBitGet", "index", line);
        if (i < 0 || i > 62) failArg16("numberBitGet", "'index' must be between 0 and 62", line);
        return N16(static_cast<double>((n >> i) & 1ULL));
    };
    // numberBitSet(n, i[, on=true]) — يضبط/يمسح البت
    natives["numberBitSet"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberBitSet", a, 2, 3, line);
        u64 n = needU16(a[0], "numberBitSet", "n", line); const i64 i = needI16(a[1], "numberBitSet", "index", line);
        const bool on = a.size() == 3 ? a[2].isTruthy() : true;
        if (i < 0 || i > 52) failArg16("numberBitSet", "'index' must be between 0 and 52", line);
        n = on ? (n | (1ULL << i)) : (n & ~(1ULL << i));
        return N16(static_cast<double>(n));
    };
    natives["numberBitToggle"] = [](Args& a, int line) -> Value {
        expectArgs("numberBitToggle", a, 2, line);
        const u64 n = needU16(a[0], "numberBitToggle", "n", line); const i64 i = needI16(a[1], "numberBitToggle", "index", line);
        if (i < 0 || i > 52) failArg16("numberBitToggle", "'index' must be between 0 and 52", line);
        return N16(static_cast<double>(n ^ (1ULL << i)));
    };
    natives["numberPopcount"] = [](Args& a, int line) -> Value {
        expectArgs("numberPopcount", a, 1, line);
        return N16(static_cast<double>(__builtin_popcountll(needU16(a[0], "numberPopcount", "n", line))));
    };
    natives["numberParity"] = [](Args& a, int line) -> Value {
        expectArgs("numberParity", a, 1, line);
        return N16(static_cast<double>(__builtin_popcountll(needU16(a[0], "numberParity", "n", line)) & 1));
    };
    natives["numberBitLength"] = [](Args& a, int line) -> Value {
        expectArgs("numberBitLength", a, 1, line);
        const u64 n = needU16(a[0], "numberBitLength", "n", line);
        return N16(n == 0 ? 0.0 : static_cast<double>(64 - __builtin_clzll(n)));
    };
    natives["numberTrailingZeros"] = [](Args& a, int line) -> Value {
        expectArgs("numberTrailingZeros", a, 1, line);
        const u64 n = needU16(a[0], "numberTrailingZeros", "n", line);
        return n == 0 ? Value::nil() : N16(static_cast<double>(__builtin_ctzll(n)));
    };
    natives["numberLeadingZeros"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberLeadingZeros", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberLeadingZeros", "n", line); int w = 32;
        if (a.size() == 2) checkWidth16(a[1], "numberLeadingZeros", line, w);
        if (n > maskOf16(w)) failArg16("numberLeadingZeros", "value does not fit in " + std::to_string(w) + " bits", line);
        return N16(static_cast<double>(w - (n == 0 ? 0 : 64 - __builtin_clzll(n))));
    };
    natives["numberRotl"] = [](Args& a, int line) -> Value {
        expectArgs("numberRotl", a, 3, line);
        const u64 n = needU16(a[0], "numberRotl", "n", line); const i64 k0 = needI16(a[1], "numberRotl", "k", line); int w; checkWidth16(a[2], "numberRotl", line, w);
        if (n > maskOf16(w)) failArg16("numberRotl", "value does not fit in the width", line);
        const int k = static_cast<int>(((k0 % w) + w) % w);
        return N16(static_cast<double>(k == 0 ? n : (((n << k) | (n >> (w - k))) & maskOf16(w))));
    };
    natives["numberRotr"] = [](Args& a, int line) -> Value {
        expectArgs("numberRotr", a, 3, line);
        const u64 n = needU16(a[0], "numberRotr", "n", line); const i64 k0 = needI16(a[1], "numberRotr", "k", line); int w; checkWidth16(a[2], "numberRotr", line, w);
        if (n > maskOf16(w)) failArg16("numberRotr", "value does not fit in the width", line);
        const int k = static_cast<int>(((k0 % w) + w) % w);
        return N16(static_cast<double>(k == 0 ? n : (((n >> k) | (n << (w - k))) & maskOf16(w))));
    };
    natives["numberReverseBits"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberReverseBits", a, 1, 2, line);
        const u64 n = needU16(a[0], "numberReverseBits", "n", line); int w = 32;
        if (a.size() == 2) checkWidth16(a[1], "numberReverseBits", line, w);
        if (n > maskOf16(w)) failArg16("numberReverseBits", "value does not fit in " + std::to_string(w) + " bits", line);
        u64 r = 0; for (int i = 0; i < w; ++i) if ((n >> i) & 1ULL) r |= 1ULL << (w - 1 - i);
        return N16(static_cast<double>(r));
    };
    natives["numberMask"] = [](Args& a, int line) -> Value {
        expectArgs("numberMask", a, 1, line); int w; checkWidth16(a[0], "numberMask", line, w);
        return N16(static_cast<double>(maskOf16(w)));
    };
    natives["numberIsPow2"] = [](Args& a, int line) -> Value {
        expectArgs("numberIsPow2", a, 1, line);
        if (a[0].type != Value::Type::NUMBER || a[0].number < 1 || a[0].number != std::floor(a[0].number) || a[0].number > kExact16) return B16(false);
        const u64 n = static_cast<u64>(a[0].number); return B16((n & (n - 1)) == 0);
    };
    natives["numberNextPow2"] = [](Args& a, int line) -> Value {
        expectArgs("numberNextPow2", a, 1, line);
        const u64 n = needU16(a[0], "numberNextPow2", "n", line);
        if (n > (1ULL << 52)) failRun16("numberNextPow2", "result exceeds 2^53", line);
        u64 p = 1; while (p < n) p <<= 1;
        return N16(static_cast<double>(p));
    };
    natives["numberGray"] = [](Args& a, int line) -> Value {
        expectArgs("numberGray", a, 1, line);
        const u64 n = needU16(a[0], "numberGray", "n", line); return N16(static_cast<double>(n ^ (n >> 1)));
    };
    natives["numberFromGray"] = [](Args& a, int line) -> Value {
        expectArgs("numberFromGray", a, 1, line);
        u64 g = needU16(a[0], "numberFromGray", "g", line), n = 0; for (; g; g >>= 1) n ^= g;
        return N16(static_cast<double>(n));
    };
    // numberFromBits("0b1010" | "1010" | "1010_1111") -> رقم
    natives["numberFromBits"] = [](Args& a, int line) -> Value {
        expectArgs("numberFromBits", a, 1, line);
        std::string s = needStr16(a[0], "numberFromBits", "text", line), t;
        if (s.size() > 2 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) s = s.substr(2);
        for (char c : s) { if (c == '_' || c == ' ') continue; if (c != '0' && c != '1') failArg16("numberFromBits", "invalid binary digit '" + std::string(1, c) + "'", line); t += c; }
        if (t.empty()) failArg16("numberFromBits", "empty binary text", line);
        if (t.size() > 53) { size_t nz = t.find('1'); if (nz != std::string::npos && t.size() - nz > 53) failRun16("numberFromBits", "value exceeds 2^53", line); }
        u64 r = 0; for (char c : t) r = (r << 1) | (c == '1');
        return N16(static_cast<double>(r));
    };

    // ---- IEEE-754
    natives["numberFloatBits"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberFloatBits", a, 1, 2, line);
        const double x = needNum16(a[0], "numberFloatBits", "x", line);
        const Value* o = optMap16(a, 1, "numberFloatBits", line);
        const bool single = o && optBool16(get16(*o, "single")), hex = o && optStr16(get16(*o, "format"), "numberFloatBits", "format", "bin", line) == "hex";
        const bool group = o && optBool16(get16(*o, "group"));
        u64 bits; int total;
        if (single) { float f = static_cast<float>(x); uint32_t b; std::memcpy(&b, &f, 4); bits = b; total = 32; }
        else { uint64_t b; std::memcpy(&b, &x, 8); bits = b; total = 64; }
        if (hex) { std::string s = toBase16(bits, 16, true); while (static_cast<int>(s.size()) < total / 4) s = "0" + s; return S16("0x" + s); }
        std::string s = toBase16(bits, 2); while (static_cast<int>(s.size()) < total) s = "0" + s;
        if (group) { const int e = single ? 8 : 11; s = s.substr(0, 1) + " " + s.substr(1, e) + " " + s.substr(1 + e); }
        return S16(s);
    };
    natives["numberFromFloatBits"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberFromFloatBits", a, 1, 2, line);
        std::string s = needStr16(a[0], "numberFromFloatBits", "text", line), t; bool hex = false;
        if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { hex = true; s = s.substr(2); }
        const Value* o = optMap16(a, 1, "numberFromFloatBits", line);
        const bool single = o && optBool16(get16(*o, "single"));
        for (char c : s) if (c != ' ' && c != '_') t += c;
        const size_t total = single ? 32 : 64;
        u64 bits = 0;
        if (hex) { if (t.size() != total / 4) failArg16("numberFromFloatBits", "hex text must have " + std::to_string(total / 4) + " digits", line); for (char c : t) { int d = std::isdigit(static_cast<unsigned char>(c)) ? c - '0' : (std::isxdigit(static_cast<unsigned char>(c)) ? std::tolower(c) - 'a' + 10 : -1); if (d < 0) failArg16("numberFromFloatBits", "invalid hex digit", line); bits = (bits << 4) | static_cast<u64>(d); } }
        else { if (t.size() != total) failArg16("numberFromFloatBits", "binary text must have " + std::to_string(total) + " bits", line); for (char c : t) { if (c != '0' && c != '1') failArg16("numberFromFloatBits", "invalid binary digit", line); bits = (bits << 1) | (c == '1'); } }
        if (single) { uint32_t b = static_cast<uint32_t>(bits); float f; std::memcpy(&f, &b, 4); return N16(static_cast<double>(f)); }
        uint64_t b = bits; double d; std::memcpy(&d, &b, 8); return N16(d);
    };
    // numberFrexp(x) -> {mantissa, exponent}: x = mantissa * 2^exponent, 0.5 <= |mantissa| < 1
    natives["numberFrexp"] = [](Args& a, int line) -> Value {
        expectArgs("numberFrexp", a, 1, line);
        const double x = needNum16(a[0], "numberFrexp", "x", line); int e = 0; const double m = std::frexp(x, &e);
        auto mp = std::make_shared<MapData>(); put16(mp, "mantissa", N16(m)); put16(mp, "exponent", N16(e));
        return Value::makeMap(mp);
    };
    natives["numberLdexp"] = [](Args& a, int line) -> Value {
        expectArgs("numberLdexp", a, 2, line);
        return N16(std::ldexp(needNum16(a[0], "numberLdexp", "mantissa", line), static_cast<int>(needI16(a[1], "numberLdexp", "exponent", line))));
    };
    natives["numberUlp"] = [](Args& a, int line) -> Value {
        expectArgs("numberUlp", a, 1, line);
        const double x = std::fabs(needNum16(a[0], "numberUlp", "x", line));
        if (!std::isfinite(x)) return N16(NAN);
        return N16(std::nextafter(x, HUGE_VAL) - x);
    };
    natives["numberNextUp"] = [](Args& a, int line) -> Value {
        expectArgs("numberNextUp", a, 1, line); return N16(std::nextafter(needNum16(a[0], "numberNextUp", "x", line), HUGE_VAL));
    };
    natives["numberNextDown"] = [](Args& a, int line) -> Value {
        expectArgs("numberNextDown", a, 1, line); return N16(std::nextafter(needNum16(a[0], "numberNextDown", "x", line), -HUGE_VAL));
    };
    natives["numberToFloat32"] = [](Args& a, int line) -> Value {
        expectArgs("numberToFloat32", a, 1, line); return N16(static_cast<double>(static_cast<float>(needNum16(a[0], "numberToFloat32", "x", line))));
    };
}

namespace extra16 {

// ------------------------------------------------------------------ المتغيّرات الرقمية (numVar)
struct NumVar16 {
    std::string name;
    double value = 0, initial = 0;
    bool hasMin = false, hasMax = false;
    double min = 0, max = 0;
    std::string mode = "clamp"; // clamp | wrap | error | bounce
    double step = 0;            // 0 = بلا خطوة
    std::string intMode;        // "" | round | floor | ceil | trunc
    int places = -1;            // -1 = بلا تقريب
    bool readonly = false;
    std::string unit;
    size_t keep = 50;
    std::vector<double> history; // القيم السابقة (الأقدم أولاً)
    u64 changes = 0;
};
static std::map<std::string, NumVar16>& vars16() { static std::map<std::string, NumVar16> m; return m; }
static std::vector<std::string>& varOrder16() { static std::vector<std::string> v; return v; }

static double constrain16(const NumVar16& nv, double v, const char* fn, int line) {
    if (std::isnan(v)) failArg16(fn, "numVar '" + nv.name + "': NaN is not allowed", line);
    if (std::isinf(v)) failArg16(fn, "numVar '" + nv.name + "': infinite values are not allowed", line);
    if (!nv.intMode.empty()) {
        v = nv.intMode == "floor" ? std::floor(v) : nv.intMode == "ceil" ? std::ceil(v) : nv.intMode == "trunc" ? std::trunc(v) : std::round(v);
    }
    if (nv.step > 0) { const double base = nv.hasMin ? nv.min : 0.0; v = snapTo16(v, nv.step, base, 0); }
    if (nv.places >= 0) v = cleanTo16(v, nv.places);
    if (nv.hasMin || nv.hasMax) {
        const bool outLo = nv.hasMin && v < nv.min, outHi = nv.hasMax && v > nv.max;
        if (outLo || outHi) {
            if (nv.mode == "error") failRun16(fn, "numVar '" + nv.name + "': " + fmt16(v) + " is outside [" + (nv.hasMin ? fmt16(nv.min) : "-inf") + ", " + (nv.hasMax ? fmt16(nv.max) : "inf") + "]", line);
            if (nv.mode == "wrap" || nv.mode == "bounce") {
                const double range = nv.max - nv.min;
                if (nv.mode == "wrap") v = nv.min + floorMod16(v - nv.min, range);
                else { const double t = floorMod16(v - nv.min, 2 * range); v = t <= range ? nv.min + t : nv.max - (t - range); }
                v = cleanTo16(v, std::max({decimalsOf16(nv.min), decimalsOf16(nv.max), 12}));
            } else v = outLo ? nv.min : nv.max;
        }
    }
    return v == 0 ? 0.0 : v;
}
static NumVar16& findVar16(const std::string& name, const char* fn, int line) {
    auto it = vars16().find(name);
    if (it == vars16().end()) failRun16(fn, "numVar '" + name + "' does not exist (create it with numVar)", line);
    return it->second;
}
static void assign16(NumVar16& nv, double nvv, const char* fn, int line) {
    if (nv.readonly) failRun16(fn, "numVar '" + nv.name + "' is read-only", line);
    const double v = constrain16(nv, nvv, fn, line);
    nv.history.push_back(nv.value);
    if (nv.history.size() > nv.keep) nv.history.erase(nv.history.begin(), nv.history.begin() + static_cast<long>(nv.history.size() - nv.keep));
    nv.value = v; ++nv.changes;
}
static void readVarOpts16(NumVar16& nv, const Value& o, const char* fn, int line, bool creating) {
    if (const Value* v = get16(o, "min")) { if (v->type == Value::Type::NIL) nv.hasMin = false; else { nv.min = needNum16(*v, fn, "min", line); nv.hasMin = true; } }
    if (const Value* v = get16(o, "max")) { if (v->type == Value::Type::NIL) nv.hasMax = false; else { nv.max = needNum16(*v, fn, "max", line); nv.hasMax = true; } }
    if (nv.hasMin && nv.hasMax && nv.min >= nv.max) failArg16(fn, "'min' must be less than 'max'", line);
    if (const Value* v = get16(o, "mode")) {
        nv.mode = needStr16(*v, fn, "mode", line);
        if (nv.mode != "clamp" && nv.mode != "wrap" && nv.mode != "error" && nv.mode != "bounce") failArg16(fn, "'mode' must be clamp|wrap|error|bounce", line);
    }
    if ((nv.mode == "wrap" || nv.mode == "bounce") && !(nv.hasMin && nv.hasMax)) failArg16(fn, "mode '" + nv.mode + "' needs both 'min' and 'max'", line);
    if (const Value* v = get16(o, "step")) { nv.step = v->type == Value::Type::NIL ? 0 : needNum16(*v, fn, "step", line); if (nv.step < 0 || !std::isfinite(nv.step)) failArg16(fn, "'step' must be positive", line); }
    if (const Value* v = get16(o, "int")) {
        if (v->type == Value::Type::STRING) { nv.intMode = v->str; if (nv.intMode != "round" && nv.intMode != "floor" && nv.intMode != "ceil" && nv.intMode != "trunc") failArg16(fn, "'int' must be true or round|floor|ceil|trunc", line); }
        else nv.intMode = v->isTruthy() ? "round" : "";
    }
    if (const Value* v = get16(o, "places")) { if (v->type == Value::Type::NIL) nv.places = -1; else { nv.places = static_cast<int>(needI16(*v, fn, "places", line)); if (nv.places < 0 || nv.places > 15) failArg16(fn, "'places' must be between 0 and 15", line); } }
    if (const Value* v = get16(o, "readonly")) nv.readonly = v->isTruthy();
    if (const Value* v = get16(o, "unit")) nv.unit = v->type == Value::Type::NIL ? "" : needStr16(*v, fn, "unit", line);
    if (const Value* v = get16(o, "keep")) { const i64 k = needI16(*v, fn, "keep", line); if (k < 0 || k > 100000) failArg16(fn, "'keep' must be between 0 and 100000", line); nv.keep = static_cast<size_t>(k); }
    (void)creating;
}
static Value varInfo16(const NumVar16& nv) {
    auto m = std::make_shared<MapData>();
    put16(m, "name", S16(nv.name)); put16(m, "value", N16(nv.value)); put16(m, "initial", N16(nv.initial));
    put16(m, "min", nv.hasMin ? N16(nv.min) : Value::nil()); put16(m, "max", nv.hasMax ? N16(nv.max) : Value::nil());
    put16(m, "mode", S16(nv.mode)); put16(m, "step", nv.step > 0 ? N16(nv.step) : Value::nil());
    put16(m, "int", nv.intMode.empty() ? B16(false) : S16(nv.intMode)); put16(m, "places", nv.places >= 0 ? N16(nv.places) : Value::nil());
    put16(m, "readonly", B16(nv.readonly)); put16(m, "unit", nv.unit.empty() ? Value::nil() : S16(nv.unit));
    put16(m, "changes", N16(static_cast<double>(nv.changes))); put16(m, "history", N16(static_cast<double>(nv.history.size())));
    return Value::makeMap(m);
}

// ------------------------------------------------------------------ العشوائية (تحترم seed(n) لأنها تعتمد std::rand)
static double rnd01_16() {
    const u64 hi = static_cast<u64>(std::rand()), lo = static_cast<u64>(std::rand());
    return static_cast<double>(((hi << 31) | lo) >> 9) / 9007199254740992.0;
}

// ------------------------------------------------------------------ كتابة الأرقام بالكلمات
static const char* kEnOnes[] = {"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen"};
static const char* kEnTens[] = {"","","twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
static const char* kEnScale[] = {"","thousand","million","billion","trillion","quadrillion"};
static std::string enBelow1000(int n, bool useAnd, bool hasHigher) {
    std::string s;
    if (n >= 100) { s = std::string(kEnOnes[n / 100]) + " hundred"; n %= 100; if (n && useAnd) s += " and"; if (n) s += " "; }
    else if (hasHigher && useAnd && n) s = "and ";
    if (n >= 20) { s += kEnTens[n / 10]; if (n % 10) s += std::string("-") + kEnOnes[n % 10]; }
    else if (n > 0) s += kEnOnes[n];
    return s;
}
static std::string enWords(u64 n, bool useAnd) {
    if (n == 0) return "zero";
    int g[6] = {0}; int c = 0; u64 x = n; while (x) { g[c++] = static_cast<int>(x % 1000); x /= 1000; }
    std::string s;
    for (int i = c - 1; i >= 0; --i) {
        if (!g[i]) continue;
        if (!s.empty()) s += " ";
        s += enBelow1000(g[i], useAnd, i == 0 && c > 1 && g[i] < 100 && !s.empty());
        if (i) s += std::string(" ") + kEnScale[i];
    }
    return s;
}
static const char* kArOnes[] = {"صفر","واحد","اثنان","ثلاثة","أربعة","خمسة","ستة","سبعة","ثمانية","تسعة","عشرة","أحد عشر","اثنا عشر","ثلاثة عشر","أربعة عشر","خمسة عشر","ستة عشر","سبعة عشر","ثمانية عشر","تسعة عشر"};
static const char* kArTens[] = {"","","عشرون","ثلاثون","أربعون","خمسون","ستون","سبعون","ثمانون","تسعون"};
static const char* kArHund[] = {"","مائة","مائتان","ثلاثمائة","أربعمائة","خمسمائة","ستمائة","سبعمائة","ثمانمائة","تسعمائة"};
static const char* kArScaleSing[] = {"","ألف","مليون","مليار","تريليون","كوادريليون"};
static const char* kArScaleDual[] = {"","ألفان","مليونان","ملياران","تريليونان","كوادريليونان"};
static const char* kArScalePlur[] = {"","آلاف","ملايين","مليارات","تريليونات","كوادريليونات"};
static const char* kArScaleAcc[] = {"","ألفاً","مليوناً","ملياراً","تريليوناً","كوادريليوناً"};
static std::string arBelow1000(int n) {
    std::vector<std::string> parts;
    const int h = n / 100, r = n % 100;
    if (h) parts.push_back(kArHund[h]);
    if (r) {
        if (r < 20) parts.push_back(kArOnes[r]);
        else { const int u = r % 10, t = r / 10; if (u) parts.push_back(std::string(kArOnes[u]) + " و" + kArTens[t]); else parts.push_back(kArTens[t]); }
    }
    std::string s; for (size_t i = 0; i < parts.size(); ++i) { if (i) s += " و"; s += parts[i]; }
    return s;
}
static std::string arWords(u64 n) {
    if (n == 0) return "صفر";
    int g[6] = {0}; int c = 0; u64 x = n; while (x) { g[c++] = static_cast<int>(x % 1000); x /= 1000; }
    std::vector<std::string> parts;
    for (int i = c - 1; i >= 0; --i) {
        const int v = g[i]; if (!v) continue;
        if (i == 0) { parts.push_back(arBelow1000(v)); continue; }
        if (v == 1) parts.push_back(kArScaleSing[i]);
        else if (v == 2) parts.push_back(kArScaleDual[i]);
        else {
            const int r = v % 100;
            std::string head = arBelow1000(v);
            if (v == 200) head = "مائتا";
            const char* sc = (r == 0 || r == 1 || r == 2) ? kArScaleSing[i] : (r <= 10 ? kArScalePlur[i] : kArScaleAcc[i]);
            parts.push_back(head + " " + sc);
        }
    }
    std::string s; for (size_t i = 0; i < parts.size(); ++i) { if (i) s += " و"; s += parts[i]; }
    return s;
}
static std::string digitWords(const std::string& d, bool ar) {
    std::string s;
    for (char c : d) { if (c < '0' || c > '9') continue; if (!s.empty()) s += " "; s += ar ? kArOnes[c - '0'] : kEnOnes[c - '0']; }
    return s;
}
static std::string wordsOf16(double v, bool ar, bool useAnd) {
    if (std::isnan(v)) return ar ? "ليس رقماً" : "not a number";
    if (std::isinf(v)) return v < 0 ? (ar ? "سالب مالانهاية" : "negative infinity") : (ar ? "مالانهاية" : "infinity");
    const bool neg = v < 0 || (v == 0 && std::signbit(v) && false);
    double av = std::fabs(v);
    extra9::Dec9 d = extra9::decompose9(av); std::string ip, fp; extra9::plain9(d, ip, fp);
    if (ip.size() > 18) return std::string();
    u64 n = 0; for (char c : ip) n = n * 10 + static_cast<u64>(c - '0');
    std::string s = ar ? arWords(n) : enWords(n, useAnd);
    if (!fp.empty()) s += std::string(" ") + (ar ? "فاصلة" : "point") + " " + digitWords(fp, ar);
    if (neg) s = std::string(ar ? "سالب " : "minus ") + s;
    return s;
}

// ------------------------------------------------------------------ الأرقام الرومانية والترتيبية
static std::string roman16(int n) {
    static const std::pair<int, const char*> t[] = {{1000,"M"},{900,"CM"},{500,"D"},{400,"CD"},{100,"C"},{90,"XC"},{50,"L"},{40,"XL"},{10,"X"},{9,"IX"},{5,"V"},{4,"IV"},{1,"I"}};
    std::string s; for (auto& p : t) while (n >= p.first) { s += p.second; n -= p.first; } return s;
}
static int fromRoman16(const std::string& in) {
    std::string s; for (char c : in) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    auto val = [](char c) { switch (c) { case 'I': return 1; case 'V': return 5; case 'X': return 10; case 'L': return 50; case 'C': return 100; case 'D': return 500; case 'M': return 1000; } return 0; };
    int total = 0;
    for (size_t i = 0; i < s.size(); ++i) { const int v = val(s[i]); if (!v) return -1; if (i + 1 < s.size() && val(s[i + 1]) > v) total -= v; else total += v; }
    if (total < 1 || total > 3999 || roman16(total) != s) return -1; // الصيغة غير القياسية (IIII) ترفض
    return total;
}
static std::string enOrdSuffix(u64 n) {
    const u64 m100 = n % 100, m10 = n % 10;
    if (m100 >= 11 && m100 <= 13) return "th";
    return m10 == 1 ? "st" : m10 == 2 ? "nd" : m10 == 3 ? "rd" : "th";
}
static const char* kEnOrdWords[] = {"zeroth","first","second","third","fourth","fifth","sixth","seventh","eighth","ninth","tenth","eleventh","twelfth","thirteenth","fourteenth","fifteenth","sixteenth","seventeenth","eighteenth","nineteenth","twentieth"};
static const char* kArOrd[] = {"","الأول","الثاني","الثالث","الرابع","الخامس","السادس","السابع","الثامن","التاسع","العاشر","الحادي عشر","الثاني عشر","الثالث عشر","الرابع عشر","الخامس عشر","السادس عشر","السابع عشر","الثامن عشر","التاسع عشر","العشرون"};

// ------------------------------------------------------------------ بادئات SI
struct Si16 { int exp; const char* sym; };
static const Si16 kSi[] = {{-30,"q"},{-27,"r"},{-24,"y"},{-21,"z"},{-18,"a"},{-15,"f"},{-12,"p"},{-9,"n"},{-6,"u"},{-3,"m"},{0,""},{3,"k"},{6,"M"},{9,"G"},{12,"T"},{15,"P"},{18,"E"},{21,"Z"},{24,"Y"},{27,"R"},{30,"Q"}};
static std::string sigFmt16(double v, int sig) {
    if (v == 0) return "0";
    char b[64]; std::snprintf(b, sizeof b, "%.*g", sig, v);
    double r = std::strtod(b, nullptr);
    std::string s = fmt16(r);
    return s;
}
static std::string sci16(double v, int digits, bool eng) {
    if (v == 0) return "0";
    if (!std::isfinite(v)) return fmt16(v);
    char b[64]; std::snprintf(b, sizeof b, "%.*e", std::max(0, digits - 1), v);
    std::string s = b; size_t e = s.find('e');
    std::string mant = s.substr(0, e); int ex = std::atoi(s.c_str() + e + 1);
    if (mant.find('.') != std::string::npos) { while (!mant.empty() && mant.back() == '0') mant.pop_back(); if (!mant.empty() && mant.back() == '.') mant.pop_back(); }
    if (eng) {
        const int shift = ((ex % 3) + 3) % 3; // 0,1,2
        if (shift) { double m = std::strtod(mant.c_str(), nullptr) * std::pow(10.0, shift); mant = fmt16(cleanTo16(m, std::max(0, digits - 1 - shift))); ex -= shift; }
    }
    return mant + "e" + (ex >= 0 ? "+" : "") + std::to_string(ex);
}
static std::string mapDigits16(const std::string& s, const char* const* table) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= '0' && c <= '9') { out += table[c - '0']; ++i; continue; }
        // أرقام عربية-هندية ٠-٩ (U+0660..0669) وفارسية ۰-۹ (U+06F0..06F9): بايتان UTF-8
        if (c == 0xD9 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0xA0 && static_cast<unsigned char>(s[i + 1]) <= 0xA9) { out += table[static_cast<unsigned char>(s[i + 1]) - 0xA0]; i += 2; continue; }
        if (c == 0xDB && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0xB0 && static_cast<unsigned char>(s[i + 1]) <= 0xB9) { out += table[static_cast<unsigned char>(s[i + 1]) - 0xB0]; i += 2; continue; }
        out += s[i]; ++i;
    }
    return out;
}
static const char* const kLatinDigits[] = {"0","1","2","3","4","5","6","7","8","9"};
static const char* const kArabicDigits[] = {"٠","١","٢","٣","٤","٥","٦","٧","٨","٩"};
static const char* const kPersianDigits[] = {"۰","۱","۲","۳","۴","۵","۶","۷","۸","۹"};
static const char* const kSupDigits[] = {"⁰","¹","²","³","⁴","⁵","⁶","⁷","⁸","⁹"};
static const char* const kSubDigits[] = {"₀","₁","₂","₃","₄","₅","₆","₇","₈","₉"};

} // namespace extra16

void Interpreter::registerNumPlusVars() {
    using namespace extra16;

    // numVar(name, initial[, opts]) -> القيمة؛ opts: min max mode step int places readonly unit keep replace
    natives["numVar"] = [](Args& a, int line) -> Value {
        expectArgsRange("numVar", a, 2, 3, line);
        const std::string name = needStr16(a[0], "numVar", "name", line);
        if (name.empty()) failArg16("numVar", "'name' must not be empty", line);
        const double init = needNum16(a[1], "numVar", "initial", line);
        const Value* o = optMap16(a, 2, "numVar", line);
        const bool replace = o && optBool16(get16(*o, "replace"));
        if (vars16().count(name) && !replace) failRun16("numVar", "numVar '" + name + "' already exists (pass {replace:true} or use numVarSet)", line);
        NumVar16 nv; nv.name = name;
        if (o) readVarOpts16(nv, *o, "numVar", line, true);
        nv.value = nv.initial = constrain16(nv, init, "numVar", line);
        if (!vars16().count(name)) varOrder16().push_back(name);
        vars16()[name] = nv;
        return N16(nv.value);
    };
    natives["numVarGet"] = [](Args& a, int line) -> Value {
        expectArgsRange("numVarGet", a, 1, 2, line);
        const std::string name = needStr16(a[0], "numVarGet", "name", line);
        auto it = vars16().find(name);
        if (it == vars16().end()) { if (a.size() == 2) return a[1]; findVar16(name, "numVarGet", line); }
        return N16(it->second.value);
    };
    natives["numVarSet"] = [](Args& a, int line) -> Value {
        expectArgs("numVarSet", a, 2, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarSet", "name", line), "numVarSet", line);
        assign16(nv, needNum16(a[1], "numVarSet", "value", line), "numVarSet", line);
        return N16(nv.value);
    };
    auto arith = [](const char* nm, int op) -> Fn16 {
        return [nm, op](Args& a, int line) -> Value {
            expectArgs(nm, a, 2, line);
            NumVar16& nv = findVar16(needStr16(a[0], nm, "name", line), nm, line);
            const double x = needNum16(a[1], nm, "value", line);
            double r;
            if (op == 0) r = nv.value + x; else if (op == 1) r = nv.value - x; else if (op == 2) r = nv.value * x;
            else { if (x == 0) failArg16(nm, "division by zero", line); r = nv.value / x; }
            if (op < 2) r = cleanTo16(r, std::max(decimalsOf16(nv.value), decimalsOf16(x))); // 0.1+0.2 → 0.3
            assign16(nv, r, nm, line);
            return N16(nv.value);
        };
    };
    natives["numVarAdd"] = arith("numVarAdd", 0); natives["numVarSub"] = arith("numVarSub", 1);
    natives["numVarMul"] = arith("numVarMul", 2); natives["numVarDiv"] = arith("numVarDiv", 3);
    natives["numVarInc"] = [](Args& a, int line) -> Value {
        expectArgsRange("numVarInc", a, 1, 2, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarInc", "name", line), "numVarInc", line);
        const double by = a.size() == 2 ? needNum16(a[1], "numVarInc", "by", line) : (nv.step > 0 ? nv.step : 1.0);
        assign16(nv, cleanTo16(nv.value + by, std::max(decimalsOf16(nv.value), decimalsOf16(by))), "numVarInc", line);
        return N16(nv.value);
    };
    natives["numVarDec"] = [](Args& a, int line) -> Value {
        expectArgsRange("numVarDec", a, 1, 2, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarDec", "name", line), "numVarDec", line);
        const double by = a.size() == 2 ? needNum16(a[1], "numVarDec", "by", line) : (nv.step > 0 ? nv.step : 1.0);
        assign16(nv, cleanTo16(nv.value - by, std::max(decimalsOf16(nv.value), decimalsOf16(by))), "numVarDec", line);
        return N16(nv.value);
    };
    natives["numVarReset"] = [](Args& a, int line) -> Value {
        expectArgs("numVarReset", a, 1, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarReset", "name", line), "numVarReset", line);
        assign16(nv, nv.initial, "numVarReset", line); return N16(nv.value);
    };
    natives["numVarUndo"] = [](Args& a, int line) -> Value {
        expectArgsRange("numVarUndo", a, 1, 2, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarUndo", "name", line), "numVarUndo", line);
        const i64 k = a.size() == 2 ? needI16(a[1], "numVarUndo", "steps", line) : 1;
        if (k < 1) failArg16("numVarUndo", "'steps' must be at least 1", line);
        if (nv.readonly) failRun16("numVarUndo", "numVar '" + nv.name + "' is read-only", line);
        if (static_cast<size_t>(k) > nv.history.size()) failRun16("numVarUndo", "nothing to undo (history has " + std::to_string(nv.history.size()) + " entries)", line);
        for (i64 i = 0; i < k; ++i) { nv.value = nv.history.back(); nv.history.pop_back(); }
        ++nv.changes; return N16(nv.value);
    };
    natives["numVarHistory"] = [](Args& a, int line) -> Value {
        expectArgs("numVarHistory", a, 1, line);
        return arrOf16(findVar16(needStr16(a[0], "numVarHistory", "name", line), "numVarHistory", line).history);
    };
    natives["numVarInfo"] = [](Args& a, int line) -> Value {
        expectArgs("numVarInfo", a, 1, line);
        return varInfo16(findVar16(needStr16(a[0], "numVarInfo", "name", line), "numVarInfo", line));
    };
    natives["numVarConfigure"] = [](Args& a, int line) -> Value {
        expectArgs("numVarConfigure", a, 2, line);
        NumVar16& nv = findVar16(needStr16(a[0], "numVarConfigure", "name", line), "numVarConfigure", line);
        if (a[1].type != Value::Type::MAP) failType16("numVarConfigure", "options must be a map but got " + a[1].typeName(), line);
        NumVar16 tmp = nv; readVarOpts16(tmp, a[1], "numVarConfigure", line, false);
        tmp.value = constrain16(tmp, tmp.value, "numVarConfigure", line);
        const std::string keepName = nv.name; nv = tmp; nv.name = keepName;
        return varInfo16(nv);
    };
    natives["numVarLock"] = [](Args& a, int line) -> Value { expectArgs("numVarLock", a, 1, line); findVar16(needStr16(a[0], "numVarLock", "name", line), "numVarLock", line).readonly = true; return B16(true); };
    natives["numVarUnlock"] = [](Args& a, int line) -> Value { expectArgs("numVarUnlock", a, 1, line); findVar16(needStr16(a[0], "numVarUnlock", "name", line), "numVarUnlock", line).readonly = false; return B16(true); };
    natives["numVarHas"] = [](Args& a, int line) -> Value { expectArgs("numVarHas", a, 1, line); return B16(vars16().count(needStr16(a[0], "numVarHas", "name", line)) > 0); };
    natives["numVarList"] = [](Args& a, int line) -> Value {
        expectArgs("numVarList", a, 0, line);
        auto arr = std::make_shared<ArrayData>(); for (auto& n : varOrder16()) arr->push_back(S16(n)); return Value::makeArray(arr);
    };
    natives["numVarDelete"] = [](Args& a, int line) -> Value {
        expectArgs("numVarDelete", a, 1, line);
        const std::string name = needStr16(a[0], "numVarDelete", "name", line);
        if (!vars16().erase(name)) return B16(false);
        auto& o = varOrder16(); o.erase(std::remove(o.begin(), o.end(), name), o.end()); return B16(true);
    };
    natives["numVarClear"] = [](Args& a, int line) -> Value {
        expectArgs("numVarClear", a, 0, line);
        const size_t n = vars16().size(); vars16().clear(); varOrder16().clear(); return N16(static_cast<double>(n));
    };
    // numVarRatio(name) -> الموضع في [min,max] بين 0 و1 (يحتاج الحدّين)
    natives["numVarRatio"] = [](Args& a, int line) -> Value {
        expectArgs("numVarRatio", a, 1, line);
        const NumVar16& nv = findVar16(needStr16(a[0], "numVarRatio", "name", line), "numVarRatio", line);
        if (!(nv.hasMin && nv.hasMax)) failRun16("numVarRatio", "numVar '" + nv.name + "' needs both min and max", line);
        return N16((nv.value - nv.min) / (nv.max - nv.min));
    };
    natives["numVarText"] = [](Args& a, int line) -> Value {
        expectArgs("numVarText", a, 1, line);
        const NumVar16& nv = findVar16(needStr16(a[0], "numVarText", "name", line), "numVarText", line);
        return S16(fmt16(nv.value) + (nv.unit.empty() ? "" : " " + nv.unit));
    };
    natives["numVarSwap"] = [](Args& a, int line) -> Value {
        expectArgs("numVarSwap", a, 2, line);
        NumVar16& x = findVar16(needStr16(a[0], "numVarSwap", "a", line), "numVarSwap", line);
        NumVar16& y = findVar16(needStr16(a[1], "numVarSwap", "b", line), "numVarSwap", line);
        const double vx = x.value, vy = y.value;
        constrain16(x, vy, "numVarSwap", line); constrain16(y, vx, "numVarSwap", line); // يفحص الطرفين قبل أي تعديل
        assign16(x, vy, "numVarSwap", line); assign16(y, vx, "numVarSwap", line);
        return B16(true);
    };
    natives["numVarSnapshot"] = [](Args& a, int line) -> Value {
        expectArgs("numVarSnapshot", a, 0, line);
        auto m = std::make_shared<MapData>(); for (auto& n : varOrder16()) put16(m, n.c_str(), N16(vars16()[n].value)); return Value::makeMap(m);
    };
    natives["numVarRestore"] = [](Args& a, int line) -> Value {
        expectArgs("numVarRestore", a, 1, line);
        if (a[0].type != Value::Type::MAP || !a[0].map) failType16("numVarRestore", "expects a map but got " + a[0].typeName(), line);
        double n = 0;
        for (auto& kv : *a[0].map) {
            if (kv.first.type != Value::Type::STRING || kv.second.type != Value::Type::NUMBER) continue;
            auto it = vars16().find(kv.first.str); if (it == vars16().end() || it->second.readonly) continue;
            assign16(it->second, kv.second.number, "numVarRestore", line); ++n;
        }
        return N16(n);
    };
}

void Interpreter::registerNumPlusSeries() {
    using namespace extra16;
    auto cap = [](i64 n, const char* fn, int line) { if (n < 1 || n > 1000000) failArg16(fn, "'n' must be between 1 and 1,000,000", line); };

    natives["numberLinspace"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberLinspace", a, 3, 4, line);
        const double x = needNum16(a[0], "numberLinspace", "start", line), y = needNum16(a[1], "numberLinspace", "stop", line);
        const i64 n = needI16(a[2], "numberLinspace", "n", line);
        if (n < 1 || n > 1000000) failArg16("numberLinspace", "'n' must be between 1 and 1,000,000", line);
        const Value* o = optMap16(a, 3, "numberLinspace", line);
        const bool endpoint = !o || optBool16(get16(*o, "endpoint"), true);
        const int dp = std::max(decimalsOf16(x), decimalsOf16(y)) + 6;
        std::vector<double> v;
        for (i64 i = 0; i < n; ++i) {
            const double t = n == 1 ? 0.0 : static_cast<double>(i) / static_cast<double>(endpoint ? n - 1 : n);
            v.push_back(cleanTo16(x + (y - x) * t, std::min(dp, 12)));
        }
        return arrOf16(v);
    };
    natives["numberGeomspace"] = [](Args& a, int line) -> Value {
        expectArgs("numberGeomspace", a, 3, line);
        const double x = needNum16(a[0], "numberGeomspace", "start", line), y = needNum16(a[1], "numberGeomspace", "stop", line);
        const i64 n = needI16(a[2], "numberGeomspace", "n", line);
        if (n < 1 || n > 1000000) failArg16("numberGeomspace", "'n' must be between 1 and 1,000,000", line);
        if (x == 0 || y == 0 || (x < 0) != (y < 0)) failArg16("numberGeomspace", "'start' and 'stop' must be non-zero with the same sign", line);
        std::vector<double> v;
        for (i64 i = 0; i < n; ++i) { const double t = n == 1 ? 0.0 : static_cast<double>(i) / static_cast<double>(n - 1); v.push_back(x * std::pow(y / x, t)); }
        if (n >= 1) v.front() = x; if (n > 1) v.back() = y;
        return arrOf16(v);
    };
    natives["numberArith"] = [](Args& a, int line) -> Value {
        expectArgs("numberArith", a, 3, line);
        const double f = needNum16(a[0], "numberArith", "first", line), d = needNum16(a[1], "numberArith", "diff", line);
        const i64 n = needI16(a[2], "numberArith", "n", line);
        if (n < 1 || n > 1000000) failArg16("numberArith", "'n' must be between 1 and 1,000,000", line);
        const int dp = std::max(decimalsOf16(f), decimalsOf16(d));
        std::vector<double> v; for (i64 i = 0; i < n; ++i) v.push_back(cleanTo16(f + d * static_cast<double>(i), dp));
        return arrOf16(v);
    };
    natives["numberGeom"] = [](Args& a, int line) -> Value {
        expectArgs("numberGeom", a, 3, line);
        const double f = needNum16(a[0], "numberGeom", "first", line), r = needNum16(a[1], "numberGeom", "ratio", line);
        const i64 n = needI16(a[2], "numberGeom", "n", line);
        if (n < 1 || n > 1000000) failArg16("numberGeom", "'n' must be between 1 and 1,000,000", line);
        std::vector<double> v; double c = f; for (i64 i = 0; i < n; ++i) { v.push_back(c); c *= r; }
        return arrOf16(v);
    };
    // numberSumRange(a, b[, step=1]) — مجموع المتتالية الحسابية بالصيغة المغلقة (a و b شاملان)
    natives["numberSumRange"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberSumRange", a, 2, 3, line);
        const double x = needNum16(a[0], "numberSumRange", "a", line), y = needNum16(a[1], "numberSumRange", "b", line);
        const double st = a.size() == 3 ? needNum16(a[2], "numberSumRange", "step", line) : 1.0;
        if (st == 0 || !std::isfinite(st)) failArg16("numberSumRange", "'step' must be non-zero", line);
        if ((st > 0 && y < x) || (st < 0 && y > x)) return N16(0);
        const double cnt = std::floor((y - x) / st + 1e-9) + 1.0;
        return N16(cleanTo16(cnt * (2 * x + (cnt - 1) * st) / 2.0, std::max(decimalsOf16(x), decimalsOf16(st))));
    };
    natives["numberCumsum"] = [](Args& a, int line) -> Value {
        expectArgs("numberCumsum", a, 1, line);
        auto v = numList16(a[0], "numberCumsum", "list", line); long double s = 0, c = 0; int dp = 0;
        for (double d : v) dp = std::max(dp, decimalsOf16(d));
        std::vector<double> out; for (double d : v) { s += d; out.push_back(cleanTo16(static_cast<double>(s), dp)); } (void)c;
        return arrOf16(out);
    };
    natives["numberCumprod"] = [](Args& a, int line) -> Value {
        expectArgs("numberCumprod", a, 1, line);
        auto v = numList16(a[0], "numberCumprod", "list", line); double p = 1; std::vector<double> out;
        for (double d : v) { p *= d; out.push_back(p); }
        return arrOf16(out);
    };
    natives["numberDiff"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberDiff", a, 1, 2, line);
        auto v = numList16(a[0], "numberDiff", "list", line);
        const i64 lag = a.size() == 2 ? needI16(a[1], "numberDiff", "lag", line) : 1;
        if (lag < 1) failArg16("numberDiff", "'lag' must be at least 1", line);
        int dp = 0; for (double d : v) dp = std::max(dp, decimalsOf16(d));
        std::vector<double> out; for (size_t i = static_cast<size_t>(lag); i < v.size(); ++i) out.push_back(cleanTo16(v[i] - v[i - static_cast<size_t>(lag)], dp));
        return arrOf16(out);
    };
    // numberNormalize(list[, {min:0, max:1}]) — min-max إلى نطاق جديد
    natives["numberNormalize"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberNormalize", a, 1, 2, line);
        auto v = numList16(a[0], "numberNormalize", "list", line);
        const Value* o = optMap16(a, 1, "numberNormalize", line);
        const double lo = o ? optNum16(get16(*o, "min"), "numberNormalize", "min", 0, line) : 0.0, hi = o ? optNum16(get16(*o, "max"), "numberNormalize", "max", 1, line) : 1.0;
        if (v.empty()) return arrOf16(v);
        const double mn = *std::min_element(v.begin(), v.end()), mx = *std::max_element(v.begin(), v.end());
        std::vector<double> out; for (double d : v) out.push_back(mx == mn ? lo : lo + (d - mn) / (mx - mn) * (hi - lo));
        return arrOf16(out);
    };
    natives["numberGeoMean"] = [](Args& a, int line) -> Value {
        expectArgs("numberGeoMean", a, 1, line);
        auto v = numList16(a[0], "numberGeoMean", "list", line);
        if (v.empty()) failArg16("numberGeoMean", "the list is empty", line);
        long double s = 0; for (double d : v) { if (d <= 0) failArg16("numberGeoMean", "all values must be positive", line); s += std::log(static_cast<long double>(d)); }
        return N16(static_cast<double>(std::exp(s / static_cast<long double>(v.size()))));
    };
    natives["numberHarmMean"] = [](Args& a, int line) -> Value {
        expectArgs("numberHarmMean", a, 1, line);
        auto v = numList16(a[0], "numberHarmMean", "list", line);
        if (v.empty()) failArg16("numberHarmMean", "the list is empty", line);
        long double s = 0; for (double d : v) { if (d == 0) failArg16("numberHarmMean", "values must not be zero", line); s += 1.0L / d; }
        return N16(static_cast<double>(static_cast<long double>(v.size()) / s));
    };
    natives["numberMovAvg"] = [](Args& a, int line) -> Value {
        expectArgs("numberMovAvg", a, 2, line);
        auto v = numList16(a[0], "numberMovAvg", "list", line); const i64 w = needI16(a[1], "numberMovAvg", "window", line);
        if (w < 1) failArg16("numberMovAvg", "'window' must be at least 1", line);
        std::vector<double> out;
        for (size_t i = 0; i + static_cast<size_t>(w) <= v.size(); ++i) { long double s = 0; for (i64 j = 0; j < w; ++j) s += v[i + static_cast<size_t>(j)]; out.push_back(static_cast<double>(s / static_cast<long double>(w))); }
        return arrOf16(out);
    };

    // ---- العشوائية
    natives["numberRandom"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberRandom", a, 0, 2, line);
        double lo = 0, hi = 1;
        if (a.size() == 1) hi = needNum16(a[0], "numberRandom", "hi", line);
        if (a.size() == 2) { lo = needNum16(a[0], "numberRandom", "lo", line); hi = needNum16(a[1], "numberRandom", "hi", line); }
        if (!(lo < hi) || !std::isfinite(lo) || !std::isfinite(hi)) failArg16("numberRandom", "'lo' must be less than 'hi' (both finite)", line);
        return N16(lo + (hi - lo) * rnd01_16());
    };
    natives["numberRandomInt"] = [](Args& a, int line) -> Value {
        expectArgs("numberRandomInt", a, 2, line);
        const i64 lo = needI16(a[0], "numberRandomInt", "lo", line), hi = needI16(a[1], "numberRandomInt", "hi", line);
        if (lo > hi) failArg16("numberRandomInt", "'lo' must not exceed 'hi'", line);
        const double span = static_cast<double>(hi - lo) + 1.0;
        return N16(static_cast<double>(lo) + std::floor(rnd01_16() * span));
    };
    natives["numberRandomNormal"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberRandomNormal", a, 0, 2, line);
        const double mu = a.size() >= 1 ? needNum16(a[0], "numberRandomNormal", "mean", line) : 0.0, sd = a.size() == 2 ? needNum16(a[1], "numberRandomNormal", "sd", line) : 1.0;
        if (sd < 0) failArg16("numberRandomNormal", "'sd' must not be negative", line);
        double u1 = rnd01_16(); if (u1 < 1e-300) u1 = 1e-300; const double u2 = rnd01_16();
        return N16(mu + sd * std::sqrt(-2.0 * std::log(u1)) * std::cos(6.28318530717958647692 * u2));
    };
    natives["numberRandomExp"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberRandomExp", a, 0, 1, line);
        const double rate = a.size() == 1 ? needNum16(a[0], "numberRandomExp", "rate", line) : 1.0;
        if (rate <= 0) failArg16("numberRandomExp", "'rate' must be positive", line);
        double u = rnd01_16(); if (u < 1e-300) u = 1e-300; return N16(-std::log(u) / rate);
    };
    natives["numberRandomBool"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberRandomBool", a, 0, 1, line);
        const double p = a.size() == 1 ? needNum16(a[0], "numberRandomBool", "p", line) : 0.5;
        if (p < 0 || p > 1) failArg16("numberRandomBool", "'p' must be between 0 and 1", line);
        return B16(rnd01_16() < p);
    };
    // numberRandomList(n, lo, hi[, {int:true, unique:true, places:2}])
    natives["numberRandomList"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberRandomList", a, 3, 4, line);
        const i64 n = needI16(a[0], "numberRandomList", "n", line); const double lo = needNum16(a[1], "numberRandomList", "lo", line), hi = needNum16(a[2], "numberRandomList", "hi", line);
        if (n < 0 || n > 1000000) failArg16("numberRandomList", "'n' must be between 0 and 1,000,000", line);
        if (!(lo <= hi)) failArg16("numberRandomList", "'lo' must not exceed 'hi'", line);
        const Value* o = optMap16(a, 3, "numberRandomList", line);
        const bool isInt = o && optBool16(get16(*o, "int")), uniq = o && optBool16(get16(*o, "unique"));
        const int places = o ? static_cast<int>(optNum16(get16(*o, "places"), "numberRandomList", "places", -1, line)) : -1;
        if (uniq && !isInt) failArg16("numberRandomList", "'unique' needs {int:true}", line);
        std::vector<double> out;
        if (isInt) {
            const double L = std::ceil(lo), H = std::floor(hi);
            if (uniq) {
                const double span = H - L + 1; if (span < static_cast<double>(n)) failArg16("numberRandomList", "range too small for " + std::to_string(n) + " unique integers", line);
                std::set<double> seen; while (static_cast<i64>(out.size()) < n) { double v = L + std::floor(rnd01_16() * span); if (seen.insert(v).second) out.push_back(v); }
            } else for (i64 i = 0; i < n; ++i) out.push_back(L + std::floor(rnd01_16() * (H - L + 1)));
        } else for (i64 i = 0; i < n; ++i) { double v = lo + (hi - lo) * rnd01_16(); out.push_back(places >= 0 ? cleanTo16(v, places) : v); }
        return arrOf16(out);
    };
    // numberRandomWeighted(weights) -> فهرس مختار باحتمال يتناسب مع الوزن
    natives["numberRandomWeighted"] = [](Args& a, int line) -> Value {
        expectArgs("numberRandomWeighted", a, 1, line);
        auto w = numList16(a[0], "numberRandomWeighted", "weights", line); double tot = 0;
        for (double d : w) { if (d < 0 || !std::isfinite(d)) failArg16("numberRandomWeighted", "weights must be finite and non-negative", line); tot += d; }
        if (w.empty() || tot <= 0) failArg16("numberRandomWeighted", "weights must contain a positive value", line);
        double r = rnd01_16() * tot, acc = 0;
        for (size_t i = 0; i < w.size(); ++i) { acc += w[i]; if (r < acc && w[i] > 0) return N16(static_cast<double>(i)); }
        for (size_t i = w.size(); i-- > 0;) if (w[i] > 0) return N16(static_cast<double>(i));
        return N16(0);
    };
    (void)cap;
}

void Interpreter::registerNumPlusText() {
    using namespace extra16;

    // numberToWords(n[, lang="en"|"ar"[, opts]]) — opts: {british:true} أو {"and":true} للإنجليزية البريطانية
    natives["numberToWords"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberToWords", a, 1, 3, line);
        const double v = needNum16(a[0], "numberToWords", "n", line);
        const std::string lang = a.size() >= 2 && a[1].type != Value::Type::NIL ? needStr16(a[1], "numberToWords", "lang", line) : "en";
        if (lang != "en" && lang != "ar") failArg16("numberToWords", "'lang' must be \"en\" or \"ar\"", line);
        const Value* o = optMap16(a, 2, "numberToWords", line);
        std::string s = wordsOf16(v, lang == "ar", o && (optBool16(get16(*o, "and")) || optBool16(get16(*o, "british"))));
        if (s.empty()) failArg16("numberToWords", "number too large (at most 18 integer digits)", line);
        return S16(s);
    };
    // numberOrdinal(n[, lang="en"[, words=false]]) — 1st / first / الأول
    natives["numberOrdinal"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberOrdinal", a, 1, 3, line);
        const i64 n = needI16(a[0], "numberOrdinal", "n", line);
        const std::string lang = a.size() >= 2 && a[1].type != Value::Type::NIL ? needStr16(a[1], "numberOrdinal", "lang", line) : "en";
        const bool words = a.size() == 3 && a[2].isTruthy();
        if (lang != "en" && lang != "ar") failArg16("numberOrdinal", "'lang' must be \"en\" or \"ar\"", line);
        if (n < 1) failArg16("numberOrdinal", "'n' must be at least 1", line);
        if (lang == "ar") return S16(n <= 20 ? std::string(kArOrd[n]) : "الـ" + std::to_string(n));
        if (words && n <= 20) return S16(kEnOrdWords[n]);
        return S16(std::to_string(n) + enOrdSuffix(static_cast<u64>(n)));
    };
    natives["numberToRoman"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberToRoman", a, 1, 2, line);
        const i64 n = needI16(a[0], "numberToRoman", "n", line);
        if (n < 1 || n > 3999) failArg16("numberToRoman", "'n' must be between 1 and 3999", line);
        std::string s = roman16(static_cast<int>(n));
        if (a.size() == 2 && a[1].isTruthy()) for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return S16(s);
    };
    natives["numberFromRoman"] = [](Args& a, int line) -> Value {
        expectArgs("numberFromRoman", a, 1, line);
        const std::string s = needStr16(a[0], "numberFromRoman", "text", line);
        const int r = fromRoman16(s);
        if (r < 0) failArg16("numberFromRoman", "\"" + s + "\" is not a valid Roman numeral (1..3999)", line);
        return N16(r);
    };
    // numberSI(n[, opts]) — opts: {digits:3, unit:"B", space:true, micro:"µ"}
    natives["numberSI"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberSI", a, 1, 2, line);
        const double v = needNum16(a[0], "numberSI", "n", line);
        const Value* o = optMap16(a, 1, "numberSI", line);
        const int digits = o ? static_cast<int>(optNum16(get16(*o, "digits"), "numberSI", "digits", 3, line)) : 3;
        const std::string unit = o ? optStr16(get16(*o, "unit"), "numberSI", "unit", "", line) : "", micro = o ? optStr16(get16(*o, "micro"), "numberSI", "micro", "u", line) : "u";
        const bool space = o && optBool16(get16(*o, "space"));
        if (digits < 1 || digits > 15) failArg16("numberSI", "'digits' must be between 1 and 15", line);
        if (!std::isfinite(v)) return S16(fmt16(v) + (unit.empty() ? "" : (space ? " " : "") + unit));
        int idx = 10; // موضع الصفر في الجدول
        if (v != 0) {
            const int e3 = static_cast<int>(std::floor(std::log10(std::fabs(v)) / 3.0)) * 3;
            idx = std::max(0, std::min(20, e3 / 3 + 10));
            // التقريب قد يرفع القيمة إلى 1000 (مثلاً 999.9k) فنعيد الضبط
            double m = v / std::pow(10.0, kSi[idx].exp);
            if (std::fabs(std::strtod(sigFmt16(m, digits).c_str(), nullptr)) >= 1000 && idx < 20) ++idx;
        }
        const double m = v / std::pow(10.0, kSi[idx].exp);
        std::string sym = kSi[idx].sym; if (sym == "u") sym = micro;
        return S16(sigFmt16(m, digits) + (space ? " " : "") + sym + unit);
    };
    // numberFromSI("12.5k") -> 12500 (يفهم أيضاً Ki Mi Gi Ti Pi Ei الثنائية و µ)
    natives["numberFromSI"] = [](Args& a, int line) -> Value {
        expectArgs("numberFromSI", a, 1, line);
        std::string s = needStr16(a[0], "numberFromSI", "text", line), t;
        for (char c : s) if (c != ' ' && c != '_') t += c;
        if (t.empty()) failArg16("numberFromSI", "empty text", line);
        char* end = nullptr; const double base = std::strtod(t.c_str(), &end);
        if (end == t.c_str()) failArg16("numberFromSI", "\"" + s + "\" does not start with a number", line);
        std::string suf = end;
        if (suf.empty()) return N16(base);
        double mul = 0;
        if (suf.size() >= 2 && suf[1] == 'i' && std::string("KMGTPE").find(static_cast<char>(std::toupper(static_cast<unsigned char>(suf[0])))) != std::string::npos) {
            const size_t k = std::string("KMGTPE").find(static_cast<char>(std::toupper(static_cast<unsigned char>(suf[0]))));
            mul = std::pow(1024.0, static_cast<double>(k + 1));
        } else if (suf.rfind("µ", 0) == 0) mul = 1e-6;
        else for (const auto& si : kSi) { if (si.sym[0] && suf[0] == si.sym[0]) { mul = std::pow(10.0, si.exp); break; } }
        if (mul == 0) failArg16("numberFromSI", "unknown SI suffix in \"" + s + "\"", line);
        return N16(extra9::scale10(base, 0) * mul == base * mul ? cleanTo16(base * mul, 15) : base * mul);
    };
    // numberSci(n[, digits=6[, "eng"]]) -> "1.2346e+4"
    natives["numberSci"] = [](Args& a, int line) -> Value {
        expectArgsRange("numberSci", a, 1, 3, line);
        const double v = needNum16(a[0], "numberSci", "n", line);
        const int d = a.size() >= 2 && a[1].type != Value::Type::NIL ? static_cast<int>(needI16(a[1], "numberSci", "digits", line)) : 6;
        if (d < 1 || d > 17) failArg16("numberSci", "'digits' must be between 1 and 17", line);
        const bool eng = a.size() == 3 && needStr16(a[2], "numberSci", "style", line) == "eng";
        return S16(sci16(v, d, eng));
    };
    // numberDigitsTo(value, style) — style: "latin" | "arabic" | "persian" (يحوّل كل أرقام النص أو الرقم)
    natives["numberDigitsTo"] = [](Args& a, int line) -> Value {
        expectArgs("numberDigitsTo", a, 2, line);
        std::string s = a[0].type == Value::Type::NUMBER ? fmt16(a[0].number) : needStr16(a[0], "numberDigitsTo", "value", line);
        const std::string st = needStr16(a[1], "numberDigitsTo", "style", line);
        const char* const* t = st == "latin" ? kLatinDigits : st == "arabic" ? kArabicDigits : st == "persian" ? kPersianDigits : nullptr;
        if (!t) failArg16("numberDigitsTo", "'style' must be latin|arabic|persian", line);
        return S16(mapDigits16(s, t));
    };
    natives["numberSuperscript"] = [](Args& a, int line) -> Value {
        expectArgs("numberSuperscript", a, 1, line);
        std::string s = a[0].type == Value::Type::NUMBER ? fmt16(a[0].number) : needStr16(a[0], "numberSuperscript", "value", line), out;
        for (char c : s) { if (c >= '0' && c <= '9') out += kSupDigits[c - '0']; else if (c == '-') out += "⁻"; else if (c == '+') out += "⁺"; else if (c == '.') out += "·"; else out += c; }
        return S16(out);
    };
    natives["numberSubscript"] = [](Args& a, int line) -> Value {
        expectArgs("numberSubscript", a, 1, line);
        std::string s = a[0].type == Value::Type::NUMBER ? fmt16(a[0].number) : needStr16(a[0], "numberSubscript", "value", line), out;
        for (char c : s) { if (c >= '0' && c <= '9') out += kSubDigits[c - '0']; else if (c == '-') out += "₋"; else if (c == '+') out += "₊"; else out += c; }
        return S16(out);
    };
}

namespace extra16 {

// ------------------------------------------------------------------ الكسور الدقيقة {n, d}
struct Frac16 { i128 n = 0, d = 1; };
static i128 gcd128(i128 a, i128 b) { if (a < 0) a = -a; if (b < 0) b = -b; while (b) { i128 t = a % b; a = b; b = t; } return a; }
static const i128 kFracMax16 = static_cast<i128>(9007199254740992LL);
static Frac16 normFrac16(i128 n, i128 d, const char* fn, int line) {
    if (d == 0) failArg16(fn, "division by zero (zero denominator)", line);
    if (d < 0) { n = -n; d = -d; }
    const i128 g = gcd128(n, d); if (g > 1) { n /= g; d /= g; }
    if (n > kFracMax16 || n < -kFracMax16 || d > kFracMax16) failRun16(fn, "fraction exceeds 2^53 (numerator or denominator too large)", line);
    return {n, d};
}
static bool parseDecimalFrac16(const std::string& in, i128& n, i128& d) {
    std::string s; for (char c : in) if (c != ' ' && c != '_') s += c;
    if (s.empty()) return false;
    size_t i = 0; bool neg = false;
    if (s[i] == '-' || s[i] == '+') { neg = s[i] == '-'; ++i; }
    std::string digits; int fracDigits = 0; bool dot = false, any = false;
    for (; i < s.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(s[i]))) { digits += s[i]; any = true; if (dot) ++fracDigits; }
        else if (s[i] == '.' && !dot) dot = true;
        else break;
    }
    if (!any) return false;
    int ex = 0;
    if (i < s.size()) {
        if (s[i] != 'e' && s[i] != 'E') return false;
        char* end = nullptr; ex = static_cast<int>(std::strtol(s.c_str() + i + 1, &end, 10)); if (*end || end == s.c_str() + i + 1) return false;
    }
    while (digits.size() > 1 && digits[0] == '0') digits.erase(0, 1);
    if (digits.size() > 30) return false;
    i128 m = 0; for (char c : digits) m = m * 10 + (c - '0');
    int e10 = ex - fracDigits; n = neg ? -m : m; d = 1;
    if (e10 > 30 || e10 < -30) return false;
    i128 p = 1; for (int k = 0; k < std::abs(e10); ++k) p *= 10;
    if (e10 >= 0) n *= p; else d = p;
    return true;
}
static Frac16 fracArg16(const Value& v, const char* fn, const char* what, int line) {
    if (v.type == Value::Type::NUMBER) {
        const double x = v.number;
        if (!std::isfinite(x)) failArg16(fn, std::string("'") + what + "' must be finite", line);
        if (x == std::floor(x)) { if (std::fabs(x) > 9007199254740992.0) failArg16(fn, std::string("'") + what + "' exceeds 2^53", line); return {static_cast<i128>(x), 1}; }
        i128 n, d; if (!parseDecimalFrac16(fmt16(x), n, d)) failArg16(fn, std::string("'") + what + "' cannot be converted exactly", line);
        return normFrac16(n, d, fn, line);
    }
    if (v.type == Value::Type::STRING) {
        std::string s = v.str; while (!s.empty() && s.front() == ' ') s.erase(0, 1); while (!s.empty() && s.back() == ' ') s.pop_back();
        if (!s.empty() && s.back() == '%') { s.pop_back(); i128 n, d; if (!parseDecimalFrac16(s, n, d)) failArg16(fn, "invalid fraction text \"" + v.str + "\"", line); return normFrac16(n, d * 100, fn, line); }
        size_t sl = s.find('/');
        if (sl != std::string::npos) {
            std::string left = s.substr(0, sl), right = s.substr(sl + 1);
            while (!right.empty() && right.front() == ' ') right.erase(0, 1);
            i128 rn, rd; if (!parseDecimalFrac16(right, rn, rd) || rd != 1 || rn == 0) failArg16(fn, "invalid fraction text \"" + v.str + "\"", line);
            size_t sp = left.find(' ');
            if (sp != std::string::npos && left.find_first_not_of(' ', sp) != std::string::npos) { // كسر مختلط "1 1/2"
                std::string w = left.substr(0, sp), nm = left.substr(sp + 1);
                i128 wn, wd, nn, nd; if (!parseDecimalFrac16(w, wn, wd) || !parseDecimalFrac16(nm, nn, nd) || wd != 1 || nd != 1 || nn < 0) failArg16(fn, "invalid mixed fraction \"" + v.str + "\"", line);
                const bool neg = (w.find('-') != std::string::npos);
                const i128 num = (wn < 0 ? -wn : wn) * rn + nn; return normFrac16(neg ? -num : num, rn, fn, line);
            }
            i128 ln, ld; if (!parseDecimalFrac16(left, ln, ld) || ld != 1) failArg16(fn, "invalid fraction text \"" + v.str + "\"", line);
            return normFrac16(ln, rn, fn, line);
        }
        i128 n, d; if (!parseDecimalFrac16(s, n, d)) failArg16(fn, "invalid fraction text \"" + v.str + "\"", line);
        return normFrac16(n, d, fn, line);
    }
    if (v.type == Value::Type::MAP) {
        const Value* nn = get16(v, "n"); if (!nn) nn = get16(v, "num");
        const Value* dd = get16(v, "d"); if (!dd) dd = get16(v, "den");
        if (!nn || !dd || nn->type != Value::Type::NUMBER || dd->type != Value::Type::NUMBER) failType16(fn, std::string("'") + what + "' map needs numeric n and d", line);
        return normFrac16(static_cast<i128>(nn->number), static_cast<i128>(dd->number), fn, line);
    }
    failType16(fn, std::string("'") + what + "' expects a number, text or {n,d} map but got " + v.typeName(), line);
}
static Value fracVal16(const Frac16& f) {
    auto m = std::make_shared<MapData>();
    put16(m, "n", N16(static_cast<double>(f.n))); put16(m, "d", N16(static_cast<double>(f.d)));
    return Value::makeMap(m);
}
static std::string i128s16(i128 v) { if (v == 0) return "0"; bool neg = v < 0; if (neg) v = -v; std::string s; while (v > 0) { s += static_cast<char>('0' + static_cast<int>(v % 10)); v /= 10; } if (neg) s += '-'; std::reverse(s.begin(), s.end()); return s; }
static std::string fracStr16(const Frac16& f, bool mixed) {
    if (f.d == 1) return i128s16(f.n);
    if (mixed) { i128 w = f.n / f.d, r = f.n % f.d; if (w != 0) { if (r < 0) r = -r; return i128s16(w) + " " + i128s16(r) + "/" + i128s16(f.d); } }
    return i128s16(f.n) + "/" + i128s16(f.d);
}
static i128 floorDiv128(i128 a, i128 b) { i128 q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
static Frac16 fracAddSub16(const Frac16& x, const Frac16& y, bool sub, const char* fn, int line) {
    return normFrac16(x.n * y.d + (sub ? -1 : 1) * y.n * x.d, x.d * y.d, fn, line);
}

// ------------------------------------------------------------------ الأعداد المركّبة {re, im}
struct Cx16 { double re = 0, im = 0; };
static Cx16 cxParseText16(const std::string& in, bool& ok) {
    ok = true; std::string s; for (char c : in) if (c != ' ') s += c;
    Cx16 z; if (s.empty()) { ok = false; return z; }
    auto num = [&](const std::string& t, double& out) -> bool { if (t.empty() || t == "+" || t == "-") { out = (t == "-") ? -1 : 1; return true; } char* e = nullptr; out = std::strtod(t.c_str(), &e); return *e == 0 && e != t.c_str(); };
    if (s.back() == 'i' || s.back() == 'j') {
        std::string body = s.substr(0, s.size() - 1);
        // ابحث عن آخر + أو - غير تابع لأسّ
        size_t p = std::string::npos;
        for (size_t k = body.size(); k-- > 1;) if ((body[k] == '+' || body[k] == '-') && body[k - 1] != 'e' && body[k - 1] != 'E') { p = k; break; }
        if (p == std::string::npos) { double im; if (!num(body, im)) ok = false; z.re = 0; z.im = im; return z; }
        double re, im; if (!num(body.substr(0, p), re) || !num(body.substr(p), im)) { ok = false; return z; }
        z.re = re; z.im = im; return z;
    }
    double re; if (!num(s, re)) ok = false; z.re = re; return z;
}
static Cx16 cxArg16(const Value& v, const char* fn, const char* what, int line) {
    if (v.type == Value::Type::NUMBER) return {v.number, 0};
    if (v.type == Value::Type::STRING) { bool ok; Cx16 z = cxParseText16(v.str, ok); if (!ok) failArg16(fn, std::string("'") + what + "': invalid complex text \"" + v.str + "\"", line); return z; }
    if (v.type == Value::Type::MAP) {
        const Value* r = get16(v, "re"); const Value* i = get16(v, "im");
        if (!r && !i) failType16(fn, std::string("'") + what + "' map needs re and/or im", line);
        Cx16 z; if (r) z.re = needNum16(*r, fn, "re", line); if (i) z.im = needNum16(*i, fn, "im", line); return z;
    }
    failType16(fn, std::string("'") + what + "' expects a number, \"a+bi\" text or {re,im} map but got " + v.typeName(), line);
}
static Value cxVal16(const Cx16& z) {
    auto m = std::make_shared<MapData>();
    put16(m, "re", N16(z.re == 0 ? 0.0 : z.re)); put16(m, "im", N16(z.im == 0 ? 0.0 : z.im));
    return Value::makeMap(m);
}
static double tidy16(double v, double ref) { return std::fabs(v) < 1e-14 * std::max(1.0, ref) ? 0.0 : v; }
static Cx16 cxTidy16(Cx16 z) { const double r = std::max(std::fabs(z.re), std::fabs(z.im)); z.re = tidy16(z.re, r); z.im = tidy16(z.im, r); return z; }
static Cx16 cxMul16(Cx16 a, Cx16 b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
static Cx16 cxDiv16(Cx16 a, Cx16 b, const char* fn, int line) {
    const double den = b.re * b.re + b.im * b.im; if (den == 0) failArg16(fn, "division by zero", line);
    return {(a.re * b.re + a.im * b.im) / den, (a.im * b.re - a.re * b.im) / den};
}
static Cx16 cxExp16(Cx16 z) { const double e = std::exp(z.re); return {e * std::cos(z.im), e * std::sin(z.im)}; }
static Cx16 cxLog16(Cx16 z, const char* fn, int line) {
    const double r = std::hypot(z.re, z.im); if (r == 0) failArg16(fn, "logarithm of zero", line);
    return {std::log(r), std::atan2(z.im, z.re)};
}
static std::string cxStr16(const Cx16& z, int places) {
    auto f = [&](double v) { return places >= 0 ? fmt16(cleanTo16(v, places)) : fmt16(v); };
    const double re = places >= 0 ? cleanTo16(z.re, places) : z.re, im = places >= 0 ? cleanTo16(z.im, places) : z.im;
    if (im == 0) return f(re);
    std::string imS = std::fabs(im) == 1 ? "" : f(std::fabs(im));
    if (re == 0) return std::string(im < 0 ? "-" : "") + imS + "i";
    return f(re) + (im < 0 ? "-" : "+") + imS + "i";
}

// ------------------------------------------------------------------ العشرية الدقيقة (نص)
struct Dec16 { i128 m = 0; int s = 0; }; // القيمة = m / 10^s
static bool mulOv16(i128 a, i128 b, i128& r) {
#if defined(__SIZEOF_INT128__)
    return __builtin_mul_overflow(a, b, &r);
#else
    return rin_mul_overflow128(a, b, &r);
#endif
}
static bool addOv16(i128 a, i128 b, i128& r) {
#if defined(__SIZEOF_INT128__)
    return __builtin_add_overflow(a, b, &r);
#else
    return rin_add_overflow128(a, b, &r);
#endif
}
static i128 pow10i16(int e, const char* fn, int line) {
    if (e < 0 || e > 37) failRun16(fn, "precision too large (at most 37 digits)", line);
    i128 r = 1; for (int i = 0; i < e; ++i) r *= 10; return r;
}
static bool decParse16(const std::string& in, Dec16& out, std::string& err) {
    std::string s; for (char c : in) if (c != '_' && c != ' ') s += c;
    if (s.empty()) { err = "empty text"; return false; }
    size_t i = 0; bool neg = false; if (s[i] == '-' || s[i] == '+') { neg = s[i] == '-'; ++i; }
    std::string digits; int fd = 0; bool dot = false, any = false;
    for (; i < s.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(s[i]))) { digits += s[i]; any = true; if (dot) ++fd; }
        else if (s[i] == '.' && !dot) dot = true;
        else break;
    }
    if (!any) { err = "not a decimal number"; return false; }
    int ex = 0;
    if (i < s.size()) {
        if (s[i] != 'e' && s[i] != 'E') { err = "unexpected character '" + std::string(1, s[i]) + "'"; return false; }
        char* e = nullptr; ex = static_cast<int>(std::strtol(s.c_str() + i + 1, &e, 10)); if (*e || e == s.c_str() + i + 1) { err = "bad exponent"; return false; }
    }
    size_t nz = digits.find_first_not_of('0'); digits = nz == std::string::npos ? "0" : digits.substr(nz);
    if (digits.size() > 37) { err = "more than 37 significant digits"; return false; }
    i128 m = 0; for (char c : digits) m = m * 10 + (c - '0');
    int sc = fd - ex;
    if (sc < 0) { if (-sc > 37) { err = "exponent too large"; return false; } i128 p = 1; for (int k = 0; k < -sc; ++k) p *= 10; i128 r; if (mulOv16(m, p, r)) { err = "value too large"; return false; } m = r; sc = 0; }
    if (sc > 37) { err = "scale too large"; return false; }
    out.m = neg ? -m : m; out.s = sc; return true;
}
static std::string decStr16(const Dec16& d) {
    i128 v = d.m; const bool neg = v < 0; if (neg) v = -v;
    std::string s = i128s16(v);
    if (d.s > 0) { while (static_cast<int>(s.size()) <= d.s) s = "0" + s; s.insert(s.size() - static_cast<size_t>(d.s), "."); }
    return (neg ? "-" : "") + s;
}
static Dec16 decArg16(const Value& v, const char* fn, const char* what, int line) {
    Dec16 d; std::string err;
    if (v.type == Value::Type::NUMBER) {
        if (!std::isfinite(v.number)) failArg16(fn, std::string("'") + what + "' must be finite", line);
        char b[48]; std::string t;
        for (int p = 1; p <= 17; ++p) { std::snprintf(b, sizeof b, "%.*e", p - 1, v.number); if (std::strtod(b, nullptr) == v.number) break; }
        t = b; if (!decParse16(t, d, err)) failArg16(fn, std::string("'") + what + "': " + err, line);
        return d;
    }
    if (v.type == Value::Type::STRING) { if (!decParse16(v.str, d, err)) failArg16(fn, std::string("'") + what + "': \"" + v.str + "\" — " + err, line); return d; }
    failType16(fn, std::string("'") + what + "' expects a decimal text or number but got " + v.typeName(), line);
}
static i128 divRound16(i128 num, i128 den, const std::string& mode, const char* fn, int line) {
    if (den < 0) { num = -num; den = -den; }
    i128 q = num / den, r = num % den; if (r == 0) return q;
    const i128 sign = num < 0 ? -1 : 1; const i128 away = q + sign;
    if (mode == "down") return q;
    if (mode == "up") return away;
    if (mode == "floor") return num >= 0 ? q : q - 1;
    if (mode == "ceil") return num > 0 ? q + 1 : q;
    const i128 ar = r < 0 ? -r : r;
    if (mode == "half-up") return 2 * ar >= den ? away : q;
    if (mode == "half-down") return 2 * ar > den ? away : q;
    if (mode == "half-even") { if (2 * ar > den) return away; if (2 * ar < den) return q; return (q % 2 == 0) ? q : away; }
    failArg16(fn, "'mode' must be half-up|half-even|half-down|up|down|floor|ceil", line);
}
static Dec16 decRescale16(const Dec16& a, int ns, const std::string& mode, const char* fn, int line) {
    if (ns > 37) failRun16(fn, "precision too large (at most 37 digits)", line);
    Dec16 r; r.s = ns;
    if (ns >= a.s) { i128 m; if (mulOv16(a.m, pow10i16(ns - a.s, fn, line), m)) failRun16(fn, "result too large", line); r.m = m; }
    else r.m = divRound16(a.m, pow10i16(a.s - ns, fn, line), mode, fn, line);
    return r;
}
static void decAlign16(Dec16& a, Dec16& b, const char* fn, int line) {
    const int s = std::max(a.s, b.s); a = decRescale16(a, s, "down", fn, line); b = decRescale16(b, s, "down", fn, line);
}
static std::string modeArg16(const Args& a, size_t i, const char* fn, int line) {
    if (a.size() > i && a[i].type != Value::Type::NIL) return needStr16(a[i], fn, "mode", line);
    return "half-up";
}

} // namespace extra16

void Interpreter::registerNumPlusFractions() {
    using namespace extra16;
    // fraction(a[, b]) -> {n, d} مبسّط؛ a/b إن مُرّر الاثنان. يقبل رقماً أو "3/4" أو "1 1/2" أو "0.75" أو "50%"
    natives["fraction"] = [](Args& a, int line) -> Value {
        expectArgsRange("fraction", a, 1, 2, line);
        Frac16 x = fracArg16(a[0], "fraction", "a", line);
        if (a.size() == 2) {
            Frac16 y = fracArg16(a[1], "fraction", "b", line);
            if (y.n == 0) failArg16("fraction", "division by zero", line);
            x = normFrac16(x.n * y.d, x.d * y.n, "fraction", line);
        }
        return fracVal16(x);
    };
    auto bin = [](const char* nm, int op) -> Fn16 {
        return [nm, op](Args& a, int line) -> Value {
            expectArgs(nm, a, 2, line);
            const Frac16 x = fracArg16(a[0], nm, "a", line), y = fracArg16(a[1], nm, "b", line);
            if (op == 0) return fracVal16(fracAddSub16(x, y, false, nm, line));
            if (op == 1) return fracVal16(fracAddSub16(x, y, true, nm, line));
            if (op == 2) return fracVal16(normFrac16(x.n * y.n, x.d * y.d, nm, line));
            if (y.n == 0) failArg16(nm, "division by zero", line);
            return fracVal16(normFrac16(x.n * y.d, x.d * y.n, nm, line));
        };
    };
    natives["fracAdd"] = bin("fracAdd", 0); natives["fracSub"] = bin("fracSub", 1);
    natives["fracMul"] = bin("fracMul", 2); natives["fracDiv"] = bin("fracDiv", 3);
    natives["fracNeg"] = [](Args& a, int line) -> Value { expectArgs("fracNeg", a, 1, line); Frac16 x = fracArg16(a[0], "fracNeg", "a", line); return fracVal16({-x.n, x.d}); };
    natives["fracAbs"] = [](Args& a, int line) -> Value { expectArgs("fracAbs", a, 1, line); Frac16 x = fracArg16(a[0], "fracAbs", "a", line); return fracVal16({x.n < 0 ? -x.n : x.n, x.d}); };
    natives["fracInv"] = [](Args& a, int line) -> Value {
        expectArgs("fracInv", a, 1, line); Frac16 x = fracArg16(a[0], "fracInv", "a", line);
        if (x.n == 0) failArg16("fracInv", "inverse of zero", line); return fracVal16(normFrac16(x.d, x.n, "fracInv", line));
    };
    natives["fracPow"] = [](Args& a, int line) -> Value {
        expectArgs("fracPow", a, 2, line);
        const Frac16 x = fracArg16(a[0], "fracPow", "a", line); const i64 k = needI16(a[1], "fracPow", "k", line);
        if (std::llabs(k) > 64) failArg16("fracPow", "'k' must be between -64 and 64", line);
        if (k < 0 && x.n == 0) failArg16("fracPow", "zero to a negative power", line);
        Frac16 r{1, 1}; Frac16 base = k < 0 ? Frac16{x.d, x.n} : x; if (base.d < 0) { base.n = -base.n; base.d = -base.d; }
        for (i64 i = 0; i < std::llabs(k); ++i) r = normFrac16(r.n * base.n, r.d * base.d, "fracPow", line);
        return fracVal16(r);
    };
    natives["fracCmp"] = [](Args& a, int line) -> Value {
        expectArgs("fracCmp", a, 2, line);
        const Frac16 x = fracArg16(a[0], "fracCmp", "a", line), y = fracArg16(a[1], "fracCmp", "b", line);
        const i128 l = x.n * y.d, r = y.n * x.d; return N16(l < r ? -1 : (l > r ? 1 : 0));
    };
    natives["fracEq"] = [](Args& a, int line) -> Value {
        expectArgs("fracEq", a, 2, line);
        const Frac16 x = fracArg16(a[0], "fracEq", "a", line), y = fracArg16(a[1], "fracEq", "b", line); return B16(x.n == y.n && x.d == y.d);
    };
    natives["fracToNumber"] = [](Args& a, int line) -> Value {
        expectArgs("fracToNumber", a, 1, line); const Frac16 x = fracArg16(a[0], "fracToNumber", "a", line);
        return N16(static_cast<double>(x.n) / static_cast<double>(x.d));
    };
    natives["fracToString"] = [](Args& a, int line) -> Value {
        expectArgsRange("fracToString", a, 1, 2, line);
        const Frac16 x = fracArg16(a[0], "fracToString", "a", line); const Value* o = optMap16(a, 1, "fracToString", line);
        return S16(fracStr16(x, o && optBool16(get16(*o, "mixed"))));
    };
    natives["fracParts"] = [](Args& a, int line) -> Value {
        expectArgs("fracParts", a, 1, line);
        const Frac16 x = fracArg16(a[0], "fracParts", "a", line);
        auto m = std::make_shared<MapData>(); i128 w = x.n / x.d, r = x.n % x.d; if (r < 0) r = -r;
        put16(m, "whole", N16(static_cast<double>(w))); put16(m, "n", N16(static_cast<double>(r))); put16(m, "d", N16(static_cast<double>(x.d))); put16(m, "negative", B16(x.n < 0));
        return Value::makeMap(m);
    };
    natives["fracIsInt"] = [](Args& a, int line) -> Value { expectArgs("fracIsInt", a, 1, line); return B16(fracArg16(a[0], "fracIsInt", "a", line).d == 1); };
    natives["fracFloor"] = [](Args& a, int line) -> Value { expectArgs("fracFloor", a, 1, line); const Frac16 x = fracArg16(a[0], "fracFloor", "a", line); return N16(static_cast<double>(floorDiv128(x.n, x.d))); };
    natives["fracCeil"] = [](Args& a, int line) -> Value { expectArgs("fracCeil", a, 1, line); const Frac16 x = fracArg16(a[0], "fracCeil", "a", line); return N16(static_cast<double>(-floorDiv128(-x.n, x.d))); };
    natives["fracRound"] = [](Args& a, int line) -> Value {
        expectArgs("fracRound", a, 1, line); const Frac16 x = fracArg16(a[0], "fracRound", "a", line);
        const i128 q = floorDiv128(2 * x.n + x.d, 2 * x.d); // نصف لأعلى
        const i128 away = x.n < 0 && (2 * x.n + x.d) % (2 * x.d) == 0 ? q - 1 : q; // النصف يبتعد عن الصفر
        return N16(static_cast<double>(away));
    };
    natives["fracMediant"] = [](Args& a, int line) -> Value {
        expectArgs("fracMediant", a, 2, line);
        const Frac16 x = fracArg16(a[0], "fracMediant", "a", line), y = fracArg16(a[1], "fracMediant", "b", line);
        return fracVal16(normFrac16(x.n + y.n, x.d + y.d, "fracMediant", line));
    };
    natives["fracSum"] = [](Args& a, int line) -> Value {
        expectArgs("fracSum", a, 1, line);
        if (a[0].type != Value::Type::ARRAY || !a[0].array) failType16("fracSum", "expects an array but got " + a[0].typeName(), line);
        Frac16 t{0, 1}; for (auto& e : *a[0].array) t = fracAddSub16(t, fracArg16(e, "fracSum", "item", line), false, "fracSum", line);
        return fracVal16(t);
    };
    // fracFromNumber(x[, maxDen=1000000]) — أفضل تقريب كسري (كسور متصلة)
    natives["fracFromNumber"] = [](Args& a, int line) -> Value {
        expectArgsRange("fracFromNumber", a, 1, 2, line);
        const double x = needNum16(a[0], "fracFromNumber", "x", line);
        const i64 maxD = a.size() == 2 ? needI16(a[1], "fracFromNumber", "maxDen", line) : 1000000;
        if (!std::isfinite(x)) failArg16("fracFromNumber", "'x' must be finite", line);
        if (maxD < 1) failArg16("fracFromNumber", "'maxDen' must be at least 1", line);
        if (std::fabs(x) > 9007199254740992.0) failArg16("fracFromNumber", "'x' exceeds 2^53", line);
        const bool neg = x < 0; double v = std::fabs(x);
        i128 p0 = 0, q0 = 1, p1 = 1, q1 = 0; double r = v;
        for (int it = 0; it < 64; ++it) {
            const double fl = std::floor(r); const i128 ai = static_cast<i128>(fl);
            const i128 p2 = ai * p1 + p0, q2 = ai * q1 + q0;
            if (q2 > maxD || p2 > kFracMax16) break;
            p0 = p1; q0 = q1; p1 = p2; q1 = q2;
            if (std::fabs(static_cast<double>(p1) / static_cast<double>(q1) - v) < 1e-15 * std::max(1.0, v)) break;
            const double fr = r - fl; if (fr < 1e-18) break; r = 1.0 / fr;
        }
        if (q1 == 0) { p1 = static_cast<i128>(std::round(v)); q1 = 1; }
        return fracVal16(normFrac16(neg ? -p1 : p1, q1, "fracFromNumber", line));
    };
    natives["fracContinued"] = [](Args& a, int line) -> Value {
        expectArgs("fracContinued", a, 1, line);
        Frac16 x = fracArg16(a[0], "fracContinued", "a", line); auto arr = std::make_shared<ArrayData>();
        i128 n = x.n, d = x.d;
        while (d != 0) { const i128 q = floorDiv128(n, d); arr->push_back(N16(static_cast<double>(q))); const i128 r = n - q * d; n = d; d = r; }
        return Value::makeArray(arr);
    };
    natives["fracFromContinued"] = [](Args& a, int line) -> Value {
        expectArgs("fracFromContinued", a, 1, line);
        auto t = numList16(a[0], "fracFromContinued", "terms", line); if (t.empty()) failArg16("fracFromContinued", "empty term list", line);
        i128 n = static_cast<i128>(t.back()), d = 1;
        for (size_t i = t.size() - 1; i-- > 0;) { if (n == 0) failArg16("fracFromContinued", "zero in the tail makes the expansion invalid", line); const i128 nn = static_cast<i128>(t[i]) * n + d; d = n; n = nn; }
        return fracVal16(normFrac16(n, d, "fracFromContinued", line));
    };
}

void Interpreter::registerNumPlusComplex() {
    using namespace extra16;
    natives["complex"] = [](Args& a, int line) -> Value {
        expectArgsRange("complex", a, 1, 2, line);
        if (a.size() == 2) return cxVal16({needNum16(a[0], "complex", "re", line), needNum16(a[1], "complex", "im", line)});
        return cxVal16(cxArg16(a[0], "complex", "z", line));
    };
    auto bin = [](const char* nm, int op) -> Fn16 {
        return [nm, op](Args& a, int line) -> Value {
            expectArgs(nm, a, 2, line);
            const Cx16 x = cxArg16(a[0], nm, "a", line), y = cxArg16(a[1], nm, "b", line);
            if (op == 0) return cxVal16({x.re + y.re, x.im + y.im});
            if (op == 1) return cxVal16({x.re - y.re, x.im - y.im});
            if (op == 2) return cxVal16(cxMul16(x, y));
            return cxVal16(cxDiv16(x, y, nm, line));
        };
    };
    natives["cxAdd"] = bin("cxAdd", 0); natives["cxSub"] = bin("cxSub", 1); natives["cxMul"] = bin("cxMul", 2); natives["cxDiv"] = bin("cxDiv", 3);
    natives["cxNeg"] = [](Args& a, int line) -> Value { expectArgs("cxNeg", a, 1, line); const Cx16 z = cxArg16(a[0], "cxNeg", "z", line); return cxVal16({-z.re, -z.im}); };
    natives["cxConj"] = [](Args& a, int line) -> Value { expectArgs("cxConj", a, 1, line); const Cx16 z = cxArg16(a[0], "cxConj", "z", line); return cxVal16({z.re, -z.im}); };
    natives["cxAbs"] = [](Args& a, int line) -> Value { expectArgs("cxAbs", a, 1, line); const Cx16 z = cxArg16(a[0], "cxAbs", "z", line); return N16(std::hypot(z.re, z.im)); };
    natives["cxArg"] = [](Args& a, int line) -> Value { expectArgs("cxArg", a, 1, line); const Cx16 z = cxArg16(a[0], "cxArg", "z", line); return N16(std::atan2(z.im, z.re)); };
    natives["cxNorm"] = [](Args& a, int line) -> Value { expectArgs("cxNorm", a, 1, line); const Cx16 z = cxArg16(a[0], "cxNorm", "z", line); return N16(z.re * z.re + z.im * z.im); };
    natives["cxReal"] = [](Args& a, int line) -> Value { expectArgs("cxReal", a, 1, line); return N16(cxArg16(a[0], "cxReal", "z", line).re); };
    natives["cxImag"] = [](Args& a, int line) -> Value { expectArgs("cxImag", a, 1, line); return N16(cxArg16(a[0], "cxImag", "z", line).im); };
    natives["cxExp"] = [](Args& a, int line) -> Value { expectArgs("cxExp", a, 1, line); return cxVal16(cxTidy16(cxExp16(cxArg16(a[0], "cxExp", "z", line)))); };
    natives["cxLog"] = [](Args& a, int line) -> Value { expectArgs("cxLog", a, 1, line); return cxVal16(cxTidy16(cxLog16(cxArg16(a[0], "cxLog", "z", line), "cxLog", line))); };
    natives["cxSqrt"] = [](Args& a, int line) -> Value {
        expectArgs("cxSqrt", a, 1, line); const Cx16 z = cxArg16(a[0], "cxSqrt", "z", line);
        const double r = std::hypot(z.re, z.im); Cx16 w{std::sqrt((r + z.re) / 2), std::sqrt((r - z.re) / 2)}; if (z.im < 0) w.im = -w.im;
        return cxVal16(cxTidy16(w));
    };
    natives["cxSin"] = [](Args& a, int line) -> Value { expectArgs("cxSin", a, 1, line); const Cx16 z = cxArg16(a[0], "cxSin", "z", line); return cxVal16(cxTidy16({std::sin(z.re) * std::cosh(z.im), std::cos(z.re) * std::sinh(z.im)})); };
    natives["cxCos"] = [](Args& a, int line) -> Value { expectArgs("cxCos", a, 1, line); const Cx16 z = cxArg16(a[0], "cxCos", "z", line); return cxVal16(cxTidy16({std::cos(z.re) * std::cosh(z.im), -std::sin(z.re) * std::sinh(z.im)})); };
    // cxPow(z, w) — w صحيح صغير ← ضرب متكرر دقيق؛ غير ذلك ← exp(w·log z)
    natives["cxPow"] = [](Args& a, int line) -> Value {
        expectArgs("cxPow", a, 2, line);
        const Cx16 z = cxArg16(a[0], "cxPow", "z", line), w = cxArg16(a[1], "cxPow", "w", line);
        if (w.im == 0 && w.re == std::floor(w.re) && std::fabs(w.re) <= 64) {
            Cx16 base = z; const i64 k = static_cast<i64>(std::fabs(w.re));
            if (w.re < 0) base = cxDiv16({1, 0}, z, "cxPow", line);
            Cx16 r{1, 0}; for (i64 i = 0; i < k; ++i) r = cxMul16(r, base);
            return cxVal16(r);
        }
        if (z.re == 0 && z.im == 0) { if (w.re > 0) return cxVal16({0, 0}); failArg16("cxPow", "zero to a non-positive power", line); }
        return cxVal16(cxTidy16(cxExp16(cxMul16(w, cxLog16(z, "cxPow", line)))));
    };
    natives["cxPolar"] = [](Args& a, int line) -> Value {
        expectArgs("cxPolar", a, 2, line);
        const double r = needNum16(a[0], "cxPolar", "r", line), t = needNum16(a[1], "cxPolar", "theta", line);
        return cxVal16(cxTidy16({r * std::cos(t), r * std::sin(t)}));
    };
    natives["cxToPolar"] = [](Args& a, int line) -> Value {
        expectArgs("cxToPolar", a, 1, line); const Cx16 z = cxArg16(a[0], "cxToPolar", "z", line);
        auto m = std::make_shared<MapData>(); put16(m, "r", N16(std::hypot(z.re, z.im))); put16(m, "theta", N16(std::atan2(z.im, z.re))); return Value::makeMap(m);
    };
    natives["cxToString"] = [](Args& a, int line) -> Value {
        expectArgsRange("cxToString", a, 1, 2, line);
        const int p = a.size() == 2 ? static_cast<int>(needI16(a[1], "cxToString", "places", line)) : -1;
        if (a.size() == 2 && (p < 0 || p > 15)) failArg16("cxToString", "'places' must be between 0 and 15", line);
        return S16(cxStr16(cxArg16(a[0], "cxToString", "z", line), p));
    };
    natives["cxEq"] = [](Args& a, int line) -> Value {
        expectArgsRange("cxEq", a, 2, 3, line);
        const Cx16 x = cxArg16(a[0], "cxEq", "a", line), y = cxArg16(a[1], "cxEq", "b", line); const double eps = a.size() == 3 ? needNum16(a[2], "cxEq", "eps", line) : 0.0;
        return B16(std::fabs(x.re - y.re) <= eps && std::fabs(x.im - y.im) <= eps);
    };
    natives["cxIsReal"] = [](Args& a, int line) -> Value {
        expectArgsRange("cxIsReal", a, 1, 2, line);
        const Cx16 z = cxArg16(a[0], "cxIsReal", "z", line); const double eps = a.size() == 2 ? needNum16(a[1], "cxIsReal", "eps", line) : 0.0; return B16(std::fabs(z.im) <= eps);
    };
    // cxRoots(z, n) -> مصفوفة الجذور النونية (n ≤ 1000)
    natives["cxRoots"] = [](Args& a, int line) -> Value {
        expectArgs("cxRoots", a, 2, line);
        const Cx16 z = cxArg16(a[0], "cxRoots", "z", line); const i64 n = needI16(a[1], "cxRoots", "n", line);
        if (n < 1 || n > 1000) failArg16("cxRoots", "'n' must be between 1 and 1000", line);
        const double r = std::pow(std::hypot(z.re, z.im), 1.0 / static_cast<double>(n)), t = std::atan2(z.im, z.re);
        auto arr = std::make_shared<ArrayData>();
        for (i64 k = 0; k < n; ++k) { const double th = (t + 6.28318530717958647692 * static_cast<double>(k)) / static_cast<double>(n); arr->push_back(cxVal16(cxTidy16({r * std::cos(th), r * std::sin(th)}))); }
        return Value::makeArray(arr);
    };
    natives["cxUnity"] = [](Args& a, int line) -> Value {
        expectArgs("cxUnity", a, 1, line);
        const i64 n = needI16(a[0], "cxUnity", "n", line); if (n < 1 || n > 1000) failArg16("cxUnity", "'n' must be between 1 and 1000", line);
        auto arr = std::make_shared<ArrayData>();
        for (i64 k = 0; k < n; ++k) { const double th = 6.28318530717958647692 * static_cast<double>(k) / static_cast<double>(n); arr->push_back(cxVal16(cxTidy16({std::cos(th), std::sin(th)}))); }
        return Value::makeArray(arr);
    };
}

void Interpreter::registerNumPlusDecimal() {
    using namespace extra16;
    auto bin = [](const char* nm, int op) -> Fn16 {
        return [nm, op](Args& a, int line) -> Value {
            expectArgs(nm, a, 2, line);
            Dec16 x = decArg16(a[0], nm, "a", line), y = decArg16(a[1], nm, "b", line), r;
            if (op == 2) { i128 m; if (mulOv16(x.m, y.m, m) || x.s + y.s > 37) failRun16(nm, "result too large (more than 37 digits)", line); r.m = m; r.s = x.s + y.s; return S16(decStr16(r)); }
            decAlign16(x, y, nm, line); i128 m;
            if (addOv16(x.m, op == 0 ? y.m : -y.m, m)) failRun16(nm, "result too large", line);
            r.m = m; r.s = x.s; return S16(decStr16(r));
        };
    };
    natives["decAdd"] = bin("decAdd", 0); natives["decSub"] = bin("decSub", 1); natives["decMul"] = bin("decMul", 2);
    // decDiv(a, b[, scale=10[, mode="half-up"]])
    natives["decDiv"] = [](Args& a, int line) -> Value {
        expectArgsRange("decDiv", a, 2, 4, line);
        Dec16 x = decArg16(a[0], "decDiv", "a", line), y = decArg16(a[1], "decDiv", "b", line);
        const int sc = a.size() >= 3 && a[2].type != Value::Type::NIL ? static_cast<int>(needI16(a[2], "decDiv", "scale", line)) : 10;
        if (sc < 0 || sc > 30) failArg16("decDiv", "'scale' must be between 0 and 30", line);
        if (y.m == 0) failArg16("decDiv", "division by zero", line);
        i128 num, den; const i128 p1 = pow10i16(y.s + sc, "decDiv", line), p2 = pow10i16(x.s, "decDiv", line);
        if (mulOv16(x.m, p1, num) || mulOv16(y.m, p2, den)) failRun16("decDiv", "operands too large for this scale", line);
        Dec16 r; r.s = sc; r.m = divRound16(num, den, modeArg16(a, 3, "decDiv", line), "decDiv", line);
        return S16(decStr16(r));
    };
    natives["decRound"] = [](Args& a, int line) -> Value {
        expectArgsRange("decRound", a, 1, 3, line);
        const Dec16 x = decArg16(a[0], "decRound", "a", line); const int p = a.size() >= 2 && a[1].type != Value::Type::NIL ? static_cast<int>(needI16(a[1], "decRound", "places", line)) : 0;
        if (p < 0 || p > 37) failArg16("decRound", "'places' must be between 0 and 37", line);
        return S16(decStr16(decRescale16(x, p, modeArg16(a, 2, "decRound", line), "decRound", line)));
    };
    natives["decCmp"] = [](Args& a, int line) -> Value {
        expectArgs("decCmp", a, 2, line);
        Dec16 x = decArg16(a[0], "decCmp", "a", line), y = decArg16(a[1], "decCmp", "b", line); decAlign16(x, y, "decCmp", line);
        return N16(x.m < y.m ? -1 : (x.m > y.m ? 1 : 0));
    };
    natives["decEq"] = [](Args& a, int line) -> Value {
        expectArgs("decEq", a, 2, line);
        Dec16 x = decArg16(a[0], "decEq", "a", line), y = decArg16(a[1], "decEq", "b", line); decAlign16(x, y, "decEq", line); return B16(x.m == y.m);
    };
    natives["decNeg"] = [](Args& a, int line) -> Value { expectArgs("decNeg", a, 1, line); Dec16 x = decArg16(a[0], "decNeg", "a", line); x.m = -x.m; return S16(decStr16(x)); };
    natives["decAbs"] = [](Args& a, int line) -> Value { expectArgs("decAbs", a, 1, line); Dec16 x = decArg16(a[0], "decAbs", "a", line); if (x.m < 0) x.m = -x.m; return S16(decStr16(x)); };
    natives["decSign"] = [](Args& a, int line) -> Value { expectArgs("decSign", a, 1, line); const Dec16 x = decArg16(a[0], "decSign", "a", line); return N16(x.m < 0 ? -1 : (x.m > 0 ? 1 : 0)); };
    natives["decScale"] = [](Args& a, int line) -> Value { expectArgs("decScale", a, 1, line); return N16(decArg16(a[0], "decScale", "a", line).s); };
    natives["decNormalize"] = [](Args& a, int line) -> Value {
        expectArgs("decNormalize", a, 1, line); Dec16 x = decArg16(a[0], "decNormalize", "a", line);
        while (x.s > 0 && x.m % 10 == 0) { x.m /= 10; --x.s; } return S16(decStr16(x));
    };
    natives["decToNumber"] = [](Args& a, int line) -> Value { expectArgs("decToNumber", a, 1, line); return N16(std::strtod(decStr16(decArg16(a[0], "decToNumber", "a", line)).c_str(), nullptr)); };
    natives["decIsValid"] = [](Args& a, int line) -> Value {
        expectArgs("decIsValid", a, 1, line); Dec16 d; std::string e;
        if (a[0].type == Value::Type::NUMBER) return B16(std::isfinite(a[0].number));
        return B16(a[0].type == Value::Type::STRING && decParse16(a[0].str, d, e));
    };
    natives["decSum"] = [](Args& a, int line) -> Value {
        expectArgs("decSum", a, 1, line);
        if (a[0].type != Value::Type::ARRAY || !a[0].array) failType16("decSum", "expects an array but got " + a[0].typeName(), line);
        Dec16 t; for (auto& e : *a[0].array) { Dec16 y = decArg16(e, "decSum", "item", line); decAlign16(t, y, "decSum", line); i128 m; if (addOv16(t.m, y.m, m)) failRun16("decSum", "result too large", line); t.m = m; t.s = y.s; }
        return S16(decStr16(t));
    };
    natives["decPow"] = [](Args& a, int line) -> Value {
        expectArgs("decPow", a, 2, line);
        const Dec16 x = decArg16(a[0], "decPow", "a", line); const i64 k = needI16(a[1], "decPow", "k", line);
        if (k < 0 || k > 64) failArg16("decPow", "'k' must be between 0 and 64", line);
        Dec16 r; r.m = 1; r.s = 0;
        for (i64 i = 0; i < k; ++i) { i128 m; if (mulOv16(r.m, x.m, m) || r.s + x.s > 37) failRun16("decPow", "result too large (more than 37 digits)", line); r.m = m; r.s += x.s; }
        return S16(decStr16(r));
    };
    // decPercent(a, p) — p% من a تماماً بلا تقريب
    natives["decPercent"] = [](Args& a, int line) -> Value {
        expectArgs("decPercent", a, 2, line);
        const Dec16 x = decArg16(a[0], "decPercent", "a", line), p = decArg16(a[1], "decPercent", "p", line); Dec16 r; i128 m;
        if (mulOv16(x.m, p.m, m) || x.s + p.s + 2 > 37) failRun16("decPercent", "result too large", line);
        r.m = m; r.s = x.s + p.s + 2; return S16(decStr16(r));
    };
    // decAllocate(total, parts[, places=2]) — توزيع دقيق (أكبر باقٍ): parts = عدد أو مصفوفة أوزان؛ المجموع = total تماماً
    natives["decAllocate"] = [](Args& a, int line) -> Value {
        expectArgsRange("decAllocate", a, 2, 3, line);
        const Dec16 tot = decArg16(a[0], "decAllocate", "total", line);
        const int places = a.size() == 3 ? static_cast<int>(needI16(a[2], "decAllocate", "places", line)) : 2;
        if (places < 0 || places > 20) failArg16("decAllocate", "'places' must be between 0 and 20", line);
        std::vector<double> w;
        if (a[1].type == Value::Type::NUMBER) { const i64 n = needI16(a[1], "decAllocate", "parts", line); if (n < 1 || n > 100000) failArg16("decAllocate", "'parts' must be between 1 and 100000", line); w.assign(static_cast<size_t>(n), 1.0); }
        else w = numList16(a[1], "decAllocate", "weights", line);
        if (w.empty()) failArg16("decAllocate", "no parts", line);
        double wsum = 0; for (double d : w) { if (d < 0 || !std::isfinite(d)) failArg16("decAllocate", "weights must be finite and non-negative", line); wsum += d; }
        if (wsum <= 0) failArg16("decAllocate", "weights must contain a positive value", line);
        const i128 total = decRescale16(tot, places, "half-up", "decAllocate", line).m; // بالوحدات الصغرى
        // الأوزان كأعداد صحيحة نسبية (مقياس 10^6)
        std::vector<i128> wi; i128 W = 0; for (double d : w) { const i128 v = static_cast<i128>(std::llround(d * 1000000.0)); wi.push_back(v); W += v; }
        if (W <= 0) failArg16("decAllocate", "weights are too small", line);
        const bool neg = total < 0; const i128 T = neg ? -total : total;
        std::vector<i128> share(w.size()), rem(w.size()); i128 given = 0;
        for (size_t i = 0; i < w.size(); ++i) { i128 prod; if (mulOv16(T, wi[i], prod)) failRun16("decAllocate", "total too large", line); share[i] = prod / W; rem[i] = prod % W; given += share[i]; }
        std::vector<size_t> idx(w.size()); std::iota(idx.begin(), idx.end(), 0);
        std::stable_sort(idx.begin(), idx.end(), [&](size_t x, size_t y) { return rem[x] > rem[y]; });
        for (i128 left = T - given, k = 0; left > 0; --left, ++k) share[idx[static_cast<size_t>(static_cast<u64>(k) % idx.size())]] += 1;
        auto arr = std::make_shared<ArrayData>();
        for (size_t i = 0; i < w.size(); ++i) { Dec16 r; r.s = places; r.m = neg ? -share[i] : share[i]; arr->push_back(S16(decStr16(r))); }
        return Value::makeArray(arr);
    };
    // decFormat(a[, {places, mode, group:",", decimal:".", prefix:"", suffix:"", sign:"always"}])
    natives["decFormat"] = [](Args& a, int line) -> Value {
        expectArgsRange("decFormat", a, 1, 2, line);
        Dec16 x = decArg16(a[0], "decFormat", "a", line); const Value* o = optMap16(a, 1, "decFormat", line);
        if (o) {
            if (const Value* p = get16(*o, "places")) { const i64 pl = needI16(*p, "decFormat", "places", line); if (pl < 0 || pl > 37) failArg16("decFormat", "'places' must be between 0 and 37", line); x = decRescale16(x, static_cast<int>(pl), optStr16(get16(*o, "mode"), "decFormat", "mode", "half-up", line), "decFormat", line); }
        }
        const std::string group = o ? optStr16(get16(*o, "group"), "decFormat", "group", "", line) : "", dec = o ? optStr16(get16(*o, "decimal"), "decFormat", "decimal", ".", line) : ".";
        const std::string prefix = o ? optStr16(get16(*o, "prefix"), "decFormat", "prefix", "", line) : "", suffix = o ? optStr16(get16(*o, "suffix"), "decFormat", "suffix", "", line) : "";
        const bool always = o && optStr16(get16(*o, "sign"), "decFormat", "sign", "", line) == "always";
        const bool neg = x.m < 0; Dec16 ab = x; if (neg) ab.m = -ab.m;
        std::string s = decStr16(ab), ip = s, fp; const size_t dot = s.find('.'); if (dot != std::string::npos) { ip = s.substr(0, dot); fp = s.substr(dot + 1); }
        if (!group.empty()) { std::string g; for (size_t i = 0; i < ip.size(); ++i) { if (i && (ip.size() - i) % 3 == 0) g += group; g += ip[i]; } ip = g; }
        return S16(std::string(neg ? "-" : (always && x.m != 0 ? "+" : "")) + prefix + ip + (fp.empty() ? "" : dec + fp) + suffix);
    };
}


// x.method(args) على الأرقام: يُحلّ إلى native باسم "number"+Method (x.round(2) → numberRound(x,2))، أو إلى دالة رياضية
// مسطّحة من قائمة بيضاء (x.sqrt())، أو إلى عائلات frac*/cx*/dec* (x.fracAdd("1/3")) فيُمرَّر الرقم أولاً دائماً.
bool Interpreter::tryNumberMethod(const Value& self, const std::string& m, std::vector<Value>& args, int line, Value& out) {
    if (m == "toString" || m == "str") { out = Value::string(self.toDisplayString()); return true; }
    static const std::set<std::string> plain = {"abs","sqrt","cbrt","floor","ceil","trunc","sign","sin","cos","tan","exp","log","log10","pow","min","max","clamp","lerp","atan2","fraction","complex"};
    std::string name;
    if (!m.empty()) { std::string cap = m; cap[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(cap[0]))); name = "number" + cap; }
    if (m.rfind("number", 0) == 0 && natives.count(m)) name = m; // n.numberIsEven() مقبولة أيضاً
    if (natives.count(name) == 0) {
        const bool fam = m.rfind("frac", 0) == 0 || m.rfind("cx", 0) == 0 || m.rfind("dec", 0) == 0;
        if (plain.count(m) || fam) name = m; else return false;
        if (natives.count(name) == 0) return false;
    }
    std::vector<Value> full; full.reserve(args.size() + 1);
    full.push_back(self); for (auto& a : args) full.push_back(a);
    out = natives[name](full, line);
    return true;
}

void Interpreter::registerNativesNumberPlus() {
    registerNumPlusCore();
    registerNumPlusTheory();
    registerNumPlusBits();
    registerNumPlusVars();
    registerNumPlusSeries();
    registerNumPlusText();
    registerNumPlusFractions();
    registerNumPlusComplex();
    registerNumPlusDecimal();
}

} // namespace rin
