# Rin ⇄ indsin: «Rin هي JS لـ indsin»

indsin يصف الواجهة (وسوم + خصائص) كما يصف HTML الصفحة، وRin تمنحها السلوك كما تفعل JavaScript. الطبقة تعمل في RinWeb
(المتصفح، WebView أندرويد، `rinweb bundle`) وتتوفر بنفس الشكل للمفسّر وللمصرِّف.

## دورة الحياة (كأوسمة `<script>`)
| الوسم | متى يعمل |
|---|---|
| `<Rin> … </Rin>` | إعداد قبل بناء الواجهة (متغيرات، `warp`، دوال، مكوّنات) |
| `<Rin defer> … </Rin>` أو `<Rin ready>` | بعد بناء الواجهة؛ هنا يعمل `document` |
| `<Rin src="logic.rin" />` | ملف خارجي (يضاف `defer` ليعمل بعد البناء). المسار نسبي لملف indsin |
| `ready(fun() { … })` | بعد كل كتل `defer` (كـ DOMContentLoaded) |

## البحث عن العناصر
`document.byId("inc")` · `el("inc")` · `document.query("Card Text")` · `qs("#title")` · `document.queryAll("Button")` · `qsa(".x")` · `document.kind("Button")`.
المحدِّدات: `#id` يطابق `<Button#id>`، واسم المكوّن بحرف كبير (`Button`، `Card`) يطابق نوعه، وبقية CSS كما هي.

## خصائص العنصر
`el.text` · `el.value` · `el.checked` · `el.visible` · `el.disabled` (قراءة وكتابة) — و`id` `kind` `parent` `children` `rect` (قراءة).
`el.set("bg", "#0a0")` أو `el.set({bg: "#0a0", radius: 12})` تقبل **أي خاصية indsin**؛ `el.get(k)` · `el.reset(k)`.
الكتابة تمرّ على جدول الخصائص الرسمي وتبقى **فوق ربط warp** حتى `reset` (كتعيين خاصية DOM فوق إطار عمل).
أخرى: `attr(k,v)` · `css(k,v)` · `addClass/removeClass/toggleClass/hasClass` · `show/hide/toggle` · `focus/blur/scrollIntoView` · `animate(name, ms)`.

## الأحداث
`el.on("tap", fun(ev) { … })` · `once` · `off(ev[, fn])` · `emit(ev)`. أسماء: `tap click dbltap change input submit focus blur hover leave key keyup longpress` وأي حدث DOM خام.
المعالج يقبل 0 أو 1 وسيط (`ev`: `type target current value key x y shift ctrl alt` و`ev.prevent()` `ev.stop()`).
**تفويض الأحداث** (يشمل العناصر المضافة لاحقاً): `document.on("Button", "tap", fun(ev) { … })` أو `listen(sel, ev, fn)`.

## إنشاء العناصر وحذفها
```rin
let row = document.byId("list").append(ui("Text", {id: "row", text: "جديد"}));   // أو وسوم نصية:
document.byId("list").append("<Card><Text>مرحبا {name}</Text></Card>");
row.addClass("new"); row.remove(); document.byId("list").clear();
```
`append prepend before after replace clear remove` — تُرجع العنصر الجديد. المعرّف المكرّر يُلحَق به `-2 -3…`. الخصائص الدالّية `text: fun() {…}` ربط حيّ.

## مكوّنات تعرّفها Rin
```rin
<Rin> fun Badge(props, kids) { return ui("Chip", {text: "★ " + props.text}); }
      component("Pill", fun(props) { return ui("Badge", {text: props.label}); }); </Rin>
<Badge text="جديد" /> <Pill label="x" />
```
الوسم المجهول يُحلّ بدالة Rin بنفس الاسم (أو `component(name, fn)`) وتستلم `(props, kids)`. القيم ثابتة وقت الترجمة؛ معالجات الأحداث تبقى كسولة.

## أدوات أخرى
`document.after(ms, fn)` · `every(ms, fn)` · `cancel(h)` · `document.title` · `setTheme("dark")` · `toggleTheme()` · `document.root` · `document.width/height`.
وفي وسوم `<Text>` يعمل الآن الاستيفاء: `<Text>العدّاد: {count}</Text>` تفاعلياً.

## مع `ui()` من Rin
البرامج المبنية بـ `ui_mount(...)` تحصل على نفس `document` بعد التركيب.

## الحدود
واجهة JS فقط (RinWeb)؛ المحرّك الأصلي C++ لا يوفّر `document` بعد. `visible/swipe` كأحداث تعمل للمعالجات المعلنة في الوسوم فقط. تطبيق indsin واحد لكل صفحة.
المثال: `demo/rin-dom.html` — الاختبار: `python3 test/dom_api.py`.

---
## النسخة الأصلية (C++): المحرّك Indsintime
نفس الفكرة على شجرة Strand الحيّة للجلسة (`indsin/rin_indsin_dom.h` + `registerNativesDom` في `rin_expr_host.cpp`)، بأسلوب دوال لأن القيم الأصلية في Rin لا تحمل طرقاً:

| الدالة | الوظيفة |
|---|---|
| `document.ready(fn)` | تُنفَّذ بعد بناء الواجهة (قبلها لا يوجد DOM) |
| `document.byId(id)` · `document.query(sel)` · `document.queryAll(sel)` | مقبض عنصر `{id, kind}` أو nil. المحدّدات: `#id` · `Kind` · `Kind#id` · وصف بالمسافة |
| `element.get(el, k)` · `element.set(el, k, v)` · `element.set(el, {k: v})` | قراءة/كتابة أي خاصية؛ الكتابة تثبت فوق ربط warp |
| `element.on(el, "tap"\|"longpress"\|"doubletap"\|"hover"\|"leave", fn)` · `element.off` | معالج بدالة Rin بوسيط حدث `{type,target,current,x,y}` أو بلا وسيط؛ يعمل مع `onTap=` القديمة |
| `ui(kind, props, children)` + `element.append(parent, node)` | إنشاء عنصر ديناميكي (معرّف مكرّر ⇒ `-2`) |
| `element.remove(el)` · `element.clear(el)` · `element.children(el)` · `element.query/queryAll(el, sel)` | بنية الشجرة |

```rin
fun setup() {
  element.on(document.byId("add"), "tap", fun(ev) {
    element.append(document.byId("list"), ui("Text", {"id": "row", "text": "عنصر"}));
  });
}
document.ready(setup);
```
كل تغيير يمرّ على نفس إعادة التجزئة والتخطيط والرسم لكل المضيفين (أندرويد/سطح المكتب/CLI/HTML). المثال: `examples/indsin_dom_native.rin` — الاختبار: `RIN_INDSIN_RUN=… tests/indsin_dom/run.sh`.
**حدود:** العناصر الجديدة تُبنى من الأنواع الأولية بلا تفكيك المكوّنات المركّبة (Tag/Pagination…)؛ التحديث الساخن `update_source` يعيد بناء الشجرة فتُفقَد تعديلات DOM؛ وخارج جلسة indsin (CLI عادي) تفشل الدوال بخطأ واضح. غُيّر المحلّل ليقبل `document.method(...)` كبيان (كان `document id=…` فقط).
بناء المشغّل محلياً: `g++ -std=c++2b` (المصدر يستعمل `std::unreachable`) مع ملفات CMakeLists الخاصة بالمحرّك و`-lz`.
