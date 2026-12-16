// ============================================================================
//  RinWeb — 07 مترجم indsin للمتصفح
//  وسوم <Column#id prop=…> + قسم <Rin> ⇒ DOM + روابط تفاعلية، فوق وقت التشغيل الرسمي لـ indsin
//  (نفس CSS ونفس الأصناف in-* ونفس جدول الخصائص P) والتعابير يقيّمها محرك Rin.
//  ملاحظة: تطبيق indsin واحد في الصفحة (وقت التشغيل الرسمي كائن وحيد يعتمد المعرّف indsin-root).
// ============================================================================
const KINDS = {
  column:['div','col'],container:['div','box'],row:['div','row'],stack:['div','stack'],box:['div','box'],panel:['div','box'],frame:['div','box'],card:['div','card'],
  grid:['div','grid'],wrap:['div','wrap'],spacer:['div','spacer'],scaffold:['div','scaffold'],splash:['div','splash'],header:['header','header'],topbar:['header','topbar'],
  bottombar:['footer','bottombar'],drawer:['aside','drawer'],menu:['nav','menu'],menuitem:['button','menuitem'],table:['div','table'],tablerow:['div','tablerow'],
  text:['p','text'],button:['button','button'],iconbutton:['button','button'],image:['img','image',1],input:['input','input',1],textfield:['input','input',1],
  textarea:['textarea','input'],checkbox:['input','checkbox',1],switch:['input','switch',1],divider:['hr','divider',1],progress:['progress','progress'],link:['a','link'],
  video:['video','video'],audio:['audio','audio'],webview:['iframe','webview'],dialog:['div','dialog'],modal:['div','dialog'],badge:['span','badge'],tag:['span','tag'],
  chip:['span','tag'],kbd:['kbd','kbd'],avatar:['div','avatar'],select:['select','input'],slider:['input','slider',1],radio:['input','radio',1],list:['ul','list'],
  listitem:['li','listitem'],icon:['span','icon'],search:['input','input',1],date:['input','input',1],time:['input','input',1],banner:['div','banner'],tabs:['div','tabs'],
  tabitem:['button','tabitem'],tooltip:['span','tooltip'],skeleton:['div','skeleton'],spinner:['div','spinner'],accordion:['details','accordion'],section:['section','section'],
  main:['main','main'],article:['article','article'],sidebar:['aside','sidebar'],aside:['aside','sidebar'],footer:['footer','footer'],nav:['nav','nav'],form:['form','form'],
  label:['label','label'],heading:['h2','text'],paragraph:['p','text'],code:['code','code'],codeblock:['pre','code'],quote:['blockquote','quote'],center:['div','center'],
  page:['div','container'],hero:['section','hero'],emptystate:['div','empty'],carousel:['div','carousel'],timeline:['ol','timeline'],timelineitem:['li','timelineitem'],
  sheet:['div','sheet'],fab:['button','fab'],meter:['meter','meter'],rating:['div','rating'],steps:['ol','steps'],breadcrumb:['nav','breadcrumb'],pagination:['nav','pagination'],
  alert:['div','banner'],tabpanel:['div','box'],stat:['div','stat'],progressring:['div','progressring'],sparkline:['div','sparkline'],barchart:['div','barchart'],
  donut:['div','donut'],piano:['img','image',1],datatable:['div','datatable'],dropdown:['details','dropdown'],marquee:['div','marquee'],compare:['div','compare'],linkcard:['div','linkcard'],gallery:['div','gallery'],slideshow:['div','slideshow'],audioplayer:['div','audioplayer'],loop:['div','box'],view:['div','box'],
  // ---- Nasij (نسيج): عناصر إضافية (assets/nasij-widgets.js) ----
  stepper:['div','stepper'],segmented:['div','segmented'],otp:['div','otp'],calendar:['div','calendar'],countdown:['span','countdown'],clock:['span','clock'],gauge:['div','gauge'],
  copy:['button','copy'],markdown:['div','markdown'],typewriter:['p','typewriter'],toast:['div','toast'],bubble:['div','bubble'],dot:['span','dot'],if:['div','if'],
};
const EVENTS = { onTap:'click', onClick:'click', onPress:'click', onChange:'change', onInput:'input', onSubmit:'submit', onFocus:'focus', onBlur:'blur', onHover:'mouseenter',
  onLongPress:'contextmenu', onVisible:'in-visible', onClose:'in-close', onSwipeLeft:'in-swipel', onSwipeRight:'in-swiper', onKey:'keydown', onDone:'in-done', onCopy:'in-copy', onComplete:'in-complete' };
