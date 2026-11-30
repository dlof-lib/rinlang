#!/usr/bin/env python3
"""فحص rins run الشامل — يتأكد أن Rin (zpp) وC++ وC# تنتج نتائج متطابقة حرفياً:
   • تحليل لغة .rrun (التفريغ ورسائل الأخطاء)  • المحاكاة (الأثر + المجموع الاختباري) بالذكاء الآلي وبالإعادة
   • مشهد piano: SVG من Rin == SVG من مشهد C++/C# بعد piano_cli
   python3 tools/rinsrun_check.py [--rin /path/to/rin] [--fuzz N]     (يحتاج g++؛ و dotnet اختياري لطبقة C#)
"""
import os, random, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RIN = sys.argv[sys.argv.index("--rin") + 1] if "--rin" in sys.argv else "rin"
FUZZ = int(sys.argv[sys.argv.index("--fuzz") + 1]) if "--fuzz" in sys.argv else 12
LIB = os.path.join(ROOT, "lib/rinsrun.og.rin")
fail = 0

def run(cmd, **kw):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, **kw)

def check(ok, msg):
    global fail
    print(("✓ " if ok else "✗ ") + msg)
    if not ok:
        fail += 1

def clean(s):
    return "\n".join(l for l in s.splitlines() if "📥" not in l).strip()

tmp = tempfile.mkdtemp()

# 1) اختبار النواة بـ Rin
r = run([RIN, "tests/verification/rinsrun_basic.rin"])
want = open(os.path.join(ROOT, "tests/verification/rinsrun_basic.expected"), encoding="utf-8").read()
check(clean(r.stdout) == want.strip(), "tests/verification/rinsrun_basic.rin == .expected")

# 2) بناء C++ و piano_cli
cpp = os.path.join(tmp, "rinsrun_cli")
r = run(["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", os.path.join(LIB, "native/cpp/rinsrun_cli.cpp"), "-o", cpp])
check(r.returncode == 0 and r.stderr == "", "g++ rinsrun_cli (بلا تحذيرات)")
piano = os.path.join(tmp, "piano_cli")
r = run(["g++", "-std=c++17", "-O2", os.path.join(ROOT, "lib/piano.og.rin/native/piano_cli.cpp"), "-o", piano])
check(r.returncode == 0, "g++ piano_cli")

# 3) طبقة C# (اختيارية)
cs = None
if shutil.which("dotnet"):
    out = os.path.join(tmp, "cs")
    r = run(["dotnet", "build", os.path.join(LIB, "native/cs/RinsRun.csproj"), "-c", "Release", "-o", out, "--nologo", "-v", "q"])
    if r.returncode == 0:
        cs = ["dotnet", os.path.join(out, "rinsrun_cs.dll")]
    check(r.returncode == 0, "dotnet build RinsRun.csproj")
else:
    print("… dotnet غير مثبّت: تُتخطّى طبقة C# (شغّل هذا الفحص حيث dotnet متاح)")

layers = {"cpp": [cpp]}
if cs:
    layers["cs"] = cs

def rin_cli(args):
    return clean(run([RIN, "tools/rinsrun_cli.rin"] + args).stdout)

def other(layer, args):
    return run(layers[layer] + args).stdout.strip()

# 4) مستويات + مستويات عشوائية
levels = sorted(os.path.join("examples/rinsrun", f) for f in os.listdir(os.path.join(ROOT, "examples/rinsrun")) if f.endswith(".rrun"))
rnd = random.Random(2026)
for k in range(FUZZ):
    p = os.path.join(tmp, f"fuzz{k}.rrun")
    sp = rnd.randint(300, 900)
    with open(p, "w", encoding="utf-8") as f:
        f.write(f"rinsrun 1\nname Fuzz {k}\nseed {rnd.randint(0, 999999999)}\ntheme {rnd.choice(['ocean','sunset','neon','piano'])}\n"
                f"speed {sp}\nmaxspeed {sp + rnd.randint(0, 900)}\naccel {rnd.randint(0, 60)}\ngravity {rnd.randint(60, 140)}\n"
                f"jump {rnd.randint(1100, 2000)}\njumps {rnd.randint(1, 3)}\nlength {rnd.choice([0, 0, 3000, 8000])}\n"
                f"start {rnd.randint(200, 900)}\ngap {rnd.randint(150, 300)} {rnd.randint(300, 700)}\ncoinvalue {rnd.randint(1, 50)}\n"
                f"obstacle a w {rnd.randint(20, 80)} h {rnd.randint(30, 90)} weight {rnd.randint(1, 5)}\n"
                f"obstacle b w {rnd.randint(20, 80)} h {rnd.randint(30, 90)} weight {rnd.randint(1, 5)}\n"
                f"coin h {rnd.randint(60, 140)} weight {rnd.randint(1, 4)}\n")
    levels.append(p)

for lv in levels:
    name = os.path.basename(lv)
    cases = [["parse", lv], ["run", lv, "--frames", "4000", "--bot", "--trace", "4"],
             ["run", lv, "--frames", "1200", "--jumps", "30,80,81,200,400,401,700"], ["run", lv, "--frames", "80"]]
    for c in cases:
        a = rin_cli(c)
        for layer in layers:
            check(a == other(layer, c), f"{layer} == rin   {' '.join(c[:1] + c[2:])}  ({name})")

# 5) تطابق مشهد piano: SVG من Rin == SVG من مشهد الطبقة الأخرى بعد piano_cli
for lv in ["examples/rinsrun/forest.rrun", "examples/rinsrun/desert.rrun"]:
    for extra in (["--frames", "1", "--bot"], ["--frames", "300", "--bot"], ["--frames", "700", "--bot"], ["--frames", "200"]):
        a = rin_cli(["svg", lv] + extra)
        for layer in layers:
            puo = os.path.join(tmp, "s.puo")
            open(puo, "w", encoding="utf-8").write(other(layer, ["scene", lv] + extra))
            svg = os.path.join(tmp, "s.svg")
            subprocess.run([piano, puo, "-o", svg], capture_output=True)
            check(open(svg, encoding="utf-8").read().strip() == a, f"svg {layer} == rin   {os.path.basename(lv)} {' '.join(extra)}")

# 6) أمثلة rin تعمل بلا أخطاء
for ex in ["examples/rinsrun/01_headless.rin", "examples/rinsrun/02_frames.rin"]:
    r = run([RIN, ex])
    check(r.returncode == 0 and "error" not in r.stdout.lower(), "example " + os.path.basename(ex))

print("\nالفشل: %d" % fail if fail else "\nكل الفحوص نجحت")
sys.exit(1 if fail else 0)
