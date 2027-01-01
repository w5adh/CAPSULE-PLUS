// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Capsule+ (W5ADH)
//
// Capsule+'s interface: a dashboard (HUD) look for color displays of at least 200 x 300. Cut-corner panels with a
// drop shadow, a dark side wall and a lit edge; text in Michroma (fonts/michroma.inc); Home with the talkgroup (or,
// during a call, the station) in the top window, the last station heard (or the talkgroup) bottom left and a round
// signal meter bottom right; dual watch as two windows; the menus and Quick settings as raised panels.
//
// Included at the end of ui_screens.c so it can use that file's helpers. It only reads radio_view_t and ui_state_t.
// Screens it does not draw fall back to the stock ones, drawn in its colors (hud_palette).
// The panel shows 16 colors at a time (GFX_INDEXED): the depth is a few solid bands, not a gradient.

#include "codeplug/dmr_iddb.h"
#include "ui_nav.h"
#include "codeplug/codeplug_kv.h"
#include "storage/storage.h"
#if CONFIG_SATELLITE_TLE
#include "satellite/frequency.h"
#include "satellite/path.h"
#include "satellite/store.h"
#endif

// ---- colors ---------------------------------------------------------------------------------------------------------

static struct {
	color_t bg, panel, band, deep, wall, wall_dim, black;	// the screen and the panels' faces and depth
	color_t prim, bright, dim, line, white;			// cyan, its highlight, secondary text, rules, main text
	color_t rx, tx, amber, ink;				// a call, a transmission, warnings, text on a fill
	color_t rxd;						// a dark green: the band scope's filled trace
} hc;

// The camo looks: blocks of dark (hc.deep), light (hc.band) and this third colour over the screen and the panels
static bool hu_camo_on;
static color_t hu_camo_mid;
static bool hu_bold;		// Desert Camo: its strokes a pixel wider, the letters' spacing and widths as they were

// Capsule+'s behaviour (Home's keys, the Incoming RX window, the Command Center): on a colour screen of this size,
// whichever look is chosen
// The small screens (the MD-380 and MD-UV380's 160 x 128): the same interface, cut down (hud_small.inc)
static bool hud_small(void)
{
	return CONFIG_UI_COLOR && gfx_bpp() != 1 && gfx_width() >= 150 && gfx_height() >= 120 && gfx_height() < 200;	// the MD-380s: 160 x 128 less the inset the case hides (158 x 127)
}

static bool hud_active(void)
{
	return CONFIG_UI_COLOR && gfx_bpp() != 1 && ((gfx_width() >= 200 && gfx_height() >= 300) || hud_small());
}

// A text size on this screen: the small screens take each size a step down (their smallest is the 9 px face)
static int hs(int px)
{
	if (!hud_small())
		return px;
	return px <= 14 ? 9 : px <= 18 ? 11 : px <= 24 ? 14 : 18;
}

// Drawn in the HUD look (else the Bubble look, Settings > Display > Visual style)
static bool hud_drawn(void)
{
	return hud_active() && !custom_ui_enabled();
}

#if CONFIG_UI_BUBBLE
// The Bubble look's Capsule+ screens (bubble_plus.inc, after bubble_ui.inc)
static bool bub_home(const radio_view_t *v, const ui_state_t *s);
#endif

// The 16-colour screen (the DM-32UV): after each clear the HUD's own colours take their entries before the text's
// soft edges can, so a selection stays amber; the edges then take the nearest of these
static void fl_reserve(void);

static void hud_reserve(void)
{
	fl_reserve();	// a flag's own colours first, in either look: the shades lose their entries to them
	if (!hud_drawn())
		return;
	const color_t keep[] = { hc.panel, hc.prim, hc.white, hc.amber, hc.dim, hc.line, hc.rx, hc.tx, hc.deep, hc.band,
				 hc.bright, hc.black, hc.wall };
	for (unsigned i = 0; i < sizeof keep / sizeof keep[0]; i++)
		gfx_reserve(keep[i]);
	if (hu_camo_on)
		gfx_reserve(hu_camo_mid);
}

static void hud_palette(void)
{
	gfx_clear_hook = hud_reserve;
	if (!hud_drawn())
		return;
	// bg, panel, band, deep, wall, wall_dim, prim, bright, dim, line, white, rx, tx, amber (the selection), rxd
	static const uint8_t pal[12][15][3] = {
		{ { 5, 14, 26 }, { 10, 30, 50 }, { 18, 50, 76 }, { 7, 22, 38 }, { 14, 96, 110 }, { 3, 8, 16 }, { 41, 216, 236 },
		  { 125, 243, 255 }, { 74, 158, 178 }, { 22, 70, 90 }, { 232, 252, 255 }, { 76, 255, 138 }, { 255, 77, 94 },
		  { 255, 164, 28 }, { 14, 52, 34 } },
		// Amber: cockpit amber, cyan selection
		{ { 16, 10, 2 }, { 36, 22, 6 }, { 60, 38, 10 }, { 26, 16, 4 }, { 110, 70, 14 }, { 10, 6, 1 }, { 255, 170, 40 },
		  { 255, 214, 140 }, { 190, 130, 50 }, { 90, 56, 16 }, { 255, 240, 215 }, { 76, 255, 138 }, { 255, 77, 94 },
		  { 41, 216, 236 }, { 14, 52, 34 } },
		// Night Vision: greens, yellow selection; a call yellow-green to stand out from the green
		{ { 2, 12, 4 }, { 6, 30, 10 }, { 12, 52, 18 }, { 4, 20, 7 }, { 30, 110, 40 }, { 1, 6, 2 }, { 90, 255, 110 },
		  { 190, 255, 190 }, { 60, 170, 80 }, { 18, 70, 26 }, { 220, 255, 220 }, { 230, 255, 120 }, { 255, 90, 70 },
		  { 255, 214, 60 }, { 40, 52, 10 } },
		// Red Alert: red on black, orange selection; a call yellow, a transmission white (no green or red to lose)
		{ { 14, 2, 3 }, { 34, 6, 8 }, { 58, 10, 14 }, { 24, 4, 5 }, { 120, 20, 26 }, { 8, 1, 1 }, { 255, 60, 60 },
		  { 255, 150, 140 }, { 180, 60, 60 }, { 80, 18, 20 }, { 255, 220, 215 }, { 255, 210, 60 }, { 255, 255, 255 },
		  { 255, 110, 60 }, { 58, 46, 8 } },
		// Ice: white and pale blue, sky blue selection
		{ { 6, 10, 16 }, { 18, 26, 38 }, { 30, 42, 60 }, { 12, 18, 28 }, { 90, 120, 150 }, { 4, 6, 10 }, { 200, 230, 255 },
		  { 240, 250, 255 }, { 130, 160, 190 }, { 50, 70, 95 }, { 255, 255, 255 }, { 76, 255, 138 }, { 255, 77, 94 },
		  { 120, 200, 255 }, { 14, 52, 34 } },
		// Violet: purple, magenta selection
		{ { 12, 4, 20 }, { 30, 10, 48 }, { 50, 18, 78 }, { 20, 7, 34 }, { 110, 40, 160 }, { 6, 2, 10 }, { 200, 110, 255 },
		  { 235, 190, 255 }, { 150, 90, 190 }, { 70, 28, 100 }, { 250, 235, 255 }, { 76, 255, 138 }, { 255, 77, 94 },
		  { 255, 80, 190 }, { 14, 52, 34 } },
		// Olive: olive drab with tan, to match that body colour
		{ { 34, 42, 16 }, { 58, 69, 28 }, { 76, 88, 38 }, { 44, 54, 22 }, { 102, 112, 58 }, { 16, 20, 8 }, { 210, 190, 140 },
		  { 240, 225, 180 }, { 172, 164, 120 }, { 102, 112, 58 }, { 248, 242, 220 }, { 140, 255, 110 }, { 255, 90, 70 },
		  { 225, 195, 130 }, { 44, 74, 24 } },
		// Bright Green: bright green edges on near black, yellow selection; a call ice blue to stand out from the green
		{ { 3, 16, 5 }, { 10, 62, 18 }, { 18, 88, 30 }, { 7, 32, 10 }, { 31, 122, 42 }, { 1, 6, 2 }, { 60, 240, 76 },
		  { 180, 255, 180 }, { 140, 216, 150 }, { 31, 122, 42 }, { 255, 255, 255 }, { 157, 246, 255 }, { 255, 106, 90 },
		  { 255, 242, 60 }, { 10, 52, 64 } },
		// Tan: tan on black
		{ { 0, 0, 0 }, { 28, 25, 18 }, { 52, 46, 32 }, { 18, 16, 9 }, { 110, 100, 72 }, { 6, 5, 3 }, { 201, 191, 159 },
		  { 239, 231, 204 }, { 150, 142, 116 }, { 74, 68, 52 }, { 246, 241, 223 }, { 76, 255, 138 }, { 255, 77, 94 },
		  { 230, 211, 160 }, { 14, 52, 34 } },
		// Drive Night: the Drive Night scheme's charcoal, white and blue
		{ { 0, 0, 0 }, { 38, 38, 42 }, { 58, 58, 64 }, { 16, 16, 20 }, { 96, 96, 104 }, { 8, 8, 10 }, { 200, 200, 208 },
		  { 255, 255, 255 }, { 152, 152, 160 }, { 78, 78, 84 }, { 255, 255, 255 }, { 48, 209, 88 }, { 255, 69, 58 },
		  { 10, 132, 255 }, { 12, 52, 24 } },
		// Camo: woodland blocks, tan edges, orange selection
		{ { 38, 42, 24 }, { 42, 46, 26 }, { 72, 72, 40 }, { 18, 22, 10 }, { 104, 100, 62 }, { 0, 0, 0 }, { 210, 190, 140 },
		  { 240, 225, 180 }, { 180, 172, 132 }, { 104, 100, 62 }, { 248, 242, 220 }, { 140, 255, 110 }, { 255, 90, 70 },
		  { 240, 168, 60 }, { 30, 52, 20 } },
		// Desert Camo: a light look, sand with dark lettering and a burnt orange selection
		{ { 214, 192, 146 }, { 228, 210, 168 }, { 238, 222, 184 }, { 204, 182, 136 }, { 110, 88, 52 }, { 80, 64, 40 },
		  { 36, 22, 4 }, { 0, 0, 0 }, { 36, 22, 4 }, { 124, 100, 62 }, { 0, 0, 0 }, { 5, 80, 26 }, { 154, 12, 12 },
		  { 140, 44, 0 }, { 168, 184, 120 } },
	};
#if CONFIG_UI_BUBBLE
	unsigned st = ui_visual_style();	// the style setting comes with the Visual style list
#else
	unsigned st = UI_STYLE_HUD;
#endif
	unsigned k = st >= UI_STYLE_HUD_AMBER && st <= UI_STYLE_HUD_DESERT ? st - UI_STYLE_HUD_AMBER + 1 : 0;
	static color_t *const dst[15] = { &hc.bg, &hc.panel, &hc.band, &hc.deep, &hc.wall, &hc.wall_dim, &hc.prim, &hc.bright, &hc.dim,
			     &hc.line, &hc.white, &hc.rx, &hc.tx, &hc.amber, &hc.rxd };
	for (int i = 0; i < 15; i++)
		*dst[i] = RGB565(pal[k][i][0], pal[k][i][1], pal[k][i][2]);
	hc.black = RGB565(0, 0, 0);
	hu_camo_on = st == UI_STYLE_HUD_CAMO || st == UI_STYLE_HUD_DESERT;
	hu_camo_mid = st == UI_STYLE_HUD_DESERT ? RGB565(194, 168, 120) : RGB565(72, 50, 26);
	hu_bold = st == UI_STYLE_HUD_DESERT;
	hc.ink = hc.bg;
	// the stock screens this interface falls back to, in the same colors
	ui_col.bg = hc.bg;
	ui_col.fg = hc.white;
	ui_col.dim = hc.dim;
	ui_col.line = hc.line;
	ui_col.tx = hc.tx;
	ui_col.rx = hc.rx;
	ui_col.warn = hc.amber;
	ui_col.idle = hc.panel;
	ui_col.focus = hc.prim;
	ui_col.focus_fg = hc.ink;
	ui_col.hint_bg = hc.panel;
	ui_col.priv = hc.dim;
	ui_col.pill_fg = hc.white;
	ui_col.pill_dark_fg = hc.ink;
	ui_col.chnum = hc.prim;
	ui_col.strip_bg = hc.panel;
	ui_col.strip_warn = hc.amber;
}

// ---- Michroma -------------------------------------------------------------------------------------------------------

typedef struct {
	uint8_t adv;
	int8_t xoff;
	uint8_t w, h;
	int8_t top;		// first row, relative to the baseline (negative: above it)
	uint16_t off;
} hud_glyph_t;
typedef struct {
	uint8_t px, cap, space, last;	// em size, capital height, a space's advance, highest code held
	const hud_glyph_t *g;
	const uint8_t *bits;
} hud_face_t;
#include "fonts/michroma.inc"

// The words these screens write themselves: their Spanish in a Spanish build
#if CONFIG_LANG_ONLY_ES || CONFIG_LANG_DEFAULT_ES
#define HUD_ES(en, es)	es
#define HUD_ACCENTS	1
#else
#define HUD_ES(en, es)	en
#define HUD_ACCENTS	0
#endif

// Text buffers that are written before every use can sit in the radio's spare UI memory, where it has some (the DM-32's
// main RAM has a few dozen bytes to spare)
#ifdef UI_RECENT_SECTION
#define HUD_SCRATCH	__attribute__((section(UI_RECENT_SECTION)))
#else
#define HUD_SCRATCH
#endif
#define HUD_ALT_MAX	160	// the longest text alternates expand to
enum { HL, HC, HR };		// text alignment

#if CONFIG_UI_BUBBLE
// The Bubble look (Settings > Display > Visual style): the HUD's primitives below hand over to these (bubble_plus.inc),
// so every Capsule+ screen draws as bubbles in Saira lettering and the chosen colour scheme. hc then holds that
// scheme's colours (bub_hc_map)
static int bub_text(int px, int x, int cy, const char *s, color_t c, int align, int max_w);
static void bub_panel(int x, int y, int w, int h, color_t face, color_t line, int lw);
static void bub_tag(int x, int y, int w, int h, const char *word, color_t fill, color_t line, color_t ink);
static void bub_strip(const radio_view_t *v, const ui_state_t *s);
static void bub_bar(const ui_state_t *s, const char *left, const char *mid, const char *right);
static int bub_title(int y, const char *name, const char *right, color_t rcol);
static bool bub_hold;		// draw in the HUD's own shapes and lettering for now (the start-up screen)
#define BUB_ON()	(custom_ui_enabled() && !bub_hold)
#else
#define BUB_ON()	false
#endif

static const hud_glyph_t *hud_glyph(const hud_face_t *fc, uint8_t c)
{
	if (c >= 'a' && c <= 'z')
		c = (uint8_t)(c - 32);
	else if (c >= FONT_LATIN1_FIRST)
		c = (uint8_t)font_fold((char)c);
	if (c >= 'a' && c <= 'z')
		c = (uint8_t)(c - 32);
	if (c < 0x20 || c > fc->last)
		return NULL;
	return &fc->g[c - 0x20];
}

static int hud_sw(const hud_face_t *fc, const char *s)
{
	int w = 0;
	for (; *s; s++) {
		const hud_glyph_t *g = hud_glyph(fc, (uint8_t)*s);
		if (g != NULL)
			w += g->adv;
	}
	return w;
}

// an anti-aliased edge: a of 3 between fg and bg
static color_t hud_mix(color_t fg, color_t bg, unsigned a)
{
	unsigned r = ((fg >> 11) * a + (bg >> 11) * (3u - a)) / 3u;
	unsigned g = ((((unsigned)fg >> 5) & 63u) * a + (((unsigned)bg >> 5) & 63u) * (3u - a)) / 3u;
	unsigned b = ((fg & 31u) * a + (bg & 31u) * (3u - a)) / 3u;
	return (color_t)((r << 11) | (g << 5) | b);
}

// the acute, tilde or diaeresis over a Latin-1 capital or small letter, centred on cx above the capitals
static void hud_accent(const hud_face_t *fc, int cx, int base, uint8_t ch, color_t c)
{
	uint8_t l = (uint8_t)(ch | 0x20u);
	int u = fc->cap >= 16 ? 2 : 1, y = base - fc->cap - 2 * u - 1;
	if (ch < 0xC0u)
		return;
	if (l == 0xE1u || l == 0xE9u || l == 0xEDu || l == 0xF3u || l == 0xFAu) {
		gfx_fill(cx, y, u + 1, u, c);
		gfx_fill(cx - u, y + u, u + 1, u, c);
	} else if (l == 0xF1u) {
		gfx_fill(cx - 2 * u, y + u, u, u, c);
		gfx_fill(cx - u, y, 2 * u, u, c);
		gfx_fill(cx + u, y + u, u, u, c);
		gfx_fill(cx + 2 * u, y, u, u, c);
	} else if (l == 0xFCu) {
		gfx_fill(cx - 2 * u, y, u, u, c);
		gfx_fill(cx + u, y, u, u, c);
	}
}

static void hud_draw(const hud_face_t *fc, int x, int base, const char *s, color_t c)
{
	for (; *s; s++) {
		const hud_glyph_t *g = hud_glyph(fc, (uint8_t)*s);
		if (g == NULL)
			continue;
		int bpr = (g->w * 2 + 7) / 8;
		const uint8_t *row = fc->bits + g->off;
		for (int r = 0; r < g->h; r++, row += bpr) {
			int yy = base + g->top + r;
			unsigned left = 0;
			for (int col = 0; col < g->w + hu_bold; col++) {
				unsigned a = col < g->w ? (row[col >> 2] >> (6 - 2 * (col & 3))) & 3u : 0;
				if (hu_bold) {	// the darker of this pixel and the one to its left
					unsigned own = a;
					a = own > left ? own : left;
					left = own;
				}
				int xx = x + g->xoff + col;
				if (a == 3)
					gfx_pixel(xx, yy, c);
				else if (a)
					gfx_pixel(xx, yy, hud_mix(c, gfx_get_pixel(xx, yy), a));
			}
		}
		if (HUD_ACCENTS)
			hud_accent(fc, x + g->xoff + g->w / 2, base, (uint8_t)*s, c);
		x += g->adv;
	}
}

// The face for a size: the largest at or below it
static int hud_face_lo(void)
{
	return hud_small() ? 0 : 1;	// the 9 px face (hud_faces[0]) is for the small screens
}

static int hud_face(int px)
{
	int i = HUD_FACE_COUNT - 1, lo = hud_face_lo();
	while (i > lo && hud_faces[i].px > px)
		i--;
	return i;
}

// Text of up to px pixels, its capitals centered on cy; x is its left edge, centre or right edge. Shrunk through the
// faces (a text's shorter alternates first), then cut with dots, to fit max_w. Returns the width drawn
static int hud_text(int px, int x, int cy, const char *s, color_t c, int align, int max_w)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON())
		return bub_text(px, x, cy, s, c, align, max_w);
#endif
	static HUD_SCRATCH char alt[HUD_ALT_MAX], fit[64];
	const hud_face_t *fc = NULL;
	const char *shown = s;
	if (s == NULL || !s[0])
		return 0;
	for (int i = hud_face(px), lo = hud_face_lo(); i >= lo && fc == NULL; i--) {
		bool more = true;
		for (int level = 0; more && fc == NULL; level++) {
			if (strchr(s, TEXT_ALT_OPEN[0]))
				gfx_text_alt(s, level, alt, sizeof alt, &more);
			else {
				str_copy(alt, sizeof alt, s);
				more = false;
			}
			// the largest face holds only what a call sign is written with
			if (i == HUD_FACE_COUNT - 1 && strspn(alt, " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/-.") != strlen(alt))
				break;
			if (hud_sw(&hud_faces[i], alt) <= max_w || (i == hud_face_lo() && !more)) {
				fc = &hud_faces[i];
				shown = alt;
			}
		}
	}
	if (fc == NULL)
		fc = &hud_faces[hud_face_lo()];
	size_t n = strlen(shown);
	if (n > sizeof fit - 4)
		n = sizeof fit - 4;
	memcpy(fit, shown, n);
	fit[n] = 0;
	while (n > 1 && hud_sw(fc, fit) > max_w) {
		n--;
		memcpy(fit, shown, n);
		memcpy(fit + n, "..", 3);
	}
	int tw = hud_sw(fc, fit);
	int x0 = align == HC ? x - tw / 2 : align == HR ? x - tw : x;
	hud_draw(fc, x0, cy + fc->cap / 2, fit, c);
#ifdef GFX_FIT_TRACE
	const int clip[4] = { 0, 0, gfx_width(), gfx_height() };
	gfx_draw_trace(GFX_TRACE_TEXT, x0, cy - fc->cap / 2, tw, fc->cap, clip, fit);
#endif
	return tw;
}

static void hud_upper(char *out, size_t cap, const char *s)
{
	size_t i = 0;
	for (; s[i] && i + 1 < cap; i++) {
		uint8_t c = (uint8_t)s[i];
		out[i] = (c >= 'a' && c <= 'z') || (c >= 0xE0u && c <= 0xFEu && c != 0xF7u) ? (char)(c - 32u) : (char)c;
	}
	out[i] = 0;
}

// ---- panels ---------------------------------------------------------------------------------------------------------

enum { HU_TL = 1, HU_TR = 2, HU_BR = 4, HU_BL = 8 };

// How far a cut-corner panel's left and right ends are cut in at row r
static void hu_cut_at(int h, int c, unsigned cut, int r, int *l, int *rt)
{
	*l = *rt = 0;
	if (r < c) {
		if (cut & HU_TL)
			*l = c - r;
		if (cut & HU_TR)
			*rt = c - r;
	}
	if (r >= h - c) {
		int d = r - (h - c) + 1;
		if (cut & HU_BL)
			*l = d;
		if (cut & HU_BR)
			*rt = d;
	}
}

static void hu_rows(int x, int y, int w, int h, int c, unsigned cut, int r0, int r1, color_t col)
{
	if (r0 < 0)
		r0 = 0;
	if (r1 > h)
		r1 = h;
	for (int r = r0; r < r1; r++) {
		int l, rt;
		hu_cut_at(h, c, cut, r, &l, &rt);
		if (w - l - rt > 0)
			gfx_fill(x + l, y + r, w - l - rt, 1, col);
	}
}

// The camo blocks, the same on every frame (from a fixed seed, nothing stored), clipped to a w x h shape at x, y
// with its cut corners
static void hu_camo(int x, int y, int w, int h, int c, unsigned cut)
{
	static const uint8_t count[3] = { 34, 26, 22 };
	const color_t col[3] = { hc.deep, hu_camo_mid, hc.band };
	uint32_t n = 12345u;
#define CAMO_RND(m)	((int)((((n = n * 1103515245u + 12345u) & 0x7FFFFFFFu) >> 16) % (uint32_t)(m)))
	for (int k = 0; k < 3; k++)
		for (int i = 0; i < count[k]; i++) {
			int cx = CAMO_RND(40), cy = CAMO_RND(53);
			for (int row = 0; row < 4; row++) {
				int len = 2 + CAMO_RND(5), bx = cx * 6, by = (cy + row) * 6;
				cx += CAMO_RND(5) - 2;
				if (by + 6 <= y || by >= y + h || bx + len * 6 <= x || bx >= x + w)
					continue;
				for (int yy = by < y ? y : by; yy < by + 6 && yy < y + h; yy++) {
					int l, rt;
					hu_cut_at(h, c, cut, yy - y, &l, &rt);
					int x0 = bx > x + l ? bx : x + l;
					int x1 = bx + len * 6 < x + w - rt ? bx + len * 6 : x + w - rt;
					if (x1 > x0)
						gfx_fill(x0, yy, x1 - x0, 1, col[k]);
				}
			}
		}
#undef CAMO_RND
}

// The screen's background
static void hud_clear(void)
{
	gfx_clear(hc.bg);
	if (hu_camo_on)
		hu_camo(0, 0, gfx_width(), gfx_height(), 0, 0);
}

