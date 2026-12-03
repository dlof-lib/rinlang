// ============================================================================
//  RinWeb — 03 قيم وأنواع وتنسيق وعوامل + المكتبة القياسية
//  قيم: number | string(بايتات) | boolean | null(nil) | Array | RMap | function
// ============================================================================
class RMap extends Map {}   // قاموس Rin يحفظ ترتيب الإدخال
const NIL = null;
const isMap = v => v instanceof RMap;

function rtype(v) {
  if (v === null || v === undefined) return 'nil';
  switch (typeof v) { case 'number': return 'number'; case 'string': return 'string'; case 'boolean': return 'bool'; case 'function': return 'function'; }
  if (Array.isArray(v)) return 'array';
  if (v instanceof RMap) return 'map';
  return 'object';
}

function numStr(n) {
  if (Number.isNaN(n)) return 'nan';
  if (!Number.isFinite(n)) return n < 0 ? '-inf' : 'inf';
  if (Number.isInteger(n) && Math.abs(n) < 1e15) return n === 0 ? '0' : String(n);
  if (n === 0) return '0';
  const ex = n.toExponential(5); const m = /^(-?\d)\.?(\d*)e([+-]\d+)$/.exec(ex);
  const e = parseInt(m[3], 10);
  if (e < -4 || e >= 6) {
    let frac = m[2].replace(/0+$/, ''); const sgn = e < 0 ? '-' : '+'; const ae = Math.abs(e);
    return m[1] + (frac ? '.' + frac : '') + 'e' + sgn + (ae < 10 ? '0' + ae : ae);
  }
  let s = n.toFixed(Math.max(0, 5 - e));
  if (s.indexOf('.') >= 0) s = s.replace(/0+$/, '').replace(/\.$/, '');
  return s;
}

function quote(s) {
  let o = '"';
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    o += c === '"' ? '\\"' : c === '\\' ? '\\\\' : c === '\n' ? '\\n' : c === '\t' ? '\\t' : c === '\r' ? '\\r' : c;
  }
  return o + '"';
}

/** نص قيمة كما تطبعه print داخل الحاويات (النصوص بين علامات اقتباس) */
function show(v, depth) {
  depth = depth || 0;
  if (depth > 40) return '...';
  switch (rtype(v)) {
    case 'nil': return 'nil';
    case 'number': return numStr(v);
    case 'string': return quote(v);
    case 'bool': return v ? 'true' : 'false';
    case 'function': return '<function' + (v.rinName ? ' ' + v.rinName : '') + '>';
    case 'array': return '[' + v.map(x => show(x, depth + 1)).join(', ') + ']';
    case 'map': { const p = []; for (const [k, x] of v) p.push(quote(String(k)) + ': ' + show(x, depth + 1)); return '{' + p.join(', ') + '}'; }
  }
  return String(v);
}
/** تحويل إلى نص للدمج/str/print: النص الخام كما هو */
function strv(v) { return typeof v === 'string' ? v : show(v); }

function equals(a, b) {
  if (a === b) return true;
  if (a === null || b === null || a === undefined || b === undefined) return false;
  const ta = rtype(a); if (ta !== rtype(b)) return false;
  if (ta === 'array') { if (a.length !== b.length) return false; for (let i = 0; i < a.length; i++) if (!equals(a[i], b[i])) return false; return true; }
  if (ta === 'map') { if (a.size !== b.size) return false; for (const [k, x] of a) { if (!b.has(k) || !equals(x, b.get(k))) return false; } return true; }
  return false;
}
function truthy(v) { return !(v === null || v === undefined || v === false || v === 0); }

const R = {   // حالة بيئة التشغيل المشتركة بين المفسّر والمصرِّف
  line: 0, file: '<rin>',
  out: (s) => { if (typeof console !== 'undefined') console.log(U.dec(s)); },
  fs: new Map(),                 // نظام ملفات افتراضي (writeFile/readFile) داخل المتصفح
  onWrite: null,                 // خطاف عند writeFile(path, data)
  libs: Object.create(null),     // اسم/مسار → مصدر مكتبة (مثل piano)
  libLoaders: Object.create(null), // اسم مكتبة → دالة async تُرجع المصدر
  importMap: Object.create(null),// dir\0path → مفتاح في libs
  fetchSync: null,
};
const rerr = (code, msg, line) => new RinError(code, msg, line === undefined ? R.line : line);
const tname = v => rtype(v);

