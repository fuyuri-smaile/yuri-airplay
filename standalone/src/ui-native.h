#pragma once

/* Things the desktop provides: message boxes, opening files and links,
 * one running copy, context menus and text input.
 * Windows: ui-win32.c (Win32 API). Linux: ui-linux.c (SDL message boxes,
 * xdg-open, a lock file, zenity/kdialog) plus popup.c for menus. */

#include <stdbool.h>
#include <wchar.h>

#include <SDL.h>

/* ---------- menus (built the same way on every platform) ---------- */

#define MENU_MAX 48
#define MENU_LABEL 64

struct menu_item {
	int id;     /* command, 0 for separators and submenus */
	int parent; /* index of the submenu item, -1 = top level */
	bool checked;
	bool separator;
	bool submenu;
	wchar_t label[MENU_LABEL];
};

struct menu {
	struct menu_item items[MENU_MAX];
	int n;
};

void menu_init(struct menu *m);
/* Returns the new item's index (use it as parent for submenu entries). */
int menu_add(struct menu *m, int parent, int id, const wchar_t *label,
	     bool checked);
int menu_add_submenu(struct menu *m, const wchar_t *label);
void menu_add_separator(struct menu *m, int parent);

/* ---------- desktop ---------- */

void native_message(SDL_Window *parent, const wchar_t *title,
		    const wchar_t *text, bool error);

/* True if no other copy is running (then keeps a lock until exit). */
bool native_single_instance(void);
void native_single_instance_release(void);

/* Opens a file or https link with the default program. */
void native_open(const wchar_t *path_or_url);

#ifdef _WIN32
/* Shows m as a native popup menu; returns the chosen id or 0. */
int native_menu_show(const struct menu *m, SDL_Window *window,
		     bool at_cursor);
#else
/* Asks for one line of text (zenity or kdialog). 1 = OK, 0 = cancelled,
 * -1 = no dialog program available. */
int native_input(const wchar_t *title, const wchar_t *prompt, wchar_t *text,
		 int size);
#endif