static void hu_fill(int x, int y, int w, int h, int c, unsigned cut, color_t col)
{
	hu_rows(x, y, w, h, c, cut, 0, h, col);
}

static void hu_edge(int x, int y, int w, int h, int c, unsigned cut, color_t col)
{
	if (w <= 2 || h <= 2)
		return;
	for (int r = 0; r < h; r++) {
		int l, rt;
		hu_cut_at(h, c, cut, r, &l, &rt);
		if (r == 0 || r == h - 1) {
			gfx_fill(x + l, y + r, w - l - rt, 1, col);
			continue;
		}
		gfx_pixel(x + l, y + r, col);
		gfx_pixel(x + w - 1 - rt, y + r, col);
	}
}

// A raised panel: drop shadow, side wall, face (lit band at the top, darker lower part), inner rim, outline, lit edge.
// The shadow and wall take 3 pixels right and 4 down of the w x h given. face: hc.panel or a fill (the selection)
static void hu_panel(int x, int y, int w, int h, int c, unsigned cut, color_t face, color_t line, int lw)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON()) {
		bub_panel(x, y, w, h, face, line, lw);
		return;
	}
#endif
	bool sel = face != hc.panel, sm = hud_small();
	w -= sm ? 1 : 3;
	h -= sm ? 2 : 4;
	hu_fill(x + (sm ? 1 : 3), y + (sm ? 2 : 4), w, h, c, cut, hc.black);
	hu_fill(x + 1, y + (sm ? 1 : 2), w, h, c, cut, sel ? hc.wall : hc.wall_dim);
	int band = h / 7 < 3 ? 3 : h / 7, low = h * 3 / 5;
	hu_rows(x, y, w, h, c, cut, 0, band, sel ? hc.bright : hc.band);
	hu_rows(x, y, w, h, c, cut, band, low, face);
	hu_rows(x, y, w, h, c, cut, low, h, sel ? face : hc.deep);
	if (hu_camo_on && !sel) {	// one flat face under the blocks: the lit and shaded bands are camo colours
		hu_rows(x, y, w, h, c, cut, 0, h, face);
		hu_camo(x, y, w, h, c, cut);
	}
	if (!sel && w > 12 && h > 12)
		hu_edge(x + 3, y + 3, w - 6, h - 6, c > 3 ? c - 3 : 1, cut, hc.line);
	for (int k = 0; k < lw; k++)
		hu_edge(x + k, y + k, w - 2 * k, h - 2 * k, c > k ? c - k : 1, cut, line);
	int l0 = (cut & HU_TL) ? c : 2, r0 = (cut & HU_TR) ? c : 2;
	if (w - l0 - r0 - 2 > 0)
		gfx_fill(x + l0 + 1, y + lw, w - l0 - r0 - 2, 1, hc.bright);
}

// A corner bracket, the HUD's accent mark
static void hu_corner(int x, int y, int dx, int dy, int len, color_t col)
{
	if (BUB_ON())
		return;		// the HUD's accent marks: none on bubbles
	gfx_fill(dx > 0 ? x : x - len + 1, y, len, 2, col);
	gfx_fill(x - (dx > 0 ? 0 : 1), dy > 0 ? y : y - len + 1, 2, len, col);
}

static void hu_ruler(int x, int y, int w)
{
	if (BUB_ON()) {
		gfx_fill(x, y, w, 1, hc.line);	// a plain rule on bubbles
		return;
	}
	gfx_fill(x, y, w, 1, hc.line);
	for (int i = 0; i <= w; i += 8)
		gfx_fill(x + i, y, 1, i % 32 ? 3 : 6, hc.dim);
}

static void hu_tag(int x, int y, int w, int h, const char *word, color_t fill, color_t line, color_t ink)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON()) {
		bub_tag(x, y, w, h, word, fill, line, ink);
		return;
	}
#endif
	if (fill)
		hu_fill(x, y, w, h, hud_small() ? 2 : 4, HU_TR | HU_BL, fill);
	else
		hu_edge(x, y, w, h, hud_small() ? 2 : 4, HU_TR | HU_BL, line);
	hud_text(hs(11), x + w / 2, y + h / 2, word, ink, HC, w - (hud_small() ? 2 : 4));
}

static void hu_chev(int x, int cy, int h, color_t col)
{
	for (int n = 0; n < 2; n++)
		for (int k = 0; k <= h / 2; k++) {
			gfx_fill(x + n * 6 + k, cy - h / 2 + k, 2, 1, col);
			gfx_fill(x + n * 6 + k, cy + h / 2 - k, 2, 1, col);
		}
}

// ---- the round meter ------------------------------------------------------------------------------------------------

static const uint8_t hu_sin_q[91] = {
	0, 4, 9, 13, 18, 22, 27, 31, 35, 40, 44, 49, 53, 57, 62, 66, 70, 75, 79, 83, 87, 91, 96, 100, 104, 108, 112, 116,
	120, 124, 127, 131, 135, 139, 143, 146, 150, 153, 157, 160, 164, 167, 171, 174, 177, 180, 183, 186, 190, 192, 195,
	198, 201, 204, 206, 209, 211, 214, 216, 219, 221, 223, 225, 227, 229, 231, 233, 235, 236, 238, 240, 241, 243, 244,
	245, 246, 247, 248, 249, 250, 251, 252, 253, 253, 254, 254, 254, 255, 255, 255, 255 };

static int hu_sin(int deg)
{
	deg %= 360;
	if (deg < 0)
		deg += 360;
	if (deg <= 90)
		return hu_sin_q[deg];
	if (deg <= 180)
		return hu_sin_q[180 - deg];
	if (deg <= 270)
		return -hu_sin_q[deg - 180];
	return -hu_sin_q[360 - deg];
}
#define hu_cos(d)	hu_sin((d) + 90)

// n segments climb clockwise from the lower left around 270 degrees, lit of them in col
static void hu_ring(int cx, int cy, int r, int thick, int n, int lit, color_t col, bool ticks)
{
	int seg = 270 * 4 / n;	// quarter degrees
	for (int i = 0; i < n; i++) {
		color_t c = i < lit ? col : hc.line;
		int a0 = 135 * 4 + i * seg + 6, a1 = 135 * 4 + (i + 1) * seg - 6;
		for (int a = a0; a <= a1; a += 3) {
			int deg = a / 4, cs = hu_cos(deg), sn = hu_sin(deg);
			for (int k = r - thick + 1; k <= r; k++)
				gfx_pixel(cx + cs * k / 255, cy + sn * k / 255, c);
		}
	}
	if (ticks)
		for (int i = 0; i <= 10; i++) {
			int deg = 135 + i * 27, cs = hu_cos(deg), sn = hu_sin(deg);
			for (int k = r + 4; k <= r + 6; k++)
				gfx_pixel(cx + cs * k / 255, cy + sn * k / 255, hc.dim);
		}
	for (int deg = 0; deg < 360; deg += 2)
		gfx_pixel(cx + hu_cos(deg) * (r - thick - 3) / 255, cy + hu_sin(deg) * (r - thick - 3) / 255, hc.line);
}

// 0..20 lit segments for a received level (-125 .. -53 dBm); a reception with no level lights one
static int hu_level(int16_t dbm)
{
	if (dbm >= 0)
		return 1;
	int n = (dbm + 125) * 20 / 72;
	return n < 1 ? 1 : n > 20 ? 20 : n;
}

#include "hal_time.h"	// hal_millis: the satellite screens' rereads
// Capsule+: on a System Fusion channel in single watch, BACK opens WIRES-X (dual watch keeps BACK as A/B)
static bool hud_wx_key(const radio_view_t *v)
{
#if CONFIG_YSF && CONFIG_DUAL_WATCH
	return v->ch.mode == RADIO_MODE_YSF && !ui_st.dual.on && !ui_st.restricted;
#elif CONFIG_YSF
	return v->ch.mode == RADIO_MODE_YSF && !ui_st.restricted;
#else
	(void)v;
	return false;
#endif
}

#if CONFIG_YSF
// "WX <room>" for Home. Its own function, kept out of line: the node's view is only on the stack while it runs, not
// under the drawing calls that set the UI task's stack size
static __attribute__((noinline)) void hud_wx_room(sbuf_t *b)
{
	radio_ysf_wx_view_t wx;
	ui_svc_ysf_wx_info(&wx);
	sb_str(b, "WX ");
	if (wx.name[0])
		sb_str(b, wx.name);
	else
		sb_u32(b, wx.room, 5);
}
#endif

static bool hud_ring_on;	// Settings > Display > Transmit timer ring (set by hud_strip, which every screen draws first)

// The signal meter with its reading in the middle: the S unit and dBm, TX and the power level, or "--". With the
// transmit timer ring on, while transmitting the ring runs down to the time-out and the middle shows the time left
static void hu_signal(int cx, int cy, int r, int thick, bool tx, bool rx, int16_t dbm, const char *power, bool big)
{
	static char su[8], db[16];
	sbuf_t b;
	const radio_view_t *tv = ui_view();
	if (tx && hud_ring_on && tv->state == RS_TX) {
		uint32_t el = tv->tx_elapsed_ms / 1000u, tot = tv->tot_s;
		uint32_t left = tot ? (el < tot ? tot - el : 0) : el;	// no time-out: the time on air counts up
		int lit = tot ? (int)((left * 20u + tot - 1u) / tot) : 20;
		hu_ring(cx, cy, r, thick, 20, lit, left <= 10u && tot ? hc.amber : hc.tx, big);
		int in = 2 * (r - thick - (hud_small() ? 1 : 4));
		sb_init(&b, su, sizeof su);
		if (big)
			sb_mmss(&b, left);
		else if (left < 100u)	// a small meter: the seconds alone, or whole minutes
			sb_u32(&b, left, 1);
		else {
			sb_u32(&b, left / 60u, 1);
			sb_chr(&b, 'M');
		}
		hud_text(hs(14), cx, cy - (big ? 6 : 0), su, hc.tx, HC, in);
		if (big)
			hud_text(hs(11), cx, cy + 8, tot ? HUD_ES("LEFT", "QUEDA") : HUD_ES("ON AIR", "AL AIRE"), hc.dim, HC, in);
		if (big)
			hud_text(hs(11), cx, cy + r - 2, HUD_ES("TX TIMER", "TIEMPO TX"), hc.dim, HC, 2 * r);
		return;
	}
	hu_ring(cx, cy, r, thick, 20, tx ? 20 : rx ? hu_level(dbm) : 0, tx ? hc.tx : hc.rx, big);
	int in = 2 * (r - thick - (hud_small() ? 1 : 4));
	if (tx) {
		hud_text(hs(14), cx, cy - (big ? 6 : 0), "TX", hc.tx, HC, in);
		if (big && power != NULL && power[0])
			hud_text(hs(11), cx, cy + 8, power, hc.dim, HC, in);
	} else if (rx && dbm < 0) {
		int32_t s = dbm >= -93 ? 9 : 9 - (-93 - dbm + 3) / 6;
		sb_init(&b, su, sizeof su);
		sb_chr(&b, 'S');
		sb_u32(&b, (uint32_t)(s < 0 ? 0 : s), 1);
		hud_text(hs(14), cx, cy - (big ? 6 : 0), su, hc.white, HC, in);
		if (big) {
			sb_init(&b, db, sizeof db);
			sb_i32(&b, dbm);
			if (!BUB_ON())	// the Bubble look's lettering has room for the number alone
				sb_str(&b, " DBM");
			hud_text(hs(11), cx, cy + 8, db, hc.dim, HC, in);
		}
	} else {
		hud_text(hs(14), cx, cy - (big ? 6 : 0), "--", hc.dim, HC, in);
	}
	if (big)
		hud_text(hs(11), cx, cy + r - 2, HUD_ES("SIGNAL", "NIVEL"), hc.dim, HC, 2 * r);
}

// ---- the status strip and the key bar -------------------------------------------------------------------------------

#define HUD_PAD		(hud_small() ? 1 : 3)	// panels' margin at the screen edge
#define HUD_STRIP_H	(hud_small() ? 14 : 32)
#define HUD_BODY_Y	(HUD_PAD + HUD_STRIP_H + (hud_small() ? 2 : 4))
#define HUD_BAR_H	(hud_small() ? 13 : 30)
#define HUD_BAR_Y	(gfx_height() - HUD_BAR_H - HUD_PAD)

static void hud_strip(const radio_view_t *v, const ui_state_t *s)
{
	hud_ring_on = s->tx_ring;
#if CONFIG_UI_BUBBLE
	if (BUB_ON()) {
		bub_strip(v, s);
		return;
	}
#endif
	ui_strip_draws++;
	int w = gfx_width(), cy = HUD_PAD + HUD_STRIP_H / 2 - 1;
	bool sm = hud_small();
	hu_panel(HUD_PAD, HUD_PAD, w - 2 * HUD_PAD, HUD_STRIP_H, sm ? 4 : 8, HU_TL | HU_BR, hc.panel, hc.dim, 1);
	radio_state_t st = v->state;
	if (st == RS_IDLE && v->monitor && v->ch.mode != RADIO_MODE_DMR)
		st = RS_RX;
	const char *word = TR(TOP_STATE_IDLE, "IDLE");
	color_t fill = 0, ink = hc.prim;
	if (st == RS_IDLE && s->scanning)
		word = HUD_ES("SCAN", "SCAN");
	if (st == RS_RX) {
		word = "RX";
		fill = hc.rx;
		ink = hc.ink;
	} else if (st == RS_TX) {
		word = "TX";
		fill = hc.tx;
		ink = hc.white;
	} else if (st == RS_TX_DENIED) {
		word = HUD_ES("NO TX", "SIN TX");
		fill = hc.amber;
		ink = hc.ink;
	}
#if CONFIG_DUAL_WATCH
	if (st == RS_IDLE && s->dual.on && s->dual.rx != UI_DUAL_NONE) {
		word = "RX";
		fill = hc.rx;
		ink = hc.ink;
	}
#endif
	int px = HUD_PAD + (sm ? 3 : 7);
	int tagw = (st == RS_TX_DENIED ? (sm ? 46 : 66) : sm ? 36 : 50) + (HUD_ACCENTS ? (sm ? 10 : 8) : 0);		// "NO TX" is the widest
	hu_tag(px, cy - (sm ? 5 : 9), tagw, sm ? 11 : 18, word, fill, hc.prim, ink);
	int x = px + tagw + (sm ? 4 : 8);
	// right, right to left: the battery, the signal bars
	int rx = w - HUD_PAD - 10;
	if (!s->no_battery) {
		uint8_t low = s->low_batt_pct ? s->low_batt_pct : 15;
		color_t bc = s->battery_pct <= low ? hc.amber : hc.prim;
		int bw = sm ? 15 : 26, bh = sm ? 8 : 14;
		rx -= bw + 2;
		hu_edge(rx, cy - bh / 2, bw, bh, 1, 0, bc);
		gfx_fill(rx + bw, sm ? cy - 2 : cy - 3, 2, sm ? 4 : 6, bc);
		int fw = (bw - 4) * s->battery_pct / 100;
		if (fw > 0)
			gfx_fill(rx + 2, cy - bh / 2 + 2, fw, bh - 4, bc);
		rx -= sm ? 4 : 8;
	}
	rx -= sm ? 12 : 20;
	uint8_t bars = rssi_bars(meter_dbm(v->rssi_dbm, v));
	for (int i = 0; i < 4; i++) {
		int bh = sm ? 2 + i * 2 : 4 + i * 4;
		gfx_fill(rx + i * (sm ? 3 : 5), cy + (sm ? 4 : 7) - bh, sm ? 2 : 3, bh, i < bars ? hc.prim : hc.line);
	}
	int room = rx - (sm ? 3 : 6);
	bool mon = false;	// digital monitor on: DMON, amber, in place of DMR
#if CONFIG_DMR
	mon = v->ch.mode == RADIO_MODE_DMR && v->dmr.hear_all;
#endif
	x += hud_text(hs(14), x, cy, mon ? "DMON" : mode_word(v), mon ? hc.amber : hc.white, HL, room - x) + (sm ? 4 : 8);
	if (s->locked && x + 30 < room)
		x += hud_text(hs(11), x, cy, HUD_ES("LOCK", "BLQ"), hc.amber, HL, room - x) + 6;
	if (s->unread && x + 20 < room) {
		char m[6];
		sbuf_t b;
		sb_init(&b, m, sizeof m);
		sb_chr(&b, 'M');
		sb_u32(&b, s->unread > 9 ? 9 : s->unread, 1);
		hud_text(hs(11), x, cy, m, hc.amber, HL, room - x);
	}
}

// The key bar: the left and right keys' words and an optional middle text; a toast takes the bar over
static void hud_bar(const ui_state_t *s, const char *left, const char *mid, const char *right)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON()) {
		bub_bar(s, left, mid, right);
		return;
	}
#endif
	int w = gfx_width(), y = HUD_BAR_Y, cy = y + HUD_BAR_H / 2 - 2;
	ui_hint_draws++;
	if (s->toast != NULL) {
		static char up[64];
		hud_upper(up, sizeof up, s->toast);
		hu_panel(HUD_PAD, y, w - 2 * HUD_PAD, HUD_BAR_H, hud_small() ? 4 : 8, HU_TL | HU_BR, hc.prim, hc.bright, 1);
		hud_text(hs(14), w / 2, cy, up, hc.ink, HC, w - 24);
		return;
	}
	int m = hud_small() ? 6 : 14;
	hu_panel(HUD_PAD, y, w - 2 * HUD_PAD, HUD_BAR_H, hud_small() ? 4 : 8, HU_TL | HU_BR, hc.panel, hc.prim, 1);
	int lw = hud_text(hs(18), m, cy, left, hc.bright, HL, w / 3);
	int rw = hud_text(hs(18), w - m - 3, cy, right, hc.bright, HR, w / 3);
	if (mid != NULL && mid[0])
		hud_text(hs(11), (m + lw + w - m - 3 - rw) / 2, cy, mid, hc.dim, HC, w - 2 * m - 3 - lw - rw - 12);
}

// A screen's title band: a chevron, the name, and a note on the right (NULL: none). Returns the y below it
static int hud_title(int y, const char *name, const char *right, color_t rcol)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON())
		return bub_title(y, name, right, rcol);
#endif
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	if (hud_small()) {
		hu_panel(x0, y, bw, 12, 4, HU_TL | HU_BR, hc.panel, hc.prim, 1);
		hu_chev(x0 + 4, y + 5, 5, hc.prim);
		int rw = right != NULL && right[0] ? hud_text(9, x0 + bw - 4, y + 5, right, rcol, HR, 76) + 5 : 0;
		hud_text(9, x0 + 12, y + 5, name, hc.white, HL, bw - 15 - rw);
		return y + 14;
	}
	hu_panel(x0, y, bw, 24, 8, HU_TL | HU_BR, hc.panel, hc.prim, 1);
	hu_chev(x0 + 7, y + 10, 10, hc.prim);
	int rw = right != NULL && right[0] ? hud_text(11, x0 + bw - 12, y + 11, right, rcol, HR, 90) + 8 : 0;
	hud_text(11, x0 + 22, y + 11, name, hc.white, HL, bw - 34 - rw);
	return y + 27;
}

// Two bracketed soft keys, the left amber and the right cyan (a toast takes the bar as in hud_bar)
static void hud_keys(const ui_state_t *s, const char *left, const char *right)
{
	if (s->restricted && ui_frame()->scr == SCR_HOME) {	// Restricted Mode: OK opens Favorites, hold OK to unlock
		left = "FAVS";
		right = HUD_ES("LOCKED", "BLOQUEADO");
	}
#if CONFIG_UI_BUBBLE
	if (BUB_ON()) {
		bub_bar(s, left, "", right);
		return;
	}
#endif
	if (s->toast != NULL) {
		hud_bar(s, "", NULL, "");
		return;
	}
	ui_hint_draws++;
	int w = gfx_width(), y = HUD_BAR_Y, kw = (w - 2 * HUD_PAD - (hud_small() ? 26 : 30)) / 2, cy = y + HUD_BAR_H / 2 - (hud_small() ? 0 : 2);
	static char t[24];
	const char *word[2] = { left, right };
	for (int k = 0; k < 2; k++) {
		color_t c = k ? hc.prim : hc.amber;
		int x = k ? w - HUD_PAD - kw - 3 : HUD_PAD;
		if (!word[k][0])
			continue;
		hu_panel(x, y, kw + 3, HUD_BAR_H, hud_small() ? 4 : 8, k ? HU_TR | HU_BL : HU_TL | HU_BR, hc.panel, c, 1);
		if (hud_small()) {
			hud_text(9, x + (kw + 3) / 2, cy, word[k], c, HC, kw - 2);
			continue;
		}
		sbuf_t b;
		sb_init(&b, t, sizeof t);
		bool tight = strlen(word[k]) > 4;	// "[CLOSE]" stays at the full size where "[ CLOSE ]" would shrink
		sb_str(&b, tight ? "[" : "[ ");
		sb_str(&b, word[k]);
		sb_str(&b, tight ? "]" : " ]");
		hud_text(hs(14), x + kw / 2, cy, t, c, HC, kw - 8);
	}
}


#include "hud_flags.inc"

// ---- Home -----------------------------------------------------------------------------------------------------------

// A database or contact text "CALL NAME CITY STATE COUNTRY" split: the call sign (or the whole text, or the ID), the
// first name and where they are
static void hud_split_caller(const char *text, uint32_t id, char *call, size_t cn, char *name, size_t nn, char *loc,
			     size_t ln)
{
	call[0] = name[0] = loc[0] = 0;
	const char *p = text;
	while (*p == ' ')
		p++;
	const char *st = p;
	bool letter = false, digit = false;
	while (*p && *p != ' ') {
		char c = *p++;
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
			letter = true;
		else if (c >= '0' && c <= '9')
			digit = true;
		else if (c != '/') {
			letter = false;
			break;
		}
	}
	sbuf_t b;
	if (letter && digit && (size_t)(p - st) < cn) {
		char tmp[24];
		size_t n = (size_t)(p - st);
		memcpy(tmp, st, n);
		tmp[n] = 0;
		hud_upper(call, cn, tmp);
		while (*p == ' ')
			p++;
		static char rest[64];
		hud_upper(rest, sizeof rest, p);
		char *sp = strchr(rest, ' ');
		if (sp != NULL) {
			*sp++ = 0;
			while (*sp == ' ')
				sp++;
			str_copy(loc, ln, sp);
		}
		str_copy(name, nn, rest);
	} else if (text[0]) {
		hud_upper(call, cn, text);
	} else {
		sb_init(&b, call, cn);
		sb_u32(&b, id, 1);
	}
}

// "45S", "3M": how long ago
static void hud_age(char *out, size_t cap, uint32_t ms)
{
	uint32_t sec = ms / 1000u, n = sec;
	char unit = 'S';
	if (sec >= 86400u) { n = sec / 86400u; unit = 'D'; }
	else if (sec >= 3600u) { n = sec / 3600u; unit = 'H'; }
	else if (sec >= 60u) { n = sec / 60u; unit = 'M'; }
	sbuf_t b;
	sb_init(&b, out, cap);
	sb_u32(&b, n, 1);
	sb_chr(&b, unit);
}

// The database's whole text for a caller ("CALL NAME CITY STATE COUNTRY"): the radio view's name is cut short, which
// loses the place. Looked up once a caller (a flash read)
extern bool dmr_iddb_lookup(uint32_t id, char *out, size_t len) __attribute__((weak));
// Capsule+: System Fusion, D-STAR and M17 (from Capsule). The talk target (l1), the mode's own detail (l2) and the
// call sign heard, with D-STAR's slow-data message in note. True while a call is being received
static bool hud_air_mode(int mode)	// the digital modes hud_air_lines reads
{
	return mode == RADIO_MODE_YSF || mode == RADIO_MODE_DSTAR || mode == RADIO_MODE_M17 || mode == RADIO_MODE_P25 ||
	       mode == RADIO_MODE_NXDN;
}

static __attribute__((unused)) void hud_trim_copy(char *dst, size_t cap, const char *src)	// a D-STAR call sign is padded with spaces
{
	str_copy(dst, cap, src);
	for (size_t n = strlen(dst); n > 0 && dst[n - 1] == ' '; n--)
		dst[n - 1] = 0;
}