function needNum(op, a, b, line) {
  if (typeof a !== 'number') throw rerr('E0004', 'operator `' + op + '` requires two numbers, but found a `' + tname(a) + '`', line);
  if (typeof b !== 'number') throw rerr('E0004', 'operator `' + op + '` requires two numbers, but found a `' + tname(b) + '`', line);
}
function binop(op, a, b, line) {
  switch (op) {
    case '+':
      if (typeof a === 'number' && typeof b === 'number') return a + b;
      if (typeof a === 'string' || typeof b === 'string') return strv(a) + strv(b);
      if (Array.isArray(a) && Array.isArray(b)) return a.concat(b);
      needNum('+', a, b, line);
    case '-': needNum('-', a, b, line); return a - b;
    case '*': needNum('*', a, b, line); return a * b;
    case '/': needNum('/', a, b, line); if (b === 0) throw rerr('E0035', 'division by zero', line); return a / b;
    case '%': needNum('%', a, b, line); if (b === 0) throw rerr('E0035', 'division by zero', line); return a % b;
    case '<': needNum('<', a, b, line); return a < b;
    case '<=': needNum('<=', a, b, line); return a <= b;
    case '>': needNum('>', a, b, line); return a > b;
    case '>=': needNum('>=', a, b, line); return a >= b;
    case '==': return equals(a, b);
    case '!=': return !equals(a, b);
  }
  throw rerr('E0004', 'unknown operator ' + op, line);
}
function unop(op, v, line) {
  if (op === '!') return !truthy(v);
  if (typeof v !== 'number') throw rerr('E0004', 'unary `-` operand must be a number, found `' + tname(v) + '`', line);
  return -v;
}
function getIndex(o, i, line) {
  if (Array.isArray(o)) {
    if (typeof i !== 'number' || !Number.isInteger(i)) throw rerr('E0004', 'array index must be an integer, found `' + tname(i) + '`', line);
    if (i < 0 || i >= o.length) throw rerr('E0021', 'index out of range: ' + i, line);
    return o[i];
  }
  if (o instanceof RMap) { const v = o.get(typeof i === 'string' ? i : strv(i)); return v === undefined ? null : v; }
  if (typeof o === 'string') {
    if (typeof i !== 'number' || i < 0 || i >= o.length || !Number.isInteger(i)) throw rerr('E0021', 'index out of range: ' + strv(i), line);
    return o[i];
  }
  if (isForeign(o)) return fromJS(o[U.dec(strv(i))]);
  throw rerr('E0004', 'cannot index a value of type `' + tname(o) + '`', line);
}
function setIndex(o, i, v, line) {
  if (Array.isArray(o)) {
    if (typeof i !== 'number' || !Number.isInteger(i)) throw rerr('E0004', 'array index must be an integer, found `' + tname(i) + '`', line);
    if (i < 0 || i >= o.length) throw rerr('E0021', 'index out of range: ' + i, line);
    o[i] = v; return v;
  }
  if (o instanceof RMap) { o.set(typeof i === 'string' ? i : strv(i), v); return v; }
  if (isForeign(o)) { o[U.dec(strv(i))] = toJS(v); return v; }
  throw rerr('E0004', 'cannot assign by index into a value of type `' + tname(o) + '`', line);
}
// ---- تشغيل بيني مع كائنات JS الخارجية (حاويات indsin، عناصر DOM...) مع تحويل القيم
function fromJS(v) {
  if (v === null || v === undefined) return null;
  switch (typeof v) {
    case 'string': return U.enc(v);
    case 'function': return function (...a) { return fromJS(v.apply(null, a.map(toJS))); };
    case 'object':
      if (Array.isArray(v)) return v.map(fromJS);
      if (v instanceof RMap) return v;
      { const pr = Object.getPrototypeOf(v); if (pr !== Object.prototype && pr !== null) return v; }   // DOM/Event/كائنات صنفية تبقى خارجية
      { const m = new RMap(); for (const k of Object.keys(v)) m.set(U.enc(k), fromJS(v[k])); return m; }
  }
  return v;
}
function toJS(v) {
  if (v === null || v === undefined) return null;
  switch (typeof v) {
    case 'string': return U.dec(v);
    case 'function': return v;
    case 'object':
      if (Array.isArray(v)) return v.map(toJS);
      if (v instanceof RMap) { const o = {}; for (const [k, x] of v) o[U.dec(String(k))] = toJS(x); return o; }
  }
  return v;
}
const isForeign = o => o !== null && typeof o === 'object' && !Array.isArray(o) && !(o instanceof RMap);
function getMember(o, name, line) {
  if (o instanceof RMap) { const v = o.get(name); return v === undefined ? null : v; }
  if (isForeign(o)) { const k = U.dec(name), v = o[k]; return typeof v === 'function' ? function (...a) { return fromJS(v.apply(o, a.map(toJS))); } : fromJS(v); }
  throw rerr('E0004', 'cannot read property `' + U.dec(name) + '` of a value of type `' + tname(o) + '`', line);
}
function callv(f, args, line, name) {
  if (typeof f !== 'function') throw rerr('E0006', '`' + (name || show(f)) + '` is not a function', line);
  return f.apply(null, args);
}
function iterOf(v, line) {
  if (Array.isArray(v)) return v.slice();
  if (v instanceof RMap) return Array.from(v.keys());
  if (typeof v === 'string') return v.split('');
  throw rerr('E0004', 'cannot iterate over a value of type `' + tname(v) + '`', line);
}
function mkMap(obj) { const m = new RMap(); if (obj) for (const k of Object.keys(obj)) m.set(U.enc(k), obj[k]); return m; }

