// ============================================================================
//  RinWeb — 11 تشغيل Rin فوق indsin
//  برنامج Rin عادي (بلا وسوم) يبني واجهة indsin حيّة بنفسه:
//
//    let n = 0;
//    ui_mount(ui("Column", {padding: 16, gap: 8}, [
//      ui("Text",   {size: "title", text: fun() { return "العدّاد: " + n; }}),     // خاصية دالّة = ربط حيّ
//      ui("Button", {label: "زيادة", onTap: fun() { n += 1; }}),                  // حدث = دالّة
//    ]));
//    ui_every(1000, fun() { n += 1; });                                           // مؤقّت يُحدّث الواجهة
//
//  كل خاصية من خصائص indsin مقبولة (padding, bg, color, radius, hover_bg…) بنفس وقت التشغيل الرسمي.
//  الدوال: ui(kind, props, children) · ui_mount(root[, selector]) · ui_refresh() · ui_every(ms, fn)
//          ui_value(id) · ui_stop() · ui_theme("dark"|"light"|"auto")
// ============================================================================
function uiNodeFromRin(v, counter) {
  if (!(v instanceof RMap)) throw rerr('E0004', 'ui: node must be created with ui(kind, props, children) (got ' + rtype(v) + ')');
  const kind = v.get('kind'), props = v.get('props'), kids = v.get('children');
  if (typeof kind !== 'string') throw rerr('E0004', 'ui: node kind must be a string');
  const id = v.get('id');
  const node = { kind: U.dec(kind), name: typeof id === 'string' ? id : '', attrs: [], children: [], text: [], line: R.line };
  if (!node.name) node.anon = ++counter.n;
  if (props instanceof RMap) for (const [k, val] of props) {
    const key = U.dec(String(k)); let ast;
    if (key === 'id') { node.name = strv(val); delete node.anon; continue; }
    if (typeof val === 'function') ast = (EVENTS[key]) ? { t: 'lit', v: val, line: R.line } : { t: 'call', f: { t: 'lit', v: val }, args: [], line: R.line };
    else ast = { t: 'lit', v: val, const: true, line: R.line };
    node.attrs.push({ key, line: R.line, ast });
  }
  if (Array.isArray(kids)) for (const c of kids) { if (typeof c === 'string' || typeof c === 'number') node.text.push(strv(c)); else if (c !== null) node.children.push(uiNodeFromRin(c, counter)); }
  return node;
}

/** يركّب واجهة ui() في DOM ويُرجع التطبيق. root: عقدة Rin أو قائمة عقد */
function mountUiTree(rootVal, target, interp) {
  const counter = { n: 0 };
  const list = Array.isArray(rootVal) ? rootVal : [rootVal];
  const roots = list.map(r => uiNodeFromRin(r, counter));
  const compiled = compileIndsin('', interp, { roots, warps: [] });
  const IN = loadIndsinRuntime(); const S = IN.state({}); const kick = () => { S.__k = ((S.__k | 0) + 1); };
  return bootIndsin(compiled, interp, target, IN, S, kick);
}

/** يضيف دوال ui_* إلى بيئة تشغيل Rin (مفسّر أو مصرِّف). host: {target: عنصر | () => عنصر} */
function installUiHost(rt, host) {
  host = host || {};
  const interp = rt.interp || new Interpreter({ out: () => {} });      // للتقييم الصغير لعقد lit فقط
  const state = { app: null, timers: [] };
  const dom = new DomCtx(interp); installDomHost((k, v) => rt.set(k, v), interp, dom); state.dom = dom;   // document / ready / el / listen … فوق ui()
  const def = (name, arity, fn) => { fn.rinName = name; fn.arity = arity; fn.builtin = true; rt.set(U.enc(name), fn); };
  const el = () => { let t = typeof host.target === 'function' ? host.target() : host.target; if (!t) throw rerr('E0035', 'ui_mount: no target element'); return t; };
  def('ui', -1, (kind, props, children) => {
    const m = new RMap(); m.set('kind', kind); m.set('props', props === undefined || props === null ? new RMap() : props);
    m.set('children', children === undefined || children === null ? [] : children); return m;
  });
  def('ui_mount', -1, (root, selector) => {
    let t = el();
    if (typeof selector === 'string') { const q = document.querySelector(U.dec(selector)); if (!q) throw rerr('E0035', 'ui_mount: selector not found: ' + selector); t = q; }
    if (state.app) state.app.destroy();
    state.app = mountUiTree(root, t, interp); dom.attach(state.app); dom.flushReady(); return true;
  });
  def('ui_refresh', 0, () => { if (state.app) state.app.kick(); return null; });
  def('ui_every', 2, (ms, fn) => {
    if (typeof fn !== 'function') throw rerr('E0004', 'ui_every expects (milliseconds, function)');
    const h = setInterval(() => { try { fn(); } catch (e) { console.error('[ui_every] ' + U.dec(String(e.message))); } if (state.app) state.app.kick(); }, Math.max(10, ms));
    state.timers.push(h); return state.timers.length;
  });
  def('ui_stop', 0, () => { state.timers.forEach(clearInterval); state.timers = []; return null; });
  def('ui_value', 1, (id) => { const e = document.getElementById('i-' + strv(id)); return e ? (e.type === 'checkbox' ? !!e.checked : fromJS(e.value)) : null; });
  def('ui_theme', 1, (m) => { if (state.app) state.app.IN.theme.set(U.dec(strv(m))); return null; });
  return state;
}
