# توثيق Rin

## Rin 1.0.0

الهيكل الرسمي لتوثيق لغة وبيئة تشغيل Rin 1.x. جميع صفحات "اللغة" أدناه مترابطة
بروابط "انظر أيضاً" في نهاية كل صفحة — ابدأ من
[`language-reference.md`](./language-reference.md) للاطّلاع على خريطة الترابط
الكاملة بين كل المفاهيم.

### اللغة
- [`syntax.md`](./syntax.md) — القواعد النحوية العامة (فواصل، كتل، عوامل).
- [`block-frames.md`](./block-frames.md) — بداية الكتل ونهايتها: `{ }` أو `.end/…` وقواعد منع التعارض.
- [`language-reference.md`](./language-reference.md) — المرجع الشامل وخريطة ترابط كل المفاهيم.
- [`variables.md`](./variables.md) — `let`/`text`، مصفوفات، قواميس، نطاق.
- [`template-strings.md`](./template-strings.md) — النصوص القالبية: `` `مرحباً ${name}` ``.
- [`input.md`](./input.md) — إدخال المستخدم: `input` · `inputNumber` · `confirm` · `choose` — تستدعي enum وOOP والحاويات والمُدقِّقات (validator, target/key).
- [`control-flow.md`](./control-flow.md) — **الشروط** (`if`/`else`/`when`/`otherwise`/`plus.condition`/`match`/`case`)، الحلقات (`while`/`for`)، و`goal`/`achieve`.
- [`functions.md`](./functions.md) — `fun`/`return`، التكرار الذاتي (recursion).
- [`enums.md`](./enums.md) — `enum`: قوائم اختيار (options) مغلقة.
- [`objects.md`](./objects.md) — `@Object`، `.object("id")`، القاموس الحرفي.
- [`indsin_expansion.md`](./indsin_expansion.md) — Indsin Design System v2: توكنز، ثيمات، تجاوب، حركات، actions، مدقّق.
- [`oop.md`](./oop.md) — OOP الموسَّع (Rin 1.0): `interface` · `trait` · `abstract/final/override` · `static` · `private/protected` · `get/set` · عوامل سحرية · دوال `oop.*`.
- [`containers.md`](./containers.md) — `@container`، أقسام، ترجمات، مستندات NoSQL.
- [`container_storage.md`](./container_storage.md) — `@container.storage`: تخزين محلي في المتصفح (إعدادات، سلة تسوّق) يبقى بعد إغلاق الصفحة، في indsin2web وrinhtml.
- [`container_fetch.md`](./container_fetch.md) — جلب البيانات في الخلفية (`@container.api` + `baseUrl`، و`rin-fetch`): إشعارات، بحث فوري، أسعار عملات، مع تحديث الجزء المرتبط فقط.
- [`container_app.md`](./container_app.md) — `@container.app` / `@container.site`: اسم وإصدار وأيقونات ووصف وSEO لتطبيق أو موقع، مع `appHead/appManifest/appRobots/appSitemap/appPack` وحفظ الهوية داخل `.rcl`.
- [`table.md`](./table.md) — الجدول `@table`: حقول `rows`/`columns`/`style` وأعمدته كحقول، ودوال المستندات والحاويات الموجودة، وعائلة `#`، والتصدير `csv/json/md/html/txt`.
- [`json-interop.md`](./json-interop.md) — Rin↔JSON: استيراد ملفات JSON كوحدات، `json.into` (JSON→كائنات بفحص أنواع)، `stringifyStrict`، JSON Lines، أخطاء بموضع.
- [`slab.md`](./slab.md) — `slab.main()` وهوية الوحدة: حارس «الملف الرئيسي» وتشغيل دالة عند الرئيسي فقط.
- [`link-and-import.md`](./link-and-import.md) — `link` الحيّ (readonly/only/except/file) و`import` (as/`*`/إعادة التصدير) والمسارات النسبية.
- [`FILE_EXTENSIONS.md`](./FILE_EXTENSIONS.md) — امتدادات الأدوار الأربعة: `.rint` اختبارات · `.rinh` إعلانات · `.rinm` ماكرو · `.rind` بيانات (جزء من اللغة، مع `rin run/check/test`).
- [`field-head-ring.md`](./field-head-ring.md) — `<field…>` (حقول الحاوية ← جسم) و`<head.X>` (هوية التطبيق ↔ التصميم) و`<rin--g==>` (قائمة ← قالب) في صيغة الوسوم.
- [`cross-file-containers.md`](./cross-file-containers.md) — `use ... from` (English) — calling a container/UI element from another file.
- [`boat.md`](./boat.md)

