/*
 * Discord Rich Presence through Discord's local IPC: a named pipe on
 * Windows (\\.\pipe\discord-ipc-N), a Unix socket on Linux
 * ($XDG_RUNTIME_DIR/discord-ipc-N, also inside Flatpak/Snap folders).
 *
 * Frame format: uint32 opcode, uint32 length (little endian), JSON payload.
 *   op 0 HANDSHAKE {"v":1,"client_id":"..."}  -> READY
 *   op 1 FRAME     {"cmd":"SET_ACTIVITY","args":{"pid":..,"activity":..},"nonce":..}
 *   op 2 CLOSE, op 3 PING (answer with op 4 PONG and the same payload)
 */

#ifndef _WIN32
#define _GNU_SOURCE /* pthread_timedjoin_np */
#endif

#include "discord.h"
#include "log.h"

#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <errno.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#endif

/* ---------- platform: connection, thread, wake-up event ---------- */

#ifdef _WIN32
typedef HANDLE conn_t;
#define NO_CONN INVALID_HANDLE_VALUE
#else
typedef int conn_t;
#define NO_CONN (-1)
#endif

#define OP_HANDSHAKE 0
#define OP_FRAME 1
#define OP_CLOSE 2
#define OP_PING 3
#define OP_PONG 4

#define RECONNECT_MS 15000
#define POLL_MS 5000
/* Discord accepts 5 SET_ACTIVITY per 20 s; stay well below */
#define MIN_SEND_GAP_MS 4000
#define MAX_PAYLOAD 65536
#define JSON_MAX 4096

static struct {
#ifdef _WIN32
	HANDLE thread;
	HANDLE wake;
#else
	pthread_t thread;
	pthread_mutex_t wake_lock;
	pthread_cond_t wake_cond;
	bool wake_flag;
	volatile int current_fd; /* shut down by discord_stop() */
#endif
	CRITICAL_SECTION lock;
	bool started;
	volatile LONG stop;
	char client_id[32];
	bool bad_id; /* Discord rejected the application id: give up */

	/* guarded by lock */
	char json[JSON_MAX]; /* activity object, "" = clear */
	unsigned version;
} d;

#ifdef _WIN32

static void wake(void)
{
	SetEvent(d.wake);
}

static void wait_wake(DWORD ms)
{
	WaitForSingleObject(d.wake, ms);
}

static bool conn_write(conn_t h, const char *p, DWORD n)
{
	while (n) {
		DWORD done = 0;
		if (!WriteFile(h, p, n, &done, NULL) || !done)
			return false;
		p += done;
		n -= done;
	}
	return true;
}

static bool conn_read(conn_t h, char *p, DWORD n)
{
	while (n) {
		DWORD done = 0;
		if (!ReadFile(h, p, n, &done, NULL) || !done)
			return false;
		p += done;
		n -= done;
	}
	return true;
}

/* Bytes waiting to be read; false when the other side went away. */
static bool conn_available(conn_t h, DWORD *avail)
{
	return PeekNamedPipe(h, NULL, 0, NULL, avail, NULL) != 0;
}

static conn_t conn_open(int i)
{
	wchar_t name[64];
	_snwprintf(name, 63, L"\\\\.\\pipe\\discord-ipc-%d", i);
	name[63] = 0;
	return CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
			   OPEN_EXISTING, 0, NULL);
}

static void conn_close(conn_t h)
{
	CloseHandle(h);
}

#else /* POSIX */

static void wake(void)
{
	pthread_mutex_lock(&d.wake_lock);
	d.wake_flag = true;
	pthread_cond_signal(&d.wake_cond);
	pthread_mutex_unlock(&d.wake_lock);
}

/* Waits until wake() or ms pass (an auto-reset event, like Win32). */
static void wait_wake(DWORD ms)
{
	struct timespec until;
	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_sec += ms / 1000;
	until.tv_nsec += (long)(ms % 1000) * 1000000;
	if (until.tv_nsec >= 1000000000) {
		until.tv_sec++;
		until.tv_nsec -= 1000000000;
	}
	pthread_mutex_lock(&d.wake_lock);
	while (!d.wake_flag && !d.stop)
		if (pthread_cond_timedwait(&d.wake_cond, &d.wake_lock, &until) ==
		    ETIMEDOUT)
			break;
	d.wake_flag = false;
	pthread_mutex_unlock(&d.wake_lock);
}

static bool conn_write(conn_t fd, const char *p, DWORD n)
{
	while (n) {
		ssize_t done = send(fd, p, n, MSG_NOSIGNAL);
		if (done < 0 && errno == EINTR)
			continue;
		if (done <= 0)
			return false;
		p += done;
		n -= (DWORD)done;
	}
	return true;
}

