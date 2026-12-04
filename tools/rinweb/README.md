# RinWeb — المتصفح يفهم rin / indsin / piano

محرك Rin بالجافاسكربت الصرف (بلا بناء ولا اعتماديات): محلّل لغوي ونحوي، معالج مسبق (كتل `piano.Name {}`)،
مفسّر، مصرِّف Rin→JavaScript، محمّل استيراد، مترجم indsin، وربط تلقائي بالصفحة.

## الاستعمال في الصفحة
```html
<script src="dist/rin-web.js"></script>
<script src="dist/rin-piano.js"></script>   <!-- اختياري: مكتبة piano -->

<script type="text/rin" data-out="#out">print "مرحبا", 1+2;</script>
<script type="text/piano" data-target="#art"> piano.Poster { … }; </script>
<script type="text/indsin" data-target="#app"> <Rin>warp n=0;</Rin> <Column>…</Column> </script>
<indsin-app src="app.indsin"></indsin-app>   <piano-view src="art.pia" scene="Poster"></piano-view>
```
أضف `src="…"` لجلب ملف، و`data-compile` لتشغيل Rin عبر المصرِّف. واجهة JS: `Rin.runRin`, `Rin.mountIndsin`, `Rin.renderPiano`, `Rin.compileToJS`.

## الجسر إلى المفسّر الأصلي (C++)
```
node bin/rinweb-serve.js --root <مجلد rinlang-main> [--rin <مسار rin>] [--port 8080]
```
ثم في الصفحة: `Rin.config.native = '/__rin/run'`. محركات `Rin.runRin(src, {engine})`:
`interp` المفسّر JS · `compile` المصرِّف JS (أسرع ~8×) · `native` المفسّر الأصلي · `auto` النواة JS أولاً ثم الأصلي عند العجز (@container وغيرها).
على اختبارات rinlang: نمط auto = 80/351 وهو نفس ما يحققه الملف الثنائي الأصلي مباشرة (80/351) لأن الثنائي المرفوع أقدم من المصادر؛ النواة JS وحدها 3/351.
⚠ الخادم ينفّذ شيفرة تُرسَل إليه: للاستعمال المحلي فقط (127.0.0.1).

## piano داخل indsin
`<Piano scene={Poster} width=… height=… />` يعرض مشهداً (يستورد piano تلقائياً)، كما يعمل `<Image src={pn_uri(c)}>` وكتل `piano.Name(بيانات) { … }` داخل `<Rin>` وتتحدّث مع `<warp>`.
صفحة التجربة: `demo/playground.html` (تشغيل بكل المحركات + مقارنة JS↔الأصلي).

## Rin فوق indsin
برنامج Rin عادي (بلا وسوم) يبني الواجهة ويديرها، ويعمل بالمفسّر أو بالمصرِّف (`data-compile`):
```rin
let n = 0;
ui_mount(ui("Column", {padding: 16, gap: 8}, [
  ui("Text",   {size: "title", text: fun() { return "العدّاد: " + n; }}),   // خاصية دالّة = ربط حيّ
  ui("Button", {label: "زيادة", onTap: fun() { n += 1; }})                  // حدث = دالّة
]));
ui_every(1000, fun() { n += 1; });
```
الدوال: `ui(kind, props, children)` · `ui_mount(root[, selector])` · `ui_refresh()` · `ui_every(ms, fn)` · `ui_stop()` · `ui_value(id)` · `ui_theme(mode)`.
كل خصائص indsin ومكوّناتها مقبولة (نفس وقت التشغيل الرسمي)، و`ev.target.value` متاح في معالجات الإدخال. مثال: `demo/rin-on-indsin.html`.
غير مدعوم في هذه الواجهة: `Each` (قوائم ديناميكية) — استعمل وسوم indsin لها.

## سطر الأوامر
`node bin/rinweb.js run f.rin` · `compile f.rin -o f.js` · `bundle f.indsin -o page.html` (صفحة مستقلة تعمل من file://)

## الاختبارات
`PIANO_ROOT=<مسار piano> sh test/run_all.sh` — أمثلة piano مقابل SVG المرجعي بايتاً ببايت، المفسّر مقابل المصرِّف، ومتصفح Chromium حقيقي.

## الحدود الحالية
- يغطي نواة Rin فقط؛ لا `@container` (عدا container.storage / container.api داخل indsin) ولا بقية ملحقات المفسّر الأصلي.
- تطبيق indsin واحد في الصفحة (وقت التشغيل الرسمي كائن وحيد).
- نسخة WebAssembly الأصلية (`web/rinhtml`) تبقى الخيار لتشغيل المفسّر C++ الكامل متى توفر emcc.
- أصول indsin (CSS ووقت التشغيل) مستخرجة من مخرجات `indsin2web` الرسمي في `assets/`.
