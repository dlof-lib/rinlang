# امتدادات ملفات Rin ذات الأدوار — `.rint` · `.rinh` · `.rinm` · `.rind`

كما أن `main.rin` برنامج، و`x.og.rin` مكتبة، و`x.zpp` جزء مكتبة، و`x.rinz` ملف تشغيل — فهذه **أربعة امتدادات أخرى جزء من لغة Rin نفسها**.
كلها ملفات نصية بلغة Rin (ليست أرشيفاً ولا أداة خارجية)، يعرّفها المحمّل والمعالج المسبق وأوامر `rin`، ولكل منها **دور** يُفرَض عليه:

| الامتداد | الدور | ما يُسمح فيه | كيف يُستعمل |
|---|---|---|---|
| `.rint` | **اختبارات** (Rin Test) | أي شيفرة Rin + `test` `suite` `expect_*` متاحة تلقائياً | `rin run x.rint` · `rin test [dir]` |
| `.rinh` | **إعلانات** (Rin Header) | `let` · `text` · `fun` · `class/struct` · `enum` · `@import` فقط، بلا أثر جانبي | `@import "./x.rinh";` |
| `.rinm` | **ماكرو** (Rin Macro) | توجيهات `RIN___` وتعليقات فقط | `RIN___include "x.rinm"` |
| `.rind` | **بيانات** (Rin Data) | حرفيات Rin فقط: خريطة `{ مفتاح: قيمة }` | `@import "./x.rind" as cfg;` |

```rin
// main.rin
RIN___include "palette.rinm"            // ماكروات
@import "./geometry.rinh";              // ثوابت ودوال
@import "./settings.rind" as cfg;       // بيانات

print APP_NAME, cfg.version, circle_area(2), SQUARE(7);
```
المثال الكامل: `examples/file_types/` — شغّله بـ `rin run examples/file_types/main.rin`.

> المسارات النسبية الصريحة (`./` و`../`) تُحَل نسبةً إلى **الملف المستورِد**، وهي الصيغة الموصى بها لهذه الامتدادات.
> الاسم العاري بلا `/` (مثل `"geometry.rinh"`) يُحَل نسبةً إلى مجلد العمل لا إلى `lib/`: الامتداد وحده يمنع تحويله إلى `lib/<name>.og.rin`.

---

## `.rint` — ملف اختبارات

لا صياغة جديدة: ملف Rin عادي تُحقَن قبله مقدمة اختبارات (مكتوبة بـ Rin نفسها، على السطر الأول فلا تُزاح أرقام أسطرك) وبعده مُشغِّل.
تُنفَّذ الاختبارات **بعد** تسجيلها كلها، ويفشل الملف (رمز خروج `1`) إن فشل اختبار واحد.

```rin
@import "./geometry.rinh";

suite("المساحات", fun() {
    before_each(fun() { /* تهيئة قبل كل اختبار */ });
    test("دائرة نصف قطرها 1", fun() { expect_near(circle_area(1), PI); });
    test("مربع ضلعه 4",       fun() { expect_eq(square_area(4), 16); });
});
skip("مؤجَّل", fun() { test_fail("لا يعمل"); });
```
ناتج التشغيل:
```
✓ المساحات › دائرة نصف قطرها 1
✓ المساحات › مربع ضلعه 4
○ مؤجَّل
─ 2 ناجح، 0 فاشل، 1 متخطّى
```

