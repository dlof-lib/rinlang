# to2b — أداة تصادم الأجسام والتباعد

مكتبة Rin خالصة: `@import "lib/to2b.og.rin";` — تعمل على أندرويد/سطح المكتب/الويب بلا أي تعديل على المحرّك.
كل الدوال تبدأ بـ `tb_`. الحالة صريحة: `let w = tb_world(160, 100);` ثم تمرّر `w`.

الإحداثيات: المركز (x, y)، تزداد يميناً ولأسفل. الأجسام: **circle** و**box** (محاذٍ للمحاور، بلا دوران).

## البدء السريع

```rin
@import "lib/to2b.og.rin";
let w = tb_world(160, 100);
tb_setGravity(w, 0, 400);
tb_box(w, "floor", 80, 92, 120, 8, { fixed: true });
tb_circle(w, "a", 40, 20, 8, { vx: 60, color: "red" });
tb_circle(w, "b", 120, 20, 10, { vx: -50, color: "blue" });
tb_on(w, "collide", fun(ev) { print(str(ev["a"]) + " × " + str(ev["b"])); });
tb_run(w, 90, 1 / 30);                         // محاكاة + تسجيل 91 إطاراً
tb_exportGif(w, "out/hit.gif", { scale: 3 });  // GIF متحرك
tb_exportFrames(w, "out/frames", {});          // PNG لكل إطار (لقطة لقطة)
tb_exportSheet(w, "out/sheet.png", {});        // شريط لقطات في صورة واحدة
```

## الأجسام والعالم
| الدالة | الوصف |
|---|---|
| `tb_world(w, h)` | عالم جديد. حقول قابلة للضبط: `walls` (جدران، افتراضي true)، `restitution` (0.85)، `friction` (0.2)، `iterations` (4)، `substeps` (1)، `damping`، `palette`، `seed` |
| `tb_setGravity(w, gx, gy)` | الجاذبية (وحدات/ث²) |
| `tb_circle(w, id, x, y, r, opts)` | دائرة |
| `tb_box(w, id, x, y, bw, bh, opts)` | مستطيل |
| `opts` | `vx, vy, mass, fixed, restitution, friction, color` (اسم مثل `"red"` أو فهرس 0–15) |
| `tb_get / tb_has / tb_remove / tb_count` | وصول وحذف |
| `tb_setVelocity / tb_setPosition` | تعديل حالة جسم |
| `tb_rand(w)` | عشوائي حتمي (نفس `seed` ⇒ نفس النتيجة) |

جسم `fixed` كتلته لانهائية؛ وإن أعطيته `vx/vy` يتحرك كمنصّة متحركة تدفع غيرها.

## التصادم (دوال نقية على أي جسمين)
| الدالة | الوصف |
|---|---|
| `tb_collide(a, b)` | `nil` أو `{ nx, ny, depth, px, py }` — الاتجاه من a إلى b، العمق، نقطة التماس |
| `tb_overlaps(a, b)` | هل متداخلان؟ |
| `tb_gap(a, b)` | المسافة الموقّعة بين السطحين: موجبة = فراغ، 0 = تماس، سالبة = تداخل |
| `tb_pairs(w)` | كل الأزواج المتداخلة الآن |
| `tb_isColliding(w, idA, idB)` / `tb_gapBetween(w, idA, idB)` | بالمعرّفات |
| `tb_nearest(w, id)` | أقرب جسم `{ id, gap }` |
| `tb_minGap(w)` | أصغر مسافة بين أي جسمين |

## التباعد
| الدالة | الوصف |
|---|---|
| `tb_keepApart(w, minGap, iterations)` | يفرض مسافة دنيا بين كل جسمين (تباعد موضعي) — مفيد لتوزيع المشهد دون تداخل |
| `tb_repel(w, range, strength, dt)` | تنافر ناعم يتناسب مع القرب |
| `tb_burst(w, x, y, radius, strength)` | انفجار طارد من نقطة |

