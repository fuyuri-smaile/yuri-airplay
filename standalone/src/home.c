#include "home.h"

#include <math.h>
#include <string.h>

#include <windows.h>

#include "resource.h"

/* ---------- colours ---------- */

struct col {
	float r, g, b, a; /* r, g, b in 0..255, a in 0..1 */
};

#define C(hex, alpha)                                                   \
	((struct col){(float)(((hex) >> 16) & 0xff),                     \
		      (float)(((hex) >> 8) & 0xff), (float)((hex)&0xff), \
		      (alpha)})
#define GDI(hex) RGB(((hex) >> 16) & 0xff, ((hex) >> 8) & 0xff, (hex)&0xff)

#define ACCENT_1 0x2dd4bf /* teal, as in the logo */
#define ACCENT_2 0x2563eb /* blue */
#define TEXT_1 0xf1f4f8
#define TEXT_2 0xa7b0bc
#define TEXT_3 0x6f7986
#define TEXT_ON_ACCENT 0xffffff
#define LINE 0x232a34

/* ---------- software painting with anti-aliased edges ---------- */

struct canvas {
	uint32_t *px; /* BGRX */
	int w, h;
};

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

static struct col mix(struct col a, struct col b, float t)
{
	struct col c = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
			a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
	return c;
}

static void plot(struct canvas *cv, int x, int y, struct col c, float cov)
{
	float a = c.a * cov;
	if (a <= 0.0f)
		return;
	uint32_t *p = &cv->px[(size_t)y * cv->w + x];
	float dr = (float)((*p >> 16) & 0xff);
	float dg = (float)((*p >> 8) & 0xff);
	float db = (float)(*p & 0xff);
	uint32_t r = (uint32_t)(dr + (c.r - dr) * a + 0.5f);
	uint32_t g = (uint32_t)(dg + (c.g - dg) * a + 0.5f);
	uint32_t b = (uint32_t)(db + (c.b - db) * a + 0.5f);
	*p = (r << 16) | (g << 8) | b;
}

/* Signed distance to a rounded box (negative inside). */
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

enum fill_kind { FILL_SOLID, FILL_H, FILL_DIAG };

/* Fills (stroke == 0) or outlines (stroke = inner line width) a rounded
 * rectangle. c1 -> c2 is the gradient for FILL_H / FILL_DIAG. */
static void rrect(struct canvas *cv, float x, float y, float w, float h,
		  float r, struct col c1, struct col c2, enum fill_kind kind,
		  float stroke)
{
	if (r > w / 2)
		r = w / 2;
	if (r > h / 2)
		r = h / 2;
	int x0 = (int)floorf(x) - 1, y0 = (int)floorf(y) - 1;
	int x1 = (int)ceilf(x + w) + 1, y1 = (int)ceilf(y + h) + 1;
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > cv->w)
		x1 = cv->w;
	if (y1 > cv->h)
		y1 = cv->h;
	float cx = x + w / 2, cy = y + h / 2;

	for (int iy = y0; iy < y1; iy++) {
		float py = iy + 0.5f;
		for (int ix = x0; ix < x1; ix++) {
			float px = ix + 0.5f;
			float d = sd_rrect(px, py, cx, cy, w / 2, h / 2, r);
			float cov = clampf(0.5f - d, 0, 1);
			if (stroke > 0)
				cov -= clampf(0.5f - (d + stroke), 0, 1);
			if (cov <= 0)
				continue;
			struct col c = c1;
			if (kind == FILL_H)
				c = mix(c1, c2, clampf((px - x) / w, 0, 1));
			else if (kind == FILL_DIAG)
				c = mix(c1, c2,
					clampf(((px - x) / w + (py - y) / h) / 2, 0,
					       1));
			plot(cv, ix, iy, c, cov);
		}
	}
}

static void fill(struct canvas *cv, float x, float y, float w, float h, float r,
		 struct col c)
{
	rrect(cv, x, y, w, h, r, c, c, FILL_SOLID, 0);
}

