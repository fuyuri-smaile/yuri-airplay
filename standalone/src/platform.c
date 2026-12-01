/* POSIX versions of the Win32 basics declared in platform.h. */

#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void path_to_utf8(const wchar_t *path, char *out, int out_size)
{
	if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, out, out_size, NULL,
				 NULL))
		out[0] = 0;
}

#ifndef _WIN32

/* ---------- UTF-8 <-> UTF-32 ---------- */

static int put_utf8(uint32_t c, char *out)
{
	if (c < 0x80) {
		out[0] = (char)c;
		return 1;
	}
	if (c < 0x800) {
		out[0] = (char)(0xc0 | (c >> 6));
		out[1] = (char)(0x80 | (c & 0x3f));
		return 2;
	}
	if (c < 0x10000) {
		out[0] = (char)(0xe0 | (c >> 12));
		out[1] = (char)(0x80 | ((c >> 6) & 0x3f));
		out[2] = (char)(0x80 | (c & 0x3f));
		return 3;
	}
	out[0] = (char)(0xf0 | (c >> 18));
	out[1] = (char)(0x80 | ((c >> 12) & 0x3f));
	out[2] = (char)(0x80 | ((c >> 6) & 0x3f));
	out[3] = (char)(0x80 | (c & 0x3f));
	return 4;
}

int WideCharToMultiByte(unsigned cp, DWORD flags, const wchar_t *in,
			int in_len, char *out, int out_size, const char *def,
			BOOL *used_def)
{
	(void)cp;
	(void)flags;
	(void)def;
	if (used_def)
		*used_def = FALSE;
	if (!in)
		return 0;
	size_t n = in_len < 0 ? wcslen(in) + 1 : (size_t)in_len;
	int total = 0;
	for (size_t i = 0; i < n; i++) {
		uint32_t c = (uint32_t)in[i];
		if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
			c = 0xfffd;
		char tmp[4];
		int k = put_utf8(c, tmp);
		if (out_size > 0) {
			if (total + k > out_size)
				return 0; /* buffer too small, like Win32 */
			memcpy(out + total, tmp, (size_t)k);
		}
		total += k;
	}
	return total;
}

int MultiByteToWideChar(unsigned cp, DWORD flags, const char *in, int in_len,
			wchar_t *out, int out_size)
{
	(void)cp;
	(void)flags;
	if (!in)
		return 0;
	const unsigned char *s = (const unsigned char *)in;
	size_t n = in_len < 0 ? strlen(in) + 1 : (size_t)in_len;
	int total = 0;
	for (size_t i = 0; i < n;) {
		uint32_t c = s[i];
		int extra = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
		if (c >= 0x80 && c < 0xc0) {
			c = 0xfffd; /* stray continuation byte */
			extra = 0;
		} else if (extra) {
			c &= 0x3f >> extra;
		}
		i++;
		for (int k = 0; k < extra; k++, i++) {
			if (i >= n || (s[i] & 0xc0) != 0x80) {
				c = 0xfffd;
				break;
			}
			c = (c << 6) | (s[i] & 0x3f);
		}
		if (out_size > 0) {
			if (total >= out_size)
				return 0;
			out[total] = (wchar_t)c;
		}
		total++;
	}
	return total;
}

/* ---------- INI files ----------
 * Small and simple: the whole file is read and rewritten on each write,
 * which is fine for a settings file of a few hundred bytes. */

struct ini_buf {
	char *data;
	size_t len;
};

static void read_file(const wchar_t *file, struct ini_buf *b)
{
	char path[MAX_PATH];
	path_to_utf8(file, path, sizeof(path));
	b->data = NULL;
	b->len = 0;
	FILE *f = fopen(path, "rb");
	if (!f)
		return;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (size > 0 && size < (1 << 20)) {
		b->data = malloc((size_t)size + 1);
		if (b->data) {
			b->len = fread(b->data, 1, (size_t)size, f);
			b->data[b->len] = 0;
		}
	}
	fclose(f);
}

/* Finds [section] key= in text. Returns the start of the value and its
 * length; *line_start / *line_end bound the whole line (for replacing),
 * *section_end is where a new key of that section goes. */