أثناء المحاكاة: التصادم يصحّح الموضع (فصل الجسمين) ويطبّق دفعة سرعة بارتداد واحتكاك.
للأجسام السريعة جداً ارفع `w["substeps"]` لتفادي العبور من خلال الجسم الرقيق.

## المحاكاة والأحداث
| الدالة | الوصف |
|---|---|
| `tb_step(w, dt)` | خطوة واحدة (بلا تسجيل) |
| `tb_record(w)` | يسجّل لقطة الحالة كإطار |
| `tb_run(w, steps, dt)` | خطوات + تسجيل كل إطار (ولقطة البداية) |
| `tb_on(w, type, fn)` | مستمع: `"collide"` (بدء التلامس) و`"separate"` (التباعد) و`"wall"` |
| `tb_events(w, type)` | كل الأحداث المسجَّلة (`""` = الكل) |
| `tb_frameCount / tb_clearFrames` | إدارة الإطارات |

حقول الحدث: `type, frame, a, b, x, y, nx, ny, speed` (للجدار: `id, side, speed`).

## التصدير (لقطة لقطة / GIF)
| الدالة | الوصف |
|---|---|
| `tb_exportFrames(w, dir, opts)` | PNG لكل إطار: `dir/frame_0001.png`… (`every`, `prefix`) |
| `tb_exportSheet(w, path, opts)` | شريط لقطات واحد (`count`, `cols`, `scale`) |
| `tb_exportSnapshot(w, path, opts)` | لقطة PNG للحالة الحالية |
| `tb_exportGif(w, path, opts)` | GIF متحرك → `{ frames, bytes }` (`delay` بأجزاء المئة من الثانية، `loop`, `every`) |

خيارات الرسم المشتركة: `scale` (2)، `grid` (true)، `contacts` (علامة عند بدء التلامس)، `vectors` (أسهم السرعة). عند الاصطدام يومض حدّ الجسم أبيض لبضعة إطارات.

### مستوى أدنى (لأي رسوم تصنعها بنفسك)
`tb_canvas`, `tb_fillRect`, `tb_fillCircle`, `tb_drawLine`, `tb_strokeRect`, `tb_blit` ثم
`tb_png(cv, pal)` / `tb_savePng(cv, path, pal)` وللـ GIF المتدفّق `tb_gifBegin` → `tb_gifAdd(enc, cv, delay)` → `tb_gifEnd(enc)`
(أو `tb_gif(canvases, delay, loop, pal)`). اللوحة 16 لوناً افتراضياً (`TB_PALETTE`)، ويمكن استبدالها بـ `w["palette"]`.

## ملاحظات
- PNG فهرسي 8-بت بضغط DEFLATE حقيقي؛ GIF بترميز LZW ويكتب المستطيل المتغيّر فقط بين الإطارات.
- الرسم بكسلي داخل المفسّر: نحو 0.2–0.3 ث لكل إطار بقياس 480×300. استعمل `scale: 2` و`every` لتسريع المعاينة.
- `tb_demo("balls" | "drop" | "burst", seed)` تُنشئ مشاهد جاهزة للتجربة.
- أمثلة: `examples/to2b_demo.rin` • اختبارات: `tests/to2b_tests.rin`.

---

## الإصدار 1.1 — استخدام عام، تكامل مع Rin وpiano وindsin، وشاشة «to2b Live»

