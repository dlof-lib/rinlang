# حلقات Rin — Loops v2

حلقات Rin القديمة (`while` و`for` و`for..in` و`#do/#while` و`#done`) باقية كما هي. هذا الإصدار يضيف
عائلة حلقات جديدة **تعمل على المفسّر الشجري وRinVM وأندرويد والويب** لأنها تُفكَّك في المحلل النحوي إلى
عُقد موجودة أصلاً (لا تغيير في المفسّر ولا في الآلة الافتراضية).

## `each` — التكرار على أي شيء
```kotlin
each x in [10, 20, 30] { print x; }                 // عناصر
each ch in "hey" { print ch; }                       // حروف
each x, i in ["a", "b"] { print i + ":" + x; }       // (عنصر، فهرس)
each k, v in {"p": 1, "q": 2} { print k + "=" + v; } // قاموس: (مفتاح، قيمة)
each [a, b] in [[1, 2], [3, 4]] { print a + b; }     // تفكيك
each i in 1 to 10 step 3 { print i; }                // مدى
each n in nums where n % 2 == 0 { print n; }         // مرشّح مدمج
each n in nums reversed { print n; }                 // عكسي (بلا نسخ يدوي)
each n in nums where n > 1 reversed { print n; }     // بأي ترتيب
```
كل تكرار له نطاقه الخاص (الإغلاقات تلتقط قيمة تلك الدورة). `break`/`continue`/`#done { }` تعمل كالمعتاد.

### أنماط التكرار المتقدمة (على `each` و`for` بلا أقواس)
```kotlin
each c in [1, 2, 3, 4, 5] by 2 { print c; }          // مجموعات: [1,2] [3,4] [5]
each c, n in "abcdef" by 3 { print n + ":" + c; }     // n = رقم المجموعة
each w in [1, 2, 3, 4] window 2 { print w; }          // نوافذ متحركة: [1,2] [2,3] [3,4]
each x, i in letters every 2 { print i + x; }         // كل عنصر ثانٍ (i = الفهرس الحقيقي)
each a, b in xs zip ys { print a + b; }               // تكرار متوازٍ (ينتهي بأقصر قائمة)
each w in xs window 2 where w[0] > 0 { ... }          // تُجمَع مع where / reversed / limit
let sums = [each w in xs window 2 yield w[0] + w[1]]; // وفي التجميع أيضاً
```
تعمل على المصفوفات والنصوص (غيرها = خطأ واضح)، والرقم يجب أن يكون عدداً صحيحاً موجباً.

### `for` بلا أقواس
```kotlin
for x in [7, 8] { ... }      for i in 1 to 10 { ... }      for k, v in map { ... }
```
مرادف كامل لـ `each`؛ الشكل القديم `for (let x in xs)` و`for (;;)` باقيان كما هما.

## `repeat` — عدد ثابت من التنفيذ
```kotlin
repeat 3 { print "hi"; }
repeat 5 as i { print i; }          // فهرس من 0
repeat n times as k { ... }         // 'times' اختيارية
repeat (a + b) { ... }
```
العدد يُقيَّم مرة واحدة ويجب أن يكون عدداً صحيحاً غير سالب (خطأ نحوي للقيمة الحرفية، وخطأ وقت التشغيل للمتغيّر).

## `i` الضمني — بلا `as i`
```kotlin
repeat 3 { print i; }                       // 0 1 2
each x in ["a", "b"] { print i + ":" + x; } // 0:a 1:b   (يعمل مع القواميس وby/window/zip... أيضاً)
```
في `repeat` و`each` (عبارة) إن لم تسمِّ فهرساً وذكر الجسم `i`، تُكشف `i` = رقم الدورة المنفَّذة من 0 (بعد `where`/`skip`). لكل دورة `i` خاصة بها فتلتقطها الإغلاقات.
لا يتغيّر شيء للشيفرة القديمة: لا يُفعَّل `i` الضمني إن كان `i` معرَّفاً قبل الحلقة في نطاق مرئي (`let i` · `for (let i..)` · `as i` · `each x, i` · معامل دالة `fun f(i)`)،
ولا إن عرّفه الجسم أو أسنده (`let i` · `i = ..` · `i++` · `+=`). أي سمِّ الفهرس صراحةً (`as k`) متى أردت اسماً آخر. يعمل أيضاً في تعابير `[each ... yield ...]` والاختزالات، وفي بقية الحلقات (انظر القسم التالي).

