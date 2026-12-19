cmake_minimum_required(VERSION 3.16)
project(game CXX)

# A MinGW compiler without a Windows target would silently link the Linux libs (-lGL, -lX11, -ldl).
if(NOT WIN32 AND CMAKE_CXX_COMPILER MATCHES "mingw")
  message(FATAL_ERROR "MinGW compiler but target is not Windows. Configure a FRESH build dir with "
                      "-DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake (or just run ./build.sh).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(game example/main.cpp)

# --- raylib -----------------------------------------------------------------------------------
# Preferred: raylib SOURCE in external/raylib-src, compiled by the same compiler as the game, per target
# (no prebuilt-library/toolchain mismatches such as undefined _stat64i32):
#   git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib external/raylib-src
# Fallback: prebuilt static libs in external/raylib/lib/{linux,windows}/libraylib.a + external/raylib/include.
target_include_directories(game PRIVATE ${CMAKE_SOURCE_DIR})   # engine headers: "engine/engine.hpp"

if(EXISTS ${CMAKE_SOURCE_DIR}/external/raylib-src/CMakeLists.txt)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
  add_subdirectory(external/raylib-src raylib-build)
  target_link_libraries(game PRIVATE raylib)   # brings its own system libs (opengl32/gdi32/winmm or GL/X11/...)
else()
  target_include_directories(game PRIVATE ${CMAKE_SOURCE_DIR}/external/raylib/include)
  if(WIN32)
    set(RL_PLATFORM windows)
  else()
    set(RL_PLATFORM linux)
  endif()
  target_link_directories(game PRIVATE ${CMAKE_SOURCE_DIR}/external/raylib/lib/${RL_PLATFORM})
  target_link_libraries(game PRIVATE raylib)
  if(WIN32)
    target_link_libraries(game PRIVATE opengl32 gdi32 winmm)
  elseif(UNIX)
    target_link_libraries(game PRIVATE m pthread dl GL X11)
  endif()
endif()

if(MINGW)
  target_link_options(game PRIVATE -static)
endif()

# Keep ./assets next to the executable up to date on EVERY build (also when only assets changed).
# (copy_assets runs after `game` because it refers to the executable's folder.)
# (The engine also searches parent folders of the executable, so running from an IDE works either way.)
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/assets)
add_custom_target(copy_assets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:game>/assets)