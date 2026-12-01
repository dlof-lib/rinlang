#!/usr/bin/env python3
"""يُضمّن lib/gamekit.og.rin (عدّة ألعاب الطرفية فوق game.*) داخل المفسّر (app/src/main/cpp/rin_stdlib_libs.h)
فيعمل  @import "lib/gamekit.og.rin";  على أي منصة (أندرويد/ويب) بلا مجلد lib على القرص.
شغّله بعد أي تعديل على lib/gamekit.og.rin :   python3 tools/embed_gamekit.py
(نسخة من tools/embed_game.py)"""
import pathlib
root = pathlib.Path(__file__).resolve().parent.parent
header = root / "app/src/main/cpp/rin_stdlib_libs.h"
src = root / "lib/gamekit.og.rin"
CONST, DELIM, KEY = "kLib_gamekit_og_rin", "GAMEKITRIN", "lib/gamekit.og.rin"

body = src.read_text(encoding="utf-8").rstrip("\n")
assert f"){DELIM}\"" not in body
block = f'static const char* {CONST} = R"{DELIM}(\n{body}\n){DELIM}";\n'

s = header.read_text(encoding="utf-8")
start_tok = f'static const char* {CONST} = R"{DELIM}(\n'
if start_tok in s:                                   # تحديث كتلة موجودة
    a = s.index(start_tok)
    b = s.index(f'){DELIM}";\n', a) + len(f'){DELIM}";\n')
    s = s[:a] + block + s[b:]
else:
    anchor = "inline const std::unordered_map<std::string, std::string>& embeddedRinLibraries()"
    assert s.count(anchor) == 1
    s = s.replace(anchor, block + "\n" + anchor)
entry = f'        {{"{KEY}", {CONST}}},\n'
if entry not in s:
    m2 = '        {"lib/physics.og.rin", kLib_physics_og_rin},\n'
    assert s.count(m2) == 1
    s = s.replace(m2, m2 + entry)
header.write_text(s, encoding="utf-8")

ih = root / "app/src/main/cpp/editor/rin_intellisense_data.h"
if ih.exists():
    t = ih.read_text(encoding="utf-8")
    name = '  "gamekit.og.rin",\n'
    if name not in t and '  "physics.og.rin",\n' in t:
        t = t.replace('  "physics.og.rin",\n', '  "physics.og.rin",\n' + name, 1)
        ih.write_text(t, encoding="utf-8")
print("embedded", KEY, f"({len(body)} bytes)")
