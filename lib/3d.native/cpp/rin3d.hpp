// ============================================================================
//  rin3d.hpp — مكتبة 3d بـ C++17 (ترويسة واحدة، بلا اعتماديات)
//
//  مطابقة حرفياً لمكتبة Rin (lib/3d.og.rin) ولنسخة C# (native/cs/Rin3D.cs):
//  نفس الشبكات والتحويلات والكاميرا والتظليل وترتيب الرسم ⇒ نفس SVG بايتاً ببايت
//  (يُفحص بـ tools/3d_check.py). أي تعديل على القواعد يُطبَّق في الطبقات الثلاث.
//
//  الاستعمال:
//      #include "rin3d.hpp"
//      rin3d::Scene s("Main");
//      s.cube("Box").size(2).color("#7C5CFF").position(0, 0, 0).rotation(30, 45, 0);
//      s.sphere("Moon").radius(0.5).color("orange").position(3, 0.6, 0).parent("Box");
//      std::string svg = rin3d::svg(s, {});                 // SVG
//      rin3d::writeBmp(s, {}, "box.bmp");                    // صورة نقطية بلا مكتبات
//      for (auto& f : rin3d::project(s, {}).faces) { ... }   // مضلعات 2D مظلّلة لأي محرّك رسم
//      auto scenes = rin3d::parse(text);                     // نص .r3d (كتل @make بقيم حرفية)
//
//  المحاور: y للأعلى، الدوران بالدرجات X ثم Y ثم Z (R = Rz·Ry·Rx).
// ============================================================================
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace rin3d {

constexpr double PI = 3.141592653589793;
using Vec3 = std::array<double, 3>;

// ---------------------------------------------------------------- قيمة خاصية (رقم/نص/قائمة/منطقي)
struct Val {
    enum Kind { NIL, NUM, STR, LIST, BOOL } kind = NIL;
    double n = 0;
    std::string s;
    std::vector<double> list;
    bool b = false;
    Val() {}
    Val(double x) : kind(NUM), n(x) {}
    Val(int x) : kind(NUM), n(x) {}
    Val(const char* x) : kind(STR), s(x) {}
    Val(std::string x) : kind(STR), s(std::move(x)) {}
    Val(std::vector<double> x) : kind(LIST), list(std::move(x)) {}
    static Val boolean(bool v) { Val r; r.kind = BOOL; r.b = v; return r; }
    bool truthy() const { return kind == BOOL ? b : kind != NIL; }
};

inline Vec3 vec(const Val& v, Vec3 d) {
    if (v.kind == Val::NUM) return {v.n, v.n, v.n};
    if (v.kind == Val::LIST) {
        const auto& l = v.list;
        if (l.empty()) return d;
        if (l.size() == 1) return {l[0], l[0], l[0]};
        if (l.size() == 2) return {l[0], l[1], d[2]};
        return {l[0], l[1], l[2]};
    }
    return d;
}

// ---------------------------------------------------------------- أسماء الأشكال والخصائص (إنجليزي + عربي)
inline std::string kindOf(const std::string& k) {
    static const std::map<std::string, std::string> m = {
        {"cube", "cube"}, {"box", "cube"}, {"sphere", "sphere"}, {"ball", "sphere"}, {"cylinder", "cylinder"},
        {"cone", "cone"}, {"pyramid", "pyramid"}, {"plane", "plane"}, {"floor", "plane"}, {"torus", "torus"},
        {"ring", "torus"}, {"group", "group"}, {"camera", "camera"}, {"light", "light"}, {"scene", "scene"},
        {"مكعب", "cube"}, {"صندوق", "cube"}, {"كرة", "sphere"}, {"أسطوانة", "cylinder"}, {"اسطوانة", "cylinder"},
        {"مخروط", "cone"}, {"هرم", "pyramid"}, {"مستوى", "plane"}, {"أرضية", "plane"}, {"حلقة", "torus"},
        {"مجموعة", "group"}, {"كاميرا", "camera"}, {"ضوء", "light"}, {"مشهد", "scene"}};
    auto it = m.find(k);
    return it == m.end() ? k : it->second;
}
inline std::string keyOf(const std::string& k) {
    static const std::map<std::string, std::string> m = {
        {"حجم", "size"}, {"لون", "color"}, {"موضع", "position"}, {"مكان", "position"}, {"دوران", "rotation"},
        {"تحجيم", "scale"}, {"مقياس", "scale"}, {"نصف_قطر", "radius"}, {"قطر", "radius"}, {"ارتفاع", "height"},
        {"عرض", "width"}, {"عمق", "depth"}, {"مقاطع", "segments"}, {"حلقات", "rings"}, {"سماكة", "tube"},
        {"لف", "spin"}, {"ظاهر", "visible"}, {"شفافية", "opacity"}, {"حواف", "wire"}, {"خلفية", "background"},
        {"هدف", "target"}, {"مسافة", "distance"}, {"زاوية", "yaw"}, {"ميل", "pitch"}, {"مجال", "fov"},
        {"اتجاه", "direction"}, {"شدة", "intensity"}, {"محيط", "ambient"}, {"عنوان", "title"}, {"شبكة", "grid"},
        {"pos", "position"}, {"rot", "rotation"}, {"colour", "color"}, {"r", "radius"}, {"h", "height"},
        {"w", "width"}, {"d", "depth"}};
    auto it = m.find(k);
    return it == m.end() ? k : it->second;
}

// ---------------------------------------------------------------- الألوان
inline std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline const std::map<std::string, std::string>& colorNames() {
    static const std::map<std::string, std::string> m = {
        {"white", "#FFFFFF"}, {"black", "#111111"}, {"gray", "#8A8F98"}, {"red", "#EF4444"}, {"orange", "#F97316"},
        {"yellow", "#FACC15"}, {"green", "#22C55E"}, {"teal", "#14B8A6"}, {"cyan", "#22D3EE"}, {"blue", "#3B82F6"},
        {"indigo", "#6366F1"}, {"purple", "#7C5CFF"}, {"pink", "#EC4899"}, {"brown", "#92400E"}, {"gold", "#D4A017"},
        {"أبيض", "#FFFFFF"}, {"أسود", "#111111"}, {"رمادي", "#8A8F98"}, {"أحمر", "#EF4444"}, {"برتقالي", "#F97316"},
        {"أصفر", "#FACC15"}, {"أخضر", "#22C55E"}, {"فيروزي", "#14B8A6"}, {"سماوي", "#22D3EE"}, {"أزرق", "#3B82F6"},
        {"نيلي", "#6366F1"}, {"بنفسجي", "#7C5CFF"}, {"وردي", "#EC4899"}, {"بني", "#92400E"}, {"ذهبي", "#D4A017"}};
    return m;
}
inline int hexv(char c) { c = (char)std::tolower((unsigned char)c); const char* h = "0123456789abcdef"; for (int i = 0; i < 16; ++i) if (h[i] == c) return i; return -1; }

inline Vec3 rgb(const Val& c) {
    const Vec3 dflt = {124, 92, 255};
    if (c.kind == Val::LIST && c.list.size() >= 3) return {c.list[0], c.list[1], c.list[2]};
    if (c.kind != Val::STR) return dflt;
    std::string s = c.s;
    auto& names = colorNames();
    if (names.count(s)) s = names.at(s);
    if (names.count(lower(s))) s = names.at(lower(s));
    if (!s.empty() && s[0] == '#') s = s.substr(1, 6);
    if (s.size() == 3) {
        int a = hexv(s[0]), b = hexv(s[1]), d = hexv(s[2]);
        if (a < 0 || b < 0 || d < 0) return dflt;
        return {a * 17.0, b * 17.0, d * 17.0};
    }
    if (s.size() != 6) return dflt;
    Vec3 out{};
    for (int i = 0; i < 3; ++i) {
        int hi = hexv(s[i * 2]), lo = hexv(s[i * 2 + 1]);
        if (hi < 0 || lo < 0) return dflt;
        out[i] = hi * 16 + lo;
    }
    return out;
}
inline double clamp(double x, double a, double b) { return x < a ? a : (x > b ? b : x); }
inline std::string hex2(double v) {
    long n = (long)std::floor(clamp(v, 0, 255) + 0.5);
    if (n > 255) n = 255;
    const char* H = "0123456789ABCDEF";
    return std::string() + H[n / 16] + H[n % 16];
}
inline std::string hex(const Vec3& c) { return "#" + hex2(c[0]) + hex2(c[1]) + hex2(c[2]); }

// لون من HSL (h بالدرجات، s وl من 0 إلى 100)
inline std::string hsl(double h, double s, double l) {
    double hh = h - std::floor(h / 360) * 360, ss = clamp(s, 0, 100) / 100, ll = clamp(l, 0, 100) / 100;
    double c = (1 - std::fabs(2 * ll - 1)) * ss, hp = hh / 60;
    double x = c * (1 - std::fabs(hp - std::floor(hp / 2) * 2 - 1));
    double r = 0, g = 0, b = 0;
    if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; } else if (hp < 3) { g = c; b = x; }
    else if (hp < 4) { g = x; b = c; } else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
    double m = ll - c / 2;
    return hex({(r + m) * 255, (g + m) * 255, (b + m) * 255});
}

