const Rin = require('../dist/rin-web.js'); const fs = require('fs');
Rin.R.libs.piano = Rin.U.enc(fs.readFileSync((process.env.PIANO_ROOT || require('path').join(__dirname,'../../../../piano-1_1_0')) + '/web/piano/piano.bundle.rin', 'utf8'));
const f = process.argv[2]; const code = fs.readFileSync(f, 'utf8');
(async () => {
await Rin.resolveImports(code, f, async (p) => fs.existsSync(p) ? fs.readFileSync(p, 'utf8') : null);
const rt = Rin.runSource(code, { file: f });
const got = rt.output() + (rt.error ? 'ERR ' + rt.error.message + ' @' + rt.error.line + '\n' : '');
const exp = f.replace(/\.rin$/, '.expected');
if (fs.existsSync(exp)) { let want = fs.readFileSync(exp, 'utf8'); want = want.split('\n').filter(l => !/@import/.test(l) || !/piano\.og\.rin/.test(l)).join('\n'); const a = got.split('\n'), b = want.split('\n');
  for (let i = 0; i < Math.max(a.length, b.length); i++) if (a[i] !== b[i]) { console.log('first diff line', i + 1, '\n got :', JSON.stringify(a[i]), '\n want:', JSON.stringify(b[i])); break; } }
else console.log(got.slice(0, 1500));
})();
