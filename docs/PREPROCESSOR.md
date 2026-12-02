# المعالج المسبق لـ Rin (RinPP)

مرحلة نصّ→نصّ تعمل **قبل** التحليل اللغوي. ترويسة واحدة `rin_preproc.h` بلا أي اعتماد، يستعملها المفسّر
(CLI، RinStudio، `import`، المكتبات) و`rinc` بنفس الدلالات.

التوجيهات تبدأ بالبادئة **`RIN___`** في أول السطر (يسبقها فراغ اختياري) ثم اسم التوجيه مباشرة بلا فاصل:
`RIN___define` · `RIN___if` · `RIN___include` · `RIN___container` ...
البادئة محجوزة: أي سطر يبدأ بها يُعامَل توجيهاً (اسم غير معروف = خطأ). لا تعارض مع كلمات Rin (`#do` `#done`...).

## التوجيهات
```rin
RIN___define PI 3.14159                 // ماكرو بسيط
RIN___define SQR(x) ((x) * (x))         // ماكرو بوسائط (استعمل الأقواس كما في C)
RIN___define LONG(a, b) \
    ((a) * (b))                      // متابعة السطر بـ \
RIN___define DEBUG                       // بلا قيمة = "1"
RIN___undef PI

RIN___ifdef DEBUG   RIN___ifndef X   RIN___if EXPR   RIN___elif EXPR   RIN___else   RIN___endif

RIN___include "ملف.rin"                  // نسبةً للملف الحالي ثم مجلدات -I
RIN___include <اسم>                      // مجلدات -I فقط
RIN___pragma once                        // لا يُضمَّن الملف مرتين
RIN___error نص      RIN___warning نص
```
**EXPR**: أعداد، نصوص `"..."`، `defined(X)`، `! && || == != < <= > >= + - * / %`، أقواس، `true/false`.
الماكروات تُوسَّع أولاً؛ المعرَّف غير المعرَّف = 0؛ المقارنة بين نصين تعمل (`MODE == "fast"`).

## الماكروات المدمجة
`__LINE__` · `__FILE__` · `__OS__` (`"linux"` `"windows"` `"macos"` `"android"` `"wasm"`) · `__RIN_PP__` (=1) · `__CONTAINER__` `__CONTAINER_KIND__` `__CONTAINER_DEPTH__`

## سطر الأوامر
| | |
|---|---|
| `rin -D NAME[=قيمة] file.rin` | تعريف من الخارج (القيمة نص خام: `-D MODE='"fast"'`) |
| `-U NAME` · `-I dir` | إلغاء تعريف · مجلد بحث للتضمين |
| `rin -E file.rin` | يطبع الناتج بعد المعالجة فقط (للفحص) |
| `--no-preprocess` أو `RIN_NO_PP=1` | تعطيل |
| `RIN_PP_DEFINE="A=1;B"` · `RIN_PP_INCLUDE="d1:d2"` | نفس الشيء عبر البيئة (يخدم أندرويد/RinStudio وويندوز وماك) |
| `rinc -D/-U/-I/-E/--no-preprocess` | نفس المعاني في rinc |

الخيارات تُكتب **قبل** اسم الملف (ما بعده وسائط البرنامج).

## الضمانات
* **أرقام الأسطر محفوظة**: التوجيهات والمناطق المتجاوَزة تصير أسطراً فارغة بالعدد نفسه، واستدعاء ماكرو متعدد الأسطر
  يُتبَع بأسطر فارغة؛ فتبقى رسائل الأخطاء (سطر N) صحيحة لملفك.
* **`RIN___include` يُسطَّح في سطر التوجيه**: تُحذف تعليقات الملف المضمَّن وتصير أسطره مسافات فلا يزحزح أسطر الملف الرئيسي.
  الأخطاء داخل الملف المضمَّن تُنسب لسطر `RIN___include`. (ملف مضمَّن فيه نص/قالب متعدد الأسطر يُحفَظ كما هو مع تحذير بالإزاحة.)
* **لا توسيع** داخل النصوص `"..."` ولا نصّ القوالب `` `...` `` ولا التعليقات `//` ولا بعد `#` أو `.`
  (لكن التعابير داخل `${ ... }` شيفرة عادية فتُوسَّع)
  (فـ `#done` و`obj.NAME` لا تُمَسّ). أسماء الماكرو تقبل العربية.
