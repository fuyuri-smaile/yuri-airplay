/*
 * In-app updates from GitHub Releases (see updater.h).
 *
 * Every release carries update.txt next to the installer:
 *     version=1.2.0
 *     size=36327329
 *     sha256=<64 hex digits>
 * <releases>/latest/download/update.txt always is the newest release's. The
 * installer then comes from <releases>/download/v<version>/, so a release
 * published in between cannot mix up the two files.
 */

#include "updater.h"

#include "platform.h"

#ifndef _WIN32

void update_init(const char *current_version, const char *releases_url,
		 void (*changed)(void *opaque), void *opaque)
{
	(void)current_version;
	(void)releases_url;
	(void)changed;
	(void)opaque;
}

void update_get(struct update_status *out)
{
	*out = (struct update_status){.state = UPDATE_OFF};
}

void update_check(bool quiet)
{
	(void)quiet;
}

void update_download(void) {}

void update_install(bool thai)
{
	(void)thai;
}

void update_shutdown(void) {}

#else

#include "log.h"

#include <objbase.h>

#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SETUP_FILE "YuriAirPlay-Setup.exe"
/* Same id as AppId in installer/YuriAirPlay.iss */
#define UNINSTALL_KEY                                                       \
	L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"       \
	L"{6F0B7C64-3B7E-4E0A-9C1C-2B6A8E5D4F21}_is1"
/* Created by setup once it runs (after the UAC prompt) */
#define READY_MUTEX L"Local\\YuriAirPlay.UpdateReady"

#define MAX_MANIFEST 4096
#define MAX_SETUP_SIZE (500LL * 1024 * 1024)

enum job { JOB_CHECK, JOB_CHECK_QUIET, JOB_DOWNLOAD, JOB_INSTALL };

static struct {
	bool started;
	CRITICAL_SECTION lock;
	HANDLE thread;
	volatile LONG stop;
	char current[24];
	char url[256];
	void (*changed)(void *opaque);
	void *opaque;

	enum job job;
	bool thai;

	struct update_status status; /* guarded by lock */

	/* from update.txt; used by the worker only */
	long long size;
	char sha256[65];
} u;

static void set_state(enum update_state state, int percent)
{
	EnterCriticalSection(&u.lock);
	bool differs = u.status.state != state || u.status.percent != percent;
	u.status.state = state;
	u.status.percent = percent;
	LeaveCriticalSection(&u.lock);
	if (differs && !u.stop)
		u.changed(u.opaque);
}

/* ---------- versions ---------- */

/* Digits and dots only: the version becomes part of a URL. */
static bool parse_version(const char *s, int v[3])
{
	char tail;
	v[0] = v[1] = v[2] = 0;
	return strspn(s, "0123456789.") == strlen(s) &&
	       sscanf(s, "%5d.%5d.%5d%c", &v[0], &v[1], &v[2], &tail) == 3;
}

static bool newer(const int a[3], const int b[3])
{
	for (int i = 0; i < 3; i++)
		if (a[i] != b[i])
			return a[i] > b[i];
	return false;
}

/* ---------- HTTP ---------- */

struct http {
	HINTERNET session, connect, request;
};

static void http_close(struct http *h)
{
	if (h->request)
		WinHttpCloseHandle(h->request);
	if (h->connect)
		WinHttpCloseHandle(h->connect);
	if (h->session)
		WinHttpCloseHandle(h->session);
	memset(h, 0, sizeof(*h));
}

/* GET; follows redirects (never from https to http) and expects a 200. */
static bool http_get(struct http *h, const char *url)
{
	wchar_t wurl[512], host[128], path[384];
	memset(h, 0, sizeof(*h));
	if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 512))
		return false;
	URL_COMPONENTS c = {.dwStructSize = sizeof(c),
			    .lpszHostName = host,
			    .dwHostNameLength = 128,
			    .lpszUrlPath = path,
			    .dwUrlPathLength = 384};
	if (!WinHttpCrackUrl(wurl, 0, 0, &c))
		return false;

	h->session = WinHttpOpen(L"YuriAirPlay-Updater",
				 WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL,
				 0);
	if (h->session)
		WinHttpSetTimeouts(h->session, 10000, 10000, 15000, 20000);
	if (h->session)
		h->connect = WinHttpConnect(h->session, host, c.nPort, 0);
	if (h->connect)
		h->request = WinHttpOpenRequest(
			h->connect, L"GET", path, NULL, NULL, NULL,
			(c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE
							    : 0) |
				WINHTTP_FLAG_REFRESH);
	DWORD status = 0, len = sizeof(status);
	if (h->request && WinHttpSendRequest(h->request, NULL, 0, NULL, 0, 0, 0) &&
	    WinHttpReceiveResponse(h->request, NULL) &&
	    WinHttpQueryHeaders(h->request,
				WINHTTP_QUERY_STATUS_CODE |
					WINHTTP_QUERY_FLAG_NUMBER,
				NULL, &status, &len, NULL) &&
	    status == 200)
		return true;
	blog(LOG_WARNING, "[update] %s: HTTP %lu, error %lu", url, status,
	     status ? 0 : GetLastError());
	http_close(h);
	return false;
}

