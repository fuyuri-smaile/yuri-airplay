/*
 * Yuri AirPlay for Windows - standalone program.
 *
 * Shows AirPlay screen mirroring from iPhone / iPad / Mac in a window and
 * plays its audio. The AirPlay side (UxPlay + FFmpeg) is the same pipeline
 * the OBS plugin uses; this file is the windows, renderers and audio output.
 *
 * An AirPlay receiver serves one mirroring device at a time, so mirroring
 * two devices at once runs two receivers (own name, device id and ports),
 * each in its own window. Window 1 is the main window: closing it while
 * receiving returns to the home page, closing the home page quits.
 */

#include <SDL.h>

#ifdef _WIN32
#include <SDL_syswm.h>
#endif

#include "platform.h"

#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>

#include <math.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <wctype.h>

#include "discord.h"
#include "home.h"
#include "log.h"
#include "overlay.h"
#include "resource.h"
#include "server.h"
#include "settings.h"
#include "ui-native.h"
#include "ui-strings.h"
#include "updater.h"

#ifndef _WIN32
#include "popup.h"
#include "text.h"
#endif

#ifdef AIRPLAY_SELFTEST
#define APP_NAME L"Yuri AirPlay [SELF-TEST]"
#else
#define APP_NAME L"Yuri AirPlay"
#endif
#define BONJOUR_URL L"https://support.apple.com/kb/DL999"

/* Discord Rich Presence (set at build time, see CMakeLists.txt).
 * Without an application id the feature stays off. */
#ifndef DISCORD_CLIENT_ID
#define DISCORD_CLIENT_ID ""
#endif
#ifndef DISCORD_LARGE_IMAGE
#define DISCORD_LARGE_IMAGE "logo"
#endif
#ifndef DISCORD_BUTTON_URL
#define DISCORD_BUTTON_URL ""
#endif

/* Where in-app updates come from (empty = off), see updater.h */
#ifndef UPDATE_URL
#define UPDATE_URL ""
#endif

#define AUDIO_RATE 44100
#define AUDIO_CHANNELS 2
#define AUDIO_MAX_QUEUE_MS 250
#define CURSOR_HIDE_MS 2500
#define STATS_INTERVAL_MS 10000
#define BONJOUR_RETRY_MS 5000
/* UxPlay advertises "<12 hex>@<name>"; DNS-SD labels max out at 63 bytes */
#define MAX_NAME_UTF8 50
/* Receiver n listens on the base ports + n * PORT_OFFSET_STEP */
#define PORT_OFFSET_STEP 2
/* Where a new second window opens relative to the first */
#define CASCADE_OFFSET 48

enum menu_cmd {
	CMD_FULLSCREEN = 1,
	CMD_TOPMOST,
	CMD_MUTE,
	CMD_RENAME,
	CMD_RESTART,
	CMD_OPEN_LOG,
	CMD_GET_BONJOUR,
	CMD_EXIT,
	CMD_HOME,
	CMD_UPDATE,
	CMD_RES_BASE = 100,
	CMD_FPS_BASE = 200,
	CMD_LANG_BASE = 300,
	CMD_DEVICES_BASE = 400, /* + number of receivers */
};

static const struct {
	int width;
	int height;
	const wchar_t *label; /* NULL = localized "device native" */
} resolutions[] = {
	{0, 0, NULL},
	{1280, 720, L"1280 × 720 (720p)"},
	{1920, 1080, L"1920 × 1080 (1080p)"},
	{2560, 1440, L"2560 × 1440 (1440p)"},
	{3840, 2160, L"3840 × 2160 (4K)"},
};

static const int fps_options[] = {24, 30, 60, 120};

/* short labels for the home page; index 0 = localized "auto" */
static const wchar_t *const res_short_labels[] = {NULL, L"720p", L"1080p",
						  L"1440p", L"4K"};
static const wchar_t *const fps_labels[] = {L"24", L"30", L"60", L"120"};

/* indexed by enum ui_language; NULL = localized "automatic" */
static const wchar_t *language_labels[] = {NULL, L"English", L"ไทย"};

struct app;

/* One AirPlay receiver with its own window, picture and audio output. */
struct receiver {
	struct app *app;
	int index;

	/* window (NULL while this receiver is not in use) */
	SDL_Window *window;
	SDL_Renderer *renderer;
#ifdef _WIN32
	HWND hwnd;
#else
	struct popup popup; /* right-click menu, drawn in the window */
#endif
	Uint32 window_id;
	bool fullscreen;
	bool redraw;

	/* status screen */
	SDL_Texture *overlay_tex;
	uint32_t *overlay_pixels;
	int overlay_width;
	int overlay_height;
	bool overlay_dirty;

	struct server *server;
	enum server_status status;
	Uint32 last_retry; /* SDL ticks of the last server_start */
	SDL_atomic_t connections;

	/* video: newest decoded frame, handed over from the network thread */
	SDL_mutex *frame_lock;
	AVFrame *pending;
	SDL_atomic_t frame_event_queued;
	SDL_Texture *video_tex;
	int tex_width;
	int tex_height;
	Uint32 tex_format;
	SDL_YUV_CONVERSION_MODE tex_yuv_mode;
	bool streaming;
	int presented;
	Uint32 stats_since;

	/* audio: own output device, so Windows mixes the receivers.
	 * Written from the network thread under audio_lock. */
	SDL_mutex *audio_lock;
	SDL_AudioDeviceID audio_dev;
	SDL_AudioStream *resampler;
	int resampler_rate;
	float client_gain;
	SDL_atomic_t muted;
	float *audio_buf;
	size_t audio_buf_samples;
	Uint8 *resample_buf;
	int resample_buf_size;
};

struct app {
	const struct ui_strings *str;
	struct settings settings;

	Uint32 ev_frame;
	Uint32 ev_state;
	Uint32 ev_reset;
	Uint32 ev_update;

	struct receiver rx[MAX_RECEIVERS];

	bool cursor_hidden;
	Uint32 last_mouse_move;
	bool quit;

	/* home page, shown in window 1 before receiving starts */
	bool home;
	int hover;   /* enum home_control */
	int pressed; /* enum home_control */
	struct update_status update;
	wchar_t update_label[96];
	bool install_next; /* install as soon as the download is done */
	SDL_Cursor *hand_cursor;
	SDL_Cursor *arrow_cursor;

	/* Discord status: unix times for the "elapsed" counter */
	int64_t started_at;   /* program start */
	int64_t mirror_since; /* first device connected, 0 = none */
};

/* ---------- small helpers ---------- */

static void to_utf8(const wchar_t *in, char *out, int out_size)
{
	if (!WideCharToMultiByte(CP_UTF8, 0, in, -1, out, out_size, NULL, NULL))
		out[0] = 0;
}

static size_t utf8_len(const wchar_t *in)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, in, -1, NULL, 0, NULL, NULL);
	return n > 0 ? (size_t)n - 1 : 0;
}

/* Cut a UTF-8 string to at most max bytes without splitting a character. */
static void utf8_truncate(char *s, size_t max)
{
	size_t len = strlen(s);
	if (len <= max)
		return;
	len = max;
	while (len > 0 && ((unsigned char)s[len] & 0xc0) == 0x80)
		len--;
	s[len] = 0;
}

static void push_event(Uint32 type, int code)
{
	SDL_Event ev;
	SDL_zero(ev);
	ev.type = type;
	ev.user.code = code;
	SDL_PushEvent(&ev);
}

static bool is_muted(struct receiver *rx)
{
	return SDL_AtomicGet(&rx->muted) != 0;
}

static struct receiver *receiver_for_window(struct app *app, Uint32 window_id)
{
	for (int i = 0; i < MAX_RECEIVERS; i++)
		if (app->rx[i].window && app->rx[i].window_id == window_id)
			return &app->rx[i];
	return NULL;
}

static void update_title(struct receiver *rx)
{
	if (!rx->window)
		return;
	struct app *app = rx->app;
	if (app->home && rx->index == 0) {
		char utf8[256];
		to_utf8(APP_NAME, utf8, sizeof(utf8));
		SDL_SetWindowTitle(rx->window, utf8);
		return;
	}
	wchar_t title[256];
	_snwprintf(title, 255, L"%ls — %ls%ls", APP_NAME,
		   app->settings.name[rx->index],
		   is_muted(rx) ? app->str->muted_suffix : L"");
	title[255] = 0;
	char utf8[768];
	to_utf8(title, utf8, sizeof(utf8));
	SDL_SetWindowTitle(rx->window, utf8);
}

static void invalidate(struct receiver *rx)
{
	rx->overlay_dirty = true;
	rx->redraw = true;
}

/* ---------- callbacks from the AirPlay servers (network threads) ---------- */

static void on_connections(void *opaque, int open)
{
	struct receiver *rx = opaque;
	SDL_AtomicSet(&rx->connections, open);
	push_event(rx->app->ev_state, rx->index);
}

