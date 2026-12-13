// ============================================================================
//  RinWeb — 10 المحرك داخل المتصفح: يجعل الصفحة تفهم rin / indsin / piano مباشرة
//    <script type="text/rin">…</script>        ينفّذ Rin       (data-out="#id" لعرض المخرجات، data-compile لاستخدام المصرِّف)
//    <script type="text/nasij">…</script>   (= text/indsin؛ Nasij/نسيج هو الاسم الجديد لـ indsin)
//    <script type="text/indsin">…</script>     يبني واجهة indsin تفاعلية (data-target="#id")
//    <script type="text/piano">…</script>      يرسم مشهد piano كـ SVG   (data-scene="Poster" data-target="#id")
//    <indsin-app src="app.indsin">             <piano-view src="art.pia" scene="Poster">
//  أضف  src="…"  لجلب الملف بدل النص الداخلي. المكتبة piano تُحمَّل تلقائياً عند @import "piano".
// ============================================================================
const Config = { pianoUrl: null, native: null };   // native: '/__rin/run' يفعّل الجسر والاحتياط التلقائي
const _hasDOM = typeof document !== 'undefined' && typeof window !== 'undefined';
const _selfDir = (() => { try { const s = document.currentScript && document.currentScript.src; return s ? s.slice(0, s.lastIndexOf('/') + 1) : ''; } catch (_) { return ''; } })();

async function defaultFetcher(p) {
  if (typeof fetch !== 'function') return null;
  const r = await fetch(p); return r.ok ? await r.text() : null;
}
function registerLib(name, src) { R.libs[name] = U.enc(src); }
R.libLoaders.piano = async () => {
  const url = Config.pianoUrl || (_selfDir + 'piano.bundle.rin');
  const t = await defaultFetcher(url);
  if (t === null) throw new RinError('E0035', 'cannot load piano library from ' + url + ' (set Rin.config.pianoUrl or load rin-piano.js)', 0);
  return U.enc(t);
};

/** يرسل المصدر إلى مفسّر Rin الأصلي عبر الجسر (bin/rinweb-serve.js) */
async function runNative(src, opts) {
  opts = opts || {}; const url = opts.url || Config.native || '/__rin/run';
  const r = await fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ src }) });
  const j = await r.json();
  return { ok: !!j.ok, code: j.code, stdout: j.stdout || '', stderr: j.stderr || '', ms: j.ms, engine: 'native' };
}

/** تشغيل Rin كاملاً. opts.engine: 'interp' (افتراضي) | 'compile' | 'native' | 'auto' (النواة أولاً ثم المفسّر الأصلي عند العجز) */
async function runRin(src, opts) {
  opts = opts || {};
  const engine = opts.engine || (opts.compile ? 'compile' : (Config.native ? 'auto' : 'interp'));
  const emit = (s) => { if (opts.out) opts.out(s); else if (typeof console !== 'undefined') console.log(U.dec(s).replace(/\n$/, '')); };
  if (engine === 'native') {
    const r = await runNative(src, opts); const txt = U.enc(r.stdout + (r.ok ? '' : r.stderr));
    if (txt) emit(txt); if (!r.ok) { const e = new RinError('', r.stderr.trim() || 'native interpreter failed', 0); e.native = true; throw e; }
    return { engine: 'native', text: () => r.stdout, native: r };
  }
  const buf = []; const out = (s) => { buf.push(s); };
  try {
    await resolveImports(src, opts.file || '', opts.fetcher || defaultFetcher);
    const rt = engine === 'compile' ? new CompiledRuntime({ out }) : createRuntime({ out, file: opts.file });
    if (opts.host) rt.ui = installUiHost(rt, opts.host);         // Rin فوق indsin: ui(), ui_mount()…
    rt.run(src, opts.file || '<rin>');
    rt.engine = engine === 'compile' ? 'compile' : 'interp'; rt.text = () => U.dec(buf.join(''));
    for (const s of buf) emit(s);
    return rt;
  } catch (e) {
    if (engine === 'auto' && e instanceof RinError) {           // النواة عجزت ⇒ جرّب المفسّر الأصلي (الحكم النهائي لديه)
      const r = await runNative(src, opts); const txt = U.enc(r.stdout + (r.ok ? '' : r.stderr));
      if (txt) emit(txt);
      if (!r.ok) { const ne = new RinError('', r.stderr.trim() || 'native interpreter failed', 0); ne.native = true; ne.jsError = e; throw ne; }
      return { engine: 'native', fallback: e, text: () => r.stdout, native: r };
    }
    for (const s of buf) emit(s);                                // أظهر ما طُبع قبل الخطأ
    throw e;
  }
}

