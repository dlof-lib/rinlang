#!/usr/bin/env bash
# tests/diagnostics/rich/run_rich_tests.sh
# اختبارات "بطاقة Rin" (النمط الغنيّ): تُشغَّل بنمط rich وبلا ألوان وبرموز Unicode ثابتة، وتقارَن حرفياً بـ .expected.
# الاستخدام: ./run_rich_tests.sh /path/to/rin     (الاختبارات parser_* تمرّ عبر `rin check`)
set -u
RIN="${1:-rin}"
cd "$(dirname "${BASH_SOURCE[0]}")" || exit 1
export RIN_ERR_STYLE=rich RIN_COLOR=never TERM=xterm RIN_ERR_CONTEXT=1
unset RIN_ERR_ASCII RIN_ERR_LANG NO_COLOR CLICOLOR_FORCE
pass=0; fail=0
for f in *.rin; do
    n="${f%.rin}"
    if [[ "$n" == parser_* ]]; then actual="$("$RIN" check "$f" 2>&1)"; else actual="$("$RIN" "$f" 2>&1)"; fi
    if [[ "$actual" == "$(cat "$n.expected")" ]]; then echo "PASS  $n"; pass=$((pass+1))
    else echo "FAIL  $n"; diff <(echo "$actual") "$n.expected" | sed 's/^/  /'; fail=$((fail+1)); fi
done
echo ""; echo "$pass passed, $fail failed"
[[ $fail -eq 0 ]]