static void on_video_frame(void *opaque, AVFrame *frame)
{
	struct receiver *rx = opaque;
	SDL_LockMutex(rx->frame_lock);
	av_frame_free(&rx->pending); /* renderer fell behind: drop it */
	rx->pending = frame;
	SDL_UnlockMutex(rx->frame_lock);

	if (SDL_AtomicCAS(&rx->frame_event_queued, 0, 1))
		push_event(rx->app->ev_frame, rx->index);
}

static void on_video_reset(void *opaque)
{
	struct receiver *rx = opaque;
	push_event(rx->app->ev_reset, rx->index);
}

static bool ensure_audio_buf(struct receiver *rx, size_t samples)
{
	if (samples <= rx->audio_buf_samples)
		return true;
	float *tmp = realloc(rx->audio_buf, samples * sizeof(float));
	if (!tmp)
		return false;
	rx->audio_buf = tmp;
	rx->audio_buf_samples = samples;
	return true;
}

static void on_audio(void *opaque, const float *pcm, int frames,
		     int sample_rate)
{
	struct receiver *rx = opaque;
	SDL_LockMutex(rx->audio_lock);

	if (!rx->audio_dev || is_muted(rx) || rx->client_gain <= 0.0f)
		goto out;

	size_t samples = (size_t)frames * AUDIO_CHANNELS;
	if (!ensure_audio_buf(rx, samples))
		goto out;
	for (size_t i = 0; i < samples; i++)
		rx->audio_buf[i] = pcm[i] * rx->client_gain;

	const void *data = rx->audio_buf;
	int bytes = (int)(samples * sizeof(float));

	if (sample_rate != AUDIO_RATE) {
		if (!rx->resampler || rx->resampler_rate != sample_rate) {
			if (rx->resampler)
				SDL_FreeAudioStream(rx->resampler);
			rx->resampler = SDL_NewAudioStream(
				AUDIO_F32SYS, AUDIO_CHANNELS, sample_rate,
				AUDIO_F32SYS, AUDIO_CHANNELS, AUDIO_RATE);
			rx->resampler_rate = sample_rate;
			blog(LOG_INFO, "[audio %d] resampling %d -> %d Hz",
			     rx->index + 1, sample_rate, AUDIO_RATE);
		}
		if (!rx->resampler ||
		    SDL_AudioStreamPut(rx->resampler, data, bytes) != 0)
			goto out;

		int avail = SDL_AudioStreamAvailable(rx->resampler);
		if (avail > rx->resample_buf_size) {
			Uint8 *tmp = realloc(rx->resample_buf, (size_t)avail);
			if (!tmp)
				goto out;
			rx->resample_buf = tmp;
			rx->resample_buf_size = avail;
		}
		bytes = SDL_AudioStreamGet(rx->resampler, rx->resample_buf,
					   avail);
		if (bytes <= 0)
			goto out;
		data = rx->resample_buf;
	}

	/* Keep latency bounded: if the sender's clock runs ahead of the sound
	 * card, the queue grows; start over rather than drift out of sync. */
	const Uint32 max_queue =
		AUDIO_RATE * AUDIO_CHANNELS * sizeof(float) * AUDIO_MAX_QUEUE_MS / 1000;
	if (SDL_GetQueuedAudioSize(rx->audio_dev) > max_queue)
		SDL_ClearQueuedAudio(rx->audio_dev);

	SDL_QueueAudio(rx->audio_dev, data, (Uint32)bytes);

out:
	SDL_UnlockMutex(rx->audio_lock);
}

static void on_volume(void *opaque, float gain)
{
	struct receiver *rx = opaque;
	SDL_LockMutex(rx->audio_lock);
	rx->client_gain = gain;
	SDL_UnlockMutex(rx->audio_lock);
}

/* ---------- audio output (main thread) ---------- */

static void open_audio(struct receiver *rx)
{
	if (rx->audio_dev)
		return;

	SDL_AudioSpec want, have;
	SDL_zero(want);
	want.freq = AUDIO_RATE;
	want.format = AUDIO_F32SYS;
	want.channels = AUDIO_CHANNELS;
	want.samples = 512;

	/* No allowed changes: SDL converts to whatever the device needs. */
	SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	if (!dev) {
		blog(LOG_WARNING, "[audio %d] no output device: %s",
		     rx->index + 1, SDL_GetError());
		return;
	}
	SDL_PauseAudioDevice(dev, 0);

	SDL_LockMutex(rx->audio_lock);
	rx->audio_dev = dev;
	rx->client_gain = 1.0f;
	SDL_UnlockMutex(rx->audio_lock);
	blog(LOG_INFO, "[audio %d] output: %s", rx->index + 1,
	     SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "?");
}

static void close_audio(struct receiver *rx)
{
	SDL_LockMutex(rx->audio_lock);
	SDL_AudioDeviceID dev = rx->audio_dev;
	rx->audio_dev = 0;
	if (rx->resampler) {
		SDL_FreeAudioStream(rx->resampler);
		rx->resampler = NULL;
	}
	SDL_UnlockMutex(rx->audio_lock);
	if (dev)
		SDL_CloseAudioDevice(dev);
}

static void clear_audio(struct receiver *rx)
{
	SDL_LockMutex(rx->audio_lock);
	if (rx->audio_dev)
		SDL_ClearQueuedAudio(rx->audio_dev);
	if (rx->resampler)
		SDL_AudioStreamClear(rx->resampler);
	SDL_UnlockMutex(rx->audio_lock);
}

/* ---------- video ---------- */

static SDL_YUV_CONVERSION_MODE yuv_mode_for(const AVFrame *f)
{
	if (f->format == AV_PIX_FMT_YUVJ420P || f->color_range == AVCOL_RANGE_JPEG)
		return SDL_YUV_CONVERSION_JPEG;
	switch (f->colorspace) {
	case AVCOL_SPC_BT709:
		return SDL_YUV_CONVERSION_BT709;
	case AVCOL_SPC_BT470BG:
	case AVCOL_SPC_SMPTE170M:
		return SDL_YUV_CONVERSION_BT601;
	default:
		return SDL_YUV_CONVERSION_AUTOMATIC;
	}
}

static void upload_frame(struct receiver *rx, const AVFrame *f)
{
	Uint32 format = f->format == AV_PIX_FMT_NV12 ? SDL_PIXELFORMAT_NV12
						      : SDL_PIXELFORMAT_IYUV;
	SDL_YUV_CONVERSION_MODE mode = yuv_mode_for(f);

	if (!rx->video_tex || rx->tex_width != f->width ||
	    rx->tex_height != f->height || rx->tex_format != format ||
	    rx->tex_yuv_mode != mode) {
		if (rx->video_tex)
			SDL_DestroyTexture(rx->video_tex);
		/* Applies to textures created after this call */
		SDL_SetYUVConversionMode(mode);
		rx->video_tex = SDL_CreateTexture(rx->renderer, format,
						  SDL_TEXTUREACCESS_STREAMING,
						  f->width, f->height);
		if (!rx->video_tex) {
			blog(LOG_ERROR, "[video %d] texture %dx%d failed: %s",
			     rx->index + 1, f->width, f->height, SDL_GetError());
			return;
		}
		rx->tex_width = f->width;
		rx->tex_height = f->height;
		rx->tex_format = format;
		rx->tex_yuv_mode = mode;
		blog(LOG_INFO, "[video %d] %dx%d %s, yuv mode %d", rx->index + 1,
		     f->width, f->height,
		     format == SDL_PIXELFORMAT_NV12 ? "NV12" : "I420", (int)mode);
	}

	if (format == SDL_PIXELFORMAT_NV12)
		SDL_UpdateNVTexture(rx->video_tex, NULL, f->data[0],
				    f->linesize[0], f->data[1], f->linesize[1]);
	else
		SDL_UpdateYUVTexture(rx->video_tex, NULL, f->data[0],
				     f->linesize[0], f->data[1], f->linesize[1],
				     f->data[2], f->linesize[2]);
}

static void show_cursor(struct app *app)
{
	if (app->cursor_hidden) {
		SDL_ShowCursor(SDL_ENABLE);
		app->cursor_hidden = false;
	}
	app->last_mouse_move = SDL_GetTicks();
}

static void clear_video(struct receiver *rx)
{
	SDL_LockMutex(rx->frame_lock);
	av_frame_free(&rx->pending);
	SDL_UnlockMutex(rx->frame_lock);

	if (rx->video_tex) {
		SDL_DestroyTexture(rx->video_tex);
		rx->video_tex = NULL;
	}
	rx->streaming = false;
	rx->presented = 0;
	invalidate(rx);
	show_cursor(rx->app);
}

static void handle_frame_event(struct receiver *rx)
{
	SDL_AtomicSet(&rx->frame_event_queued, 0);

	SDL_LockMutex(rx->frame_lock);
	AVFrame *frame = rx->pending;
	rx->pending = NULL;
	SDL_UnlockMutex(rx->frame_lock);
	if (!frame)
		return;

	if (rx->renderer)
		upload_frame(rx, frame);
	av_frame_free(&frame);

	if (rx->video_tex) {
		if (!rx->streaming)
			rx->stats_since = SDL_GetTicks();
		rx->streaming = true;
		rx->redraw = true;
	}
}