static bool conn_read(conn_t fd, char *p, DWORD n)
{
	while (n) {
		ssize_t done = recv(fd, p, n, 0);
		if (done < 0 && errno == EINTR)
			continue;
		if (done <= 0)
			return false;
		p += done;
		n -= (DWORD)done;
	}
	return true;
}

static bool conn_available(conn_t fd, DWORD *avail)
{
	struct pollfd pfd = {fd, POLLIN, 0};
	if (poll(&pfd, 1, 0) < 0)
		return false;
	if (pfd.revents & (POLLERR | POLLNVAL))
		return false;
	int n = 0;
	if (ioctl(fd, FIONREAD, &n) != 0)
		return false;
	/* readable with nothing to read = the other side closed */
	if ((pfd.revents & (POLLIN | POLLHUP)) && n == 0)
		return false;
	*avail = (DWORD)n;
	return true;
}

/* Discord's socket lives in the runtime dir, or in the sandbox folder of
 * the Flatpak / Snap package. */
static conn_t conn_open(int i)
{
	const char *base = getenv("XDG_RUNTIME_DIR");
	if (!base || !*base)
		base = getenv("TMPDIR");
	if (!base || !*base)
		base = "/tmp";
	static const char *const sub[] = {
		"", "/app/com.discordapp.Discord", "/snap.discord",
		"/app/com.discordapp.DiscordCanary", "/.flatpak/dev.vencord.Vesktop/xdg-run"};
	for (size_t k = 0; k < sizeof(sub) / sizeof(sub[0]); k++) {
		struct sockaddr_un addr;
		memset(&addr, 0, sizeof(addr));
		addr.sun_family = AF_UNIX;
		int len = snprintf(addr.sun_path, sizeof(addr.sun_path),
				   "%s%s/discord-ipc-%d", base, sub[k], i);
		if (len <= 0 || len >= (int)sizeof(addr.sun_path))
			continue;
		int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (fd < 0)
			return NO_CONN;
		if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0) {
			d.current_fd = fd;
			return fd;
		}
		close(fd);
	}
	return NO_CONN;
}

static void conn_close(conn_t fd)
{
	d.current_fd = -1;
	close(fd);
}

#endif

/* ---------- JSON ---------- */

struct buf {
	char *p;
	size_t len, cap;
	bool full;
};

static void put(struct buf *b, const char *s, size_t n)
{
	if (b->len + n + 1 > b->cap) {
		b->full = true;
		return;
	}
	memcpy(b->p + b->len, s, n);
	b->len += n;
	b->p[b->len] = 0;
}

static void puts_(struct buf *b, const char *s)
{
	put(b, s, strlen(s));
}

/* Discord limits text fields to 128 characters; cut at a UTF-8 boundary */
static void put_string(struct buf *b, const char *s, size_t max_bytes)
{
	puts_(b, "\"");
	size_t used = 0;
	for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
		if ((*c & 0xc0) != 0x80 && used >= max_bytes)
			break;
		char esc[8];
		if (*c == '"' || *c == '\\') {
			esc[0] = '\\';
			esc[1] = (char)*c;
			put(b, esc, 2);
		} else if (*c < 0x20) {
			snprintf(esc, sizeof(esc), "\\u%04x", *c);
			puts_(b, esc);
		} else {
			put(b, (const char *)c, 1);
		}
		used++;
	}
	puts_(b, "\"");
}

static void field(struct buf *b, bool *first, const char *key,
		  const char *value, size_t max_bytes)
{
	if (!value || !*value)
		return;
	if (!*first)
		puts_(b, ",");
	*first = false;
	puts_(b, "\"");
	puts_(b, key);
	puts_(b, "\":");
	put_string(b, value, max_bytes);
}

static bool build_activity(const struct discord_activity *a, char *out,
			   size_t cap)
{
	struct buf b = {out, 0, cap, false};
	out[0] = 0;
	bool first = true;
	puts_(&b, "{");
	field(&b, &first, "details", a->details, 120);
	field(&b, &first, "state", a->state, 120);
	if (a->start > 0) {
		char ts[64];
		snprintf(ts, sizeof(ts), "%s\"timestamps\":{\"start\":%lld}",
			 first ? "" : ",", (long long)a->start);
		puts_(&b, ts);
		first = false;
	}
	if (a->large_image && *a->large_image) {
		if (!first)
			puts_(&b, ",");
		first = false;
		puts_(&b, "\"assets\":{");
		bool f2 = true;
		field(&b, &f2, "large_image", a->large_image, 250);
		field(&b, &f2, "large_text", a->large_text, 120);
		puts_(&b, "}");
	}
	if (a->button_label && *a->button_label && a->button_url &&
	    !strncmp(a->button_url, "https://", 8)) {
		if (!first)
			puts_(&b, ",");
		first = false;
		puts_(&b, "\"buttons\":[{");
		bool f2 = true;
		field(&b, &f2, "label", a->button_label, 30);
		field(&b, &f2, "url", a->button_url, 500);
		puts_(&b, "}]");
	}
	puts_(&b, "}");
	return !b.full;
}

