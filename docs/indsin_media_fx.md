# Fx Media — وسائط احترافية بسمة واحدة

امتداد لـ [Fx](indsin_fx.md): رموز وسائط داخل `s="…"` نفسها، تُفكّ وقت الترجمة وتعمل في **الويب** (`indsin2web`) و**RinWeb** بتطابق كامل مع المفكّك الأصلي (يتحقق `tests/indsin_fx/parity.sh`). المحرّك الأصلي يحفظها كسمات بيانات ويتجاهل ما لا يرسمه.

```rin
<Card s="r:lg clip h:xl rel">
  <Image src={photo} s="abs inset0 wfull hfull fit:cover fpos:top look:warm kenburns lazy"/>
  <Column s="abs inset0 p:md end scrim:bottom"><Text s="fs:3xl fg:#fff">عنوان</Text></Column>
</Card>
<Image src="a.jpg" s="sq:xl r:md fit:cover lightbox:trip"/>
<Compare before="old.jpg" after="new.jpg" before_label="قبل" after_label="بعد" split=50 s="maxw:xl"/>
```

| الرمز | المعنى |
|---|---|
| `fit:cover\|contain\|fill\|none\|down` | ملاءمة الوسائط داخل الصندوق (`down` = scale-down) مع تصحيح «هل تقصد…؟» |
| `fpos:top\|bottom\|left\|right\|center\|tl\|tr\|bl\|br\|30/20` | نقطة التركيز عند القصّ (نسب مئوية بالصيغة `س/ص`) |
| `look:<اسم>` | فلتر جاهز: `mono noir sepia vivid fade warm cool dream vintage dramatic none` |
| `look:a+b100…` | دمج فلاتر وقيم: `bright contrast saturate gray sepia invert` (نسبة %) · `hue90` (درجات) · `blur2` (px). مثال `look:noir+bright110` |
| `scrim:bottom\|top\|left\|right\|full[:لون]` | تدرّج حماية فوق الصورة لقراءة النص (الافتراضي أسود 65٪؛ `scrim:top:black/50`). يوضع على **الحاوية** وتبقى الصورة خلفه |
| `lightbox` / `lightbox:مجموعة` | عرض بملء الشاشة: تنقّل بالأسهم/السحب (يراعي RTL)، تكبير بالنقر، `Esc`، فتح بـ`Enter`، حبس التركيز، تحميل مسبق للجارتين |
| `lazy` | `loading=lazy` + `decoding=async` |
| `duotone:ظلال>إضاءات` | تلوين ثنائي: `duotone:#1B1B3A>#FFB703` · `duotone:primary>white`. مرشّح SVG (feComponentTransfer) على الصورة/الفيديو؛ لا يُجمع مع `look:` (كلاهما `filter`). الألوان تُحسب لحظة التطبيق |
| `parallax` | تحريك الصورة بنسبة أبطأ من التمرير مع تكبير 1.18 لإخفاء الحواف؛ ضعها داخل حاوية `clip` (يتعطل مع `prefers-reduced-motion`) |
| `inview` | للفيديو: يُشغَّل صامتاً ومتكرراً عند ظهور نصفه ويتوقف عند الخروج |
| `shimmer` | هيكل تحميل: وميض لامع على الصورة/الفيديو حتى يكتمل التحميل ثم ظهور تدريجي (يحترم `prefers-reduced-motion`) |
| `kenburns` | تكبير/تحريك بطيء متناوب (14s، يوقفه `prefers-reduced-motion`). ضع الصورة داخل حاوية `clip` |

## `<Compare>` — مقارنة قبل/بعد
`before` · `after` · `split` (البداية %، الافتراضي 50) · `before_label` · `after_label` · `compare_alt`. تُسحب بالمؤشر/اللمس أو بالأسهم على المقبض (`Shift` ×5، `Home/End`)، وهي `role=slider` بقيمة `aria-valuenow`. النسبة الافتراضية 16:9 وتُغيَّر بـ`ar:`.

## ملاحظات
- `look:` و`blur` (Fx) يكتبان `filter` كلاهما؛ لا تجمعهما، استعمل `blur2` داخل `look:`.
- الفلاتر تعمل أيضاً على `<Video>`؛ `lightbox` للصور (أو حاوية تضمّ `<img>`).
- أخطاء بنفس أسلوب Fx: `look:nior` ← «هل تقصد 'noir'؟».

