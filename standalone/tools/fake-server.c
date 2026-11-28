/*
 * Test double for src/server.c, used by the airplay-receiver-selftest
 * target. Instead of AirPlay it plays an Annex-B H.264 file (with access
 * unit delimiters, e.g. ffmpeg -bsf:v h264_metadata=aud=insert) at 60 fps
 * plus a 440 Hz tone, through the same callbacks the real server uses.
 *
 *   AIRPLAY_SELFTEST_FILE     path to the .h264 file for receiver 1
 *   AIRPLAY_SELFTEST_FILE2    same for receiver 2 (unset: it just waits)
 *   AIRPLAY_SELFTEST_SECONDS  disconnect after this long (default: never)
 */

#include "server.h"
#include "h264-decoder.h"
#include "log.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <windows.h>

#define FPS 60
#define RATE 44100
#define SAMPLES_PER_FRAME (RATE / FPS)

struct server {
	struct server_events ev;
	int index; /* creation order = receiver number - 1 */
	HANDLE thread;
	volatile LONG stop;
	uint8_t *data;
	size_t size;
	int seconds;
};

static volatile LONG instances;

struct server *server_create(const struct server_events *events)
{
	struct server *srv = calloc(1, sizeof(*srv));
	if (srv) {
		srv->ev = *events;
		srv->index = (int)InterlockedIncrement(&instances) - 1;
	}
	return srv;
}

void server_destroy(struct server *srv)
{
	server_stop(srv);
	free(srv);
}

/* Offset of the next access unit delimiter (NAL type 9) at or after from. */
static size_t next_au(const uint8_t *d, size_t size, size_t from)
{
	for (size_t i = from; i + 3 < size; i++) {
		if (d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1 &&
		    (d[i + 3] & 0x1f) == 9)
			return (i > 0 && d[i - 1] == 0) ? i - 1 : i;
	}
	return size;
}

static DWORD WINAPI play(LPVOID param)
{
	struct server *srv = param;
	struct h264_decoder *dec = h264_decoder_create();
	static float tone[SAMPLES_PER_FRAME * 2];
	double phase = 0.0;
	const double step = 2.0 * 3.14159265358979 * 440.0 / RATE;

	LARGE_INTEGER freq, start, now;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&start);

	srv->ev.connections(srv->ev.opaque, 1);

	size_t pos = next_au(srv->data, srv->size, 0);
	long frame_no = 0;
	while (!InterlockedCompareExchange(&srv->stop, 0, 0)) {
		if (srv->seconds > 0 && frame_no >= (long)srv->seconds * FPS)
			break;

		size_t end = next_au(srv->data, srv->size, pos + 4);
		AVFrame *frame = h264_decoder_decode(dec, srv->data + pos,
						     end - pos);
		if (frame)
			srv->ev.video_frame(srv->ev.opaque, frame);
		pos = end < srv->size ? end : next_au(srv->data, srv->size, 0);

		for (int i = 0; i < SAMPLES_PER_FRAME; i++) {
			float s = 0.15f * (float)sin(phase);
			tone[2 * i] = tone[2 * i + 1] = s;
			phase += step;
			if (phase > 6.283185307179586)
				phase -= 6.283185307179586;
		}
		srv->ev.audio(srv->ev.opaque, tone, SAMPLES_PER_FRAME, RATE);

		frame_no++;
		QueryPerformanceCounter(&now);
		double due = (double)frame_no / FPS;
		double elapsed = (double)(now.QuadPart - start.QuadPart) /
				 (double)freq.QuadPart;
		if (due > elapsed)
			Sleep((DWORD)((due - elapsed) * 1000.0));
	}

	blog(LOG_INFO, "[selftest %d] played %ld frames", srv->index + 1,
	     frame_no);
	srv->ev.connections(srv->ev.opaque, 0);
	h264_decoder_destroy(dec);
	return 0;
}

enum server_status server_start(struct server *srv,
				const struct server_config *cfg)
{
	const char *path = getenv(srv->index == 0 ? "AIRPLAY_SELFTEST_FILE"
						   : "AIRPLAY_SELFTEST_FILE2");
	const char *secs = getenv("AIRPLAY_SELFTEST_SECONDS");
	srv->seconds = secs ? atoi(secs) : 0;
	blog(LOG_INFO, "[selftest %d] '%s' port offset %d", srv->index + 1,
	     cfg->name, cfg->port_offset);

	if (!path && srv->index > 0)
		return SERVER_RUNNING; /* an idle receiver nobody connects to */

	FILE *f = path ? fopen(path, "rb") : NULL;
	if (!f) {
		blog(LOG_ERROR, "[selftest %d] cannot open test file",
		     srv->index + 1);
		return SERVER_ERR_START;
	}
	fseek(f, 0, SEEK_END);
	srv->size = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	free(srv->data);
	srv->data = malloc(srv->size);
	if (!srv->data || fread(srv->data, 1, srv->size, f) != srv->size) {
		fclose(f);
		return SERVER_ERR_START;
	}
	fclose(f);

	InterlockedExchange(&srv->stop, 0);
	srv->thread = CreateThread(NULL, 0, play, srv, 0, NULL);
	blog(LOG_INFO, "[selftest %d] playing %s (%zu bytes)", srv->index + 1,
	     path, srv->size);
	return srv->thread ? SERVER_RUNNING : SERVER_ERR_START;
}

void server_stop(struct server *srv)
{
	if (!srv || !srv->thread)
		return;
	InterlockedExchange(&srv->stop, 1);
	WaitForSingleObject(srv->thread, INFINITE);
	CloseHandle(srv->thread);
	srv->thread = NULL;
}
