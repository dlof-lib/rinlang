#!/usr/bin/env node
// خادم محلي: يقدّم ملفات المشروع + جسراً إلى مفسّر Rin الأصلي (C++)
//   node bin/rinweb-serve.js [--port 8080] [--rin /path/to/rin] [--root /path/to/rinlang-main] [--static dir]
// POST /__rin/run  {src, args?}  →  {ok, code, stdout, stderr, ms}
// ⚠ ينفّذ شيفرة تُرسَل إليه: للاستعمال المحلي فقط (يرتبط بـ 127.0.0.1).
const http = require('http'), fs = require('fs'), path = require('path'), os = require('os'), cp = require('child_process');
const arg = (k, d) => { const i = process.argv.indexOf('--' + k); return i >= 0 ? process.argv[i + 1] : d; };
const port = +arg('port', 8080), staticDir = path.resolve(arg('static', path.join(__dirname, '..')));
const root = arg('root', process.cwd());
const candidates = [arg('rin', null), process.env.RIN_BIN, path.join(root, 'rin-linux-x64', 'rin'), path.join(root, 'build', 'rin'), 'rin'].filter(Boolean);
const rinBin = candidates.find(c => c === 'rin' || fs.existsSync(c)) || 'rin';
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css', '.json': 'application/json', '.rin': 'text/plain; charset=utf-8', '.pia': 'text/plain; charset=utf-8', '.indsin': 'text/plain; charset=utf-8', '.png': 'image/png', '.svg': 'image/svg+xml' };

function runNative(src, args) {
  return new Promise((resolve) => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rinweb-')), file = path.join(dir, 'main.rin'); fs.writeFileSync(file, src);
    const t0 = Date.now();
    cp.execFile(rinBin, [file].concat(args || []), { cwd: root, timeout: 10000, maxBuffer: 8 << 20, encoding: 'utf8' }, (err, stdout, stderr) => {
      fs.rmSync(dir, { recursive: true, force: true });
      resolve({ ok: !err, code: err ? (err.code === undefined ? 1 : err.code) : 0, stdout, stderr, ms: Date.now() - t0, bin: rinBin });
    });
  });
}
http.createServer((req, res) => {
  const send = (c, t, b) => { res.writeHead(c, { 'Content-Type': t, 'Access-Control-Allow-Origin': '*' }); res.end(b); };
  if (req.method === 'OPTIONS') { res.writeHead(204, { 'Access-Control-Allow-Origin': '*', 'Access-Control-Allow-Headers': 'content-type' }); return res.end(); }
  if (req.method === 'POST' && req.url === '/__rin/run') {
    let body = ''; req.on('data', d => { body += d; if (body.length > 4e6) req.destroy(); });
    req.on('end', async () => { try { const j = JSON.parse(body); send(200, 'application/json', JSON.stringify(await runNative(String(j.src || ''), j.args))); } catch (e) { send(400, 'application/json', JSON.stringify({ ok: false, stderr: String(e) })); } });
    return;
  }
  if (req.url === '/__rin/info') return send(200, 'application/json', JSON.stringify({ bin: rinBin, root }));
  let p = decodeURIComponent(req.url.split('?')[0]); if (p.endsWith('/')) p += 'index.html';
  const f = path.join(staticDir, p); if (!f.startsWith(staticDir) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return send(404, 'text/plain', 'not found');
  send(200, TYPES[path.extname(f)] || 'application/octet-stream', fs.readFileSync(f));
}).listen(port, '127.0.0.1', () => console.log('RinWeb: http://127.0.0.1:' + port + '/demo/playground.html   (native: ' + rinBin + ')'));
