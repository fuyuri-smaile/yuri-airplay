#include "overlay.h"

#include <string.h>

#include <windows.h>

#include "home.h"
#include "resource.h"

#define COLOR_TEXT RGB(0xf2, 0xf4, 0xf7)
#define COLOR_BODY RGB(0xc4, 0xca, 0xd2)
#define COLOR_DIM RGB(0x80, 0x88, 0x93)
#define COLOR_ACCENT RGB(0x2d, 0xd4, 0xbf)
#define COLOR_ERROR RGB(0xf5, 0xa5, 0x24)

static HFONT make_font(const wchar_t *face, int px, int weight)
{
	return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
			   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
			   CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
			   DEFAULT_PITCH | FF_DONTCARE, face);
}

/* Measures (DT_CALCRECT) then draws text centred horizontally in
 * [margin, width - margin], starting at *y. Advances *y past the text. */
static void draw_block(HDC dc, HFONT font, COLORREF color, const wchar_t *text,
		       int width, int margin, int *y, bool measure_only)
{
	if (!text || !*text)
		return;

	UINT fmt = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
	SelectObject(dc, font);
	RECT r = {margin, *y, width - margin, *y};
	DrawTextW(dc, text, -1, &r, fmt | DT_CALCRECT);
	int h = r.bottom - r.top;
	if (!measure_only) {
		r.left = margin;
		r.right = width - margin;
		SetTextColor(dc, color);
		DrawTextW(dc, text, -1, &r, fmt);
	}
	*y += h;
}

bool overlay_render(uint32_t *pixels, int width, int height,
		    const struct overlay_content *c)
{
	if (!pixels || width <= 0 || height <= 0)
		return false;

	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = width;
	bi.bmiHeader.biHeight = -height; /* top-down */
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	HDC dc = CreateCompatibleDC(NULL);
	void *bits = NULL;
	HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (!dc || !bmp || !bits) {
		if (bmp)
			DeleteObject(bmp);
		if (dc)
			DeleteDC(dc);
		return false;
	}
	HGDIOBJ old_bmp = SelectObject(dc, bmp);

	/* same backdrop as the home page */
	home_paint_background(bits, width, height);
	SetBkMode(dc, TRANSPARENT);

	/* Scale everything from the shorter side so it reads well both in a
	 * small window and full screen. */
	int unit = (width < height * 16 / 9 ? width * 9 / 16 : height) / 36;
	if (unit < 8)
		unit = 8;
	int margin = unit * 3;

	const wchar_t *face = c->font ? c->font : L"Segoe UI";
	HFONT f_status = make_font(face, unit * 13 / 10, FW_SEMIBOLD);
	HFONT f_head = make_font(face, unit * 3, FW_SEMIBOLD);
	HFONT f_body = make_font(face, unit * 3 / 2, FW_NORMAL);
	HFONT f_note = make_font(face, unit * 6 / 5, FW_NORMAL);
	HFONT f_hint = make_font(face, unit * 11 / 10, FW_NORMAL);
	HGDIOBJ old_font = SelectObject(dc, f_body);

	/* First pass measures the centre block so it can be centred. */
	int gap = unit;
	int start_y = 0;
	int icon_px = unit * 5;
	HICON icon = (HICON)LoadImageW(GetModuleHandleW(NULL),
				       MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
				       icon_px, icon_px, LR_DEFAULTCOLOR);
	for (int pass = 0; pass < 2; pass++) {
		bool measure = pass == 0;
		int y = measure ? 0 : start_y;

		if (icon) {
			if (!measure)
				DrawIconEx(dc, (width - icon_px) / 2, y, icon,
					   icon_px, icon_px, 0, NULL, DI_NORMAL);
			y += icon_px + gap * 2;
		}

		draw_block(dc, f_status,
			   c->status_is_error ? COLOR_ERROR : COLOR_ACCENT,
			   c->status, width, margin, &y, measure);
		y += gap / 2;
		draw_block(dc, f_head, COLOR_TEXT, c->headline, width, margin,
			   &y, measure);
		y += gap * 2;
		draw_block(dc, f_body, COLOR_BODY, c->body, width, margin * 2,
			   &y, measure);
		y += gap;
		draw_block(dc, f_note, COLOR_DIM, c->note, width, margin * 2,
			   &y, measure);

		if (measure) {
			start_y = (height - y) / 2 - unit;
			if (start_y < unit)
				start_y = unit;
		}
	}

	if (c->hint && *c->hint) {
		SelectObject(dc, f_hint);
		SetTextColor(dc, COLOR_DIM);
		RECT r = {margin, height - unit * 3, width - margin, height};
		DrawTextW(dc, c->hint, -1, &r,
			  DT_CENTER | DT_SINGLELINE | DT_NOPREFIX |
				  DT_END_ELLIPSIS);
	}

	if (icon)
		DestroyIcon(icon);
	GdiFlush();
	memcpy(pixels, bits, (size_t)width * height * 4);

	SelectObject(dc, old_font);
	SelectObject(dc, old_bmp);
	DeleteObject(f_status);
	DeleteObject(f_head);
	DeleteObject(f_body);
	DeleteObject(f_note);
	DeleteObject(f_hint);
	DeleteObject(bmp);
	DeleteDC(dc);
	return true;
}