### مشاهد وصفية والتكامل مع Rin
```rin
@import "to2b";
let w = tb_scene({ name: "pool", w: 200, h: 120, gravity: [0, 300],
    bodies: [ { kind: "box", id: "floor", x: 100, y: 114, w: 180, h: 8, fixed: true },
              { kind: "circle", id: "ball", x: 40, y: 20, r: 8, vx: 90, color: "red" } ] });
tb_simulate(w, 2, 30);      // ثانيتان بمعدّل 30 إطاراً (تُسجَّل كل الإطارات)
tb_print(w);                // جدول الأجسام في الطرفية
print(tb_describe(w));      // خريطة ملخّص: bodies/frames/seconds/collisions...
tb_save(w, "pool.json");    // وتُستعاد بـ tb_load("pool.json") أو tb_fromJson(نص)
```
| الدالة | الوصف |
|---|---|
| `tb_scene(spec)` | عالم من خريطة أو نص JSON: `w h gravity walls restitution friction substeps seed palette fps name bodies keepApart` |
| `tb_add(w, spec)` | جسم واحد من خريطة (`kind`/`type`: `circle` أو `box`) |
| `tb_simulate(w, secs, fps)` | محاكاة بالثواني |
| `tb_name` · `tb_named` · `tb_worlds` | سجلّ العوالم (كل عالم يُسجَّل تلقائياً باسم `worldN`) |
| `tb_describe` · `tb_print` | ملخّص كخريطة / جدول نصّي |
| `tb_toJson` · `tb_fromJson` · `tb_save` · `tb_load` | حفظ الحالة واستعادتها (بلا الإطارات والمستمعين) |

### رسم متجهي سريع ومشغّل تفاعلي
أسرع بكثير من الرسم البكسلي، ويصلح للويب وindsin:
`tb_svgFrame(w, i, opts)` · `tb_svg(w, opts)` (SVG متحرك SMIL) · `tb_svgUri` · `tb_animUri` · `tb_exportSvg(w, path, opts)` ·
`tb_html(worlds, opts)` / `tb_exportHtml(worlds, path, opts)`. الأخيرة تنتج صفحة مستقلة فيها: تشغيل/إيقاف، خطوة، شريط زمن، سرعة، شبكة، أسهم السرعة، نقاط التماس، أثر الحركة، تكرار، إحصائيات، وسجل أحداث تضغط عليه فتقفز إلى الإطار.
خيارات: `scale` (3) · `grid` · `contacts` · `vectors` · `every` · `bg` · `loop`.

### شاشة «to2b Live» في RinStudio
عند تشغيل ملف يستورد to2b وينشئ عالماً (`tb_world/tb_scene/tb_demo/tb_load`) **دون واجهة indsin**، تُفتح شاشة المعاينة الخاصة بـ to2b:
تعرض المشغّل التفاعلي لكل العوالم (تبويب لكل عالم)، والمخرجات النصية، وزر إعادة التشغيل، وتُعيد التشغيل حيّاً أثناء الكتابة في المحرر دون فقد إعدادات العرض.
العالم الذي لم تُسجَّل له إطارات يُحاكى تلقائياً 3 ثوانٍ في المعاينة. يدوياً: `tb_live(opts)` يطبع بيانات المعاينة.

> **عند ربط to2b بـ indsin** (أي ملف فيه واجهة indsin، ومنه `<To2bView>`) لا تظهر شاشة to2b إطلاقاً، بل تظهر **معاينة indsin** نفسها.

### indsin: `<To2bView>`
```html
<warp frame={0} />
<Rin>
@import "to2b";
let w = tb_demo("drop", 7); tb_name(w, "drop"); tb_simulate(w, 3, 30);
</Rin>
<Column#root padding=16 gap=12>
  <To2bView world="drop" frame={frame} scale=2 width=340 />
</Column>
```
الخصائص: `world` (اسم العالم، أو `""` لآخر عالم) · `frame` (خلية الإطار، يلتفّ) · `scale` · `width` · `controls` · `tint`.
المكوّن يستورد to2b تلقائياً. دوال مساعدة آمنة داخل خصائص indsin: `tb_view(world, frame, scale)` · `tb_viewLabel` · `tb_viewCount` · `tb_indsin(w, name, opts)` (يسمّي العالم ويُرجع الوسم). مثال: `examples/to2b_indsin.rin`.

### piano: `pn_to2b_*` (الجزء 15)
`pn_to2b(parent, x, y, width, world, i, o)` · `pn_to2b_scene(world, i, width, o)` · `pn_to2b_film(world, width, o)` (متحرك) ·
`pn_to2b_uri(world, i, width, theme, o)` (`i = nil` ⇒ متحرك) · `pn_to2b_save(world, path, o)` · `pn_to2b_text` · `pn_to2b_print`.
بألوان ثيم piano افتراضياً (`colors: "world"` للوحة to2b)، ولا تعتمد على استيراد to2b. مثال: `examples/piano/17_to2b.rin`.

