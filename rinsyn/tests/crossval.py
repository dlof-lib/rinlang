#!/usr/bin/env python3
"""مقارنة RinSyn بالـ Lexer الحقيقي (rin_lexer.cpp) على كل ملفات .rin:
لكل رمز حقيقي (غير نصّي/قالبي) يجب أن يوجد رمز RinSyn بنفس (سطر، بداية، نهاية).
    python3 tests/crossval.py <real_dump> <rinsyn> <dir-with-.rin>
"""
import subprocess, sys, os, collections
real, ours, root = sys.argv[1:4]
STRING, EOF = 1, 67
files = [os.path.join(d, f) for d, _, fs in os.walk(root) if '.git' not in d for f in fs if f.endswith('.rin')]
tot = ok = nfiles = skipped_throw = skipped_indsin = 0
bad = collections.Counter(); samples = []
for f in sorted(files):
    r = subprocess.run([real, f], capture_output=True, text=True, errors='replace')
    if r.returncode != 0: skipped_throw += 1; continue
    o = subprocess.run([ours, 'json', f], capture_output=True, text=True, errors='replace')
    j = subprocess.run([ours, 'raw', f], capture_output=True, text=True, errors='replace').stdout.splitlines()
    mine = {}
    for ln in j:
        a = ln.split('\t'); mine[(int(a[0]), int(a[1]), int(a[2]))] = int(a[3])
    if not mine: skipped_indsin += 1; continue
    nfiles += 1
    src = open(f, 'rb').read().split(b'\n')
    for ln in r.stdout.splitlines():
        a = ln.split('\t', 5)
        if len(a) < 5: continue
        line, col, ec, ty, tpl = map(int, a[:5])
        if ty in (STRING, EOF) or tpl or ec <= col: continue
        lexm = a[5] if len(a) > 5 else ''
        # رموز اصطناعية يولّدها Lexer الحقيقي (فك القوالب/الاختصارات): لا نص مصدري مطابق → خارج المقارنة
        if line - 1 >= len(src) or src[line - 1][col - 1:ec - 1].decode('utf8', 'replace') != lexm: continue
        if lexm == '[' and col >= 2 and src[line - 1][col - 2:col - 1] == b'#': continue   # #[ رمز واحد عندنا ورمزان عند الحقيقي
        tot += 1
        if (line, col, ec) in mine: ok += 1
        else:
            bad[(ty)] += 1
            if len(samples) < 25: samples.append((f.split('rinlang-main/')[-1], line, col, ec, ty, a[5] if len(a) > 5 else ''))
print(f'files compared={nfiles} (real lexer threw: {skipped_throw}, indsin/empty: {skipped_indsin})')
print(f'tokens matched {ok}/{tot} = {100*ok/max(tot,1):.3f}%')
print('mismatch by TokenType id:', dict(bad.most_common(10)))
for s in samples: print('  ', s)
sys.exit(0 if ok / max(tot, 1) > 0.995 else 1)
