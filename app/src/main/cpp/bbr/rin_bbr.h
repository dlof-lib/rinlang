// ============================================================================
//  rin_bbr.h — BBR: Betaforce Bytecode Rin
//  محرّك ضغط شفّاف للبايتكود والصور والمخرجات، header-only، بلا أي اعتماد خارجي
//  (لا zlib ولا lzma) فيعمل على Android/Termux/Linux/macOS كما هو.
//
//  الحاوية BBR1:
//    "BBR1" | ver(1) | kind(1) | flags(1) | varint origLen | u32 crc32(orig)
//           | varint xformLen | كتل*   ،  الكتلة = method(1) varint raw varint comp bytes
//    kind: 0=خام  1=RBC1 (بايتكود)  2=RVM1 (صورة VM)
//    method: 0=مخزَّن  1=BBR-RC (LZ77 + range coder مثل LZMA مبسّطاً)
//
//  ما يميّزه:
//    • تحويلات عكوسة واعية بالصيغة: RBC1 تُفصل إلى تيارات (ops / operands بفروق / lines بفروق)،
//      وRVM1 تُفكّ حقولها وتُجمَّع المتشابهات، ثم يُضغط الناتج.
//    • «Betaforce»: يجرّب مرشّحين (خام + محوَّل) بالتوازي ويختار الأصغر.
//    • كل ناتج يُفكّ ويُقارَن بالأصل قبل إرجاعه (لا يُرجَع ضغط غير سليم أبداً).
//    • autoDecompress(): يفكّ إن كان BBR ويُرجع البيانات كما هي إن لم يكن
//      ← يُدمَج في أي محمِّل بسطر واحد (شفّاف خلف الكواليس).
// ============================================================================
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <future>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace rin::bbr {

struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

enum Kind : uint8_t { KRaw = 0, KRbc = 1, KRvm = 2 };

constexpr char kMagic[4] = {'B', 'B', 'R', '1'};
constexpr uint8_t kVersion = 1;
constexpr uint64_t kMaxOut = 1ull << 31;   // حدّ أمان ضد قنابل الضغط (2GB)

// ---------------------------------------------------------------- أدوات عامة
inline uint32_t crc32(const uint8_t* p, size_t n) {
    static uint32_t T[256]; static bool init = false;
    if (!init) { for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; T[i] = c; } init = true; }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = T[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
inline uint64_t fnv1a(const char* p, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; ++i) { h ^= static_cast<unsigned char>(p[i]); h *= 1099511628211ULL; }
    return h;
}
inline void putVar(std::string& o, uint64_t v) { while (v >= 0x80) { o.push_back(char(v | 0x80)); v >>= 7; } o.push_back(char(v)); }
inline void putU32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(char((v >> (8 * i)) & 0xFF)); }

struct Cur {   // مؤشر قراءة بحدود صارمة
    const uint8_t* p; size_t n; size_t pos = 0;
    Cur(const void* d, size_t len) : p(static_cast<const uint8_t*>(d)), n(len) {}
    bool ok(size_t k) const { return k <= n - pos; }
    uint8_t u8() { if (!ok(1)) throw Error("truncated"); return p[pos++]; }
    uint32_t u32() { if (!ok(4)) throw Error("truncated"); uint32_t v = 0; for (int i = 3; i >= 0; --i) v = (v << 8) | p[pos + i]; pos += 4; return v; }
    uint64_t var() { uint64_t v = 0; int s = 0; for (;;) { uint8_t b = u8(); v |= uint64_t(b & 0x7F) << s; if (!(b & 0x80)) break; s += 7; if (s > 63) throw Error("bad varint"); } return v; }
    std::string bytes(size_t k) { if (!ok(k)) throw Error("truncated"); std::string s(reinterpret_cast<const char*>(p + pos), k); pos += k; return s; }
};

inline uint32_t zz(int32_t d) { return (uint32_t(d) << 1) ^ uint32_t(d >> 31); }
inline int32_t unzz(uint32_t z) { return int32_t(z >> 1) ^ -int32_t(z & 1); }