static void outline(struct canvas *cv, float x, float y, float w, float h,
		    float r, float width, struct col c)
{
	rrect(cv, x, y, w, h, r, c, c, FILL_SOLID, width);
}

static void accent_fill(struct canvas *cv, float x, float y, float w, float h,
			float r, float brighten)
{
	struct col white = C(0xffffff, 1);
	struct col a = mix(C(ACCENT_1, 1), white, brighten);
	struct col b = mix(C(ACCENT_2, 1), white, brighten);
	if (brighten < 0) {
		struct col black = C(0x000000, 1);
		a = mix(C(ACCENT_1, 1), black, -brighten);
		b = mix(C(ACCENT_2, 1), black, -brighten);
	}
	rrect(cv, x, y, w, h, r, a, b, FILL_DIAG, 0);
}

/* A line with round caps. */
static void segment(struct canvas *cv, float ax, float ay, float bx, float by,
		    float width, struct col c)
{
	float rad = width / 2;
	int x0 = (int)floorf(fminf(ax, bx) - rad) - 1;
	int y0 = (int)floorf(fminf(ay, by) - rad) - 1;
	int x1 = (int)ceilf(fmaxf(ax, bx) + rad) + 1;
	int y1 = (int)ceilf(fmaxf(ay, by) + rad) + 1;
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > cv->w)
		x1 = cv->w;
	if (y1 > cv->h)
		y1 = cv->h;
	float dx = bx - ax, dy = by - ay;
	float len2 = dx * dx + dy * dy;
	for (int iy = y0; iy < y1; iy++) {
		for (int ix = x0; ix < x1; ix++) {
			float px = ix + 0.5f - ax, py = iy + 0.5f - ay;
			float t = len2 > 0 ? clampf((px * dx + py * dy) / len2, 0, 1)
					   : 0;
			float ex = px - dx * t, ey = py - dy * t;
			float d = sqrtf(ex * ex + ey * ey) - rad;
			plot(cv, ix, iy, c, clampf(0.5f - d, 0, 1));
		}
	}
}

static void check_mark(struct canvas *cv, float cx, float cy, float size,
		       float width, struct col c)
{
	segment(cv, cx - size * 0.42f, cy + size * 0.02f, cx - size * 0.12f,
		cy + size * 0.32f, width, c);
	segment(cv, cx - size * 0.12f, cy + size * 0.32f, cx + size * 0.45f,
		cy - size * 0.3f, width, c);
}

/* Background: dark vertical gradient with a soft teal glow top-left. */
static void background(struct canvas *cv, float s)
{
	struct col top = C(0x0f1a22, 1), bottom = C(0x0b0d11, 1);
	float glow_r = 520 * s;
	float glow2_r = 460 * s;
	float g2x = (float)cv->w, g2y = (float)cv->h;
	for (int y = 0; y < cv->h; y++) {
		struct col row = mix(top, bottom, (float)y / cv->h);
		for (int x = 0; x < cv->w; x++) {
			struct col c = row;
			float d = sqrtf((float)x * x + (float)y * y) / glow_r;
			if (d < 1) {
				float k = (1 - d) * (1 - d) * 0.16f;
				c = mix(c, C(ACCENT_1, 1), k);
			}
			float ex = g2x - x, ey = g2y - y;
			float d2 = sqrtf(ex * ex + ey * ey) / glow2_r;
			if (d2 < 1) {
				float k = (1 - d2) * (1 - d2) * 0.12f;
				c = mix(c, C(ACCENT_2, 1), k);
			}
			cv->px[(size_t)y * cv->w + x] =
				((uint32_t)(c.r + 0.5f) << 16) |
				((uint32_t)(c.g + 0.5f) << 8) | (uint32_t)(c.b + 0.5f);
		}
	}
}

