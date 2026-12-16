# مكتبات indsin — `.inss` و `.inson`

مكتبة indsin حزمة قابلة لإعادة الاستعمال تضيف إلى واجهاتك **مكوّنات** (`<Define>`) و**أنماطاً** (`<Style>`) و**ثوابت** (`<Tokens>`)
و**ثيمات** و**تأثيرات** و**دوالَّ** — ويمكن كتابة أجزائها بأي من اللغات: **indsin · rin · css · cpp/C · c# · ts/js**.
تُحمَّل بوسم واحد:

```xml
<Use lib="acme" />                          <!-- بالاسم: يُبحث في مجلد الملف ثم libs/ ثم --lib-path ثم INDSIN_LIB_PATH -->
<Use src="./libs/acme.inson" />             <!-- أو بالمسار -->
<Import src="acme.inss" />                  <!-- مقبول أيضاً: امتداد .inss/.inson يعني مكتبة (استيراد Rin العادي لا يتأثر) -->

<AcmePill label="Hi" />   <Card class="acme_hero" />   <Text>{acme.slug(title)}</Text>
```

## الامتدادان

| الامتداد | الاسم | الصيغة | يناسب |
|---|---|---|---|
| `.inss` | Indsin **S**ource | وسوم indsin (نفس لغة الواجهات) + وسوم رأس المكتبة | مكوّنات وأنماط تكتبها كما تكتب الواجهة |
| `.inson` | Indsin **O**bject **N**otation | JSON (يقبل `//` و`/* */` والفاصلة الأخيرة والمفاتيح بلا اقتباس) | بيان المكتبة والبيانات والمصادر متعددة اللغات؛ سهل التوليد آلياً |

الاثنان يُنتجان النموذج نفسه ويقبلهما `<Use>` بالتساوي، ويمكن خلطهما: مكتبة `.inson` قد تذكر جزءاً `.inss` (انظر `examples/indsin_libs/acme/`).
> هذا التقسيم (نصّ وسوم ⇄ JSON) اخترتُه لأن الطلب سمّى الامتدادين دون تحديد دور كل منهما؛ إن أردت دوراً مختلفاً فالتغيير محصور في `rin_indsin_lib.h`.

## `.inss`

```xml
<Library#acme version="1.2.0" title="Acme UI" license="MIT" />   <!-- مطلوب، مرة واحدة -->
<Require lib="other" version=">=1.0 <2" />                       <!-- اعتماد (يُحمَّل أولاً)، والقيد اختياري -->

<Tokens acmeBrand=#6C5CE7 />
<Style#acme_card radius=16 padding=14 />
<Define#AcmePill label="pill"> <Row><Text>{label}</Text></Row> </Define>
<Effect#pop frames="from{opacity:0} to{opacity:1}" duration=300 />
<Fun#shout params="s"> return upper(s) + "!"; </Fun>

<Native lang="rin" src="rin/acme.og.rin" />
<Native lang="cpp" src="native/acme.cpp" exports="slug,hash" />
```
وسوم الرأس (`Library` · `Require` · `Native`) تُنزَع من النص؛ الباقي يُحقَن كما هو قبل مصدر المستخدم، فتعريفك لنفس الاسم يغلب تعريف المكتبة.

## `.inson`

```jsonc
{
  "name": "acme", "version": "1.2.0", "title": "Acme UI", "license": "MIT",
  "requires": { "other": ">=1.0" },
  "tokens":     { "acmeBrand": "#6C5CE7" },
  "styles":     { "acme_card": { "radius": 16, "padding": 14 }, "acme_hero": { "extends": "acme_card", "bg": "{acmeBrand}" },
                  "for:Button": { "radius": 10 } },                       // for:النوع = <Style for="النوع">
  "components": { "AcmeTitle": { "props": { "text": { "default": "", "required": true, "type": "string" } },
                                 "body": "<Text>{acme.slug(text)}</Text>" } },
  "themes":     { "AcmeNight": { "primary": "#A29BFE", "background": "#0B1020" } },
  "effects":    { "pop": { "frames": "from{scale:.8} to{scale:1}", "duration": 300 } },
  "functions":  { "shout": { "params": "s", "body": "return upper(s) + \"!\";" } },
  "sources":    [ { "lang": "css", "path": "acme.css" }, { "lang": "rin", "path": "rin/acme.og.rin" } ]
}
```
قيمة نصية على شكل `{…}` تُمرَّر كتعبير، و`#hex` كلون، وغيرها كنص مقتبس؛ الأرقام والمنطقيات كما هي.

