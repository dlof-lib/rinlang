// ============================================================================
//  RinWeb — 04 المفسّر (Interpreter): يحوّل AST إلى مغلّفات (closures) ثم ينفّذها
// ============================================================================
class Env {
  constructor(parent) { this.v = new Map(); this.p = parent || null; }
  lookup(name) { for (let e = this; e; e = e.p) if (e.v.has(name)) return e; return null; }
}
const BRK = { k: 'brk' }, CNT = { k: 'cnt' };
class Ret { constructor(v) { this.v = v; } }

function needsScope(stmts) { return stmts.some(s => s.t === 'let' || s.t === 'fundecl'); }

class Interpreter {
  constructor(opts) {
    opts = opts || {};
    this.globals = new Env(null);
    for (const [k, v] of GLOBALS()) this.globals.v.set(k, v);
    this.imported = new Set();
    this.file = opts.file || '<rin>';
    if (opts.out) R.out = opts.out;
    this.depth = 0;
  }

  // ---------------------------------------------------------- واجهة عامة
  run(src, file) { return this.runAst(parse(src, file), file); }
  runAst(ast, file) {
    R.file = file || this.file;
    const body = ast.body.map(s => this.stmt(s));
    hoist(ast.body, this.globals, this);
    for (const f of body) { const r = f(this.globals); if (r instanceof Ret) return r.v; }
    return null;
  }
  get(name) { const e = this.globals.lookup(name); return e ? e.v.get(name) : undefined; }
  set(name, v) { const e = this.globals.lookup(name) || this.globals; e.v.set(name, v); }
  call(name, args) { const f = this.get(name); return callv(f, args || [], R.line, name); }
  has(name) { return !!this.globals.lookup(name); }

  importLib(path, line) {
    const dir = dirOf(R.file);
    const key = R.importMap[dir + '\0' + path] || (R.libs[path] !== undefined ? path : null);
    if (key === null) throw rerr('E0035', 'import: library `' + U.dec(path) + '` is not loaded', line);
    if (this.imported.has(key)) return;
    this.imported.add(key);
    const src = R.libs[key];
    const saveFile = R.file;
    this.runAst(parse(preprocess(src.src !== undefined ? src.src : src), key), key);
    R.file = saveFile;
  }

  // ---------------------------------------------------------- تعابير
  expr(n) {
    const self = this;
    switch (n.t) {
      case 'num': case 'str': case 'bool': { const v = n.v; return () => v; }
      case 'nil': return () => null;
      case 'lit': { const v = n.v; return () => v; }
      case 'var': {
        const name = n.name, line = n.line;
        return (env) => {
          for (let e = env; e; e = e.p) { const v = e.v.get(name); if (v !== undefined || e.v.has(name)) return v; }
          throw rerr('E0001', 'undefined variable `' + U.dec(name) + '`', line);
        };
      }
      case 'arr': { const it = n.items.map(x => this.expr(x)); return (env) => it.map(f => f(env)); }
      case 'map': {
        const ks = n.entries.map(e => this.expr(e[0])), vs = n.entries.map(e => this.expr(e[1]));
        return (env) => { const m = new RMap(); for (let i = 0; i < ks.length; i++) { const k = ks[i](env); m.set(typeof k === 'string' ? k : strv(k), vs[i](env)); } return m; };
      }
      case 'un': { const e = this.expr(n.e), op = n.op, line = n.line; return (env) => unop(op, e(env), line); }
      case 'bin': {
        const l = this.expr(n.l), r = this.expr(n.r), op = n.op, line = n.line;
        if (op === '+') return (env) => { const a = l(env), b = r(env); return (typeof a === 'number' && typeof b === 'number') ? a + b : binop('+', a, b, line); };
        return (env) => binop(op, l(env), r(env), line);
      }
      case 'log': {
        const l = this.expr(n.l), r = this.expr(n.r);
        return n.op === 'and' ? (env) => { const a = l(env); return truthy(a) ? r(env) : a; } : (env) => { const a = l(env); return truthy(a) ? a : r(env); };
      }
      case 'cond': { const c = this.expr(n.c), a = this.expr(n.a), b = this.expr(n.b); return (env) => truthy(c(env)) ? a(env) : b(env); }
      case 'idx': { const o = this.expr(n.o), i = this.expr(n.i), line = n.line; return (env) => getIndex(o(env), i(env), line); }
      case 'mem': { const o = this.expr(n.o), name = n.name, line = n.line; return (env) => getMember(o(env), name, line); }
      case 'call': {
        const f = this.expr(n.f), args = n.args.map(a => this.expr(a)), line = n.line;
        const nm = n.f.t === 'var' ? n.f.name : (n.f.t === 'mem' ? n.f.name : '');
        return (env) => {
          const fv = f(env);
          const av = new Array(args.length); for (let i = 0; i < args.length; i++) av[i] = args[i](env);
          R.line = line;
          return callv(fv, av, line, nm);
        };
      }
      case 'fn': return this.fnExpr(n);
      case 'assign': return this.assign(n);
    }
    throw new RinError('E0013', 'unknown expression ' + n.t, n.line);
  }

