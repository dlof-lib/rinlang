# gc — جامع نفايات بلغة Rin (+ Bytecode)

مكتبة `lib/gc.og.rin`: **كومة مُدارة** (managed heap) وجامع نفايات كامل، مكتوبان بنواة `rinbc` كلها؛ فتعمل نفسها على المضيف وعلى **آلة Bytecode** بنتائج متطابقة، وتُحزَّم كمكتبة `RLIB1` عبر `libforge` (`dist/gc-2.1.0.rlib`).

```rin
@import "lib/gc.og.rin";

let H = gc_new({"mode": "generational"});
let a = gc_allocRooted(H, "node", 2, 16, {"v": 1});   // تخصيص + دفع إلى مكدّس الجذور
let b = gc_alloc(H, "node", 2, 16, nil);
gc_set(H, a, 0, b);                                   // حاجز كتابة حسب النمط
gc_root(H, "main", a);
gc_collect(H);
print gc_report(H);
```

## النموذج

- **الكائن**: `tag` · `data` (قيمة حرّة لا يتتبّعها الجامع) · `refs` (خانات مقابض أو `nil`) · `size` (بايتات للمحاسبة).
- **المقبض**: رقم ≥ 1 ثابت طوال حياة الكائن (إلا مع `gc_relocate` التي تُرجع جدول تحويل).
- **الجذور**: `gc_root` (مسمّاة) · مكدّس الظل `gc_push/gc_pop` مع نطاقات `gc_mark/gc_release` · `gc_pin` (تثبيت بعدّاد).
- **العقد**: أي مقبض يحتفظ به المبرمج بين تخصيصين يجب أن يكون جذرًا أو على المكدّس أو مثبَّتًا (`gc_allocRooted` يفعل ذلك فورًا). سوء الاستعمال لا يرمي: يُسجَّل في `gc_lastError` ويعيد الدالة `false`/`nil`.

## الأنماط (`mode`)

| النمط | الآلية |
|---|---|
| `marksweep` | تعليم/مسح كامل (Tri-color، قائمة رمادية صريحة بلا تعاود) عند تجاوز `threshold` |
| `incremental` | دورة مقسّمة: `gc_step(H, budget)`؛ حاجز إدراج (Dijkstra)، تخصيص أسود أثناء التعليم، ومسح مرحلي |
| `generational` | شاب/قديم: `gc_minor` للجيل الشاب فقط، ترقية بعد `promoteAge` جمعات، **مجموعة استذكار** تُصان بحاجز الكتابة |
| `refcount` | عدّ مراجع **مؤجَّل** (قائمة أصفار `gc_rcFlush`) + جمع الدورات بالتتبّع عند `gc_collect` |

`gc_setMode(H, mode)` يبدّل النمط أثناء التشغيل. `gc_step` و`gc_finish` متاحان في أي نمط.

## الواجهة

| المجموعة | الدوال |
|---|---|
| إنشاء/ضبط | `gc_new(opts)` · `gc_tune(H, opts)` · `gc_setMode` — opts: `mode, auto, limit, threshold, growth, stepWork, youngLimit, promoteAge, zctLimit` |
| تخصيص | `gc_alloc(H, tag, nrefs, size, data)` ← مقبض أو `nil` عند نفاد `limit` · `gc_allocRooted` · `gc_resize` |
| جذور | `gc_root / gc_unroot / gc_getRoot` · `gc_push / gc_pop / gc_top / gc_mark / gc_release` · `gc_pin / gc_unpin` |
| حقول | `gc_get / gc_set / gc_append / gc_len / gc_refs / gc_data / gc_setData / gc_tag / gc_size / gc_isAlive / gc_gen` |
| ضعيف/مُنهِي | `gc_weak / gc_weakGet` · `gc_setFinalizer / gc_takeFinalized` |
| جمع | `gc_collect` · `gc_step` · `gc_finish` · `gc_minor` · `gc_rcFlush` · `gc_recount` |
| ضغط | `gc_shrink` (قصّ الذيل وإعادة بناء الحرّة) · `gc_relocate` (نقل منزلق بجدول تحويل `fwd`، المثبَّتة لا تتحرّك) · `gc_fwd(fwd, h)` |
| تشخيص | `gc_stats · gc_report · gc_dump · gc_verify · gc_reachable · gc_liveHandles · gc_count · gc_bytes` |
| اختبار ذاتي | `gc_selftest(mode, steps, seed)` ← `{bad, live, allocs, freed, collections, bytes}`؛ `bad` يجب أن تساوي 0 |

