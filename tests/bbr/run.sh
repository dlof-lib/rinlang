#!/usr/bin/env bash
# اختبار شامل لـ rinBBR: ضغط/فك، sweep، exec الشفّاف، shim. يحتاج bin/rinBBR (scripts/build_rinbbr.sh) وpython3.
set -euo pipefail
cd "$(dirname "$0")/../.."
B="$PWD/bin/rinBBR"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
fail(){ echo "FAIL: $*"; exit 1; }

# عيّنة RBC1 صالحة + صورة RVM1
python3 - "$T" <<'PY'
import struct,sys,random
d=sys.argv[1]; random.seed(3)
def rbc(ni,nc):
    o=b"RBC1"+struct.pack("<II",nc,ni)
    for i in range(nc):
        s=(b"s:" if i%3 else b"n:")+b"const_%d"%(i*7); o+=struct.pack("<I",len(s))+s
    for i in range(ni): o+=struct.pack("<III",random.randrange(40),i//5%nc if i%5==0 else random.randrange(9),1+i//4)
    return o
open(d+"/prog.rbc","wb").write(rbc(20000,300))
def fnv(b):
    h=1469598103934665603
    for c in b: h=((h^c)*1099511628211)&(2**64-1)
    return h
def s(x): return struct.pack("<I",len(x))+x
body=struct.pack("<I",1)+s(b"a.rin")+s(b"print(1)\n"*50)+s(rbc(2000,50))+struct.pack("<I",1)+s(b"lib/a.rin")+s(b"fn a(){return 1}\n"*40)
open(d+"/img.rvm","wb").write(b"RVM1"+body+struct.pack("<Q",fnv(body)))
open(d+"/main.rin","w").write('@import "dep.rin"\nprint(dep())\n'*20)
open(d+"/dep.rin","w").write("fn dep(){return 1}\n"*200)
PY
cd "$T"
cp prog.rbc prog.orig; cp img.rvm img.orig; cp dep.rin dep.orig

# pack/unpack/test/info
"$B" pack prog.rbc -o p.bbr >/dev/null; "$B" unpack p.bbr -o p.out >/dev/null; cmp prog.rbc p.out || fail roundtrip-rbc
"$B" pack img.rvm -o i.bbr >/dev/null; "$B" cat i.bbr | cmp - img.rvm || fail roundtrip-rvm
[ "$("$B" info p.bbr | grep -c kind=rbc)" = 1 ] || fail kind-rbc
[ "$("$B" info i.bbr | grep -c kind=rvm)" = 1 ] || fail kind-rvm
"$B" test prog.rbc img.rvm dep.rin >/dev/null || fail test

# corruption must be detected
cp p.bbr bad.bbr; printf '\xff' | dd of=bad.bbr bs=1 seek=40 conv=notrunc 2>/dev/null
if "$B" unpack bad.bbr -o bad.out 2>/dev/null; then fail corruption-undetected; fi

# sweep: bytecode only by default, sources untouched
mkdir proj; cp prog.rbc img.rvm dep.rin main.rin proj/
"$B" sweep proj >/dev/null
cmp proj/dep.rin dep.orig || fail sweep-touched-source
[ "$(head -c4 proj/prog.rbc)" = BBR1 ] || fail sweep-missed-rbc
[ "$(stat -c%s proj/prog.rbc)" -lt "$(stat -c%s prog.orig)" ] || fail sweep-not-smaller

# exec: أداة وهمية تقرأ المدخل المضغوط (وتستورد جاره) وتكتب مخرجاً بالبايتكود
cat > fakec.sh <<'SH'
#!/bin/sh
# usage: fakec.sh in.rbc dep.rin -o out.rbc
head -c4 "$1" | grep -q RBC1 || { echo "input not expanded"; exit 3; }
[ -f "$(dirname "$1")/dep.rin" ] || { echo "sibling missing"; exit 4; }
head -c4 "$(dirname "$1")/dep.rin" | grep -q 'fn d' || { echo "sibling not expanded"; exit 5; }
cp "$1" "$4"
SH
chmod +x fakec.sh
cp dep.orig proj/dep.rin; "$B" pack proj/dep.rin -o proj/dep.rin.tmp >/dev/null && mv proj/dep.rin.tmp proj/dep.rin
"$B" exec ./fakec.sh proj/prog.rbc proj/dep.rin -o out.rbc 2>/dev/null || fail exec
[ "$(head -c4 out.rbc)" = BBR1 ] || fail exec-output-not-compressed
"$B" cat out.rbc | cmp - prog.orig || fail exec-output-differs
ls /tmp | grep -q '^rinbbr\.' && fail temp-leak || true
# رمز الخروج يُمرَّر
"$B" exec sh -c 'exit 7' || [ $? = 7 ] || fail exit-code

# shim
mkdir shims bindir; cp fakec.sh bindir/fakec
"$B" shim fakec -d shims >/dev/null 2>&1 && fail shim-should-not-find-tool || true
PATH="$T/bindir:$PATH" "$B" shim fakec -d shims >/dev/null || fail shim
grep -q 'rinBBR shim' shims/fakec || fail shim-marker
rm -f out2.rbc; cp proj/prog.rbc proj/prog.rbc.bbr
PATH="$T/shims:$T/bindir:$PATH" fakec proj/prog.rbc.bbr proj/dep.rin -o out2.rbc || fail shim-run
[ "$(head -c4 out2.rbc)" = BBR1 ] || fail shim-output
"$B" unsweep proj >/dev/null; cmp proj/prog.rbc prog.orig || fail unsweep
cmp proj/dep.rin dep.orig || fail unsweep-dep

# ---- التشغيل التدريجي المريح ----
mkdir g; for i in 1 2 3 4 5 6; do python3 -c "
import sys;d=open('$T/prog.orig','rb').read();sys.stdout.buffer.write(d+bytes([$i])*0)" > g/p$i.rbc; done
# idle: ملفات حديثة لا تُلمَس
"$B" sweep g --gentle --idle 1h --quiet >/dev/null
[ "$(head -c4 g/p1.rbc)" = RBC1 ] || fail idle-touched-fresh-file
touch -d '3 hours ago' g/p*.rbc
# budget + duty: يتوقف مبكراً ثم يكمل عند إعادة التشغيل (idempotent)
out="$("$B" sweep g --gentle --duty 5 --budget 1s --idle 1h --ignore-battery --quiet)"
n1=$(grep -l '^BBR1' g/*.rbc 2>/dev/null | wc -l)
"$B" sweep g --gentle --idle 1h --ignore-battery --quiet >/dev/null
n2=$(grep -l '^BBR1' g/*.rbc 2>/dev/null | wc -l)
[ "$n2" = 6 ] || fail "gentle-resume ($n1 then $n2)"
for i in 1 2 3 4 5 6; do "$B" cat g/p$i.rbc | cmp - prog.orig || fail gentle-content; done
# auto --once
mkdir a; cp prog.orig a/x.rbc; touch -d '3 hours ago' a/x.rbc
"$B" auto a --once --idle 1h >/dev/null; [ "$(head -c4 a/x.rbc)" = BBR1 ] || fail auto-once
# lazy exec: يُفكّ المدخل وما يستورده (حتى في مجلد فرعي) فقط
mkdir -p lz/lib; printf '@import "lib/util.rin"\nprint(u())\n%.0s' 1 > lz/main.rin
cat > lz/main.rin <<'R'
@import "lib/util.rin"
print(u())
R
printf 'fn u(){return 1}\n' > lz/lib/util.rin; cp prog.orig lz/unused.rbc
"$B" pack lz/main.rin -o lz/main.tmp --force >/dev/null && mv lz/main.tmp lz/main.rin
"$B" pack lz/lib/util.rin -o lz/lib/util.tmp --force >/dev/null && mv lz/lib/util.tmp lz/lib/util.rin
"$B" pack lz/unused.rbc -o lz/unused.tmp >/dev/null && mv lz/unused.tmp lz/unused.rbc
cat > chk.sh <<'S'
#!/bin/sh
d=$(dirname "$1")
head -c3 "$1" | grep -q '@im' || { echo "main not expanded"; exit 3; }
head -c4 "$d/lib/util.rin" | grep -q 'fn u' || { echo "import not expanded"; exit 4; }
[ "$MODE" = lazy ] && { head -c4 "$d/unused.rbc" | grep -q BBR1 || { echo "lazy expanded too much"; exit 5; }; }
[ "$MODE" = full ] && { head -c4 "$d/unused.rbc" | grep -q RBC1 || { echo "full did not expand all"; exit 6; }; }
exit 0
S
chmod +x chk.sh
MODE=lazy "$B" exec --lazy ./chk.sh lz/main.rin || fail exec-lazy
MODE=full "$B" exec --full ./chk.sh lz/main.rin || fail exec-full-subdir
[ "$(head -c4 lz/main.rin)" = BBR1 ] || fail exec-modified-original
echo "ALL OK"