## الإصدار 1.2 — مضلعات واستخدام عام بلا عالم

### مضلعات (`poly`)
| الدالة | الوصف |
|---|---|
| `tb_polygon(w, id, x, y, pts, opts)` | مضلع محدّب من نقاط نسبية (يُوسَّط حول صندوقه المحيط) |
| `tb_regular(w, id, x, y, radius, sides, opts)` | مضلع منتظم (مثلث، سداسي…) — `opts.angle` لزاوية البدء |
| `tb_rotatedBox(w, id, x, y, bw, bh, angle, opts)` | مستطيل مُدار (راديان) |
| `tb_regularPts / tb_rotatedBoxPts` | نقاط جاهزة للاستعمال في كائنات عادية |

المضلعات تتحرك وتتصادم وترتدّ مع كل الأشكال (SAT) لكنها لا تدور ديناميكياً — دوّرها عند الإنشاء. المسافة بين مضلعين متباعدين تقدير محافظ على محاور الأضلاع؛ التداخل وعمقه دقيقان.
في المشاهد الوصفية: `{ kind: "poly", pts: [[x,y],…] }` أو `{ kind: "poly", radius: 8, sides: 6 }` أو `{ kind: "rotatedBox", w, h, angle }`، وتُحفظ في JSON وتُرسم في SVG (الثابت والمتحرك) وفي المشغّل التفاعلي وشاشة «to2b Live».

### استخدام عام بلا عالم
كل دوال الكشف تقبل **خرائط عادية** بلا `kind`: `{x,y,r}` دائرة • `{x,y,w,h}` مستطيل • `{left,top,right,bottom}` • `{x,y,pts:[[px,py],…]}` مضلع (`tb_any` تطبّعها).
| الدالة | الوصف |
|---|---|
| `tb_pointIn(obj, x, y)` | هل النقطة داخل الكائن؟ |
| `tb_pushOut(obj, others)` | يُخرج كائناً عادياً من تداخله مع قائمة كائنات (حركة «تصادم وانزلاق») |
| `tb_raycast(objs, ox, oy, dx, dy, maxDist)` | أقرب إصابة لشعاع: `{index, t, x, y, nx, ny}` أو `nil` |
| `tb_animate(w, h, count, drawFn, opts)` | يحرّك **أي رسم حر**: `drawFn(cv, i, count)` → `gif` و`dir` (لقطات PNG) و`sheet` |
| `tb_fillPoly(cv, pts, c)` | ملء مضلع محدّب على اللوحة |

```rin
tb_animate(80, 50, 20, fun(cv, i, n) {
    tb_fillCircle(cv, 10 + i * 3, 25, 6, 4);
}, { gif: "out/anim.gif", sheet: "out/anim_sheet.png" });
```
`tb_keepApart` يعتمد الآن المسافة الموقّعة `tb_gap` فيعمل مع كل الأشكال.

## الإصدار 1.3 — جويستيك (Joystick)

عصا تحكّم افتراضية تقود الأجسام: باللمس أو الكيبورد أو سيناريو مبرمج، وتظهر مرسومة في كل إطار مسجَّل (PNG/GIF/SVG/المشغّل)، وصفحة لعب تفاعلية كاملة.
المحاور: `nx` يمين+ / `ny` أسفل+ (إحداثيات الشاشة)، والقيم في `[-1, 1]`.

```rin
let j = tb_joystick(w, { buttons: ["A", "B"] });                    // عصا + زرّان بوحدات العالم
tb_bindJoy(w, "hero", j, { mode: "platformer", speed: 70, jump: 210 });
tb_joyPlay(w, j, [[0, 45, 1, 0, ""], [45, 60, 1, 0, "A"]]);         // [من, إلى, nx, ny, زر]
tb_run(w, 100, 1 / 30);
tb_exportGif(w, "out/joy.gif", { scale: 3 });                       // العصا تظهر في كل إطار
tb_exportPlay(w, "out/play.html", {});                              // صفحة تُلعب باللمس/الكيبورد
```