// ---------------------------------------------------------------- المكتبة القياسية
const B = Object.create(null);
function def(name, arity, fn) { fn.rinName = name; fn.arity = arity; fn.builtin = true; B[name] = fn; return fn; }
const need = (name, cond, msg) => { if (!cond) throw rerr('E0004', "'" + name + "' " + msg); };
const num1 = (name, f) => def(name, 1, (x) => { need(name, typeof x === 'number', 'expects a number but got ' + tname(x)); return f(x); });

def('len', 1, (x) => {
  if (typeof x === 'string' || Array.isArray(x)) return x.length;
  if (x instanceof RMap) return x.size;
  throw rerr('E0004', "'len' expects a string, array or map but got " + tname(x));
});
def('push', 2, (a, v) => { need('push', Array.isArray(a), 'expects an array as first argument but got ' + tname(a)); a.push(v); return a.length; });
def('pop', 1, (a) => { need('pop', Array.isArray(a), 'expects an array but got ' + tname(a)); if (!a.length) return null; return a.pop(); });
def('type', 1, (x) => rtype(x));
def('str', 1, (x) => strv(x));
def('print', -1, (...a) => { R.out(a.map(strv).join(' ') + '\n'); return null; });
def('substr', -1, (s, st, n) => {
  need('substr', typeof s === 'string', 'expects a string but got ' + tname(s));
  let a = Math.floor(st); if (a < 0) a = 0; if (a >= s.length) return '';
  return n === undefined || n === null ? s.slice(a) : s.substr(a, Math.max(0, Math.floor(n)));
});
def('indexOf', 2, (s, t) => {
  if (Array.isArray(s)) { for (let i = 0; i < s.length; i++) if (equals(s[i], t)) return i; return -1; }
  need('indexOf', typeof s === 'string' && typeof t === 'string', 'expects strings'); return s.indexOf(t);
});
def('contains', 2, (s, t) => Array.isArray(s) ? s.some(x => equals(x, t)) : (typeof s === 'string' ? s.indexOf(t) >= 0 : (s instanceof RMap ? s.has(t) : false)));
def('replace', 3, (s, a, b) => { need('replace', typeof s === 'string', 'expects a string'); return a === '' ? s : s.split(a).join(b); });
def('lower', 1, (s) => { need('lower', typeof s === 'string', 'expects a string'); return s.replace(/[A-Z]/g, c => c.toLowerCase()); });
def('upper', 1, (s) => { need('upper', typeof s === 'string', 'expects a string'); return s.replace(/[a-z]/g, c => c.toUpperCase()); });
def('trim', 1, (s) => { need('trim', typeof s === 'string', 'expects a string'); return s.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, ''); });
def('split', 2, (s, d) => { need('split', typeof s === 'string', 'expects a string'); return d === '' ? s.split('') : s.split(d); });
def('join', 2, (a, d) => { need('join', Array.isArray(a), 'expects an array'); return a.map(strv).join(d === undefined || d === null ? '' : strv(d)); });
def('repeat', 2, (s, n) => strv(s).repeat(Math.max(0, Math.floor(n))));
def('ord', 1, (s) => { need('ord', typeof s === 'string', 'expects a string'); return s.length ? s.charCodeAt(0) : 0; });
def('chr', 1, (n) => String.fromCharCode(n & 255));
def('keys', 1, (m) => { need('keys', m instanceof RMap, 'expects a map but got ' + tname(m)); return Array.from(m.keys()); });
def('values', 1, (m) => { need('values', m instanceof RMap, 'expects a map but got ' + tname(m)); return Array.from(m.values()); });
def('has', 2, (m, k) => {
  if (m instanceof RMap) return m.has(typeof k === 'string' ? k : strv(k));
  if (Array.isArray(m)) return m.some(x => equals(x, k));
  throw rerr('E0004', "'has' expects a map but got " + tname(m));
});
def('sort', 1, (a) => { need('sort', Array.isArray(a), 'expects an array'); a.sort((x, y) => typeof x === 'number' && typeof y === 'number' ? x - y : (strv(x) < strv(y) ? -1 : strv(x) > strv(y) ? 1 : 0)); return a; });
def('reverse', 1, (a) => { need('reverse', Array.isArray(a), 'expects an array'); return a.slice().reverse(); });
def('slice', -1, (a, s, e) => { need('slice', Array.isArray(a) || typeof a === 'string', 'expects an array or string'); return a.slice(s, e === undefined || e === null ? undefined : e); });
def('toNumber', 1, (s) => {
  if (typeof s === 'number') return s;
  need('toNumber', typeof s === 'string', 'expects a string');
  const t = s.trim(); if (t === '' || !/^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?$/.test(t)) throw rerr('E0035', "'toNumber': \"" + s + '" ليست رقماً صالحاً');
  return parseFloat(t);
});
num1('floor', Math.floor); num1('ceil', Math.ceil); num1('abs', Math.abs); num1('sqrt', Math.sqrt);
num1('sin', Math.sin); num1('cos', Math.cos); num1('tan', Math.tan); num1('log', Math.log); num1('exp', Math.exp);
num1('round', (x) => x < 0 ? -Math.floor(-x + 0.5) : Math.floor(x + 0.5));
def('int', 1, (x) => Math.trunc(x));
def('atan2', 2, (y, x) => Math.atan2(y, x));
def('pow', 2, (a, b) => Math.pow(a, b));
def('min', -1, (...a) => { if (a.length === 1 && Array.isArray(a[0])) a = a[0]; return a.length ? Math.min(...a) : null; });
def('max', -1, (...a) => { if (a.length === 1 && Array.isArray(a[0])) a = a[0]; return a.length ? Math.max(...a) : null; });
def('fail', 1, (m) => { throw new RinError('', strv(m), R.line, m); });


