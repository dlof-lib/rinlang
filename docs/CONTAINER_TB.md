# `@Container.TB( ... )` — منشئ الأدوات والقوالب الكاملة (Tool/Template Builder)

مفهوم يجمع في كتلة واحدة: المكتبات (بمفتاحها السهل `easy_key`)، ورموز القالب `#token`، وملفات `rin`/`C++`، واسم الأداة `@make`،
مع بقاء كل عبارات اللغة (`let` · `for` · `from` · `fun` ...) تعمل بداخله. هو «سكّر نحوي» يُحوَّل في المحلّل (`rin_parser.cpp`)
إلى حاوية `make` + `link` + `@import` + `let`، فلا يتغيّر سلوك أي برنامج قديم.

## الصيغة
```kotlin
@Container.TB(
    [[ #import ./container.img_sev.rin;
       #import ./main.container_run.rin;
       #import ./logic.rin_container.cpp ]];     // ملفات rin (تُنفَّذ) أو C++ (تُسجَّل)
    @import cfgkey;                              // مكتبة بمفتاحها السهل easy_key
    #token.title = "Hello";                      // رمز/ثابت قالب
    let total = 0;                               // أي عبارة عادية
    for i in [1, 2, 3] { total += i; }
    fun go() { return title + " " + total; }
    @make.Greeter                                // اسم الأداة = اسم الحاوية الناتجة
)
print Greeter.go();
```

`#token.x` مرّتين في الأداة نفسها خطأ بناء `E0015` (كان الثاني يطمس الأول بصمت).

## القاعدة الأساسية: أول سطر فقط
الاستدعاء **أول عبارة في الملف** (التعليقات وحدها قبله مسموحة). لا يصحّ في آخر الملف ولا بعد الأداة ولا داخل كتلة أخرى،
ومحاولة ذلك خطأ بناء `E0015` برسالة واضحة. كذلك لا تُكرَّر الكتلة في ملف واحد.

## العناصر
| الصيغة | تُحوَّل إلى | ملاحظات |
|---|---|---|
| `@import key;` / `@import a, b;` | `link to=key;` | المفتاح هو `easy_key` للحاوية (أو اسمها أو مسارها الكامل). المكتبة تُعرَّف قبل السطر (مثلاً بملف `#import` يسبقه) |
| `@import "./x.rin";` | `@import "./x.rin";` | نص فيه `/` أو ينتهي بـ `.rin` يُعامَل مساراً لا مفتاحاً |
| `#token.name = expr;` | `let name = expr;` | يُسجَّل اسمه في `__tb.tokens` |
| `#import ./f.rin;` | استيراد وتنفيذ | بلا اقتباس؛ `#Import` و`#import` سواء |
| `#import ./f.cpp;` (`.cc .cxx .c .h .hpp`) | **C++ فعّال** | دوالّه المصدَّرة تصبح أعضاء في الأداة: `Tool.fn(...)` — انظر قسم «C++ فعّال» |
| `[[ #import a; #import b ]];` | عدة `#import` | الفاصل `;` أو `,`، وآخر عنصر بلا فاصل مقبول |
| `@make.Name` | اسم الحاوية | **إلزامي** ومرّة واحدة |
| `let` · `for` · `from` · `fun` · `easy_key = "k";` ... | كما هي | تعمل بداخل الكتلة كما في أي حاوية |

## C++ فعّال
ملف `.cpp` مستورَد يُقرأ عند تحميل الأداة (فيُخطأ فوراً إن لم يوجد)، وتُكتشف دوالّه المصدَّرة من نصه:

| في ملف C++ | نوع النداء |
|---|---|
| `RIN_FN(name) { ... return rin::Json::...; }` (مع `#include "rin_abi.h"`) | JSON: أي عدد وسائط وأي قيمة (`args` مصفوفة) |
| `extern "C" double f(double a, double b)` أو `long long`/`int` | رقمية: حتى 6 وسائط، **كلها double أو كلها int** |

