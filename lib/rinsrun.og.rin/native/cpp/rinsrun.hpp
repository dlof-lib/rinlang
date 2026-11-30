// ============================================================================
//  rinsrun.hpp — محرّك لعبة «rins run» بـ C++17 (ملف ترويسة واحد، بلا اعتماديات)
//
//  مطابق حرفياً لمحرّك Rin (lib/rinsrun.og.rin/core/*.zpp) ولمحرّك C#:
//  نفس لغة المستويات .rrun، نفس المحاكاة بالأعداد الصحيحة، نفس المجموع الاختباري.
//  أي تعديل على القواعد يجب أن يُطبَّق في الطبقات الثلاث ثم يُشغَّل tools/rinsrun_check.py.
// ============================================================================
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace rinsrun {

using i64 = std::int64_t;

// ثوابت العالم (وحدات u = 1/100 بكسل)
constexpr i64 VIEW_W = 80000, VIEW_H = 30000, GROUND = 24000;
constexpr i64 PX = 12000, PW = 4000, PH = 5000, INSET = 400, COIN = 3000, SPAWN_AHEAD = 20000;
constexpr i64 MOD = 1000000007, OFFSET = 100000000;
enum State { ALIVE = 0, DEAD = 1, WON = 2 };

struct LevelEnt { int k; std::string name; i64 w, h, weight; };   // الأحجام بالبكسل
struct Level {
    std::string name = "Rins Run", theme = "piano";
    i64 seed = 1, speed = 600, maxspeed = 1400, accel = 20, gravity = 90, jump = 1500, jumps = 2;
    i64 length = 0, start = 600, gapmin = 260, gapmax = 520, coinvalue = 10;
    std::vector<LevelEnt> ents;
};
struct ParseResult { bool ok; std::vector<std::string> errors; Level level; };

// ---------------------------------------------------------------- لغة .rrun
inline const std::map<std::string, std::string>& keywords() {
    static const std::map<std::string, std::string> k = {
        {"rinsrun", "rinsrun"}, {"name", "name"}, {"seed", "seed"}, {"theme", "theme"},
        {"speed", "speed"}, {"maxspeed", "maxspeed"}, {"accel", "accel"}, {"gravity", "gravity"},
        {"jump", "jump"}, {"jumps", "jumps"}, {"length", "length"}, {"start", "start"},
        {"gap", "gap"}, {"coinvalue", "coinvalue"}, {"obstacle", "obstacle"}, {"coin", "coin"},
        {"w", "w"}, {"h", "h"}, {"weight", "weight"},
        {"لعبة", "rinsrun"}, {"اسم", "name"}, {"بذرة", "seed"}, {"سمة", "theme"},
        {"سرعة", "speed"}, {"اقصى_سرعة", "maxspeed"}, {"تسارع", "accel"}, {"جاذبية", "gravity"},
        {"قفزة", "jump"}, {"قفزات", "jumps"}, {"طول", "length"}, {"بداية", "start"},
        {"فجوة", "gap"}, {"قيمة_عملة", "coinvalue"}, {"عائق", "obstacle"}, {"عملة", "coin"},
        {"عرض", "w"}, {"ارتفاع", "h"}, {"وزن", "weight"}};
    return k;
}
inline bool isint(const std::string& s) {
    if (s.empty() || s.size() > 9) return false;
    for (unsigned char c : s) if (c < 48 || c > 57) return false;
    return true;
}
inline i64 toint(const std::string& s) { return std::stoll(s); }
inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> o; std::string cur;
    for (char c : s) { if (c == sep) { o.push_back(cur); cur.clear(); } else cur += c; }
    o.push_back(cur);
    return o;
}
inline std::vector<std::string> words(std::string line) {
    for (char& c : line) if (c == '\t') c = ' ';
    std::vector<std::string> o;
    for (auto& p : split(line, ' ')) if (!p.empty()) o.push_back(p);
    return o;
}
inline void setScalar(Level& lv, const std::string& d, i64 v) {
    if (d == "seed") lv.seed = v; else if (d == "speed") lv.speed = v; else if (d == "maxspeed") lv.maxspeed = v;
    else if (d == "accel") lv.accel = v; else if (d == "gravity") lv.gravity = v; else if (d == "jump") lv.jump = v;
    else if (d == "jumps") lv.jumps = v; else if (d == "length") lv.length = v; else if (d == "start") lv.start = v;
    else if (d == "coinvalue") lv.coinvalue = v;
}

