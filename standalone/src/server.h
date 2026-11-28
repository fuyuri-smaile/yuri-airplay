#pragma once

#include <stdbool.h>

#include <libavutil/frame.h>

enum server_status {
	SERVER_STOPPED,
	SERVER_RUNNING,
	SERVER_ERR_BONJOUR, /* Apple Bonjour (dnssd.dll) missing */
	SERVER_ERR_BONJOUR_STOPPED, /* installed, but its service isn't running */
	SERVER_ERR_START,   /* port in use or other startup failure */
};

/* Called from UxPlay's network threads. */
struct server_events {
	void *opaque;
	void (*connections)(void *opaque, int open_connections);
	/* frame is YUV420P/NV12 and now owned by the callee */
	void (*video_frame)(void *opaque, AVFrame *frame);
	void (*video_reset)(void *opaque);
	/* interleaved float32 stereo */
	void (*audio)(void *opaque, const float *pcm, int frames,
		      int sample_rate);
	/* linear gain requested by the sender's volume control */
	void (*volume)(void *opaque, float gain);
};

struct server_config {
	int id;         /* receiver number (1-based), used in log lines */
	char name[256]; /* UTF-8 */
	char mac[18];
	int width; /* 0 = device native */
	int height;
	int fps;
	int port_offset; /* added to every port so receivers can coexist */
};

struct server;

struct server *server_create(const struct server_events *events);
void server_destroy(struct server *srv);

enum server_status server_start(struct server *srv,
				const struct server_config *cfg);
void server_stop(struct server *srv);
