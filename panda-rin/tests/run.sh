#!/bin/bash
# اختبار شامل: مشروع جديد → check → build → run → deb → فحص dpkg-deb
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PANDA="$ROOT/build/panda"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
cd "$T"
pass() { echo "  ✓ $1"; }
for tpl in hello cli notes terminal linux; do
  "$PANDA" new "t-$tpl" -t "$tpl" >/dev/null
  (cd "t-$tpl" && "$PANDA" check >/dev/null && "$PANDA" build >/dev/null && "$PANDA" deb >/dev/null)
  D="$T/t-$tpl/target/deb/t-${tpl}_0.1.0_$(dpkg --print-architecture 2>/dev/null || echo amd64).deb"
  [ -f "$D" ] || { echo "no deb for $tpl"; exit 1; }
  if command -v dpkg-deb >/dev/null; then dpkg-deb -I "$D" >/dev/null && dpkg-deb -c "$D" >/dev/null; fi
  pass "template $tpl: build + deb"
done
OUT="$(cd t-hello && "$PANDA" run a b 2>&1)"; echo "$OUT" | grep -q "a, b" || { echo "run args failed"; exit 1; }; pass "run passes args"
[ "$(cd t-cli && ./target/t-cli sum 1 2)" = 3 ] || { echo "cli sum failed"; exit 1; }; pass "cli sum"
set +e; (cd t-cli && ./target/t-cli bogus >/dev/null); rc=$?; set -e; [ $rc -eq 1 ] || { echo "exit code $rc != 1"; exit 1; }; pass "exit code propagates"
echo 'print (;' > t-hello/src/main.rin
if (cd t-hello && "$PANDA" check >/dev/null 2>&1); then echo "syntax error NOT rejected"; exit 1; fi; pass "syntax error rejected"
if [ -x "$ROOT/build/rinc" ] && command -v gcc >/dev/null; then
  mkdir nat; cd nat
  "$PANDA" new nat-app >/dev/null
  cd nat-app
  echo 'print 6*7;' > src/main.rin; rm src/greet.rin
  PANDA_RINC="$ROOT/build/rinc" "$PANDA" build --mode native --strict >/dev/null
  [ "$(./target/nat-app)" = 42 ] || { echo "native output wrong"; exit 1; }
  pass "native mode"
fi
# ---- وضع script: حزمة all + app-run
cd "$T/t-cli"
"$PANDA" deb --mode script --out "$T/script-out" >/dev/null
SD="$T/script-out/t-cli_0.1.0_all.deb"
[ -f "$SD" ] || { echo "no script deb"; exit 1; }
if command -v dpkg-deb >/dev/null; then
  [ "$(dpkg-deb -f "$SD" Architecture)" = all ] || { echo "arch != all"; exit 1; }
  dpkg-deb -f "$SD" Depends | grep -q 'panda-rin (>= ' || { echo "missing panda-rin dependency"; exit 1; }
  mkdir "$T/inst" && dpkg-deb -x "$SD" "$T/inst"
  [ ! -s "$T/inst/usr/share/t-cli/panda-app.conf" ] && { echo "no panda-app.conf"; exit 1; }
  grep -q 'panda app-run /usr/share/t-cli' "$T/inst/usr/bin/t-cli" || { echo "bad launcher"; exit 1; }
  (cd "$T/inst" && md5sum -c --quiet DEBIAN/md5sums 2>/dev/null || true)
  [ "$(PANDA_HOME="$ROOT" "$PANDA" app-run "$T/inst/usr/share/t-cli" sum 4 5)" = 9 ] || { echo "app-run failed"; exit 1; }
  pass "script mode: all-arch deb + app-run"
  set +e; "$PANDA" app-run "$T/inst/usr/share/t-cli" bogus >/dev/null 2>&1; rc=$?; set -e
  [ $rc -eq 1 ] || { echo "app-run exit code $rc != 1"; exit 1; }; pass "app-run propagates exit code"
fi
# ---- .PANDALIKE والأهداف (0.3)
cd "$T"
for tpl in hello cli notes terminal linux; do [ -f "t-$tpl/.PANDALIKE" ] || { echo "no .PANDALIKE in $tpl"; exit 1; }; done
pass ".PANDALIKE created by every template"
grep -q '^targets=deb$' t-linux/.PANDALIKE && grep -q '^targets=terminal,deb$' t-terminal/.PANDALIKE || { echo "bad targets"; exit 1; }
pass "template targets (linux=deb, terminal=terminal,deb)"
mkdir pl && cd pl && "$PANDA" new mk -t terminal >/dev/null && cd mk && rm .PANDALIKE
if "$PANDA" check >/dev/null 2>&1; then echo ".PANDALIKE missing NOT rejected"; exit 1; fi; pass "missing .PANDALIKE rejected"
"$PANDA" init >/dev/null && [ -f .PANDALIKE ] && "$PANDA" check >/dev/null; pass "panda init repairs .PANDALIKE"
sed -i 's/^targets=.*/targets=exe/' .PANDALIKE
if "$PANDA" check >/dev/null 2>&1; then echo "bad target NOT rejected"; exit 1; fi; pass "unknown target rejected"
sed -i 's/^targets=.*/targets=terminal/' .PANDALIKE
if "$PANDA" deb >/dev/null 2>&1; then echo "deb allowed without deb target"; exit 1; fi; pass "deb needs target deb"
cd "$T/t-linux"; if "$PANDA" term >/dev/null 2>&1; then echo "term allowed on linux app"; exit 1; fi; pass "term refused for deb-only (linux) app"
cd "$T"
if command -v dpkg-deb >/dev/null; then
  X="$(ls t-linux/target/deb/*.deb | head -1)"; dpkg-deb -c "$X" | grep -c 'share/t-linux/.PANDALIKE' >/dev/null || { echo ".PANDALIKE not in deb"; exit 1; }; pass ".PANDALIKE packaged"
fi
RIN="${PANDA_RIN:-$(command -v rin || true)}"
if [ -n "$RIN" ] && [ -x "$RIN" ]; then
  export PANDA_RIN="$RIN"
  (cd t-terminal && printf '+\n+\nq\n' | "$PANDA" term >/dev/null 2>&1 && [ "$("$PANDA" term show 2>/dev/null | tail -1)" = "t-terminal: 2" ]) || { echo "panda term failed"; exit 1; }
  pass "panda term runs like RinStudio terminal (state persists)"
else echo "  - panda term skipped (no rin interpreter; set PANDA_RIN)"; fi
cd "$T/t-cli"
DRY="$("$PANDA" deb --mode script --dry-run)"; echo "$DRY" | grep -q '/usr/bin/t-cli' || { echo "dry-run failed"; exit 1; }; pass "--dry-run"
TPL="$("$PANDA" templates)"; echo "$TPL" | grep -q hello || { echo "templates failed"; exit 1; }; pass "templates"
echo "all tests passed"