// ---------------------------------------------------------------- أرقام النص (منزلة / ثلاث منازل) — مطابقة لـ Rin
inline std::string intStr(double v) { std::ostringstream o; o << (long long)v; return o.str(); }
inline std::string n1(double x) {
    double v = std::floor(x * 10 + 0.5);
    bool neg = v < 0;
    if (neg) v = 0 - v;
    double ip = std::floor(v / 10), fp = v - ip * 10;
    std::string s = intStr(ip);
    if (fp != 0) s += "." + intStr(fp);
    return neg ? "-" + s : s;
}
inline std::string n3(double x) {
    double v = std::floor(x * 1000 + 0.5);
    bool neg = v < 0;
    if (neg) v = 0 - v;
    double ip = std::floor(v / 1000), fp = v - ip * 1000;
    std::string s = intStr(ip);
    if (fp != 0) {
        std::string f = intStr(fp);
        while (f.size() < 3) f = "0" + f;
        while (!f.empty() && f.back() == '0') f.pop_back();
        s += "." + f;
    }
    return neg ? "-" + s : s;
}

// ---------------------------------------------------------------- متجهات وتحويلات
inline Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
inline Vec3 norm(const Vec3& a) {
    double l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    if (l < 0.000000001) return {0, 0, 0};
    return {a[0] / l, a[1] / l, a[2] / l};
}
using Mat = std::array<double, 12>;  // [m00 m01 m02 m10 m11 m12 m20 m21 m22 tx ty tz]
inline Mat localMat(const Vec3& pos, const Vec3& rot, const Vec3& scl) {
    double ax = rot[0] * PI / 180, ay = rot[1] * PI / 180, az = rot[2] * PI / 180;
    double cx = std::cos(ax), sx = std::sin(ax), cy = std::cos(ay), sy = std::sin(ay), cz = std::cos(az), sz = std::sin(az);
    double m00 = cz * cy, m01 = cz * sy * sx - sz * cx, m02 = cz * sy * cx + sz * sx;
    double m10 = sz * cy, m11 = sz * sy * sx + cz * cx, m12 = sz * sy * cx - cz * sx;
    double m20 = 0 - sy, m21 = cy * sx, m22 = cy * cx;
    return {m00 * scl[0], m01 * scl[1], m02 * scl[2], m10 * scl[0], m11 * scl[1], m12 * scl[2],
            m20 * scl[0], m21 * scl[1], m22 * scl[2], pos[0], pos[1], pos[2]};
}
inline Mat compose(const Mat& p, const Mat& l) {
    return {p[0] * l[0] + p[1] * l[3] + p[2] * l[6], p[0] * l[1] + p[1] * l[4] + p[2] * l[7], p[0] * l[2] + p[1] * l[5] + p[2] * l[8],
            p[3] * l[0] + p[4] * l[3] + p[5] * l[6], p[3] * l[1] + p[4] * l[4] + p[5] * l[7], p[3] * l[2] + p[4] * l[5] + p[5] * l[8],
            p[6] * l[0] + p[7] * l[3] + p[8] * l[6], p[6] * l[1] + p[7] * l[4] + p[8] * l[7], p[6] * l[2] + p[7] * l[5] + p[8] * l[8],
            p[0] * l[9] + p[1] * l[10] + p[2] * l[11] + p[9], p[3] * l[9] + p[4] * l[10] + p[5] * l[11] + p[10],
            p[6] * l[9] + p[7] * l[10] + p[8] * l[11] + p[11]};
}
inline Vec3 xform(const Mat& m, const Vec3& v) {
    return {m[0] * v[0] + m[1] * v[1] + m[2] * v[2] + m[9], m[3] * v[0] + m[4] * v[1] + m[5] * v[2] + m[10],
            m[6] * v[0] + m[7] * v[1] + m[8] * v[2] + m[11]};
}

