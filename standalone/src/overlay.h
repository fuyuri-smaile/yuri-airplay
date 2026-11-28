#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

/* The idle/status screen shown while nothing is being mirrored. */
struct overlay_content {
	const wchar_t *status;   /* small label above the name */
	bool status_is_error;
	const wchar_t *headline; /* large: receiver name or error title */
	const wchar_t *body;     /* paragraph, may contain \n */
	const wchar_t *note;     /* dim line under the body */
	const wchar_t *hint;     /* bottom line */
	const wchar_t *font;     /* face name */
};

/* Renders into a top-down 32-bit BGRX buffer of width*height pixels
 * (pitch = width * 4). Returns false on GDI failure. */
bool overlay_render(uint32_t *pixels, int width, int height,
		    const struct overlay_content *c);
