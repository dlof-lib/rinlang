#!/usr/bin/env bash
# حشو لكل جهة · دوال اللون · <Style for=…>.  الاستعمال: bash tests/indsin_design_freedom/free_style.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; T="$(mktemp -d)"
bash "$ROOT/scripts/build_indsin.sh" >/dev/null
cat > "$T/t.rin" <<'RIN'
<Style for="Button" radius=20 />
<Column#root width=300>
  <Card#c width=200 padding_left=40 padding_top=30 bg="mix(#000000,#FFFFFF,50)"><Text#t>hi</Text></Card>
  <Button#a bg="alpha(#FF0000,0.5)">A</Button>
  <Button#b radius=2>B</Button>
  <Button#g gradient="#000000,contrast(#000000),90" margin_x=20>G</Button>
</Column>
RIN
"$ROOT/build/indsin" native "$T/t.rin" --json "$T/t.json" >/dev/null
python3 - "$T/t.json" <<'PY'
import json, sys
p = json.load(open(sys.argv[1]))["paint"]
def has(**kw): return any(all(d.get(k) == v for k, v in kw.items()) for d in p)
assert has(op="text", x=40, y=30, w=148), "per-side padding"
assert has(color="#808080"), "mix()"
assert any(d.get("color") == "#FF0000" and abs(d["alpha"] - 0.5) < 0.01 for d in p), "alpha()"
assert has(radius=20) and has(radius=2), "type default / explicit override"
assert has(color="#000000", color2="#FFFFFF"), "gradient with functions"
assert has(x=20, w=260), "margin_x"
print("OK")
PY