static __attribute__((unused)) bool hud_air_lines(const radio_view_t *v, char *l1, size_t n1, char *l2, size_t n2,
						 char *call, size_t cn, char *note, size_t nn)
{
	sbuf_t b;
	bool live = false;
	(void)b, (void)l1, (void)n1, (void)l2, (void)n2, (void)call, (void)cn, (void)note, (void)nn;
	switch (v->ch.mode) {
#if CONFIG_P25 || CONFIG_NXDN
	// P25 and NXDN: the caller is the name the radio has for them, else their ID; an encrypted call that isn't played
	// says so where the name goes
#if CONFIG_P25
	case RADIO_MODE_P25:
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
#endif
	{
		uint32_t src = 0, dst = 0;
		bool unit = false, locked = false;
#if CONFIG_P25
		if (v->ch.mode == RADIO_MODE_P25) {
			live = v->state == RS_RX && (v->p25.flags & RADIO_P25_RX) != 0;
			unit = (v->p25.flags & (live ? RADIO_P25_UNIT : RADIO_P25_TALK_UNIT)) != 0;
			src = v->p25.src;
			dst = live ? v->p25.dst : v->p25.talk;
			locked = (v->p25.flags & RADIO_P25_ENC) && !(v->p25.flags & RADIO_P25_PLAYED);
			sb_init(&b, l2, n2);
			sb_str(&b, "NAC ");
			sb_hex(&b, live ? v->p25.nac : v->p25.tx_nac, 3);
		}
#endif
#if CONFIG_NXDN
		if (v->ch.mode == RADIO_MODE_NXDN) {
			live = v->state == RS_RX && (v->nxdn.flags & RADIO_NXDN_RX) != 0;
			unit = (v->nxdn.flags & RADIO_NXDN_UNIT) != 0;
			src = v->nxdn.src;
			dst = v->nxdn.dst;
			locked = (v->nxdn.flags & RADIO_NXDN_ENC) && !(v->nxdn.flags & RADIO_NXDN_PLAYED);
			sb_init(&b, l2, n2);
			sb_str(&b, "RAN ");
			sb_u32(&b, live ? v->nxdn.ran : v->nxdn.tx_ran, 1);
		}
#endif
		sb_init(&b, l1, n1);
#if CONFIG_NXDN
		if (v->ch.mode == RADIO_MODE_NXDN && !live)
			sb_nxdn_talk(&b, v);
		else
#endif
		{
			sb_str(&b, unit ? "ID " : "TG ");
			if (live && v->air_dst_name[0] && !ui_name_is_id(v->air_dst_name, dst, unit))
				sb_str(&b, v->air_dst_name);
			else
				sb_u32(&b, dst, 1);
		}
		if (live) {
			char loc[24];
			if (v->air_src_name[0])
				hud_split_caller(v->air_src_name, src, call, cn, note, nn, loc, sizeof loc);
			else if (src != 0) {
				sb_init(&b, call, cn);
				sb_u32(&b, src, 1);
			}
			if (locked)
				str_copy(note, nn, HUD_ES("ENCRYPTED", "CIFRADO"));
			live = call[0] != 0;
		}
		break;
	}
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF:
		live = (v->ysf.flags & RADIO_YSF_RX) && v->ysf.src[0];
		hud_trim_copy(l1, n1, live && v->ysf.dest[0] ? v->ysf.dest : v->ysf.talk);
		sb_init(&b, l2, n2);
		if (!live && v->ysf.wx_state == RADIO_WX_LINKED) {	// WIRES-X: the room the node is in
			hud_wx_room(&b);
		} else {
			sb_str(&b, "DG-ID ");
			sb_u32(&b, live ? v->ysf.dgid : v->ysf.tx_dgid, 2);
		}
		if (live)
			hud_trim_copy(call, cn, v->ysf.src);
		break;
#endif
#if CONFIG_DSTAR
	case RADIO_MODE_DSTAR:
		live = v->dstar.rx && v->dstar.source[0];
		hud_trim_copy(l1, n1, v->dstar.destination[0] ? v->dstar.destination : "CQCQCQ");
		str_copy(l2, n2, "DV");
		if (live) {
			hud_trim_copy(call, cn, v->dstar.source);
			hud_trim_copy(note, nn, v->dstar.message);
		}
		break;
#endif
#if CONFIG_M17
	case RADIO_MODE_M17:
		live = (v->m17.flags & RADIO_M17_RX) && v->m17.src[0];
		hud_trim_copy(l1, n1, live && v->m17.dst[0] ? v->m17.dst : v->m17.talk);
		sb_init(&b, l2, n2);
		sb_str(&b, "CAN ");
		sb_u32(&b, live ? v->m17.can : v->m17.tx_can, 1);
		if (live)
			hud_trim_copy(call, cn, v->m17.src);
		break;
#endif
	default:
		break;
	}
	return live;
}

static const char *hud_caller_text(uint32_t src, const char *fallback)
{
	static uint32_t last;
	static char text[DMR_IDDB_TEXT_MAX + 1];
	static bool found;
	if (src != last) {
		last = src;
		found = dmr_iddb_lookup != NULL && dmr_iddb_lookup(src, text, sizeof text) && text[0];
	}
	// a codeplug contact's own name comes first, as the radio's view has it
	if (fallback[0] && (!found || strncmp(fallback, text, strlen(fallback)) != 0))
		return fallback;
	return found ? text : fallback;
}

// Where Home's own layout gives way to the stock screen: states with warnings or detail it has no room for
static bool hud_home_ok(const radio_view_t *v)
{
	if (v->hotspot || v->state == RS_TX_DENIED)
		return false;
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR && v->state == RS_RX && v->dmr.call.emergency)
		return false;
#endif
	return true;
}

// A place on up to two lines of up to px, the second taking what doesn't fit on the first (split at a space): the
// largest face both lines fit in. Returns the lines used
static int hud_text2(int px, int x, int cy, int gap, const char *str, color_t c, int max_w)
{
	static char a[48];
	if (str == NULL || !str[0])
		return 0;
	for (int f = hud_face(px); f >= 0; f--) {
		const hud_face_t *fc = &hud_faces[f];
		if (hud_sw(fc, str) <= max_w) {
			hud_text(fc->px, x, cy, str, c, HL, max_w);
			return 1;
		}
		str_copy(a, sizeof a, str);
		int cut = -1;
		for (int k = 0; a[k]; k++) {
			if (a[k] != ' ')
				continue;
			a[k] = 0;
			bool fits = hud_sw(fc, a) <= max_w;
			a[k] = ' ';
			if (!fits)
				break;
			cut = k;
		}
		if (cut < 0 || (hud_sw(fc, a + cut + 1) > max_w && f > 0))
			continue;
		a[cut] = 0;
		hud_text(fc->px, x, cy, a, c, HL, max_w);
		hud_text(fc->px, x, cy + gap, a + cut + 1, c, HL, max_w);
		return 2;
	}
	hud_text(px, x, cy, str, c, HL, max_w);
	return 1;
}

static void hud_alias_fill(uint32_t src, char *call, size_t cn, char *name, size_t nn, char *loc, size_t ln);
static uint32_t hud_pane_src(int pane);

// DMR voice playing with no caller: nothing on the air named it (digital monitor on a repeater with restricted access)
#define HUD_SRC_UNKNOWN	0xFFFFFFFFu
static bool hud_unknown(const radio_view_t *v)
{
#if CONFIG_DMR
	return v->ch.mode == RADIO_MODE_DMR && v->state == RS_RX && v->dmr.active && v->dmr.state == RDMR_RX &&
	       !v->dmr.call.src;
#else
	(void)v;
	return false;
#endif
}

// Capsule+: two scratch lines shared by Home, the dual watch panes and the Quick tiles (one screen is drawn at a time;
// main RAM on the DM-32UV is short)
static char hud_wa[64], hud_wb[64];

static void hud_home_single(const radio_view_t *v, const ui_state_t *s)
{
	int w = gfx_width();
	static char opt[20], fl[24], l1[48], l2[24];
	static char call[24], name[32], loc[40];
	sbuf_t b;
	bool tx = v->state == RS_TX, data = tx && sending_data(v);
	bool analog = v->ch.mode == RADIO_MODE_FM, live = false;
	call[0] = name[0] = loc[0] = l1[0] = l2[0] = 0;

	// the talk target (l1), the slot and color code (l2), the caller
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR) {
		live = v->state == RS_RX && v->dmr.active && (v->dmr.state == RDMR_RX || v->dmr.state == RDMR_RX_OTHER) &&
		       v->dmr.call.src;
		sb_init(&b, l1, sizeof l1);
		if (live)
			sb_target(&b, v->dmr.call.dst, !v->dmr.call.group, v->dmr.call.dst_name);
		else
			sb_target(&b, v->dmr.target_id, v->dmr.target_private, v->dmr.target_name);
		sb_init(&b, l2, sizeof l2);
		sb_str(&b, "TS");
		sb_u32(&b, live && v->dmr.rx_ts ? v->dmr.rx_ts : v->dmr.ts, 1);
		sb_str(&b, " CC");
		sb_u32(&b, live ? v->dmr.rx_cc : v->dmr.cc, 1);
		if (live)
			hud_split_caller(hud_caller_text(v->dmr.call.src, v->dmr.call.src_name), v->dmr.call.src, call,
					 sizeof call, name, sizeof name, loc, sizeof loc);
	}
#endif
	if (hud_air_mode(v->ch.mode))
		live = hud_air_lines(v, l1, sizeof l1, l2, sizeof l2, call, sizeof call, name, sizeof name);
	if (analog) {
		sb_init(&b, l1, sizeof l1);
		sb_str(&b, v->ch.bw == RADIO_BW_25K ? "25K" : "12.5K");
		if (v->ch.tx_tone.type != TONE_NONE) {
			sb_str(&b, " T");
			sb_tone(&b, &v->ch.tx_tone);
		}
		if (v->ch.rx_tone.type != TONE_NONE) {
			sb_str(&b, " R");
			sb_tone(&b, &v->ch.rx_tone);
		}
	}
	bool rxing = v->state == RS_RX || (v->monitor && analog);
	bool busy = tx || live;

	hud_clear();
	hud_strip(v, s);

	// ---- the top window
	int x0 = HUD_PAD, ww = w - 2 * HUD_PAD, y0 = HUD_BODY_Y + 2, wh = 166;
	color_t edge = tx ? hc.tx : rxing ? hc.rx : hc.amber;	// the channel in use, framed in amber
	hu_panel(x0, y0, ww, wh, 14, HU_TL | HU_BR, hc.panel, edge, 2);
	hu_corner(x0 + ww - 5, y0, -1, 1, 22, edge);
	hu_corner(x0, y0 + wh - 8, 1, -1, 22, edge);
	int ix = x0 + 12, iw = ww - 27, cy = y0 + 15;
	int nx = ix;
	if (!v->vfo && v->channel_number && s->home_ch_number) {	// Settings > Display > Channel number on Home
		sb_init(&b, opt, sizeof opt);
		sb_str(&b, HUD_ES("CH ", "CH "));
		sb_u32(&b, v->channel_number, 1);
		int tw = hud_sw(&hud_faces[hud_face_lo()], opt) + 12;
		if (tw < 40)
			tw = 40;
		hu_tag(ix, cy - 8, tw, 16, opt, hc.prim, 0, hc.ink);
		nx += tw + 6;
	}
	if (s->entry)
		home_entry_text(s, hud_wa, sizeof hud_wa);
	else if (v->vfo)
		str_copy(hud_wa, sizeof hud_wa, "VFO");
	else
		str_copy(hud_wa, sizeof hud_wa, v->ch.name);
	hud_upper(hud_wb, sizeof hud_wb, hud_wa);
	int sw = 54, sx = ix + iw - sw;
	if (tx)
		hu_tag(sx, cy - 8, sw, 16, "TX", hc.tx, 0, hc.white);
	else if (rxing)
		hu_tag(sx, cy - 8, sw, 16, "RX", hc.rx, 0, hc.ink);
	else
		hu_tag(sx, cy - 8, sw, 16, s->scanning ? HUD_ES("SCAN", "SCAN") : HUD_ES("STBY", "ESP"), 0, hc.dim, hc.dim);
	hud_text(14, nx, cy, hud_wb, hc.white, HL, sx - 6 - nx);
	hu_ruler(ix, y0 + 31, iw);

	int ly = y0 + 46;
	if (tx) {
		hud_text(11, ix, ly, HUD_ES("TRANSMITTING", "TRANSMITIENDO"), hc.tx, HL, iw);
		hud_upper(hud_wb, sizeof hud_wb, data ? TR(STATE_SENDING, "SENDING") : TR(STATE_TALKING, "TALKING"));
		hud_text(24, ix, ly + 22, hud_wb, hc.tx, HL, iw);
		hud_upper(hud_wb, sizeof hud_wb, l1);
		hud_text(18, ix, ly + 50, hud_wb, hc.white, HL, iw);
		hud_text(14, ix, ly + 70, analog ? "" : l2, hc.dim, HL, iw);
	} else if (hud_unknown(v)) {
		hud_text(11, ix, ly, HUD_ES("RECEIVING", "RECIBIENDO"), hc.rx, HL, iw);
		hud_text(24, ix, ly + 22, HUD_ES("UNKNOWN", "ESTACI\xD3N"), hc.rx, HL, iw);
		hud_text(18, ix, ly + 48, HUD_ES("CALLER", "DESCONOCIDA"), hc.rx, HL, iw);
		hud_text(14, ix, ly + 74, HUD_ES("NO ID RECEIVED", "SIN ID RECIBIDO"), hc.dim, HL, iw);
	} else if (live) {
		// a DMR caller's flag beside the call sign, their country (a US caller's state) on the line above
		int fk = -1;
		const char *where = HUD_ES("RECEIVING", "RECIBIENDO");
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR) {
			fk = fl_of(v->dmr.call.src);
			if (fl_state(v->dmr.call.src) != NULL)
				where = fl_state(v->dmr.call.src);
			else if (fk >= 0 && fk < (int)FL_FLAGS)
				where = fl_name(fk);
		}
#endif
		hud_text(11, ix, ly, where, hc.rx, HL, iw / 2);
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR) {
			sb_init(&b, opt, sizeof opt);
			sb_str(&b, "ID ");
			sb_u32(&b, v->dmr.call.src, 1);
			hud_text(11, ix + iw, ly, opt, hc.dim, HR, iw / 2);
		}
#endif
		// a caller the database doesn't have: the name and place from their talker alias (as the Incoming RX window)
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR)
			hud_alias_fill(v->dmr.call.src, call, sizeof call, name, sizeof name, loc, sizeof loc);
#endif
		hud_text(30, ix, ly + 20, call, hc.rx, HL, iw);
		bool id_only = call[0] >= '0' && call[0] <= '9' && !name[0];
		hud_text(18, ix, ly + 44, id_only ? HUD_ES("NOT IN DATABASE", "SIN REGISTRO") : name, id_only ? hc.dim : hc.white, HL, iw);
		// the place, in white on hud_wb to two lines, after the flag or else an amber marker
		int px = 0;
		if (fk >= 0) {
			hud_flag(fk, ix, ly + 57, 21, 14);
			px = 26;
		} else if (loc[0]) {
			hu_chev(ix, ly + 63, 6, hc.amber);
			px = 11;
		}
		if (hud_air_mode(v->ch.mode)) {	// no location on these: who they called, and the NAC or RAN
			hud_upper(hud_wb, sizeof hud_wb, l1);
			hud_text(18, ix, ly + 66, hud_wb, hc.white, HL, iw);
		} else if (loc[0])
			hud_text2(14, ix + px, ly + 63, 15, loc, hc.white, iw - px);
		else
			hud_text(11, ix + px, ly + 63, fk >= 0 ? HUD_ES("NO LOCATION", "SIN UBICACI\xD3N") : HUD_ES("LOCATION NOT KNOWN", "UBICACI\xD3N DESCONOCIDA"), hc.line, HL, iw - px);
	} else {
		hud_text(11, ix, ly, rxing ? HUD_ES("RECEIVING", "RECIBIENDO") : s->scanning ? HUD_ES("SCANNING", "BUSCANDO") : HUD_ES("LISTENING", "ESCUCHA"), rxing ? hc.rx : hc.prim,
			 HL, iw / 2);
		if (!analog)
			hud_text(11, ix + iw, ly, l2, hc.dim, HR, iw / 2);
#if CONFIG_MDC1200
		else if (rxing && mdc_channel(v) && v->mdc.source != 0) {	// the caller's MDC-1200 ID, once its burst is heard
			sb_init(&b, opt, sizeof opt);
			sb_str(&b, "ID ");
			sb_mdc_id(&b, v->mdc.source);
			hud_text(14, ix + iw, ly, opt, hc.rx, HR, iw / 2);
		}
#endif
		static char big[48], sub[48];
		hud_upper(big, sizeof big, hud_wb);
		hud_upper(sub, sizeof sub, l1);
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR && v->dmr.target_id) {
			sb_init(&b, big, sizeof big);
			sb_str(&b, v->dmr.target_private ? "PC " : "TG ");
			sb_u32(&b, v->dmr.target_id, 1);
			hud_upper(sub, sizeof sub, ui_name_is_id(v->dmr.target_name, v->dmr.target_id, v->dmr.target_private) ?
				  "" : v->dmr.target_name);
		}
#endif
		hud_text(30, ix, ly + 22, big, rxing ? hc.rx : hc.white, HL, iw);
		hud_text(18, ix, ly + 50, sub, hc.prim, HL, iw);
		hud_text(11, ix, ly + 70, v->vfo ? "" : v->zone_name, hc.dim, HL, iw);
	}
	// foot: the frequency, and the power level at the right
	gfx_fill(ix, y0 + wh - 32, iw, 1, hc.line);
	int fy = y0 + wh - 19;
	uint32_t hz = tx && v->ch.tx_hz ? v->ch.tx_hz : v->ch.rx_hz;
	sb_init(&b, fl, sizeof fl);
	sb_freq(&b, hz);
	int pw = 0;
	if (!data && v->ch.tx_hz) {
		const char *pn = ui_power_name(v->power, v->ch.tx_hz);
		if (pn != NULL && pn[0])
			pw = hud_text(14, ix + iw, fy, pn, tx ? hc.tx : hc.amber, HR, 60) + 10;
	}
	int lx = hud_text(11, ix, fy, tx ? "TX" : "RX", hc.dim, HL, 40) + 6;
	int fw = hud_text(18, ix + lx, fy, fl, tx ? hc.tx : hc.prim, HL, iw - lx - pw);
	if (lx + fw + 5 + hud_sw(&hud_faces[hud_face_lo()], "MHZ") <= iw - pw)
		hud_text(11, ix + lx + fw + 5, fy, "MHZ", hc.dim, HL, 40);

	// ---- the bottom windows
	int by = y0 + wh + 2, bh = HUD_BAR_Y - 2 - by;
	int lw = ww * 62 / 100, rx0 = x0 + lw + 3, rw = ww - lw - 3;
	hu_panel(x0, by, lw, bh, 10, HU_TR | HU_BL, hc.panel, hc.dim, 1);
	int bx = x0 + 9, bw = lw - 21, bly = by + bh - 14;	// bly: the bottom line, clear of the panel's edge
	if (busy) {
		hu_chev(bx, by + 15, 10, hc.amber);
		hud_upper(hud_wb, sizeof hud_wb, l1);
		hud_text(18, bx + 18, by + 15, hud_wb, hc.white, HL, bw - 18);
		hud_text(11, bx, bly - 21, analog ? "" : l2, hc.dim, HL, bw);
		gfx_fill(bx, bly - 11, bw, 1, hc.line);
		uint32_t secs = tx ? v->tx_elapsed_ms / 1000u : 0;
#if CONFIG_DMR
		if (!tx && v->ch.mode == RADIO_MODE_DMR)
			secs = v->dmr.call_ms / 1000u;
#endif
		sb_init(&b, opt, sizeof opt);
		sb_mmss(&b, secs);
		hud_text(11, bx, bly, HUD_ES("TIME", "HORA"), hc.dim, HL, bw / 2);
		hud_text(14, bx + bw, bly, opt, tx ? hc.tx : hc.rx, HR, bw / 2);
	} else {
		hud_text(11, bx, by + 10, HUD_ES("LAST HEARD", "\xDALTIMO O\xCD" "DO"), hc.prim, HL, bw);
		bool any = false;
#if CONFIG_MDC1200
		// an MDC-1200 channel: the last unit ID heard on it, and when
		if (mdc_channel(v) && v->mdc.last_ms != 0 && (int32_t)(s->now_ms - v->mdc.last_ms) >= 0) {
			sb_init(&b, opt, sizeof opt);
			sb_str(&b, "ID ");
			sb_mdc_id(&b, v->mdc.last_source);
			hud_text(18, bx, by + 10 + (bly - by - 10) * 35 / 100, opt, hc.white, HL, bw);
			hud_text(14, bx, by + 10 + (bly - by - 10) * 67 / 100, "MDC-1200", hc.dim, HL, bw);
			hud_age(opt, sizeof opt, s->now_ms - v->mdc.last_ms);	// opt again: the ID line is drawn
			hud_text(11, bx + bw, bly, opt, hc.dim, HR, bw / 2);
			any = true;
		}
#endif
#if CONFIG_DMR
		for (uint8_t i = 0; i < ui_recent_count() && !any; i++) {
			const ui_recent_t *r = ui_recent_get(i);
			if (!r || r->out)	// the list holds DMR calls
				continue;
			hud_split_caller(r->name, r->src, call, sizeof call, name, sizeof name, loc, sizeof loc);
			// four lines spread between the label and the bottom line (they ran past the panel's edge)
			hud_text(18, bx, by + 10 + (bly - by - 10) * 35 / 100, call, hc.white, HL, bw);
			hud_text(14, bx, by + 10 + (bly - by - 10) * 67 / 100, name, hc.white, HL, bw);
			sb_init(&b, opt, sizeof opt);
			sb_str(&b, r->group ? "TG " : "PC ");
			sb_u32(&b, r->dst, 1);
			static char age[16];
			hud_age(age, sizeof age, s->now_ms - r->ms);
			int aw = hud_text(11, bx + bw, bly, age, hc.dim, HR, bw / 2);
			hud_text(11, bx, bly, opt, hc.dim, HL, bw - aw - 6);
			any = true;
		}
#endif
		if (!any)
			hud_text(14, bx, by + 38, HUD_ES("NO CALLS YET", "NINGUNA"), hc.dim, HL, bw);
	}
	hu_panel(rx0, by, rw, bh, 10, HU_TL | HU_BR, hc.panel, hc.dim, 1);
	const char *pn = v->ch.tx_hz ? ui_power_name(v->power, v->ch.tx_hz) : "";
	int mr = ((bh - 4) < (rw - 3) ? (bh - 4) : (rw - 3)) / 2 - 9;
	hu_signal(rx0 + (rw - 3) / 2, by + (bh - 4) / 2 + 1, mr, 7, tx, rxing, v->rssi_dbm, pn, true);

	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), hud_wx_key(v) ? "WIRES-X" : "");
	ui_draw_banner(s);
}

