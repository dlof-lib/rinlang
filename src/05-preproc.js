// ============================================================================
//  RinWeb — 05 المعالج المسبق (Preprocessor)
//  • piano.Name { … };            →  let Name = pn_dsl_at("Name", "<نص الكتلة>", <سطر>);
//  • piano.Name(a, b) { … };      →  let Name = pn_dsl_with("Name", "<نص>", <سطر>, {"a": a, "b": b});
//  يحافظ على عدد الأسطر فتبقى أرقام الأخطاء صحيحة. يتجاهل النصوص والتعليقات.
// ============================================================================
function scanBraceEnd(src, open) {            // يرجع فهرس القوس المغلق المطابق ل src[open]=='{'
  let depth = 0, i = open; const n = src.length;
  while (i < n) {
    const ch = src[i];
    if (ch === '"') { i++; while (i < n && src[i] !== '"') { if (src[i] === '\\') i++; i++; } }
    else if (ch === '`') { i++; while (i < n && src[i] !== '`') i++; }
    else if (ch === '/' && src[i + 1] === '/') { while (i < n && src[i] !== '\n') i++; continue; }
    else if (ch === '/' && src[i + 1] === '*') { i += 2; while (i < n && !(src[i] === '*' && src[i + 1] === '/')) i++; i++; }
    else if (ch === '{') depth++;
    else if (ch === '}') { depth--; if (depth === 0) return i; }
    i++;
  }
  return -1;
}
const q = s => '"' + s.replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\n/g, '\\n').replace(/\r/g, '\\r').replace(/\t/g, '\\t') + '"';

function preprocess(src) {
  if (src.indexOf('piano.') < 0) return src;
  let out = '', i = 0, line = 1; const n = src.length;
  const idc = c => /[A-Za-z0-9_\x80-\xff]/.test(c);
  while (i < n) {
    const ch = src[i];
    if (ch === '\n') { line++; out += ch; i++; continue; }
    if (ch === '"') { const s0 = i; i++; while (i < n && src[i] !== '"') { if (src[i] === '\\') i++; if (src[i] === '\n') line++; i++; } i++; out += src.slice(s0, i); continue; }
    if (ch === '`') { const s0 = i; i++; while (i < n && src[i] !== '`') { if (src[i] === '\n') line++; i++; } i++; out += src.slice(s0, i); continue; }
    if (ch === '/' && src[i + 1] === '/') { const s0 = i; while (i < n && src[i] !== '\n') i++; out += src.slice(s0, i); continue; }
    if (ch === '/' && src[i + 1] === '*') { const s0 = i; i += 2; while (i < n && !(src[i] === '*' && src[i + 1] === '/')) { if (src[i] === '\n') line++; i++; } i += 2; out += src.slice(s0, i); continue; }
    if (ch === 'p' && src.startsWith('piano.', i) && (i === 0 || !idc(src[i - 1])) && src[i - 1] !== '.') {
      const m = /^piano\.([A-Za-z_\x80-\xff][A-Za-z0-9_\x80-\xff]*)\s*(\(([^)]*)\))?\s*\{/.exec(src.slice(i, i + 400));
      if (m) {
        const open = i + m[0].length - 1, end = scanBraceEnd(src, open);
        if (end < 0) throw new RinError('E0012', 'unterminated piano block `' + m[1] + '`', line);
        const body = src.slice(open + 1, end), name = m[1];
        const bodyLine = line + (src.slice(i, open + 1).split('\n').length - 1);
        let call;
        if (m[3] !== undefined && m[3].trim() !== '') {
          const vars = m[3].split(',').map(s => s.trim()).filter(Boolean).map(a => q(a) + ': ' + a).join(', ');
          call = 'let ' + name + ' = pn_dsl_with(' + q(name) + ', ' + q(body) + ', ' + bodyLine + ', {' + vars + '});';
        } else call = 'let ' + name + ' = pn_dsl_at(' + q(name) + ', ' + q(body) + ', ' + bodyLine + ');';
        let j = end + 1; while (j < n && (src[j] === ' ' || src[j] === '\t')) j++; if (src[j] === ';') j++;
        const consumed = src.slice(i, j), nl = consumed.split('\n').length - 1;
        out += call + '\n'.repeat(nl); line += nl; i = j; continue;
      }
    }
    out += ch; i++;
  }
  return out;
}