### `y` الضمني — القيمة السابقة
```kotlin
each x in [1, 4, 9, 16] { if (y != nil) { print x - y; } }          // فروق: 3 5 7
let d = [each x in xs yield (y == nil ? 0 : x - y)];                // يعمل في التجميع
print sum each x in xs yield (i > 0 ? x - y : 0);                   // وفي الاختزال
```
`y` = قيمة متغيّر الحلقة في الدورة السابقة (`nil` في الأولى؛ للقواميس المفتاح السابق). يعمل في `each` و`for x in` بلا أقواس وتعابير `[each ... yield ...]` و`{each ... yield k : v}` واختزالات `sum/count/max/...`،
وكذلك `i` (رقم الدورة) في كلها. يتتبّع الدورات المنفَّذة فقط ولا يكسره `continue`.
نفس قواعد `i` تماماً: لا يُفعَّل إن عُرِّف `y` قبل الحلقة أو في ترويستها أو جسمها. يمكن استعمال `i` و`y` معاً.
حدّ: يُقرآن في الجسم/تعبير `yield` فقط — لا في شروط الترويسة (`where`/`skip`/`take`...) لأنها تُقيَّم قبل الدورة.

### `i` في كل الحلقات — while · loop · for · #do · retry
القواعد نفسها تماماً، فيعمل `i` (رقم الدورة المنفَّذة من 0) في كل أشكال التكرار دون تعريفه:

```kotlin
let n = 0;
while (n < 3) { n = n + 1; print "دورة " + i; }       // 0 1 2
=until=(n >= 5) { n = n + 1; print i; }               // =while= و=until= و loop (cond) و loop until (cond) و loop { }
loop { if (i == 2) { break; } }                       // بلا عدّاد يدوي
for (let a = 10; a < 13; a = a + 1) { print i; }      // for C-style: i = رقم الدورة لا قيمة a
for (let x in ["p", "q"]) { print i + x; }            // for (let x in ..) و for (let [a, b] in ..)
#do { n = n + 1; print i; } #while (n < 9);           // do-while
retry 3 { print i; risky(); }                         // i = رقم المحاولة من 0 (بلا as)
```

| الحلقة | معنى `i` |
|---|---|
| `repeat` · `each` · `for x in` · `for (let x in ..)` | رقم الدورة المنفَّذة (بعد `where`/`skip`) |
| `while` · `=while=` · `=until=` · `loop` · `loop (cond)` · `loop until (cond)` · `rinopen` | رقم الدورة؛ يزيد عند **بداية** الجسم |
| `for (init; cond; step)` · `#do/#while` | رقم الدورة؛ في `#do` تبدأ الدورة الأولى بـ 0 |
| `retry N` | رقم المحاولة من 0 (يبقى `as k` الصريح كما هو) |

- **يزيد عند بداية الجسم**، فلا يكسره `continue` (الدورة التي تنتهي بـ `continue` تُحسب) ولا يتأثر بـ `break`.
- لكل دورة `i` خاصة بها فتلتقطها الإغلاقات؛ في الحلقات المتداخلة `i` تخصّ **أقرب حلقة** تذكرها في جسمها.
- **لا يُفعَّل** (ويبقى معنى `i` الخارجي كما كان) إذا: عُرِّف `i` قبل الحلقة في نطاق مرئي (`let i` · `for (let i ..)` · معامل دالة `fun f(i)`)، أو ذكرته **ترويسة** الحلقة نفسها
  (`while (i < n)` · `for (let [i, v] in ..)`)، أو عرّفه الجسم أو أسنده (`let i` · `i = ..` · `i++` · `+=`).
- حدّ: لا يُقرأ `i` في شرط الترويسة (يُقيَّم قبل الدورة). للشرط المعتمد على العدّاد عرِّف متغيّراً صريحاً.
- خارج أي حلقة، `i` غير معرَّف (E0001) مع تلميح يشرح أنه ضمني للحلقات فقط.
- الاختبارات: `tests/loops/loops_implicit_i_all.rin` و`loops_implicit_i_labels.rin` (على `rin run` و`rin --vm`).

