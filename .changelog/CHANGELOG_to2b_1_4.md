# to2b 1.4.0 — المفاصل والقيود (Joints & Constraints)

- ستة مفاصل: Distance، Revolute، Weld، Rope، Spring، Motor (`tb_distanceJoint` … `tb_motorJoint`) + `tb_joint`.
- حالة دوران للأجسام (`angle/angVel/invI`) يقودها حلّال المفاصل؛ جسم مُدار = مضلع في التصادم؛ سرعة السطح الدوّار تدخل في الاصطدام والاحتكاك.
- حلّال دفعات تسلسلية مع بدء دافئ وتصحيح موضع؛ حدود زاوية، محرّك، احتكاك، نوابض زاوية، لحام مرن، كسر (`breakForce` + حدث `break`).
- `tb_chain` و`tb_door` ومعدّلات التشغيل (`tb_setMotor`, `tb_setLimits`, `tb_setMotorTarget` …) واستعلامات (`tb_jointAnchors/Length/Angle/Reaction`).
- الأجسام المتصلة لا تتصادم افتراضياً (`collide:true` لتفعيله)؛ حذف جسم يحذف مفاصله.
- رسم المفاصل في PNG/GIF وSVG (ثابت/متحرك) والمشغّل الحي وصفحة اللعب (حلّال JS مطابق)؛ JSON/`tb_scene`/`tb_describe`/`tb_print`.
- 15 اختباراً جديداً (المجموع 56)، ومثال `examples/to2b_joints.rin`.
