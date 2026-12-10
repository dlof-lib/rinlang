## امتدادات الأدوار: `.rint` · `.rinh` · `.rinm` · `.rind`

أربعة امتدادات ملفات جديدة هي جزء من لغة Rin نفسها (ملفات نصية بلغة Rin، لا أدوات خارجية)، لكل منها دور يُفرَض:

- `.rint` اختبارات: `test/suite/before_each/expect_*` تُحقَن تلقائياً؛ `rin run x.rint` و`rin test` (يلتقط `.rin` و`.rint`)؛ رمز خروج 1 عند الفشل.
- `.rinh` إعلانات: `let/text/fun/class/enum/@import` فقط، وقيم `let` نقية (بلا نداءات)؛ يُفحص عند `@import`.
- `.rinm` ماكرو: توجيهات `RIN___` وتعليقات فقط؛ يفرضه المعالج المسبق عند `RIN___include`؛ و`@import` له مرفوض برسالة إرشادية.
- `.rind` بيانات: حرفيات Rin فقط (مفاتيح بلا اقتباس، تعليقات، فاصلة أخيرة في الخرائط)، تُستورَد كـ JSON (`as`/مباشر/`import {…} from`) بلا تنفيذ أي كود.

الأوامر: `rin check|run x.rinh|x.rinm|x.rind`. الأسماء العارية بهذه الامتدادات لا تُحوَّل إلى `lib/`.
الملفات: `rin_filetypes.h` (جديد) · `rin_preproc.h` · `rin_interpreter.cpp` · `cli/linux/src/main.cpp` · `editors/vscode-rin/package.json` · `linguist-submission/languages.yml.patch` · `NewFileDialog.kt` · `RinFs.kt`.
التوثيق: `docs/FILE_EXTENSIONS.md` — الأمثلة: `examples/file_types/` — الاختبارات: `tests/file_types/run.sh` + `tests/verification/file_roles.rin`.
