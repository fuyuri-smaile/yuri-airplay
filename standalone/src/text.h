#pragma once

/* Text and the app icon, drawn on top of a software-painted 32-bit
 * buffer (BGRX, or ARGB whose alpha byte is kept). Windows uses GDI
 * (text-gdi.c), Linux uses SDL_ttf + fontconfig (text-ttf.c). */

#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

enum text_weight {
	TEXT_NORMAL = 400,
	TEXT_SEMIBOLD = 600,
	TEXT_BOLD = 700,
};

enum text_flags {
	TEXT_LEFT = 0,
	TEXT_CENTER = 1 << 0,
	TEXT_RIGHT = 1 << 1,
	TEXT_VCENTER = 1 << 2, /* single line only */
	TEXT_WRAP = 1 << 3,    /* word wrap; otherwise one line */
	TEXT_ELLIPSIS = 1 << 4,
};

struct text_style {
	const wchar_t *face; /* Windows face name; Linux picks its own */
	float px;            /* font height in pixels */
	int weight;          /* enum text_weight */
	bool grayscale;      /* no ClearType (Windows) */
};

struct text_target;

/* Starts drawing onto pixels (width * height, pitch width * 4). */
struct text_target *text_begin(uint32_t *pixels, int width, int height);
/* Finishes; the pixels then hold the text. */
void text_end(struct text_target *t);

void text_draw(struct text_target *t, const struct text_style *st,
	       uint32_t rgb, const wchar_t *s, int x, int y, int w, int h,
	       unsigned flags);

/* Height of s wrapped (TEXT_WRAP) or as one line in width w. */
int text_height(struct text_target *t, const struct text_style *st,
		const wchar_t *s, int w, unsigned flags);

/* Width of s as one line. */
int text_width(struct text_target *t, const struct text_style *st,
	       const wchar_t *s);

/* The program icon, size x size, top-left at (x, y). */
void text_draw_icon(struct text_target *t, int x, int y, int size);

#ifndef _WIN32
/* The logo as an SDL_Surface (for the window icon), or NULL. */
void *text_icon_surface(void);
#endif