// ============================================================ تحويل RBC1
// RBC1: "RBC1" nc ni | nc×(len,bytes) | ni×(op,operand,line) — كلها u32 LE
inline bool rbcForward(const std::string& in, std::string& out) {
    try {
        if (in.size() < 12 || std::memcmp(in.data(), "RBC1", 4) != 0) return false;
        Cur c(in.data(), in.size()); c.pos = 4;
        uint32_t nc = c.u32(), ni = c.u32();
        if (nc > in.size() || uint64_t(ni) * 12 > in.size()) return false;
        std::vector<std::string> cs; cs.reserve(nc);
        for (uint32_t i = 0; i < nc; ++i) { uint32_t l = c.u32(); cs.push_back(c.bytes(l)); }
        if (!c.ok(size_t(ni) * 12) || c.n - c.pos != size_t(ni) * 12) return false;   // لا بقايا
        std::string o; o.reserve(in.size());
        putVar(o, nc); putVar(o, ni);
        for (auto& s : cs) putVar(o, s.size());
        for (auto& s : cs) o += s;
        std::vector<uint32_t> op(ni), ar(ni), ln(ni);
        for (uint32_t i = 0; i < ni; ++i) { op[i] = c.u32(); ar[i] = c.u32(); ln[i] = c.u32(); }
        for (uint32_t i = 0; i < ni; ++i) putVar(o, op[i]);
        std::map<uint32_t, uint32_t> lastArg;
        for (uint32_t i = 0; i < ni; ++i) { uint32_t& pv = lastArg[op[i]]; putVar(o, zz(int32_t(ar[i] - pv))); pv = ar[i]; }
        uint32_t pl = 0;
        for (uint32_t i = 0; i < ni; ++i) { putVar(o, zz(int32_t(ln[i] - pl))); pl = ln[i]; }
        out.swap(o); return true;
    } catch (...) { return false; }
}
inline std::string rbcInverse(const std::string& x) {
    Cur c(x.data(), x.size());
    uint64_t nc = c.var(), ni = c.var();
    if (nc > x.size() || ni > (kMaxOut / 12)) throw Error("bad rbc");
    std::vector<uint64_t> lens(nc);
    for (auto& l : lens) l = c.var();
    std::string o("RBC1"); putU32(o, uint32_t(nc)); putU32(o, uint32_t(ni));
    for (uint64_t l : lens) { putU32(o, uint32_t(l)); o += c.bytes(size_t(l)); }
    std::vector<uint32_t> op(ni), ar(ni), ln(ni);
    for (auto& v : op) v = uint32_t(c.var());
    std::map<uint32_t, uint32_t> lastArg;
    for (uint64_t i = 0; i < ni; ++i) { uint32_t& pv = lastArg[op[i]]; pv += uint32_t(unzz(uint32_t(c.var()))); ar[i] = pv; }
    uint32_t pl = 0;
    for (uint64_t i = 0; i < ni; ++i) { pl += uint32_t(unzz(uint32_t(c.var()))); ln[i] = pl; }
    for (uint64_t i = 0; i < ni; ++i) { putU32(o, op[i]); putU32(o, ar[i]); putU32(o, ln[i]); }
    return o;
}