// ---- dual watch -----------------------------------------------------------------------------------------------------
#if CONFIG_DUAL_WATCH
static void hud_dual_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph)
{
	const ui_dual_pane_t *p = &s->dual.pane[i];
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	bool sel = s->dual.sel == i, tx = sel && v->state == RS_TX, rx = !tx && p->rx;
	// the selected channel (the one PTT talks on) is framed in amber
	color_t edge = tx ? hc.tx : rx ? hc.rx : sel ? hc.amber : hc.line;
	hu_panel(x0, y, bw, ph, 12, i ? (HU_TR | HU_BL) : (HU_TL | HU_BR), hc.panel, edge, sel ? 2 : 1);
	if (sel) {
		if (i == 0)
			hu_corner(x0 + bw - 5, y, -1, 1, 18, tx || rx ? edge : hc.amber);
		else
			hu_corner(x0, y + ph - 8, 1, -1, 18, tx || rx ? edge : hc.amber);
	}
	static char call[24], name[32], loc[40], plain[HUD_ALT_MAX];
	sbuf_t b;
	int ix = x0 + 10, iw = bw - 23, cy = y + 14;
	const char *ab = i ? "B" : "A";
	if (tx)
		hu_tag(ix, cy - 8, 20, 16, ab, hc.tx, 0, hc.white);
	else if (rx)
		hu_tag(ix, cy - 8, 20, 16, ab, hc.rx, 0, hc.ink);
	else if (sel)
		hu_tag(ix, cy - 8, 20, 16, ab, hc.amber, 0, hc.ink);
	else
		hu_tag(ix, cy - 8, 20, 16, ab, 0, hc.dim, hc.dim);
	int nx = ix + 26;
	dual_name(s, i, hud_wa, sizeof hud_wa);
	hud_upper(hud_wb, sizeof hud_wb, hud_wa);
	int sw = 50, sx = ix + iw - sw;
	if (tx)
		hu_tag(sx, cy - 8, sw, 16, "TX", hc.tx, 0, hc.white);
	else if (rx)
		hu_tag(sx, cy - 8, sw, 16, "RX", hc.rx, 0, hc.ink);
	else
		hu_tag(sx, cy - 8, sw, 16, HUD_ES("STBY", "ESP"), 0, hc.dim, hc.dim);
	hud_text(14, nx, cy, hud_wb, sel ? hc.white : hc.dim, HL, sx - 6 - nx);
	int mw = 70, tw = iw - mw - 4;
	hu_ruler(ix, y + 29, tw);
	if (rx) {
		bool more;
		gfx_text_alt(p->caller, 0, plain, sizeof plain, &more);
		hud_split_caller(plain, 0, call, sizeof call, name, sizeof name, loc, sizeof loc);
		// the pane's text is short: the database's whole entry, or the talker alias, gives the place
		uint32_t src = hud_pane_src(i);
		if (src && !loc[0]) {
			static char c2[24], n2[32];
			hud_split_caller(hud_caller_text(src, ""), src, c2, sizeof c2, n2, sizeof n2, loc, sizeof loc);
			if (c2[0] && !(c2[0] >= '0' && c2[0] <= '9'))
				str_copy(call, sizeof call, c2);
			if (!name[0])
				str_copy(name, sizeof name, n2);
			hud_alias_fill(src, call, sizeof call, name, sizeof name, loc, sizeof loc);
		}
		hud_text(24, ix, y + 46, call, hc.rx, HL, tw);
		hud_text(14, ix, y + 68, name, hc.white, HL, tw);
	} else if (tx) {
		hud_upper(hud_wb, sizeof hud_wb, sending_data(v) ? TR(STATE_SENDING, "SENDING") : TR(STATE_TALKING, "TALKING"));
		hud_text(18, ix, y + 46, hud_wb, hc.tx, HL, tw);
		hud_upper(hud_wb, sizeof hud_wb, p->target);
		hud_text(14, ix, y + 68, hud_wb, hc.white, HL, tw);
	} else {
		hud_upper(hud_wb, sizeof hud_wb, p->target[0] ? p->target : p->detail);
		hud_text(18, ix, y + 46, hud_wb, sel ? hc.white : hc.dim, HL, tw);
		hud_upper(hud_wb, sizeof hud_wb, p->target[0] ? p->detail : p->zone);
		hud_text(11, ix, y + 66, hud_wb, hc.dim, HL, tw);
	}
	gfx_fill(ix, y + ph - 34, tw, 1, hc.line);
	if (rx && loc[0]) {
		// receiving: the caller's place on the foot, where the frequency is the rest of the time
		hu_chev(ix, y + ph - 21, 6, hc.amber);
		hud_text(14, ix + 11, y + ph - 21, loc, hc.white, HL, iw - 11);	// under the meter too
	} else {
		uint32_t hz = tx && v->ch.tx_hz ? v->ch.tx_hz : p->rx_hz;
		sb_init(&b, hud_wa, sizeof hud_wa);
		sb_freq(&b, hz);
		hud_text(14, ix, y + ph - 21, hud_wa, tx ? hc.tx : sel ? hc.prim : hc.dim, HL, tw * 2 / 3);
		hud_text(11, ix + tw, y + ph - 21, ui_mode_name(p->mode), hc.dim, HR, tw / 3);
	}
	hu_signal(ix + iw - mw / 2 + 2, y + 30 + (ph - 34) / 2 - (rx && loc[0] ? 6 : 0), 25, 5, tx, rx, p->rssi_dbm, "", false);
}

static void hud_home_dual(const radio_view_t *v, const ui_state_t *s)
{
	int top = HUD_BODY_Y + 2, bot = HUD_BAR_Y - 2;
	int ph = (bot - top) / 2;
	hud_clear();
	hud_strip(v, s);
	hud_dual_pane(v, s, 0, top, ph);
	hud_dual_pane(v, s, 1, top + ph, ph);
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), "A/B");
	ui_draw_banner(s);
}
#endif

// ---- Capsule+ state: the Command Center and the Incoming RX window ------------------------------------------------

// Home opens on the Command Center; key 1 goes to the radio screen and BACK comes back. In dual watch, and on the
// Command Center, a call opens the Incoming RX window over the screen: OK holds it open, BACK closes it, and it closes
// by itself 15 s after it opened (3 s after the call ends) unless held
#define HUD_POP_MS	15000u
#define HUD_POP_LINGER	3000u

static uint32_t hud_now_ms;	// the last tick's time (hud_tick)
static struct {
	bool cmd;		// Home shows the Command Center (else the radio screen)
	bool shown, held;	// the Incoming RX window
	uint8_t pane;		// the dual watch side that heard it (0 A, 1 B), 0xFF none
	uint32_t src, since, last;
	int16_t dbm;		// the call's level, for the window's meter
	bool live;
	bool buddy;		// the call heard is a buddy's: the window opens on any Home screen
	uint32_t heard_src, heard_ms;	// the last caller and when (# adds them to the buddies)
	uint32_t closed;	// the call the window was closed on: it stays closed until that call ends
	char call[24], name[32], loc[40], tg[40];
} hp = { .cmd = false, .pane = 0xFF };

// The caller the Incoming RX window has for a dual watch side, 0 none
static uint32_t hud_pane_src(int pane)
{
	return hp.pane == pane && hp.live && hp.src != HUD_SRC_UNKNOWN ? hp.src : 0;
}

// What the Incoming RX window knows of this caller (their talker alias) where the database had nothing
static void hud_alias_fill(uint32_t src, char *call, size_t cn, char *name, size_t nn, char *loc, size_t ln)
{
	if (hp.src != src)
		return;
	if (!loc[0] && hp.loc[0])
		str_copy(loc, ln, hp.loc);
	if (!name[0] && hp.name[0])
		str_copy(name, nn, hp.name);
	if (hp.call[0] && !(hp.call[0] >= '0' && hp.call[0] <= '9') && call[0] >= '0' && call[0] <= '9')
		str_copy(call, cn, hp.call);
}

// The receive window opens only on dual watch itself: Home with dual watch on, nothing else open over it. Not on
// single watch, the Command Center, Quick, a menu, Messages or any other screen, for a buddy as for anyone (a buddy
// still gets the chime everywhere)
static bool hud_pop_context(const ui_state_t *s)
{
#if CONFIG_DUAL_WATCH
	return s->dual.on && !hp.cmd && ui_frame()->scr == SCR_HOME;
#else
	(void)s;
	return false;
#endif
}

static void hud_circle(int cx, int cy, int r, color_t col)
{
	for (int deg = 0; deg < 360; deg += r > 6 ? 4 : 8)
		gfx_pixel(cx + hu_cos(deg) * r / 255, cy + hu_sin(deg) * r / 255, col);
}

// ---- the band scope -------------------------------------------------------------------------------------------------

// The receiver swept across a span around a frequency (radio_req_scope), the level at each step drawn as a bar with
// the strongest marked, and the last passes below it as a waterfall. OK tunes the VFO to the peak, the arrows move
// the span a quarter at a time, 1 and 3 make it narrower and wider, BACK stops the sweep and gives the channel back
#define HUD_SCOPE_FALL	16
static const uint32_t hud_spans[] = { 240000u, 600000u, 1200000u, 2400000u, 4800000u };

static struct {
	uint32_t center;
	uint8_t span;		// hud_spans[]
	uint16_t sweep;		// the last pass copied into the waterfall
	uint8_t rows;
	bool stop_sent;
	int8_t fall[HUD_SCOPE_FALL][RADIO_SCOPE_BINS];
} hsc = { .span = 2 };

static void hud_scope_go(void)
{
	uint32_t step = hud_spans[hsc.span] / RADIO_SCOPE_BINS;
	radio_req_scope(hsc.center - step * (RADIO_SCOPE_BINS / 2), step, RADIO_SCOPE_BINS, 0);
	hsc.rows = 0;
	hsc.stop_sent = false;
}

static void hud_scope_enter(void)
{
	const radio_view_t *v = ui_view();
	hsc.center = v->ch.rx_hz;
	hud_scope_go();
}

static int hud_scope_peak(const radio_scope_view_t *sc)
{
	int pk = -1;
	for (int i = 0; i < sc->n; i++)
		if (sc->dbm[i] > -128 && (pk < 0 || sc->dbm[i] > sc->dbm[pk]))
			pk = i;
	return pk;
}

static void hud_mhz(char *out, size_t n, uint32_t hz, bool unit)
{
	sbuf_t b;
	sb_init(&b, out, n);
	sb_u32(&b, hz / 1000000u, 1);
	sb_chr(&b, '.');
	if (hz % 1000u)
		sb_u32(&b, hz % 1000000u / 100u, 4);
	else
		sb_u32(&b, hz % 1000000u / 1000u, 3);
	if (unit)
		sb_str(&b, " MHZ");
}

static bool hud_scope_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_REPEAT)
		return false;
	const radio_scope_view_t *sc = &ui_view()->scope;
	switch (ev->action) {
	case ACT_SELECT: {
		if (!sc->on) {
			hud_scope_go();	// stopped (PTT, a call to the channel): sweep again
			return true;
		}
		int pk = hud_scope_peak(sc);
		if (pk < 0)
			return true;
		uint32_t hz = sc->lo_hz + (uint32_t)pk * sc->step_hz;
		static char msg[32];
		radio_req_scope(0, 0, 0, hz);
		hsc.stop_sent = true;
		ui_go_home();
		hp.cmd = false;	// on the radio screen, the VFO on the peak
		str_copy(msg, sizeof msg, "VFO ");
		hud_mhz(msg + 4, sizeof msg - 4, hz, false);
		ui_toast(msg);
		return true;
	}
	case ACT_NAV_UP:
	case ACT_NAV_DOWN: {
		uint32_t q = hud_spans[hsc.span] / 4;
		hsc.center = ev->action == ACT_NAV_UP ? hsc.center + q : hsc.center - q;
		hud_scope_go();
		return true;
	}
	case ACT_DIGIT_1:
	case ACT_DIGIT_3:
		if (ev->action == ACT_DIGIT_1 ? hsc.span == 0 : hsc.span + 1u >= sizeof hud_spans / sizeof hud_spans[0])
			return true;
		hsc.span = (uint8_t)(ev->action == ACT_DIGIT_1 ? hsc.span - 1 : hsc.span + 1);
		hud_scope_go();
		return true;
	case ACT_BACK:
		radio_req_scope(0, 0, 0, 0);
		hsc.stop_sent = true;
		return false;	// and the screen closes as usual
	default:
		return false;
	}
}


static int hud_scope_y(int d, int gy, int gh)
{
	// -40 dBm at the top, -120 at the bottom
	int y = gy + (-40 - d) * gh / 80;
	return y < gy ? gy : y > gy + gh - 1 ? gy + gh - 1 : y;
}

static color_t hud_fall_col(int8_t d)
{
	return d < -114 ? 0 : d < -102 ? hc.wall : d < -88 ? hc.dim : d < -72 ? hc.prim : hc.amber;
}

static void __attribute__((noinline)) hsm_scope(const radio_view_t *v, const ui_state_t *s, const radio_scope_view_t *sc);

static void hud_scope_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_state_t *s = &ui_st;
	const radio_scope_view_t *sc = &v->scope;
	if (hud_small()) {
		hsm_scope(v, s, sc);
		return;
	}
	int w = gfx_width();
	int x0 = HUD_PAD, bw = w - 2 * HUD_PAD, y = HUD_BODY_Y;
	static char t1[24], t2[24];
	sbuf_t b;
	hud_clear();
	hud_strip(v, s);

	// the title band: BAND SCOPE // FFT, the span on the right
	hu_panel(x0, y, bw, 24, 8, HU_TL | HU_BR, hc.panel, hc.prim, 1);
	hu_chev(x0 + 7, y + 10, 10, hc.prim);
	int tw = hud_text(11, x0 + 22, y + 11, HUD_ES("BAND SCOPE", "ESPECTRO"), hc.white, HL, 110);
	uint32_t span = hud_spans[hsc.span];
	sb_init(&b, t1, sizeof t1);
	if (span >= 1000000u) {
		sb_u32(&b, span / 1000000u, 1);
		sb_chr(&b, '.');
		sb_u32(&b, span % 1000000u / 100000u, 1);
		sb_str(&b, " MHZ");
	} else {
		sb_u32(&b, span / 1000u, 1);
		sb_str(&b, " KHZ");
	}
	int rw = hud_text(11, x0 + bw - 12, y + 11, t1, hc.prim, HR, 74);
	if (bw - 12 - rw - 8 - (28 + tw) >= 40)
		hud_text(11, x0 + 28 + tw, y + 11, "// FFT", hc.dim, HL, bw - 12 - rw - 8 - (28 + tw));
	y += 27;

	// the waterfall takes a pass each time the sweep comes round
	if (sc->on && sc->sweep != hsc.sweep) {
		hsc.sweep = sc->sweep;
		memmove(hsc.fall[1], hsc.fall[0], sizeof hsc.fall - sizeof hsc.fall[0]);
		memcpy(hsc.fall[0], sc->dbm, sizeof hsc.fall[0]);
		if (hsc.rows < HUD_SCOPE_FALL)
			hsc.rows++;
	}

	// the spectrum: a grid, the trace with its area filled, the peak's marker
	int ph = 150;
	hu_panel(x0, y, bw, ph, 9, HU_TL | HU_BR, hc.panel, hc.dim, 1);
	int gx = x0 + 12, gw = bw - 27, gy = y + 9, gh = 84;
	gfx_fill(gx, gy, gw, gh, hc.deep);
	for (int i = 0; i <= 4; i++)
		gfx_fill(gx, gy + i * gh / 4, gw, 1, hc.band);
	for (int i = 0; i <= 8; i++)
		gfx_fill(gx + i * (gw - 1) / 8, gy, 1, gh, hc.band);
	int n = sc->n ? sc->n : RADIO_SCOPE_BINS;
	int prev = -1;
	for (int x = 0; x < gw; x++) {
		// the level at this column, between the two nearest steps
		int f = x * (n - 1) * 16 / (gw - 1), i = f / 16, fr = f % 16;
		int8_t a = sc->dbm[i], c = sc->dbm[i + 1 < n ? i + 1 : i];
		if (a <= -128 || c <= -128) {
			prev = -1;
			continue;
		}
		int d = (a * (16 - fr) + c * fr) / 16;
		int ty = hud_scope_y(d, gy, gh);
		gfx_fill(gx + x, ty + 1, 1, gy + gh - ty - 1, hc.rxd);
		int top = prev < 0 ? ty : prev < ty ? prev : ty, bot = prev < 0 ? ty : prev > ty ? prev : ty;
		gfx_fill(gx + x, top, 1, bot - top + 2, hc.rx);
		prev = ty;
	}
	static const int8_t marks[] = { -40, -60, -80, -100 };
	for (unsigned i = 0; i < sizeof marks; i++) {
		sb_init(&b, t2, sizeof t2);
		sb_chr(&b, '-');
		sb_u32(&b, (uint32_t)-marks[i], 1);
		hud_text(11, gx + 2, gy + 6 + (int)i * gh / 4, t2, hc.dim, HL, 40);
	}
	int pk = hud_scope_peak(sc);
	if (pk >= 0 && sc->on) {
		int mx = gx + pk * (gw - 1) / (n - 1);
		gfx_fill(mx, gy, 2, gh, hc.amber);
		for (int k = 0; k < 6; k++)
			gfx_fill(mx - 5 + k, gy - 6 + k, 12 - 2 * k, 1, hc.amber);
	}
	if (sc->on)
		gfx_fill(gx + sc->pos * (gw - 1) / (n - 1), gy + gh, 2, 2, hc.white);	// where the receiver is now

	// the waterfall, newest pass on top
	int fy = gy + gh + 5, fh = HUD_SCOPE_FALL * 2;
	gfx_fill(gx, fy, gw, fh, hc.band);
	int cw = (gw + n - 1) / n;
	for (int r = 0; r < hsc.rows; r++)
		for (int i = 0; i < n; i++) {
			color_t c = hud_fall_col(hsc.fall[r][i]);
			if (c)	// the noise as specks, signals as whole cells
				gfx_fill(gx + i * gw / n, fy + r * 2, c == hc.wall ? 2 : cw, 2, c);
		}
	int ly = fy + fh + 9;
	uint32_t lo = sc->lo_hz, step = sc->step_hz;
	hud_mhz(t2, sizeof t2, lo, false);
	hud_text(11, gx, ly, t2, hc.dim, HL, 70);
	hud_mhz(t2, sizeof t2, lo + step * (uint32_t)(n / 2), false);
	hud_text(11, gx + gw / 2, ly, t2, hc.dim, HC, 70);
	hud_mhz(t2, sizeof t2, lo + step * (uint32_t)(n - 1), false);
	hud_text(11, gx + gw, ly, t2, hc.dim, HR, 70);
	y += ph + 4;

	// the peak
	int bh = HUD_BAR_Y - 3 - y;
	hu_panel(x0, y, bw, bh, 9, HU_TR | HU_BL, hc.panel, hc.prim, 2);
	int ix = x0 + 10, iw = bw - 24;
	if (!sc->on) {
		hud_text(18, ix, y + 17, HUD_ES("PAUSED", "EN PAUSA"), hc.amber, HL, iw);
		hud_text(14, ix, y + bh - 16, HUD_ES("OK: SWEEP AGAIN", "OK: BARRER DE NUEVO"), hc.dim, HL, iw);
	} else if (pk >= 0) {
		int kw = hud_text(14, ix, y + 18, "PK", hc.amber, HL, 30) + 8;
		hud_mhz(t2, sizeof t2, lo + (uint32_t)pk * step, false);
		int fw = hud_text(18, ix + kw, y + 18, t2, hc.amber, HL, iw - kw - 76);
		hud_text(11, ix + kw + fw + 4, y + 20, "MHZ", hc.amber, HL, 40);
		int8_t d = sc->dbm[pk];
		int lv = hu_level(d) * 6 / 20, sw = 3;
		for (int k = 0; k < 6; k++)
			gfx_fill(ix + iw - 6 * (sw + 2) + 2 + k * (sw + 2), y + 14, sw, 8, k < lv ? hc.prim : hc.line);
		sb_init(&b, t1, sizeof t1);
		sb_str(&b, HUD_ES("LVL -", "NIV -"));
		sb_u32(&b, (uint32_t)-d, 1);
		sb_str(&b, " DBM // FM");
		hud_text(11, ix, y + bh - 17, t1, hc.rx, HL, iw);
	} else {
		hud_text(14, ix, y + bh / 2, HUD_ES("SWEEPING", "BARRIENDO"), hc.dim, HL, iw);
	}
	hud_keys(s, sc->on ? HUD_ES("TUNE", "SINTON") : HUD_ES("SWEEP", "BARRER"), HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
}

const ui_scr_def_t hud_scope_screen;
const ui_scr_def_t hud_scope_screen = {
	.name = "scope", .flags = SF_FIELD, .key = hud_scope_key, .draw = hud_scope_draw, .enter = hud_scope_enter,
};

#if CONFIG_SATELLITE_TLE
// ---- satellites: Sat Select and Sat Track --------------------------------------------------------------------------

// Sat Select lists the satellites whose orbit data is loaded (core/satellite), with their next pass; Sat Track follows
// one. On Sat Track the pass is worked out with the radio left alone (watching) until TUNE: then the VFO takes the
// satellite's downlink and uplink, FM and its uplink tone, and the Doppler correction follows the pass. PTT transmits
// from this screen (TX in red), a reception shows RX in green. TUNE again, or BACK, gives the VFO back as it was
enum { HST_OFF, HST_TUNE, HST_WATCH };	// radio_req_satellite_tracking's modes
static struct {
	uint8_t sel, top;	// Sat Select's focus and first row
	uint8_t mode;		// what was asked of the radio: HST_*
	uint8_t index;		// the satellite followed
	bool scanned;
	bool sky;		// Sat Track shows the sky plot instead of the globe (the arrows switch)
} hst;

static bool hud_sat_profile(uint8_t index, satellite_record_brief_t *rec, satellite_frequency_profile_t *pf)
{
	if (!ui_svc_satellite_summary(index, rec))
		return false;
	if (!satellite_store_profile_get(rec->catalog_id, pf))
		memset(pf, 0, sizeof *pf);
	return true;
}

// The next pass of a satellite from the pass prediction: minutes to AOS (0 while it is up), its highest elevation
static bool hud_sat_next(uint8_t index, radio_satellite_pass_t *out)
{
	for (uint8_t r = 0; r < 32; r++) {
		radio_satellite_pass_t p;
		if (!ui_svc_satellite_pass(r, &p))
			return false;
		if (p.record_index == index) {
			*out = p;
			return true;
		}
	}
	return false;
}

static void hud_hms(sbuf_t *b, uint32_t s)
{
	if (s >= 3600u) {
		sb_u32(b, s / 3600u, 1);
		sb_chr(b, ':');
		sb_u32(b, s / 60u % 60u, 2);
	} else {
		sb_u32(b, s / 60u, 1);
	}
	sb_chr(b, ':');
	sb_u32(b, s % 60u, 2);
}

// The time left before loss of signal, in the countdown's colours: green, amber in the last 2 minutes, red at 30 s
static color_t hud_los_col(uint32_t s)
{
	return s <= 30u ? hc.tx : s <= 120u ? hc.amber : hc.rx;
}

static void hud_sat_mhz(char *out, size_t n, uint32_t hz)
{
	sbuf_t b;
	sb_init(&b, out, n);
	sb_u32(&b, hz / 1000000u, 1);
	sb_chr(&b, '.');
	sb_u32(&b, hz % 1000000u / 1000u, 3);
}

static void hud_satsel_enter(void)
{
	// Every time: the radio task rereads the store if it changed (orbit data sent over the cable since the last look;
	// the count the screen asks for is the task's copy, read only then), and works out the next passes. Cheap when
	// nothing changed and the passes are fresh
	ui_svc_satellite_scan(true);
	hst.scanned = true;
	uint8_t n = ui_svc_satellite_count(), s = ui_svc_satellite_selected();
	hst.sel = s < n ? s : 0;
}

static bool hud_satsel_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_REPEAT)
		return false;
	uint8_t n = ui_svc_satellite_count();
	switch (ev->action) {
	case ACT_NAV_UP:
		if (n)
			hst.sel = (uint8_t)(hst.sel ? hst.sel - 1 : n - 1);
		return true;
	case ACT_NAV_DOWN:
		if (n)
			hst.sel = (uint8_t)(hst.sel + 1u < n ? hst.sel + 1 : 0);
		return true;
	case ACT_SELECT:
		if (n == 0)
			return true;
		ui_svc_satellite_select(hst.sel);
		hst.index = hst.sel;
		ui_push(SCR_SATTRACK, 0);
		return true;
	default:
		return false;
	}
}

