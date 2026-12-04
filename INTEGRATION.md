# دمج RinWeb في RinStudio — فكّه في **جذر المستودع** (يضيف ملفات فقط، ويستبدل CMakeLists.txt)

الحزمة بمجلدات المستودع نفسها، فلا تصطدم بـ README.md/assets/src/bin كما حدث عند فكّ rinweb في الجذر.

## 1) إصلاح فشل بناء أندرويد (من سجل CI)
```
ld.lld: error: undefined symbol: rin_studio::beginRun(...)
ld.lld: error: undefined symbol: rin_studio::containerNotices(...)
```
السبب: `jni_bridge.cpp` يستدعيهما لكن `rin_studio_core.cpp` و`rin_container_processor.cpp` لم يكونا ضمن مصادر `rinengine`.
الحل في `app/src/main/cpp/CMakeLists.txt` (انظر `CMakeLists.patch`): إضافة الملفين بعد `rin_make.cpp`.
تحققت على لينكس أن الملفين يُترجمان وأن الربط معهما مع `rin_make.cpp` لا يترك رموزاً ناقصة؛ لم أستطع بناء APK هنا (لا NDK)، فالتأكيد النهائي من CI.

## 2) RinWeb داخل التطبيق
- `app/src/main/assets/rinweb/` : rin-web.js + rin-piano.js + run.html (يعمل دون اتصال)
- `app/src/main/java/com/dlof/rinlang/RinWebHost.kt` : `RinWebHost.run(webView, source, RinWebHost.detect(fileName, source))`
  يشغّل Rin / indsin / piano (وبرامج Rin التي تبني واجهة بـ ui()). لم أربطه بأي Activity كي لا أغيّر سلوكاً قائماً؛
  استدعِه من FilePreviewActivity أو من زر «تشغيل في المتصفح» حسب رغبتك. (لم أُترجم ملف Kotlin هنا؛ يعتمد فقط على android.webkit وorg.json.)
- `web/rinweb/` : صفحة تجربة للموقع + rin-on-indsin.html
- `tools/rinweb/` : المصدر الكامل والاختبارات وسطر الأوامر (`node tools/rinweb/build.js`)

## الحدود
@import لملفات محلية غير مدعوم داخل WebView (piano مضمَّنة)، ولا @container في نواة JS.
