<div align="center">

# games — ألعاب الطرفية التفاعلية في Rin

**إدخال لحظي · رسم بإحداثيات وألوان بلا وميض · حلقة إطارات ثابتة — والدودة جاهزة**

</div>

```bash
rin run examples/games/snake.rin      # داخل طرفية حقيقية (Linux / macOS)
```

## لعبة في 15 سطراً
```kotlin
@import "lib/gamekit.og.rin";

fun update(st, keys, dt) {
    for (let k in keys) {
        if (isQuitKey(k)) { return "quit"; }
        let d = keyToDir(k);                       // الأسهم أو WASD أو hjkl
        if (d != "") { st["x"] = st["x"] + dirDx(d); st["y"] = st["y"] + dirDy(d); }
    }
    return nil;
}
fun draw(st) { game.put(st["x"], st["y"], "@", "yellow", nil, "bold"); }

gameRun({"state": {"x": 10, "y": 5}, "update": update, "draw": draw, "fps": 30});
```
`gameRun` تهيّئ الطرفية، تقرأ المفاتيح، تستدعي `update` ثم تمسح وتستدعي `draw` ثم ترسل الإطار، وتنام للحفاظ على `fps`، وتستعيد الطرفية عند النهاية. أعد `"quit"` من `update` للإنهاء.

## الطبقتان
| الطبقة | أين | ماذا |
|---|---|---|
| **المحرّك** `game.*` | `rin_game_natives.cpp` (C++) | طرفية خام، مخزن إطار مزدوج (يُرسل الفرق فقط)، مفاتيح، زمن |
| **العدّة** `gamekit` | `lib/gamekit.og.rin` | `gameRun`، الاتجاهات، عشوائية، نوافذ وقوائم، إطارات |

## دوال المحرّك `game.*`
الإحداثيات تبدأ من 0؛ `x` = العمود، `y` = السطر، والزاوية العليا اليسرى `(0,0)`.

| المجموعة | الدوال |
|---|---|
| دورة الحياة | `init([opts])` · `close()` · `active()` · `headless()` · `isTTY()` · `size()` → `[cols, rows]` · `title(s)` · `bell()` |
| الشاشة | `clear([bg])` · `put(x,y,نص[,fg[,bg[,style]]])` · `fill(x,y,w,h[,حرف[,fg[,bg]]])` · `box(x,y,w,h[,kind[,fg[,bg]]])` · `render()` · `snapshot()` · `cell(x,y)` |
| الإدخال | `key()` مفتاح واحد أو `""` · `keys()` كل المنتظر · `wait(ms)` ينتظر حتى مفتاح أو مهلة · `flush()` |
| الزمن | `now()` ms · `sleep(ms)` · `frame(fps)` ينام باقي الإطار ويعيد الزمن المنقضي ms |

- **الألوان:** `nil` (الافتراضي) · رقم `0..255` · اسم (`red green blue yellow magenta cyan white black gray bright_* orange pink purple`) · `"#rrggbb"`.
- **النمط:** `"bold"` `"dim"` `"italic"` `"underline"` `"reverse"` (تُجمَع: `"bold underline"`).
- **`box` kind:** `single` `double` `round` `heavy` `ascii`.
- **أسماء المفاتيح:** `up down left right enter space esc tab backspace delete insert home end pageup pagedown f1..f12`، والحرف نفسه (`"a"` و`"A"` و`"é"`)، ومعدّلات مثل `ctrl+a` و`alt+x` و`shift+up`. **Ctrl+C** يُنهي البرنامج ويستعيد الطرفية.
- `put` يقبل `"\n"` (سطر جديد بنفس العمود) والحروف العريضة (CJK/إيموجي تأخذ عمودين).
- الرسم يذهب لمخزن خلفي؛ لا يظهر شيء حتى `render()`. المخزن يبقى بين الإطارات، فاستدعِ `clear()` كل إطار.

## الأمان
تُستعاد الطرفية (وضع خام، المؤشر، الشاشة البديلة) دائماً: عند `game.close()`، أو نهاية البرنامج، أو خطأ تشغيل (يظهر الخطأ على الشاشة العادية)، أو Ctrl+C / kill. Ctrl+Z و Ctrl+\ لا توقفان العملية أثناء اللعبة (تصلان كمفاتيح). تغيير حجم النافذة يُعالَج تلقائياً.

## الاختبار بلا طرفية (headless)
```kotlin
game.init({"headless": true, "cols": 40, "rows": 12,
           "keys": {"3": "left", "9": ["up", "q"]}});   // المفتاح = رقم الإطار (عدد render حتى الآن)
```
الساعة افتراضية (`sleep` و`frame` لا تنامان) فالنتائج حتمية؛ و`game.snapshot()` يعيد نص الشاشة. مع `gameRun` مرّر `headless/cols/rows/keys/maxFrames` في الإعدادات. استعمل `seed(n)` لعشوائية قابلة للتكرار. أمثلة: `tests/verification/game_*.rin`.

## gamekit
`gameRun(cfg)` · `keyToDir(k)` `dirDx(d)` `dirDy(d)` `dirOpposite(d)` `isQuitKey(k)` · `randInt(lo,hi)` `pick(arr)` `clampTo(v,lo,hi)` · `drawCentered(y,نص,fg,bg,style)` `drawRight` `drawFrame(x,y,w,h,عنوان,kind,fg)` `drawHud(يسار,يمين,fg,bg)` `drawDialog(أسطر,عنوان,kind,fg)` · `waitAnyKey()` `waitKeyIn([..])`.
إعدادات `gameRun`: `state update draw fps title altScreen keepOpen maxFrames headless cols rows keys`.

## الدودة (`examples/games/`)
`snake.rin` للعب، و`snake_logic.rin` المنطق والرسم (يُختبَر بلا طرفية). وضعان: **1 جدران** و**2 التفاف**؛ السرعة تتصاعد مع كل أكلة، ونجمة مكافأة (+5) كل 5 أكلات، إيقاف `P`، إعادة `R`. الاتجاهات تُصفّ في طابور من عنصرين فلا تضيع الضغطات السريعة ولا يحدث انعكاس فوري قاتل.

## ملاحظات
- Linux/macOS فقط للّعب الحيّ. على غيرهما (ويندوز، أندرويد، ويب) `game.init()` بلا headless يعطي خطأً واضحاً.
- لا تشغّله داخل REPL: للعب استعمل `rin run`.
- النص العربي في الطرفية يتبع دعم الـ bidi في طرفيتك وعرض الحروف ثابتاً لا يُحسب بدقة؛ اجعل واجهة الألعاب إنجليزية/رموزاً.
- `game.*` (هذه الوثيقة) محرّك طرفية مباشر؛ `lib/game.og.rin` + `docs/GAME.md` طبقة أخرى فوق piano (SVG وأفلام). يمكن استعمال أيهما أو الاثنين.

## ربط المحرّك بمفسّر مختلف
`python3 tools/apply_game_patch.py` (آمن لإعادة التشغيل) يدرج الاستدعاءات في `rin_interpreter.h/.cpp`. بعد تعديل `gamekit`: `python3 tools/embed_gamekit.py`.