inline ParseResult parse(const std::string& srcIn) {
    const auto& kw = keywords();
    Level lv;
    std::vector<std::string> errors;
    std::string src;
    for (char c : srcIn) if (c != '\r') src += c;
    int n = 0;
    for (const std::string& raw : split(src, '\n')) {
        n++;
        std::string line = split(raw, '#')[0];
        auto w = words(line);
        if (w.empty()) continue;
        if (w[0].compare(0, 2, "//") == 0) continue;
        std::string tag = "L" + std::to_string(n) + ": ";
        auto it = kw.find(w[0]);
        if (it == kw.end()) { errors.push_back(tag + "unknown directive '" + w[0] + "'"); continue; }
        const std::string& d = it->second;
        if (d == "rinsrun") {
            if (w.size() != 2 || w[1] != "1") errors.push_back(tag + "unsupported version (expected 'rinsrun 1')");
        } else if (d == "name") {
            if (w.size() < 2) errors.push_back(tag + "'name' needs a value");
            else { std::string s; for (size_t i = 1; i < w.size(); i++) { if (i > 1) s += " "; s += w[i]; } lv.name = s; }
        } else if (d == "theme") {
            if (w.size() != 2) errors.push_back(tag + "'theme' needs one word"); else lv.theme = w[1];
        } else if (d == "seed" || d == "speed" || d == "maxspeed" || d == "accel" || d == "gravity" || d == "jump" ||
                   d == "jumps" || d == "length" || d == "start" || d == "coinvalue") {
            if (w.size() != 2 || !isint(w[1])) errors.push_back(tag + "'" + d + "' needs one integer");
            else setScalar(lv, d, toint(w[1]));
        } else if (d == "gap") {
            if (w.size() != 3 || !isint(w[1]) || !isint(w[2])) errors.push_back(tag + "'gap' needs two integers");
            else if (toint(w[1]) > toint(w[2])) errors.push_back(tag + "gap min > max");
            else { lv.gapmin = toint(w[1]); lv.gapmax = toint(w[2]); }
        } else if (d == "obstacle" || d == "coin") {
            size_t i = 1; std::string nm = "coin";
            if (d == "obstacle") {
                if (w.size() < 2) { errors.push_back(tag + "'obstacle' needs a name"); continue; }
                nm = w[1]; i = 2;
            }
            std::map<std::string, i64> vals; bool bad = false;
            while (i < w.size()) {
                if (i + 1 >= w.size() || !kw.count(w[i]) || !isint(w[i + 1])) { bad = true; break; }
                const std::string& key = kw.at(w[i]);
                if (key != "w" && key != "h" && key != "weight") { bad = true; break; }
                vals[key] = toint(w[i + 1]); i += 2;
            }
            if (bad) errors.push_back(tag + "'" + d + "' expects pairs: w/h/weight <integer>");
            else if (!vals.count("weight") || vals["weight"] < 1) errors.push_back(tag + "'" + d + "' needs weight >= 1");
            else if (d == "obstacle" && (!vals.count("w") || !vals.count("h") || vals["w"] < 1 || vals["h"] < 1))
                errors.push_back(tag + "'obstacle' needs w >= 1 and h >= 1");
            else if (d == "coin" && !vals.count("h")) errors.push_back(tag + "'coin' needs h");
            else if (d == "obstacle") lv.ents.push_back({0, nm, vals["w"], vals["h"], vals["weight"]});
            else lv.ents.push_back({1, "coin", 30, vals["h"], vals["weight"]});
        }
    }
    if (errors.empty()) {
        if (lv.ents.empty()) errors.push_back("level needs at least one obstacle or coin");
        if (lv.speed < 1) errors.push_back("speed must be >= 1");
        if (lv.maxspeed < lv.speed) errors.push_back("maxspeed < speed");
        if (lv.gravity < 1) errors.push_back("gravity must be >= 1");
        if (lv.jump < 1) errors.push_back("jump must be >= 1");
        if (lv.jumps < 1) errors.push_back("jumps must be >= 1");
    }
    return {errors.empty(), errors, lv};
}

