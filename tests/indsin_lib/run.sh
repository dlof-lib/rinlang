#!/usr/bin/env bash
# يبني ويشغّل اختبار مكتبات indsin على المفسّر الحقيقي.  الاستعمال: bash tests/indsin_lib/run.sh [OBJ_DIR]
#   OBJ_DIR: مجلد كائنات وقت التشغيل المبنية سلفاً (*.o)؛ إن لم يُعطَ تُبنى من المصدر (بطيء) عبر scripts/build_indsin.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; C="$ROOT/app/src/main/cpp"; T="$ROOT/tests/indsin_lib"; OUT="${TMPDIR:-/tmp}/indsin_lib_test"; mkdir -p "$OUT" "$T/fixtures/tmp"
OBJ="${1:-}"
if [ -z "$OBJ" ]; then bash "$ROOT/scripts/build_indsin.sh" >/dev/null; OBJ="$ROOT/build"; fi
OBJS=$(ls "$OBJ"/*.o | grep -v "indsin_c_api\|rin_c_api" || true)
FLAGS="-std=c++23 -O0 -w -I$C -I$C/indsin -I$ROOT/cli/rin_vm/include -DFIXTURES=\"$T/fixtures\" -DEXAMPLES=\"$ROOT/examples/indsin_libs\""
LIBS="-lz -lpthread -ldl"
# 1) مكتبة cpp مشتركة (ديناميكي)
g++ -std=c++17 -shared -fPIC -I"$C/indsin" "$ROOT/examples/indsin_libs/acme/native/acme_native.cpp" -o "$ROOT/examples/indsin_libs/acme/native/acme_native.so"
g++ $FLAGS "$T/lib_test.cpp" $OBJS $LIBS -o "$OUT/t_nonative"
g++ $FLAGS "$T/lib_test.cpp" $OBJS $LIBS -o "$OUT/t_static" -DACME_STATIC
echo "── بلا --allow-native (يجب أن تُحجَب المكتبة المشتركة)"; "$OUT/t_nonative"
echo "── مع INDSIN_ALLOW_NATIVE=1 (تحميل ديناميكي)";         INDSIN_ALLOW_NATIVE=1 "$OUT/t_nonative"
echo "── plugin ساكن (INDSIN_PLUGIN_STATIC)";                   "$OUT/t_static"
rm -f "$ROOT/examples/indsin_libs/acme/native/acme_native.so"; rm -rf "$T/fixtures/tmp"
# 2) الويب: indsin2web + متصفح حقيقي (يُتخطّى إن لم يتوفّر node/playwright)
if command -v node >/dev/null 2>&1 && NODE_PATH="${NODE_PATH:-$(npm root -g 2>/dev/null)}" node -e "require('playwright')" 2>/dev/null; then
  g++ -std=c++23 -O0 -w -I"$C" -I"$C/indsin" -I"$ROOT/tools" "$ROOT/tools/indsin2web.cpp" $OBJS $LIBS -o "$OUT/indsin2web"
  "$OUT/indsin2web" "$ROOT/examples/indsin_libs/demo.rin" -o "$OUT/demo.html" 2>/dev/null
  echo "── الويب (Chromium)"; NODE_PATH="${NODE_PATH:-$(npm root -g)}" node "$T/web_test.js" "$OUT/demo.html"
else echo "── الويب: تُخطّي (node/playwright غير متوفّرين)"; fi