```kotlin
@Container.TB(
    [[ #import ./logic.cpp ]];
    @make.Calc
)
print Calc.tb_add(2, 3.5);     // 5.5   (extern "C" double)
print Calc.tb_sum(1, 2, 3.5);  // 6.5   (RIN_FN)
```
- النداء يمرّ عبر خُطّاف `on call(name, args)` يُضاف تلقائياً (العضو المعرَّف في الأداة يغلب). إن عرّفتَ `on call` بنفسك فلن يُضاف خُطّافنا.
- **الترجمة كسولة:** تتم عند أول نداء بمترجم `g++`/`clang++` (أو `CXX`) وتُخزَّن في الكاش بتجزئة المصدر، فلا تُعاد.
- **يتطلب `RIN_ALLOW_NATIVE=1`** (أو `rin --allow-native`). بدونه تُحمَّل الأداة عادي وتفشل **نداءات C++ فقط** بخطأ واضح، فتبقى الأداة صالحة على الأجهزة التي تمنع الكود الأصلي.
- مسار الملف النسبي (`./x.cpp`) يُحلّ نسبةً لمجلد السكربت كـ `@import`.
- المصدر يُترجَم كملف واحد: الترويسات المحلية (`#include "x.h"`) تُبحث في مجلد ملف الـ `.cpp` نفسه.
- كتل `extern "C" { ... }` مدعومة: تُكتشف تصريحات المستوى الأول فيها (أجسام الدوال تُتجاهل). الأنواع النصية والمنطقية والمختلطة مدعومة عبر الجسر typed (انظر «التواصل مع Rin»).
- **منع التعارض:** تصدير الدالة نفسها من ملفَّي C++ في أداة واحدة يُوقف التحميل بخطأ يسمّي الملفّين.
- أخطاء: ملف مفقود · دالة غير مصدَّرة (يُعرض ما هو مصدَّر) · فشل الترجمة (مع مخرجات المترجم) · الكود الأصلي معطَّل.
- المنصات: يعمل على Linux وmacOS. على أندرويد وويب (وحيث لا مترجم) تفشل نداءات C++ فقط بخطأ «C++ bridge is not available» ويبقى باقي الأداة يعمل. لم أجرّبه على macOS.

## البيانات الوصفية
تُنشأ داخل الأداة `__tb`:
```kotlin
Greeter.__tb["name"]      // "Greeter"
Greeter.__tb["tokens"]    // ["title", ...]
Greeter.__tb["libs"]      // مفاتيح @import
Greeter.__tb["imports"]   // ملفات rin المستوردة
Greeter.__tb["native"]    // مصادر C++ المسجَّلة
Greeter.__tb["functions"] // أسماء دوال C++ المصدَّرة (فارغة بلا C++)
```

## تحسين مرافق
`link to=X;` صار يقبل أيضاً `easy_key` والمسار الكامل للحاوية (كان يقبل الاسم الداخلي فقط).

## ميزات موسّعة

### `#meta.key = expr;` — بيانات وصفية
```kotlin
#meta.version = "1.2.0";
#meta.description = "أداة تجريبية";
```
تُقرأ من `Tool.__tb["meta"]["version"]`. المفتاح مرة واحدة (التكرار خطأ `E0015`).

### `#cpp.key = expr;` — خيارات ترجمة C++
المفاتيح: `std` · `opt` · `flags` (مصفوفة) · `libs` (مصفوفة) · `includes` (مصفوفة) · `compiler` · `inline` (انظر أدناه).
```kotlin
#cpp.std = "c++20";
#cpp.opt = "-O3";
#cpp.libs = ["m"];
```
مفتاح غير معروف خطأ بناء `E0015`. تسري على كل ملفات C++ في الأداة، ومجلد الملف يبقى ضمن `includes` دائماً.

### `#test "name" { ... }` — اختبارات مدمجة
```kotlin
#test "shout" { assert(shout("a") == "a!", "shout failed"); }
```
تُشغَّل بـ `Tool.selftest()` ويُرجع `{total, passed, failed, failures}` مع طباعة `OK`/`FAIL` لكل اختبار. الأسماء في `__tb["tests"]`.

### `#cpp.inline = "..."` — C++ مضمَّن
```kotlin
#cpp.inline = "double sq(double x) { return x * x; } long long tri(long long n) { return n * (n + 1) / 2; }";
```
أداة بملف واحد بلا ملف `.cpp`. المصدر الذي لا يحوي `extern` ولا `RIN_FN` يُغلَّف تلقائياً بـ `extern "C" { }`، ويُضاف `rin_abi.h` تلقائياً. استعمل `\"` للاقتباس داخل النص. مرة واحدة فقط (التكرار خطأ `E0015`). تُنادى الدوال كأعضاء: `Tool.sq(1.5)`، وتظهر في `__tb["functions"]`.

### `#bench "name" { ... }` — قياس الأداء
```kotlin
#bench "loop" { let s = 0; let i = 0; while (i < 100) { s += i; i += 1; } }
```
`Tool.bench(rounds)` تشغّل كل `#bench` عدد المرات المعطى، وتطبع `BENCH name: X ms / N rounds`، وتُرجع خريطة `{الاسم: ms}`. الأسماء في `__tb["bench"]`. (`rounds` مطلوب.)

