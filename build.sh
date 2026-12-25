#!/bin/bash
# bash build.sh            SpaceBro.exe для Windows и space.wasm для сайта
# ONLY=web bash build.sh   только .wasm
# ONLY=exe bash build.sh   только .exe
# Свои пути: MINGW=папка с g++.exe, LLVM=папка с clang++.exe, который умеет wasm32, OUT=куда класть .wasm
cd "$(dirname "$0")"
MINGW="${MINGW:-/c/Program Files/JetBrains/CLion 2024.3.5/bin/mingw/bin}"; LLVM="${LLVM:-/d/Android/ndk/27.1.12297006/toolchains/llvm/prebuilt/windows-x86_64/bin}"
[ -d "$MINGW" ] && export PATH="$MINGW:$PATH"; [ -d ../siafu-site/assets ] && SITE=../siafu-site/assets/work/windows; OUT="${OUT:-${SITE:-web}}"
APP="space.cpp space.tree.cpp space.map.cpp space.list.cpp space.demo.cpp"; web=
if [ "$ONLY" != exe ]; then
  CLANG="$LLVM/clang++.exe"; [ -f "$CLANG" ] || CLANG="$(command -v clang++)"
  if [ -n "$CLANG" ]; then mkdir -p "$OUT"
    "$CLANG" --target=wasm32 -std=c++20 -O2 -DWEB -Wall -Wextra -Wno-unused-function -nostdlib -fno-exceptions -fno-rtti -fno-threadsafe-statics -msimd128 -mbulk-memory \
      -Wl,--no-entry -Wl,--export-memory -Wl,--strip-all -Wl,-z,stack-size=262144 $APP wasm.cpp -o "$OUT/space.wasm" & web=$!  # обе сборки идут одновременно
  else echo "clang++ не найден, .wasm пропускаю"; fi
fi
if [ "$ONLY" != web ]; then
  command -v g++ > /dev/null || { echo "Нужен g++ из MinGW-w64. Укажи папку: MINGW=/c/mingw64/bin bash build.sh"; exit 1; }
  mkdir -p exe; windres icon.rc -o icon.o || exit 1
  g++ -std=c++20 -Os -s -static -mwindows -municode -Wall -Wextra -Wno-unused-function -fno-exceptions -fno-rtti -ffunction-sections -Wl,--gc-sections \
    $APP space.win.cpp win32.cpp icon.o -o exe/SpaceBro.exe -ld2d1 -ldwrite -ldwmapi -lole32 -lshell32 -luuid -ladvapi32 -lgdi32 || exit 1
  echo "exe/SpaceBro.exe $(stat -c %s exe/SpaceBro.exe) байт"
fi
if [ -n "$web" ]; then wait $web || exit 1; echo "$OUT/space.wasm $(stat -c %s "$OUT/space.wasm") байт"; fi