const ROOT_ONLY = new Set(['screen','canvas_width','canvas_height','canvas_bg','dark','theme']);
const SCREENS = { watch:[184,224], phone_small:[360,640], phone:[390,844], phone_large:[430,932], foldable:[673,841], square:[600,600], tablet:[768,1024] };
const ACTIONS = new Set(['increment','decrement','toggle','set','seek','scrollTo','show','hide','enable','disable','select','unselect','focus','blur','reset','submit','multiply','negate','swap','copy']);
const htmlEsc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

// ---------------------------------------------------------------- محلّل الوسوم
function stripComments(s) { return s.replace(/<!--[\s\S]*?-->/g, m => m.replace(/[^\n]/g, '')); }
function matchBrace(src, i) {                 // src[i] == '{'  ⇒ فهرس '}' المطابق (يتجاهل النصوص)
  let d = 0;
  for (; i < src.length; i++) {
    const c = src[i];
    if (c === '"') { i++; while (i < src.length && src[i] !== '"') { if (src[i] === '\\') i++; i++; } }
    else if (c === '`') { i++; while (i < src.length && src[i] !== '`') i++; }
    else if (c === '{') d++;
    else if (c === '}') { d--; if (d === 0) return i; }
  }
  return -1;
}
function parseMarkup(src) {
  const roots = []; const stack = []; let i = 0, line = 1; const n = src.length; let anon = 0;
  const top = () => stack[stack.length - 1];
  const bad = (m, l) => new RinError('E0012', m, l || line);
  while (i < n) {
    if (src[i] === '\n') { line++; i++; continue; }
    if (src[i] !== '<') {
      const j = src.indexOf('<', i); const end = j < 0 ? n : j; const txt = src.slice(i, end);
      if (txt.trim() && top()) top().text.push(txt.trim());
      line += (txt.match(/\n/g) || []).length; i = end; continue;
    }
    if (src[i + 1] === '/') {                                   // وسم إغلاق
      const j = src.indexOf('>', i); const name = src.slice(i + 2, j).trim();
      const t = stack.pop(); if (!t || t.kind.toLowerCase() !== name.toLowerCase()) throw bad('closing tag </' + name + '> does not match' + (t ? ' <' + t.kind + '> opened at line ' + t.line : ''), line);
      i = j + 1; continue;
    }
    const m = /^<([A-Za-z][A-Za-z0-9_]*)(?:#([A-Za-z0-9_\-\x80-\xff]+))?/.exec(src.slice(i, i + 200));
    if (!m) throw bad('unexpected `<`', line);
    const node = { kind: m[1], name: m[2] || '', attrs: [], children: [], text: [], line };
    if (!node.name) node.anon = ++anon;
    i += m[0].length;
    for (;;) {                                                  // السمات
      while (i < n && /\s/.test(src[i])) { if (src[i] === '\n') line++; i++; }
      if (src[i] === '/' && src[i + 1] === '>') { i += 2; node.selfClose = true; break; }
      if (src[i] === '>') { i++; break; }
      if (i >= n) throw bad('unterminated tag <' + node.kind + '>', node.line);
      const am = /^([A-Za-z_][A-Za-z0-9_\-]*)/.exec(src.slice(i, i + 80));
      if (!am) throw bad('unexpected character `' + src[i] + '` in tag <' + node.kind + '>', line);
      i += am[0].length; const a = { key: am[1], line };
      if (src[i] === '=') {
        i++;
        if (src[i] === '{') { const e = matchBrace(src, i); if (e < 0) throw bad('unmatched `{` in attribute ' + a.key, line); a.code = src.slice(i + 1, e); line += (a.code.match(/\n/g) || []).length; i = e + 1; }
        else if (src[i] === '"') { let j = i + 1; while (j < n && src[j] !== '"') { if (src[j] === '\\') j++; j++; } a.code = src.slice(i, j + 1); i = j + 1; }
        else { const vm = /^[^\s>\/]+/.exec(src.slice(i)); a.code = vm ? vm[0] : ''; i += a.code.length; if (!/^-?\d/.test(a.code) && a.code !== 'true' && a.code !== 'false' && a.code !== 'nil') a.code = '"' + a.code + '"'; }
      } else a.code = 'true';
      node.attrs.push(a);
    }
    if (top()) top().children.push(node); else roots.push(node);
    if (!node.selfClose) stack.push(node);
  }
  if (stack.length) throw bad('tag <' + top().kind + '> opened at line ' + top().line + ' is never closed', top().line);
  return roots;
}
function exprAst(code, line) {
  const p = new Parser(lex(code), 'indsin'); const e = p.expr();
  if (p.cur.k !== 'eof') { const q = new Parser(lex(code), 'indsin'); const prog = q.program(); return { t: 'prog', body: prog.body, line }; }
  return e;
}
const isConst = e => (e.t === 'lit' && !!e.const) || e.t === 'num' || e.t === 'str' || e.t === 'bool' || e.t === 'nil' || (e.t === 'un' && isConst(e.e)) || (e.t === 'arr' && e.items.every(isConst));
function litStr(e) { if (!e) return null; if (e.t === 'lit') { if (!e.const) return null; const v = e.v; return typeof v === 'string' ? v : (typeof v === 'number' ? numStr(v) : (typeof v === 'boolean' ? (v ? 'true' : 'false') : null)); } if (e.t === 'str') return e.v; if (e.t === 'num') return numStr(e.v); if (e.t === 'bool') return e.v ? 'true' : 'false'; return null; }

function parseRinAttrs(str) {
  const o = {}; const re = /([A-Za-z_][\w\-]*)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))?/g; let m;
  while ((m = re.exec(str))) o[m[1]] = m[2] !== undefined ? m[2] : (m[3] !== undefined ? m[3] : (m[4] !== undefined ? m[4] : true));
  return o;
}

