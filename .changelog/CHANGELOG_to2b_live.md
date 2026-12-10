# to2b 1.1 — استخدام عام + Rin + piano + indsin + شاشة «to2b Live»

- **lib/to2b.og.rin**: `tb_scene/tb_add/tb_simulate`، سجلّ العوالم (`tb_name/tb_named/tb_worlds`)، `tb_describe/tb_print`، حفظ JSON (`tb_toJson/tb_fromJson/tb_save/tb_load`)، SVG ثابت ومتحرك (`tb_svgFrame/tb_svg/tb_svgUri/tb_animUri/tb_exportSvg`)، مشغّل HTML تفاعلي (`tb_html/tb_exportHtml`)، بيانات المعاينة (`tb_liveData/tb_liveJson/tb_live`)، دوال indsin (`tb_view/tb_viewLabel/tb_viewCount/tb_indsin`). `tb_world` يسجّل العالم ويحمل `name/fps/dt`.
- **piano**: الجزء 15 `core/to2b.zpp` (`pn_to2b_*`)، مضمَّن بـ `tools/embed_piano.py`.
- **indsin**: مكوّن `<To2bView>` مدمج + استيراد to2b تلقائي عند استعماله فقط (`rin_indsin_tags.h`)، مع اختبار في `tests/indsin_tags/tags_test.cpp`.
- **RinStudio**: `To2bPreviewActivity` (شاشة «to2b Live») و`To2bTracer`. ملف to2b بلا واجهة indsin ⇒ شاشة to2b؛ ملف فيه واجهة indsin ⇒ معاينة indsin. إعادة تشغيل حيّة أثناء الكتابة.
- **التضمين**: `tools/embed_libs.py` يضمّن to2b أيضاً.
- **اختبارات**: 7 اختبارات جديدة في `tests/to2b_tests.rin` (24 إجمالاً)؛ تحديث عدد أجزاء piano إلى 15 في `tests/verification/piano_*.expected`.
- **أمثلة**: `examples/to2b_indsin.rin`، `examples/piano/17_to2b.rin`.
