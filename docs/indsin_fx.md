# Fx — التخصيص الحر في indsin (أبسط وأوسع من CSS)

سمة واحدة `s="…"` تحلّ محلّ عشر سمات: بلا وحدات ولا فاصلة منقوطة ولا محدِّدات ولا ملف منفصل.
تعمل في **كل المضيفين** — المحرّك الأصلي (أندرويد/سطح المكتب/CLI) ومترجم الويب `indsin2web` و**RinWeb** (متصفح، ثابتة وحيّة) — بالقواعد نفسها.

```rin
<Styles>
  $brand : #6C5CE7
  chip($c) : px12 py6 pill bg:$c/25 fg:$c-20
</Styles>
<Card s="p16 r20 bg:$brand>info@135 md:p32 hover:lift4 dark:bg:#101018 glow:$brand">
  <Text s="fs24 b fg:auto">Fx</Text>
</Card>
<Card s="chip(success)"><Text>تم</Text></Card>
```

مثال كامل: `examples/samples/indsin_fx2.rin` · اختبارات: `bash tests/indsin_fx/fx.sh` و`bash tests/indsin_fx/parity.sh`

## لماذا أبسط من CSS؟
| CSS | Fx |
|---|---|
| `padding:16px; border-radius:20px; background:color-mix(in srgb,var(--p) 20%,transparent)` | `p16 r20 bg:primary/20` |
| `@media(min-width:600px){.a{padding:24px}}` | `md:p24` |
| `.a:hover{transform:translateY(-4px)}` + `transition` | `hover:lift4` |
| `@media(prefers-color-scheme:dark){…}` | `dark:bg:#101018` |
| `linear-gradient(135deg,var(--a),var(--b))` | `bg:primary>info@135` |
| `color:` يدوي لضمان التباين | `fg:auto` |
| متغيّرات `--x` + `var()` + `calc()` | `$x` يعمل حتى داخل حساب الألوان `bg:$x-10` |
| لا توجد دوال قابلة لإعادة الاستعمال | `chip($c) : …` ثم `chip(success)` |
| اسم خاطئ يُتجاهل بصمت | خطأ مع رقم السطر و«هل تقصد…؟» |

## الرموز
رمز = **مفتاح + قيمة** ملصوقة (`p16`) أو بنقطتين (`bg:primary`). الفاصل مسافة أو فاصلة. اللاحق يغلب السابق. السمات الصريحة تغلب `s=`.

| العائلة | الرموز |
|---|---|
| مسافات | `p16` `px` `py` `pt` `pr` `pb` `pl` · `m8` `mx` `my` `mt` `mr` `mb` `ml` (تقبل السالب `mx-4`) · `g12` `gx` `gy` |
| حجم | `w200` `w50%` `w60vw` `h80` · `minw` `minh` `maxw` `maxh` · `sq48` (عرض=ارتفاع) · `ar16:9` · `full` `wfull` `hfull` |
| شكل | `r16` `rfull` `pill` `round` `square` `clip` |
| لون | `bg:` `fg:` `fg:auto` `bd2:primary` `bt3:info` `bb` `bl` `br` (حدّ لجهة) `ring:info` `glow:primary` `o60` `bgo40` (شفافية الخلفية فقط) |
| ظلّ | `sh:lg` · `sh:lg:primary` (ظلّ ملوّن) · `none xs sm md lg xl` |
| نص | `fs20` `fw600` `lh1.5` `ls1` `lines2` · `b i u strike` · `tl tc tr` · `up low cap` · `mono serif font:اسم` · `trunc` · `tg:a>b@90` (نص متدرّج) |
| تخطيط | `row col wrap nowrap` · `between around evenly start end` · `ctr hctr vctr` · `top mid bottom` · `grow` · `hide show` |
| شبكة | `cols3` · `span2` `rspan2` · `grid160` (أعمدة تتكيّف بحدّ أدنى 160) |
| مظهر | `blur8` `bblur12` `glass` · `rot45` `scale1.1` · `z10` · `dashed dotted solid` · `pat:dots\|stripes\|vstripes\|grid\|checker` `patc:` `pats8` |
| حركة | `anim:fade-in` `dur400` `delay100` `loop` `trans200` |
| موضع | `abs rel sticky inset8` · `self:center` · `scroll scrollx scrolly` · `pointer noselect cur:name` |

### توسعة: ألوان مسمّاة ومرادفات
- **ألوان جاهزة:** `red orange amber yellow lime green mint teal cyan sky blue indigo violet purple pink rose brown gold navy slate gray silver coral` — تعمل مع كل العمليات: `bg:pink` · `fg:teal/50` · `bg:blue+20`.
- **قيم مسمّاة:** `pad:compact|normal|comfortable|spacious` (وكذلك margin وgap) · `r:sharp|soft|round|pill`.
- **أسماء طويلة مرادفة** لمن يفضّل القراءة: `pad padx pady margin gap radius width height color opacity border shadow size weight background` (مثل `pad16 radius12 color:navy`).
- **علامات مرادفة:** `bold italic underline uppercase lowercase capitalize center hidden ellipsis relative absolute` · `rtl ltr` · `mxauto` (توسيط أفقي).

