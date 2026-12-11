#!/usr/bin/env python3
"""يجمع lib/3d.og.rin من lib/3d.src/{core,render,live}.rin + viewer.html (قالب المعاينة كنصوص Rin)."""
import pathlib, sys
root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
src = root / "lib/3d.src"
html = (src / "viewer.html").read_text(encoding="utf-8")
marker = "<script>\n(function(){"
a = html.index(marker)
head, script = html[:a], html[a + len("<script>"):]
script = "<script>" + script
def rin_str(name, text):
    lines = text.split("\n")
    parts = []
    for i, ln in enumerate(lines):
        e = ln.replace("\\", "\\\\").replace('"', '\\"')
        if i < len(lines) - 1: e += "\\n"
        if e: parts.append('    "' + e + '"')
    return "let " + name + " =\n" + " +\n".join(parts) + ";\n"
body = (src / "core.rin").read_text(encoding="utf-8") + (src / "render.rin").read_text(encoding="utf-8") + (src / "live.rin").read_text(encoding="utf-8")
body += "\n// قالب صفحة المعاينة (HTML/CSS/JS خالص؛ يُحقَن بينهما window.D3_DATA) — يولّده tools/gen_3d.py من lib/3d.src/viewer.html\n"
body += rin_str("D3__VIEWER_HEAD", head) + rin_str("D3__VIEWER_SCRIPT", script)
(root / "lib/3d.og.rin").write_text(body, encoding="utf-8")
print("lib/3d.og.rin:", len(body), "bytes")
