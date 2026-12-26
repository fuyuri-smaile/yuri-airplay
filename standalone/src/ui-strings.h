#pragma once

#include <wchar.h>

enum ui_language {
	UI_LANG_AUTO,
	UI_LANG_ENGLISH,
	UI_LANG_THAI,
};

struct ui_strings {
	const wchar_t *font;

	/* status screen */
	const wchar_t *status_starting;
	const wchar_t *status_ready;
	const wchar_t *status_connecting;
	const wchar_t *status_error;
	const wchar_t *ready_body_fmt; /* %ls = receiver name */
	const wchar_t *ready_note;
	const wchar_t *hint;
	const wchar_t *err_bonjour_title;
	const wchar_t *err_bonjour_body;
	const wchar_t *err_bonjour_stopped_title;
	const wchar_t *err_bonjour_stopped_body;
	const wchar_t *err_start_title;
	const wchar_t *err_start_body;

	/* context menu */
	const wchar_t *m_fullscreen;
	const wchar_t *m_topmost;
	const wchar_t *m_mute;
	const wchar_t *m_rename;
	const wchar_t *m_resolution;
	const wchar_t *m_res_native;
	const wchar_t *m_fps;
	const wchar_t *m_devices;
	const wchar_t *m_devices_1;
	const wchar_t *m_devices_2;
	const wchar_t *m_restart;
	const wchar_t *m_language;
	const wchar_t *m_lang_auto;
	const wchar_t *m_open_log;
	const wchar_t *m_get_bonjour;
	const wchar_t *m_exit;

	/* rename dialog */
	const wchar_t *rename_title;
	const wchar_t *rename_prompt;
	const wchar_t *rename_prompt2;
	const wchar_t *name_too_long;
	const wchar_t *names_must_differ;
	const wchar_t *ok;
	const wchar_t *cancel;

	/* home screen */
	const wchar_t *home_subtitle;
	const wchar_t *home_name_label;
	const wchar_t *home_rename;
	const wchar_t *home_device_title;
	const wchar_t *home_settings_title;
	const wchar_t *dev_iphone_desc;
	const wchar_t *dev_ipad_desc;
	const wchar_t *dev_mac_desc;
	const wchar_t *home_devices;
	const wchar_t *home_one;
	const wchar_t *home_two;
	const wchar_t *home_auto;
	const wchar_t *home_topmost;
	const wchar_t *home_show_home;
	const wchar_t *home_start;
	const wchar_t *home_start_hint;
	const wchar_t *m_home;
	const wchar_t *home_discord;

	/* in-app update (%ls = version) */
	const wchar_t *up_idle;
	const wchar_t *up_checking;
	const wchar_t *up_latest;
	const wchar_t *up_available;
	const wchar_t *up_downloading; /* %d = percent */
	const wchar_t *up_ready;
	const wchar_t *up_installing;
	const wchar_t *up_check_failed;
	const wchar_t *up_failed;

	/* Discord status (%ls = iPhone / iPad / Mac) */
	const wchar_t *dc_home;
	const wchar_t *dc_waiting;
	const wchar_t *dc_waiting_state;
	const wchar_t *dc_mirroring;
	const wchar_t *dc_mirroring_two;
	const wchar_t *dc_button;

	const wchar_t *muted_suffix;
	const wchar_t *already_running;
	const wchar_t *startup_failed;
};

/* UI_LANG_AUTO: Thai when Windows' display language is Thai, else English. */
const struct ui_strings *ui_strings_get(int language);