/* ---------- status screen ---------- */

static void build_overlay_content(struct receiver *rx,
				  struct overlay_content *c, wchar_t *body,
				  size_t body_len)
{
	const struct ui_strings *s = rx->app->str;
	const wchar_t *name = rx->app->settings.name[rx->index];
	memset(c, 0, sizeof(*c));
	c->font = s->font;
	c->hint = s->hint;
	c->headline = name;

	switch (rx->status) {
	case SERVER_RUNNING:
		if (SDL_AtomicGet(&rx->connections) > 0) {
			c->status = s->status_connecting;
			break;
		}
		c->status = s->status_ready;
		_snwprintf(body, body_len - 1, s->ready_body_fmt, name);
		body[body_len - 1] = 0;
		c->body = body;
		c->note = s->ready_note;
		break;
	case SERVER_ERR_BONJOUR:
		c->status = s->status_error;
		c->status_is_error = true;
		c->headline = s->err_bonjour_title;
		c->body = s->err_bonjour_body;
		break;
	case SERVER_ERR_BONJOUR_STOPPED:
		c->status = s->status_error;
		c->status_is_error = true;
		c->headline = s->err_bonjour_stopped_title;
		c->body = s->err_bonjour_stopped_body;
		break;
	case SERVER_ERR_START:
		c->status = s->status_error;
		c->status_is_error = true;
		c->headline = s->err_start_title;
		c->body = s->err_start_body;
		break;
	default:
		c->status = s->status_starting;
		break;
	}
}

/* The update button's text, from the updater's current status. */
static void refresh_update(struct app *app)
{
	const struct ui_strings *s = app->str;
	wchar_t cur[24], ver[24];
	update_get(&app->update);
	MultiByteToWideChar(CP_UTF8, 0, APP_VERSION, -1, cur, 24);
	MultiByteToWideChar(CP_UTF8, 0, app->update.version, -1, ver, 24);

	wchar_t *out = app->update_label;
	int max = (int)SDL_arraysize(app->update_label) - 1;
	out[0] = 0;
	switch (app->update.state) {
	case UPDATE_OFF:
		break;
	case UPDATE_IDLE:
		_snwprintf(out, max, s->up_idle, cur);
		break;
	case UPDATE_CHECKING:
		_snwprintf(out, max, L"%ls", s->up_checking);
		break;
	case UPDATE_LATEST:
		_snwprintf(out, max, s->up_latest, cur);
		break;
	case UPDATE_AVAILABLE:
		_snwprintf(out, max, s->up_available, ver);
		break;
	case UPDATE_DOWNLOADING:
		_snwprintf(out, max, s->up_downloading, app->update.percent);
		break;
	case UPDATE_READY:
		_snwprintf(out, max, s->up_ready, ver);
		break;
	case UPDATE_INSTALLING:
	case UPDATE_QUIT:
		_snwprintf(out, max, L"%ls", s->up_installing);
		break;
	case UPDATE_CHECK_FAILED:
		_snwprintf(out, max, L"%ls", s->up_check_failed);
		break;
	case UPDATE_FAILED:
		_snwprintf(out, max, L"%ls", s->up_failed);
		break;
	}
	out[max] = 0;
}

static void on_update_changed(void *opaque)
{
	push_event(((struct app *)opaque)->ev_update, 0);
}

static void install_update(struct app *app)
{
	update_install(app->str == ui_strings_get(UI_LANG_THAI));
}

/* The update button was clicked: do the next step. */
static void advance_update(struct app *app)
{
	switch (app->update.state) {
	case UPDATE_IDLE:
	case UPDATE_LATEST:
	case UPDATE_CHECK_FAILED:
		update_check(false);
		break;
	case UPDATE_AVAILABLE:
	case UPDATE_FAILED:
		app->install_next = true;
		update_download();
		break;
	case UPDATE_READY:
		install_update(app);
		break;
	default: /* busy */
		break;
	}
}

static void handle_update_event(struct app *app)
{
	refresh_update(app);
	if (app->home)
		invalidate(&app->rx[0]);
	if (app->update.state == UPDATE_QUIT)
		app->quit = true;
	/* One click does it all, but never interrupt a running session: then
	 * the button waits on the home page. */
	else if (app->update.state == UPDATE_READY && app->install_next) {
		app->install_next = false;
		if (app->home)
			install_update(app);
	}
}

static void fill_home_state(struct app *app, struct home_state *st)
{
	const struct ui_strings *s = app->str;
	const struct settings *set = &app->settings;
	memset(st, 0, sizeof(*st));
	st->str = s;
	st->name[0] = set->name[0];
	st->name[1] = set->name[1];
	st->device = set->device;
	st->receivers = set->receivers;

	st->res_count = (int)SDL_arraysize(resolutions);
	st->res_index = -1;
	for (int i = 0; i < st->res_count; i++) {
		st->res_labels[i] = res_short_labels[i] ? res_short_labels[i]
							: s->home_auto;
		if (resolutions[i].width == set->width &&
		    resolutions[i].height == set->height)
			st->res_index = i;
	}
	st->fps_count = (int)SDL_arraysize(fps_options);
	st->fps_index = -1;
	for (int i = 0; i < st->fps_count; i++) {
		st->fps_labels[i] = fps_labels[i];
		if (fps_options[i] == set->fps)
			st->fps_index = i;
	}
	st->lang_count = (int)SDL_arraysize(language_labels);
	for (int i = 0; i < st->lang_count; i++)
		st->lang_labels[i] = language_labels[i] ? language_labels[i]
							: s->home_auto;
	st->language = set->language;
	st->topmost = set->topmost;
	st->show_home = set->show_home;
	st->discord = set->discord;

	refresh_update(app);
	enum update_state up = app->update.state;
	st->update_label = app->update_label[0] ? app->update_label : NULL;
	st->update_highlight = up == UPDATE_AVAILABLE || up == UPDATE_READY;
	st->update_clickable = up != UPDATE_CHECKING && up != UPDATE_DOWNLOADING &&
			       up != UPDATE_INSTALLING && up != UPDATE_QUIT;
	st->update_progress =
		up == UPDATE_DOWNLOADING ? app->update.percent / 100.0f : 0;
	st->hover = app->hover;
	st->pressed = app->pressed;
}

static void ensure_overlay(struct receiver *rx, int width, int height)
{
	if (rx->overlay_tex && !rx->overlay_dirty &&
	    rx->overlay_width == width && rx->overlay_height == height)
		return;

	if (rx->overlay_width != width || rx->overlay_height != height ||
	    !rx->overlay_pixels) {
		free(rx->overlay_pixels);
		rx->overlay_pixels = malloc((size_t)width * height * 4);
		if (rx->overlay_tex)
			SDL_DestroyTexture(rx->overlay_tex);
		rx->overlay_tex = SDL_CreateTexture(rx->renderer,
						    SDL_PIXELFORMAT_ARGB8888,
						    SDL_TEXTUREACCESS_STATIC,
						    width, height);
		rx->overlay_width = width;
		rx->overlay_height = height;
	}
	if (!rx->overlay_pixels || !rx->overlay_tex)
		return;

	bool ok;
	if (rx->app->home && rx->index == 0) {
		struct home_state st;
		fill_home_state(rx->app, &st);
		ok = home_render(rx->overlay_pixels, width, height, &st);
	} else {
		wchar_t body[1024];
		struct overlay_content content;
		build_overlay_content(rx, &content, body, 1024);
		ok = overlay_render(rx->overlay_pixels, width, height, &content);
	}
	if (ok)
		SDL_UpdateTexture(rx->overlay_tex, NULL, rx->overlay_pixels,
				  width * 4);
	rx->overlay_dirty = false;
}

static void log_stats(struct receiver *rx)
{
	Uint32 now = SDL_GetTicks();
	Uint32 elapsed = now - rx->stats_since;
	if (elapsed < STATS_INTERVAL_MS)
		return;
	blog(LOG_INFO, "[video %d] %.1f fps shown", rx->index + 1,
	     rx->presented * 1000.0 / elapsed);
	rx->presented = 0;
	rx->stats_since = now;
}

static void render(struct receiver *rx)
{
	if (!rx->renderer)
		return;

	int w = 0, h = 0;
	SDL_GetRendererOutputSize(rx->renderer, &w, &h);
	if (w <= 0 || h <= 0)
		return;

	SDL_SetRenderDrawColor(rx->renderer, 0, 0, 0, 255);
	SDL_RenderClear(rx->renderer);

	if (rx->streaming && rx->video_tex) {
		/* letterbox: fit the picture, keep its aspect ratio */
		double scale_w = (double)w / rx->tex_width;
		double scale_h = (double)h / rx->tex_height;
		double scale = scale_w < scale_h ? scale_w : scale_h;
		SDL_Rect dst;
		dst.w = (int)(rx->tex_width * scale + 0.5);
		dst.h = (int)(rx->tex_height * scale + 0.5);
		dst.x = (w - dst.w) / 2;
		dst.y = (h - dst.h) / 2;
		SDL_RenderCopy(rx->renderer, rx->video_tex, NULL, &dst);
		rx->presented++;
		log_stats(rx);
	} else {
		ensure_overlay(rx, w, h);
		if (rx->overlay_tex)
			SDL_RenderCopy(rx->renderer, rx->overlay_tex, NULL, NULL);
	}
#ifndef _WIN32
	popup_render(&rx->popup, rx->renderer);
#endif
	SDL_RenderPresent(rx->renderer);
}

