# RinPP — المعالج المسبق

- جديد: `rin_preproc.h` (ترويسة واحدة): `RIN___define/RIN___undef/RIN___if/RIN___ifdef/RIN___ifndef/RIN___elif/RIN___else/RIN___endif/RIN___include/RIN___pragma once/RIN___error/RIN___warning`، ماكروات دالّية، `__LINE__ __FILE__ __OS__ __RIN_PP__`.
- مُنشئ `Lexer` يستدعيه تلقائياً (يغطي CLI وRinStudio والمكتبات وimport) — لا يكلّف شيئاً بلا `RIN___`.
- CLI: `-D -U -I -E --no-preprocess` + متغيّرات `RIN_PP_DEFINE/RIN_PP_INCLUDE/RIN_NO_PP`. rinc: نفس الخيارات.
- أرقام الأسطر محفوظة؛ التضمين يُسطَّح في سطر التوجيه. انظر docs/PREPROCESSOR.md.

- حاويات: `RIN___container T(p)`/`RIN___endcontainer` قالب، `RIN___make T(args) as Name [kind=K]` يولّد `@container`، `RIN___with T(args)` يدرج الجسم؛ مدمجات `__CONTAINER__ __CONTAINER_KIND__ __CONTAINER_DEPTH__`. ماكروات متغيّرة الوسائط و`__CAT/__STR`.

- أقواس الاستدعاء: ماكروات وقوالب حاويات بـ `()` أو `[]` أو `{}` (تطابق صارم للأقواس المتداخلة)، والفاصل `;` عند كتابة المعاملات مفصولة به (`MAX2(a; b)`). اختبارات: `preproc_brackets*`.
- اختصارات التوجيهات: مدمجة (`def un ifd ifn ei el fi inc ct endct mk wi err warn once`) ومعرَّفة من المستخدم `RIN___alias SHORT DIRECTIVE` / `RIN___unalias`. اختبار: `preproc_shortcuts`.
