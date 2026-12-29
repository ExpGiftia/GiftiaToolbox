#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
src="$(cd "$(dirname "$0")" && pwd)"
work="${AVS_WORK:-$src/../build/mac-avs}"
mkdir -p "$work"
cd "$work"
checkout() {
  if [[ ! -d "$1" ]]; then git clone --depth 1 --branch "$2" "https://github.com/$3.git" "$1"; fi
  [[ "$(git -C "$1" rev-parse HEAD)" = "$4" ]]
}
checkout avs v3.7.6 AviSynth/AviSynthPlus 523370a39933e2f9c208a5d74c1d35d43d177a76
checkout vmoe r5.3.1-vmod computerfan/VSFilterMod 855379795b8a88a08776d1cecfb730f8e0c6e2b8
export MACOSX_DEPLOYMENT_TARGET=14.0
if [[ ! -f install/lib/libavisynth.14.dylib ]]; then
    cmake -S avs -B out -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 -DCMAKE_INSTALL_PREFIX="$PWD/install" -DENABLE_PLUGINS=OFF
    cmake --build out --parallel 4
    cmake --install out
fi
mkdir -p native bundle sources
cp install/lib/libavisynth.14.dylib bundle/
# Remove the Visual Studio precompiled header and use standard C++ headers.
sed 's/#include "stdafx.h"/#include <cwchar>\
#include <cstdint>/' vmoe/src/subtitles/PackedLines.cpp > native/PackedLines.cpp
(
  cd native
  base=../vmoe/src
  clang -O2 -DXZ_USE_CRC64 -DZSTD_DISABLE_ASM -c "$base"/xz/*.c "$base"/zstd/lib/{common,decompress}/*.c
  clang++ -O2 -std=c++17 -I../install/include/avisynth -iquote "$base"/subtitles -I"$base"/xz -I"$base"/zstd/lib \
      -dynamiclib "$src/packed.cpp" PackedLines.cpp *.o -lz -o ../bundle/VmoePacked.dylib
  clang++ -O2 -std=c++17 -I../install/include/avisynth "$src/host.cpp" -L../install/lib -lavisynth -Wl,-rpath,@loader_path -o ../bundle/GiftiaAVS
)
for tool in bundle/*; do codesign --force -s - "$tool"; done
git -C avs archive --prefix=avs/ HEAD | gzip >sources/AviSynthPlus.tar.gz
git -C vmoe archive --prefix=vmoe/ HEAD LICENSE src/subtitles/PackedLines.cpp src/subtitles/PackedLines.h src/subtitles/Limits.h src/xz src/zstd | gzip >sources/VmoePacked.tar.gz
cp "$src"/*.cpp "$src"/build.sh "$src"/README.md sources/
cp vmoe/LICENSE sources/GPL-3.0.txt
cp avs/distrib/docs/english/source/avisynthdoc/license.rst sources/AviSynth-License.rst
