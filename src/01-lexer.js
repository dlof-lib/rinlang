// ============================================================================
//  RinWeb — 01 المحلّل المفرداتي (Lexer)
//  نصوص Rin داخلياً «سلاسل بايتات» (كل محرف JS = بايت UTF-8) كما في المفسّر الأصلي،
//  فتتطابق len/substr/indexOf/ord بايتاً ببايت. الحدود (DOM/الطباعة) تفكّ الترميز.
// ============================================================================
const ASCII = /^[\x00-\x7f]*$/;
const U = {
  enc(s) {
    s = String(s); if (ASCII.test(s)) return s;
    try { return unescape(encodeURIComponent(s)); }
    catch (_) { const b = new TextEncoder().encode(s); let o = ''; for (let i = 0; i < b.length; i++) o += String.fromCharCode(b[i]); return o; }
  },
  dec(s) {
    if (ASCII.test(s)) return s;
    try { return decodeURIComponent(escape(s)); }
    catch (_) {
      const b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i) & 255;
      return new TextDecoder('utf-8').decode(b);
    }
  },
  isAscii(s) { return ASCII.test(s); },
};

class RinError extends Error {
  constructor(code, msg, line, value) {
    super(code ? '[' + code + '] ' + msg : msg);
    this.name = 'RinError'; this.code = code || ''; this.rawMessage = msg; this.line = line || 0; this.value = value;
    this.isThrow = code === '';
  }
}

const KEYWORDS = new Set(['let','fun','if','else','while','for','in','return','break','continue','try','catch','finally','throw',
  'print','true','false','nil','and','or','not','import']);
const OPS3 = ['...'];
const OPS2 = ['==','!=','<=','>=','+=','-=','*=','/=','%=','++','--','=>'];
const OPS1 = '+-*/%()[]{},;:.?=<>!@';

function isIdStart(c) { return (c >= 65 && c <= 90) || (c >= 97 && c <= 122) || c === 95 || c >= 128; }
function isIdPart(c) { return isIdStart(c) || (c >= 48 && c <= 57); }
function isDigit(c) { return c >= 48 && c <= 57; }

/** يحوّل نصاً (بايتات) إلى مصفوفة رموز {k,v,line,pos} */
function lex(src, file) {
  const toks = []; let i = 0, line = 1; const n = src.length;
  const err = (m, l) => new RinError('E0011', m, l || line);
  while (i < n) {
    const c = src.charCodeAt(i);
    if (c === 10) { line++; i++; continue; }
    if (c === 32 || c === 9 || c === 13) { i++; continue; }
    if (c === 47 && src.charCodeAt(i + 1) === 47) { while (i < n && src.charCodeAt(i) !== 10) i++; continue; }
    if (c === 47 && src.charCodeAt(i + 1) === 42) {
      i += 2; while (i < n && !(src.charCodeAt(i) === 42 && src.charCodeAt(i + 1) === 47)) { if (src.charCodeAt(i) === 10) line++; i++; }
      i += 2; continue;
    }
    const start = i, sl = line;
    if (isDigit(c)) {
      while (i < n && (isDigit(src.charCodeAt(i)) || src.charCodeAt(i) === 95)) i++;
      if (src[i] === '.' && isDigit(src.charCodeAt(i + 1))) { i++; while (i < n && isDigit(src.charCodeAt(i))) i++; }
      if ((src[i] === 'e' || src[i] === 'E') && (isDigit(src.charCodeAt(i + 1)) || ((src[i + 1] === '+' || src[i + 1] === '-') && isDigit(src.charCodeAt(i + 2))))) {
        i += 2; while (i < n && isDigit(src.charCodeAt(i))) i++;
      }
      toks.push({ k: 'num', v: parseFloat(src.slice(start, i).replace(/_/g, '')), line: sl, pos: start }); continue;
    }
    if (isIdStart(c)) {
      while (i < n && isIdPart(src.charCodeAt(i))) i++;
      const w = src.slice(start, i);
      toks.push({ k: KEYWORDS.has(w) ? 'kw' : 'id', v: w, line: sl, pos: start }); continue;
    }
    if (c === 34) { // "..."
      i++; let out = '';
      while (i < n && src.charCodeAt(i) !== 34) {
        let ch = src[i];
        if (ch === '\n') line++;
        if (ch === '\\') {
          i++; const e = src[i];
          switch (e) {
            case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
            case '0': out += '\0'; break; case '\\': out += '\\'; break; case '"': out += '"'; break; case "'": out += "'"; break;
            case 'x': out += String.fromCharCode(parseInt(src.substr(i + 1, 2), 16)); i += 2; break;
            case 'u': {
              let cp;
              if (src[i + 1] === '{') { const e2 = src.indexOf('}', i); cp = parseInt(src.slice(i + 2, e2), 16); i = e2; }
              else { cp = parseInt(src.substr(i + 1, 4), 16); i += 4; }
              if (!(cp >= 0 && cp <= 0x10FFFF)) { out += '\\u'; break; }
              if (cp >= 0xD800 && cp <= 0xDBFF && src[i + 1] === '\\' && src[i + 2] === 'u') {
                const lo = parseInt(src.substr(i + 3, 4), 16);
                if (lo >= 0xDC00 && lo <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); i += 6; }
              }
              out += U.enc(String.fromCodePoint(cp)); break;
            }
            default: out += '\\' + (e === undefined ? '' : e);
          }
          i++; continue;
        }
        out += ch; i++;
      }
      if (i >= n) throw err('unterminated string', sl);
      i++; toks.push({ k: 'str', v: out, line: sl, pos: start }); continue;
    }
    if (c === 96) { // `raw`
      i++; const s0 = i; while (i < n && src.charCodeAt(i) !== 96) { if (src.charCodeAt(i) === 10) line++; i++; }
      if (i >= n) throw err('unterminated raw string', sl);
      toks.push({ k: 'str', v: src.slice(s0, i), line: sl, pos: start }); i++; continue;
    }
    const t3 = src.substr(i, 3), t2 = src.substr(i, 2);
    if (OPS3.includes(t3)) { toks.push({ k: 'op', v: t3, line: sl, pos: start }); i += 3; continue; }
    if (OPS2.includes(t2)) { toks.push({ k: 'op', v: t2, line: sl, pos: start }); i += 2; continue; }
    if (OPS1.includes(src[i])) { toks.push({ k: 'op', v: src[i], line: sl, pos: start }); i++; continue; }
    throw new RinError('E0011', 'unexpected character `' + U.dec(src[i]) + '`', line);
  }
  toks.push({ k: 'eof', v: '<eof>', line, pos: n });
  return toks;
}