## قواعد مهمة

- **المراجع الضعيفة** لا تُبقي الهدف حيًّا وتُصفَّر قبل الإنهاء. **المُنهِي** يُبعَث الكائن مرة واحدة إلى طابور يُسلَّم عبر `gc_takeFinalized` (لا يمكن تخزين دوال داخل الكومة في نواة rinbc، فالإنهاء يُنفِّذه المستدعي).
- **التزايدي**: لا يجوز للمبرمج لمس كائن غير واصل من الجذور (يُحرَّر في المسح). الدورات المتزامنة مع التخصيص تُنتج «نفاية عائمة» تُجمع في الدورة التي تليها.
- **`gc_relocate`** تغيّر المقابض: حوّل كل مقبض تحتفظ به خارج الكومة بـ `gc_fwd`؛ الجذور والمكدّس والحقول تُحدَّث تلقائيًا.
- **`gc_verify`** يفحص: بنية الحرّة والمحاسبة، المراجع المعلَّقة، ألوان طور idle، مجموعة الاستذكار وقائمة الشباب، وعدّادات `rc` في النمط refcount (يتسامح مع ميت←ميت أثناء المسح التزايدي).
- أقصى زمن توقّف يُقاس بوحدات عمل (`maxPause`) في `gc_stats/gc_report` لمقارنة الأنماط.

## الحزمة الـ Bytecode

```
rin tools/gc_build.rin       # يبني dist/gc-2.1.0.rlib بعد اجتياز الاختبار الذاتي على الآلة
```

```rin
@import "lib/rinbc.og.rin";
@import "lib/libforge.og.rin";
let lib = lf_open(lf_loadPackage("dist/gc-2.1.0.rlib"), {"budget": 400000000});
let H = lf_call(lib, "gc_new", [{"mode": "incremental"}]);
```

الدوال الخاصة (`gc__*`) غير مُصدَّرة. الاختبارات: `rin tests/print/gc.rin` ← `gc.expected` (المضيف + اختبار عشوائي لكل نمط) و`rin tests/print/gc_vm.rin` ← `gc_vm.expected` (الحزمة على آلة Bytecode ومطابقتها بالمضيف).

## الإصدار 2.0 — جامع تلقائي قياسي

الواجهة 1.x محفوظة كما هي؛ كل ما يلي إضافة. الافتراضات الجديدة تجعل الجامع **تلقائيًا بالكامل**: `pace`, `adaptive`, `autoShrink` مفعّلة. (`gc_selftest` يثبّت الملف الكلاسيكي لتبقى الاختبارات القديمة صالحة.)

| الميزة | الواجهة | الوصف |
|---|---|---|
| نطاقات المقابض | `gc_enter / gc_leave / gc_leaveWith(H, h) / gc_depth` | كل تخصيص داخل نطاق يُجذَّر تلقائيًا ويُحرَّر عند الخروج؛ `gc_leaveWith` يهرّب النتيجة إلى النطاق الأب |
| إيقاع تلقائي | `pace · trigger · goal · maxAssist` | في النمط التزايدي يساعد كل تخصيص بقدر `ceil(المتبقي × حجم / المدى)` (أسلوب Go assist) حتى ينتهي الجمع قبل بلوغ الهدف |
| تكيّف | `adaptive · autoShrink · gc_idle(H, budget)` | عتبة النمو والشباب تتكيّف مع نسبة النجاة؛ الجمع أثناء الخمول؛ قصّ الذيل تلقائيًا |
| حدود | `limit · softLimit` | عند `softLimit` جمع طارئ كامل قبل الرفض عند `limit` |
| Ephemeron | `gc_ephemeron / gc_ephKey / gc_ephValue / gc_ephSet` | القيمة حيّة ما دام المفتاح حيًّا فقط (نقطة ثابتة لسلاسل الاعتماد)؛ تُصفَّر قبل بعث المُنهِيات؛ غير مدعومة في `refcount` |
| تحليل الكومة | `gc_histogram · gc_topTags · gc_snapshot / gc_snapshotDiff · gc_path(H, h) · gc_retained(H, h) · gc_reportFull` | من يُبقي هذا الكائن حيًّا، وكم يحرّر لو زال |
| حاويات مُدارة | `gc_box*` · `gca_*` (مصفوفة) · `gcm_*` (خريطة) | بُنى بيانات حيّة داخل الكومة نفسها |
| قياس | `gc_pauses` · `gc_overhead` · `gc_config` | توزيع فترات التوقّف (percentiles) ونسبة الكلفة |
| فحص تفاضلي | `gc_fuzz(mode, steps, seed)` | حمل عشوائي (تخصيص، نطاقات، ضعيف، ephemeron، مُنهِيات، تثبيت، تبديل نمط، نقل، خمول) يُقارَن عند كل نقطة بمرجع مستقل: الواصل من الجذور بنقطة ثابتة، تصفير الضعيف/ephemeron، بعث المُنهِيات |

