// ============================================================================
//  RinWeb — 08 تركيب تطبيق indsin في عنصر DOM (يربط المترجم بوقت التشغيل الرسمي)
// ============================================================================
let _INRT = null;
function loadIndsinRuntime() { const IN = new Function('"use strict";\n' + INDSIN_FX_JS + '\n' + INDSIN_RUNTIME_JS + '\nreturn IN;')(); new Function('IN', NASIJ_WIDGETS_JS)(IN); return IN; }   // + عناصر Nasij

const STORAGE_CFG = new Set(['store', 'storeKey', 'version', 'ttl', 'sync']);
const API_CFG = new Set(['baseUrl', 'path', 'method', 'headers', 'token', 'timeout', 'retry', 'backoff', 'cache', 'every', 'autoload', 'debounce', 'persist', 'pauseHidden', 'query', 'pick', 'body', 'credentials', 'mock', 'append', 'dedupe', 'maxItems', 'stream', 'streamMode']);

/** <Include src="part.indsin" /> — يضمّن ملفاً نصياً (وسوم/Define/Rin) قبل الترجمة، متداخلاً حتى 8 مستويات، مع كشف الدوران */
async function resolveIncludes(src, file, fetcher, chain) {
  chain = chain || [];
  const re = /<Include\s+src\s*=\s*"([^"]+)"\s*\/?>(?:\s*<\/Include>)?/g; let out = '', last = 0, m;
  while ((m = re.exec(src))) {
    const p = resolvePath(dirOf(file || ''), m[1]);
    if (chain.length >= 8 || chain.includes(p)) throw new RinError('E0035', 'Include cycle or too deep: ' + chain.concat(p).join(' → '), 0);
    const t = await fetcher(p); if (t === null || t === undefined) throw new RinError('E0035', 'cannot load <Include src="' + m[1] + '">', 0);
    out += src.slice(last, m.index) + await resolveIncludes(t, p, fetcher, chain.concat(p)); last = m.index + m[0].length;
  }
  return out + src.slice(last);
}