inline std::string dump(const Level& lv) {
    std::string o = "name=" + lv.name;
    auto kv = [&](const char* k, i64 v) { o += "\n" + std::string(k) + "=" + std::to_string(v); };
    kv("seed", lv.seed); o += "\ntheme=" + lv.theme;
    kv("speed", lv.speed); kv("maxspeed", lv.maxspeed); kv("accel", lv.accel); kv("gravity", lv.gravity);
    kv("jump", lv.jump); kv("jumps", lv.jumps); kv("length", lv.length); kv("start", lv.start);
    kv("gapmin", lv.gapmin); kv("gapmax", lv.gapmax); kv("coinvalue", lv.coinvalue);
    for (auto& e : lv.ents)
        o += "\nent=" + std::to_string(e.k) + "," + e.name + "," + std::to_string(e.w) + "," + std::to_string(e.h) + "," + std::to_string(e.weight);
    return o;
}

// ---------------------------------------------------------------- المحاكاة
struct WEnt { int k; int i; i64 x, y, w, h; };
struct Game {
    Level lv;
    i64 rng = 1, frame = 0, py = 0, vy = 0, jumps = 0, speed = 0, dist = 0, coins = 0, score = 0, state = ALIVE;
    i64 next = 0, chk = 0;
    std::vector<WEnt> ents;
};

inline Game newGame(const Level& lv) {
    Game g; g.lv = lv;
    i64 s = lv.seed % 2147483647; if (s == 0) s = 1;
    g.rng = s; g.speed = lv.speed; g.next = lv.start * 100;
    return g;
}
inline i64 rngNext(Game& g) { g.rng = g.rng * 48271 % 2147483647; return g.rng; }

inline void spawn(Game& g) {
    const Level& lv = g.lv;
    i64 total = 0; for (auto& e : lv.ents) total += e.weight;
    i64 r = rngNext(g) % total, acc = 0; int found = -1; const LevelEnt* pick = &lv.ents[0]; int idx = 0;
    for (auto& e : lv.ents) {
        if (found < 0 && r < acc + e.weight) { found = idx; pick = &e; }
        acc += e.weight; idx++;
    }
    i64 span = (lv.gapmax - lv.gapmin) * 100 + 1;
    i64 gap = lv.gapmin * 100 + rngNext(g) % span;
    WEnt ent;
    if (pick->k == 0) ent = {0, found, g.next, 0, pick->w * 100, pick->h * 100};
    else ent = {1, found, g.next, pick->h * 100, COIN, COIN};
    g.ents.push_back(ent);
    g.next += ent.w + gap;
}

inline void chk(Game& g) {
    i64 vals[9] = {g.py, g.vy, g.speed, g.dist, g.coins, g.score, g.state, (i64)g.ents.size(), g.rng};
    i64 c = g.chk;
    for (i64 v : vals) c = (c * 131 + (v + OFFSET) % MOD) % MOD;
    g.chk = c;
}

