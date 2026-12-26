#include "popup.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "text.h"

#define BG 0x1a2028
#define BORDER 0x313b47
#define HOVER 0x22404a
#define TEXT_MAIN 0xf1f4f8
#define TEXT_DIM 0x8f99a6
#define ACCENT 0x2dd4bf

#define ROW_H 32.0f
#define SEP_H 11.0f
#define PAD 6.0f
#define GUTTER 32.0f
#define FONT_PX 14.5f

static const struct text_style font = {NULL, FONT_PX, TEXT_NORMAL, true};

static struct text_style scaled_font(const struct popup *p)
{
	struct text_style f = font;
	f.px = FONT_PX * p->scale;
	return f;
}

static int back_target(const struct popup *p)
{
	return p->level;
}

/* Which items are visible at the current level, and the box size. */
static void layout(struct popup *p)
{
	float s = p->scale;
	p->nrows = 0;
	if (p->level >= 0)
		p->rows[p->nrows++] = -2;
	for (int i = 0; i < p->menu.n; i++)
		if (p->menu.items[i].parent == p->level)
			p->rows[p->nrows++] = i;

	uint32_t one = 0;
	struct text_target *t = text_begin(&one, 1, 1);
	struct text_style f = scaled_font(p);
	int label_w = (int)(160 * s);
	int y = (int)(PAD * s);
	for (int r = 0; r < p->nrows; r++) {
		p->row_y[r] = y;
		int idx = p->rows[r];
		const wchar_t *label = idx == -2 ? p->menu.items[back_target(p)].label
						 : p->menu.items[idx].label;
		if (idx >= 0 && p->menu.items[idx].separator) {
			y += (int)(SEP_H * s);
			continue;
		}
		int w = text_width(t, &f, label);
		if (w > label_w)
			label_w = w;
		y += (int)(ROW_H * s);
	}
	p->row_y[p->nrows] = y;
	text_end(t);

	p->w = label_w + (int)(2 * GUTTER * s);
	p->h = y + (int)(PAD * s);
	if (p->w > p->out_w - 8)
		p->w = p->out_w - 8;

	p->x = p->ax;
	p->y = p->ay;
	if (p->x + p->w > p->out_w - 4)
		p->x = p->out_w - 4 - p->w;
	if (p->y + p->h > p->out_h - 4)
		p->y = p->out_h - 4 - p->h;
	if (p->x < 4)
		p->x = 4;
	if (p->y < 4)
		p->y = 4;
	p->dirty = true;
}

void popup_show(struct popup *p, const struct menu *m, int x, int y,
		int out_w, int out_h, float scale)
{
	p->menu = *m;
	p->open = true;
	p->level = -1;
	p->ax = x;
	p->ay = y;
	p->out_w = out_w;
	p->out_h = out_h;
	p->scale = scale > 0.5f ? scale : 1.0f;
	p->hover = -1;
	layout(p);
}

void popup_close(struct popup *p)
{
	p->open = false;
	p->hover = -1;
}

void popup_destroy(struct popup *p)
{
	if (p->tex)
		SDL_DestroyTexture(p->tex);
	p->tex = NULL;
	p->open = false;
}

static int row_at(const struct popup *p, int x, int y)
{
	if (x < p->x || x >= p->x + p->w || y < p->y || y >= p->y + p->h)
		return -1;
	int ly = y - p->y;
	for (int r = 0; r < p->nrows; r++)
		if (ly >= p->row_y[r] && ly < p->row_y[r + 1]) {
			int idx = p->rows[r];
			if (idx >= 0 && p->menu.items[idx].separator)
				return -1;
			return r;
		}
	return -1;
}

/* Activates row r: enters/leaves submenus, returns a command id. */
static int activate(struct popup *p, int r)
{
	if (r < 0 || r >= p->nrows)
		return 0;
	int idx = p->rows[r];
	if (idx == -2) {
		p->level = -1;
		p->hover = -1;
		layout(p);
		return 0;
	}
	const struct menu_item *it = &p->menu.items[idx];
	if (it->separator)
		return 0;
	if (it->submenu) {
		p->level = idx;
		p->hover = 0;
		layout(p);
		return 0;
	}
	popup_close(p);
	return it->id;
}

