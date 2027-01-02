#!/bin/bash
# bash setup/build.sh <product.cpp> <folder with the app> <setup.exe> [icon.ico]
# for example, from the root of the repository: bash setup/build.sh setup/spacebro.cpp exe SpaceBro-Setup.exe
[ $# -ge 3 ] || { sed -n 2,3p "$0"; exit 2; }
SRC="$(realpath "$1")"; APP="$(realpath "$2")"; RESULT="$(realpath -m "$3")"; cd "$(dirname "$0")"; ICON="${4:+$(cd "$OLDPWD" && realpath "$4")}"; ICON="${ICON:-$(realpath ../icon.ico)}"
[ -n "$MINGW" ] && export PATH="$MINGW:$PATH"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
P="$(basename "$SRC" .cpp)"; B="../.build/setup-$P$TAG"; mkdir -p "$B" "$(dirname "$RESULT")"; cp "$ICON" "$B/icon.ico" || exit 1
NAME="$(sed -n 's/^    "\([A-Za-z]*\)", .*/\1/p' "$SRC" | head -1)"; V="${VERSION:-$(sed -n 's/.*_VERSION "\(.*\)"/\1/p' ../version.h)}"; N="$(echo "$V.0.0.0" | cut -d. -f1-4)"
sed "s/@NAME@/$NAME/g; s/@NUMBER@/$N/g" setup.manifest > "$B/app.manifest"; sed "s/@NAME@/$NAME/g; s/@NUMBER@/${N//./,}/g; s/@VERSION@/$V/g" setup.rc > "$B/setup.rc"; (cd "$B" && windres setup.rc -o icon.o) || exit 1
F="-std=c++20 -Os -municode -DSETUP -DPRODUCT_VERSION=\"$V\" -I. -Wall -Wextra -Wno-unused-function -fno-exceptions -fno-rtti -ffunction-sections -fstack-protector-strong"; pids=()
g++ $F $DEFINE -c setup.cpp -o "$B/setup.o" & pids+=($!); g++ $F $DEFINE -c setup.win.cpp -o "$B/setup.win.o" & pids+=($!); g++ $F $DEFINE -c "${SHELL_CPP:-../win32.cpp}" -o "$B/win32.o" & pids+=($!); g++ $F $DEFINE -c "$SRC" -o "$B/product.o" & pids+=($!)
[ ../.build/pack.exe -nt pack.cpp ] && [ ../.build/pack.exe -nt payload.h ] || { g++ -std=c++20 -O2 -Wall -Wextra -municode -static pack.cpp -o ../.build/pack.exe -lcabinet & pids+=($!); }
for p in "${pids[@]}"; do wait "$p" || fail=1; done; [ -n "$fail" ] && exit 1
g++ -static -mwindows -municode -s -Wl,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va "$B"/{icon,setup,setup.win,win32,product}.o -o "$B/stub.exe" -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 || exit 1
../.build/pack.exe "$B/stub.exe" "$APP" "$RESULT" && echo "$(basename "$RESULT") $(stat -c %s "$RESULT") bytes, the window itself $(stat -c %s "$B/stub.exe")"
