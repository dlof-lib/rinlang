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
| `auto` (الافتراضي) | جيلي بجمع رئيسي **تزايدي** وضبط ذاتي: `promoteAge` من نسبة النجاة، ومعامل النموّ من امتلاء الكومة |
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

## نسخة C++

`cli/rin_gc/include/rin_gc.hpp` (header-only، C++17) بالأنماط نفسها، مع تجذير RAII (`Scope`/`Local`) ومُنهِيات `std::function` تُشغَّل تلقائيًا. التفاصيل في `cli/rin_gc/README.md`، والاختبار `make -C cli/rin_gc test`.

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

## 2.x — الإضافات

| الميزة | الدوال |
|---|---|
| نطاقات | `gc_enter(H)` · `gc_leave(H)` · `gc_leaveWith(H, h)` (يهرّب h) · `gc_depth(H)` — ما يُخصَّص داخل نطاق يُجذَّر تلقائيًا ويُحرَّر عند الخروج؛ الخيار `autoRoot:true` يفعل ذلك دائمًا |
| Ephemeron | `gc_ephemeron(H, key, value)` · `gc_ephKey` · `gc_ephValue` — القيمة تعيش بحياة المفتاح ولا تُبقيه حيًّا (دورة key↔value تُجمع). في `refcount` تُعدّ القيمة قويّة إلى أن يصفّرها الجمع بالتتبّع |
| حاويات مُدارة | `gc_box/gc_unbox/gc_setBox` · `gca_new/push/get/set/remove/pop/len/clear` · `gcm_new/set/get/has/del/len/keys` |
| تحليل | `gc_path(H,h)` (أقصر مسار جذر←h كحواف) · `gc_retained(H,h)` (ما يتحرّر لو زال h) · `gc_snapshot` / `gc_snapshotDiff` · `gc_topTags` · `gc_reportFull` |
| سياسة | `policy:"auto"`: بعد كل دورة كاملة، نجاة <30% → جيلي، >70% → تزايدي (`modeSwitches` في الإحصاءات) |
| إجهاد | `stress:true`: جمع قبل كل تخصيص (خطوة تزايدية صغيرة / شاب فكامل بالتناوب / كامل) لكشف أخطاء الجذور |
| فحص | `gc_fuzz(mode, steps, seed)` · `gc_fuzzWith(mode, steps, seed, opts)` → `{bad, checks, ...}`؛ `bad` يجب أن تكون 0 |
| وقت الفراغ | `gc_idle(H, budget)` |

`lib/gc_oop.rin`: `Heap` (+`scope(f)` · `ephemeron` · `snapshot` · `topTags` · `Heap.fuzz`) و`Obj` و`Weak`.
