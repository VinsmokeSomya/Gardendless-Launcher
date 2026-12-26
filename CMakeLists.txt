# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.25)
file(READ VERSION APP_VERSION)
string(STRIP "${APP_VERSION}" APP_VERSION)
project(GardendlessLauncher VERSION ${APP_VERSION} LANGUAGES C RC)

# The newest version of the game that we tested.
file(GLOB GAME_FILES CONFIGURE_DEPENDS game/Gardendless-*.json)
set(GAME_TESTED 0)
foreach(file IN LISTS GAME_FILES)
    file(READ "${file}" facts)
    string(JSON version GET "${facts}" version)
    if(version VERSION_GREATER GAME_TESTED)
        set(GAME_TESTED ${version})
    endif()
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION ${GAME_FILES})

set(made "${CMAKE_BINARY_DIR}/made")
file(MAKE_DIRECTORY "${made}")
string(REPLACE "." "," version_numbers "${APP_VERSION}.0")
file(CONFIGURE OUTPUT "${made}/Launcher.rc.h" CONTENT "#define VERSION_NUMBERS ${version_numbers}\n#define VERSION_TEXT \"${APP_VERSION}\"\n")
add_custom_command(OUTPUT "${made}/Launcher.ico"
    COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/scripts/build/Make-Icon.ps1" -Picture "${CMAKE_SOURCE_DIR}/logo/icon.png" -Icon "${made}/Launcher.ico"
    DEPENDS logo/icon.png scripts/build/Make-Icon.ps1 VERBATIM)

add_executable(launcher WIN32
    src/launcher/Launcher.c src/launcher/Options.c src/launcher/Cheats.c src/launcher/PlantGrid.c src/launcher/Launcher.rc
    src/game/Settings.c src/game/FindGame.c src/game/StartGame.c src/game/SaveFile.c src/game/Json.c "${made}/Launcher.ico")
set_target_properties(launcher PROPERTIES OUTPUT_NAME "Gardendless Launcher" C_STANDARD 17)
set_source_files_properties(src/launcher/Launcher.rc PROPERTIES OBJECT_DEPENDS
    "${made}/Launcher.ico;${CMAKE_SOURCE_DIR}/src/look/Look.js;${CMAKE_SOURCE_DIR}/src/look/Save.js;${CMAKE_SOURCE_DIR}/logo/logo.png;${CMAKE_SOURCE_DIR}/src/launcher/Launcher.manifest")
target_include_directories(launcher PRIVATE "${made}" logo src/look src/launcher)
target_compile_definitions(launcher PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 "LAUNCHER_VERSION=L\"${APP_VERSION}\"" "GAME_TESTED=L\"${GAME_TESTED}\"")
target_compile_options(launcher PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -Wall -Wextra>)
target_link_options(launcher PRIVATE -municode -static -s)
target_link_libraries(launcher PRIVATE comctl32 comdlg32 crypt32 msimg32 shlwapi dwmapi uxtheme version windowscodecs ole32 shell32 uuid gdi32 user32 advapi32)

enable_testing()
add_executable(TestJson tests/TestJson.c src/game/Json.c)
target_compile_options(TestJson PRIVATE -O1 -Wall -Wextra)
target_link_options(TestJson PRIVATE -static)
add_test(NAME json COMMAND TestJson)