// ---------------------------------------------------------------- الشبكات
struct Mesh { std::vector<Vec3> v; std::vector<std::vector<int>> f; bool two = false; };

inline Mesh boxMesh(double w, double h, double d) {
    double x = w / 2, y = h / 2, z = d / 2;
    Mesh m;
    m.v = {{0 - x, 0 - y, 0 - z}, {x, 0 - y, 0 - z}, {0 - x, y, 0 - z}, {x, y, 0 - z}, {0 - x, 0 - y, z}, {x, 0 - y, z}, {0 - x, y, z}, {x, y, z}};
    m.f = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7}, {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}};
    return m;
}
inline Mesh sphereMesh(double r, int seg, int rings) {
    Mesh m;
    m.v.push_back({0, r, 0});
    for (int i = 1; i < rings; ++i) {
        double ph = PI * i / rings, y = r * std::cos(ph), rr = r * std::sin(ph);
        for (int j = 0; j < seg; ++j) { double th = 2 * PI * j / seg; m.v.push_back({rr * std::sin(th), y, rr * std::cos(th)}); }
    }
    m.v.push_back({0, 0 - r, 0});
    int bot = (int)m.v.size() - 1;
    for (int j = 0; j < seg; ++j) m.f.push_back({0, 1 + j, 1 + (j + 1) % seg});
    for (int i = 1; i < rings - 1; ++i) {
        int a = 1 + (i - 1) * seg, b = 1 + i * seg;
        for (int j = 0; j < seg; ++j) { int jn = (j + 1) % seg; m.f.push_back({b + j, b + jn, a + jn, a + j}); }
    }
    int last = 1 + (rings - 2) * seg;
    for (int j = 0; j < seg; ++j) m.f.push_back({bot, last + (j + 1) % seg, last + j});
    return m;
}
inline Mesh lathe(double rBot, double rTop, double h, int seg, double offDeg) {
    Mesh m;
    double off = offDeg * PI / 180;
    for (int j = 0; j < seg; ++j) { double th = 2 * PI * j / seg + off; m.v.push_back({rBot * std::sin(th), 0 - h / 2, rBot * std::cos(th)}); }
    if (rTop > 0) {
        for (int j = 0; j < seg; ++j) { double th = 2 * PI * j / seg + off; m.v.push_back({rTop * std::sin(th), h / 2, rTop * std::cos(th)}); }
        for (int j = 0; j < seg; ++j) { int jn = (j + 1) % seg; m.f.push_back({j, jn, seg + jn, seg + j}); }
        std::vector<int> cap;
        for (int j = 0; j < seg; ++j) cap.push_back(seg + j);
        m.f.push_back(cap);
    } else {
        m.v.push_back({0, h / 2, 0});
        for (int j = 0; j < seg; ++j) m.f.push_back({j, (j + 1) % seg, seg});
    }
    std::vector<int> base;
    for (int j = seg - 1; j >= 0; --j) base.push_back(j);
    m.f.push_back(base);
    return m;
}
inline Mesh torusMesh(double R, double r, int seg, int tube) {
    Mesh m;
    for (int i = 0; i < seg; ++i) {
        double th = 2 * PI * i / seg, st = std::sin(th), ct = std::cos(th);
        for (int j = 0; j < tube; ++j) { double ph = 2 * PI * j / tube, k = R + r * std::cos(ph); m.v.push_back({k * st, r * std::sin(ph), k * ct}); }
    }
    for (int i = 0; i < seg; ++i) {
        int ni = (i + 1) % seg;
        for (int j = 0; j < tube; ++j) { int nj = (j + 1) % tube; m.f.push_back({i * tube + j, ni * tube + j, ni * tube + nj, i * tube + nj}); }
    }
    return m;
}
// مستوى مقسوم إلى بلاطات (≈ وحدة لكل بلاطة، حتى 16×16) كي يصحّ ترتيب الرسم مع ما فوقه
inline Mesh planeMesh(double w, double d) {
    Mesh m;
    int nx = (int)clamp(0 - std::floor(0 - w), 1, 16), nz = (int)clamp(0 - std::floor(0 - d), 1, 16);
    for (int j = 0; j <= nz; ++j)
        for (int i = 0; i <= nx; ++i) m.v.push_back({0 - w / 2 + w * i / nx, 0, d / 2 - d * j / nz});
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) { int a = j * (nx + 1) + i; m.f.push_back({a, a + 1, a + nx + 2, a + nx + 1}); }
    m.two = true;
    return m;
}

