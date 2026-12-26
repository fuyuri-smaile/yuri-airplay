/* text.h on Linux: SDL_ttf (HarfBuzz shaping) with fonts from fontconfig.
 *
 * SDL_ttf has no font fallback, so a string is split into runs: Thai
 * characters use a Thai font (e.g. Noto Sans Thai), everything else a
 * Latin UI font (e.g. Noto Sans / Ubuntu / DejaVu Sans). */

#include "text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <fontconfig/fontconfig.h>

#include "log.h"
#include "platform.h"

enum script { SCRIPT_LATIN, SCRIPT_THAI, SCRIPT_COUNT };

#define MAX_FONTS 32
#define MAX_LINES 32

struct font_entry {
	int script, px;
	bool bold;
	TTF_Font *font;
};

static struct font_entry fonts[MAX_FONTS];
static int nfonts;
static bool ttf_ready;
static char font_path[SCRIPT_COUNT][2][PATH_MAX]; /* [script][bold] */
static int font_index[SCRIPT_COUNT][2];
static SDL_Surface *icon_src; /* ARGB8888 */
static bool icon_tried;

struct text_target {
	uint32_t *px;
	int w, h;
};

/* ---------- fonts ---------- */

static bool fc_find(const char *pattern, char *path, size_t len, int *index)
{
	FcPattern *pat = FcNameParse((const FcChar8 *)pattern);
	if (!pat)
		return false;
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);
	FcResult res;
	FcPattern *match = FcFontMatch(NULL, pat, &res);
	bool ok = false;
	if (match) {
		FcChar8 *file = NULL;
		int idx = 0;
		if (FcPatternGetString(match, FC_FILE, 0, &file) ==
		    FcResultMatch) {
			FcPatternGetInteger(match, FC_INDEX, 0, &idx);
			snprintf(path, len, "%s", (const char *)file);
			*index = idx;
			ok = true;
		}
		FcPatternDestroy(match);
	}
	FcPatternDestroy(pat);
	return ok;
}

static bool init_fonts(void)
{
	if (ttf_ready)
		return true;
	if (!TTF_WasInit() && TTF_Init() != 0) {
		blog(LOG_ERROR, "[text] TTF_Init: %s", TTF_GetError());
		return false;
	}
	FcInit();
	/* fontconfig picks the closest installed family */
	static const char *const patterns[SCRIPT_COUNT][2] = {
		{"Noto Sans,Ubuntu,Cantarell,DejaVu Sans,sans-serif:weight=regular",
		 "Noto Sans,Ubuntu,Cantarell,DejaVu Sans,sans-serif:weight=bold"},
		{"Noto Sans Thai,Noto Sans Thai UI,Loma,Garuda,sans-serif:lang=th:weight=regular",
		 "Noto Sans Thai,Noto Sans Thai UI,Loma,Garuda,sans-serif:lang=th:weight=bold"},
	};
	for (int s = 0; s < SCRIPT_COUNT; s++)
		for (int b = 0; b < 2; b++) {
			if (!fc_find(patterns[s][b], font_path[s][b],
				     sizeof(font_path[s][b]),
				     &font_index[s][b]))
				font_path[s][b][0] = 0;
			blog(LOG_INFO, "[text] %s%s: %s",
			     s == SCRIPT_THAI ? "thai" : "latin",
			     b ? " bold" : "", font_path[s][b]);
		}
	ttf_ready = font_path[SCRIPT_LATIN][0][0] != 0;
	return ttf_ready;
}

static TTF_Font *get_font(int script, const struct text_style *st)
{
	if (!init_fonts())
		return NULL;
	bool bold = st->weight >= TEXT_SEMIBOLD;
	int px = (int)(st->px + 0.5f);
	if (px < 4)
		px = 4;
	for (int i = 0; i < nfonts; i++)
		if (fonts[i].script == script && fonts[i].px == px &&
		    fonts[i].bold == bold)
			return fonts[i].font;

	const char *path = font_path[script][bold];
	int index = font_index[script][bold];
	if (!*path) {
		path = font_path[script][0];
		index = font_index[script][0];
	}
	if (!*path) {
		path = font_path[SCRIPT_LATIN][bold];
		index = font_index[SCRIPT_LATIN][bold];
	}
	TTF_Font *font = TTF_OpenFontIndex(path, px, index);
	if (!font)
		return NULL;
#if SDL_TTF_VERSION_ATLEAST(2, 20, 0)
	TTF_SetFontScriptName(font, script == SCRIPT_THAI ? "Thai" : "Latn");
#endif
	if (nfonts == MAX_FONTS) { /* simple: drop the oldest */
		TTF_CloseFont(fonts[0].font);
		memmove(fonts, fonts + 1, sizeof(fonts[0]) * (MAX_FONTS - 1));
		nfonts--;
	}
	fonts[nfonts++] = (struct font_entry){script, px, bold, font};
	return font;
}

