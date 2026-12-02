#!/usr/bin/env bash
# يبني rinsyn.wasm بـ Emscripten (غير مُجرَّب في بيئة التطوير الحالية — لا emcc فيها؛ الأمر قياسي لـ C ABI).
#   source ~/emsdk/emsdk_env.sh && bash bindings/web/build_wasm.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p dist
EXPORTS=$(grep -o 'rinsyn_[a-z0-9_]*(' include/rinsyn/rinsyn_c.h | tr -d '(' | sort -u | sed 's/^/"_/; s/$/"/' | paste -sd, -)
emcc -std=c++17 -O2 -Iinclude -Isrc -Isrc/vendor \
  src/rinsyn.cpp src/rinsyn_lexer.cpp src/rinsyn_semantic.cpp src/rinsyn_words.cpp src/rinsyn_c.cpp \
  -sEXPORTED_FUNCTIONS="[$EXPORTS,\"_malloc\",\"_free\"]" -sEXPORTED_RUNTIME_METHODS='["HEAPU8","HEAP32","HEAPU32","UTF8ToString"]' \
  -sALLOW_MEMORY_GROWTH=1 -sMODULARIZE=0 -sSTANDALONE_WASM=1 --no-entry -fno-exceptions \
  -o dist/rinsyn.wasm
cp bindings/web/rinsyn.js bindings/web/rinsyn.d.ts dist/ 2>/dev/null || true
ls -l dist/rinsyn.wasm
