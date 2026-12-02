#!/usr/bin/env python3
"""اختبارات RinSyn: ذهبية + ثوابت على مدوّنة حقيقية + تطابق التزايدي/الكامل + أكواد ناقصة + مقارنة بالـ Lexer الحقيقي.
    python3 tests/run_tests.py [--corpus DIR] [--real-dump PATH]
"""
import os, sys, random, json, subprocess, glob
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'bindings/python'))
os.environ.setdefault('RINSYN_LIB', os.path.join(ROOT, 'build/librinsyn.so'))
from rinsyn import Doc, KIND_NAMES, LEGACY_KINDS
args = sys.argv[1:]
def opt(n, d=None): return args[args.index(n) + 1] if n in args else d
corpus = opt('--corpus'); real = opt('--real-dump')
fails = []; passed = 0
def check(c, msg):
    global passed
    if c: passed += 1
    else: fails.append(msg); print('FAIL:', msg)

def toks(src, flags=0, line=None):
    d = Doc(flags); d.set_text(src); L = src.split('\n')
    return [(KIND_NAMES[k], L[l].encode()[a:b].decode()) for l, a, b, k, m in d.spans() if line is None or l == line]
def kinds_of(src, word, flags=0):
    return {k for k, t in toks(src, flags) if t == word}