/* ---------- AirPlay servers ---------- */

static void stop_receiver(struct receiver *rx)
{
	server_stop(rx->server);
	SDL_AtomicSet(&rx->connections, 0);
	clear_video(rx);
	clear_audio(rx);
	rx->status = SERVER_STOPPED;
}

static void make_config(struct receiver *rx, struct server_config *cfg)
{
	struct app *app = rx->app;
	memset(cfg, 0, sizeof(*cfg));
	cfg->id = rx->index + 1;
	to_utf8(app->settings.name[rx->index], cfg->name, sizeof(cfg->name));
	utf8_truncate(cfg->name, MAX_NAME_UTF8);
	memcpy(cfg->mac, app->settings.mac[rx->index], sizeof(cfg->mac));
	cfg->width = app->settings.width;
	cfg->height = app->settings.height;
	cfg->fps = app->settings.fps;
	cfg->port_offset = rx->index * PORT_OFFSET_STEP;
}

static void start_receiver(struct receiver *rx)
{
	/* Show "Starting…" while Bonjour registration runs */
	invalidate(rx);
	render(rx);
	open_audio(rx);

	struct server_config cfg;
	make_config(rx, &cfg);
	rx->status = server_start(rx->server, &cfg);
	rx->last_retry = SDL_GetTicks();
	update_title(rx);
	invalidate(rx);
}

/* While the Bonjour service is down, quietly try again every few seconds
 * (no "Starting…" flash) so the receiver comes back on its own. */
static void retry_stopped_bonjour(struct app *app)
{
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		struct receiver *rx = &app->rx[i];
		if (!rx->window || rx->status != SERVER_ERR_BONJOUR_STOPPED ||
		    SDL_GetTicks() - rx->last_retry < BONJOUR_RETRY_MS)
			continue;

		struct server_config cfg;
		make_config(rx, &cfg);
		rx->status = server_start(rx->server, &cfg);
		rx->last_retry = SDL_GetTicks();
		if (rx->status != SERVER_ERR_BONJOUR_STOPPED) {
			blog(LOG_INFO, "[server %d] Bonjour is back", i + 1);
			invalidate(rx);
		}
	}
}

static void restart_receiver(struct receiver *rx)
{
	if (!rx->window)
		return;
	stop_receiver(rx);
	start_receiver(rx);
}

static void restart_all(struct app *app)
{
	for (int i = 0; i < MAX_RECEIVERS; i++)
		if (app->rx[i].window)
			stop_receiver(&app->rx[i]);
	for (int i = 0; i < MAX_RECEIVERS; i++)
		if (app->rx[i].window)
			start_receiver(&app->rx[i]);
}

/* ---------- windows ---------- */

static bool on_some_display(const int *p)
{
	SDL_Point centre = {p[0] + p[2] / 2, p[1] + p[3] / 2};
	int n = SDL_GetNumVideoDisplays();
	for (int i = 0; i < n; i++) {
		SDL_Rect bounds;
		if (SDL_GetDisplayBounds(i, &bounds) == 0 &&
		    SDL_PointInRect(&centre, &bounds))
			return true;
	}
	return false;
}

/* Window shape (width / height) for the device picked on the home page. */
static float device_aspect(int device)
{
	switch (device) {
	case HOME_DEV_IPHONE:
		return 9.0f / 19.5f;
	case HOME_DEV_IPAD:
		return 4.0f / 3.0f;
	default:
		return 16.0f / 10.0f;
	}
}

static int display_at(int x, int y)
{
	SDL_Point p = {x, y};
	int n = SDL_GetNumVideoDisplays();
	for (int i = 0; i < n; i++) {
		SDL_Rect b;
		if (SDL_GetDisplayBounds(i, &b) == 0 && SDL_PointInRect(&p, &b))
			return i;
	}
	return 0;
}

/* Centres r on (cx, cy), kept inside the usable area of that display. */
static void place(SDL_Rect *r, int cx, int cy, const SDL_Rect *usable)
{
	r->x = cx - r->w / 2;
	r->y = cy - r->h / 2;
	if (r->x + r->w > usable->x + usable->w)
		r->x = usable->x + usable->w - r->w;
	if (r->y + r->h > usable->y + usable->h)
		r->y = usable->y + usable->h - r->h;
	if (r->x < usable->x)
		r->x = usable->x;
	if (r->y < usable->y)
		r->y = usable->y;
}

/* Home page window: the design size scaled for the display's DPI. */
static SDL_Rect home_rect(int cx, int cy)
{
	int display = display_at(cx, cy);
	SDL_Rect usable = {0, 0, 1920, 1040};
	SDL_GetDisplayUsableBounds(display, &usable);
	float dpi = 96;
	if (SDL_GetDisplayDPI(display, &dpi, NULL, NULL) != 0 || dpi < 48)
		dpi = 96;
	float scale = dpi / 96;
	float fit_w = usable.w * 0.92f / HOME_DESIGN_W;
	float fit_h = usable.h * 0.92f / HOME_DESIGN_H;
	if (scale > fit_w)
		scale = fit_w;
	if (scale > fit_h)
		scale = fit_h;
	SDL_Rect r;
	r.w = (int)(HOME_DESIGN_W * scale + 0.5f);
	r.h = (int)(HOME_DESIGN_H * scale + 0.5f);
	place(&r, cx, cy, &usable);
	return r;
}

static SDL_Rect initial_rect(struct receiver *rx)
{
	struct app *app = rx->app;
	SDL_Rect usable = {0, 0, 1920, 1040};
	SDL_GetDisplayUsableBounds(0, &usable);

	if (app->home && rx->index == 0)
		return home_rect(usable.x + usable.w / 2,
				 usable.y + usable.h / 2);

	/* Default size for the chosen device's shape */
	float aspect = device_aspect(app->settings.device);
	SDL_Rect r;
	if (aspect < 1) {
		r.h = usable.h * 82 / 100;
		r.w = (int)(r.h * aspect);
	} else {
		r.w = usable.w * 3 / 5;
		r.h = (int)(r.w / aspect);
		if (r.h > usable.h * 85 / 100) {
			r.h = usable.h * 85 / 100;
			r.w = (int)(r.h * aspect);
		}
	}
	place(&r, usable.x + usable.w / 2, usable.y + usable.h / 2, &usable);

	/* A saved window is kept if it still has this device's shape,
	 * otherwise the new shape opens where the old window was. */
	const int *saved = app->settings.position[rx->index];
	if (app->settings.has_position[rx->index] && on_some_display(saved)) {
		float saved_aspect = (float)saved[2] / saved[3];
		if (fabsf(saved_aspect / aspect - 1) < 0.15f) {
			SDL_Rect s = {saved[0], saved[1], saved[2], saved[3]};
			return s;
		}
		int cx = saved[0] + saved[2] / 2, cy = saved[1] + saved[3] / 2;
		SDL_GetDisplayUsableBounds(display_at(cx, cy), &usable);
		place(&r, cx, cy, &usable);
		return r;
	}

	/* Cascade later windows from the main one */
	struct receiver *first = &app->rx[0];
	if (rx->index > 0 && first->window && !first->fullscreen) {
		int x, y;
		SDL_GetWindowPosition(first->window, &x, &y);
		SDL_GetWindowSize(first->window, &r.w, &r.h);
		r.x = x + CASCADE_OFFSET * rx->index;
		r.y = y + CASCADE_OFFSET * rx->index;
	}
	return r;
}

static void save_position(struct receiver *rx)
{
	if (rx->app->home && rx->index == 0)
		return; /* the home page has its own size */
	if (!rx->window || rx->fullscreen ||
	    (SDL_GetWindowFlags(rx->window) &
	     (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)))
		return;
	int *p = rx->app->settings.position[rx->index];
	SDL_GetWindowPosition(rx->window, &p[0], &p[1]);
	SDL_GetWindowSize(rx->window, &p[2], &p[3]);
	rx->app->settings.has_position[rx->index] = true;
}

