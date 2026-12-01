#include "overlay.h"

#include "home.h"
#include "text.h"

#define COLOR_TEXT 0xf2f4f7
#define COLOR_BODY 0xc4cad2
#define COLOR_DIM 0x808893
#define COLOR_ACCENT 0x2dd4bf
#define COLOR_ERROR 0xf5a524

/* Measures, then (unless measure_only) draws text centred horizontally
 * in [margin, width - margin], starting at *y. Advances *y past it. */
static void draw_block(struct text_target *t, const struct text_style *font,
		       uint32_t color, const wchar_t *text, int width,
		       int margin, int *y, bool measure_only)
{
	if (!text || !*text)
		return;
	int w = width - 2 * margin;
	int h = text_height(t, font, text, w, TEXT_WRAP | TEXT_CENTER);
	if (!measure_only)
		text_draw(t, font, color, text, margin, *y, w, h,
			  TEXT_WRAP | TEXT_CENTER);
	*y += h;
}

bool overlay_render(uint32_t *pixels, int width, int height,
		    const struct overlay_content *c)
{
	if (!pixels || width <= 0 || height <= 0)
		return false;

	/* same backdrop as the home page */
	home_paint_background(pixels, width, height);

	struct text_target *t = text_begin(pixels, width, height);
	if (!t)
		return false;

	/* Scale everything from the shorter side so it reads well both in a
	 * small window and full screen. */
	int unit = (width < height * 16 / 9 ? width * 9 / 16 : height) / 36;
	if (unit < 8)
		unit = 8;
	int margin = unit * 3;

	const wchar_t *face = c->font ? c->font : L"Segoe UI";
	struct text_style f_status = {face, unit * 13 / 10.0f, TEXT_SEMIBOLD, true};
	struct text_style f_head = {face, unit * 3.0f, TEXT_SEMIBOLD, true};
	struct text_style f_body = {face, unit * 3 / 2.0f, TEXT_NORMAL, true};
	struct text_style f_note = {face, unit * 6 / 5.0f, TEXT_NORMAL, true};
	struct text_style f_hint = {face, unit * 11 / 10.0f, TEXT_NORMAL, true};

	/* First pass measures the centre block so it can be centred. */
	int gap = unit;
	int start_y = 0;
	int icon_px = unit * 5;
	for (int pass = 0; pass < 2; pass++) {
		bool measure = pass == 0;
		int y = measure ? 0 : start_y;

		if (!measure)
			text_draw_icon(t, (width - icon_px) / 2, y, icon_px);
		y += icon_px + gap * 2;

		draw_block(t, &f_status,
			   c->status_is_error ? COLOR_ERROR : COLOR_ACCENT,
			   c->status, width, margin, &y, measure);
		y += gap / 2;
		draw_block(t, &f_head, COLOR_TEXT, c->headline, width, margin,
			   &y, measure);
		y += gap * 2;
		draw_block(t, &f_body, COLOR_BODY, c->body, width, margin * 2,
			   &y, measure);
		y += gap;
		draw_block(t, &f_note, COLOR_DIM, c->note, width, margin * 2,
			   &y, measure);

		if (measure) {
			start_y = (height - y) / 2 - unit;
			if (start_y < unit)
				start_y = unit;
		}
	}

	if (c->hint && *c->hint)
		text_draw(t, &f_hint, COLOR_DIM, c->hint, margin,
			  height - unit * 3, width - 2 * margin, unit * 3,
			  TEXT_CENTER | TEXT_ELLIPSIS);

	text_end(t);
	return true;
}
