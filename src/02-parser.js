// ============================================================================
//  RinWeb — 02 المحلّل النحوي (Parser) → شجرة AST
// ============================================================================
class Parser {
  constructor(toks, file) { this.t = toks; this.p = 0; this.file = file || '<rin>'; }
  get cur() { return this.t[this.p]; }
  peek(o = 1) { return this.t[Math.min(this.p + o, this.t.length - 1)]; }
  err(msg, tok) { tok = tok || this.cur; return new RinError('E0012', msg, tok.line); }
  isOp(v) { const c = this.cur; return c.k === 'op' && c.v === v; }
  isKw(v) { const c = this.cur; return c.k === 'kw' && c.v === v; }
  eatOp(v) { if (this.isOp(v)) { this.p++; return true; } return false; }
  eatKw(v) { if (this.isKw(v)) { this.p++; return true; } return false; }
  needOp(v, what) {
    if (!this.isOp(v)) throw this.err(what || ("Expected '" + v + "'") + (this.cur.k === 'eof' ? '' : ' — found `' + U.dec(String(this.cur.v)) + '`'));
    return this.t[this.p++];
  }
  semi(what) {
    if (this.eatOp(';')) return;
    if (this.isOp('}') || this.cur.k === 'eof') return; // تساهل عند آخر عبارة في كتلة/ملف
    throw this.err("Expected ';' after " + what + ' — found `' + U.dec(String(this.cur.v)) + '`');
  }
  ident(what) {
    const c = this.cur;
    if (c.k === 'id') { this.p++; return c.v; }
    throw this.err('Expected ' + (what || 'identifier') + ' — found `' + U.dec(String(c.v)) + '`');
  }

  program() { const body = []; while (this.cur.k !== 'eof') body.push(this.statement()); return { t: 'prog', body }; }

  block() {
    const open = this.needOp('{', "Expected '{'");
    const body = [];
    while (!this.isOp('}')) { if (this.cur.k === 'eof') throw this.err("Expected '}' to close block opened at line " + open.line); body.push(this.statement()); }
    this.p++;
    return { t: 'block', body, line: open.line };
  }

  statement() {
    const c = this.cur, line = c.line;
    if (c.k === 'op') {
      if (c.v === '{') return this.block();
      if (c.v === ';') { this.p++; return { t: 'block', body: [], line }; }
      if (c.v === '@') return this.atStmt();
    }
    if (c.k === 'kw') {
      switch (c.v) {
        case 'let': return this.letStmt();
        case 'fun': if (this.peek().k === 'id') return this.funDecl(); break;
        case 'if': return this.ifStmt();
        case 'while': { this.p++; this.needOp('('); const cond = this.expr(); this.needOp(')'); return { t: 'while', cond, body: this.statement(), line }; }
        case 'for': return this.forStmt();
        case 'return': { this.p++; let e = null; if (!this.isOp(';') && !this.isOp('}')) e = this.expr(); this.semi('return'); return { t: 'ret', e, line }; }
        case 'break': this.p++; this.semi('break'); return { t: 'brk', line };
        case 'continue': this.p++; this.semi('continue'); return { t: 'cont', line };
        case 'throw': { this.p++; const e = this.expr(); this.semi('throw'); return { t: 'throw', e, line }; }
        case 'try': return this.tryStmt();
        case 'print': {
          this.p++; const args = [];
          if (!this.isOp(';')) { do { args.push(this.expr()); } while (this.eatOp(',')); }
          this.semi('print statement'); return { t: 'print', args, line };
        }
        case 'import': { this.p++; const s = this.cur; if (s.k !== 'str') throw this.err('Expected path string after import'); this.p++; this.semi('import'); return { t: 'import', path: s.v, line }; }
      }
    }
    const e = this.expr();
    this.semi('expression');
    return { t: 'expr', e, line };
  }

  // @import "piano";  /  @import "./a.pia";   — بقية توجيهات @ تُتجاهَل حتى نهاية السطر الحالي (الحاويات خارج نطاق النواة)
  atStmt() {
    const at = this.cur; this.p++;
    const w = this.cur;
    if (w.k === 'id' && w.v === 'import' || w.k === 'kw' && w.v === 'import') {
      this.p++; const s = this.cur;
      if (s.k !== 'str') throw this.err('Expected library name after @import');
      this.p++; this.semi('@import'); return { t: 'import', path: s.v, line: at.line };
    }
    throw new RinError('E0012', 'directive `@' + U.dec(String(w.v)) + '` is not supported by the RinWeb core engine', at.line);
  }

