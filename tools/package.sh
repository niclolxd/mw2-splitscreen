#!/bin/sh
# package.sh VERSION: builds the mod and makes build/release/mw2-splitscreen-VERSION.zip (to copy by hand) and
# mw2-splitscreen-setup-VERSION.exe (the same as one setup program). Stops when test commands or private paths are inside.
set -e
VER=${1:?usage: package.sh VERSION}
cd "$(dirname "$0")/.."
sh build.sh
R=build/release/mw2-splitscreen-$VER
mkdir -p "$R"
rm -f "$R.zip"
cp build/mw2ss.exe build/mw2ss.dll "$R/"
cp packaging/README.txt "$R/README.txt"
(cd "$R" && /c/Windows/System32/tar.exe -a -c -f "../mw2-splitscreen-$VER.zip" mw2ss.exe mw2ss.dll README.txt)
BIN=${LLVM_MINGW:-$(ls -d /c/Tools/llvm-mingw-* | head -1)}/bin
S=build/setup
mkdir -p "$S"
cp "$R/mw2ss.exe" "$R/mw2ss.dll" "$R/README.txt" packaging/setup/setup.manifest packaging/setup/setup.rc "$S/"
(cd "$S" && "$BIN/x86_64-w64-mingw32-windres.exe" setup.rc -o setup.o)
"$BIN/x86_64-w64-mingw32-clang++" -std=c++20 -O2 -Wall -static -s -mwindows -municode "-DSETUP_VERSION=L\"$VER\"" \
  -o "build/release/mw2-splitscreen-setup-$VER.exe" src/setup.cpp "$S/setup.o" -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32
for f in "$R/mw2ss.dll" "$R/mw2ss.exe" "build/release/mw2-splitscreen-setup-$VER.exe"; do
  if tr -d '\000' < "$f" | grep -aqE 'mw2ss_cmd|!pad |!start |[Uu]sers[/\\]'; then echo "NOT FOR RELEASE: $f"; exit 1; fi
done
echo "checked: no test commands, no private paths"
ls -la build/release/

# The same for Linux: one script with the files at its end.
L=build/release/mw2-splitscreen-linux-installer-$VER.sh
tar -C "$R" --sort=name --mtime='2026-01-01 00:00' --owner=0 --group=0 --numeric-owner -cf - mw2ss.exe mw2ss.dll README.txt | gzip -n9 > build/release/linux.tar.gz
sed -e "s/^VERSION=.*/VERSION=$VER/" -e "s/^SUM=\@SUM\@/SUM=$(sha256sum build/release/linux.tar.gz | cut -d' ' -f1)/" packaging/linux-installer.sh > "$L"
base64 -w 120 build/release/linux.tar.gz >> "$L"
rm build/release/linux.tar.gz
bash -n "$L"
