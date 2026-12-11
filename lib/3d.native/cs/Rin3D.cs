// ============================================================================
//  Rin3D.cs — مكتبة 3d بـ C# (ملف واحد، بلا اعتماديات، C# 8+ / .NET Standard 2.1 / Unity)
//
//  مطابقة حرفياً لمكتبة Rin (lib/3d.og.rin) ولنسخة C++ (native/cpp/rin3d.hpp):
//  نفس الشبكات والتحويلات والكاميرا والتظليل وترتيب الرسم ⇒ نفس SVG بايتاً ببايت (tools/3d_check.py).
//
//  رسم المجسّمات:
//      var s = new Rin3D.Scene("Main");
//      s.Cube("Box").Size(2).Color("#7C5CFF").Position(0, 0, 0).Rotation(30, 45, 0);
//      s.Sphere("Moon").Radius(0.5).Color("orange").Position(3, 0.6, 0).Parent("Box");
//      File.WriteAllText("box.svg", Rin3D.Render.Svg(s, new Rin3D.RenderOptions()));
//      Rin3D.Render.WriteBmp(s, new Rin3D.RenderOptions { Width = 640, Height = 420 }, "box.bmp");
//
//  في WinForms / WPF / MAUI / Unity: Render.Project(...) يعيد مضلعات 2D مظلّلة ومرتّبة (الأبعد أولاً):
//      foreach (var f in Rin3D.Render.Project(s, opt).Faces)
//          g.FillPolygon(new SolidBrush(Color.FromArgb((int)f.Fill.X, (int)f.Fill.Y, (int)f.Fill.Z)),
//                        f.Points.Select(p => new PointF((float)p.X, (float)p.Y)).ToArray());
//
//  نص .r3d (كتل @make بقيم حرفية):  var doc = Rin3D.R3d.Parse(File.ReadAllText("scene.r3d"));
// ============================================================================
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Rin3D
{
    public struct Vec3
    {
        public double X, Y, Z;
        public Vec3(double x, double y, double z) { X = x; Y = y; Z = z; }
        public double this[int i] => i == 0 ? X : (i == 1 ? Y : Z);
        public static Vec3 operator -(Vec3 a, Vec3 b) => new Vec3(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
        public static double Dot(Vec3 a, Vec3 b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        public static Vec3 Cross(Vec3 a, Vec3 b) => new Vec3(a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X);
        public static Vec3 Norm(Vec3 a)
        {
            double l = Math.Sqrt(a.X * a.X + a.Y * a.Y + a.Z * a.Z);
            if (l < 0.000000001) return new Vec3(0, 0, 0);
            return new Vec3(a.X / l, a.Y / l, a.Z / l);
        }
    }

    public struct Point2 { public double X, Y; public Point2(double x, double y) { X = x; Y = y; } }

    // ---------------------------------------------------------------- قيمة خاصية
    public sealed class Val
    {
        public enum K { Nil, Num, Str, List, Bool }
        public K Kind; public double N; public string S = ""; public List<double> L = new List<double>(); public bool B;
        public static Val Nil => new Val { Kind = K.Nil };
        public static Val Num(double n) => new Val { Kind = K.Num, N = n };
        public static Val Str(string s) => new Val { Kind = K.Str, S = s };
        public static Val List(params double[] l) => new Val { Kind = K.List, L = new List<double>(l) };
        public static Val Bool(bool b) => new Val { Kind = K.Bool, B = b };
        public bool Truthy => Kind == K.Bool ? B : Kind != K.Nil;
        public static implicit operator Val(double n) => Num(n);
        public static implicit operator Val(string s) => Str(s);
    }

    public static class Util
    {
        public const double PI = 3.141592653589793;
        static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

        public static Vec3 Vec(Val v, Vec3 d)
        {
            if (v == null) return d;
            if (v.Kind == Val.K.Num) return new Vec3(v.N, v.N, v.N);
            if (v.Kind == Val.K.List)
            {
                var l = v.L;
                if (l.Count == 0) return d;
                if (l.Count == 1) return new Vec3(l[0], l[0], l[0]);
                if (l.Count == 2) return new Vec3(l[0], l[1], d.Z);
                return new Vec3(l[0], l[1], l[2]);
            }
            return d;
        }
        public static double Clamp(double x, double a, double b) => x < a ? a : (x > b ? b : x);

        static string IntStr(double v) => ((long)v).ToString(Inv);
        public static string N1(double x)
        {
            double v = Math.Floor(x * 10 + 0.5);
            bool neg = v < 0;
            if (neg) v = 0 - v;
            double ip = Math.Floor(v / 10), fp = v - ip * 10;
            string s = IntStr(ip);
            if (fp != 0) s += "." + IntStr(fp);
            return neg ? "-" + s : s;
        }
        public static string N3(double x)
        {
            double v = Math.Floor(x * 1000 + 0.5);
            bool neg = v < 0;
            if (neg) v = 0 - v;
            double ip = Math.Floor(v / 1000), fp = v - ip * 1000;
            string s = IntStr(ip);
            if (fp != 0)
            {
                string f = IntStr(fp);
                while (f.Length < 3) f = "0" + f;
                f = f.TrimEnd('0');
                s += "." + f;
            }
            return neg ? "-" + s : s;
        }

        static readonly Dictionary<string, string> Kinds = new Dictionary<string, string>
        {
            {"cube","cube"},{"box","cube"},{"sphere","sphere"},{"ball","sphere"},{"cylinder","cylinder"},{"cone","cone"},
            {"pyramid","pyramid"},{"plane","plane"},{"floor","plane"},{"torus","torus"},{"ring","torus"},{"group","group"},
            {"camera","camera"},{"light","light"},{"scene","scene"},
            {"مكعب","cube"},{"صندوق","cube"},{"كرة","sphere"},{"أسطوانة","cylinder"},{"اسطوانة","cylinder"},{"مخروط","cone"},
            {"هرم","pyramid"},{"مستوى","plane"},{"أرضية","plane"},{"حلقة","torus"},{"مجموعة","group"},{"كاميرا","camera"},
            {"ضوء","light"},{"مشهد","scene"}
        };
        static readonly Dictionary<string, string> Keys = new Dictionary<string, string>
        {
            {"حجم","size"},{"لون","color"},{"موضع","position"},{"مكان","position"},{"دوران","rotation"},{"تحجيم","scale"},
            {"مقياس","scale"},{"نصف_قطر","radius"},{"قطر","radius"},{"ارتفاع","height"},{"عرض","width"},{"عمق","depth"},
            {"مقاطع","segments"},{"حلقات","rings"},{"سماكة","tube"},{"لف","spin"},{"ظاهر","visible"},{"شفافية","opacity"},
            {"حواف","wire"},{"خلفية","background"},{"هدف","target"},{"مسافة","distance"},{"زاوية","yaw"},{"ميل","pitch"},
            {"مجال","fov"},{"اتجاه","direction"},{"شدة","intensity"},{"محيط","ambient"},{"عنوان","title"},{"شبكة","grid"},
            {"pos","position"},{"rot","rotation"},{"colour","color"},{"r","radius"},{"h","height"},{"w","width"},{"d","depth"}
        };
        public static string KindOf(string k) => Kinds.TryGetValue(k, out var v) ? v : k;
        public static string KeyOf(string k) => Keys.TryGetValue(k, out var v) ? v : k;
    }

    // ---------------------------------------------------------------- الألوان
    public static class Colors
    {
        static readonly Dictionary<string, string> Names = new Dictionary<string, string>
        {
            {"white","#FFFFFF"},{"black","#111111"},{"gray","#8A8F98"},{"red","#EF4444"},{"orange","#F97316"},
            {"yellow","#FACC15"},{"green","#22C55E"},{"teal","#14B8A6"},{"cyan","#22D3EE"},{"blue","#3B82F6"},
            {"indigo","#6366F1"},{"purple","#7C5CFF"},{"pink","#EC4899"},{"brown","#92400E"},{"gold","#D4A017"},
            {"أبيض","#FFFFFF"},{"أسود","#111111"},{"رمادي","#8A8F98"},{"أحمر","#EF4444"},{"برتقالي","#F97316"},
            {"أصفر","#FACC15"},{"أخضر","#22C55E"},{"فيروزي","#14B8A6"},{"سماوي","#22D3EE"},{"أزرق","#3B82F6"},
            {"نيلي","#6366F1"},{"بنفسجي","#7C5CFF"},{"وردي","#EC4899"},{"بني","#92400E"},{"ذهبي","#D4A017"}
        };
        static int Hexv(char c) => "0123456789abcdef".IndexOf(char.ToLowerInvariant(c));

        public static Vec3 Rgb(Val c)
        {
            var dflt = new Vec3(124, 92, 255);
            if (c == null) return dflt;
            if (c.Kind == Val.K.List && c.L.Count >= 3) return new Vec3(c.L[0], c.L[1], c.L[2]);
            if (c.Kind != Val.K.Str) return dflt;
            string s = c.S;
            if (Names.TryGetValue(s, out var a)) s = a;
            if (Names.TryGetValue(s.ToLowerInvariant(), out var b)) s = b;
            if (s.Length > 0 && s[0] == '#') s = s.Substring(1, Math.Min(6, s.Length - 1));
            if (s.Length == 3)
            {
                int x = Hexv(s[0]), y = Hexv(s[1]), z = Hexv(s[2]);
                if (x < 0 || y < 0 || z < 0) return dflt;
                return new Vec3(x * 17, y * 17, z * 17);
            }
            if (s.Length != 6) return dflt;
            var o = new double[3];
            for (int i = 0; i < 3; i++)
            {
                int hi = Hexv(s[i * 2]), lo = Hexv(s[i * 2 + 1]);
                if (hi < 0 || lo < 0) return dflt;
                o[i] = hi * 16 + lo;
            }
            return new Vec3(o[0], o[1], o[2]);
        }
        static string Hex2(double v)
        {
            long n = (long)Math.Floor(Util.Clamp(v, 0, 255) + 0.5);
            if (n > 255) n = 255;
            const string H = "0123456789ABCDEF";
            return "" + H[(int)(n / 16)] + H[(int)(n % 16)];
        }
        public static string Hex(Vec3 c) => "#" + Hex2(c.X) + Hex2(c.Y) + Hex2(c.Z);

        public static string Hsl(double h, double s, double l)
        {
            double hh = h - Math.Floor(h / 360) * 360, ss = Util.Clamp(s, 0, 100) / 100, ll = Util.Clamp(l, 0, 100) / 100;
            double c = (1 - Math.Abs(2 * ll - 1)) * ss, hp = hh / 60;
            double x = c * (1 - Math.Abs(hp - Math.Floor(hp / 2) * 2 - 1));
            double r = 0, g = 0, b = 0;
            if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; } else if (hp < 3) { g = c; b = x; }
            else if (hp < 4) { g = x; b = c; } else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
            double m = ll - c / 2;
            return Hex(new Vec3((r + m) * 255, (g + m) * 255, (b + m) * 255));
        }
    }

    // ---------------------------------------------------------------- التحويلات (12 رقماً)
    public static class Xf
    {
        public static double[] Local(Vec3 pos, Vec3 rot, Vec3 scl)
        {
            double ax = rot.X * Util.PI / 180, ay = rot.Y * Util.PI / 180, az = rot.Z * Util.PI / 180;
            double cx = Math.Cos(ax), sx = Math.Sin(ax), cy = Math.Cos(ay), sy = Math.Sin(ay), cz = Math.Cos(az), sz = Math.Sin(az);
            double m00 = cz * cy, m01 = cz * sy * sx - sz * cx, m02 = cz * sy * cx + sz * sx;
            double m10 = sz * cy, m11 = sz * sy * sx + cz * cx, m12 = sz * sy * cx - cz * sx;
            double m20 = 0 - sy, m21 = cy * sx, m22 = cy * cx;
            return new[] { m00 * scl.X, m01 * scl.Y, m02 * scl.Z, m10 * scl.X, m11 * scl.Y, m12 * scl.Z,
                           m20 * scl.X, m21 * scl.Y, m22 * scl.Z, pos.X, pos.Y, pos.Z };
        }
        public static double[] Compose(double[] p, double[] l) => new[] {
            p[0] * l[0] + p[1] * l[3] + p[2] * l[6], p[0] * l[1] + p[1] * l[4] + p[2] * l[7], p[0] * l[2] + p[1] * l[5] + p[2] * l[8],
            p[3] * l[0] + p[4] * l[3] + p[5] * l[6], p[3] * l[1] + p[4] * l[4] + p[5] * l[7], p[3] * l[2] + p[4] * l[5] + p[5] * l[8],
            p[6] * l[0] + p[7] * l[3] + p[8] * l[6], p[6] * l[1] + p[7] * l[4] + p[8] * l[7], p[6] * l[2] + p[7] * l[5] + p[8] * l[8],
            p[0] * l[9] + p[1] * l[10] + p[2] * l[11] + p[9], p[3] * l[9] + p[4] * l[10] + p[5] * l[11] + p[10],
            p[6] * l[9] + p[7] * l[10] + p[8] * l[11] + p[11] };
        public static Vec3 Apply(double[] m, Vec3 v) => new Vec3(
            m[0] * v.X + m[1] * v.Y + m[2] * v.Z + m[9], m[3] * v.X + m[4] * v.Y + m[5] * v.Z + m[10], m[6] * v.X + m[7] * v.Y + m[8] * v.Z + m[11]);
    }

    // ---------------------------------------------------------------- الشبكات
    public sealed class Mesh
    {
        public List<Vec3> V = new List<Vec3>();
        public List<int[]> F = new List<int[]>();
        public bool Two;

        public static Mesh Box(double w, double h, double d)
        {
            double x = w / 2, y = h / 2, z = d / 2;
            var m = new Mesh();
            m.V.AddRange(new[] { new Vec3(0 - x, 0 - y, 0 - z), new Vec3(x, 0 - y, 0 - z), new Vec3(0 - x, y, 0 - z), new Vec3(x, y, 0 - z),
                                 new Vec3(0 - x, 0 - y, z), new Vec3(x, 0 - y, z), new Vec3(0 - x, y, z), new Vec3(x, y, z) });
            m.F.AddRange(new[] { new[] { 4, 5, 7, 6 }, new[] { 1, 0, 2, 3 }, new[] { 5, 1, 3, 7 }, new[] { 0, 4, 6, 2 }, new[] { 6, 7, 3, 2 }, new[] { 0, 1, 5, 4 } });
            return m;
        }
        public static Mesh Sphere(double r, int seg, int rings)
        {
            var m = new Mesh();
            m.V.Add(new Vec3(0, r, 0));
            for (int i = 1; i < rings; i++)
            {
                double ph = Util.PI * i / rings, y = r * Math.Cos(ph), rr = r * Math.Sin(ph);
                for (int j = 0; j < seg; j++) { double th = 2 * Util.PI * j / seg; m.V.Add(new Vec3(rr * Math.Sin(th), y, rr * Math.Cos(th))); }
            }
            m.V.Add(new Vec3(0, 0 - r, 0));
            int bot = m.V.Count - 1;
            for (int j = 0; j < seg; j++) m.F.Add(new[] { 0, 1 + j, 1 + (j + 1) % seg });
            for (int i = 1; i < rings - 1; i++)
            {
                int a = 1 + (i - 1) * seg, b = 1 + i * seg;
                for (int j = 0; j < seg; j++) { int jn = (j + 1) % seg; m.F.Add(new[] { b + j, b + jn, a + jn, a + j }); }
            }
            int last = 1 + (rings - 2) * seg;
            for (int j = 0; j < seg; j++) m.F.Add(new[] { bot, last + (j + 1) % seg, last + j });
            return m;
        }
        public static Mesh Lathe(double rBot, double rTop, double h, int seg, double offDeg)
        {
            var m = new Mesh();
            double off = offDeg * Util.PI / 180;
            for (int j = 0; j < seg; j++) { double th = 2 * Util.PI * j / seg + off; m.V.Add(new Vec3(rBot * Math.Sin(th), 0 - h / 2, rBot * Math.Cos(th))); }
            if (rTop > 0)
            {
                for (int j = 0; j < seg; j++) { double th = 2 * Util.PI * j / seg + off; m.V.Add(new Vec3(rTop * Math.Sin(th), h / 2, rTop * Math.Cos(th))); }
                for (int j = 0; j < seg; j++) { int jn = (j + 1) % seg; m.F.Add(new[] { j, jn, seg + jn, seg + j }); }
                var cap = new int[seg];
                for (int j = 0; j < seg; j++) cap[j] = seg + j;
                m.F.Add(cap);
            }
            else
            {
                m.V.Add(new Vec3(0, h / 2, 0));
                for (int j = 0; j < seg; j++) m.F.Add(new[] { j, (j + 1) % seg, seg });
            }
            var bs = new int[seg];
            for (int j = seg - 1, k = 0; j >= 0; j--, k++) bs[k] = j;
            m.F.Add(bs);
            return m;
        }
        public static Mesh Torus(double R, double r, int seg, int tube)
        {
            var m = new Mesh();
            for (int i = 0; i < seg; i++)
            {
                double th = 2 * Util.PI * i / seg, st = Math.Sin(th), ct = Math.Cos(th);
                for (int j = 0; j < tube; j++) { double ph = 2 * Util.PI * j / tube, k = R + r * Math.Cos(ph); m.V.Add(new Vec3(k * st, r * Math.Sin(ph), k * ct)); }
            }
            for (int i = 0; i < seg; i++)
            {
                int ni = (i + 1) % seg;
                for (int j = 0; j < tube; j++) { int nj = (j + 1) % tube; m.F.Add(new[] { i * tube + j, ni * tube + j, ni * tube + nj, i * tube + nj }); }
            }
            return m;
        }
        // مستوى مقسوم إلى بلاطات (≈ وحدة لكل بلاطة، حتى 16×16)
        public static Mesh Plane(double w, double d)
        {
            var m = new Mesh { Two = true };
            int nx = (int)Util.Clamp(0 - Math.Floor(0 - w), 1, 16), nz = (int)Util.Clamp(0 - Math.Floor(0 - d), 1, 16);
            for (int j = 0; j <= nz; j++)
                for (int i = 0; i <= nx; i++) m.V.Add(new Vec3(0 - w / 2 + w * i / nx, 0, d / 2 - d * j / nz));
            for (int j = 0; j < nz; j++)
                for (int i = 0; i < nx; i++) { int a = j * (nx + 1) + i; m.F.Add(new[] { a, a + 1, a + nx + 2, a + nx + 1 }); }
            return m;
        }
    }

    // ---------------------------------------------------------------- المجسّم (واجهة سلسة)
    public sealed class Object3D
    {
        public string Kind = "", Name = "", ParentName = "";
        public Vec3 Pos = new Vec3(0, 0, 0), Rot = new Vec3(0, 0, 0), Scl = new Vec3(1, 1, 1), SpinV = new Vec3(0, 0, 0);
        public Val Col = Val.Str("#7C5CFF");
        public bool Visible = true, WireOn;
        public double Alpha = 1;
        public Dictionary<string, Val> Props = new Dictionary<string, Val>();

        public Object3D Set(string k0, Val v)
        {
            string k = Util.KeyOf(k0);
            switch (k)
            {
                case "position": Pos = Util.Vec(v, new Vec3(0, 0, 0)); break;
                case "rotation": Rot = Util.Vec(v, new Vec3(0, 0, 0)); break;
                case "spin": SpinV = Util.Vec(v, new Vec3(0, 0, 0)); break;
                case "scale": Scl = Util.Vec(v, new Vec3(1, 1, 1)); break;
                case "parent": ParentName = v.S; break;
                case "color": Col = v; break;
                case "visible": Visible = v.Truthy; break;
                case "wire": WireOn = v.Truthy; break;
                case "opacity": Alpha = v.Kind == Val.K.Num ? v.N : 1; break;
                default: Props[k] = v; break;
            }
            return this;
        }
        public double Num(string k, double d)
        {
            if (!Props.TryGetValue(k, out var v) || v.Kind == Val.K.Nil) return d;
            if (v.Kind == Val.K.List) return v.L.Count == 0 ? d : v.L[0];
            return v.Kind == Val.K.Num ? v.N : d;
        }

        public Object3D Size(double s) => Set("size", s);
        public Object3D Size(double w, double h, double d) => Set("size", Val.List(w, h, d));
        public Object3D Radius(double r) => Set("radius", r);
        public Object3D Height(double h) => Set("height", h);
        public Object3D Tube(double t) => Set("tube", t);
        public Object3D Segments(int n) => Set("segments", n);
        public Object3D Rings(int n) => Set("rings", n);
        public Object3D Color(string c) => Set("color", c);
        public Object3D Position(double x, double y, double z) { Pos = new Vec3(x, y, z); return this; }
        public Object3D Rotation(double x, double y, double z) { Rot = new Vec3(x, y, z); return this; }
        public Object3D Scale(double x, double y, double z) { Scl = new Vec3(x, y, z); return this; }
        public Object3D Spin(double x, double y, double z) { SpinV = new Vec3(x, y, z); return this; }
        public Object3D Parent(string p) { ParentName = p; return this; }
        public Object3D Opacity(double a) { Alpha = a; return this; }
        public Object3D Wire(bool w = true) { WireOn = w; return this; }
        public Object3D Hidden(bool h = true) { Visible = !h; return this; }

        Vec3 Size3(double d)
        {
            var b = new Vec3(d, d, d);
            if (Props.TryGetValue("size", out var s)) b = Util.Vec(s, b);
            return new Vec3(Num("width", b.X), Num("height", b.Y), Num("depth", b.Z));
        }
        static int Max(int a, int b) => a > b ? a : b;

        public Mesh Mesh()
        {
            switch (Kind)
            {
                case "cube": { var s = Size3(1); return Rin3D.Mesh.Box(s.X, s.Y, s.Z); }
                case "sphere": return Rin3D.Mesh.Sphere(Num("radius", Num("size", 2) / 2), Max(3, (int)Math.Floor(Num("segments", 24))), Max(2, (int)Math.Floor(Num("rings", 14))));
                case "cylinder": { double r = Num("radius", 0.5); return Rin3D.Mesh.Lathe(r, r, Num("height", 2), Max(3, (int)Math.Floor(Num("segments", 24))), 0); }
                case "cone": return Rin3D.Mesh.Lathe(Num("radius", 0.7), 0, Num("height", 1.5), Max(3, (int)Math.Floor(Num("segments", 24))), 0);
                case "pyramid": { double s = Num("size", 1.5); return Rin3D.Mesh.Lathe(s * 0.7071067811865476, 0, Num("height", s), 4, 45); }
                case "plane": { var s = Size3(10); return Rin3D.Mesh.Plane(s.X, s.Z); }
                case "torus": return Rin3D.Mesh.Torus(Num("radius", 1), Num("tube", 0.3), Max(3, (int)Math.Floor(Num("segments", 24))), Max(3, (int)Math.Floor(Num("rings", 12))));
                default: return new Rin3D.Mesh();
            }
        }
    }

    // ---------------------------------------------------------------- المشهد
    public sealed class Camera { public double Yaw = 35, Pitch = 25, Distance = 0, Fov = 50; public bool HasTarget; public Vec3 Target; }
    public sealed class Light { public Vec3 Direction = new Vec3(-0.5, 1, 0.8); public double Intensity = 0.75, Ambient = 0.35; }

    public sealed class Scene
    {
        public string Name, Title, Background = "#0F1222";
        public bool Grid = true;
        public Camera Camera = new Camera();
        public Light Light = new Light();
        public List<Object3D> Objects = new List<Object3D>();

        public Scene(string name = "main") { Name = name; Title = name; }

        public Object3D Get(string n) { Object3D f = null; foreach (var o in Objects) if (o.Name == n) f = o; return f; }
        public void Remove(string n) => Objects.RemoveAll(o => o.Name == n);
        public Object3D Make(string kind, string name)
        {
            Remove(name);
            var o = new Object3D { Kind = Util.KindOf(kind), Name = name };
            Objects.Add(o);
            return o;
        }
        public Object3D Cube(string n) => Make("cube", n);
        public Object3D Sphere(string n) => Make("sphere", n);
        public Object3D Cylinder(string n) => Make("cylinder", n);
        public Object3D Cone(string n) => Make("cone", n);
        public Object3D Pyramid(string n) => Make("pyramid", n);
        public Object3D Plane(string n) => Make("plane", n);
        public Object3D Torus(string n) => Make("torus", n);
        public Object3D Group(string n) => Make("group", n);

        public void Set(string k0, Val v)
        {
            switch (Util.KeyOf(k0))
            {
                case "background": Background = v.S; break;
                case "title": Title = v.S; break;
                case "grid": Grid = v.Truthy; break;
                case "name": Name = v.S; break;
            }
        }
        public void SetCamera(string k0, Val v)
        {
            switch (Util.KeyOf(k0))
            {
                case "yaw": Camera.Yaw = v.N; break;
                case "pitch": Camera.Pitch = v.N; break;
                case "distance": Camera.Distance = v.N; break;
                case "fov": Camera.Fov = v.N; break;
                case "target": Camera.HasTarget = v.Kind != Val.K.Nil; Camera.Target = Util.Vec(v, new Vec3(0, 0, 0)); break;
            }
        }
        public void SetLight(string k0, Val v)
        {
            switch (Util.KeyOf(k0))
            {
                case "direction": Light.Direction = Util.Vec(v, new Vec3(-0.5, 1, 0.8)); break;
                case "intensity": Light.Intensity = v.N; break;
                case "ambient": Light.Ambient = v.N; break;
            }
        }
    }

    // ---------------------------------------------------------------- الإسقاط والتظليل والرسم
    public sealed class RenderOptions
    {
        public double Width = 480, Height = 360, Time = 0;
        public double? Yaw, Pitch, Distance, Fov;
        public Vec3? Target;
        public bool? Grid;
        public bool Wire;
        public string Background;
    }
    public sealed class CameraState { public double Yaw, Pitch, Fov, Distance; public Vec3 Target, Eye, F, R, U; }
    public sealed class WorldFace { public List<Vec3> Pts = new List<Vec3>(); public Vec3 Rgb; public bool Two, Wire; public double Opacity; public string Obj; }
    public sealed class Face2D { public List<Point2> Points = new List<Point2>(); public Vec3 Fill, Edge; public bool HasEdge; public double Opacity, Depth; public int Idx; public string Obj; }
    public sealed class Projection { public List<Face2D> Faces; public CameraState Camera; public double Width, Height, Focal; public int Total; }

    public static class Render
    {
        static double[] WorldMat(Scene s, Object3D o, double t, int depth)
        {
            var r = new Vec3(o.Rot.X + o.SpinV.X * t, o.Rot.Y + o.SpinV.Y * t, o.Rot.Z + o.SpinV.Z * t);
            var m = Xf.Local(o.Pos, r, o.Scl);
            if (o.ParentName != "" && depth < 32) { var p = s.Get(o.ParentName); if (p != null) m = Xf.Compose(WorldMat(s, p, t, depth + 1), m); }
            return m;
        }
        static bool IsVisible(Scene s, Object3D o, int depth)
        {
            if (!o.Visible) return false;
            if (o.ParentName != "" && depth < 32) { var p = s.Get(o.ParentName); if (p != null) return IsVisible(s, p, depth + 1); }
            return true;
        }

        public static List<WorldFace> Faces(Scene s, double t)
        {
            var outp = new List<WorldFace>();
            foreach (var o in s.Objects)
            {
                if (!IsVisible(s, o, 0)) continue;
                var m = o.Mesh();
                if (m.F.Count == 0) continue;
                var w = WorldMat(s, o, t, 0);
                var wv = new List<Vec3>();
                foreach (var v in m.V) wv.Add(Xf.Apply(w, v));
                var c = Colors.Rgb(o.Col);
                foreach (var f in m.F)
                {
                    var F = new WorldFace { Rgb = c, Two = m.Two, Wire = o.WireOn, Opacity = o.Alpha, Obj = o.Name };
                    foreach (int i in f) F.Pts.Add(wv[i]);
                    outp.Add(F);
                }
            }
            return outp;
        }

        public static CameraState ResolveCamera(Scene s, List<WorldFace> fs, RenderOptions o)
        {
            var c = s.Camera;
            double yaw = o.Yaw ?? c.Yaw;
            double pitch = Util.Clamp(o.Pitch ?? c.Pitch, -89, 89);
            double fov = Util.Clamp(o.Fov ?? c.Fov, 10, 150);
            bool hasT = o.Target.HasValue || c.HasTarget;
            Vec3 target = o.Target ?? c.Target;
            double dist = o.Distance ?? c.Distance;
            if (!hasT || dist <= 0)
            {
                double[] mn = { 0, 0, 0 }, mx = { 0, 0, 0 };
                bool first = true;
                foreach (var f in fs) foreach (var p in f.Pts)
                    {
                        if (first) { mn = new[] { p.X, p.Y, p.Z }; mx = new[] { p.X, p.Y, p.Z }; first = false; }
                        else for (int k = 0; k < 3; k++) { mn[k] = Math.Min(mn[k], p[k]); mx[k] = Math.Max(mx[k], p[k]); }
                    }
                if (!hasT) target = new Vec3((mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2);
                if (dist <= 0)
                {
                    double r = 0;
                    foreach (var f in fs) foreach (var p in f.Pts) { var d = p - target; double l = Math.Sqrt(Vec3.Dot(d, d)); if (l > r) r = l; }
                    if (r < 0.5) r = 0.5;
                    dist = r / Math.Sin(fov * Util.PI / 360) * 1.2;
                }
            }
            double ya = yaw * Util.PI / 180, pa = pitch * Util.PI / 180;
            var eye = new Vec3(target.X + dist * Math.Cos(pa) * Math.Sin(ya), target.Y + dist * Math.Sin(pa), target.Z + dist * Math.Cos(pa) * Math.Cos(ya));
            var fw = Vec3.Norm(target - eye);
            var rt = Vec3.Norm(Vec3.Cross(fw, new Vec3(0, 1, 0)));
            if (Vec3.Dot(rt, rt) < 0.5) rt = new Vec3(1, 0, 0);
            var up = Vec3.Cross(rt, fw);
            return new CameraState { Yaw = yaw, Pitch = pitch, Fov = fov, Distance = dist, Target = target, Eye = eye, F = fw, R = rt, U = up };
        }

        public static Projection Project(Scene s, RenderOptions o)
        {
            double W = o.Width, H = o.Height;
            var fs = Faces(s, o.Time);
            var cam = ResolveCamera(s, fs, o);
            var L = Vec3.Norm(s.Light.Direction);
            double amb = s.Light.Ambient, inten = s.Light.Intensity;
            double focal = (H / 2) / (Math.Sin(cam.Fov * Util.PI / 360) / Math.Cos(cam.Fov * Util.PI / 360));
            var outp = new List<Face2D>();
            int idx = 0;
            foreach (var f in fs)
            {
                bool ok = true;
                var p2 = new List<Point2>();
                double dsum = 0;
                foreach (var p in f.Pts)
                {
                    var d = p - cam.Eye;
                    double cz = Vec3.Dot(d, cam.F);
                    if (cz < 0.05) ok = false;
                    else { p2.Add(new Point2(W / 2 + Vec3.Dot(d, cam.R) * focal / cz, H / 2 - Vec3.Dot(d, cam.U) * focal / cz)); dsum = dsum + cz; }
                }
                if (ok)
                {
                    var n = Vec3.Norm(Vec3.Cross(f.Pts[1] - f.Pts[0], f.Pts[2] - f.Pts[0]));
                    bool facing = Vec3.Dot(n, cam.Eye - f.Pts[0]) > 0;
                    if (!facing && f.Two) { n = new Vec3(0 - n.X, 0 - n.Y, 0 - n.Z); facing = true; }
                    if (facing)
                    {
                        double k = amb + inten * Math.Max(0, Vec3.Dot(n, L));
                        var fill = new Vec3(Math.Min(255, f.Rgb.X * k), Math.Min(255, f.Rgb.Y * k), Math.Min(255, f.Rgb.Z * k));
                        outp.Add(new Face2D { Points = p2, Fill = fill, HasEdge = f.Wire || o.Wire, Edge = new Vec3(fill.X * 0.55, fill.Y * 0.55, fill.Z * 0.55),
                                              Opacity = f.Opacity, Depth = dsum / f.Pts.Count, Idx = idx, Obj = f.Obj });
                    }
                }
                idx++;
            }
            // ترتيب كلّي (العمق ثم الفهرس) ⇒ نتيجة واحدة في كل الطبقات
            outp.Sort((a, b) => a.Depth > b.Depth ? -1 : (a.Depth < b.Depth ? 1 : a.Idx.CompareTo(b.Idx)));
            return new Projection { Faces = outp, Camera = cam, Width = W, Height = H, Focal = focal, Total = fs.Count };
        }

        static string GridLine(Projection pr, Vec3 a, Vec3 b)
        {
            var c = pr.Camera;
            var da = a - c.Eye; var db = b - c.Eye;
            double za = Vec3.Dot(da, c.F), zb = Vec3.Dot(db, c.F);
            if (za < 0.05 || zb < 0.05) return "";
            double W = pr.Width, H = pr.Height, fo = pr.Focal;
            return "<line x1=\"" + Util.N1(W / 2 + Vec3.Dot(da, c.R) * fo / za) + "\" y1=\"" + Util.N1(H / 2 - Vec3.Dot(da, c.U) * fo / za) +
                   "\" x2=\"" + Util.N1(W / 2 + Vec3.Dot(db, c.R) * fo / zb) + "\" y2=\"" + Util.N1(H / 2 - Vec3.Dot(db, c.U) * fo / zb) + "\"/>";
        }
        static string GridSvg(Projection pr)
        {
            var c = pr.Camera;
            double n = Math.Floor(c.Distance * 0.6) + 1;
            if (n > 20) n = 20;
            double cx = Math.Floor(c.Target.X + 0.5), cz0 = Math.Floor(c.Target.Z + 0.5);
            var sb = new StringBuilder("<g stroke=\"#8A93AB\" stroke-opacity=\"0.22\" stroke-width=\"1\">");
            for (double i = 0 - n; i <= n; i = i + 1)
            {
                sb.Append(GridLine(pr, new Vec3(cx + i, 0, cz0 - n), new Vec3(cx + i, 0, cz0 + n)));
                sb.Append(GridLine(pr, new Vec3(cx - n, 0, cz0 + i), new Vec3(cx + n, 0, cz0 + i)));
            }
            return sb.Append("</g>").ToString();
        }

        public static string Svg(Scene s, RenderOptions opts)
        {
            var pr = Project(s, opts);
            double W = pr.Width, H = pr.Height;
            string bg = Colors.Hex(Colors.Rgb(Val.Str(string.IsNullOrEmpty(opts.Background) ? s.Background : opts.Background)));
            var o = new StringBuilder();
            o.Append("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"").Append(Util.N1(W)).Append("\" height=\"").Append(Util.N1(H))
             .Append("\" viewBox=\"0 0 ").Append(Util.N1(W)).Append(' ').Append(Util.N1(H)).Append("\">");
            o.Append("<rect width=\"").Append(Util.N1(W)).Append("\" height=\"").Append(Util.N1(H)).Append("\" fill=\"").Append(bg).Append("\"/>");
            if (opts.Grid ?? s.Grid) o.Append(GridSvg(pr));
            foreach (var f in pr.Faces)
            {
                var pts = new StringBuilder();
                for (int i = 0; i < f.Points.Count; i++) { if (i > 0) pts.Append(' '); pts.Append(Util.N1(f.Points[i].X)).Append(',').Append(Util.N1(f.Points[i].Y)); }
                string fill = Colors.Hex(f.Fill), stroke = fill, sw = "0.6";
                if (f.HasEdge) { stroke = Colors.Hex(f.Edge); sw = "1.2"; }
                o.Append("<polygon points=\"").Append(pts).Append("\" fill=\"").Append(fill).Append("\" stroke=\"").Append(stroke)
                 .Append("\" stroke-width=\"").Append(sw).Append("\" stroke-linejoin=\"round\"");
                if (f.Opacity < 1) { string op = Util.N3(Util.Clamp(f.Opacity, 0, 1)); o.Append(" fill-opacity=\"").Append(op).Append("\" stroke-opacity=\"").Append(op).Append('"'); }
                o.Append("/>");
            }
            return o.Append("</svg>").ToString();
        }

        // صورة نقطية RGB (تعبئة مضلعات محدّبة بخط المسح) — نفس خوارزمية rin3d.hpp
        public static byte[] Raster(Scene s, RenderOptions opts, out int w, out int h)
        {
            var pr = Project(s, opts);
            w = (int)pr.Width; h = (int)pr.Height;
            var px = new byte[w * h * 3];
            var bg = Colors.Rgb(Val.Str(string.IsNullOrEmpty(opts.Background) ? s.Background : opts.Background));
            for (int i = 0; i < w * h; i++) { px[i * 3] = (byte)bg.X; px[i * 3 + 1] = (byte)bg.Y; px[i * 3 + 2] = (byte)bg.Z; }
            foreach (var f in pr.Faces)
            {
                double y0 = 1e18, y1 = -1e18;
                foreach (var p in f.Points) { y0 = Math.Min(y0, p.Y); y1 = Math.Max(y1, p.Y); }
                int ya = Math.Max(0, (int)Math.Ceiling(y0 - 0.5)), yb = Math.Min(h - 1, (int)Math.Floor(y1 - 0.5));
                double a = Util.Clamp(f.Opacity, 0, 1);
                for (int y = ya; y <= yb; y++)
                {
                    double sy = y + 0.5, xl = 1e18, xr = -1e18;
                    int n = f.Points.Count;
                    for (int i = 0; i < n; i++)
                    {
                        var p = f.Points[i]; var q = f.Points[(i + 1) % n];
                        if ((p.Y <= sy && q.Y > sy) || (q.Y <= sy && p.Y > sy))
                        {
                            double x = p.X + (sy - p.Y) * (q.X - p.X) / (q.Y - p.Y);
                            xl = Math.Min(xl, x); xr = Math.Max(xr, x);
                        }
                    }
                    if (xl > xr) continue;
                    int xa = Math.Max(0, (int)Math.Ceiling(xl - 0.5)), xb = Math.Min(w - 1, (int)Math.Floor(xr - 0.5));
                    for (int x = xa; x <= xb; x++)
                        for (int k = 0; k < 3; k++)
                        {
                            int at = (y * w + x) * 3 + k;
                            px[at] = (byte)Math.Floor(px[at] * (1 - a) + Util.Clamp(f.Fill[k], 0, 255) * a + 0.5);
                        }
                }
            }
            return px;
        }
        public static void WriteBmp(Scene s, RenderOptions opts, string path)
        {
            var px = Raster(s, opts, out int w, out int h);
            int row = (w * 3 + 3) & ~3;
            var b = new byte[54 + row * h];
            void U32(int at, int v) { for (int i = 0; i < 4; i++) b[at + i] = (byte)(v >> (8 * i)); }
            b[0] = (byte)'B'; b[1] = (byte)'M'; U32(2, b.Length); U32(10, 54); U32(14, 40); U32(18, w); U32(22, h);
            b[26] = 1; b[28] = 24; U32(34, row * h);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    int src = ((h - 1 - y) * w + x) * 3, dst = 54 + y * row + x * 3;
                    b[dst] = px[src + 2]; b[dst + 1] = px[src + 1]; b[dst + 2] = px[src];
                }
            File.WriteAllBytes(path, b);
        }
    }

    // ---------------------------------------------------------------- نص .r3d — مطابق لـ d3_parse
    public sealed class Document
    {
        public List<Scene> Scenes = new List<Scene>();
        public Scene Current;
        public Scene Cur() { if (Current == null) { Current = new Scene("main"); Scenes.Add(Current); } return Current; }
        public Scene Find(string name) { foreach (var s in Scenes) if (s.Name == name) return s; return null; }
    }

    public static class R3d
    {
        static bool IsNum(string t)
        {
            if (t.Length == 0) return false;
            int digits = 0;
            foreach (char c in t) { if (c >= '0' && c <= '9') digits++; else if (".-+eE".IndexOf(c) < 0) return false; }
            return digits > 0;
        }
        static bool TryNum(string t, out double v) => double.TryParse(t, NumberStyles.Float, CultureInfo.InvariantCulture, out v);

        public static Val Literal(string v0)
        {
            string v = v0.Trim();
            if (v.Length > 0 && v[0] == '"') { var parts = v.Split('"'); return Val.Str(parts.Length > 1 ? parts[1] : ""); }
            v = v.Split(';')[0].Trim();
            while (v.Length > 0 && v[v.Length - 1] == ',') v = v.Substring(0, v.Length - 1).Trim();
            if (v.Length > 0 && (v[0] == '(' || v[0] == '['))
            {
                var inner = v.Replace("(", "").Replace(")", "").Replace("[", "").Replace("]", "");
                var l = new List<double>();
                foreach (var p in inner.Split(',')) { var q = p.Trim(); if (q.Length > 0 && IsNum(q) && TryNum(q, out var d)) l.Add(d); }
                return new Val { Kind = Val.K.List, L = l };
            }
            if (v == "true" || v == "نعم") return Val.Bool(true);
            if (v == "false" || v == "لا") return Val.Bool(false);
            if (v == "nil") return Val.Nil;
            if (IsNum(v) && TryNum(v, out var n)) return Val.Num(n);
            return Val.Str(v);
        }

        sealed class Frame { public string Kind; public Scene Scene; public Object3D Obj; }

        public static Document Parse(string text)
        {
            var doc = new Document();
            var stack = new List<Frame>();
            foreach (var raw in text.Replace("\r", "").Split('\n'))
            {
                string line = raw.Trim();
                if (line.Length == 0 || line.StartsWith("//", StringComparison.Ordinal) || line[0] == '#' || line.StartsWith("@import", StringComparison.Ordinal)) continue;
                if (line.StartsWith("@make.", StringComparison.Ordinal))
                {
                    string rest = line.Substring(6);
                    string kindRaw = rest.Split(' ')[0].Split('"')[0].Trim();
                    var q = rest.Split('"');
                    string name = q.Length > 1 ? q[1] : kindRaw;
                    string k = Util.KindOf(kindRaw);
                    if (k == "scene") { doc.Current = new Scene(name); doc.Scenes.Add(doc.Current); stack.Add(new Frame { Kind = k, Scene = doc.Current }); }
                    else if (k == "camera" || k == "light") stack.Add(new Frame { Kind = k, Scene = doc.Cur() });
                    else
                    {
                        var s = doc.Cur();
                        var o = s.Make(k, name);
                        for (int i = stack.Count - 1; i >= 0; i--) if (stack[i].Obj != null) { o.ParentName = stack[i].Obj.Name; break; }
                        stack.Add(new Frame { Kind = k, Scene = s, Obj = o });
                    }
                    continue;
                }
                if (line.StartsWith(".end", StringComparison.Ordinal)) { if (stack.Count > 0) stack.RemoveAt(stack.Count - 1); continue; }
                var kv = line.Split(':');
                if (kv.Length < 2 || stack.Count == 0) continue;
                string key = kv[0].Trim(), val = kv[1];
                for (int i = 2; i < kv.Length; i++) val += ":" + kv[i];
                var vv = Literal(val);
                var top = stack[stack.Count - 1];
                if (top.Kind == "scene") top.Scene.Set(key, vv);
                else if (top.Kind == "camera") top.Scene.SetCamera(key, vv);
                else if (top.Kind == "light") top.Scene.SetLight(key, vv);
                else top.Obj.Set(key, vv);
            }
            return doc;
        }
    }
}
