/*
 * AirPlay mirroring server: UxPlay's raop library plus FFmpeg decoding.
 * Same protocol setup as the OBS plugin (src/airplay-source.c), but the
 * decoded pictures and PCM go to the application instead of an OBS source.
 */

#include "server.h"
#include "h264-decoder.h"
#include "log.h"
#include "audio-decoder.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>
#include <windows.h>

#include "raop.h"
#include "dnssd.h"
#include "stream.h"
#include "logger.h"

/* Fixed ports so the firewall rule (or prompt) covers them.
 * TCP: mirror data, RTSP/http. UDP: timing, control, audio data.
 * Additional receivers add server_config.port_offset to each. */
#define AIRPLAY_TCP_MIRROR 7100
#define AIRPLAY_TCP_RTSP 7000
#define AIRPLAY_UDP_TIMING 7011
#define AIRPLAY_UDP_CONTROL 6001
#define AIRPLAY_UDP_DATA 6000

#define DNSSD_ERR_SERVICE_NOT_RUNNING (-65563)

#define MAX_VIDEO_PACKET_SIZE (32 * 1024 * 1024)
#define MAX_AUDIO_PACKET_SIZE (1024 * 1024)
#define MAX_AUDIO_FRAMES_PER_PACKET 8192

struct server {
	struct server_events ev;
	int id; /* receiver number, tags log lines */

	raop_t *raop;
	dnssd_t *dnssd;
	bool dnssd_raop_registered;
	bool dnssd_airplay_registered;

	struct h264_decoder *vdec;
	struct audio_decoder *adec;
	CRITICAL_SECTION video_lock;
	CRITICAL_SECTION audio_lock;

	volatile LONG open_connections;
	volatile LONG stopping;

	/* S16 -> float conversion buffer for uncompressed (ct=1) audio */
	float *pcm;
	size_t pcm_frames;

	int video_frames;
	int audio_pkts;
	bool warned_h265;
	bool warned_no_adec;
	bool warned_audio_ct;
	bool audio_logged;
};

static bool is_stopping(struct server *srv)
{
	return !srv || InterlockedCompareExchange(&srv->stopping, 0, 0) != 0;
}

