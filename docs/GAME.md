<div align="center">

# game — محرّك الألعاب لـ Rin (فوق piano)

**اكتب اللعبة مرة واحدة ← لقطة SVG · فيلم متحرك · لعب حيّ في الطرفية**

</div>

```kotlin
@import "game";

let g = gm_new("Demo", 12, 12, {});                       // عنوان، أعمدة، صفوف، خيارات
gm_on(g, "init",   fun(g) { g["s"]["x"] = 0; });          // g["s"] = حالة لعبتك
gm_on(g, "key",    fun(g, k) { if (k == "space") { gm_score(g, 1); } });
gm_on(g, "update", fun(g) { g["s"]["x"] = (g["s"]["x"] + 1) % 12; });
gm_on(g, "draw",   fun(g) { gm_cell(g, g["s"]["x"], 5, "accent", "round"); });

gm_start(g);
gm_save(g, "demo.svg");                // 1) لقطة
gm_record(g, "demo_anim.svg", 60, 10, []);   // 2) فيلم: 60 خطوة بسرعة 10 إطار/ث
gm_play(g);                            // 3) لعب حيّ (طرفية حقيقية)
```

## الدورة
أربعة خطّافات تُسجَّل بـ `gm_on(g, اسم, دالة)`:

| الخطّاف | التوقيع | متى |
|---|---|---|
| `init` | `(g)` | عند `gm_start` وبعد كل إعادة (`R`) — جهّز `g["s"]` |
| `key` | `(g, key)` | لكل مفتاح مضغوط: `up down left right space enter` + الحرف صغيراً (`a`, `w`, …) |
| `update` | `(g)` | خطوة منطق واحدة (تُستدعى `tps` مرة في الثانية) |
| `draw` | `(g)` | يصف المشهد بأوامر `gm_cell/gm_rect/gm_text` — لا يرسم مباشرة |
| `bot` *(اختياري)* | `(g) → مفتاح أو nil` | روبوت يلعب عنك حين `g["auto"] = true` (للمعاينات والاختبار) |

المحرّك يتولّى: النتيجة والأفضل (`gm_score`)، الإنهاء (`gm_end(g, won)`)، الإيقاف المؤقت (`P`)، الإعادة (`R`)، تسارع `g["tps"]`.

## الرسم — أوامر مجرّدة تعمل على piano والطرفية معاً
الإحداثيات **بوحدة الخلايا** (قد تكون كسرية). `role` اسم من الثيم أو لون `#rrggbb`.

| الدالة | الوصف |
|---|---|
| `gm_cell(g, x, y, role, shape)` | خلية؛ `shape`: `rect round circle diamond` |
| `gm_head(g, x, y, role, dx, dy)` | رأس بعينين تنظران في اتجاه الحركة |
| `gm_rect(g, x, y, w, h, role, shape)` | مستطيل بأبعاد كسرية (مضارب، كرات، …) |
| `gm_text(g, x, y, s, role, size, anchor)` | نص (piano فقط) |

**أدوار الثيم:** `bg bg2 board grid wall text dim accent good bad head body tail food bonus p1 p2 ball b0…b5`.
**الثيمات:** `neon` · `classic` (غيم بوي) · `ocean` · `sunset` — `gm_new(.., {"theme": "ocean"})` أو `gm_set_theme(g, اسم)`.
`pn_mix(a, b, t)` مفيد لتدرّجات الألوان (جسم الدودة مثلاً).

## الإخراج
| الدالة | الناتج |
|---|---|
| `gm_scene(g)` | لوحة piano بالحالة الحالية (تُكمل عليها بأي `pn_*`) |
| `gm_save(g, path)` | لقطة `.svg` / `.puo` / `.html` |
| `gm_film(g, ticks, fps, keys)` | فيلم piano (كل خطوة = إطار) |
| `gm_record(g, path, ticks, fps, keys)` | فيلم محفوظ؛ `keys` = `[[خطوة, "مفتاح"], …]` أو `[]` مع `g["auto"]=true` |
| `gm_sim(g, ticks, keys)` | تشغيل بلا رسم (اختبارات/محاكاة) |
| `gm_play(g)` | لعب حيّ: ألوان 24-bit، أسهم/WASD، `P` إيقاف، `Q`/`Esc` خروج |
| `gm_text_frame(g)` | إطار الطرفية كقائمة أسطر (للعرض في مكان آخر) |

للنتائج القابلة للتكرار استعمل `seed(n)` قبل البدء.

## دوال المحرّك الجديدة (في C++)
أُضيفت في `rin_extra_natives15.cpp`، وتعمل على لينكس/ماك (على غيرهما `keyPoll()` ترجع `nil`):

| الدالة | الوصف |
|---|---|
| `sleepMs(ms)` | نوم بالميلي ثانية |
| `clockMs()` | ساعة رتيبة بالميلي ثانية (للحلقة بزمن ثابت) |
| `rawMode(true/false)` | وضع الطرفية الخام (بلا انتظار Enter ولا صدى)؛ يُستعاد تلقائياً عند الخروج |
| `keyPoll()` | مفتاح واحد بلا انتظار: `"up" "down" "left" "right" "space" "enter" "esc"` أو الحرف، وإلا `nil` |

## الأمثلة (`examples/game/`)
| اللعبة | تشغيل حيّ | معاينات |
|---|---|---|
| الدودة Snake | `rin run examples/game/snake.rin` | `snake_preview.rin` |
| Breakout | `rin run examples/game/breakout.rin` | `make_previews.rin` |
| Tetris | `rin run examples/game/tetris.rin` | `make_previews.rin` |

كل لعبة ملف `*_core.rin` (المنطق + `*_new(opts)`) يستورده ملف اللعب الحيّ وملف المعاينة معاً. الروبوتات (BFS للدودة، تتبّع للكرة، تقييم ثقوب/ارتفاع لتتريس) تكتب المعاينات بلعب حقيقي لا برسم يدوي.

## ملاحظات
- المكتبة مُضمَّنة في المفسّر: بعد تعديل `lib/game.og.rin` شغّل `python3 tools/embed_game.py`.
- اسم `row` كلمة محجوزة في بداية الجملة (حاويات)؛ لا تبدأ سطراً بـ `row = …`.
- الخطّافات دوال عادية (أو `fun(g) {…}` مجهولة) تُخزَّن في `g["hooks"]`.
