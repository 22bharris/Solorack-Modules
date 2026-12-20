#!/bin/sh
# Builds the engine + facade with gcc and runs test/test_core.cpp  (run from the package root)
set -e
E=engine; O=${TMPDIR:-/tmp}/tt_core_build; mkdir -p $O; rm -f $O/*.o
SRC="$(ls $E/src/*.c $E/src/ops/*.c) $E/libavr32/src/random.c $E/libavr32/src/music.c $(ls $E/libavr32/src/euclidean/*.c) source/tt_core.c"
for f in $SRC; do gcc -std=c11 -O1 -w -include source/tt_compat.h -Isource -I$E/src -I$E/libavr32/src -I$E/libavr32/src/euclidean -c $f -o $O/$(echo $f | tr / _).o; done
g++ -std=c++17 -Wall -Isource -o $O/test_core test/test_core.cpp $O/*.o -lm
$O/test_core
g++ -std=c++17 -Wall -Isource -o $O/test_ui test/test_ui.cpp source/tt_ui.cpp $(ls $O/*.o) -lm
$O/test_ui
g++ -std=c++17 -Wall -Isource -o $O/test_scenes test/test_scenes.cpp source/tt_scenes.cpp source/tt_ui.cpp $(ls $O/*.o) -lm
$O/test_scenes
g++ -std=c++17 -Wall -Wno-write-strings -Itest/stub_sdk -Isource -o $O/test_module test/test_module.cpp source/Teletype.cpp source/tt_ui.cpp source/tt_scenes.cpp $(ls $O/*.o) -lm
$O/test_module
