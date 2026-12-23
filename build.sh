#!/bin/sh
# Builds mw2ss.dll (the mod) and mw2ss.exe (the launcher) with llvm-mingw (https://github.com/mstorsjo/llvm-mingw).
set -e
cd "$(dirname "$0")"
BIN=${LLVM_MINGW:-$(ls -d /c/Tools/llvm-mingw-* | head -1)}/bin
FLAGS="-std=c++20 -O2 -Wall -static -s"
mkdir -p build
"$BIN/x86_64-w64-mingw32-clang++" $FLAGS -shared -o build/mw2ss.dll src/mw2ss.cpp -lhid -lsetupapi
"$BIN/x86_64-w64-mingw32-clang++" $FLAGS -municode -o build/mw2ss.exe src/launcher.cpp
ls -la build/
