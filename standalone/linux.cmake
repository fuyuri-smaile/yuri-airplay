# Linux build of Yuri AirPlay (included from CMakeLists.txt).
#
# Uses the distribution's libraries (see docs/BUILDING.md):
#   sudo apt install build-essential cmake ninja-build pkg-config git \
#     libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libfontconfig-dev \
#     libavcodec-dev libavutil-dev libswscale-dev libswresample-dev \
#     libssl-dev libplist-dev libavahi-compat-libdnssd-dev avahi-daemon
# and UxPlay's sources from ../deps (standalone/fetch-deps.sh).

set(REPO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(DEPS_DIR "${REPO_DIR}/deps" CACHE PATH "Third-party dependency root")
set(UXPLAY_LIB "${DEPS_DIR}/UxPlay/lib")

if(NOT EXISTS "${UXPLAY_LIB}/raop.c")
    message(FATAL_ERROR "Missing ${UXPLAY_LIB} - run standalone/fetch-deps.sh")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON) # gnu11: POSIX + GNU extras (wcscasecmp, ...)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
pkg_check_modules(SDL2_IMAGE REQUIRED IMPORTED_TARGET SDL2_image)
pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec libavutil libswscale libswresample)
pkg_check_modules(CRYPTO REQUIRED IMPORTED_TARGET libcrypto)
pkg_check_modules(PLIST REQUIRED IMPORTED_TARGET libplist-2.0)
pkg_check_modules(DNSSD REQUIRED IMPORTED_TARGET avahi-compat-libdns_sd)

# --- UxPlay AirPlay library (as UxPlay's own Linux build) ---
set(UXPLAY_DEFS STANDALONE __STDC_CONSTANT_MACROS __STDC_LIMIT_MACROS
    TARGET_POSIX _LINUX _REENTRANT _LARGEFILE64_SOURCE
    _FILE_OFFSET_BITS=64 NOHOLD)
if(PLIST_VERSION VERSION_GREATER_EQUAL 2.1.0)
    list(APPEND UXPLAY_DEFS PLIST_210)
endif()
if(PLIST_VERSION VERSION_GREATER_EQUAL 2.3.0)
    list(APPEND UXPLAY_DEFS PLIST_230)
endif()

file(GLOB PLAYFAIR_SRC "${UXPLAY_LIB}/playfair/*.c")
add_library(playfair STATIC ${PLAYFAIR_SRC})
target_include_directories(playfair PUBLIC ${UXPLAY_LIB}/playfair)
target_compile_definitions(playfair PRIVATE ${UXPLAY_DEFS})
set_target_properties(playfair PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB LLHTTP_SRC "${UXPLAY_LIB}/llhttp/*.c")
add_library(llhttp STATIC ${LLHTTP_SRC})
target_include_directories(llhttp PUBLIC ${UXPLAY_LIB}/llhttp)
set_target_properties(llhttp PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB AIRPLAY_SRC "${UXPLAY_LIB}/*.c")
add_library(airplay STATIC ${AIRPLAY_SRC})
target_include_directories(airplay PUBLIC ${UXPLAY_LIB})
target_compile_definitions(airplay PUBLIC ${UXPLAY_DEFS})
target_compile_options(airplay PRIVATE -w) # third-party code
target_link_libraries(airplay PUBLIC
    playfair llhttp PkgConfig::PLIST PkgConfig::CRYPTO PkgConfig::DNSSD
    Threads::Threads)
set_target_properties(airplay PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- The program ---
add_executable(airplay-receiver
    ${COMMON_SOURCES}
    src/server.c
    src/text-ttf.c
    src/ui-linux.c
    src/popup.c
    src/h264-decoder.c
    ${REPO_DIR}/src/audio-decoder.c)
target_include_directories(airplay-receiver PRIVATE
    src
    src/compat          # util/base.h shim for the plugin's audio decoder
    ${REPO_DIR}/src)
target_compile_definitions(airplay-receiver PRIVATE
    APP_VERSION="${PROJECT_VERSION}" ${DISCORD_DEFS})
target_compile_options(airplay-receiver PRIVATE -Wall -Wno-unused-function)
target_link_libraries(airplay-receiver PRIVATE
    airplay PkgConfig::SDL2 PkgConfig::SDL2_TTF PkgConfig::SDL2_IMAGE
    PkgConfig::FONTCONFIG PkgConfig::FFMPEG m)
set_target_properties(airplay-receiver PROPERTIES OUTPUT_NAME "yuri-airplay")

# --- Install: bin/yuri-airplay, share/yuri-airplay/logo.png, desktop entry ---
include(GNUInstallDirs)
install(TARGETS airplay-receiver RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES assets/logo-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/yuri-airplay RENAME logo.png)
install(FILES assets/logo-256.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME yuri-airplay.png)
install(FILES linux/yuri-airplay.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES "${REPO_DIR}/LICENSE"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/yuri-airplay)

# Run from the build folder too: logo.png next to the program
configure_file(assets/logo-256.png ${CMAKE_CURRENT_BINARY_DIR}/logo.png COPYONLY)
