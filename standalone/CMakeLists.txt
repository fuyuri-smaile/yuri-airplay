cmake_minimum_required(VERSION 3.16)
project(airplay-receiver VERSION 1.1.0 LANGUAGES C)

# Standalone AirPlay receiver for Windows and Linux: the plugin's AirPlay
# pipeline (UxPlay + FFmpeg) with its own window and audio output (SDL2)
# instead of an OBS source. Run fetch-deps.sh first to populate ../deps.

# Discord Rich Presence: the Application ID from
# https://discord.com/developers/applications (empty = feature off).
# The id is public (it is in every copy of the program); never put a client
# secret or bot token here.
set(DISCORD_CLIENT_ID "1576028176453476484" CACHE STRING "Discord application id for Rich Presence")
set(DISCORD_LARGE_IMAGE "https://raw.githubusercontent.com/fuyuri-smaile/yuri-airplay/main/standalone/assets/logo-1024.png"
    CACHE STRING "Rich Presence art asset key or https URL")
set(DISCORD_BUTTON_URL "https://github.com/fuyuri-smaile/yuri-airplay/releases/latest"
    CACHE STRING "https link for the Rich Presence button")
set(DISCORD_DEFS
    DISCORD_CLIENT_ID="${DISCORD_CLIENT_ID}"
    DISCORD_LARGE_IMAGE="${DISCORD_LARGE_IMAGE}"
    DISCORD_BUTTON_URL="${DISCORD_BUTTON_URL}")

# In-app updates (Windows): where releases live (empty = feature off). Each
# release needs YuriAirPlay-Setup.exe and update.txt, see docs/RELEASING.md.
set(UPDATE_URL "https://github.com/fuyuri-smaile/yuri-airplay/releases"
    CACHE STRING "Releases URL for in-app updates")

# Sources shared by every platform
set(COMMON_SOURCES
    src/main.c
    src/settings.c
    src/overlay.c
    src/home.c
    src/discord.c
    src/updater.c
    src/ui-strings.c
    src/log.c
    src/platform.c
    src/menu.c)

if(NOT WIN32)
    include(${CMAKE_CURRENT_SOURCE_DIR}/linux.cmake)
    return()
endif()

if(NOT MSVC)
    message(FATAL_ERROR "Build with MSVC (see build.bat)")
endif()
enable_language(RC)

