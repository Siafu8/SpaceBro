#!/bin/bash
# bash test/run.sh                     все проверки: логика, случайные деревья, диск во временной папке, окно под случайными кликами
# bash test/run.sh speed C:\\Windows   скорость обхода, ничего не меняет
cd "$(dirname "$0")/.."
export PATH="${MINGW:-/c/Program Files/JetBrains/CLion 2024.3.5/bin/mingw/bin}:$PATH"
T="$(cygpath -m "${TMPDIR:-/c/Temp}")/siafu-space-test-$$"; mkdir -p "$T/files" "$T/many" "$T/data"; export SIAFU_SPACE_DATA="$(cygpath -w "$T/data")"
LOGIC="space.tree.cpp space.map.cpp space.list.cpp"; LIBS="-lole32 -lshell32 -luuid -ladvapi32 -lgdi32 -lshlwapi"
STRICT="-D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error"  # выход за край массива и переполнение роняют проверку
g++ -std=c++20 -O2 -static -municode -Wall -Wextra -Wno-unused-function test/space.test.cpp $LOGIC space.win.cpp space.demo.cpp -o "$T/base.exe" $LIBS & a=$!
if [ "$1" = speed ]; then wait $a && "$T/base.exe" s "$2"; code=$?; rm -rf "$T"; exit $code; fi
g++ -std=c++20 -O2 -static -municode $STRICT test/many.test.cpp $LOGIC space.win.cpp space.demo.cpp -o "$T/many.exe" $LIBS & b=$!
g++ -std=c++20 -O2 -static -DWEB $STRICT test/ui.test.cpp space.cpp $LOGIC space.demo.cpp -o "$T/ui.exe" & c=$!  # здесь нет кода, который умеет трогать диск
code=0; for p in $a $b $c; do wait $p || code=1; done; [ $code = 0 ] || { rm -rf "$T"; exit 1; }
part=0; jobs=(); for range in "0 40" "40 75" "75 110"; do "$T/ui.exe" $range > "$T/ui$((part++)).txt" & jobs+=($!); done
"$T/base.exe" t "$(cygpath -w "$T/files")" || code=1
"$T/many.exe" "$(cygpath -w "$T/many")" | tee "$T/many.txt"; [ ${PIPESTATUS[0]} = 0 ] || code=1
for p in "${jobs[@]}"; do wait $p || code=1; done; cat "$T"/ui?.txt | grep -v '^проверок'
grep -h '^проверок' "$T"/ui?.txt "$T/many.txt" | awk '{n += $2; bad += $4} END {printf "случайных и табличных проверок: %d, ошибок %d\n", n, bad}'
rm -rf "$T"; pwsh -NoProfile -File test/clean.ps1; exit $code