## ما الذي تُسهم به كل لغة

| اللغة | الملفات | تُسهم بـ | أين تعمل |
|---|---|---|---|
| **indsin** | `.inss` `.inson` | مكوّنات، أنماط، ثوابت، ثيمات، تأثيرات، `<Fun>` | كل المضيفين **والويب** |
| **rin** | `.rin` `.og.rin` أو `"import": "اسم مكتبة Rin"` | منطق Rin (دوال عامة بأسمائها، مثلاً `acme_greet`) | الأصلي (أندرويد/سطح المكتب/CLI). **لا تُضمَّن في الويب** (`@import` غير مدعوم هناك) — للويب استعمل `<Fun>` أو js |
| **css** | `.css` | يُحوَّل إلى `<Style>`/`<Tokens>` للمحرّك الأصلي، ويُحقَن **كما هو** في CSS صفحة الويب | الاثنان |
| **cpp / C** | `.cpp` | دوال أصلية `lib.fn(...)` عبر `rin_indsin_plugin.h` | الأصلي (والـ WASM إن بُني معه) |
| **c#** | `.cs` | دوال أصلية عبر `IndsinLibrary` (`bindings/dotnet`) | مضيف .NET |
| **ts / js** | `.ts` `.js` | دوال لصفحة الويب `Indsin.defineLibrary(...)` | **الويب فقط** |

لجعل `acme.slug(x)` تعمل على الأصلي والويب معاً: اكتب النسخة C++ (`native/`) ونسخة js (`web/`) بالأسماء نفسها — وهذا ما يفعله المثال
(`hash("abc")` يعطي `193485963` في الاثنين). دالة مستدعاة وهي غير متاحة على المنصة الحالية تظهر نصّاً (`acme.hash(abc)`) ولا توقف العرض، لذا
استعمل `indsinlib check` لاكتشاف ذلك.

### CSS → indsin
| CSS | indsin | | CSS | indsin |
|---|---|---|---|---|
| `:root{--x:#fff}` | `<Tokens x=#fff/>` | | `border-radius` | `radius` |
| `.card{…}` | `<Style#card …/>` (والفئة `acme-chip` تُطابق `acme_chip`) | | `padding` | `padding` (القيمة الأولى) |
| `button{…}` `input` `p` `span` `label` `h1-h6` | `<Style for="Button">…` | | `gap` · `width` · `height` | كما هي (`100%`=`full`) |
| `background`/`-color` · `color` | `bg` · `color` (`var(--x)` ⇒ `{x}`) | | `font-size` · `font-weight` · `text-align` | `size` · `weight` · `align` |
| `linear-gradient(135deg,#a,#b)` | `gradient="#a,#b,135"` | | `opacity` · `border` · `border-color` | `opacity` · `border` · `borderColor` |
| `box-shadow` | `elevation` (xs…xl حسب التمويه) | | غير ذلك (`margin`، `:hover`، `@media`، محدّدات مركّبة) | **تحذير** — يبقى في CSS الويب فقط |

## الدوال الأصلية (cpp / C / C#)

ABI مستقر (v1) في `app/src/main/cpp/indsin/rin_indsin_plugin.h`: الوسائط والنتيجة **JSON**، فلا ذاكرة مشتركة.

