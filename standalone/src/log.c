#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <windows.h>

static INIT_ONCE log_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION log_lock;
static FILE *log_file;
static wchar_t log_file_path[MAX_PATH];

static BOOL CALLBACK init_lock(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
	(void)once;
	(void)param;
	(void)ctx;
	InitializeCriticalSection(&log_lock);
	return TRUE;
}

void log_open(const wchar_t *path)
{
	InitOnceExecuteOnce(&log_once, init_lock, NULL, NULL);
	EnterCriticalSection(&log_lock);
	if (log_file)
		fclose(log_file);
	log_file = _wfopen(path, L"w");
	wcsncpy(log_file_path, path, MAX_PATH - 1);
	LeaveCriticalSection(&log_lock);
}

void log_close(void)
{
	InitOnceExecuteOnce(&log_once, init_lock, NULL, NULL);
	EnterCriticalSection(&log_lock);
	if (log_file)
		fclose(log_file);
	log_file = NULL;
	LeaveCriticalSection(&log_lock);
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

	SYSTEMTIME t;
	GetLocalTime(&t);
	char line[2200];
	snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d [%s] %s\n", t.wHour,
		 t.wMinute, t.wSecond, t.wMilliseconds, level, msg);

	InitOnceExecuteOnce(&log_once, init_lock, NULL, NULL);
	EnterCriticalSection(&log_lock);
	if (log_file) {
		fputs(line, log_file);
		fflush(log_file);
	}
	LeaveCriticalSection(&log_lock);

	OutputDebugStringA(line);
}
