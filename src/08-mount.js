// ============================================================================
//  RinWeb — 08 تركيب تطبيق indsin في عنصر DOM (يربط المترجم بوقت التشغيل الرسمي)
// ============================================================================
let _INRT = null;
function loadIndsinRuntime() { return new Function('"use strict";\n' + INDSIN_RUNTIME_JS + '\nreturn IN;')(); }

const STORAGE_CFG = new Set(['store', 'storeKey', 'version', 'ttl', 'sync']);
const API_CFG = new Set(['baseUrl', 'path', 'method', 'headers', 'token', 'timeout', 'retry', 'backoff', 'cache', 'every', 'autoload', 'debounce', 'persist', 'pauseHidden', 'query', 'pick', 'body', 'credentials', 'mock', 'append', 'dedupe', 'maxItems', 'stream', 'streamMode']);

async function mountIndsin(source, target, opts) {
  opts = opts || {};
  if (typeof document === 'undefined') throw new Error('mountIndsin requires a DOM');
  const interp = new Interpreter({ out: opts.out || ((s) => console.log(U.dec(s).replace(/\n$/, ''))) });
  const compiled = compileIndsin(source, interp);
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

  // مكتبات @import داخل <Rin> (piano…) ثم تشغيل الشيفرة
  if (compiled.rin.trim()) {
    await resolveImports(U.dec(compiled.rin), opts.file || '', opts.fetcher || defaultFetcher);
    interp.run(preprocess(compiled.rin), opts.file || 'indsin');
  }

  return bootIndsin(compiled, interp, target, IN, S, kick);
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
  style.textContent = INDSIN_BASE_CSS + compiled.css;
  target.innerHTML = '<div class="in-screen" id="indsin-root">\n' + U.dec(compiled.html) + '</div>';
  IN.boot(S, bindings, handlers);
  return { S, IN, interp, compiled, diags: compiled.diags, kick, destroy() { target.innerHTML = ''; } };
}