/* ---------- the newest version ---------- */

static bool manifest_value(const char *text, const char *key, char *out,
			   size_t size)
{
	size_t klen = strlen(key);
	for (const char *p = text; p && *p;) {
		if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
			p += klen + 1;
			size_t n = strcspn(p, "\r\n");
			if (n >= size)
				return false;
			memcpy(out, p, n);
			out[n] = 0;
			return n > 0;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	return false;
}

static void do_check(bool quiet)
{
	enum update_state failed = quiet ? UPDATE_IDLE : UPDATE_CHECK_FAILED;
	set_state(UPDATE_CHECKING, 0);

	char url[384];
	snprintf(url, sizeof(url), "%s/latest/download/update.txt", u.url);
	struct http h;
	if (!http_get(&h, url)) {
		set_state(failed, 0);
		return;
	}
	char text[MAX_MANIFEST + 1];
	DWORD used = 0, got = 0;
	bool ok = true;
	while (used < MAX_MANIFEST &&
	       (ok = WinHttpReadData(h.request, text + used, MAX_MANIFEST - used,
				     &got)) &&
	       got)
		used += got;
	http_close(&h);
	text[used] = 0;

	char version[24], size[24];
	int cur[3], latest[3];
	if (!ok || !manifest_value(text, "version", version, sizeof(version)) ||
	    !manifest_value(text, "size", size, sizeof(size)) ||
	    !manifest_value(text, "sha256", u.sha256, sizeof(u.sha256)) ||
	    !parse_version(version, latest) || !parse_version(u.current, cur) ||
	    strlen(u.sha256) != 64 || (u.size = _atoi64(size)) <= 0 ||
	    u.size > MAX_SETUP_SIZE) {
		blog(LOG_WARNING, "[update] update.txt is not usable");
		set_state(failed, 0);
		return;
	}
	if (!newer(latest, cur)) {
		blog(LOG_INFO, "[update] %s is the latest version", u.current);
		set_state(UPDATE_LATEST, 0);
		return;
	}
	blog(LOG_INFO, "[update] %s is available (this is %s)", version,
	     u.current);
	EnterCriticalSection(&u.lock);
	strcpy(u.status.version, version);
	LeaveCriticalSection(&u.lock);
	set_state(UPDATE_AVAILABLE, 0);
}

/* ---------- download ---------- */

static bool setup_path(wchar_t *out)
{
	wchar_t dir[MAX_PATH];
	DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
	if (!n || n > MAX_PATH - 64)
		return false;
	wcscat(dir, L"\\Yuri AirPlay");
	CreateDirectoryW(dir, NULL);
	wcscat(dir, L"\\update");
	CreateDirectoryW(dir, NULL);
	_snwprintf(out, MAX_PATH - 1, L"%ls\\" L"" SETUP_FILE, dir);
	out[MAX_PATH - 1] = 0;
	return true;
}

/* Size and SHA-256 of an open file against update.txt. */
static bool verify(HANDLE file)
{
	LARGE_INTEGER size, zero = {0};
	if (!GetFileSizeEx(file, &size) || size.QuadPart != u.size ||
	    !SetFilePointerEx(file, zero, NULL, FILE_BEGIN))
		return false;

	BCRYPT_ALG_HANDLE alg = NULL;
	BCRYPT_HASH_HANDLE hash = NULL;
	unsigned char digest[32], *buf = malloc(1 << 18);
	bool ok = buf &&
		  BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL,
					      0) == 0 &&
		  BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) == 0;
	DWORD got = 0;
	while (ok && (ok = ReadFile(file, buf, 1 << 18, &got, NULL)) && got)
		ok = BCryptHashData(hash, buf, got, 0) == 0;
	ok = ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0;
	if (hash)
		BCryptDestroyHash(hash);
	if (alg)
		BCryptCloseAlgorithmProvider(alg, 0);
	free(buf);

	char hex[65] = "";
	for (int i = 0; ok && i < 32; i++)
		snprintf(hex + i * 2, 3, "%02x", digest[i]);
	return ok && _stricmp(hex, u.sha256) == 0;
}

