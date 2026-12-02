// عميل VS Code مصغّر: يشغّل rinsyn-lsp عبر stdio. يتطلب: npm i vscode-languageclient  (داخل editors/vscode-rin)
const path = require('path'); const fs = require('fs'); const vscode = require('vscode');
const { LanguageClient, TransportKind } = require('vscode-languageclient/node');
let client;
function serverPath(ctx) {
  const cfg = vscode.workspace.getConfiguration('rin').get('server.path');
  if (cfg) return cfg;
  const exe = process.platform === 'win32' ? 'rinsyn-lsp.exe' : 'rinsyn-lsp';
  const local = path.join(ctx.extensionPath, 'server', exe);
  return fs.existsSync(local) ? local : exe;
}
exports.activate = ctx => {
  const command = serverPath(ctx);
  client = new LanguageClient('rin', 'Rin (RinSyn)', { command, transport: TransportKind.stdio }, { documentSelector: [{ language: 'rin' }] });
  client.start();
};
exports.deactivate = () => client && client.stop();