/* Device glyphs, centred on (cx, cy), drawn at scale s. */
static void device_glyph(struct canvas *cv, int device, float cx, float cy,
			 float s, struct col c)
{
	float lw = 3.2f * s;
	switch (device) {
	case HOME_DEV_IPHONE: {
		float w = 36 * s, h = 68 * s;
		outline(cv, cx - w / 2, cy - h / 2, w, h, 9 * s, lw, c);
		fill(cv, cx - 6 * s, cy - h / 2 + 6.5f * s, 12 * s, 4 * s, 2 * s, c);
		break;
	}
	case HOME_DEV_IPAD: {
		float w = 88 * s, h = 64 * s;
		outline(cv, cx - w / 2, cy - h / 2, w, h, 8 * s, lw, c);
		fill(cv, cx - 1.8f * s, cy - h / 2 + 5 * s, 3.6f * s, 3.6f * s,
		     1.8f * s, c);
		break;
	}
	default: {
		float w = 84 * s, h = 54 * s;
		float top = cy - 34 * s;
		outline(cv, cx - w / 2, top, w, h, 6 * s, lw, c);
		fill(cv, cx - 54 * s, top + h + 4 * s, 108 * s, 7 * s, 3.5f * s, c);
		break;
	}
	}
}

/* ---------- layout ---------- */

enum ctl_kind { K_CARD, K_SEG, K_TOGGLE, K_CHECK, K_PRIMARY, K_BUTTON };

struct ctl {
	int id;
	enum ctl_kind kind;
	float x, y, w, h; /* logical units */
	const wchar_t *label;
	bool on;
};

struct box {
	float x, y, w, h;
};

#define MAX_CTL 40
#define MAX_GROUPS 6
#define ROWS 6

struct layout {
	float s, ox, oy; /* logical -> pixels: ox + v * s */
	struct ctl c[MAX_CTL];
	int n;
	struct box group[MAX_GROUPS]; /* segmented control tracks */
	int ngroups;
	const wchar_t *row_label[ROWS];
};

/* Fixed positions (logical units, design size 960 x 620) */
#define LEFT_X 24.0f
#define LEFT_W 300.0f
#define PANEL_TOP 24.0f
#define PANEL_BOTTOM 596.0f
#define LEFT_PAD 26.0f
#define RIGHT_X 352.0f
#define RIGHT_W 584.0f
#define CARD_Y 62.0f
#define CARD_H 156.0f
#define CARD_GAP 16.0f
#define SETTINGS_TITLE_Y 236.0f
#define SETTINGS_Y 266.0f
#define ROW_H 54.0f
#define SEG_H 36.0f

static void add(struct layout *l, int id, enum ctl_kind kind, float x, float y,
		float w, float h, const wchar_t *label, bool on)
{
	if (l->n >= MAX_CTL)
		return;
	struct ctl *c = &l->c[l->n++];
	c->id = id;
	c->kind = kind;
	c->x = x;
	c->y = y;
	c->w = w;
	c->h = h;
	c->label = label;
	c->on = on;
}

static void add_segmented(struct layout *l, int row, int base, int count,
			  const wchar_t *const *labels, int selected,
			  float seg_w)
{
	if (count <= 0 || l->ngroups >= MAX_GROUPS)
		return;
	float right = RIGHT_X + RIGHT_W - 20;
	float w = seg_w * count + 8;
	float y = SETTINGS_Y + row * ROW_H + (ROW_H - SEG_H) / 2;
	struct box *g = &l->group[l->ngroups++];
	g->x = right - w;
	g->y = y;
	g->w = w;
	g->h = SEG_H;
	for (int i = 0; i < count; i++)
		add(l, base + i, K_SEG, g->x + 4 + i * seg_w, y + 4, seg_w,
		    SEG_H - 8, labels[i], i == selected);
}

static void build(const struct home_state *st, int width, int height,
		  struct layout *l)
{
	memset(l, 0, sizeof(*l));
	float sx = (float)width / HOME_DESIGN_W;
	float sy = (float)height / HOME_DESIGN_H;
	l->s = sx < sy ? sx : sy;
	l->ox = (width - HOME_DESIGN_W * l->s) / 2;
	l->oy = (height - HOME_DESIGN_H * l->s) / 2;
	const struct ui_strings *s = st->str;