### بيئة التشغيل
- [`runtime.md`](./runtime.md) — **المرجع الرسمي لوقت التشغيل**: البنية، نموذج التنفيذ، الضمانات، التحسينات، التضمين.
- [`runtime-hardening.md`](./runtime-hardening.md) — سجل تقوية المفسِّر.
- [`standard-library.md`](./standard-library.md) — دوال جاهزة (`lib/*.og.rin`).
- [`errors.md`](./errors.md) و[`ERROR_SYSTEM.md`](./ERROR_SYSTEM.md) — نظام التشخيص.
- [`storage.md`](./storage.md) — تخزين دائم.
- [`http.md`](./http.md) — شبكات.

### التنفيذ
- [`pipelines.md`](./pipelines.md) — عامل الأنابيب `|>`.
- [`RECKON.md`](./RECKON.md) — `reckon`: مفهوم حسابي بسطرين، مبني فوق `|>`.
- [`MAKE_UNIT.md`](./MAKE_UNIT.md) — `@make.(name)`، سياسة القدرات (`use`/`need`/`allow`/`deny`/`strict`).
- [`MAKE_MEDIA.md`](./MAKE_MEDIA.md) — `make.video` `make.audio` `make.api` `make.image.removeBg` `make.ocr`: فيديو وصوت وAPI وإزالة الخلفية وقراءة النص.
- [`TIME.md`](./TIME.md) — `time()` و`time.*`: لحظات وتنسيق ونصوص طبيعية وحساب وفروق ومناطق وتقويم هجري ومدد.
- [`previewkit.md`](./previewkit.md) — مكتبة `previewkit`: معاينة حيّة لملفات PDF وMarkdown وTypeScript/JavaScript/JSON (تلوين، هيكل، فحص، استخراج نص PDF عربي/RTL).
- [`rinflow.md`](./rinflow.md) — طبقة تنفيذ التدفّق المهيكل: `|>` و`@container.pipe` و`reckon` + شاشة RinFlow على أندرويد.

### الواجهة
- [`banner.md`](./banner.md)
- [`android.md`](./android.md)

### API
- [`api.md`](./api.md)

### البداية
- [`getting-started.md`](./getting-started.md)

