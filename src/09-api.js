// ============================================================================
//  RinWeb — الواجهة العامة
// ============================================================================
function createRuntime(opts) {
  opts = opts || {};
  const buf = [];
  const interp = new Interpreter({ out: opts.out || ((s) => buf.push(s)), file: opts.file });
  return {
    interp, buffer: buf,
    get(n) { return interp.get(n); }, set(n, v) { interp.set(n, v); }, call(n, a) { return interp.call(n, a); },
    run(src, file) { return interp.run(preprocess(U.enc(src)), file); },
    output() { return U.dec(buf.join('')); },
  };
}
function runSource(src, opts) {
  const rt = createRuntime(opts);
  try { rt.run(src, opts && opts.file); }
  catch (e) { if (e instanceof RinError) { rt.error = e; } else throw e; }
  return rt;
}

// ---------------------------------------------------------------- محمِّل الاستيراد (غير متزامن)
// يجلب كل @import "مسار" متداخلاً قبل التشغيل (التشغيل نفسه متزامن). المكتبات المسمّاة (piano…) تأتي من R.libs/R.libLoaders.
const IMPORT_RE = /(?:^|[;\s}])@import\s+"([^"]+)"/g;
async function resolveImports(src, file, fetcher, seen) {
  seen = seen || new Set(); const dir = dirOf(file || '');
  const names = []; let m; IMPORT_RE.lastIndex = 0;
  const bare = src.replace(/\/\/[^\n]*/g, '');
  while ((m = IMPORT_RE.exec(bare))) names.push(U.enc(m[1]));
  for (const nm of names) {
    const mapKey = dir + '\0' + nm;
    if (R.importMap[mapKey]) continue;
    if (R.libs[nm] !== undefined && !/[\/.]/.test(nm)) continue;                // مكتبة مسجّلة (piano)
    if (!/[\/.]/.test(nm) && R.libLoaders[nm]) { R.libs[nm] = await R.libLoaders[nm](); continue; }
    const cands = [resolvePath(dir, U.dec(nm)), U.dec(nm)];
    let got = null, used = null;
    for (const c of cands) { if (R.libs[c] !== undefined) { got = R.libs[c]; used = c; break; } try { const t = await fetcher(c); if (t !== null && t !== undefined) { got = t; used = c; break; } } catch (_) {} }
    if (got === null) throw new RinError('E0035', 'import: cannot load `' + U.dec(nm) + '`', 0);
    R.importMap[mapKey] = used;
    if (R.libs[used] === undefined) { R.libs[used] = U.enc(got); if (!seen.has(used)) { seen.add(used); await resolveImports(got, used, fetcher, seen); } }
  }
}