/* ---------- runs ---------- */

static bool is_thai(wchar_t c)
{
	return c >= 0x0e00 && c <= 0x0e7f;
}

/* Thai vowel/tone marks that must stay with the previous character */
static bool is_thai_mark(wchar_t c)
{
	return c == 0x0e31 || (c >= 0x0e34 && c <= 0x0e3a) ||
	       (c >= 0x0e47 && c <= 0x0e4e);
}

/* Script of s[i]; spaces and punctuation follow the previous run. */
static int script_at(const wchar_t *s, int i, int prev)
{
	wchar_t c = s[i];
	if (is_thai(c))
		return SCRIPT_THAI;
	if (c == L' ' || c == L' ')
		return prev;
	return SCRIPT_LATIN;
}

static void run_utf8(const wchar_t *s, int n, char *out, int size)
{
	int len = WideCharToMultiByte(CP_UTF8, 0, s, n, out, size - 1, NULL,
				      NULL);
	out[len > 0 ? len : 0] = 0;
}

/* Width in pixels of s[0..n) as one line. */
static int measure(const struct text_style *st, const wchar_t *s, int n)
{
	int total = 0;
	for (int i = 0; i < n;) {
		int script = script_at(s, i, SCRIPT_LATIN);
		int j = i + 1;
		while (j < n && script_at(s, j, script) == script)
			j++;
		TTF_Font *font = get_font(script, st);
		char buf[1024];
		run_utf8(s + i, j - i, buf, sizeof(buf));
		int w = 0, h = 0;
		if (font && *buf && TTF_SizeUTF8(font, buf, &w, &h) == 0)
			total += w;
		i = j;
	}
	return total;
}

static int line_height(const struct text_style *st)
{
	int h = 0;
	for (int s = 0; s < SCRIPT_COUNT; s++) {
		TTF_Font *f = get_font(s, st);
		if (f && TTF_FontLineSkip(f) > h)
			h = TTF_FontLineSkip(f);
	}
	return h ? h : (int)(st->px * 1.3f);
}

/* Blends a white-on-alpha glyph surface tinted rgb at (x, y), clipped. */
static void blend(struct text_target *t, SDL_Surface *src, int x, int y,
		  uint32_t rgb, int clip_x0, int clip_x1)
{
	if (!src)
		return;
	SDL_Surface *s = src;
	if (src->format->format != SDL_PIXELFORMAT_ARGB8888)
		s = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ARGB8888, 0);
	if (!s)
		return;
	float cr = (float)((rgb >> 16) & 0xff), cg = (float)((rgb >> 8) & 0xff),
	      cb = (float)(rgb & 0xff);
	if (clip_x0 < 0)
		clip_x0 = 0;
	if (clip_x1 > t->w)
		clip_x1 = t->w;
	SDL_LockSurface(s);
	for (int sy = 0; sy < s->h; sy++) {
		int dy = y + sy;
		if (dy < 0 || dy >= t->h)
			continue;
		const uint32_t *row =
			(const uint32_t *)((const uint8_t *)s->pixels +
					   (size_t)sy * s->pitch);
		uint32_t *drow = t->px + (size_t)dy * t->w;
		for (int sx = 0; sx < s->w; sx++) {
			int dx = x + sx;
			if (dx < clip_x0 || dx >= clip_x1)
				continue;
			float a = (float)(row[sx] >> 24) / 255.0f;
			if (a <= 0)
				continue;
			uint32_t d = drow[dx];
			float dr = (float)((d >> 16) & 0xff);
			float dg = (float)((d >> 8) & 0xff);
			float db = (float)(d & 0xff);
			drow[dx] = (d & 0xff000000u) |
				   ((uint32_t)(dr + (cr - dr) * a + 0.5f) << 16) |
				   ((uint32_t)(dg + (cg - dg) * a + 0.5f) << 8) |
				   (uint32_t)(db + (cb - db) * a + 0.5f);
		}
	}
	SDL_UnlockSurface(s);
	if (s != src)
		SDL_FreeSurface(s);
}