## حلقات الحاويات — `@اسم` مصدراً لأي حلقة
`@اسم` (أو `@"مسار.بنقاط"`) في موضع تعبير = **عناصر الحاوية**، فتعمل مع كل صيغ الحلقات ومعدِّلاتها (`where` · `sorted by` · `reversed` · `take` · `by` · `zip` ...) والتعابير والاختزالات و`i`/`y` الضمنيين:

```kotlin
@users.doc
    document id="u1" fields={ name: "سارة", city: "بيروت", age: 30 };
    document id="u2" fields={ name: "علي",  city: "صيدا",  age: 25 };
.end/doc

each d in @users where d.city == "بيروت" sorted by d.age desc { print i, d._id, d.name; }
for (let d in @users) { ... }                      // وكذلك for d in @users
let names = [each d in @users yield d.name];
print sum each d in @users yield d.age;
each k, v in @settings { print k, "=", v; }         // حاوية بيانات: الحقول
each row in @scores { print row; }                  // جدول: الصفوف
each child in @app { ... }                          // حاوية بلا حقول وبأبناء: أسماء أبنائها
```

| نوع الحاوية | العنصر في كل دورة |
|---|---|
| `doc` · `datalist` | المستند (نسخة سطحية) مع `_id` = معرّفه |
| `table` | الصف (مصفوفة خلاياه) |
| `data` وغيرها | قاموس الحقول (مرتَّبة أبجدياً) — استعمل `each k, v in @x` |
| حاوية بلا حقول وبأبناء | مصفوفة أسماء الأبناء |

- حاوية غير موجودة = خطأ E0035 يقترح الأسماء الأقرب (`did you mean @users?`).
- العناصر **نسخ للقراءة**: لتعديل مستند استعمل `updateDoc`/`setField` داخل الحلقة بمعرّفه `d._id`.
- ينفَّذ كله عبر الدالة الداخلية `#items(name)` فيعمل على المفسّر وRinVM. الاختبار: `tests/loops/loops_containers.rin`.

## `loop` — الحلقة الأبسط
```kotlin
loop { ...; break when (done); }         // لا نهائية حتى break
loop (cond) { ... }                      // مثل while
loop until (cond) { ... }                // حتى يتحقق الشرط
```

## التسميات: `break name` و`continue name`
```kotlin
outer: for (let i = 0; i < 3; i = i + 1) {
    each j in 1 to 3 {
        if (j == 2) { continue outer; }   // الدورة التالية من الحلقة الخارجية
        if (i == 2) { break outer; }      // الخروج من الحلقتين
    }
}
```
تعمل مع كل أنواع الحلقات وعبر أي عمق، مع `when`/`unless` (`break outer when (x);`). التسمية لا تعبر حدود الدالة.
تسمية غير موجودة = خطأ نحوي واضح.

## `limit N` — سقف أمان ضد الحلقات الجامحة
```kotlin
while (cond) limit 1000000 { ... }
each x in items limit 10000 { ... }
loop limit 50 { ... }
```
عند تجاوز N دورة يُرمى الخطأ: `loop limit exceeded: more than N iterations` (قابل للالتقاط بـ `try/catch`).
مفيد للشيفرة التي تعتمد على شرط خارجي (شبكة، إدخال مستخدم، حسابات تقاربية).

## `retry` — حلقة إعادة المحاولة
```kotlin
retry 5 as attempt {
    callFlakyService();       // أي throw يعيد المحاولة
}
```
يعيد تنفيذ الجسم حتى ينجح (بلا throw). بعد N محاولة يُعاد رمي الخطأ الأخير كما هو. `attempt` رقم المحاولة (يبدأ من 1).

## تجميع النتائج: `[each ... yield ...]`
```kotlin
let squares = [each x in nums where x % 2 == 0 yield x * x];
let table   = [each a in [1, 2] yield [each b in [10, 20] yield a * b]];
```
تعبير (لا عبارة)، يدعم كل مزايا `each` (فهرس، `where`، `reversed`، تفكيك).

## ملاحظات
- `each`/`repeat`/`loop`/`retry`/`limit`/`where`/`reversed`/`yield` كلمات **سياقية**: تبقى أسماء متغيرات ودوال عادية
  (`let loop = 1;` و`repeat("ab", 2)` يعملان).