## المتغيّرات: الشاشة والوضع والحالة (بادئة قبل أي رمز)
| البادئة | المعنى | أين |
|---|---|---|
| `sm: md: lg: xl:` | من هذا العرض فأكثر (mobile-first، نفس نقاط توقف المحرّك) | الأصلي + الويب |
| `dark:` `print:` | الوضع الداكن / الطباعة | الويب (والأصلي يتجاهلها بأمان) |
| `hover:` | مرور: `bg fg o sh scale lift` | الويب |
| `press:` | ضغط: `scale` | الويب |
| `focus:` | تركيز: `ring` | الويب |

تُجمع مع أي رمز وأي نمط: `md:p24` · `dark:bg:#000` · `hover:bg:primary+10` · `md:card`. بادئة واحدة من نوعها في الرمز الواحد.

## حساب الألوان داخل الرمز
يتبع الثيم (يتحوّل إلى `lighten/darken/alpha/mix/contrast/saturate` في المحرّك و`color-mix()` في الويب):

| الصيغة | المعنى |
|---|---|
| `primary+20` / `primary-10` | تفتيح / تغميق |
| `primary/40` | شفافية 40٪ (تسلسل: `primary-10/50`) |
| `primary^30` / `primary^-30` | رفع / خفض التشبّع |
| `a~b` · `a~b~30` | مزج (حصة b = 50٪ أو 30٪) |
| `!primary` | أبيض أو داكن بحسب الأوضح فوق اللون |
| `a>b>c@135` | تدرّج (الزاوية بعد `@`) — في `bg:` و`tg:` |
| `mix(a,b,30)` · `rgb(…)` | أي دالة جاهزة تمرّ كما هي |

## الأحجام والمقاييس الجاهزة (Fx 3)
تُحوَّل وقت الترجمة إلى أرقام/نسب فتعطي نتيجة واحدة في الأصلي والويب والمتصفح. المقاييس تتطلّب `:` (مثل `p:md`) كي لا تلتبس بمفاتيح أخرى.

| الرمز | المقياس |
|---|---|
| `w h minw maxw minh maxh` `:` | `3xs 48 · 2xs 96 · xs 160 · sm 240 · md 360 · lg 480 · xl 640 · 2xl 800 · 3xl 960 · 4xl 1200` |
| كسور | `w:1/2` `w:2/3` `h:3/12` `maxw:3/4` → نسبة مئوية (المقام ≤ 100) |
| الشاشة | `w:screen` `h:screen` `sq:screen` · أعلام `screen wscreen hscreen wauto hauto` |
| `sq:` صناديق/أيقونات | `2xs 16 · xs 24 · sm 32 · md 48 · lg 64 · xl 96 · 2xl 128 · 3xl 192` |
| `fs:` الخط | `2xs 10 · xs 12 · sm 14 · md 16 · lg 18 · xl 20 · 2xl 24 · 3xl 30 · 4xl 36 · 5xl 48 · 6xl 60` + دلالي `caption 12 · label 13 · body 14 · subtitle 16 · title 20 · heading 28 · display 40` |
| `p m g px py gx gy inset` `:` | `none 0 · 2xs 2 · xs 4 · sm 8 · md 16 · lg 24 · xl 32 · 2xl 48 · 3xl 64` |
| `r:` الزوايا | `xs 4 · sm 8 · md 12 · lg 16 · xl 24 · 2xl 32 · 3xl 48` (وتبقى `pill soft round full`) |
| `lh:` / `leading:` | `none 1 · tight 1.2 · snug 1.35 · normal 1.5 · relaxed 1.65 · loose 2` |
| `ls:` / `tracking:` | `tighter -1 · tight -0.5 · normal 0 · wide 1 · wider 2 · widest 4` |
| `ar:` النسبة | `square video(16:9) photo(4:3) portrait(3:4) wide(21:9) cinema(2.39:1) golden story(9:16)` |
| `ctl:` حجم عنصر تحكّم | `xs sm md lg xl` ← ارتفاع أدنى + حشو أفقي + خط معاً (28/34/44/52/60) |

أمثلة: `w:2/3 maxw:xl` · `sq:lg r:md` · `fs:title fw:semibold lh:relaxed` · `ctl:lg r:pill` · `p:md g:sm md:p:lg` · `ar:video r:lg`.

### إضافات أخرى
- **أوزان الخط:** `fw:semibold` / `fw600` أو أعلام `thin light medium semibold heavy` → `bold` للمحرّك الأصلي + `font_weight` الدقيق (الأصلي والويب). `b` اللاحقة تغلب وزناً سابقاً.
- **ظلّ النص:** `ts:sm|md|lg|glow[:لون]` ← `text_shadow="dx dy blur لون"` (اللون اسم أو hex؛ `glow` الافتراضي primary). `ts:none` للإلغاء.
- **إزاحة:** `tx12 ty-8` أو `tx:md` (سمة `translate_x/y`، لا تتعارض مع rot/scale).
- **زخرفة:** `nodeco` · `overline` (إلى جانب `underline strike`).
- المتغيّرات تعمل معها: `md:w:1/2` · `dark:fs:lg`.

