#!/usr/bin/env python3
"""يتحقق أن Rin (lib/3d.og.rin) وC++ (rin3d) يرسمان SVG نفسه بايتاً ببايت لملفات .r3d.
   python3 tools/3d_check.py <rin> <rin3d-binary> examples/3d/*.r3d     (يُشغَّل من جذر rinlang-main)
   ومع C#:  RIN3D_CS="dotnet run --project lib/3d.native/cs --" python3 tools/3d_check.py ..."""
import os, shlex, subprocess, sys, tempfile
rin, cpp, files = sys.argv[1], sys.argv[2], sys.argv[3:]
cs = os.environ.get("RIN3D_CS")
CASES = [({}, []), ({"width": 640, "height": 420}, ["--width", "640", "--height", "420"]),
         ({"yaw": 200, "pitch": -15, "wire": True}, ["--yaw", "200", "--pitch", "-15", "--wire"]),
         ({"yaw": 75, "pitch": 60, "grid": False, "time": 1.5}, ["--yaw", "75", "--pitch", "60", "--no-grid", "--time", "1.5"])]
def rinopts(d): return "{" + ", ".join(f"{k}: {str(v).lower() if isinstance(v, bool) else v}" for k, v in d.items()) + "}"
fails = runs = 0
with tempfile.TemporaryDirectory() as tmp:
    for f in files:
        for i, (ro, co) in enumerate(CASES):
            runs += 1
            a, b = os.path.join(tmp, "rin.svg"), os.path.join(tmp, "cpp.svg")
            script = os.path.join(tmp, "c.rin")
            open(script, "w").write(f'@import "3d";\nd3_parse(readFile("{f}"));\nwriteFile("{a}", d3_svg(nil, {rinopts(ro)}));\n')
            subprocess.run([rin, script], capture_output=True)
            subprocess.run([cpp, f, "--svg", b] + co, capture_output=True)
            outs = [open(a, "rb").read() if os.path.exists(a) else b"", open(b, "rb").read() if os.path.exists(b) else b""]
            if cs:
                c = os.path.join(tmp, "cs.svg")
                subprocess.run(shlex.split(cs) + [f, "--svg", c] + co, capture_output=True)
                outs.append(open(c, "rb").read() if os.path.exists(c) else b"")
            ok = outs[0] and all(o == outs[0] for o in outs)
            print(("ok  " if ok else "FAIL"), f, "case", i, len(outs[0]), "bytes")
            fails += not ok
print(f"{runs - fails}/{runs} identical")
sys.exit(1 if fails else 0)
