#pragma once

/* Stand-in for libobs' util/base.h so the plugin's shared sources
 * (src/audio-decoder.c) build without OBS. blog() is implemented in
 * standalone/src/log.c and writes to the receiver's log file. */

#define LOG_ERROR 100
#define LOG_WARNING 200
#define LOG_INFO 300
#define LOG_DEBUG 400

void blog(int log_level, const char *format, ...);