- مع `each x, i` الشكل القاموس يعطي (مفتاح، قيمة) وغيره (عنصر، فهرس).
- الاختبارات: `tests/loops/*.rin` (+ `.expected`)، وتمر على المحرّكين: `rin run` و`rin --vm`.


---

# Loops v3 — حلقات بقوة Python وأكثر

كلها additive وتُفكَّك في المحلل (تعمل على المفسّر الشجري وRinVM وأندرويد والويب). اختبارات: `tests/loops/loops_v3_*.rin`.

## مرشّحات التيار (بالترتيب المكتوب، وتُجمَع مع `where`)
```kotlin
each x in xs skip 1 take 3 { ... }          // تخطَّ 1 ثم خذ 3
each x in xs where x % 2 == 0 take 2 { }    // أول عنصرين زوجيين
each x in xs until x > 7 { ... }            // توقّف عند أول عنصر يحقق الشرط
each x in xs while x < 8 { ... }            // استمر ما دام الشرط صحيحاً
```
`take`/`until`/`while` توقف الحلقة بـ `break` (فلا يُنفَّذ `nobreak` بعدها). `skip`/`take` يجب أن يكونا عدداً صحيحاً غير سالب.

## تحويل المصدر
```kotlin
each x in xs sorted { }                      // تصاعدي (على نسخة؛ الأصل لا يتغير)
each x in xs sorted desc { }                 // تنازلي
each p in people sorted by p["age"] desc { } // بمفتاح (متغيّر واحد عادي)
each x in xs unique { }                      // حذف التكرار بترتيب أول ظهور
each x in nested flat { }                    // فرد مستوى واحد
each x in a chain b chain c { }              // وصل عدة مصفوفات
each i in 10 downto 1 step 3 { }             // عدّ تنازلي (فارغ إن كان الأول أصغر)
```
`sorted` يتطلب عناصر/مفاتيح كلها أرقام أو كلها نصوص. تعمل على المصفوفات والنصوص والقواميس (مفاتيح) والمجموعات.

## أنماط جديدة (واحد فقط في الحلقة، مع by/window/every/zip)
```kotlin
each a, b in xs cross ys { }     // ضرب ديكارتي في حلقة واحدة (break يخرج من الكل)
each a, b in xs pairs { }        // (xs[0],xs[1]) (xs[1],xs[2]) ...
each x, i in xs from 1 { }       // الفهرس يبدأ من 1
```

## `nobreak { }` — مثل for..else
اسم مقروء لـ `#done { }`: يُنفَّذ فقط إن انتهت الحلقة دون `break`. يعمل مع كل أنواع الحلقات.
```kotlin
each n in nums { if (n % 2 == 1) { break; } } nobreak { print "كلها زوجية"; }
```

## تعابير الاختزال
`sum` `product` `count` `avg` `min` `max` `any` `all` `first` `last` ثم `each ... [where ..] [yield e]`:
```kotlin
sum each x in xs where x > 1 yield x * x
count each x in xs where x == 1            // yield اختياري
max each w in words yield len(w)
any each x in xs where x > 4               // يتوقف عند أول تحقق
all each x in xs yield x > 0               // yield إلزامي
first each x in xs where x > 3             // nil إن لم يوجد
avg each x in [] yield x                   // nil إن كانت فارغة
```
`yield` اختياري حيث يكون العنصر نفسه هو القيمة (مع متغيّر واحد). كلمات سياقية: تبقى أسماء عادية.

## قاموس مفهوم
```kotlin
let lens = {each w in words yield w : len(w)};
let odd  = {each i in 1 to 6 where i % 2 == 1 yield i : "odd"};
```


---

# إضافات من تحديث Loops (distinct وضرب ديكارتي متعدد المصادر)

```kotlin
each n in [3, 1, 3, 2, 1] distinct { print n; }            // أول ظهور لكل قيمة (1 و"1" مختلفان)
each w in words distinct on (w[0]) { print w; }             // بمفتاح؛ إلزامي مع أنماط التفكيك
each n in xs where n > 5 distinct take 3 { ... }            // بالترتيب المكتوب مع where/skip/take
print [each n in [4, 4, 5] distinct yield n * 2];           // يعمل في التجميع أيضاً
each x in [1, 2], y in ["a", "b"] { print x + y; }          // ضرب ديكارتي لأي عدد مصادر بحلقة واحدة
each a in "ab", b in "cd", c in [1, 2] where c > 1 { ... }  // break/continue/where تعمل كالمعتاد
```
`distinct` مرحلة تيار مثل `skip/take/where` تُنفَّذ بترتيب كتابتها. الضرب المتعدد يقبل أسماء عادية فقط
(لا فهرس ولا أنماط ولا `from` ولا by/window/every/zip/cross/pairs) والمصادر مصفوفات أو نصوص.
الاختبارات: `tests/loops/loops_distinct.rin` و`loops_pro.rin`.

