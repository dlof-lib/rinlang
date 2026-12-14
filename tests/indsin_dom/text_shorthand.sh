#!/usr/bin/env bash
# اختصارات النص في المحرّك الأصلي (h1…h7 g A i b r …). RIN_INDSIN_RUN = مسار المشغّل المبني.
set -e
RUN="${RIN_INDSIN_RUN:-./rin_indsin_run}"; EX="$(dirname "$0")/../../examples/nasij_text_native.rin"
out=$(printf 'print\nquit\n' | "$RUN" session "$EX" 360 --brief 2>&1)
ol=$(printf 'outline\nquit\n' | "$RUN" session "$EX" 360 2>&1)
echo "$out" | grep -q 'texts=\[h1|h2|h3|h4|h5|h6|H7 LABEL|g1'      || { echo "FAIL tags h1..h7 (h7 uppercased)"; exit 1; }
echo "$out" | grep -q 'T=H5 B G1 UP'                                  || { echo "FAIL t=\"…\" attribute + up"; exit 1; }
echo "$out" | grep -q "explicit size wins"                            || { echo "FAIL explicit"; exit 1; }
# الأحجام تنازلية في المخطط: h1 أعلى من h2 … (ارتفاع الصندوق)
python3 - "$ol" <<'PY' || { echo "FAIL descending heights"; exit 1; }
import re,sys
hs=[int(m.group(1)) for m in re.finditer(r"Text 't[1-6]_?\d*' \[text\] \(\d+,\d+ \d+x(\d+)\)", sys.argv[1])]
assert len(hs)>=6 and all(hs[i]>=hs[i+1] for i in range(len(hs)-1)) and hs[0]>hs[-1], hs
PY
echo "PASS text shorthand native"
