#!/usr/bin/env bash
# يشغّل مُشغّل الجلسات الحقيقي على سيناريوهات الأحداث على المحرّكين (المفسّر الشجري وآلة البايتكود)
# ويقارن كلاً بنفس المتوقَّع، ويتحقق أن آلة البايتكود نفّذت تعليمات فعلاً.
# usage: tests/indsin_host/run.sh /path/to/indsin_run [--update]
set -u
BIN="${1:?path to rin_indsin_run}"; UPD="${2:-}"
cd "$(dirname "$0")"; fail=0
for t in events input; do
  out=$("$BIN" session $t.rin 390 --brief --interp < $t.cmds 2>/dev/null)
  if [ "$UPD" = "--update" ]; then printf '%s\n' "$out" > $t.expected; echo "updated $t"; continue; fi
  for eng in --interp --vm; do
    got=$("$BIN" session $t.rin 390 --brief $eng < $t.cmds 2>/dev/null)
    if [ "$got" == "$(cat $t.expected)" ]; then echo "ok   $t $eng"; else echo "FAIL $t $eng"; diff <(printf '%s\n' "$got") $t.expected | head; fail=1; fi
  done
  n=$(printf 'tap 60 100\nvmstats\nquit\n' | "$BIN" session $t.rin 390 --brief --vm 2>/dev/null | grep -o '"instructions":[0-9]*' | tail -1 | cut -d: -f2)
  if [ "${n:-0}" -gt 0 ]; then echo "ok   $t vm-instructions=$n"; else echo "FAIL $t الآلة لم تنفّذ تعليمات"; fail=1; fi
done
exit $fail
