/*
 * Discord Rich Presence through the local IPC pipe.
 *
 * Frame format: uint32 opcode, uint32 length (little endian), JSON payload.
 *   op 0 HANDSHAKE {"v":1,"client_id":"..."}  -> READY
 *   op 1 FRAME     {"cmd":"SET_ACTIVITY","args":{"pid":..,"activity":..},"nonce":..}
 *   op 2 CLOSE, op 3 PING (answer with op 4 PONG and the same payload)
 */

#include "discord.h"
#include "log.h"

#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
	HANDLE thread;
	HANDLE wake;
	CRITICAL_SECTION lock;
	bool started;
	volatile LONG stop;
	char client_id[32];
	bool bad_id; /* Discord rejected the application id: give up */

	/* guarded by lock */
	char json[JSON_MAX]; /* activity object, "" = clear */
	unsigned version;
} d;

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

static bool write_all(HANDLE h, const void *data, DWORD n)
{
	const char *p = data;
	while (n) {
		DWORD done = 0;
		if (!WriteFile(h, p, n, &done, NULL) || !done)
			return false;
		p += done;
		n -= done;
	}
	return true;
}

static bool read_all(HANDLE h, void *data, DWORD n)
{
	char *p = data;
	while (n) {
		DWORD done = 0;
		if (!ReadFile(h, p, n, &done, NULL) || !done)
			return false;
		p += done;
		n -= done;
	}
	return true;
}

static bool send_frame(HANDLE h, uint32_t op, const char *json)
{
	uint32_t len = (uint32_t)strlen(json);
	uint32_t header[2] = {op, len};
	return write_all(h, header, sizeof(header)) && write_all(h, json, len);
}

/* Reads one frame; the payload is NUL-terminated (truncated if huge). */
static bool read_frame(HANDLE h, uint32_t *op, char *payload, size_t cap)
{
	uint32_t header[2];
	if (!read_all(h, header, sizeof(header)))
		return false;
	*op = header[0];
	uint32_t len = header[1];
	if (len > MAX_PAYLOAD)
		return false;
	size_t keep = len < cap - 1 ? len : cap - 1;
	if (keep && !read_all(h, payload, (DWORD)keep))
		return false;
	payload[keep] = 0;
	char sink[512];
	for (uint32_t rest = len - (uint32_t)keep; rest;) {
		DWORD n = rest < sizeof(sink) ? rest : sizeof(sink);
		if (!read_all(h, sink, n))
			return false;
		rest -= n;
	}
	return true;
}

/* Reads a frame, answering pings, until a real reply arrives. */
static bool read_reply(HANDLE h, char *payload, size_t cap)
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

static HANDLE connect_pipe(void)
{
	for (int i = 0; i < 10; i++) {
		wchar_t name[64];
		_snwprintf(name, 63, L"\\\\.\\pipe\\discord-ipc-%d", i);
		name[63] = 0;
		HANDLE h = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0,
				       NULL, OPEN_EXISTING, 0, NULL);
		if (h == INVALID_HANDLE_VALUE)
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
		CloseHandle(h);
		if (strstr(reply, "\"code\":4000")) {
			blog(LOG_WARNING, "[discord] application id %s was "
			     "rejected; Rich Presence is off", d.client_id);
			d.bad_id = true;
			break;
		}
		blog(LOG_WARNING, "[discord] handshake failed on pipe %d", i);
	}
	return INVALID_HANDLE_VALUE;
}

static bool send_activity(HANDLE h, const char *activity, unsigned nonce)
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
static bool drain(HANDLE h)
{
	DWORD avail = 0;
	if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL))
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
		if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL))
			return false;
	}
	return true;
}

static DWORD WINAPI worker(void *arg)
{
	(void)arg;
	HANDLE pipe = INVALID_HANDLE_VALUE;
	unsigned sent = 0; /* version shown in Discord; 0 = nothing yet */
	DWORD last_send = 0;
	bool sent_any = false;
	static char activity[JSON_MAX];

	while (!d.stop) {
		if (d.bad_id) {
			WaitForSingleObject(d.wake, INFINITE);
			continue;
		}
		if (pipe == INVALID_HANDLE_VALUE) {
			pipe = connect_pipe();
			if (pipe == INVALID_HANDLE_VALUE) {
				WaitForSingleObject(d.wake, RECONNECT_MS);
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
				CloseHandle(pipe);
				pipe = INVALID_HANDLE_VALUE;
				continue;
			}
		}

		WaitForSingleObject(d.wake, wait);
		if (!d.stop && !drain(pipe)) {
			blog(LOG_INFO, "[discord] disconnected");
			CloseHandle(pipe);
			pipe = INVALID_HANDLE_VALUE;
		}
	}

	if (pipe != INVALID_HANDLE_VALUE) {
		send_activity(pipe, "", ++sent);
		CloseHandle(pipe);
	}
	return 0;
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
	d.wake = CreateEventW(NULL, FALSE, FALSE, NULL);
	d.stop = 0;
	d.thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
	if (!d.thread) {
		CloseHandle(d.wake);
		DeleteCriticalSection(&d.lock);
		return;
	}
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
		SetEvent(d.wake);
}

void discord_stop(void)
{
	if (!d.started)
		return;
	InterlockedExchange(&d.stop, 1);
	SetEvent(d.wake);
	/* a reply that never comes must not hang the exit */
	if (WaitForSingleObject(d.thread, 1500) == WAIT_TIMEOUT) {
		CancelSynchronousIo(d.thread);
		WaitForSingleObject(d.thread, 500);
	}
	CloseHandle(d.thread);
	CloseHandle(d.wake);
	DeleteCriticalSection(&d.lock);
	d.started = false;
}
