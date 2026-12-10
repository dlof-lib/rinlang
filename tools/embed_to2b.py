#!/usr/bin/env python3
"""Embeds lib/to2b.og.rin into app/src/main/cpp/rin_stdlib_libs.h.
Run after any change to lib/to2b.og.rin:   python3 tools/embed_to2b.py
(piano's to2b part lives in lib/piano.og.rin/core/to2b.zpp → python3 tools/embed_piano.py)"""
import pathlib
root = pathlib.Path(__file__).resolve().parent.parent
header = root / "app/src/main/cpp/rin_stdlib_libs.h"
const, delim = "kLib_to2b_og_rin", "TO2BOGRIN"
body = (root / "lib/to2b.og.rin").read_text(encoding="utf-8").rstrip("\n")
assert f"){delim}\"" not in body
s = header.read_text(encoding="utf-8")
start_tok = f'static const char* {const} = R"{delim}(\n'
assert start_tok in s, "to2b block missing from rin_stdlib_libs.h"
a = s.index(start_tok)
end_tok = f'){delim}";\n'
b = s.index(end_tok, a) + len(end_tok)
s = s[:a] + f'{start_tok}{body}\n{end_tok}' + s[b:]
entry = f'        {{"lib/to2b.og.rin", {const}}},\n'
assert entry in s
header.write_text(s, encoding="utf-8")
print("embedded: to2b", len(body), "bytes")
