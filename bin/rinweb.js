#!/usr/bin/env node
// rinweb run file.rin|.pia  |  rinweb compile file.rin [-o out.js]  |  rinweb bundle file.(rin|indsin|pia) [-o page.html]
const fs = require('fs'), path = require('path');
const Rin = require('../dist/rin-web.js');
const [cmd, file, ...rest] = process.argv.slice(2);
const oi = rest.indexOf('-o'), outFile = oi >= 0 ? rest[oi + 1] : null;
const usage = () => { console.error('usage: rinweb run <file> | compile <file> [-o out.js] | bundle <file> [-o page.html]'); process.exit(64); };
if (!cmd || !file) usage();
const src = fs.readFileSync(file, 'utf8');
const lib = path.join(__dirname, '..', 'dist', 'piano.bundle.rin');
if (fs.existsSync(lib)) Rin.registerLib('piano', fs.readFileSync(lib, 'utf8'));
(async () => {
  const fetcher = async (p) => { const c = path.resolve(p); return fs.existsSync(c) ? fs.readFileSync(c, 'utf8') : null; };
  if (cmd === 'run') {
    await Rin.resolveImports(src, file, fetcher);
    const rt = Rin.runSource(src, { file, out: (s) => process.stdout.write(Rin.U.dec(s)) });
    if (rt.error) { console.error('error ' + rt.error.message + ' (line ' + rt.error.line + ')'); process.exit(1); }
  } else if (cmd === 'compile') {
    const js = '// مُصرَّف من ' + path.basename(file) + ' بواسطة RinWeb ' + Rin.version + '\n// يُنفَّذ:  new Function("G","$","$R", code)(rt.G, rt.$, Rin.R)  مع  rt = new Rin.CompiledRuntime()\n' + Rin.compileToJS(src, file) + '\n';
    if (outFile) fs.writeFileSync(outFile, js); else process.stdout.write(js);
  } else if (cmd === 'bundle') {
    const ext = path.extname(file), type = (ext === '.indsin' || ext === '.nasij' || ext === '.nsj') ? 'text/nasij' : (ext === '.pia' ? 'text/piano' : (/<Column|<Row|<Rin>|<Card/.test(src) ? 'text/indsin' : 'text/rin'));
    const dist = path.join(__dirname, '..', 'dist'); const rinJs = fs.readFileSync(path.join(dist, 'rin-web.js'), 'utf8'), pianoJs = fs.existsSync(path.join(dist, 'rin-piano.js')) ? fs.readFileSync(path.join(dist, 'rin-piano.js'), 'utf8') : '';
    const html = '<!doctype html>\n<html lang="ar" dir="rtl">\n<head>\n<meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">\n<title>' + path.basename(file) + '</title>\n<script>' + rinJs.replace(/<\/script/g, '<\\/script') + '</script>\n<script>' + pianoJs.replace(/<\/script/g, '<\\/script') + '</script>\n</head>\n<body>\n<div id="app"></div>\n<script type="' + type + '" data-target="#app">\n' + src.replace(/<\/script/g, '<\\/script') + '\n</script>\n</body>\n</html>\n';
    fs.writeFileSync(outFile || file.replace(/\.[^.]+$/, '') + '.html', html);
  } else usage();
})().catch(e => { console.error(e.message || e); process.exit(1); });
