# RinPP — المعالج المسبق

- جديد: `rin_preproc.h` (ترويسة واحدة): `##define/##undef/##if/##ifdef/##ifndef/##elif/##else/##endif/##include/##pragma once/##error/##warning`، ماكروات دالّية، `__LINE__ __FILE__ __OS__ __RIN_PP__`.
- مُنشئ `Lexer` يستدعيه تلقائياً (يغطي CLI وRinStudio والمكتبات وimport) — لا يكلّف شيئاً بلا `##`.
- CLI: `-D -U -I -E --no-preprocess` + متغيّرات `RIN_PP_DEFINE/RIN_PP_INCLUDE/RIN_NO_PP`. rinc: نفس الخيارات.
- أرقام الأسطر محفوظة؛ التضمين يُسطَّح في سطر التوجيه. انظر docs/PREPROCESSOR.md.