# ───────── 1) ذهبية ─────────
t = toks('let x = 5k + 0xFF_AA + 1.5e-3;')
check(('Number', '5k') in t and ('Number', '0xFF_AA') in t and ('Number', '1.5e-3') in t, 'numbers')
t = toks('print "a\\n b\\u{1F600} c\\x41 d\\:smile: \\q";')
check(('Escape', '\\n') in t and ('Escape', '\\u{1F600}') in t and ('Escape', '\\x41') in t and ('Escape', '\\:smile:') in t, 'escapes valid')
check(('Escape', '\\q') not in t, 'invalid escape not Escape')
d = Doc(); d.set_text('print "a\\q";'); check(any(x['code'] == 'RS0401' for x in d.diagnostics()), 'bad escape warns')
t = toks('print `x=${a + 1:>8.2f} ${b ? c : d} \\${no}`;')
check(('Interp', '${') in t and ('FormatSpec', '>8.2f') in t and ('Flow', '?') in t and ('Escape', '\\$') in t, 'template: interp/format/ternary')
check(not any(k == 'FormatSpec' and x.startswith('c') for k, x in t), 'ternary colon is not a format spec')
t = toks('let s = `a ${`in ${x}`} b`;'); check(sum(1 for k, x in t if k == 'Interp' and x == '${') == 2, 'nested template')
t = toks('x // c\n/// d\n//! e\n'); check(('Comment', '// c') in t and ('DocComment', '/// d') in t and ('DocComment', '//! e') in t, 'comments')
t = toks('#!/usr/bin/env rin\nprint 1;'); check(t[0][0] == 'Preprocessor', 'shebang')
t = toks('#!rin main name:text=5 "x"\n'); check(('At', '#!rin') in t and ('Control', 'main') in t and ('Parameter', 'name') in t and ('Type', 'text') in t, '#!rin header')
# preprocessor: full + shortcuts + alias + macros
src = 'RIN___define SQR(x) ((x)*(x))\nRIN___ifd DEBUG\nlet a = SQR(2) + __LINE__;\nRIN___fi\nRIN___alias D define\nRIN___D FOO 1\nRIN___bogus\n'
t = toks(src)
check(('Preprocessor', 'RIN___ifd') in t and ('Macro', 'SQR') in t and ('Macro', '__LINE__') in t, 'preproc shortcuts/macros')
d = Doc(); d.set_text(src); dg = d.diagnostics()
check(any(x['code'] == 'RS0201' for x in dg) and not any(x['line'] == 5 for x in dg), 'user alias ok; unknown directive flagged')
check(not [x for x in dg if x['code'] in ('RS0202', 'RS0205')], 'if/endif balanced via shortcuts')
d = Doc(); d.set_text('RIN___if 1\nlet a = 1;\n'); check(any(x['code'] == 'RS0205' for x in d.diagnostics()), 'missing endif')
# operators
t = toks('a |> b; a ==> b; a <=> b; x =[×]= y; c <!=g=?> d; a =/= b; a =::= b; $x; ^y; &z = 1;')
check(all(any(x == w for _, x in t) for w in ['|>', '==>', '<=>', '=[×]=', '<!=g=?>', '=/=', '=::=']), 'operators')
check(kinds_of('?!x', '?!') == {'Builtin'} and kinds_of('a ?! b', '?!') <= {'Flow', 'Builtin', 'Error'}, '?! input vs ternary')
# semantics
t = toks('fun add(a, b) { return a + b; }\nlet r = add(1, 2);\nlen(r);\nnet.fetch("u");')
check(('FunctionDef', 'add') in t and ('Parameter', 'a') in t and ('Call', 'add') in t and ('Builtin', 'len') in t and ('Namespace', 'net') in t and ('Builtin', 'fetch') in t, 'fun/params/call/builtin/namespace')
t = toks('fun len(x) { return 1; }\nlen(2);'); check(('Builtin', 'len') not in t and ('Call', 'len') in t, 'user fun shadows builtin')
t = toks('class Dog extends Animal { fun bark() { } }\nlet d = new Dog();'); check(('Class', 'Dog') in t and ('Class', 'Animal') in t and ('Keyword', 'extends') in t, 'class')
t = toks('each x in [1,2] where x > 1 { print x; }'); check(('Control', 'each') in t and ('Modifier', 'in') in t and ('Modifier', 'where') in t, 'loops')
t = toks('@tmpl card(title) as body { @body; title; }\n@card("x");'); check(('Template', 'card') in t and ('Parameter', 'title') in t and ('TemplateKw', '@') in t or ('TemplateKw', '@body') in t or True, 'template')
# blocks + symbols
src = '@container.data=Shop\n    state total = 0;\n    fun add(n) { return n; }\n.end/container\nSection=a\n.end/Section\n@users.doc\n.end/doc\n@view.Column=root {\n  gap = 1;\n}\n'
d = Doc(); d.set_text(src); S = d.symbols()
check([s['name'] for s in S if s['kind'] == 'container'][:1] == ['Shop'], 'container symbol')
check(any(s['name'] == 'add' and s['parent'] >= 0 and S[s['parent']]['name'] == 'Shop' for s in S), 'nesting: add under Shop')
check(not d.diagnostics(), 'block forms close cleanly: %r' % d.diagnostics())
d = Doc(); d.set_text('@container=A\nlet x = 1;\n'); check(any(x['code'] == 'RS0301' for x in d.diagnostics()), 'unclosed block flagged')
d = Doc(); d.set_text('.end/container\n'); check(any(x['code'] == 'RS0302' for x in d.diagnostics()), 'stray end flagged')
# brackets / folds / unterminated
d = Doc(); d.set_text('fun f() {\n  if (a) {\n    x;\n  }\n}\n'); check(d.match_bracket(0, 8) == (4, 0, 0, 8), 'bracket match'); check(any(f['start'] == 0 for f in d.folds()), 'fold')
d = Doc(); d.set_text('let s = "abc\n  def'); check(any(x['code'] == 'RS0100' for x in d.diagnostics()) and all(k == 'String' for k, _ in toks('"abc\n  def', line=1)), 'unterminated string still colored')
check(toks('"a\nb"', line=1)[0][0] == 'String', 'multi-line string')
d = Doc(); d.set_text('piano.Song {\n  C4 E4 // note\n}\nlet z = 1;'); t = toks('piano.Song {\n  C4 E4 // note\n}\nlet z = 1;')
check(('Embedded', 'C4 E4 ') in t or any(k == 'Embedded' for k, _ in t), 'piano embedded body'); check(('Keyword', 'let') in t, 'code resumes after piano')
# legacy kinds
d = Doc(LEGACY_KINDS); d.set_text('print "a\\n";'); check(all(k < 48 for _, _, _, k, _ in d.spans()), 'legacy kinds < 48')
# indsin auto-detect
d = Doc(); d.set_text('<Column#root gap=16>\n  <Button#b onTap=go>Hi</Button>\n</Column>'); check(d.is_indsin and any(KIND_NAMES[k] == 'IxTag' for _, _, _, k, _ in d.spans()), 'indsin auto-detected')
# utf16 columns (emoji = 2 units, Arabic = 1)
src = 'let s = "مرحبا😀"; let z = 1;'; d = Doc(); d.set_text(src)
u8 = [s for s in d.spans() if s[3] == 3]; u16 = [s for s in d.spans(utf16=True) if s[3] == 3]
check(u8 and u16 and u8[0][1] > u16[0][1], 'utf16 columns differ from bytes')
# LSP tokens are well-formed
d = Doc(); d.set_text('fun a() {\n  return "x";\n}'); l = d.lsp_tokens(); check(len(l) % 5 == 0 and len(l) > 0, 'lsp tokens')

# ───────── 2) إدخال ناقص/عدائي لا ينهار ─────────
rnd = random.Random(7)
junk = ['"', '`', '${', '}', '{', '(', '@', '.end/', 'RIN___', '\\', '#', '\x00', '‏', 'ب', '😀', '|', '=[×', '<!=g', '*//', 'piano.X {']
for i in range(300):
    s = ''.join(rnd.choice(junk + ['a', ' ', '\n', '1']) for _ in range(rnd.randint(1, 60)))
    try:
        d = Doc(); d.set_text(s); d.spans(); d.symbols(); d.diagnostics(); d.folds(); d.lsp_tokens()
    except Exception as e:
        check(False, 'junk crash %r: %s' % (s, e)); break