مثال: `examples/samples/indsin_media_fx.rin` · اختبارات: `bash tests/indsin_fx/parity.sh` و`bash tests/indsin2web/run.sh`.

## `<LinkCard>` — بطاقة رابط للوسائط
```rin
<LinkCard href="https://youtu.be/aqz-KE-bpKQ" link_title="عنوان" link_desc="وصف" link_image={thumb} embed=true s="maxw:xl"/>
```
`href` · `link_title` · `link_desc` · `link_image` · `embed`.
- **آمنة:** تُقبل `http/https/mailto/tel` فقط؛ `javascript:` وأشباهه تُعرض نصاً بلا رابط. الروابط الخارجية بـ`target=_blank rel="noopener noreferrer"`.
- **تتعرّف على المزوّد:** YouTube (watch / shorts / youtu.be / embed / live) وVimeo؛ تظهر «YouTube · المضيف» وزر تشغيل على الصورة.
- **`embed=true`:** نقرة على الصورة تشغّل الفيديو داخل البطاقة عبر `youtube-nocookie.com` / `player.vimeo.com` في iframe بـ`sandbox`، ولا يُحمَّل شيء قبل النقر (خصوصية).
- زرّ مشاركة (`navigator.share`، وإلا نسخ الرابط مع ✓).
- لا تجلب العنوان/الصورة تلقائياً من الصفحة الهدف (المتصفح يمنع ذلك بـCORS)؛ مرّرها أنت أو من API.

## `<Gallery>` — معرض جاهز
```rin
<Gallery images="a.jpg|b.jpg|c.jpg" captions="الأولى|الثانية|الثالثة" gallery_min=140 gallery_ratio="4:3"/>
```
شبكة تتكيّف مع العرض (`gallery_min` أدنى عرض للخلية، `gallery_ratio` نسبة الخلية، الافتراضي مربّع) والمعرض مدمج: كل صورة تفتح Lightbox بتنقّل داخل مجموعة المعرض وتعليقها من `captions`. `images` تقبل `|` (أو الفاصلة إن لم تكن الروابط `data:` ففيها فواصل). يمكن أيضاً وضع `<Image>` أبناءً مباشرة فتصير ضمن المجموعة تلقائياً.

## `<AudioPlayer>` — مشغّل صوت
```rin
<AudioPlayer src="song.mp3" track="العنوان" artist="الفنان" cover="cover.jpg" s="maxw:xl"/>
```
تشغيل/إيقاف · شريط بحث · رجوع 10ث وتقدّم 30ث · سرعة (1 · 1.25 · 1.5 · 2 · 0.75) · الوقت · **تشغيل واحد في الصفحة** (يوقف غيره) · أزرار شاشة القفل عبر Media Session · حالة خطأ واضحة. المصادر المقبولة: `http/https/blob:/data:audio`. الأزرار بـ`aria-label` والشريط `range` أصلي (أسهم لوحة المفاتيح).

## تحسينات Lightbox
- **سحب** الصورة المكبَّرة (نقر للتكبير عند نقطة النقر، سحب للتنقّل، نقر لإلغاء التكبير).
- زرّ **تنزيل** `⭳`، وتبويب Tab محصور داخل الأزرار.

## `<Slideshow>` — عرض شرائح
```rin
<Slideshow images="a.jpg|b.jpg|c.jpg" captions="أ|ب|ج" slide_interval=4000 slide_zoom=true s="maxw:xl"/>
```
تلاشٍ متقاطع · نقاط (`aria-current`) · أسهم (تراعي RTL) · سحب باللمس · أسهم لوحة المفاتيح · تعليقات. التشغيل التلقائي (`slide_interval` بالمللي ثانية، الافتراضي 4500، و`0` يوقفه) **يتوقف عند التحويم والتركيز وإخفاء التبويب**، ويُعطَّل كلياً مع `prefers-reduced-motion`. `slide_zoom` يضيف تكبيراً بطيئاً (Ken Burns) للشريحة الفعّالة. النسبة الافتراضية 16:9 وتُغيَّر بـ`ar:`.
