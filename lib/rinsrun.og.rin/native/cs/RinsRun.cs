// ============================================================================
//  RinsRun.cs — محرّك لعبة «rins run» بـ C# (ملف واحد، بلا اعتماديات، C# 8+)
//
//  مطابق حرفياً لمحرّك Rin (lib/rinsrun.og.rin/core/*.zpp) ولمحرّك C++ (native/cpp/rinsrun.hpp):
//  نفس لغة المستويات .rrun، نفس المحاكاة بالأعداد الصحيحة، نفس المجموع الاختباري.
//
//  للاستعمال داخل Unity / MonoGame / Godot-Mono: انسخ هذا الملف وحده إلى مشروعك.
//      var r = RinsRun.Lang.Parse(File.ReadAllText("forest.rrun"));
//      var g = new RinsRun.Game(r.Level);
//      while (g.State == RinsRun.State.Alive) { g.Step(userPressedJump || RinsRun.Bot.Decide(g)); }
//  ارسم g.Py / g.Ents / g.Dist (وحدات u = 1/100 بكسل) بمحرّكك، أو استعمل Scene.Json(g) لمشهد piano.
// ============================================================================
using System;
using System.Collections.Generic;
using System.Text;

namespace RinsRun
{
    public enum State { Alive = 0, Dead = 1, Won = 2 }

    public static class W
    {
        // ثوابت العالم (وحدات u = 1/100 بكسل)
        public const long ViewW = 80000, ViewH = 30000, Ground = 24000;
        public const long PX = 12000, PW = 4000, PH = 5000, Inset = 400, Coin = 3000, SpawnAhead = 20000;
        public const long Mod = 1000000007, Offset = 100000000;
    }

    public class LevelEnt { public int K; public string Name; public long W, H, Weight; }   // الأحجام بالبكسل

    public class Level
    {
        public string Name = "Rins Run", Theme = "piano";
        public long Seed = 1, Speed = 600, MaxSpeed = 1400, Accel = 20, Gravity = 90, Jump = 1500, Jumps = 2;
        public long Length = 0, Start = 600, GapMin = 260, GapMax = 520, CoinValue = 10;
        public List<LevelEnt> Ents = new List<LevelEnt>();
    }

    public class ParseResult
    {
        public bool Ok;
        public List<string> Errors = new List<string>();
        public Level Level;
    }

    // ---------------------------------------------------------------- لغة .rrun
    public static class Lang
    {
        static readonly Dictionary<string, string> Kw = new Dictionary<string, string>
        {
            {"rinsrun","rinsrun"},{"name","name"},{"seed","seed"},{"theme","theme"},
            {"speed","speed"},{"maxspeed","maxspeed"},{"accel","accel"},{"gravity","gravity"},
            {"jump","jump"},{"jumps","jumps"},{"length","length"},{"start","start"},
            {"gap","gap"},{"coinvalue","coinvalue"},{"obstacle","obstacle"},{"coin","coin"},
            {"w","w"},{"h","h"},{"weight","weight"},
            {"لعبة","rinsrun"},{"اسم","name"},{"بذرة","seed"},{"سمة","theme"},
            {"سرعة","speed"},{"اقصى_سرعة","maxspeed"},{"تسارع","accel"},{"جاذبية","gravity"},
            {"قفزة","jump"},{"قفزات","jumps"},{"طول","length"},{"بداية","start"},
            {"فجوة","gap"},{"قيمة_عملة","coinvalue"},{"عائق","obstacle"},{"عملة","coin"},
            {"عرض","w"},{"ارتفاع","h"},{"وزن","weight"}
        };

        public static bool IsInt(string s)
        {
            if (s.Length == 0 || s.Length > 9) return false;
            foreach (char c in s) if (c < '0' || c > '9') return false;
            return true;
        }

        static List<string> Words(string line)
        {
            var o = new List<string>();
            foreach (var p in line.Replace('\t', ' ').Split(' ')) if (p.Length > 0) o.Add(p);
            return o;
        }

