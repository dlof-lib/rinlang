#!/bin/sh
# اختبارات الامتدادات .rint .rinh .rinm .rind — من جذر المستودع:  sh tests/file_types/run.sh [مسار rin]
RIN=${1:-rin}; D=tests/file_types; pass=0; fail=0
ok()  { pass=$((pass+1)); }
bad() { fail=$((fail+1)); echo "FAIL: $1"; }
# expect <وصف> <رمز الخروج المتوقع> <نص يجب أن يظهر في الناتج أو ""> -- أمر...
expect() { desc=$1; code=$2; needle=$3; shift 3; out=$("$@" 2>&1); rc=$?
  [ "$rc" = "$code" ] || { bad "$desc (exit $rc, expected $code)"; return; }
  [ -z "$needle" ] || printf '%s' "$out" | grep -qF -- "$needle" || { bad "$desc (missing: $needle)"; return; }
  ok; }

expect "rint يعمل"                   0 "ناجح"                      $RIN run $D/roles.rint
expect "rin test يلتقط .rint"        0 "ناجح"                      $RIN test $D
expect "rint فاشل → رمز 1"           1 "expected 3, got 2"         $RIN run $D/bad/failing.rint
expect "rinh سليم"                   0 "OK (header file)"          $RIN check examples/file_types/geometry.rinh
expect "rinh فيه أثر جانبي"          1 "may only contain declarations" $RIN check $D/bad/mutating.rinh
expect "rinh نداء في let"            1 "function call"             $RIN check $D/bad/mutating.rinh
expect "استيراد rinh فيه كود"        1 ".rinh header but contains executable code" $RIN run $D/bad/import_bad_header.rin
expect "rinm سليم"                   0 "OK (macro file)"           $RIN check examples/file_types/palette.rinm
expect "rinm فيه كود"                1 "outside a RIN___ directive" $RIN check $D/bad/macro_code.rinm
expect "rinm فيه make"               1 "generates code"            $RIN check $D/bad/macro_code.rinm
expect "RIN___include لـ rinm فاسد"  1 "line 2"                    $RIN run $D/bad/include_bad_macro.rin
expect "@import لـ rinm مرفوض"       1 "RIN___include"             $RIN run $D/bad/import_macro.rin
expect "rind سليم"                   0 "OK (data file)"            $RIN check examples/file_types/settings.rind
expect "rind نداء دالة"              1 "function calls are code"   $RIN check $D/bad/calls.rind
expect "rind متغيّر"                 1 "not data"                  $RIN check $D/bad/variable.rind
expect "rind جذر ليس خريطة"          1 "must be a { ... } map"     $RIN check $D/bad/not_map.rind
expect "main.rin يجمع الأربعة"       0 "التطبيق: rin-demo"         $RIN run examples/file_types/main.rin
echo "pass=$pass fail=$fail"; [ "$fail" = 0 ]