static void hud_satsel_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_state_t *s = &ui_st;
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	static char t1[32], t2[32];
	sbuf_t b;
	uint8_t n = ui_svc_satellite_count();
	if (n == 0) {	// waiting for orbit data: ask the radio task to look again every 3 s (a cable load shows here)
		static uint32_t asked_ms;
		if (hal_millis() - asked_ms >= 3000u) {
			asked_ms = hal_millis();
			ui_svc_satellite_scan(true);
		}
	}
	hud_clear();
	hud_strip(v, s);
	sb_init(&b, t1, sizeof t1);
	if (n) {
		sb_u32(&b, (uint32_t)hst.sel + 1u, 2);
		sb_chr(&b, '/');
		sb_u32(&b, n, 2);
	}
	int y = hud_title(HUD_BODY_Y, HUD_ES("SAT SELECT", "SAT\xC9LITES"), t1, hc.prim);
	if (n == 0) {
		hu_panel(x0, y + 10, bw, 110, 9, HU_TL | HU_BR, hc.panel, hc.amber, 1);
		hud_text(14, w / 2, y + 36, HUD_ES("NO ORBIT DATA", "SIN DATOS ORBITALES"), hc.amber, HC, bw - 20);
		hud_text(11, w / 2, y + 62, HUD_ES("LOAD SATELLITES WITH THE", "CARGA LOS SAT\xC9LITES CON"), hc.dim, HC, bw - 20);
		hud_text(11, w / 2, y + 80, HUD_ES("CAPSULE+ FLASHER", "EL FLASHER CAPSULE+"), hc.white, HC, bw - 20);
		hud_text(11, w / 2, y + 98, HUD_ES("(SATELLITES PAGE)", "(P\xC1GINA SAT\xC9LITES)"), hc.dim, HC, bw - 20);
		hud_keys(s, "", HUD_ES("BACK", "ATR\xC1S"));
		ui_draw_banner(s);
		return;
	}
	uint8_t status, done, total, passes;
	ui_svc_satellite_scan_state(&status, &done, &total, &passes);
	int rowh = 46, rows = 3;
	if (hst.sel < hst.top)
		hst.top = hst.sel;
	if (hst.sel >= hst.top + rows)
		hst.top = (uint8_t)(hst.sel - rows + 1);
	for (int r = 0; r < rows && hst.top + r < n; r++) {
		uint8_t i = (uint8_t)(hst.top + r);
		satellite_record_brief_t rec;
		satellite_frequency_profile_t pf;
		if (!hud_sat_profile(i, &rec, &pf))
			continue;
		bool focus = i == hst.sel;
		int ry = y + r * rowh;
		hu_panel(x0, ry, bw, rowh - 2, 8, HU_TL | HU_BR, focus ? hc.amber : hc.panel, focus ? hc.white : hc.dim,
			 focus ? 2 : 1);
		color_t fg = focus ? hc.ink : hc.white, sub = focus ? hc.ink : hc.dim;
		sb_init(&b, t1, sizeof t1);
		sb_chr(&b, '[');
		sb_u32(&b, (uint32_t)i + 1u, 2);
		sb_str(&b, "] ");
		hud_upper(t2, sizeof t2, rec.name);
		sb_str(&b, t2);
		radio_satellite_pass_t p;
		int rw = 0;
		if (hud_sat_next(i, &p)) {
			sb_init(&b, t2, sizeof t2);
			if (p.visible_now) {
				sb_str(&b, HUD_ES("UP NOW", "ARRIBA"));
			} else {
				sb_str(&b, "AOS ");
				if (p.aos_minutes >= 60u) {
					sb_u32(&b, p.aos_minutes / 60u, 1);
					sb_chr(&b, 'H');
				}
				sb_u32(&b, p.aos_minutes % 60u, 1);
				sb_chr(&b, 'M');
			}
			rw = hud_text(11, x0 + bw - 12, ry + 13, t2, focus ? hc.ink : p.visible_now ? hc.rx : hc.prim, HR,
				      100) + 8;
		} else if (status == RADIO_SAT_SCAN_RUNNING) {
			rw = hud_text(11, x0 + bw - 12, ry + 13, "...", sub, HR, 40) + 8;
		}
		sb_init(&b, t1 + strlen(t1), sizeof t1 - strlen(t1));
		hud_text(14, x0 + 10, ry + 13, t1, fg, HL, bw - 24 - rw);
		sb_init(&b, t2, sizeof t2);
		if (pf.rx_hz) {
			char f[16];
			hud_sat_mhz(f, sizeof f, pf.rx_hz);
			sb_str(&b, HUD_ES("DN ", "BAJ "));
			sb_str(&b, f);
			sb_str(&b, " // FM");
		} else {
			sb_str(&b, HUD_ES("NO RADIO PROFILE", "SIN PERFIL DE RADIO"));
		}
		hud_text(11, x0 + 10, ry + 30, t2, sub, HL, bw - 90);
		if (hud_sat_next(i, &p)) {
			sb_init(&b, t2, sizeof t2);
			sb_str(&b, "EL ");
			sb_u32(&b, p.maximum_elevation_deg, 1);
			hud_text(11, x0 + bw - 12, ry + 30, t2, sub, HR, 70);
		}
	}
	// the chosen satellite's frequencies
	satellite_record_brief_t rec;
	satellite_frequency_profile_t pf;
	int py = y + rows * rowh + 2, ph = HUD_BAR_Y - 3 - py;
	hu_panel(x0, py, bw, ph, 9, HU_TR | HU_BL, hc.panel, hc.prim, 1);
	if (hud_sat_profile(hst.sel, &rec, &pf) && pf.rx_hz) {
		hud_sat_mhz(t2, sizeof t2, pf.tx_hz);
		sb_init(&b, t1, sizeof t1);
		sb_str(&b, HUD_ES("UP ", "SUB "));
		sb_str(&b, t2);
		hud_text(14, x0 + 10, py + 15, t1, hc.white, HL, bw / 2 + 10);
		if (pf.tx_tone_tenths) {
			sb_init(&b, t1, sizeof t1);
			sb_str(&b, "PL ");
			sb_u32(&b, pf.tx_tone_tenths / 10u, 1);
			sb_chr(&b, '.');
			sb_u32(&b, pf.tx_tone_tenths % 10u, 1);
			hud_text(14, x0 + bw - 12, py + 15, t1, hc.amber, HR, 80);
		}
		hud_sat_mhz(t2, sizeof t2, pf.rx_hz);
		sb_init(&b, t1, sizeof t1);
		sb_str(&b, HUD_ES("DN ", "BAJ "));
		sb_str(&b, t2);
		hud_text(14, x0 + 10, py + 40, t1, hc.prim, HL, bw / 2 + 10);
		hud_text(14, x0 + bw - 12, py + 40, "FM", hc.prim, HR, 40);
		hud_text(11, x0 + 10, py + ph - 13, satellite_frequency_needs_arm(rec.catalog_id) ? HUD_ES("KEY 1 SENDS THE ARM TONE", "TECLA 1: TONO DE ACTIVAR") : HUD_ES("OK: TRACK THE PASS", "OK: SEGUIR EL PASO"), hc.dim, HL, bw - 20);
	} else if (status == RADIO_SAT_SCAN_RUNNING) {
		hud_text(11, x0 + 10, py + ph / 2, HUD_ES("PREDICTING PASSES...", "CALCULANDO PASOS..."), hc.dim, HL, bw - 20);
	}
	hud_keys(s, HUD_ES("TRACK", "SEGUIR"), HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
}

static void hud_sattrack_enter(void)
{
	hst.mode = HST_WATCH;
	radio_req_satellite_tracking(HST_WATCH, hst.index);
}

static void hud_sattrack_stop(void)
{
	if (hst.mode != HST_OFF)
		radio_req_satellite_tracking(HST_OFF, hst.index);
	hst.mode = HST_OFF;
}

static bool hud_sattrack_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return false;
	switch (ev->action) {
	case ACT_SELECT:
		if (hst.mode == HST_TUNE) {
			hst.mode = HST_WATCH;	// the VFO back as it was; the pass stays on screen
			radio_req_satellite_tracking(HST_WATCH, hst.index);
			ui_toast(HUD_ES("VFO RESTORED", "VFO RESTAURADO"));
		} else {
			if (!ui_view()->vfo)
				radio_req_vfo(true);
			hst.mode = HST_TUNE;
			radio_req_satellite_tracking(HST_TUNE, hst.index);
		}
		return true;
	case ACT_DIGIT_1: {
		satellite_record_brief_t rec;
		if (hst.mode == HST_TUNE && ui_svc_satellite_summary(hst.index, &rec) &&
		    satellite_frequency_needs_arm(rec.catalog_id)) {
			ui_svc_satellite_arm();	// SO-50's 74.4 Hz timer tone, two seconds
			ui_toast(HUD_ES("ARMING: 74.4 HZ", "ACTIVANDO: 74.4 HZ"));
		}
		return true;
	}
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		hst.sky = !hst.sky;	// the globe, or the sky from here
		return true;
	case ACT_BACK:
		hud_sattrack_stop();
		return false;	// and the screen closes
	default:
		return false;
	}
}

#include "land_mask.inc"

// The globe: the earth seen from above the observer (or the satellite, before a position), the satellite's ground
// track (the part behind it dim, the part ahead green), its footprint (where it can be heard: amber), and the observer
static void hud_line(int x0, int y0, int x1, int y1, int t, color_t col)
{
	int dx = x1 - x0, dy = y1 - y0, adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy, n = adx > ady ? adx : ady;
	for (int k = 0; k <= n; k++)
		gfx_fill(x0 + (n ? dx * k / n : 0), y0 + (n ? dy * k / n : 0), t, t, col);
}

typedef struct {
	int c[3], e[3], n[3];	// the view's centre and its east and north, x255
	int cx, cy, r;
} hud_globe_t;

static void hud_vec(int lat_deg, int lon_deg, int v[3])
{
	int cl = hu_cos(lat_deg);
	v[0] = cl * hu_cos(lon_deg) / 255;
	v[1] = cl * hu_sin(lon_deg) / 255;
	v[2] = hu_sin(lat_deg);
}

static void hud_basis(int lat_deg, int lon_deg, int c[3], int e[3], int n[3])
{
	hud_vec(lat_deg, lon_deg, c);
	e[0] = -hu_sin(lon_deg);
	e[1] = hu_cos(lon_deg);
	e[2] = 0;
	n[0] = -hu_sin(lat_deg) * hu_cos(lon_deg) / 255;
	n[1] = -hu_sin(lat_deg) * hu_sin(lon_deg) / 255;
	n[2] = hu_cos(lat_deg);
}

// A unit vector (x255) on the screen; false on the far side
static bool hud_project(const hud_globe_t *g, const int p[3], int *x, int *y)
{
	int z = (p[0] * g->c[0] + p[1] * g->c[1] + p[2] * g->c[2]) / 255;
	int px = (p[0] * g->e[0] + p[1] * g->e[1] + p[2] * g->e[2]) / 255;
	int py = (p[0] * g->n[0] + p[1] * g->n[1] + p[2] * g->n[2]) / 255;
	*x = g->cx + px * g->r / 255;
	*y = g->cy - py * g->r / 255;
	return z >= 0;
}

static bool hud_project_ll(const hud_globe_t *g, int lat_deg, int lon_deg, int *x, int *y)
{
	int p[3];
	hud_vec(lat_deg, lon_deg, p);
	return hud_project(g, p, x, y);
}

// A line of latitude or longitude, in 5 degree steps, drawn where it faces the viewer
static void hud_graticule(const hud_globe_t *g, bool meridian, int at, color_t col)
{
	int px = 0, py = 0;
	bool was = false;
	for (int k = meridian ? -90 : -180; k <= (meridian ? 90 : 180); k += 5) {
		int x, y;
		bool vis = meridian ? hud_project_ll(g, k, at, &x, &y) : hud_project_ll(g, at, k, &x, &y);
		if (vis && was)
			hud_line(px, py, x, y, 1, col);
		px = x;
		py = y;
		was = vis;
	}
}

static void hud_globe(int cx, int cy, int r, const satellite_ground_view_t *gv)
{
	hud_globe_t g = { .cx = cx, .cy = cy, .r = r };
	bool me = gv->obs_lat_e7 != 0 || gv->obs_lon_e7 != 0;
	int clat = me ? gv->obs_lat_e7 / 10000000 : gv->sat_lat / 10;
	int clon = me ? gv->obs_lon_e7 / 10000000 : gv->sat_lon / 10;
	hud_basis(clat, clon, g.c, g.e, g.n);
	// the disc, a halo round it
	for (int y = -r; y <= r; y++) {
		int hw = 0;
		while ((hw + 1) * (hw + 1) + y * y <= r * r)
			hw++;
		gfx_fill(cx - hw, cy + y, 2 * hw + 1, 1, hc.band);
	}
	// the land, a block for each land cell of the mask that faces the viewer
	int bs = r * HUD_LAND_STEP * 314 / 18000 + 1;
	for (int row = 0; row < HUD_LAND_ROWS; row++) {
		int lat = 90 - HUD_LAND_STEP / 2 - row * HUD_LAND_STEP, cl = hu_cos(lat), sl = hu_sin(lat);
		for (int col = 0; col < HUD_LAND_COLS; col++) {
			int k = row * HUD_LAND_COLS + col;
			if (!(hud_land[k >> 3] & (1u << (k & 7))))
				continue;
			int lon = -180 + HUD_LAND_STEP / 2 + col * HUD_LAND_STEP, p[3], x, y;
			p[0] = cl * hu_cos(lon) / 255;
			p[1] = cl * hu_sin(lon) / 255;
			p[2] = sl;
			if (hud_project(&g, p, &x, &y))
				gfx_fill(x - bs / 2, y - bs / 2, bs, bs, hc.wall);
		}
	}
	for (int lon = -180; lon < 180; lon += 30)
		hud_graticule(&g, true, lon, hc.line);
	for (int lat = -60; lat <= 60; lat += 30)
		hud_graticule(&g, false, lat, lat ? hc.line : hc.dim);
	hud_circle(cx, cy, r, hc.prim);
	if (!gv->valid)
		return;
	// the footprint: the circle round the point under the satellite at the angle it sees the horizon,
	// sqrt(2h/R) radians near enough for low orbits
	uint32_t lam_mrad = 0;
	{
		uint32_t v = (uint32_t)((uint64_t)gv->alt_m * 2000000u / 6371000u), s = 0;
		while ((s + 1) * (s + 1) <= v)
			s++;
		lam_mrad = s;
	}
	int lam = (int)(lam_mrad * 180u / 3142u);
	int sc[3], se[3], sn[3];
	hud_basis(gv->sat_lat / 10, gv->sat_lon / 10, sc, se, sn);
	int cl = hu_cos(lam), sl = hu_sin(lam);
	for (int th = 0; th < 360; th += 6) {
		int ct = hu_cos(th), st = hu_sin(th), p[3], x, y;
		for (int i = 0; i < 3; i++)
			p[i] = (sc[i] * cl + (se[i] * ct + sn[i] * st) / 255 * sl) / 255;
		if (hud_project(&g, p, &x, &y))
			gfx_fill(x, y, 2, 2, hc.amber);
	}
	// the ground track: behind the satellite dim, ahead green
	int px = 0, py = 0;
	bool was = false;
	for (uint8_t i = 0; i < gv->count; i++) {
		int x, y;
		bool vis = hud_project_ll(&g, gv->lat[i] / 10, gv->lon[i] / 10, &x, &y);
		int dl = gv->lon[i] - (i ? gv->lon[i - 1] : gv->lon[i]);
		if (vis && was && dl > -1800 && dl < 1800)	// not across the date line's jump
			hud_line(px, py, x, y, 2, i <= gv->now ? hc.dim : hc.rx);
		px = x;
		py = y;
		was = vis;
	}
	// the observer, and the satellite now
	int x, y;
	if (me && hud_project_ll(&g, gv->obs_lat_e7 / 10000000, gv->obs_lon_e7 / 10000000, &x, &y)) {
		gfx_fill(x - 4, y, 9, 1, hc.white);
		gfx_fill(x, y - 4, 1, 9, hc.white);
		hud_circle(x, y, 3, hc.white);
	}
	if (hud_project_ll(&g, gv->sat_lat / 10, gv->sat_lon / 10, &x, &y)) {
		hud_circle(x, y, 5, hc.amber);
		gfx_fill(x - 2, y - 2, 5, 5, hc.white);
	}
}

// The sky from the radio: rings at 0, 30 and 60 degrees of elevation, north up, the pass's path, the satellite now
static void hud_sky(int cx, int cy, int r, const satellite_path_view_t *path, bool up, int16_t el_tenths)
{
	hud_circle(cx, cy, r, hc.dim);
	hud_circle(cx, cy, r * 2 / 3, hc.line);
	hud_circle(cx, cy, r / 3, hc.line);
	gfx_fill(cx - r, cy, 2 * r + 1, 1, hc.line);
	gfx_fill(cx, cy - r, 1, 2 * r + 1, hc.line);
	hud_text(11, cx, cy - r - 8, "N", hc.prim, HC, 12);
	hud_text(11, cx + r + 9, cy, "E", hc.dim, HC, 12);
	hud_text(11, cx, cy + r + 8, "S", hc.dim, HC, 12);
	hud_text(11, cx - r - 9, cy, "W", hc.dim, HC, 12);
	int px = 0, py = 0;
	for (uint8_t i = 0; i < path->count && i < SATELLITE_PASS_PATH_POINTS; i++) {
		int az = satellite_path_azimuth(path->points[i]), el = satellite_path_elevation(path->points[i]);
		int rr = r * (90 - el) / 90;
		int x = cx + hu_sin(az) * rr / 255, y = cy - hu_cos(az) * rr / 255;
		if (i) {	// the leg from the last point, in steps
			int dx = x - px, dy = y - py, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
			for (int k = 0; k <= n; k++)
				gfx_fill(px + (n ? dx * k / n : 0), py + (n ? dy * k / n : 0), 2, 2, hc.rx);
		}
		px = x;
		py = y;
	}
	if (up && path->count) {
		int az = path->azimuth_deg, el = el_tenths > 0 ? el_tenths / 10 : 0;
		int rr = r * (90 - el) / 90;
		int x = cx + hu_sin(az) * rr / 255, y = cy - hu_cos(az) * rr / 255;
		hud_circle(x, y, 5, hc.amber);
		gfx_fill(x - 2, y - 2, 5, 5, hc.white);
	}
}

static void hud_sattrack_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_state_t *s = &ui_st;
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	static char t1[32], t2[32];
	sbuf_t b;
	radio_satellite_view_t sv;
	satellite_path_view_t path;
	satellite_record_brief_t rec;
	satellite_frequency_profile_t pf;
	memset(&sv, 0, sizeof sv);
	memset(&path, 0, sizeof path);
	ui_svc_satellite_view(&sv);
	ui_svc_satellite_path(&path);
	if (!hud_sat_profile(hst.index, &rec, &pf)) {
		memset(&rec, 0, sizeof rec);
		memset(&pf, 0, sizeof pf);
	}
	bool tuned = hst.mode == HST_TUNE && sv.tracking.tracking;
	bool up = sv.valid && sv.visible_now;
	hud_clear();
	hud_strip(v, s);

	// the title band: the satellite, and the countdown to LOS (or to AOS)
	hud_upper(t2, sizeof t2, rec.name);
	sb_init(&b, t1, sizeof t1);
	color_t cc = hc.prim;
	if (up && sv.los_known) {
		sb_str(&b, "LOS ");
		hud_hms(&b, sv.los_in_s);
		cc = hud_los_col(sv.los_in_s);
	} else if (sv.valid && !up) {
		sb_str(&b, "AOS ");
		hud_hms(&b, sv.aos_in_s);
	} else {
		sb_str(&b, HUD_ES("NO PASS", "SIN PASO"));
		cc = hc.dim;
	}
	int y = hud_title(HUD_BODY_Y, t2, t1, cc);

	// elevation now, the pass's highest, the azimuth
	hu_panel(x0, y, bw, 22, 6, HU_TR | HU_BL, hc.panel, hc.dim, 1);
	sb_init(&b, t1, sizeof t1);
	sb_str(&b, "EL ");
	if (up)
		sb_u32(&b, (uint32_t)(sv.elevation_tenths > 0 ? sv.elevation_tenths / 10 : 0), 1);
	else
		sb_str(&b, "--");
	hud_text(11, x0 + 10, y + 10, t1, up ? hc.white : hc.dim, HL, 70);
	sb_init(&b, t1, sizeof t1);
	sb_str(&b, HUD_ES("MAX ", "M\xC1X "));
	if (sv.valid)
		sb_u32(&b, sv.maximum_elevation_tenths / 10u, 1);
	else
		sb_str(&b, "--");
	hud_text(11, x0 + bw / 2, y + 10, t1, hc.white, HC, 80);
	sb_init(&b, t1, sizeof t1);
	sb_str(&b, "AZ ");
	if (up)
		sb_u32(&b, path.azimuth_deg, 1);
	else
		sb_str(&b, "--");
	hud_text(11, x0 + bw - 12, y + 10, t1, up ? hc.white : hc.dim, HR, 70);
	y += 25;

	// the sky plot
	int ph = 112;	// leaves the frequency panel room for its three lines
	hu_panel(x0, y, bw, ph, 9, HU_TL | HU_BR, hc.panel, hc.dim, 1);
	if (hst.sky) {
		gfx_fill(x0 + 8, y + 6, bw - 19, ph - 14, hc.deep);
		hud_sky(x0 + bw / 2 - 1, y + ph / 2, ph / 2 - 20, &path, up, sv.elevation_tenths);
	} else {
		satellite_ground_view_t gv;
		memset(&gv, 0, sizeof gv);
		radio_get_satellite_ground(&gv);
		hud_globe(x0 + bw / 2 - 1, y + ph / 2, ph / 2 - 10, &gv);
		if (gv.valid) {	// the satellite's height
			sb_init(&b, t1, sizeof t1);
			sb_u32(&b, gv.alt_m / 1000u, 1);
			sb_str(&b, " KM");
			hud_text(11, x0 + bw - 14, y + 14, t1, hc.dim, HR, 60);
		}
	}
	hud_text(11, x0 + 14, y + 14, hst.sky ? HUD_ES("SKY", "CIELO") : HUD_ES("GLOBE", "GLOBO"), hc.prim, HL, 64);
	if (!sv.valid)
		hud_text(11, x0 + bw - 14, y + ph - 14, rec.name[0] ? HUD_ES("WORKING...", "ESPERE...") : "", hc.dim, HR, 90);
	y += ph + 3;

	// the radio: uplink with its tone, downlink, the Doppler, and what the radio is doing now
	int bh = HUD_BAR_Y - 3 - y;
	hu_panel(x0, y, bw, bh, 9, HU_TR | HU_BL, hc.panel, tuned ? hc.amber : hc.prim, tuned ? 2 : 1);
	uint32_t up_hz = pf.tx_hz, dn_hz = pf.rx_hz;
	if (tuned) {
		up_hz = v->ch.tx_hz;
		dn_hz = v->ch.rx_hz;
	} else if (sv.tracking.nominal_rx_hz) {
		up_hz = (uint32_t)((int64_t)sv.tracking.nominal_tx_hz + sv.tracking.tx_offset_hz);
		dn_hz = (uint32_t)((int64_t)sv.tracking.nominal_rx_hz + sv.tracking.rx_offset_hz);
	}
	// three lines spread over the panel's height: the uplink, the downlink, then the Doppler and tone at the bottom
	// (the downlink sat too low and ran into the tone line on the radio)
	int ix = x0 + 10, tw = bw - 86, uy = y + 12, ly = y + bh - 12, dy = (uy + ly) / 2 - 1;
	hud_text(11, ix, uy, HUD_ES("UP", "SUB"), hc.dim, HL, 24);
	hud_sat_mhz(t2, sizeof t2, up_hz);
	int fw = hud_text(18, ix + 26, uy, up_hz ? t2 : "--", hc.white, HL, tw - 26);
	(void)fw;
	hud_text(11, ix, dy, HUD_ES("DN", "BAJ"), hc.dim, HL, 24);
	hud_sat_mhz(t2, sizeof t2, dn_hz);
	hud_text(18, ix + 26, dy, dn_hz ? t2 : "--", hc.prim, HL, tw - 26);
	int64_t dop = sv.tracking.rx_offset_hz;
	sb_init(&b, t1, sizeof t1);
	sb_str(&b, "DOP ");
	sb_chr(&b, dop < 0 ? '-' : '+');
	uint32_t ad = (uint32_t)(dop < 0 ? -dop : dop);
	sb_u32(&b, ad / 1000u, 1);
	sb_chr(&b, '.');
	sb_u32(&b, ad % 1000u / 100u, 1);
	sb_str(&b, "K");
	if (!sv.valid) {
		sb_init(&b, t1, sizeof t1);
		sb_str(&b, tuned ? HUD_ES("TUNED", "SINTONIZADO") : HUD_ES("NOT TUNED", "SIN SINTONIZAR"));
	}
	if (pf.tx_tone_tenths) {
		sb_str(&b, " PL ");
		sb_u32(&b, pf.tx_tone_tenths / 10u, 1);
		sb_chr(&b, '.');
		sb_u32(&b, pf.tx_tone_tenths % 10u, 1);
	}
	hud_text(11, ix, ly, t1, tuned ? hc.amber : hc.dim, HL, bw - 22);	// under the state box too
	// the radio's state, large: TX red, RX green, standing by while tuned
	int sx = x0 + bw - 72, sy = y + 8, sw2 = 60, sh = ly - 9 - sy;	// ends above the Doppler line
	if (tuned && v->state == RS_TX) {
		hu_fill(sx, sy, sw2, sh, 6, HU_TL | HU_BR, hc.tx);
		hud_text(24, sx + sw2 / 2, sy + sh / 2, "TX", hc.white, HC, sw2 - 8);
	} else if (tuned && v->state == RS_RX) {
		hu_fill(sx, sy, sw2, sh, 6, HU_TL | HU_BR, hc.rx);
		hud_text(24, sx + sw2 / 2, sy + sh / 2, "RX", hc.ink, HC, sw2 - 8);
	} else {
		hu_edge(sx, sy, sw2, sh, 6, HU_TL | HU_BR, tuned ? hc.amber : hc.line);
		hud_text(11, sx + sw2 / 2, sy + sh / 2, tuned ? HUD_ES("STBY", "ESP") : HUD_ES("IDLE", "LIBRE"), tuned ? hc.amber : hc.line, HC, sw2 - 8);
	}
	hud_keys(s, tuned ? HUD_ES("UNTUNE", "SOLTAR") : HUD_ES("TUNE", "SINTON"), HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
}