static bool download_to(const wchar_t *path)
{
	char url[384];
	snprintf(url, sizeof(url), "%s/download/v%s/" SETUP_FILE, u.url,
		 u.status.version);
	struct http h;
	if (!http_get(&h, url))
		return false;
	HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
				  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	char *buf = malloc(1 << 16);
	bool ok = file != INVALID_HANDLE_VALUE && buf;
	long long total = 0;
	DWORD got = 0, written;
	while (ok && !u.stop &&
	       (ok = WinHttpReadData(h.request, buf, 1 << 16, &got)) && got) {
		total += got;
		ok = total <= u.size && WriteFile(file, buf, got, &written, NULL) &&
		     written == got;
		set_state(UPDATE_DOWNLOADING, (int)(total * 100 / u.size));
	}
	free(buf);
	http_close(&h);
	if (ok && !u.stop && !verify(file)) {
		blog(LOG_ERROR, "[update] the download does not match update.txt");
		ok = false;
	}
	if (file != INVALID_HANDLE_VALUE)
		CloseHandle(file);
	ok = ok && !u.stop;
	if (!ok)
		DeleteFileW(path);
	return ok;
}

static void do_download(void)
{
	wchar_t path[MAX_PATH];
	set_state(UPDATE_DOWNLOADING, 0);
	if (setup_path(path) && download_to(path)) {
		blog(LOG_INFO, "[update] %s downloaded", u.status.version);
		set_state(UPDATE_READY, 0);
	} else {
		blog(LOG_WARNING, "[update] download failed");
		set_state(UPDATE_FAILED, 0);
	}
}

/* ---------- install ---------- */

/* Did setup install the copy in dir, for this root (all users / this user)? */
static bool installed_in(HKEY root, const wchar_t *dir)
{
	wchar_t loc[MAX_PATH] = L"";
	DWORD size = sizeof(loc);
	if (RegGetValueW(root, UNINSTALL_KEY, L"InstallLocation",
			 RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, loc,
			 &size) != ERROR_SUCCESS)
		return false;
	size_t n = wcslen(loc);
	if (n && loc[n - 1] == L'\\')
		loc[n - 1] = 0;
	return _wcsicmp(loc, dir) == 0;
}

static bool dir_writable(const wchar_t *dir)
{
	wchar_t probe[MAX_PATH + 32];
	_snwprintf(probe, MAX_PATH + 31, L"%ls\\.update-test", dir);
	probe[MAX_PATH + 31] = 0;
	HANDLE f = CreateFileW(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
			       FILE_FLAG_DELETE_ON_CLOSE, NULL);
	if (f == INVALID_HANDLE_VALUE)
		return false;
	CloseHandle(f);
	return true;
}

static bool setup_is_waiting(void)
{
	HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, READY_MUTEX);
	if (m) {
		CloseHandle(m);
		return true;
	}
	/* an elevated setup's mutex cannot be opened, but it exists */
	return GetLastError() == ERROR_ACCESS_DENIED;
}

