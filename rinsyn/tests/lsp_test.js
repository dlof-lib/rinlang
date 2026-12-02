// node tests/lsp_test.js  — يشغّل rinsyn-lsp ويتحقق من البروتوكول (initialize/open/change/semanticTokens/symbols/folding/diagnostics)
const { spawn } = require('child_process'); const path = require('path'); const assert = require('assert');
const p = spawn(path.join(__dirname, '../build/rinsyn-lsp')); let buf = Buffer.alloc(0); const waiters = [], Q = [];
p.stdout.on('data', d => { buf = Buffer.concat([buf, d]); for (;;) { const i = buf.indexOf('\r\n\r\n'); if (i < 0) break; const n = +/Content-Length: (\d+)/.exec(buf.slice(0, i).toString())[1]; if (buf.length < i + 4 + n) break; Q.push(JSON.parse(buf.slice(i + 4, i + 4 + n).toString())); buf = buf.slice(i + 4 + n); } waiters.splice(0).forEach(w => w()); });
const send = o => { const s = JSON.stringify(o); p.stdin.write(`Content-Length: ${Buffer.byteLength(s)}\r\n\r\n${s}`); };
const next = pred => new Promise(res => { const t = () => { const i = Q.findIndex(pred); if (i >= 0) res(Q.splice(i, 1)[0]); else waiters.push(t); }; t(); });
(async () => {
  const to = setTimeout(() => { console.error('timeout'); process.exit(1); }, 10000);
  send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: {} });
  const init = await next(m => m.id === 1); assert(init.result.capabilities.semanticTokensProvider.legend.tokenTypes.includes('keyword'));
  const uri = 'file:///t.rin';
  send({ jsonrpc: '2.0', method: 'textDocument/didOpen', params: { textDocument: { uri, text: 'fun add(a, b) {\n  return "😀" + a;\n}\nlet s = "x' } } });
  let d = await next(m => m.method === 'textDocument/publishDiagnostics'); assert(d.params.diagnostics.some(x => x.code === 'RS0100'), 'unterminated string diag');
  send({ jsonrpc: '2.0', id: 2, method: 'textDocument/semanticTokens/full', params: { textDocument: { uri } } });
  const st = await next(m => m.id === 2); assert(st.result.data.length % 5 === 0 && st.result.data.length >= 5 * 5);
  send({ jsonrpc: '2.0', id: 3, method: 'textDocument/documentSymbol', params: { textDocument: { uri } } });
  const sy = await next(m => m.id === 3); assert(sy.result.some(s => s.name === 'add' && s.kind === 12), 'function symbol');
  // تعديل تزايدي بأعمدة UTF-16: بعد الإيموجي (وحدتان) نحذف  ' + a'
  send({ jsonrpc: '2.0', method: 'textDocument/didChange', params: { textDocument: { uri }, contentChanges: [{ range: { start: { line: 3, character: 8 }, end: { line: 3, character: 10 } }, text: '"ok";' }] } });
  d = await next(m => m.method === 'textDocument/publishDiagnostics'); assert(d.params.diagnostics.length === 0, 'fixed after edit: ' + JSON.stringify(d.params.diagnostics));
  send({ jsonrpc: '2.0', id: 4, method: 'textDocument/foldingRange', params: { textDocument: { uri } } });
  const fr = await next(m => m.id === 4); assert(fr.result.some(f => f.startLine === 0 && f.endLine >= 1), 'fold');
  send({ jsonrpc: '2.0', id: 5, method: 'nope', params: {} }); assert((await next(m => m.id === 5)).error.code === -32601);
  send({ jsonrpc: '2.0', id: 6, method: 'shutdown' }); await next(m => m.id === 6); send({ jsonrpc: '2.0', method: 'exit' });
  clearTimeout(to); console.log('LSP OK'); 
})().catch(e => { console.error(e); process.exit(1); });
