# game — محرّك الألعاب (lib/game.og.rin)

## جديد
- `lib/game.og.rin`: محرّك ألعاب فوق piano — خطّافات `init/key/update/draw/bot`، ثيمات، نتيجة، إيقاف/إعادة،
  لقطات SVG (`gm_save`)، أفلام متحركة (`gm_record`)، ولعب حيّ في الطرفية (`gm_play`).
- دوال أصلية جديدة في `rin_extra_natives15.cpp`: `sleepMs` · `clockMs` · `rawMode` · `keyPoll`.
- `examples/game/`: الدودة (Snake) · Breakout · Tetris مع روبوتات لتوليد المعاينات.
- `tools/embed_game.py` يضمّن المكتبة في `rin_stdlib_libs.h` (يعمل `@import "game";` على أندرويد/ويب).
- `docs/GAME.md`.