// ---------------------------------------------------------------- المجسّم (بواجهة سلسة)
struct Object {
    std::string kind, name, parentName;
    Vec3 pos{0, 0, 0}, rot{0, 0, 0}, scl{1, 1, 1}, spinV{0, 0, 0};
    Val col = Val("#7C5CFF");
    bool visible = true, wireOn = false;
    double alpha = 1;
    std::map<std::string, Val> props;   // size, radius, height, width, depth, segments, rings, tube ...

    Object& set(const std::string& k0, const Val& v) {
        std::string k = keyOf(k0);
        if (k == "position") pos = vec(v, {0, 0, 0});
        else if (k == "rotation") rot = vec(v, {0, 0, 0});
        else if (k == "spin") spinV = vec(v, {0, 0, 0});
        else if (k == "scale") scl = vec(v, {1, 1, 1});
        else if (k == "parent") parentName = v.s;
        else if (k == "color") col = v;
        else if (k == "visible") visible = v.truthy();
        else if (k == "wire") wireOn = v.truthy();
        else if (k == "opacity") alpha = v.kind == Val::NUM ? v.n : 1;
        else props[k] = v;
        return *this;
    }
    double num(const std::string& k, double d) const {
        auto it = props.find(k);
        if (it == props.end() || it->second.kind == Val::NIL) return d;
        if (it->second.kind == Val::LIST) return it->second.list.empty() ? d : it->second.list[0];
        return it->second.kind == Val::NUM ? it->second.n : d;
    }
    bool has(const std::string& k) const { auto it = props.find(k); return it != props.end() && it->second.kind != Val::NIL; }

    // واجهة سلسة
    Object& size(double s) { return set("size", s); }
    Object& size(double w, double h, double d) { return set("size", std::vector<double>{w, h, d}); }
    Object& radius(double r) { return set("radius", r); }
    Object& height(double h) { return set("height", h); }
    Object& tube(double t) { return set("tube", t); }
    Object& segments(int n) { return set("segments", n); }
    Object& rings(int n) { return set("rings", n); }
    Object& color(const std::string& c) { return set("color", c); }
    Object& position(double x, double y, double z) { pos = {x, y, z}; return *this; }
    Object& rotation(double x, double y, double z) { rot = {x, y, z}; return *this; }
    Object& scale(double x, double y, double z) { scl = {x, y, z}; return *this; }
    Object& spin(double x, double y, double z) { spinV = {x, y, z}; return *this; }
    Object& parent(const std::string& p) { parentName = p; return *this; }
    Object& opacity(double a) { alpha = a; return *this; }
    Object& wire(bool w = true) { wireOn = w; return *this; }
    Object& hidden(bool h = true) { visible = !h; return *this; }
};

inline Vec3 size3(const Object& o, double d) {
    Vec3 base = {d, d, d};
    auto it = o.props.find("size");
    if (it != o.props.end()) base = vec(it->second, base);
    return {o.num("width", base[0]), o.num("height", base[1]), o.num("depth", base[2])};
}
inline int imax(int a, int b) { return a > b ? a : b; }

