#pragma once

/* The home page: pick the device type and settings, then start receiving.
 * Drawn in software into a BGRX buffer like the status overlay. */

#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

#include "ui-strings.h"

enum home_device {
	HOME_DEV_IPHONE,
	HOME_DEV_IPAD,
	HOME_DEV_MAC,
	HOME_DEV_COUNT,
};

/* Ids of clickable things, returned by home_hit(). */
enum home_control {
	HOME_NONE = 0,
	HOME_START,
	HOME_RENAME,
	HOME_TOPMOST,
	HOME_SHOW_HOME,
	HOME_DISCORD,
	HOME_UPDATE,
	HOME_DEVICE_BASE = 100, /* + enum home_device */
	HOME_COUNT_BASE = 200,  /* + number of receivers (1..) */
	HOME_RES_BASE = 300,    /* + index into the resolution labels */
	HOME_FPS_BASE = 400,    /* + index into the fps labels */
	HOME_LANG_BASE = 500,   /* + enum ui_language */
};

#define HOME_MAX_OPTIONS 6

struct home_state {
	const struct ui_strings *str;
	const wchar_t *name[2];
	int device;
	int receivers;
	int res_count;
	int res_index; /* -1 = none selected */
	const wchar_t *res_labels[HOME_MAX_OPTIONS];
	int fps_count;
	int fps_index;
	const wchar_t *fps_labels[HOME_MAX_OPTIONS];
	int lang_count;
	int language;
	const wchar_t *lang_labels[HOME_MAX_OPTIONS];
	bool topmost;
	bool show_home;
	bool discord;
	/* the update button (top right); no label = hidden */
	const wchar_t *update_label;
	bool update_highlight; /* an update is waiting */
	bool update_clickable;
	float update_progress; /* 0..1 while downloading, else 0 */
	int hover;   /* enum home_control under the mouse */
	int pressed; /* enum home_control held down */
};

/* Logical size the page is designed for; it scales to any window. */
#define HOME_DESIGN_W 960
#define HOME_DESIGN_H 620

bool home_render(uint32_t *pixels, int width, int height,
		 const struct home_state *st);

/* The page background alone (also used behind the status screen). */
void home_paint_background(uint32_t *pixels, int width, int height);

/* The control at (x, y) in pixels, or HOME_NONE. */
int home_hit(const struct home_state *st, int width, int height, int x, int y);