| الدالة | الوصف |
|---|---|
| `test(name, fn)` · `skip(name, fn)` · `only(name, fn)` | تسجيل اختبار · تخطّيه · تشغيل المعلَّم بـ `only` فقط |
| `suite(name, fn)` | تجميع: يُسبَق اسم كل اختبار داخله بـ `name › ` (تتداخل) |
| `before_each(fn)` · `after_each(fn)` | تُنفَّذ قبل/بعد كل اختبار |
| `expect(cond, msg?)` · `expect_true` · `expect_false` · `expect_nil` | شروط أساسية |
| `expect_eq(a, b, msg?)` · `expect_ne(a, b, msg?)` | مساواة **بنيوية** (مصفوفات وخرائط متداخلة) |
| `expect_near(a, b, eps?, msg?)` | مساواة تقريبية (الافتراضي `0.000001`) |
| `expect_contains(hay, needle, msg?)` · `expect_len(v, n, msg?)` | احتواء (نص/مصفوفة) · طول |
| `expect_throws(fn, needle?, msg?)` | يتحقق أن `fn` ترمي خطأً (ويحوي `needle` إن أُعطي) |
| `test_fail(msg?)` | فشل صريح |

* `rin test [dir]` يشغّل كل `*.rin` و`*.rint` في المجلد (الافتراضي `tests/`) بشريط تقدّم، ويعيد `1` إن فشل ملف.
* الأسماء أعلاه محجوزة داخل ملف `.rint` فقط؛ لا تتأثر بقية البرامج.
* ملاحظة: `fail` اسم دالة مدمجة في Rin، لذلك الفشل الصريح هو `test_fail`.

## `.rinh` — ملف إعلانات (ترويسة)

مكان الثوابت والأنواع والدوال المشتركة. **الاستيراد لا ينفّذ شيئاً سوى التصريحات**، فهو آمن ومتوقَّع.

```rin
// geometry.rinh
let PI = 3.14159;
enum Shape { Circle, Square }
fun circle_area(r) { return PI * r * r; }
```
* مسموح أعلى المستوى: `let` (وصيغ `let+`) · `text` · `fun` · `class`/`struct` · `enum` · `@import`/`import {…} from`.
* قيم `let`/`text` يجب أن تكون **نقية**: حرفيات، عمليات، مصفوفات وخرائط، فهارس وحقول، ودوال مجهولة. **ممنوع** نداء دالة أو إسناد (يعمل عند الاستيراد).
* ممنوع أعلى المستوى: `print` · `if` · الحلقات · `try` · `throw` · `@container` · عبارات تعبيرية…
* أجسام `fun` غير مقيَّدة (هي إعلانات لا تُنفَّذ عند الاستيراد).
* يعمل بالصيغتين `@import "./x.rinh";` و`@import "./x.rinh" as h;`، ويدعم `export` كأي ملف.
* الخطأ يُنسب لسطره: `@import: "./x.rinh" is a .rinh header but contains executable code — line 3: …`.
* `rin check x.rinh` يفحصه، و`rin run x.rinh` يفحصه ثم يسرد إعلاناته.

## `.rinm` — ملف ماكرو

ملف ماكروات يُضمَّن بالمعالج المسبق قبل التحليل (docs/PREPROCESSOR.md). الفرق عن تضمين `.rin` عادي: **يُفرَض أنه ماكروات فقط**.

```rin
// palette.rinm
RIN___pragma once
RIN___define COLOR_PRIMARY "#3b82f6"
RIN___define SQUARE(x) ((x) * (x))
RIN___ifndef APP_NAME
RIN___define APP_NAME "demo"
RIN___endif
```
* مسموح: `define` `undef` `if` `ifdef` `ifndef` `elif` `else` `endif` `include` `pragma` `error` `warning` `assert` `alias` `unalias` و`container … endcontainer` (قوالب)، مع اختصاراتها (`def` `inc` `fi` …)، وتعليقات `//`، وأسطر فارغة، ومتابعة السطر بـ `\`.
* ممنوع: أي شيفرة Rin خارج التوجيهات، وكذلك ما **يولّد شيفرة**: `make` `with` `repeat` `forge`.
* التضمين بـ `RIN___include "x.rinm"` (نسبةً للملف الحالي ثم مجلدات `-I`)؛ المخالفة خطأ بسطرها: `` `x.rinm` line 4: Rin code outside a RIN___ directive … ``.
* `@import "x.rinm"` مرفوض برسالة تدلّ على `RIN___include`، لأن الماكروات تُوسَّع قبل التحليل لا وقت التشغيل.
* `rin check x.rinm` يفحص الدور ثم يمرّر الملف على المعالج الحقيقي (يلتقط `endif` ناقص وغيره).
* لا يضع المعالج تعليقاً بعد التوجيه على نفس السطر (`RIN___include "x" // …` خطأ)؛ ضع التعليق في سطر مستقل.