	/* device cards */
	float card_w = (RIGHT_W - 2 * CARD_GAP) / 3;
	for (int i = 0; i < HOME_DEV_COUNT; i++)
		add(l, HOME_DEVICE_BASE + i, K_CARD,
		    RIGHT_X + i * (card_w + CARD_GAP), CARD_Y, card_w, CARD_H,
		    NULL, st->device == i);

	/* settings rows */
	const wchar_t *counts[2] = {s->home_one, s->home_two};
	l->row_label[0] = s->home_devices;
	add_segmented(l, 0, HOME_COUNT_BASE + 1, 2, counts, st->receivers - 1,
		      118);
	l->row_label[1] = s->m_resolution;
	add_segmented(l, 1, HOME_RES_BASE, st->res_count, st->res_labels,
		      st->res_index, 76);
	l->row_label[2] = s->m_fps;
	add_segmented(l, 2, HOME_FPS_BASE, st->fps_count, st->fps_labels,
		      st->fps_index, 64);
	l->row_label[3] = s->m_language;
	add_segmented(l, 3, HOME_LANG_BASE, st->lang_count, st->lang_labels,
		      st->language, 100);
	l->row_label[4] = s->home_topmost;
	add(l, HOME_TOPMOST, K_TOGGLE, RIGHT_X + RIGHT_W - 20 - 50,
	    SETTINGS_Y + 4 * ROW_H + (ROW_H - 28) / 2, 50, 28, NULL,
	    st->topmost);
	l->row_label[5] = s->home_discord;
	add(l, HOME_DISCORD, K_TOGGLE, RIGHT_X + RIGHT_W - 20 - 50,
	    SETTINGS_Y + 5 * ROW_H + (ROW_H - 28) / 2, 50, 28, NULL,
	    st->discord);

	/* left column */
	float lx = LEFT_X + LEFT_PAD;
	float lw = LEFT_W - 2 * LEFT_PAD;
	add(l, HOME_RENAME, K_BUTTON, lx, 352, 118, 34, s->home_rename, false);
	add(l, HOME_SHOW_HOME, K_CHECK, lx, 470, lw, 30, s->home_show_home,
	    st->show_home);
	add(l, HOME_START, K_PRIMARY, LEFT_X + 18, 516, LEFT_W - 36, 58,
	    s->home_start, false);
}

/* ---------- text ---------- */

struct fonts {
	HFONT title, heading, body, small, label, button, caps;
};

static HFONT make_font(const wchar_t *face, float px, int weight)
{
	return CreateFontW(-(int)(px + 0.5f), 0, 0, 0, weight, FALSE, FALSE,
			   FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
			   CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
			   DEFAULT_PITCH | FF_DONTCARE, face);
}

static void text(HDC dc, const struct layout *l, HFONT font, int color,
		 const wchar_t *str, float x, float y, float w, float h,
		 UINT flags)
{
	if (!str || !*str)
		return;
	RECT r = {(LONG)(l->ox + x * l->s), (LONG)(l->oy + y * l->s),
		  (LONG)(l->ox + (x + w) * l->s), (LONG)(l->oy + (y + h) * l->s)};
	SelectObject(dc, font);
	SetTextColor(dc, GDI(color));
	DrawTextW(dc, str, -1, &r, flags | DT_NOPREFIX);
}

#define ONE_LINE (DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)

/* ---------- drawing ---------- */

#define PX(v) (l->ox + (v)*l->s)
#define PY(v) (l->oy + (v)*l->s)
#define PS(v) ((v)*l->s)

