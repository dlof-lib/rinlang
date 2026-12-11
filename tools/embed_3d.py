#!/usr/bin/env python3
"""يولّد lib/3d.og.rin (tools/gen_3d.py) ثم يضمّنه في app/src/main/cpp/rin_stdlib_libs.h ويسجّله في خريطة المكتبات المدمجة.
آمن للتكرار: يستبدل الكتلة الموجودة في مكانها.   python3 tools/embed_3d.py"""
import pathlib, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent
if (root / "lib/3d.src").exists():
    subprocess.run([sys.executable, str(root / "tools/gen_3d.py"), str(root)], check=True)
header = root / "app/src/main/cpp/rin_stdlib_libs.h"
s = header.read_text(encoding="utf-8")
const, delim = "kLib_3d_og_rin", "D3OGRIN"
body = (root / "lib/3d.og.rin").read_text(encoding="utf-8").rstrip("\n")
assert f"){delim}\"" not in body
# C++ raw strings are limited only by the compiler; MSVC needs < 64KB pieces, so split into adjacent literals.
pieces, cur = [], ""
for line in body.split("\n"):
    if len((cur + line).encode("utf-8")) > 30000 and cur:
        pieces.append(cur); cur = ""
    cur += line + "\n"
pieces.append(cur)
block = f"static const char* {const} =\n" + "\n".join(f'R"{delim}({p}){delim}"' for p in pieces) + ";\n"
start = f"static const char* {const} =\n"
if start in s:
    a = s.index(start); b = s.index(f'){delim}";\n', a) + len(f'){delim}";\n')
    s = s[:a] + block + s[b:]
else:
    anchor = ')TO2BOGRIN";\n'
    assert s.count(anchor) == 1, "to2b block anchor"
    s = s.replace(anchor, anchor + block)
entry = f'        {{"lib/3d.og.rin", {const}}},\n'
if entry not in s:
    anchor = '        {"lib/to2b.og.rin", kLib_to2b_og_rin},\n'
    assert s.count(anchor) == 1, "map anchor"
    s = s.replace(anchor, anchor + entry)
header.write_text(s, encoding="utf-8")
print("embedded lib/3d.og.rin:", len(body.encode()), "bytes in", len(pieces), "pieces")
