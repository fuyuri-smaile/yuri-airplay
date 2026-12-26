#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"

#ifndef _WIN32
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#endif

#define SECTION L"receiver"

#define APP_DIR_NAME L"Yuri AirPlay"
#define OLD_DIR_NAME L"AirPlay Receiver" /* before the rename */

/* Receiver 1 keeps the original key names so old settings carry over. */
static const wchar_t *const name_key[MAX_RECEIVERS] = {L"name", L"name2"};
static const wchar_t *const mac_key[MAX_RECEIVERS] = {L"device_id",
						       L"device_id2"};
static const wchar_t *const muted_key[MAX_RECEIVERS] = {L"muted", L"muted2"};
static const wchar_t *const position_key[MAX_RECEIVERS] = {L"position",
							   L"position2"};

static wchar_t dir_path[MAX_PATH];
static wchar_t ini_path[MAX_PATH];

#ifdef _WIN32
const wchar_t *settings_dir(void)
{
	if (dir_path[0])
		return dir_path;

	const wchar_t *appdata = _wgetenv(L"APPDATA");
	if (appdata && *appdata) {
		/* Carry settings over from the old program name */
		wchar_t old_path[MAX_PATH];
		_snwprintf(old_path, MAX_PATH - 1, L"%s\\" OLD_DIR_NAME, appdata);
		old_path[MAX_PATH - 1] = 0;
		_snwprintf(dir_path, MAX_PATH - 1, L"%s\\" APP_DIR_NAME,
			   appdata);
		if (GetFileAttributesW(dir_path) == INVALID_FILE_ATTRIBUTES &&
		    GetFileAttributesW(old_path) != INVALID_FILE_ATTRIBUTES)
			MoveFileW(old_path, dir_path);
	} else {
		/* Portable fallback: next to the executable */
		GetModuleFileNameW(NULL, dir_path, MAX_PATH);
		wchar_t *slash = wcsrchr(dir_path, L'\\');
		if (slash)
			*slash = 0;
	}
	CreateDirectoryW(dir_path, NULL);
	return dir_path;
}
#else
/* $XDG_CONFIG_HOME/yuri-airplay, normally ~/.config/yuri-airplay */
const wchar_t *settings_dir(void)
{
	if (dir_path[0])
		return dir_path;
	char path[MAX_PATH];
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = getenv("HOME");
	if (xdg && *xdg == '/')
		snprintf(path, sizeof(path), "%s", xdg);
	else if (home && *home)
		snprintf(path, sizeof(path), "%s/.config", home);
	else
		snprintf(path, sizeof(path), "/tmp");
	mkdir(path, 0700);
	strncat(path, "/yuri-airplay", sizeof(path) - strlen(path) - 1);
	if (mkdir(path, 0700) != 0 && errno != EEXIST)
		fprintf(stderr, "cannot create %s\n", path);
	MultiByteToWideChar(CP_UTF8, 0, path, -1, dir_path, MAX_PATH);
	return dir_path;
}
#endif

static const wchar_t *settings_file(void)
{
	if (!ini_path[0])
		_snwprintf(ini_path, MAX_PATH - 1, L"%ls" PATH_SEP L"settings.ini",
			   settings_dir());
	return ini_path;
}

static bool valid_mac(const char *mac)
{
	unsigned int b[6];
	char tail;
	return mac && strlen(mac) == 17 &&
	       sscanf(mac, "%2x:%2x:%2x:%2x:%2x:%2x%c", &b[0], &b[1], &b[2],
		      &b[3], &b[4], &b[5], &tail) == 6;
}

static void generate_mac(char *mac, size_t len)
{
	unsigned char b[6];
#ifdef _WIN32
	LARGE_INTEGER seed;
	QueryPerformanceCounter(&seed);
	srand((unsigned)(seed.LowPart ^ GetCurrentProcessId()));
#else
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	srand((unsigned)(ts.tv_nsec ^ ts.tv_sec ^ GetCurrentProcessId()));
#endif
	for (int i = 0; i < 6; i++)
		b[i] = (unsigned char)(rand() & 0xff);
	b[0] = (unsigned char)((b[0] & 0xfc) | 0x02); /* locally administered */
	snprintf(mac, len, "%02x:%02x:%02x:%02x:%02x:%02x", b[0], b[1], b[2],
		 b[3], b[4], b[5]);
}