static bool open_window(struct receiver *rx)
{
	struct app *app = rx->app;
	SDL_Rect r = initial_rect(rx);

	rx->window = SDL_CreateWindow("Yuri AirPlay", r.x, r.y, r.w, r.h,
				      SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
	if (!rx->window)
		return false;
	SDL_SetWindowMinimumSize(rx->window, 320, 180);
	rx->window_id = SDL_GetWindowID(rx->window);

	rx->renderer = SDL_CreateRenderer(rx->window, -1,
					  SDL_RENDERER_ACCELERATED |
						  SDL_RENDERER_PRESENTVSYNC);
	if (!rx->renderer) {
		/* the preferred driver failed: let SDL pick any */
		blog(LOG_WARNING, "[app] renderer: %s, retrying", SDL_GetError());
		rx->renderer = SDL_CreateRenderer(rx->window, -1, 0);
	}
	if (!rx->renderer) {
		SDL_DestroyWindow(rx->window);
		rx->window = NULL;
		return false;
	}

	SDL_RendererInfo info;
	if (SDL_GetRendererInfo(rx->renderer, &info) == 0)
		blog(LOG_INFO, "[window %d] renderer: %s", rx->index + 1,
		     info.name);

#ifdef _WIN32
	SDL_SysWMinfo wm;
	SDL_VERSION(&wm.version);
	if (SDL_GetWindowWMInfo(rx->window, &wm))
		rx->hwnd = wm.info.win.window;
#else
	SDL_Surface *icon = text_icon_surface();
	if (icon)
		SDL_SetWindowIcon(rx->window, icon);
#endif

	SDL_SetWindowAlwaysOnTop(rx->window,
				 app->settings.topmost ? SDL_TRUE : SDL_FALSE);
	SDL_AtomicSet(&rx->muted, app->settings.muted[rx->index] ? 1 : 0);
	rx->fullscreen = false;
	rx->status = SERVER_STOPPED;
	update_title(rx);
	SDL_ShowWindow(rx->window);
	invalidate(rx);
	render(rx);
	return true;
}

/* Stops the receiver and closes its window (and audio device). */
static void close_receiver(struct receiver *rx)
{
	if (!rx->window)
		return;
	stop_receiver(rx);
	close_audio(rx);
	save_position(rx);

	if (rx->video_tex)
		SDL_DestroyTexture(rx->video_tex);
	if (rx->overlay_tex)
		SDL_DestroyTexture(rx->overlay_tex);
	rx->video_tex = NULL;
	rx->overlay_tex = NULL;
	free(rx->overlay_pixels);
	rx->overlay_pixels = NULL;
	rx->overlay_width = rx->overlay_height = 0;

	SDL_DestroyRenderer(rx->renderer);
	SDL_DestroyWindow(rx->window);
	rx->renderer = NULL;
	rx->window = NULL;
#ifdef _WIN32
	rx->hwnd = NULL;
#else
	popup_destroy(&rx->popup);
#endif
	rx->window_id = 0;
}

/* Opens or closes receiver windows to match settings.receivers. Running
 * receivers that stay are not interrupted. */
static void apply_receiver_count(struct app *app)
{
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		struct receiver *rx = &app->rx[i];
		bool wanted = i < app->settings.receivers;
		if (wanted && !rx->window) {
			if (open_window(rx))
				start_receiver(rx);
		} else if (!wanted && rx->window) {
			close_receiver(rx);
		}
	}
	settings_save(&app->settings);
}

/* ---------- window actions ---------- */

static void toggle_fullscreen(struct receiver *rx)
{
	if (!rx->fullscreen)
		save_position(rx);
	rx->fullscreen = !rx->fullscreen;
	SDL_SetWindowFullscreen(rx->window,
				rx->fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
	show_cursor(rx->app);
	rx->redraw = true;
}

static void toggle_mute(struct receiver *rx)
{
	bool muted = !is_muted(rx);
	SDL_AtomicSet(&rx->muted, muted ? 1 : 0);
	if (muted)
		clear_audio(rx);

	rx->app->settings.muted[rx->index] = muted;
	settings_save(&rx->app->settings);
	update_title(rx);
}

static void trim(wchar_t *s)
{
	wchar_t *start = s;
	while (*start && iswspace(*start))
		start++;
	size_t len = wcslen(start);
	while (len > 0 && iswspace(start[len - 1]))
		len--;
	memmove(s, start, len * sizeof(wchar_t));
	s[len] = 0;
}

struct rename_state {
	struct app *app;
	bool changed[MAX_RECEIVERS];
};

#ifdef _WIN32
static const int name_ids[MAX_RECEIVERS] = {IDC_NAME, IDC_NAME2};

static INT_PTR CALLBACK rename_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
	struct rename_state *st =
		(struct rename_state *)GetWindowLongPtrW(dlg, GWLP_USERDATA);

	switch (msg) {
	case WM_INITDIALOG: {
		st = (struct rename_state *)lp;
		SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)st);
		const struct ui_strings *s = st->app->str;
		SetWindowTextW(dlg, s->rename_title);
		SetDlgItemTextW(dlg, IDC_PROMPT, s->rename_prompt);
		SetDlgItemTextW(dlg, IDC_PROMPT2, s->rename_prompt2);
		SetDlgItemTextW(dlg, IDOK, s->ok);
		SetDlgItemTextW(dlg, IDCANCEL, s->cancel);
		for (int i = 0; i < MAX_RECEIVERS; i++) {
			SetDlgItemTextW(dlg, name_ids[i],
					st->app->settings.name[i]);
			SendDlgItemMessageW(dlg, name_ids[i], EM_LIMITTEXT,
					    SETTINGS_NAME_MAX - 1, 0);
		}
		SendDlgItemMessageW(dlg, IDC_NAME, EM_SETSEL, 0, -1);
		SetFocus(GetDlgItem(dlg, IDC_NAME));
		return FALSE; /* focus set explicitly */
	}

	case WM_COMMAND:
		if (LOWORD(wp) == IDOK) {
			const struct ui_strings *s = st->app->str;
			wchar_t names[MAX_RECEIVERS][SETTINGS_NAME_MAX];
			for (int i = 0; i < MAX_RECEIVERS; i++) {
				HWND edit = GetDlgItem(dlg, name_ids[i]);
				GetWindowTextW(edit, names[i], SETTINGS_NAME_MAX);
				trim(names[i]);
				if (!names[i][0]) {
					MessageBeep(MB_ICONWARNING);
					SetFocus(edit);
					return TRUE;
				}
				if (utf8_len(names[i]) > MAX_NAME_UTF8) {
					MessageBoxW(dlg, s->name_too_long,
						    s->rename_title,
						    MB_ICONWARNING | MB_OK);
					SetFocus(edit);
					return TRUE;
				}
			}
			if (_wcsicmp(names[0], names[1]) == 0) {
				MessageBoxW(dlg, s->names_must_differ,
					    s->rename_title, MB_ICONWARNING | MB_OK);
				SetFocus(GetDlgItem(dlg, IDC_NAME2));
				return TRUE;
			}
			for (int i = 0; i < MAX_RECEIVERS; i++) {
				st->changed[i] =
					wcscmp(names[i], st->app->settings.name[i]) != 0;
				wcscpy(st->app->settings.name[i], names[i]);
			}
			EndDialog(dlg, IDOK);
			return TRUE;
		}
		if (LOWORD(wp) == IDCANCEL) {
			EndDialog(dlg, IDCANCEL);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

/* Shows the rename dialog; true (and settings saved) on OK. */
static bool rename_dialog(struct app *app, struct receiver *owner,
			  struct rename_state *st)
{
	memset(st, 0, sizeof(*st));
	st->app = app;
	if (DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_RENAME),
			    owner->hwnd, rename_proc, (LPARAM)st) != IDOK)
		return false;
	settings_save(&app->settings);
	return true;
}
#else
/* Linux: one input box per receiver (zenity / kdialog), then the same
 * checks as the Windows dialog. */
static bool rename_dialog(struct app *app, struct receiver *owner,
			  struct rename_state *st)
{
	const struct ui_strings *s = app->str;
	memset(st, 0, sizeof(*st));
	st->app = app;

	wchar_t names[MAX_RECEIVERS][SETTINGS_NAME_MAX];
	for (int i = 0; i < MAX_RECEIVERS; i++)
		wcscpy(names[i], app->settings.name[i]);

	for (int i = 0; i < app->settings.receivers; i++) {
		const wchar_t *prompt = i == 0 ? s->rename_prompt : s->rename_prompt2;
		for (;;) {
			int r = native_input(s->rename_title, prompt, names[i],
					     SETTINGS_NAME_MAX);
			if (r < 0) {
				native_message(owner->window, s->rename_title,
					       L"Install zenity (or kdialog) to rename:\n"
					       L"sudo apt install zenity\n\n"
					       L"Or edit name= in ~/.config/yuri-airplay/settings.ini",
					       true);
				return false;
			}
			if (r == 0)
				return false;
			trim(names[i]);
			if (!names[i][0])
				continue;
			if (utf8_len(names[i]) > MAX_NAME_UTF8) {
				native_message(owner->window, s->rename_title,
					       s->name_too_long, false);
				continue;
			}
			break;
		}
	}
	if (app->settings.receivers > 1 && _wcsicmp(names[0], names[1]) == 0) {
		native_message(owner->window, s->rename_title,
			       s->names_must_differ, false);
		return false;
	}
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		st->changed[i] = wcscmp(names[i], app->settings.name[i]) != 0;
		wcscpy(app->settings.name[i], names[i]);
	}
	settings_save(&app->settings);
	return true;
}
#endif

/* ---------- home page ---------- */

