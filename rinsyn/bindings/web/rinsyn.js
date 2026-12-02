// rinsyn.js — محمّل WASM بلا اعتماد على glue Emscripten (STANDALONE_WASM). يعمل في المتصفح وNode وWorkers.
//   const { RinSyn } = await import('./rinsyn.js'); const rs = await RinSyn.load('rinsyn.wasm');
//   const doc = rs.create(); doc.setText(src); doc.spans(); doc.symbols(); doc.diagnostics();
// الأعمدة UTF-16 (JS string index) افتراضياً.
const enc = new TextEncoder(), dec = new TextDecoder();
export class RinSyn {
  static async load(src) {
    let bytes = src;
    if (typeof src === 'string') {
      if (typeof process !== 'undefined' && process.versions?.node && !/^https?:/.test(src)) bytes = await (await import('node:fs/promises')).readFile(src);
      else bytes = await (await fetch(src)).arrayBuffer();
    }
    const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: new Proxy({}, { get: () => () => 0 }) });
    return new RinSyn(instance.exports);
  }
  constructor(x) { this.x = x; }
  get mem() { return this.x.memory.buffer; }
  str(p) { if (!p) return ''; const u = new Uint8Array(this.mem); let e = p; while (u[e]) e++; return dec.decode(u.subarray(p, e)); }
  put(s) { const b = enc.encode(s), p = this.x.malloc(b.length + 1); const u = new Uint8Array(this.mem); u.set(b, p); u[p + b.length] = 0; return [p, b.length]; }
  version() { return this.str(this.x.rinsyn_version()); }
  create(flags = 0) { return new RinSynDocument(this, this.x.rinsyn_create(flags)); }
  toHtml(src) { const [p, n] = this.put(src); const r = this.str(this.x.rinsyn_to_html(p, n)); this.x.free(p); return r; }
  kindName(k) { return this.str(this.x.rinsyn_kind_name(k)); }
}
export class RinSynDocument {
  constructor(rs, h) { this.rs = rs; this.h = h; }
  setText(s) { const [p, n] = this.rs.put(s); this.rs.x.rinsyn_set_text(this.h, p, n); this.rs.x.free(p); }
  /** أعمدة UTF-16 */
  applyEdit(sl, sc, el, ec, text) { const [p, n] = this.rs.put(text); this.rs.x.rinsyn_apply_edit(this.h, sl, sc, el, ec, p, n, 1); this.rs.x.free(p); }
  spans(first = 0, last = -1) {
    const x = this.rs.x, cp = x.malloc(4); const p = x.rinsyn_spans(this.h, first, last, 1, cp);
    const n = new Int32Array(this.rs.mem, cp, 1)[0]; const a = new Int32Array(this.rs.mem, p, n * 5), out = new Array(n);
    for (let i = 0; i < n; i++) out[i] = { line: a[i * 5], start: a[i * 5 + 1], end: a[i * 5 + 2], kind: a[i * 5 + 3], mods: a[i * 5 + 4] };
    x.free(cp); return out;
  }
  lspTokens() { const x = this.rs.x, cp = x.malloc(4); const p = x.rinsyn_lsp_tokens(this.h, cp); const n = new Int32Array(this.rs.mem, cp, 1)[0]; const r = Array.from(new Uint32Array(this.rs.mem, p, n)); x.free(cp); return r; }
  symbols() { return JSON.parse(this.rs.str(this.rs.x.rinsyn_symbols_json(this.h))); }
  diagnostics() { return JSON.parse(this.rs.str(this.rs.x.rinsyn_diagnostics_json(this.h))); }
  folds() { return JSON.parse(this.rs.str(this.rs.x.rinsyn_folds_json(this.h))); }
  free() { this.rs.x.rinsyn_destroy(this.h); this.h = 0; }
}
