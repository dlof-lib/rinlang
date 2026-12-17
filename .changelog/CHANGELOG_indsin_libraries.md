# indsin — نظام المكتبات (.inss / .inson) — 2026-12

- `<Use lib="x" />` / `<Use src="…" />` / `<Import src="x.inss|x.inson" />`: تحميل مكتبات بمكوّنات وأنماط وثوابت وثيمات وتأثيرات ودوال؛ الأسطر محفوظة.
- `.inss` (وسوم + `<Library>`/`<Require>`/`<Native>`) و`.inson` (JSON يقبل التعليقات) — اعتماديات وقيود إصدارات وكشف دوران.
- لغات المصادر: indsin · rin · css (يُحوَّل لأنماط ويُحقَن خاماً في الويب) · cpp/C (plugin ABI v1 بـ JSON، ساكن أو ديناميكي بإذن صريح) · c# (`bindings/dotnet`) · ts/js (`Indsin.defineLibrary` في الويب).
- جديد: `rin_indsin_json.h` · `rin_indsin_plugin.h` · `rin_indsin_lib.h` · `rin_indsin_lib_native.h` · `tools/indsinlib.cpp` · واجهات C `rin_indsin_lib_*`.
- تعديلات: `rin_indsin_tags.h` (توسعة المكتبات + قبول `class="a-b"` لنمط `a_b`) · `rin_indsin_rinlib.h` · `indsinc.cpp` · `indsin2web.cpp` + runtime (`IN.libs`) · CMake · تسجيل `.inss/.inson` في المحررات.
- الاختبار: `bash tests/indsin_lib/run.sh` (43 فحصاً × ثلاثة أوضاع + Chromium). غير مُجمَّع: غلاف C# وتعديلات Kotlin/Android.

## معاينة أندرويد الحية — «طبقة خلفية indsin» في هيكل الصفحة (2026-12)
- `IndsinStructure.backgroundLayer()` + `tree()`: أول صف في «هيكل الصفحة» يمثّل خلفية الصفحة (`canvas` من المحرك). **في الهيكل فقط — لا تُرسم في المعاينة.**
- بلا خلفية من المستخدم (`source` = theme/host) ← «indsin background layer» (تمييز بنفسجي) بلون الثيم الافتراضي.
- خلفية مضافة (`bg`/`canvas` على الشاشة) ← «indsin bge» (تمييز كهرماني) بلونه أو تدرّجه، والنقر ينقل المحرر إلى سطر وسم الشاشة.
- `IndsinLivePanel`: عيّنة لون/تدرّج + تظليل الصف؛ نصوص في `strings_live_pro.xml` (ar/en/es/default).
- **طبقات الصندوق** (`IndsinBoxModel.kt`): في فاحص العنصر (ضغطة مطوّلة) مخطط margin ← border ← padding ← content بأسلوب indsin، يقرأ `margin/padding` (+`_x/_y/_left/_top/_right/_bottom`) و`border` و`radius` برقم أو رمز تباعد أو `%`. للفحص فقط.
- **هيكل الصفحة بالكامل**: كل عنصر يعرض ملخص الصندوق (m/b/p ملوّن) وبالنقر يتوسّع مخطط الطبقات مع الأحجام (border-box/content/outer) وزر الانتقال للسطر؛ ضغطة مطوّلة = انتقال مباشر؛ زر «توسيع/طيّ الكل»؛ ملخص الصفحة Σ (عدد · عمق · padding · margin · ⚠ overflow). المحتوى = العنصر − الحدّ − الحشو.
- **عدسة indsin** (`IndsinLens.kt`): تحت مخطط الصندوق — خريطة الأبناء بهندستهم الفعلية مع الفجوات المقيسة (أخضر = تطابق gap المصرَّح، كهرماني = اختلاف)، ورقائق بمسارات layout/style/behavior/data (direction/align/gap/القيود · bg/radius/shadow · ⚡onTap/bind · متغيّرات {warp}).
- **فهم الصفحة** (`IndsinInsights.kt`): محلّل يفسّر الإطار — هدف لمس <44dp · تباين نص/خلفية (WCAG) · ابن خارج حدود أبيه · حشو أكبر من العنصر · gap مخالف للمقيس · حجم صفري · اسم مكرّر · غلاف زائد · حاوية فارغة · تداخل عميق؛ لكل نتيجة السبب والحل والسطر. قائمة «فهم الصفحة» في القائمة المنسدلة، وتظهر نتائج كل عنصر عند توسيعه في الهيكل مع أيقونة الخطورة وعدّاد في ملخص Σ.