// ============================================================ تحويل RVM1
// RVM1 | flags name main bytecode n (key,data)* | fnv1a64   (كل نص = u32 len + bytes)
inline bool rvmForward(const std::string& in, std::string& out) {
    try {
        if (in.size() < 4 + 4 + 8 || std::memcmp(in.data(), "RVM1", 4) != 0) return false;
        uint64_t want = 0;
        for (int i = 7; i >= 0; --i) want = (want << 8) | static_cast<unsigned char>(in[in.size() - 8 + i]);
        if (fnv1a(in.data() + 4, in.size() - 12) != want) return false;
        Cur c(in.data(), in.size() - 8); c.pos = 4;
        uint32_t flags = c.u32();
        auto str = [&]() { uint32_t l = c.u32(); return c.bytes(l); };
        std::string name = str(), mainSrc = str(), bc = str();
        uint32_t n = c.u32();
        if (n > in.size()) return false;
        std::vector<std::pair<std::string, std::string>> files;
        for (uint32_t i = 0; i < n; ++i) { std::string k = str(); std::string v = str(); files.emplace_back(std::move(k), std::move(v)); }
        if (c.pos != c.n) return false;
        std::string o;
        putVar(o, flags); putVar(o, n);
        putVar(o, name.size()); o += name;
        putVar(o, mainSrc.size()); o += mainSrc;
        std::string bx;
        if (!bc.empty() && rbcForward(bc, bx)) { o.push_back(1); putVar(o, bx.size()); o += bx; }
        else { o.push_back(0); putVar(o, bc.size()); o += bc; }
        for (auto& f : files) { putVar(o, f.first.size()); o += f.first; }
        for (auto& f : files) { putVar(o, f.second.size()); o += f.second; }
        out.swap(o); return true;
    } catch (...) { return false; }
}
inline std::string rvmInverse(const std::string& x) {
    Cur c(x.data(), x.size());
    uint32_t flags = uint32_t(c.var()); uint64_t n = c.var();
    if (n > x.size()) throw Error("bad rvm");
    auto s = [&]() { uint64_t l = c.var(); if (l > x.size()) throw Error("bad rvm"); return c.bytes(size_t(l)); };
    std::string name = s(), mainSrc = s();
    uint8_t mode = c.u8();
    std::string bc = s();
    if (mode == 1) bc = rbcInverse(bc); else if (mode != 0) throw Error("bad rvm");
    std::vector<std::string> keys, vals;
    for (uint64_t i = 0; i < n; ++i) keys.push_back(s());
    for (uint64_t i = 0; i < n; ++i) vals.push_back(s());
    std::string body; putU32(body, flags);
    for (auto* p : {&name, &mainSrc, &bc}) { putU32(body, uint32_t(p->size())); body += *p; }
    putU32(body, uint32_t(n));
    for (uint64_t i = 0; i < n; ++i) { putU32(body, uint32_t(keys[i].size())); body += keys[i]; putU32(body, uint32_t(vals[i].size())); body += vals[i]; }
    std::string o("RVM1"); o += body;
    uint64_t h = fnv1a(body.data(), body.size());
    for (int i = 0; i < 8; ++i) o.push_back(char((h >> (8 * i)) & 0xFF));
    return o;
}

