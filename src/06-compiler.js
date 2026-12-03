// ============================================================================
//  RinWeb — 06 المصرِّف (Compiler): AST → شيفرة JavaScript مقروءة وسريعة
//  • المتغيّرات المحلية ← let في JS (نطاق كتلي مطابق)، والعلوية ← خصائص كائن العموميات G
//  • الاختبار التفاضلي: ناتج المصرَّف == ناتج المفسّر على كل الاختبارات (test/differential.js)
// ============================================================================
const OPS = {
  add: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a + b : binop('+', a, b, l),
  sub: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a - b : binop('-', a, b, l),
  mul: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a * b : binop('*', a, b, l),
  div: (a, b, l) => binop('/', a, b, l), mod: (a, b, l) => binop('%', a, b, l),
  lt: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a < b : binop('<', a, b, l),
  le: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a <= b : binop('<=', a, b, l),
  gt: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a > b : binop('>', a, b, l),
  ge: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a >= b : binop('>=', a, b, l),
  eq: (a, b) => equals(a, b), ne: (a, b) => !equals(a, b),
  not: (v) => !truthy(v), neg: (v, l) => unop('-', v, l), t: truthy,
  gi: getIndex, gm: getMember, iter: iterOf, str: strv,
  si: setIndex,
  sic(o, i, op, rhs, l) { return setIndex(o, i, binop(op, getIndex(o, i, l), rhs, l), l); },
  smc(o, n, op, rhs, l) { return setIndex(o, n, binop(op, getMember(o, n, l), rhs, l), l); },
  mkmap(kv) { const m = new RMap(); for (let i = 0; i < kv.length; i += 2) { const k = kv[i]; m.set(typeof k === 'string' ? k : strv(k), kv[i + 1]); } return m; },
  notfn(f, l, nm) { throw rerr('E0006', '`' + U.dec(nm || show(f)) + '` is not a function', l); },
  undef(nm, l) { throw rerr('E0001', 'undefined variable `' + U.dec(nm) + '`', l); },
  arity(nm) { throw rerr('E0007', 'invalid number of arguments for `' + U.dec(nm || 'function') + '`'); },
  fn(f, name, arity) { f.rinName = name; f.arity = arity; return f; },
  err(e) {
    if (e instanceof RinError) return errToMap(e);
    if (e instanceof RangeError) return errToMap(new RinError('E0030', 'stack overflow', R.line));
    throw e;
  },
  print(a) { R.out(a.map(strv).join(' ') + '\n'); },
  thr(v, l) { throw new RinError('', strv(v), l, v); },
  setg(G, nm, v, l) { if (G[nm] === undefined) throw rerr('E0001', 'undefined variable `' + U.dec(nm) + '`', l); return (G[nm] = v); },
};

function mangle(n) { return 'v_' + n.replace(/[^A-Za-z0-9_]/g, c => '$' + c.charCodeAt(0).toString(16)); }
const js = s => JSON.stringify(s).replace(/\u2028/g, '\\u2028').replace(/\u2029/g, '\\u2029');

class Compiler {
  constructor() { this.scopes = []; this.tmp = 0; this.fnTmps = []; }
  // ---- نطاقات
  push() { this.scopes.push(new Set()); }
  pop() { this.scopes.pop(); }
  declared(n) { return this.scopes.length ? this.scopes[this.scopes.length - 1].has(n) : false; }
  declare(n) { if (this.scopes.length) this.scopes[this.scopes.length - 1].add(n); }
  isLocal(n) { for (let i = this.scopes.length - 1; i >= 0; i--) if (this.scopes[i].has(n)) return true; return false; }
  isTop() { return this.scopes.length === 0; }
  newTmp() { const t = '$t' + (++this.tmp); this.fnTmps[this.fnTmps.length - 1].push(t); return t; }

  unit(ast) {
    this.fnTmps.push([]);
    const hoisted = this.hoistFns(ast.body);
    const body = ast.body.map(s => this.stmt(s)).join('\n');
    const tmps = this.fnTmps.pop();
    return (tmps.length ? 'let ' + tmps.join(',') + ';\n' : '') + hoisted + body;
  }
  hoistFns(stmts) {
    let o = '';
    for (const s of stmts) if (s.t === 'fundecl') {
      if (this.isTop()) o += 'G[' + js(s.name) + '] = ' + this.fn(s.fn) + ';\n';
      else { this.declare(s.name); o += 'let ' + mangle(s.name) + ' = ' + this.fn(s.fn) + ';\n'; }
    }
    return o;
  }
  fn(n) {
    this.push(); this.fnTmps.push([]);
    for (const p of n.params) this.declare(p);
    const hoisted = this.hoistFns(n.body.body);
    const body = n.body.body.map(s => this.stmt(s)).join('\n');
    const tmps = this.fnTmps.pop(); this.pop();
    const ps = n.params.map(mangle).join(', ');
    return '$.fn(function (' + ps + ') {\nif (arguments.length !== ' + n.params.length + ') $.arity(' + js(n.name) + ');\n' +
      (tmps.length ? 'let ' + tmps.join(',') + ';\n' : '') + hoisted + body + '\nreturn null;\n}, ' + js(n.name) + ', ' + n.params.length + ')';
  }

