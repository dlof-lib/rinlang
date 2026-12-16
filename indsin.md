# Indsin — Interface Design

`indsin` هو الاسم الموحَّد لكل ما كان يُعرَف سابقاً باسم "Loom": محرّك عرض الواجهات
(rendering engine) في Rin، بكل مضيفيه الثلاثة (أندرويد، سطح المكتب، CLI). الاسم
اختصار لـ **Interface Design**، ويحلّ محل الاستعارة القديمة "النَّسج" كعنوان موحَّد
لكل طبقات تنفيذ الواجهة، بحيث يصبح كل ما يخصّ الـ UI في المشروع تحت مظلّة واحدة
بدل تعدّد الأسماء (Loom / Fabric / Loomtime...).

## ما الذي يغطّيه indsin

`indsin` هو طبقة **التنفيذ (runtime)** التي تُحوّل مفاهيم اللغة الوصفية —
`@element` / `@loop` / `@container` (انظر [`docs/containers.md`](./docs/containers.md)
للدليل الكامل، و[`docs/RIN_ELEMENTS.md`](./docs/RIN_ELEMENTS.md) لكتالوج
`@element.*` كاملاً) —
إلى شجرة عناصر مقاسة (measured tree)، ثم إلى عمليات رسم (paint ops)، ثم إلى بكسلات
فعلية على الشاشة. اللغة نفسها لا تتغيّر: `@element.button`، `@loop`، `on.x.click=`
كلها كما هي. ما تغيّر هو اسم المحرّك الذي يُنفِّذها والمكوّنات المبنية عليه.

### `@element` كجذر شاشة مستقل

`@element` كان يعمل فقط متداخلاً داخل `@view` (أو `@loop`) — أي برنامج يحتوي على
`@element` وحده بدون `@view`/`@loop` كان يفشل بخطأ "no top-level ... root found"،
رغم أن المحرّك (`buildFabric`/`layout`/`paint`) لا يميّز أصلاً بين عنصر من نوع
`role=VIEW` وآخر من نوع `role=ELEMENT` عند بناء الشجرة أو قياسها أو رسمها — التمييز
كان فقط في *اختيار الجذر*. الآن `pickRootFromProgram()`
(`rin_indsin_pipeline.h`) يقبل `@element` كجذر شاشة مستقل عند غيابِ أي `@view`/`@loop`
على المستوى الأعلى، مع حفظ الأولوية الكاملة لـ`@view`/`@loop` عند وجودهما معًا (سلوك
قديم لم يتغيّر). `sanitizeElements()` تبقى تُطبَّق كما هي — كون العنصر جذرًا لا يمنحه
تنسيقًا بصريًا مدمجًا لم يكن يملكه أصلاً؛ يبقى "وظيفيًا بحتًا" حتى وهو الشاشة كاملةً.

| الطبقة | الموقع | ملاحظات |
|---|---|---|
| المحرّك الأساسي (C++) | `app/src/main/cpp/indsin/` | `rin_indsin_layout.h`, `rin_indsin_paint.h`, `rin_indsin_strand.h`, `rin_indsin_needle.h` (hit-test)، `rin_indsin_shuttle.h` (hot-reload)، إلخ. الواجهة العامة المستقرة: `rin_indsin_c_api.h/.cpp`. |
| أندرويد (Kotlin) | `app/src/main/java/com/dlof/rinlang/Indsin*.kt` | `IndsinFabricView` (المُصيِّر)، `IndsinPreviewActivity`/`IndsinPreviewManager` (المعاينة الحيّة)، `IndsinViewTracer`. مربوطة بالمحرّك عبر `RinEngine.IndsinSession` (JNI). |
| سطح المكتب | `tools/rin_indsin_desktop.cpp` | نافذة X11 حقيقية فوق نفس مسار الرسم (`rin_indsin_session_render_rgb`). |
| معاينة حية لكل المنصات | `tools/indsin-live/` | خادم + عميل متصفح فوق نفس المحرّك (ويندوز/ماك/لينكس/هاتف/VS Code) — [`docs/indsin_live_preview.md`](./docs/indsin_live_preview.md). |
| CLI | `tools/rin_indsin_run.cpp` | يُخرج JSON (fabric + paint ops) لأي ملف `.rin`، بلا أي واجهة رسومية — مفيد للاختبار والـ CI. |

هذه المضيفة الثلاثة (أندرويد/سطح المكتب/CLI) تُشغِّل **نفس** مسار القياس والرسم في
المحرّك — لا يوجد تكرار أو إعادة تنفيذ منطق لكل منصّة.

## المصطلحات الداخلية