const ui_scr_def_t hud_satsel_screen;
const ui_scr_def_t hud_satsel_screen = {
	.name = "satsel", .flags = SF_FIELD, .key = hud_satsel_key, .draw = hud_satsel_draw, .enter = hud_satsel_enter,
};
const ui_scr_def_t hud_sattrack_screen;
const ui_scr_def_t hud_sattrack_screen = {
	.name = "sattrack", .flags = SF_FIELD, .key = hud_sattrack_key, .draw = hud_sattrack_draw,
	.enter = hud_sattrack_enter,
};
#endif

// ---- Buddies on the air ---------------------------------------------------------------------------------------------

// Stations to be told about: when one keys up, the Incoming RX window opens on any Home screen with BUDDY ON THE AIR
// and a chime. # adds the caller (the one heard now, or the last in two minutes) or takes them off; the list is on
// Command Center key 5. Codeplug records CODEPLUG_KEY_BUDDY..+15 as Capsule keeps them (kind, ID little-endian, label),
// so a radio moved over from Capsule keeps its buddies. Capsule+ adds and matches DMR IDs
#define HUD_BUDDY_KEY	0x7D00u
#define HUD_BUDDY_MAX	16u
#define HUD_BUDDY_DMR	1u
typedef struct {
	uint16_t key;
	uint32_t id;
	char label[17];
} hud_buddy_t;
static struct {
	hud_buddy_t list[HUD_BUDDY_MAX], add;
	uint8_t n;
	uint16_t remove_key;
	volatile bool loaded, busy;
} hbd;

static void hud_buddy_load(void)
{
	static codeplug_kv_cursor_t c;
	static uint8_t rec[5 + 16];
	uint16_t key;
	int len;
	uint8_t n = 0;
	codeplug_kv_begin(&c, HUD_BUDDY_KEY, HUD_BUDDY_KEY + HUD_BUDDY_MAX - 1u);
	while (n < HUD_BUDDY_MAX && (len = codeplug_kv_next(&c, &key, rec, sizeof rec)) >= 0) {
		if (len < 5 || rec[0] != HUD_BUDDY_DMR)
			continue;
		hud_buddy_t *b = &hbd.list[n++];
		b->key = key;
		b->id = (uint32_t)rec[1] | ((uint32_t)rec[2] << 8) | ((uint32_t)rec[3] << 16) | ((uint32_t)rec[4] << 24);
		size_t l = (size_t)len - 5u;
		if (l > sizeof b->label - 1u)
			l = sizeof b->label - 1u;
		memcpy(b->label, rec + 5, l);
		b->label[l] = 0;
	}
	hbd.n = n;
	hbd.loaded = true;
	hbd.busy = false;
	ui_dirty();
}

static void hud_buddy_load_job(void *ctx)
{
	(void)ctx;
	hud_buddy_load();
}

static void hud_buddy_job(void *ctx)
{
	(void)ctx;
	static uint8_t rec[5 + 16];
	bool ok;
	if (hbd.remove_key) {
		ok = codeplug_kv_remove(hbd.remove_key);
		hbd.remove_key = 0;
	} else {
		uint16_t key = HUD_BUDDY_KEY;	// the first key no buddy has
		for (bool clash = true; clash && key < HUD_BUDDY_KEY + HUD_BUDDY_MAX;) {
			clash = false;
			for (uint8_t i = 0; i < hbd.n; i++)
				if (hbd.list[i].key == key) {
					clash = true;
					key++;
					break;
				}
		}
		size_t l = strlen(hbd.add.label);
		rec[0] = HUD_BUDDY_DMR;
		for (int k = 0; k < 4; k++)
			rec[1 + k] = (uint8_t)(hbd.add.id >> (8 * k));
		memcpy(rec + 5, hbd.add.label, l);
		ok = key < HUD_BUDDY_KEY + HUD_BUDDY_MAX && codeplug_kv_set(key, rec, (uint16_t)(5u + l));
	}
	if (!ok)
		ui_toast(HUD_ES("BUDDIES: NOT SAVED", "AMIGOS: NO GUARDADO"));
	hud_buddy_load();
}

static uint8_t hud_buddy_count(void)
{
	if (!hbd.loaded && !hbd.busy && !storage_job_busy()) {
		hbd.busy = true;	// before the post: the storage task may finish the job first
		if (!storage_job_post(hud_buddy_load_job, NULL))
			hbd.busy = false;
	}
	return hbd.n;
}

static int hud_buddy_find(uint32_t id)
{
	for (uint8_t i = 0; i < hud_buddy_count(); i++)
		if (hbd.list[i].id == id)
			return i;
	return -1;
}

// Add the station, or take them off when they are a buddy already
static void hud_buddy_toggle(uint32_t id, const char *label)
{
	if (!hbd.loaded || hbd.busy || storage_job_busy() || id == 0) {
		ui_toast(HUD_ES("BUDDIES: TRY AGAIN", "AMIGOS: REINTENTA"));
		return;
	}
	int i = hud_buddy_find(id);
	if (i < 0 && hbd.n >= HUD_BUDDY_MAX) {
		ui_toast(HUD_ES("BUDDIES: LIST FULL (16)", "AMIGOS: LISTA LLENA (16)"));
		return;
	}
	hbd.remove_key = i >= 0 ? hbd.list[i].key : 0;
	hbd.add.id = id;
	str_copy(hbd.add.label, sizeof hbd.add.label, label);
	hbd.busy = true;
	if (storage_job_post(hud_buddy_job, NULL))
		ui_toast(i >= 0 ? HUD_ES("REMOVED FROM BUDDIES", "QUITADO DE AMIGOS") : HUD_ES("ADDED TO BUDDIES", "A\xD1" "ADIDO A AMIGOS"));
	else
		hbd.busy = false;
}

// The buddies list (Command Center key 5): OK on a row asks, OK again takes the buddy off
static uint8_t hbd_sel, hbd_top;
static int hbd_ask = -1;

static void hud_buddies_enter(void)
{
	hbd_sel = 0;
	hbd_ask = -1;
	hud_buddy_count();
}

static bool hud_buddies_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_REPEAT)
		return false;
	uint8_t n = hud_buddy_count();
	switch (ev->action) {
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		if (n)
			hbd_sel = (uint8_t)(ev->action == ACT_NAV_UP ? (hbd_sel ? hbd_sel - 1 : n - 1) : (hbd_sel + 1u < n ? hbd_sel + 1 : 0));
		hbd_ask = -1;
		return true;
	case ACT_SELECT:
		if (hbd_sel >= n)
			return true;
		if (hbd_ask != hbd_sel) {
			hbd_ask = hbd_sel;
			return true;
		}
		hud_buddy_toggle(hbd.list[hbd_sel].id, hbd.list[hbd_sel].label);
		hbd_ask = -1;
		if (hbd_sel && hbd_sel + 1u >= n)
			hbd_sel--;
		return true;
	default:
		return false;
	}
}


// ---- Capsule+: other screens' pages in the HUD or Bubble look (Tools > Position, ui_gps.c) ------------------------
// ui_hud_page_begin draws the strip and the title band and returns the first row's y, or -1 where the stock look
// draws. Rows are "LABEL ... VALUE" lines with a rule under each; a big line leads with a word in a panel
static char hp_s[40];	// one buffer for these pages' upper-case text, used a line at a time (main RAM is short)

int ui_hud_page_begin(const char *title, const char *right)
{
	if (!hud_active() || gfx_width() < 150)
		return -1;
	hud_upper(hp_s, sizeof hp_s, title);
	hud_clear();
	hud_strip(ui_view(), &ui_st);
	return hud_title(HUD_BODY_Y, hp_s, right, hc.amber) + (hud_small() ? 1 : 4);	// right: digits, as given
}

int ui_hud_page_bottom(void)
{
	return HUD_BAR_Y - 2;
}

static color_t hud_tone(int tone)
{
	return tone == 1 ? hc.dim : tone == 2 ? hc.rx : tone == 3 ? hc.amber : hc.white;
}

bool ui_hud_page_row(int *y, const char *label, const char *value, int tone)
{
	bool sm = hud_small();
	int rh = sm ? 12 : 22, w = gfx_width(), x0 = HUD_PAD + (sm ? 3 : 8), x1 = w - HUD_PAD - (sm ? 3 : 8);
	if (*y + rh > ui_hud_page_bottom())
		return false;
	int cy = *y + rh / 2 - 1, lw = 0;
	if (label != NULL && label[0]) {
		hud_upper(hp_s, sizeof hp_s, label);
		lw = hud_text(hs(11), x0, cy, hp_s, hc.prim, HL, (x1 - x0) / 2) + (sm ? 4 : 10);
	}
	hud_upper(hp_s, sizeof hp_s, value);
	hud_text(hs(14), lw ? x1 : x0, cy, hp_s, hud_tone(tone), lw ? HR : HL, x1 - x0 - lw);
	gfx_fill(HUD_PAD + 2, *y + rh - 1, w - 2 * HUD_PAD - 4, 1, hc.line);
	*y += rh;
	return true;
}

void ui_hud_page_big(int *y, const char *left, int tone, const char *right)
{
	bool sm = hud_small();
	int ph = sm ? 20 : 40, w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD, rw = 0;
	color_t c = hud_tone(tone);
	hu_panel(x0, *y, bw, ph, sm ? 4 : 9, HU_TL | HU_BR, hc.panel, c, sm ? 1 : 2);
	int cy = *y + ph / 2 - 1;
	if (right != NULL && right[0]) {
		hud_upper(hp_s, sizeof hp_s, right);
		rw = hud_text(hs(24), x0 + bw - (sm ? 5 : 12), cy, hp_s, hc.white, HR, bw / 2) + 8;
	}
	hud_upper(hp_s, sizeof hp_s, left);
	if (rw)
		hud_text(hs(24), x0 + (sm ? 5 : 12), cy, hp_s, c, HL, bw - rw - (sm ? 10 : 24));
	else
		hud_text(hs(24), w / 2, cy, hp_s, c, HC, bw - (sm ? 10 : 24));
	*y += ph + (sm ? 2 : 6);
}

// A PIN's four places as boxes: filled for each digit typed (the fonts have no masking character in common)
void ui_hud_page_pins(int *y, int typed)
{
	bool sm = hud_small();
	int bs = sm ? 12 : 26, gap = sm ? 8 : 16, w = gfx_width(), x = (w - 4 * bs - 3 * gap) / 2;
	for (int i = 0; i < 4; i++, x += bs + gap) {
		color_t c = i < typed ? (typed == 4 ? hc.rx : hc.amber) : hc.line;
		gfx_fill(x, *y, bs, 2, c), gfx_fill(x, *y + bs - 2, bs, 2, c);
		gfx_fill(x, *y, 2, bs, c), gfx_fill(x + bs - 2, *y, 2, bs, c);
		if (i < typed)
			gfx_fill(x + 5, *y + 5, bs - 10, bs - 10, c);
	}
	*y += bs + (sm ? 3 : 10);
}

void ui_hud_page_end(const char *left, const char *right)
{
	hud_keys(&ui_st, left, right);
	ui_draw_banner(&ui_st);
}

static void hud_buddies_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_state_t *s = &ui_st;
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	static char t1[32], t2[32];
	sbuf_t b;
	uint8_t n = hud_buddy_count();
	hud_clear();
	hud_strip(v, s);
	sb_init(&b, t1, sizeof t1);
	sb_u32(&b, n, 1);
	sb_str(&b, "/16");
	int y = hud_title(HUD_BODY_Y, HUD_ES("BUDDIES", "AMIGOS"), t1, hc.amber);
	bool sm = hud_small();
	if (n == 0 && sm) {
		hu_panel(x0, y + 4, bw, 60, 5, HU_TL | HU_BR, hc.panel, hc.amber, 1);
		hud_text(11, w / 2, y + 18, HUD_ES("NO BUDDIES YET", "A\xDAN SIN AMIGOS"), hc.amber, HC, bw - 8);
		hud_text(9, w / 2, y + 36, HUD_ES("PRESS # ON A CALL", "PULSA # EN LLAMADA"), hc.dim, HC, bw - 8);
		hud_text(9, w / 2, y + 48, HUD_ES("TO ADD A BUDDY", "PARA A\xD1" "ADIR AMIGO"), hc.dim, HC, bw - 8);
		hud_keys(s, "", HUD_ES("BACK", "ATR\xC1S"));
		ui_draw_banner(s);
		return;
	}
	if (n == 0) {
		hu_panel(x0, y + 10, bw, 96, 9, HU_TL | HU_BR, hc.panel, hc.amber, 1);
		hud_text(14, w / 2, y + 34, HUD_ES("NO BUDDIES YET", "A\xDAN SIN AMIGOS"), hc.amber, HC, bw - 20);
		hud_text(11, w / 2, y + 60, HUD_ES("PRESS # WHILE A STATION", "PULSA # AL O\xCDR"), hc.dim, HC, bw - 20);
		hud_text(11, w / 2, y + 78, HUD_ES("IS HEARD TO ADD THEM", "UNA ESTACI\xD3N"), hc.dim, HC, bw - 20);
		hud_keys(s, "", HUD_ES("BACK", "ATR\xC1S"));
		ui_draw_banner(s);
		return;
	}
	int rowh = sm ? 27 : 46, rows = (HUD_BAR_Y - 3 - y) / rowh;
	if (rows < 1)
		rows = 1;
	if (hbd_sel >= n)
		hbd_sel = (uint8_t)(n - 1);
	if (hbd_sel < hbd_top)
		hbd_top = hbd_sel;
	if (hbd_sel >= hbd_top + rows)
		hbd_top = (uint8_t)(hbd_sel - rows + 1);
	for (int r = 0; r < rows && hbd_top + r < n; r++) {
		uint8_t i = (uint8_t)(hbd_top + r);
		const hud_buddy_t *bd = &hbd.list[i];
		bool focus = i == hbd_sel, ask = focus && hbd_ask == (int)i;
		int ry = y + r * rowh;
		hu_panel(x0, ry, bw, rowh - 2, sm ? 4 : 8, HU_TL | HU_BR, ask ? hc.tx : focus ? hc.amber : hc.panel,
			 focus ? hc.white : hc.dim, focus ? 2 : 1);
		color_t fg = focus ? hc.ink : hc.white, sub = focus ? hc.ink : hc.dim;
		// the star badge
		int sx = x0 + (sm ? 7 : 14), sy = ry + rowh / 2 - 1;
		for (int k = 0; k < 5; k++)
			gfx_fill(sx - k, sy - 4 + k, 2 * k + 1, 1, focus ? hc.ink : hc.amber),
			gfx_fill(sx - k, sy + 4 - k, 2 * k + 1, 1, focus ? hc.ink : hc.amber);
		hud_upper(t1, sizeof t1, bd->label);
		int tx0 = x0 + (sm ? 16 : 28);
		hud_text(hs(18), tx0, ry + (sm ? 7 : 15), t1, fg, HL, bw - (sm ? 20 : 40));
		sb_init(&b, t2, sizeof t2);
		if (ask) {
			sb_str(&b, HUD_ES("OK AGAIN: REMOVE", "OK OTRA VEZ: QUITAR"));
		} else {
			sb_str(&b, "ID ");
			sb_u32(&b, bd->id, 1);
		}
		hud_text(hs(11), tx0, ry + (sm ? 17 : 33), t2, sub, HL, bw - (sm ? 20 : 40));
	}
	hud_keys(s, HUD_ES("REMOVE", "QUITAR"), HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
}

const ui_scr_def_t hud_buddies_screen;
const ui_scr_def_t hud_buddies_screen = {
	.name = "buddies", .flags = SF_FIELD, .key = hud_buddies_key, .draw = hud_buddies_draw, .enter = hud_buddies_enter,
};

// The panel shows 16 colours: the flag on screen takes its entries before the shades do
static void fl_reserve(void)
{
	unsigned m = 0;
	if (hp.shown || (hp.live && ui_frame()->scr == SCR_HOME))	// the receive window, or single watch's caller
		m = fl_colors(fl_of(hp.src));
	else if (ui_frame()->scr == SCR_LOGBOOK)
		m = 1u << FC_R | 1u << FC_B | 1u << FC_Y | 1u << FC_G;
	for (unsigned i = 0; i < FC_N; i++)
		if (m >> i & 1u)
			gfx_reserve(fl_c(i));
}

// Where the caller is, when the name the radio shows has no place in it: the ID database's entry for the ID, then
// the talker alias ("QD9ABC Christopher W, Boston MA": the words after its comma)
static void hud_pop_place(const radio_view_t *v, bool db)
{
#if CONFIG_DMR
	static char tc[24], tn[32], tl[40];
	static char text[DMR_IDDB_TEXT_MAX + 1];
	if (db && !hp.loc[0] && dmr_iddb_lookup != NULL && dmr_iddb_lookup(hp.src, text, sizeof text) && text[0]) {
		hud_split_caller(text, hp.src, tc, sizeof tc, tn, sizeof tn, tl, sizeof tl);
		if (tl[0])
			str_copy(hp.loc, sizeof hp.loc, tl);
		if (!hp.name[0] && tn[0])
			str_copy(hp.name, sizeof hp.name, tn);
	}
	if (!hp.loc[0] && v->dmr.alias[0]) {
		static char head[RADIO_ALIAS_MAX + 1];
		str_copy(head, sizeof head, v->dmr.alias);
		char *c = strstr(head, " - ");
		if (c != NULL) {
			*c = 0;
			c += 3;
		} else if ((c = strchr(head, ',')) != NULL) {
			*c++ = 0;
		}
		if (c != NULL) {
			while (*c == ' ')
				c++;
			if (*c)
				hud_upper(hp.loc, sizeof hp.loc, c);
			if (!hp.name[0]) {
				hud_split_caller(head, hp.src, tc, sizeof tc, tn, sizeof tn, tl, sizeof tl);
				str_copy(hp.name, sizeof hp.name, tn);
			}
		}
	}
#else
	(void)v;
	(void)db;
#endif
}

// Called by the radio screen's tick: opens, fills and closes the Incoming RX window. True: draw again
bool hud_tick(const radio_view_t *v, uint32_t now_ms);
bool hud_tick(const radio_view_t *v, uint32_t now_ms)
{
	if (!hud_active())
		return false;
	hud_now_ms = now_ms;
#if CONFIG_SATELLITE_TLE
	if (hst.mode != HST_OFF && ui_frame()->scr != SCR_SATTRACK)
		hud_sattrack_stop();
#endif
	if (v->scope.on && !hsc.stop_sent && ui_frame()->scr != SCR_SCOPE) {
		radio_req_scope(0, 0, 0, 0);
		hsc.stop_sent = true;
	}
	bool was = hp.shown, live = false, redraw = false;
	uint32_t src = 0;
#if CONFIG_DMR
	live = v->ch.mode == RADIO_MODE_DMR && v->state == RS_RX && v->dmr.active &&
	       (v->dmr.state == RDMR_RX || v->dmr.state == RDMR_RX_OTHER) && v->dmr.call.src;
	if (live)
		src = v->dmr.call.src;
#endif
	fl_save_poll();
	if (hud_unknown(v)) {	// no caller to look up, count or add as a buddy: the window just says so
		live = true;
		src = HUD_SRC_UNKNOWN;
		if (hp.src != src) {
			hp.src = src;
			hp.shown = false;
			hp.buddy = false;
		}
	}
	if (!live) {
		hp.closed = 0;
		hp.buddy = false;
	} else if (src != HUD_SRC_UNKNOWN) {
		if (src != hp.heard_src || now_ms - hp.heard_ms > 5000u) {
			// the first from a country: the receive window says so, or a toast where it doesn't open
			if (fl_heard(src) && !hud_pop_context(&ui_st)) {
				static char msg[32];
				sbuf_t m;
				sb_init(&m, msg, sizeof msg);
				sb_str(&m, HUD_ES("NEW: ", "NUEVO: "));
				int k = fl_of(src);
				sb_str(&m, k < (int)FL_FLAGS ? fl_name(k) : fl_more[k - (int)FL_FLAGS].cc);
				ui_toast(msg);
			}
			bool b = hud_buddy_find(src) >= 0;
			if (b && !(hp.buddy && src == hp.heard_src))
				ui_svc_beep(UI_BEEP_MESSAGE);	// a buddy on the air
			hp.buddy = b;
#if CONFIG_DMR
			if (src != hp.src) {	// the caller's text now, for # as well as the window
				sbuf_t b2;
				hud_split_caller(hud_caller_text(src, v->dmr.call.src_name), src, hp.call, sizeof hp.call,
						 hp.name, sizeof hp.name, hp.loc, sizeof hp.loc);
				sb_init(&b2, hp.tg, sizeof hp.tg);
				sb_target(&b2, v->dmr.call.dst, !v->dmr.call.group, v->dmr.call.dst_name);
				hp.src = src;
				hp.shown = false;
				hud_pop_place(v, true);
			}
#endif
		}
		hp.heard_src = src;
		hp.heard_ms = now_ms;
	}
	if (live && src != hp.closed && hud_pop_context(&ui_st)) {
		if (!hp.shown) {
			hp.pane = 0xFF;
#if CONFIG_DUAL_WATCH
			for (int i = 0; i < 2; i++)
				if (ui_st.dual.on && ui_st.dual.pane[i].rx)
					hp.pane = (uint8_t)i;
#endif
			if (!hp.held)
				hp.since = now_ms;
			hp.shown = true;
			redraw = true;
		} else if (src != HUD_SRC_UNKNOWN && !hp.loc[0]) {
			hud_pop_place(v, false);
			redraw = hp.loc[0] != 0;
		}
		hp.last = now_ms;
		int16_t dbm = v->rssi_dbm;
#if CONFIG_DUAL_WATCH
		if (hp.pane <= 1 && ui_st.dual.pane[hp.pane].rssi_dbm < 0)
			dbm = ui_st.dual.pane[hp.pane].rssi_dbm;
#endif
		if (hp.shown && (dbm / 3 != hp.dbm / 3 || !hp.live))
			redraw = true;	// draw the meter again
		hp.dbm = dbm;
	}
	if (hp.shown && hp.live && !live)
		redraw = true;
	hp.live = live;
	if (hp.shown && !hp.held &&
	    (now_ms - hp.since > HUD_POP_MS || (!live && now_ms - hp.last > HUD_POP_LINGER))) {
		hp.shown = false;
		hp.closed = live ? src : 0;
	}
	if (hp.shown && !hud_pop_context(&ui_st)) {
		hp.shown = false;
		hp.held = false;
	}
	return redraw || hp.shown != was;
}

