// يشغّل أمثلة piano بمحرك المتصفح ويقارن كل ملف يكتبه pn_save بالنسخة المرجعية في out/
const Rin = require('../dist/rin-web.js'); const fs = require('fs'), path = require('path');
const ROOT = process.env.PIANO_ROOT || require('path').join(__dirname,'../../../../piano-1_1_0');
const bundle = fs.readFileSync(path.join(ROOT, 'web/piano/piano.bundle.rin'), 'utf8');
Rin.R.libs.piano = Rin.U.enc(bundle);
const exDir = path.join(ROOT, 'examples/piano');
let pass = 0, fail = 0, skip = 0; const bad = [];
for (const f of fs.readdirSync(exDir).sort()) {
  if (!/\.(rin|pia)$/.test(f)) continue;
  const src = fs.readFileSync(path.join(exDir, f), 'utf8');
  if (/^\s*<(Column|Rin|warp)/m.test(src)) { skip++; continue; }      // ملفات indsin تُختبر في مرحلتها
  Rin.R.fs.clear(); const written = {};
  Rin.R.onWrite = (p, d) => { written[p] = d; };
  const t0 = Date.now(); const rt = Rin.runSource(src, { file: f });
  if (rt.error) { fail++; bad.push(f + ': ' + rt.error.message + ' @' + rt.error.line); continue; }
  let ok = true, n = 0;
  for (const p of Object.keys(written)) {
    const g = path.join(ROOT, p); if (!fs.existsSync(g)) continue;
    n++; const want = fs.readFileSync(g, 'latin1'), got = written[p];
    if (want !== got) { ok = false; bad.push(f + ': ' + p + ' differs (' + got.length + ' vs ' + want.length + ')'); }
  }
  if (ok) pass++; else fail++;
  console.log((ok ? 'PASS ' : 'FAIL ') + f + '  files=' + n + '  ' + (Date.now() - t0) + 'ms');
}
console.log('\npass', pass, 'fail', fail, 'skipped(indsin)', skip); if (bad.length) console.log(bad.join('\n'));