### العصا والأزرار
| الدالة | الوصف |
|---|---|
| `tb_joystick(w, opts)` | عصا: `x, y, r (20), knobR, dead (0.12), mode ("analog"\|"dpad4"\|"dpad8"), buttons: ["A","B"], name`. تُسجَّل في العالم `w` (أو `nil` لعصا مستقلة) |
| `tb_joyPress(j, px, py)` | لمس: يضغط العصا (حتى 1.6×r) أو زراً → `"stick"` أو اسم الزر أو `false` |
| `tb_joyMove(j, px, py)` | تحريك الإصبع: المقبض يُقصّ على الحلقة، والمنطقة الميتة تُعاد تحجيمها |
| `tb_joyRelease(j)` | رفع الإصبع: العصا تعود للمركز وتُرفع الأزرار |
| `tb_joySet(j, nx, ny)` / `tb_joyKeys(j, l, r, u, d)` | إدخال برمجي / من حالة الأسهم |
| `tb_joyButton(j, name, down)` / `tb_joyDown` / `tb_joyPressed` | الأزرار؛ `Pressed` حافّة تُقرأ لمرة واحدة |
| `tb_joyDirName(nx, ny)` | اتجاه من 8 جهات (`right, downright, down…`) أو `"none"` |

حقول العصا بعد الإدخال: `nx, ny, mag, angle, dir, active`.

### الربط بجسم: `tb_bindJoy(w, bodyId, j, opts)`
| الوضع | السلوك |
|---|---|
| `"topdown"` | السرعة = `(nx,ny)×speed` بسلاسة `accel` (12؛ `0` = فوري) |
| `"platformer"` | حركة أفقية + قفز (`jump`) عند ضغط `jumpButton` ("A") **والجسم واقف على أرض** |
| `"force"` | دفع/تسارع `thrust` (مركبة فضاء) |

الربط يُطبَّق تلقائياً داخل `tb_step`؛ ويصلح مع جسم `fixed` ذي سرعة (منصّة متحركة بالتحكم).
`body["grounded"]` يصير `true` عند الوقوف على جسم أو على الجدار السفلي (باتجاه الجاذبية).

### الإدخال المبرمج
- `tb_joyPlay(w, j, script)`: مقاطع `[من, إلى, nx, ny, زر]` على أرقام الإطارات (خارجها تعود العصا للمركز).
- `tb_onTick(w, fn)`: `fn(world, frame)` قبل كل خطوة في `tb_run` — مثلاً لقراءة يد تحكّم.

### صفحة اللعب: `tb_exportPlay(w, path, opts)` / `tb_playHtml`
صفحة HTML واحدة بلا تبعيات فيها نسخة JavaScript من محرّك to2b (دوائر/مستطيلات/مضلعات، ارتداد، احتكاك، جدران): عصا باللمس **متعدّدة اللمس** وأزرار على الشاشة وكيبورد (أسهم/WASD، مسافة = A، X = B)، وأزرار «إعادة» و«إيقاف».
تبدأ من الحالة الحالية للعالم. `opts`: `player` (الجسم المتحكَّم به، الافتراضي أول جسم متحرك)، `mode`، `speed`، `jump`، `title`. إن لم تُعرِّف عصا/ربطاً يُنشآن تلقائياً (platformer إن وُجدت جاذبية وإلا topdown).
محاكاة الصفحة نسخة JS مكافئة وليست مطابقة بتّاً لمحرّك Rin (مثلاً زاوية دائرة/مستطيل تُحسب بـ SAT).


---

## الإصدار 1.4 — المفاصل والقيود (Joints & Constraints)

لربط الأجسام ببعضها وبناء الآلات والأبواب والسلاسل. المثال الكامل: `examples/to2b_joints.rin`.

