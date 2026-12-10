# to2b — أربعة امتدادات جديدة (joints / zones / ai / level)

- **lib/to2b_joints.og.rin (`tj_`)**: نوابض (ω² + تخميد) وحبال وقضبان وتثبيت بنقطة وسلاسل وكسر المفصل (`joint_break`) + طبقة SVG.
- **lib/to2b_zones.og.rin (`tz_`)**: مناطق دائرية/مستطيلة: دخول/خروج/مكوث، رياح، سحب، طفو، جاذبية نقطية ودوّامة، إطلاق، نقل آني، إزالة، `only`، ردود استدعاء + SVG.
- **lib/to2b_ai.og.rin (`ta_`)**: seek/flee/arrive/follow/evade/wander/patrol/flock/avoid/custom، رؤية `ta_canSee` بمدى وزاوية وحجب، أحداث `ai_arrive` و`ai_waypoint`.
- **lib/to2b_level.og.rin (`tl_`)**: مراحل من نص ASCII بجدران مدموجة، عملات وأخطار وهدف وأرواح، ربط عصا تحكّم (`bind/bindOpts`)، أحداث `coin/hurt/dead/win` + SVG.
- كلها تتسلسل مع `onTick` (`xx_attach`) أو تُستعمل بخطوة مباشرة (`xx_step`)؛ المتطلّب to2b ≥ 1.3.0.
- تضمين في `rin_stdlib_libs.h` (`tools/embed_to2b_ext.py`) وتسجيل في `RinLibrary.kt` (فئة الألعاب) و`lib/README.md`.
- `docs/to2b_ext.md`، أمثلة `examples/to2b_ext/*`، اختبارات `tests/to2b_ext_tests.rin` (31/31) — و`tests/to2b_tests.rin` الأصلية 41/41 دون تغيير.
