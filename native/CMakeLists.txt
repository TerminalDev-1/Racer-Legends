cmake_minimum_required(VERSION 3.24)
# The version is only written here. Raise it, and then see "A new version" in README.md.
project(RacerLegends VERSION 1.0.0 LANGUAGES CXX ASM RC)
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
add_library(game STATIC ${GAME} assets/assets.S assets/fonts.S)
set_source_files_properties(assets/assets.S assets/fonts.S PROPERTIES COMPILE_OPTIONS "-I${CMAKE_SOURCE_DIR}/assets")
target_precompile_headers(game PRIVATE engine/graphics.hpp)
set_source_files_properties(src/updates.cpp PROPERTIES COMPILE_DEFINITIONS "GAME_VERSION=\"${PROJECT_VERSION}\"")
target_compile_options(game PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-missing-field-initializers>)
if(CHECK_GL)
  target_compile_definitions(game PUBLIC CHECK)
endif()

# Ara's models are millions of sums, so these files use what processors since
# 2013 can do. Windows does not line up the stack for that, hence the last flag.
set(MODELS engine/language.cpp)
set_source_files_properties(${MODELS} PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS "-O3;-mavx2;-mfma;-mf16c;-Wa,-muse-unaligned-vector-move")

# Without any library: only what every Windows computer already has.
set(WHAT "Racer Legends")
configure_file(setup/program.rc.in racer.rc @ONLY)
add_executable(racer WIN32 src/main.cpp platform/win32.cpp platform/internet.cpp platform/web.cpp ${CMAKE_BINARY_DIR}/racer.rc)
target_link_libraries(racer PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32 winhttp bcrypt)
target_link_options(racer PRIVATE -static)

# The installer: the program that installs, with everything packed behind it.
set(WHAT "Racer Legends setup")
configure_file(setup/program.rc.in setup.rc @ONLY)
add_executable(setup WIN32 EXCLUDE_FROM_ALL setup/setup.cpp setup/install.cpp setup/parcel.cpp setup/icon.cpp platform/web.cpp ${CMAKE_BINARY_DIR}/setup.rc)
target_link_libraries(setup PRIVATE game gdi32 user32 ole32 shell32 uuid advapi32 winhttp bcrypt cabinet)
target_link_options(setup PRIVATE -static -municode -s)
add_executable(pack EXCLUDE_FROM_ALL setup/pack.cpp setup/parcel.cpp)
target_link_libraries(pack PRIVATE bcrypt cabinet)
target_link_options(pack PRIVATE -static)
set(PARTS ${CMAKE_SOURCE_DIR}/../node_modules)
set(CARGO "Racer Legends.exe=$<TARGET_FILE:racer>" "onnxruntime.dll=${PARTS}/onnxruntime-node/bin/napi-v3/win32/x64/onnxruntime.dll"
    "LICENSE.txt=${CMAKE_SOURCE_DIR}/../LICENSE" "Third-party notices.txt=${CMAKE_SOURCE_DIR}/../THIRD_PARTY_NOTICES.md"
    "licenses/Apache 2.0.txt=${PARTS}/kokoro-js/LICENSE" "licenses/Barlow.txt=${CMAKE_SOURCE_DIR}/assets/fonts/barlow-license.txt"
    "licenses/Barlow Condensed.txt=${CMAKE_SOURCE_DIR}/assets/fonts/barlow-condensed-license.txt")
foreach(VOICE af_bella af_heart af_kore af_nicole af_sarah am_echo am_fenrir am_liam am_michael am_onyx am_puck bf_alice bf_emma bf_isabella bf_lily bm_daniel bm_fable
        bm_george bm_lewis)
  list(APPEND CARGO "voices/${VOICE}.bin=${PARTS}/kokoro-js/voices/${VOICE}.bin")
endforeach()
add_custom_target(installer COMMAND pack $<TARGET_FILE:setup> ${CMAKE_BINARY_DIR}/RacerLegendsSetup.exe ${PROJECT_VERSION} ${CARGO} DEPENDS racer setup pack VERBATIM)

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
# Compares the language model with what the original game's engine answered.
add_executable(language EXCLUDE_FROM_ALL tests/language.cpp)
target_link_libraries(language PRIVATE game)
target_link_options(language PRIVATE -static)
# Speaks a row of sounds into a file, to compare it with the original's voice.
add_executable(voice EXCLUDE_FROM_ALL tests/voice.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(voice PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(voice PRIVATE -static)
# Talks to every character, with the real model and the real voice.
add_executable(thinking EXCLUDE_FROM_ALL tests/thinking.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(thinking PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(thinking PRIVATE -static)
# Compares what the game makes of a sentence with what the original does.
add_executable(talk EXCLUDE_FROM_ALL tests/talk.cpp)
target_link_libraries(talk PRIVATE game)
target_link_options(talk PRIVATE -static)
# Compares how sentences are read out with the original's pronunciation.
add_executable(pronounce EXCLUDE_FROM_ALL tests/pronounce.cpp)
target_link_libraries(pronounce PRIVATE game)
target_link_options(pronounce PRIVATE -static)
# Walks into every kind of building and does what can be done there.
add_executable(doors EXCLUDE_FROM_ALL tests/doors.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(doors PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(doors PRIVATE -static)
add_executable(custody EXCLUDE_FROM_ALL tests/custody.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(custody PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(custody PRIVATE -static)
# Races, jobs, robberies and what people do on the street.
add_executable(jobs EXCLUDE_FROM_ALL tests/jobs.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(jobs PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(jobs PRIVATE -static)
# Leaves the country, with a ticket and without one.
add_executable(away EXCLUDE_FROM_ALL tests/away.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(away PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(away PRIVATE -static)

# Gives Ara orders and checks that the car and the player do them.
add_executable(orders EXCLUDE_FROM_ALL tests/orders.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(orders PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(orders PRIVATE -static)
# Says things to Ara with the voices of the game and checks what she heard.
add_executable(hearing EXCLUDE_FROM_ALL tests/hearing.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(hearing PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(hearing PRIVATE -static)
add_executable(screens EXCLUDE_FROM_ALL tests/screens.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(screens PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(screens PRIVATE -static)
add_executable(crash EXCLUDE_FROM_ALL tests/crash.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(crash PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(crash PRIVATE -static)
add_executable(shift EXCLUDE_FROM_ALL tests/shift.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(shift PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(shift PRIVATE -static)
add_executable(voyage EXCLUDE_FROM_ALL tests/voyage.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(voyage PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(voyage PRIVATE -static)
# The computer on the desk, and houses bought on it and on the phone.
add_executable(desk EXCLUDE_FROM_ALL tests/desk.cpp platform/win32.cpp platform/internet.cpp)
target_link_libraries(desk PRIVATE game opengl32 gdi32 user32 ole32 shell32 uuid winmm advapi32)
target_link_options(desk PRIVATE -static)

# Draws assets/racer.ico again after changes to setup/icon.cpp.
add_executable(draw-icon EXCLUDE_FROM_ALL setup/draw-icon.cpp setup/icon.cpp)
target_link_libraries(draw-icon PRIVATE game)
target_link_options(draw-icon PRIVATE -static)
# Looks for updates in answers like GitHub's.
add_executable(updating EXCLUDE_FROM_ALL tests/updating.cpp)
target_link_libraries(updating PRIVATE game)
target_link_options(updating PRIVATE -static)
