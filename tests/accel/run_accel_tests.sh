#!/bin/bash
# اختبار تفاضلي: كل ملف .rin يُشغَّل بـ RIN_ACCEL=0 ثم RIN_ACCEL=1؛ يجب أن يتطابق stdout+stderr+رمز الخروج حرفياً.
# الاستعمال: [ACCEL_MODE=native] tests/accel/run_accel_tests.sh path/to/rin [مجلدات إضافية ...]  (الافتراضي: الطبقة الداخلية)
R="${1:?path to rin}"; shift
D="$(cd "$(dirname "$0")" && pwd)"
dirs=("$D"); for x in "$@"; do dirs+=("$(realpath "$x")"); done; pass=0; fail=0
for d in "${dirs[@]}"; do
  for f in "$d"/*.rin; do
    [ -f "$f" ] || continue
    f="$(realpath "$f")"; in="${f%.rin}.stdin"; [ -f "$in" ] || in=/dev/null
    a=$(cd "$(dirname "$f")" && RIN_ACCEL=0 timeout 120 "$R" "$f" < "$in" 2>&1; echo "exit=$?")
    b=$(cd "$(dirname "$f")" && RIN_ACCEL="${ACCEL_MODE:-1}" timeout 120 "$R" "$f" < "$in" 2>&1; echo "exit=$?")
    a=$(echo "$a" | sed -E 's/[0-9]+ ms/N ms/g'); b=$(echo "$b" | sed -E 's/[0-9]+ ms/N ms/g')   # أزمنة القياس لا تُقارَن
    if [ "$a" == "$b" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "DIFF: $f"; diff <(echo "$a") <(echo "$b") | head -6; fi
  done
done
echo "accel diff-test: pass=$pass fail=$fail"; [ $fail -eq 0 ]