  // ---- عبارات
  stmt(n) {
    const L = '$R.line=' + n.line + ';';
    switch (n.t) {
      case 'expr': return L + this.expr(n.e) + ';';
      case 'let': {
        const init = n.init ? this.expr(n.init) : 'null';
        if (this.isTop()) return L + 'G[' + js(n.name) + '] = ' + init + ';';
        if (this.declared(n.name)) return L + mangle(n.name) + ' = ' + init + ';';
        const r = L + 'let ' + mangle(n.name) + ' = ' + init + ';'; this.declare(n.name); return r;
      }
      case 'fundecl': return '';
      case 'print': return L + '$.print([' + n.args.map(a => this.expr(a)).join(', ') + ']);';
      case 'import': return L + '$.importLib(' + js(n.path) + ', ' + n.line + ');';
      case 'block': { this.push(); const h = this.hoistFns(n.body); const b = n.body.map(s => this.stmt(s)).join('\n'); this.pop(); return '{\n' + h + b + '\n}'; }
      case 'if': return L + 'if ($.t(' + this.expr(n.cond) + ')) ' + this.scoped(n.then) + (n.els ? ' else ' + this.scoped(n.els) : '');
      case 'while': return 'while ($.t(' + this.expr(n.cond) + ')) ' + this.scoped(n.body);
      case 'for': {
        this.push();
        const init = n.init ? this.stmt(n.init) : '';
        const c = n.cond ? '$.t(' + this.expr(n.cond) + ')' : '';
        const st = n.step ? this.expr(n.step) : '';
        const body = this.scoped(n.body);
        this.pop();
        return '{\n' + init + '\nfor (; ' + c + '; ' + st + ') ' + body + '\n}';
      }
      case 'forin': {
        const it = this.expr(n.iter);
        this.push(); this.declare(n.name);
        const body = this.scoped(n.body); this.pop();
        return L + 'for (const $x of $.iter(' + it + ', ' + n.line + ')) { let ' + mangle(n.name) + ' = $x; ' + body + ' }';
      }
      case 'ret': return L + 'return ' + (n.e ? this.expr(n.e) : 'null') + ';';
      case 'brk': return 'break;';
      case 'cont': return 'continue;';
      case 'throw': return L + '$.thr(' + this.expr(n.e) + ', ' + n.line + ');';
      case 'try': {
        let o = 'try ' + this.scoped(n.body);
        if (n.handler) {
          this.push(); if (n.name) this.declare(n.name);
          o += ' catch ($e) { ' + (n.name ? 'let ' + mangle(n.name) + ' = $.err($e); ' : '$.err($e); ') + this.scoped(n.handler) + ' }';
          this.pop();
        }
        if (n.fin) o += ' finally ' + this.scoped(n.fin);
        return o;
      }
    }
    throw new RinError('E0013', 'compiler: unknown statement ' + n.t, n.line);
  }
  scoped(n) { return n.t === 'block' ? this.stmt(n) : '{ ' + (this.push(), '') + this.stmt(n) + (this.pop(), '') + ' }'; }

