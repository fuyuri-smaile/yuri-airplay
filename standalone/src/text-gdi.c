/* text.h on Windows: GDI text (ClearType) into a DIB section. */

#include "text.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "resource.h"

#define MAX_FONTS 12

struct font_entry {
	wchar_t face[64];
	int px, weight;
	bool grayscale;
	HFONT font;
};

struct text_target {
	uint32_t *pixels;
	int width, height;
	HDC dc;
	HBITMAP bmp;
	HGDIOBJ old_bmp;
	void *bits;
	struct font_entry fonts[MAX_FONTS];
	int nfonts;
};

struct text_target *text_begin(uint32_t *pixels, int width, int height)
{
	struct text_target *t = calloc(1, sizeof(*t));
	if (!t)
		return NULL;
	t->pixels = pixels;
	t->width = width;
	t->height = height;

	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = width;
	bi.bmiHeader.biHeight = -height; /* top-down */
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	t->dc = CreateCompatibleDC(NULL);
	t->bmp = t->dc ? CreateDIBSection(t->dc, &bi, DIB_RGB_COLORS, &t->bits,
					  NULL, 0)
		       : NULL;
	if (!t->dc || !t->bmp || !t->bits) {
		if (t->bmp)
			DeleteObject(t->bmp);
		if (t->dc)
			DeleteDC(t->dc);
		free(t);
		return NULL;
	}
	t->old_bmp = SelectObject(t->dc, t->bmp);
	memcpy(t->bits, pixels, (size_t)width * height * 4);
	SetBkMode(t->dc, TRANSPARENT);
	return t;
}

void text_end(struct text_target *t)
{
	if (!t)
		return;
	GdiFlush();
	memcpy(t->pixels, t->bits, (size_t)t->width * t->height * 4);
	SelectObject(t->dc, t->old_bmp);
	for (int i = 0; i < t->nfonts; i++)
		DeleteObject(t->fonts[i].font);
	DeleteObject(t->bmp);
	DeleteDC(t->dc);
	free(t);
}

static HFONT get_font(struct text_target *t, const struct text_style *st)
{
	const wchar_t *face = st->face ? st->face : L"Segoe UI";
	int px = (int)(st->px + 0.5f);
	for (int i = 0; i < t->nfonts; i++) {
		struct font_entry *f = &t->fonts[i];
		if (f->px == px && f->weight == st->weight &&
		    f->grayscale == st->grayscale && !wcscmp(f->face, face))
			return f->font;
	}
	HFONT font = CreateFontW(-px, 0, 0, 0, st->weight, FALSE, FALSE, FALSE,
				 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
				 CLIP_DEFAULT_PRECIS,
				 st->grayscale ? ANTIALIASED_QUALITY
					       : CLEARTYPE_QUALITY,
				 DEFAULT_PITCH | FF_DONTCARE, face);
	if (t->nfonts < MAX_FONTS) {
		struct font_entry *f = &t->fonts[t->nfonts++];
		wcsncpy(f->face, face, 63);
		f->face[63] = 0;
		f->px = px;
		f->weight = st->weight;
		f->grayscale = st->grayscale;
		f->font = font;
	}
	return font;
}

static UINT dt_flags(unsigned flags)
{
	UINT f = DT_NOPREFIX;
	if (flags & TEXT_CENTER)
		f |= DT_CENTER;
	if (flags & TEXT_RIGHT)
		f |= DT_RIGHT;
	if (flags & TEXT_WRAP) {
		f |= DT_WORDBREAK;
	} else {
		f |= DT_SINGLELINE;
		if (flags & TEXT_VCENTER)
			f |= DT_VCENTER;
		if (flags & TEXT_ELLIPSIS)
			f |= DT_END_ELLIPSIS;
	}
	return f;
}

void text_draw(struct text_target *t, const struct text_style *st,
	       uint32_t rgb, const wchar_t *s, int x, int y, int w, int h,
	       unsigned flags)
{
	if (!t || !s || !*s)
		return;
	RECT r = {x, y, x + w, y + h};
	SelectObject(t->dc, get_font(t, st));
	SetTextColor(t->dc, RGB((rgb >> 16) & 0xff, (rgb >> 8) & 0xff,
				rgb & 0xff));
	DrawTextW(t->dc, s, -1, &r, dt_flags(flags));
}

int text_height(struct text_target *t, const struct text_style *st,
		const wchar_t *s, int w, unsigned flags)
{
	if (!t || !s || !*s)
		return 0;
	RECT r = {0, 0, w, 0};
	SelectObject(t->dc, get_font(t, st));
	DrawTextW(t->dc, s, -1, &r, dt_flags(flags) | DT_CALCRECT);
	return r.bottom - r.top;
}

int text_width(struct text_target *t, const struct text_style *st,
	       const wchar_t *s)
{
	if (!t || !s || !*s)
		return 0;
	RECT r = {0, 0, 0, 0};
	SelectObject(t->dc, get_font(t, st));
	DrawTextW(t->dc, s, -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
	return r.right - r.left;
}

void text_draw_icon(struct text_target *t, int x, int y, int size)
{
	if (!t || size <= 0)
		return;
	HICON icon = (HICON)LoadImageW(GetModuleHandleW(NULL),
				       MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
				       size, size, LR_DEFAULTCOLOR);
	if (icon) {
		DrawIconEx(t->dc, x, y, icon, size, size, 0, NULL, DI_NORMAL);
		DestroyIcon(icon);
	}
}