        static void SetScalar(Level lv, string d, long v)
        {
            switch (d)
            {
                case "seed": lv.Seed = v; break;
                case "speed": lv.Speed = v; break;
                case "maxspeed": lv.MaxSpeed = v; break;
                case "accel": lv.Accel = v; break;
                case "gravity": lv.Gravity = v; break;
                case "jump": lv.Jump = v; break;
                case "jumps": lv.Jumps = v; break;
                case "length": lv.Length = v; break;
                case "start": lv.Start = v; break;
                case "coinvalue": lv.CoinValue = v; break;
            }
        }

        public static ParseResult Parse(string srcIn)
        {
            var lv = new Level();
            var errors = new List<string>();
            string src = srcIn.Replace("\r", "");
            int n = 0;
            foreach (string raw in src.Split('\n'))
            {
                n++;
                string line = raw.Split('#')[0];
                var w = Words(line);
                if (w.Count == 0) continue;
                if (w[0].StartsWith("//", StringComparison.Ordinal)) continue;
                string tag = "L" + n + ": ";
                string d;
                if (!Kw.TryGetValue(w[0], out d)) { errors.Add(tag + "unknown directive '" + w[0] + "'"); continue; }
                if (d == "rinsrun")
                {
                    if (w.Count != 2 || w[1] != "1") errors.Add(tag + "unsupported version (expected 'rinsrun 1')");
                }
                else if (d == "name")
                {
                    if (w.Count < 2) errors.Add(tag + "'name' needs a value");
                    else lv.Name = string.Join(" ", w.GetRange(1, w.Count - 1));
                }
                else if (d == "theme")
                {
                    if (w.Count != 2) errors.Add(tag + "'theme' needs one word"); else lv.Theme = w[1];
                }
                else if (d == "seed" || d == "speed" || d == "maxspeed" || d == "accel" || d == "gravity" || d == "jump"
                         || d == "jumps" || d == "length" || d == "start" || d == "coinvalue")
                {
                    if (w.Count != 2 || !IsInt(w[1])) errors.Add(tag + "'" + d + "' needs one integer");
                    else SetScalar(lv, d, long.Parse(w[1]));
                }
                else if (d == "gap")
                {
                    if (w.Count != 3 || !IsInt(w[1]) || !IsInt(w[2])) errors.Add(tag + "'gap' needs two integers");
                    else if (long.Parse(w[1]) > long.Parse(w[2])) errors.Add(tag + "gap min > max");
                    else { lv.GapMin = long.Parse(w[1]); lv.GapMax = long.Parse(w[2]); }
                }
                else if (d == "obstacle" || d == "coin")
                {
                    int i = 1; string nm = "coin";
                    if (d == "obstacle")
                    {
                        if (w.Count < 2) { errors.Add(tag + "'obstacle' needs a name"); continue; }
                        nm = w[1]; i = 2;
                    }
                    var vals = new Dictionary<string, long>();
                    bool bad = false;
                    while (i < w.Count)
                    {
                        string key = null;
                        if (i + 1 >= w.Count || !Kw.TryGetValue(w[i], out key) || !IsInt(w[i + 1])) { bad = true; break; }
                        if (key != "w" && key != "h" && key != "weight") { bad = true; break; }
                        vals[key] = long.Parse(w[i + 1]);
                        i += 2;
                    }
                    if (bad) errors.Add(tag + "'" + d + "' expects pairs: w/h/weight <integer>");
                    else if (!vals.ContainsKey("weight") || vals["weight"] < 1) errors.Add(tag + "'" + d + "' needs weight >= 1");
                    else if (d == "obstacle" && (!vals.ContainsKey("w") || !vals.ContainsKey("h") || vals["w"] < 1 || vals["h"] < 1))
                        errors.Add(tag + "'obstacle' needs w >= 1 and h >= 1");
                    else if (d == "coin" && !vals.ContainsKey("h")) errors.Add(tag + "'coin' needs h");
                    else if (d == "obstacle") lv.Ents.Add(new LevelEnt { K = 0, Name = nm, W = vals["w"], H = vals["h"], Weight = vals["weight"] });
                    else lv.Ents.Add(new LevelEnt { K = 1, Name = "coin", W = 30, H = vals["h"], Weight = vals["weight"] });
                }
            }
            if (errors.Count == 0)
            {
                if (lv.Ents.Count == 0) errors.Add("level needs at least one obstacle or coin");
                if (lv.Speed < 1) errors.Add("speed must be >= 1");
                if (lv.MaxSpeed < lv.Speed) errors.Add("maxspeed < speed");
                if (lv.Gravity < 1) errors.Add("gravity must be >= 1");
                if (lv.Jump < 1) errors.Add("jump must be >= 1");
                if (lv.Jumps < 1) errors.Add("jumps must be >= 1");
            }
            return new ParseResult { Ok = errors.Count == 0, Errors = errors, Level = lv };
        }