* حرّاس: عدم التوسيع الذاتي (`RIN___define A A+1` ينتهي)، حدّ عمق التضمين 64، كشف التضمين الدائري، سقف حجم التوسيع.
* بلا توجيهات `RIN___` وبلا `-D` الكلفة صفر تقريباً (فحص خطّي واحد للمصدر).

## توجيهات الحاويات (`@container`)
قوالب حاويات قابلة لإعادة الاستعمال، تتوافق مع صياغة `@container=Name ... .end/container`:
```rin
RIN___container Counter(label, start)          // تعريف قالب (الجسم خام حتى RIN___endcontainer)
    state value = start;
    fun inc() { value = value + 1; }
    fun name() { return __CONTAINER__ + ":" + __STR(label); }
RIN___endcontainer

RIN___make Counter(hits, 0) as Hits            // ← @container=Hits ... .end/container
RIN___make Counter(views, 5) as Views kind=data // ← @container.data=Views ... .end/container.data

@container=Panel
    RIN___with Counter(clicks, 0)              // يُدرَج جسم القالب فقط داخل حاوية موجودة
.end/container
```
* `RIN___container T(params)` / `RIN___endcontainer`: يعرّف قالباً (معاملات عادية أو `...`). لا توجيهات `RIN___` داخل جسم القالب.
* `RIN___make T(args) as Name [kind=K]`: يولّد حاوية كاملة. `RIN___with T(args)`: يدرج الجسم فقط (mixin).
* الأسطر: تبقى أرقام أسطر الملف صحيحة (القالب يصير أسطراً فارغة، والتوليد/الإدراج يُسطَّح في سطر التوجيه).
* ماكروات مدمجة تعرف الحاوية الحالية (تتبّع `@container=` و`.end/container`، ويشمل جسم `RIN___make`):
  `__CONTAINER__` (الاسم أو `""`) · `__CONTAINER_KIND__` · `__CONTAINER_DEPTH__`.
* الأخطاء: قالب غير معرَّف، عدد معاملات خاطئ، `RIN___container` بلا `RIN___endcontainer`، توجيه داخل الجسم.

## ماكروات متغيّرة الوسائط + لصق/stringify
```rin
RIN___define LOG(fmt, ...) print(fmt, __VA_ARGS__)     // آخر معامل ... يُلتقط في __VA_ARGS__
LOG("x=", 1, 2);                                  // → print("x=", 1, 2);
let __CAT(item, 3) = 5;                           // لصق نصّي ثم توسيع الناتج → let item3 = 5;
print __STR(a + b);                               // stringify → print "a + b";
```
`__CAT` و`__STR` بديلان لصياغتَي `##` و`#` في C (`#` عندنا عائلة كلمات Rin).

## أقواس الاستدعاء `()` `[]` `{}` والفاصل `;`
يُعرَّف الماكرو (أو قالب الحاوية) بأحد الأقواس الثلاثة **ملاصقاً للاسم**، ويُستدعى بالقوس نفسه حصراً.
الفاصل الافتراضي `,`؛ وإن كُتبت المعاملات مفصولة بـ `;` صار الفاصل في الاستدعاء `;` (فتبقى `,` داخل الوسيط).
```rin
RIN___define PAIR(a, b) [a, b]               // PAIR(1, 2)
RIN___define ADD[x, y] ((x) + (y))           // ADD[1, 2]
RIN___define MAX2(a; b) ((a) > (b) ? (a) : (b))   // MAX2(f(1, 2); g(3, 4)) ← الفاصلة داخل الوسيط
RIN___define BLOCK{body} { body }            // BLOCK{ let q = 1; let r = 2; }  ← ; داخل {} لا تفصل
RIN___define ALL{...} [__VA_ARGS__]          // ALL{1, 2, 3}
RIN___container Counter{label; start} ... RIN___endcontainer
RIN___make Counter{hits; 0} as Hits          // وكذلك RIN___with
```
* الأقواس الثلاثة تتداخل وتحمي الفواصل بداخلها، ويجب أن تتطابق: `F(1, [2)` أو `F(1, 2]` خطأ واضح (`mismatched`).
* ماكرو معرَّف بـ `(` لا يُستدعى بـ `[`/`{` (يُترك النص كما هو)؛ وقالب حاوية يُستدعى بقوس مختلف = خطأ.
* `__VA_ARGS__` تُجمَع دائماً بـ `, ` أياً كان الفاصل. `__STR` و`__CAT` تقبلان الأقواس الثلاثة (بفاصل `,`).
* بلا مسافة بين الاسم والقوس يكون ماكرو بوسائط (`ARR[1]` ≠ `ARR [1]`: الثاني ماكرو بسيط متبوعاً بمصفوفة).

