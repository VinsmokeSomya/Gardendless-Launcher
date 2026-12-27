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
        string(JSON GAME_SETUP_URL GET "${facts}" setup_url)
        string(JSON GAME_SETUP_SIZE GET "${facts}" setup_size)
        string(JSON GAME_SETUP_SHA256 GET "${facts}" setup_sha256)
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

# The Toolbox: its page goes into the program, file by file, and WebView2Loader.dll with it.
set(toolbox "${CMAKE_SOURCE_DIR}/build/toolbox")
if(NOT EXISTS "${toolbox}/page/index.html" OR NOT EXISTS "${toolbox}/webview2/WebView2Loader.dll")
    message(FATAL_ERROR "The page of the Toolbox is missing. Run scripts/build/Build-Toolbox.ps1 first.")
endif()
file(GLOB TOOLBOX_FILES CONFIGURE_DEPENDS "${toolbox}/page/*")
list(APPEND TOOLBOX_FILES "${toolbox}/webview2/WebView2Loader.dll")
set(id 100)
foreach(file IN LISTS TOOLBOX_FILES)
    get_filename_component(name "${file}" NAME)
    string(APPEND toolbox_resources "${id} RCDATA \"${file}\"\n")
    string(APPEND toolbox_names "    { ${id}, L\"${name}\" },\n")
    math(EXPR id "${id} + 1")
endforeach()
math(EXPR count "${id} - 100")
file(CONFIGURE OUTPUT "${made}/ToolboxFiles.rc2" CONTENT "${toolbox_resources}")
file(CONFIGURE OUTPUT "${made}/ToolboxFiles.h" CONTENT "enum { TOOLBOX_FILES = ${count} };\nstatic const struct { int id; const wchar_t *name; } toolbox_files[TOOLBOX_FILES] = {\n${toolbox_names}};\n")

add_executable(launcher WIN32
    src/launcher/Launcher.c src/launcher/Options.c src/launcher/Cheats.c src/launcher/PlantGrid.c src/launcher/Updates.c src/launcher/Shapes.c src/launcher/Toolbox.c src/launcher/Launcher.rc
    src/game/Settings.c src/game/FindGame.c src/game/StartGame.c src/game/SaveFile.c src/game/Json.c
    src/game/Download.c src/game/Versions.c src/game/Signature.c "${made}/Launcher.ico")
set_target_properties(launcher PROPERTIES OUTPUT_NAME "Gardendless Launcher" C_STANDARD 17)
set_source_files_properties(src/launcher/Launcher.rc PROPERTIES OBJECT_DEPENDS
    "${made}/Launcher.ico;${CMAKE_SOURCE_DIR}/src/look/Look.js;${CMAKE_SOURCE_DIR}/src/look/Save.js;${CMAKE_SOURCE_DIR}/src/look/Read.js;${CMAKE_SOURCE_DIR}/src/look/Level.js;${TOOLBOX_FILES};${CMAKE_SOURCE_DIR}/logo/logo.png;${CMAKE_SOURCE_DIR}/src/launcher/Launcher.manifest")
target_include_directories(launcher PRIVATE "${made}" logo src/look src/launcher)
target_include_directories(launcher SYSTEM PRIVATE "${toolbox}/webview2")
target_compile_definitions(launcher PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 "LAUNCHER_VERSION=L\"${APP_VERSION}\"" "GAME_TESTED=L\"${GAME_TESTED}\""
    "GAME_SETUP_URL=L\"${GAME_SETUP_URL}\"" "GAME_SETUP_SIZE=${GAME_SETUP_SIZE}LL" "GAME_SETUP_SHA256=\"${GAME_SETUP_SHA256}\"")
target_compile_options(launcher PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -Wall -Wextra>)
target_link_options(launcher PRIVATE -municode -static -s)
target_link_libraries(launcher PRIVATE bcrypt comctl32 comdlg32 crypt32 winhttp msimg32 shlwapi dwmapi uxtheme version windowscodecs ole32 shell32 uuid gdi32 user32 advapi32)

enable_testing()
add_executable(TestJson tests/TestJson.c src/game/Json.c)
target_compile_options(TestJson PRIVATE -O1 -Wall -Wextra)
target_link_options(TestJson PRIVATE -static)
add_test(NAME json COMMAND TestJson)
