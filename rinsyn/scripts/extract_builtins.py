#!/usr/bin/env python3
"""يستخرج قوائم الأسماء الحقيقية من مصدر المحرّك نفسه → spec/builtins.auto.json
(لا قوائم يدوية قد تنحرف): natives["..."] في rin_*.cpp ، kHashWords/kContainerWords/kLivingWords/kLibModules
في rin_intellisense_data.h ، والكلمات المحجوزة من خريطة keywords في rin_lexer.cpp.
    python3 scripts/extract_builtins.py <repo-root>
"""
import re, glob, json, sys, os
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..')
cpp = os.path.join(root, 'app/src/main/cpp')
rd = lambda p: open(p, encoding='utf8', errors='ignore').read()

natives = set()
for f in glob.glob(cpp + '/*.cpp') + glob.glob(cpp + '/*.h') + glob.glob(cpp + '/*/*.cpp'):
    t = rd(f)
    natives |= set(re.findall(r'natives\["([^"]+)"\]\s*=', t))
data = rd(cpp + '/editor/rin_intellisense_data.h')
natives |= set(re.findall(r'\{"([A-Za-z_][A-Za-z0-9_.]*)",\s*-?\d+,\s*-?\d+,', data))

ident = re.compile(r'^[A-Za-z_][A-Za-z0-9_]*$')
flat = sorted(n for n in natives if ident.match(n) and not n.startswith('__'))
ns = {}
for n in natives:
    if '.' in n and not n.startswith('__'):
        a, b = n.split('.', 1)
        if ident.match(a) and re.match(r'^[A-Za-z_][A-Za-z0-9_.]*$', b):
            ns.setdefault(a, set()).add(b)
def arr(name):
    m = re.search(r'%s\[\]\s*=\s*\{(.*?)\};' % re.escape(name), data, re.S)
    return re.findall(r'"([^"]+)"', m.group(1)) if m else []
lex = rd(cpp + '/rin_lexer.cpp')
kwblock = lex.split('keywords = {')[1].split('};')[0]
reserved = re.findall(r'\{"([^"]+)",\s*TokenType::(\w+)\}', kwblock)
out = {
    'reserved': {k: t for k, t in reserved},
    'builtins': flat,
    'namespaces': {k: sorted(v) for k, v in sorted(ns.items())},
    'hashWords': arr('kHashWords'),
    'containerWords': arr('kContainerWords'),
    'livingWords': arr('kLivingWords'),
    'libModules': arr('kLibModules'),
}
dst = os.path.join(os.path.dirname(__file__), '..', 'spec', 'builtins.auto.json')
json.dump(out, open(dst, 'w', encoding='utf8'), ensure_ascii=False, indent=1, sort_keys=True)
print('reserved', len(out['reserved']), 'builtins', len(flat), 'namespaces', len(ns),
      'hash', len(out['hashWords']), 'container', len(out['containerWords']), 'living', len(out['livingWords']))