// Long BACK (Home from anywhere) lands on the Command Center
void hud_go_home(void);
void hud_go_home(void)
{
	hp.cmd = false;		// Home is the watch (dual, or single); the Command Center is SK1 held
}

// SK1 held, from anywhere: the Command Center over Home
bool hud_open_cmd(void);
bool hud_open_cmd(void)
{
	if (!hud_active())
		return false;
	ui_go_home();
	hp.cmd = true;
	return true;
}

// Home's keys before the radio's own: the Incoming RX window, then the Command Center's shortcuts. True: used
bool hud_home_key(const input_event_t *ev, const radio_view_t *v);
bool hud_home_key(const input_event_t *ev, const radio_view_t *v)
{
	if (!hud_active() || !hud_home_ok(v))
		return false;
	bool press = ev->gesture == GESTURE_PRESS;
	if (press && ev->action == ACT_CONTEXT && !ui_st.entry && !ui_st.scanning && hp.heard_src &&
	    hud_now_ms - hp.heard_ms < 120000u) {
		hud_buddy_toggle(hp.heard_src, hp.src == hp.heard_src && hp.call[0] ? hp.call : "");
		return true;
	}
	if (hp.shown && hud_pop_context(&ui_st)) {
		if (press && ev->action == ACT_SELECT) {
			hp.held = !hp.held;
			return true;
		}
		if (press && ev->action == ACT_BACK) {
			hp.shown = hp.held = false;
			hp.closed = hp.src;
			return true;
		}
	}
	if (!hp.cmd) {
#if CONFIG_DUAL_WATCH
		// Back on the dual watch screen is its A/B key: the other channel
		if (press && ev->action == ACT_BACK && !ui_st.entry && ui_st.dual.on) {
			ui_dual_ab_key();
			return true;
		}
#endif
#if CONFIG_YSF
		// single watch on a System Fusion channel: Back opens WIRES-X, once nothing else is waiting for it
		if (press && ev->action == ACT_BACK && !ui_st.entry && !ui_st.scanning && ui_st.banner.kind == UI_BANNER_NONE &&
		    hud_wx_key(ui_view())) {
			ui_push(SCR_YSF_WX, 0);
			return true;
		}
#endif
		return false;
	}
	bool digit = ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9;
	if (digit && ev->gesture == GESTURE_LONG)
		return true;
	if (!press)
		return false;
	switch (ev->action) {
	case ACT_DIGIT_1:
		hp.cmd = false;
		return true;
	case ACT_DIGIT_2:
		ui_scan_toggle();
		hp.cmd = false;
		return true;
	case ACT_DIGIT_3:
#if CONFIG_SATELLITE_TLE
		ui_push(SCR_SATSEL, 0);
#else
		ui_toast(HUD_ES("Sat Track: not in this build", "Sat\xE9lites: no incluido"));
#endif
		return true;
	case ACT_DIGIT_4:
		ui_push(SCR_SCOPE, 0);
		return true;
	case ACT_DIGIT_5:
		ui_push(SCR_BUDDIES, 0);
		return true;
	case ACT_BACK:
		hp.cmd = false;		// back to the watch
		return true;
	default:
		break;
	}
	if (digit) {
		ui_toast(TR(HOME_TOAST_KEY_NOT_USED, "Not used here"));
		return true;
	}
	return false;
}

// ---- the Command Center -------------------------------------------------------------------------------------------

// A position as a 6 character grid square (Maidenhead)
static void hud_grid(char *out, int32_t lat_e7, int32_t lon_e7)
{
	uint32_t lo = (uint32_t)(lon_e7 + 1800000000), la = (uint32_t)(lat_e7 + 900000000);
	uint32_t lo_sub = 5u * 10000000u / 60u, la_sub = 25u * 1000000u / 60u;	// 5' and 2.5'
	out[0] = (char)('A' + lo / 200000000u);
	out[1] = (char)('A' + la / 100000000u);
	out[2] = (char)('0' + lo % 200000000u / 20000000u);
	out[3] = (char)('0' + la % 100000000u / 10000000u);
	out[4] = (char)('a' + lo % 20000000u / lo_sub);
	out[5] = (char)('a' + la % 10000000u / la_sub);
	out[6] = 0;
}

static void hud_cmd_label(int x, int y, const char *word, color_t col)
{
	gfx_fill(x, y - 4, 3, 9, col);
	hud_text(11, x + 7, y, word, col, HL, 110);
}

static void hud_cmd_channel(const radio_view_t *v, const ui_state_t *s, int i, int x, int y, int pw, int ph)
{
	static char buf[64], up[64];
	sbuf_t b;
	bool on = i == 0, sel = true, dual = false;
	bool tx = false, rx = false;
	buf[0] = 0;
#if CONFIG_DUAL_WATCH
	if (s->dual.on) {
		on = dual = true;
		sel = s->dual.sel == i;
		tx = sel && v->state == RS_TX;
		rx = !tx && s->dual.pane[i].rx;
		dual_name(s, i, buf, sizeof buf);
	}
#endif
	if (i == 0 && !buf[0]) {
		str_copy(buf, sizeof buf, v->vfo ? "VFO" : v->ch.name);
		tx = v->state == RS_TX;
		rx = v->state == RS_RX;
	}
	color_t edge = tx ? hc.tx : rx ? hc.rx : on && sel ? hc.amber : hc.line;
	hu_panel(x, y, pw, ph, 9, i ? HU_TR | HU_BL : HU_TL | HU_BR, hc.panel, edge, on && sel ? 2 : 1);
	int ix = x + 8, iw = pw - 19;
	const char *ab = i ? "B" : "A";
	if (tx)
		hu_tag(ix, y + 6, 20, 16, ab, hc.tx, 0, hc.white);
	else if (rx)
		hu_tag(ix, y + 6, 20, 16, ab, hc.rx, 0, hc.ink);
	else if (on && sel)
		hu_tag(ix, y + 6, 20, 16, ab, hc.amber, 0, hc.ink);
	else
		hu_tag(ix, y + 6, 20, 16, ab, 0, hc.dim, hc.dim);
	hud_text(11, ix + iw, y + 14, tx ? "TX" : rx ? "RX" : on ? HUD_ES("STBY", "ESP") : HUD_ES("OFF", "NO"), tx ? hc.tx : rx ? hc.rx : hc.dim,
		 HR, iw - 26);
	if (!on) {
		hud_text(14, ix, y + 34, HUD_ES("DUAL OFF", "DUAL APAGADO"), hc.line, HL, iw);
		hud_text(11, ix, y + ph - 13, HUD_ES("PRESS SK2", "PULSA SK2"), hc.line, HL, iw);
		return;
	}
	hud_upper(up, sizeof up, buf);
	hud_text(14, ix, y + 34, up, sel ? hc.white : hc.dim, HL, iw);
	sb_init(&b, up, sizeof up);
	if (i == 0 || !dual) {
		if (v->ch.mode == RADIO_MODE_FM) {
			sb_str(&b, "FM ");
			sb_str(&b, v->ch.bw == RADIO_BW_25K ? "25K" : "12.5K");
		}
#if CONFIG_DMR
		else {
			sb_str(&b, "DMR TS");
			sb_u32(&b, v->dmr.ts, 1);
			sb_str(&b, " CC");
			sb_u32(&b, v->dmr.cc, 1);
		}
#endif
	} else {
		sb_str(&b, HUD_ES("WATCH", "ESCUCHA"));
	}
	hud_text(11, ix, y + ph - 13, up, hc.dim, HL, iw);
}

static void hud_cmd_tile(int x, int y, int pw, int ph, const char *title, const char *big, color_t bc,
			 const char *small, unsigned cut)
{
	hu_panel(x, y, pw, ph, 9, cut, hc.panel, hc.dim, 1);
	hud_cmd_label(x + 8, y + 12, title, hc.prim);
	hud_text(18, x + 8, y + 30, big, bc, HL, pw - 19);
	hud_text(11, x + 8, y + ph - 12, small, hc.dim, HL, pw - 19);
}

static void hud_cmd_key(int x, int y, int pw, int ph, char digit, const char *word, const char *sub, bool live)
{
	hu_panel(x, y, pw, ph, 8, HU_TL | HU_BR, hc.panel, live ? hc.prim : hc.line, 1);
	char d[2] = { digit, 0 };
	int bs = ph - 22, bx = x + 7, by = y + (ph - 4 - bs) / 2;
	color_t key = BUB_ON() ? hc.amber : hc.prim;	// the Bubble look: its selection colour, which its ink reads on
	hu_fill(bx, by, bs, bs, 4, HU_TR | HU_BL, live ? key : hc.line);
	hud_text(18, bx + bs / 2, by + bs / 2, d, hc.ink, HC, bs);
	int tx = bx + bs + 8, tw = x + pw - 10 - tx;
	hud_text(14, tx, y + 15, word, live ? hc.white : hc.dim, HL, tw);
	hud_text(11, tx, y + ph - 16, sub, live ? hc.dim : hc.line, HL, tw);
}

// The Command Center's position line: "FN42LI" and "9 SATS 43M" with a fix (2), "NO FIX" and the satellites in view
// while searching (1), "NO GPS" (0)
static int hud_cmd_gps(char *g1, size_t n1, char *g2, size_t n2)
{
	sbuf_t b;
	ui_position_t pos;
	str_copy(g1, n1, HUD_ES("NO GPS", "SIN GPS"));
	g2[0] = 0;
	if (!ui_svc_position(&pos))
		return 0;
	if (!pos.fix) {
		str_copy(g1, n1, HUD_ES("NO FIX", "SIN FIJAR"));
		sb_init(&b, g2, n2);
		sb_u32(&b, pos.in_view, 1);
		sb_str(&b, HUD_ES(" IN VIEW", " A LA VISTA"));
		return 1;
	}
	hud_grid(g1, pos.lat_e7, pos.lon_e7);
	for (char *c = g1 + 4; *c; c++)
		*c = (char)(*c - 'a' + 'A');
	sb_init(&b, g2, n2);
	sb_u32(&b, pos.sats, 1);
	sb_str(&b, " SATS");
	if (pos.alt_ok) {
		sb_str(&b, " ");
		sb_u32(&b, pos.alt_m < 0 ? 0u : (uint32_t)pos.alt_m, 1);
		sb_str(&b, "M");
	}
	return 2;
}

// The next pass of any loaded satellite (the prediction runs once the radio has orbit data): its name and "UP NOW"
// (2) or "AOS 1H5M" (1); "--:--" and why not (0)
static int hud_cmd_sat(char *s1, size_t n1, char *s2, size_t n2)
{
#if CONFIG_SATELLITE_TLE
	sbuf_t b;
	radio_satellite_pass_t p;
	satellite_record_brief_t rec;
	// once, and while there is no orbit data again every 10 s: data sent over the cable shows without a restart
	static uint32_t asked_ms;
	uint32_t now = hal_millis();
	if (!hst.scanned || (ui_svc_satellite_count() == 0 && now - asked_ms >= 10000u)) {
		ui_svc_satellite_scan(true);
		hst.scanned = true;
		asked_ms = now;
	}
	if (ui_svc_satellite_pass(0, &p) && ui_svc_satellite_summary(p.record_index, &rec)) {
		hud_upper(s1, n1, rec.name);
		sb_init(&b, s2, n2);
		if (p.visible_now) {
			sb_str(&b, HUD_ES("UP NOW", "ARRIBA"));
			return 2;
		}
		sb_str(&b, "AOS ");
		if (p.aos_minutes >= 60u) {
			sb_u32(&b, p.aos_minutes / 60u, 1);
			sb_chr(&b, 'H');
		}
		sb_u32(&b, p.aos_minutes % 60u, 1);
		sb_chr(&b, 'M');
		return 1;
	}
	str_copy(s1, n1, "--:--");
	str_copy(s2, n2, ui_svc_satellite_count() ? HUD_ES("PREDICTING", "CALCULANDO") : HUD_ES("NO DATA", "SIN DATOS"));
	return 0;
#else
	str_copy(s1, n1, "--:--");
	str_copy(s2, n2, HUD_ES("NO DATA", "SIN DATOS"));
	return 0;
#endif
}

static void hud_home_cmd(const radio_view_t *v, const ui_state_t *s)
{
	int w = gfx_width();
	int x0 = HUD_PAD, bw = w - 2 * HUD_PAD, half = bw / 2;
	int y = HUD_BODY_Y + 2;
	hud_clear();
	hud_strip(v, s);

	// the title band: ready (green) or scanning (amber)
	y = hud_title(y - 2, HUD_ES("COMMAND CENTER", "CENTRO DE MANDO"), NULL, 0);
	hu_fill(x0 + bw - 24, y - 21, 12, 10, 3, HU_TR | HU_BL, s->scanning ? hc.amber : hc.rx);	// ready / scanning

	// the two channels
	hud_cmd_channel(v, s, 0, x0, y, half + 1, 64);
	hud_cmd_channel(v, s, 1, x0 + half - 1, y, bw - half + 1, 64);
	y += 66;

	// position and satellite
	static char g1[24], g2[24], s1[24], s2[24];
	int gk = hud_cmd_gps(g1, sizeof g1, g2, sizeof g2);
	hud_cmd_tile(x0, y, half + 1, 58, "GPS", g1, gk == 2 ? hc.white : gk == 1 ? hc.amber : hc.dim, g2, HU_TL | HU_BR);
	int sk = hud_cmd_sat(s1, sizeof s1, s2, sizeof s2);
	hud_cmd_tile(x0 + half - 1, y, bw - half + 1, 58, HUD_ES("SAT PASS", "PASO SAT"), s1, sk == 2 ? hc.rx : sk == 1 ? hc.white : hc.line, s2,
		     HU_TR | HU_BL);
	y += 60;

	// the shortcuts
	int kh = (HUD_BAR_Y - 2 - y) / 2;
	hud_cmd_key(x0, y, half + 1, kh, '1', "RADIO", HUD_ES("VIEW", "VISTA"), true);
	hud_cmd_key(x0 + half - 1, y, bw - half + 1, kh, '2', HUD_ES("SCAN", "SCAN"), s->scanning ? HUD_ES("ON", "S\xCD") : HUD_ES("START", "INICIAR"), true);
	hud_cmd_key(x0, y + kh, half + 1, kh, '3', HUD_ES("SAT TRK", "SATS"), CONFIG_SATELLITE_TLE ? HUD_ES("PASSES", "PASOS") : HUD_ES("NOT BUILT", "NO HAY"), CONFIG_SATELLITE_TLE);
	hud_cmd_key(x0 + half - 1, y + kh, bw - half + 1, kh, '4', HUD_ES("SCOPE", "BANDA"), "1.2 MHZ", true);
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), HUD_ES("BACK", "ATR\xC1S"));
}

// ---- the Incoming RX window ---------------------------------------------------------------------------------------

// The Incoming RX window: the call sign, the name and ID beside the S-meter, then the station's location across the
// whole window (on two lines when it is long) and the talkgroup. HOLD and CLOSE are the soft keys
// The Incoming RX window for a call with no caller ID (both screen sizes)
static __attribute__((noinline)) void hud_popup_unknown(const ui_state_t *s)
{
	bool sm = hud_small();
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD, y = HUD_BODY_Y, h = HUD_BAR_Y - 2 - y;
	int cx = w / 2, iw = bw - (sm ? 10 : 24);
	gfx_fill(0, y - 1, w, h + 2, hc.bg);
	hu_panel(x0, y, bw, h, sm ? 7 : 14, HU_TL | HU_BR, hc.panel, hc.rx, 2);
	hud_text(hs(14), cx, y + h * 11 / 100, hp.pane > 1 ? HUD_ES("INCOMING RX", "RX ENTRANTE") : hp.pane ? HUD_ES("INCOMING RX  B", "RX ENTRANTE  B") : HUD_ES("INCOMING RX  A", "RX ENTRANTE  A"),
		 hc.rx, HC, iw);
	gfx_fill(x0 + (sm ? 5 : 12), y + h * 22 / 100, iw, 1, hc.line);
	hud_text(hs(24), cx, y + h * 39 / 100, HUD_ES("UNKNOWN", "ESTACI\xD3N"), hc.rx, HC, iw);
	hud_text(hs(24), cx, y + h * 57 / 100, HUD_ES("CALLER", "DESCONOCIDA"), hc.rx, HC, iw);
	hud_text(hs(14), cx, y + h * 76 / 100, HUD_ES("NO ID RECEIVED", "SIN ID RECIBIDO"), hc.white, HC, iw);
	hud_text(hs(11), cx, y + h * 90 / 100, HUD_ES("DIGITAL MONITOR", "MONITOR DIGITAL"), hc.dim, HC, iw);
	hud_keys(s, hp.held ? HUD_ES("FREE", "SOLTAR") : HUD_ES("HOLD", "FIJAR"), HUD_ES("CLOSE", "CERRAR"));
}

#if CONFIG_UI_KRAKEN
static __attribute__((noinline)) void kr_popup(const ui_state_t *s);	// kraken_ui.inc
static bool kr_on(void);	// bubble_ui.inc
#endif

static void hud_popup(const ui_state_t *s)
{
	if (hp.src == HUD_SRC_UNKNOWN) {
		hud_popup_unknown(s);
		return;
	}
#if CONFIG_UI_KRAKEN
	if (kr_on()) {
		kr_popup(s);
		return;
	}
#endif
	int w = gfx_width();
	int x0 = HUD_PAD + 4, bw = w - 2 * x0, y0 = HUD_BODY_Y + 8, h = HUD_BAR_Y - 6 - y0;
	gfx_fill(x0 - 4, y0 - 5, bw + 8, h + 9, hc.bg);
	color_t edge = hp.buddy ? hc.amber : hc.rx;
	hu_panel(x0, y0, bw, h, 14, HU_TL | HU_BR, hc.panel, edge, 2);
	hu_corner(x0 + bw - 5, y0, -1, 1, 22, edge);
	hu_corner(x0, y0 + h - 8, 1, -1, 22, edge);
	int ix = x0 + 12, iw = bw - 27, cy = y0 + 15;
	int tags = 0;
	if (hp.pane <= 1) {
		hu_tag(ix + iw - 22, cy - 8, 22, 16, hp.pane ? "B" : "A", hc.rx, 0, hc.ink);
		tags = 28;
	}
	if (hp.held) {
		hu_tag(ix + iw - tags - 48, cy - 8, 48, 16, HUD_ES("HELD", "FIJO"), hc.amber, 0, hc.ink);
		tags += 54;
	}
	if (hp.buddy) {	// a gold star and the buddy line
		for (int k = 0; k < 6; k++)
			gfx_fill(ix + 5 - k, cy - 5 + k, 2 * k + 1, 1, hc.amber), gfx_fill(ix + 5 - k, cy + 5 - k, 2 * k + 1, 1, hc.amber);
		hud_text(11, ix + 16, cy, HUD_ES("BUDDY ON THE AIR", "AMIGO EN EL AIRE"), hc.amber, HL, iw - 16 - tags);
	} else if (fl.new_src == hp.src) {
		static char nc[24];
		sbuf_t nb;
		sb_init(&nb, nc, sizeof nc);
		sb_str(&nb, HUD_ES("NEW COUNTRY! #", "PA\xCDS NUEVO! #"));
		sb_u32(&nb, fl_count(), 1);
		hu_chev(ix, cy, 10, hc.amber);
		hud_text(11, ix + 16, cy, nc, hc.amber, HL, iw - 16 - tags);
	} else {
		hu_chev(ix, cy, 10, hc.rx);
		hud_text(11, ix + 16, cy, HUD_ES("INCOMING RX", "RX ENTRANTE"), hc.rx, HL, iw - 16 - tags);
	}
	hu_ruler(ix, y0 + 29, iw);
	// the call sign across the top; name and ID on the left, the S-meter at the right
	int fk = fl_of(hp.src);
	hud_text(30, ix, y0 + 51, hp.call, hc.rx, HL, iw);
	int mr = 30, mcx = ix + iw - mr - 2, mcy = y0 + 98;
	int tw = iw - 2 * mr - 10;
	bool id_only = hp.call[0] >= '0' && hp.call[0] <= '9' && !hp.name[0];
	if (id_only)
		hud_text(11, ix, y0 + 80, HUD_ES("NOT IN DATABASE", "SIN REGISTRO"), hc.dim, HL, tw);
	else
		hud_text(18, ix, y0 + 80, hp.name, hc.white, HL, tw);
	static char idt[20], up[48];
	sbuf_t b;
	sb_init(&b, idt, sizeof idt);
	sb_str(&b, "ID ");
	sb_u32(&b, hp.src, 1);
	hud_text(14, ix, y0 + 104, idt, hc.dim, HL, tw);
	hu_signal(mcx, mcy, mr, 6, false, hp.live, hp.dbm, "", true);
	// the location, the whole width
	int ly = y0 + 140;
	gfx_fill(ix, ly - 9, iw, 1, hc.line);
	int lx = 12;	// the flag, else the amber marker
	if (fk >= 0) {
		hud_flag(fk, ix, ly, 21, 14);
		lx = 26;
	} else {
		hu_chev(ix, ly + 6, 7, hc.amber);
	}
	const char *st = fl_state(hp.src);
	int sw = st != NULL ? hud_text(11, ix + iw, ly + 6, st, hc.white, HR, iw / 2) + 6 : 0;
	hud_text(11, ix + lx, ly + 6, fk >= 0 && fk < (int)FL_FLAGS ? fl_name(fk) : HUD_ES("LOCATION", "UBICACI\xD3N"), hc.amber, HL, iw - lx - sw);
	if (hp.loc[0])
		hud_text2(18, ix, ly + 27, 21, hp.loc, hc.white, iw);
	else
		hud_text(14, ix, ly + 27, HUD_ES("NOT KNOWN", "DESCONOCIDA"), hc.line, HL, iw);
	// the talkgroup along the foot
	int fy = y0 + h - 18;
	gfx_fill(ix, fy - 13, iw, 1, hc.line);
	hud_upper(up, sizeof up, hp.tg);
	int lw = hud_text(11, ix, fy, "TG", hc.dim, HL, 30) + 8;
	hud_text(14, ix + iw, fy, up, hc.white, HR, iw - lw);
	hud_keys(s, hp.held ? HUD_ES("FREE", "SOLTAR") : HUD_ES("HOLD", "FIJAR"), HUD_ES("CLOSE", "CERRAR"));
}

static bool __attribute__((noinline)) hsm_home(const radio_view_t *v, const ui_state_t *s);
static bool __attribute__((noinline)) hsm_list(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l);
static bool __attribute__((noinline)) hsm_quick(const radio_view_t *v, const ui_state_t *s);

// Transmit refused: why, and the channel it was refused on
static __attribute__((noinline)) void hud_denied(const radio_view_t *v, const ui_state_t *s)
{
	bool sm = hud_small();
	int w = gfx_width(), x0 = HUD_PAD, ww = w - 2 * HUD_PAD, y = HUD_BODY_Y, h = HUD_BAR_Y - 2 - y;
	static char why[64], up[64], fq[24];
	sbuf_t b;
	hud_clear();
	hud_strip(v, s);
	hu_panel(x0, y, ww, h, sm ? 7 : 12, HU_TL | HU_BR, hc.panel, hc.amber, 2);
	int cx = w / 2, iw = ww - (sm ? 10 : 24);
	hud_text(hs(24), cx, y + h * 14 / 100, HUD_ES("CAN'T TRANSMIT", "NO PUEDE TRANSMITIR"), hc.amber, HC, iw);
	gfx_fill(x0 + (sm ? 5 : 12), y + h * 27 / 100, iw, 1, hc.line);
	hud_upper(up, sizeof up, deny_reason(v, why, sizeof why));
	hud_text2(hs(20), x0 + (sm ? 5 : 12), y + h * 43 / 100, sm ? 12 : 24, up, hc.white, iw);
	hud_upper(up, sizeof up, v->vfo ? "VFO" : v->ch.name);
	hud_text(hs(18), cx, y + h * 73 / 100, up, hc.dim, HC, iw);
	sb_init(&b, fq, sizeof fq);
	sb_freq(&b, v->ch.tx_hz ? v->ch.tx_hz : v->ch.rx_hz);
	sb_str(&b, " MHZ");
	hud_text(hs(20), cx, y + h * 88 / 100, fq, hc.prim, HC, iw);
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), "");
}

