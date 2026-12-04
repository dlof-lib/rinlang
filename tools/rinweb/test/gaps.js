// يصنّف أسباب فشل اختبارات rinlang على محرك JS لمعرفة الفجوات الأكثر تكراراً
const Rin = require('../dist/rin-web.js'); const fs = require('fs'), path = require('path');
function walk(d) { return fs.readdirSync(d, { withFileTypes: true }).flatMap(e => e.isDirectory() ? walk(path.join(d, e.name)) : [path.join(d, e.name)]); }
const root = process.argv[2]; const reasons = {}; let n = 0, ok = 0;
for (const f of walk(root)) {
  if (!f.endsWith('.rin') || !fs.existsSync(f.replace(/\.rin$/, '.expected'))) continue; n++;
  Rin.R.fs.clear(); const rt = Rin.runSource(fs.readFileSync(f, 'utf8'), { file: f });
  const want = fs.readFileSync(f.replace(/\.rin$/, '.expected'), 'utf8').trim();
  if (!rt.error && rt.output().trim() === want) { ok++; continue; }
  const key = rt.error ? rt.error.message.replace(/`[^`]*`/g, m => m.length < 30 ? m : '`…`').slice(0, 70) : 'output differs';
  reasons[key] = (reasons[key] || 0) + 1;
}
console.log('tests', n, 'pass', ok);
console.log(Object.entries(reasons).sort((a, b) => b[1] - a[1]).slice(0, 45).map(([k, v]) => v + '  ' + k).join('\n'));
