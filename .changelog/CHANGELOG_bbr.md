# BBR — Betaforce Bytecode Rin
- جديد: `bin/rinBBR` + `app/src/main/cpp/bbr/rin_bbr.h` — ضغط شفّاف للبايتكود (.rbc) وصور VM (.rvm) بلا اعتماديات.
- `rin_toolchain` و`rin_vm::deserialize` يفكّان BBR1 تلقائياً (اختياري عبر `__has_include`).
- أوامر: pack/unpack/info/test/bench/sweep/unsweep/exec/shim/doctor. مستوى تكيّفي حسب الحجم/الأنوية/المساحة.
- اختبارات: `tests/bbr/run.sh`، توثيق: `docs/BBR.md`.
- تشغيل تدريجي مريح: `sweep --gentle/--duty/--idle/--budget`، و`rinBBR auto` (خلفية بدفعات صغيرة)، وإيقاف نظيف + استئناف.
- `exec`: مرآة تدعم المجلدات الفرعية، ووضع `--lazy` يفكّ المدخل وما يستورده فقط (تلقائي للمجلدات الكبيرة).
- RinStudio: جسر JNI (`rin_bbr_jni.cpp`) + `RinBBR.kt` + إعدادات «توفير المساحة (BBR)» (ar/en/es) + ربط `MainActivity.onStop/onStart`.