        public static string Dump(Level lv)
        {
            var o = new StringBuilder();
            o.Append("name=").Append(lv.Name);
            o.Append("\nseed=").Append(lv.Seed);
            o.Append("\ntheme=").Append(lv.Theme);
            o.Append("\nspeed=").Append(lv.Speed);
            o.Append("\nmaxspeed=").Append(lv.MaxSpeed);
            o.Append("\naccel=").Append(lv.Accel);
            o.Append("\ngravity=").Append(lv.Gravity);
            o.Append("\njump=").Append(lv.Jump);
            o.Append("\njumps=").Append(lv.Jumps);
            o.Append("\nlength=").Append(lv.Length);
            o.Append("\nstart=").Append(lv.Start);
            o.Append("\ngapmin=").Append(lv.GapMin);
            o.Append("\ngapmax=").Append(lv.GapMax);
            o.Append("\ncoinvalue=").Append(lv.CoinValue);
            foreach (var e in lv.Ents)
                o.Append("\nent=").Append(e.K).Append(',').Append(e.Name).Append(',').Append(e.W).Append(',').Append(e.H).Append(',').Append(e.Weight);
            return o.ToString();
        }
    }

    // ---------------------------------------------------------------- المحاكاة
    public class WEnt { public int K; public int I; public long X, Y, W, H; }

    public class Game
    {
        public Level Lv;
        public long Rng = 1, Frame = 0, Py = 0, Vy = 0, Jumps = 0, Speed = 0, Dist = 0, Coins = 0, Score = 0;
        public State State = State.Alive;
        public long Next = 0, Chk = 0;
        public List<WEnt> Ents = new List<WEnt>();

        public Game(Level lv)
        {
            Lv = lv;
            long s = lv.Seed % 2147483647; if (s == 0) s = 1;
            Rng = s; Speed = lv.Speed; Next = lv.Start * 100;
        }

        long RngNext() { Rng = Rng * 48271 % 2147483647; return Rng; }

        void Spawn()
        {
            long total = 0; foreach (var e in Lv.Ents) total += e.Weight;
            long r = RngNext() % total, acc = 0; int found = -1; LevelEnt pick = Lv.Ents[0]; int idx = 0;
            foreach (var e in Lv.Ents)
            {
                if (found < 0 && r < acc + e.Weight) { found = idx; pick = e; }
                acc += e.Weight; idx++;
            }
            long span = (Lv.GapMax - Lv.GapMin) * 100 + 1;
            long gap = Lv.GapMin * 100 + RngNext() % span;
            WEnt ent;
            if (pick.K == 0) ent = new WEnt { K = 0, I = found, X = Next, Y = 0, W = pick.W * 100, H = pick.H * 100 };
            else ent = new WEnt { K = 1, I = found, X = Next, Y = pick.H * 100, W = W.Coin, H = W.Coin };
            Ents.Add(ent);
            Next += ent.W + gap;
        }

        void Checksum()
        {
            long[] vals = { Py, Vy, Speed, Dist, Coins, Score, (long)State, Ents.Count, Rng };
            long c = Chk;
            foreach (long v in vals) c = (c * 131 + (v + W.Offset) % W.Mod) % W.Mod;
            Chk = c;
        }

