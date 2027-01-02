#!/bin/bash
# bash build.sh            builds exe/SpaceBro.exe
# Your own paths: MINGW=folder with g++.exe, OUT=folder for the exe
cd "$(dirname "$0")"
[ -n "$MINGW" ] && export PATH="$MINGW:$PATH"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
command -v g++ > /dev/null || { echo "g++ from MinGW-w64 is needed, for example w64devkit. Point to its folder: MINGW=/c/w64devkit/bin bash build.sh"; exit 1; }
OUT="${OUT:-exe}"; mkdir -p "$OUT" .build; windres icon.rc -o .build/icon.o || exit 1
FILES="space tree advice map list words demo win copies remove table"; fail=
newest="$(ls -t *.h build.sh | head -1)"  # a newer header rebuilds everything
build() { local o=".build/${1%.cpp}.o"; [ -f "$o" ] && [ "$o" -nt "$1" ] && [ "$o" -nt "$newest" ] && return 0; g++ -std=c++20 -Os -municode -Wall -Wextra -Wno-unused-function -fno-exceptions -fno-rtti -ffunction-sections -fstack-protector-strong -c "$1" -o "$o" || { rm -f "$o"; return 1; }; }
# Parts are compiled four at a time, so a full build takes seconds.
jobs=(); parts=(.build/icon.o); for f in $FILES; do [ "$f" = space ] && s=space.cpp || s="space.$f.cpp"; jobs+=("$s"); done; jobs+=(win32.cpp); for s in "${jobs[@]}"; do parts+=(".build/${s%.cpp}.o"); done
for ((i = 0; i < ${#jobs[@]}; i += 4)); do pids=(); for s in "${jobs[@]:i:4}"; do build "$s" & pids+=($!); done; for p in "${pids[@]}"; do wait "$p" || fail=1; done; done
[ -n "$fail" ] && exit 1
g++ -static -mwindows -municode -s -Wl,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va "${parts[@]}" -o "$OUT/SpaceBro.exe" -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 || exit 1
echo "$OUT/SpaceBro.exe $(stat -c %s "$OUT/SpaceBro.exe") bytes"