// ============================================================ المرمِّز: LZ77 + range coder
namespace detail {

struct RcEnc {
    std::string out; uint64_t low = 0; uint32_t range = 0xFFFFFFFFu; uint8_t cache = 0; uint64_t cacheSize = 1;
    void shiftLow() {
        if (uint32_t(low) < 0xFF000000u || (low >> 32) != 0) {
            uint8_t t = cache;
            do { out.push_back(char(uint8_t(t + uint8_t(low >> 32)))); t = 0xFF; } while (--cacheSize);
            cache = uint8_t((low >> 24) & 0xFF);
        }
        ++cacheSize; low = (low & 0x00FFFFFFu) << 8;
    }
    void bit(uint16_t& p, int b) {
        uint32_t bound = (range >> 11) * p;
        if (!b) { range = bound; p += (2048 - p) >> 5; } else { low += bound; range -= bound; p -= p >> 5; }
        while (range < (1u << 24)) { range <<= 8; shiftLow(); }
    }
    void direct(uint32_t v, int n) {
        for (int i = n - 1; i >= 0; --i) { range >>= 1; if ((v >> i) & 1) low += range; while (range < (1u << 24)) { range <<= 8; shiftLow(); } }
    }
    void flush() { for (int i = 0; i < 5; ++i) shiftLow(); }
};
struct RcDec {
    const uint8_t* p; const uint8_t* e; uint32_t range = 0xFFFFFFFFu, code = 0; bool over = false;
    RcDec(const uint8_t* b, const uint8_t* end) : p(b), e(end) {
        if (e - p < 5) throw Error("truncated block");
        ++p; for (int i = 0; i < 4; ++i) code = (code << 8) | *p++;
    }
    uint8_t next() { if (p < e) return *p++; over = true; return 0; }
    int bit(uint16_t& pr) {
        uint32_t bound = (range >> 11) * pr; int b;
        if (code < bound) { range = bound; pr += (2048 - pr) >> 5; b = 0; } else { code -= bound; range -= bound; pr -= pr >> 5; b = 1; }
        if (range < (1u << 24)) { range <<= 8; code = (code << 8) | next(); }
        return b;
    }
    uint32_t direct(int n) {
        uint32_t r = 0;
        for (int i = 0; i < n; ++i) { range >>= 1; uint32_t b = code >= range; if (b) code -= range; r = (r << 1) | b; if (range < (1u << 24)) { range <<= 8; code = (code << 8) | next(); } }
        return r;
    }
};

constexpr int kMinMatch = 3, kMaxMatch = 273;
struct LenCoder { uint16_t c1 = 1024, c2 = 1024, low[4][8], mid[4][8], high[256]; LenCoder() { reset(); }
    void reset() { c1 = c2 = 1024; for (auto& a : low) for (auto& v : a) v = 1024; for (auto& a : mid) for (auto& v : a) v = 1024; for (auto& v : high) v = 1024; } };
struct Model {
    uint16_t isMatch[3][4], isRep[3], slot[4][64], spec[14][32], align[16];
    std::vector<uint16_t> lit;   // 256 سياق × 0x300
    LenCoder mlen, rlen;
    Model() : lit(256 * 0x300) { reset(); }
    void reset() {
        for (auto& a : isMatch) for (auto& v : a) v = 1024;
        for (auto& v : isRep) v = 1024;
        for (auto& a : slot) for (auto& v : a) v = 1024;
        for (auto& a : spec) for (auto& v : a) v = 1024;
        for (auto& v : align) v = 1024;
        std::fill(lit.begin(), lit.end(), uint16_t(1024)); mlen.reset(); rlen.reset();
    }
};

template <class E> inline void encTree(E& e, uint16_t* p, int bits, uint32_t sym) { uint32_t m = 1; for (int i = bits - 1; i >= 0; --i) { int b = (sym >> i) & 1; e.bit(p[m], b); m = (m << 1) | b; } }
template <class D> inline uint32_t decTree(D& d, uint16_t* p, int bits) { uint32_t m = 1; for (int i = 0; i < bits; ++i) m = (m << 1) | d.bit(p[m]); return m - (1u << bits); }
template <class E> inline void encRev(E& e, uint16_t* p, int bits, uint32_t sym) { uint32_t m = 1; for (int i = 0; i < bits; ++i) { int b = (sym >> i) & 1; e.bit(p[m], b); m = (m << 1) | b; } }
template <class D> inline uint32_t decRev(D& d, uint16_t* p, int bits) { uint32_t m = 1, s = 0; for (int i = 0; i < bits; ++i) { int b = d.bit(p[m]); m = (m << 1) | b; s |= uint32_t(b) << i; } return s; }

inline void encLen(RcEnc& e, LenCoder& L, uint32_t l, int ps) {   // l = len-2 ∈ [0,271]
    if (l < 8) { e.bit(L.c1, 0); encTree(e, L.low[ps], 3, l); }
    else if (l < 16) { e.bit(L.c1, 1); e.bit(L.c2, 0); encTree(e, L.mid[ps], 3, l - 8); }
    else { e.bit(L.c1, 1); e.bit(L.c2, 1); encTree(e, L.high, 8, l - 16); }
}
inline uint32_t decLen(RcDec& d, LenCoder& L, int ps) {
    if (!d.bit(L.c1)) return decTree(d, L.low[ps], 3);
    if (!d.bit(L.c2)) return 8 + decTree(d, L.mid[ps], 3);
    return 16 + decTree(d, L.high, 8);
}
inline void encDist(RcEnc& e, Model& m, uint32_t d, int ls) {   // d = المسافة-1
    uint32_t slot;
    if (d < 4) slot = d; else { int n = 31 - __builtin_clz(d); slot = uint32_t(2 * n + ((d >> (n - 1)) & 1)); }
    encTree(e, m.slot[ls], 6, slot);
    if (slot >= 4) {
        int ndb = int(slot >> 1) - 1; uint32_t base = (2u | (slot & 1)) << ndb, rem = d - base;
        if (slot < 14) encRev(e, m.spec[slot], ndb, rem);
        else { e.direct(rem >> 4, ndb - 4); encRev(e, m.align, 4, rem & 15); }
    }
}
inline uint32_t decDist(RcDec& d, Model& m, int ls) {
    uint32_t slot = decTree(d, m.slot[ls], 6);
    if (slot < 4) return slot;
    int ndb = int(slot >> 1) - 1; uint32_t base = (2u | (slot & 1)) << ndb, rem;
    if (slot < 14) rem = decRev(d, m.spec[slot], ndb);
    else { rem = d.direct(ndb - 4) << 4; rem |= decRev(d, m.align, 4); }
    return base + rem;
}

struct Params { int chain, nice, hashBits; bool lazy; };
inline Params paramsFor(int level) {
    switch (std::max(1, std::min(9, level))) {
        case 1: return {4, 16, 16, false};   case 2: return {8, 24, 17, false};
        case 3: return {16, 32, 18, false};  case 4: return {32, 48, 18, true};
        case 5: return {64, 64, 19, true};   case 6: return {128, 96, 20, true};
        case 7: return {256, 128, 20, true}; case 8: return {1024, 200, 20, true};
        default: return {4096, kMaxMatch, 20, true};
    }
}

inline std::string encodeBlock(const uint8_t* d, size_t n, int level) {
    Params P = paramsFor(level);
    auto m = std::make_unique<Model>();
    RcEnc e;
    std::vector<int32_t> head(size_t(1) << P.hashBits, -1), prev(n ? n : 1, -1);
    auto hsh = [&](size_t i) { uint32_t v = uint32_t(d[i]) | (uint32_t(d[i + 1]) << 8) | (uint32_t(d[i + 2]) << 16); return (v * 2654435761u) >> (32 - P.hashBits); };
    size_t inserted = 0;
    auto insertTo = [&](size_t upto) { while (inserted < upto) { if (inserted + 3 <= n) { uint32_t h = hsh(inserted); prev[inserted] = head[h]; head[h] = int32_t(inserted); } ++inserted; } };
    auto mlen = [&](size_t a, size_t b, size_t mx) { size_t l = 0; while (l < mx && d[a + l] == d[b + l]) ++l; return l; };
    uint32_t rep0 = 0; int state = 0;
    struct Cand { size_t len = 0; uint32_t dist = 0; bool rep = false; };
    auto best = [&](size_t i) {
        Cand c; size_t mx = std::min<size_t>(kMaxMatch, n - i);
        if (mx < 2) return c;
        insertTo(i);
        size_t repLen = (i > rep0) ? mlen(i - rep0 - 1, i, mx) : 0;
        size_t bl = 0; uint32_t bd = 0;
        if (mx >= 3) {
            int32_t cand = head[hsh(i)]; int depth = P.chain;
            while (cand >= 0 && depth-- > 0) {
                size_t cp = size_t(cand);
                if (bl >= mx) break;
                if (d[cp + bl] == d[i + bl]) { size_t l = mlen(cp, i, mx); if (l > bl) { bl = l; bd = uint32_t(i - cp - 1); if (l >= size_t(P.nice) || l == mx) break; } }
                cand = prev[cp];
            }
            if (bl == 3 && bd >= 2048) bl = 0;
            if (bl == 4 && bd >= 65536) bl = 0;
        }
        if (repLen >= 2 && repLen + 1 >= bl) { c.len = repLen; c.dist = rep0; c.rep = true; }
        else if (bl >= 3) { c.len = bl; c.dist = bd; }
        return c;
    };
    size_t i = 0;
    while (i < n) {
        int ps = int(i & 3);
        Cand c = best(i);
        if (c.len && P.lazy && c.len < size_t(P.nice) && i + 1 < n) { Cand nx = best(i + 1); if (nx.len > c.len + 1 || (nx.len > c.len && nx.rep && !c.rep)) c.len = 0; }
        if (c.len) {
            e.bit(m->isMatch[state][ps], 1);
            if (c.rep) { e.bit(m->isRep[state], 1); encLen(e, m->rlen, uint32_t(c.len - 2), ps); state = 2; }
            else { e.bit(m->isRep[state], 0); encLen(e, m->mlen, uint32_t(c.len - 2), ps); encDist(e, *m, c.dist, int(std::min<size_t>(c.len - 2, 3))); rep0 = c.dist; state = 1; }
            i += c.len;
        } else {
            e.bit(m->isMatch[state][ps], 0);
            uint16_t* pr = &m->lit[size_t(i ? d[i - 1] : 0) * 0x300]; uint32_t sym = d[i];
            if (state == 0) encTree(e, pr, 8, sym);
            else {
                uint32_t mb = d[i - 1 - rep0], s = 1; bool diff = false;
                for (int k = 7; k >= 0; --k) {
                    int b = (sym >> k) & 1;
                    if (!diff) { int mbit = (mb >> k) & 1; e.bit(pr[((1 + mbit) << 8) + s], b); diff = (mbit != b); }
                    else e.bit(pr[s], b);
                    s = (s << 1) | b;
                }
            }
            state = 0; ++i;
        }
    }
    e.flush();
    return std::move(e.out);
}

inline void decodeBlock(const uint8_t* src, size_t clen, uint8_t* out, size_t n) {
    auto m = std::make_unique<Model>();
    RcDec d(src, src + clen);
    uint32_t rep0 = 0; int state = 0; size_t i = 0;
    while (i < n) {
        int ps = int(i & 3);
        if (d.bit(m->isMatch[state][ps])) {
            size_t len; uint32_t dist;
            if (d.bit(m->isRep[state])) { len = decLen(d, m->rlen, ps) + 2; dist = rep0; state = 2; }
            else { len = decLen(d, m->mlen, ps) + 2; dist = decDist(d, *m, int(std::min<size_t>(len - 2, 3))); rep0 = dist; state = 1; }
            if (size_t(dist) + 1 > i || len > n - i) throw Error("corrupt data (bad match)");
            for (size_t k = 0; k < len; ++k, ++i) out[i] = out[i - dist - 1];
        } else {
            uint16_t* pr = &m->lit[size_t(i ? out[i - 1] : 0) * 0x300]; uint32_t s = 1;
            if (state == 0) { for (int k = 0; k < 8; ++k) s = (s << 1) | d.bit(pr[s]); }
            else {
                uint32_t mb = out[i - 1 - rep0]; bool diff = false;
                for (int k = 7; k >= 0; --k) {
                    int b;
                    if (!diff) { int mbit = (mb >> k) & 1; b = d.bit(pr[((1 + mbit) << 8) + s]); diff = (mbit != b); }
                    else b = d.bit(pr[s]);
                    s = (s << 1) | b;
                }
            }
            out[i++] = uint8_t(s & 0xFF); state = 0;
        }
        if (d.over && i < n) throw Error("corrupt data (truncated)");
    }
}
}  // namespace detail