/** يشغّل مصدر piano (.pia/.rin) ويُرجع {svg, name} لمشهد محدد أو آخر كتلة piano.Name */
async function renderPiano(src, opts) {
  opts = opts || {};
  const withImport = /@import\s+"piano"/.test(src) ? src : '@import "piano";\n' + src;
  const written = []; const prev = R.onWrite; R.onWrite = (p, d) => { written.push([p, d]); };
  let rt;
  try { rt = await runRin(withImport, { file: opts.file, out: opts.out || (() => {}), engine: opts.compile ? 'compile' : 'interp' }); }
  finally { R.onWrite = prev; }
  let name = opts.scene;
  if (!name) { const all = [...src.replace(/\/\/[^\n]*/g, '').matchAll(/piano\.([A-Za-z_][A-Za-z0-9_]*)/g)]; if (all.length) name = all[all.length - 1][1]; }
  const get = (n) => rt.get(n);
  let svg = null;
  if (name && get(name) !== undefined && get(name) !== null) svg = rt.call('pn_svg', [get(name)]);
  else { const w = written.filter(x => /\.svg$/i.test(x[0])).pop(); if (w) svg = w[1]; }
  if (svg === null) throw new RinError('E0035', 'piano: no scene found (use piano.Name { … } or the scene option)', 0);
  return { svg: U.dec(svg), name, runtime: rt, written };
}

// ---------------------------------------------------------------- الربط التلقائي بالصفحة
async function _text(el) {
  const src = el.getAttribute('src');
  if (!src) return { text: el.textContent, file: '' };
  const t = await defaultFetcher(src); if (t === null) throw new Error('cannot load ' + src);
  return { text: t, file: src };
}
function _target(el, tag) {
  const sel = el.getAttribute('data-target'); let t = sel ? document.querySelector(sel) : null;
  if (!t) { t = document.createElement(tag || 'div'); el.parentNode.insertBefore(t, el.nextSibling); }
  return t;
}
function _showError(host, e, what) {
  console.error('[rin-web] ' + what + ':', e);
  if (host && host.nodeType === 1) { const d = document.createElement('pre'); d.style.cssText = 'color:#b00020;background:#fdecea;padding:8px;border-radius:6px;white-space:pre-wrap;font:13px monospace;direction:ltr;text-align:left';
    d.textContent = what + ': ' + (e && e.message ? U.dec(String(e.message)) : String(e)) + (e && e.line ? ' (line ' + e.line + ')' : ''); host.appendChild(d); }
}
async function _handleScript(el) {
  const type = (el.getAttribute('type') || '').toLowerCase();
  try {
    if (type === 'text/rin') {
      const { text, file } = await _text(el); const sel = el.getAttribute('data-out'); const o = sel ? document.querySelector(sel) : null;
      const host = { target: () => _target(el) };
      await runRin(text, { file, host, compile: el.hasAttribute('data-compile'), out: (s) => { if (o) o.textContent += U.dec(s); else console.log(U.dec(s).replace(/\n$/, '')); } });
    } else if (type === 'text/indsin' || type === 'text/nasij') {
      const { text, file } = await _text(el); const t = _target(el);
      try { await mountIndsin(text, t, { file }); } catch (e) { _showError(t, e, 'indsin'); }
    } else if (type === 'text/piano') {
      const { text, file } = await _text(el); const t = _target(el);
      try { const r = await renderPiano(text, { file, scene: el.getAttribute('data-scene') || undefined }); t.innerHTML = r.svg; } catch (e) { _showError(t, e, 'piano'); }
    }
  } catch (e) { _showError(el.parentNode, e, 'rin-web'); }
}
async function autoload() {
  const list = Array.from(document.querySelectorAll('script[type="text/rin"],script[type="text/indsin"],script[type="text/nasij"],script[type="text/piano"]'));
  for (const el of list) await _handleScript(el);          // بالترتيب (تعتمد النصوص على بعضها)
}
if (_hasDOM && typeof customElements !== 'undefined') {
  class IndsinApp extends HTMLElement {
    async connectedCallback() {
      try { const src = this.getAttribute('src'); const text = src ? await defaultFetcher(src) : this.textContent; if (text === null) throw new Error('cannot load ' + src);
        this.app = await mountIndsin(text, this, { file: src || '' }); } catch (e) { _showError(this, e, 'indsin-app'); }
    }
  }
  class PianoView extends HTMLElement {
    async connectedCallback() {
      try { const src = this.getAttribute('src'); const text = src ? await defaultFetcher(src) : this.textContent; if (text === null) throw new Error('cannot load ' + src);
        const r = await renderPiano(text, { file: src || '', scene: this.getAttribute('scene') || undefined }); this.innerHTML = r.svg; } catch (e) { _showError(this, e, 'piano-view'); }
    }
  }
  if (!customElements.get('indsin-app')) customElements.define('indsin-app', IndsinApp);
  class NasijApp extends IndsinApp {}                                  // <nasij-app src="app.nasij"> — الاسم الجديد لـ indsin-app
  customElements.define('nasij-app', NasijApp);
  if (!customElements.get('piano-view')) customElements.define('piano-view', PianoView);
}
if (_hasDOM && window.RIN_AUTOLOAD !== false) {
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', () => { autoload(); }); else autoload();
}
