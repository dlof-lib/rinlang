# libforge 2 — محرّك إنشاء المكتبات (Rin + Bytecode)

محرّك مكتوب بلغة Rin (`lib/libforge.og.rin`) فوق مترجم/آلة `lib/rinbc.og.rin`. يحوّل مصادر Rin إلى **حزمة مكتبة Bytecode** (`RLIB1`) قابلة للحفظ والتحقق والتنفيذ والاختبار.

```rin
@import "lib/rinbc.og.rin";
@import "lib/libforge.og.rin";

let r = lf_build({"name": "mathkit", "version": "1.0.0",
                  "sources": [{"path": "m.rin", "source": "fun add(a, b) { return a + b; }"}]}, nil);
print lf_reportText(r);
let lib = lf_open(r["pkg"], nil);
print lf_call(lib, "add", [2, 3]);            // 5 — على آلة Bytecode
writeFile("mathkit.rlib", lf_pack(r["pkg"]));
```

## خط الأنابيب

`مصدر` ← rinbc (lex · parse · compile) ← `bc_verify` ← حزمة `{manifest, module, sources}` ← `lf_pack` (SHA-256) ← `lf_unpack` (بصمة + تحقق بنيوي) ← `lf_open`/`lf_test` على الآلة.

الصيغة: `RLIB1\n<sha256 للجسم>\n<json>` — حتمية: نفس المصدر والخيارات ⇒ نفس البايتات. أي تعديل بعد التغليف يُكشف عند `lf_unpack`.

## الواجهة

| الدالة | الوظيفة |
|---|---|
| `lf_build(spec, opts)` | يبني ويعيد `{ok, errors, warnings, unsupported, pkg}`. `spec`: `name, version, description?, license?, sources[{path,source}], deps?[{name,range}], exports?[]` · `opts`: `registry, optimize, embed, allowUnsupported` |
| `lf_pack / lf_unpack / lf_check` | تغليف · فكّ + تحقق · فحص بنية الحزمة |
| `lf_savePackage / lf_loadPackage` | حفظ/تحميل `.rlib` |
| `lf_open / lf_call / lf_use` | فتح الحزمة على الآلة · نداء دالة عامة · خريطة دوال Rin عادية (حتى 6 معاملات) |
| `lf_test(pkg, cases, opts)` | `cases = [{fn, args, expect}]` أو `{fn, args, throws: true}` |
| `lf_inspect / lf_disasm / lf_reportText` | تقارير نصية |
| `lf_registry / lf_install / lf_resolve / lf_list` | سجلّ إصدارات بنطاقات `*` · `1.2.3` · `>=1.2.3` · `^1.2.3` · `~1.2.3` |
| `lf_scaffold / lf_writePlan` | هيكل مشروع مكتبة جديد (خطة ملفات ثم كتابة) |
| `lf_loadProject / lf_buildProject` | قراءة `forge.json` + المصادر، بناء، تشغيل `tests/cases.json`، كتابة `dist/<name>-<ver>.rlib` |
| `lf_pp(src, defines, file)` · `lf_buildFile(path, opts)` | المعالج المسبق على جانب Rin · بناء ملف مكتبة واحد من `RIN___forge` |
| `lf_selfhost(path)` | يترجم `libforge.og.rin` نفسه إلى Bytecode |
| `lf_parseVer / lf_cmpVer / lf_satisfies / lf_validName / lf_pickVersion` | نواة المحرّك (تُترجَم إلى Bytecode وتُنفَّذ على الآلة وتطابق المضيف) |

## قواعد مهمة

