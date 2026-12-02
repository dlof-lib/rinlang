# libforge + RinPP للمكتبات + RinStudio

- جديد: `lib/libforge.og.rin` (محرّك إنشاء المكتبات: build/pack/unpack/test/registry/scaffold/buildProject/selfhost) و`lib/rinbc.og.rin` (مترجم Bytecode + مدقّق + آلة، بـ Rin). انظر docs/libforge.md.
- libforge: معالج مسبق على جانب Rin (`lf_pp`) و`RIN___forge` و`lf_buildFile` و`opts.defines`.
- `rin_preproc.h`: توجيهات `RIN___repeat/endrepeat` (+rep/endrep) · `RIN___forge` · `RIN___assert` · ماكروات `__COUNTER__ __TARGET__ __INDEX__ __FORGE_*`، و`Result::forge`. الدلالات القديمة لم تتغيّر (10/10 اختبارات preproc مطابقة بايت-ببايت).
- RinStudio: قالب مشروع «مكتبة (Bytecode)» في معالج المشروع الجديد (Free)، ونصوصه بالعربية/الإنجليزية/الإسبانية.
- rinsyn: مواصفة التظليل تعرف التوجيهات والماكروات الجديدة (الجداول والـ TextMate مُولَّدة من جديد؛ 40/40 اختبار).
- اختبارات: tests/print/libforge · tests/verification/preproc_repeat · preproc_forge.

## libforge 2 (نضج المكتبات)
- libforge: تبعيات بمساحات أسماء (`deps[].as` → `alias__name` بإعادة تسمية معرّفات)، `reexport`، قفل بصمات (`manifest.deps[].sha256` · `lf_lockOf` · `opts.lock`)، `lf_rename` · `lf_pkgSha` · `lf_version`، وحقول manifest (builder · authors · keywords · homepage · repository).
- جديد `lib/forgekit.og.rin`: `fk_apiDiff/fk_checkRelease/fk_bump` (SemVer وتوافق الواجهات)، `fk_lint` (FL001–FL007)، `fk_docs` (Markdown من ///)، سجلّ على القرص (نشر ثابت + فرض SemVer + فهرس بصمات + yank)، توقيع HMAC-SHA256، `fk_buildProject` (بناء تزايدي)، `fk_run` (CLI) و`tools/forge.rin`.
- RinStudio: قالب «مكتبة» يستعمل forgekit (فحص + توثيق + .rlib).
- اختبارات: tests/print/forgekit (حتمي، يكتب تحت _fk_tmp/).