`selftest()` تطبع الآن سطر ملخص `tests: P/T passed`.

### دوال مولَّدة تلقائياً
| الدالة | الوظيفة |
|---|---|
| `Tool.help()` | تطبع الاسم والبيانات الوصفية والرموز والملفات ودوال C++ والاختبارات |
| `Tool.token_map()` | خريطة `{اسم الرمز: قيمته الحالية}` |
| `Tool.selftest()` | تُولَّد فقط إن وُجد `#test` |
| `Tool.bench(rounds)` | تُولَّد فقط إن وُجد `#bench` |

إن عرّفتَ دالة بالاسم نفسه (`help` · `token_map` · `selftest` · `bench` · `docs` · `docs_save` · `describe` · `describe_json` · `lint` · `get_token` · `set_token` · `with_tokens` · `reset_tokens` · `diff_tokens` · `snapshot` · `restore` · `fn_names` · `tool_version` · `tool_info` · `ci` · `tokens_json` · `save_tokens` · `load_tokens` · `load_tokens_json` · `load_env` · `token_type` · `token_types` · `validate` · `tpl` · `tpl_strict` · `tpl_with` · `templates` · `render_template` · `render_template_with` · `render_all` · `private_names` · `link_list` · `linked` · `tmpl` · `tmpl_strict` · `tmpl_with` · `tmpl_file` · `tmpl_file_with` · `render_to` · `draw` · `draw_graph` · `draw_uri` · `draw_graph_uri` · `draw_save` · `draw_text` · `draw_print`) فدالتك تغلب ولا تُولَّد الدالة التلقائية. (`tokens` اسم دالة مدمجة في اللغة فلم يُستعمل.)

الاختبار: `tests/print/container_tb2.rin`.

## التواصل مع Rin: الجسر typed (v6)

دوال `extern "C"` **بأنواع C++ عادية** تُجسَّر تلقائياً — بلا `RIN_FN` وبلا تحويل JSON يدوي:

```cpp
// lib/text.cpp
extern "C" const char* greet(const char* name, int times);
extern "C" bool is_even(long long n) { return n % 2 == 0; }
extern "C" double scale(double x, int k) { return x * k; }
extern "C" std::string up(const std::string& s) { /* ... */ }
```
```kotlin
print Tool.greet("Rin", 2);
print Tool.is_even(4);      // true
print Tool.scale(1.5, 2);   // 3
```

| نوع C++ | في Rin |
|---|---|
| `double` · `float` | رقم |
| `int` · `long` · `long long` · `int64_t` · `size_t` · `unsigned` · `int32_t` · `uint32_t` · `uint64_t` | رقم |
| `bool` | منطقي (يقبل الرقم أيضاً كوسيط) |
| `const char*` · `std::string` · `const std::string&` | نص |
| `void` (إرجاع) | `nil` |

- **رقمية موحّدة** (كل الوسائط والإرجاع double، أو كلها صحيحة) → المسار السريع `cpp.callNum` كما قبل.
- **أي توقيع آخر** (نص / منطقي / مختلط int+double / void) → يولّد TB غلاف JSON تلقائياً (`__tbw_<name>`) ويضيفه للمصدر قبل الترجمة.
- **فحص قبل العبور:** عدد الوسائط ونوع كل وسيط يُفحَصان في Rin، والخطأ يذكر التوقيع (`Tool.f: الوسيط 1 يجب أن يكون نصاً — التوقيع: int(const char* s)`).
- النص المُرجَع بـ `const char*` يُنسخ فوراً؛ أرجِع مؤشراً صالحاً (static/ثابت) لا مؤشراً لمتغيّر محلي.
- أنواع غير مدعومة (مؤشرات عامة، `char*` غير const كوسيط، مصفوفات، structs) → الدالة لا تُصدَّر؛ استعمل `RIN_FN` لها.
- `Tool.__tb["signatures"]` خريطة `{الاسم: التوقيع}`، و`help()` تطبعها.

### مساعدات `RIN_FN` (للقيم المركّبة: مصفوفات وخرائط)
`args.size()` · `args.num_at(i)` · `args.str_at(i)` · `args.bool_at(i)` · `args.at(i)` — تُرجع قيمة افتراضية بدل الانهيار عند غياب الوسيط أو اختلاف نوعه.
```cpp
RIN_FN(join_all) { std::string o; for (size_t i = 0; i < args.size(); ++i) o += args.str_at(i); return rin::Json::string(o); }
```
الاختبار: `tests/print/container_tb4.rin`.