static void draw_shapes(struct canvas *cv, const struct layout *l,
			const struct home_state *st)
{
	background(cv, l->s);

	/* left panel */
	rrect(cv, PX(LEFT_X), PY(PANEL_TOP), PS(LEFT_W),
	      PS(PANEL_BOTTOM - PANEL_TOP), PS(22), C(0x14232b, 0.92f),
	      C(0x11161d, 0.92f), FILL_DIAG, 0);
	outline(cv, PX(LEFT_X), PY(PANEL_TOP), PS(LEFT_W),
		PS(PANEL_BOTTOM - PANEL_TOP), PS(22), PS(1), C(0x22323c, 1));
	fill(cv, PX(LEFT_X + LEFT_PAD), PY(250), PS(LEFT_W - 2 * LEFT_PAD),
	     fmaxf(1, PS(1)), 0, C(LINE, 1));

	/* settings panel and row separators */
	float panel_h = ROWS * ROW_H;
	fill(cv, PX(RIGHT_X), PY(SETTINGS_Y), PS(RIGHT_W), PS(panel_h), PS(18),
	     C(0x141920, 0.94f));
	outline(cv, PX(RIGHT_X), PY(SETTINGS_Y), PS(RIGHT_W), PS(panel_h),
		PS(18), PS(1), C(LINE, 1));
	for (int i = 1; i < ROWS; i++)
		fill(cv, PX(RIGHT_X + 20), PY(SETTINGS_Y + i * ROW_H),
		     PS(RIGHT_W - 40), fmaxf(1, PS(1)), 0, C(LINE, 1));

	for (int i = 0; i < l->ngroups; i++) {
		const struct box *g = &l->group[i];
		fill(cv, PX(g->x), PY(g->y), PS(g->w), PS(g->h), PS(11),
		     C(0x0d1116, 1));
		outline(cv, PX(g->x), PY(g->y), PS(g->w), PS(g->h), PS(11),
			PS(1), C(0x262d37, 1));
	}

	for (int i = 0; i < l->n; i++) {
		const struct ctl *c = &l->c[i];
		bool hover = st->hover == c->id;
		bool down = hover && st->pressed == c->id;
		float x = PX(c->x), y = PY(c->y), w = PS(c->w), h = PS(c->h);

		switch (c->kind) {
		case K_CARD: {
			float r = PS(18);
			if (c->on) {
				fill(cv, x, y, w, h, r, C(0x0f2a30, 1));
				rrect(cv, x, y, w, h, r, C(ACCENT_1, 1),
				      C(ACCENT_2, 1), FILL_DIAG, PS(2));
				float bx = x + w - PS(30), by = y + PS(12);
				accent_fill(cv, bx, by, PS(20), PS(20), PS(10), 0);
				check_mark(cv, bx + PS(10), by + PS(10), PS(11),
					   PS(2.2f), C(0xffffff, 1));
			} else {
				fill(cv, x, y, w, h, r,
				     C(hover ? 0x1b222b : 0x161b22, 1));
				outline(cv, x, y, w, h, r, PS(1),
					C(hover ? 0x3a4654 : 0x252c36, 1));
			}
			struct col gc = C(c->on ? 0x5eead4
					   : hover ? 0xd0d7e0
						   : 0x8f99a6, 1);
			device_glyph(cv, c->id - HOME_DEVICE_BASE, x + w / 2,
				     y + PS(58), l->s, gc);
			break;
		}
		case K_SEG:
			if (c->on)
				accent_fill(cv, x, y, w, h, PS(8),
					    hover ? 0.08f : 0);
			else if (hover)
				fill(cv, x, y, w, h, PS(8), C(0x1e2630, 1));
			break;
		case K_TOGGLE: {
			if (c->on)
				accent_fill(cv, x, y, w, h, h / 2,
					    hover ? 0.08f : 0);
			else
				fill(cv, x, y, w, h, h / 2,
				     C(hover ? 0x38414d : 0x2b323c, 1));
			float k = h - PS(6);
			float kx = c->on ? x + w - PS(3) - k : x + PS(3);
			fill(cv, kx, y + PS(3), k, k, k / 2, C(0xf5f7fa, 1));
			break;
		}
		case K_CHECK: {
			float b = PS(20), by = y + (h - b) / 2;
			if (c->on) {
				accent_fill(cv, x, by, b, b, PS(6), 0);
				check_mark(cv, x + b / 2, by + b / 2, PS(11),
					   PS(2.2f), C(0xffffff, 1));
			} else {
				outline(cv, x, by, b, b, PS(6), PS(1.5f),
					C(hover ? 0x7a8594 : 0x4a5461, 1));
			}
			break;
		}
		case K_PRIMARY:
			/* soft shadow, then the button */
			fill(cv, x + PS(2), y + PS(8), w - PS(4), h, PS(16),
			     C(ACCENT_2, 0.18f));
			accent_fill(cv, x, y, w, h, PS(16),
				    down ? -0.12f : hover ? 0.1f : 0);
			break;
		case K_BUTTON:
			fill(cv, x, y, w, h, h / 2,
			     C(down ? 0x141a21 : hover ? 0x243040 : 0x1a222c, 1));
			outline(cv, x, y, w, h, h / 2, PS(1),
				C(hover ? 0x4a5a6c : 0x2f3a47, 1));
			break;
		}
	}
}