/* ---------- pipe ---------- */

static bool send_frame(conn_t h, uint32_t op, const char *json)
{
	uint32_t len = (uint32_t)strlen(json);
	uint32_t header[2] = {op, len};
	return conn_write(h, (const char *)header, sizeof(header)) &&
	       conn_write(h, json, len);
}

/* Reads one frame; the payload is NUL-terminated (truncated if huge). */
static bool read_frame(conn_t h, uint32_t *op, char *payload, size_t cap)
{
	uint32_t header[2];
	if (!conn_read(h, (char *)header, sizeof(header)))
		return false;
	*op = header[0];
	uint32_t len = header[1];
	if (len > MAX_PAYLOAD)
		return false;
	size_t keep = len < cap - 1 ? len : cap - 1;
	if (keep && !conn_read(h, payload, (DWORD)keep))
		return false;
	payload[keep] = 0;
	char sink[512];
	for (uint32_t rest = len - (uint32_t)keep; rest;) {
		DWORD n = rest < sizeof(sink) ? rest : sizeof(sink);
		if (!conn_read(h, sink, n))
			return false;
		rest -= n;
	}
	return true;
}

/* Reads a frame, answering pings, until a real reply arrives. */
static bool read_reply(conn_t h, char *payload, size_t cap)
{
	for (;;) {
		uint32_t op;
		if (!read_frame(h, &op, payload, cap))
			return false;
		if (op == OP_PING) {
			if (!send_frame(h, OP_PONG, payload))
				return false;
			continue;
		}
		if (op == OP_CLOSE) {
			blog(LOG_INFO, "[discord] closed by Discord: %.200s",
			     payload);
			return false;
		}
		return true;
	}
}

static conn_t connect_pipe(void)
{
	for (int i = 0; i < 10; i++) {
		conn_t h = conn_open(i);
		if (h == NO_CONN)
			continue;

		char json[128];
		snprintf(json, sizeof(json), "{\"v\":1,\"client_id\":\"%s\"}",
			 d.client_id);
		char reply[2048] = "";
		if (send_frame(h, OP_HANDSHAKE, json) &&
		    read_reply(h, reply, sizeof(reply)) &&
		    strstr(reply, "\"READY\"")) {
			blog(LOG_INFO, "[discord] connected (pipe %d)", i);
			return h;
		}
		conn_close(h);
		if (strstr(reply, "\"code\":4000")) {
			blog(LOG_WARNING, "[discord] application id %s was "
			     "rejected; Rich Presence is off", d.client_id);
			d.bad_id = true;
			break;
		}
		blog(LOG_WARNING, "[discord] handshake failed on pipe %d", i);
	}
	return NO_CONN;
}

static bool send_activity(conn_t h, const char *activity, unsigned nonce)
{
	static char frame[JSON_MAX + 256];
	if (*activity)
		snprintf(frame, sizeof(frame),
			 "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu,"
			 "\"activity\":%s},\"nonce\":\"%u\"}",
			 GetCurrentProcessId(), activity, nonce);
	else
		snprintf(frame, sizeof(frame),
			 "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu},"
			 "\"nonce\":\"%u\"}",
			 GetCurrentProcessId(), nonce);

	char reply[2048];
	if (!send_frame(h, OP_FRAME, frame) ||
	    !read_reply(h, reply, sizeof(reply)))
		return false;
	if (strstr(reply, "\"evt\":\"ERROR\""))
		blog(LOG_WARNING, "[discord] SET_ACTIVITY error: %.300s", reply);
	return true;
}

/* Answers pings and notices when Discord went away. */
static bool drain(conn_t h)
{
	DWORD avail = 0;
	if (!conn_available(h, &avail))
		return false;
	while (avail >= 8) {
		char payload[2048];
		uint32_t op;
		if (!read_frame(h, &op, payload, sizeof(payload)))
			return false;
		if (op == OP_PING && !send_frame(h, OP_PONG, payload))
			return false;
		if (op == OP_CLOSE)
			return false;
		if (!conn_available(h, &avail))
			return false;
	}
	return true;
}