### الدوران
لكل جسم الآن `angle` (راديان) و`angVel` و`invI`. الدوران **يقوده نظام المفاصل** (أو `angVel` الصريح)، أما التصادم فيبقى خطّياً (الملامسة لا تُنتج عزماً)، لكن سرعة سطح الجسم الدوّار تدخل في حساب الاصطدام والاحتكاك (مراوح، مجاديف، أحزمة). الجسم المُدار يتصادم كمضلع. خيارات الجسم: `rotation` (زاوية ابتدائية)، `angVel`، `noRotate:true`، `rotate:true` (يُعلَّم للرسم). عالم: `angDamping`.

### الأنواع الستة
كلها بالتوقيع `tb_xxxJoint(world, id, bodyA, bodyB, opts)`؛ `bodyA/bodyB` معرّف جسم أو `nil` (نقطة ثابتة في العالم).

| الدالة | الوظيفة | أهم الخيارات |
|---|---|---|
| `tb_distanceJoint` | قضيب بطول ثابت | `anchorA`/`anchorB`، `length`، `minLength`/`maxLength` (مدى)، `frequency`+`dampingRatio` (ناعم) |
| `tb_revoluteJoint` | مفصلة عند نقطة | `anchor`، `lower`/`upper` (حدود)، `motorSpeed`+`maxMotorTorque`، `friction`، `springStiffness`/`springDamping`/`restAngle` |
| `tb_weldJoint` | لحام (موضع + زاوية) | `anchor`، `frequency`+`dampingRatio` (لحام مرن) |
| `tb_ropeJoint` | حبل: حدّ أقصى فقط | `anchorA`/`anchorB`، `maxLength` |
| `tb_springJoint` | نابض | `length`، `stiffness`+`damping` أو `frequency`+`dampingRatio` |
| `tb_motorJoint` | يقود B نحو إزاحة/زاوية هدف | `linearOffset`، `angularOffset`، `maxForce`، `maxTorque`، `linearVelocity`، `angularVelocity` |

خيارات عامة: `collide` (افتراضي `false`: الجسمان المتصلان لا يتصادمان)، `breakForce`/`breakTorque` (ينكسر المفصل ويُطلق الحدث `"break"` بحقول `joint,a,b,force`)، `color`، `localA`/`localB`، `refAngle`.

### مساعدات وإدارة
- `tb_chain(world, prefix, x1,y1,x2,y2, links, opts)` سلسلة حلقات بمفصلات (`startFixed/endFixed/startBody/endBody`، `thickness`، `mass`، `breakForce`)؛ تُرجع `{ids, joints}`.
- `tb_door(world, id, hx,hy, length, thickness, opts)` باب بمفصلة: `lower/upper`، `closeStiffness/closeDamping` (إغلاق تلقائي)، `friction`، `frame`، `angle`.
- `tb_joint(world, spec)` من خريطة `{type,id,a,b,...}`؛ وفي `tb_scene` مفتاح `joints: [...]`.
- `tb_removeJoint`، `tb_getJoint`، `tb_hasJoint`، `tb_jointCount`، `tb_joints`، `tb_jointsOf(world, bodyId)`.
- أثناء التشغيل: `tb_setMotor(w,id,speed,maxTorque)`، `tb_stopMotor`، `tb_setLimits`، `tb_setMotorTarget(w,id,x,y,angle)`، `tb_setSpring`، `tb_setLength`، `tb_setAngle`، `tb_setAngularVelocity`.
- استعلام: `tb_jointAnchors`، `tb_jointLength`، `tb_jointAngle`، `tb_jointReaction` → `{force, torque}`.
- حذف جسم يحذف مفاصله. إعدادات العالم: `jointIterations` (10)، `jointPosIterations` (4)، `jointMaxCorrection` (4)؛ ارفعها أو `substeps` للسلاسل الطويلة المشدودة.

