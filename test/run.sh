#!/bin/bash
# bash test/run.sh                     все проверки: настоящий диск, случайные деревья, окно под случайными кликами
# bash test/run.sh disk twins table    только эти части диска, имена частей в конце space.test.cpp
# bash test/run.sh many | ui           только деревья или только окно
# bash test/run.sh exe                 готовый файл: библиотеки, личное внутри, плохие настройки
# bash test/run.sh speed C:\\Windows   скорость обхода, только читает
# Пишут и удаляют проверки лишь внутри C:\Temp\siafu-space-test-<номер>, за этим следит test/base.h.
cd "$(dirname "$0")/.."
[ -n "$MINGW" ] && export PATH="$MINGW:$PATH"
for d in "$HOME/w64devkit/bin" /c/w64devkit/bin /c/mingw64/bin /c/msys64/mingw64/bin; do command -v g++ > /dev/null || { [ -x "$d/g++.exe" ] && export PATH="$PATH:$d"; }; done
what="${1:-all}"; O=.build/test; mkdir -p $O; T="C:/Temp/siafu-space-test-$$"; LIBS="-lole32 -lshell32 -luuid -ladvapi32 -lgdi32 -lshlwapi"
STRICT="-g1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error"  # выход за край массива и переполнение роняют проверку
newest="$(ls -t *.h space.cpp test/*.h test/run.sh | head -1)"  # space.cpp входит в ui.test.cpp целиком
need() { [ ! -f "$2" ] || [ "$1" -nt "$2" ] || [ "$newest" -nt "$2" ]; }
compile() { need "$1" "$2" || return 0; local src=$1 out=$2; shift 2; g++ -std=c++20 -O2 -municode -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation "$@" -c "$src" -o "$out" || { rm -f "$out"; return 1; }; }
PARTS="tree advice map list words demo win copies remove table"; jobs=()
if [ $what != ui ]; then for p in $PARTS; do jobs+=("space.$p.cpp $O/$p.o $STRICT"); done; fi
case $what in all|disk) jobs+=("test/space.test.cpp $O/disk.o $STRICT");; esac
case $what in all|many) jobs+=("test/many.test.cpp $O/many.o $STRICT");; esac
case $what in all|exe) jobs+=("test/exe.cpp $O/exe.o"); OUT=$O/ready bash build.sh > /dev/null || exit 1;; esac
case $what in speed) jobs+=("test/speed.cpp $O/speed.o");; esac
case $what in all|ui) for p in tree advice map list words demo; do jobs+=("space.$p.cpp $O/demo-$p.o -DDEMO $STRICT"); done; jobs+=("test/ui.test.cpp $O/ui.o -DDEMO $STRICT");; esac
bad=; for ((i = 0; i < ${#jobs[@]}; i += 6)); do pids=(); for j in "${jobs[@]:i:6}"; do compile $j & pids+=($!); done; for p in "${pids[@]}"; do wait "$p" || bad=1; done; done; [ -z "$bad" ] || exit 1
objects() { for p in $PARTS; do echo "$O/$p.o"; done; }
pids=()
case $what in all|disk) g++ -static -municode $O/disk.o $(objects) -o $O/disk.exe $LIBS & pids+=($!);; esac
case $what in all|many) g++ -static -municode $O/many.o $(objects) -o $O/many.exe $LIBS & pids+=($!);; esac
case $what in all|exe) g++ -static -municode $O/exe.o $(objects) -o $O/exe.exe $LIBS & pids+=($!); g++ -shared -static -s test/fake.cpp -o $O/fake.dll & pids+=($!);; esac
case $what in speed) g++ -static -municode $O/speed.o $(objects) -o $O/speed.exe $LIBS & pids+=($!);; esac
case $what in all|ui) g++ -static -municode $O/ui.o $(for p in tree advice map list words demo; do echo $O/demo-$p.o; done) -o $O/ui.exe & pids+=($!);; esac
for p in "${pids[@]}"; do wait "$p" || exit 1; done
if [ $what = speed ]; then $O/speed.exe "$2"; exit $?; fi
mkdir -p "$T"; W="$(cygpath -w "$T")"; code=0; runs=()
start() { local name=$1; shift; "$@" > "$T/$name.txt" 2>&1 & runs+=("$!:$name"); }
if [ $what = disk ]; then shift; start disk $O/disk.exe "$W\\disk" "$@"; fi
if [ $what = all ]; then start disk-1 $O/disk.exe "$W\\a" machine walking memory removing; start disk-2 $O/disk.exe "$W\\b" interrupting twins starting table rights; start disk-3 $O/disk.exe "$W\\c" watching; start disk-4 $O/disk.exe "$W\\d" changing; fi
finish() { for r in "${runs[@]}"; do wait "${r%%:*}" || { code=1; echo "не прошло: ${r#*:}"; }; done; runs=(); }
case $what in all|exe) finish; start exe $O/exe.exe "$W\\exe" $O/ready/SpaceBro.exe $O/fake.dll;; esac
case $what in all) finish;; esac  # окно и деревья нагружают процессор, поэтому после диска
case $what in all|many) for i in 0 1 2; do start many-$i $O/many.exe $i 3; done;; esac
[ $what = ui ] && N=6 || N=3  # окно отдельно: работает в шесть рук, вместе с деревьями в три, чтобы не перегружать компьютер
case $what in all|ui) for ((i = 0; i < N; i++)); do start ui-$i $O/ui.exe $i $N; done;; esac
finish; cat "$T"/*.txt | grep -v '^проверок'
grep -h '^проверок' "$T"/*.txt | awk '{n += $2; bad += $4} END {printf "ВСЕГО проверок %d, ошибок %d\n", n, bad}'
case "$T" in C:/Temp/siafu-space-test-[0-9]*) rm -rf "$T";; esac
case $what in all|disk) pwsh -NoProfile -File test/clean.ps1;; esac
exit $code
