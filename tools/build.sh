#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cmake_bin=${CMAKE_BIN:-cmake}
if [ -z "${CMAKE_BIN:-}" ] && [ -x ../work/lostfound-software/deps/cmake/cmake/data/bin/cmake ]; then
  cmake_bin=../work/lostfound-software/deps/cmake/cmake/data/bin/cmake
fi
juce_dir=${JUCE_DIR:-deps/JUCE}
if [ -z "${JUCE_DIR:-}" ] && [ -d ../work/hide-and-seek071/JUCE-HS-8.0.6 ]; then
  juce_dir=../work/hide-and-seek071/JUCE-HS-8.0.6
fi
if [ ! -f "$juce_dir/CMakeLists.txt" ]; then
  echo "Set JUCE_DIR to a JUCE 8.0.6 checkout, or clone JUCE into deps/JUCE." >&2
  exit 1
fi
"$cmake_bin" -S . -B build -DJUCE_DIR="$(cd "$juce_dir" && pwd)" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
"$cmake_bin" --build build --config Release --parallel 5 --target "${1:-VolanteStudy_Standalone}"
