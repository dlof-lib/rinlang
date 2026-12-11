// rin3d_cs — سطر أوامر C# لمكتبة 3d (نفس خيارات rin3d بـ C++):
//   dotnet run -- scene.r3d --svg out.svg [--bmp out.bmp] [--info] [--scene name] [--width N] [--height N] [--yaw D] [--pitch D] [--time S] [--wire] [--no-grid]
//   dotnet run -- --demo out.svg        (مشهد مبني بالواجهة السلسة بلا ملف)
using System;
using System.Globalization;
using System.IO;
using Rin3D;

static class Program
{
    static int Main(string[] args)
    {
        if (args.Length >= 2 && args[0] == "--demo")
        {
            var s = new Scene("Main");
            s.Cube("Box").Size(2).Color("#7C5CFF").Position(0, 0, 0).Rotation(30, 45, 0);
            s.Group("Orbit");
            s.Sphere("Moon").Radius(0.45).Color(Colors.Hsl(28, 95, 60)).Position(3, 0.6, 0).Parent("Orbit");
            s.Torus("Halo").Radius(0.7).Tube(0.12).Color("gold").Position(-3, 0, 0).Rotation(90, 0, 0).Parent("Orbit");
            File.WriteAllText(args[1], Render.Svg(s, new RenderOptions { Width = 640, Height = 420 }));
            return 0;
        }
        if (args.Length < 1) { Console.Error.WriteLine("usage: rin3d_cs <file.r3d> [--svg out.svg] [--bmp out.bmp] [--info] ..."); return 2; }
        var doc = R3d.Parse(File.ReadAllText(args[0]));
        var o = new RenderOptions();
        string svg = null, bmp = null, sceneName = null; bool info = false;
        double D(string v) => double.Parse(v, CultureInfo.InvariantCulture);
        for (int i = 1; i < args.Length; i++)
        {
            string a = args[i], next = i + 1 < args.Length ? args[i + 1] : "";
            switch (a)
            {
                case "--svg": svg = next; i++; break;
                case "--bmp": bmp = next; i++; break;
                case "--scene": sceneName = next; i++; break;
                case "--width": o.Width = D(next); i++; break;
                case "--height": o.Height = D(next); i++; break;
                case "--yaw": o.Yaw = D(next); i++; break;
                case "--pitch": o.Pitch = D(next); i++; break;
                case "--time": o.Time = D(next); i++; break;
                case "--wire": o.Wire = true; break;
                case "--no-grid": o.Grid = false; break;
                case "--info": info = true; break;
            }
        }
        var sc = (sceneName != null ? doc.Find(sceneName) : null) ?? doc.Cur();
        if (info || (svg == null && bmp == null))
        {
            Console.WriteLine($"scene \"{sc.Name}\" — {sc.Objects.Count} objects");
            foreach (var ob in sc.Objects)
                Console.WriteLine($"  {ob.Kind} \"{ob.Name}\" faces {ob.Mesh().F.Count}" + (ob.ParentName == "" ? "" : "  ⊂ " + ob.ParentName));
        }
        if (svg != null) File.WriteAllText(svg, Render.Svg(sc, o));
        if (bmp != null) Render.WriteBmp(sc, o, bmp);
        return 0;
    }
}