static void set_window_rect(SDL_Window *w, SDL_Rect r)
{
	SDL_RestoreWindow(w);
	SDL_SetWindowSize(w, r.w, r.h);
	SDL_SetWindowPosition(w, r.x, r.y);
}

static void set_hover(struct app *app, int id)
{
	if (app->hover == id)
		return;
	app->hover = id;
	SDL_SetCursor(id ? app->hand_cursor : app->arrow_cursor);
	invalidate(&app->rx[0]);
}

static int home_hit_at(struct app *app, int x, int y)
{
	struct receiver *rx = &app->rx[0];
	int ww = 0, wh = 0, ow = 0, oh = 0;
	SDL_GetWindowSize(rx->window, &ww, &wh);
	SDL_GetRendererOutputSize(rx->renderer, &ow, &oh);
	if (ww <= 0 || wh <= 0 || ow <= 0 || oh <= 0)
		return HOME_NONE;
	struct home_state st;
	fill_home_state(app, &st);
	return home_hit(&st, ow, oh, x * ow / ww, y * oh / wh);
}

/* Leaves the home page: window takes the device's shape, receivers start. */
static void start_from_home(struct app *app)
{
	struct receiver *rx = &app->rx[0];
	app->home = false;
	app->pressed = HOME_NONE;
	set_hover(app, HOME_NONE);
	settings_save(&app->settings);
	blog(LOG_INFO, "[app] start: device %d, %d receiver(s)",
	     app->settings.device, app->settings.receivers);

	set_window_rect(rx->window, initial_rect(rx));
	update_title(rx);
	start_receiver(rx);
	apply_receiver_count(app);
}

/* Stops receiving and shows the home page in window 1. */
static void go_home(struct app *app)
{
	struct receiver *rx = &app->rx[0];
	for (int i = 1; i < MAX_RECEIVERS; i++)
		close_receiver(&app->rx[i]);
	if (rx->fullscreen)
		toggle_fullscreen(rx);
	save_position(rx);
	stop_receiver(rx);
	close_audio(rx);

	int x, y, w, h;
	SDL_GetWindowPosition(rx->window, &x, &y);
	SDL_GetWindowSize(rx->window, &w, &h);
	app->home = true;
	app->hover = app->pressed = HOME_NONE;
	set_window_rect(rx->window, home_rect(x + w / 2, y + h / 2));
	update_title(rx);
	show_cursor(app);
	invalidate(rx);
	settings_save(&app->settings);
}

static void home_click(struct app *app, int id)
{
	struct settings *set = &app->settings;
	struct receiver *rx = &app->rx[0];

	if (id >= HOME_DEVICE_BASE && id < HOME_DEVICE_BASE + HOME_DEV_COUNT) {
		set->device = id - HOME_DEVICE_BASE;
	} else if (id > HOME_COUNT_BASE &&
		   id <= HOME_COUNT_BASE + MAX_RECEIVERS) {
		set->receivers = id - HOME_COUNT_BASE;
	} else if (id >= HOME_RES_BASE &&
		   id < HOME_RES_BASE + (int)SDL_arraysize(resolutions)) {
		set->width = resolutions[id - HOME_RES_BASE].width;
		set->height = resolutions[id - HOME_RES_BASE].height;
	} else if (id >= HOME_FPS_BASE &&
		   id < HOME_FPS_BASE + (int)SDL_arraysize(fps_options)) {
		set->fps = fps_options[id - HOME_FPS_BASE];
	} else if (id >= HOME_LANG_BASE &&
		   id < HOME_LANG_BASE + (int)SDL_arraysize(language_labels)) {
		set->language = id - HOME_LANG_BASE;
		app->str = ui_strings_get(set->language);
	} else {
		switch (id) {
		case HOME_TOPMOST:
			set->topmost = !set->topmost;
			SDL_SetWindowAlwaysOnTop(rx->window, set->topmost
								 ? SDL_TRUE
								 : SDL_FALSE);
			break;
		case HOME_SHOW_HOME:
			set->show_home = !set->show_home;
			break;
		case HOME_DISCORD:
			set->discord = !set->discord;
			break;
		case HOME_UPDATE:
			advance_update(app);
			return;
		case HOME_RENAME: {
			struct rename_state st;
			app->pressed = HOME_NONE;
			set_hover(app, HOME_NONE);
			rename_dialog(app, rx, &st);
			break;
		}
		case HOME_START:
			start_from_home(app);
			return;
		default:
			return;
		}
	}
	settings_save(set);
	invalidate(rx);
}

/* Mouse and keyboard on the home page. Returns true if handled. */
static bool home_event(struct app *app, const SDL_Event *ev)
{
	struct receiver *rx = &app->rx[0];
	if (!app->home || !rx->window)
		return false;

	switch (ev->type) {
	case SDL_MOUSEMOTION:
		if (ev->motion.windowID != rx->window_id)
			return false;
		set_hover(app, home_hit_at(app, ev->motion.x, ev->motion.y));
		return true;
	case SDL_MOUSEBUTTONDOWN:
		if (ev->button.windowID != rx->window_id)
			return false;
		if (ev->button.button == SDL_BUTTON_LEFT) {
			app->pressed = home_hit_at(app, ev->button.x, ev->button.y);
			invalidate(rx);
		}
		return true;
	case SDL_MOUSEBUTTONUP: {
		if (ev->button.windowID != rx->window_id)
			return false;
		if (ev->button.button != SDL_BUTTON_LEFT)
			return true;
		int id = home_hit_at(app, ev->button.x, ev->button.y);
		int pressed = app->pressed;
		app->pressed = HOME_NONE;
		invalidate(rx);
		/* pressed == NONE: the click that activated the window can
		 * arrive without its button-down; still count it. */
		if (id != HOME_NONE && (id == pressed || pressed == HOME_NONE))
			home_click(app, id);
		return true;
	}
	case SDL_KEYDOWN:
		if (ev->key.windowID != rx->window_id)
			return false;
		if (ev->key.keysym.sym == SDLK_RETURN ||
		    ev->key.keysym.sym == SDLK_KP_ENTER)
			start_from_home(app);
		return true;
	case SDL_WINDOWEVENT:
		if (ev->window.windowID == rx->window_id &&
		    ev->window.event == SDL_WINDOWEVENT_LEAVE)
			set_hover(app, HOME_NONE);
		return false; /* resizes etc. still go to the normal handler */
	}
	return false;
}

/* ---------- Discord status ---------- */

/* What the program is doing, for Discord. Only the device type is shown,
 * never device or receiver names (they often contain people's names).
 * Called after every batch of events; discord_set drops repeats. */
static void update_presence(struct app *app)
{
	int mirroring = 0;
	if (!app->home)
		for (int i = 0; i < MAX_RECEIVERS; i++)
			if (app->rx[i].window &&
			    SDL_AtomicGet(&app->rx[i].connections) > 0)
				mirroring++;
	if (!mirroring)
		app->mirror_since = 0;
	else if (!app->mirror_since)
		app->mirror_since = (int64_t)time(NULL);

	if (!app->settings.discord) {
		discord_set(NULL);
		return;
	}

	static const wchar_t *const devices[] = {L"iPhone", L"iPad", L"Mac"};
	const struct ui_strings *s = app->str;
	int d = app->settings.device;
	const wchar_t *device = devices[d >= 0 && d < 3 ? d : 0];

	wchar_t details[128];
	const wchar_t *state = NULL;
	int64_t start = app->started_at;
	if (app->home) {
		_snwprintf(details, 127, L"%ls", s->dc_home);
	} else if (!mirroring) {
		_snwprintf(details, 127, s->dc_waiting, device);
		state = s->dc_waiting_state;
	} else {
		if (mirroring > 1)
			_snwprintf(details, 127, L"%ls", s->dc_mirroring_two);
		else
			_snwprintf(details, 127, s->dc_mirroring, device);
		start = app->mirror_since;
	}
	details[127] = 0;

	char details8[384], state8[384], button8[128];
	to_utf8(details, details8, sizeof(details8));
	to_utf8(state ? state : L"", state8, sizeof(state8));
	to_utf8(s->dc_button, button8, sizeof(button8));

	struct discord_activity a = {
		.details = details8,
		.state = state8,
		.start = start,
		.large_image = DISCORD_LARGE_IMAGE,
		.large_text = "Yuri AirPlay by Fuyuri TR",
		.button_label = button8,
		.button_url = DISCORD_BUTTON_URL,
	};
	discord_set(&a);
}

