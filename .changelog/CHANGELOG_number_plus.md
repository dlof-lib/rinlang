# الأرقام الموسّعة (number+)

- جديد: `rin_extra_natives16.cpp` — 239 دالة: ثوابت (`INF` `NAN` `EPSILON`…)، `numVar*` (متغيّرات رقمية بحدود وأوضاع وتاريخ)، نظرية أعداد، توافقيات، بتّات، IEEE-754، متتاليات، عشوائية، كتابة بالكلمات (en/ar)، كسور `frac*`، مركّبة `cx*`، عشرية دقيقة `dec*`.
- اللغة: أرقام حرفية `0xFF` `0b1010` `0o17` `1_000_000` `5k` `2.5M` (rin_lexer.cpp) · عوامل بتّات كلمية `band bor bxor shl shr` (rin_parser.cpp) · طرائق على الأرقام `x.round(2)` `(17).isPrime()` (rin_interpreter.cpp).
- لا تغيير في سلوك البرامج القائمة: كل ما سبق كان خطأ تركيب سابقاً. نتيجة `tests/verification` للانحدار مطابقة للمفسّر دون التعديل.
- الشرح: `docs/NUMBER_PLUS.md` (يظهر في دليل RinStudio ضمن «المكتبات المتخصصة»). الاختبار: `tests/verification/number_plus.rin`.
- التطبيق على شجرة قائمة: `python3 apply_number_plus.py` (انظر README_NUMBER_PLUS.md).