// شبكة المجسّم المحلية — فارغة (f فارغة) لما لا يُرسم
inline Mesh mesh(const Object& o) {
    const std::string& k = o.kind;
    if (k == "cube") { Vec3 s = size3(o, 1); return boxMesh(s[0], s[1], s[2]); }
    if (k == "sphere") return sphereMesh(o.num("radius", o.num("size", 2) / 2), imax(3, (int)std::floor(o.num("segments", 24))), imax(2, (int)std::floor(o.num("rings", 14))));
    if (k == "cylinder") { double r = o.num("radius", 0.5); return lathe(r, r, o.num("height", 2), imax(3, (int)std::floor(o.num("segments", 24))), 0); }
    if (k == "cone") return lathe(o.num("radius", 0.7), 0, o.num("height", 1.5), imax(3, (int)std::floor(o.num("segments", 24))), 0);
    if (k == "pyramid") { double s = o.num("size", 1.5); return lathe(s * 0.7071067811865476, 0, o.num("height", s), 4, 45); }
    if (k == "plane") { Vec3 s = size3(o, 10); return planeMesh(s[0], s[2]); }
    if (k == "torus") return torusMesh(o.num("radius", 1), o.num("tube", 0.3), imax(3, (int)std::floor(o.num("segments", 24))), imax(3, (int)std::floor(o.num("rings", 12))));
    return Mesh{};
}

// ---------------------------------------------------------------- المشهد
struct Camera { double yaw = 35, pitch = 25, distance = 0, fov = 50; bool hasTarget = false; Vec3 target{0, 0, 0}; };
struct Light { Vec3 direction{-0.5, 1, 0.8}; double intensity = 0.75, ambient = 0.35; };

struct Scene {
    std::string name, title, background = "#0F1222";
    bool grid = true;
    Camera camera;
    Light light;
    std::vector<std::unique_ptr<Object>> objects;

    explicit Scene(std::string n = "main") : name(n), title(n) {}

    Object* get(const std::string& n) const {
        Object* found = nullptr;
        for (auto& o : objects) if (o->name == n) found = o.get();
        return found;
    }
    void remove(const std::string& n) {
        objects.erase(std::remove_if(objects.begin(), objects.end(), [&](const std::unique_ptr<Object>& o) { return o->name == n; }), objects.end());
    }
    Object& make(const std::string& kind, const std::string& n) {
        remove(n);
        auto o = std::make_unique<Object>();
        o->kind = kindOf(kind);
        o->name = n;
        objects.push_back(std::move(o));
        return *objects.back();
    }
    Object& cube(const std::string& n) { return make("cube", n); }
    Object& sphere(const std::string& n) { return make("sphere", n); }
    Object& cylinder(const std::string& n) { return make("cylinder", n); }
    Object& cone(const std::string& n) { return make("cone", n); }
    Object& pyramid(const std::string& n) { return make("pyramid", n); }
    Object& plane(const std::string& n) { return make("plane", n); }
    Object& torus(const std::string& n) { return make("torus", n); }
    Object& group(const std::string& n) { return make("group", n); }

    void set(const std::string& k0, const Val& v) {
        std::string k = keyOf(k0);
        if (k == "background") background = v.s;
        else if (k == "title") title = v.s;
        else if (k == "grid") grid = v.truthy();
        else if (k == "name") name = v.s;
    }
    void setCamera(const std::string& k0, const Val& v) {
        std::string k = keyOf(k0);
        if (k == "yaw") camera.yaw = v.n;
        else if (k == "pitch") camera.pitch = v.n;
        else if (k == "distance") camera.distance = v.n;
        else if (k == "fov") camera.fov = v.n;
        else if (k == "target") { camera.hasTarget = v.kind != Val::NIL; camera.target = vec(v, {0, 0, 0}); }
    }
    void setLight(const std::string& k0, const Val& v) {
        std::string k = keyOf(k0);
        if (k == "direction") light.direction = vec(v, {-0.5, 1, 0.8});
        else if (k == "intensity") light.intensity = v.n;
        else if (k == "ambient") light.ambient = v.n;
    }
};

inline Mat worldMat(const Scene& s, const Object& o, double t, int depth) {
    Vec3 r = {o.rot[0] + o.spinV[0] * t, o.rot[1] + o.spinV[1] * t, o.rot[2] + o.spinV[2] * t};
    Mat m = localMat(o.pos, r, o.scl);
    if (!o.parentName.empty() && depth < 32) {
        if (Object* p = s.get(o.parentName)) m = compose(worldMat(s, *p, t, depth + 1), m);
    }
    return m;
}
inline bool isVisible(const Scene& s, const Object& o, int depth) {
    if (!o.visible) return false;
    if (!o.parentName.empty() && depth < 32) { if (Object* p = s.get(o.parentName)) return isVisible(s, *p, depth + 1); }
    return true;
}

struct WorldFace { std::vector<Vec3> pts; Vec3 rgb; bool two, wire; double opacity; std::string obj; };

// كل الأوجه في إحداثيات العالم عند الزمن t
inline std::vector<WorldFace> faces(const Scene& s, double t) {
    std::vector<WorldFace> out;
    for (auto& op : s.objects) {
        const Object& o = *op;
        if (!isVisible(s, o, 0)) continue;
        Mesh m = mesh(o);
        if (m.f.empty()) continue;
        Mat w = worldMat(s, o, t, 0);
        std::vector<Vec3> wv;
        for (auto& v : m.v) wv.push_back(xform(w, v));
        Vec3 c = rgb(o.col);
        for (auto& f : m.f) {
            WorldFace F{{}, c, m.two, o.wireOn, o.alpha, o.name};
            for (int i : f) F.pts.push_back(wv[i]);
            out.push_back(std::move(F));
        }
    }
    return out;
}