static void slog(struct server *srv, int level, const char *format, ...)
{
	char msg[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(msg, sizeof(msg), format, args);
	va_end(args);
	blog(level, "[server %d] %s", srv ? srv->id : 0, msg);
}

/* ---------- UxPlay callbacks ---------- */

static void cb_conn_init(void *cls)
{
	struct server *srv = cls;
	if (is_stopping(srv))
		return;

	LONG open = InterlockedIncrement(&srv->open_connections);
	EnterCriticalSection(&srv->audio_lock);
	srv->audio_pkts = 0;
	srv->audio_logged = false;
	LeaveCriticalSection(&srv->audio_lock);

	slog(srv, LOG_INFO, "connection init (open: %ld)", open);
	srv->ev.connections(srv->ev.opaque, (int)open);
}

static void cb_conn_destroy(void *cls)
{
	struct server *srv = cls;
	if (!srv)
		return;

	LONG open = InterlockedDecrement(&srv->open_connections);
	if (open < 0) {
		InterlockedExchange(&srv->open_connections, 0);
		open = 0;
	}
	slog(srv, LOG_INFO, "connection destroy (open: %ld)", open);
	if (!is_stopping(srv))
		srv->ev.connections(srv->ev.opaque, (int)open);
}

static void cb_conn_reset(void *cls, int reason)
{
	struct server *srv = cls;
	if (is_stopping(srv))
		return;
	slog(srv, LOG_WARNING, "connection reset (reason=%d)", reason);
	srv->ev.video_reset(srv->ev.opaque);
}

static void cb_conn_teardown(void *cls, bool *t96, bool *t110)
{
	struct server *srv = cls;
	if (t96 && t110)
		slog(srv, LOG_INFO, "teardown (audio=%d video=%d)",
		     (int)*t96, (int)*t110);
}

static void cb_conn_feedback(void *cls)
{
	(void)cls; /* client keep-alive, ~2s interval */
}

static void cb_video_process(void *cls, raop_ntp_t *ntp,
			     video_decode_struct *data)
{
	(void)ntp;
	struct server *srv = cls;
	if (is_stopping(srv) || !data || !data->data || data->data_len <= 0 ||
	    data->data_len > MAX_VIDEO_PACKET_SIZE)
		return;

	EnterCriticalSection(&srv->video_lock);
	if (is_stopping(srv) || !srv->vdec) {
		LeaveCriticalSection(&srv->video_lock);
		return;
	}

	if (data->is_h265) {
		if (!srv->warned_h265) {
			srv->warned_h265 = true;
			slog(srv, LOG_ERROR, "H.265 video not supported");
		}
		LeaveCriticalSection(&srv->video_lock);
		return;
	}

	AVFrame *frame = h264_decoder_decode(srv->vdec, data->data,
					     (size_t)data->data_len);
	if (frame) {
		if (srv->video_frames++ == 0)
			slog(srv, LOG_INFO, "first video frame %dx%d",
			     frame->width, frame->height);
		srv->ev.video_frame(srv->ev.opaque, frame);
	}
	LeaveCriticalSection(&srv->video_lock);
}

static void cb_video_pause(void *cls) { (void)cls; }
static void cb_video_resume(void *cls) { (void)cls; }

static void cb_video_reset(void *cls, reset_type_t reset_type)
{
	struct server *srv = cls;
	if (is_stopping(srv))
		return;
	slog(srv, LOG_INFO, "video reset (type=%d)", (int)reset_type);

	EnterCriticalSection(&srv->video_lock);
	h264_decoder_reset(srv->vdec);
	LeaveCriticalSection(&srv->video_lock);

	srv->ev.video_reset(srv->ev.opaque);
}

static int cb_video_set_codec(void *cls, video_codec_t codec)
{
	struct server *srv = cls;
	if (codec == VIDEO_CODEC_H264)
		return 0;
	/* refuse H.265 so the client falls back to H.264 */
	slog(srv, LOG_WARNING, "client offered codec %d, requesting H.264",
	     (int)codec);
	return -1;
}

static const float *s16_to_float(struct server *srv, const uint8_t *data,
				 size_t frames)
{
	if (frames > srv->pcm_frames) {
		float *tmp = realloc(srv->pcm, frames * 2 * sizeof(float));
		if (!tmp)
			return NULL;
		srv->pcm = tmp;
		srv->pcm_frames = frames;
	}
	const int16_t *in = (const int16_t *)data;
	for (size_t i = 0; i < frames * 2; i++)
		srv->pcm[i] = (float)in[i] / 32768.0f;
	return srv->pcm;
}

static void cb_audio_process(void *cls, raop_ntp_t *ntp,
			     audio_decode_struct *data)
{
	(void)ntp;
	struct server *srv = cls;
	if (is_stopping(srv) || !data || !data->data || data->data_len <= 0 ||
	    data->data_len > MAX_AUDIO_PACKET_SIZE)
		return;

	EnterCriticalSection(&srv->audio_lock);
	if (is_stopping(srv))
		goto done;
	srv->audio_pkts++;

	const float *pcm = NULL;
	int frames = 0;
	int rate = 0;

	if (data->ct == 1) {
		/* Raw PCM S16LE 44100 stereo */
		frames = data->data_len / 4;
		rate = 44100;
		pcm = s16_to_float(srv, data->data, (size_t)frames);
	} else {
		if (!srv->adec) {
			if (!srv->warned_no_adec) {
				srv->warned_no_adec = true;
				slog(srv, LOG_ERROR,
				     "audio decoder missing - no audio");
			}
			goto done;
		}
		if (!audio_decoder_set_format(srv->adec, data->ct)) {
			if (!srv->warned_audio_ct) {
				srv->warned_audio_ct = true;
				slog(srv, LOG_ERROR, "cannot decode audio ct=%u",
				     data->ct);
			}
			goto done;
		}

		struct decoded_audio audio = {0};
		if (!audio_decoder_decode(srv->adec, data->data,
					  (size_t)data->data_len, 0, &audio) ||
		    audio.channels != 2)
			goto done;

		pcm = (const float *)audio.data;
		frames = audio.samples;
		rate = audio.sample_rate;
	}

	if (!pcm || frames <= 0 || frames > MAX_AUDIO_FRAMES_PER_PACKET ||
	    rate < 8000 || rate > 192000)
		goto done;

	if (!srv->audio_logged) {
		srv->audio_logged = true;
		slog(srv, LOG_INFO, "audio flowing: ct=%u %d Hz, %d frames/pkt",
		     data->ct, rate, frames);
	}

	srv->ev.audio(srv->ev.opaque, pcm, frames, rate);

done:
	LeaveCriticalSection(&srv->audio_lock);
}

static void cb_audio_flush(void *cls) { (void)cls; }
static void cb_video_flush(void *cls) { (void)cls; }

static void cb_audio_set_volume(void *cls, float volume)
{
	/* AirPlay volume is in dB: 0 = full, -30 = quietest, -144 = mute */
	struct server *srv = cls;
	if (is_stopping(srv))
		return;
	float gain = volume <= -144.0f ? 0.0f : powf(10.0f, volume / 20.0f);
	if (gain > 1.0f)
		gain = 1.0f;
	srv->ev.volume(srv->ev.opaque, gain);
}

static double cb_audio_set_client_volume(void *cls)
{
	(void)cls;
	return 0.0; /* dB attenuation: 0 = full volume */
}

static void cb_audio_set_metadata(void *cls, const void *b, int l)
{
	(void)cls;
	(void)b;
	(void)l;
}

static void cb_audio_get_format(void *cls, unsigned char *ct,
				unsigned short *spf, bool *usingScreen,
				bool *isMedia, uint64_t *audioFormat)
{
	/* Informational only; never write to *ct (the RTP layer uses it). */
	struct server *srv = cls;
	if (!ct || !spf || !usingScreen || !isMedia || !audioFormat)
		return;
	slog(srv, LOG_INFO,
	     "audio format: ct=%u spf=%u usingScreen=%d isMedia=%d",
	     *ct, *spf, (int)*usingScreen, (int)*isMedia);
}

static void cb_video_report_size(void *cls, float *ws, float *hs, float *w,
				 float *h)
{
	struct server *srv = cls;
	if (ws && hs && w && h)
		slog(srv, LOG_INFO, "video size: %.0fx%.0f (source) %.0fx%.0f",
		     *ws, *hs, *w, *h);
}

static void cb_log(void *cls, int level, const char *msg)
{
	struct server *srv = cls;
	if (!msg)
		return;
	int lvl = LOG_DEBUG;
	if (level <= LOGGER_ERR)
		lvl = LOG_ERROR;
	else if (level <= LOGGER_WARNING)
		lvl = LOG_WARNING;
	else if (level <= LOGGER_INFO)
		lvl = LOG_INFO;
	blog(lvl, "[uxplay %d] %s", srv ? srv->id : 0, msg);
}

/* ---------- Lifecycle ---------- */

struct server *server_create(const struct server_events *events)
{
	struct server *srv = calloc(1, sizeof(*srv));
	if (!srv)
		return NULL;

	srv->ev = *events;
	InitializeCriticalSection(&srv->video_lock);
	InitializeCriticalSection(&srv->audio_lock);

	srv->vdec = h264_decoder_create();
	srv->adec = audio_decoder_create();
	if (!srv->vdec)
		slog(srv, LOG_ERROR, "video decoder create failed");
	if (!srv->adec)
		slog(srv, LOG_ERROR, "audio decoder create failed");
	return srv;
}

void server_destroy(struct server *srv)
{
	if (!srv)
		return;
	server_stop(srv);
	h264_decoder_destroy(srv->vdec);
	audio_decoder_destroy(srv->adec);
	DeleteCriticalSection(&srv->video_lock);
	DeleteCriticalSection(&srv->audio_lock);
	free(srv->pcm);
	free(srv);
}

static void parse_hw_addr(const char *str, char *hw, int *hw_len)
{
	*hw_len = 0;
	for (size_t i = 0; i < strlen(str) && *hw_len < 6; i += 3)
		hw[(*hw_len)++] = (char)strtol(str + i, NULL, 16);
}

enum server_status server_start(struct server *srv,
				const struct server_config *cfg)
{
	if (!srv || srv->raop)
		return SERVER_ERR_START;

	srv->id = cfg->id;
	InterlockedExchange(&srv->stopping, 0);
	InterlockedExchange(&srv->open_connections, 0);
	srv->video_frames = 0;

	raop_callbacks_t cbs;
	memset(&cbs, 0, sizeof(cbs));
	cbs.cls = srv;
	cbs.conn_init = cb_conn_init;
	cbs.conn_destroy = cb_conn_destroy;
	cbs.conn_reset = cb_conn_reset;
	cbs.conn_teardown = cb_conn_teardown;
	cbs.conn_feedback = cb_conn_feedback;
	cbs.audio_process = cb_audio_process;
	cbs.video_process = cb_video_process;
	cbs.video_pause = cb_video_pause;
	cbs.video_resume = cb_video_resume;
	cbs.video_reset = cb_video_reset;
	cbs.video_set_codec = cb_video_set_codec;
	cbs.audio_flush = cb_audio_flush;
	cbs.video_flush = cb_video_flush;
	cbs.audio_set_volume = cb_audio_set_volume;
	cbs.audio_set_client_volume = cb_audio_set_client_volume;
	cbs.audio_get_format = cb_audio_get_format;
	cbs.video_report_size = cb_video_report_size;
	cbs.audio_set_metadata = cb_audio_set_metadata;

	srv->raop = raop_init(&cbs);
	if (!srv->raop) {
		slog(srv, LOG_ERROR, "raop_init failed");
		return SERVER_ERR_START;
	}
	raop_set_log_callback(srv->raop, cb_log, srv);
	raop_set_log_level(srv->raop, LOGGER_INFO);

	/* nohold=1: a new client takes over from the connected one.
	 * keyfile="": ephemeral pairing key (must not be NULL) */
	if (raop_init2(srv->raop, 1, cfg->mac, "") != 0) {
		slog(srv, LOG_ERROR, "raop_init2 failed");
		/* raop_destroy asserts on a NULL httpd before init2 succeeds */
		free(srv->raop);
		srv->raop = NULL;
		return SERVER_ERR_START;
	}

	if (cfg->width > 0 && cfg->height > 0) {
		raop_set_plist(srv->raop, "width", cfg->width);
		raop_set_plist(srv->raop, "height", cfg->height);
	}
	if (cfg->fps > 0) {
		raop_set_plist(srv->raop, "refreshRate", cfg->fps);
		raop_set_plist(srv->raop, "maxFPS", cfg->fps);
	}

	unsigned short off = (unsigned short)cfg->port_offset;
	unsigned short tcp[2] = {AIRPLAY_TCP_MIRROR + off,
				 AIRPLAY_TCP_RTSP + off};
	unsigned short udp[3] = {AIRPLAY_UDP_TIMING + off,
				 AIRPLAY_UDP_CONTROL + off,
				 AIRPLAY_UDP_DATA + off};
	raop_set_tcp_ports(srv->raop, tcp);
	raop_set_udp_ports(srv->raop, udp);

	unsigned short port = raop_get_port(srv->raop);
	int ret = raop_start_httpd(srv->raop, &port);
	if (ret < 0) {
		slog(srv, LOG_WARNING,
		     "port %d busy, retrying with a dynamic port", port);
		port = 0;
		ret = raop_start_httpd(srv->raop, &port);
	}
	if (ret < 0) {
		slog(srv, LOG_ERROR, "raop_start_httpd failed: %d", ret);
		raop_destroy(srv->raop);
		srv->raop = NULL;
		return SERVER_ERR_START;
	}
	raop_set_port(srv->raop, port);
	slog(srv, LOG_INFO, "httpd listening on port %d", port);

	/* Give the httpd thread a moment to stabilize */
	Sleep(100);

	char hw[6];
	int hw_len = 0;
	parse_hw_addr(cfg->mac, hw, &hw_len);

	int err = 0;
	srv->dnssd = dnssd_init(cfg->name, (int)strlen(cfg->name), hw, hw_len,
				&err, 0 /* no pin/password */);
	if (err || !srv->dnssd) {
		slog(srv, LOG_ERROR, "dnssd_init failed (err=%d)", err);
		if (srv->dnssd) {
			dnssd_destroy(srv->dnssd);
			srv->dnssd = NULL;
		}
		raop_destroy(srv->raop);
		srv->raop = NULL;
		return (err == DNSSD_ERROR_LIBNOTFOUND ||
			err == DNSSD_ERROR_PROCNOTFOUND)
			       ? SERVER_ERR_BONJOUR
			       : SERVER_ERR_START;
	}

	raop_set_dnssd(srv->raop, srv->dnssd);

	int raop_reg = dnssd_register_raop(srv->dnssd, port);
	srv->dnssd_raop_registered = raop_reg == 0;
	/* the airplay service must point at the same httpd port */
	int airplay_reg = dnssd_register_airplay(srv->dnssd, port);
	srv->dnssd_airplay_registered = airplay_reg == 0;
	if (!srv->dnssd_raop_registered || !srv->dnssd_airplay_registered) {
		slog(srv, LOG_ERROR,
		     "Bonjour registration failed (raop=%d airplay=%d)",
		     raop_reg, airplay_reg);
		server_stop(srv);
		/* kDNSServiceErr_ServiceNotRunning: dnssd.dll is there but the
		 * "Bonjour Service" (mDNSResponder) is stopped or crashed */
		if (raop_reg == DNSSD_ERR_SERVICE_NOT_RUNNING ||
		    airplay_reg == DNSSD_ERR_SERVICE_NOT_RUNNING)
			return SERVER_ERR_BONJOUR_STOPPED;
		return SERVER_ERR_BONJOUR;
	}

	slog(srv, LOG_INFO, "started: '%s' port=%d id=%s", cfg->name, port,
	     cfg->mac);
	return SERVER_RUNNING;
}

void server_stop(struct server *srv)
{
	if (!srv)
		return;

	InterlockedExchange(&srv->stopping, 1);

	/* Join HTTP/RTP threads before unregistering Bonjour: request
	 * handlers can read dnssd data that unregistering releases. */
	if (srv->raop)
		raop_stop_httpd(srv->raop);

	if (srv->dnssd && srv->dnssd_raop_registered) {
		dnssd_unregister_raop(srv->dnssd);
		srv->dnssd_raop_registered = false;
	}
	if (srv->dnssd && srv->dnssd_airplay_registered) {
		dnssd_unregister_airplay(srv->dnssd);
		srv->dnssd_airplay_registered = false;
	}
	if (srv->raop) {
		raop_destroy(srv->raop);
		srv->raop = NULL;
	}
	if (srv->dnssd) {
		dnssd_destroy(srv->dnssd);
		srv->dnssd = NULL;
	}

	EnterCriticalSection(&srv->video_lock);
	h264_decoder_reset(srv->vdec);
	LeaveCriticalSection(&srv->video_lock);
	InterlockedExchange(&srv->open_connections, 0);
}
