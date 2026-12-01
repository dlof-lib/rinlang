# RinMIR — التمثيل الوسيط المتوسط (Mid-level IR)

طبقة تمثيل وسيط **جديدة** تقع بين شجرة النحو (AST) ومحركات التنفيذ الحالية:

```
المصدر (.rin)
    ↓ Lexer / Parser
AST
    ↓ rin_mir_builder   ← الطبقة الجديدة
RinMIR  (ثلاثي العناوين، شبه SSA، خطي)
    ├─→ خافض → بايتكود RinVM   (مكدّس)
    ├─→ خافض → بايتكود RinFast (سجلات)
    ├─→ خافض → C               (rinc)
    └─→ مُحسِّنات (طيّ ثوابت، حذف ميت، CSE خفيف)
```

## لماذا طبقة جديدة؟

| الطبقة الحالية | حدودها |
|---|---|
| AST | شجرية، صعبة التحسين العام، مرتبطة بتركيب المصدر |
| بايتكود RinVM | مكدّس، مُحسَّن للتنفيذ لا للتحليل |
| بايتكود RinFast | سجلي لكن محدود النطاق (ما يُسرَّع فقط) |
| C من rinc | متأخر جداً، صعب التحليل الدلالي لـ Rin |

**RinMIR** تمثيل خطي مستقل عن آلة الهدف، سهل المرور بتحسينات، ويُخفَّض لاحقاً لأي خلفية.

## التصميم

### القيم والمراجع
- كل نتيجة تعبير تُخصَّص **خانة مؤقتة** (`T0`, `T1`, …) أو **اسم مصدر** (`%x`).
- الشكل ثلاثي العناوين: `dst = op src1, src2`
- لا مكدّس ضمني — كل شيء صريح.

### أنواع خفيفة (اختيارية وقت البناء)
```
Nil | Bool | Num | Str | Any
```
تُستنتج عند الإمكان (literals، عمليات حسابية نقية) وتبقى `Any` لما يعتمد على وقت التشغيل (OOP، حاويات، نداءات عامة).

### الكتل الأساسية (Basic Blocks)
- كل كتلة قائمة تعليمات بلا قفزات داخلية.
- القفزات فقط في النهاية: `br cond, Lthen, Lelse` أو `jmp L` أو `ret`.
- الحلقات = كتل + قفزات خلفية (لا عقد AST متداخلة).

### التعليمات الأساسية
| الصنف | أمثلة |
|---|---|
| ثوابت | `T = const 42` · `T = const "hi"` · `T = nil` |
| نقل | `T = move %x` · `%x = move T` |
| حساب | `T = add A, B` · `sub/mul/div/mod` · `neg` |
| مقارنة | `T = cmp_eq A, B` · `lt/le/gt/ge/ne` |
| منطق | `T = and A, B` · `or` · `not` |
| نداء | `T = call name, args…` · `T = callval V, args…` |
| فهرسة | `T = index A, I` · `index_set A, I, V` |
| حقول | `T = get A, "field"` · `set A, "field", V` |
| تحكم | `br T, L1, L2` · `jmp L` · `ret T` · `ret` |
| خاص Rin | `T = invoke_native "print", args` · `exec_stmt ref` (تفويض للعبارات التصريحية) |

### الدوال
كل `fun` تصبح `MirFunction`:
- قائمة معاملات (أسماء + خانات دخول)
- قائمة كتل مرتبة
- خريطة أسماء المصدر → خانات (للمتغيرات المحلية)

## الملفات
| ملف | دور |
|---|---|
| `app/src/main/cpp/rin_mir.h` | بنى MIR + واجهة البناء والطباعة |
| `app/src/main/cpp/rin_mir_builder.cpp` | AST → MIR |
| `app/src/main/cpp/rin_mir_opt.cpp` | تحسينات اختيارية (طيّ ثوابت، DCE بسيط) |
| `docs/mir.md` | هذا الملف |

## الاستخدام (مخطط)
```cpp
#include "rin_mir.h"

// بعد التحليل النحوي
auto unit = rin::mir::buildFromAst(statements);
rin::mir::dump(unit, std::cout);          // طباعة نصية للفحص
rin::mir::opt::foldConstants(unit);       // تحسين اختياري
// لاحقاً: lowerToVm(unit) / lowerToFast(unit) / lowerToC(unit)
```

من سطر الأوامر (بعد الربط):
```bash
rin --mir file.rin            # بناء MIR وطباعته
rin --mir --mir-opt file.rin  # مع تحسينات
```

## حدود المرحلة الحالية
- البناء يغطي النواة الإجرائية: literals، متغيرات، حساب، مقارنة، if/while/for، استدعاءات بسيطة، return.
- العبارات التصريحية الكبيرة (`@container`، `@view`، …) تُسجَّل كـ `ExecStmt` (مرجع AST) كما في RinVM.
- OOP الكامل والحاويات والـ lambda تُمرَّر كنداءات/تفويض في هذه المرحلة؛ توسيعها لاحقاً دون كسر الواجهة.
- لا ملف MIR مستقل على القرص بعد — التمثيل داخل الذاكرة فقط (مثل بايتكود RinVM حالياً).

## الاختبار المرجعي (مستهدف)
```bash
tests/mir/run_roundtrip.sh   # AST → MIR → طباعة → إعادة بناء رمزي
```
المطابقة الدلالية تُقاس لاحقاً عبر تخفيض إلى RinVM وتشغيل `tests/vm/run_diff.sh`.

## علاقته بالطبقات الأخرى
- **لا يستبدل** RinVM ولا RinFast ولا المفسّر الشجري.
- طبقة اختيارية للتحليل والتحسين، ومسار واضح لإضافة خلفيات جديدة دون لمس الـ AST مباشرة.
- يمكن تعطيلها بالكامل: المسارات الحالية تبقى كما هي.


## التكامل مع RinStudio

من Kotlin:

```kotlin
val mirText = RinEngine.dumpMir(source, optimize = true)
// يعرض نص RinMIR أو رسالة ERROR: ...
```

من Native:

```cpp
std::string mir = rin::mir::dumpMirFromSource(source, "file.rin", true);
```

الملفات المضافة للبناء:
- `rin_mir_builder.cpp` + `rin_mir_jni.cpp` في `app/src/main/cpp/CMakeLists.txt`
- `RinEngine.dumpMir` / `dumpMirNative` في `RinEngine.kt`

## التحسينات في هذه النسخة
- `break` / `continue` قفزات حقيقية عبر مكدّس الحلقات
- دعم `MethodCall`، `Array`، `IndexSet`، `CallValue`
- كتلة `#done` بعد while/for
- واجهة `dumpMirFromSource` للـ CLI/Studio
- طيّ ثوابت + حذف move الميت