## `.rind` — ملف بيانات

بيانات بحرفيات Rin بدل JSON: مفاتيح بلا اقتباس، تعليقات `//`، فاصلة أخيرة في الخرائط، و`nil`، وحساب حرفي بسيط. **لا يُنفَّذ فيه أي كود**:
يُحلَّل بمحلّل Rin ثم يُفحَص أن كل عقدة حرفية قبل التقييم.

```rin
// settings.rind
{
    name: "demo",
    ports: [80, 443],
    limits: { timeout: 30, ratio: 1.5 * 2 },
    owner: nil,
}
```
```rin
@import "./settings.rind" as cfg;             // cfg.name · cfg.limits.timeout
@import "./settings.rind";                    // كل مفتاح متغيّر مباشر: name · ports …
import { name, ports as p } from "./settings.rind";
```
* نفس عقد استيراد JSON: الجذر **خريطة**، وكل مفتاح بصيغة معرِّف يصير متغيّراً (غير المعرِّفات تُتجاهَل في الاستيراد المباشر وتُقرأ بـ `cfg["a-b"]`).
* مسموح: أعداد، نصوص (بلا `${}`)، `true/false/nil`، مصفوفات، خرائط، `-x`، وعمليات بين الحرفيات.
* ممنوع: متغيّرات، نداء دوال، دوال مجهولة، نصوص قالبية. مثلاً `{ k: read_file("x") }` ⇒ `function calls are code, not data`.
* مصفوفات `[1, 2,]` بفاصلة أخيرة غير مدعومة (قيد في لغة Rin نفسها، لا في `.rind`).
* `rin check x.rind` يفحصه، و`rin run x.rind` يفحصه ثم يطبع البيانات.

---

## كيف رُبطت باللغة

| الطبقة | الملف | ما تغيّر |
|---|---|---|
| تعريف الأدوار | `app/src/main/cpp/rin_filetypes.h` | ثوابت الامتدادات، `roleOf()`، فاحص الإعلانات والبيانات، مقدمة الاختبارات |
| المعالج المسبق | `app/src/main/cpp/rin_preproc.h` | `macroFileProblems()` + فرضها داخل `RIN___include` لملفات `.rinm` |
| المفسّر | `app/src/main/cpp/rin_interpreter.cpp` | `@import`/`import {…} from`: عدم تحويل الأسماء إلى `lib/`، فحص `.rinh`، رفض `.rinm`، وحدة بيانات `.rind` (مع JSON) |
| سطر الأوامر | `cli/linux/src/main.cpp` | `rin run` · `rin check` · `rin test` للأدوار الأربعة |
| المحررات | `editors/vscode-rin/package.json` · `linguist-submission/languages.yml.patch` · `NewFileDialog.kt` · `RinFs.kt` | التعرّف على الامتدادات وتلوينها كـ Rin، وأزرار الإنشاء السريع |

الاختبارات: `sh tests/file_types/run.sh <مسار rin>` (17 حالة إيجابية وسلبية) · `tests/file_types/roles.rint` · `tests/verification/file_roles.rin`.

## انظر أيضاً
[`split-libraries.md`](./split-libraries.md) (`.og.rin` · `.zpp` · `.rinz`) · [`PREPROCESSOR.md`](./PREPROCESSOR.md) · [`json-interop.md`](./json-interop.md) · [`link-and-import.md`](./link-and-import.md)
