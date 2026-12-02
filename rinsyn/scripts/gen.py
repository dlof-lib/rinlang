#!/usr/bin/env python3
"""المولِّد الوحيد: spec/rin.spec.json + spec/builtins.auto.json  →  كل جداول المنصات.
    python3 scripts/gen.py            # يكتب generated/ و bindings/*/ و syntaxes/rinsyn.tmLanguage.json
    python3 scripts/gen.py --check    # يفشل (exit 1) إن كان أي ملف مولَّد قديماً (للـ CI)
"""
import json, os, re, sys, importlib.util
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)                       # rinsyn/
REPO = os.path.dirname(ROOT)                       # repo root
spec = json.load(open(os.path.join(ROOT, 'spec/rin.spec.json'), encoding='utf8'))
auto = json.load(open(os.path.join(ROOT, 'spec/builtins.auto.json'), encoding='utf8'))
OUT = {}                                           # path -> content
HDR = "مولَّد آلياً من rinsyn/spec بواسطة scripts/gen.py — لا تعدّله يدوياً."

kinds = spec['kinds']
kname = {k['id']: k['name'] for k in kinds}

def cstr(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
def carr(name, items, ind='  '):
    items = sorted(set(items))
    lines, cur = [], ind
    for it in items:
        tok = cstr(it) + ', '
        if len(cur) + len(tok) > 110: lines.append(cur.rstrip()); cur = ind
        cur += tok
    lines.append(cur.rstrip())
    return 'inline constexpr const char* const %s[] = {\n%s\n};\ninline constexpr int %sCount = %d;\n' % (name, '\n'.join(lines), name, len(items))

# ---------------------------------------------------------------- C++ kinds
lsp_types = []
for k in kinds:
    if k['lsp'] and k['lsp'] not in lsp_types: lsp_types.append(k['lsp'])
spec_lsp_mods = spec['lspModifiers']
h = ['// ' + HDR, '#pragma once', '#include <cstdint>', 'namespace rinsyn {', '// الأرقام 0..35 مطابقة حرفياً لـ HighlightKind في Kotlin و rinedit::HighlightKind (توافق خلفي كامل).',
     'enum class Kind : uint8_t {']
for k in kinds: h.append('  %s = %d,' % (k['name'], k['id']))
h.append('};')
h.append('constexpr int kKindMax = %d;' % max(kname))
h.append('struct KindInfo { int id; const char* name; const char* scope; const char* lsp; uint8_t lspMods; };')
h.append('inline constexpr KindInfo kKindInfo[] = {')
for k in kinds:
    mods = sum(1 << spec_lsp_mods.index(m) for m in k.get('mods', []))
    h.append('  {%d, %s, %s, %s, %d},' % (k['id'], cstr(k['name']), cstr(k['scope']), cstr(k['lsp']) if k['lsp'] else 'nullptr', mods))
h.append('};')
h.append('inline constexpr int kKindInfoCount = %d;' % len(kinds))
h.append('inline constexpr const char* const kLspTypes[] = {%s};' % ', '.join(cstr(t) for t in lsp_types))
h.append('inline constexpr int kLspTypeCount = %d;' % len(lsp_types))
h.append('inline constexpr const char* const kLspModifiers[] = {%s};' % ', '.join(cstr(t) for t in spec_lsp_mods))
h.append('inline constexpr int kLspModifierCount = %d;' % len(spec_lsp_mods))
fb = ', '.join('{%s, %s}' % (a, b) for a, b in sorted((int(a), b) for a, b in spec['legacyFallback'].items()))
h.append('struct LegacyMap { int from; int to; };')
h.append('inline constexpr LegacyMap kLegacyMap[] = {%s};' % fb)
h.append('inline constexpr int kLegacyMapCount = %d;' % len(spec['legacyFallback']))
h.append('} // namespace rinsyn')
OUT['include/rinsyn/rinsyn_kinds.gen.h'] = '\n'.join(h) + '\n'

# ---------------------------------------------------------------- C++ word tables
t = ['// ' + HDR, '#pragma once', 'namespace rinsyn { namespace tables {']
res = auto['reserved']
t.append('struct Reserved { const char* word; const char* kind; };')
t.append('inline constexpr Reserved kReserved[] = {')
for w, tt in sorted(res.items()):
    t.append('  {%s, %s},' % (cstr(w), cstr(spec['kindOfReserved'].get(w, 'Keyword'))))
t.append('};\ninline constexpr int kReservedCount = %d;' % len(res))
t.append(carr('kBuiltins', auto['builtins']))
t.append(carr('kContextualCore', spec['contextualCore'] + [w for w in auto['livingWords']]))
t.append(carr('kOopWords', spec['oopWords']))
t.append(carr('kFlowWords', spec['flowWords']))
t.append(carr('kLoopModifiers', spec['loopModifiers']))
t.append(carr('kReducers', spec['reducers']))
t.append(carr('kNamespaceTypes', spec['namespaceTypes']))
t.append(carr('kBlockTags', spec['blockTags'] + auto['containerWords']))
t.append(carr('kHashWords', auto['hashWords']))
t.append(carr('kLibModules', auto['libModules']))
pp = spec['preprocessor']
t.append(carr('kPpDirectives', pp['directives']))
t.append('struct Shortcut { const char* from; const char* to; };')
t.append('inline constexpr Shortcut kPpShortcuts[] = {%s};' % ', '.join('{%s, %s}' % (cstr(a), cstr(b)) for a, b in sorted(pp['shortcuts'].items())))
t.append('inline constexpr int kPpShortcutsCount = %d;' % len(pp['shortcuts']))
t.append(carr('kPpBuiltinMacros', pp['builtinMacros']))
t.append('inline constexpr const char* kPpPrefix = %s;' % cstr(pp['prefix']))
# namespaces + members
nsn = sorted(auto['namespaces'])
t.append(carr('kNamespaces', nsn))
t.append('struct NsMembers { const char* ns; const char* const* members; int count; };')
for n in nsn:
    mem = sorted(set(auto['namespaces'][n]))
    t.append('inline constexpr const char* const kNs_%s[] = {%s};' % (re.sub(r'\W', '_', n), ', '.join(cstr(m) for m in mem)))
t.append('inline constexpr NsMembers kNsMembers[] = {')
for n in nsn:
    t.append('  {%s, kNs_%s, %d},' % (cstr(n), re.sub(r'\W', '_', n), len(set(auto['namespaces'][n]))))
t.append('};\ninline constexpr int kNsMembersCount = %d;' % len(nsn))
t.append('}} // namespace rinsyn::tables')
OUT['src/rinsyn_tables.gen.h'] = '\n'.join(t) + '\n'

# ---------------------------------------------------------------- Kotlin / C# / Python / JS kinds
kt = ['// ' + HDR, 'package com.dlof.rinlang', '',
      '/** ثوابت Kind لمحرّك RinSyn. 0..35 تطابق HighlightKind القديم حرفياً؛ 48+ جديدة. */', 'object RinSynKind {']
for k in kinds: kt.append('    const val %s = %d' % (re.sub(r'([a-z0-9])([A-Z])', r'\1_\2', k['name']).upper(), k['id']))
kt.append('    /** يحوّل النوع الجديد إلى أقرب نوع قديم يعرفه colorForKind الحالي. */')
kt.append('    fun legacy(kind: Int): Int = when (kind) {')
for a, b in sorted((int(a), b) for a, b in spec['legacyFallback'].items()): kt.append('        %d -> %d' % (a, b))
kt.append('        else -> kind\n    }\n}')
OUT['bindings/android/RinSynKind.kt'] = '\n'.join(kt) + '\n'

cs = ['// ' + HDR, 'namespace RinSyn {', '    public enum Kind : byte {']
for k in kinds: cs.append('        %s = %d,' % (k['name'], k['id']))
cs.append('    }\n}')
OUT['bindings/dotnet/RinSynKind.cs'] = '\n'.join(cs) + '\n'

py = ['# ' + HDR, 'KIND_NAMES = {']
for k in kinds: py.append('    %d: %r,' % (k['id'], k['name']))
py.append('}\nKIND_SCOPES = {')
for k in kinds: py.append('    %d: %r,' % (k['id'], k['scope']))
py.append('}\nLSP_TYPES = %r\nLSP_MODIFIERS = %r' % (lsp_types, spec_lsp_mods))
OUT['bindings/python/rinsyn_kinds.py'] = '\n'.join(py) + '\n'

js = ['// ' + HDR, "'use strict';", 'const KINDS = ' + json.dumps({k['id']: {'name': k['name'], 'scope': k['scope'], 'lsp': k['lsp']} for k in kinds}, ensure_ascii=False, indent=1) + ';',
      'const LSP_TYPES = %s;' % json.dumps(lsp_types), 'const LSP_MODIFIERS = %s;' % json.dumps(spec_lsp_mods),
      "if (typeof module !== 'undefined') module.exports = { KINDS, LSP_TYPES, LSP_MODIFIERS }; else { globalThis.RinSynKinds = { KINDS, LSP_TYPES, LSP_MODIFIERS }; }"]
OUT['bindings/web/rinsyn.kinds.js'] = '\n'.join(js) + '\n'

# ---------------------------------------------------------------- TextMate (separate module)
spec_tm = importlib.util.spec_from_file_location('gen_tm', os.path.join(HERE, 'gen_textmate.py'))
if os.path.exists(os.path.join(HERE, 'gen_textmate.py')):
    m = importlib.util.module_from_spec(spec_tm); spec_tm.loader.exec_module(m)
    # syntaxes/rin.tmLanguage.json في المستودع ملف يدوي أغنى (GitHub/linguist) — لا نستبدله؛ المولَّد يُكتب باسم rinsyn.
    OUT['@repo/syntaxes/rinsyn.tmLanguage.json'] = m.build(spec, auto)
    OUT['@repo/editors/vscode-rin/syntaxes/rin.tmLanguage.json'] = OUT['@repo/syntaxes/rinsyn.tmLanguage.json']

stale = 0
for p, c in OUT.items():
    full = os.path.join(REPO, p[6:]) if p.startswith('@repo/') else os.path.join(ROOT, p)
    if '--check' in sys.argv:
        if not os.path.exists(full) or open(full, encoding='utf8').read() != c: print('STALE', p); stale += 1
        continue
    os.makedirs(os.path.dirname(full), exist_ok=True)
    open(full, 'w', encoding='utf8').write(c)
    print('wrote', p, len(c))
sys.exit(1 if stale else 0)
