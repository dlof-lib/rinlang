// نمط auto: النواة JS أولاً ثم الجسر الأصلي. يقيس نجاح اختبارات rinlang بالنمطين
const Rin = require('../dist/rin-web.js'); const fs = require('fs'), path = require('path'), http = require('http');
const root = process.argv[2], port = process.argv[3] || 8768;
function walk(d) { return fs.readdirSync(d, { withFileTypes: true }).flatMap(e => e.isDirectory() ? walk(path.join(d, e.name)) : [path.join(d, e.name)]); }
const post = (src) => new Promise((res, rej) => { const q = http.request({ port, method: 'POST', path: '/__rin/run', headers: { 'content-type': 'application/json' } }, r => { let b = ''; r.on('data', d => b += d); r.on('end', () => res(JSON.parse(b))); }); q.on('error', rej); q.end(JSON.stringify({ src })); });
(async () => {
  let n = 0, jsOk = 0, hyb = 0, viaNative = 0; const bad = [];
  for (const f of walk(root + '/tests').sort()) {
    if (!f.endsWith('.rin') || !fs.existsSync(f.replace(/\.rin$/, '.expected'))) continue; n++;
    const src = fs.readFileSync(f, 'utf8'); const want = fs.readFileSync(f.replace(/\.rin$/, '.expected'), 'utf8').trim();
    Rin.R.fs.clear(); const rt = Rin.runSource(src, { file: f });
    if (!rt.error && rt.output().trim() === want) { jsOk++; hyb++; continue; }
    const r = await post(src); const got = (r.stdout + (r.ok ? '' : r.stderr)).trim();
    if (got === want) { hyb++; viaNative++; } else bad.push(path.relative(root, f));
  }
  console.log('tests', n, '| JS core only:', jsOk, '| hybrid:', hyb, '(of which via native:', viaNative + ')');
  console.log('still failing (' + bad.length + '):', bad.slice(0, 12).join(', '));
})();
