// ============================================================================
//  RinWeb — 12 DOM لـ Rin: Rin بالنسبة لـ indsin كما JavaScript بالنسبة لـ HTML
//
//  indsin يصف الواجهة (وسوم + خصائص)، وRin يمنحها السلوك: يبحث عن العناصر، يقرأ ويكتب خصائصها،
//  يربط الأحداث، يضيف عناصر ويحذفها، ويعرّف مكوّنات جديدة بدوال عادية.
//
//    <Rin>
//      ready(fun() {                                   // كـ DOMContentLoaded
//        let btn = document.byId("inc");               // كـ getElementById
//        btn.on("tap", fun(ev) { counter.text = "تم"; });
//        document.on("Button", "tap", fun(ev) { print(ev.current.id); });   // تفويض أحداث
//        document.byId("list").append(ui("Text", {text: "عنصر جديد"}));      // إنشاء ديناميكي
//      });
//    </Rin>
//
//  الكائنات هنا خرائط Rin (RMap) بمسارات قراءة/كتابة خاصة، فتصل الدوال إليها بقيم Rin الأصلية
//  (بدون تحويل JS) وتبقى «arity» الدوال سليمة. كتابة `el.text = …` تمرّ على نفس جدول الخصائص P لوقت تشغيل indsin.
// ============================================================================
const _DOM_EVENTS = { tap: 'click', click: 'click', press: 'click', dbltap: 'dblclick', doubletap: 'dblclick', change: 'change', input: 'input', submit: 'submit',
  focus: 'focus', blur: 'blur', hover: 'mouseenter', leave: 'mouseleave', key: 'keydown', keydown: 'keydown', keyup: 'keyup', longpress: 'contextmenu',
  close: 'in-close', swipeleft: 'in-swipel', swiperight: 'in-swiper', scroll: 'scroll', pointerdown: 'pointerdown', pointerup: 'pointerup' };
const _domEvName = n => { const k = U.dec(String(n)); return _DOM_EVENTS[k.toLowerCase()] || k; };
const _enc = s => (s === null || s === undefined) ? null : U.enc(String(s));
const _dec = s => (typeof s === 'string' ? U.dec(s) : (s === null || s === undefined ? '' : String(s)));
const _isFieldNode = n => n && /^(INPUT|TEXTAREA|SELECT)$/.test(n.tagName);
const _fieldValue = n => {
  if (n.type === 'checkbox' || n.type === 'radio') return !!n.checked;
  if ((n.type === 'range' || n.type === 'number') && n.value !== '') return Number(n.value);
  return _enc(n.value);
};

