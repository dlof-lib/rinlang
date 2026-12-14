# Nasij · نسيج — الاسم الجديد لـ indsin

**Nasij (نسيج)** هو الاسم الجديد للغة indsin: نسيج من خيوط (Strand) وقماش (Fabric) تنسجه Rin. **كل ما يعمل باسم indsin يعمل كما هو** — الاسمان بديلان تامّان.

| indsin (قديم) | Nasij (جديد) |
|---|---|
| `<script type="text/indsin">` | `<script type="text/nasij">` |
| `<indsin-app src="a.indsin">` | `<nasij-app src="a.nasij">` |
| ملفات `.indsin` | `.nasij` أو `.nsj` (و`.indsin` ما زالت تعمل) |
| `Rin.mountIndsin` / `compileIndsin` | `Rin.mountNasij` / `compileNasij` (و`Rin.NASIJ` يصف الاسم) |
| أداة `indsinc` | `nasijc` (رابط رمزي ينشئه CMake بعد بناء indsinc) |
| `rinweb bundle app.indsin` | `rinweb bundle app.nasij` |

## عناصر جديدة (13)
| الوسم | الوظيفة | أهم الخصائص |
|---|---|---|
| `<Stepper>` | عدّاد ‹−  ٥  +› بلوحة المفاتيح | `value` (ثنائي الاتجاه مع warp) `min` `max` `step` |
| `<Segmented>` | أزرار متجاورة، واحد نشط | `items="A,B,C"` `value` (ثنائي) |
| `<Otp>` | خانات رمز التحقق مع لصق وتنقّل | `digits` `value` (ثنائي) `masked`؛ حدث `in-complete` |
| `<Calendar>` | تقويم شهري | `value="YYYY-MM-DD"` (ثنائي) `month` `min` `max` `week_start` `locale` |
| `<Countdown>` | عدّ تنازلي | `seconds` أو `to` `format="ms\|hms\|dhms"` `running`؛ `onDone` |
| `<Clock>` | ساعة حيّة | `format="HH:mm:ss"` `tz="Asia/Riyadh"` |
| `<Gauge>` | عدّاد نصف دائري | `value` `min` `max` `unit` `label` |
| `<Copy>` | زر نسخ للحافظة | `text` (المنسوخ) والنص الداخلي = التسمية؛ `onCopy` |
| `<Markdown>` | عرض Markdown آمن (يُهرَّب HTML) | `text={doc}` — عناوين، غامق، مائل، كود، قوائم، اقتباس، روابط |
| `<Typewriter>` | كتابة حرفاً حرفاً | `text` `speed` `loop` `cursor`؛ `onDone` |
| `<Toast>` | رسالة عابرة | `show={flag}` `text` `tone` `duration` `position`؛ `onClose` |
| `<Bubble>` | فقاعة محادثة | `from="me"` `name` `time` |
| `<Dot>` | نقطة حالة | `tone` `pulse` |

كلها تحترم الوضع الداكن و`prefers-reduced-motion`، وفيها أدوار ARIA. العناصر ذات القيمة تدعم `onChange` والربط الثنائي: `<Stepper value={qty} />`.

## ميزات لغة جديدة
- **`<Define>` و`<Slot>`** — مكوّنات بالوسوم بلا Rin:
  ```
  <Define name="PriceRow" props="label,amount=0">
    <Row><Text>{label}</Text><Text>{amount * 2}</Text><Slot /></Row>
  </Define>
  <PriceRow label="قهوة" amount={qty}><Dot /></PriceRow>
  ```
  الخصائص تُستبدل نصياً (قيمة افتراضية بـ `amount=0`)، وسمات الاستدعاء غير المعرّفة تُمرَّر للجذر (`gap`, `onTap`…)، و`#id` يُنقل للجذر.
- **`<If when={cond}>…</If>`** — إظهار/إخفاء بلا تأثير على التخطيط.
- **`<Include src="part.nasij" />`** — تضمين ملف (وسوم/Define/Rin) قبل الترجمة، حتى 8 مستويات مع كشف الدوران.
- **استيفاء النص** `<Text>العدّاد: {n}</Text>` وبقية «Rin هي JS لـ indsin» (`document`, `<Rin defer>`, مكوّنات Rin) في [indsin_dom.md](indsin_dom.md).
- من Rin: `document.toast("تم", {"tone": "success", "duration": 2000})` أو `toast(...)`.

- **اختصارات النص** `h1…h7 · g1…g5 · A1…A8 · i1…i3 · b r sb l … · s u o · up cap sc mono` — راجع [nasij_text.md](nasij_text.md).

## الحدود
العناصر الجديدة في نسخة الويب (RinWeb) فقط؛ المحرّك الأصلي C++ يحمل الاسم الجديد (`nasijc`) وطبقة DOM لكن ليس هذه العناصر بعد. `<Markdown>` لا يدعم الجداول/الصور؛ نص Markdown متعدّد الأسطر يُمرَّر من متغيّر Rin (`text={doc}`).
المثال: `demo/nasij-showcase.html` — الاختبار: `python3 test/nasij_showcase.py`.