#ifdef _WIN32
static DWORD WINAPI worker(void *arg)
#else
static void *worker(void *arg)
#endif
{
	(void)arg;
	conn_t pipe = NO_CONN;
	unsigned sent = 0; /* version shown in Discord; 0 = nothing yet */
	DWORD last_send = 0;
	bool sent_any = false;
	static char activity[JSON_MAX];

	while (!d.stop) {
		if (d.bad_id) {
			wait_wake(60000);
			continue;
		}
		if (pipe == NO_CONN) {
			pipe = connect_pipe();
			if (pipe == NO_CONN) {
				wait_wake(RECONNECT_MS);
				continue;
			}
			sent = 0; /* new connection: send the current one */
			sent_any = false;
		}

		EnterCriticalSection(&d.lock);
		unsigned version = d.version;
		memcpy(activity, d.json, sizeof(activity));
		LeaveCriticalSection(&d.lock);

		DWORD wait = POLL_MS;
		if (version != sent) {
			DWORD since = GetTickCount() - last_send;
			if (sent_any && since < MIN_SEND_GAP_MS) {
				wait = MIN_SEND_GAP_MS - since;
			} else if (send_activity(pipe, activity, version)) {
				sent = version;
				sent_any = true;
				last_send = GetTickCount();
				continue; /* re-check for a newer version */
			} else {
				blog(LOG_INFO, "[discord] disconnected");
				conn_close(pipe);
				pipe = NO_CONN;
				continue;
			}
		}

		wait_wake(wait);
		if (!d.stop && !drain(pipe)) {
			blog(LOG_INFO, "[discord] disconnected");
			conn_close(pipe);
			pipe = NO_CONN;
		}
	}

	if (pipe != NO_CONN) {
		send_activity(pipe, "", ++sent);
		conn_close(pipe);
	}
#ifdef _WIN32
	return 0;
#else
	return NULL;
#endif
}

/* ---------- public ---------- */

static bool valid_client_id(const char *id)
{
	size_t n = strlen(id);
	if (n < 15 || n > 25)
		return false;
	for (size_t i = 0; i < n; i++)
		if (id[i] < '0' || id[i] > '9')
			return false;
	return true;
}

void discord_start(const char *client_id)
{
	if (d.started || !client_id || !*client_id)
		return;
	if (!valid_client_id(client_id)) {
		blog(LOG_WARNING, "[discord] invalid client id, disabled");
		return;
	}
	snprintf(d.client_id, sizeof(d.client_id), "%s", client_id);
	InitializeCriticalSection(&d.lock);
	d.stop = 0;
#ifdef _WIN32
	d.wake = CreateEventW(NULL, FALSE, FALSE, NULL);
	d.thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
	if (!d.thread) {
		CloseHandle(d.wake);
		DeleteCriticalSection(&d.lock);
		return;
	}
#else
	d.current_fd = -1;
	d.wake_flag = false;
	pthread_mutex_init(&d.wake_lock, NULL);
	pthread_cond_init(&d.wake_cond, NULL);
	if (pthread_create(&d.thread, NULL, worker, NULL) != 0) {
		pthread_cond_destroy(&d.wake_cond);
		pthread_mutex_destroy(&d.wake_lock);
		DeleteCriticalSection(&d.lock);
		return;
	}
#endif
	d.started = true;
}

void discord_set(const struct discord_activity *a)
{
	if (!d.started)
		return;
	static char json[JSON_MAX];
	if (!a)
		json[0] = 0;
	else if (!build_activity(a, json, sizeof(json)))
		return;

	EnterCriticalSection(&d.lock);
	bool changed = strcmp(json, d.json) != 0;
	if (changed) {
		memcpy(d.json, json, sizeof(d.json));
		d.version++;
	}
	LeaveCriticalSection(&d.lock);
	if (changed)
		wake();
}

void discord_stop(void)
{
	if (!d.started)
		return;
	InterlockedExchange(&d.stop, 1);
	wake();
#ifdef _WIN32
	/* a reply that never comes must not hang the exit */
	if (WaitForSingleObject(d.thread, 1500) == WAIT_TIMEOUT) {
		CancelSynchronousIo(d.thread);
		WaitForSingleObject(d.thread, 500);
	}
	CloseHandle(d.thread);
	CloseHandle(d.wake);
#else
	/* the worker clears the status itself; if Discord stops answering,
	 * shutting the socket down unblocks its read */
	struct timespec until;
	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_sec += 2;
	if (pthread_timedjoin_np(d.thread, NULL, &until) != 0) {
		int fd = d.current_fd;
		if (fd >= 0)
			shutdown(fd, SHUT_RDWR);
		pthread_join(d.thread, NULL);
	}
	pthread_cond_destroy(&d.wake_cond);
	pthread_mutex_destroy(&d.wake_lock);
#endif
	DeleteCriticalSection(&d.lock);
	d.started = false;
}
