# RinSyn داخل RinStudio — محرّك التلوين والرموز الرسمي

RinSyn (المجلد `rinsyn/` في جذر المستودع) نواة C++17 واحدة بلا اعتماد تُلوّن Rin وتستخرج الرموز والطيّ والتشخيصات.
في RinStudio أصبح **المصدر الوحيد لتلوين Rin** في المحرر الأصلي، بدل المرور على `rin::Lexer` الذي يرمي عند أول خطأ فيُفرَّغ التلوين كله أثناء الكتابة.

## ما الذي تغيّر

| الطبقة | الملف | التغيير |
|---|---|---|
| البناء | `app/src/main/cpp/CMakeLists.txt` | يُترجَم `rinsyn/src/*.cpp` و`rinsyn_jni.cpp` داخل `librinengine.so` + مسار `rinsyn/include` |
| المحرر (C++) | `editor/rin_editor_engine.{h,cpp}` | `computeHighlights()` يستعمل `rinsyn::Document` تزايدياً (`syncRinSyn_`)؛ أنواع جديدة 48..56 في `HighlightKind` |
| الطيّ/الهيكل | `computeFoldRanges` / `computeOutline` | احتياط من RinSyn حين يرمي `rin::Lexer` (نص غير مغلق) فلا يختفي الطيّ ولا الـ outline |
| الإكمال | `collectSuggestions` | دوال Rin المدمجة وأسماء النطاقات من `spec/builtins.auto.json` (مصدر واحد مع التلوين) |
| Kotlin | `RinSyntax.kt` · `RinCodeEditorView.kt` · `EditorTheme.kt` | ثوابت `ESCAPE…MACRO` (48..56)، ألوانها وخطوطها، وإدخالها في مجموعات الثيم القائمة |
| Kotlin | `RinSyn.kt` | جسر JNI عام (`spans/applyEdit/folds/symbolsJson/diagnosticsJson/matchBracket`) لأي شاشة تحتاجه |
| الموارد | `res/values{,-night}/colors_rinsyn_syntax.xml` | ألوان الأنواع الجديدة نهاري/ليلي |
| الاختبارات | `tests/editor/` | `rinsyn_sync_selftest.cpp` (fuzz: التزايدي ≡ المسح الكامل على 1500 تعديل بما فيها العربية والإيموجي) |
| CI | `.github/workflows/rinsyn.yml` | نواة RinSyn (3 أنظمة) + اختبارات المحرر + تحقق أن `src/vendor` ومولَّدات spec محدَّثة |

## كيف يعمل التزامن

`EditorEngine` يحتفظ بنسخة `lines_` فقط. عند كل طلب تلوين يحسب `syncRinSyn_()` أصغر مدى متغيّر بين نص المستند المحفوظ داخل RinSyn
والنص الحالي (بادئة/لاحقة مشتركة على حدود محارف UTF‑8) ويمرّره إلى `applyEdit` فيُعاد مسح الأسطر المتأثرة فقط.
لذلك تبقى كل عمليات التحرير (إدراج، حذف، تراجع/إعادة، نقل الأسطر، الإكمال…) متزامنة دون ربط كل واحدة يدوياً.
الأعمدة بايت UTF‑8 كاصطلاح `rinedit` نفسه، فلا يتغيّر تحويل `byteOffsetToCharIndex` في `RinNativeEditor.kt`.

## الأنواع الجديدة (48..56)

`Escape` رموز الهروب · `Interp` حدّا `${ }` · `FormatSpec` `:>8.2f` · `Embedded` كتل piano · `Builtin` دوال مدمجة ·
`DocComment` · `Namespace` · `Variable` (اسم عند التصريح؛ `MAX_SIZE` بأحرف كبيرة يبقى `Constant`) · `Macro` توجيهات `RIN___` و`##`.
الأنواع 0..47 مطابقة تماماً لما كان عليه المحرر، فلا يتغيّر شيء في الألوان الحالية ولا في ثيمات المستخدم المحفوظة.

## فروق مقصودة عن المسار القديم

* `@tmpl` و`@evens(...)` و`@body` تصل كامتداد واحد يشمل علامة `@` (كانت منفصلة) — رسم «حبة» `@tmpl` في Kotlin يعمل كما هو.
* نداء دالة مدمجة (`repeat(...)`, `len(...)`) صار `Builtin` بدل `Call`؛ نداء الدوال المعرَّفة من المستخدم يبقى `Call`.
* الكود الناقص يحتفظ بتلوينه (نص غير مغلق، قوس مفقود) بدل أن يعود فارغاً.

## الرجوع للمسار القديم

عرّف `RINEDIT_LEGACY_HIGHLIGHT` عند الترجمة (`-DRINEDIT_LEGACY_HIGHLIGHT` في `cppFlags`) فيعود `computeHighlights()` إلى `rin::Lexer` + مصنِّفات `rin_editor_tools.h`.
المسار القديم يبقى أيضاً احتياطاً تلقائياً إن رمى RinSyn استثناءً غير متوقع.

## صيانة

* كلمة/builtin جديدة: عدّل `rinsyn/spec/rin.spec.json` ثم `python3 rinsyn/scripts/gen.py` (الجداول وكل الروابط).
* تغيّر `HighlightKind` أو `rin_indsin_highlight.h`: `python3 rinsyn/scripts/vendor_indsin.py .` (CI يفشل إن نُسي).
* `syntaxes/rin.tmLanguage.json` اليدوي الأغنى لم يُمسّ؛ المولَّد من RinSyn يُكتب في `syntaxes/rinsyn.tmLanguage.json` وإضافة `editors/vscode-rin/`.
* الاختبارات: `sh tests/editor/run.sh` (المحرر) و`make -C rinsyn test` (النواة + LSP).