// ============================================================ واجهة عامة
struct Options {
    int level = 9;          // 1..9
    bool transforms = true; // جرّب تحويلات RBC1/RVM1
    bool tryRaw = true;     // جرّب أيضاً بلا تحويل (Betaforce)
    int threads = 0;        // 0 = تلقائي
};
struct Info { bool valid = false; Kind kind = KRaw; uint64_t origLen = 0, xformLen = 0, compLen = 0; uint32_t crc = 0; uint32_t blocks = 0; };

inline bool isBBR(const void* p, size_t n) { return n >= 12 && std::memcmp(p, kMagic, 4) == 0; }
inline bool isBBR(const std::string& s) { return isBBR(s.data(), s.size()); }

inline size_t blockSizeFor(int level) { return level <= 4 ? (size_t(8) << 20) : (size_t(32) << 20); }

inline std::string encodeContainer(Kind kind, const std::string& orig, const std::string& x, int level) {
    std::string o(kMagic, 4);
    o.push_back(char(kVersion)); o.push_back(char(kind)); o.push_back(0);
    putVar(o, orig.size()); putU32(o, crc32(reinterpret_cast<const uint8_t*>(orig.data()), orig.size()));
    putVar(o, x.size());
    size_t bs = blockSizeFor(level);
    for (size_t off = 0; off < x.size() || (off == 0 && x.empty()); off += bs) {
        size_t n = std::min(bs, x.size() - off);
        std::string c = n ? detail::encodeBlock(reinterpret_cast<const uint8_t*>(x.data()) + off, n, level) : std::string();
        if (n == 0 || c.size() >= n) { o.push_back(0); putVar(o, n); putVar(o, n); o.append(x, off, n); }
        else { o.push_back(1); putVar(o, n); putVar(o, c.size()); o += c; }
        if (x.empty()) break;
    }
    return o;
}