  ref(name, line) {
    if (this.isLocal(name)) return mangle(name);
    return '(G[' + js(name) + '] !== undefined ? G[' + js(name) + '] : $.undef(' + js(name) + ', ' + line + '))';
  }
  expr(n) {
    switch (n.t) {
      case 'num': return Number.isFinite(n.v) ? (n.v < 0 || Object.is(n.v, -0) ? '(' + n.v + ')' : String(n.v)) : (n.v > 0 ? 'Infinity' : '-Infinity');
      case 'str': return js(n.v);
      case 'bool': return n.v ? 'true' : 'false';
      case 'nil': return 'null';
      case 'var': return this.ref(n.name, n.line);
      case 'arr': return '[' + n.items.map(x => this.expr(x)).join(', ') + ']';
      case 'map': return '$.mkmap([' + n.entries.map(e => this.expr(e[0]) + ', ' + this.expr(e[1])).join(', ') + '])';
      case 'un': return n.op === '!' ? '$.not(' + this.expr(n.e) + ')' : '$.neg(' + this.expr(n.e) + ', ' + n.line + ')';
      case 'bin': {
        const f = { '+': 'add', '-': 'sub', '*': 'mul', '/': 'div', '%': 'mod', '<': 'lt', '<=': 'le', '>': 'gt', '>=': 'ge', '==': 'eq', '!=': 'ne' }[n.op];
        return '$.' + f + '(' + this.expr(n.l) + ', ' + this.expr(n.r) + ', ' + n.line + ')';
      }
      case 'log': { const t = this.newTmp(); return n.op === 'and' ? '(' + t + ' = ' + this.expr(n.l) + ', $.t(' + t + ') ? ' + this.expr(n.r) + ' : ' + t + ')' : '(' + t + ' = ' + this.expr(n.l) + ', $.t(' + t + ') ? ' + t + ' : ' + this.expr(n.r) + ')'; }
      case 'cond': return '($.t(' + this.expr(n.c) + ') ? ' + this.expr(n.a) + ' : ' + this.expr(n.b) + ')';
      case 'idx': return '$.gi(' + this.expr(n.o) + ', ' + this.expr(n.i) + ', ' + n.line + ')';
      case 'mem': return '$.gm(' + this.expr(n.o) + ', ' + js(n.name) + ', ' + n.line + ')';
      case 'call': {
        const t = this.newTmp(); const nm = n.f.t === 'var' || n.f.t === 'mem' ? n.f.name : '';
        return '(' + t + ' = ' + this.expr(n.f) + ', typeof ' + t + " === 'function' ? " + t + '(' + n.args.map(a => this.expr(a)).join(', ') + ') : $.notfn(' + t + ', ' + n.line + ', ' + js(nm) + '))';
      }
      case 'fn': return this.fn(n);
      case 'assign': return this.assign(n);
    }
    throw new RinError('E0013', 'compiler: unknown expression ' + n.t, n.line);
  }
  assign(n) {
    const t = n.target, line = n.line, comb = n.op === '=' ? null : n.op[0];
    const opn = { '+': 'add', '-': 'sub', '*': 'mul', '/': 'div', '%': 'mod' };
    if (t.t === 'var') {
      const cur = this.ref(t.name, line), rhs = comb ? '$.' + opn[comb] + '(' + cur + ', ' + this.expr(n.value) + ', ' + line + ')' : this.expr(n.value);
      if (this.isLocal(t.name)) return '(' + mangle(t.name) + ' = ' + rhs + ')';
      return '$.setg(G, ' + js(t.name) + ', ' + rhs + ', ' + line + ')';
    }
    if (t.t === 'idx') return comb ? '$.sic(' + this.expr(t.o) + ', ' + this.expr(t.i) + ', ' + js(comb) + ', ' + this.expr(n.value) + ', ' + line + ')'
      : '$.si(' + this.expr(t.o) + ', ' + this.expr(t.i) + ', ' + this.expr(n.value) + ', ' + line + ')';
    return comb ? '$.smc(' + this.expr(t.o) + ', ' + js(t.name) + ', ' + js(comb) + ', ' + this.expr(n.value) + ', ' + line + ')'
      : '$.si(' + this.expr(t.o) + ', ' + js(t.name) + ', ' + this.expr(n.value) + ', ' + line + ')';
  }
}

/** يصرِّف مصدر Rin إلى نص JavaScript لدالة (G, $, $R) */
function compileToJS(src, file) {
  const ast = parse(preprocess(U.enc(src)), file);
  return new Compiler().unit(ast);
}

/** بيئة تشغيل للشيفرة المصرَّفة: عمومياتها G (كائن بلا نموذج أولي) */
class CompiledRuntime {
  constructor(opts) {
    opts = opts || {}; this.buffer = [];
    this.G = Object.create(null);
    for (const [k, v] of GLOBALS()) this.G[k] = v;
    this.imported = new Set();
    R.out = opts.out || ((s) => this.buffer.push(s));
    const self = this;
    this.$ = Object.assign({}, OPS, {
      importLib(path, line) {
        const dir = dirOf(R.file);
        const key = R.importMap[dir + '\0' + path] || (R.libs[path] !== undefined ? path : null);
        if (key === null) throw rerr('E0035', 'import: library `' + U.dec(path) + '` is not loaded', line);
        if (self.imported.has(key)) return; self.imported.add(key);
        const src = R.libs[key]; const save = R.file; R.file = key;
        self.exec(U.dec(src.src !== undefined ? src.src : src), key); R.file = save;
      },
    });
  }
  exec(src, file) {
    const code = compileToJS(src, file);
    const f = new Function('G', '$', '$R', code);
    R.file = file || R.file; f(this.G, this.$, R); return null;
  }
  run(src, file) { return this.exec(src, file); }
  call(name, args) { return callv(this.G[name], args || [], R.line, name); }
  get(name) { return this.G[name]; }
  set(name, v) { this.G[name] = v; }
  output() { return U.dec(this.buffer.join('')); }
}