- **الواجهة العامة**: كل دالة عليا لا يبدأ اسمها بـ `_` (أو القائمة `exports` إن حُدِّدت). `lf_call` يرفض الدوال الخاصة.
- **strict افتراضيًا**: أي دالة خارج نواة rinbc (`a.b`، إغلاقات، try/catch، حاويات، أصناف…) **تُفشِل البناء** بتشخيص `ملف:سطر: الدالة — السبب`. مع `allowUnsupported: true` تصير تحذيرًا وتُستبعد من الحزمة.
- **التبعيات** ربط على مستوى المصدر: تُضمَّن مصادر التبعية (المُحلَّلة من `registry`) في وحدة الترجمة، فتتطلب أن تُبنى بـ `embed` (الافتراضي). تعارض أسماء الدوال بين المكتبة وتبعياتها **خطأ بناء** (لا يُسمح بأن تحجب إحداهما الأخرى بصمت).
- **حدود التنفيذ**: `lf_open(pkg, {budget, maxDepth})` تمرَّر لآلة rinbc (افتراضي 5,000,000 تعليمة، عمق 256).

## مشروع مكتبة على القرص

```rin
let plan = lf_scaffold("demokit", {"version": "0.1.0"});
lf_writePlan("demokit", plan);        // forge.json · src/main.rin · tests/cases.json · build.rin · README.md
let res = lf_buildProject("demokit", nil);   // {build, tests, path}
```

`forge.json`: `{"name", "version", "description", "license", "sources": ["src/main.rin"], "deps": []}`. لا يُكتب `.rlib` إن فشل أي اختبار.

## المعالج المسبق (RinPP) والمكتبات

أي مصدر فيه `RIN___` (أو `opts.defines`) يمرّ على `lf_pp` قبل الترجمة إلى Bytecode؛ أرقام الأسطر محفوظة و`__TARGET__ == "bytecode"` افتراضيًا، فتكتب فروعًا للمضيف وللآلة في ملف واحد:

```rin
RIN___forge geo 2.1.0 "هندسة"          // الاسم والإصدار والوصف من الملف نفسه (spec لها الأولوية)
RIN___if __TARGET__ == "bytecode"
fun area(w, h) { return w * h; }
RIN___endif
```
`lf_buildFile("geo.rin", nil)` يبني هذا الملف وحده. المدعوم في `lf_pp`: `define` (بلا وسائط) · `undef` · `ifdef/ifndef/if/elif/else/endif` · `assert` · `forge` · `error` · `warning` · `pragma once`؛ وغيره (`include`، الحاويات، `repeat`، ماكروات بوسائط) يُبلَّغ كخطأ صريح — شغّل `rin -E file.rin` ثم مرّر الناتج. المصدر المضمَّن في الحزمة هو الناتج بعد المعالجة (فتُبنى التبعيات دون إعادة معالجة).

## النضج (v2): تبعيات بمساحات أسماء، قفل، SemVer، سجلّ، توقيع

ملف إضافي `lib/forgekit.og.rin` (يُستورَد بعد libforge) يضيف أدوات الإصدار والنشر:

```rin
@import "lib/rinbc.og.rin";
@import "lib/libforge.og.rin";
@import "lib/forgekit.og.rin";
```

### تبعيات بلا تعارض (`as`)
```rin
lf_build({"name": "app", "version": "1.0.0",
          "deps": [{"name": "mathkit", "range": "^1.0.0", "as": "mk"}],      // reexport: true لإبقاء واجهتها عامة
          "sources": [{"path": "a.rin", "source": "fun add(a, b) { return a * b; }\nfun f(x) { return add(x, 1) + mk__add(x, 1); }"}]},
         {"registry": reg, "lock": lockMap});
```
كل رموز المستوى الأعلى في التبعية (دوال ومتغيّرات عامة) تُعاد تسميتها إلى `alias__name` على مستوى المعرّفات (خارج النصوص والتعليقات)، فلا تتعارض مع مكتبتك. واجهة التبعية لا تدخل واجهتك العامة ما لم تُطلب (`reexport` أو `exports`)؛ وخاصّها (`_x`) يبقى خاصًّا. بلا `as` يبقى الربط المسطّح القديم (والتعارض خطأ). `alias` معرّف Rin بلا `__`.
الماسة (diamond): تبعيتان تشتركان في تبعية ثالثة تُضمَّن منها نسختان بأسماء مختلفة (تكرار شيفرة لا تعارض).