### التحقق
- **اختبار الطفرات**: حُقنت أخطاء متعمّدة في الجامع (مثل: تجاهل ephemeron قديم في الجمع الصغير، فقدان النتيجة المهرَّبة من نطاق، عدم تصفير ephemeron قبل البعث) وتأكّد أن `gc_fuzz` يكشفها جميعًا.
- **تطابق المضيف/الآلة**: `gc_fuzz` أعطى نتائج متطابقة حرفيًا على المضيف وعلى آلة Bytecode (4 أنماط × 8 بذور).
- الاختبارات: `tests/print/gc2.rin` (حتمية: نطاقات، ephemeron، حاويات، تحليل، فحص عشوائي).

## libforge / rinbc — تحسينات
- `bc_exports / lf_use` يدعمان الآن حتى **8 معاملات** (كانت 6).
- `lf_apiDiff(old, new)` ← `{added, removed, changed}` لواجهتين عامتين.
- `lf_suggestBump(old, new)` ← `"major" | "minor" | "patch"` وفق SemVer.
- `lf_bench(pkg, fn, args, opts)` ← `{steps, result}`؛ يقيس بعدد التعليمات (حتمي).
- الاختبار: `tests/print/libforge2.rin`.

## الإصدار
حزمة **rinlib 1.0.0** (ملف `VERSION`، سجل التغييرات `CHANGELOG.md`). الإصدار يُبنى بـ `RIN=rin sh tools/release.sh` ويفشل إن فشل أي اختبار.

### 2.1 — جامع قياسي تلقائي بالكامل
- `policy: "auto"`: يختار النمط وحده؛ كل 64 تخصيصًا تُقاس نسبة الموت: ≥70% ← `generational`، كومة > 4× العتبة الدنيا ← `incremental`، غير ذلك ← `marksweep`؛ لا تبديل إلا بعد صوتين متتاليين. لا يختار `refcount` أبدًا. عدد التبديلات في `H["polSwitches"]`.
- `stress: true`: جمع كامل قبل كل تخصيص — وضع التطوير القياسي لكشف مقبض غير مجذَّر.
- `gc_fuzzWith(mode, steps, seed, opts)`: فحص عشوائي بخيارات إضافية (`gc_fuzz` اختصار بلا خيارات).

## واجهة Rin الكاملة — `lib/gc_oop.rin`
للمضيف (تستعمل الأصناف والدوال المجهولة)، فوق الجامع نفسه:

```rin
@import "lib/gc_oop.rin";
let heap = Heap({"threshold": 200});          // policy=auto افتراضيًا
let node = heap.scope(fun(hp) {                // نطاق: تجذير تلقائي + تهريب النتيجة
    let a = hp.alloc("node", 2, 16, "a");
    let b = hp.alloc("node", 2, 16, "b");
    a.set(0, b);
    return a;
});
heap.root("main", node);
heap.collect();
print node.get(0).data();                      // b
```
`Heap`: `alloc · root/unroot/getRoot · scope · collect · idle · mode · count · bytes · stats · report · verify · snapshot/diff · topTags · finalized · ephemeron · Heap.fuzz`.
`Obj`: `get/set · data/setData · tag · size · len · alive · pin/unpin · onFinalize · weak · path · retained`. `Weak.get()` تعيد `Obj` أو `nil`.
