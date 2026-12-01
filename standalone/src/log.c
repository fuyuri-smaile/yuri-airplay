#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <SDL_atomic.h>

#include "platform.h"

/* A spin lock needs no initialisation, so blog() works from the first
 * line of main() and from any thread. */
static SDL_SpinLock log_lock;
static FILE *log_file;
static wchar_t log_file_path[MAX_PATH];

void log_open(const wchar_t *path)
{
	SDL_AtomicLock(&log_lock);
	if (log_file)
		fclose(log_file);
#ifdef _WIN32
	log_file = _wfopen(path, L"w");
#else
	char path8[MAX_PATH];
	path_to_utf8(path, path8, sizeof(path8));
	log_file = fopen(path8, "w");
#endif
	wcsncpy(log_file_path, path, MAX_PATH - 1);
	SDL_AtomicUnlock(&log_lock);
}

void log_close(void)
{
	SDL_AtomicLock(&log_lock);
	if (log_file)
		fclose(log_file);
	log_file = NULL;
	SDL_AtomicUnlock(&log_lock);
}

const wchar_t *log_path(void)
{
	return log_file_path;
}

void blog(int log_level, const char *format, ...)
{
	char msg[2048];
	va_list args;
	va_start(args, format);
	vsnprintf(msg, sizeof(msg), format, args);
	va_end(args);

	const char *level = "info";
	if (log_level <= LOG_ERROR)
		level = "error";
	else if (log_level <= LOG_WARNING)
		level = "warning";
	else if (log_level >= LOG_DEBUG)
		level = "debug";

	int hh, mm, ss, ms;
#ifdef _WIN32
	SYSTEMTIME t;
	GetLocalTime(&t);
	hh = t.wHour;
	mm = t.wMinute;
	ss = t.wSecond;
	ms = t.wMilliseconds;
#else
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	struct tm tm;
	localtime_r(&ts.tv_sec, &tm);
	hh = tm.tm_hour;
	mm = tm.tm_min;
	ss = tm.tm_sec;
	ms = (int)(ts.tv_nsec / 1000000);
#endif
	char line[2200];
	snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d [%s] %s\n", hh, mm, ss,
		 ms, level, msg);

	SDL_AtomicLock(&log_lock);
	if (log_file) {
		fputs(line, log_file);
		fflush(log_file);
	}
	SDL_AtomicUnlock(&log_lock);

#ifdef _WIN32
	OutputDebugStringA(line);
#else
	fputs(line, stderr);
#endif
}
