#!/bin/sh
# Builds mw2ss.dll (the mod) and mw2ss.exe (the launcher) with llvm-mingw (https://github.com/mstorsjo/llvm-mingw).
# LLVM_MINGW can point at the toolchain folder; default C:/Tools/llvm-mingw-*.
# "sh build.sh test": with the test commands (mw2ss_cmd.txt) and the shot log, in build/test only; never packaged.
set -e
cd "$(dirname "$0")"
BIN=${LLVM_MINGW:-$(ls -d /c/Tools/llvm-mingw-* | head -1)}/bin
FLAGS="-std=c++20 -O2 -Wall -static -s"
OUT=build
[ "$1" = test ] && OUT=build/test && FLAGS="$FLAGS -DMW2SS_TEST"
mkdir -p "$OUT"
"$BIN/x86_64-w64-mingw32-clang++" $FLAGS -shared -o "$OUT/mw2ss.dll" src/mw2ss.cpp -lhid -lsetupapi -lole32 -luuid -lwindowscodecs
"$BIN/x86_64-w64-mingw32-clang++" $FLAGS -mwindows -municode -o "$OUT/mw2ss.exe" src/launcher.cpp -lshell32
ls -la "$OUT/"