// ---- UTF-8 (عدّ الحروف لا البايتات) — لتخطيط النص العربي
const utf8Starts = (s) => { const a = []; for (let i = 0; i < s.length; i++) if ((s.charCodeAt(i) & 0xC0) !== 0x80) a.push(i); return a; };
def('utf8Len', 1, (s) => { need('utf8Len', typeof s === 'string', 'expects a string'); let n = 0; for (let i = 0; i < s.length; i++) if ((s.charCodeAt(i) & 0xC0) !== 0x80) n++; return n; });
def('utf8Substr', -1, (s, st, n) => {
  need('utf8Substr', typeof s === 'string', 'expects a string');
  const idx = utf8Starts(s); let a = Math.max(0, Math.floor(st)); if (a >= idx.length) return '';
  const e = n === undefined || n === null ? idx.length : Math.min(idx.length, a + Math.max(0, Math.floor(n)));
  return s.slice(idx[a], e >= idx.length ? s.length : idx[e]);
});
def('codepoints', 1, (s) => Array.from(U.dec(s)).map(c => c.codePointAt(0)));

// ---- JSON
function toJSONv(v) {
  switch (rtype(v)) {
    case 'nil': return null; case 'number': return Number.isFinite(v) ? v : null; case 'bool': return v;
    case 'string': return U.dec(v); case 'array': return v.map(toJSONv);
    case 'map': { const o = {}; for (const [k, x] of v) o[U.dec(String(k))] = toJSONv(x); return o; }
  } return null;
}
function fromJSONv(j) {
  if (j === null || j === undefined) return null;
  if (Array.isArray(j)) return j.map(fromJSONv);
  if (typeof j === 'object') { const m = new RMap(); for (const k of Object.keys(j)) m.set(U.enc(k), fromJSONv(j[k])); return m; }
  if (typeof j === 'string') return U.enc(j);
  return j;
}
def('jsonEncode', -1, (v, pretty) => U.enc(JSON.stringify(toJSONv(v), null, pretty ? 2 : 0)));
def('jsonDecode', 1, (s) => { need('jsonDecode', typeof s === 'string', 'expects a string'); try { return fromJSONv(JSON.parse(U.dec(s))); } catch (e) { throw rerr('E0035', 'jsonDecode: ' + e.message); } });

