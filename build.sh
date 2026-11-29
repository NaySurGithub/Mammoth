#!/bin/sh
# configures and builds Mammoth with mingw; everything that ships lands in build/dist
set -eu
cd "$(dirname "$0")"
cmake -B build -DCMAKE_TOOLCHAIN_FILE=Mammoth.Tools/cmake/mingw-x64.cmake "$@"
cmake --build build -j 8