## التوثيق والأدوات (v7)

### `#doc.key = "text";`
يوثّق الأداة أو أي رمز أو دالة. المفتاح: `tool` (وصف الأداة) أو اسم رمز `#token` أو اسم دالة Rin أو اسم دالة C++. التكرار خطأ `E0015`. تُقرأ من `Tool.__tb["docs"]`.
```kotlin
#doc.tool = "Greeter: أداة تحية صغيرة.";
#doc.title = "عنوان الترحيب";
#doc.shout = "يحوّل النص إلى تعجّب";
```

### أدوات مولَّدة تلقائياً (تغلبها دالتك إن عرّفتَ الاسم نفسه)
| الأداة | الناتج |
|---|---|
| `Tool.docs()` | نص Markdown كامل: العنوان والوصف والبيانات الوصفية والرموز (بقيمها وتوثيقها) ودوال Rin ودوال C++ بتواقيعها والاختبارات والـ bench |
| `Tool.docs_save(path)` | تحفظ `docs()` في ملف وتُرجع المسار |
| `Tool.describe()` | خريطة منظَّمة: `name · meta · docs · tokens · rin_functions · cpp_functions · libs · imports · tests · bench` |
| `Tool.describe_json()` | `describe()` كنص JSON |
| `Tool.lint()` | تطبع `WARN ...` وتُرجع مصفوفة التحذيرات |

`lint()` تنبّه إلى: غياب `#doc.tool` · غياب `#meta.version` · رمز أو دالة (Rin أو C++) بلا `#doc` · غياب `#test` · مفتاح `#doc.x` لا يطابق شيئاً.

الاختبار: `tests/print/container_tb5.rin`.

## أدوات إضافية مولَّدة (v8)

**أدوات الرموز** — تغيير قيم `#token` وقت التشغيل بالاسم:
| الأداة | الوظيفة |
|---|---|
| `Tool.get_token(name)` | قيمة الرمز (`nil` إن لم يوجد) |
| `Tool.set_token(name, value)` | يضبط الرمز؛ `true` أو `false` إن لم يوجد |
| `Tool.with_tokens({k: v, ...})` | يضبط عدة رموز؛ يُرجع مصفوفة الأسماء غير الموجودة |
| `Tool.reset_tokens()` | يعيد كل الرموز لقيمها الأصلية |
| `Tool.diff_tokens()` | خريطة الرموز التي تغيّرت عن الأصل |
| `Tool.snapshot()` / `Tool.restore(snap)` | لقطة من الرموز واسترجاعها |

دوال Rin داخل الأداة ترى التغيير فوراً (`Tool.set_token("times", 5)` ثم `Tool.say()`).

**أدوات الاستكشاف:**
| الأداة | الناتج |
|---|---|
| `Tool.fn_names()` | أسماء كل الدوال (Rin ثم C++) |
| `Tool.tool_version()` | `#meta.version` أو `nil` |
| `Tool.tool_info()` | سطر ملخّص: `Kit v3.1.0 — 2 tokens, 2 functions, 1 C++, 1 tests` |
| `Tool.ci()` | يشغّل `selftest()` + `lint()` ويُرجع `{ok, tests, warnings}`؛ `ok=false` إن فشل اختبار |

كلها تغلبها دالتك بالاسم نفسه. ملاحظة: `version` كلمة محجوزة و`repeat` دالة مدمجة، لذلك لا تُستعمل أسماءً لدوال.

الاختبار: `tests/print/container_tb6.rin`.

## حفظ الرموز وتحميلها (v9)

| الأداة | الوظيفة |
|---|---|
| `Tool.tokens_json()` | الرموز كنص JSON |
| `Tool.save_tokens(path)` | تكتب `tokens_json()` في ملف وتُرجع المسار |
| `Tool.load_tokens(path)` | تقرأ ملف JSON وتطبّقه؛ تُرجع `{ok, error, unknown}` |
| `Tool.load_tokens_json(blob)` | نفسها من نص JSON |
| `Tool.load_env(prefix)` | تقرأ متغيّرات البيئة `PREFIX_<اسم الرمز بحروف كبيرة>` وتُرجع أسماء الرموز المطبَّقة |