```cpp
#include "rin_indsin_plugin.h"
using namespace indsin::plugin;
INDSIN_PLUGIN_MODULE("acme") {                       // ديناميكي (مكتبة مشتركة)؛ للساكن: INDSIN_PLUGIN_STATIC(acme)
    lib.str1("slug", slugify)                        // نص → نص
       .num1("clamp01", clamp01)                     // رقم → رقم
       .fn("hash", [](const Args& a) { return jnum(h(argStr(a, 0))); })
       .fn("fail", [](const Args&) -> std::string { throw Error{"boom"}; });   // الخطأ يصل Rin: 'acme.fail': boom
}
```
* **ساكن** (يُترجَم مع التطبيق): الطريقة الوحيدة على أندرويد. أضف الملف بـ `indsin_add_static_plugin(rinengine acme_native.cpp)`.
* **ديناميكي** (سطح المكتب/CLI): `indsinlib build acme` يبني `.so`. **تحميله ينفّذ شيفرة**، فهو معطَّل حتى تسمح صراحةً:
  `INDSIN_ALLOW_NATIVE=1` أو `--allow-native` أو `rin_indsin_lib_allow_native(1)`. بدونه يظهر تحذير وتبقى الدوال غير متاحة.
* **C#**: `bindings/dotnet/Indsin.Library.cs` — `class AcmeCs : IndsinLibrary` ثم `new AcmeCs().Install()` قبل إنشاء الجلسة؛ يمرّ عبر `rin_indsin_lib_register_fn`.
  > لم أتمكّن من تجميع الملف (لا يوجد .NET SDK في بيئة التطوير)؛ مسار التسجيل نفسه (`hostRegisterFn`) مُختبَر من C++ لكن غلاف C# غير مُجمَّع — شغّل `dotnet build bindings/dotnet` أولاً.

## ts / js (الويب)

```ts
Indsin.defineLibrary("acme", { functions: { slug(s: string) { … } }, onReady() { … } });
```
`Indsin` متغيّر تمرّره الصفحة، والأنواع في `bindings/typescript/indsin-lib.d.ts`. تعريفات المكتبة الواحدة من عدة ملفات تُدمَج (اللاحق يغلب).
مصدر `ts` يحتاج ناتجاً مبنياً (`"out": "dist/acme.js"`)؛ `indsinlib build` يستدعي `tsc`. ثم تتوفّر `acme.fn(...)` في تعابير الصفحة تلقائياً.

## الإصدارات والاعتماديات
`>=1.2` `>1` `<=2` `<2` `=1.0.0` `^1.2.0` (نفس الرئيسي) `~1.2.0` (نفس الثانوي) `*`، وعدة قيود بمسافة. تُحمَّل الاعتماديات أولاً، وعدم تحقّق القيد أو الاعتماد
الدائري خطأ بسطر وسم `<Use>`. المكتبة تُحمَّل مرة واحدة لكل ملف حتى لو ذُكرت من أكثر من مكان.

## الأداة `indsinlib`
```
indsinlib new NAME [--json] [--dir D]    هيكل مكتبة (rin/cpp/js) ·  check LIB [--allow-native]  فحص + تحذيرات (رمز 1 عند خطأ)
indsinlib info LIB   JSON بالمحتوى       ·  css FILE.css  تحويل CSS ويطبع التحذيرات  ·  build LIB   tsc + g++ -shared
```
`indsinc` و`indsin2web` يقبلان `--lib-path DIR` و`--allow-native`. للمضيفين: `rin_indsin_lib_set_base_dir/add_path/allow_native/register_fn/state_json/info_json` في `rin_indsin_c_api.h`.

## قيود معروفة
* داخل `.inss` تُسطَّح الوسوم في سطر واحد (حتى تبقى أرقام أسطر مصدرك صحيحة)، لذا في `<Fun>`/`<Rin>` اختم كل عبارة بـ `;`؛ التعليقات `//` في بداية السطر أو بعد مسافة تُزال، ومنطق أكبر الأفضل وضعه في ملف `.rin`.
* أخطاء داخل جسم مكوّن المكتبة تُنسَب لسطر استعماله لا لسطره في المكتبة.
* أسماء الأنماط في وسوم indsin لا تقبل `-`؛ المحوّل يبدّلها بـ `_` ويقبل `class="acme-chip"` أيضاً.
* لا حماية من تعارض اسم مكوّن بين مكتبتين: الأحدث تحميلاً يغلب.

المثال الكامل: `examples/indsin_libs/` (`demo.rin` + مكتبة `acme` بكل اللغات) · الاختبار: `bash tests/indsin_lib/run.sh`.