## Rin For+ — حلقة `for` على طراز Rin
حلقة `for` القياسية بقيت كما هي، وأُضيف إليها:
```kotlin
for (let i = 0; i < 10; i++) { ... }              // i++  /  i--
for (let i = 10; i > 0; i -= 3) { ... }           // += -= *= %=  (الكتابة ملتصقة: ‎+= لا ‎+ =)
for let i = 0; i < n; i++ { ... }                 // بلا أقواس (الجسم كتلة { })
for (let i = 0, j = 9; i < j; i++, j--) { ... }   // عدّة متغيرات وعدّة خطوات تزايد (تُنفَّذ بالترتيب)
for (let i = 0; i < n; i++) limit 1000 { ... }    // سقف أمان، و nobreak { } / #done { } كالمعتاد
```
`i++` و`x += e` عامّتان في اللغة (تعبير): تُحلّان في المحلل إلى `x = x + e`، وتعملان على `arr[i]` و`obj.field` أيضاً
بشرط أن يكون الهدف بسيطاً بلا استدعاءات (لأنه يُقيَّم مرتين)؛ غير ذلك خطأ واضح E0003.
> `/=` غير مستعملة للقسمة: في Rin هي مرادف `!=` أصلاً، فاكتب `x = x / 3`. و`a - -b` تبقى طرحاً عادياً.

**الأداء:** يكتشف المحلل أن جسم الحلقة بلا closures (`fun`/`bell`/hooks...) فيُنفَّذ مباشرة في بيئة الحلقة بلا نسخ بيئة لكل دورة
(`ForStmt::freshIterScope`). عند وجود closure يبقى السلوك الآمن القديم (كل دورة تلتقط قيمتها). قياس: ≈ 15% أسرع في حلقة حسابية بسيطة.


---

## قوالب الحلقات `@tmpl`
عرّف حلقة مرة واحدة وأعد استخدامها مع مجموعات مختلفة: `@tmpl evens(xs) each x in xs where x % 2 == 0;` ثم `@evens(nums) { print x; }`.
التفاصيل الكاملة في [loop-templates.md](loop-templates.md).

---

## looptwist — مكتبة حلقات فوق RINTWIST
مصادر جاهزة (`chunk/window/zip/range…`)، حلقات بسقف أمان، `retry/poll/budget`، تقدّم، واختصارات `LT.*`، بإعدادات من RINTWIST. التفاصيل: [looptwist.md](looptwist.md).

## Loops v4 — `skip while` · `tail` · `cycle`
```kotlin
each x in [1, 2, 3, 4, 1, 2] skip while x < 3 { print x; }   // 3 4 1 2   (تجاوز البداية فقط، ثم يمرّ كل شيء)
each x in nums tail 3 { print x; }                           // آخر 3 عناصر (أكبر من الطول ⇒ الكل)
each x, i in ["a", "b"] cycle 2 { print i + x; }             // 0a 1b 2a 3b
each x in xs where x % 2 == 0 tail 2 { ... }                 // تُجمَع مع بقية المعدِّلات
```
- `skip while C` مرحلة تيار مثل `skip N`/`take N`/`while C`: تُنفَّذ بترتيب كتابتها، وتعمل في `each` و`for x in` و`for (let x in)` والتجميع `[each ... yield ...]`.
- `tail N` و`cycle N` تحويلا مصدر (كـ `reversed`/`unique`): `N` عدد صحيح غير سالب (رقم أو اسم أو `(تعبير)`)، وإلا خطأ واضح. `cycle` له سقف أمان 50 مليون عنصر.
- كلها additive: `tail` و`cycle` و`skip` تبقى صالحة أسماء متغيّرات/دوال. الاختبار: `tests/loops/loops_v4.rin`.