void settings_load(struct settings *s)
{
	const wchar_t *file = settings_file();
	wchar_t buf[128];

	memset(s, 0, sizeof(*s));

	bool save = false;
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		GetPrivateProfileStringW(SECTION, name_key[i], L"", s->name[i],
					 SETTINGS_NAME_MAX, file);
		if (!s->name[i][0]) {
			if (i == 0)
				wcscpy(s->name[0], L"Yuri AirPlay");
			else
				_snwprintf(s->name[i], SETTINGS_NAME_MAX - 1,
					   L"%ls %d", s->name[0], i + 1);
		}

		GetPrivateProfileStringW(SECTION, mac_key[i], L"", buf, 64, file);
		WideCharToMultiByte(CP_UTF8, 0, buf, -1, s->mac[i],
				    sizeof(s->mac[i]), NULL, NULL);
		if (!valid_mac(s->mac[i])) {
			generate_mac(s->mac[i], sizeof(s->mac[i]));
			save = true;
		}
	}

	s->receivers = (int)GetPrivateProfileIntW(SECTION, L"receivers", 1, file);
	if (s->receivers < 1 || s->receivers > MAX_RECEIVERS)
		s->receivers = 1;

	GetPrivateProfileStringW(SECTION, L"resolution", L"0x0", buf, 64, file);
	if (swscanf(buf, L"%dx%d", &s->width, &s->height) != 2 ||
	    s->width < 0 || s->height < 0 || s->width > 8192 ||
	    s->height > 8192 || !s->width != !s->height) {
		s->width = 0;
		s->height = 0;
	}

	s->fps = (int)GetPrivateProfileIntW(SECTION, L"fps", 60, file);
	if (s->fps < 1 || s->fps > 240)
		s->fps = 60;

	s->device = (int)GetPrivateProfileIntW(SECTION, L"device", 0, file);
	if (s->device < 0 || s->device > 2)
		s->device = 0;
	s->show_home = GetPrivateProfileIntW(L"window", L"show_home", 1, file) != 0;

	s->topmost = GetPrivateProfileIntW(L"window", L"topmost", 0, file) != 0;
	s->discord = GetPrivateProfileIntW(L"discord", L"enabled", 1, file) != 0;
	GetPrivateProfileStringW(L"discord", L"client_id", L"", buf, 64, file);
	WideCharToMultiByte(CP_UTF8, 0, buf, -1, s->discord_id,
			    sizeof(s->discord_id), NULL, NULL);
	s->check_updates =
		GetPrivateProfileIntW(L"update", L"check", 1, file) != 0;
	s->language = (int)GetPrivateProfileIntW(L"window", L"language", 0, file);

	for (int i = 0; i < MAX_RECEIVERS; i++) {
		s->muted[i] = GetPrivateProfileIntW(L"window", muted_key[i], 0,
						    file) != 0;

		int *p = s->position[i];
		GetPrivateProfileStringW(L"window", position_key[i], L"", buf, 64,
					 file);
		s->has_position[i] = swscanf(buf, L"%d,%d,%d,%d", &p[0], &p[1],
					     &p[2], &p[3]) == 4 &&
				     p[2] >= 160 && p[3] >= 90;
	}

	if (save)
		settings_save(s);
}

void settings_save(const struct settings *s)
{
	const wchar_t *file = settings_file();
	wchar_t buf[64];

	/* The *PrivateProfile* APIs only write Unicode when the file already
	 * starts with a UTF-16 BOM; create it that way so non-ASCII names
	 * (e.g. Thai) survive. */
#ifdef _WIN32
	if (GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES) {
		HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_NEW,
				       FILE_ATTRIBUTE_NORMAL, NULL);
		if (h != INVALID_HANDLE_VALUE) {
			DWORD written;
			const unsigned char bom[2] = {0xff, 0xfe};
			WriteFile(h, bom, sizeof(bom), &written, NULL);
			CloseHandle(h);
		}
	}
#endif

	for (int i = 0; i < MAX_RECEIVERS; i++) {
		WritePrivateProfileStringW(SECTION, name_key[i], s->name[i], file);
		MultiByteToWideChar(CP_UTF8, 0, s->mac[i], -1, buf, 64);
		WritePrivateProfileStringW(SECTION, mac_key[i], buf, file);
	}

	_snwprintf(buf, 63, L"%d", s->receivers);
	WritePrivateProfileStringW(SECTION, L"receivers", buf, file);

	_snwprintf(buf, 63, L"%dx%d", s->width, s->height);
	WritePrivateProfileStringW(SECTION, L"resolution", buf, file);

	_snwprintf(buf, 63, L"%d", s->fps);
	WritePrivateProfileStringW(SECTION, L"fps", buf, file);

	_snwprintf(buf, 63, L"%d", s->device);
	WritePrivateProfileStringW(SECTION, L"device", buf, file);
	WritePrivateProfileStringW(L"window", L"show_home",
				   s->show_home ? L"1" : L"0", file);

	WritePrivateProfileStringW(L"window", L"topmost",
				   s->topmost ? L"1" : L"0", file);
	WritePrivateProfileStringW(L"discord", L"enabled",
				   s->discord ? L"1" : L"0", file);
	WritePrivateProfileStringW(L"update", L"check",
				   s->check_updates ? L"1" : L"0", file);
	if (s->discord_id[0]) {
		MultiByteToWideChar(CP_UTF8, 0, s->discord_id, -1, buf, 64);
		WritePrivateProfileStringW(L"discord", L"client_id", buf, file);
	}
	for (int i = 0; i < MAX_RECEIVERS; i++) {
		WritePrivateProfileStringW(L"window", muted_key[i],
					   s->muted[i] ? L"1" : L"0", file);
		if (s->has_position[i]) {
			const int *p = s->position[i];
			_snwprintf(buf, 63, L"%d,%d,%d,%d", p[0], p[1], p[2], p[3]);
			WritePrivateProfileStringW(L"window", position_key[i], buf,
						   file);
		}
	}

	_snwprintf(buf, 63, L"%d", s->language);
	WritePrivateProfileStringW(L"window", L"language", buf, file);
}
