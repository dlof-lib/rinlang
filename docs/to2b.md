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
- أمثلة: `examples/to2b_demo.rin` و`examples/to2b/` و`examples/piano/19_to2b_scene.rin` • اختبارات: `tests/to2b_tests.rin` و`tests/to2b_v11_tests.rin`.

## الجديد في 1.1 — استعمال عام

`@import "to2b";` (الاسم القصير يكفي) ثم صِف العالم كبيانات:

```rin
let w = tb_fromSpec({ name: "arena", w: 200, h: 120, gravity: [0, 380],
    bodies: [ { id: "floor", kind: "box", x: 100, y: 116, w: 200, h: 8, fixed: true },
              { id: "ball", x: 30, y: 20, r: 7, vx: 60, color: "red" } ] });
tb_save(w, "arena.tb.json");          // ‏tb_load / tb_toJson / tb_fromJson / tb_toSpec
```

| الدالة | الوصف |
|---|---|
| `tb_fromSpec(spec)` | من خريطة أو نص JSON أو مسار ملف. المفاتيح: name, w, h, gravity, walls, restitution, friction, iterations, substeps, damping, seed, palette, keepApart, bodies |
| `tb_add(w, d)` | جسم من وصف `{id, kind, x, y, r \| w, h, …}` (النوع يُستنتج من `r`) |
| `tb_name(w, name)` · `tb_named(name)` · `tb_names()` | سجل العوالم المسمّاة (يستعمله indsin وpiano والمعاينة) |
| `tb_pointQuery(w, x, y)` · `tb_bodyAt(w, x, y)` | الأجسام تحت نقطة |
| `tb_raycast(w, x0, y0, dx, dy, maxDist, opts)` | أول إصابة `{id, dist, x, y}`؛ ‏opts: ignore, fixedOnly, movingOnly |
| `tb_stats(w)` · `tb_energy(w)` | ملخّص: أجسام/إطارات/تصادمات/أزواج/طاقة |
| `tb_restore(w, i)` · `tb_rewind(w, i)` | الرجوع إلى إطار مسجَّل (rewind يقصّ ما بعده للتجربة من جديد) |

اسم لون غير معروف يصبح رمادياً بدل أن يُفشل البرنامج.

## رسم SVG (سريع)

`tb_svg(w, i, opts)` للإطار `i` (‎-1 = الآن) · `tb_uri(…)` ‏data URI · `tb_animSvg(w, opts)` SVG متحرك لكل الإطارات · `tb_saveSvg(w, path, opts)`.
الخيارات: width, theme ("dark" | "light"), grid, gridStep, contacts, vectors, labels, hud, fps, loop.

## شاشة Run Live Preview الخاصة

```rin
tb_live(w, { name: "arena", title: "ساحة", steps: 240, dt: 1 / 60 });
```

- في RinStudio: قائمة التشغيل ← **معاينة to2b الحيّة**. وزر «المعاينة الحية» يفتحها تلقائياً لأي ملف to2b بلا واجهة indsin.
- الرسم أصلي (Canvas) بمعدّل الشاشة مع استيفاء بين الإطارات: تشغيل/إيقاف، إطاراً بإطار، شريط، سرعة 0.25×–4×، تكرار، شبكة/سرعة/تماس/أسماء/أثر، نقر لفحص جسم، سجل الأحداث حتى الإطار الحالي، مبدّل ⇄ بين العوالم، ومخرجات print أسفلها.
- إن لم تكن هناك إطارات مسجَّلة تُشغَّل `steps` خطوة تلقائياً.
- البروتوكول: المضيف يُلحق `tb_liveEmit();` فتطبع المكتبة `@@TO2B@@{json}` لكل عالم. التشغيل العادي لا يطبع شيئاً منه. `tb_liveData(w)` يعيد البيانات نفسها كخريطة.

## داخل indsin

```html
<warp f={0} />
<Rin> @import "to2b"; let w = tb_demo("drop", 7); tb_live(w, { name: "drop" }); tb_run(w, 90, 1 / 30); </Rin>
<To2bPlayer name="drop" frame={f} width=320 step=3 />
<To2bView name="drop" frame={f} width=320 theme="light" live={lv} />
```

- `<To2bView>`: صورة الإطار + سطر إحصاءات؛ `live={خلية}` يعرض SVG المتحرك. الخصائص: name, frame, width, theme, tick, live, tint.
- `<To2bPlayer>`: نفسه مع ⏮ ◀ ▶ ⏭ تكتب في خلية `frame`، و`step` لحجم القفزة.
- عند ربط ملف indsin بـ to2b تظهر **لوحة to2b Live** أسفل معاينة indsin تلقائياً (قابلة للطي، تُعاد بعد كل تعديل، و⤢ يفتح الشاشة الخاصة). تُجمع كتل `<Rin>` وتتحوّل خلايا `<warp>` إلى `let`.
- دوال الجسر: `tb_indsinUri` · `tb_indsinAnimUri` · `tb_indsinInfo` · `tb_indsinNext` · `tb_indsinLast` · `tb_indsinHeight` · `tb_indsinFrames`.

## مع piano

```rin
@import "to2b";  @import "piano";
pn_save(pn_to2b_scene(w, 60, {"theme": "dark", "width": 480, "labels": true}), "frame.svg");
pn_save(pn_to2b_film("arena", {"theme": "ocean", "colors": "theme", "every": 2}), "film.svg");
```

`pn_to2b(parent, x, y, width, world, i, o)` · `pn_to2b_scene` · `pn_to2b_film` · `pn_to2b_uri` · `pn_to2b_film_uri` · `pn_to2b_save` · `pn_to2b_text`.
الخيارات: theme, width, margin, colors ("to2b" | "theme"), grid, gridStep, contacts, vectors, labels, hud, caption, title, fps, every, glow.
piano لا يستورد to2b: يقرأ خريطة العالم فقط، ويقبل الاسم المسجَّل إذا كانت to2b مستوردة.
