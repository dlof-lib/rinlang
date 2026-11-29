# رموز وحروف الهروب في Rin (Escape Sequences)

نظام هروب واحد موحّد يعمل في **كل** أنواع النصوص:

| النوع | مثال |
|---|---|
| نص عادي | `"مرحباً\n\N{rocket}"` |
| نص قالبي (backtick) | `` `السعر: ${p}\s{2}\N{euro}` `` |
| مواصفة التنسيق داخل القالب | `` `${x:\u{2A}>10}` `` |
| مترجم `rinc` الأصلي | نفس القواعد حرفياً |
| وقت التشغيل | `unescape(s)` / `escape(s)` |

المحرّك في ملف واحد `app/src/main/cpp/rin_escape.h` يستعمله `rin_lexer.cpp` و`rinc.cpp` ودوال وقت التشغيل — فلا يوجد
مصدران للحقيقة. الأمثلة الكاملة: `examples/escapes_tour.rin` · الاختبار: `tests/print/escapes.rin`.

> **التوافق الخلفي:** أي تسلسل غير معروف أو غير صالح (`\q` · `\xZZ` · `\N{اسم_خاطئ}` · `C:\Users`) يبقى كما كان دائماً:
> تُحذف الشرطة ويبقى الحرف التالي حرفياً. لا ينكسر أي كود قديم. (الجديد فقط: حروف كانت بلا معنى — مثل `\s` و`\e` و`\b` — صار لها معنى.)

---

## 1) الكلاسيكية