### مراجع إضافية
- [`RIN_ELEMENTS.md`](./RIN_ELEMENTS.md) — دليل `@element.*` الكامل.
- [`events-effects.md`](./events-effects.md) — الأحداث والتأثيرات (محرك Indsin UI).
- [`container_advanced.md`](./container_advanced.md) · [`container_pro.md`](./container_pro.md) · [`container_sql.md`](./container_sql.md) — دوال الحاويات المتقدمة وRCSQL.
- [`container_zip.md`](./container_zip.md) — ضغط وفكّ ضغط الحاويات (`container.zip/unzip/pack`) وأدوات الأرشيف `zip.*` (ZIP/gzip حقيقي).
- [`container_blend.md`](./container_blend.md) — دمج الحاويات وتكوين ميزة جديدة منها: `container.blend` (حقول + مستندات + صفوف + ستايل) والوصفات `container.recipe/cook`.
- [`container_services.md`](./container_services.md) — حاوية الخدمات: `Services.bind/singleton/instance/alias/get/make/call/extend/tag` مع حقن تلقائي وكشف الدوران.
- [`autoload.md`](./autoload.md) — تحميل كسول للحاويات والمكتبات: `Autoload.dir/register/include/load` — يُحمَّل ملف الاسم عند أول إشارة إليه فقط (`.rin` و`.rcl`).
- [`container_magic.md`](./container_magic.md) — خُطّافات الأعضاء الغائبة للحاوية: `on get/set/has/drop/call/invoke` (حقول وأوامر ديناميكية، `C(args)`).
- [`container_sequence.md`](./container_sequence.md) — الحاوية تُفهرَس وتُعَدّ وتُكرَّر: `C[k]` · `C[k] = v` · `len(C)` · `contains(C, k)` · `for x in C` عبر `on index/store/count/each`.
- [`null_safe.md`](./null_safe.md) — السلامة من nil: `a?.b` · `a?.[i]` · `a?.(x)` (سلسلة اختيارية) · `a ?? b` (قيمة افتراضية كسولة) · `a ??= b`.
- [`slicing.md`](./slicing.md) — التقطيع: `a[i:j]` · `a[:j]` · `a[i:]` · `a[-2:]` للمصفوفات والنصوص.
- [`ring.md`](./ring.md) — رنّة `ring` (من اسم اللغة): `on ring "t" (v) { }` يستمع · `ring "t", v;` يرنّ · أنماط `"a.*"` · `once`.
- [`ring_buffer.md`](./ring_buffer.md) — حلقة Rin: مخزن دائري بسعة ثابتة `ring.new(n)` · `ring.add` · `ring.items` · `ring.last` · `ring.at(r, -1)`.
- [`nite_moje.md`](./nite_moje.md) — مكتبة `nite.moje`: ما كانت تنقصه اللغة (`enumerate` · `tryGet` · `deepEqual` · `snakeCase` · `transpose` · `windowed` · `once` …) في ملف استيراد واحد.
- [`EXTRA13.md`](./EXTRA13.md) — خمس إضافات بنمط Rin: `bytes.encode/decode` (بايتات مسمّاة)، `dur.*` (مدد زمنية)، `firstOf/lastOf/findKeyIf`، `utf8Trim/CapFirst/Pad`، و`state fixed`.
- [`indsin_template_concepts.md`](./indsin_template_concepts.md) — مفاهيم قوالب indsin: `<Match>/<Case>/<Default>` · `<Unless>` · فتحات مسمّاة `<Slot name>`+`<Fill>` · `<Prop>` (مطلوب/نوع/enum) · `...attrs`.
- [`loops.md`](./loops.md) · [`key_terms_and_builtins.md`](./key_terms_and_builtins.md) · [`number_builtins.md`](./number_builtins.md) — الحلقات، الشروط المبنية، دوال الأرقام.
- [`native-additions.md`](./native-additions.md) — الدوال الأصلية الجديدة (Rin 1.0).
- [`packages-and-interop.md`](./packages-and-interop.md) — المكتبات والحزم وجسر C++ وJSON واختبارات rintest.
- [`rdoc.md`](./rdoc.md) · [`rdoc-reference.md`](./rdoc-reference.md) — حاوية التوثيق rdoc.
- [`simple-style.md`](./simple-style.md) — Rin Simple Style.
- [`TOOLCHAIN.md`](./TOOLCHAIN.md) · [`TOOLCHAIN_UPGRADE.md`](./TOOLCHAIN_UPGRADE.md) — سلسلة أدوات Rin.
- [`VERSIONING.md`](./VERSIONING.md) — سياسة الإصدارات.
- [`container_zip.md`](./container_zip.md) — ضغط وفكّ ضغط الحاويات (`container.zip/unzip/pack`) وأدوات الأرشيف `zip.*` (ZIP/gzip حقيقي) وتكامله مع save/installation/loadInstalled/exportToFile.
- مكتبات Rin الرسمية: [`../lib/README.md`](../lib/README.md) (مُولَّد آلياً).
