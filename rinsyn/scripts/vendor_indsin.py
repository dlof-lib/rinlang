#!/usr/bin/env python3
"""يُنتج نسخة مجمَّدة من مُلوِّن indsin الأصلي (app/src/main/cpp/editor/rin_indsin_highlight.h) مع shim صغير بدل
rin_editor_engine.h، فيبقى مُلوِّن indsin مصدراً واحداً ويعمل RinSyn بلا أي اعتماد على بقية المحرّك.
    python3 scripts/vendor_indsin.py <repo-root>
"""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
repo = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(ROOT)
ed = os.path.join(repo, 'app/src/main/cpp/editor')
eng = open(os.path.join(ed, 'rin_editor_engine.h'), encoding='utf8').read()
m = re.search(r'enum class HighlightKind \{(.*?)\n\};', eng, re.S)
body = re.sub(r'//[^\n]*', '', m.group(1))
body = re.sub(r'\s+', ' ', body).strip()
os.makedirs(os.path.join(ROOT, 'src/vendor'), exist_ok=True)
open(os.path.join(ROOT, 'src/vendor/rinsyn_indsin_shim.h'), 'w', encoding='utf8').write(
 '// مولَّد بواسطة scripts/vendor_indsin.py — بديل مصغَّر لـ rin_editor_engine.h (أنواع HighlightKind/HighlightSpan فقط).\n#pragma once\nnamespace rinedit {\nenum class HighlightKind { ' + body + ' };\nstruct HighlightSpan { int line; int startCol; int endCol; HighlightKind kind; };\n}\n')
src = open(os.path.join(ed, 'rin_indsin_highlight.h'), encoding='utf8').read()
src = src.replace('#include "rin_editor_engine.h"', '#include "rinsyn_indsin_shim.h"')
open(os.path.join(ROOT, 'src/vendor/rin_indsin_highlight.h'), 'w', encoding='utf8').write('// نسخة مجمَّدة من app/src/main/cpp/editor/rin_indsin_highlight.h (تُعاد بـ scripts/vendor_indsin.py) — لا تعدّلها يدوياً.\n' + src)
print('vendored indsin highlighter')