المصطلحات الاستعارية الداخلية للمحرّك (Strand، Needle، Shuttle، Warp، Fabric) بقيت
كما هي — هذه أسماء لبُنى داخل `indsin` نفسه (شجرة القياس، البحث بالإحداثيات،
إعادة التحميل الحيّ، حالة التفاعل، شجرة العرض الناتجة) وليست أسماء بديلة للمحرّك
ذاته. `indsin` هو الاسم الوحيد للمحرّك/الماركة؛ وما دونه تفاصيل تنفيذ داخلية.

## خريطة إعادة التسمية (للمُساهمين)

| القديم | الجديد |
|---|---|
| `Loom` (كاسم للمحرّك) | `Indsin` |
| `Loomtime` | `Indsintime` |
| `LoomSession` / `loomSession*Native` | `IndsinSession` / `indsinSession*Native` |
| `LoomFabricView` | `IndsinFabricView` |
| `LoomPreviewActivity` / `LoomPreviewManager` | `IndsinPreviewActivity` / `IndsinPreviewManager` |
| `rin_loom_*.h/.cpp` | `rin_indsin_*.h/.cpp` |
| `app/src/main/cpp/loom/` | `app/src/main/cpp/indsin/` |

## انظر أيضاً
- [`docs/oop.md`](./docs/oop.md) §12 — ربط كائنات OOP بخلايا Warp (`oop.bindWarpTwoWay` / `oop.bindView`) وبحقول الحاويات.
- [`docs/containers.md`](./docs/containers.md) — `@container`، `@element`، `@loop` بالتفصيل.
- [`docs/RIN_ELEMENTS.md`](./docs/RIN_ELEMENTS.md) — كتالوج `@element.*` الكامل.
- [`docs/language.html`](./docs/language.html) — "جولة في لغة Rin": جولة عامة في اللغة
  من المتغيّر الأول إلى الحاوية الكاملة (لم يكن يغطي `@element`/`@loop` قبل هذا
  الملف — `docs/containers.md` أعلاه هو المكمِّل له لهذا الجزء تحديدًا).

## المعاينة الصحيحة (Preview) — ما الذي تغيّر

المعاينة الأصلية (`rasterizeToBuffer`) كانت ترسم كل حرف كشرطة وتتجاهل `radius`، وكان الجذر يتقلّص
حول محتواه. الآن:

| الموضوع | السلوك الجديد |
|---|---|
| جذر الشاشة | `Strand::screenRoot` يُضبَط من المضيف (C API): الجذر يملأ عرض الـ viewport، و`Column` الجذر يمدّ أبناءه افتراضياً (`align="stretch"`). أي `Column` آخر يبقى `left` كما كان. |
| `align="stretch"` / `valign="stretch"` | تعمل فعلياً (كانت تتخطى الإزاحة فقط): الابن يأخذ كامل عرض/ارتفاع الحاوية ما لم يحدّد `width=`/`height=`. `Card` الممدود يمرّر العرض لأبنائه. |
| كاش التخطيط | مفتاح الكاش يشمل `minW/minH` وليس `maxW/maxH` فقط. |
| `DrawCommand` (نص) | حقول جديدة: `fontSize`، `align` (0 بداية/1 وسط/2 نهاية)، `bold`، `singleLine` — تُملأ في `Dye::paintInto`، وتظهر في JSON الخاص بـ paint (`fontSize/align/bold/singleLine`، و`start/sweep` للأقواس). |
| المُرسِم الأصلي | حواف ناعمة، `radius` للتعبئة والإطار، `STROKE_ARC`، ونص حقيقي (خط 5x7 لـ ASCII، `rin_indsin_font.h`) مع لفّ الأسطر و"…" وتوسيط الأزرار. العربية/CJK/الإيموجي تُرسَم كأشرطة "هيكلية" (لا تشكيل بلا اعتماديات). |
| معاينة HTML | `rin_indsin_session_export_html()` (`rin_indsin_html.h`): نفس خطة الرسم لكن النص يضعه المتصفح، فالعربية وRTL والإيموجي صحيحة. هذا هو المسار الدقيق للنصوص غير اللاتينية. |
| ألوان | `bg=` بديل صريح للتعبئة (يتقدّم على `color=` الذي يصبح لون نص الزر)، و`textColor=` لنص الزر. |
| `onTap` | قيم warp المنطقية تعود للمفسّر كـ bool حقيقي (كانت نصّاً "false" = صادقاً، فيفشل `open = !open` و`if (flag)`). |
| اللغة | `show(x)` في موضع تعبير (`onTap=show(dialogOpen)`) لم تعد تُحلَّل كـ `print`. |
| المفسّر | إصلاح segfault في `mask*` (التقاط مرجع لـ lambda محلّي بعد انتهاء نطاقه). |

