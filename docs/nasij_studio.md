# Nasij في RinStudio — تطوير محرّك indsin الأصلي

RinStudio يعرض indsin عبر المحرّك الأصلي (C++ ← JNI ← `RinEngine`). كل ما يلي يعمل داخله بلا تغيير في رسم Kotlin،
لأن العناصر الجديدة **مركّبة** من عناصر المحرّك الموجودة (تُوسَّع وقت الترجمة) والتحكّم من Rin يمرّ على نفس إعادة التخطيط والرسم.

## 1) «Rin هي JS لـ indsin» داخل الجلسة الحيّة
`document.byId/query/queryAll/ready` · `element.get/set/on/off/append/remove/clear/children/query` · `ui(kind, props, children)`.
المعالجات `element.on(el, "tap"|"longpress"|"doubletap"|"hover"|"leave", fun(ev){…})` تُشغَّل من نقر المستخدم في المعاينة، وأي تغيير
في الشجرة يُعيد التجزئة والتخطيط فوراً. التفاصيل والمثال: [indsin_dom.md](indsin_dom.md) · `examples/indsin_dom_native.rin`.

## 2) حزمة Nasij المركّبة (6 مكوّنات، جاهزة بلا `<Define>`)
| المكوّن | الاستعمال |
|---|---|
| `NumberStepper` | `<NumberStepper value={qty} min=0 max=10 step=1 />` — الزرّان يتعطّلان عند الحدّين |
| `Segmented` | `<Segmented value={plan} a="Free" b="Pro" c="Team" />` (حتى 5) |
| `Gauge` | `<Gauge value={x} max=100 unit="%" label="Load" />` (حلقة تقدّم) |
| `Dot` | `<Dot tint=success label="online" />` |
| `Bubble` | `<Bubble from="me" text="Hi" time="12:30" name="…" />` |
| `Calendar` | `<Calendar value={day} view={vw} ws=0 />` — `value`="YYYY-MM-DD"، `view`="YYYY-MM" (خلايا warp)، تنقّل بين الأشهر والسنوات |
تُعرَّف في `builtinPrelude()` وتُحقَن **فقط** إن استُعملت (أرقام الأسطر لا تتغير)، وتعريف المستخدم لنفس الاسم يغلبها. `Calendar` يحقن دوال Rin صغيرة (`calDow`…) عند استعماله.
المثال: `examples/nasij_native_pack.rin`.

## 3) فهرس المكوّنات لـ RinStudio
- C++: `indsin::tags::builtinComponentsJson()` ← `rin_indsin_components_json()` (يُستخرج من المقدّمة نفسها فلا ينحرف عنها).
- JNI: `RinEngine.builtinComponentsJson()` ← `indsinComponentsJsonNative`.
- Kotlin: `IndsinDesignSystem.composedComponents()` يعيد `IndsinComposedComponent(name, group, slot, props)` و`.snippet()` لإدراج هيكل الوسم من لوحة المحرّر أو الإكمال التلقائي.
- المحرّر: `RinSyntaxHighlighter` يلوّن أسماء الحزمة ودوال `document`/`element`/`ui`.
- في المشغّل: `printf 'components\nquit\n' | rin_indsin_run session app.rin 400`.

## 4) جسر Rin ⇄ warp والمؤقّتات والأحداث (جديد)
دوال Rin كانت تقرأ الواجهة وتعدّلها لكنها **لا تكتب خلايا warp** (التعيين داخل `fun` يغيّر متغيّر Rin لا الخلية). الآن:
| الدالة | الوظيفة |
|---|---|
| `warp.get("n")` · `warp.set("n", v)` · `warp.toggle("n")` · `warp.has("n")` · `warp.names()` | قراءة/كتابة خلايا warp؛ `set` يعيد تقييم كل خاصية تقرؤها ويظهر في `changed` |
| `document.every(300ms, fn)` · `document.after(…)` · `document.cancel(id)` | مجدوِل `timers.*` نفسه، يُنبَض مع tick المضيف، والدالة قد تستعمل `warp.set` و`element.*` |
| `element.on(field, "input", fun(ev) { ev.value })` | يُطلَق عند كل تعديل نص في حقل (`set_input`) |
أخطاء Rin (document.ready / مؤقّت / معالج) تصل الآن إلى المضيف في حقل **`domError`** بغلاف الجلسة (مرة واحدة) بدل أن تُهمَل.
المثال: `examples/indsin_dom_warp_native.rin`.
> كلمات محجوزة تعلّمتها بالاختبار: لا تسمِّ خلية `show`، ولا معاملاً `text` أو `ms` في دالة Rin.

## 5) أربعة مكوّنات أصلية إضافية (الإجمالي 10)
| المكوّن | ملاحظة |
|---|---|
| `Clock` | `<Clock format="HH:mm:ss" />` — تُحقَن خلية `clock` الحيّة تلقائياً (تتحدّث كل ثانية) |
| `Countdown` | `<Countdown to={deadline} format="ms\|hms" />` — `to` = لحظة بالميلي ثانية (`time.ms() + 90000`) |
| `Markdown` | سطر لكل كتلة: `#` `##` `-` `>` وإزالة `**` و`` ` ``، حتى 40 سطراً (نص عادي، بلا خط غامق فعلي) |
| `Toast` | `<Toast show={flag} text="Saved" tint=success />` يُغلق باللمس؛ للإغلاق الآلي `document.after(3000, fun() { warp.set("flag", false); })` |
المثال: `examples/nasij_native_time.rin`.

## ما اختُبر وما لم يُختبر
بُني المحرّك الأصلي وشُغِّلت الأمثلة عبر `rin_indsin_run` (نقر/تنقّل/تعطيل/حدود/كتالوج). **لم يُترجَم كود Kotlin ولا بُني APK** (لا Gradle/SDK هنا)؛
تعديلات Kotlin صغيرة ومعزولة (`RinEngine.kt` · `IndsinDesignSystem.kt` · `RinSyntaxHighlighter.kt`) وتحتاج بناءً عادياً للتأكد.
**حدود:** `domError` يصل في JSON لكن لوحة Kotlin لا تعرضه بعد (يلزم ربط في `IndsinSessionEvents`)؛ التحديث الساخن يعيد بناء الشجرة فتضيع تعديلات DOM؛ `Copy` و`Typewriter`/`Otp` الرقمي بنمط الويب غير مركّبة أصلياً (لها `OtpBoxes` وtextfx الأصليّان).