- الملف المفقود أو JSON التالف أو غير الكائن لا يرمي خطأ: يرجع `ok=false` مع `error`، و`unknown` فيها أسماء المفاتيح غير الموجودة كرموز.
- `load_env` تحوّل النوع بحسب القيمة الافتراضية للرمز: رقم ← `toNumber`، منطقي ← `"true"`/`"1"`.
```kotlin
Tool.save_tokens("config.json");      // احفظ الإعدادات الحالية
Tool.load_tokens("config.json");      // وحمّلها لاحقاً
Tool.load_env("MYAPP_");              // MYAPP_TITLE=Hi MYAPP_TIMES=3 rin run.rin
```
تنبيه: `text` كلمة محجوزة (لا تُستعمل اسم وسيط)، والاسم `E` لا يصلح اسماً للأداة.

الاختبار: `tests/print/container_tb7.rin`.

## الأنواع: `#type.name = ...` (v10)

يقيّد نوع الرمز بـ **علامة هي القيمة الفارغة للنوع**:

| العلامة | النوع |
|---|---|
| `""` | نص |
| `()` | رقم |
| `[]` | مصفوفة |
| `{}` | خريطة |
| `bool` | منطقي |
| `any` | بلا قيد |

(تُقبل أيضاً كلمات: `text`/`string` · `number`/`num`/`int`/`float` · `array`/`list` · `map`/`object` · `boolean`.)

```kotlin
@Container.TB(
    #token.title = "Hi";   #type.title = "";
    #token.count = 3;      #type.count = ();
    #token.tags  = ["a"];  #type.tags  = [];
    #token.opts  = {};     #type.opts  = {};
    #token.loud  = false;  #type.loud  = bool;
    @make.Tool
)
Tool.set_token("count", "10");   // false — النص مرفوض لأن count رقم
```

- **عند البناء:** قيمة افتراضية بنوع خاطئ تُوقف التحميل بخطأ يسمّي الرمز. `#type` لرمز غير معرَّف أو علامة غير معروفة خطأ `E0015`، والتكرار كذلك.
- **`set_token`:** تُرجع `false` للقيمة ذات النوع الخاطئ ولا تغيّر شيئاً. **`with_tokens`:** تُرجع الأسماء المرفوضة والمجهولة.
- **`load_tokens` / `load_tokens_json`:** تُرجع الآن `{ok, error, unknown, rejected}` — `unknown` أسماء لا رمز لها، و`rejected` رموز موجودة بنوع خاطئ.
- **`load_env`:** لا تطبّق القيمة إن فشل تحويلها لنوع الرمز.
- **أدوات جديدة:** `Tool.token_type(name)` (`text/number/array/map/bool/any`) · `Tool.token_types()` · `Tool.validate()` تفحص القيم الحالية وتُرجع مصفوفة المشاكل (تلتقط الإسناد المباشر `Tool.title = 123`).
- `ci()` تُفشل (`ok=false`) عند وجود مشاكل `validate()`؛ و`describe()` فيها `types`؛ و`docs()` تعرض النوع: `` `count: number` = 3 ``.

الاختبار: `tests/print/container_tb8.rin`.

## القوالب `{{ }}` (v11)

### الصياغة
| الشكل | المعنى |
|---|---|
| `{{title}}` | قيمة الرمز |
| `{{ title }}` | المسافات حول الاسم مسموحة |
| `{{opts.deep.x}}` · `{{tags.1}}` | مسار داخل خريطة أو فهرس مصفوفة |
| `{{meta.version}}` · `{{tool}}` | البيانات الوصفية واسم الأداة |
| `{{x ?? "افتراضي"}}` | قيمة افتراضية إن غاب المتغيّر |
| `{{title \| upper \| trim}}` | فلاتر متسلسلة: `upper` `lower` `trim` `title` `len` `bold` (`**v**`) `code` (`` `v` ``) `json` |
| `\{{x}}` | يُخرج `{{x}}` حرفياً |

### `#template.name = "..." ;` — قوالب مسمّاة
```kotlin
#token.title = "Rin";
#template.welcome = "Hi {{title}}, v{{meta.version}}";
```
| الأداة | الوظيفة |
|---|---|
| `Tool.tpl(text)` | تعرض نصاً بقيم الرموز الحالية؛ المجهول يبقى `{{x}}` كما هو |
| `Tool.tpl_strict(text)` | كالسابقة لكن المجهول خطأ |
| `Tool.tpl_with(text, extra)` | قيم إضافية تغلب الرموز |
| `Tool.render_template(name)` | تعرض قالباً مسمّى (صارمة) |
| `Tool.render_template_with(name, extra)` | القالب المسمّى مع قيم إضافية |
| `Tool.templates()` | خريطة `{اسم: نص القالب}` |
| `Tool.render_all()` | كل القوالب معروضة |

