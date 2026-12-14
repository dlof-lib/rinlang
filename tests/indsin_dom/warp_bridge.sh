#!/usr/bin/env bash
# اختبار جسر Rin ⇄ warp والمؤقّتات وحدث input وحزمة الوقت. RIN_INDSIN_RUN = مسار المشغّل المبني.
set -e
RUN="${RIN_INDSIN_RUN:-./rin_indsin_run}"; D="$(dirname "$0")/../../examples"
o1=$( (echo "tap 60 128"; echo "input typed hello"; echo tick; sleep 0.4; echo tick; echo quit) | "$RUN" session "$D/indsin_dom_warp_native.rin" 400 --brief 2>&1)
echo "$o1" | grep -q 'changed=\["n","log"\] texts=\[n = 1|tap at 60'    || { echo "FAIL warp.set from tap handler"; exit 1; }
echo "$o1" | grep -q 'typed 5|hello'                                    || { echo "FAIL input event"; exit 1; }
echo "$o1" | grep -q 'n = 11'                                           || { echo "FAIL document.every + warp.set"; exit 1; }
o2=$( (echo tick; sleep 1.1; echo tick; echo "tap 60 338"; echo quit) | "$RUN" session "$D/nasij_native_time.rin" 400 --brief 2>&1)
echo "$o2" | grep -q 'texts=\[[0-9][0-9]:[0-9][0-9]|01:3[01]|Title|Some bold text|• item one' || { echo "FAIL clock/countdown/markdown"; exit 1; }
echo "$o2" | grep -q 'changed=\["clock"\]'                              || { echo "FAIL live clock tick"; exit 1; }
echo "$o2" | grep -q 'changed=\["shown"\] texts=.*Sub|shown=false'     || { echo "FAIL toast dismiss"; exit 1; }
echo "PASS warp bridge + time widgets"
