#!/usr/bin/env bash
# Downloads and patches the third-party sources the standalone receiver
# builds against. Mirrors the steps in .github/workflows/build.yml but
# adds SDL2 (window/audio) and the OBS w32-pthreads sources (UxPlay needs
# pthreads and there is no OBS process to provide the DLL).
#
# Windows: run from Git Bash. Linux: only UxPlay's sources are fetched;
# everything else comes from the distribution (see docs/BUILDING.md).
# Safe to re-run: finished steps are skipped.
set -euo pipefail

LINUX=""
[ "$(uname -s)" = "Linux" ] && LINUX=1

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEPS="$ROOT/deps"
mkdir -p "$DEPS"
cd "$DEPS"

UXPLAY_TAG="v1.73.6"
OBS_TAG="30.0.0"
LIBPLIST_VER="2.7.0"
SDL2_VER="2.32.10"
FFMPEG_ZIP="ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip"
OPENSSL_VER="3.6.5"
OPENSSL_BUILD="hf411b9b_0"

fetch() { # url output
	[ -f "$2" ] || curl -fL --retry 3 -o "$2" "$1"
}

# --- UxPlay (AirPlay protocol library) ---
if [ ! -d UxPlay ]; then
	git clone --depth 1 --branch "$UXPLAY_TAG" \
		https://github.com/FDH2/UxPlay.git UxPlay
fi

if [ -z "$LINUX" ]; then

# --- w32-pthreads from OBS (same pthreads build the plugin runs against) ---
if [ ! -f obs-w32-pthreads/deps/w32-pthreads/pthread.c ]; then
	rm -rf obs-w32-pthreads
	git clone --depth 1 --branch "$OBS_TAG" --filter=blob:none --sparse \
		https://github.com/obsproject/obs-studio.git obs-w32-pthreads
	git -C obs-w32-pthreads sparse-checkout set deps/w32-pthreads
fi

# --- libplist ---
if [ ! -d "libplist-$LIBPLIST_VER" ]; then
	fetch "https://github.com/libimobiledevice/libplist/archive/refs/tags/$LIBPLIST_VER.zip" libplist.zip
	unzip -q libplist.zip
fi

# --- FFmpeg (LGPL shared: headers, import libs, DLLs) ---
if [ ! -d ffmpeg-runtime ]; then
	fetch "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/$FFMPEG_ZIP" ffmpeg-shared.zip
	rm -rf ffmpeg-extract
	mkdir ffmpeg-extract
	unzip -q ffmpeg-shared.zip -d ffmpeg-extract
	mv ffmpeg-extract/ffmpeg-* ffmpeg-runtime
	rm -rf ffmpeg-extract
fi

# --- SDL2 (window, rendering, audio output) ---
if [ ! -d "SDL2-$SDL2_VER" ]; then
	fetch "https://github.com/libsdl-org/SDL/releases/download/release-$SDL2_VER/SDL2-devel-$SDL2_VER-VC.zip" sdl2.zip
	unzip -q sdl2.zip
fi

# --- OpenSSL (conda-forge's MSVC build: headers, import lib, DLL) ---
# slproweb's full installer is ~265 MB and often very slow to download.
if [ ! -f openssl/Library/lib/libcrypto.lib ]; then
	fetch "https://api.anaconda.org/download/conda-forge/openssl/$OPENSSL_VER/win-64/openssl-$OPENSSL_VER-$OPENSSL_BUILD.conda" openssl.conda
	# .conda = zip holding a zstd tarball; Python 3.14+ ships zstd.
	PY=""
	for cand in python3.14 py; do
		if command -v "$cand" > /dev/null 2>&1; then PY="$cand"; break; fi
	done
	[ "$PY" = "py" ] && PY="py -3.14"
	$PY - << 'PYEOF'
