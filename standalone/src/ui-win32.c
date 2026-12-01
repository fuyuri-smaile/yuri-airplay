/* ui-native.h on Windows. */

#include "ui-native.h"

#include <SDL_syswm.h>

#include <windows.h>
#include <shellapi.h>

#include <string.h>

/* ---------- desktop ---------- */

static HWND hwnd_of(SDL_Window *w)
{
	if (!w)
		return NULL;
	SDL_SysWMinfo wm;
	SDL_VERSION(&wm.version);
	return SDL_GetWindowWMInfo(w, &wm) ? wm.info.win.window : NULL;
}

void native_message(SDL_Window *parent, const wchar_t *title,
		    const wchar_t *text, bool error)
{
	MessageBoxW(hwnd_of(parent), text, title,
		    (error ? MB_ICONERROR : MB_ICONINFORMATION) | MB_OK);
}

static HANDLE instance;

bool native_single_instance(void)
{
	instance = CreateMutexW(NULL, TRUE, L"Local\\YuriAirPlay.SingleInstance");
	if (instance && GetLastError() == ERROR_ALREADY_EXISTS) {
		CloseHandle(instance);
		instance = NULL;
		return false;
	}
	return true;
}

void native_single_instance_release(void)
{
	if (instance)
		CloseHandle(instance);
	instance = NULL;
}

void native_open(const wchar_t *path_or_url)
{
	ShellExecuteW(NULL, L"open", path_or_url, NULL, NULL, SW_SHOWNORMAL);
}

int native_menu_show(const struct menu *m, SDL_Window *window, bool at_cursor)
{
	HWND hwnd = hwnd_of(window);
	HMENU top = CreatePopupMenu();
	HMENU sub[MENU_MAX] = {0};
	if (!top)
		return 0;

	for (int i = 0; i < m->n; i++)
		if (m->items[i].submenu)
			sub[i] = CreatePopupMenu();

	for (int i = 0; i < m->n; i++) {
		const struct menu_item *it = &m->items[i];
		HMENU into = it->parent >= 0 && sub[it->parent] ? sub[it->parent]
								: top;
		if (it->separator)
			AppendMenuW(into, MF_SEPARATOR, 0, NULL);
		else if (it->submenu && sub[i])
			AppendMenuW(into, MF_POPUP, (UINT_PTR)sub[i], it->label);
		else
			AppendMenuW(into,
				    MF_STRING | (it->checked ? MF_CHECKED : 0),
				    (UINT_PTR)it->id, it->label);
	}

	POINT pt;
	if (at_cursor || !hwnd) {
		GetCursorPos(&pt);
	} else {
		RECT r;
		GetWindowRect(hwnd, &r);
		pt.x = (r.left + r.right) / 2;
		pt.y = (r.top + r.bottom) / 2;
	}
	if (hwnd)
		SetForegroundWindow(hwnd);
	int cmd = (int)TrackPopupMenu(top,
				      TPM_RETURNCMD | TPM_RIGHTBUTTON |
					      TPM_NONOTIFY,
				      pt.x, pt.y, 0, hwnd, NULL);
	DestroyMenu(top); /* also destroys the submenus */
	return cmd;
}
