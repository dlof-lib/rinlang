#!/bin/sh
# كل الاختبارات: مقارنة piano بالمرجع + مفسّر/مصرِّف + متصفح حقيقي
set -e; cd "$(dirname "$0")/.."
node build.js
PIANO_ROOT=${PIANO_ROOT:-} node test/piano_golden.js | tail -8
node test/differential.js | tail -3
python3 test/browser.py
python3 test/indsin_piano.py
python3 test/playground.py   # يحتاج RIN_ROOT لمفسّر rin الأصلي (اختياري)
python3 test/rin_on_indsin.py
