# to2b 1.1 — استعمال عام + Run Live Preview + indsin + piano

- lib/to2b.og.rin: مواصفة JSON (tb_fromSpec/tb_toSpec/tb_save/tb_load)، tb_add، سجل الأسماء، استعلام نقطة/شعاع، إحصاءات، restore/rewind،
  رسم SVG ثابت ومتحرك، بروتوكول المعاينة الحيّة (tb_live/tb_liveData/tb_liveEmit)، دوال جسر indsin؛ اسم لون مجهول ← رمادي.
- piano: الجزء 15 core/to2b.zpp (pn_to2b*، مسجَّل في disconom.json).
- indsin: مكوّنان جاهزان <To2bView> و<To2bPlayer> (rin_indsin_tags.h).
- RinStudio: To2bLiveActivity (الشاشة الخاصة)، To2bLivePanel/To2bLiveView (رسم أصلي)، To2bIndsinDock (لوحة داخل معاينة indsin)،
  عنصر قائمة «معاينة to2b الحيّة» + توجيه «المعاينة الحية» لملفات to2b.
- tools/embed_to2b.py؛ أُعيد تضمين to2b وpiano في rin_stdlib_libs.h.
- أمثلة examples/to2b/*، examples/piano/19_to2b_scene.rin؛ اختبارات tests/to2b_v11_tests.rin (9/9).
