#!/bin/sh
# يبني إصدارًا مستقرًّا: يشغّل كل الاختبارات، يبني الحزمة، يكتب المجاميع الاختبارية. يفشل عند أي خلل.
#   RIN=/path/to/rin sh tools/release.sh
set -e
RIN="${RIN:-rin}"
cd "$(dirname "$0")/.."
VER="$(cat VERSION)"
for t in gc gc2 gc_oop gc_vm libforge libforge2; do
  "$RIN" "tests/print/$t.rin" > "/tmp/rel_$t.out" 2>&1
  if ! diff -q "/tmp/rel_$t.out" "tests/print/$t.expected" >/dev/null; then echo "✘ اختبار $t فشل"; diff "/tmp/rel_$t.out" "tests/print/$t.expected" | head; exit 1; fi
  echo "✔ $t"
done
"$RIN" tools/gc_build.rin | tail -1
rm -rf _lf_tmp
( cd dist && sha256sum gc-2.1.0.rlib > SHA256SUMS && cat SHA256SUMS )
( sha256sum lib/gc.og.rin lib/libforge.og.rin lib/rinbc.og.rin >> dist/SHA256SUMS )
echo "✔ rinlib $VER جاهز"