  letStmt() {
    const line = this.cur.line; this.p++;
    const name = this.ident('variable name');
    let init = null; if (this.eatOp('=')) init = this.expr();
    this.semi('let declaration'); return { t: 'let', name, init, line };
  }

  funDecl() {
    const line = this.cur.line; this.p++;
    const name = this.ident('function name');
    const f = this.funRest(name, line);
    return { t: 'fundecl', name, fn: f, line };
  }
  funRest(name, line) {
    this.needOp('(');
    const params = [];
    if (!this.isOp(')')) { do { params.push(this.ident('parameter name')); } while (this.eatOp(',')); }
    this.needOp(')');
    const body = this.block();
    return { t: 'fn', name: name || '', params, body, line };
  }

  ifStmt() {
    const line = this.cur.line; this.p++;
    this.needOp('('); const cond = this.expr(); this.needOp(')');
    const then = this.statement(); let els = null;
    if (this.eatKw('else')) els = this.isKw('if') ? this.ifStmt() : this.statement();
    return { t: 'if', cond, then, els, line };
  }

  forStmt() {
    const line = this.cur.line; this.p++;
    const paren = this.eatOp('(');
    // for (let x in e)  /  for x in e
    const isLet = this.isKw('let');
    const save = this.p;
    if (isLet) this.p++;
    if (this.cur.k === 'id' && this.peek().k === 'kw' && this.peek().v === 'in') {
      const name = this.cur.v; this.p += 2;
      const iter = this.expr(); if (paren) this.needOp(')');
      return { t: 'forin', name, iter, body: this.statement(), line };
    }
    this.p = save;
    if (!paren) throw this.err("Expected '(' after for");
    let init = null, cond = null, step = null;
    if (!this.isOp(';')) { init = this.isKw('let') ? this.letStmt() : (() => { const e = this.expr(); this.semi('for init'); return { t: 'expr', e, line }; })(); }
    else this.p++;
    if (!this.isOp(';')) cond = this.expr(); this.needOp(';');
    if (!this.isOp(')')) step = this.expr(); this.needOp(')');
    return { t: 'for', init, cond, step, body: this.statement(), line };
  }

  tryStmt() {
    const line = this.cur.line; this.p++;
    const body = this.block(); let name = null, handler = null, fin = null;
    if (this.eatKw('catch')) {
      if (this.eatOp('(')) { name = this.ident('catch variable'); this.needOp(')'); } else if (this.cur.k === 'id') name = this.ident();
      handler = this.block();
    }
    if (this.eatKw('finally')) fin = this.block();
    if (!handler && !fin) throw this.err("Expected 'catch' after try block");
    return { t: 'try', body, name, handler, fin, line };
  }

  // ---------------------------------------------------------------- تعابير
  expr() { return this.assignment(); }

  assignment() {
    const left = this.ternary();
    const c = this.cur;
    if (c.k === 'op') {
      if (c.v === '=' || c.v === '+=' || c.v === '-=' || c.v === '*=' || c.v === '/=' || c.v === '%=') {
        if (left.t !== 'var' && left.t !== 'idx' && left.t !== 'mem') throw this.err('Invalid assignment target', c);
        this.p++; const value = this.assignment();
        return { t: 'assign', target: left, op: c.v, value, line: c.line };
      }
      if (c.v === '++' || c.v === '--') {
        if (left.t !== 'var' && left.t !== 'idx' && left.t !== 'mem') throw this.err('Invalid increment target', c);
        this.p++; return { t: 'assign', target: left, op: c.v === '++' ? '+=' : '-=', value: { t: 'num', v: 1, line: c.line }, line: c.line };
      }
    }
    return left;
  }

