# RinMIR Optimizations — مرجع تحسينات التمثيل الوسيط

حزمة **M1** الكاملة في `rin_mir_opt.cpp`. تُستدعى عبر:

```cpp
rin::mir::opt::runAll(unit);
// أو
rin::mir::dumpMirFromSource(src, name, /*optimize=*/true);
rin::mir::dumpMirFromSourceWithStats(src, name, true);
```

من RinStudio:

```kotlin
RinEngine.dumpMir(source, optimize = true)
```

---

## خط الأنابيب (الترتيب مهم)

```
1. foldConstants
2. algebraicSimplify
3. copyPropagation
4. foldConstants          (مرة ثانية بعد النشر)
5. algebraicSimplify
6. loadStoreForward
7. copyPropagation
8. foldConstants
9. simplifyJumps
10. removeDeadCode
11. removeDeadMoves
12. removeDeadCode        (تنظيف نهائي)
```

إعادة الطيّ بعد النشر ضرورية لأن `copyPropagation` يحوّل خانات إلى ثوابت فيظهر فرص طيّ جديدة.

---

## التمريرات بالتفصيل

### 1. `foldConstants`
يطوي عندما تكون المعاملات **ثوابت**:

| العملية | النتيجة |
|---------|---------|
| `add/sub/mul/div/mod` رقمي | ثابت رقمي (div/mod يتخطيان القسمة على 0) |
| `cmp.eq/ne/lt/le/gt/ge` | ثابت bool |
| `neg` | ثابت رقمي |
| `not` | ثابت bool |
| `and/or` على bool | ثابت أو اختزال لطرف واحد |
| `concat` لنصين ثابتين | نص مدمج |

### 2. `algebraicSimplify`
هويات جبرية آمنة:

- `x+0`, `0+x` → `x`
- `x-0` → `x` ؛ `x-x` → `0`
- `x*1`, `1*x` → `x` ؛ `x*0`, `0*x` → `0`
- `x/1` → `x`

### 3. `copyPropagation`
داخل **كل كتلة أساسية**:

- يتتبع `T ← move S` و `T ← const C`
- يعيد كتابة الاستخدامات اللاحقة
- أي تعريف جديد لـ `T` يبطل الربط

### 4. `loadStoreForward`
داخل الكتلة:

```
store %x, T0
…
load  T1, %x    →   move T1, T0
```

يُبطَل الجدول عند أي `call` / `native` / `exec.stmt` / عمليات حاوية (أثر جانبي محتمل على البيئة).

### 5. `simplifyJumps`
- `br` بشرط bool ثابت → `jmp` لفرع واحد
- حذف التعليمات بعد أول `jmp/br/ret` في الكتلة (كود غير قابل للوصول)، مع الإبقاء على `comment` للتشخيص

### 6. `removeDeadMoves`
- حذف `move T, T`
- حذف `nop`

### 7. `removeDeadCode`
- خانة `Temp` تُكتب ولا تُقرأ في الوحدة كلها
- والتعليمة **بلا أثر جانبي** → تُحذف
- لا تُحذف: `store`، `call`، `native`، `exec.stmt`، القفزات، الحاويات

### 8. `analyze` → `OptStats`
```
functions, blocks, instructions, temps,
consts, moves, jumps, sideEffects
```
يُعرض في `dumpMirFromSourceWithStats`.

---

## ما لا تفعله M1 (عن قصد)

| الموضوع | السبب |
|---------|--------|
| SSA / GVN عبر الكتل | يحتاج phi؛ مرحلة M3 |
| Inlining | يتداخل مع إغلاقات و`live` |
| إعادة ترتيب نداءات | آثار جانبية غير محلَّلة |
| strength reduction للحلقات | يحتاج استقراء حثي |
| تحسين متغيرات `live`/حاويات كـ load شفاف | نفس بوابة أمان RinFast |

---

## سلامة دلالية

1. أرقام الأسطر (`Instr.line`) لا تُمسَح عند الطيّ (التعليمة تتحول إلى `const` في مكانها).
2. القسمة على صفر **لا تُطوى** — تُترك لوقت التشغيل بنفس رسالة المفسّر.
3. الآثار الجانبية مُعرَّفة صراحة في `hasSideEffect`.
4. المعيار الذهبي لاحقاً: تخفيض MIR→VM ثم `tests/vm/run_diff.sh`.

---

## مثال مرجعي

المصدر:
```rin
let a = 2 + 3
let b = a * 1
if (true) {
  print b
}
```

بعد M1 (مبسّط):
```text
const T, 5
store %a, T
store %b, T
native "print" (T)
```

- `2+3` طُوي، `*1` أُزيل، `if(true)` أصبح مسار واحد، والفرع الميت اختفى بعد `simplifyJumps`+DCE.

---

## الملفات

| ملف | دور |
|-----|-----|
| `rin_mir.h` | بنى + إعلان `opt::*` + `OptStats` |
| `rin_mir_builder.cpp` | AST→MIR + dump + واجهة المصدر |
| `rin_mir_opt.cpp` | كل التمريرات + `runAll` |
| `rin_mir_jni.cpp` | RinStudio |
| `docs/mir.md` | التصميم العام |
| `docs/mir-opts.md` | هذا المرجع |
