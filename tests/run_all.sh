#!/usr/bin/env bash
# tests/run_all.sh — مشغّل التوافق الموحّد لـ Rin
#
#   bash tests/run_all.sh [مسار_rin]        (يُشغَّل من جذر المستودع)
#
# يشغّل:  1) tests/rintests.rin      2) كل tests/print/*.rin ضد ملف .expected المجاور
#
# قواعد النتيجة:
#   - فشل غير موجود في tests/KNOWN_FAILURES.txt  => خطأ (تراجع جديد)   => رمز خروج 1
#   - اختبار موجود في القائمة لكنه نجح الآن       => خطأ (حدّث القائمة)  => رمز خروج 1
#   - فشل موجود في القائمة                        => مسموح، يُطبع فقط
# بهذا لا يمكن أن يتراجع شيء بصمت، ولا تبقى القائمة قديمة.
#
# كل اختبار: مهلة 20 ثانية، stdin مغلق (</dev/null) كي لا يعلّق انتظار الإدخال.

set -u
cd "$(dirname "$0")/.."
RIN="${1:-${RIN:-cli/linux/build/rin}}"
[ -x "$RIN" ] || { echo "rin غير موجود/غير قابل للتنفيذ: $RIN" >&2; exit 2; }
RIN="$(cd "$(dirname "$RIN")" && pwd)/$(basename "$RIN")"

KNOWN_FILE="tests/KNOWN_FAILURES.txt"
declare -A known
if [ -f "$KNOWN_FILE" ]; then
  while IFS= read -r line; do
    line="${line%%#*}"; line="$(echo "$line" | xargs)"
    [ -n "$line" ] && known["${line%% *}"]=1
  done < "$KNOWN_FILE"
fi

pass=0; unexpected_fail=(); expected_fail=(); unexpected_pass=()

echo "== rintests.rin"
if out=$(timeout 120 "$RIN" run tests/rintests.rin 2>&1 </dev/null); then
  echo "$out" | tail -2
else
  echo "$out" | tail -8
  unexpected_fail+=("rintests")
fi

echo "== tests/print (golden)"
for f in tests/print/*.rin; do
  b="${f%.rin}"; name="$(basename "$b")"
  [ -f "$b.expected" ] || continue
  actual=$(timeout 20 "$RIN" run "$f" 2>&1 </dev/null)
  if [ "$actual" == "$(cat "$b.expected")" ]; then
    if [ -n "${known[$name]:-}" ]; then unexpected_pass+=("$name"); else pass=$((pass+1)); fi
  else
    if [ -n "${known[$name]:-}" ]; then expected_fail+=("$name"); else unexpected_fail+=("$name"); fi
  fi
done

echo
echo "نجح: $pass   فشل متوقَّع: ${#expected_fail[@]}   فشل غير متوقَّع: ${#unexpected_fail[@]}   نجح رغم أنه في القائمة: ${#unexpected_pass[@]}"
[ ${#expected_fail[@]} -gt 0 ]   && echo "  متوقَّع فشله (KNOWN_FAILURES): ${expected_fail[*]}"
[ ${#unexpected_fail[@]} -gt 0 ] && echo "  تراجع جديد: ${unexpected_fail[*]}"
[ ${#unexpected_pass[@]} -gt 0 ] && echo "  احذفه من tests/KNOWN_FAILURES.txt: ${unexpected_pass[*]}"

[ ${#unexpected_fail[@]} -eq 0 ] && [ ${#unexpected_pass[@]} -eq 0 ]