> ملاحظة: `ctl:sm` على زرّ في المحرّك الأصلي لا ينزل تحت ارتفاع اللمس الافتراضي (44)؛ في الويب يطبَّق كما هو.

## <Styles>: متغيّرات وأنماط ودوال
```rin
<Styles>
  $brand : #6C5CE7              // متغيّر نصّي: يُستبدل في أي رمز (bg:$brand-10)
  $pad   : p12 r8               // يصلح لسلسلة رموز كاملة
  card   : p16 r20 bg:surface   // نمط مسمّى → s="card md:card"
  chip($c) : px12 py6 pill bg:$c/25 fg:$c-20   // نمط بوسائط → s="chip(success)"
  Button : r24                  // حرف كبير = افتراضي لكل عناصر النوع
</Styles>
```
أنماط `Kind` و`$x` و`name($p)` تعمل في الأصلي والويب والمتصفح (RinWeb).

## s حيّة (RinWeb)
في المتصفح يمكن ربط الرموز بحالة: `s={active ? "bg:primary fg:auto" : "bg:surface"}`. تُفكّ وقت التطبيق وتحترم `md:`/`dark:`.
(المتغيّرات `$` والأنماط المسمّاة غير متاحة داخل `s={…}` الحيّة؛ استعملها في `s="…"` الثابتة.)

## وصول كامل لأي سمة
Fx اختصار لا سقف: أي سمة indsin تُكتب صراحة بجانبه (`<Card s="p16" pattern="dots" …>`) وتغلب `s=`.

## الأخطاء
```
bg:primry        ← لون غير معروف 'primry' — هل تقصد 'primary'؟
md:lg:p8         ← نقطة توقف واحدة فقط في الرمز الواحد
hover:p8         ← hover: يدعم bg · fg · o · sh · scale · lift
chip(a,b)        ← النمط 'chip' يحتاج 1 وسيط/وسائط لا 2
```

## ما يتجاهله كل مضيف
`dark: hover: press: focus:` و`lh ls glow pattern blur glass anim…` سمات ويب/محرّك؛ المحرّك الأصلي يتجاهل ما لا يرسمه بأمان (تُحفَظ كسمات بيانات). `indsin check` يحذّر عند اجتماع `dark:` بلا قيمة أساسية.

## وسائط
رموز `fit fpos look scrim lightbox lazy kenburns` وعنصر `<Compare>`: انظر [indsin_media_fx.md](indsin_media_fx.md).

## المعاينة الحية (أندرويد)
تعرض لوحة المعاينة الحية داخل المحرر رموز Fx بنفس نتيجة الويب قدر الإمكان:
- **ألوان محلولة من المحرك:** `bg:a>b@135` · `tg:` · `glow:` · `bd2:` · `ring:` · `patc:` تعمل مع أدوار الثيم ودوال اللون (`primary+20` · `a~b`) عبر الحقل `rattrs` في JSON الإطار.
- **نص:** `fw:` أوزان دقيقة · `i` · `ls` · `lh` · `up low cap` · `u strike overline` · `ts:` ظلّ نص · `tg:` نص متدرّج.
- **زجاج:** `glass` تقريب (طبقة شفافة + حدّ) لأن Canvas بلا blur خلفي.
- **نقاط التوقف:** زرّ عرض الجهاز يعرض النقطة الحالية (`390 · sm`)، وقائمة «نقاط التوقف (Fx)» تقفز مباشرة إلى 360/600/840/1200 لتجربة `sm: md: lg: xl:`.
- لا تعمل في المعاينة الأصلية (تُحفظ فقط): `hover: press: focus: dark: print:` والحركة والتمويه الخلفي — جرّبها في معاينة المتصفح (RinWeb / فتح في المتصفح).
- **أدوات الشاشة (قائمة «المزيد»):** «وضع التحديد» (لمسة على الشكل ← ينتقل المحرر إلى سطره ويعرض النوع والمقاسات في شريط الحالة) و«إظهار حدود العناصر» لكشف الحشو والهوامش.
- **هيكل الصفحة والاتصالات (قائمة «المزيد»):** شجرة العناصر الحيّة (النوع#الاسم · المقاس · ⚡ إن كان فيه onTap) وقائمة ما تتصل به الصفحة: حاويات api/storage (baseUrl · path · method) ونداءات الشبكة ومتغيّرات warp والملفات/المكتبات والتنقّل والروابط. اللمس على أي سطر ينقل المحرر إلى سطره.
- **رسم الطبقات (قائمة «المزيد»):** مخطط دقيق بهندسة المحرك نفسها؛ كل مستوى تداخل بلون (L0…L7) مع مفتاح ألوان، والأوراق أكثف تعبئة، وعلى كل مربع النوع#الاسم والمقاس.