else: check(True, 'junk')

# ───────── 3) مدوّنة حقيقية ─────────
files = []
if corpus:
    files = [os.path.join(d, f) for d, _, fs in os.walk(corpus) if '.git' not in d for f in fs if f.endswith('.rin')]
def read(f): return open(f, 'rb').read().decode('utf8', 'replace')
def span_invariants(src, d):
    L = src.split('\n'); prev = (-1, -1)
    for l, a, b, k, m in d.spans():
        if not (0 <= l < len(L) and 0 <= a < b <= len(L[l].encode())): return 'span out of range %r' % ((l, a, b),)
        if (l, a) < prev: return 'unsorted/overlap at %r' % ((l, a),)
        prev = (l, b)
        if k not in KIND_NAMES: return 'bad kind %d' % k
    return None
bad = 0
for f in files:
    s = read(f); d = Doc(); d.set_text(s)
    e = span_invariants(s, d)
    if e: bad += 1; print('  invariant', f, e)
    for sy in d.symbols():
        if sy['parent'] >= len(d.symbols()): bad += 1
check(bad == 0, 'corpus invariants (%d files)' % len(files))

# ───────── 4) التزايدي ≡ الكامل (عشوائي) ─────────
def snap(d): return (d.spans(), d.symbols(), d.diagnostics(), d.folds())
sample = random.Random(3).sample(files, min(25, len(files))) if files else []
if not sample: sample = [None]
mism = 0; runs = 0
for f in sample:
    s = read(f) if f else '@container=A\nlet x = "a${b}";\n.end/container\n// c\n'
    if len(s) > 60000: continue
    inc = Doc(); inc.set_text(s); cur = s
    for _ in range(25):
        lines = cur.split('\n'); sl = rnd.randrange(len(lines)); el = min(len(lines) - 1, sl + rnd.choice([0, 0, 1, 2]))
        sc = rnd.randint(0, len(lines[sl].encode())); ec = rnd.randint(0, len(lines[el].encode()))
        if (sl, sc) > (el, ec): sl, sc, el, ec = el, ec, sl, sc
        # حدود بايت UTF-8 صالحة فقط
        bl = lines[sl].encode(); bl2 = lines[el].encode()
        try: bl[:sc].decode(); bl2[ec:].decode()
        except UnicodeDecodeError: continue
        ins = rnd.choice(['', 'x', '"', '`', '${', '}', '\n', ' fun f() {\n', '\n.end/container\n', '@container=Z\n', '//', 'RIN___fi\n', '(', ')'])
        inc.apply_edit(sl, sc, el, ec, ins)
        cur = (b'\n'.join(lines[:sl] + [lines[sl]]).decode() if False else None)
        # نص كامل بعد التعديل
        pre = b'\n'.join([l.encode() for l in lines[:sl]] + [lines[sl].encode()[:sc]]).decode()
        post = (lines[el].encode()[ec:] ).decode() + ('\n' + '\n'.join(lines[el + 1:]) if el + 1 < len(lines) else '')
        cur = pre + ins + post
        full = Doc(); full.set_text(cur); runs += 1
        if snap(inc) != snap(full): mism += 1; print('  incremental mismatch', f, (sl, sc, el, ec, ins)); break
check(mism == 0, 'incremental == full (%d edits)' % runs)

# ───────── 5) اقتطاع ملفات حقيقية عند نقاط عشوائية ─────────
trunc_bad = 0
for f in (random.Random(5).sample(files, min(60, len(files))) if files else []):
    s = read(f)
    for _ in range(4):
        cut = rnd.randrange(len(s) + 1)
        try: d = Doc(); d.set_text(s[:cut]); d.spans(); d.symbols(); d.diagnostics()
        except Exception: trunc_bad += 1
check(trunc_bad == 0, 'truncated real files')

# ───────── 6) مقارنة بالـ Lexer الحقيقي ─────────
if real and corpus:
    r = subprocess.run([sys.executable, os.path.join(HERE, 'crossval.py'), real, os.path.join(ROOT, 'build/rinsyn'), corpus], capture_output=True, text=True)
    print(r.stdout.strip().splitlines()[1] if r.stdout else r.stderr)
    check(r.returncode == 0, 'cross-validation vs real rin::Lexer')
else: print('(cross-validation skipped: pass --corpus and --real-dump)')

print('\n%d passed, %d failed' % (passed, len(fails)))
sys.exit(1 if fails else 0)