/** يحوّل محدِّد indsin إلى محدِّد CSS: #name ⇒ id، وKind ⇒ نوع المكوّن (Button, Card…) */
function domSelector(sel) {
  return _dec(sel)
    .replace(/#([A-Za-z0-9_\-~\u0080-\uffff]+)/g, (m, id) => '[id="i-' + id + '"]')
    .replace(/(^|[\s>+~,(])([A-Z][A-Za-z0-9]*)(?![A-Za-z0-9_\-])/g, (m, p, k) => p + '[data-indsin-kind="' + k + '" i]');
}
/** يستدعي دالة Rin بعدد الوسائط الذي تقبله (arity) كي لا ترمي E0007 حين تهمل المعالج وسيط الحدث */
function domCall(fn, args) {
  if (typeof fn !== 'function') return null;
  const n = (typeof fn.arity === 'number' && fn.arity >= 0) ? fn.arity : args.length;
  return fn(...args.slice(0, n));
}

/** خريطة Rin بمسارات get/set مخصّصة: المفاتيح الإضافية (accessors) والدوال (methods) تُحلّ ديناميكياً */
class HostMap extends RMap {
  constructor(getters, setters, methods) { super(); this._g = getters; this._s = setters; this._m = methods; this._cache = Object.create(null); }
  get(k) {
    const key = U.dec(String(k));
    if (this._g && key in this._g) return this._g[key].call(this);
    if (this._m && key in this._m) return this._cache[key] || (this._cache[key] = this._wrapMethod(key));
    return null;
  }
  _wrapMethod(key) { const self = this, f = this._m[key]; const w = function (...a) { return f.call(self, ...a); }; w.rinName = key; w.arity = -1; w.builtin = true; return w; }
  set(k, v) {
    const key = U.dec(String(k));
    if (this._s && key in this._s) { this._s[key].call(this, v); return this; }
    throw rerr('E0004', 'cannot assign property `' + key + '` on a ' + (this._kind || 'host') + ' object (read-only or unknown)');
  }
  has(k) { const key = U.dec(String(k)); return !!((this._g && key in this._g) || (this._m && key in this._m)); }
  get size() { return 0; }
  keys() { return [][Symbol.iterator](); }
  entries() { return [][Symbol.iterator](); }
  [Symbol.iterator]() { return [][Symbol.iterator](); }
  forEach() {}
}

/** سياق DOM لتطبيق indsin واحد (يربط وقت التشغيل بعناصر Rin) */
class DomCtx {
  constructor(interp) {
    this.interp = interp; this.app = null; this.ovr = new Map(); this.wrapped = new Set(); this.wraps = new WeakMap();
    this.readyQ = []; this.isReady = false; this.timers = new Map(); this.timerSeq = 0; this.listeners = []; this.components = new Map(); this.counter = { n: 0 };
    this.dyn = 0;
    this.doc = this._makeDoc();
  }
  // ---- دورة الحياة
  attach(app) { this.app = app; app.dom = this; }                                   // الواجهة بُنيت: document صار يعمل (كـ DOM بعد التحليل)
  flushReady() { this.isReady = true; for (let i = 0; i < this.readyQ.length; i++) this._safe(this.readyQ[i], []); this.readyQ = []; if (this.app) this.app.kick(); }   // كـ DOMContentLoaded
  detach() { this.timers.forEach(h => clearInterval(h)); this.timers.clear(); this.listeners.forEach(l => { try { l.n.removeEventListener(l.ev, l.w, l.cap); } catch (_) {} }); this.listeners = []; this.app = null; this.isReady = false; this.ovr.clear(); this.wrapped.clear(); }
  need() { if (!this.app) throw rerr('E0035', 'indsin DOM is not ready yet: wrap this code in ready(fun() { … }) or use <Rin defer>'); return this.app; }
  _safe(fn, args) {
    try { return domCall(fn, args); }
    catch (e) { console.error('[indsin] ' + (e && e.message ? U.dec(String(e.message)) : String(e)) + (e && e.line ? ' (line ' + e.line + ')' : '')); return null; }
    finally { if (this.app) this.app.kick(); }
  }
  get root() { const a = this.need(); return a.target.querySelector('#indsin-root') || a.target; }

  // ---- التغليف
  /** أقرب عنصر indsin (id يبدأ بـ i-) من عقدة DOM، ملفوفاً كخريطة Rin (واحد لكل عقدة) */
  wrap(node) {
    while (node && node.nodeType === 1 && !(node.id && (node.id.indexOf('i-') === 0 || node.id === 'indsin-root'))) node = node.parentElement;
    if (!node || node.nodeType !== 1) return null;
    let w = this.wraps.get(node); if (!w) { w = this._makeEl(node); this.wraps.set(node, w); } return w;
  }
  all(list) { return Array.from(list).map(n => this.wrap(n)).filter(Boolean); }
  scope(node) { return node || this.root; }
  find(scopeNode, sel) { try { return scopeNode.querySelector(domSelector(sel)); } catch (e) { throw rerr('E0004', 'bad selector `' + _dec(sel) + '`'); } }
  findAll(scopeNode, sel) { try { return scopeNode.querySelectorAll(domSelector(sel)); } catch (e) { throw rerr('E0004', 'bad selector `' + _dec(sel) + '`'); } }

  // ---- كتابة الخصائص عبر جدول P (تبقى فوق ربط warp حتى reset)
  setProp(node, key, val) {
    const IN = this.need().IN, P = IN.P; key = _dec(key);
    if (!this.wrapped.has(key)) {
      const orig = P[key];
      P[key] = (el, v) => { const m = this.ovr.get(el.id); const use = (m && m.has(key)) ? m.get(key) : v; (orig || ((e, x) => { e.dataset['in' + key.replace(/(^|_)(\w)/g, (a, b, c) => c.toUpperCase())] = x; }))(el, use); };
      this.wrapped.add(key);
    }
    let m = this.ovr.get(node.id); if (!m) { m = new Map(); this.ovr.set(node.id, m); }
    const jv = (val !== null && typeof val === 'object') ? toJS(val) : (typeof val === 'string' ? U.dec(val) : val);
    m.set(key, jv); P[key](node, jv);
    if (key === 'value' && _isFieldNode(node)) node.dispatchEvent(new Event('input', { bubbles: true }));       // يزامن warp المربوط ثنائياً
    if (key === 'checked' && _isFieldNode(node)) node.dispatchEvent(new Event('change', { bubbles: true }));
    return jv;
  }
  resetProp(node, key) {
    const m = this.ovr.get(node.id); if (!m) return;
    if (key === undefined || key === null) this.ovr.delete(node.id); else { m.delete(_dec(key)); if (!m.size) this.ovr.delete(node.id); }
    this.need().IN.refresh();
  }

  // ---- إنشاء عناصر من وسوم/ui()
  rootsFrom(arg) {
    const out = [];
    const add = (v) => {
      if (v === null || v === undefined) return;
      if (Array.isArray(v)) { v.forEach(add); return; }
      if (typeof v === 'string') {
        if (/</.test(v)) { for (const r of parseMarkup(stripComments(v))) out.push(r); }
        else out.push({ kind: 'Text', name: '', attrs: [{ key: 'text', line: 0, ast: { t: 'str', v, line: 0 } }], children: [], text: [], line: 0, anon: ++this.counter.n });
        return;
      }
      if (v instanceof RMap && v._isEl) throw rerr('E0004', 'append: pass a ui(...) node or markup string, not an existing element');
      out.push(uiNodeFromRin(v, this.counter));
    };
    add(arg); return out;
  }
  /** يدرج عقداً جديدة قبل ref داخل parent ويفعّل ربطها ومعالجاتها */
  insert(parent, ref, arg) {
    const app = this.need(); const roots = this.rootsFrom(arg); if (!roots.length) return [];
    const nodes = app.mountFragment(roots, parent, ref);
    return nodes.map(n => this.wrap(n)).filter(Boolean);
  }
  removeNode(node) { this.need().unmount(node); this.wraps.delete(node); this.ovr.delete(node.id); }

  // ---- مؤقّتات
  every(ms, fn) { const h = setInterval(() => this._safe(fn, []), Math.max(10, Number(ms) || 0)); const id = ++this.timerSeq; this.timers.set(id, h); return id; }
  after(ms, fn) { const id = ++this.timerSeq; const h = setTimeout(() => { this.timers.delete(id); this._safe(fn, []); }, Math.max(0, Number(ms) || 0)); this.timers.set(id, h); return id; }
  cancel(id) { const h = this.timers.get(id); if (h !== undefined) { clearInterval(h); clearTimeout(h); this.timers.delete(id); return true; } return false; }

  // ---- الأحداث
  listen(node, evName, fn, opts) {
    opts = opts || {}; const ev = _domEvName(evName); const ctx = this;
    const cap = ev === 'focus' || ev === 'blur';
    const w = function (e) {
      if (opts.match) { const t = e.target && e.target.closest ? e.target.closest(opts.match) : null; if (!t || !node.contains(t)) return; e = new Proxy(e, { get: (o, k) => k === '__cur' ? t : (typeof o[k] === 'function' ? o[k].bind(o) : o[k]) }); }
      if (opts.once) node.removeEventListener(ev, w, cap);
      ctx._safe(fn, [ctx._makeEvent(e)]);
    };
    node.addEventListener(ev, w, cap); this.listeners.push({ n: node, ev, fn, w, cap }); return w;
  }
  unlisten(node, evName, fn) {
    const ev = evName === undefined || evName === null ? null : _domEvName(evName); let n = 0;
    this.listeners = this.listeners.filter(l => {
      if (l.n === node && (ev === null || l.ev === ev) && (fn === undefined || fn === null || l.fn === fn)) { node.removeEventListener(l.ev, l.w, l.cap); n++; return false; }
      return true;
    });
    return n;
  }
  _makeEvent(e) {
    const ctx = this, cur = e.__cur || null;
    const m = new HostMap({
      type() { return _enc(e.type); },
      target() { return ctx.wrap(e.target); },
      current() { return ctx.wrap(cur || e.currentTarget || e.target); },
      value() { const t = e.target; if (t && _isFieldNode(t)) return _fieldValue(t); return e.detail === undefined || e.detail === null || typeof e.detail === 'object' ? null : (typeof e.detail === 'string' ? _enc(e.detail) : e.detail); },
      key() { return e.key === undefined ? null : _enc(e.key); },
      x() { return e.clientX === undefined ? null : e.clientX; }, y() { return e.clientY === undefined ? null : e.clientY; },
      shift() { return !!e.shiftKey; }, ctrl() { return !!(e.ctrlKey || e.metaKey); }, alt() { return !!e.altKey; },
    }, null, {
      prevent() { e.preventDefault(); return null; }, stop() { e.stopPropagation(); return null; },
    });
    m._kind = 'event'; return m;
  }

  // ---- عنصر
  _makeEl(node) {
    const ctx = this;
    const kindOf = () => _enc(node.getAttribute('data-indsin-kind') || '');
    const nm = () => node.id.replace(/^i-/, '');
    const textKey = () => (/^(Button|IconButton|MenuItem|TabItem|Fab)$/i.test(node.getAttribute('data-indsin-kind') || '') ? 'label' : 'text');
    const m = new HostMap({
      id() { return _enc(nm()); }, kind() { return kindOf(); }, exists() { return node.isConnected; },
      text() { return _enc(node.textContent); },
      value() { return _isFieldNode(node) ? _fieldValue(node) : _enc(node.textContent); },
      checked() { return !!node.checked; },
      visible() { return !node.hidden; },
      disabled() { return !!node.disabled || node.getAttribute('aria-disabled') === 'true'; },
      parent() { return ctx.wrap(node.parentElement); },
      children() { const out = []; const walk = (p) => { for (const c of p.children) { if (c.id && c.id.indexOf('i-') === 0) out.push(ctx.wrap(c)); else walk(c); } }; walk(node); return out; },
      rect() { const r = node.getBoundingClientRect(); return mkMap({ x: r.x, y: r.y, width: r.width, height: r.height }); },
      classes() { return Array.from(node.classList).filter(c => !/^in-/.test(c)).map(_enc); },
    }, {
      text(v) { ctx.setProp(node, textKey(), v); }, value(v) { ctx.setProp(node, 'value', v); }, checked(v) { ctx.setProp(node, 'checked', v); },
      visible(v) { ctx.setProp(node, 'visible', v); }, disabled(v) { ctx.setProp(node, 'enabled', !truthy(v)); },
    }, {
      // خصائص indsin: set("bg","#fff") أو set({bg:…, radius:12}) — get/reset
      set(k, v) { if (k instanceof RMap) { for (const [a, b] of k) ctx.setProp(node, a, b); } else ctx.setProp(node, k, v); return this; },
      get(k) { const key = _dec(k), mm = ctx.ovr.get(node.id); if (mm && mm.has(key)) return fromJS(mm.get(key)); const a = this._g[key]; return a ? a.call(this) : _enc(node.getAttribute(key)); },
      reset(k) { ctx.resetProp(node, k); return this; },
      attr(k, v) { if (v === undefined) return _enc(node.getAttribute(_dec(k))); if (v === null) node.removeAttribute(_dec(k)); else node.setAttribute(_dec(k), _dec(strv(v))); return this; },
      css(k, v) { const p = _dec(k).replace(/[A-Z]/g, c => '-' + c.toLowerCase()); if (v === undefined) return _enc(getComputedStyle(node).getPropertyValue(p)); node.style.setProperty(p, _dec(strv(v))); return this; },
      // أحداث
      on(ev, fn) { ctx.listen(node, ev, fn); return this; },
      once(ev, fn) { ctx.listen(node, ev, fn, { once: true }); return this; },
      off(ev, fn) { return ctx.unlisten(node, ev, fn); },
      emit(ev, detail) { const n = _domEvName(ev); if (n === 'click') node.click(); else node.dispatchEvent(new CustomEvent(n, { bubbles: true, detail: detail === undefined ? null : toJS(detail) })); return this; },
      // أصناف
      addClass(c) { String(_dec(c)).split(/\s+/).filter(Boolean).forEach(x => node.classList.add(x)); return this; },
      removeClass(c) { String(_dec(c)).split(/\s+/).filter(Boolean).forEach(x => node.classList.remove(x)); return this; },
      toggleClass(c, on) { const x = _dec(c); if (on === undefined) node.classList.toggle(x); else node.classList.toggle(x, !!on); return this; },
      hasClass(c) { return node.classList.contains(_dec(c)); },
      // عرض
      show() { ctx.setProp(node, 'visible', true); return this; }, hide() { ctx.setProp(node, 'visible', false); return this; },
      toggle(on) { ctx.setProp(node, 'visible', on === undefined ? node.hidden : !!on); return this; },
      focus() { node.focus(); return this; }, blur() { node.blur(); return this; }, scrollIntoView() { node.scrollIntoView({ block: 'nearest', behavior: 'smooth' }); return this; },
      animate(name, ms) { ctx.setProp(node, 'animate', name); if (ms !== undefined) ctx.setProp(node, 'duration', ms); return this; },
      // بنية
      append(x) { const r = ctx.insert(node, null, x); return r.length === 1 ? r[0] : r; },
      prepend(x) { const r = ctx.insert(node, node.firstChild, x); return r.length === 1 ? r[0] : r; },
      before(x) { const r = ctx.insert(node.parentElement, node, x); return r.length === 1 ? r[0] : r; },
      after(x) { const r = ctx.insert(node.parentElement, node.nextSibling, x); return r.length === 1 ? r[0] : r; },
      replace(x) { const p = node.parentElement, nx = node.nextSibling; const r = ctx.insert(p, nx, x); ctx.removeNode(node); return r.length === 1 ? r[0] : r; },
      clear() { Array.from(node.children).forEach(c => { if (!(c.tagName === 'SUMMARY')) ctx.removeNode(c); }); return this; },
      remove() { ctx.removeNode(node); return null; },
      query(sel) { return ctx.wrap(ctx.find(node, sel)); },
      queryAll(sel) { return ctx.all(ctx.findAll(node, sel)); },
      closest(sel) { const c = node.parentElement && node.parentElement.closest(domSelector(sel)); return c ? ctx.wrap(c) : null; },
      contains(o) { return !!(o && o._isEl && node !== o._node && node.contains(o._node)); },
    });
    m._kind = 'element'; m._isEl = true; m._node = node; return m;
  }

  // ---- document
  _makeDoc() {
    const ctx = this;
    const m = new HostMap({
      root() { return ctx.wrap(ctx.root); },
      title() { return _enc(document.title); },
      theme() { return ctx.need().IN.theme.isDark() ? U.enc('dark') : U.enc('light'); },
      isReady() { return ctx.isReady; },
      width() { return window.innerWidth; }, height() { return window.innerHeight; },
    }, { title(v) { document.title = _dec(strv(v)); } }, {
      byId(id) { const n = ctx.need().target.querySelector('[id="i-' + _dec(id).replace(/^i-/, '') + '"]'); return n ? ctx.wrap(n) : null; },
      query(sel) { return ctx.wrap(ctx.find(ctx.root, sel)); },
      queryAll(sel) { return ctx.all(ctx.findAll(ctx.root, sel)); },
      kind(k) { return ctx.all(ctx.findAll(ctx.root, U.enc(String(_dec(k))))); },
      ready(fn) { if (ctx.isReady) { const f = () => ctx._safe(fn, []); queueMicrotask(f); } else ctx.readyQ.push(fn); return null; },
      create(kind, props, children) { const n = new RMap(); n.set('kind', kind); n.set('props', props === undefined || props === null ? new RMap() : props); n.set('children', children === undefined || children === null ? [] : children); return n; },
      append(x) { const r = ctx.insert(ctx.root, null, x); return r.length === 1 ? r[0] : r; },
      on(sel, ev, fn) { ctx.listen(ctx.root, ev, fn, { match: domSelector(sel) }); return null; },
      off(ev, fn) { return ctx.unlisten(ctx.root, ev, fn); },
      emit(ev, detail) { ctx.root.dispatchEvent(new CustomEvent(_domEvName(ev), { bubbles: true, detail: detail === undefined ? null : toJS(detail) })); return null; },
      after(ms, fn) { return ctx.after(ms, fn); }, every(ms, fn) { return ctx.every(ms, fn); }, cancel(h) { return ctx.cancel(h); },
      setTheme(mode) { ctx.need().IN.theme.set(_dec(mode)); return null; }, toggleTheme() { ctx.need().IN.theme.toggle(); return null; },
      component(name, fn) { if (typeof fn !== 'function') throw rerr('E0004', 'component(name, fn) expects a function'); ctx.components.set(_dec(name), fn); return null; },
      toast(msg, o) { const a = ctx.need(); const c = o instanceof RMap ? toJS(o) : {}; const h = a.IN.toast(_dec(strv(msg)), { tone: c.tone, duration: c.duration, pos: c.pos }); const m = new HostMap(null, null, { close() { h.close(); return null; } }); return m; },
      refresh() { if (ctx.app) ctx.app.kick(); return null; },
    });
    m._kind = 'document'; return m;
  }
}

/** يثبّت دوال/كائنات DOM في بيئة Rin: set(name, value) تكتب في العمومي (مفسّر أو مصرِّف) */
function installDomHost(set, interp, ctx) {
  ctx = ctx || new DomCtx(interp);
  interp.domCtx = ctx; interp.components = ctx.components;
  const def = (name, arity, fn) => { fn.rinName = name; fn.arity = arity; fn.builtin = true; set(U.enc(name), fn); };
  set(U.enc('document'), ctx.doc);
  def('ui', -1, (kind, props, children) => {                 // ui(kind, props, children): عقدة واجهة (متاحة في وسوم indsin أيضاً)
    const m = new RMap(); m.set('kind', kind); m.set('props', props === undefined || props === null ? new RMap() : props);
    m.set('children', children === undefined || children === null ? [] : children); return m;
  });
  const D = ctx.doc;
  const call = (name) => (...a) => D.get(U.enc(name))(...a);
  def('ready', -1, call('ready')); def('el', 1, call('byId')); def('qs', 1, call('query')); def('qsa', 1, call('queryAll'));
  def('listen', 3, call('on')); def('toast', -1, call('toast')); def('after', 2, call('after')); def('every', 2, call('every')); def('cancel', 1, call('cancel')); def('component', 2, call('component'));
  return ctx;
}
