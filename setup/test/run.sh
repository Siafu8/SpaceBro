#!/bin/bash
# bash setup/test/run.sh     проверки установщика. Пишут только в C:\Temp\siafu-setup-test-<номер> и в раздел HKCU\Software\SiafuSetupProbe
# Установщик другой программы: PRODUCT_CPP=её.cpp ICON=значок.ico VERSION=1.0 bash …/setup/test/run.sh
P="$(realpath "${PRODUCT_CPP:-$(dirname "$0")/../spacebro.cpp}")"; ICON="$(realpath "${ICON:-$(dirname "$0")/../../icon.ico}")"; NAME="$(sed -n 's/^    "\([A-Za-z]*\)", .*/\1/p' "$P" | head -1)"; OLD="$(sed -n 's/^    art, "\([^"]*\)", "\([^"]*\)",$/\1|\2/p' "$P")"
cd "$(dirname "$0")/../.."
[ -n "$MINGW" ] && export PATH="$MINGW:$PATH"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
O=.build/setup-test; mkdir -p $O; T="C:/Temp/siafu-setup-test-$$"; mkdir -p "$T"; W="$(cygpath -w "$T")"; R="$(cygpath -w "$PWD/$O")"; pids=()
[ $O/app.exe -nt setup/test/app.cpp ] || { g++ -Os -s -static -mwindows -municode setup/test/app.cpp -o $O/app.exe & pids+=($!); }
[ $O/pack.exe -nt setup/pack.cpp ] && [ $O/pack.exe -nt setup/payload.h ] || { g++ -std=c++20 -O2 -municode -static setup/pack.cpp -o $O/pack.exe -lcabinet & pids+=($!); }
[ $O/setup.exe -nt setup/setup.win.cpp ] && [ $O/setup.exe -nt setup/test/setup.test.cpp ] && [ $O/setup.exe -nt setup/setup.h ] || { g++ -std=c++20 -O1 -municode -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -g1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error -static setup/test/setup.test.cpp -o $O/setup.exe -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 & pids+=($!); }
for p in "${pids[@]}"; do wait "$p" || exit 1; done; pids=()
# Что ставим: саму программу, если она собрана, иначе пустышку с её именем и папками внутри.
A=.build/app-test; [ -n "$1" ] || { rm -rf $A; mkdir -p $A; if [ -f "exe/$NAME.exe" ]; then cp "exe/$NAME.exe" $A/; else cp $O/app.exe "$A/$NAME.exe"; mkdir -p "$A/resources/глубже"; head -c 3000000 $O/pack.exe > $A/resources/app.asar; echo ї > "$A/resources/глубже/ї.txt"; fi; DEFINE=-DPROBE TAG=-probe bash setup/build.sh "$P" $A "$O/$NAME-Setup.exe" "$ICON" > "$T/build.txt" 2>&1 & pids+=($!); }
F="-std=c++20 -O1 -municode -DPROBE -DSETUP -DPRODUCT_VERSION=\"9.9\" -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -g1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error"
window() { cp "$ICON" $O/icon.ico; echo '1 ICON "icon.ico"' > $O/icon.rc; (cd $O && windres icon.rc -o icon.o) || return 1; rm -f $O/w-*.o; local p=(); for s in setup/test/window.test.cpp setup/setup.win.cpp "$P"; do g++ $F -Isetup -c "$s" -o "$O/w-$(basename "$s" .cpp).o" & p+=($!); done; for s in "${p[@]}"; do wait $s || return 1; done; g++ -static -municode $O/w-*.o $O/icon.o -o $O/window.exe -lole32 -lshell32 -luuid -ladvapi32 -lgdi32; }
[ -n "$1" ] || { newest="$(ls -t setup/*.cpp setup/*.h "$P" setup/test/window.test.cpp | head -1)"; [ $O/window.exe -nt "$newest" ] || { window & pids+=($!); }; }
for p in "${pids[@]}"; do wait "$p" || { cat "$T/build.txt" 2> /dev/null; exit 1; }; done
code=0; runs=(); parts="${*:-install damage links open older moving lines}"
for p in $parts; do "$O/setup.exe" "$W\\$p" "$R\\pack.exe" "$R\\app.exe" $p > "$T/$p.txt" 2>&1 & runs+=("$!:$p"); done
# Настоящий установщик целиком: тихая установка, тихое удаление, и за собой ничего не оставил.
whole() {
    local n=0 bad=0; good() { n=$((n + 1)); [ "$1" = "$2" ] || { bad=$((bad + 1)); echo "  НЕ ПРОШЛО [готовый установщик] $3: $1 вместо $2"; }; }
    export SIAFU_SETUP_PROBE="$W\\whole" MSYS_NO_PATHCONV=1; mkdir -p "$T/whole" "$T/temp"; export TEMP="$W\\temp" TMP="$W\\temp"; local at="$T/whole/Где угодно/$NAME" setup="$O/$NAME-Setup.exe"
    if [ -n "$OLD" ]; then  # раньше стояла версия от прежнего установщика: её место в реестре и её программа удаления
        local was="$T/whole/прежняя" key="HKCU\\Software\\SiafuSetupProbe\\$(echo "$W\\whole" | tr '\\:' '--')\\me\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\${OLD%%|*}"; mkdir -p "$was/res"; cp $O/app.exe "$was/$NAME.exe"; cp $O/app.exe "$was/${OLD#*|}"; echo старый > "$was/res/old.dat"
        reg add "$key" /v UninstallString /d "\"$W\\whole\\прежняя\\${OLD#*|}\" /currentuser" /f > /dev/null; reg add "$key" /v DisplayVersion /d 1.1.7 /f > /dev/null; export SIAFU_OLD_KEY="${key#HKCU\\}"
    fi
    $setup /S "/D=$W\\whole\\Где угодно\\$NAME"; good $? 0 "код установки"; [ -z "$OLD" ] || { [ -d "$was" ]; good $? 1 "прежняя версия ушла"; reg query "$key" > /dev/null 2>&1; good $? 1 "и запись о ней тоже"; }
    good "$(ls "$at" | LC_ALL=C sort | tr '\n' ' ')" "$({ ls $A; echo Uninstall.exe; echo setup.list; } | LC_ALL=C sort | tr '\n' ' ')" "файлы"; good "$(cd $A && find . -type f -exec cmp "{}" "$at/{}" \; 2>&1)" "" "содержимое то же"
    $setup /S; good $? 0 "обновление поверх"; good "$(find "$T/whole" -name "$NAME.exe" | wc -l)" 1 "копия одна"
    "$at/Uninstall.exe" /S; good $? 0 "код удаления"; for i in $(seq 100); do [ -d "$at" ] || break; sleep .1; done; [ -d "$at" ]; good $? 1 "папка ушла"; sleep .5; good "$(ls "$T/temp" | wc -l)" 1 "одна временная копия"; good "$(ls "$T/whole/desktop" "$T/whole/start" 2> /dev/null | grep -c lnk)" 0 "ярлыки ушли"
    $setup /S --all --remove "C:\\нет такой"; good $? 2 "нечего удалять"; good "$(ls "$T/temp")" "" "следующий запуск убрал копию"
    good "$(objdump -p ".build/setup-$(basename "$P" .cpp)-probe/stub.exe" | grep -ci "DLL Name: \(cabinet\|rstrtmgr\|d2d1\|dwrite\|dwmapi\|version\|uxtheme\)")" 0 "чужая библиотека рядом не подхватится"; good "$(strings -el $setup | grep -ci "$USERNAME\|w64devkit")$(strings $setup | grep -ci "$USERNAME\|w64devkit")" 00 "личного внутри нет"
    echo "проверок $n, ошибок $bad"; [ $bad = 0 ]
}
[ -n "$1" ] || { "$O/window.exe" "$W\\window" "$R\\$NAME-Setup.exe" x > "$T/window.txt" 2>&1 & runs+=("$!:window"); whole > "$T/whole.txt" 2>&1 & runs+=("$!:whole"); }
for r in "${runs[@]}"; do wait "${r%%:*}" || { code=1; echo "не прошло: ${r#*:}"; }; done
cat "$T"/*.txt | grep -v "^проверок\|^\.\./\|files, "; grep -h "^проверок" "$T"/*.txt | tr -d , | awk '{n += $2; bad += $4} END {printf "ВСЕГО проверок %d, ошибок %d\n", n, bad}'
case "$T" in C:/Temp/siafu-setup-test-[0-9]*) rm -rf "$T";; esac
reg delete 'HKCU\Software\SiafuSetupProbe' //f > /dev/null 2>&1
exit $code