### العرض والحفظ
المفاصل تُرسَم في PNG/GIF وSVG (ثابت ومتحرك) والمشغّل الحي (زر «المفاصل») وصفحة اللعب (حلّال JavaScript مطابق). `tb_toJson`/`tb_fromJson` يحفظان الجسم المُدار والمفاصل؛ `tb_describe` يعدّ المفاصل و`tb_print` يسردها.

```rin
@import "lib/to2b.og.rin";
let w = tb_world(200, 120);
tb_setGravity(w, 0, 260);
tb_chain(w, "bridge", 10, 40, 90, 40, 8, { startFixed: true, endFixed: true });
tb_door(w, "door", 120, 60, 40, 3, { angle: 1.5707963, closeStiffness: 400, closeDamping: 15 });
tb_run(w, 240, 1 / 60);
tb_exportHtml(w, "joints.html", {});
```

> ملاحظة: الامتداد الاختياري `to2b_joints.og.rin` (بادئة `tj_`) يستعمل المفتاح `world["joints"]` بشكل مختلف؛ لا تستورد الاثنين معاً.

---

## الإصدار 1.5 — طبقات، مستشعرات، كاميرا، صوت، إدخال، مشاهد، إصدارات، أداء، اختبارات

### الطبقات والأقنعة (Collision Layers / Masks)
```rin
tb_layers(w, ["player", "enemy", "ground"]);
tb_circle(w, "p", 40, 20, 4, { layer: "player", collidesWith: ["ground"] });   // أو mask: رقم
tb_circle(w, "e", 40, 5, 4, { layer: "enemy", collidesWith: ["ground"] });     // لا يتصادم مع p
```
`layer` (اسم أو رقم) · `mask` (رقم) · `collidesWith` (قائمة أسماء/أرقام) · `group` (نفس المجموعة الموجبة تتصادم دائماً، السالبة لا تتصادم أبداً). `tb_setLayer(w,id,layer,mask)`. لا توجد عمليات بت في Rin، فالأقنعة تُفحص حسابياً (حتى 31 طبقة).

### المستشعرات والمنصّات أحادية الاتجاه
- `sensor: true` أو `tb_setSensor`: يكشف التداخل بلا استجابة ويطلق `sensor_enter` / `sensor_exit` (`{sensor, other}`)؛ `tb_sensorContacts(w, id)` و`tb_inSensor(w, sensorId, bodyId)`.
- `oneWay: true` (+ `oneWayDir` افتراضي `[0,-1]` = تُلامَس من الأعلى فقط) أو `tb_setOneWay`؛ `tb_dropThrough(w, id, frames)` لإسقاط جسم عبر المنصّة (هبوط من الأعلى بالضغط للأسفل).

### الكاميرا (Zoom / Follow / Shake)
```rin
tb_cameraFollow(w, "hero", { lerp: 6, zoom: 2, snap: true, deadzone: [4, 2], bounds: [0, 0, 400, 100], lookAhead: 0.1 });
tb_cameraShake(w, 3, 0.4, nil);                 // اهتزاز amp, مدة
tb_cameraShakeOnHit(w, 3, 0.3, 80);             // تلقائي عند الاصطدامات القوية
tb_cameraZoom(w, 3, { smooth: true });
```
`tb_camera(w, opts)` · `tb_cameraMove` · `tb_cameraUnfollow` · `tb_cameraReset` · `tb_cameraView(w)` · `tb_cameraToScreen/ToWorld`. الكاميرا تُسجَّل في اللقطات وتُطبَّق في PNG/GIF وSVG والمشغّل الحي (`camera: false` لتعطيلها) وفي صفحة اللعب مباشرةً (متابعة/تكبير/اهتزاز بـJS مطابق).

### Debug Draw
`debug: true` في `tb_render` / `tb_svgFrame` / `tb_renderFrame`: صناديق AABB، مراكز، متجهات سرعة، نقاط وأعمدة التماس، المستشعرات (متقطّع)، سهم المنصّات؛ وفي SVG أيضاً تسميات المعرّفات وعدّاد الأجسام/التماسّات.