### القفل
كل تبعية تُسجَّل في `manifest.deps` ببصمتها (`sha256` = `lf_pkgSha`). `lf_lockOf(pkg)` يعيد خريطة `{اسم: بصمة}`، ومرّرها `opts.lock` لبناءات لاحقة: أي تغيّر في بايتات التبعية يُفشل البناء.

### SemVer وتوافق الواجهات
| الدالة | الوظيفة |
|---|---|
| `fk_apiDiff(old, new)` | `{added, removed, changed, level, breaking}`؛ `level`: `major` (حذف/تغيير arity) · `minor` (إضافة) · `patch` (تغيّر Bytecode فقط) · `none` |
| `fk_checkRelease(old, new)` | هل رقم الإصدار يحترم المستوى؟ (0.x: الكاسر يكفيه رفع minor) → `{ok, errors, required, diff}` |
| `fk_bump(ver, kind)` · `fk_minNext(ver, level)` | الإصدار التالي · أدنى إصدار مسموح |

### الفحص والتوثيق
* `fk_lint(sources, opts)`: `FL001` دالة خاصة غير مستعملة · `FL002` عامة بلا توثيق · `FL003` أكثر من 6 معاملات (حدّ `lf_use`) · `FL004` تحجب دالة مدمجة · `FL005` TODO/FIXME · `FL006` دالة طويلة · `FL007` `print` على المستوى الأعلى.
* `fk_docs(pkg)`: Markdown من تعليقات `///` قبل `fun`، مع `@param name وصف` · `@returns` · `@example`؛ يحتاج مصادر مضمَّنة (الافتراضي).

### سجلّ على القرص
`root/index.json` + `root/<name>/<ver>.rlib[.sig]`:
`fk_dirPublish(root, pkg, {signKey, keyId, semver})` · `fk_dirFetch(root, name, range, {verifyKey})` · `fk_dirYank(root, name, ver, true)` · `fk_dirList` · `fk_dirLoad(root, reg)`.
* **الثبات**: إعادة نشر إصدار ببصمة مختلفة مرفوضة؛ ببصمة مطابقة لا أثر.
* **SemVer عند النشر**: يقارن بأعلى إصدار أدنى غير مسحوب ويرفض الرقم الذي لا يتّسق مع تغيّر الواجهة.
* **سلامة مزدوجة**: بصمة الفهرس ثم بصمة جسم الحزمة؛ والمسحوب (yanked) لا يُحلَّل لكنه يبقى مخزّنًا.
* **التوقيع**: `fk_sign` = HMAC-SHA256 لبصمة الحزمة بمفتاح مشترك (≥ 8 أحرف)؛ `verifyKey` عند السحب يرفض غير الموقَّع أو المزوَّر.

### بناء المشاريع وCLI
`fk_buildProject(dir, {force, lint, docs})`: يقرأ `forge.json` (يقبل أيضًا `registry` · `defines` · `authors` · `keywords` · `homepage` · `repository`)، ويبني تزايديًا (`dist/.forgecache`: مفتاح = المواصفة + إصدار المحرّك + السجلّ، مع التحقق من بصمة الملف الناتج)، ويشغّل الاختبارات ثم الفحص والتوثيق.
`rin tools/forge.rin <أمر>`: `new build test lint docs publish fetch list yank info diff verify` (المنطق في `fk_run(args)` التي تعيد `{code, lines}` وهي قابلة للاختبار؛ يتطلب `slab.args()` في المفسّر).

## التحقق الذاتي

دوال نواة المحرّك مكتوبة بنواة rinbc عمدًا، فـ `lf_selfhost("lib/libforge.og.rin")` يترجمها إلى Bytecode (والباقي يُعلَّم `unsupported` بتشخيص)، ويختبر `tests/print/libforge.rin` أن `lf_cmpVer`/`lf_satisfies`/`lf_validName`/`lf_pickVersion` على الآلة تطابق نسخة المضيف.

الاختبار: `rin tests/print/libforge.rin` و`rin tests/print/forgekit.rin` ← ملفات `.expected`.