العرض يرى التغيير فوراً: `set_token("title", "New")` ثم `render_template("welcome")`. فلتر مجهول خطأ. التكرار في `#template.x` خطأ `E0015`. (`render` اسم مدمج في اللغة فسُمّيت الأداة `tpl`.)

## استيراد متقدّم: `*` و`**` و`--optional` (v11)

```kotlin
[[ #import "./lib/*.rin"; ]];                    // كل ملفات rin في المجلد (مرتّبة أبجدياً)
#import "./src/**/*.cpp";                        // ** = أي عمق من المجلدات (يشمل الصفر)
#import --optional ./extra.rin;                  // الملف المفقود يُتجاهَل بصمت
#import --optional "./plugins/*.rin";            // ولا يُشترط وجود تطابق
```
- `*` أي عدد من الأحرف · `?` حرف واحد · `**` مجلدات متداخلة. تُوسَّع **وقت التحليل** نسبةً لمجلد الملف الحالي، وكل ملف مطابق يُستورد كأنه كُتب بنفسه (يظهر في `__tb["imports"]` / `__tb["native"]`).
- **اكتب الـ glob بين علامتي اقتباس** — `/*` بدون اقتباس تبدأ تعليقاً في Rin.
- glob بلا تطابق خطأ `E0015` ما لم يكن `--optional`. علامة غير معروفة خطأ `E0015` (المتاح `--optional` فقط، وتُكتب قبل المسار).

الاختبارات: `tests/print/container_tb9.rin` (قوالب) و`container_tb9b.rin` (glob).

## `:` و`$` و`!$` والأسماء الخاصة (v12)

### `:` — النوع مع الرمز في سطر واحد
```kotlin
#token.count : () = 3;        // = #token.count = 3;  #type.count = ();
#token.label : "" = "x";
```
علامات النوع نفسها كـ `#type` (`""` `()` `[]` `{}` `bool` `any` أو كلمات). الجمع بين `:` و`#type` للرمز نفسه خطأ `E0015`.

### `$` و`!$` — الرموز من متغيّرات البيئة: `#env.name`
```kotlin
#env.port : () = $PORT ?? 8080;     // من البيئة، وإلا الافتراضي
#env.mode = $MODE ?? "dev";
#env.home = !$HOME;                 // إلزامي: خطأ بناء إن لم يُضبط
```
- الرمز المُعرَّف بـ `#env` رمز عادي (`set_token` · `save_tokens` · `#type` ...).
- التحويل: رقم ← `toNumber`، منطقي ← `"true"`/`"1"`، بحسب النوع المعلَن بـ `:` أو نوع الافتراضي.
- بلا `?? default` ولا `!` تكون القيمة `nil` إن لم يُضبط المتغيّر. `!$X` مع `??` غير مسموح (الإلزامي لا افتراضي له).
- تكرار الاسم، أو كتابة شيء غير `$NAME`/`!$NAME`، خطأ بناء.

### `__x` و`x__` — الأسماء الخاصة
كل رمز أو دالة **يبدأ أو ينتهي بـ `__`** يُعدّ خاصاً، فلا يظهر في: `docs()` · `describe()` · `fn_names()` · `token_map()` · `__tb["tokens"]` · `tokens_json()`/`save_tokens()` · `lint()` · قوالب `{{ }}`.
- يبقى يعمل: `Tool.__hidden()` تُنادى، و`get_token("__secret")` / `set_token(...)` بالاسم الصريح.
- `Tool.private_names()` تسرد الأسماء الخاصة.
- مناسب للأسرار (مفاتيح API) والدوال الداخلية: لا تُحفَظ ولا تُطبَع في التوثيق. (`__tb*` محجوزة للأداة نفسها.)

الاختبار: `tests/print/container_tb10.rin`.

## ربط الحاويات: `#link` (v13)

يربط حاوية موجودة **حياً** بالأداة (بلا نسخ): أعضاؤها تظهر كأسماء داخل الأداة، وتعديلها في الأصل يظهر فوراً. يعتمد على عبارة `link` الأصلية في Rin بكل خياراتها:

