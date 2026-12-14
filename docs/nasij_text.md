# Nasij Text Shorthand — اختصارات النص

اختصارات قصيرة للنصوص تعمل **بالطريقة نفسها** في الويب (RinWeb) والمحرّك الأصلي (RinStudio): وسماً، أو سمة بلا قيمة، أو `t="…"`.
وهي **تفسيري** لقائمتك (`h` `g` `A` `i` `b/r/s`)؛ الجدول في ملف واحد لكل جهة، فتغيير معنى رمز تعديل سطر (انظر «تخصيص» أدناه).

| العائلة | الرموز | المعنى |
|---|---|---|
| **h** عناوين | `h1`…`h7` | h1 الأكبر (40/32/26/22/18/16 ثم h7 تسمية صغيرة بحروف كبيرة)؛ الوزن 800→600 |
| **g** رمادي | `g1`…`g5` | درجات خفوت اللون: 72٪ 56٪ 42٪ 30٪ 20٪ (g1 أوضحها) |
| **A** تمييز | `A1`…`A8` | primary · secondary · success · warning · error · info · neutral · A8 = تظليل (خلفية primary) |
| **i** مائل | `i1`…`i3` | i1 italic · i2 ميل 12° · i3 ميل 20° |
| أوزان | `t` `l` `r` `m` `sb` `b` `x` `k` | 100 · 300 · 400 · 500 · 600 · 700 · 800 · 900 (`b` غامق، `r` عادي، `sb` شبه غامق) |
| زخرفة | `s` `u` `o` | يتوسّطه خط · تسطير · خط علوي |
| تحويل/خط | `up` `cap` `sc` `mono` | حروف كبيرة · أوّل الحروف · small-caps · خط ثابت العرض |

## الاستعمال (يُركَّب بحرّية)
```
<h2 A1>عنوان</h2>                       <!-- وسم رمزي: h2 بلون التمييز الأول -->
<b>غامق</b> <i2>مائل</i2> <g3>خافت</g3>  <!-- كل رمز وسم قائم بذاته -->
<Text h3 b g1 up>نص</Text>              <!-- سمات بلا قيمة -->
<Text t="h5 b g1">نص</Text>             <!-- سلسلة رموز -->
<Text t={style}>حيّ</Text>              <!-- ويب: تعبير حيّ يبدّل الأصناف عند تغيّر style -->
```
- **السمات الصريحة تغلب الاختصارات**: `<Text h4 size=14>` يبقى بحجم 14.
- الأحدث يغلب الأقدم داخل الاختصارات: `<Text A1 A3>` ⇒ A3.
- من Rin (ويب): `el.set("t", "h2 b A1")` أو `el.addClass("in-t-b")`.
- الأسماء الصغيرة/الكبيرة متساوية (`a1` = `A1`)، وتعريف المستخدم لوسم بنفس الاسم (`<Define#b>`) يغلب الاختصار.

## كيف يُنفَّذ
- **الويب:** كل رمز ⇒ صنف `in-t-<رمز>` (أنماطه في `assets/nasij-widgets.css`)، والجدول `TEXT_TOKENS` في `src/07-indsin.js`؛ `t={expr}` الحيّ عبر `P.t` في `assets/nasij-widgets.js`.
- **الأصلي (C++):** يُفكَّك وقت الترجمة إلى سمات Text عادية (`size` `weight` `color` `opacity` `italic` `slant` `text_transform` `font_variant` `font`) في `rin_indsin_tags.h` (`textTokenTable` · `expandTextToken`)؛ يعمل في كل المضيفين بما فيها RinStudio بلا تغيير في Kotlin.

## تخصيص
غيّر قيماً في `expandTextToken` (C++) و`assets/nasij-widgets.css` (ويب) — مثلاً أحجام h أو ألوان A — أو أضف رمزاً بإضافته إلى `textTokenTable` و`TEXT_TOKENS` ثم تعريفه في الجهتين.

## الحدود
- `s` `u` `o` (خط/تسطير): تُرسَم في الويب؛ في الأصلي تُسجَّل كسمة `decoration` فقط (الرسم الأصلي لا يخطّ النص بعد).
- لا مزج داخل سطر واحد: `<b>` و`<i>` عناصر نصية مستقلة (استعمل `Row` لجمعها) — النص الغني المتداخل غير مدعوم بعد.
- ويب: السمات الحيّة بالرمز المنفرد (`b={isBold}`) غير مدعومة؛ استعمل `t={expr}`.
أمثلة: `demo/nasij-text.html` · `examples/nasij_text_native.rin` — اختبارات: `python3 test/nasij_text.py` · `tests/indsin_dom/text_shorthand.sh`.

## العائلات الإضافية (تُولَّد من `tools/gen_text_tokens.py`)
| العائلة | الرموز | المعنى |
|---|---|---|
| **tip** | `tip1`…`tip9` | صندوق: معلومة · نصيحة · تحذير · خطر · ملاحظة · فكرة · سؤال · مهم · اقتباس |
| **dp** | `dp1`…`dp7` | ظلّ ساقط من الأخف إلى الأعمق |
| **hl** | `hl1`…`hl7` | تظليل: أصفر · أخضر · أزرق · وردي · برتقالي · بنفسجي · رمادي |
| **bx** | `bx1`…`bx5` | مربّع: محدَّد · ناعم · حبّة · داكن · متقطّع |
| **gr** | `gr1`…`gr6` | شريط بتدرّج لوني |
| **an** | `an1`…`an9` | fade-in · slide-up · zoom-in · bounce · shake · pulse · blink · glow · rainbow |
| **fs** | `fs1`…`fs9` | 10 · 12 · 14 · 16 · 20 · 24 · 32 · 48 · 64 px |
| **al** | `al1`…`al3` | بداية · وسط · نهاية |

