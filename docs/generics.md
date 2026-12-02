# الأنواع العامة (Generics) — بلا `<>`

لا تستخدم Rin أقواس `<>`. معاملات النوع تُعلَنها **حاوية** `@container` تحمل **اسم الصنف أو الدالة** نفسه،
ثم يستخدم `class`/`fun` الأسماء مباشرةً كأنواع:

```rin
@container=Box
    types T;                    // types K, V;   أو بقيد:  types T is Shape;
.end/container

class Box {
    let value: T = nil;
    fun init(v: T) { self.value = v; }
    fun get(): T { return self.value; }
    fun set(v: T) { self.value = v; }
}

@container=same
    types T;
.end/container
fun same(a: T, b: T): Bool { return a == b; }
```

- الحاوية تأتي **قبل** الصنف/الدالة، وتُستهلك وقت التحليل (لا تُنفَّذ ولا تطبع شيئاً إن لم تحوِ غير `types`).
- أي `class`/`struct`/`interface`/`trait`/`fun` باسم حاوية فيها `types` يصبح عاماً بمعاملاتها.
- **الصنف جزء من الحاوية:** يمكن كتابة الصنف داخل الحاوية نفسها؛ فيرث كل `class`/`struct`/`interface`/`trait`/`fun`
  داخل جسمها معاملات `types` تلقائياً، بأي اسم، والصنف يبقى متاحاً عالمياً:

  ```rin
  @container=Shelf
      types T;
      class Crate { let item = nil; fun put(v: T) { self.item = v; } }
  .end/container
  let c = Crate("a");     // T = String
  ```
  (حاوية فيها جسم تطبع سطري `📦`/`✅` المعتادين لأي حاوية؛ الحاوية التي تعلن `types` فقط لا تطبع شيئاً.
  الدوال داخل الحاوية تبقى ضمن نطاقها كما هو معتاد.)
- `types T is Shape;` قيد: النوع المربوط يجب أن يكون `Shape` أو يرثه/ينفّذه.

## الدلالة (محو أنواع + فحص وقت التشغيل مع استدلال)

- لا وسائط نوع صريحة: `T` يُربط باستدلال من **أول قيمة غير `nil`** تصل لوسيط/حقل نوعه `T`، ثم يُفرض على الباقي.
  `Box(5)` ⇒ `T = Number`؛ بعدها `set("x")` خطأ.
- في الصنف العام يثبَّت `T` طوال عمر الكائن؛ وفي الدالة يُربط لكل نداء على حدة.
- نوع الحقل المعلَن (`let item: T`, `let count: Int`) يُفحص عند كل إسناد `self.item = ...`.
- صنف وارث (`class NamedBox extends Box`) يرث معاملات أقرب سلف عام ويحمل الاستدلال.
- `T` غير المربوط يتصرف كـ `Any`.

## أنواع مركّبة بكلمات (بلا `<>`)

`of` تعني «من» و`to` تفصل مفتاح القاموس عن قيمته، وتتداخل:

```rin
fun first(xs: Array of T): T { return xs[0]; }            // T يُستدل من عناصر المصفوفة
fun total(xs: Array of Int): Int { ... }
fun count(m: Map of String to Int): Int { return len(m); }
fun grid(g: Array of Array of Int): Int { ... }
let names: Array of String = ["x", "y"];                   // يُفحص كل عنصر
```

مقبولة: `Array` (= `List`) و`Set` و`Map` و`Option` (أو `Optional`) واسم أي صنف عام بعد `of`. تُفحص كل العناصر
(أو مفاتيح وقيم القاموس) وتُذكر أول عنصر مخالف في الرسالة.

## الأخطاء

| الرمز | الحالة |
|---|---|
| `E0004` | قيمة لا تطابق النوع بعد حلّ `T` (مثل `T (= Number)`) |
| `E0032` | كسر قيد `types T is Bound` |
| `E0001` | اسم نوع غير معروف |

## حدود

- `interface`/`trait` العامة لا تُفرض أنواعها.
- لا ربط صريح للأنواع؛ استدلال فقط.
- معاملات خاصة بدالة داخل صنف غير مدعومة (استخدم معاملات الصنف).
- الدوال العامة لا تمرّ بمسارات RinFast وAccel.
- المترجم `rinc` والمحرّر `rinsyn` لم يُعدَّلا.
