#pragma once

/* In-app updates: asks GitHub Releases for the newest version, downloads its
 * installer, checks it and runs it silently. Setup waits for this program to
 * quit, replaces the files and starts it again.
 * Windows only; on Linux every call is a no-op and the state stays OFF. */

#include <stdbool.h>
#include <wchar.h>

enum update_state {
	UPDATE_OFF,          /* not available in this build */
	UPDATE_IDLE,         /* not checked yet, or the quiet check failed */
	UPDATE_CHECKING,
	UPDATE_LATEST,       /* this is the newest version */
	UPDATE_AVAILABLE,
	UPDATE_DOWNLOADING,
	UPDATE_READY,        /* downloaded and verified */
	UPDATE_INSTALLING,   /* setup started, maybe waiting for the UAC prompt */
	UPDATE_QUIT,         /* setup is waiting for this program to exit */
	UPDATE_CHECK_FAILED,
	UPDATE_FAILED,       /* download or install failed; can be retried */
};

struct update_status {
	enum update_state state;
	int percent;         /* while downloading */
	char version[24];    /* the newer version, once known */
};

/* changed() is called from a worker thread whenever the status changes. */
void update_init(const char *current_version, const char *releases_url,
		 void (*changed)(void *opaque), void *opaque);
void update_get(struct update_status *out);

/* quiet: a failure is not shown (the check at startup). */
void update_check(bool quiet);
void update_download(void);
void update_install(bool thai);

void update_shutdown(void);