| التسلسل | المعنى | | التسلسل | المعنى |
|---|---|---|---|---|
| `\n` | سطر جديد (LF) | | `\a` | جرس (BEL) |
| `\t` | جدولة أفقية | | `\b` | backspace |
| `\r` | CR | | `\f` | صفحة جديدة |
| `\0` | NUL | | `\v` | جدولة رأسية |
| `\e` `\E` | مفتاح ESC (0x1B) | | `\\` | شرطة مائلة |
| `\"` `\'` `` \` `` | علامات الاقتباس | | `\/` `\$` | `/` و`$` |

الثماني: `\0NN` (حتى ثلاث خانات، ≤ `\0377`): `\033` = ESC · `\012` = سطر جديد.

## 2) أرقام يونيكود — بخمس طرق

| التسلسل | يعني | مثال |
|---|---|---|
| `\xHH` | رمز بخانتين hex | `\x41` ← A · `\xE9` ← é |
| `\uHHHH` | رمز بأربع خانات | `\u0627` ← ا |
| `\UHHHHHHHH` | رمز بثماني خانات | `\U0001F600` ← 😀 |
| `\u{…}` · `\x{…}` | **قائمة** رموز hex (فراغ أو فاصلة) | `\u{1F468 200D 1F4BB}` ← 👨‍💻 |
| `\o{…}` | ثماني | `\o{101}` ← A |
| `\d{…}` | عشري | `\d{128512}` ← 😀 · `\d{72,105}` ← Hi |
| `\B{…}` | ثنائي | `\B{1000001}` ← A |
| `\X{HH HH …}` | **بايتات UTF-8 خام** | `\X{E2 82 AC}` ← € |

- أزواج surrogate تُدمج تلقائياً: `\uD83D\uDE00` ← 😀. وأي surrogate منفرد يصبح `U+FFFD`.
- `\xHH` يعطي **رمزاً** (`\xE9` = é بالـ UTF-8 الصحيح) أما `\X{}` فيكتب البايتات كما هي.
- داخل `{…}` تُقبل البادئات `U+` و`0x`: `\u{U+41, 0x42}` ← AB.

## 3) الأسماء — `\N{اسم}` و `\:اسم:`

أكثر من **1380 اسماً** (الفهرس الكامل: `docs/ESCAPES_NAMES.md`، أو `charNames()` وقت التشغيل).
`\:اسم:` اختصار لـ `\N{اسم}` للاسم الواحد. وفي `\N{…}` يمكن وضع عدة أسماء بفواصل، أو `U+XXXX`:

```rin
print("\N{heart} \:fire: \N{euro, pound, yen} \N{U+0627, alef}");
print("\:flag-sa: \:flag-eg: \:flag-lb: \:key-7:");
```

| المجموعة | أمثلة |
|---|---|
| حروف عربية | `alef` `ba` `ta` `jeem` `ain` `ghain` `lam` `yeh` `teh-marbuta` `hamza` `lam-alef` `allah` `bismillah` |
| تشكيل وتطويل | `fatha` `damma` `kasra` `sukun` `shadda` `fathatan` `dammatan` `kasratan` `tatweel` |
| ترقيم وأرقام عربية | `ar-comma` `ar-semicolon` `ar-question` · `ar0`…`ar9` (٠…٩) · `fa0`…`fa9` (۰…۹) |
| **اتجاه النص (Bidi)** | `rlm` `lrm` `alm` `rle` `lre` `rlo` `lro` `pdf` `rli` `lri` `fsi` `pdi` |
| فراغات وأحرف خفية | `nbsp` `nnbsp` `thinsp` `hairsp` `ensp` `emsp` `zwsp` `zwj` `zwnj` `wj` `shy` `bom` |
| تحكّم | `nul` `bel` `bs` `tab` `lf` `cr` `esc` `del` `ls` `ps` |
| اقتباس وطباعة | `laquo` `raquo` `ldquo` `rdquo` `bullet` `ellipsis` `endash` `emdash` `section` `pilcrow` |
| رياضيات | `plusminus` `times` `divide` `ne` `le` `ge` `approx` `infinity` `sqrt` `sum` `integral` `pi` `forall` |
| يونانية | `alpha`…`omega` · `big-alpha`…`big-omega` |
| مرتفع/منخفض/دوائر | `sup0`…`sup9` · `sub0`…`sub9` · `circled-1`…`circled-20` · `roman-1`…`roman-12` · `die-1`…`die-6` |
| عملات | `dollar` `euro` `pound` `yen` `rupee` `shekel` `riyal` `lira` `ruble` `bitcoin` … |
| أسهم وأشكال | `arrow-left` `arrow-right` `darrow-lr` `tri-up` `square-black` `circle-white` `star-black` `check` `cross` |
| رسم الجداول | `box-h` `box-v` `box-tl` `box-tr` `box-bl` `box-br` `box-hh` `box-dtl` `box-rtl` `full-block` `shade-light` |
| وجوه وإيماءات | `smile` `laugh` `wink` `heart-eyes` `cool` `thinking` `cry` `angry` `thumbsup` `clap` `pray` `wave` |
| قلوب ورموز | `heart` `broken-heart` `blue-heart` `fire` `100` `boom` `sparkles` `tada` `rocket` `trophy` `crown` |
| أشياء | `bulb` `lock` `key` `link` `book` `folder` `calendar` `computer` `mobile` `gear` `bell` `globe` |
| حالة | `ok` `no` `warn` `stop` `info` `red-circle` `green-circle` `green-square` `recycle` |
| طبيعة وحيوان وطعام | `sun` `moon` `rain` `rainbow` `tree` `camel` `dromedary` `cat` `dog` `falafel` `coffee-cup` `pizza` |
| أعلام (ديناميكي) | `flag-sa` `flag-ae` `flag-eg` `flag-lb` `flag-jo` `flag-iq` `flag-ma` … أي حرفين ISO |
| مفاتيح مربّعة (ديناميكي) | `key-0`…`key-9` `key-hash` `key-star` |

الأسماء لا تتأثر بحالة الأحرف ولا بـ `_` مقابل `-` مقابل الفراغ: `\N{Heart Eyes}` = `\:heart-eyes:` = `\:heart_eyes:`.
الاسم المجهول لا يكسر شيئاً: `"\:nope:"` يبقى `:nope:` حرفياً.

## 4) الألوان والتنسيق — `\c{…}`  (ANSI بلا حفظ أكواد)

```rin
print("\c{red,bold}خطأ\c{/} \c{green}تم\c{/} \c{bg:blue,white} شريط \c{/}");
print("\c{#ff8800}برتقالي\c{/}  \c{c208}لون 256\c{/}  \c{bg:#003 bright-yellow}مركّب\c{/}");
```

| الوصف | القيم |
|---|---|
| ألوان أساسية | `black red green yellow blue magenta cyan white` · `gray` |
| ألوان ساطعة | `bright-red` · `light-red` · `hi-red` |
| ألوان مسمّاة | `orange pink purple brown teal gold lime navy maroon olive silver coral salmon indigo violet crimson turquoise sky mint lavender beige khaki tan plum rose` |
| RGB | `#f80` · `#ff8800` |
| لوح 256 | `c0`…`c255` |
| الخلفية | `bg:red` · `bg-red` · `on-red` · `bg:#003` · `bg:c208` |
| أنماط | `bold` `dim` `italic` `underline` `blink` `reverse` `hidden` `strike` `double-underline` `overline` (اختصارات: `b i u s`) |
| إيقاف نمط | `/bold` · `no-bold` · `/underline` · `/fg` · `/bg` |
| إعادة ضبط | `/` أو `reset` أو فارغ `\c{}` |

