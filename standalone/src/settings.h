#pragma once

#include <stdbool.h>
#include <wchar.h>

#define SETTINGS_NAME_MAX 64
#define MAX_RECEIVERS 2

struct settings {
	/* per receiver: name shown in iOS/macOS Screen Mirroring and a
	 * persistent random device id */
	wchar_t name[MAX_RECEIVERS][SETTINGS_NAME_MAX];
	char mac[MAX_RECEIVERS][18];
	int receivers; /* how many devices can mirror at once (1..2) */
	int width;     /* 0 = let the device decide */
	int height;
	int fps;
	int device;     /* enum home_device: window shape for iPhone/iPad/Mac */
	bool show_home; /* open on the home page instead of starting at once */
	bool topmost;
	bool discord;          /* show Rich Presence in the Discord app */
	char discord_id[32];   /* Discord application id ("" = build default) */
	bool check_updates;    /* look for a new version at startup */
	int language; /* enum ui_language */

	/* per receiver window */
	bool muted[MAX_RECEIVERS];
	bool has_position[MAX_RECEIVERS];
	int position[MAX_RECEIVERS][4]; /* x, y, w, h of the client area */
};

/* %APPDATA%\Yuri AirPlay (created on demand) */
const wchar_t *settings_dir(void);

void settings_load(struct settings *s);
void settings_save(const struct settings *s);
