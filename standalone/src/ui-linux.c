/* ui-native.h on Linux. Menus are drawn inside the window (popup.c). */

#include "ui-native.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

#include "log.h"
#include "platform.h"

static char *utf8_dup(const wchar_t *s)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, s ? s : L"", -1, NULL, 0, NULL,
				    NULL);
	char *out = malloc(n > 0 ? (size_t)n : 1);
	if (!out)
		return NULL;
	if (n <= 0 || !WideCharToMultiByte(CP_UTF8, 0, s ? s : L"", -1, out, n,
					   NULL, NULL))
		out[0] = 0;
	return out;
}

void native_message(SDL_Window *parent, const wchar_t *title,
		    const wchar_t *text, bool error)
{
	char *t = utf8_dup(title), *m = utf8_dup(text);
	if (t && m &&
	    SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR
					   : SDL_MESSAGEBOX_INFORMATION,
				     t, m, parent) != 0)
		fprintf(stderr, "%s: %s\n", t, m);
	free(t);
	free(m);
}

/* ---------- one running copy: a lock file ---------- */

static int lock_fd = -1;

bool native_single_instance(void)
{
	char path[512];
	const char *dir = getenv("XDG_RUNTIME_DIR");
	if (dir && *dir)
		snprintf(path, sizeof(path), "%s/yuri-airplay.lock", dir);
	else
		snprintf(path, sizeof(path), "/tmp/yuri-airplay-%u.lock",
			 (unsigned)getuid());
	lock_fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (lock_fd < 0)
		return true; /* cannot tell: let it run */
	if (flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
		close(lock_fd);
		lock_fd = -1;
		return errno != EWOULDBLOCK;
	}
	return true;
}

void native_single_instance_release(void)
{
	if (lock_fd >= 0)
		close(lock_fd); /* releases the lock */
	lock_fd = -1;
}

/* ---------- child programs ---------- */

/* Runs argv detached (xdg-open may keep running for a long time). */
static void spawn_detached(char *const argv[])
{
	pid_t pid = fork();
	if (pid < 0)
		return;
	if (pid == 0) {
		setsid();
		if (fork() == 0) {
			int null = open("/dev/null", O_RDWR);
			if (null >= 0) {
				dup2(null, 0);
				dup2(null, 1);
				dup2(null, 2);
			}
			execvp(argv[0], argv);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
}

void native_open(const wchar_t *path_or_url)
{
	char *target = utf8_dup(path_or_url);
	if (!target)
		return;
	char *argv[] = {"xdg-open", target, NULL};
	spawn_detached(argv);
	free(target);
}

/* Runs argv, returns its exit status (-1 if it could not start) and
 * the first line of its output in out. */
static int run_capture(char *const argv[], char *out, size_t size)
{
	int fds[2];
	if (pipe(fds) != 0)
		return -1;
	pid_t pid = fork();
	if (pid < 0) {
		close(fds[0]);
		close(fds[1]);
		return -1;
	}
	if (pid == 0) {
		dup2(fds[1], 1);
		close(fds[0]);
		close(fds[1]);
		int null = open("/dev/null", O_WRONLY);
		if (null >= 0)
			dup2(null, 2);
		execvp(argv[0], argv);
		_exit(127);
	}
	close(fds[1]);
	size_t len = 0;
	for (;;) {
		char buf[256];
		ssize_t n = read(fds[0], buf, sizeof(buf));
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		for (ssize_t i = 0; i < n && len + 1 < size; i++)
			out[len++] = buf[i];
	}
	close(fds[0]);
	out[len] = 0;
	char *nl = strchr(out, '\n');
	if (nl)
		*nl = 0;
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	if (!WIFEXITED(status))
		return -1;
	return WEXITSTATUS(status);
}

int native_input(const wchar_t *title, const wchar_t *prompt, wchar_t *text,
		 int size)
{
	char *t = utf8_dup(title), *p = utf8_dup(prompt), *v = utf8_dup(text);
	char out[1024];
	int result = -1;
	if (t && p && v) {
		char *zenity[] = {"zenity",      "--entry",   "--title",
				  t,             "--text",    p,
				  "--entry-text", v,          NULL};
		int rc = run_capture(zenity, out, sizeof(out));
		if (rc == 127 || rc < 0) {
			char *kdialog[] = {"kdialog", "--title", t,
					   "--inputbox", p, v, NULL};
			rc = run_capture(kdialog, out, sizeof(out));
		}
		if (rc == 0) {
			MultiByteToWideChar(CP_UTF8, 0, out, -1, text, size);
			text[size - 1] = 0;
			result = 1;
		} else if (rc == 1) {
			result = 0; /* cancelled */
		} else {
			blog(LOG_WARNING, "[ui] neither zenity nor kdialog works");
		}
	}
	free(t);
	free(p);
	free(v);
	return result;
}
