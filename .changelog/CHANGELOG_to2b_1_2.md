# to2b 1.2 — مضلعات + استخدام عام بلا عالم (دمج فرعَي التطوير)

- **مضلعات (`poly`)**: `tb_polygon / tb_regular / tb_rotatedBox`، تصادم SAT كامل مع الدوائر والمستطيلات والمضلعات، ورسمها في اللوحة (`tb_fillPoly`) وPNG/GIF وSVG (ثابت ومتحرك عبر `animateTransform`) والمشغّل التفاعلي وشاشة «to2b Live». تُقبل في `tb_scene/tb_add` (`kind: "poly" | "rotatedBox"`) وتُحفظ في `tb_toJson`.
- **استخدام عام**: `tb_any` (تطبيع خرائط عادية `{x,y,r}` / `{x,y,w,h}` / `{left,top,right,bottom}` / `{x,y,pts}`)، `tb_pointIn`، `tb_pushOut`، `tb_raycast`، و`tb_animate` لتحريك أي رسم حرّ إلى GIF/PNG/شريط لقطات بلا عالم فيزياء.
- **تباعد**: `tb_keepApart` صار يعتمد `tb_gap` الموقّعة فيعمل مع كل الأشكال.
- 9 اختبارات جديدة (33 إجمالاً)، والتضمين بـ `tools/embed_libs.py`.
