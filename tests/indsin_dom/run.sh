#!/usr/bin/env bash
# اختبار DOM لـ Rin في المحرّك الأصلي. المتغير RIN_INDSIN_RUN = مسار tools/rin_indsin_run المبني (انظر tools/README).
set -e
RUN="${RIN_INDSIN_RUN:-./rin_indsin_run}"; EX="$(dirname "$0")/../../examples/indsin_dom_native.rin"
out=$(printf 'tap 100 140\ntap 100 140\ntap 100 195\ntap 100 80\nquit\n' | "$RUN" session "$EX" 400 --brief 2>&1)
echo "$out" | grep -q 'texts=\[Count: 0|Add|Add row|Clear rows|row 1\]'          || { echo "FAIL append";  exit 1; }
echo "$out" | grep -q 'Clear rows|row 1|row 2\]'                                  || { echo "FAIL append2"; exit 1; }
echo "$out" | grep -c 'texts=\[Count: 0|Add|Add row|Clear rows\]' | grep -q '^[2-9]' || { echo "FAIL clear"; exit 1; }
echo "$out" | grep -q 'changed=\["count"\] texts=\[Count: 1'                       || { echo "FAIL warp+onTap coexist"; exit 1; }
echo "PASS indsin DOM native"