static void do_install(void)
{
	wchar_t path[MAX_PATH], dir[MAX_PATH], args[MAX_PATH + 256];
	set_state(UPDATE_INSTALLING, 0);

	DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH);
	wchar_t *slash = n && n < MAX_PATH ? wcsrchr(dir, L'\\') : NULL;
	if (!slash || !setup_path(path)) {
		set_state(UPDATE_FAILED, 0);
		return;
	}
	*slash = 0;

	/* The unzipped copy is updated in place, without shortcuts, firewall
	 * rules or an uninstaller. */
	const wchar_t *mode;
	if (installed_in(HKEY_LOCAL_MACHINE, dir))
		mode = L"/ALLUSERS";
	else if (installed_in(HKEY_CURRENT_USER, dir))
		mode = L"/CURRENTUSER";
	else
		mode = L"/CURRENTUSER /PORTABLE=1";
	if (wcsstr(mode, L"PORTABLE") && !dir_writable(dir)) {
		blog(LOG_WARNING, "[update] the program folder is not writable");
		set_state(UPDATE_FAILED, 0);
		return;
	}

	/* Held open without write sharing, so the file that was verified is
	 * the file that runs. */
	HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
				  OPEN_EXISTING, 0, NULL);
	if (file == INVALID_HANDLE_VALUE || !verify(file)) {
		blog(LOG_ERROR, "[update] the downloaded setup changed");
		if (file != INVALID_HANDLE_VALUE)
			CloseHandle(file);
		set_state(UPDATE_FAILED, 0);
		return;
	}

	/* A trailing backslash would escape the closing quote ("C:\"). */
	_snwprintf(args, MAX_PATH + 255,
		   L"/SILENT /SUPPRESSMSGBOXES /NORESTART /UPDATE=1 %ls /LANG=%ls "
		   L"/DIR=\"%ls%ls\"",
		   mode, u.thai ? L"thai" : L"english", dir,
		   wcslen(dir) == 2 ? L"\\." : L"");
	args[MAX_PATH + 255] = 0;
	blog(LOG_INFO, "[update] starting setup: %ls", args);

	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	SHELLEXECUTEINFOW sei = {.cbSize = sizeof(sei),
				 .fMask = SEE_MASK_NOCLOSEPROCESS |
					  SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI,
				 .lpVerb = L"open",
				 .lpFile = path,
				 .lpParameters = args,
				 .nShow = SW_SHOWNORMAL};
	bool ok = ShellExecuteExW(&sei) && sei.hProcess;
	DWORD err = ok ? 0 : GetLastError();
	CoUninitialize();

	/* Quit only when setup really runs. If the UAC prompt is declined it
	 * exits instead, and the program just stays open. */
	enum update_state result = err == ERROR_CANCELLED ? UPDATE_READY
							  : UPDATE_FAILED;
	while (ok && !u.stop) {
		if (setup_is_waiting()) {
			result = UPDATE_QUIT;
			break;
		}
		if (WaitForSingleObject(sei.hProcess, 150) != WAIT_TIMEOUT) {
			GetExitCodeProcess(sei.hProcess, &err);
			result = UPDATE_READY;
			break;
		}
	}
	if (sei.hProcess)
		CloseHandle(sei.hProcess);
	CloseHandle(file);
	if (result == UPDATE_QUIT)
		blog(LOG_INFO, "[update] setup is running, closing");
	else
		blog(LOG_WARNING, "[update] setup did not run (code %lu)", err);
	set_state(result, 0);
}

/* ---------- worker ---------- */

static DWORD WINAPI worker(void *arg)
{
	(void)arg;
	switch (u.job) {
	case JOB_CHECK:
	case JOB_CHECK_QUIET:
		do_check(u.job == JOB_CHECK_QUIET);
		break;
	case JOB_DOWNLOAD:
		do_download();
		break;
	case JOB_INSTALL:
		do_install();
		break;
	}
	return 0;
}

/* Called from the main thread only; ignored while a job is running. */
static void run(enum job job)
{
	if (!u.started)
		return;
	if (u.thread) {
		/* A job reports its result just before its thread ends, so give
		 * a finished one a moment to go away. */
		struct update_status s;
		update_get(&s);
		bool busy = s.state == UPDATE_CHECKING ||
			    s.state == UPDATE_DOWNLOADING ||
			    s.state == UPDATE_INSTALLING;
		if (WaitForSingleObject(u.thread, busy ? 0 : 1000) == WAIT_TIMEOUT)
			return;
		CloseHandle(u.thread);
	}
	u.job = job;
	u.thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
}

void update_init(const char *current_version, const char *releases_url,
		 void (*changed)(void *opaque), void *opaque)
{
	int v[3];
	if (u.started || !*releases_url || !parse_version(current_version, v))
		return;
	snprintf(u.current, sizeof(u.current), "%s", current_version);
	snprintf(u.url, sizeof(u.url), "%s", releases_url);
	u.changed = changed;
	u.opaque = opaque;
	u.status.state = UPDATE_IDLE;
	InitializeCriticalSection(&u.lock);
	u.started = true;

	/* the setup that installed this version */
	wchar_t path[MAX_PATH];
	if (setup_path(path))
		DeleteFileW(path);
}

void update_get(struct update_status *out)
{
	if (!u.started) {
		memset(out, 0, sizeof(*out)); /* UPDATE_OFF */
		return;
	}
	EnterCriticalSection(&u.lock);
	*out = u.status;
	LeaveCriticalSection(&u.lock);
}

void update_check(bool quiet)
{
	run(quiet ? JOB_CHECK_QUIET : JOB_CHECK);
}

void update_download(void)
{
	run(JOB_DOWNLOAD);
}

void update_install(bool thai)
{
	u.thai = thai;
	run(JOB_INSTALL);
}

void update_shutdown(void)
{
	if (!u.started)
		return;
	InterlockedExchange(&u.stop, 1);
	/* A request that hangs must not keep the program open: the process is
	 * about to end, so a worker that is still busy ends with it. */
	if (u.thread)
		WaitForSingleObject(u.thread, 1500);
}

#endif
