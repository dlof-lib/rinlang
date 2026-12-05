// يشغّل اختبارات .rin التي لها .expected من مستودعي rinlang وpiano ويقارن المخرجات
const Rin = require('../dist/rin-web.js'); const fs = require('fs'), path = require('path');
const bundle = fs.readFileSync((process.env.PIANO_ROOT || require('path').join(__dirname,'../../../../piano-1_1_0')) + '/web/piano/piano.bundle.rin', 'utf8'); Rin.R.libs.piano = Rin.U.enc(bundle);
const dirs = process.argv.slice(2); let pass = 0, fail = 0, skip = 0; const bad = [];
function walk(d) { return fs.readdirSync(d, { withFileTypes: true }).flatMap(e => e.isDirectory() ? walk(path.join(d, e.name)) : [path.join(d, e.name)]); }
for (const d of dirs) for (const f of walk(d).sort()) {
  if (!f.endsWith('.rin')) continue; const exp = f.replace(/\.rin$/, '.expected'); if (!fs.existsSync(exp)) continue;
  const src = fs.readFileSync(f, 'utf8');
  if (/^\s*@(container|Container|Containers|sticker)|<Rin>|<Column/m.test(src)) { skip++; continue; }
  Rin.R.fs.clear(); const rt = Rin.runSource(src, { file: f });
  let got = rt.output(); if (rt.error) got += 'ERR ' + rt.error.message;
  const want = fs.readFileSync(exp, 'utf8').split('\n').filter(l => !/piano\.og\.rin/.test(l)).join('\n');
  if (got.trim() === want.trim()) pass++; else { fail++; bad.push(f); }
}
console.log('pass', pass, 'fail', fail, 'skipped', skip); console.log(bad.slice(0, 60).join('\n'));