/* Draws s[0..n) as one line with its left edge at x; baseline-aligned
 * runs share the line box top y. */
static void draw_line(struct text_target *t, const struct text_style *st,
		      uint32_t rgb, const wchar_t *s, int n, int x, int y,
		      int line_h, int clip_x0, int clip_x1)
{
	SDL_Color white = {255, 255, 255, 255};
	int max_ascent = 0;
	for (int k = 0; k < SCRIPT_COUNT; k++) {
		TTF_Font *f = get_font(k, st);
		if (f && TTF_FontAscent(f) > max_ascent)
			max_ascent = TTF_FontAscent(f);
	}
	(void)line_h;
	for (int i = 0; i < n;) {
		int script = script_at(s, i, SCRIPT_LATIN);
		int j = i + 1;
		while (j < n && script_at(s, j, script) == script)
			j++;
		TTF_Font *font = get_font(script, st);
		char buf[1024];
		run_utf8(s + i, j - i, buf, sizeof(buf));
		if (font && *buf) {
			SDL_Surface *g = TTF_RenderUTF8_Blended(font, buf, white);
			if (g) {
				int top = y + max_ascent - TTF_FontAscent(font);
				blend(t, g, x, top, rgb, clip_x0, clip_x1);
				x += g->w;
				SDL_FreeSurface(g);
			}
		}
		i = j;
	}
}

/* Splits s into lines that fit width w. starts/lens get each line. */
static int wrap(const struct text_style *st, const wchar_t *s, int w,
		int *starts, int *lens)
{
	int n = (int)wcslen(s);
	int lines = 0;
	int i = 0;
	while (i < n && lines < MAX_LINES) {
		/* skip leading spaces of a wrapped line */
		while (i < n && s[i] == L' ')
			i++;
		int line_end = i, best = -1;
		for (int j = i; j <= n; j++) {
			bool at_break = j == n || s[j] == L' ' || s[j] == L'\n';
			if (!at_break)
				continue;
			if (measure(st, s + i, j - i) <= w || best < 0) {
				best = j;
				if (j == n || s[j] == L'\n')
					break;
			} else {
				break;
			}
		}
		line_end = best < 0 ? n : best;
		/* a single word wider than the line: break it by characters */
		if (measure(st, s + i, line_end - i) > w) {
			int k = i + 1;
			while (k < line_end && measure(st, s + i, k + 1 - i) <= w)
				k++;
			while (k < line_end && k > i + 1 && is_thai_mark(s[k]))
				k--;
			line_end = k;
		}
		starts[lines] = i;
		lens[lines] = line_end - i;
		lines++;
		i = line_end;
		if (i < n && s[i] == L'\n')
			i++;
	}
	return lines;
}

/* ---------- text.h ---------- */

struct text_target *text_begin(uint32_t *pixels, int width, int height)
{
	struct text_target *t = calloc(1, sizeof(*t));
	if (!t)
		return NULL;
	t->px = pixels;
	t->w = width;
	t->h = height;
	init_fonts();
	return t;
}

void text_end(struct text_target *t)
{
	free(t);
}

void text_draw(struct text_target *t, const struct text_style *st,
	       uint32_t rgb, const wchar_t *s, int x, int y, int w, int h,
	       unsigned flags)
{
	if (!t || !s || !*s || !init_fonts())
		return;
	int lh = line_height(st);

	if (flags & TEXT_WRAP) {
		int starts[MAX_LINES], lens[MAX_LINES];
		int lines = wrap(st, s, w, starts, lens);
		for (int i = 0; i < lines; i++) {
			int ly = y + i * lh;
			if (ly >= y + h && h > 0)
				break;
			int lw = measure(st, s + starts[i], lens[i]);
			int lx = flags & TEXT_CENTER  ? x + (w - lw) / 2
				 : flags & TEXT_RIGHT ? x + w - lw
						      : x;
			draw_line(t, st, rgb, s + starts[i], lens[i], lx, ly, lh,
				  x, x + w);
		}
		return;
	}

	/* one line: stop at the first newline */
	int n = 0;
	while (s[n] && s[n] != L'\n')
		n++;
	wchar_t buf[512];
	if (n > 500)
		n = 500;
	int len = n;
	wmemcpy(buf, s, (size_t)n);
	buf[n] = 0;
	int lw = measure(st, buf, len);
	if ((flags & TEXT_ELLIPSIS) && lw > w) {
		while (len > 0) {
			len--;
			while (len > 0 && is_thai_mark(buf[len]))
				len--;
			buf[len] = L'…';
			if (measure(st, buf, len + 1) <= w)
				break;
		}
		len++;
		buf[len] = 0;
		lw = measure(st, buf, len);
	}
	int lx = flags & TEXT_CENTER  ? x + (w - lw) / 2
		 : flags & TEXT_RIGHT ? x + w - lw
				      : x;
	int ly = flags & TEXT_VCENTER ? y + (h - lh) / 2 : y;
	draw_line(t, st, rgb, buf, len, lx, ly, lh, x, x + w);
}