static void draw_text(HDC dc, const struct layout *l,
		      const struct home_state *st, const struct fonts *f)
{
	const struct ui_strings *s = st->str;
	float lx = LEFT_X + LEFT_PAD;
	float lw = LEFT_W - 2 * LEFT_PAD;

	/* logo */
	int icon_px = (int)PS(68);
	HICON icon = (HICON)LoadImageW(GetModuleHandleW(NULL),
				       MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
				       icon_px, icon_px, LR_DEFAULTCOLOR);
	if (icon) {
		DrawIconEx(dc, (int)PX(lx - 2), (int)PY(52), icon, icon_px,
			   icon_px, 0, NULL, DI_NORMAL);
		DestroyIcon(icon);
	}

	text(dc, l, f->title, TEXT_1, L"Yuri AirPlay", lx, 132, lw, 38,
	     ONE_LINE);
	text(dc, l, f->body, TEXT_2, s->home_subtitle, lx, 174, lw, 70,
	     DT_WORDBREAK);

	text(dc, l, f->caps, TEXT_3, s->home_name_label, lx, 266, lw, 20,
	     ONE_LINE);
	text(dc, l, f->heading, TEXT_1, st->name[0], lx, 288, lw, 28,
	     ONE_LINE);
	if (st->receivers > 1)
		text(dc, l, f->body, TEXT_2, st->name[1], lx, 316, lw, 24,
		     ONE_LINE);

	text(dc, l, f->small, TEXT_3, s->ready_note, lx, 402, lw, 56,
	     DT_WORDBREAK);

	/* right column titles */
	text(dc, l, f->heading, TEXT_1, s->home_device_title, RIGHT_X + 4, 24,
	     RIGHT_W, 30, ONE_LINE);
	text(dc, l, f->heading, TEXT_1, s->home_settings_title, RIGHT_X + 4,
	     SETTINGS_TITLE_Y - 2, RIGHT_W, 30, ONE_LINE);

	for (int i = 0; i < ROWS; i++)
		text(dc, l, f->label, TEXT_1, l->row_label[i], RIGHT_X + 22,
		     SETTINGS_Y + i * ROW_H, i >= 4 ? 420.0f : 150.0f, ROW_H,
		     ONE_LINE);

	static const wchar_t *const device_names[HOME_DEV_COUNT] = {
		L"iPhone", L"iPad", L"Mac"};
	const wchar_t *device_desc[HOME_DEV_COUNT] = {
		s->dev_iphone_desc, s->dev_ipad_desc, s->dev_mac_desc};

	for (int i = 0; i < l->n; i++) {
		const struct ctl *c = &l->c[i];
		bool hover = st->hover == c->id;
		switch (c->kind) {
		case K_CARD: {
			int d = c->id - HOME_DEVICE_BASE;
			text(dc, l, f->heading, c->on ? TEXT_1 : 0xd6dbe2,
			     device_names[d], c->x, c->y + 100, c->w, 26,
			     ONE_LINE | DT_CENTER);
			text(dc, l, f->small, c->on ? 0x99f6e4 : TEXT_3,
			     device_desc[d], c->x + 8, c->y + 124, c->w - 16,
			     22, ONE_LINE | DT_CENTER);
			break;
		}
		case K_SEG:
			text(dc, l, f->small,
			     c->on ? TEXT_ON_ACCENT : hover ? TEXT_1 : TEXT_2,
			     c->label, c->x, c->y, c->w, c->h,
			     ONE_LINE | DT_CENTER);
			break;
		case K_CHECK:
			text(dc, l, f->small, hover ? TEXT_1 : TEXT_2, c->label,
			     c->x + 30, c->y, c->w - 30, c->h, ONE_LINE);
			break;
		case K_PRIMARY:
			text(dc, l, f->button, TEXT_ON_ACCENT, c->label, c->x,
			     c->y, c->w, c->h, ONE_LINE | DT_CENTER);
			text(dc, l, f->caps, 0xd8f3ff, s->home_start_hint,
			     c->x, c->y, c->w - 18, c->h, ONE_LINE | DT_RIGHT);
			break;
		case K_BUTTON:
			text(dc, l, f->small, TEXT_1, c->label, c->x, c->y,
			     c->w, c->h, ONE_LINE | DT_CENTER);
			break;
		default:
			break;
		}
	}
}