int popup_mouse(struct popup *p, Uint32 type, int x, int y)
{
	if (!p->open)
		return 0;
	int r = row_at(p, x, y);
	switch (type) {
	case SDL_MOUSEMOTION:
		if (r != p->hover) {
			p->hover = r;
			p->dirty = true;
		}
		return 0;
	case SDL_MOUSEBUTTONDOWN:
		if (x < p->x || x >= p->x + p->w || y < p->y || y >= p->y + p->h)
			popup_close(p);
		return 0;
	case SDL_MOUSEBUTTONUP:
		return activate(p, r);
	}
	return 0;
}

static bool selectable(const struct popup *p, int r)
{
	int idx = p->rows[r];
	return idx == -2 || !p->menu.items[idx].separator;
}

int popup_key(struct popup *p, SDL_Keycode key)
{
	if (!p->open)
		return 0;
	switch (key) {
	case SDLK_ESCAPE:
		if (p->level >= 0) {
			p->level = -1;
			p->hover = -1;
			layout(p);
		} else {
			popup_close(p);
		}
		return 0;
	case SDLK_LEFT:
		if (p->level >= 0)
			return activate(p, 0);
		return 0;
	case SDLK_UP:
	case SDLK_DOWN: {
		int step = key == SDLK_UP ? -1 : 1;
		int r = p->hover;
		for (int k = 0; k < p->nrows; k++) {
			r = r < 0 ? (step > 0 ? 0 : p->nrows - 1)
				  : (r + step + p->nrows) % p->nrows;
			if (selectable(p, r))
				break;
		}
		p->hover = r;
		p->dirty = true;
		return 0;
	}
	case SDLK_RIGHT:
	case SDLK_RETURN:
	case SDLK_KP_ENTER:
	case SDLK_SPACE:
		return activate(p, p->hover);
	}
	return 0;
}

/* ---------- drawing (ARGB with real alpha for the round corners) ---------- */

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

static float sd_rrect(float px, float py, float cx, float cy, float hx,
		      float hy, float r)
{
	float qx = fabsf(px - cx) - hx + r;
	float qy = fabsf(py - cy) - hy + r;
	float ox = qx > 0 ? qx : 0;
	float oy = qy > 0 ? qy : 0;
	float in = qx > qy ? qx : qy;
	return sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - r;
}

static void put(uint32_t *px, uint32_t rgb, float a)
{
	float sa = (float)(*px >> 24) / 255.0f;
	float out_a = a + sa * (1 - a);
	if (out_a <= 0)
		return;
	uint32_t res = (uint32_t)(out_a * 255 + 0.5f) << 24;
	for (int sh = 0; sh <= 16; sh += 8) {
		float d = (float)((*px >> sh) & 0xff);
		float c = (float)((rgb >> sh) & 0xff);
		float v = (c * a + d * sa * (1 - a)) / out_a;
		res |= (uint32_t)(v + 0.5f) << sh;
	}
	*px = res;
}

static void rrect(uint32_t *buf, int bw, int bh, float x, float y, float w,
		  float h, float r, uint32_t rgb, float alpha, float stroke)
{
	float cx = x + w / 2, cy = y + h / 2;
	for (int iy = 0; iy < bh; iy++)
		for (int ix = 0; ix < bw; ix++) {
			float d = sd_rrect(ix + 0.5f, iy + 0.5f, cx, cy, w / 2,
					   h / 2, r);
			float cov = clampf(0.5f - d, 0, 1);
			if (stroke > 0)
				cov -= clampf(0.5f - (d + stroke), 0, 1);
			if (cov > 0)
				put(&buf[iy * bw + ix], rgb, cov * alpha);
		}
}

static void segment(uint32_t *buf, int bw, int bh, float ax, float ay,
		    float bx, float by, float width, uint32_t rgb)
{
	float rad = width / 2, dx = bx - ax, dy = by - ay;
	float len2 = dx * dx + dy * dy;
	int x0 = (int)fminf(ax, bx) - (int)rad - 2, x1 = (int)fmaxf(ax, bx) + (int)rad + 2;
	int y0 = (int)fminf(ay, by) - (int)rad - 2, y1 = (int)fmaxf(ay, by) + (int)rad + 2;
	for (int iy = y0 < 0 ? 0 : y0; iy < (y1 > bh ? bh : y1); iy++)
		for (int ix = x0 < 0 ? 0 : x0; ix < (x1 > bw ? bw : x1); ix++) {
			float px = ix + 0.5f - ax, py = iy + 0.5f - ay;
			float t = len2 > 0 ? clampf((px * dx + py * dy) / len2, 0, 1)
					   : 0;
			float ex = px - dx * t, ey = py - dy * t;
			float cov = clampf(0.5f - (sqrtf(ex * ex + ey * ey) - rad),
					   0, 1);
			if (cov > 0)
				put(&buf[iy * bw + ix], rgb, cov);
		}
}

