#pragma once

/* The few Win32 basics the shared code uses, so the same sources build on
 * Windows (the real API) and on Linux (small POSIX shims below).
 * Windows-only features (GDI, menus, dialogs) live in *-win32.c files and
 * their Linux versions in *-linux.c; see ui-native.h and text.h. */

#ifdef _WIN32

#include <winsock2.h>
#include <windows.h>

#define PATH_SEP L"\\"

#else /* POSIX */

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

#define PATH_SEP L"/"

typedef long LONG;
typedef unsigned long DWORD;
typedef int BOOL;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#ifndef MAX_PATH
#define MAX_PATH 4096
#endif
#define CP_UTF8 65001

/* ---- locks (CRITICAL_SECTION is recursive) ---- */
typedef pthread_mutex_t CRITICAL_SECTION;

static inline void InitializeCriticalSection(CRITICAL_SECTION *cs)
{
	pthread_mutexattr_t a;
	pthread_mutexattr_init(&a);
	pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(cs, &a);
	pthread_mutexattr_destroy(&a);
}
#define EnterCriticalSection(cs) pthread_mutex_lock(cs)
#define LeaveCriticalSection(cs) pthread_mutex_unlock(cs)
#define DeleteCriticalSection(cs) pthread_mutex_destroy(cs)

/* ---- atomics (same argument order as Win32) ---- */
#define InterlockedCompareExchange(p, xchg, cmp) \
	__sync_val_compare_and_swap((p), (cmp), (xchg))
#define InterlockedExchange(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedIncrement(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)
#define InterlockedDecrement(p) __atomic_sub_fetch((p), 1, __ATOMIC_SEQ_CST)

/* ---- time ---- */
static inline void Sleep(DWORD ms)
{
	usleep((useconds_t)ms * 1000);
}

static inline DWORD GetTickCount(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (DWORD)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

#define GetCurrentProcessId() ((DWORD)getpid())

/* ---- wide strings ---- */
#define _snwprintf swprintf
#define _wcsicmp wcscasecmp

/* UTF-8 <-> wchar_t (UTF-32 here), Win32 semantics: len -1 = NUL
 * terminated and counted, out_size 0 = return the size needed. */
int WideCharToMultiByte(unsigned cp, DWORD flags, const wchar_t *in,
			int in_len, char *out, int out_size,
			const char *def, BOOL *used_def);
int MultiByteToWideChar(unsigned cp, DWORD flags, const char *in, int in_len,
			wchar_t *out, int out_size);

/* ---- INI files (settings.ini, stored as UTF-8) ---- */
DWORD GetPrivateProfileStringW(const wchar_t *section, const wchar_t *key,
			       const wchar_t *def, wchar_t *out, DWORD size,
			       const wchar_t *file);
unsigned GetPrivateProfileIntW(const wchar_t *section, const wchar_t *key,
			       int def, const wchar_t *file);
BOOL WritePrivateProfileStringW(const wchar_t *section, const wchar_t *key,
				const wchar_t *value, const wchar_t *file);

#endif /* _WIN32 */

/* Path as UTF-8 for fopen() and friends (both platforms). */
void path_to_utf8(const wchar_t *path, char *out, int out_size);