أمثلة: `demo/nasij-text-extra.html` · `examples/nasij_text_extra.rin`.

## الأزرار: `btn1`…`btn59`
اختصارات للأزرار بالطريقة نفسها: **وسماً** `<btn1 onTap=go>حفظ</btn1>` (يصير زرّاً حقيقياً في الجهتين)، أو **سمة** على الزر `<Button btn7 btn25>`، أو `t="btn2 btn22"`.
تُركَّب بحرّية: رموز اللون/النمط تضبط `tone`+`variant`، ورموز الشكل والحجم تضبط `shape`/`radius`/`size`/`width` فقط — فتجتمع (`btn7 btn25` = محدَّد صغير).

| الرموز | المعنى |
|---|---|
| `btn1`…`btn6` | ممتلئة: primary · secondary · success · warning · danger · info (نص `btn4` داكن لوضوحه على الأصفر) |
| `btn7`…`btn12` | محدَّدة (outline) بالألوان الستة نفسها |
| `btn13`…`btn18` | شبحية (ghost: بلا صندوق، تظليل خفيف عند التمرير في الويب) |
| `btn19` · `btn20` · `btn21` | رابط (link) · تدرّج (gradient) · زجاج (glass) |
| `btn22` · `btn23` | حبّة (`shape=pill`) · مربّع (`radius=0`) |
| `btn24`…`btn27` | الأحجام xs · small · large · xl (الافتراضي بلا رمز = medium: 44px) |
| `btn28`…`btn33` | ناعمة (soft/tonal): تعبئة بلون النغمة بشفافية ~16٪ ونص بلون النغمة |
| `btn34`…`btn39` | مرتفعة: ممتلئة + ظلّ (ملوّن في الويب، ويرتفع عند المرور) |
| `btn40`…`btn47` | ممتلئة بألوان إضافية: neutral · dark · light · pink · purple · teal · orange · indigo |
| `btn48`…`btn55` | محدَّدة بالألوان الإضافية نفسها |
| `btn56` | بعرض كامل |
| `btn57` | دائرة (44×44، للأيقونة/الرمز الواحد) |
| `btn58` · `btn59` | زوايا 16 · زوايا 24 (تُقصّ إلى نصف الارتفاع) |

### التخصيص (يعمل في الويب والأصلي)
| السمة | الأثر |
|---|---|
| `accent=#hex` أو `accent=دور` | يغيّر لون النغمة لأي زر/نمط، ويختار لون النص تلقائياً بحسب التباين على التعبئة (فاتح/داكن). في الويب تتبعه حالات hover/active/focus كلها. مثال: `<btn1 accent=#ff5722>` · `<btn7 accent=#00bcd4>` · `<Button accent=danger>` |
| `shape=pill\|circle\|square` | شكل الزر (كان في الأصلي فقط؛ أضيف للويب) |
| `size=xs\|small\|medium\|large\|xl` | الارتفاع/الحشو/الخط (كان في الأصلي فقط؛ أضيف للويب) |
| `radius=` · `elevation=` · `textColor=` · `width=` … | السمات الموجودة أصلاً تغلب الاختصار |
| الويب فقط: `hover_bg` `hover_lift` `active_scale` `focus_ring` `ring` … | حالات الـPro الموجودة في وقت التشغيل |

- **السمات الصريحة تغلب الاختصارات**: `<btn1 size=xl>` يبقى xl؛ و`accent=` يغلب لون الاختصار. الأحدث يغلب الأقدم على المفتاح نفسه.
- **الويب:** الصنف `in-button in-t-btnN` (+ `:hover` `:active` `:focus-visible`، ويحترم `prefers-reduced-motion`). كل القواعد مبنيّة على متغيّرين `--bt` (لون النغمة، من متغيّرات الثيم `--in-primary` …) و`--bt-on` (لون النص) — فيمكنك أيضاً تغييرهما بـCSS: `.my{--bt:#0a7}`.
- **الأصلي (C++):** يُفكَّك وقت الترجمة إلى سمات `Button` الموجودة أصلاً (`tone` `variant` `size` `shape` `radius` `elevation` `width` `bg` `textColor`) في `rin_indsin_tags.h` (`isButtonToken` + معالجة `accent=`) والجدول المولَّد `rin_indsin_text_tokens_ext.h` — بلا تغيير في Kotlin. النغمات غير الدورية تُمرَّر كـ`bg=#hex`.
- **التوسعة:** عدّل `tools/gen_text_tokens.py` (كتلة `btn`: `TONES` و`EXTRA` ودوال `fill/outline/ghost/soft/raised` و`BTN_N`) ثم `python3 tools/gen_text_tokens.py && node build.js`.
- **حدود معروفة:** hover/active بصريّان في الويب فقط (في الأصلي تُضبط الحالة بـ`state=`)؛ زرّ `disabled` في الويب يُعطَّل من الكود (`el.disabled=true`) كبقيّة `<Button>`؛ في الويب `accent=` على `<Button variant=outline>` الخام (بلا رمز btn) يتبع ترتيب تطبيق السمات — استعمل `btn7 accent=…` بدلاً منه؛ الأصلي لا يرسم ظلاً ملوّناً (ظل رمادي ناعم).
أمثلة: `demo/nasij-btn.html` · `examples/nasij_btn.rin` — اختبارات: `python3 test/nasij_btn.py` · `tests/indsin_dom/btn_shorthand.sh`.
