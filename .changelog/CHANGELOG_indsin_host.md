# مُشغّل جلسات indsin — تغطية كاملة لأحداث المحرّك

**النطاق:** `tools/rin_indsin_run.cpp` فقط (مضيف سطر الأوامر). لا تغيير على اللغة ولا المفسّر ولا مكتبات Rin:
لا مفاهيم ولا دوال ولا متغيرات جديدة — يعرض المضيف ما يدعمه المحرّك أصلاً عبر `rin_indsin_c_api.h`.

## ما كان ناقصاً
المضيف كان يمرّر `tap` و`edit` و`print` فقط، بينما واجهة المحرّك C تنفّذ أيضاً الإدخال والضغط المطوّل والنقر المزدوج
والتحويم والزمن وتغيير الحجم والتمرير والتصدير والفحص. فلا يمكن تشغيل تطبيق كامل وتجربته بلا هاتف أو نافذة.

## الأوامر الجديدة (`session`)
`longpress x y` · `dbltap x y` · `hover x y [1|0]` · `input <warp> <نص>` · `tick [n]` · `resize w h` ·
`scrollto <name> x y` · `outline` · `audit` · `stats` · `select <selector>` · `png <path>` · `html <path>`

## وضع `--brief`
`rin_indsin_run session app.rin 390 --brief` يطبع سطراً لكل حدث (handled / changed / error / النصوص المرسومة)
بدل JSON كامل. بدونه يبقى الإخراج السابق كما هو بالضبط.

## الاختبار
`tests/indsin_host/run.sh <path-to-rin_indsin_run>` — سيناريوهان حتميان (أحداث، إدخال مربوط). `--update` يعيد توليد المتوقَّع.

## بناء المضيف (g++ مباشرة، بدون cmake)
`g++ -std=c++23 -c tools/rin_indsin_run.cpp -I app/src/main/cpp` ثم الربط مع أهداف `rin` نفسها ما عدا `src/main.cpp` و`rin_terminal.cpp`.

---

# تشغيل الواجهات على آلة البايتكود (RinVM)

**النطاق:** المحرّك (C++) وأدوات التشغيل فقط. لا مفاهيم ولا دوال ولا متغيرات جديدة في لغة Rin؛ نفس ملفات `.rin` تعمل بلا أي تعديل.

## ما كان ناقصاً
آلة البايتكود (`rin vm`، `RIN_ENGINE=vm`) كانت تعمل لبرامج Rin العادية فقط. جلسات الواجهات (indsin) كانت تنشئ
مفسّراً شجرياً خاصاً بها بلا أي طريقة لاختيار الآلة، و`rin vm app.rin` كان يفشل على ملفات الواجهة (وسوم/`@view`).

## التغيير
- `indsin/rin_indsin_pipeline.h`: `defaultEngineVm()` و`applyDefaultEngine()` — إعداد على مستوى العملية (يحترم `RIN_ENGINE=vm`).
- `indsin/rin_indsin_c_api.cpp/.h`: كل مفسّر تنشئه الجلسة (بما فيه إعادة الإنشاء بعد فشل) يُطبَّق عليه الإعداد، فتُنفَّذ
  على الآلة: برنامج البداية، معالجات `onTap/onLongPress/onHover*`، وتقييم قيم الخصائص.
  واجهات جديدة: `rin_indsin_set_engine_vm(int)` · `rin_indsin_engine_is_vm()` · `rin_indsin_session_vm_stats_json(session)`.
- `cli/linux/src/main.cpp`: `rin vm <ui-file>` يوجّه ملفات الواجهة إلى indsin على الآلة؛ التفكيك (`--disasm`) لا ينهار بـ`terminate` عند خطأ تحليل.
- `cli/linux/src/terminal/rin_terminal.cpp`: `rin indsin app.rin --vm | --interp`.
- `tools/rin_indsin_run.cpp`: `--vm | --interp` والأمر `vmstats` (عدّاد التعليمات للجلسة).

## التحقق
- عدّاد تعليمات الآلة ينمو مع كل حدث (مثال: 13 ← 24 ← 41)، وهو صفر على المفسّر.
- `tests/indsin_host/run.sh` يشغّل السيناريوهات على المحرّكين ويقارن بنفس المتوقَّع ويتحقق أن الآلة نفّذت تعليمات.
- تطابق المخرجات على 54 ملف واجهة (قوالب + أمثلة) بعد نقرتين؛ الفرق الوحيد `indsin_time_demo` سببه ساعة حيّة تتغير بين أي تشغيلين.

## الاستخدام
```
rin vm app.rin                      # أو: rin --vm app.rin
rin indsin app.rin --vm --plain
rin_indsin_run session app.rin 390 --vm --brief      # ثم: vmstats
RIN_ENGINE=vm <أي مضيف>             # أندرويد/غيره عبر rin_indsin_set_engine_vm(1)
```
