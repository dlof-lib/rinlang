#!/usr/bin/env bash
# اختبار دعم #!/bin/rin.  الاستعمال: tests/shebang/run_shebang_tests.sh /path/to/rin
set -u
RIN=${1:-rin}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; cd "$T"; fail=0
ok(){ echo "PASS $1"; }; bad(){ echo "FAIL $1"; fail=1; }
printf '#!/bin/rin\nprint "A";\n' > a.rin;                     [ "$($RIN a.rin 2>&1)" = "A" ] && ok direct || bad direct
printf '#!/usr/bin/env rin\nprint "B";\n' > b.rin;            [ "$($RIN b.rin 2>&1)" = "B" ] && ok env || bad env
printf '\xef\xbb\xbf#!/bin/rin\nprint "C";\n' > c.rin;        [ "$($RIN c.rin 2>&1)" = "C" ] && ok bom || bad bom
printf '#!/bin/rin\n\nprint "x";\nprint zz_undefined;\n' > e.rin
$RIN e.rin 2>&1 | grep -q 'e.rin:4:1' && ok line-numbers || bad line-numbers
printf 'print "D";\n' > d.rin;                                [ "$($RIN d.rin 2>&1)" = "D" ] && ok no-shebang || bad no-shebang
mkdir bin; $RIN shebang install --dir "$T/bin" >/dev/null
printf '#!%s/bin/rin\nprint "K";\n' "$T" > k.rin; chmod +x k.rin; [ "$(./k.rin 2>&1)" = "K" ] && ok kernel-exec || bad kernel-exec
cp d.rin f.rin; $RIN shebang add f.rin >/dev/null; head -1 f.rin | grep -q '^#!/usr/bin/env rin$' && [ -x f.rin ] && ok add || bad add
$RIN shebang remove f.rin >/dev/null; head -1 f.rin | grep -q '^print' && ok remove || bad remove
printf '#!/bin/rin\r\nprint 1;\r\n' > g.rin; $RIN shebang check g.rin | grep -q CRLF && ok crlf-detect || bad crlf-detect
# ---- ترويسة #!rin ----
printf '#!/bin/rin\n#!rin arg n:int=2 "x"\n#!rin arg s:str="a"\nprint n, s;\n' > h.rin
[ "$($RIN h.rin --n 7 --s=z 2>&1)" = "7 z" ] && ok arg-vars || bad arg-vars
$RIN h.rin --help | grep -q -- '--n <int>' && ok auto-help || bad auto-help
$RIN h.rin --n x >/dev/null 2>&1; [ $? -eq 2 ] && ok arg-type-error || bad arg-type-error
printf '#!/bin/rin\n#!rin timeuot=5s\nprint 1;\n' > t.rin; $RIN t.rin >/dev/null 2>&1; [ $? -eq 2 ] && ok strict-typo || bad strict-typo
printf '#!/bin/rin\n#!rin require 99.0\nprint 1;\n' > q.rin; $RIN q.rin >/dev/null 2>&1; [ $? -eq 3 ] && ok require || bad require
printf '#!/bin/rin\n#!rin timeout=500ms\nlet i = 0;\nwhile (true) { i = i + 1; }\n' > o.rin; $RIN o.rin >/dev/null 2>&1; [ $? -eq 124 ] && ok timeout || bad timeout
printf '#!/bin/rin\n#!rin needs native\nprint 1;\n' > n.rin; $RIN n.rin >/dev/null 2>&1; [ $? -eq 77 ] && ok needs-native || bad needs-native
printf '#!/bin/rin\nprint "S";\n' > s.rin; $RIN shebang seal s.rin >/dev/null; [ "$($RIN s.rin 2>&1)" = "S" ] && ok seal-run || bad seal-run
sed -i 's/"S"/"X"/' s.rin; $RIN s.rin >/dev/null 2>&1; [ $? -eq 126 ] && ok seal-tamper || bad seal-tamper
exit $fail