// ---------------------------------------------------------------- الإسقاط والتظليل
struct RenderOptions {
    double width = 480, height = 360, time = 0;
    double yaw = NAN, pitch = NAN, distance = NAN, fov = NAN;
    bool hasTarget = false; Vec3 target{0, 0, 0};
    int grid = -1;          // -1 = حسب المشهد
    bool wire = false;
    std::string background; // فارغ = حسب المشهد
};
struct CameraState { double yaw, pitch, fov, distance; Vec3 target, eye, f, r, u; };
struct Face2D { std::vector<std::array<double, 2>> pts; Vec3 fill; bool hasEdge; Vec3 edge; double opacity, depth; int idx; std::string obj; };
struct Projection { std::vector<Face2D> faces; CameraState camera; double width, height, focal; int total; };

inline CameraState resolveCamera(const Scene& s, const std::vector<WorldFace>& fs, const RenderOptions& o) {
    const Camera& c = s.camera;
    double yaw = std::isnan(o.yaw) ? c.yaw : o.yaw;
    double pitch = clamp(std::isnan(o.pitch) ? c.pitch : o.pitch, -89, 89);
    double fov = clamp(std::isnan(o.fov) ? c.fov : o.fov, 10, 150);
    bool hasT = o.hasTarget || c.hasTarget;
    Vec3 target = o.hasTarget ? o.target : c.target;
    double dist = std::isnan(o.distance) ? c.distance : o.distance;
    if (!hasT || dist <= 0) {
        Vec3 mn{0, 0, 0}, mx{0, 0, 0};
        bool first = true;
        for (auto& f : fs) for (auto& p : f.pts) {
            if (first) { mn = p; mx = p; first = false; }
            else for (int k = 0; k < 3; ++k) { mn[k] = std::min(mn[k], p[k]); mx[k] = std::max(mx[k], p[k]); }
        }
        if (!hasT) target = {(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2};
        if (dist <= 0) {
            double r = 0;
            for (auto& f : fs) for (auto& p : f.pts) { Vec3 d = sub(p, target); double l = std::sqrt(dot(d, d)); if (l > r) r = l; }
            if (r < 0.5) r = 0.5;
            dist = r / std::sin(fov * PI / 360) * 1.2;
        }
    }
    double ya = yaw * PI / 180, pa = pitch * PI / 180;
    Vec3 eye = {target[0] + dist * std::cos(pa) * std::sin(ya), target[1] + dist * std::sin(pa), target[2] + dist * std::cos(pa) * std::cos(ya)};
    Vec3 fw = norm(sub(target, eye));
    Vec3 rt = norm(cross(fw, {0, 1, 0}));
    if (dot(rt, rt) < 0.5) rt = {1, 0, 0};
    Vec3 up = cross(rt, fw);
    return {yaw, pitch, fov, dist, target, eye, fw, rt, up};
}

inline Projection project(const Scene& s, const RenderOptions& o) {
    double W = o.width, H = o.height;
    auto fs = faces(s, o.time);
    CameraState cam = resolveCamera(s, fs, o);
    Vec3 L = norm(s.light.direction);
    double amb = s.light.ambient, inten = s.light.intensity;
    double focal = (H / 2) / (std::sin(cam.fov * PI / 360) / std::cos(cam.fov * PI / 360));
    std::vector<Face2D> out;
    int idx = 0;
    for (auto& f : fs) {
        bool ok = true;
        std::vector<std::array<double, 2>> p2;
        double dsum = 0;
        for (auto& p : f.pts) {
            Vec3 d = sub(p, cam.eye);
            double cz = dot(d, cam.f);
            if (cz < 0.05) ok = false;
            else { p2.push_back({W / 2 + dot(d, cam.r) * focal / cz, H / 2 - dot(d, cam.u) * focal / cz}); dsum = dsum + cz; }
        }
        if (ok) {
            Vec3 n = norm(cross(sub(f.pts[1], f.pts[0]), sub(f.pts[2], f.pts[0])));
            bool facing = dot(n, sub(cam.eye, f.pts[0])) > 0;
            if (!facing && f.two) { n = {0 - n[0], 0 - n[1], 0 - n[2]}; facing = true; }
            if (facing) {
                double k = amb + inten * std::max(0.0, dot(n, L));
                Vec3 fill = {std::min(255.0, f.rgb[0] * k), std::min(255.0, f.rgb[1] * k), std::min(255.0, f.rgb[2] * k)};
                bool e = f.wire || o.wire;
                out.push_back({p2, fill, e, {fill[0] * 0.55, fill[1] * 0.55, fill[2] * 0.55}, f.opacity, dsum / f.pts.size(), idx, f.obj});
            }
        }
        ++idx;
    }
    std::stable_sort(out.begin(), out.end(), [](const Face2D& a, const Face2D& b) {
        return a.depth > b.depth || (a.depth == b.depth && a.idx < b.idx);
    });
    return {out, cam, W, H, focal, (int)fs.size()};
}

// ---------------------------------------------------------------- SVG
inline std::string gridLine(const Projection& pr, const Vec3& a, const Vec3& b) {
    const CameraState& c = pr.camera;
    Vec3 da = sub(a, c.eye), db = sub(b, c.eye);
    double za = dot(da, c.f), zb = dot(db, c.f);
    if (za < 0.05 || zb < 0.05) return "";
    double W = pr.width, H = pr.height, fo = pr.focal;
    return "<line x1=\"" + n1(W / 2 + dot(da, c.r) * fo / za) + "\" y1=\"" + n1(H / 2 - dot(da, c.u) * fo / za) +
           "\" x2=\"" + n1(W / 2 + dot(db, c.r) * fo / zb) + "\" y2=\"" + n1(H / 2 - dot(db, c.u) * fo / zb) + "\"/>";
}
inline std::string gridSvg(const Projection& pr) {
    const CameraState& c = pr.camera;
    double n = std::floor(c.distance * 0.6) + 1;
    if (n > 20) n = 20;
    double cx = std::floor(c.target[0] + 0.5), cz0 = std::floor(c.target[2] + 0.5);
    std::string o = "<g stroke=\"#8A93AB\" stroke-opacity=\"0.22\" stroke-width=\"1\">";
    for (double i = 0 - n; i <= n; i = i + 1) {
        o += gridLine(pr, {cx + i, 0, cz0 - n}, {cx + i, 0, cz0 + n});
        o += gridLine(pr, {cx - n, 0, cz0 + i}, {cx + n, 0, cz0 + i});
    }
    return o + "</g>";
}

inline std::string svg(const Scene& s, const RenderOptions& opts) {
    Projection pr = project(s, opts);
    double W = pr.width, H = pr.height;
    std::string bg = hex(rgb(Val(opts.background.empty() ? s.background : opts.background)));
    std::string o = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + n1(W) + "\" height=\"" + n1(H) + "\" viewBox=\"0 0 " + n1(W) + " " + n1(H) + "\">";
    o += "<rect width=\"" + n1(W) + "\" height=\"" + n1(H) + "\" fill=\"" + bg + "\"/>";
    if (opts.grid < 0 ? s.grid : opts.grid > 0) o += gridSvg(pr);
    for (auto& f : pr.faces) {
        std::string pts;
        for (size_t i = 0; i < f.pts.size(); ++i) { if (i) pts += " "; pts += n1(f.pts[i][0]) + "," + n1(f.pts[i][1]); }
        std::string fill = hex(f.fill), stroke = fill, sw = "0.6";
        if (f.hasEdge) { stroke = hex(f.edge); sw = "1.2"; }
        o += "<polygon points=\"" + pts + "\" fill=\"" + fill + "\" stroke=\"" + stroke + "\" stroke-width=\"" + sw + "\" stroke-linejoin=\"round\"";
        if (f.opacity < 1) { std::string op = n3(clamp(f.opacity, 0, 1)); o += " fill-opacity=\"" + op + "\" stroke-opacity=\"" + op + "\""; }
        o += "/>";
    }
    return o + "</svg>";
}

// ---------------------------------------------------------------- صورة نقطية (تعبئة مضلعات محدّبة بخط المسح) ⇒ BMP 24-bit
struct Image { int w, h; std::vector<uint8_t> px; };  // RGB
inline Image raster(const Scene& s, const RenderOptions& opts) {
    Projection pr = project(s, opts);
    Image im{(int)pr.width, (int)pr.height, {}};
    im.px.assign((size_t)im.w * im.h * 3, 0);
    Vec3 bg = rgb(Val(opts.background.empty() ? s.background : opts.background));
    for (int i = 0; i < im.w * im.h; ++i) for (int k = 0; k < 3; ++k) im.px[i * 3 + k] = (uint8_t)bg[k];
    for (auto& f : pr.faces) {
        double y0 = 1e18, y1 = -1e18;
        for (auto& p : f.pts) { y0 = std::min(y0, p[1]); y1 = std::max(y1, p[1]); }
        int ya = std::max(0, (int)std::ceil(y0 - 0.5)), yb = std::min(im.h - 1, (int)std::floor(y1 - 0.5));
        double a = clamp(f.opacity, 0, 1);
        for (int y = ya; y <= yb; ++y) {
            double sy = y + 0.5, xl = 1e18, xr = -1e18;
            size_t n = f.pts.size();
            for (size_t i = 0; i < n; ++i) {
                auto& p = f.pts[i]; auto& q = f.pts[(i + 1) % n];
                if ((p[1] <= sy && q[1] > sy) || (q[1] <= sy && p[1] > sy)) {
                    double x = p[0] + (sy - p[1]) * (q[0] - p[0]) / (q[1] - p[1]);
                    xl = std::min(xl, x); xr = std::max(xr, x);
                }
            }
            if (xl > xr) continue;
            int xa = std::max(0, (int)std::ceil(xl - 0.5)), xb = std::min(im.w - 1, (int)std::floor(xr - 0.5));
            for (int x = xa; x <= xb; ++x) {
                uint8_t* d = &im.px[((size_t)y * im.w + x) * 3];
                for (int k = 0; k < 3; ++k) d[k] = (uint8_t)std::floor(d[k] * (1 - a) + clamp(f.fill[k], 0, 255) * a + 0.5);
            }
        }
    }
    return im;
}
inline bool writeBmp(const Scene& s, const RenderOptions& opts, const std::string& path) {
    Image im = raster(s, opts);
    int row = (im.w * 3 + 3) & ~3;
    uint32_t size = 54 + (uint32_t)row * im.h;
    std::vector<uint8_t> b(size, 0);
    auto u32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) b[at + i] = (uint8_t)(v >> (8 * i)); };
    b[0] = 'B'; b[1] = 'M'; u32(2, size); u32(10, 54); u32(14, 40); u32(18, (uint32_t)im.w); u32(22, (uint32_t)im.h);
    b[26] = 1; b[28] = 24; u32(34, (uint32_t)row * im.h);
    for (int y = 0; y < im.h; ++y)
        for (int x = 0; x < im.w; ++x) {
            const uint8_t* p = &im.px[((size_t)(im.h - 1 - y) * im.w + x) * 3];
            uint8_t* d = &b[54 + (size_t)y * row + x * 3];
            d[0] = p[2]; d[1] = p[1]; d[2] = p[0];
        }
    std::ofstream f(path, std::ios::binary);
    f.write((const char*)b.data(), (std::streamsize)b.size());
    return (bool)f;
}