        public void Step(bool jump)
        {
            if (State != State.Alive) return;
            if (jump && Jumps < Lv.Jumps) { Vy = Lv.Jump; Jumps++; }
            Vy -= Lv.Gravity;
            Py += Vy;
            if (Py <= 0) { Py = 0; Vy = 0; Jumps = 0; }
            Dist += Speed;
            if ((Frame + 1) % 60 == 0) Speed = Math.Min(Lv.MaxSpeed, Speed + Lv.Accel);
            while (Next < Dist + W.ViewW + W.SpawnAhead) Spawn();

            long hx0 = Dist + W.PX + W.Inset, hx1 = Dist + W.PX + W.PW - W.Inset, hy0 = Py, hy1 = Py + W.PH - W.Inset;
            var keep = new List<WEnt>(); bool dead = false;
            foreach (var e in Ents)
            {
                if (e.X + e.W < Dist) continue;
                bool hit = hx0 < e.X + e.W && hx1 > e.X && hy0 < e.Y + e.H && hy1 > e.Y;
                if (hit && e.K == 1) Coins++;
                else { if (hit) dead = true; keep.Add(e); }
            }
            Ents = keep;
            Frame++;
            Score = Dist / 1000 + Coins * Lv.CoinValue;
            if (dead) State = State.Dead;
            else if (Lv.Length > 0 && Dist >= Lv.Length * 100) State = State.Won;
            Checksum();
        }

        public string TraceLine()
        {
            return "f=" + Frame + " py=" + Py + " vy=" + Vy + " sp=" + Speed + " d=" + Dist + " c=" + Coins + " s=" + Score + " st=" + (int)State;
        }

        public string Summary()
        {
            return "frames=" + Frame + " dist=" + Dist + " score=" + Score + " coins=" + Coins + " state=" + (int)State + " chk=" + Chk;
        }
    }

    // ---------------------------------------------------------------- اللاعب الآلي
    public static class Bot
    {
        public static bool Decide(Game g)
        {
            if (g.State != State.Alive) return false;
            long right = g.Dist + W.PX + W.PW, left = g.Dist + W.PX;
            WEnt obs = null, coin = null;
            foreach (var e in g.Ents)
            {
                if (e.X + e.W > left)
                {
                    if (e.K == 0 && obs == null) obs = e;
                    if (e.K == 1 && coin == null) coin = e;
                }
                if (obs != null && coin != null) break;
            }
            long od = 0;
            if (obs != null)
            {
                od = obs.X - right;
                if (g.Jumps == 0 && od <= g.Speed * 10) return true;
                if (g.Jumps == 1 && g.Vy < 0 && od <= g.Speed * 6 && g.Py < obs.Y + obs.H + 1500 &&
                    left + W.Inset + g.Speed * 3 < obs.X + obs.W) return true;
            }
            if (coin != null && g.Jumps == 0)
            {
                long cd = coin.X - right;
                if (cd > 0 && cd <= g.Speed * 10 && (obs == null || od - cd > g.Speed * 30)) return true;
            }
            return false;
        }

        // mode: 0 = بلا ضغط، 1 = ذكاء آلي، 2 = إعادة تسجيل (jumps = أرقام الإطارات)
        public static Game Run(Level lv, long maxFrames, int mode, List<long> jumps, int traceN, List<string> trace)
        {
            var g = new Game(lv);
            var set = new HashSet<long>(jumps);
            while (g.State == State.Alive && g.Frame < maxFrames)
            {
                bool j = false;
                if (mode == 1) j = Decide(g); else if (mode == 2) j = set.Contains(g.Frame);
                g.Step(j);
                if (trace != null && trace.Count < traceN) trace.Add(g.TraceLine());
            }
            return g;
        }
    }

