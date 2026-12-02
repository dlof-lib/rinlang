"""يولّد قواعد TextMate (GitHub/VS Code/Sublime/…) من spec — تقريب regex لما يفعله محرك RinSyn الدقيق.
المحرك الدقيق (C++) هو المرجع؛ هذه القواعد للمنصات التي لا تستطيع تشغيله (GitHub linguist, Shiki, …)."""
import json, re

def alt(words):
    ws = sorted({w for w in words if re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', w)}, key=lambda w: (-len(w), w))
    return '|'.join(ws)

def build(spec, auto):
    sc = {k['name']: k['scope'] for k in spec['kinds']}
    S = lambda n: sc.get(n, 'source.rin')
    kor = spec['kindOfReserved']
    by = {}
    for w, k in kor.items(): by.setdefault(k, []).append(w)
    pp = spec['preprocessor']
    ppwords = list(pp['directives']) + list(pp['shortcuts'].keys() if isinstance(pp['shortcuts'], dict) else [x[0] for x in pp['shortcuts']])
    esc_single = re.escape(spec['escapes']['single']).replace('/', '/')
    escape = {'name': S('Escape'), 'match': r'\\(?:[%s]|x[0-9A-Fa-f]{2}|u[0-9A-Fa-f]{4}|U[0-9A-Fa-f]{8}|[xuodBXNcRs]\{[^}\n]*\}|:[A-Za-z0-9_+\-]+:)' % spec['escapes']['single'].replace('\\', '\\\\').replace(']', '\\]').replace('-', '\\-').replace('^', '\\^')}
    ops = sorted(spec['operators'], key=lambda o: -len(o))
    opre = '|'.join(re.escape(o) for o in ops if not re.fullmatch(r'[A-Za-z]+', o))
    nsnames = list(auto['namespaces'].keys())
    inc = lambda n: {'include': '#' + n}
    R = {
        'comments': {'patterns': [
            {'name': S('DocComment'), 'match': r'//[/!].*$'},
            {'name': S('Comment'), 'match': r'//.*$'}]},
        'strings': {'patterns': [
            {'name': S('String'), 'begin': '"', 'end': '"', 'patterns': [inc('escape')]},
            {'name': 'string.template.rin', 'begin': '`', 'end': '`', 'patterns': [inc('escape'), inc('interp')]}]},
        'escape': escape,
        'interp': {'name': 'meta.interpolation.rin', 'begin': r'\$\{', 'end': r'\}',
                   'beginCaptures': {'0': {'name': S('Interp')}}, 'endCaptures': {'0': {'name': S('Interp')}},
                   'patterns': [{'match': r':[^}\n`"]*(?=\})', 'name': S('FormatSpec')}, inc('code')]},
        'preproc': {'patterns': [
            {'name': S('Preprocessor'), 'match': r'^\s*RIN___(?:%s)\b' % alt(ppwords) if ppwords else r'^\s*RIN___\w+'},
            {'name': S('Preprocessor'), 'match': r'^\s*RIN___\w+'},
            {'name': S('Macro'), 'match': r'\b(?:%s)\b' % alt(pp['builtinMacros'])}]},
        'shebang': {'patterns': [
            {'name': S('At'), 'match': r'^#!rin\b'}, {'name': S('Preprocessor'), 'match': r'^#!.*$'}]},
        'numbers': {'name': S('Number'), 'match': r'\b(?:0[xX][0-9A-Fa-f_]+|0[bB][01_]+|0[oO][0-7_]+|\d[\d_]*(?:\.\d[\d_]*)?(?:[eE][+-]?\d+)?[kKMBT]?)\b'},
        'blocks': {'patterns': [
            {'name': S('At'), 'match': r'^\s*\.end(?:/[A-Za-z_]\w*)*'},
            {'match': r'^\s*(@)(%s)\b' % alt(spec['blockTags']), 'captures': {'1': {'name': S('At')}, '2': {'name': S('Type')}}},
            {'match': r'^\s*(%s)\s*(=)' % alt(spec['wordBlockOpeners']), 'captures': {'1': {'name': S('Type')}, '2': {'name': S('Operator')}}}]},
        'keywords': {'patterns': [
            {'name': S('Control'), 'match': r'\b(?:%s)\b' % alt(by.get('Control', []) + spec['loopStarters'] + spec['flowWords'])},
            {'name': S('Constant'), 'match': r'\b(?:%s)\b' % alt(by.get('Constant', []))},
            {'name': S('Compare'), 'match': r'\b(?:%s)\b' % alt(by.get('Compare', []))},
            {'name': S('Modifier'), 'match': r'\b(?:%s)\b' % alt(spec['loopModifiers'])},
            {'name': S('Type'), 'match': r'\b(?:%s)\b' % alt(by.get('Type', []))},
            {'name': S('Keyword'), 'match': r'\b(?:%s)\b' % alt(by.get('Keyword', []) + spec['oopWords'] + spec['contextualCore'])}]},
        'defs': {'patterns': [
            {'match': r'\b(fun|function)\s+([A-Za-z_\u0080-\uffff]\w*)', 'captures': {'1': {'name': S('Keyword')}, '2': {'name': S('FunctionDef')}}},
            {'match': r'\b(class|struct|interface|trait|enum|extends)\s+([A-Za-z_\u0080-\uffff]\w*)', 'captures': {'1': {'name': S('Keyword')}, '2': {'name': S('Class')}}}]},
        'builtins': {'patterns': [
            {'match': r'\b(%s)(?=\s*\.)' % alt(nsnames), 'name': S('Namespace')},
            {'match': r'\b(?:%s)(?=\s*\()' % alt(auto['builtins']), 'name': S('Builtin')},
            {'match': r'\b[A-Za-z_]\w*(?=\s*\()', 'name': S('Call')}]},
        'operators': {'patterns': [
            {'name': S('Operator'), 'match': opre},
            {'name': S('Operator'), 'match': r'[$^&](?=\s)'}]},
        'code': {'patterns': [inc('comments'), inc('strings'), inc('numbers'), inc('defs'), inc('keywords'), inc('builtins'), inc('operators'),
                              {'match': r'[()\[\]{}]', 'name': S('Bracket')}, {'match': r'[,;:.]', 'name': S('Punct')}]},
    }
    g = {'$schema': 'https://raw.githubusercontent.com/martinring/tmlanguage/master/tmlanguage.json',
         'name': 'Rin', 'scopeName': spec['scopeName'], 'fileTypes': [e.lstrip('.') for e in spec['fileExtensions']],
         'patterns': [inc('shebang'), inc('preproc'), inc('blocks'), inc('code')], 'repository': R}
    return json.dumps(g, ensure_ascii=False, indent=1) + '\n'
