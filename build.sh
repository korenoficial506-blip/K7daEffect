#!/bin/sh
# Compila el VST3 de Windows (64 bits) con llvm-mingw. Uso: CXX=x86_64-w64-mingw32-clang++ ./build.sh
set -e
cd "$(dirname "$0")"; mkdir -p build
CXX=${CXX:-x86_64-w64-mingw32-clang++}
"$CXX" -std=c++17 -O2 -msse2 -fno-math-errno -fno-trapping-math -fno-exceptions -fno-rtti -fno-threadsafe-statics \
  -DNDEBUG -DRELEASE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Ithird_party/vst3 -Wall -Wno-psabi -Wno-misleading-indentation -Wno-unused-function -Wno-non-virtual-dtor -Wno-pragma-pack \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -s -static -shared src/plugin.cpp -o "build/K7da Effect.vst3" -luser32 -lgdi32
