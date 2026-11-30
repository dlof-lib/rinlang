# Rin Accel — محرك التسريع

- جديد: `rin_accel_core.h` (نواة مشتركة: IR + منفِّذ + مُحقّق + مولِّد C)، `rin_accel.cpp` (محوّل المفسّر)، `rinc_accel.inc` (محوّل rinc).
- المفسّر: خطّافات في `callFunction` وحلقات `while`/`for` ومسار RinVM؛ لا تغيير في السلوك المرصود (تخلٍّ شفاف BAIL).
- rinc: نوى C أصلية للدوال العددية مع رجوع للدالة الديناميكية؛ `--no-accel` و`--accel-verbose`؛ `-ffp-contract=off`.
- اختبار تفاضلي: `tests/accel/run_accel_tests.sh` (RIN_ACCEL=0 مقابل 1). الشرح: `docs/accel.md`.
- `rin_accel.cpp` أُضيف إلى كل قوائم البناء (CMake للأندرويد/CLI/bindings، سكربتات البناء، pages.yml).