## اختصارات التوجيهات
أسماء قصيرة مدمجة (تعمل بعد `RIN___` كالأسماء الكاملة تماماً):

| اختصار | التوجيه | اختصار | التوجيه |
|---|---|---|---|
| `def` | `define` | `inc` | `include` |
| `un` | `undef` | `ct` / `endct` | `container` / `endcontainer` |
| `ifd` / `ifn` | `ifdef` / `ifndef` | `mk` / `wi` | `make` / `with` |
| `ei` / `el` / `fi` | `elif` / `else` / `endif` | `err` / `warn` | `error` / `warning` |
| `once` | `pragma once` | | |

واختصارات خاصة بك:
```rin
RIN___alias d define          // أو: RIN___alias d = define
RIN___alias cond if
RIN___d TWO 2
RIN___cond TWO == 2 ... RIN___fi
RIN___unalias d
```
* الهدف توجيه حقيقي أو اختصار مدمج (لا `alias`/`unalias`)؛ لا يمكن تسمية اختصار باسم توجيه موجود. إعادة التعريف بهدف مختلف تحذير.
* يُسجَّل الاختصار فقط في المناطق الفعّالة (لا أثر داخل `RIN___if` المتجاوَز)، ويسري من سطره إلى نهاية المعالجة.

## ما لا يوجد (قصداً)
لا لصق/stringify بصياغة خاصة داخل الجسم (استعمل `__CAT`/`__STR`). الوسائط تُوسَّع ثم تُستبدل نصياً.

## الأخطاء
الأخطاء تُرفع كـ Diagnostic (E0011) باسم الملف والسطر: `preprocessor: RIN___error ...`. التحذيرات تُطبع إلى stderr
بصيغة `file:line: warning: ...`.

## الاختبار
`tests/verification/preproc_*.rin` (مع `.expected`) · مجلد `preproc_inc/` للتضمين.

## تطوير المكتبات: `RIN___repeat` · `RIN___forge` · `RIN___assert` · `__COUNTER__` · `__TARGET__`
```rin
RIN___repeat i in 1..3                         // نطاق صحيح (حدّاه يقبلان ماكروات) — حتى 4096 عنصرًا
    fun __CAT(sq, i)(x) { return x * i; }      // → sq1 sq2 sq3
RIN___endrepeat
RIN___repeat n in alpha, beta, gamma           // أو قائمة (تقبل [a, b] ونصوصًا بفواصل داخلها)
    print __STR(n), __INDEX__;                 // __INDEX__ = رقم التكرار من 0
RIN___endrep

RIN___forge mathkit 1.4.2 "وصف المكتبة"        // name x.y.z [وصف] ← __FORGE_NAME__ __FORGE_VERSION__ __FORGE_DESC__
RIN___assert __TARGET__ == "host", "رسالة"     // خطأ معالجة إن كان التعبير باطلًا
print __COUNTER__, __COUNTER__;                // 0 1 — عدّاد يزيد عند كل توسيع
```
* `RIN___repeat V in LIST … RIN___endrepeat` (اختصاران `rep` `endrep`): الجسم خام بلا توجيهات داخله، تُحذف تعليقات `//` منه، ويُكرَّر بعد استبدال المعرِّف `V` و`__INDEX__` (خارج النصوص وما بعد `.`/`#`) ثم يُوسَّع، ويُسطَّح في سطر التوجيه (أرقام الأسطر محفوظة).
* `RIN___forge`: يتحقق من الاسم (`a-z0-9_-` يبدأ بحرف) والإصدار (`x.y.z`)، ويُرجِع `Result::forge` للأدوات؛ يستعمله `libforge` (`docs/libforge.md`).
* `__TARGET__` = `"host"` افتراضيًا ويُغيَّر بـ `-D __TARGET__='"bytecode"'`؛ `libforge` يضبطه `"bytecode"` عند ترجمة المكتبات.
* الأخطاء: نطاق فارغ/كبير/غير صحيح، `endrepeat` بلا `repeat`، `repeat` بلا `endrepeat`، توجيه داخل الجسم، اسم/إصدار forge غير صالح، `assert` باطل.