```kotlin
@Container.TB(
    [[ #import ./lib/other.rin; ]];                              // الحاوية Other معرَّفة في الملف
    #link Other;                                                  // ربط كامل
    #link Other --readonly;                                       // قراءة فقط: الكتابة عبره خطأ
    #link Other --only tax, region --prefix o_;                   // هذان فقط، بأسماء o_tax و o_region
    #link Other --except secret;                                  // كل شيء عدا secret
    #link Other --rename t=tax;                                   // الاسم المحلي t للعضو tax
    #link --id "shared";                                          // بمعرّف link.id
    #link --file "./lib/util.rin" --as u;                         // ملف كامل كنطاق معزول: u.shout(...)
    @make.Tool
)
```
| الخيار | المعنى |
|---|---|
| `--readonly` | قراءة فقط |
| `--only a,b` / `--except a,b` | كشف أسماء محددة / كل شيء عدا هذه |
| `--prefix p_` | بادئة للأسماء المكشوفة |
| `--rename local=name` | اسم محلي لعضو |
| `--id "x"` | ربط بمعرّف |
| `--file "path" [--as ns]` | ربط ملف كنطاق معزول (يختلف عن `#import` الذي ينفّذ الملف داخل الأداة) |

- الهدف يُكتب اسماً بسيطاً أو نقطياً (`Shop.Inventory.items`) أو نصاً. يلزم **هدف واحد بالضبط**: اسم أو `--id` أو `--file`. خيار مجهول أو هدفان خطأ `E0015`/`E0012`.
- ترتيب التنفيذ كما كُتب: ضع `#import` قبل `#link` للحاوية المعرَّفة في ملف.
- **الأدوات:** `Tool.link_list()` (قائمة خرائط: `target id file readonly only except prefix`، وهي نفسها `Tool.__tb["links"]`) · `Tool.linked(name)`.
- (`links` اسم دالة مدمجة فسُمّيت `link_list`.)
- **تنبيه — مجموعات `Containers.Group`:** `link` الأصلية تدعمها، لكن المجموعة التي تُستورد بـ `#import` داخل الأداة تُنشأ **متداخلة داخلها**، وقراءة عضو من حاويتها الثانية فأكثر تُسقط المفسّر (segfault). المشكلة تظهر بلا Container.TB أيضاً (حاوية تحوي مجموعة وتربط بها)، فهي في المفسّر نفسه ولم أعالجها هنا. الحاويات العادية تعمل.

الاختبار: `tests/print/container_tb11.rin`.

## `tmpl`: قوالب بكتل وشراكات (v13)

يوسّع محرّك `{{ }}` (انظر v11) بكتل منطقية وتكرار وشراكات:

| الصياغة | المعنى |
|---|---|
| `{{#if شرط}}..{{else}}..{{/if}}` | شرطي |
| `{{#unless شرط}}..{{/unless}}` | عكسه |
| `{{#each list}}..{{this}} {{@index}} {{@key}} {{@first}} {{@last}}..{{else}}..{{/each}}` | تكرار على مصفوفة أو خريطة، و`else` عند الفراغ |
| `{{> name}}` | شراكة: يُدرَج `#template.name` (أو `#tmpl.name`) |

- **الشرط:** `path` · `!path` · `path == "نص"` · `path != 3` · `path == other`. الخالي (`nil` `false` `0` `""` `[]` `{}`) كاذب.
- داخل `{{#each}}` حقول العنصر (إن كان خريطة) تُقرأ مباشرة (`{{name}}`)، وكذلك متغيّرات الجذر (`{{title}}`). `{{this.name}}` صريحة.
- **أسطر الوسوم المستقلة** (وسم كتلة وحده في سطره) تُحذف بمسافاتها وسطرها الجديد، فتخرج القوالب متعددة الأسطر نظيفة.
- أخطاء: كتلة غير مغلقة · `{{/x}}` لا تطابق · كتلة مجهولة · شراكة غير موجودة · عمق يتجاوز 16.
- **توجيه:** `#tmpl.name = "...";` مرادف `#template.name`.
- **أدوات:** `tmpl(text)` · `tmpl_strict` · `tmpl_with(text, extra)` · `tmpl_file(path)` (قالب من ملف، صارم) · `tmpl_file_with(path, extra)` · `render_to(name, path)` (يعرض قالباً مسمّى إلى ملف). وكل أدوات `tpl*` و`render_template*` تدعم الكتل والشراكات تلقائياً.

الاختبار: `tests/print/container_tb11b.rin`.

## الرسم في piano و indsin (v14)

كل أداة تُولَّد لها دوال رسم تعتمد على مكتبة **piano** (الرسم المتجهي SVG). تتطلّب `@import "piano";` في البرنامج **بعد** كتلة TB (الكتلة تبقى أول عبارة).