inline Info inspect(const std::string& in) {
    Info r;
    try {
        if (!isBBR(in) || uint8_t(in[4]) != kVersion) return r;
        Cur c(in.data(), in.size()); c.pos = 5;
        r.kind = Kind(c.u8()); c.u8(); r.origLen = c.var(); r.crc = c.u32(); r.xformLen = c.var();
        uint64_t got = 0;
        while (got < r.xformLen || (r.xformLen == 0 && r.blocks == 0)) {
            c.u8(); uint64_t raw = c.var(), cl = c.var(); if (!c.ok(size_t(cl))) return r;
            c.pos += size_t(cl); got += raw; ++r.blocks;
            if (r.xformLen == 0) break;
        }
        r.compLen = in.size(); r.valid = (got == r.xformLen);
    } catch (...) {}
    return r;
}

inline std::string decompress(const std::string& in, uint64_t maxOut = kMaxOut) {
    if (!isBBR(in)) throw Error("not a BBR container");
    if (uint8_t(in[4]) != kVersion) throw Error("unsupported BBR version");
    Cur c(in.data(), in.size()); c.pos = 5;
    Kind kind = Kind(c.u8()); c.u8();
    uint64_t origLen = c.var(); uint32_t crc = c.u32(); uint64_t xl = c.var();
    if (origLen > maxOut || xl > maxOut) throw Error("output exceeds limit");
    std::string x; x.resize(size_t(xl));
    uint64_t got = 0; bool first = true;
    while (got < xl || (xl == 0 && first)) {
        first = false;
        uint8_t method = c.u8(); uint64_t raw = c.var(), cl = c.var();
        if (raw > xl - got || !c.ok(size_t(cl))) throw Error("corrupt container");
        if (method == 0) { if (cl != raw) throw Error("corrupt container"); std::memcpy(&x[size_t(got)], in.data() + c.pos, size_t(raw)); }
        else if (method == 1) { if (raw) detail::decodeBlock(reinterpret_cast<const uint8_t*>(in.data()) + c.pos, size_t(cl), reinterpret_cast<uint8_t*>(&x[size_t(got)]), size_t(raw)); }
        else throw Error("unknown block method");
        c.pos += size_t(cl); got += raw;
        if (xl == 0) break;
    }
    std::string o = kind == KRbc ? rbcInverse(x) : kind == KRvm ? rvmInverse(x) : std::move(x);
    if (o.size() != origLen) throw Error("length mismatch");
    if (crc32(reinterpret_cast<const uint8_t*>(o.data()), o.size()) != crc) throw Error("checksum mismatch");
    return o;
}

