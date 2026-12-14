#!/usr/bin/env bash
# اختبار حزمة Nasij المركّبة في المحرّك الأصلي. RIN_INDSIN_RUN = مسار المشغّل المبني.
set -e
RUN="${RIN_INDSIN_RUN:-./rin_indsin_run}"; EX="$(dirname "$0")/../../examples/nasij_native_pack.rin"
out=$(printf 'tap 147 76\ntap 147 76\ntap 147 76\ntap 147 76\ncomponents\nquit\n' | "$RUN" session "$EX" 400 --brief 2>&1)
echo "$out" | grep -q 'Qty: 5|-|5|+'                         || { echo "FAIL stepper";  exit 1; }
echo "$out" | grep -q 'session:tap: unhandled'               || { echo "FAIL max disables +"; exit 1; }
echo "$out" | grep -q 'December 2026'                        || { echo "FAIL calendar title"; exit 1; }
echo "$out" | grep -q '"name":"Calendar","group":"nasij"'    || { echo "FAIL catalog"; exit 1; }
echo "PASS nasij native pack"
