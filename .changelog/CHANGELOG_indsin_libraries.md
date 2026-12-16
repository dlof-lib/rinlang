# indsin — نظام المكتبات (.inss / .inson) — 2026-12

- `<Use lib="x" />` / `<Use src="…" />` / `<Import src="x.inss|x.inson" />`: تحميل مكتبات بمكوّنات وأنماط وثوابت وثيمات وتأثيرات ودوال؛ الأسطر محفوظة.
- `.inss` (وسوم + `<Library>`/`<Require>`/`<Native>`) و`.inson` (JSON يقبل التعليقات) — اعتماديات وقيود إصدارات وكشف دوران.
- لغات المصادر: indsin · rin · css (يُحوَّل لأنماط ويُحقَن خاماً في الويب) · cpp/C (plugin ABI v1 بـ JSON، ساكن أو ديناميكي بإذن صريح) · c# (`bindings/dotnet`) · ts/js (`Indsin.defineLibrary` في الويب).
- جديد: `rin_indsin_json.h` · `rin_indsin_plugin.h` · `rin_indsin_lib.h` · `rin_indsin_lib_native.h` · `tools/indsinlib.cpp` · واجهات C `rin_indsin_lib_*`.
- تعديلات: `rin_indsin_tags.h` (توسعة المكتبات + قبول `class="a-b"` لنمط `a_b`) · `rin_indsin_rinlib.h` · `indsinc.cpp` · `indsin2web.cpp` + runtime (`IN.libs`) · CMake · تسجيل `.inss/.inson` في المحررات.
- الاختبار: `bash tests/indsin_lib/run.sh` (43 فحصاً × ثلاثة أوضاع + Chromium). غير مُجمَّع: غلاف C# وتعديلات Kotlin/Android.