import io, tarfile, zipfile
from compression import zstd
z = zipfile.ZipFile("openssl.conda")
pkg = next(n for n in z.namelist() if n.startswith("pkg-") and n.endswith(".tar.zst"))
with tarfile.open(fileobj=io.BytesIO(zstd.decompress(z.read(pkg)))) as t:
    t.extractall("openssl", filter="data")
PYEOF
fi

fi # Windows-only downloads

# --- UxPlay patches (identical to the CI workflow). They only touch the
# Windows code paths, plus a mutex initialisation fix in httpd.c, so the
# same tree also builds on Linux. ---
UXLIB="$DEPS/UxPlay/lib"
if [ ! -f "$UXLIB/.msvc-patched" ]; then
	sed -i 's/#include <ws2tcpip.h>/#include <winsock2.h>\n#include <ws2tcpip.h>/' "$UXLIB/compat.h"
	sed -i '/#ifndef snprintf/,/#endif/d' "$UXLIB/compat.h"
	# raop_ntp.c only uses CLOCK_REALTIME; AirPlay NTP sync needs
	# sub-millisecond wall-clock precision.
	sed -i '/#include <windows.h>/a #include <time.h>\n#ifndef CLOCK_REALTIME\n#define CLOCK_REALTIME 0\nstatic __inline int uxshim_clock_gettime(int clk, struct timespec *ts) { FILETIME ft; ULARGE_INTEGER ui; (void)clk; GetSystemTimePreciseAsFileTime(\&ft); ui.LowPart = ft.dwLowDateTime; ui.HighPart = ft.dwHighDateTime; ui.QuadPart -= 116444736000000000ULL; ts->tv_sec = (long long)(ui.QuadPart / 10000000ULL); ts->tv_nsec = (long)((ui.QuadPart % 10000000ULL) * 100); return 0; }\n#define clock_gettime uxshim_clock_gettime\n#endif' "$UXLIB/compat.h"

	cat > "$UXLIB/threads.h" << 'THEOF'
#ifndef THREADS_H
#define THREADS_H
#if defined(WIN32) || defined(_WIN32)
#include <windows.h>
#include <pthread.h>
#define sleepms(x) Sleep(x)
#else
#include <pthread.h>
#include <unistd.h>
#define sleepms(x) usleep((x)*1000)
#endif
typedef pthread_t thread_handle_t;
#define THREAD_RETVAL void *
#define THREAD_CREATE(handle, func, arg) pthread_create(&(handle), NULL, func, arg)
#define THREAD_JOIN(handle) pthread_join(handle, NULL)
typedef pthread_mutex_t mutex_handle_t;
typedef pthread_cond_t cond_handle_t;
#define MUTEX_CREATE(handle) pthread_mutex_init(&(handle), NULL)
#define MUTEX_LOCK(handle) pthread_mutex_lock(&(handle))
#define MUTEX_UNLOCK(handle) pthread_mutex_unlock(&(handle))
#define MUTEX_DESTROY(handle) pthread_mutex_destroy(&(handle))
#define COND_CREATE(handle) pthread_cond_init(&(handle), NULL)
#define COND_SIGNAL(handle) pthread_cond_signal(&(handle))
#define COND_DESTROY(handle) pthread_cond_destroy(&(handle))
#endif
THEOF

	sed -i 's|#if !defined(SOL_TCP) && defined(IPPROTO_TCP)|#if !defined(SOL_TCP)|' "$UXLIB/raop_rtp_mirror.c"
	sed -i 's|^#include <dns_sd.h>|#if !defined(_WIN32)\n#include <dns_sd.h>\n#endif|' "$UXLIB/dnssd.c"
	sed -i 's|^#ifndef _WIN32$|#if 1|' "$UXLIB/dnssd.c"
	sed -i '0,/httpd->joined = 1;/s//httpd->joined = 1;\n    MUTEX_CREATE(httpd->run_mutex);/' "$UXLIB/httpd.c"

	touch "$UXLIB/.msvc-patched"
fi

echo "Dependencies ready in $DEPS"
