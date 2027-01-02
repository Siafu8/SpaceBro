#!/bin/bash
# bash setup/test/run.sh     проверки установщика. Пишут только в C:\Temp\siafu-setup-test-<номер> и в раздел HKCU\Software\SiafuSetupProbe
cd "$(dirname "$0")/../.."
[ -n "$MINGW" ] && export PATH="$MINGW:$PATH"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
O=.build/setup-test; mkdir -p $O; T="C:/Temp/siafu-setup-test-$$"; mkdir -p "$T"; W="$(cygpath -w "$T")"; R="$(cygpath -w "$PWD/$O")"; pids=()
[ $O/app.exe -nt setup/test/app.cpp ] || { g++ -Os -s -static -mwindows -municode setup/test/app.cpp -o $O/app.exe & pids+=($!); }
[ $O/pack.exe -nt setup/pack.cpp ] && [ $O/pack.exe -nt setup/payload.h ] || { g++ -std=c++20 -O2 -municode -static setup/pack.cpp -o $O/pack.exe -lcabinet & pids+=($!); }
[ $O/setup.exe -nt setup/setup.win.cpp ] && [ $O/setup.exe -nt setup/test/setup.test.cpp ] && [ $O/setup.exe -nt setup/setup.h ] || { g++ -std=c++20 -O1 -municode -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -g1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error -static setup/test/setup.test.cpp -o $O/setup.exe -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 & pids+=($!); }
[ -n "$1" ] || { [ -f exe/SpaceBro.exe ] && { rm -rf .build/app-test; mkdir -p .build/app-test; cp exe/SpaceBro.exe .build/app-test/; DEFINE=-DPROBE TAG=-probe bash setup/build.sh setup/spacebro.cpp .build/app-test $O/SpaceBro-Setup.exe > "$T/build.txt" 2>&1 & pids+=($!); }; }
F="-std=c++20 -O1 -municode -DPROBE -DSETUP -DPRODUCT_VERSION=\"9.9\" -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -g1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error"
window() { windres icon.rc -o $O/icon.o || return 1; local p=(); for s in setup/test/window.test.cpp setup/setup.win.cpp setup/spacebro.cpp; do g++ $F -c $s -o "$O/w-$(basename $s .cpp).o" & p+=($!); done; for s in "${p[@]}"; do wait $s || return 1; done; g++ -static -municode $O/w-*.o $O/icon.o -o $O/window.exe -lole32 -lshell32 -luuid -ladvapi32 -lgdi32; }
[ -n "$1" ] || { newest="$(ls -t setup/*.cpp setup/*.h setup/test/window.test.cpp | head -1)"; [ $O/window.exe -nt "$newest" ] || { window & pids+=($!); }; }
for p in "${pids[@]}"; do wait "$p" || { cat "$T/build.txt" 2> /dev/null; exit 1; }; done
code=0; runs=(); parts="${*:-install damage links open older lines}"
for p in $parts; do "$O/setup.exe" "$W\\$p" "$R\\pack.exe" "$R\\app.exe" $p > "$T/$p.txt" 2>&1 & runs+=("$!:$p"); done
# Настоящий установщик целиком: тихая установка, тихое удаление, и за собой ничего не оставил.
whole() {
    local n=0 bad=0; good() { n=$((n + 1)); [ "$1" = "$2" ] || { bad=$((bad + 1)); echo "  НЕ ПРОШЛО [готовый установщик] $3: $1 вместо $2"; }; }
    export SIAFU_SETUP_PROBE="$W\\whole" MSYS_NO_PATHCONV=1; mkdir -p "$T/whole" "$T/temp"; export TEMP="$W\\temp" TMP="$W\\temp"; local at="$T/whole/Где угодно/SpaceBro"
    $O/SpaceBro-Setup.exe /S "/D=$W\\whole\\Где угодно\\SpaceBro"; good $? 0 "код установки"; good "$(ls "$at" | LC_ALL=C sort | tr '\n' ' ')" "SpaceBro.exe Uninstall.exe setup.list " "файлы"; cmp -s "$at/SpaceBro.exe" exe/SpaceBro.exe; good $? 0 "программа та же"
    "$at/Uninstall.exe" /S; good $? 0 "код удаления"; for i in $(seq 100); do [ -d "$at" ] || break; sleep .1; done; [ -d "$at" ]; good $? 1 "папка ушла"; sleep .5; good "$(ls "$T/temp" | wc -l)" 1 "одна временная копия"; good "$(ls "$T/whole/desktop" "$T/whole/start" 2> /dev/null | grep -c lnk)" 0 "ярлыки ушли"
    $O/SpaceBro-Setup.exe /S --all --remove "C:\\нет такой"; good $? 2 "нечего удалять"; good "$(ls "$T/temp")" "" "следующий запуск убрал копию"
    good "$(objdump -p .build/setup-spacebro-probe/stub.exe | grep -ci "DLL Name: \(cabinet\|rstrtmgr\|d2d1\|dwrite\|dwmapi\|version\|uxtheme\)")" 0 "чужая библиотека рядом не подхватится"; good "$(strings -el $O/SpaceBro-Setup.exe | grep -ci "$USERNAME\|w64devkit")$(strings $O/SpaceBro-Setup.exe | grep -ci "$USERNAME\|w64devkit")" 00 "личного внутри нет"
    echo "проверок $n, ошибок $bad"; [ $bad = 0 ]
}
[ -n "$1" ] || { "$O/window.exe" "$W\\window" "$R\\SpaceBro-Setup.exe" x > "$T/window.txt" 2>&1 & runs+=("$!:window"); whole > "$T/whole.txt" 2>&1 & runs+=("$!:whole"); }
for r in "${runs[@]}"; do wait "${r%%:*}" || { code=1; echo "не прошло: ${r#*:}"; }; done
cat "$T"/*.txt | grep -v "^проверок\|^\.\./\|files, "; grep -h "^проверок" "$T"/*.txt | tr -d , | awk '{n += $2; bad += $4} END {printf "ВСЕГО проверок %d, ошибок %d\n", n, bad}'
case "$T" in C:/Temp/siafu-setup-test-[0-9]*) rm -rf "$T";; esac
reg delete 'HKCU\Software\SiafuSetupProbe' //f > /dev/null 2>&1
exit $code