set(REPO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(DEPS_DIR "${REPO_DIR}/deps" CACHE PATH "Third-party dependency root")

set(UXPLAY_LIB "${DEPS_DIR}/UxPlay/lib")
set(LIBPLIST_DIR "${DEPS_DIR}/libplist-2.7.0")
set(PTHREADS_DIR "${DEPS_DIR}/obs-w32-pthreads/deps/w32-pthreads")
set(FFMPEG_ROOT "${DEPS_DIR}/ffmpeg-runtime" CACHE PATH "FFmpeg shared SDK root")
set(SDL2_ROOT "${DEPS_DIR}/SDL2-2.32.10" CACHE PATH "SDL2 VC development package")
set(OPENSSL_ROOT "${DEPS_DIR}/openssl/Library" CACHE PATH "OpenSSL root")

foreach(REQUIRED
        "${UXPLAY_LIB}/.msvc-patched"
        "${LIBPLIST_DIR}/include/plist/plist.h"
        "${PTHREADS_DIR}/pthread.c"
        "${FFMPEG_ROOT}/lib/avcodec.lib"
        "${SDL2_ROOT}/lib/x64/SDL2.lib"
        "${OPENSSL_ROOT}/lib/libcrypto.lib")
    if(NOT EXISTS "${REQUIRED}")
        message(FATAL_ERROR "Missing ${REQUIRED} - run standalone/fetch-deps.sh")
    endif()
endforeach()

set(CMAKE_C_STANDARD 11)
add_compile_definitions(WIN32 _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE)
add_compile_options($<$<COMPILE_LANGUAGE:C>:/utf-8>)

# --- pthreads (UxPlay is written against POSIX threads) ---
add_library(w32-pthreads SHARED "${PTHREADS_DIR}/pthread.c")
target_compile_definitions(w32-pthreads PRIVATE __CLEANUP_C PTW32_BUILD)
target_include_directories(w32-pthreads PUBLIC "${PTHREADS_DIR}")
target_compile_options(w32-pthreads PRIVATE /wd4996 /wd4244 /wd4267)

# --- libplist ---
set(LIBPLIST_CONFIG_DIR "${CMAKE_CURRENT_BINARY_DIR}/libplist-config")
file(WRITE "${LIBPLIST_CONFIG_DIR}/config.h" [=[
#pragma once
#define PACKAGE_VERSION "2.7.0"
#define PACKAGE_NAME "libplist"
#define PACKAGE_STRING "libplist 2.7.0"
#define HAVE_STRDUP 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#include <basetsd.h>
typedef SSIZE_T ssize_t;
]=])
add_library(plist STATIC
    ${LIBPLIST_DIR}/src/base64.c ${LIBPLIST_DIR}/src/bplist.c
    ${LIBPLIST_DIR}/src/bytearray.c ${LIBPLIST_DIR}/src/hashtable.c
    ${LIBPLIST_DIR}/src/jplist.c ${LIBPLIST_DIR}/src/jsmn.c
    ${LIBPLIST_DIR}/src/oplist.c ${LIBPLIST_DIR}/src/out-default.c
    ${LIBPLIST_DIR}/src/out-limd.c ${LIBPLIST_DIR}/src/out-plutil.c
    ${LIBPLIST_DIR}/src/plist.c ${LIBPLIST_DIR}/src/ptrarray.c
    ${LIBPLIST_DIR}/src/time64.c ${LIBPLIST_DIR}/src/xplist.c
    ${LIBPLIST_DIR}/libcnary/cnary.c ${LIBPLIST_DIR}/libcnary/node.c
    ${LIBPLIST_DIR}/libcnary/node_list.c)
target_include_directories(plist
    PUBLIC ${LIBPLIST_DIR}/include
    PRIVATE ${LIBPLIST_DIR}/libcnary/include ${LIBPLIST_DIR}/src
            ${LIBPLIST_DIR} ${LIBPLIST_CONFIG_DIR})
target_compile_definitions(plist PUBLIC LIBPLIST_STATIC PRIVATE HAVE_CONFIG_H=1)
target_compile_options(plist PRIVATE /wd4244 /wd4267 /wd4996 /wd4018 /wd4047 /wd4024 /wd4789)

# --- OpenSSL ---
add_library(openssl_crypto SHARED IMPORTED)
set_target_properties(openssl_crypto PROPERTIES
    IMPORTED_IMPLIB "${OPENSSL_ROOT}/lib/libcrypto.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_ROOT}/include")

# --- UxPlay AirPlay library (same sources/flags as the plugin CI) ---
file(GLOB PLAYFAIR_SRC "${UXPLAY_LIB}/playfair/*.c")
add_library(playfair STATIC ${PLAYFAIR_SRC})
target_include_directories(playfair PUBLIC ${UXPLAY_LIB}/playfair)
target_compile_definitions(playfair PRIVATE WIN32_LEAN_AND_MEAN)
target_compile_options(playfair PRIVATE /wd4244 /wd4267 /wd4996)

file(GLOB LLHTTP_SRC "${UXPLAY_LIB}/llhttp/*.c")
add_library(llhttp STATIC ${LLHTTP_SRC})
target_include_directories(llhttp PUBLIC ${UXPLAY_LIB}/llhttp)
target_compile_options(llhttp PRIVATE /wd4244 /wd4267 /wd4996)

add_library(airplay STATIC
    ${UXPLAY_LIB}/airplay_video.c ${UXPLAY_LIB}/byteutils.c ${UXPLAY_LIB}/compat.c
    ${UXPLAY_LIB}/crypto.c ${UXPLAY_LIB}/dnssd.c ${UXPLAY_LIB}/fairplay_playfair.c
    ${UXPLAY_LIB}/http_request.c ${UXPLAY_LIB}/http_response.c ${UXPLAY_LIB}/httpd.c
    ${UXPLAY_LIB}/logger.c ${UXPLAY_LIB}/mirror_buffer.c ${UXPLAY_LIB}/netutils.c
    ${UXPLAY_LIB}/pairing.c ${UXPLAY_LIB}/raop.c ${UXPLAY_LIB}/raop_buffer.c
    ${UXPLAY_LIB}/raop_ntp.c ${UXPLAY_LIB}/raop_rtp.c ${UXPLAY_LIB}/raop_rtp_mirror.c
    ${UXPLAY_LIB}/srp.c ${UXPLAY_LIB}/utils.c)
target_include_directories(airplay PUBLIC ${UXPLAY_LIB})
target_compile_definitions(airplay PUBLIC
    WIN32_LEAN_AND_MEAN OPENSSL_API_COMPAT=0x10101000L PLIST_210 PLIST_230)
target_compile_options(airplay PRIVATE /wd4244 /wd4267 /wd4996 /wd4018 /wd4146 /wd4005 /wd4133)
target_link_libraries(airplay PUBLIC
    playfair llhttp plist openssl_crypto w32-pthreads ws2_32 iphlpapi)

# --- FFmpeg / SDL2 ---
add_library(ffmpeg INTERFACE)
target_include_directories(ffmpeg INTERFACE "${FFMPEG_ROOT}/include")
target_link_libraries(ffmpeg INTERFACE
    "${FFMPEG_ROOT}/lib/avcodec.lib" "${FFMPEG_ROOT}/lib/avutil.lib"
    "${FFMPEG_ROOT}/lib/swscale.lib" "${FFMPEG_ROOT}/lib/swresample.lib")

add_library(sdl2 SHARED IMPORTED)
set_target_properties(sdl2 PROPERTIES
    IMPORTED_IMPLIB "${SDL2_ROOT}/lib/x64/SDL2.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${SDL2_ROOT}/include")

# --- The program ---
add_executable(airplay-receiver WIN32
    ${COMMON_SOURCES}
    src/server.c
    src/text-gdi.c
    src/ui-win32.c
    src/h264-decoder.c
    ${REPO_DIR}/src/audio-decoder.c
    src/app.rc
    src/app.manifest)
target_include_directories(airplay-receiver PRIVATE
    src
    src/compat          # util/base.h shim for the plugin's audio decoder
    ${REPO_DIR}/src)
target_compile_definitions(airplay-receiver PRIVATE
    SDL_MAIN_HANDLED UNICODE _UNICODE
    APP_VERSION="${PROJECT_VERSION}" UPDATE_URL="${UPDATE_URL}" ${DISCORD_DEFS})
target_link_libraries(airplay-receiver PRIVATE
    airplay ffmpeg sdl2 user32 gdi32 shell32 comctl32
    winhttp bcrypt ole32 advapi32)
target_compile_options(airplay-receiver PRIVATE /W3)
target_link_options(airplay-receiver PRIVATE /ENTRY:wmainCRTStartup)
set_target_properties(airplay-receiver PROPERTIES OUTPUT_NAME "YuriAirPlay")

# Self-test: the real UI with tools/fake-server.c in place of the AirPlay
# server, playing a local H.264 file. Not built by default, not installed.
add_executable(airplay-receiver-selftest WIN32 EXCLUDE_FROM_ALL
    ${COMMON_SOURCES}
    tools/fake-server.c
    src/text-gdi.c
    src/ui-win32.c
    src/h264-decoder.c
    src/app.rc
    src/app.manifest)
target_include_directories(airplay-receiver-selftest PRIVATE src src/compat)
target_compile_definitions(airplay-receiver-selftest PRIVATE
    SDL_MAIN_HANDLED UNICODE _UNICODE APP_VERSION="${PROJECT_VERSION}-selftest"
    AIRPLAY_SELFTEST ${DISCORD_DEFS})
target_link_libraries(airplay-receiver-selftest PRIVATE
    ffmpeg sdl2 user32 gdi32 shell32 winhttp bcrypt ole32 advapi32)
target_link_options(airplay-receiver-selftest PRIVATE /ENTRY:wmainCRTStartup)
# Own folder so it is not mistaken for the real program
set_target_properties(airplay-receiver-selftest PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/selftest")

# --- Runtime DLLs ---
file(GLOB FFMPEG_DLLS
    "${FFMPEG_ROOT}/bin/avcodec-*.dll" "${FFMPEG_ROOT}/bin/avutil-*.dll"
    "${FFMPEG_ROOT}/bin/swscale-*.dll" "${FFMPEG_ROOT}/bin/swresample-*.dll")
set(RUNTIME_DLLS
    ${FFMPEG_DLLS}
    "${SDL2_ROOT}/lib/x64/SDL2.dll"
    "${OPENSSL_ROOT}/bin/libcrypto-3-x64.dll")

# Copy them next to the freshly built exe too, so the build folder copy
# runs as well (w32-pthreads.dll is built there already).
add_custom_command(TARGET airplay-receiver POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${RUNTIME_DLLS}
            "$<TARGET_FILE_DIR:airplay-receiver>"
    VERBATIM)

# --- Portable output folder: exe + every runtime DLL ---
install(TARGETS airplay-receiver w32-pthreads RUNTIME DESTINATION .)
install(FILES ${RUNTIME_DLLS} DESTINATION .)
install(FILES "${REPO_DIR}/LICENSE" DESTINATION . RENAME LICENSE.txt)
install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/README.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Allow-Firewall.bat"
    DESTINATION .)

# The .rc embeds the icon; rebuild it when app.ico changes.
set_source_files_properties(src/app.rc PROPERTIES
    OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/app.ico)
