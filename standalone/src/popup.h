#pragma once

/* A context menu drawn inside the window (Linux has no toolkit-free native
 * one, and Wayland cannot place separate popup windows). One level is
 * shown at a time: opening a submenu replaces the list, with a "back" row
 * on top. Coordinates are renderer output pixels. */

#include <stdbool.h>

#include <SDL.h>

#include "ui-native.h"

struct popup {
	bool open;
	struct menu menu;
	int level; /* -1 = top level, else index of the open submenu item */
	int ax, ay; /* where it was opened */
	int out_w, out_h;
	float scale;

	int x, y, w, h;
	int rows[MENU_MAX + 1]; /* item index per row, -2 = back row */
	int row_y[MENU_MAX + 2];
	int nrows;
	int hover; /* row, -1 = none */

	SDL_Texture *tex;
	int tex_w, tex_h;
	bool dirty;
};

void popup_show(struct popup *p, const struct menu *m, int x, int y,
		int out_w, int out_h, float scale);
void popup_close(struct popup *p);
void popup_destroy(struct popup *p);

/* Mouse at (x, y): SDL_MOUSEMOTION / SDL_MOUSEBUTTONDOWN / UP.
 * Returns the chosen command id, 0 if none. Clicks outside close it. */
int popup_mouse(struct popup *p, Uint32 type, int x, int y);
/* Keyboard: arrows, Enter, Escape. Returns the chosen id or 0. */
int popup_key(struct popup *p, SDL_Keycode key);

void popup_render(struct popup *p, SDL_Renderer *r);