static void run_command(struct receiver *rx, int cmd)
{
	struct app *app = rx->app;

	if (cmd >= CMD_RES_BASE &&
	    cmd < CMD_RES_BASE + (int)SDL_arraysize(resolutions)) {
		int i = cmd - CMD_RES_BASE;
		app->settings.width = resolutions[i].width;
		app->settings.height = resolutions[i].height;
		settings_save(&app->settings);
		restart_all(app);
		return;
	}
	if (cmd >= CMD_FPS_BASE &&
	    cmd < CMD_FPS_BASE + (int)SDL_arraysize(fps_options)) {
		app->settings.fps = fps_options[cmd - CMD_FPS_BASE];
		settings_save(&app->settings);
		restart_all(app);
		return;
	}
	if (cmd >= CMD_LANG_BASE &&
	    cmd < CMD_LANG_BASE + (int)SDL_arraysize(language_labels)) {
		app->settings.language = cmd - CMD_LANG_BASE;
		settings_save(&app->settings);
		app->str = ui_strings_get(app->settings.language);
		for (int i = 0; i < MAX_RECEIVERS; i++) {
			update_title(&app->rx[i]);
			invalidate(&app->rx[i]);
		}
		return;
	}
	if (cmd > CMD_DEVICES_BASE && cmd <= CMD_DEVICES_BASE + MAX_RECEIVERS) {
		app->settings.receivers = cmd - CMD_DEVICES_BASE;
		apply_receiver_count(app);
		return;
	}

	switch (cmd) {
	case CMD_FULLSCREEN:
		toggle_fullscreen(rx);
		break;
	case CMD_TOPMOST:
		app->settings.topmost = !app->settings.topmost;
		for (int i = 0; i < MAX_RECEIVERS; i++)
			if (app->rx[i].window)
				SDL_SetWindowAlwaysOnTop(
					app->rx[i].window,
					app->settings.topmost ? SDL_TRUE : SDL_FALSE);
		settings_save(&app->settings);
		break;
	case CMD_MUTE:
		toggle_mute(rx);
		break;
	case CMD_RENAME: {
		struct rename_state st;
		if (!rename_dialog(app, rx, &st))
			break;
		/* only renamed receivers re-register with Bonjour */
		for (int i = 0; i < MAX_RECEIVERS; i++)
			if (st.changed[i])
				restart_receiver(&app->rx[i]);
		break;
	}
	case CMD_HOME:
		go_home(app);
		break;
	case CMD_UPDATE:
		go_home(app); /* shows the progress */
		advance_update(app);
		break;
	case CMD_RESTART:
		restart_all(app);
		break;
	case CMD_OPEN_LOG:
		native_open(log_path());
		break;
	case CMD_GET_BONJOUR:
		native_open(BONJOUR_URL);
		break;
	case CMD_EXIT:
		app->quit = true;
		break;
	}
}

/* Mouse position in renderer output pixels (they differ from window
 * coordinates on high-DPI displays). */
static void window_to_output(struct receiver *rx, int x, int y, int *ox,
			     int *oy)
{
	int ww = 0, wh = 0, ow = 0, oh = 0;
	SDL_GetWindowSize(rx->window, &ww, &wh);
	SDL_GetRendererOutputSize(rx->renderer, &ow, &oh);
	*ox = ww > 0 ? x * ow / ww : x;
	*oy = wh > 0 ? y * oh / wh : y;
}

static void build_menu(struct receiver *rx, struct menu *m)
{
	struct app *app = rx->app;
	const struct ui_strings *s = app->str;
	menu_init(m);

	menu_add(m, -1, CMD_FULLSCREEN, s->m_fullscreen, rx->fullscreen);
	menu_add(m, -1, CMD_TOPMOST, s->m_topmost, app->settings.topmost);
	menu_add(m, -1, CMD_MUTE, s->m_mute, is_muted(rx));
	menu_add_separator(m, -1);

	menu_add(m, -1, CMD_RENAME, s->m_rename, false);
	int dev = menu_add_submenu(m, s->m_devices);
	menu_add(m, dev, CMD_DEVICES_BASE + 1, s->m_devices_1,
		 app->settings.receivers == 1);
	menu_add(m, dev, CMD_DEVICES_BASE + 2, s->m_devices_2,
		 app->settings.receivers == 2);

	int res = menu_add_submenu(m, s->m_resolution);
	for (int i = 0; i < (int)SDL_arraysize(resolutions); i++) {
		bool on = resolutions[i].width == app->settings.width &&
			  resolutions[i].height == app->settings.height;
		menu_add(m, res, CMD_RES_BASE + i,
			 resolutions[i].label ? resolutions[i].label
					      : s->m_res_native,
			 on);
	}
	int fps = menu_add_submenu(m, s->m_fps);
	for (int i = 0; i < (int)SDL_arraysize(fps_options); i++) {
		wchar_t label[32];
		_snwprintf(label, 31, L"%d FPS", fps_options[i]);
		label[31] = 0;
		menu_add(m, fps, CMD_FPS_BASE + i, label,
			 fps_options[i] == app->settings.fps);
	}
	int lang = menu_add_submenu(m, s->m_language);
	for (int i = 0; i < (int)SDL_arraysize(language_labels); i++)
		menu_add(m, lang, CMD_LANG_BASE + i,
			 language_labels[i] ? language_labels[i]
					    : s->m_lang_auto,
			 i == app->settings.language);
	menu_add(m, -1, CMD_RESTART, s->m_restart, false);
	menu_add(m, -1, CMD_HOME, s->m_home, false);
	refresh_update(app);
	if (app->update.state == UPDATE_AVAILABLE ||
	    app->update.state == UPDATE_READY)
		menu_add(m, -1, CMD_UPDATE, app->update_label, false);
	menu_add_separator(m, -1);

#ifdef _WIN32
	if (rx->status == SERVER_ERR_BONJOUR)
		menu_add(m, -1, CMD_GET_BONJOUR, s->m_get_bonjour, false);
#endif
	menu_add(m, -1, CMD_OPEN_LOG, s->m_open_log, false);
	menu_add_separator(m, -1);
	menu_add(m, -1, CMD_EXIT, s->m_exit, false);
}

static void show_menu(struct receiver *rx, bool at_cursor)
{
	struct menu m;
	build_menu(rx, &m);
	show_cursor(rx->app);
#ifdef _WIN32
	int cmd = native_menu_show(&m, rx->window, at_cursor);
	if (cmd)
		run_command(rx, cmd);
#else
	int ow = 0, oh = 0, x = 0, y = 0;
	SDL_GetRendererOutputSize(rx->renderer, &ow, &oh);
	if (at_cursor) {
		SDL_GetMouseState(&x, &y);
		window_to_output(rx, x, y, &x, &y);
	} else {
		x = ow / 3;
		y = oh / 5;
	}
	int ww = 0, wh = 0;
	SDL_GetWindowSize(rx->window, &ww, &wh);
	float scale = ww > 0 ? (float)ow / ww : 1.0f;
	float dpi = 96;
	int display = SDL_GetWindowDisplayIndex(rx->window);
	if (display >= 0 && SDL_GetDisplayDPI(display, &dpi, NULL, NULL) == 0 &&
	    dpi > 110)
		scale *= dpi / 96;
	popup_show(&rx->popup, &m, x, y, ow, oh, scale);
	rx->redraw = true;
#endif
}

#ifndef _WIN32
/* Routes input to an open in-window menu. True if it used the event. */
static bool popup_event(struct app *app, const SDL_Event *ev)
{
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		struct receiver *rx = &app->rx[i];
		if (!rx->window || !rx->popup.open)
			continue;
		int cmd = 0;
		switch (ev->type) {
		case SDL_MOUSEMOTION:
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP: {
			Uint32 wid = ev->type == SDL_MOUSEMOTION ? ev->motion.windowID
								 : ev->button.windowID;
			if (wid != rx->window_id) {
				if (ev->type == SDL_MOUSEBUTTONDOWN) {
					popup_close(&rx->popup);
					rx->redraw = true;
				}
				continue;
			}
			int x = ev->type == SDL_MOUSEMOTION ? ev->motion.x : ev->button.x;
			int y = ev->type == SDL_MOUSEMOTION ? ev->motion.y : ev->button.y;
			window_to_output(rx, x, y, &x, &y);
			if (ev->type == SDL_MOUSEBUTTONUP &&
			    ev->button.button != SDL_BUTTON_LEFT &&
			    ev->button.button != SDL_BUTTON_RIGHT)
				return true;
			cmd = popup_mouse(&rx->popup, ev->type, x, y);
			break;
		}
		case SDL_KEYDOWN:
			if (ev->key.windowID != rx->window_id)
				continue;
			cmd = popup_key(&rx->popup, ev->key.keysym.sym);
			break;
		case SDL_WINDOWEVENT:
			if (ev->window.windowID == rx->window_id &&
			    (ev->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
			     ev->window.event == SDL_WINDOWEVENT_FOCUS_LOST))
				popup_close(&rx->popup);
			rx->redraw = true;
			return false; /* the window still handles it */
		default:
			return false;
		}
		rx->redraw = true;
		if (cmd)
			run_command(rx, cmd);
		return true;
	}
	return false;
}
#endif

static void update_cursor(struct app *app)
{
	SDL_Window *focus = SDL_GetMouseFocus();
	struct receiver *rx =
		focus ? receiver_for_window(app, SDL_GetWindowID(focus)) : NULL;
	bool may_hide = rx && rx->fullscreen && rx->streaming;
	if (may_hide && !app->cursor_hidden &&
	    SDL_GetTicks() - app->last_mouse_move > CURSOR_HIDE_MS) {
		SDL_ShowCursor(SDL_DISABLE);
		app->cursor_hidden = true;
	} else if (!may_hide && app->cursor_hidden) {
		show_cursor(app);
	}
}