inline void step(Game& g, bool jump) {
    if (g.state != ALIVE) return;
    const Level& lv = g.lv;
    if (jump && g.jumps < lv.jumps) { g.vy = lv.jump; g.jumps++; }
    g.vy -= lv.gravity;
    g.py += g.vy;
    if (g.py <= 0) { g.py = 0; g.vy = 0; g.jumps = 0; }
    g.dist += g.speed;
    if ((g.frame + 1) % 60 == 0) g.speed = std::min(lv.maxspeed, g.speed + lv.accel);
    while (g.next < g.dist + VIEW_W + SPAWN_AHEAD) spawn(g);

    i64 hx0 = g.dist + PX + INSET, hx1 = g.dist + PX + PW - INSET, hy0 = g.py, hy1 = g.py + PH - INSET;
    std::vector<WEnt> keep; bool dead = false;
    for (auto& e : g.ents) {
        if (e.x + e.w < g.dist) continue;
        bool hit = hx0 < e.x + e.w && hx1 > e.x && hy0 < e.y + e.h && hy1 > e.y;
        if (hit && e.k == 1) g.coins++;
        else { if (hit) dead = true; keep.push_back(e); }
    }
    g.ents = keep;
    g.frame++;
    g.score = g.dist / 1000 + g.coins * lv.coinvalue;
    if (dead) g.state = DEAD;
    else if (lv.length > 0 && g.dist >= lv.length * 100) g.state = WON;
    chk(g);
}

inline bool bot(const Game& g) {
    if (g.state != ALIVE) return false;
    i64 right = g.dist + PX + PW, left = g.dist + PX;
    const WEnt *obs = nullptr, *coin = nullptr;
    for (auto& e : g.ents) {
        if (e.x + e.w > left) {
            if (e.k == 0 && !obs) obs = &e;
            if (e.k == 1 && !coin) coin = &e;
        }
        if (obs && coin) break;
    }
    i64 od = 0;
    if (obs) {
        od = obs->x - right;
        if (g.jumps == 0 && od <= g.speed * 10) return true;
        if (g.jumps == 1 && g.vy < 0 && od <= g.speed * 6 && g.py < obs->y + obs->h + 1500 &&
            left + INSET + g.speed * 3 < obs->x + obs->w) return true;
    }
    if (coin && g.jumps == 0) {
        i64 cd = coin->x - right;
        if (cd > 0 && cd <= g.speed * 10 && (!obs || od - cd > g.speed * 30)) return true;
    }
    return false;
}

inline std::string traceLine(const Game& g) {
    return "f=" + std::to_string(g.frame) + " py=" + std::to_string(g.py) + " vy=" + std::to_string(g.vy) +
           " sp=" + std::to_string(g.speed) + " d=" + std::to_string(g.dist) + " c=" + std::to_string(g.coins) +
           " s=" + std::to_string(g.score) + " st=" + std::to_string(g.state);
}
inline std::string summary(const Game& g) {
    return "frames=" + std::to_string(g.frame) + " dist=" + std::to_string(g.dist) + " score=" + std::to_string(g.score) +
           " coins=" + std::to_string(g.coins) + " state=" + std::to_string(g.state) + " chk=" + std::to_string(g.chk);
}

// mode: 0 = بلا ضغط، 1 = ذكاء آلي، 2 = إعادة تسجيل (jumps = أرقام الإطارات)
inline Game run(const Level& lv, i64 maxFrames, int mode, const std::vector<i64>& jumps, size_t traceN, std::vector<std::string>* trace) {
    Game g = newGame(lv);
    std::map<i64, bool> set; for (i64 f : jumps) set[f] = true;
    while (g.state == ALIVE && g.frame < maxFrames) {
        bool j = false;
        if (mode == 1) j = bot(g); else if (mode == 2) j = set.count(g.frame) > 0;
        step(g, j);
        if (trace && trace->size() < traceN) trace->push_back(traceLine(g));
    }
    return g;
}

