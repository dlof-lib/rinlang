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
  donut:['div','donut'],piano:['img','image',1],datatable:['div','datatable'],dropdown:['details','dropdown'],marquee:['div','marquee'],loop:['div','box'],view:['div','box'],
};
const EVENTS = { onTap:'click', onClick:'click', onPress:'click', onChange:'change', onInput:'input', onSubmit:'submit', onFocus:'focus', onBlur:'blur', onHover:'mouseenter',
  onLongPress:'contextmenu', onVisible:'in-visible', onClose:'in-close', onSwipeLeft:'in-swipel', onSwipeRight:'in-swiper', onKey:'keydown' };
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

// ---------------------------------------------------------------- لون الشاشة والثيم
class LinkedMap extends Map {                 // عموميات المفسّر: متغيرات warp تعيش في حالة indsin S
  constructor(S, names) { super(); this.S = S; this.names = names; }
  has(k) { return this.names.has(k) || super.has(k); }
  get(k) { return this.names.has(k) ? fromJS(this.S[U.dec(k)]) : super.get(k); }
  set(k, v) { if (this.names.has(k)) { this.S[U.dec(k)] = toJS(v); return this; } return super.set(k, v); }
}

/** يصرِّف مصدر indsin إلى {html, css, bindings, handlers, rinCode, warps, containers} */
function compileIndsin(source, interp, pre) {
  let rin = '', src = '', roots; const containers = [];
  const warps = new Set((pre && pre.warps) || []);
  if (pre) roots = pre.roots;                      // شجرة جاهزة (واجهة ui() من Rin)
  else {
    src = stripComments(U.enc(source));
    src = src.replace(/<Rin>([\s\S]*?)<\/Rin>/g, (_, c) => { rin += c + '\n'; return '\n'.repeat((c.match(/\n/g) || []).length); });
    rin = rin.replace(/@container\.(storage|api)=([A-Za-z_][A-Za-z0-9_]*)([\s\S]*?)\.end\/container\.\1/g, (_, kind, name, body) => {
      containers.push({ kind, name, body }); return '\n'.repeat((body.match(/\n/g) || []).length);
    });
    rin = rin.replace(/^(\s*)warp\s+([A-Za-z_][A-Za-z0-9_]*)\s*=/gm, (_, sp, n) => { warps.add(n); return sp + 'let ' + n + ' ='; });
    roots = parseMarkup(src);
    if (/<Piano\b|\bpn_[a-z_]+\(|\bpiano\.[A-Za-z_]/.test(src + rin) && !/@import\s+"piano"/.test(rin)) rin = '@import "piano"; ' + rin;
  }
  const warpTags = roots.filter(r => r.kind.toLowerCase() === 'warp');
  for (const w of warpTags) for (const a of w.attrs) warps.add(a.key);
  const view = roots.filter(r => r.kind !== 'Theme' && r.kind.toLowerCase() !== 'warp');
  if (!view.length) throw new RinError('E0012', 'no UI root element found (expected a tag such as <Column>)', 1);
  const st = { used: new Set(), bindings: [], handlers: [], theme: {}, screen: '', cw: 0, ch: 0, locals: [], warps, containers: new Set(containers.map(c => c.name)), diags: [] };
  const uid = (node) => {
    const base = node.name || 'n' + node.anon; let id = 'i-' + base, c = id, k = 2;
    while (st.used.has(c)) c = id + '-' + k++; st.used.add(c); return c;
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

  function emit(v, depth, isRoot) {
    if (v.kind === 'Each') return emitEach(v, depth);
    const lk = v.kind.toLowerCase(); const info = KINDS[lk] || ['div', 'custom']; const known = !!KINDS[lk];
    if (!known) st.diags.push('unknown component `' + v.kind + '` → generic <div data-indsin-kind>');
    const id = uid(v); let tag = info[0]; const cls = info[1], isVoid = !!info[2];
    const tc = (cls === 'button' || cls === 'menuitem' || cls === 'tabitem') ? 'label' : 'text';
    let attrs = v.attrs.map(a => ({ key: a.key, line: a.line, ast: a.ast || exprAst(a.code, a.line) }));
    if (lk === 'piano') {                                   // <Piano scene={Poster} width=… /> ⇒ <Image src={pn_uri(Poster)}>
      attrs = attrs.map(a => a.key === 'scene' ? { key: 'src', line: a.line, ast: { t: 'call', f: { t: 'var', name: 'pn_uri', line: a.line }, args: [a.ast], line: a.line } } : a);
    }
    let staticText = null, staticSrc = null;
    for (const a of attrs) { if (a.key === tc) { const s = litStr(a.ast); if (s !== null) staticText = s; } if (a.key === 'src' || a.key === 'url') { const s = litStr(a.ast); if (s !== null) staticSrc = s; } }
    if (v.text.length && !attrs.some(a => a.key === tc)) { const t = v.text.join(' '); attrs.push({ key: tc, line: v.line, ast: { t: 'str', v: t, line: v.line } }); staticText = t; }
    let at = ' id="' + id + '" class="in-' + cls + '" data-indsin-kind="' + htmlEsc(v.kind) + '"';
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
      const field = ['rating', 'pagination', 'input', 'checkbox', 'switch', 'slider', 'radio'].includes(cls);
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

  let html = ''; for (const r of view) html += emit(r, 2, true);
  const themeCss = ':root{' + Object.keys(st.theme).map(k => '--in-' + k + ':' + st.theme[k] + ';').join('') + '}';
  let w = st.cw, h = st.ch; if (st.screen && SCREENS[st.screen]) { w = SCREENS[st.screen][0]; h = SCREENS[st.screen][1]; }
  const screenCss = (w ? '.in-screen{max-width:' + w + 'px;margin-inline:auto}' : '') + (h ? '.in-screen{min-height:' + h + 'px}' : '');
  const warpInits = []; for (const w of warpTags) for (const a of w.attrs) warpInits.push({ name: a.key, f: evalCode(exprAst(a.code, a.line)) });
  return { html, css: themeCss + screenCss, st, rin, containers, warps, warpInits, diags: st.diags };
}