  ternary() {
    const c = this.logicOr();
    if (this.isOp('?')) {
      const line = this.cur.line; this.p++;
      const a = this.assignment(); this.needOp(':', "Expected ':' in conditional expression"); const b = this.assignment();
      return { t: 'cond', c, a, b, line };
    }
    return c;
  }
  logicOr() { let l = this.logicAnd(); while (this.isKw('or')) { const line = this.cur.line; this.p++; l = { t: 'log', op: 'or', l, r: this.logicAnd(), line }; } return l; }
  logicAnd() { let l = this.equality(); while (this.isKw('and')) { const line = this.cur.line; this.p++; l = { t: 'log', op: 'and', l, r: this.equality(), line }; } return l; }
  equality() {
    let l = this.comparison();
    while (this.isOp('==') || this.isOp('!=')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.comparison(), line: o.line }; }
    return l;
  }
  comparison() {
    let l = this.term();
    while (this.isOp('<') || this.isOp('<=') || this.isOp('>') || this.isOp('>=')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.term(), line: o.line }; }
    return l;
  }
  term() {
    let l = this.factor();
    while (this.isOp('+') || this.isOp('-')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.factor(), line: o.line }; }
    return l;
  }
  factor() {
    let l = this.unary();
    while (this.isOp('*') || this.isOp('/') || this.isOp('%')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.unary(), line: o.line }; }
    return l;
  }
  unary() {
    const c = this.cur;
    if (c.k === 'op' && (c.v === '!' || c.v === '-')) { this.p++; return { t: 'un', op: c.v, e: this.unary(), line: c.line }; }
    if (c.k === 'kw' && c.v === 'not') { this.p++; return { t: 'un', op: '!', e: this.unary(), line: c.line }; }
    return this.postfix();
  }
  postfix() {
    let e = this.primary();
    for (;;) {
      const c = this.cur;
      if (c.k !== 'op') break;
      if (c.v === '(') {
        this.p++; const args = [];
        if (!this.isOp(')')) { do { args.push(this.expr()); } while (this.eatOp(',')); }
        this.needOp(')', "Expected ')' after arguments");
        e = { t: 'call', f: e, args, line: c.line };
      } else if (c.v === '[') {
        this.p++; const i = this.expr(); this.needOp(']', "Expected ']' after index");
        e = { t: 'idx', o: e, i, line: c.line };
      } else if (c.v === '.') {
        this.p++; const n = this.cur;
        if (n.k !== 'id' && n.k !== 'kw') throw this.err('Expected property name after `.`');
        this.p++; e = { t: 'mem', o: e, name: n.v, line: c.line };
      } else break;
    }
    return e;
  }
  primary() {
    const c = this.cur, line = c.line;
    switch (c.k) {
      case 'num': this.p++; return { t: 'num', v: c.v, line };
      case 'str': this.p++; return { t: 'str', v: c.v, line };
      case 'id': this.p++; return { t: 'var', name: c.v, line };
      case 'kw':
        if (c.v === 'true' || c.v === 'false') { this.p++; return { t: 'bool', v: c.v === 'true', line }; }
        if (c.v === 'nil') { this.p++; return { t: 'nil', line }; }
        if (c.v === 'fun') { this.p++; return this.funRest('', line); }
        break;
      case 'op':
        if (c.v === '(') { this.p++; const e = this.expr(); this.needOp(')', "Expected ')' after expression"); return e; }
        if (c.v === '[') {
          this.p++; const items = [];
          if (!this.isOp(']')) { do { if (this.isOp(']')) break; items.push(this.expr()); } while (this.eatOp(',')); }
          this.needOp(']', "Expected ']' after list"); return { t: 'arr', items, line };
        }
        if (c.v === '{') {
          this.p++; const entries = [];
          if (!this.isOp('}')) {
            do {
              if (this.isOp('}')) break;
              let k;
              if ((this.cur.k === 'id' || this.cur.k === 'kw') && this.peek().k === 'op' && this.peek().v === ':') { k = { t: 'str', v: this.cur.v, line: this.cur.line }; this.p++; }
              else k = this.expr();
              this.needOp(':', "Expected ':' after map key"); entries.push([k, this.expr()]);
            } while (this.eatOp(','));
          }
          this.needOp('}', "Expected '}' after map"); return { t: 'map', entries, line };
        }
    }
    throw new RinError('E0013', 'expected expression — found `' + U.dec(String(c.v)) + '`', line);
  }
}

function parse(src, file) { return new Parser(lex(src, file), file).program(); }
