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
