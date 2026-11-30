#!/bin/bash
# اختبار تفاضلي لـ RinFast: نفس البرنامج مع RIN_FAST=0 ثم الافتراضي (وبـ RIN_ACCEL=0/1) — يجب أن يتطابق المخرَج حرفياً.
# الاستعمال: tests/fast/run_fast_tests.sh /path/to/rin
R="${1:?path to rin}"; cd "$(dirname "$0")"; pass=0; fail=0
for f in *.rin; do for A in 0 1; do
  a=$(RIN_ACCEL=$A RIN_FAST=0 "$R" "$f" 2>&1; echo "rc=$?"); b=$(RIN_ACCEL=$A "$R" "$f" 2>&1; echo "rc=$?")
  if [ "$a" == "$b" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "DIFF $f (RIN_ACCEL=$A)"; fi
done; done
echo "fast diff-test: pass=$pass fail=$fail"; [ $fail -eq 0 ]