void home_paint_background(uint32_t *pixels, int width, int height)
{
	struct canvas cv = {pixels, width, height};
	float sx = (float)width / HOME_DESIGN_W;
	float sy = (float)height / HOME_DESIGN_H;
	background(&cv, sx < sy ? sx : sy);
}

bool home_render(uint32_t *pixels, int width, int height,
		 const struct home_state *st)
{
	if (!pixels || width <= 0 || height <= 0)
		return false;

	struct layout l;
	build(st, width, height, &l);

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
	HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0)
			 : NULL;
	if (!dc || !bmp || !bits) {
		if (bmp)
			DeleteObject(bmp);
		if (dc)
			DeleteDC(dc);
		return false;
	}
	HGDIOBJ old_bmp = SelectObject(dc, bmp);

	struct canvas cv = {bits, width, height};
	draw_shapes(&cv, &l, st);
	GdiFlush();

	const wchar_t *face = st->str->font ? st->str->font : L"Segoe UI";
	float s = l.s;
	struct fonts f = {
		.title = make_font(face, 27 * s, FW_BOLD),
		.heading = make_font(face, 17 * s, FW_SEMIBOLD),
		.body = make_font(face, 14.5f * s, FW_NORMAL),
		.small = make_font(face, 13.5f * s, FW_NORMAL),
		.label = make_font(face, 15 * s, FW_NORMAL),
		.button = make_font(face, 18 * s, FW_BOLD),
		.caps = make_font(face, 11.5f * s, FW_SEMIBOLD),
	};
	HGDIOBJ old_font = SelectObject(dc, f.body);
	SetBkMode(dc, TRANSPARENT);
	draw_text(dc, &l, st, &f);
	GdiFlush();

	memcpy(pixels, bits, (size_t)width * height * 4);

	SelectObject(dc, old_font);
	SelectObject(dc, old_bmp);
	DeleteObject(f.title);
	DeleteObject(f.heading);
	DeleteObject(f.body);
	DeleteObject(f.small);
	DeleteObject(f.label);
	DeleteObject(f.button);
	DeleteObject(f.caps);
	DeleteObject(bmp);
	DeleteDC(dc);
	return true;
}

int home_hit(const struct home_state *st, int width, int height, int x, int y)
{
	struct layout l;
	build(st, width, height, &l);
	float lx = (x - l.ox) / l.s;
	float ly = (y - l.oy) / l.s;
	for (int i = 0; i < l.n; i++) {
		const struct ctl *c = &l.c[i];
		if (lx >= c->x && lx < c->x + c->w && ly >= c->y &&
		    ly < c->y + c->h)
			return c->id;
	}
	return HOME_NONE;
}