### الصوت (Sound Events / Spatial Audio)
```rin
tb_soundPreset(w, "hit");                                    // hit, bounce, pop, coin, break, whoosh
tb_sound(w, "boom", { wave: "noise", freq: 120, dur: 0.4, decay: 3 });
tb_audioListener(w, { follow: "hero", range: 120 });          // الحجم يقل بالبعد، والبان حسب الإزاحة الأفقية
tb_soundOn(w, "collide", "hit", { minSpeed: 40, refSpeed: 200 });   // أيضاً sensor_enter / wall / break
tb_exportWav(w, "out.wav", { rate: 8000 });                   // مزج الإشارات المسجَّلة إلى WAV ستيريو
```
`tb_playSound(w, name, x, y, vol)` يدوي · `tb_audioCues(w)` · `tb_spatial(w, x, y)` → `{vol, pan}` · `tb_audioMaster/Mute`. صفحة اللعب تشغّلها حيّاً عبر WebAudio.

### يد التحكم واللمس المتعدد
- `tb_gamepad(w, joy, opts)` + `tb_gamepadFeed(w, pad, [lx, ly], [أزرار])` + `tb_gamepadPlay` (سيناريو). في صفحة اللعب تُقرأ اليد تلقائياً عبر Gamepad API (العصا اليسرى/D-pad → العصا، الأزرار الأربعة الأولى).
- `tb_touchDown/Move/Up(w, id, x, y)` و`tb_touchCount`: كل إصبع يتحكم بعصا أو زر مستقل في آن واحد (صفحة اللعب تدعمه عبر pointer events).

### مدير المشاهد
```rin
let m = tb_scenes({});
tb_sceneAdd(m, "menu", { build: fun(w, p, mgr) { ... } });
tb_sceneAdd(m, "game", { gravity: [0, 300], build: ..., update: fun(w, mgr) { ... }, enter: ..., exit: ... });
tb_sceneSwitch(m, "game", { level: 2 }, 20);   // تلاشٍ 20 إطاراً (m["fade"] من 0 إلى 1 ثم يعود)
tb_scenePush(m, "pause", nil); tb_scenePop(m);
tb_sceneStep(m, 1); let w = tb_sceneWorld(m);
```
قيمة التلاشي تُعرض في `m["fade"]` و`world["fade"]` (لا تُرسَم تلقائياً؛ استعملها في واجهتك).

### الإصدارات والتحقق (Versioning / Validation)
`tb_toJson` يكتب `format: "to2b-world"` و`version` (رقم المخطط، الآن 2) و`to2b` (إصدار المكتبة)، ويحفظ الآن الطبقات والمستشعرات والمنصّات والكاميرا. `tb_migrate(spec)` يرقّي الملفات القديمة (بلا version = 1) ويرفض الأحدث من المدعوم؛ `tb_validate(spec)` → `{ok, errors, warnings}`؛ `tb_fromJson(src)` يرقّي ثم يتحقق ويرمي خطأً عند الفشل، و`tb_fromJsonOpts(src, {validate:false})` للتجاوز.

### الأداء (Benchmark / Profiler)
`tb_profile(w, true)` ثم `tb_profileReport(w)` / `tb_profileText(w)`: متوسط/أسوأ/p95 لكل خطوة وتوزيع المراحل (forces, jointsVel, collisions, jointsPos, walls, events+other). `tb_benchmark(build, steps, opts)` يبني عالماً ويقيس `stepsPerSec`. الأزمنة تعتمد على الجهاز.

### الاختبارات (Stress / Regression)
`tb_stressTest({bodies, steps, scenarios})` (كومة/برج/سلسلة/مطر) يفحص NaN والهروب والسرعات المتفجّرة عبر `tb_check`. `tb_stateHash(w)` بصمة حتمية و`tb_regression(name, build, steps, expectedHash)` لاختبارات الانحدار؛ للحصول على القيمة الذهبية شغّل مرة بـ`expected = nil` ثم ثبّت `hash`. الاختبارات: 78 (22 جديداً في 1.5).