// ---------------------------------------------------------------- العرض (مشهد piano .puo)
inline std::vector<std::string> palette(const std::string& n) {
    if (n == "ocean") return {"#0b2545", "#13315c", "#8da9c4", "#ef476f", "#ffd166", "#06d6a0", "#eef4ed", "#eef4ed"};
    if (n == "sunset") return {"#2d1b3d", "#4a1942", "#ff9e5e", "#ff4d6d", "#ffb703", "#ffe66d", "#fff1e6", "#fff1e6"};
    if (n == "neon") return {"#05010f", "#12082b", "#00f5d4", "#f72585", "#fee440", "#9b5de5", "#00bbf9", "#e9f1ff"};
    return {"#0b1020", "#1e1b4b", "#818cf8", "#f43f5e", "#f59e0b", "#22d3ee", "#e0e7ff", "#e0e7ff"};
}
inline i64 px(i64 u) { return (u + 10000000) / 100 - 100000; }   // أرضية صحيحة لقيم سالبة صغيرة
inline std::string jstr(const std::string& s) {
    std::string o = "\"";
    for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
    return o + "\"";
}
inline std::string sceneJson(const Game& g) {
    auto p = palette(g.lv.theme);
    std::string n;
    auto rect = [&](i64 x, i64 y, i64 w, i64 h, i64 rx, const std::string& fill) {
        n += std::string(n.empty() ? "" : ",") + "{\"t\":\"rect\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
             ",\"w\":" + std::to_string(w) + ",\"h\":" + std::to_string(h) + (rx ? ",\"rx\":" + std::to_string(rx) : "") +
             ",\"fill\":" + jstr(fill) + "}";
    };
    auto circle = [&](i64 cx, i64 cy, i64 r, const std::string& fill) {
        n += std::string(n.empty() ? "" : ",") + "{\"t\":\"circle\",\"cx\":" + std::to_string(cx) + ",\"cy\":" + std::to_string(cy) +
             ",\"r\":" + std::to_string(r) + ",\"fill\":" + jstr(fill) + "}";
    };
    auto text = [&](i64 x, i64 y, const std::string& s, i64 size, i64 weight, const char* anchor, const std::string& fill) {
        n += std::string(n.empty() ? "" : ",") + "{\"t\":\"text\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
             ",\"text\":" + jstr(s) + ",\"size\":" + std::to_string(size) + (anchor ? std::string(",\"anchor\":\"") + anchor + "\"" : "") +
             ",\"weight\":" + std::to_string(weight) + ",\"fill\":" + jstr(fill) + "}";
    };
    rect(0, 240, 800, 60, 0, p[1]);
    rect(0, 240, 800, 4, 0, p[2]);
    for (auto& e : g.ents) {
        i64 sx = px(e.x - g.dist);
        if (sx > 800) continue;
        i64 wpx = px(e.w), hpx = px(e.h), ypx = px(e.y);
        if (e.k == 0) rect(sx, 240 - ypx - hpx, wpx, hpx, 4, (e.i % 2 == 1) ? p[4] : p[3]);
        else circle(sx + 15, 240 - ypx - 15, 15, p[5]);
    }
    i64 ptop = 240 - px(g.py) - 50;
    rect(120, ptop, 40, 50, 8, g.state == DEAD ? "#ef4444" : p[6]);
    circle(148, ptop + 14, 4, p[0]);
    text(16, 28, "score " + std::to_string(g.score), 18, 700, nullptr, p[7]);
    text(784, 28, "coins " + std::to_string(g.coins), 18, 700, "end", p[7]);
    if (g.state == DEAD) text(400, 150, "GAME OVER", 36, 800, "middle", "#ef4444");
    if (g.state == WON) text(400, 150, "YOU WIN", 36, 800, "middle", p[5]);
    return "{\"piano\":1,\"w\":800,\"h\":300,\"title\":" + jstr(g.lv.name) + ",\"bg\":" + jstr(p[0]) +
           ",\"font\":\"Inter, 'Segoe UI', Tahoma, 'Noto Sans Arabic', Arial, sans-serif\",\"defs\":[],\"nodes\":[" + n + "]}";
}

}  // namespace rinsrun
