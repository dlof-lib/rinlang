// المفسّر مقابل المصرِّف: ناتج متطابق على ملفات الاختبار + أمثلة piano (مقابل SVG المرجعي أيضاً)
const Rin = require('../dist/rin-web.js'); const fs = require('fs'), path = require('path');
const ROOT = process.env.PIANO_ROOT || require('path').join(__dirname,'../../../../piano-1_1_0');
const bundle = fs.readFileSync(ROOT + '/web/piano/piano.bundle.rin', 'utf8'); Rin.R.libs.piano = Rin.U.enc(bundle);
function viaInterp(src) { Rin.R.fs.clear(); const w = {}; Rin.R.onWrite = (p, d) => { w[p] = d; }; const t0 = Date.now(); const rt = Rin.runSource(src, {}); return { out: rt.output() + (rt.error ? 'ERR ' + rt.error.message : ''), w, ms: Date.now() - t0 }; }
function viaComp(src) {
  Rin.R.fs.clear(); const w = {}; Rin.R.onWrite = (p, d) => { w[p] = d; };
  const rt = new Rin.CompiledRuntime(); const t0 = Date.now(); let err = '';
  try { rt.run(src, 'x'); } catch (e) { if (e instanceof Rin.RinError) err = 'ERR ' + e.message; else throw e; }
  return { out: rt.output() + err, w, ms: Date.now() - t0 };
}
let ok = 0, bad = 0;
const files = [...fs.readdirSync(ROOT + '/examples/piano').filter(f => /\.(rin|pia)$/.test(f) && !/^(12_|15_|17_|app_|piano_|13_|03_d)/.test(f)).map(f => ROOT + '/examples/piano/' + f), '/tmp/p1.rin'];
for (const f of files) {
  const src = fs.readFileSync(f, 'utf8'); if (/<Column|<Rin>/.test(src)) continue;
  const a = viaInterp(src), b = viaComp(src);
  let same = a.out === b.out; for (const k of Object.keys(a.w)) if (a.w[k] !== b.w[k]) same = false;
  let golden = '';
  for (const k of Object.keys(b.w)) { const g = path.join(ROOT, k); if (fs.existsSync(g) && fs.readFileSync(g, 'latin1') !== b.w[k]) { golden = ' (!= golden ' + k + ')'; same = false; } }
  console.log((same ? 'SAME ' : 'DIFF ') + path.basename(f) + '  interp ' + a.ms + 'ms  compiled ' + b.ms + 'ms' + golden);
  same ? ok++ : bad++;
  if (!same && a.out !== b.out) { const x = a.out.split('\n'), y = b.out.split('\n'); for (let i = 0; i < x.length; i++) if (x[i] !== y[i]) { console.log('  interp:', x[i].slice(0, 100), '\n  compiled:', (y[i] || '').slice(0, 100)); break; } }
}
console.log('same', ok, 'diff', bad);
