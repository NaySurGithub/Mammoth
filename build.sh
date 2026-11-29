#!/bin/sh
# builds what goes in the game and the Windows app with mingw into build/, and on macOS the native app into build/macos
set -eu
cd "$(dirname "$0")"
cmake -B build -DCMAKE_TOOLCHAIN_FILE=Mammoth.Tools/cmake/mingw-x64.cmake "$@"
cmake --build build -j 8
if [ "$(uname)" = "Darwin" ]; then
    # the app ships the Windows build's dist in its bundle
    cmake -B build/macos -DMAMMOTH_RUNTIME="$PWD/build/dist" "$@"
    cmake --build build/macos -j 8
fi