```kotlin
@Container.TB( ... @make.Shop )
@import "piano";

Shop.draw_print();                          // شجرة نصّية في الطرفية
Shop.draw_save("shop.svg");                 // بطاقة + خريطة روابط → ملف (.svg .puo .html)
let c = Shop.draw(460, "dark");             // لوحة piano (بطاقة فقط) — تُكمَّل بـ pn_* كأي لوحة
```
| الأداة | الناتج |
|---|---|
| `Tool.draw(w, theme)` | لوحة piano: بطاقة الأداة (رموز بأنواعها · دوال Rin · تواقيع C++ · روابط · قوالب · ملفات · مكتبات · اختبارات) |
| `Tool.draw_graph(w, theme)` | البطاقة + **خريطة روابط**: الأداة في الوسط، يسارها ما تستورده وتربطه، ويمينها ما تُصدّره (C++ · tmpl · tests · bench · tokens) |
| `Tool.draw_uri(w, theme)` / `draw_graph_uri` | data-URI لـ `<Image src=...>` داخل **indsin** |
| `Tool.draw_save(path)` | يحفظ الخريطة بالامتداد ويُرجع المسار |
| `Tool.draw_text()` / `draw_print()` | الشجرة النصّية / طباعتها |

والمكتبة نفسها (`lib/piano.og.rin/core/tool.zpp`، الجزء 14) لا تعتمد على TB: تقبل أي خريطة بشكل `describe()`:
`pn_tool(parent,x,y,w,d,o)` · `pn_tool_graph(...)` · `pn_tool_scene(descs,w,o)` · `pn_tool_uri` · `pn_tool_save` · `pn_tool_text` · `pn_tool_print`. خيارات: `theme title color size pad gap margin maxTokens maxCpp graph`.

`describe()` تضمّنت الآن `links` و`templates` لهذا الغرض.

**في indsin:** كتلة `<Rin>` يسبقها indsin بأسطر، فلا تصلح لتكون فيها كتلة TB (خطأ «يجب أن تكون أول عبارة»). ضع الأداة في ملفها واستوردها:
```kotlin
<Rin>
@import "examples/piano/tb_demo/shop_tool.rin";   // ملف يبدأ بـ @Container.TB(
@import "piano";
fun refresh() { art = Shop.draw_uri(340, theme); }
</Rin>
<Image src={art} width=340 />
```
- `#import` داخل الملف المستورد يُحلّ نسبةً **لجذر المشروع** (مجلد التشغيل) لا لمجلد الملف.
- الأمثلة: `examples/piano/17_container_tb.rin` (طرفية + حفظ) و`18_indsin_container_tb.rin` (واجهة indsin حيّة بأزرار تغيّر الرموز والثيم والعرض). الاختبار: `tests/print/container_tb12.rin`.
- بعد إضافة `core/tool.zpp` إلى `parts` في `disconom.json` شغّل `python3 tools/embed_piano.py` ليُضمَّن في المفسّر.

### `<ToolView>` في indsin (v15)
وسم جاهز كـ `<ContainerView>` لكن للأدوات: بطاقة حيّة فيها الاسم والإصدار والرموز بقيمها وأنواعها ودوال Rin وتواقيع C++ والروابط والقوالب والاختبارات.
```kotlin
<warp n={0} />
<Rin>
@import "examples/piano/tb_demo/shop_tool.rin";
fun bump() { Shop.set_token("tax", Shop.get_token("tax") + 0.05); n = n + 1; }
</Rin>
<ToolView name="Shop" tick={n} />
<Button onTap={bump()}>tax +0.05</Button>
```
- يقرأ الحقل `Tool.__tb` عبر `container.get(name, "__tb")` — أُضيف له: `types` (نوع كل رمز) · `rin_functions` · `template_names`.
- التركيب: طبّق `patches/indsin_toolview.patch` على `rin_indsin_tags.h` وملفات الاختبار/التوثيق (`patch -p1 < patches/indsin_toolview.patch`)، ثم تحقّق: `g++ -std=c++17 -I app/src/main/cpp tests/indsin_tags/tags_test.cpp -o /tmp/tags_test && /tmp/tags_test` (174/174). المثال: `examples/indsin_tool_view.rin`.

## الملفات
`rin_parser.cpp` (`containerTBBlock`) · `rin_parser.h` · `rin_interpreter.cpp` (`LinkStmt`) · `rin_extra_natives4.cpp` (`__tbCppLoad`/`__tbCppCall`) ·
الاختبار: `tests/print/container_tb.rin` (+ `tests/print/tb_lib/`).
