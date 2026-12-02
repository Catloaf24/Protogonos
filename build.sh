#!/usr/bin/env bash
# Builds the game for Linux (native) and Windows (MinGW cross-compile) into build/linux and build/windows.
# Usage: ./build.sh [Release|Debug]
# Needs: cmake, g++, mingw-w64  (sudo apt install cmake g++ g++-mingw-w64-x86-64)
set -euo pipefail
cd "$(dirname "$0")"
TYPE="${1:-Release}"

echo "== Linux =="
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE="$TYPE"
cmake --build build/linux -j"$(nproc)"

echo "== Windows =="
rm -rf build/windows/CMakeCache.txt build/windows/CMakeFiles build/windows/*.exe #stale cache from a non-Windows configure breaks it
cmake -S . -B build/windows -DCMAKE_BUILD_TYPE="$TYPE" -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake
cmake --build build/windows -j"$(nproc)"

echo "Done: build/linux/game  build/windows/game.exe"