    // ---------------------------------------------------------------- العرض (مشهد piano .puo)
    public static class Scene
    {
        static string[] Palette(string n)
        {
            if (n == "ocean") return new[] { "#0b2545", "#13315c", "#8da9c4", "#ef476f", "#ffd166", "#06d6a0", "#eef4ed", "#eef4ed" };
            if (n == "sunset") return new[] { "#2d1b3d", "#4a1942", "#ff9e5e", "#ff4d6d", "#ffb703", "#ffe66d", "#fff1e6", "#fff1e6" };
            if (n == "neon") return new[] { "#05010f", "#12082b", "#00f5d4", "#f72585", "#fee440", "#9b5de5", "#00bbf9", "#e9f1ff" };
            return new[] { "#0b1020", "#1e1b4b", "#818cf8", "#f43f5e", "#f59e0b", "#22d3ee", "#e0e7ff", "#e0e7ff" };
        }

        public static long Px(long u) { return (u + 10000000) / 100 - 100000; }   // أرضية صحيحة لقيم سالبة صغيرة

        static string JStr(string s)
        {
            var o = new StringBuilder("\"");
            foreach (char c in s) { if (c == '"' || c == '\\') o.Append('\\'); o.Append(c); }
            return o.Append('"').ToString();
        }

        public static string Json(Game g)
        {
            var p = Palette(g.Lv.Theme);
            var n = new StringBuilder();
            Action<long, long, long, long, long, string> rect = (x, y, w, h, rx, fill) =>
            {
                if (n.Length > 0) n.Append(',');
                n.Append("{\"t\":\"rect\",\"x\":").Append(x).Append(",\"y\":").Append(y).Append(",\"w\":").Append(w).Append(",\"h\":").Append(h);
                if (rx != 0) n.Append(",\"rx\":").Append(rx);
                n.Append(",\"fill\":").Append(JStr(fill)).Append('}');
            };
            Action<long, long, long, string> circle = (cx, cy, r, fill) =>
            {
                if (n.Length > 0) n.Append(',');
                n.Append("{\"t\":\"circle\",\"cx\":").Append(cx).Append(",\"cy\":").Append(cy).Append(",\"r\":").Append(r).Append(",\"fill\":").Append(JStr(fill)).Append('}');
            };
            Action<long, long, string, long, long, string, string> text = (x, y, s, size, weight, anchor, fill) =>
            {
                if (n.Length > 0) n.Append(',');
                n.Append("{\"t\":\"text\",\"x\":").Append(x).Append(",\"y\":").Append(y).Append(",\"text\":").Append(JStr(s)).Append(",\"size\":").Append(size);
                if (anchor != null) n.Append(",\"anchor\":\"").Append(anchor).Append('"');
                n.Append(",\"weight\":").Append(weight).Append(",\"fill\":").Append(JStr(fill)).Append('}');
            };
            rect(0, 240, 800, 60, 0, p[1]);
            rect(0, 240, 800, 4, 0, p[2]);
            foreach (var e in g.Ents)
            {
                long sx = Px(e.X - g.Dist);
                if (sx > 800) continue;
                long wpx = Px(e.W), hpx = Px(e.H), ypx = Px(e.Y);
                if (e.K == 0) rect(sx, 240 - ypx - hpx, wpx, hpx, 4, (e.I % 2 == 1) ? p[4] : p[3]);
                else circle(sx + 15, 240 - ypx - 15, 15, p[5]);
            }
            long ptop = 240 - Px(g.Py) - 50;
            rect(120, ptop, 40, 50, 8, g.State == State.Dead ? "#ef4444" : p[6]);
            circle(148, ptop + 14, 4, p[0]);
            text(16, 28, "score " + g.Score, 18, 700, null, p[7]);
            text(784, 28, "coins " + g.Coins, 18, 700, "end", p[7]);
            if (g.State == State.Dead) text(400, 150, "GAME OVER", 36, 800, "middle", "#ef4444");
            if (g.State == State.Won) text(400, 150, "YOU WIN", 36, 800, "middle", p[5]);
            return "{\"piano\":1,\"w\":800,\"h\":300,\"title\":" + JStr(g.Lv.Name) + ",\"bg\":" + JStr(p[0]) +
                   ",\"font\":\"Inter, 'Segoe UI', Tahoma, 'Noto Sans Arabic', Arial, sans-serif\",\"defs\":[],\"nodes\":[" + n + "]}";
        }
    }
}
