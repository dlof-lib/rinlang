#!/usr/bin/env bash
# يشغّل مُشغّل الجلسات الحقيقي على سيناريوهات الأحداث ويقارن بالمتوقَّع.
# usage: tests/indsin_host/run.sh /path/to/indsin_run [--update]
set -u
BIN="${1:?path to rin_indsin_run}"; UPD="${2:-}"
cd "$(dirname "$0")"; fail=0
for t in events input; do
  out=$("$BIN" session $t.rin 390 --brief < $t.cmds 2>/dev/null)
  if [ "$UPD" = "--update" ]; then printf '%s\n' "$out" > $t.expected; echo "updated $t"; continue; fi
  if [ "$out" == "$(cat $t.expected)" ]; then echo "ok   $t"; else echo "FAIL $t"; diff <(printf '%s\n' "$out") $t.expected | head; fail=1; fi
done
exit $fail
