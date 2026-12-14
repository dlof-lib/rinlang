#!/usr/bin/env bash
# أزرار btn1…btn59 + accent= في المحرّك الأصلي. RIN_INDSIN_RUN = مسار المشغّل المبني.
set -e
RUN="${RIN_INDSIN_RUN:-./rin_indsin_run}"; EX="$(dirname "$0")/../../examples/nasij_btn.rin"
json=$("$RUN" render "$EX" 420)
python3 - "$json" <<'PY' || exit 1
import json, sys
d = json.loads(sys.argv[1]); ops = d["paint"]
def fail(m): print("FAIL " + m); sys.exit(1)
# كل btnN صار Button حقيقياً (لا Text): لو بقي Text لما رُسم له صندوق/حدّ ولما اختلفت أحجامه (يفحصها ما يلي)
by_owner = {}
for o in ops:
    by_owner.setdefault(o["owner"], []).append(o)
txt = {o["text"]: o for o in ops if o["op"] == "text"}
lab = lambda i: "57" if i == 57 else "btn%d" % i   # btn57 دائرة: تسميتها الرقم فقط
for i in range(1, 60): txt.setdefault("btn%d" % i, txt.get(lab(i)))
for i in [j for j in range(1, 60)]:
    if lab(i) not in txt: fail("label btn%d missing" % i)
def box(i): return next(o for o in by_owner[txt["btn%d" % i]["owner"]] if o["op"] == "fill_rect") if any(o["op"] == "fill_rect" for o in by_owner[txt["btn%d" % i]["owner"]]) else None
def has(i, op): return any(o["op"] == op for o in by_owner[txt["btn%d" % i]["owner"]])
fills = [box(i)["color"] for i in range(1, 7)]
if len(set(fills)) != 6: fail("btn1..6 distinct tone fills %s" % fills)
if txt["btn4"]["color"].lower() != "#1a1a1a": fail("btn4 dark label %s" % txt["btn4"]["color"])
for i in range(7, 13):
    if not has(i, "stroke_rect"): fail("btn%d outline stroke" % i)
for i in range(13, 19):
    if has(i, "stroke_rect") or box(i) is not None and box(i)["color"] in fills: fail("btn%d ghost = no box" % i)
if has(19, "stroke_rect") or box(19) is not None: fail("btn19 link has no box")
if box(20)["color"] in fills: fail("btn20 gradient blend")
h = lambda i: txt["btn%d" % i]["h"]
if not (h(24) < h(25) < h(1) < h(26) < h(27)): fail("sizes ascend %s" % [h(i) for i in (24, 25, 1, 26, 27)])
if round(box(22)["radius"]) != round(box(22)["h"] / 2): fail("btn22 pill radius")
if box(23)["radius"] != 0: fail("btn23 square")
if round(h(25)) != 34: fail("btn25 small height")
if not any(o["op"] == "stroke_rect" and round(o["h"]) == 34 for o in ops): fail("<Button btn7 btn25> = outline + small")

# ---- 28–59 + accent= ----
first = lambda i: next(o for o in by_owner[txt["btn%d" % i]["owner"]] if o["op"] == "fill_rect")
for i in range(28, 34):                                   # ناعمة: تعبئة شفافة جزئياً + نص بلون النغمة
    f = first(i)
    if not f["alpha"] < 0.5 or txt["btn%d" % i]["color"].lower() != f["color"].lower(): fail("btn%d soft" % i)
for i in range(34, 40):                                   # مرتفعة: ظل حقيقي
    if "shadow" not in first(i): fail("btn%d raised shadow" % i)
fx = [first(i)["color"] for i in range(40, 48)]
if len(set(fx)) != 8: fail("btn40..47 distinct extra tones %s" % fx)
for i in range(48, 56):
    if not has(i, "stroke_rect"): fail("btn%d extra outline" % i)
if first(56)["w"] < 380: fail("btn56 full width %s" % first(56)["w"])
if (first(57)["w"], first(57)["h"]) != (44, 44) or first(57)["radius"] != 22: fail("btn57 circle")
if first(58)["radius"] != 16: fail("btn58 radius 16")
acc = lambda lbl: (first_by_text(lbl), txt[lbl])
def first_by_text(l): return next(o for o in by_owner[txt[l]["owner"]] if o["op"] == "fill_rect")
if first_by_text("accent #ff5722")["color"].lower() != "#ff5722" or txt["accent #ff5722"]["color"].lower() != "#ffffff": fail("accent dark tone -> white text")
if txt["فاتح تلقائي"]["color"].lower() != "#1a1a1a": fail("accent light tone -> dark text")
st = next(o for o in by_owner[txt["outline #00bcd4"]["owner"]] if o["op"] == "stroke_rect")
if st["color"].lower() != "#00bcd4" or txt["outline #00bcd4"]["color"].lower() != "#00bcd4": fail("accent on outline")
lp = first_by_text("large pill")
if round(lp["h"]) != 52 or lp["radius"] != 26: fail("accent + size + shape compose")
print("native shapes ok")
PY
pos=$(printf 'outline\nquit\n' | "$RUN" session "$EX" 420 2>&1 | sed -n "s/.*Button 'inc' \[action\] (\([0-9]*\),\([0-9]*\) .*/\1 \2/p" | head -1)
x=${pos% *}; y=${pos#* }
out=$(printf 'tap %s %s\ntap %s %s\nprint\nquit\n' $((x+10)) $((y+10)) $((x+10)) $((y+10)) | "$RUN" session "$EX" 420 --brief 2>&1)
echo "$out" | grep -q 'Count: 2' || { echo "FAIL onTap on <btn3>"; exit 1; }
echo "PASS btn shorthand native"