static void handle_window_close(struct receiver *rx)
{
	struct app *app = rx->app;
	if (rx->index == 0) {
		/* Main window: closing it while receiving stops the servers and
		 * returns to the home page; closing the home page quits. */
		if (app->home)
			app->quit = true;
		else
			go_home(app);
		return;
	}
	/* Closing the second window turns 2-device mode off */
	app->settings.receivers = rx->index;
	apply_receiver_count(app);
}

static void handle_event(struct app *app, const SDL_Event *ev)
{
	struct receiver *rx;

#ifndef _WIN32
	if (popup_event(app, ev))
		return;
#endif
	if (home_event(app, ev))
		return;

	switch (ev->type) {
	case SDL_QUIT:
		app->quit = true;
		break;

	case SDL_WINDOWEVENT:
		rx = receiver_for_window(app, ev->window.windowID);
		if (!rx)
			break;
		switch (ev->window.event) {
		case SDL_WINDOWEVENT_CLOSE:
			handle_window_close(rx);
			break;
		case SDL_WINDOWEVENT_SIZE_CHANGED:
		case SDL_WINDOWEVENT_EXPOSED:
		case SDL_WINDOWEVENT_RESTORED:
		case SDL_WINDOWEVENT_MAXIMIZED:
			rx->redraw = true;
			break;
		}
		break;

	case SDL_KEYDOWN: {
		rx = receiver_for_window(app, ev->key.windowID);
		if (!rx)
			break;
		SDL_Keycode key = ev->key.keysym.sym;
		Uint16 mod = ev->key.keysym.mod;
		if (key == SDLK_F11 || (key == SDLK_RETURN && (mod & KMOD_ALT)))
			toggle_fullscreen(rx);
		else if (key == SDLK_ESCAPE && rx->fullscreen)
			toggle_fullscreen(rx);
		else if (key == SDLK_m && !(mod & (KMOD_CTRL | KMOD_ALT)))
			toggle_mute(rx);
		else if (key == SDLK_APPLICATION ||
			 (key == SDLK_F10 && (mod & KMOD_SHIFT)))
			show_menu(rx, false);
		break;
	}

	case SDL_MOUSEBUTTONDOWN:
		rx = receiver_for_window(app, ev->button.windowID);
		if (rx && ev->button.button == SDL_BUTTON_LEFT &&
		    ev->button.clicks == 2)
			toggle_fullscreen(rx);
		break;

	case SDL_MOUSEBUTTONUP:
		rx = receiver_for_window(app, ev->button.windowID);
		if (rx && ev->button.button == SDL_BUTTON_RIGHT)
			show_menu(rx, true);
		break;

	case SDL_MOUSEMOTION:
		show_cursor(app);
		break;

	default:
		if (ev->type == app->ev_update) {
			handle_update_event(app);
			break;
		}
		if (ev->type != app->ev_frame && ev->type != app->ev_state &&
		    ev->type != app->ev_reset)
			break;
		if (ev->user.code < 0 || ev->user.code >= MAX_RECEIVERS)
			break;
		rx = &app->rx[ev->user.code];

		if (ev->type == app->ev_frame) {
			handle_frame_event(rx);
		} else if (ev->type == app->ev_state) {
			if (SDL_AtomicGet(&rx->connections) == 0) {
				clear_video(rx);
				clear_audio(rx);
			}
			invalidate(rx);
		} else {
			clear_video(rx);
		}
		break;
	}
}

/* ---------- startup ---------- */

static void fatal(const struct ui_strings *s, const char *what)
{
	wchar_t msg[512];
	wchar_t detail[256];
	MultiByteToWideChar(CP_UTF8, 0, what, -1, detail, 256);
	_snwprintf(msg, 511, L"%ls%ls", s->startup_failed, detail);
	msg[511] = 0;
	blog(LOG_ERROR, "fatal: %s", what);
	native_message(NULL, APP_NAME, msg, true);
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
	(void)argc;
	(void)argv;

	static struct app app;
	app.str = ui_strings_get(UI_LANG_AUTO);

	/* Two copies would fight over the same ports and Bonjour names.
	 * (The self-test opens no ports, so it may run next to the app.) */
#ifndef AIRPLAY_SELFTEST
	if (!native_single_instance()) {
		native_message(NULL, APP_NAME, app.str->already_running, false);
		return 0;
	}
#endif

	wchar_t log_file[MAX_PATH];
	_snwprintf(log_file, MAX_PATH - 1, L"%ls" PATH_SEP L"receiver.log",
		   settings_dir());
	log_file[MAX_PATH - 1] = 0;
	log_open(log_file);
	blog(LOG_INFO, "Yuri AirPlay %s starting", APP_VERSION);

	settings_load(&app.settings);
	app.str = ui_strings_get(app.settings.language);

#ifdef _WIN32
	SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "direct3d11");
#else
	/* Native Wayland first: on GNOME Wayland, XWayland windows started
	 * this way may get no mouse/keyboard input. X11 is the fallback. */
	SDL_SetHint(SDL_HINT_VIDEODRIVER, "wayland,x11");
	SDL_SetHint(SDL_HINT_APP_NAME, "Yuri AirPlay");
	/* app id / WM class = yuri-airplay.desktop, for the taskbar icon */
	SDL_SetHint("SDL_VIDEO_WAYLAND_WMCLASS", "yuri-airplay");
	SDL_SetHint("SDL_VIDEO_X11_WMCLASS", "yuri-airplay");
	SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
	/* Avahi's Bonjour layer warns on every use; it is what we want */
	setenv("AVAHI_COMPAT_NOWARN", "1", 0);
#endif
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
	SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
	SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
	/* Window closes are handled per window (see handle_window_close) */
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
	SDL_SetMainReady();

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
		fatal(app.str, SDL_GetError());
		return 1;
	}

	Uint32 events = SDL_RegisterEvents(4);
	app.ev_frame = events;
	app.ev_state = events + 1;
	app.ev_reset = events + 2;
	app.ev_update = events + 3;

	for (int i = 0; i < MAX_RECEIVERS; i++) {
		struct receiver *rx = &app.rx[i];
		rx->app = &app;
		rx->index = i;
		rx->frame_lock = SDL_CreateMutex();
		rx->audio_lock = SDL_CreateMutex();

		struct server_events ev = {
			.opaque = rx,
			.connections = on_connections,
			.video_frame = on_video_frame,
			.video_reset = on_video_reset,
			.audio = on_audio,
			.volume = on_volume,
		};
		rx->server = server_create(&ev);
		if (!rx->server || !rx->frame_lock || !rx->audio_lock) {
			fatal(app.str, "out of memory");
			SDL_Quit();
			return 1;
		}
	}

	app.hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
	app.arrow_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
	app.home = app.settings.show_home;
	app.started_at = (int64_t)time(NULL);
	discord_start(app.settings.discord_id[0] ? app.settings.discord_id
						 : DISCORD_CLIENT_ID);

	update_init(APP_VERSION, UPDATE_URL, on_update_changed, &app);
	if (app.settings.check_updates)
		update_check(true);

	if (!open_window(&app.rx[0])) {
		fatal(app.str, SDL_GetError());
		SDL_Quit();
		return 1;
	}
	if (!app.home) {
		start_receiver(&app.rx[0]);
		apply_receiver_count(&app); /* second window, if enabled */
	}

	while (!app.quit) {
		SDL_Event e;
		if (SDL_WaitEventTimeout(&e, 500)) {
			do {
				handle_event(&app, &e);
			} while (!app.quit && SDL_PollEvent(&e));
		}
		update_cursor(&app);
		retry_stopped_bonjour(&app);
		update_presence(&app);
		for (int i = 0; i < MAX_RECEIVERS; i++) {
			struct receiver *rx = &app.rx[i];
			if (rx->window && rx->redraw) {
				rx->redraw = false;
				render(rx);
			}
		}
	}

	blog(LOG_INFO, "shutting down");
	for (int i = 0; i < MAX_RECEIVERS; i++)
		if (app.rx[i].window)
			SDL_HideWindow(app.rx[i].window);
	for (int i = MAX_RECEIVERS - 1; i >= 0; i--)
		close_receiver(&app.rx[i]);
	settings_save(&app.settings);

	for (int i = 0; i < MAX_RECEIVERS; i++) {
		struct receiver *rx = &app.rx[i];
		server_destroy(rx->server);
		av_frame_free(&rx->pending);
		SDL_DestroyMutex(rx->frame_lock);
		SDL_DestroyMutex(rx->audio_lock);
		free(rx->audio_buf);
		free(rx->resample_buf);
	}
	if (app.hand_cursor)
		SDL_FreeCursor(app.hand_cursor);
	if (app.arrow_cursor)
		SDL_FreeCursor(app.arrow_cursor);
	discord_stop();
	update_shutdown();
	SDL_Quit();

	log_close();
	native_single_instance_release();
	return 0;
}
