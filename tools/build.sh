#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cmake_bin=${CMAKE_BIN:-cmake}
juce_dir=${JUCE_DIR:-deps/JUCE}
if [ ! -f "$juce_dir/CMakeLists.txt" ]; then
    echo 'Specify a dedicated JUCE 8.0.6 checkout in JUCE_DIR.' >&2
    exit 1
fi
if ! grep -Fq 'stringValues->add (getTextValue (value).toCFString());' "$juce_dir/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm"; then
    echo 'Apply JUCE-AU-memory-fix.patch in a dedicated JUCE checkout first. See BUILD.md.' >&2
    exit 1
fi
export CMAKE_BUILD_PARALLEL_LEVEL=4
"$cmake_bin" -S . -B build -DJUCE_DIR="$(cd "$juce_dir" && pwd)" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.6 -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$PWD=." -DCMAKE_C_FLAGS="-ffile-prefix-map=$PWD=."
"$cmake_bin" --build build --config Release --parallel 4 --target "${1:-VolanteStudy_Standalone}"
