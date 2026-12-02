# Toolchain file for cross-compiling to Windows with MinGW-w64 (e.g. from WSL).
# Use: cmake -S . -B build/windows -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER   x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