// يفكّ إن كان BBR وإلا يُرجع نفسه — للدمج الشفّاف في المحمِّلات.
inline std::string autoDecompress(std::string bytes) { return isBBR(bytes) ? decompress(bytes) : std::move(bytes); }

// Betaforce: يجرّب كل المرشّحين ويُرجع الأصغر (بعد التحقق من العودة للأصل).
inline std::string compress(const std::string& in, const Options& opt = {}) {
    struct Cand { Kind k; std::string x; };
    std::vector<Cand> cands;
    std::string x;
    if (opt.transforms) {
        if (rbcForward(in, x)) cands.push_back({KRbc, std::move(x)});
        else if (rvmForward(in, x)) cands.push_back({KRvm, std::move(x)});
    }
    if (cands.empty() || (opt.tryRaw && opt.level >= 6)) cands.push_back({KRaw, in});
    int lvl = std::max(1, std::min(9, opt.level));
    auto job = [&](const Cand& c) -> std::string {
        std::string out = encodeContainer(c.k, in, c.x, lvl);
        try { if (decompress(out) != in) return {}; } catch (...) { return {}; }
        return out;
    };
    std::vector<std::string> res(cands.size());
    unsigned hw = opt.threads > 0 ? unsigned(opt.threads) : std::max(1u, std::thread::hardware_concurrency());
    if (hw > 1 && cands.size() > 1) {
        std::vector<std::future<std::string>> fs;
        for (auto& c : cands) fs.push_back(std::async(std::launch::async, job, std::cref(c)));
        for (size_t i = 0; i < fs.size(); ++i) res[i] = fs[i].get();
    } else for (size_t i = 0; i < cands.size(); ++i) res[i] = job(cands[i]);
    std::string bestOut;
    for (auto& r : res) if (!r.empty() && (bestOut.empty() || r.size() < bestOut.size())) bestOut = std::move(r);
    if (bestOut.empty()) {   // آخر ملاذ: مخزَّن خام
        bestOut = encodeContainer(KRaw, in, in, 1);
        if (decompress(bestOut) != in) throw Error("internal error: roundtrip failed");
    }
    return bestOut;
}

// تكيّف مع الجهاز: مستوى الضغط حسب حجم الملف والمساحة الحرة وعدد الأنوية.
inline int autoLevel(uint64_t size, double freeRatio = -1.0, unsigned cpus = 0) {
    if (!cpus) cpus = std::max(1u, std::thread::hardware_concurrency());
    int lv = size <= (1u << 20) ? 9 : size <= (8u << 20) ? 8 : size <= (64u << 20) ? 6 : size <= (256u << 20) ? 4 : 3;
    if (cpus == 1 && size > (32u << 20)) lv = std::max(1, lv - 1);
    if (freeRatio >= 0 && freeRatio < 0.10) lv = std::min(9, lv + 2);   // مساحة شحيحة ← ضغط أشد
    return lv;
}

}  // namespace rin::bbr