// ---- ألوان
function hex2rgb(h) {
  h = String(h).trim(); if (h[0] === '#') h = h.slice(1);
  if (h.length === 3) h = h.split('').map(c => c + c).join('');
  if (!/^[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$/.test(h)) throw rerr('E0035', 'invalid color: #' + h);
  return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16)];
}
const rgb2hex = (r, g, b) => '#' + [r, g, b].map(x => { x = Math.max(0, Math.min(255, Math.round(x))); return (x < 16 ? '0' : '') + x.toString(16).toUpperCase(); }).join('');
function cmix(a, b, t) { const A = hex2rgb(a), Bc = hex2rgb(b); return rgb2hex(A[0] + (Bc[0] - A[0]) * t, A[1] + (Bc[1] - A[1]) * t, A[2] + (Bc[2] - A[2]) * t); }
def('colorMix', 3, cmix);
def('colorLighten', 2, (c, t) => cmix(c, '#ffffff', t));
def('colorDarken', 2, (c, t) => cmix(c, '#000000', t));
def('colorTextOn', 1, (c) => {
  const [r, g, b] = hex2rgb(c).map(v => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); });
  return (0.2126 * r + 0.7152 * g + 0.0722 * b) > 0.179 ? '#000000' : '#FFFFFF';
});

// ---- ملفات افتراضية + base64 + وقت
def('writeFile', 2, (p, d) => { R.fs.set(p, strv(d)); if (R.onWrite) R.onWrite(p, strv(d)); return true; });
def('readFile', 1, (p) => { if (R.fs.has(p)) return R.fs.get(p); throw rerr('E0035', 'readFile: file not found: ' + p); });
def('fileExists', 1, (p) => R.fs.has(p));
def('deleteFile', 1, (p) => R.fs.delete(p));
const b64 = {
  enc: (s) => (typeof btoa === 'function') ? btoa(s) : Buffer.from(s, 'latin1').toString('base64'),
  dec: (s) => (typeof atob === 'function') ? atob(s) : Buffer.from(s, 'base64').toString('latin1'),
};
const sec = mkMap({}); const nsFn = (m, n, a, f) => { f.rinName = n; f.arity = a; f.builtin = true; m.set(n, f); };
nsFn(sec, 'base64Encode', 1, (s) => b64.enc(strv(s)));
nsFn(sec, 'base64Decode', 1, (s) => b64.dec(strv(s)));
const timeNs = mkMap({});
nsFn(timeNs, 'ms', 0, () => (typeof performance !== 'undefined' ? performance.now() : Date.now()));
nsFn(timeNs, 'now', 0, () => Date.now() / 1000);

const GLOBALS = () => {
  const g = new Map();
  for (const k in B) g.set(k, B[k]);
  g.set('PI', Math.PI); g.set('E', Math.E); g.set('sec', sec); g.set('time', timeNs);
  return g;
};

function dirOf(p) { const i = String(p).lastIndexOf('/'); return i < 0 ? '' : p.slice(0, i); }
function resolvePath(dir, p) {
  if (/^[a-z]+:\/\//i.test(p) || p[0] === '/') return p;
  const parts = (dir ? dir.split('/') : []).concat(p.split('/')); const out = [];
  for (const x of parts) { if (x === '.' || x === '') { if (out.length === 0 && x === '') out.push(''); continue; } if (x === '..' && out.length && out[out.length - 1] !== '..') out.pop(); else out.push(x); }
  return out.join('/');
}