أداة سطر الأوامر: `tools/rin_indsin_preview.cpp`
```
rin_indsin_preview file.rin --width 390 --png out.png --html out.html --tap 60,160
```
الاختبار: `tools/test_indsin_preview.cpp`. قوالب المشاريع الخمسة (آلة حاسبة/مدونة/أزرار/معرض/ويب فيو)
موجودة كملفات في `examples/indsin_templates/` ومولَّدة من `ProjectManager.kt`.

## التوسعة الاحترافية (Design System v2)

توكنز موسَّعة (elevation/z/breakpoints/duration/opacity)، ثيمات جديدة (HighContrast وSepia وForest وRose)،
مولّد ثيم من لون واحد مع فحص WCAG، تصميم متجاوب بلاحقات `_md/_lg`، حركات متتابعة `stagger=`،
8 actions جديدة، مدقّق إمكانية الوصول، وواجهة استعلام للشجرة — راجع
[`docs/indsin_expansion.md`](./docs/indsin_expansion.md) والمثال `examples/samples/indsin_system_demo.rin`.


---
## Rin كأساس لقيم الخصائص (جديد)
قيم خصائص `@view` تُقيَّم الآن بمفسّر Rin الحقيقي: متغيرات `let`، دوال أصلية و`fun`، مقارنات و`and/or/!`، فهرسة، `Set`،
ودوال `indsin.*` لنظام التصميم. التفاصيل والقيود (حارس النقاء): [docs/indsin_rin.md](docs/indsin_rin.md).

---
## اختيار الوسائط ورفعها (جديد)
`pickMedia` / `uploadMedia` / `clearMedia` / `removeMedia` مع خلايا حالة وتقدّم — راجع [docs/indsin_media.md](docs/indsin_media.md).

---
## صيغة الوسوم `<>` (جديد)
يمكن كتابة الواجهات بأقواس الزاوية: `<Column#root gap=16> … </Column>`، `<Text>Count: {n}</Text>`، `<warp n={0} />`. تُترجَم
إلى لهجة `@view` قبل التحليل فتعمل مع كل المضيفين دون تغيير — راجع [docs/indsin_tags.md](docs/indsin_tags.md).

---
## حرية التصميم: الحجم والألوان وخلفية الشاشة (جديد)
`<Screen size=phone bg=#0B1020>` لحجم الشاشة ولونها، خلفية افتراضية من المضيف (`rin_indsin_session_set_default_background`)،
أحجام نسبية (`half`، `60vw`، `aspect="16:9"`)، وثيم كامل من لون واحد `<Palette seed=#6C5CE7 dark />` — راجع
[docs/indsin_design_freedom.md](docs/indsin_design_freedom.md).

---
## Effects Studio: إنشاء التأثيرات الحركية (جديد)
تأثيرات مخصّصة بـ keyframes ومعادلات رياضية وألوان وتوهّج، تُعرَّف بـ `<Effect>` / `@effect` / `indsin.defineEffect()` وتُشغَّل
بالدخول والإيماءات وتغيّر القيم ومن Rin — وتُطبَّق على الرسم دون تعديل الـFabric (إصلاح انجراف الإزاحة القديم). راجع
[docs/indsin_effects.md](docs/indsin_effects.md) والمثال `examples/samples/indsin_effects.rin`.

---
## جسر Rin ⇄ indsin بالأقواس `<< >>` (جديد)
`<<user.name>>` ربط بيانات Rin، `<<print a, b>>` طباعة، `<<run report(n)>>` استدعاء دالة Rin وعرض ما تطبعه، و`<<if>>` / `<<each list as it>>`
لشروط وقوائم من بيانات Rin؛ وindsin يرسم الواجهة. دوال Rin الجديدة `captureOutput` / `capture` / `indsin.run`. راجع
[docs/indsin_bridge.md](docs/indsin_bridge.md) والمثال `examples/samples/indsin_bridge.rin`.

---
## القوائم القابلة للفتح والإغلاق (جديد)
`Accordion` و`ExpandableList` و`TreeView` و`NestedList` — تتوسّع إلى عناصر حقيقية مرتبطة بخلايا warp، مع `accordion()/expandAll()/collapseAll()`. راجع
[docs/indsin_collapsible.md](docs/indsin_collapsible.md) والمثال `examples/samples/indsin_collapsible.rin`.

---
## مصادر الصور (جديد)
`src`/`srcset`/URL/RemotePath/LocalPath/Base64/DataURI/Blob + `uploadImage()`/`downloadImage()` — راجع [docs/indsin_image_sources.md](docs/indsin_image_sources.md).

