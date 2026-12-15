// يجمّع src/*.js (بالترتيب) في ملف واحد UMD بلا اعتماديات: dist/rin-web.js
const fs = require('fs'), path = require('path');
const dir = path.join(__dirname, 'src');
// أصول indsin الرسمية (CSS + وقت التشغيل) تُضمَّن كنصوص في الحزمة
const assets = path.join(__dirname, 'assets');
fs.writeFileSync(path.join(dir, '00-assets.js'),
  'const INDSIN_RUNTIME_JS = ' + JSON.stringify(fs.readFileSync(path.join(assets, 'indsin-runtime.js'), 'utf8')) + ';\n' +
  'const INDSIN_FX_JS = ' + JSON.stringify(fs.readFileSync(path.join(assets, 'indsin-fx.js'), 'utf8')) + ';\n' +
  'const INDSIN_BASE_CSS = ' + JSON.stringify(fs.readFileSync(path.join(assets, 'indsin-base.css'), 'utf8')) + ';\n' +
  'const NASIJ_WIDGETS_JS = ' + JSON.stringify(fs.readFileSync(path.join(assets, 'nasij-widgets.js'), 'utf8')) + ';\n' +
  'const NASIJ_WIDGETS_CSS = ' + JSON.stringify(fs.readFileSync(path.join(assets, 'nasij-widgets.css'), 'utf8')) + ';\n');
const files = fs.readdirSync(dir).filter(f => /^\d+.*\.js$/.test(f)).sort();
let body = files.map(f => '/* ===== ' + f + ' ===== */\n' + fs.readFileSync(path.join(dir, f), 'utf8')).join('\n');
const version = JSON.parse(fs.readFileSync(path.join(__dirname, 'package.json'), 'utf8')).version;
const out = `/*! RinWeb ${version} — محرك Rin/indsin/piano للمتصفح (مترجم + معالج + مفسّر + محرك). بلا اعتماديات. */
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.Rin = factory();
})(typeof self !== 'undefined' ? self : this, function () {
'use strict';
${body}
return { version: ${JSON.stringify(version)}, lex, parse, preprocess, Parser, Interpreter, Env, RinError, RMap, R, U, B,
  createRuntime, runSource, show, strv, numStr, equals, truthy, rtype, mkMap, toJSONv, fromJSONv,
  ${fs.existsSync(path.join(dir, '_exports.txt')) ? fs.readFileSync(path.join(dir, '_exports.txt'), 'utf8') : ''}
};
});
`;
fs.mkdirSync(path.join(__dirname, 'dist'), { recursive: true });
fs.writeFileSync(path.join(__dirname, 'dist', 'rin-web.js'), out);
console.log('built dist/rin-web.js', (out.length / 1024).toFixed(1) + ' KB');

// حزمة مكتبة piano كسكربت مستقل (يسجّل نفسه في Rin)
const pb = process.env.PIANO_BUNDLE || path.join(__dirname, 'vendor', 'piano.bundle.rin');
if (fs.existsSync(pb)) {
  const b = fs.readFileSync(pb, 'utf8');
  fs.writeFileSync(path.join(__dirname, 'dist', 'rin-piano.js'), '/*! rin-piano — مكتبة piano لمحرك RinWeb */\n(function(){var s=' + JSON.stringify(b).replace(/\u2028/g, '\\u2028').replace(/\u2029/g, '\\u2029') + ";if(typeof Rin!=='undefined')Rin.registerLib('piano',s);else if(typeof module==='object')module.exports=s;})();\n");
  fs.copyFileSync(pb, path.join(__dirname, 'dist', 'piano.bundle.rin'));
  console.log('built dist/rin-piano.js');
}