// ---------------------------------------------------------------- نص .r3d (كتل @make بقيم حرفية) — مطابق لـ d3_parse
inline std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out; std::string cur;
    for (char c : s) { if (c == sep) { out.push_back(cur); cur.clear(); } else cur += c; }
    out.push_back(cur);
    return out;
}
inline bool isNum(const std::string& t) {
    if (t.empty()) return false;
    int digits = 0;
    for (char c : t) { if (std::isdigit((unsigned char)c)) ++digits; else if (std::string(".-+eE").find(c) == std::string::npos) return false; }
    return digits > 0;
}
inline Val literal(const std::string& v0) {
    std::string v = trim(v0);
    if (!v.empty() && v[0] == '"') { auto parts = split(v, '"'); return Val(parts.size() > 1 ? parts[1] : std::string()); }
    v = trim(split(v, ';')[0]);
    while (!v.empty() && v.back() == ',') v = trim(v.substr(0, v.size() - 1));
    if (!v.empty() && (v[0] == '(' || v[0] == '[')) {
        std::string inner;
        for (char c : v) if (c != '(' && c != ')' && c != '[' && c != ']') inner += c;
        std::vector<double> out;
        for (auto& p : split(inner, ',')) { std::string q = trim(p); if (!q.empty() && isNum(q)) out.push_back(std::stod(q)); }
        return Val(out);
    }
    if (v == "true" || v == "نعم") return Val::boolean(true);
    if (v == "false" || v == "لا") return Val::boolean(false);
    if (v == "nil") return Val();
    if (isNum(v)) { try { return Val(std::stod(v)); } catch (...) { return Val(v); } }
    return Val(v);
}

