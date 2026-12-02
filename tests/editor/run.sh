#!/bin/sh
# يبني ويشغّل الاختبار الذاتي لأدوات المحرر على سطح المكتب (g++). من جذر المشروع: sh tests/editor/run.sh
set -e
C=app/src/main/cpp; S=rinsyn; O=$(mktemp -d)
for f in rin_lexer rin_parser; do g++ -std=c++23 -O0 -I$C -I$C/diagnostics -c $C/$f.cpp -o $O/$f.o & done
for f in diagnostic source_manager diagnostic_engine diagnostic_renderer; do g++ -std=c++23 -O0 -I$C -I$C/diagnostics -c $C/diagnostics/$f.cpp -o $O/$f.o & done
g++ -std=c++23 -O0 -I$C -I$C/diagnostics -I$C/editor -I$S/include -c $C/editor/rin_editor_engine.cpp -o $O/engine.o &
for f in rinsyn rinsyn_lexer rinsyn_semantic rinsyn_words; do g++ -std=c++17 -O0 -I$S/include -I$S/src -c $S/src/$f.cpp -o $O/syn_$f.o & done
g++ -std=c++23 -O0 -I$C -I$C/diagnostics -c tests/editor/editor_selftest.cpp -o $O/t.o &
g++ -std=c++23 -O0 -I$C -I$C/diagnostics -c tests/editor/intellisense_selftest.cpp -o $O/ti.o &
g++ -std=c++23 -O0 -I$C -I$C/diagnostics -c tests/editor/rinsyn_sync_selftest.cpp -o $O/ts.o &
wait
mkdir -p $O/a $O/b $O/c
for f in $O/*.o; do case $f in */t.o|*/ti.o|*/ts.o) ;; *) cp $f $O/a/; cp $f $O/b/; cp $f $O/c/;; esac; done
cp $O/t.o $O/a/; cp $O/ti.o $O/b/; cp $O/ts.o $O/c/
g++ $O/a/*.o -o $O/selftest && g++ $O/b/*.o -o $O/intelltest && g++ $O/c/*.o -o $O/synctest && $O/selftest tests/loops/*.rin && $O/intelltest tests/loops/*.rin examples/*.rin tests/print/*.rin && $O/synctest tests/loops/*.rin examples/*.rin
