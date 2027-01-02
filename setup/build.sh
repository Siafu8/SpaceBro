#!/bin/bash
# bash setup/build.sh <product> <folder with the app> <setup.exe> [icon.ico]
# product is a file next to this one, for example spacebro
cd "$(dirname "$0")"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
P="$1"; B="../.build/setup-$P$TAG"; mkdir -p "$B"; ICON="${4:-../icon.ico}"; cp "$ICON" "$B/icon.ico"; [ -f "$P.cpp" ] || { echo "no such product: $P"; exit 1; }
NAME="$(sed -n 's/^    "\([A-Za-z]*\)", .*/\1/p' "$P.cpp" | head -1)"; V="${VERSION:-$(sed -n 's/.*_VERSION "\(.*\)"/\1/p' ../version.h)}"; N="$(echo "$V.0.0.0" | cut -d. -f1-4)"
sed "s/@NAME@/$NAME/g; s/@NUMBER@/$N/g" setup.manifest > "$B/app.manifest"; sed "s/@NAME@/$NAME/g; s/@NUMBER@/${N//./,}/g; s/@VERSION@/$V/g" setup.rc > "$B/setup.rc"; (cd "$B" && windres setup.rc -o icon.o) || exit 1
F="-std=c++20 -Os -municode -DSETUP -Wall -Wextra -Wno-unused-function -fno-exceptions -fno-rtti -ffunction-sections -fstack-protector-strong"; pids=()
for s in setup.cpp setup.win.cpp "${SHELL_CPP:-../win32.cpp}" "$P.cpp"; do g++ $F $DEFINE -c "$s" -o "$B/$(n="$(basename "${s%.cpp}")"; [ "$s" = "$SHELL_CPP" ] && n=win32; echo "$n").o" & pids+=($!); done
[ ../.build/pack.exe -nt pack.cpp ] && [ ../.build/pack.exe -nt payload.h ] || { g++ -std=c++20 -O2 -Wall -Wextra -municode -static pack.cpp -o ../.build/pack.exe -lcabinet & pids+=($!); }
for p in "${pids[@]}"; do wait "$p" || fail=1; done; [ -n "$fail" ] && exit 1
g++ -static -mwindows -municode -s -Wl,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va "$B"/{icon,setup,setup.win,win32,"$P"}.o -o "$B/stub.exe" -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 -lcabinet -lrstrtmgr || exit 1
mkdir -p "$(dirname "$3")"; ../.build/pack.exe "$B/stub.exe" "$2" "$3" && echo "$3 $(stat -c %s "$3") bytes, the window itself $(stat -c %s "$B/stub.exe")"