static bool hud_home(const radio_view_t *v, const ui_state_t *s)
{
	if (hud_active() && !v->hotspot && v->state == RS_TX_DENIED) {
		hud_denied(v, s);
		ui_draw_banner(s);
		return true;
	}
	if (!hud_active() || !hud_home_ok(v))
		return false;
	if (hud_small())
		return hsm_home(v, s);	// the small screens' layouts, drawn in either look
#if CONFIG_UI_BUBBLE
	if (custom_ui_enabled())
		return bub_home(v, s);
#endif
	bool pop = hp.shown && hud_pop_context(s);
	if (hp.cmd) {
		hud_home_cmd(v, s);
	}
#if CONFIG_DUAL_WATCH
	else if (s->dual.on) {
		hud_home_dual(v, s);
	}
#endif
	else {
		hud_home_single(v, s);
	}
	if (pop)
		hud_popup(s);
	if (hp.cmd || pop)
		ui_draw_banner(s);
	return true;
}

// ---- lists: the menu and every submenu -----------------------------------------------------------------------------

// The menu's icons, picked by a word in the item's name
enum { HI_DOT, HI_PERSON, HI_GRID, HI_SCAN, HI_MAIL, HI_GEAR, HI_CROSS, HI_SLIDERS, HI_CLOCK, HI_INFO, HI_SAT, HI_BOOK, HI_STAR };

static int hud_icon_kind(const char *up)
{
	static const struct { const char *word; uint8_t kind; } map[] = {
		{ "CONTACT", HI_PERSON }, { "CALL", HI_PERSON }, { "ZONE", HI_GRID }, { "CHANNEL", HI_GRID },
		{ "SCAN", HI_SCAN }, { "MESSAGE", HI_MAIL }, { "INBOX", HI_MAIL }, { "APRS", HI_MAIL },
		{ "SETTING", HI_GEAR }, { "POSITION", HI_CROSS }, { "GPS", HI_CROSS }, { "LOCATION", HI_CROSS },
		{ "TOOL", HI_SLIDERS }, { "QUICK", HI_SLIDERS }, { "RECENT", HI_CLOCK }, { "HEARD", HI_CLOCK },
		{ "HISTORY", HI_CLOCK }, { "ABOUT", HI_INFO }, { "INFO", HI_INFO }, { "SAT", HI_SAT },
		{ "LOG", HI_BOOK }, { "FAVOR", HI_STAR }, { "BUDD", HI_PERSON }, { "SCOPE", HI_SCAN },
		{ "NEARBY", HI_CROSS }, { "REPEATER", HI_CROSS },
#if HUD_ACCENTS
		{ "LLAMADA", HI_PERSON }, { "ZONA", HI_GRID }, { "CANAL", HI_GRID }, { "ESCAN", HI_SCAN }, { "MENSAJE", HI_MAIL },
		{ "AJUSTE", HI_GEAR }, { "CONFIG", HI_GEAR }, { "POSICI", HI_CROSS }, { "UBICACI", HI_CROSS },
		{ "HERRAM", HI_SLIDERS }, { "RECIENTE", HI_CLOCK }, { "HISTORIAL", HI_CLOCK }, { "ACERCA", HI_INFO },
		{ "REGISTRO", HI_BOOK }, { "AMIGO", HI_PERSON }, { "ESPECTRO", HI_SCAN }, { "CERCAN", HI_CROSS },
		{ "REPETIDOR", HI_CROSS },
#endif
	};
	for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
		const char *w = map[i].word;
		size_t n = strlen(w);
		for (const char *p = up; *p; p++)
			if (strncmp(p, w, n) == 0)
				return map[i].kind;
	}
	return HI_DOT;
}

static void hud_icon(int kind, int cx, int cy, color_t c)
{
	switch (kind) {
	case HI_PERSON:
		hud_circle(cx, cy - 4, 4, c);
		gfx_fill(cx - 6, cy + 3, 13, 2, c);
		gfx_fill(cx - 6, cy + 3, 2, 5, c);
		gfx_fill(cx + 5, cy + 3, 2, 5, c);
		break;
	case HI_GRID:
		for (int k = 0; k < 4; k++)
			gfx_fill(cx - 7 + (k & 1) * 8, cy - 7 + (k >> 1) * 8, 6, 6, c);
		break;
	case HI_SCAN:
		hud_circle(cx, cy, 8, c);
		hud_circle(cx, cy, 4, c);
		gfx_fill(cx, cy - 1, 9, 2, c);
		break;
	case HI_MAIL:
		hu_edge(cx - 8, cy - 6, 17, 12, 1, 0, c);
		for (int k = 0; k < 7; k++) {
			gfx_pixel(cx - 7 + k, cy - 5 + k, c);
			gfx_pixel(cx + 7 - k, cy - 5 + k, c);
		}
		break;
	case HI_GEAR:
		hud_circle(cx, cy, 6, c);
		hud_circle(cx, cy, 2, c);
		gfx_fill(cx - 1, cy - 9, 3, 3, c);
		gfx_fill(cx - 1, cy + 7, 3, 3, c);
		gfx_fill(cx - 9, cy - 1, 3, 3, c);
		gfx_fill(cx + 7, cy - 1, 3, 3, c);
		break;
	case HI_CROSS:
		hud_circle(cx, cy, 6, c);
		gfx_fill(cx, cy - 9, 1, 19, c);
		gfx_fill(cx - 9, cy, 19, 1, c);
		break;
	case HI_SLIDERS:
		for (int k = 0; k < 3; k++) {
			gfx_fill(cx - 8, cy - 6 + k * 6, 17, 1, c);
			gfx_fill(cx - 5 + ((k * 5) % 11), cy - 8 + k * 6, 3, 5, c);
		}
		break;
	case HI_CLOCK:
		hud_circle(cx, cy, 8, c);
		gfx_fill(cx, cy - 5, 1, 6, c);
		gfx_fill(cx, cy, 5, 1, c);
		break;
	case HI_INFO:
		hud_circle(cx, cy, 8, c);
		gfx_fill(cx - 1, cy - 5, 2, 2, c);
		gfx_fill(cx - 1, cy - 1, 2, 6, c);
		break;
	case HI_SAT:
		gfx_fill(cx - 2, cy - 2, 5, 5, c);
		gfx_fill(cx - 9, cy - 3, 5, 7, c);
		gfx_fill(cx + 5, cy - 3, 5, 7, c);
		gfx_fill(cx - 4, cy, 9, 1, c);
		break;
	case HI_BOOK:	// an open logbook
		gfx_fill(cx - 8, cy - 6, 7, 1, c), gfx_fill(cx + 2, cy - 6, 7, 1, c);
		gfx_fill(cx - 8, cy + 6, 17, 1, c);
		gfx_fill(cx - 8, cy - 6, 1, 12, c), gfx_fill(cx + 8, cy - 6, 1, 12, c), gfx_fill(cx, cy - 5, 1, 11, c);
		for (int k = 0; k < 3; k++)
			gfx_fill(cx - 6, cy - 3 + k * 3, 4, 1, c), gfx_fill(cx + 3, cy - 3 + k * 3, 4, 1, c);
		break;
	case HI_STAR:	// a five-point star, row by row
	{
		static const int8_t half[] = { 0, 0, 1, 1, 2, 8, 6, 4, 3, 4, 5, 6, 7 };	// half-widths, top to bottom
		for (int k = 0; k < (int)sizeof half; k++) {
			int y = cy - 7 + k;
			if (k < 9)
				gfx_fill(cx - half[k], y, 2 * half[k] + 1, 1, c);
			else	// the two legs
				gfx_fill(cx - half[k], y, 3, 1, c), gfx_fill(cx + half[k] - 2, y, 3, 1, c);
		}
		break;
	}
	default:
		for (int k = 0; k < 5; k++)
			gfx_fill(cx - k, cy - 4 + k, 2 * k + 1, 1, c), gfx_fill(cx - k, cy + 4 - k, 2 * k + 1, 1, c);
		break;
	}
}

static __attribute__((noinline)) void hud_list_text(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l);

static bool hud_list(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l)
{
	// text pages and search results have their own layout (hud_plain.inc); a list with a short note over it (Nearby repeaters' "No
	// located channels in range") is drawn here, the note under the title
	if (!hud_active())
		return false;
	if (l->header != NULL || (l->body != NULL && (l->count == 0 || strlen(l->body) > 36 || strchr(l->body, '\n') != NULL))) {
		hud_list_text(v, s, l);	// search results and texts: compact rows
		return true;
	}
	if (hud_small())
		return hsm_list(v, s, l);	// in either look
	if (!hud_drawn())
		return false;
	int w = gfx_width();
	int top = HUD_BODY_Y + 2, bot = HUD_BAR_Y - 2;
	hud_clear();
	hud_strip(v, s);
	// the list's name in a title band (the main menu's too)
	const char *title = l->name != NULL ? l->name : l->prefix;
	if ((title == NULL || !title[0]) && ui_frame()->scr == SCR_HUB)
		title = HUD_ES("MAIN MENU", "MEN\xDA PRINCIPAL");
	static char tt[40];
	if (title != NULL && title[0]) {
		hud_upper(tt, sizeof tt, title);
		top = hud_title(HUD_BODY_Y, tt, NULL, 0);
	}
	if (l->body != NULL && l->body[0]) {
		hud_upper(tt, sizeof tt, l->body);
		top += 6 + 13 * hud_text2(11, HUD_PAD + 6, top + 7, 13, tt, hc.amber, w - 2 * HUD_PAD - 12);
	}
	int rowh = 48, rows = (bot - top) / rowh;
	if (rows < 1)
		rows = 1;
	uint16_t first = l->top != NULL ? *l->top : 0;
	if (l->focus < first)
		first = l->focus;
	if (l->focus >= first + rows)
		first = (uint16_t)(l->focus - rows + 1);
	if (first + rows > l->count)
		first = (uint16_t)(l->count > rows ? l->count - rows : 0);
	if (l->top != NULL)
		*l->top = first;
	if (l->count == 0 && l->empty != NULL)
		hud_text(14, w / 2, top + 20, l->empty, hc.dim, HC, w - 24);
	for (int r = 0; r < rows && first + r < l->count; r++) {
		uint16_t i = (uint16_t)(first + r);
		ui_item_t it;
		it.label[0] = it.value[0] = 0;
		it.num = 0;
		it.flags = 0;
		l->item(i, &it);
		int y = top + r * rowh;
		bool focus = i == l->focus && !(it.flags & UI_ITEM_INFO);
		bool edit = focus && (it.flags & UI_ITEM_EDIT);
		color_t face = focus ? hc.amber : hc.panel;
		color_t fg = focus ? hc.ink : (it.flags & UI_ITEM_DIM) ? hc.line : (it.flags & UI_ITEM_WARN) ? hc.amber : hc.white;
		color_t sub = focus ? hc.ink : (it.flags & UI_ITEM_TEMP) ? hc.amber : hc.dim;
		hu_panel(HUD_PAD, y, w - 2 * HUD_PAD, rowh, 10, HU_TL | HU_BR, face, focus ? hc.white : hc.dim,
			 focus ? 2 : 1);
		static char label[48], val[48], nb[8];
		hud_upper(label, sizeof label, it.label);
		// the icon in its box
		int bx = HUD_PAD + 8, by = y + 7, bs = rowh - 18;
		hu_edge(bx, by, bs, bs, 5, HU_TL | HU_BR, focus ? hc.ink : hc.prim);
		hud_icon(hud_icon_kind(label), bx + bs / 2, by + bs / 2, focus ? hc.ink : hc.prim);
		int lx = bx + bs + 9;
		int right = w - HUD_PAD - 14;
		// [01] numbering on the right, the item's value under its name
		sbuf_t b;
		sb_init(&b, nb, sizeof nb);
		sb_chr(&b, '[');
		if (it.num)
			sb_chr(&b, '0'), sb_chr(&b, it.num);
		else
			sb_u32(&b, (uint32_t)(i + 1) % 100u, 2);
		sb_chr(&b, ']');
		int nw = hud_text(11, right, y + 13, nb, focus ? hc.ink : hc.line, HR, 40) + 6;
		if (edit) {
			sb_init(&b, val, sizeof val);
			sb_chr(&b, '<');
			sb_str(&b, it.value);
			sb_chr(&b, '>');
		} else {
			hud_upper(val, sizeof val, it.value);
		}
		int avail = right - lx;
		if (val[0]) {
			hud_text(18, lx, y + 15, label, fg, HL, avail - nw);
			hud_text(11, lx, y + 33, val, sub, HL, avail);
		} else {
			hud_text(18, lx, y + (rowh - 4) / 2, label, fg, HL, avail - nw);
		}
		const ui_logbook_t *le = ui_frame()->scr == SCR_LOGBOOK && i >= 2 ? ui_logbook_get((uint8_t)(i - 2)) : NULL;
		int fk = le != NULL ? fl_of(le->src) : -1;
		if (fk >= 0)
			hud_flag(fk, right - 30, y + 24, 27, 18);
		else if (focus)
			hu_chev(right - 14, y + 31, 8, hc.ink);
	}
	hud_keys(s, "OK", HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

// ---- the Quick HUD --------------------------------------------------------------------------------------------------

// Its own layout: the mode across the top with the power gauge beside it, the other settings in two columns
static int hud_power_level(const char *up)
{
	if (strstr(up, "HI") != NULL || strstr(up, "ALT") != NULL)
		return 3;
	if (strstr(up, "MID") != NULL || strstr(up, "MED") != NULL)
		return 2;
	if (strstr(up, "LO") != NULL || strstr(up, "BAJ") != NULL)
		return 1;
	return 0;
}

static void hud_quick_cell(int i, int x, int y, int cw, int ch, const radio_view_t *v, const ui_state_t *s, bool gauge)
{
	char label[64], value[24];
	bool ok = ui_quick_tile(i, v, s, label, sizeof label, value, sizeof value);
	bool focus = i == s->quick_focus, edit = focus && s->quick_edit;
	color_t face = focus ? hc.amber : hc.panel;
	color_t fg = focus ? hc.ink : ok ? hc.white : hc.line;
	hu_panel(x, y, cw, ch, 8, HU_TR | HU_BL, face, focus ? hc.white : ok ? hc.dim : hc.line, focus ? 2 : 1);
	const char *nm = label[0] >= '0' && label[0] <= '9' ? label + 1 : label;
	hud_upper(hud_wa, sizeof hud_wa, nm);
	int ix = x + 8, iw = cw - 19;
	gfx_fill(ix, y + 8, 3, 9, focus ? hc.ink : hc.prim);
	int kw = 0;
	if (nm != label) {
		char d[2] = { label[0], 0 };
		kw = hud_text(11, ix + iw, y + 12, d, focus ? hc.ink : hc.line, HR, 14) + 4;
	}
	hud_text(11, ix + 7, y + 12, hud_wa, focus ? hc.ink : hc.dim, HL, iw - 7 - kw);
	sbuf_t b;
	sb_init(&b, hud_wb, sizeof hud_wb);
	if (edit)
		sb_chr(&b, '<');
	sb_str(&b, value);
	if (edit)
		sb_chr(&b, '>');
	hud_upper(hud_wa, sizeof hud_wa, hud_wb);
	if (gauge) {
		int lv = hud_power_level(hud_wa), gx = ix, gy = y + ch - 16;
		for (int k = 0; k < 3; k++) {
			int sw = (iw - 8) / 3;
			gfx_fill(gx + k * (sw + 4), gy - k * 3, sw, 7 + k * 3, k < lv ? (focus ? hc.ink : hc.rx) : hc.line);
		}
		hud_text(14, ix, y + ch / 2 + 0, hud_wa, fg, HL, iw);
		return;
	}
	hud_text(ch > 52 ? 24 : 18, ix, y + ch / 2 + 7, hud_wa, fg, HL, iw);
}

static bool __attribute__((noinline)) hud_quick(const radio_view_t *v, const ui_state_t *s)
{
	if (hud_active() && hud_small())
		return hsm_quick(v, s);	// in either look
	if (!hud_drawn())
		return false;
	int w = gfx_width();
	int x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	int y = HUD_BODY_Y + 2, bot = HUD_BAR_Y - 2;
	hud_clear();
	hud_strip(v, s);
	y = hud_title(y - 2, HUD_ES("QUICK HUD", "AJUSTE R\xC1PIDO"), NULL, 0);
	// Capsule+: the tiles in their number order, two to a row, the first row taller; a power tile shows its gauge
	int top_h = 62, half = bw / 2;
	int rows_n = (UI_QUICK_TILES + 1) / 2;
	int ch = rows_n > 1 ? (bot - y - top_h) / (rows_n - 1) : top_h;
	for (int i = 0; i < UI_QUICK_TILES; i++) {
		int row = i / 2, cx = x0 + (i % 2) * (half - 1);
		int cy = row == 0 ? y : y + top_h + (row - 1) * ch;
		int cw = i % 2 ? bw - half + 1 : (i == UI_QUICK_TILES - 1 ? bw : half + 1);
		hud_quick_cell(i, cx, cy, cw, row == 0 ? top_h : ch, v, s, ui_quick_kind(i, v) == QT_POWER);
	}
	hud_keys(s, "OK", HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

// ---- the startup screen ---------------------------------------------------------------------------------------------

#include "capsule_plus_version.h"

// The Capsule mark (the little radio from the Capsule logo) in this interface's colours: an amber antenna, a pill body
// with a bright edge, its top filled and two grille lines across the bottom. About 31 by 63, centred on cx, cy
static int hu_pill_hw(int y, int h, int r)
{
	int d = y < r ? r - y : y > h - 1 - r ? y - (h - 1 - r) : 0, hw = 0;
	while ((hw + 1) * (hw + 1) + d * d <= r * r)
		hw++;
	return hw;
}

static void hud_capsule_icon(int cx, int cy)
{
	const int r = 15, h = 52, top = cy - 32, by = top + 12;
	gfx_fill(cx - r + 4, top + 1, 4, 18, hc.amber);	// the antenna, rounded off at its tip
	gfx_fill(cx - r + 5, top, 2, 1, hc.amber);
	for (int y = 0; y < h; y++) {
		int ho = hu_pill_hw(y, h, r);
		gfx_fill(cx - ho, by + y, 2 * ho + 1, 1, hc.bright);
		if (y < 2 || y > h - 3)
			continue;
		int hi = hu_pill_hw(y - 2, h - 4, r - 2);
		gfx_fill(cx - hi, by + y, 2 * hi + 1, 1, y < 26 ? hc.prim : hc.panel);
	}
	for (int k = 0; k < 2; k++)
		gfx_fill(cx - r + 8, by + 34 + 5 * k, 2 * r + 1 - 16, 2, hc.prim);
}

// The mark at about half the size, for the small screens' start-up screen (about 17 by 36)
static void hud_capsule_icon_small(int cx, int cy)
{
	const int r = 8, h = 28, top = cy - 18, by = top + 7;
	gfx_fill(cx - r + 2, top, 2, 10, hc.amber);
	for (int y = 0; y < h; y++) {
		int ho = hu_pill_hw(y, h, r);
		gfx_fill(cx - ho, by + y, 2 * ho + 1, 1, hc.bright);
		if (y < 1 || y > h - 2)
			continue;
		int hi = hu_pill_hw(y - 1, h - 2, r - 1);
		gfx_fill(cx - hi, by + y, 2 * hi + 1, 1, y < 14 ? hc.prim : hc.panel);
	}
	for (int k = 0; k < 2; k++)
		gfx_fill(cx - r + 4, by + 18 + 3 * k, 2 * r + 1 - 8, 1, hc.prim);
}

static bool __attribute__((noinline)) hsm_splash(const char *board_name, const char *line1, const char *line2);

static bool hud_splash_draw(const char *board_name, const char *line1, const char *line2)
{
	if (!hud_active())
		return false;
	if (hud_small())
		return hsm_splash(board_name, line1, line2);
	int w = gfx_width(), h = gfx_height(), cx = w / 2, cy = 98;
	hud_clear();
	// the boot line along the top, a ruler under it
	hu_panel(HUD_PAD, 4, w - 2 * HUD_PAD, 22, 7, HU_TL | HU_BR, hc.panel, hc.prim, 1);
	hu_chev(HUD_PAD + 7, 14, 9, hc.prim);
	hud_text(11, HUD_PAD + 20, 15, HUD_ES("SYSTEM BOOT", "INICIANDO"), hc.white, HL, 120);
	hud_text(11, w - HUD_PAD - 12, 15, HUD_ES("ONLINE", "LISTO"), hc.rx, HR, 70);
	// the emblem: the signal ring (amber segments climbing round), a tick ring outside it, a deep disc inside
	for (int y = -38; y <= 38; y++) {
		int hw = 0;
		while ((hw + 1) * (hw + 1) + y * y <= 38 * 38)
			hw++;
		gfx_fill(cx - hw, cy + y, 2 * hw + 1, 1, hc.deep);
	}
	hu_ring(cx, cy, 49, 6, 20, 14, hc.amber, false);
	for (int deg = 0; deg < 360; deg += 6) {
		int cs = hu_cos(deg), sn = hu_sin(deg), k1 = deg % 30 ? 60 : 64;
		for (int k = 57; k <= k1; k++)
			gfx_pixel(cx + cs * k / 255, cy + sn * k / 255, deg % 90 ? hc.dim : hc.prim);
	}
	hud_circle(cx, cy, 38, hc.prim);
	hud_capsule_icon(cx, cy);
	hu_corner(cx - 84, cy - 66, 1, 1, 14, hc.prim);
	hu_corner(cx + 83, cy - 66, -1, 1, 14, hc.prim);
	hu_corner(cx - 84, cy + 65, 1, -1, 14, hc.prim);
	hu_corner(cx + 83, cy + 65, -1, -1, 14, hc.prim);
	// the name with a shadow under it, and the build
	int ny = cy + 86;
	hud_text(24, cx + 2, ny + 2, "CAPSULE+", hc.line, HC, w - 30);
	hud_text(24, cx, ny, "CAPSULE+", hc.prim, HC, w - 30);
	int by = ny + 18, bw = 128;
	hu_panel(cx - bw / 2, by, bw, 24, 7, HU_TL | HU_BR, hc.panel, hc.amber, 1);
	hud_text(11, cx, by + 11, strcmp(CAPSULE_PLUS_VERSION, "dev") ? HUD_ES("BUILD V", "VERSI\xD3N ") CAPSULE_PLUS_VERSION : HUD_ES("TEST BUILD", "PRUEBA"), hc.amber, HC, bw - 14);
	// the owner's lines (the CPS boot text)
	int y = by + 42;
	if (line1 != NULL && line1[0]) {
		hud_text(18, cx, y, line1, hc.white, HC, w - 12);
		y += 20;
	}
	if (line2 != NULL && line2[0])
		hud_text(11, cx, y, line2, hc.dim, HC, w - 12);
	// the loading bar and the radio
	int lx = 24, lw = w - 48, ly = h - 30, seg = lw / 16;
	for (int k = 0; k < 16; k++)
		gfx_fill(lx + k * seg, ly, seg - 2, 5, k < 12 ? hc.prim : hc.line);
	hud_text(11, cx, h - 12, board_name, hc.dim, HC, w - 12);
	return true;
}

// The start-up screen keeps the HUD's shapes and Michroma wordmark in every look (in the Bubble look, in its colors)
static bool hud_splash(const char *board_name, const char *line1, const char *line2)
{
#if CONFIG_UI_BUBBLE
	bub_hold = true;
	bool r = hud_splash_draw(board_name, line1, line2);
	bub_hold = false;
	return r;
#else
	return hud_splash_draw(board_name, line1, line2);
#endif
}

#include "hud_small.inc"

#include "hud_plain.inc"
