const Rin = require('../dist/rin-web.js'); const fs = require('fs');
const src = fs.readFileSync(process.argv[2], 'utf8');
const rt = Rin.runSource(src, { file: process.argv[2] });
process.stdout.write(rt.output());
if (rt.error) { console.log('ERR:', rt.error.message, 'line', rt.error.line); }
