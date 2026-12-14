# to2b 1.5.0

- طبقات/أقنعة/مجموعات تصادم (`tb_layers`, `layer/mask/collidesWith/group`)، مستشعرات (`sensor_enter/exit`)، منصّات أحادية الاتجاه + `tb_dropThrough`.
- كاميرا: متابعة سلسة مع منطقة ميتة وحدود وlookAhead، تكبير، اهتزاز (`tb_cameraShakeOnHit`)؛ تُطبَّق في PNG/GIF/SVG/المشغّل الحي وصفحة اللعب.
- Debug Draw (`debug:true`) في الرسم البكسلي وSVG.
- صوت: `tb_sound/tb_soundOn/tb_audioListener` (مكاني: حجم وبان)، `tb_exportWav`، تشغيل WebAudio في صفحة اللعب.
- Gamepad (Gamepad API + `tb_gamepad*`) ولمس متعدد (`tb_touch*`).
- مدير مشاهد: `tb_scenes/tb_sceneAdd/Switch/Push/Pop/Step` مع تلاشٍ.
- JSON: `format` + `version` (مخطط 2)، `tb_migrate`، `tb_validate`، `tb_fromJson` يتحقق (`tb_fromJsonOpts` للتجاوز)، حفظ الطبقات والمستشعرات والمنصّات والكاميرا.
- أداء: `tb_profile*`، `tb_benchmark`. اختبارات: `tb_check`، `tb_stressTest`، `tb_stateHash`، `tb_regression`.
- 22 اختباراً جديداً (المجموع 78). مثال: `examples/to2b_v15.rin`.