int text_height(struct text_target *t, const struct text_style *st,
		const wchar_t *s, int w, unsigned flags)
{
	if (!t || !s || !*s || !init_fonts())
		return 0;
	if (!(flags & TEXT_WRAP))
		return line_height(st);
	int starts[MAX_LINES], lens[MAX_LINES];
	return wrap(st, s, w, starts, lens) * line_height(st);
}

int text_width(struct text_target *t, const struct text_style *st,
	       const wchar_t *s)
{
	if (!t || !s || !*s || !init_fonts())
		return 0;
	return measure(st, s, (int)wcslen(s));
}

/* ---------- icon ---------- */

/* logo.png next to the program, or in ../share/yuri-airplay/ */
static void load_icon(void)
{
	if (icon_tried)
		return;
	icon_tried = true;
	char exe[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
	if (n <= 0)
		return;
	exe[n] = 0;
	char *slash = strrchr(exe, '/');
	if (slash)
		*slash = 0;
	const char *const rel[] = {"/logo.png",
				   "/../share/yuri-airplay/logo.png",
				   "/../assets/logo-256.png"};
	for (size_t i = 0; i < sizeof(rel) / sizeof(rel[0]) && !icon_src;
	     i++) {
		char path[PATH_MAX + 64];
		snprintf(path, sizeof(path), "%s%s", exe, rel[i]);
		SDL_Surface *s = IMG_Load(path);
		if (s) {
			icon_src = SDL_ConvertSurfaceFormat(
				s, SDL_PIXELFORMAT_ARGB8888, 0);
			SDL_FreeSurface(s);
		}
	}
	if (!icon_src)
		icon_src = SDL_ConvertSurfaceFormat(
			IMG_Load("/usr/share/yuri-airplay/logo.png"),
			SDL_PIXELFORMAT_ARGB8888, 0);
	if (!icon_src)
		blog(LOG_WARNING, "[text] logo.png not found");
}

void *text_icon_surface(void)
{
	load_icon();
	return icon_src;
}

void text_draw_icon(struct text_target *t, int x, int y, int size)
{
	load_icon();
	if (!t || !icon_src || size <= 0)
		return;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(
		0, size, size, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!s)
		return;
	SDL_SoftStretchLinear(icon_src, NULL, s, NULL);
	SDL_LockSurface(s);
	for (int sy = 0; sy < size; sy++) {
		int dy = y + sy;
		if (dy < 0 || dy >= t->h)
			continue;
		const uint32_t *row = (const uint32_t *)((const uint8_t *)s->pixels +
							 (size_t)sy * s->pitch);
		for (int sx = 0; sx < size; sx++) {
			int dx = x + sx;
			if (dx < 0 || dx >= t->w)
				continue;
			uint32_t p = row[sx];
			float a = (float)(p >> 24) / 255.0f;
			if (a <= 0)
				continue;
			uint32_t *d = &t->px[(size_t)dy * t->w + dx];
			uint32_t out = *d & 0xff000000u;
			for (int sh = 0; sh <= 16; sh += 8) {
				float dc = (float)((*d >> sh) & 0xff);
				float sc = (float)((p >> sh) & 0xff);
				out |= (uint32_t)(dc + (sc - dc) * a + 0.5f) << sh;
			}
			*d = out;
		}
	}
	SDL_UnlockSurface(s);
	SDL_FreeSurface(s);
}