static void paint(struct popup *p, uint32_t *buf)
{
	float s = p->scale;
	int w = p->w, h = p->h;
	memset(buf, 0, (size_t)w * h * 4);
	rrect(buf, w, h, 0.5f, 0.5f, w - 1.0f, h - 1.0f, 10 * s, BG, 0.98f, 0);
	rrect(buf, w, h, 0.5f, 0.5f, w - 1.0f, h - 1.0f, 10 * s, BORDER, 1,
	      fmaxf(1, s));

	if (p->hover >= 0 && p->hover < p->nrows)
		rrect(buf, w, h, PAD * s, (float)p->row_y[p->hover],
		      w - 2 * PAD * s,
		      (float)(p->row_y[p->hover + 1] - p->row_y[p->hover]),
		      6 * s, HOVER, 1, 0);

	for (int r = 0; r < p->nrows; r++) {
		int idx = p->rows[r];
		float ry = (float)p->row_y[r];
		float rh = (float)(p->row_y[r + 1] - p->row_y[r]);
		if (idx >= 0 && p->menu.items[idx].separator) {
			rrect(buf, w, h, 14 * s, ry + rh / 2, w - 28 * s,
			      fmaxf(1, s), 0, BORDER, 1, 0);
			continue;
		}
		if (idx >= 0 && p->menu.items[idx].checked) {
			float cx = 16 * s, cy = ry + rh / 2, k = 10 * s;
			segment(buf, w, h, cx - k * 0.42f, cy + k * 0.02f,
				cx - k * 0.12f, cy + k * 0.32f, 2 * s, ACCENT);
			segment(buf, w, h, cx - k * 0.12f, cy + k * 0.32f,
				cx + k * 0.45f, cy - k * 0.3f, 2 * s, ACCENT);
		}
		if (idx == -2 || (idx >= 0 && p->menu.items[idx].submenu)) {
			/* arrow: back (left) or into the submenu (right) */
			float ax = idx == -2 ? 18 * s : w - 18 * s;
			float dir = idx == -2 ? 1.0f : -1.0f;
			float cy = ry + rh / 2, k = 4 * s;
			segment(buf, w, h, ax + dir * k, cy - k, ax, cy, 1.6f * s,
				TEXT_DIM);
			segment(buf, w, h, ax, cy, ax + dir * k, cy + k, 1.6f * s,
				TEXT_DIM);
		}
	}

	struct text_target *t = text_begin(buf, w, h);
	struct text_style f = scaled_font(p);
	for (int r = 0; r < p->nrows; r++) {
		int idx = p->rows[r];
		if (idx >= 0 && p->menu.items[idx].separator)
			continue;
		const wchar_t *label = idx == -2 ? p->menu.items[back_target(p)].label
						 : p->menu.items[idx].label;
		int ry = p->row_y[r];
		text_draw(t, &f, idx == -2 ? TEXT_DIM : TEXT_MAIN, label,
			  (int)(GUTTER * s), ry, w - (int)(2 * GUTTER * s),
			  p->row_y[r + 1] - ry, TEXT_VCENTER | TEXT_ELLIPSIS);
	}
	text_end(t);
}

void popup_render(struct popup *p, SDL_Renderer *r)
{
	if (!p->open || p->w <= 0 || p->h <= 0)
		return;
	if (!p->tex || p->tex_w != p->w || p->tex_h != p->h) {
		if (p->tex)
			SDL_DestroyTexture(p->tex);
		p->tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888,
					   SDL_TEXTUREACCESS_STATIC, p->w, p->h);
		if (!p->tex)
			return;
		SDL_SetTextureBlendMode(p->tex, SDL_BLENDMODE_BLEND);
		p->tex_w = p->w;
		p->tex_h = p->h;
		p->dirty = true;
	}
	if (p->dirty) {
		uint32_t *buf = malloc((size_t)p->w * p->h * 4);
		if (!buf)
			return;
		paint(p, buf);
		SDL_UpdateTexture(p->tex, NULL, buf, p->w * 4);
		free(buf);
		p->dirty = false;
	}
	SDL_Rect dst = {p->x, p->y, p->w, p->h};
	SDL_RenderCopy(r, p->tex, NULL, &dst);
}
