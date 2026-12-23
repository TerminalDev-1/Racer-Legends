cmake_minimum_required(VERSION 3.24)
project(RacerLegends LANGUAGES CXX ASM)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(CHECK_GL "Report every OpenGL error where it happens" OFF)

file(GLOB GAME CONFIGURE_DEPENDS engine/*.cpp src/*.cpp)
list(FILTER GAME EXCLUDE REGEX "src/main.cpp$")
# The game itself, which knows nothing about Windows.
add_library(game STATIC ${GAME} assets/assets.S)
set_source_files_properties(assets/assets.S PROPERTIES COMPILE_OPTIONS "-I${CMAKE_SOURCE_DIR}/assets")
target_precompile_headers(game PRIVATE engine/graphics.hpp)
target_compile_options(game PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-missing-field-initializers>)
if(CHECK_GL)
  target_compile_definitions(game PUBLIC CHECK)
endif()

# Without any library: only what every Windows computer already has.
add_executable(racer src/main.cpp platform/win32.cpp)
target_link_libraries(racer PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm)
target_link_options(racer PRIVATE -static)

add_executable(golden EXCLUDE_FROM_ALL tests/golden.cpp)
target_link_libraries(golden PRIVATE game)
target_link_options(golden PRIVATE -static)
# Plays every life without a window and checks that the police do their job.
add_executable(lives EXCLUDE_FROM_ALL tests/lives.cpp)
target_link_libraries(lives PRIVATE game)
target_link_options(lives PRIVATE -static)
# Plays every sound into a file and checks that it can be heard.
add_executable(sounds EXCLUDE_FROM_ALL tests/sounds.cpp)
target_link_libraries(sounds PRIVATE game)
target_link_options(sounds PRIVATE -static)
