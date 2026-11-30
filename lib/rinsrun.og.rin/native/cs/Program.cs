// RinsRun.Cli — سطر أوامر لمحرّك rins run (C#)، نفس واجهة rinsrun_cli (C++) وtools/rinsrun_cli.rin
//   dotnet run -- parse <level.rrun>
//   dotnet run -- run   <level.rrun> [--frames N] [--bot | --jumps a,b,c] [--trace K]
//   dotnet run -- scene <level.rrun> [--frames N] [--bot | --jumps a,b,c]
//   رمز الخروج: 0 نجاح · 1 أخطاء في المستوى · 2 خطأ استعمال
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace RinsRun
{
    public static class Program
    {
        public static int Main(string[] args)
        {
            var stdout = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)) { NewLine = "\n", AutoFlush = true };
            if (args.Length < 2) { Console.Error.WriteLine("usage: parse|run|scene <level.rrun> [--frames N] [--bot|--jumps a,b] [--trace K]"); return 2; }
            string cmd = args[0], path = args[1];
            long frames = 600; int mode = 0; var jumps = new List<long>(); int traceN = 0;
            for (int i = 2; i < args.Length; i++)
            {
                string a = args[i];
                if (a == "--frames" && i + 1 < args.Length) frames = long.Parse(args[++i]);
                else if (a == "--bot") mode = 1;
                else if (a == "--jumps" && i + 1 < args.Length)
                {
                    mode = 2;
                    foreach (var s in args[++i].Split(',')) if (Lang.IsInt(s)) jumps.Add(long.Parse(s));
                }
                else if (a == "--trace" && i + 1 < args.Length) traceN = int.Parse(args[++i]);
                else { Console.Error.WriteLine("unknown option " + a); return 2; }
            }
            if (!File.Exists(path)) { Console.Error.WriteLine("cannot open " + path); return 2; }
            ParseResult r = Lang.Parse(File.ReadAllText(path, new UTF8Encoding(false)));
            if (!r.Ok) { foreach (var e in r.Errors) stdout.WriteLine(e); return 1; }
            if (cmd == "parse") { stdout.WriteLine(Lang.Dump(r.Level)); return 0; }
            var trace = new List<string>();
            Game g = Bot.Run(r.Level, frames, mode, jumps, traceN, trace);
            if (cmd == "run")
            {
                foreach (var l in trace) stdout.WriteLine(l);
                stdout.WriteLine(g.Summary());
                return 0;
            }
            if (cmd == "scene") { stdout.WriteLine(Scene.Json(g)); return 0; }
            Console.Error.WriteLine("unknown command " + cmd);
            return 2;
        }
    }
}
