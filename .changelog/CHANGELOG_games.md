# games — محرّك ألعاب الطرفية (game.*) + gamekit + الدودة

## جديد
- `app/src/main/cpp/rin_game_natives.cpp` (يُضمَّن من `rin_interpreter.cpp`): `game.init/close/active/headless/isTTY/size/title/bell` · `clear/put/fill/box/render/snapshot/cell` · `key/keys/wait/flush` · `now/sleep/frame`.
  طرفية خام، مخزن إطار مزدوج بلا وميض، ألوان 256 و24-bit، حروف عريضة، تحليل أسهم/F-keys/معدّلات، استعادة مضمونة (atexit/إشارات/خطأ)، ووضع `headless` حتمي للاختبار.
- `lib/gamekit.og.rin` (مضمَّنة): `gameRun` + اتجاهات + نوافذ/إطارات + عشوائية.
- `examples/games/snake.rin` (+ `snake_logic.rin`): دودة كاملة بوضعين.
- `tests/verification/game_*.rin`، `docs/games.md`، `tools/embed_gamekit.py`، `tools/apply_game_patch.py`.

## تعديلات
- `rin_interpreter.h/.cpp`: إعلان `registerNativesGame` و`gamex::shutdown`، تضمين الوحدة وتسجيلها، واستدعاء `gamex::shutdown()` في `Interpreter::run` قبل بثّ أي خطأ وبعد النهاية.
