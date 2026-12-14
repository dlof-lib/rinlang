#!/usr/bin/env bash
# Fx: s="…" و<Styles> — وحدة + تشغيل كامل على المحرّك الأصلي والويب.  الاستعمال: bash tests/indsin_fx/fx.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; T="$(mktemp -d)"
g++ -std=c++17 -I "$ROOT/app/src/main/cpp" "$ROOT/tests/indsin_fx/fx_test.cpp" -o "$T/fx_test"
"$T/fx_test"
bash "$ROOT/scripts/build_indsin.sh" >/dev/null
cat > "$T/t.rin" <<'RIN'
<Styles>
  card   : p16 r20 bg:surface
  Button : r24 bg:primary-10 fg:auto
</Styles>
<Column#root lang="ar" width=300>
  <Card#c s="card pl40 bd2:info/60" width=200><Text#t s="fs16 b">hi</Text></Card>
  <Card#g s="bg:#000000>primary@90 h60 w100" />
  <Card#m s="bg:#000000~#FFFFFF h20" />
  <Button#b>OK</Button>
</Column>
RIN
"$ROOT/build/indsin" native "$T/t.rin" --json "$T/t.json" >/dev/null
python3 - "$T/t.json" <<'PY'
import json, sys
p = json.load(open(sys.argv[1]))["paint"]
def has(**kw): return any(all(d.get(k) == v for k, v in kw.items()) for d in p)
assert has(op="text", x=42, fontSize=16, bold=True), "padding_left via s= + border + fs + b"
assert any(d.get("op") == "stroke_rect" and abs(d["alpha"] - 0.6) < 0.01 for d in p), "bd2:info/60"
assert has(color="#000000") and any(d.get("color2") for d in p), "gradient"
assert has(color="#808080"), "mix ~"
assert has(op="text", color="#FFFFFF", text="OK"), "Button type default + fg:auto"
assert has(radius=20), "named style card"
print("OK native")
PY
"$ROOT/build/indsin" check "$T/t.rin" 2>&1 | grep -q "0 تحذير" && echo "OK web (0 warnings)"
