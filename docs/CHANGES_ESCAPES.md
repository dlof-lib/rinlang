# رموز وحروف الهروب الموحّدة (escape sequences) — Rin

> محرّك واحد `app/src/main/cpp/rin_escape.h` يخدم النصوص العادية والقوالب و`rinc` ووقت التشغيل. التوثيق: `docs/ESCAPES.md`.

- **كلاسيكية جديدة:** `\0 \a \b \f \v \e \E \' \/ \$` والثماني `\033`.
- **أرقام:** `\xHH \uHHHH \UHHHHHHHH` و`\u{..}`/`\x{..}` كقوائم (ZWJ) ودمج surrogate، و`\o{} \d{} \B{}` و`\X{}` للبايتات الخام.
- **أسماء:** `\N{name}` و`\:name:` — 1384 اسماً (عربية وتشكيل واتجاه Bidi وعملات ورموز وإيموجي) + `\:flag-xx:` و`\:key-N:`.
- **ألوان:** `\c{red,bold}` `\c{#ff8800}` `\c{bg:blue}` `\c{c208}` `\c{/}`.
- **تكرار وفراغ:** `\R{20:=}` `\s` `\s{4}` `\z` ومتابعة السطر تدعم CRLF.
- **دوال:** `unescape escape ansi ansiStrip charByName charName charNames uchr uord` (`rin_extra_natives15.cpp`).
- **مقاطع ومحوِّلات (جولة 2):** `\\C{red|نص}` `\\^{} \\_{}` `\\P{w:} \\p{w:} \\M{w:}` `\\>{} \\<{} \\A{}` `\\K{url|نص}` `\\J{} \\H{}` — النص الداخلي يُفكّ بتداخل.
- **دوال العرض:** `displayWidth style fit bidi hyperlink box` (حشو بعرض الطرفية الحقيقي، عزل اتجاه، روابط OSC 8، إطارات).
- **جولة 3:** `\\G` تدرّج/قوس قزح · `\\W` التفاف · `\\I` إزاحة · `\\T` قصّ · `\\#` أرقام عربية/فارسية وفواصل آلاف · `\\Z \\F \\~ \\Q`؛ ودوال `toArabicDigits fromArabicDigits groupDigits truncateWidth wrapText indentLines gradient rainbow reverseText fullwidth stripInvisible isRtl codepoints`.
- **توافق:** أي تسلسل غير معروف/غير صالح يبقى كالسابق (تُحذف الشرطة ويبقى الحرف).
- **إصلاح في rinc:** محارف التحكّم تُكتب في C بالثماني الثلاثي (`\033`) بدل `\x1b` (كان `"\x01A"` يُقرأ حرفاً واحداً).
- **ملفات جديدة:** `rin_escape.h` `rin_escape_names.h` (مُولَّد) `tools/gen_escape_names.py` `docs/ESCAPES.md` `docs/ESCAPES_NAMES.md`
  `tests/print/escapes.rin(+.expected)` `examples/escapes_tour.rin` · **معدّلة:** `rin_lexer.cpp` `rin_interpreter.cpp/.h`
  `compiler/rinc.cpp` `app/src/main/cpp/rinc.cpp` `syntaxes/rin.tmLanguage.json` `editors/vscode-indsin/syntaxes/rin.tmLanguage.json`
