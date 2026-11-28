#pragma once

/* Discord Rich Presence over Discord's local IPC pipe
 * (\\.\pipe\discord-ipc-N). No Discord SDK needed: a background thread
 * connects when the Discord app is running, reconnects when it restarts,
 * and sends the newest activity. Nothing leaves the PC except through the
 * user's own Discord client. */

#include <stdbool.h>
#include <stdint.h>

struct discord_activity {
	const char *details;     /* first line (UTF-8) */
	const char *state;       /* second line (UTF-8), may be NULL */
	int64_t start;           /* unix seconds for "elapsed", 0 = none */
	const char *large_image; /* asset key or https URL, may be NULL */
	const char *large_text;  /* tooltip, may be NULL */
	const char *button_label; /* button shown to others, may be NULL */
	const char *button_url;
};

/* Starts the worker. Does nothing if client_id is empty. */
void discord_start(const char *client_id);

/* Sets the shown activity (copied), or clears it with NULL.
 * Repeats of the same activity are ignored. */
void discord_set(const struct discord_activity *a);

/* Clears the activity and stops the worker. */
void discord_stop(void);