الفواصل بين العناصر: فاصلة أو فراغ أو `+`. وصف خاطئ (`\c{redd}`) يبقى حرفياً كأي تسلسل غير صالح.
`ansi("red,bold")` يعطي التسلسل نفسه كدالة، و`ansiStrip(s)` يحذف الألوان (لقياس الطول أو الحفظ).

## 5) التكرار والفراغ

| التسلسل | المعنى |
|---|---|
| `\R{20:=}` | يكرّر `=` عشرين مرة (حتى 65536) — النص المكرَّر قد يحوي هروباً: `\R{3:\:star:}` ← ★★★ |
| `\s` | فراغ حقيقي (يحمي الفراغ الطرفي) · `\s{4}` أربعة فراغات |
| `\z` | يبتلع كل الفراغات والأسطر التالية (Lua-style) — لتقسيم نص طويل بلا فراغات زائدة |
| `\` + سطر جديد | متابعة السطر (يدعم CRLF أيضاً) |

```rin
let msg = "السطر الأول \z
           يكمل هنا بلا فراغ زائد";
print("\R{30:\N{box-h}}");
```

## 6) داخل القوالب (backtick)

كل ما سبق يعمل، إضافةً إلى `` \` `` و`\$` (لمنع `${`) و`\}`:

```rin
print(`\c{bold}${name}\c{/} \N{arrow-right} \R{3:\:star:}  \$100`);
```

داخل `{…}` لا يخرج أي تسلسل ذي أقواس عن نص القالب أو عن `${`؛ إن لم يكتمل فالتسلسل حرفي.

---

## دوال وقت التشغيل

| الدالة | وظيفتها |
|---|---|
| `unescape(s)` | يفكّ كل التسلسلات داخل نص (مفيد لنص قادم من ملف أو شبكة) |
| `escape(s[, mode])` | العكس. الأنماط: `"basic"` (افتراضي) · `"ascii"` (`\u{..}` لكل غير ASCII) · `"json"` (JSON صالح بـ surrogates) · `"named"` (`\:اسم:`) · `"invisible"` (يكشف الأحرف الخفية/الاتجاهية فقط) |
| `ansi(spec)` | تسلسل ANSI من وصف: `ansi("red,bold")` |
| `ansiStrip(s)` | يحذف كل تسلسلات ANSI |
| `charByName(name)` | الحرف من اسمه (أو `nil`): `charByName("heart")` · `charByName("flag-sa")` · `charByName("U+0627")` |
| `charName(ch)` | أقصر اسم معروف لأول حرف (أو `nil`) |
| `charNames([filter])` | مصفوفة بكل الأسماء، أو التي تحوي `filter` |
| `uchr(cp, …)` | نص UTF-8 من رقم/أرقام يونيكود: `uchr(128512)` · `uchr(72, 105)` |
| `uord(s)` | رقم يونيكود لأول حرف (بخلاف `ord` التي تعيد أول **بايت**) |

```rin
print(escape("مرحبا\u200f", "invisible"));   // مرحبا\:rlm:
print(escape("é😀", "json"));                // \u00E9\uD83D\uDE00
print(unescape("\\N{heart} \\u{41}"));       // ❤️ A
print(len(charNames("arrow")));
```

## ملاحظات تقنية

- ما ينتج من الهروب يدخل النص كما هو (UTF-8)؛ `\0` يضع بايت NUL فعلياً في نص المفسِّر، أما في `rinc` (نصوص C) فيقطع الطباعة عنده.
- `rinc` يكتب محارف التحكّم في C بالثماني الثلاثي (`\033`) بدل `\x1b` — لأن `"\x01A"` في C كان يُقرأ حرفاً واحداً.
- حدود الأمان: `\R` ≤ 65536 تكراراً و≤ 1MB ناتجاً، وعمق التداخل ≤ 3.
- لإضافة اسم جديد: عدّل `tools/gen_escape_names.py` ثم `python3 tools/gen_escape_names.py > app/src/main/cpp/rin_escape_names.h`.
- تلوين المحرّرات: `syntaxes/rin.tmLanguage.json` (و`editors/vscode-indsin/`) يميّز الآن كل فئة هروب بلون مستقل
  (`escape.named` · `escape.style` · `escape.repeat` · `escape.unicode`).

---

## 7) مقاطع منسَّقة ومحوِّلات نص (تجمع الهروب مع مفاهيم أخرى)

صيغتها `\X{…}` والنص الداخلي **يُفكّ هو نفسه** (تداخل حتى عمق 3): `\C{green,bold|\N{check} \^{done}}`.

| التسلسل | يفعل | مثال ← الناتج |
|---|---|---|
| `\C{style\|نص}` | يلوّن ثم **يعيد الضبط تلقائياً** | `\C{red,bold\|خطر}` ← خطر بالأحمر العريض |
| `\^{نص}` · `\_{نص}` | أحرف كبيرة / صغيرة (ASCII) | `\^{abc}` ← ABC |
| `\P{w:نص}` | حشو لليمين إلى عرض `w` | `\P{6:ab}` ← `ab····` |
| `\p{w:نص}` | حشو لليسار | `\p{6,0:42}` ← `000042` |
| `\M{w:نص}` | توسيط (والحشو بعد الفاصلة) | `\M{8,*:ab}` ← `***ab***` |
| `\>{نص}` `\<{نص}` `\A{نص}` | عزل اتجاه Unicode (RLI / LRI / FSI) — يمنع تبعثر نص عربي بين إنجليزي | `\>{abc}` |
| `\K{url\|نص}` | رابط قابل للنقر في الطرفية (OSC 8) | `\K{https://x.y\|موقع}` |
| `\J{نص}` · `\H{نص}` | هروب JSON / HTML للنص | `\H{<a>&}` ← `&lt;a&gt;&amp;` |

- الحشو يقيس **عرض الطرفية الحقيقي**: ألوان ANSI تُهمل، والتشكيل والأحرف الخفية = 0، والإيموجي والصينية = 2.
- لا يقصّ الحشو أبداً: نص أعرض من `w` يبقى كما هو.
- فشل التسلسل (لون خطأ، `\P{x:y}`، غياب `|`) يبقيه حرفياً كالمعتاد.
- داخل القوالب: `` `[\P{5:${n}}]` `` لا يعمل لأن `${` داخل المقطع تبقى للقالب؛ استعمل `fit(n, 5)` أو `\c{..}…\c{/}`.

```rin
print("\C{bold,cyan|\M{30,\N{box-h}: عنوان }}");
print("\P{12:الاسم}\p{8:السعر}");
print("\K{https://example.com|اضغط هنا} \A{user@example.com}");
```

## 8) دوال تجمع الهروب مع العرض والاتجاه والإطارات

| الدالة | وظيفتها |
|---|---|
| `displayWidth(s)` | عرض النص بخلايا الطرفية (يتجاهل ANSI والتشكيل؛ الإيموجي والصينية = 2) |
| `style(text, spec)` | لفّ نص بلون/نمط ثم إعادة الضبط: `style("خطأ", "red,bold")` |
| `fit(text, w[, align[, fill]])` | حشو لعرض الخلايا: `align` = `"left"` · `"right"` · `"center"` |
| `bidi(text[, dir])` | عزل اتجاه: `"rtl"` · `"ltr"` · `"auto"` (الافتراضي) |
| `hyperlink(url, text)` | رابط قابل للنقر (`link` كلمة محجوزة في اللغة فلا تصلح اسماً) |
| `box(text[, kind[, color]])` | إطار حول نص متعدد الأسطر: `"round"` (افتراضي) · `"light"` · `"heavy"` · `"double"` · `"ascii"` |

```rin
print(box("مرحباً\nأهلاً بك في Rin", "round", "cyan"));
print(fit("الاسم", 10) + fit("42", 6, "right"));
print(displayWidth("\c{red}مرحبا\c{/}"));   // 5
```

## 9) تدرّج ولفّ وأرقام عربية وأدوات نص

| التسلسل | يفعل | مثال |
|---|---|---|
| `\G{c1,c2,…\|نص}` | **تدرّج** truecolor لكل حرف (حتى عدة نقاط). `bg:` للخلفية، و`rainbow` أو فراغ = قوس قزح | `\G{#ff0000,#0000ff\|Rin}` · `\G{rainbow\|مرحبا}` |
| `\W{w:نص}` | التفاف كلمات بعرض الطرفية (الكلمة الأطول تُكسر) | `\W{30:نص طويل…}` |
| `\I{n:نص}` · `\I{n,pad:نص}` | إزاحة كل سطر بـ `n` فراغاً (أو بحرف `pad`) | `\I{4:a\nb}` |
| `\T{w:نص}` · `\T{w,…:نص}` | قصّ إلى عرض `w` مع `…` (أو علامتك) | `\T{8:مرحبا بكم}` |
| `\#{ar\|نص}` `\#{fa\|…}` `\#{en\|…}` | تحويل الأرقام: عربية ٠١٢ / فارسية ۰۱۲ / لاتينية | `\#{ar\|2026}` ← ٢٠٢٦ |
| `\#{sep\|نص}` · `\#{sep,ar\|…}` | فواصل الآلاف (تُجمع مع التحويل) | `\#{sep\|1234567}` ← 1,234,567 |
| `\Z{نص}` | خط يتوسط الحروف (دامج U+0336) | `\Z{old}` |
| `\F{نص}` | عرض كامل `ＡＢＣ` | `\F{Rin}` |
| `\~{نص}` | عكس الحروف (التشكيل يبقى ملتصقاً) | `\~{abc}` ← cba |
| `\Q{نص}` | اقتباس “ ” | `\Q{hi}` |

كلها تفكّ نصها الداخلي بتداخل، وتحفظ ألوان ANSI داخل `\W` و`\T`، والفاشل منها يبقى حرفياً.

دوال وقت التشغيل المقابلة:

| الدالة | وظيفتها |
|---|---|
| `toArabicDigits(s[, "ar"\|"fa"])` · `fromArabicDigits(s)` | تحويل الأرقام (ويحوّل `٫ ٬ ،` إلى `. , ,`) |
| `groupDigits(s[, sep])` | فواصل الآلاف: `groupDigits("1234567")` ← `1,234,567` |
| `truncateWidth(s, w[, ellipsis])` | قصّ بعرض الخلايا |
| `wrapText(s, w)` · `indentLines(s, n[, pad])` | التفاف وإزاحة |
| `gradient(text[, c1, c2, …])` · `rainbow(text)` | تدرّج لكل حرف |
| `reverseText(s)` · `fullwidth(s)` | عكس · عرض كامل |
| `stripInvisible(s)` | يحذف `rlm lrm alm` والعزل و`zwsp` و`bom`… |
| `isRtl(s)` | `true` إن غلب العربي/العبري على النص |
| `codepoints(s)` | مصفوفة أرقام يونيكود لكل حرف |

```rin
let price = 1234567;
print(`${toArabicDigits(groupDigits(str(price)))} \N{riyal}`); // ١,٢٣٤,٥٦٧ ﷼   (داخل القوالب استعمل الدوال، لا \#{..${x}..})
print("\#{sep,ar|1234567} \N{riyal}");               // نفس الناتج لقيمة ثابتة
print("\G{#00c6ff,#0072ff|\M{24,-: Rin }}");
print(wrapText("نص طويل جداً يحتاج إلى التفاف على عدة أسطر", 16));
```

> `indent` كلمة محجوزة (تخطيط) لذلك اسم الدالة `indentLines`. وكذلك `link` فالدالة `hyperlink`.
