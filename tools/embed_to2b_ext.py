#!/usr/bin/env python3
"""يضمّن امتدادات to2b الأربعة (joints / zones / ai / level) في app/src/main/cpp/rin_stdlib_libs.h
ويسجّلها في خريطة المكتبات المدمجة (بعد to2b). آمن للتكرار: يستبدل الكتل الموجودة في مكانها.
التشغيل بعد أي تعديل على lib/to2b_*.og.rin:   python3 tools/embed_to2b_ext.py"""
import pathlib
root = pathlib.Path(__file__).resolve().parent.parent
header = root / "app/src/main/cpp/rin_stdlib_libs.h"
LIBS = [  # (اسم الملف، اسم الثابت، محدِّد النص الخام)
    ("to2b_joints", "kLib_to2b_joints_og_rin", "TO2BJOINTSOGRIN"),
    ("to2b_zones", "kLib_to2b_zones_og_rin", "TO2BZONESOGRIN"),
    ("to2b_ai", "kLib_to2b_ai_og_rin", "TO2BAIOGRIN"),
    ("to2b_level", "kLib_to2b_level_og_rin", "TO2BLEVELOGRIN"),
]
s = header.read_text(encoding="utf-8")
anchor_block_end = ')TO2BOGRIN";\n'
anchor_entry = '        {"lib/to2b.og.rin", kLib_to2b_og_rin},\n'
assert s.count(anchor_block_end) == 1, "to2b block anchor"
assert s.count(anchor_entry) == 1, "to2b map anchor"
prev_end = anchor_block_end
prev_entry = anchor_entry
for name, const, delim in LIBS:
    body = (root / f"lib/{name}.og.rin").read_text(encoding="utf-8").rstrip("\n")
    assert f"){delim}\"" not in body, name
    block = f'static const char* {const} = R"{delim}(\n{body}\n){delim}";\n'
    start_tok = f'static const char* {const} = R"{delim}(\n'
    end_tok = f'){delim}";\n'
    if start_tok in s:
        a = s.index(start_tok)
        b = s.index(end_tok, a) + len(end_tok)
        s = s[:a] + block + s[b:]
    else:
        assert s.count(prev_end) == 1, prev_end
        s = s.replace(prev_end, prev_end + block)
    prev_end = end_tok
    entry = f'        {{"lib/{name}.og.rin", {const}}},\n'
    if entry not in s:
        assert s.count(prev_entry) == 1, prev_entry
        s = s.replace(prev_entry, prev_entry + entry)
    prev_entry = entry
header.write_text(s, encoding="utf-8")
print("embedded:", [n for n, _, _ in LIBS])