// ---------------------------------------------------------------- اختصارات النص (Nasij Text Shorthand) — جدول واحد
//   h1…h7   مقاييس العناوين (h1 الأكبر) · g1…g5 درجات الرمادي (g1 أخفّها) · A1…A8 ألوان التمييز (primary, secondary, success, warning, error, info, neutral, highlight)
//   i1…i3   مَيل مائل (i1 italic، i2 ‏12°، i3 ‏20°) · أوزان: t(100) l(300) r(400) m(500) sb(600) b(700) x(800) k(900)
//   زخرفة: s (يتوسّطه خط) u (تسطير) o (خط علوي) · تحويل: up (حروف كبيرة) cap (أوّل الحروف) sc (small-caps) · mono (خط ثابت العرض)
// تُستعمل وسماً <h2 A1>عنوان</h2> أو <b>غامق</b>، أو سمة بلا قيمة <Text h3 b g1>، أو t="h3 b g1" (أو t={expr} حيّة).
// التنفيذ: كل رمز ⇒ صنف in-t-<رمز> (assets/nasij-widgets.css). التركيب حرّ: <Text h2 A3 i1 u>.
const TEXT_TOKENS = (() => {
  const m = {}; const add = (t) => { m[t.toLowerCase()] = t; };
  for (let i = 1; i <= 7; i++) add('h' + i); for (let i = 1; i <= 5; i++) add('g' + i); for (let i = 1; i <= 8; i++) add('A' + i); for (let i = 1; i <= 3; i++) add('i' + i);
  ['t', 'l', 'r', 'm', 'sb', 'b', 'x', 'k', 's', 'u', 'o', 'up', 'cap', 'sc', 'mono'].forEach(add); /* gen */ ["tip1", "tip2", "tip3", "tip4", "tip5", "tip6", "tip7", "tip8", "tip9", "dp1", "dp2", "dp3", "dp4", "dp5", "dp6", "dp7", "hl1", "hl2", "hl3", "hl4", "hl5", "hl6", "hl7", "bx1", "bx2", "bx3", "bx4", "bx5", "gr1", "gr2", "gr3", "gr4", "gr5", "gr6", "an1", "an2", "an3", "an4", "an5", "an6", "an7", "an8", "an9", "fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "al1", "al2", "al3", "btn1", "btn7", "btn13", "btn28", "btn34", "btn2", "btn8", "btn14", "btn29", "btn35", "btn3", "btn9", "btn15", "btn30", "btn36", "btn4", "btn10", "btn16", "btn31", "btn37", "btn5", "btn11", "btn17", "btn32", "btn38", "btn6", "btn12", "btn18", "btn33", "btn39", "btn40", "btn48", "btn41", "btn49", "btn42", "btn50", "btn43", "btn51", "btn44", "btn52", "btn45", "btn53", "btn46", "btn54", "btn47", "btn55", "btn19", "btn20", "btn21", "btn22", "btn23", "btn24", "btn25", "btn26", "btn27", "btn56", "btn57", "btn58", "btn59"].forEach(add); /* end */ return m;
})();
const TEXT_CLASSES = new Set(['text', 'button', 'link', 'badge', 'tag', 'chip', 'label', 'menuitem', 'tabitem', 'bubble', 'typewriter', 'tx']);
for (const t of Object.keys(TEXT_TOKENS)) { const c = TEXT_TOKENS[t]; if (!KINDS[t]) KINDS[t] = /^btn\d+$/.test(t) ? ['button', 'button'] : [/^h[1-6]$/.test(t) ? t : 'span', 'tx']; }   // <h1>…<h7> · <b> · <i2> · <A1> … كوسوم قائمة بذاتها

// ---------------------------------------------------------------- لون الشاشة والثيم
class LinkedMap extends Map {                 // عموميات المفسّر: متغيرات warp تعيش في حالة indsin S
  constructor(S, names) { super(); this.S = S; this.names = names; }
  has(k) { return this.names.has(k) || super.has(k); }
  get(k) { return this.names.has(k) ? fromJS(this.S[U.dec(k)]) : super.get(k); }
  set(k, v) { if (this.names.has(k)) { this.S[U.dec(k)] = toJS(v); return this; } return super.set(k, v); }
}

/** يصرِّف مصدر indsin إلى {html, css, bindings, handlers, rinCode, warps, containers} */
function compileIndsin(source, interp, pre) {
  let rin = '', src = '', roots; const containers = []; const rinBlocks = [];
  const warps = new Set((pre && pre.warps) || []);
  if (pre) roots = pre.roots;                      // شجرة جاهزة (واجهة ui() من Rin)
  else {
    src = stripComments(U.enc(source));
    // <Rin>…</Rin> شيفرة إعداد (تُشغَّل قبل بناء الواجهة) · <Rin defer> أو <Rin ready> بعد بنائها · <Rin src="f.rin" /> ملف خارجي (كـ <script src defer>)
    src = src.replace(/<Rin((?:\s+[^>]*?)?)\/>|<Rin((?:\s+[^>]*?)?)>([\s\S]*?)<\/Rin\s*>/g, (all, a1, a2, c) => {
      const at = parseRinAttrs(a1 !== undefined ? a1 : (a2 || '')); c = c || '';
      if (at.src || at.defer || at.ready) rinBlocks.push({ code: c, src: at.src || null, defer: !!(at.defer || at.ready) });
      else rin += c + '\n';
      return '\n'.repeat((all.match(/\n/g) || []).length);
    });
    rin = rin.replace(/@container\.(storage|api)=([A-Za-z_][A-Za-z0-9_]*)([\s\S]*?)\.end\/container\.\1/g, (_, kind, name, body) => {
      containers.push({ kind, name, body }); return '\n'.repeat((body.match(/\n/g) || []).length);
    });
    rin = rin.replace(/^(\s*)warp\s+([A-Za-z_][A-Za-z0-9_]*)\s*=/gm, (_, sp, n) => { warps.add(n); return sp + 'let ' + n + ' ='; });
    roots = parseMarkup(src);
    if (/<Piano\b|\bpn_[a-z_]+\(|\bpiano\.[A-Za-z_]/.test(src + rin) && !/@import\s+"piano"/.test(rin)) rin = '@import "piano"; ' + rin;
  }
  // <Styles>: متغيّرات $ وأنماط مسمّاة وأنماط بوسائط وافتراضيات لكل نوع (Fx) — انظر docs/indsin_fx.md
  const FXC = (compileIndsin._fx || (compileIndsin._fx = new Function(INDSIN_FX_JS + '\nreturn FX;')()));
  const fxEnv = { styles: {}, macros: {}, vars: {} }, fxKinds = {};
  roots = roots.filter(r => {
    if (r.kind.toLowerCase() !== 'styles') return true;
    try { FXC.parseStyles(r.text.join('\n').split('\n'), fxEnv); } catch (e) { if (e && e.fx) throw new RinError('E0012', e.message, r.line); throw e; }
    return false;
  });
  for (const k of Object.keys(fxEnv.styles)) if (/^[A-Z]/.test(k)) fxKinds[k.toLowerCase()] = fxEnv.styles[k];
  const warpTags = roots.filter(r => r.kind.toLowerCase() === 'warp');
  for (const w of warpTags) for (const a of w.attrs) warps.add(a.key);
  // <Define name="Price" props="label,amount=0"> … <Slot/> … </Define> ثم <Price label="x" amount={n}>…</Price> — مكوّنات بالوسوم بلا شيفرة Rin
  const defs = new Map();
  roots = roots.filter(r => {
    if (r.kind.toLowerCase() !== 'define') return true;
    const strip = c => (c || '').replace(/^"|"$/g, '');
    const nm = strip((r.attrs.find(a => a.key === 'name') || {}).code), pr = strip((r.attrs.find(a => a.key === 'props') || {}).code);
    if (!nm) throw new RinError('E0012', '<Define> needs name="…"', r.line);
    const props = pr.split(',').map(x => x.trim()).filter(Boolean).map(x => { const i = x.indexOf('='); return i < 0 ? { name: x } : { name: x.slice(0, i).trim(), def: x.slice(i + 1).trim() }; });
    defs.set(nm.toLowerCase(), { name: nm, props, tpl: r.children, text: r.text, line: r.line }); return false;
  });
  const view = roots.filter(r => r.kind !== 'Theme' && r.kind.toLowerCase() !== 'warp');
  if (!view.length) throw new RinError('E0012', 'no UI root element found (expected a tag such as <Column>)', 1);
  const st = { used: new Set(), bindings: [], handlers: [], theme: {}, screen: '', cw: 0, ch: 0, locals: [], warps, containers: new Set([].concat((pre && pre.containers) ? Array.from(pre.containers) : [], containers.map(c => c.name))), diags: [] };
  const uid = (node) => {
    const base = node.name || 'n' + node.anon; let id = 'i-' + base, c = id, k = 2;
    while (st.used.has(c) || (pre && pre.exists && pre.exists(c))) c = id + '-' + k++; st.used.add(c); return c;
  };
  for (const t of roots.filter(r => r.kind === 'Theme')) for (const a of t.attrs) { const e = exprAst(a.code, a.line); const s = litStr(e); if (s !== null && a.key !== 'active' && a.key !== 'dark' && a.key !== 'mode') st.theme[a.key] = s; }
  const isLocal = n => st.locals.some(l => l.has(n));
  const rewriteActions = (e) => {           // increment(x) ⇒ __act("increment","x")
    if (!e || typeof e !== 'object') return e;
    if (e.t === 'call' && e.f.t === 'var' && ACTIONS.has(e.f.name) && !interp.has(e.f.name) && e.args.length && e.args[0].t === 'var')
      return { t: 'call', f: { t: 'var', name: '__act', line: e.line }, args: [{ t: 'str', v: e.f.name }, { t: 'str', v: e.args[0].name }].concat(e.args.slice(1).map(rewriteActions)), line: e.line };
    for (const k of Object.keys(e)) { const v = e[k]; if (Array.isArray(v)) e[k] = v.map(x => (x && typeof x === 'object') ? rewriteActions(x) : x); else if (v && typeof v === 'object' && v.t) e[k] = rewriteActions(v); }
    return e;
  };
  const evalCode = (ast, envf) => {
    ast = rewriteActions(ast);
    if (ast.t === 'prog') { const fs = ast.body.map(s => interp.stmt(s)); return (env) => { let r = null; for (const f of fs) { const x = f(env); if (x instanceof Ret) return x.v; } return r; }; }
    return interp.expr(ast);
  };


  // ---------------------------------------------------------------- مكوّنات Rin: دالة تُرجع شجرة ui() تحلّ محل وسم مخصّص
  const compCounter = { n: 5000 }; let compDepth = 0;
  function findComponent(kind) {
    if (interp.components.has(kind)) return interp.components.get(kind);
    const nm = U.enc(kind); if (interp.has(nm)) { const f = interp.get(nm); if (typeof f === 'function' && !f.builtin) return f; }
    return null;
  }
  function attrValue(a) {                                  // قيمة سمة لمكوّن: ثابتة وقت الترجمة، والمعالجات كسولة
    const ast = a.ast || exprAst(a.code, a.line); const f = evalCode(ast);
    if (EVENTS[a.key] && !(ast.t === 'fn' || ast.t === 'var' || ast.t === 'lit')) { const g = function () { return f(new Env(interp.globals)); }; g.arity = 0; g.rinName = 'handler'; return g; }
    return f(new Env(interp.globals));
  }
  function markupToUi(node) {
    const m = new RMap(); m.set('kind', U.enc(node.kind)); if (node.name) m.set('id', U.enc(node.name));
    const props = new RMap(); for (const a of node.attrs) props.set(U.enc(a.key), attrValue(a)); m.set('props', props);
    const kids = node.text.map(t => t).concat(node.children.map(markupToUi)); m.set('children', kids); return m;
  }
  function expandComponent(v, fn) {
    if (++compDepth > 40) { compDepth = 0; throw new RinError('E0012', 'component `' + v.kind + '` expands recursively without end', v.line); }
    try {
      const props = new RMap(); for (const a of v.attrs) props.set(U.enc(a.key), attrValue(a));
      if (v.text.length && !props.has('text')) props.set('text', v.text.join(' '));
      if (v.name && !props.has('id')) props.set('id', U.enc(v.name));
      const kids = v.text.map(t => t).concat(v.children.map(markupToUi));
      let out = domCall(fn, [props, kids]);
      if (out === null || out === undefined) return null;
      if (Array.isArray(out)) { const w = new RMap(); w.set('kind', 'Container'); w.set('props', new RMap()); w.set('children', out); out = w; }
      return uiNodeFromRin(out, compCounter);
    } finally { compDepth--; }
  }

  // ---------------------------------------------------------------- <Define>/<Slot>: استبدال نصي للخصائص ثم إدراج أبناء موضع الاستدعاء
  let defDepth = 0;
  const substCode = (code, map) => String(code).split(/("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')/).map((p, i) => i % 2 ? p : p.replace(/(?<![.\w])[A-Za-z_]\w*/g, id => Object.prototype.hasOwnProperty.call(map, id) ? map[id] : id)).join('');
  const substText = (t, map) => { let out = '', i = 0; while (i < t.length) { const j = t.indexOf('{', i); if (j < 0) { out += t.slice(i); break; } const e = matchBrace(t, j); if (e < 0) { out += t.slice(i); break; } out += t.slice(i, j + 1) + substCode(t.slice(j + 1, e), map) + '}'; i = e + 1; } return out; };
  function cloneSub(n, map, call) {
    const o = { kind: n.kind, name: n.name, attrs: n.attrs.map(a => ({ key: a.key, line: a.line, code: substCode(a.code, map) })), children: [], text: n.text.map(t => substText(t, map)), line: n.line };
    if (!o.name) o.anon = ++compCounter.n;
    for (const c of n.children) { if (c.kind.toLowerCase() === 'slot') { o.children.push(...call.children); o.text.push(...call.text); } else o.children.push(cloneSub(c, map, call)); }
    return o;
  }
  function expandDefine(v, def) {
    if (++defDepth > 40) { defDepth = 0; throw new RinError('E0012', '<' + def.name + '> expands recursively without end', v.line); }
    try {
      const map = {}; for (const p of def.props) { const a = v.attrs.find(x => x.key === p.name); map[p.name] = '(' + (a ? a.code : (p.def !== undefined ? p.def : 'nil')) + ')'; }
      const kids = def.tpl.map(c => cloneSub(c, map, v));
      const root = kids.length === 1 ? kids[0] : { kind: 'Container', name: '', attrs: [], children: kids, text: [], line: v.line, anon: ++compCounter.n };
      for (const a of v.attrs) if (!def.props.some(p => p.name === a.key)) { const k = root.attrs.findIndex(x => x.key === a.key); const na = { key: a.key, line: a.line, code: a.code }; if (k >= 0) root.attrs[k] = na; else root.attrs.push(na); }
      if (v.name) root.name = v.name;
      return root;
    } finally { defDepth--; }
  }

  function emit(v, depth, isRoot) {
    if (v.kind === 'Each') return emitEach(v, depth);
    const lk = v.kind.toLowerCase();
    if (!KINDS[lk] && defs.has(lk)) return emit(expandDefine(v, defs.get(lk)), depth, isRoot);
    if (lk === 'if') v = Object.assign({}, v, { attrs: v.attrs.map(a => (a.key === 'when' || a.key === 'cond') ? Object.assign({}, a, { key: 'visible', ast: undefined }) : a) });   // <If when={x}> ⇒ visible
    if (!KINDS[lk] && interp.components) {                // مكوّن عرّفته Rin: component("Name", fun(props, kids) {…}) أو fun Name(props) {…}
      const cf = findComponent(v.kind);
      if (cf) { const out = expandComponent(v, cf); return out ? emit(out, depth, isRoot) : ''; }
    }
    const info = KINDS[lk] || ['div', 'custom']; const known = !!KINDS[lk];
    if (!known) st.diags.push('unknown component `' + v.kind + '` → generic <div data-indsin-kind>');
    const id = uid(v); let tag = info[0]; const cls = info[1], isVoid = !!info[2];
    const tc = (cls === 'button' || cls === 'menuitem' || cls === 'tabitem') ? 'label' : 'text';
    let attrs = v.attrs.map(a => ({ key: a.key, line: a.line, ast: a.ast || exprAst(a.code, a.line) }));
    // اختصارات النص: وسم رمزي (<h2>, <b>) أو سمة بلا قيمة (<Text h2 b>) أو t="h2 b" ⇒ أصناف in-t-*
    const tokSet = []; { const kt = TEXT_TOKENS[lk]; if (kt && (info[1] === 'tx' || (info[1] === 'button' && /^btn\d+$/.test(lk)))) tokSet.push(kt); }   // <btn1> ⇒ <button class="in-button in-t-btn1">
    if (TEXT_CLASSES.has(cls)) attrs = attrs.filter(a => {
      const c = TEXT_TOKENS[a.key.toLowerCase()];
      if (c && litStr(a.ast) === 'true') { tokSet.push(c); return false; }
      if (a.key === 't') { const sv = litStr(a.ast); if (sv !== null) { sv.split(/\s+/).forEach(w => { const cc = TEXT_TOKENS[w.toLowerCase()]; if (cc) tokSet.push(cc); }); return false; } }
      return true;
    });
    {   // Fx: s="p16 r20 bg:primary/20 md:p24" ثابتة تُفكّ هنا إلى سمات عادية (السمات الصريحة تغلب)؛ الحيّة s={expr} يفكّها وقت التشغيل
      const si = attrs.findIndex(a => a.key === 's' && litStr(a.ast) !== null && litStr(a.ast) !== 'true');
      const kd = fxKinds[lk];
      if (si >= 0 || kd) {
        let pairs = kd ? kd.map(p => p.slice()) : [];
        if (si >= 0) {
          const r = FXC.expand(litStr(attrs[si].ast), fxEnv); if (r.err) throw new RinError('E0012', 's=: ' + r.err, v.line);
          for (const p of r.pairs) { const k = pairs.findIndex(x => x[0] === p[0]); if (k >= 0) pairs[k][1] = p[1]; else pairs.push(p); }
          attrs.splice(si, 1);
        }
        for (const p of FXC.finalize(lk, pairs)) if (!attrs.some(a => a.key === p[0])) attrs.push({ key: p[0], line: v.line, ast: exprAst(p[1], v.line) });
      }
    }
    if (lk === 'piano') {                                   // <Piano scene={Poster} width=… /> ⇒ <Image src={pn_uri(Poster)}>
      attrs = attrs.map(a => a.key === 'scene' ? { key: 'src', line: a.line, ast: { t: 'call', f: { t: 'var', name: 'pn_uri', line: a.line }, args: [a.ast], line: a.line } } : a);
    }
    let staticText = null, staticSrc = null;
    for (const a of attrs) { if (a.key === tc) { const s = litStr(a.ast); if (s !== null) staticText = s; } if (a.key === 'src' || a.key === 'url') { const s = litStr(a.ast); if (s !== null) staticSrc = s; } }
    if (v.text.length && !attrs.some(a => a.key === tc)) {
      const t = v.text.join(' ');
      if (t.indexOf('{') >= 0 && !pre) {               // <Text>Count: {n}</Text> ⇒ "Count: " + (n) تفاعلي
        const parts = []; let i = 0, ok = true;
        while (i < t.length) { const j = t.indexOf('{', i); if (j < 0) { parts.push(JSON.stringify(t.slice(i))); break; } if (j > i) parts.push(JSON.stringify(t.slice(i, j))); const e = matchBrace(t, j); if (e < 0) { ok = false; break; } parts.push('(' + t.slice(j + 1, e) + ')'); i = e + 1; }
        if (ok) { attrs.push({ key: tc, line: v.line, ast: exprAst(parts.length === 1 ? parts[0] : '"" + ' + parts.join(' + '), v.line) }); staticText = null; }
        else { attrs.push({ key: tc, line: v.line, ast: { t: 'str', v: t, line: v.line } }); staticText = t; }
      } else { attrs.push({ key: tc, line: v.line, ast: { t: 'str', v: t, line: v.line } }); staticText = t; }
    }
    let at = ' id="' + id + '" class="in-' + cls + tokSet.map(t => ' in-t-' + t).join('') + '" data-indsin-kind="' + htmlEsc(v.kind) + '"';
    const extra = { checkbox: ' type="checkbox"', switch: ' type="checkbox" role="switch"', radio: ' type="radio"', slider: ' type="range"', button: ' type="button"', menuitem: ' type="button"', fab: ' type="button"',
      dialog: ' role="dialog" aria-modal="true"', sheet: ' role="dialog" aria-modal="true"', table: ' role="table"', tablerow: ' role="row"', banner: ' role="status"', tabs: ' role="tablist"', tabitem: ' type="button" role="tab"',
      carousel: ' role="region" aria-roledescription="carousel"' };
    at += extra[cls] || ''; if (lk === 'tabpanel') at += ' role="tabpanel"';
    if (cls === 'image' && staticSrc) at += ' src="' + htmlEsc(staticSrc) + '"'; if (cls === 'image') at += ' alt=""';
    if (cls === 'text') { const sz = attrs.find(a => a.key === 'size'); const s = sz && litStr(sz.ast); if (s === 'heading') tag = 'h1'; else if (s === 'title') tag = 'h2'; else if (s === 'subtitle') tag = 'h3'; }
    if (cls === 'input' && tag === 'input') {
      const ty = attrs.find(a => a.key === 'type'); if (ty && litStr(ty.ast) !== null) at += ' type="' + htmlEsc(litStr(ty.ast)) + '"';
      if (lk === 'search') at += ' type="search"'; if (lk === 'date') at += ' type="date"'; if (lk === 'time') at += ' type="time"';
    }
    if (lk === 'heading') { const lv = attrs.find(a => a.key === 'level'); const s = lv && litStr(lv.ast); if (s && /^[1-6]$/.test(s)) tag = 'h' + s; }
    const pad = '  '.repeat(depth); let html = pad + '<' + tag + at + '>';
    if (cls === 'accordion' || cls === 'dropdown') { const t = attrs.find(a => a.key === 'title'); html += (cls === 'accordion' ? '<summary class="in-summary">' : '<summary>') + htmlEsc((t && litStr(t.ast)) || '') + '</summary>'; }
    for (const a of attrs) {
      const k = a.key;
      if (EVENTS[k]) {
        const fnref = (a.ast.t === 'var' && !isLocal(a.ast.name)) || a.ast.t === 'lit';
        st.handlers.push({ id, ev: EVENTS[k], code: evalCode(a.ast), fnref, line: a.line, locals: st.locals.length ? st.locals.slice() : null }); continue;
      }
      if (isRoot && (k === 'screen' || k === 'canvas_width' || k === 'canvas_height' || k === 'canvas' || k === 'canvas_bg')) {
        const s = litStr(a.ast);
        if (k === 'screen') st.screen = s; else if (k === 'canvas_width') st.cw = parseInt(s, 10) || 0; else if (k === 'canvas_height') st.ch = parseInt(s, 10) || 0;
        else st.bindings.push({ id: 'indsin-root', key: 'canvas', ast: a.ast, dyn: !isConst(a.ast), f: evalCode(a.ast) });
        continue;
      }
      if (isRoot && ROOT_ONLY.has(k)) continue;
      if (k === 'mask' || k === 'extends' || k === 'style') continue;
      const dyn = !isConst(a.ast);
      st.bindings.push({ id, key: k, ast: a.ast, dyn, f: evalCode(a.ast), locals: st.locals.length ? st.locals.slice() : null });
      const field = ['rating', 'pagination', 'input', 'checkbox', 'switch', 'slider', 'radio', 'stepper', 'segmented', 'otp', 'calendar'].includes(cls);
      if (field && (k === 'value' || k === 'checked' || k === 'page' || (k === 'current' && cls === 'pagination')) && a.ast.t === 'var' && st.warps.has(a.ast.name) && !isLocal(a.ast.name))
        st.handlers.push({ id, ev: '__bind__', bind: [U.dec(a.ast.name), k] });
      if (field && (k === 'value' || k === 'checked') && a.ast.t === 'mem' && a.ast.o.t === 'var' && st.containers.has(a.ast.o.name) && !isLocal(a.ast.o.name))
        st.handlers.push({ id, ev: '__bindc__', bind: [U.dec(a.ast.o.name), U.dec(a.ast.name), k] });
    }
    if (staticText !== null && (tc === 'text' || tc === 'label')) html += htmlEsc(staticText);
    if (isVoid) return html + '\n';
    if (v.children.length) html += '\n';
    for (const c of v.children) html += emit(c, depth + 1, false);
    return html + (v.children.length ? pad : '') + '</' + tag + '>\n';
  }

  function emitEach(v, depth) {
    let list = null, item = 'it', idx = 'i';
    for (const a of v.attrs) { const e = exprAst(a.code, a.line); if (a.key === 'list') list = evalCode(e); else if (a.key === 'item') item = litStr(e) || item; else if (a.key === 'index') idx = litStr(e) || idx; }
    const id = uid(v); const saveB = st.bindings, saveH = st.handlers;
    st.bindings = []; st.handlers = []; st.locals.push(new Set([item, idx]));
    let tpl = ''; for (const c of v.children) tpl += emit(c, 0, false);
    st.locals.pop(); const bs = st.bindings, hs = st.handlers; st.bindings = saveB; st.handlers = saveH;
    st.bindings.push({ id, key: '__each__', each: { list, tpl, bs, hs, item, idx } });
    return '  '.repeat(depth) + '<div id="' + id + '" class="in-each" style="display:contents"></div>\n';
  }

  let html = ''; for (const r of view) html += emit(r, 2, !(pre && pre.fragment));
  const themeCss = ':root{' + Object.keys(st.theme).map(k => '--in-' + k + ':' + st.theme[k] + ';').join('') + '}';
  let w = st.cw, h = st.ch; if (st.screen && SCREENS[st.screen]) { w = SCREENS[st.screen][0]; h = SCREENS[st.screen][1]; }
  const screenCss = (w ? '.in-screen{max-width:' + w + 'px;margin-inline:auto}' : '') + (h ? '.in-screen{min-height:' + h + 'px}' : '');
  const warpInits = []; for (const w of warpTags) for (const a of w.attrs) warpInits.push({ name: a.key, f: evalCode(exprAst(a.code, a.line)) });
  return { html, css: themeCss + screenCss, st, rin, rinBlocks, containers, warps, warpInits, diags: st.diags };
}