  assign(n) {
    const t = n.target, op = n.op, line = n.line, val = this.expr(n.value);
    const combine = op === '=' ? null : op[0];
    const apply = (old, v) => combine ? binop(combine, old, v, line) : v;
    if (t.t === 'var') {
      const name = t.name;
      return (env) => {
        const e = env.lookup(name);
        if (!e) throw rerr('E0001', 'undefined variable `' + U.dec(name) + '`', line);
        const v = apply(combine ? e.v.get(name) : undefined, val(env)); e.v.set(name, v); return v;
      };
    }
    if (t.t === 'idx') {
      const o = this.expr(t.o), i = this.expr(t.i);
      return (env) => { const ov = o(env), iv = i(env); const v = apply(combine ? getIndex(ov, iv, line) : undefined, val(env)); return setIndex(ov, iv, v, line); };
    }
    const o = this.expr(t.o), name = t.name;
    return (env) => { const ov = o(env); const v = apply(combine ? getMember(ov, name, line) : undefined, val(env)); return setIndex(ov, name, v, line); };
  }

  fnExpr(n) {
    if (n._c) return n._c;
    const params = n.params, np = params.length, name = n.name;
    const bodyStmts = n.body.body.map(s => this.stmt(s));
    const stmts = n.body.body, self = this;
    return n._c = (env) => {
      const f = function (...args) {
        if (args.length !== np) throw rerr('E0007', 'invalid number of arguments for `' + (name ? U.dec(name) : 'function') + '`');
        if (++self.depth > 2400) { self.depth = 0; throw rerr('E0030', 'stack overflow (recursion too deep)'); }
        try {
          const e = new Env(env);
          for (let i = 0; i < np; i++) e.v.set(params[i], args[i]);
          hoist(stmts, e, self);
          for (let i = 0; i < bodyStmts.length; i++) {
            const r = bodyStmts[i](e);
            if (r instanceof Ret) return r.v;
          }
          return null;
        } finally { self.depth--; }
      };
      f.rinName = name; f.arity = np; f.decl = n;
      return f;
    };
  }

  // ---------------------------------------------------------- عبارات
  stmt(n) {
    const line = n.line;
    switch (n.t) {
      case 'expr': { const e = this.expr(n.e); return (env) => { R.line = line; e(env); }; }
      case 'let': {
        const init = n.init ? this.expr(n.init) : null, name = n.name;
        return (env) => { R.line = line; env.v.set(name, init ? init(env) : null); };
      }
      case 'fundecl': return () => {};          // تُرفع (hoist) عند دخول النطاق
      case 'print': { const a = n.args.map(x => this.expr(x)); return (env) => { R.line = line; R.out(a.map(f => strv(f(env))).join(' ') + '\n'); }; }
      case 'import': return () => { R.line = line; this.importLib(n.path, line); };
      case 'block': {
        const body = n.body.map(s => this.stmt(s)), stmts = n.body, sc = needsScope(stmts);
        return (env) => {
          const e = sc ? new Env(env) : env; if (sc) hoist(stmts, e, this);
          for (let i = 0; i < body.length; i++) { const r = body[i](e); if (r !== undefined) return r; }
        };
      }
      case 'if': {
        const c = this.expr(n.cond), a = this.stmt(n.then), b = n.els ? this.stmt(n.els) : null;
        return (env) => { R.line = line; if (truthy(c(env))) return a(env); else if (b) return b(env); };
      }
      case 'while': {
        const c = this.expr(n.cond), body = this.stmt(n.body);
        return (env) => { while (truthy(c(env))) { const r = body(env); if (r === BRK) break; if (r === CNT) continue; if (r instanceof Ret) return r; } };
      }
      case 'for': {
        const init = n.init ? this.stmt(n.init) : null, c = n.cond ? this.expr(n.cond) : null, step = n.step ? this.expr(n.step) : null, body = this.stmt(n.body);
        return (env) => {
          const e = new Env(env); if (init) init(e);
          while (!c || truthy(c(e))) {
            const r = body(e); if (r === BRK) break; if (r instanceof Ret) return r;
            if (step) step(e);
          }
        };
      }
      case 'forin': {
        const it = this.expr(n.iter), body = this.stmt(n.body), name = n.name;
        return (env) => {
          R.line = line;
          for (const x of iterOf(it(env), line)) {
            const e = new Env(env); e.v.set(name, x);
            const r = body(e); if (r === BRK) break; if (r instanceof Ret) return r;
          }
        };
      }
      case 'ret': { const e = n.e ? this.expr(n.e) : null; return (env) => { R.line = line; return new Ret(e ? e(env) : null); }; }
      case 'brk': return () => BRK;
      case 'cont': return () => CNT;
      case 'throw': { const e = this.expr(n.e); return (env) => { R.line = line; const v = e(env); throw new RinError('', strv(v), line, v); }; }
      case 'try': {
        const body = this.stmt(n.body), h = n.handler ? this.stmt(n.handler) : null, fin = n.fin ? this.stmt(n.fin) : null, name = n.name;
        return (env) => {
          try { return body(env); }
          catch (err) {
            if (!h) throw err;
            if (!(err instanceof RinError)) { if (err instanceof RangeError) err = new RinError('E0030', 'stack overflow', R.line); else throw err; }
            const e = new Env(env);
            if (name) e.v.set(name, errToMap(err));
            return h(e);
          } finally { if (fin) fin(env); }
        };
      }
    }
    throw new RinError('E0013', 'unknown statement ' + n.t, n.line);
  }
}

function errToMap(err) {
  const m = new RMap();
  if (err.isThrow) { m.set('value', err.value === undefined ? err.rawMessage : err.value); m.set('message', err.rawMessage); m.set('line', err.line); }
  else { m.set('message', err.message); m.set('line', err.line); m.set('code', err.code); }
  return m;
}

// رفع تعريفات fun إلى بداية النطاق ليمكن استدعاؤها قبل موضع تعريفها
function hoist(stmts, env, interp) {
  for (const s of stmts) if (s.t === 'fundecl') env.v.set(s.name, interp.fnExpr(s.fn)(env));
}