---
## الترجمة إلى الويب (جديد)
`tools/indsin2web.cpp` مترجم رسمي يحوّل أي واجهة Indsin (وسوم أو `@view`) إلى صفحة HTML/CSS/JS تفاعلية مستقلة
فوق نفس `desugar` والـ lexer/parser — راجع [docs/indsin2web.md](docs/indsin2web.md).

---
## أداة واحدة: `scripts/indsin`
كل أدوات Indsin خلف أمر واحد بدل أسماء متفرقة (`rin_indsin_preview`, `indsinc`, `indsin2web`, `indsin-live`…):

| الأمر | يفعل | المصدر |
|---|---|---|
| `indsin web f.rin -o f.html` | ترجمة إلى HTML/CSS/JS تفاعلي | `tools/indsin2web.cpp` |
| `indsin check f.rin [--strict]` | فحص وتحذيرات التغطية | نفسه |
| `indsin tags f.rin` | عرض لهجة `@view` الناتجة من الوسوم | `indsin/rin_indsin_tags.h` |
| `indsin preview f.rin --png o.png` | معاينة من المحرّك الأصلي | `tools/rin_indsin_preview.cpp` |
| `indsin live` · `indsin desktop` | معاينة حيّة · نافذة X11 | `tools/indsin-live/` · `tools/rin_indsin_desktop.cpp` |
| `indsin test` | اختبارات المترجم | `tests/indsin2web/` |

الاسم الوحيد للمحرّك والماركة هو **Indsin**؛ لم يبقَ "Loom" إلا في جدول إعادة التسمية أعلاه وسكربت تنظيف CI (`delete_loom.sh`).

---
## عرض بيانات الـ container (جديد)
`<ContainerView name="inv" tick={n} />` يرسم بطاقة حيّة ببيانات أي container (حقول/جدول/مستندات)، وpiano يرسمها SVG ويطبعها نصّاً
(`pn_container_scene` / `pn_container_print`). راجع [docs/indsin_tags.md](docs/indsin_tags.md) (§ContainerView) و[docs/PIANO.md](docs/PIANO.md) والمثال `examples/indsin_container_view.rin`.

`<ToolView name="Shop" tick={n} />` يرسم بطاقة حيّة لأداة `@Container.TB` (رموز بأنواعها · دوال · C++ · روابط · قوالب · اختبارات). راجع [docs/indsin_tags.md](docs/indsin_tags.md) (§ToolView) والمثال `examples/indsin_tool_view.rin`.

---
## Rin يُحرّك الواجهة ويستجيب للمستخدم (جديد)
`lib/indsinlive.og.rin` (مضمَّنة): أحداث (`ilOn/ilEmit/ilThrottle/ilDebounce`)، ونماذج بتحقق ودورة إرسال (`ilForm/ilFormSubmit`)، ومحتوى يتحدّث بلا إعادة
تحميل بفرق مفتاحي `add/remove/move/update` (`ilRegion/ilUpdate/ilLoad/ilOptimistic`)، وحركة (`ilAnim/ilPreset/ilSequence`) تكتب في خلايا `warp`.
راجع [docs/indsin_live.md](docs/indsin_live.md) والمثال `examples/samples/indsin_live.rin`. (غير `indsin live` أداة المعاينة الحيّة.)

---
## Rin هي JS لـ indsin (جديد)
`document` وعناصر قابلة للتحكم (`el.text`, `el.on("tap", …)`, `append`, `remove`)، `<Rin defer>`/`<Rin src>`، `ready()`، تفويض أحداث، ومكوّنات تعرّفها دوال Rin، واستيفاء `{expr}` في نص الوسوم — راجع [docs/indsin_dom.md](docs/indsin_dom.md) والمثال `demo/rin-dom.html`.

---
## Nasij · نسيج — الاسم الجديد (جديد)
indsin صار يُسمّى أيضاً **Nasij (نسيج)** (الاسمان يعملان)، مع 13 عنصراً جديداً و`<Define>`/`<Slot>`/`<If>`/`<Include>` — راجع [docs/nasij.md](docs/nasij.md).

---
## المكتبات: `.inss` و`.inson` (جديد)
`<Use lib="acme" />` يحمّل مكتبة مكوّنات/أنماط/ثيمات/تأثيرات/دوال، ويمكن كتابة أجزائها بـ indsin وrin وcss وcpp وc# وts/js. امتداد `.inss` وسوم
و`.inson` JSON — راجع [docs/indsin_libraries.md](docs/indsin_libraries.md) والمثال `examples/indsin_libs/` والأداة `tools/indsinlib.cpp`.
