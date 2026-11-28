#pragma once

#include <util/base.h>

#include <wchar.h>

/* Opens (truncates) the log file. Safe to call blog() before this. */
void log_open(const wchar_t *path);
void log_close(void);
const wchar_t *log_path(void);