async function mountIndsin(source, target, opts) {
  opts = opts || {};
  if (/<Include\b/.test(source)) source = await resolveIncludes(source, opts.file || '', opts.fetcher || defaultFetcher);
  if (typeof document === 'undefined') throw new Error('mountIndsin requires a DOM');
  const interp = new Interpreter({ out: opts.out || ((s) => console.log(U.dec(s).replace(/\n$/, ''))) });
  const dom = new DomCtx(interp); interp.components = dom.components;       // مكوّنات Rin تُسجَّل هنا قبل الترجمة الثانية
  let compiled = compileIndsin(source, interp);
  const IN = loadIndsinRuntime(); const S = IN.state({});
  const lm = new LinkedMap(S, compiled.warps);
  for (const [k, v] of interp.globals.v) Map.prototype.set.call(lm, k, v);
  interp.globals.v = lm;
  const kick = () => { S.__k = ((S.__k | 0) + 1); };

  // إجراءات indsin العامة (increment(x), toggle(x)…) على أي متغير Rin (warp أو let)
  const num0 = v => (typeof v === 'number' ? v : Number(v) || 0), name = n => n;
  const flag = val => (n) => interp.set(n, val);
  const ACT = {
    increment: (n, d) => interp.set(n, num0(interp.get(n)) + num0(d === undefined ? 1 : d)),
    decrement: (n, d) => interp.set(n, num0(interp.get(n)) - num0(d === undefined ? 1 : d)),
    toggle: (n) => interp.set(n, !truthy(interp.get(n))), set: (n, v) => interp.set(n, v),
    reset: (n, d) => interp.set(n, d !== undefined ? d : (typeof interp.get(n) === 'number' ? 0 : '')),
    multiply: (n, d) => interp.set(n, num0(interp.get(n)) * num0(d === undefined ? 2 : d)), negate: (n) => interp.set(n, -num0(interp.get(n))),
    swap: (a, b) => { const t = interp.get(a); interp.set(a, interp.get(b)); interp.set(b, t); }, copy: (d, s) => interp.set(d, interp.get(s)),
    submit: (n) => interp.set(n + '_submitted', true), seek: (n, v) => interp.set(n, num0(v)), scrollTo: (n, v) => interp.set(n, num0(v)),
  };
  for (const k of ['show', 'enable', 'select', 'focus']) ACT[k] = flag(true);
  for (const k of ['hide', 'disable', 'unselect', 'blur']) ACT[k] = flag(false);
  const act = function (action, n, ...rest) { ACT[action](n, ...rest); return null; };
  act.rinName = '__act'; interp.globals.v.set('__act', act);

  for (const w of compiled.warpInits) S[w.name] = toJS(w.f(interp.globals));   // <warp name={init} /> قبل أي شيفرة

  // الحاويات (container.storage / container.api) ← IN.storage / IN.api
  for (const c of compiled.containers) {
    const body = c.body.replace(/(\b\d+(?:\.\d+)?)(ms|s|m|h)\b/g, '"$1$2"');
    const tmp = new Interpreter({ out: () => {} }); tmp.run(preprocess(body), 'container:' + c.name);
    const cfgNames = c.kind === 'storage' ? STORAGE_CFG : API_CFG, fields = {}, cfg = {};
    for (const m of body.matchAll(/\blet\s+([A-Za-z_][A-Za-z0-9_]*)/g)) (cfgNames.has(m[1]) ? cfg : fields)[m[1]] = toJS(tmp.get(m[1]));
    interp.globals.v.set(c.name, IN[c.kind](c.name, fields, cfg));
  }

  installDomHost((k, v) => interp.globals.v.set(k, v), interp, dom);          // document, ready, el, qs, listen, component…

  // مكتبات @import داخل <Rin> (piano…) ثم تشغيل الشيفرة: الملفات الخارجية <Rin src> أولاً ثم الشيفرة المضمَّنة
  const fetcher = opts.fetcher || defaultFetcher, dir = dirOf(opts.file || '');
  const loadExternal = async (b) => { const p = resolvePath(dir, b.src); const t = await fetcher(p); if (t === null || t === undefined) throw new RinError('E0035', 'cannot load <Rin src="' + b.src + '">', 0); return { text: U.enc(t), file: p }; };
  for (const b of compiled.rinBlocks.filter(x => !x.defer && x.src)) { const { text, file } = await loadExternal(b); await resolveImports(U.dec(text), file, fetcher); interp.run(preprocess(text), file); }
  if (compiled.rin.trim()) {
    await resolveImports(U.dec(compiled.rin), opts.file || '', fetcher);
    interp.run(preprocess(compiled.rin), opts.file || 'indsin');
  }
  // وسوم لم تكن معروفة قبل تشغيل Rin قد تكون مكوّنات عرّفتها Rin الآن: ترجمة ثانية تحلّها
  if (compiled.diags.some(d => /^unknown component/.test(d))) compiled = compileIndsin(source, interp);

  const app = bootIndsin(compiled, interp, target, IN, S, kick);
  dom.attach(app);
  // <Rin defer> و<Rin src defer>: تعمل بعد بناء الواجهة، ثم ready(…) — كالسكربتات المؤجَّلة
  for (const b of compiled.rinBlocks.filter(x => x.defer)) {
    let text = b.code, file = opts.file || 'indsin';
    if (b.src) { const r = await loadExternal(b); text = r.text; file = r.file; }
    if (!String(text).trim()) continue;
    await resolveImports(U.dec(text), file, fetcher);
    try { interp.run(preprocess(text), file); } catch (e) { console.error('[indsin] ' + U.dec(String(e.message)) + (e.line ? ' (line ' + e.line + ')' : '')); }
    kick();
  }
  dom.flushReady();
  return app;
}