struct Document {
    std::vector<std::unique_ptr<Scene>> scenes;
    Scene* current = nullptr;
    Scene& cur() { if (!current) { scenes.push_back(std::make_unique<Scene>("main")); current = scenes.back().get(); } return *current; }
};

inline Document parse(const std::string& text) {
    Document doc;
    struct Frame { std::string kind; Scene* scene; Object* obj; };
    std::vector<Frame> stack;
    std::string t;
    for (char c : text) if (c != '\r') t += c;
    for (auto& raw : split(t, '\n')) {
        std::string line = trim(raw);
        if (line.empty() || line.compare(0, 2, "//") == 0 || line[0] == '#' || line.compare(0, 7, "@import") == 0) continue;
        if (line.compare(0, 6, "@make.") == 0) {
            std::string rest = line.substr(6);
            std::string kindRaw = trim(split(split(rest, ' ')[0], '"')[0]);
            auto q = split(rest, '"');
            std::string name = q.size() > 1 ? q[1] : kindRaw;
            std::string k = kindOf(kindRaw);
            if (k == "scene") {
                doc.scenes.push_back(std::make_unique<Scene>(name));
                doc.current = doc.scenes.back().get();
                stack.push_back({"scene", doc.current, nullptr});
            } else if (k == "camera" || k == "light") {
                stack.push_back({k, &doc.cur(), nullptr});
            } else {
                Scene& s = doc.cur();
                Object& o = s.make(k, name);
                for (int i = (int)stack.size() - 1; i >= 0; --i) if (stack[i].obj) { o.parentName = stack[i].obj->name; break; }
                stack.push_back({k, &s, &o});
            }
            continue;
        }
        if (line.compare(0, 4, ".end") == 0) { if (!stack.empty()) stack.pop_back(); continue; }
        auto kv = split(line, ':');
        if (kv.size() < 2 || stack.empty()) continue;
        std::string key = trim(kv[0]), val = kv[1];
        for (size_t i = 2; i < kv.size(); ++i) val += ":" + kv[i];
        Val v = literal(val);
        Frame& top = stack.back();
        if (top.kind == "scene") top.scene->set(key, v);
        else if (top.kind == "camera") top.scene->setCamera(key, v);
        else if (top.kind == "light") top.scene->setLight(key, v);
        else top.obj->set(key, v);
    }
    return doc;
}

}  // namespace rin3d