static const char *ini_find(const char *text, const char *section,
			    const char *key, size_t *value_len,
			    const char **line_start, const char **line_end,
			    const char **section_end)
{
	bool in_section = false;
	*section_end = NULL;
	for (const char *p = text; p && *p;) {
		const char *eol = strchr(p, '\n');
		const char *next = eol ? eol + 1 : p + strlen(p);
		const char *q = p;
		while (*q == ' ' || *q == '\t')
			q++;
		size_t line_len = (size_t)((eol ? eol : next) - q);
		while (line_len && (q[line_len - 1] == '\r' ||
				    q[line_len - 1] == ' '))
			line_len--;

		if (*q == '[') {
			if (in_section)
				return NULL; /* key not in this section */
			const char *close = memchr(q, ']', line_len);
			in_section = close && (size_t)(close - q - 1) ==
						      strlen(section) &&
				     !strncasecmp(q + 1, section,
						  strlen(section));
			if (in_section)
				*section_end = next;
		} else if (in_section && line_len) {
			if (*q != ';' && *q != '#')
				*section_end = next;
			const char *eq = memchr(q, '=', line_len);
			if (eq) {
				size_t klen = (size_t)(eq - q);
				while (klen && (q[klen - 1] == ' ' ||
						q[klen - 1] == '\t'))
					klen--;
				if (klen == strlen(key) &&
				    !strncasecmp(q, key, klen)) {
					const char *v = eq + 1;
					while (*v == ' ' || *v == '\t')
						v++;
					*value_len = (size_t)(q + line_len - v);
					if ((long)*value_len < 0)
						*value_len = 0;
					*line_start = p;
					*line_end = next;
					return v;
				}
			}
		}
		p = next;
	}
	return NULL;
}

DWORD GetPrivateProfileStringW(const wchar_t *section, const wchar_t *key,
			       const wchar_t *def, wchar_t *out, DWORD size,
			       const wchar_t *file)
{
	if (!out || !size)
		return 0;
	char sec8[256], key8[256];
	path_to_utf8(section, sec8, sizeof(sec8));
	path_to_utf8(key, key8, sizeof(key8));

	struct ini_buf b;
	read_file(file, &b);
	size_t vlen = 0;
	const char *ls, *le, *se;
	const char *v = b.data ? ini_find(b.data, sec8, key8, &vlen, &ls, &le,
					  &se)
			       : NULL;
	if (v) {
		char *tmp = malloc(vlen + 1);
		if (tmp) {
			memcpy(tmp, v, vlen);
			tmp[vlen] = 0;
			if (!MultiByteToWideChar(CP_UTF8, 0, tmp, -1, out,
						 (int)size))
				out[0] = 0;
			out[size - 1] = 0;
			free(tmp);
		}
	} else {
		wcsncpy(out, def ? def : L"", size - 1);
		out[size - 1] = 0;
	}
	free(b.data);
	return (DWORD)wcslen(out);
}

unsigned GetPrivateProfileIntW(const wchar_t *section, const wchar_t *key,
			       int def, const wchar_t *file)
{
	wchar_t buf[64];
	GetPrivateProfileStringW(section, key, L"", buf, 64, file);
	if (!buf[0])
		return (unsigned)def;
	return (unsigned)wcstol(buf, NULL, 10);
}

BOOL WritePrivateProfileStringW(const wchar_t *section, const wchar_t *key,
				const wchar_t *value, const wchar_t *file)
{
	char sec8[256], key8[256], val8[1024];
	path_to_utf8(section, sec8, sizeof(sec8));
	path_to_utf8(key, key8, sizeof(key8));
	path_to_utf8(value ? value : L"", val8, sizeof(val8));

	struct ini_buf b;
	read_file(file, &b);
	const char *text = b.data ? b.data : "";
	size_t len = strlen(text);

	char line[1400];
	snprintf(line, sizeof(line), "%s=%s\n", key8, val8);

	size_t vlen;
	const char *ls = NULL, *le = NULL, *se = NULL;
	const char *v = ini_find(text, sec8, key8, &vlen, &ls, &le, &se);

	size_t cap = len + strlen(line) + strlen(sec8) + 8;
	char *out = malloc(cap);
	if (!out) {
		free(b.data);
		return FALSE;
	}
	size_t n = 0;
	if (v) { /* replace the line */
		memcpy(out, text, (size_t)(ls - text));
		n = (size_t)(ls - text);
		memcpy(out + n, line, strlen(line));
		n += strlen(line);
		memcpy(out + n, le, len - (size_t)(le - text));
		n += len - (size_t)(le - text);
	} else if (se) { /* append to the section */
		size_t head = (size_t)(se - text);
		memcpy(out, text, head);
		n = head;
		if (n && out[n - 1] != '\n')
			out[n++] = '\n';
		memcpy(out + n, line, strlen(line));
		n += strlen(line);
		memcpy(out + n, se, len - head);
		n += len - head;
	} else { /* new section at the end */
		memcpy(out, text, len);
		n = len;
		if (n && out[n - 1] != '\n')
			out[n++] = '\n';
		n += (size_t)sprintf(out + n, "[%s]\n", sec8);
		memcpy(out + n, line, strlen(line));
		n += strlen(line);
	}

	char path[MAX_PATH], tmp_path[MAX_PATH + 8];
	path_to_utf8(file, path, sizeof(path));
	snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
	BOOL ok = FALSE;
	FILE *f = fopen(tmp_path, "wb");
	if (f) {
		ok = fwrite(out, 1, n, f) == n;
		ok = fclose(f) == 0 && ok;
		ok = ok && rename(tmp_path, path) == 0;
	}
	free(out);
	free(b.data);
	return ok;
}

#endif /* !_WIN32 */