/** يبني DOM ويشغّل IN.boot لشيفرة indsin مصرَّفة (مشترك بين الوسوم وواجهة ui() من Rin) */
function bootIndsin(compiled, interp, target, IN, S, kick) {
  const genv = interp.globals;
  const reported = new Set();
  const safe = (f, env, line) => () => { try { return toJS(f(env)); } catch (e) { const k = String(e.message); if (!reported.has(k)) { reported.add(k); console.error('[indsin] ' + U.dec(String(e.message)) + (e.line ? ' (line ' + e.line + ')' : '')); } return null; } };
  const mkEnv = (locals, item, idx) => { const e = new Env(genv); return e; };
  const toB = (b, env) => {
    if (b.each) {
      const E = b.each;
      const mk = (item, i) => { const e = new Env(genv); e.v.set(E.item, fromJS(item)); e.v.set(E.idx, i); return e; };
      return [U.dec(b.id), '__each__', [safe(E.list, genv), U.dec(E.tpl),
        (item, i) => { const e = mk(item, i); return E.bs.map(x => toB(x, e)); },
        (item, i) => { const e = mk(item, i); return E.hs.map(x => toH(x, e)); }]];
    }
    const id = U.dec(b.id), key = U.dec(b.key);
    return [id, key, b.dyn ? safe(b.f, env) : (() => { try { return toJS(b.f(env)); } catch (e) { console.error('[indsin] ' + U.dec(e.message)); return null; } })()];
  };
  const toH = (h, env) => {
    const id = U.dec(h.id);
    if (h.ev === '__bind__' || h.ev === '__bindc__') return [id, h.ev].concat(h.bind);
    return [id, h.ev, (ev) => {
      try {
        const e = new Env(env); e.v.set('__ev', ev);
        const r = h.code(e);
        if (h.fnref && typeof r === 'function') { if (r.arity === 0) r(); else r(ev); }
      } catch (x) { console.error('[indsin] handler: ' + U.dec(String(x.message)) + (x.line ? ' (line ' + x.line + ')' : '')); }
      finally { kick(); }
    }];
  };
  const bindings = compiled.st.bindings.map(b => toB(b, genv));
  const handlers = compiled.st.handlers.map(h => toH(h, genv));

  let style = document.getElementById('indsin-base-css');
  if (!style) { style = document.createElement('style'); style.id = 'indsin-base-css'; document.head.appendChild(style); }
  style.textContent = INDSIN_BASE_CSS + NASIJ_WIDGETS_CSS + compiled.css;
  target.innerHTML = '<div class="in-screen" id="indsin-root">\n' + U.dec(compiled.html) + '</div>';
  IN.widgets.init(target);                  // عناصر Nasij تُهيَّأ قبل boot كي يجد الربط الثنائي صنف in-w
  IN.boot(S, bindings, handlers);
  const app = {
    S, IN, interp, compiled, diags: compiled.diags, kick, target, dom: null,
    destroy() { if (app.dom) app.dom.detach(); target.innerHTML = ''; },
    /** يترجم شجرة وسوم/ui() ويدرجها داخل parent قبل ref ثم يفعّل ربطها ومعالجاتها (يستعمله append/prepend في DOM لـ Rin) */
    mountFragment(roots, parent, ref) {
      const c = compileIndsin('', interp, { roots, warps: compiled.warps, containers: compiled.st.containers, fragment: true, exists: id => !!document.getElementById(id) });
      const t = document.createElement('template'); t.innerHTML = U.dec(c.html);
      const nodes = Array.from(t.content.children);
      for (const n of nodes) parent.insertBefore(n, ref || null);
      IN.widgets.init(parent);
      IN.extend(c.st.bindings.map(b => toB(b, genv)), c.st.handlers.map(h => toH(h, genv)), parent);
      return nodes;
    },
    /** يحذف عنصراً وكل ما تحته ويفكّ ربطه */
    unmount(el) { IN.retract([el].concat(Array.from(el.querySelectorAll('[id]'))).map(e => e.id)); if (el.parentNode) el.parentNode.removeChild(el); },
  };
  return app;
}
