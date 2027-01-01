// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Custom UI author (changes)
//
// "Custom" visual style: charcoal and tan bubbles on black. It is an optional choice under
// Settings > Display > Visual style, like Classic. Included at the end of ui_screens.c so it can use that file's
// helpers (callers, frequencies, the dual watch panes). It draws Home (single and dual watch), every list screen
// (the menu and each submenu) and Quick settings. Any state it does not draw (a denied TX, trunk following, a
// hotspot, a text page ...) falls back to the stock screen, which then uses this style's palette.
//
// Geometry is relative to gfx_width() x gfx_height() (240 x 320, or the inset class), fonts come from ui_layout,
// so a build with other fonts still lays out. Nothing here touches the radio core: it only reads radio_view_t and
// ui_state_t, as the other styles do.

#if CONFIG_UI_BUBBLE

// (radio_tx_frequency and recent_dmr_identity: the base has them now)

#define CU_BG		cu_p.bg	// the screen (black, but Drive Light's)
#define CU_ONCOL	RGB565(35, 35, 31)	// text on green and amber, in both palettes
// The two palettes (Custom: charcoal bubbles, tan text; Custom Tan: the same with the two swapped), set by cu_pal()
#define CU_BOX		cu_p.box	// bubble
#define CU_TAN		cu_p.tan	// text, and the selected bubble
#define CU_INK		cu_p.ink	// text on the selected bubble
#define CU_DIM		cu_p.dim	// meter segments that are off, secondary text
#define CU_LINE		cu_p.line	// disabled text, signal bars that are off
#define CU_SEL		cu_p.sel	// the selected bubble, the state pill, the banner
#define CU_AMBER	cu_p.edit	// a value being edited, warnings
#define CU_RXC		cu_p.rx	// what a call is drawn in (green)
#define CU_RXINK	cu_p.rxink	// text on a call's fill
#define CU_TXC		cu_p.tx	// what a transmission's text and meter are drawn in (red)
#define CU_HEARD	cu_p.heard	// text on the black screen (the Last heard list)
#define CU_GREEN	RGB565(34, 163, 34)
#define CU_RED		RGB565(255, 42, 31)
#define CU_WHITE	RGB565(255, 255, 255)

#define CU_GAP		4	// between bubbles
#define CU_STRIP_X_PAD	3	// the bubbles' margin at the screen edge
#define CU_STRIP_Y	3
#define CU_STRIP_H	32
#define CU_BODY_Y	(CU_STRIP_Y + CU_STRIP_H + CU_GAP)
#define CU_BAR_H	30
// Capsule's Home options that Capsule+ fixes: the power level on Home (H/M/L), the channel number
#define CU_HOME_POWER		1
#define CU_HOME_POWER_DUAL	0	// the dual watch panes carry no TX frequency or power in Capsule+
#define CU_HOME_CH_NUMBER	(ui_st.home_ch_number)	// Settings > Display > Channel number on Home

#if CONFIG_UI_KRAKEN
// The Kraken style (kraken_ui.inc): Bubble's machinery in its own colors and shapes
static bool kr_on(void)
{
	return ui_style >= UI_STYLE_KRAKEN && ui_style < UI_STYLE_COUNT && (gfx_height() >= 300 || (CONFIG_UI_KRAKEN_SMALL && hud_small()));
}
#else
#define kr_on()	false
#endif

static bool custom_ui_enabled(void)
{
	return ((ui_style >= UI_STYLE_CUSTOM && ui_style <= UI_STYLE_CUSTOM_DRIVE_LIGHT) || kr_on()) && ui_style_available();
}

static struct { color_t bg, box, tan, ink, dim, line, sel, edit, heard, tag, tag_line, tag_ink, rx, rxink, tx, sel_line, box_line; } cu_p;

// Drive Night / Drive Day: the in-car dashboard's accent colours, given to parts that are otherwise the text colour
// (list numbers, the quick tiles' names, the zone and mode, the key words, the talkgroups heard); NULL other styles.
// Blue, green, orange, pink, purple, teal, yellow, red
static const color_t cu_drive_night[8] = { RGB565(10, 132, 255), RGB565(48, 209, 88), RGB565(255, 159, 10),
	RGB565(255, 55, 95), RGB565(191, 90, 242), RGB565(100, 210, 255), RGB565(255, 214, 10), RGB565(255, 69, 58) };
static const color_t cu_drive_day[8] = { RGB565(0, 122, 255), RGB565(40, 170, 75), RGB565(240, 135, 0),
	RGB565(255, 45, 85), RGB565(175, 82, 222), RGB565(10, 150, 210), RGB565(210, 160, 0), RGB565(255, 59, 48) };
static const color_t *cu_acc;
#define CU_ACC(i, other)	(cu_acc != NULL ? cu_acc[(i) & 7] : (other))
enum { CU_A_BLUE, CU_A_GREEN, CU_A_ORANGE, CU_A_PINK, CU_A_PURPLE, CU_A_TEAL, CU_A_YELLOW, CU_A_RED };
// Rows and tiles take turns through four of them: the panel shows 16 colours at a time (GFX_INDEXED), and the text
// edges need some of those
static color_t cu_acc_turn(unsigned i)
{
	static const uint8_t turn[4] = { CU_A_GREEN, CU_A_ORANGE, CU_A_BLUE, CU_A_TEAL };
	return cu_acc[turn[i & 3u]];
}

#if CONFIG_UI_KRAKEN
static color_t kr_card;	// the active card; idle ones are cu_p.box
// accent, ink, ground, active card, edge, idle card, soft ink, transmit: the colors of the Kraken firmware's schemes
static const color_t kr_schemes[][8] = {
#define K(a, b, c, d, e, f, g, h) { a, b, c, d, e, f, g, h }
#define C(x)	RGB565(((x) >> 16) & 255, ((x) >> 8) & 255, (x) & 255)
	K(C(0x4FE0C6), C(0xF2F7EE), C(0x04121C), C(0x0D3A47), C(0x1D4654), C(0x071E2A), C(0xB9D0D0), C(0xFF7A45)),	// Deep Sea
	K(C(0x00695E), C(0x06202B), C(0xF6F3E8), C(0xD3E6E2), C(0xAFCBC7), C(0xE8EDE4), C(0x38535D), C(0xB83A08)),	// Daylight
	K(C(0xFF6B5E), C(0xFFF1EC), C(0x160507), C(0x4A1318), C(0x612026), C(0x260A0D), C(0xE0B5B0), C(0xFFC247)),	// Blood Tide
	K(C(0x92D6FF), C(0xF3F9FF), C(0x05101F), C(0x143A66), C(0x24507F), C(0x0A1E37), C(0xB5CBE3), C(0xFF7A45)),	// Ice
	K(C(0xF0F0F0), C(0xFFFFFF), C(0x000000), C(0x2B2B2B), C(0x454545), C(0x141414), C(0xBEBEBE), C(0xFF7A45)),	// Ink
	K(C(0xA4E34F), C(0xF4F9E8), C(0x081106), C(0x21401A), C(0x34552A), C(0x11210D), C(0xBFD3B0), C(0xFF7A45)),	// Kelp
	K(C(0xEE4034), C(0xFF7A6C), C(0x000000), C(0x3A0906), C(0x5A100B), C(0x1C0403), C(0xE8584B), C(0xFFB09A)),	// Night Watch
	K(C(0xDEC58D), C(0xFAF4E3), C(0x14110A), C(0x41391F), C(0x574D2F), C(0x221E11), C(0xCFC3A3), C(0xFF7A45)),	// Sandbar
	K(C(0xFFCB45), C(0xFFF7E3), C(0x130D03), C(0x443310), C(0x5C4719), C(0x231A08), C(0xDCCBA0), C(0xFF7A45)),	// Treasure
	K(C(0xBBA2FF), C(0xF6F1FF), C(0x0D0719), C(0x33205C), C(0x48327A), C(0x1A1031), C(0xC9BCE6), C(0xFF7A45)),	// Deep Violet
#undef C
#undef K
};

static void kr_pal(void)
{
	const color_t *k = kr_schemes[ui_style - UI_STYLE_KRAKEN];
	cu_p.bg = cu_p.ink = cu_p.rxink = k[2];
	cu_p.tan = cu_p.heard = cu_p.tag_ink = k[1];
	cu_p.sel = cu_p.rx = k[0];
	cu_p.box = cu_p.tag = k[5];
	cu_p.box_line = cu_p.line = cu_p.tag_line = k[4];
	cu_p.dim = k[6];
	cu_p.edit = cu_p.tx = k[7];
	cu_p.sel_line = 0;
	kr_card = k[3];
}

// kraken_ui.inc
static __attribute__((noinline)) void kr_bar(const ui_state_t *s, const char *left, const char *mid, const char *right);
static __attribute__((noinline)) void kr_home(const radio_view_t *v, const ui_state_t *s, const char *name,
	const char *l1, const char *l2, const char *call, const char *rest, const char *loc, const char *freq, bool rx);
#if CONFIG_DUAL_WATCH
static __attribute__((noinline)) void kr_dual_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph);
#endif
#endif

static void cu_pal(void)
{
	cu_acc = NULL;
	// Custom: charcoal bubbles, tan text and selection. Tan, Olive, Navy and Dark change some of these roles.
	cu_p.bg = RGB565(0, 0, 0);
	cu_p.box = RGB565(58, 58, 57);
	cu_p.tan = RGB565(201, 191, 159);
	cu_p.ink = RGB565(35, 35, 31);
	cu_p.dim = RGB565(163, 157, 136);
	cu_p.line = RGB565(105, 102, 90);
	cu_p.edit = RGB565(232, 160, 40);
	cu_p.sel = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = cu_p.tan;
	cu_p.tag = CU_BG;
	cu_p.rx = CU_GREEN;
	cu_p.rxink = CU_ONCOL;
	cu_p.tx = CU_RED;
	cu_p.sel_line = 0;	// 0: no border round the selected bubble
	cu_p.box_line = 0;	// 0: no outline round the plain bubbles
	switch (ui_style) {
	case UI_STYLE_CUSTOM_TAN:	// the two swapped; the black screen keeps tan text
		cu_p.box = cu_p.heard = RGB565(201, 191, 159);
		cu_p.tan = cu_p.sel = cu_p.tag_line = cu_p.tag_ink = RGB565(58, 58, 57);
		cu_p.ink = RGB565(201, 191, 159);
		cu_p.tag = cu_p.box;
		cu_p.dim = RGB565(120, 114, 96);
		cu_p.line = RGB565(150, 144, 120);
		break;
	case UI_STYLE_CUSTOM_OLIVE:	// the charcoal replaced by olive green
		cu_p.box = RGB565(70, 78, 36);
		cu_p.line = RGB565(122, 128, 84);
		break;
	case UI_STYLE_CUSTOM_NAVY:	// navy bubbles, white text, orange selection and tags
		cu_p.box = RGB565(27, 42, 92);
		cu_p.tan = cu_p.ink = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = CU_WHITE;
		cu_p.sel = cu_p.tag = RGB565(232, 115, 26);
		cu_p.dim = RGB565(141, 152, 196);
		cu_p.line = RGB565(100, 112, 160);
		break;
	case UI_STYLE_CUSTOM_DARK:	// very dark charcoal bubbles, white text, amber selection and tags
		cu_p.box = RGB565(31, 31, 30);
		cu_p.tan = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = CU_WHITE;
		cu_p.ink = RGB565(26, 26, 25);
		cu_p.sel = cu_p.tag = RGB565(232, 160, 40);
		cu_p.edit = RGB565(250, 215, 90);	// told apart from the amber selection
		cu_p.dim = RGB565(154, 154, 152);
		cu_p.line = RGB565(100, 100, 98);
		break;
	case UI_STYLE_CUSTOM_PURPLE:	// dark purple bubbles, pink text and selection
		cu_p.box = RGB565(58, 31, 92);
		cu_p.tan = RGB565(255, 158, 203);
		cu_p.ink = RGB565(42, 18, 69);
		cu_p.dim = RGB565(182, 120, 160);
		cu_p.line = RGB565(120, 84, 130);
		goto text_colour;
	case UI_STYLE_CUSTOM_BLUE:	// navy bubbles, light blue text and selection
		cu_p.box = RGB565(27, 42, 92);
		cu_p.tan = RGB565(159, 211, 255);
		cu_p.ink = RGB565(16, 32, 74);
		cu_p.dim = RGB565(111, 143, 192);
		cu_p.line = RGB565(80, 104, 150);
		goto text_colour;
	case UI_STYLE_CUSTOM_GRAY:	// medium gray bubbles, yellow text and selection
		cu_p.box = RGB565(104, 104, 104);
		cu_p.tan = RGB565(255, 225, 77);
		cu_p.ink = RGB565(38, 38, 38);
		cu_p.dim = RGB565(170, 166, 140);
		cu_p.line = RGB565(150, 148, 120);
		goto text_colour;
	case UI_STYLE_CUSTOM_SKY:	// light blue bubbles, black text; the black selection has a light blue border
		cu_p.box = cu_p.ink = cu_p.heard = cu_p.sel_line = cu_p.tag = RGB565(159, 211, 255);
		cu_p.tan = cu_p.sel = cu_p.tag_line = cu_p.tag_ink = RGB565(8, 8, 10);	// black, a shade off the screen black
		cu_p.dim = RGB565(95, 134, 173);
		cu_p.line = RGB565(110, 150, 185);
		break;
	case UI_STYLE_CUSTOM_RWB:	// navy bubbles, white text, red selection, white tags with a red outline
		cu_p.box = cu_p.tag_ink = RGB565(20, 40, 90);
		cu_p.tan = cu_p.ink = cu_p.heard = cu_p.tag = CU_WHITE;
		cu_p.sel = cu_p.tag_line = RGB565(210, 32, 48);
		cu_p.dim = RGB565(139, 155, 201);
		cu_p.line = RGB565(100, 115, 170);
		break;
	case UI_STYLE_CUSTOM_OU:	// crimson bubbles, cream text and selection; a transmission is cream, not red on red
		cu_p.box = RGB565(132, 22, 23);
		cu_p.tan = cu_p.tx = RGB565(253, 249, 216);
		cu_p.ink = RGB565(77, 11, 12);
		cu_p.dim = RGB565(217, 168, 160);
		cu_p.line = RGB565(176, 110, 104);
		goto text_colour;
	case UI_STYLE_CUSTOM_MATRIX:	// black with green outlines and text; a call is white
		cu_p.box = RGB565(0, 0, 8);	// black, a shade off the screen black so that it can be told apart
		cu_p.tan = cu_p.sel = cu_p.box_line = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = RGB565(31, 214, 58);
		cu_p.ink = cu_p.rxink = RGB565(8, 8, 10);
		cu_p.dim = RGB565(21, 122, 40);
		cu_p.line = RGB565(14, 90, 28);
		cu_p.rx = CU_WHITE;
		break;
	case UI_STYLE_CUSTOM_REDLINE:	// black with red outlines and text; a transmission is white
		cu_p.box = RGB565(0, 0, 8);
		cu_p.tan = cu_p.sel = cu_p.box_line = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = RGB565(255, 42, 31);
		cu_p.ink = RGB565(8, 8, 10);
		cu_p.dim = RGB565(143, 26, 20);
		cu_p.line = RGB565(100, 20, 16);
		cu_p.tx = CU_WHITE;
		break;
	case UI_STYLE_CUSTOM_MONO:	// black with white outlines and text; the selection is white with black text and outline; a call green, a transmission red
		cu_p.box = RGB565(0, 0, 8);
		cu_p.tan = cu_p.sel = cu_p.box_line = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = CU_WHITE;
		cu_p.ink = cu_p.rxink = RGB565(8, 8, 10);
		cu_p.sel_line = RGB565(8, 8, 10);	// black: the white bubble's edge against its white neighbours' outlines
		cu_p.dim = RGB565(150, 150, 150);
		cu_p.line = RGB565(90, 90, 90);
		cu_p.rx = RGB565(40, 214, 72);	// a call is green: the caller, the signal bars, the RX tag
		break;				// a transmission stays red (cu_p.tx): its word, the meter, the TX tag
	case UI_STYLE_CUSTOM_DRIVE_DARK:	// Drive Night: graphite tiles on black, white text, the dashboard's colours
		cu_acc = cu_drive_night;
		cu_p.box = RGB565(38, 38, 42);
		cu_p.tan = cu_p.heard = CU_WHITE;
		cu_p.ink = cu_p.tag_ink = CU_WHITE;
		cu_p.sel = cu_p.tag = cu_drive_night[CU_A_BLUE];
		cu_p.tag_line = cu_drive_night[CU_A_BLUE];
		cu_p.dim = RGB565(152, 152, 160);
		cu_p.line = RGB565(78, 78, 84);
		cu_p.edit = cu_drive_night[CU_A_ORANGE];
		cu_p.rx = cu_drive_night[CU_A_GREEN];
		cu_p.rxink = RGB565(8, 8, 10);
		cu_p.tx = cu_drive_night[CU_A_RED];
		break;
	case UI_STYLE_CUSTOM_DRIVE_LIGHT:	// Drive Day: white tiles on a pale gray screen, near-black text, the same colours
		cu_acc = cu_drive_day;
		cu_p.bg = RGB565(236, 236, 242);
		cu_p.box = CU_WHITE;
		cu_p.box_line = RGB565(214, 214, 222);
		cu_p.tan = cu_p.heard = RGB565(20, 20, 24);
		cu_p.ink = cu_p.rxink = cu_p.tag_ink = CU_WHITE;
		cu_p.sel = cu_p.tag = cu_p.tag_line = cu_drive_day[CU_A_BLUE];
		cu_p.dim = RGB565(108, 108, 116);
		cu_p.line = RGB565(200, 200, 208);
		cu_p.edit = cu_drive_day[CU_A_ORANGE];
		cu_p.rx = cu_drive_day[CU_A_GREEN];
		cu_p.tx = cu_drive_day[CU_A_RED];
		break;
	case UI_STYLE_CUSTOM_GREEN:	// green bubbles, white text and selection; a call turns black, a transmission white
		cu_p.box = CU_GREEN;
		cu_p.tan = CU_WHITE;
		cu_p.ink = RGB565(13, 59, 13);
		cu_p.dim = RGB565(159, 220, 159);
		cu_p.line = RGB565(110, 190, 110);
		cu_p.rx = CU_BG;
		cu_p.rxink = CU_WHITE;
		cu_p.tx = CU_WHITE;
	text_colour:	// the selection, the black-screen text and the tags follow the text colour
		cu_p.sel = cu_p.heard = cu_p.tag_line = cu_p.tag_ink = cu_p.tan;
		break;
	default:
		break;
	}
#if CONFIG_UI_KRAKEN
	if (kr_on())
		kr_pal();
#endif
}

// The palette every screen of this style (and the stock screens it falls back to) is drawn with
static void custom_palette(void)
{
	cu_pal();
	ui_col.bg = CU_BG;
	ui_col.fg = CU_TAN;
	ui_col.dim = CU_DIM;
	ui_col.line = CU_LINE;
	ui_col.tx = CU_RED;
	ui_col.rx = CU_RXC;
	ui_col.warn = CU_AMBER;
	ui_col.idle = CU_BOX;
	ui_col.focus = CU_SEL;
	ui_col.focus_fg = CU_INK;
	ui_col.hint_bg = CU_BOX;
	ui_col.priv = CU_DIM;
	ui_col.pill_fg = CU_WHITE;
	ui_col.pill_dark_fg = CU_INK;
	ui_col.chnum = CU_TAN;
	ui_col.strip_bg = CU_BOX;
	ui_col.strip_warn = CU_AMBER;
}

// ---- drawing primitives -------------------------------------------------------------------------------------

static int cu_isqrt(int v)
{
	int r = 0;
	while ((r + 1) * (r + 1) <= v)
		r++;
	return r;
}

// A filled rectangle with round corners of radius r: one fill per corner row
static void cu_bubble_fill(int x, int y, int w, int h, int r, color_t c)
{
	if (w <= 0 || h <= 0)
		return;
	if (r > h / 2)
		r = h / 2;
	if (r > w / 2)
		r = w / 2;
	for (int i = 0; i < r; i++) {
		int t = 2 * (r - i) - 1;	// twice the distance from the row's middle to the arc's centre
		int inset = r - (cu_isqrt(4 * r * r - t * t) + 1) / 2;
		gfx_fill(x + inset, y + i, w - 2 * inset, 1, c);
		gfx_fill(x + inset, y + h - 1 - i, w - 2 * inset, 1, c);
	}
	gfx_fill(x, y + r, w, h - 2 * r, c);
}

// An outlined bubble: t pixels of c around an inside of `inner`
static void cu_bubble_outline(int x, int y, int w, int h, int r, int t, color_t c, color_t inner)
{
	cu_bubble_fill(x, y, w, h, r, c);
	cu_bubble_fill(x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 1, inner);
}

// A bubble; in the outlined styles (Matrix, Redline, Mono) the plain bubble colour is drawn as an outline
static void cu_bubble(int x, int y, int w, int h, int r, color_t c)
{
	if (c == cu_p.box && cu_p.box_line != 0)
		cu_bubble_outline(x, y, w, h, r, 2, cu_p.box_line, c);
	else
		cu_bubble_fill(x, y, w, h, r, c);
}

// A bubble: the selected one gets a border in styles that have one
static void cu_bubble_sel(int x, int y, int w, int h, int r, color_t bg)
{
	if (bg == CU_SEL && cu_p.sel_line != 0)
		cu_bubble_outline(x, y, w, h, r, 2, cu_p.sel_line, bg);
	else
		cu_bubble(x, y, w, h, r, bg);
}

// The text this face writes itself, not through the catalogs: its Spanish in a Spanish-only build
#if CONFIG_LANG_ONLY_ES || CONFIG_LANG_DEFAULT_ES	// Capsule+: its Spanish image too
#define CU_ES(en, es)	(es)
#else
#define CU_ES(en, es)	(en)
#endif

static void cu_upper(char *out, size_t cap, const char *s)
{
	size_t i = 0;
	for (; s[i] && i + 1 < cap; i++) {
		uint8_t c = (uint8_t)s[i];
		// Latin-1 lower case (a-grave..y-acute, not the division sign) has its capital 0x20 below
		out[i] = (c >= 'a' && c <= 'z') || (c >= 0xE0u && c <= 0xFEu && c != 0xF7u) ? (char)(c - 32u) : (char)c;
	}
	out[i] = 0;
}

// An anti-aliased edge between fg and bg, a of 3
static color_t cu_mix(color_t fg, color_t bg, unsigned a)
{
	unsigned r = ((fg >> 11) * a + (bg >> 11) * (3u - a)) / 3u;
	unsigned g = ((((unsigned)fg >> 5) & 63u) * a + (((unsigned)bg >> 5) & 63u) * (3u - a)) / 3u;
	unsigned b = ((fg & 31u) * a + (bg & 31u) * (3u - a)) / 3u;
	return (color_t)((r << 11) | (g << 5) | b);
}

#define CU_ALT_MAX 160	// the longest text alternates expand to (gfx.c's ALT_TEXT_MAX)

// ---- Saira Semi Condensed Bold: the Custom style's own proportional face ---------------------------------------------
// The firmware's fonts are fixed-cell; the design's lettering is not, so the Custom style draws text itself from
// fonts/saira_bold.inc (tools/sairaconv.py). The rest of the UI keeps its fonts. A request names a pixel size; the
// nearest face at or below it that fits the width is used, as the web emulator shrinks text a pixel at a time.
typedef struct {
	uint8_t adv;
	int8_t xoff;
	uint8_t w, h;
	int8_t top;		// first row, relative to the baseline (negative: above it)
	uint16_t off;
} cu_sglyph_t;
typedef struct {
	uint8_t px, cap, space, last;	// em size, capital height, a space's advance (unused), highest code held
	const cu_sglyph_t *g;
	const uint8_t *bits;
} cu_sface_t;
#ifndef CU_SAIRA_SMALL
#define CU_SAIRA_SMALL 0	// 1: the small faces anyway (the simulator, to show the small screens)
#endif
#if CONFIG_FONT_XL && !CU_SAIRA_SMALL
#include "fonts/saira_bold.inc"
#else
// the MD-380 and MD-UV380's 160 x 128 screen: smaller faces (tools/sairaconv.py small)
#include "fonts/saira_small.inc"
#define cu_saira cu_saira_sm
#define CU_SAIRA_COUNT CU_SAIRA_SM_COUNT
#endif

// Which face a firmware font's slot stands for (the layout's tiny, small, medium and large)
static int cu_slot_px(const font_t *f)
{
	return f->h <= 16 ? 15 : f->h <= 18 ? 19 : f->h <= 24 ? 31 : 40;
}

// The face for a requested size: the largest not above it
static int cu_face(int px)
{
	int i = CU_SAIRA_COUNT - 1;
	while (i > 0 && cu_saira[i].px > px)
		i--;
	return i;
}

// The glyph for a byte in a face, or NULL (a control byte). Lower case in a face without it is upper case
static const cu_sglyph_t *cu_glyph(const cu_sface_t *fc, uint8_t c)
{
	if (c == 0x80 || c == 0x81)
		c = '.';
	else if (c == 0x82)
		c = '>';
	else if (c == 0x83)
		c = 'o';
	else if (c >= FONT_LATIN1_FIRST)
		c = (uint8_t)font_fold((char)c);
	if (c > fc->last && c >= 'a' && c <= 'z')
		c = (uint8_t)(c - 32);
	if (c < 0x20 || c > fc->last)
		return NULL;
	return &fc->g[c - 0x20];
}

static int cu_sw(const cu_sface_t *fc, const char *s)
{
	int w = 0;
	for (; *s; s++) {
		const cu_sglyph_t *g = cu_glyph(fc, (uint8_t)*s);
		if (g != NULL)
			w += g->adv;
	}
	return w;
}

// Width of s in the face a firmware font stands for (the shrink in cu_text is not counted)
static int cu_tw(const font_t *f, const char *s)
{
	static char t[CU_ALT_MAX];	// not on the stack: the UI task's is tight (stack_check), and only it draws
	bool more;
	if (strchr(s, TEXT_ALT_OPEN[0])) {
		gfx_text_alt(s, 0, t, sizeof t, &more);
		s = t;
	}
	return cu_sw(&cu_saira[cu_face(cu_slot_px(f))], s);
}

// Draw s with its left edge at x on baseline y. Edges are mixed with what is already there
static int cu_draw(const cu_sface_t *fc, int x, int base, const char *s, color_t c)
{
	for (; *s; s++) {
		const cu_sglyph_t *g = cu_glyph(fc, (uint8_t)*s);
		if (g == NULL)
			continue;
		int bpr = (g->w * 2 + 7) / 8;
		const uint8_t *row = fc->bits + g->off;
		for (int r = 0; r < g->h; r++, row += bpr) {
			int yy = base + g->top + r, run0 = -1;
			unsigned run_a = 0;
			for (int col = 0; col <= g->w; col++) {
				unsigned a = col < g->w ? (row[col >> 2] >> (6 - 2 * (col & 3))) & 3u : 0u;
				if (run0 >= 0 && a != run_a) {
					if (run_a == 3)
						gfx_hline(x + g->xoff + run0, yy, col - run0, c);
					else
						for (int k = run0; k < col; k++)
							gfx_pixel(x + g->xoff + k, yy,
								  cu_mix(c, gfx_get_pixel(x + g->xoff + k, yy), run_a));
					run0 = -1;
				}
				if (run0 < 0 && a != 0) {
					run0 = col;
					run_a = a;
				}
			}
		}
		x += g->adv;
	}
	return x;
}

// Saira for the pages that keep the stock layout: each character goes in the middle of the firmware cell it would
// have filled, so the pages' fit and wrap math holds. Capitals sit on the cell's centre line
static bool cu_cell(const font_t *f, int x, int y, uint8_t c, color_t fg)
{
	int i = cu_face(cu_slot_px(f));
	while (i > 0 && cu_glyph(&cu_saira[i], 'W')->adv > f->w)	// no wider than the cell: a big font's cells are narrow
		i--;
	const cu_sface_t *fc = &cu_saira[i];
	const cu_sglyph_t *g = cu_glyph(fc, c);
	if (g == NULL || c == ' ')
		return g != NULL;
	char t[2] = { (char)c, 0 };
	cu_draw(fc, x + (f->w - g->adv) / 2, y + f->h / 2 + fc->cap / 2, t, fg);
	return true;
}

void ui_custom_cells(bool on)
{
	gfx_cell_hook = on && custom_ui_enabled() && gfx_height() >= 300 ? cu_cell : NULL;	// small screens: stock cells
}

enum { CU_LEFT, CU_CENTER, CU_RIGHT };

// Text of up to px pixels vertically centered on cy (its capitals centered); x is its left edge, centre or right
// edge. Shrunk through the faces, then cut with dots, to fit max_w. Returns the width drawn
static int cu_text_px(int px, int x, int cy, const char *s, color_t c, int align, int max_w)
{
	static char alt[CU_ALT_MAX], fit[64];
	const cu_sface_t *fc = NULL;
	const char *shown = s;
	// Each face from the requested one down: the text's alternates (shorter wordings) first, then a smaller face
	for (int i = cu_face(px); i >= 0 && fc == NULL; i--) {
		bool more = true;
		for (int level = 0; more && fc == NULL; level++) {
			if (strchr(s, TEXT_ALT_OPEN[0]))
				gfx_text_alt(s, level, alt, sizeof alt, &more);
			else {
				str_copy(alt, sizeof alt, s);
				more = false;
			}
			if (cu_sw(&cu_saira[i], alt) <= max_w || (i == 0 && !more)) {
				fc = &cu_saira[i];
				shown = alt;
			}
		}
	}
	size_t n = strlen(shown);
	if (n > sizeof fit - 4)
		n = sizeof fit - 4;
	memcpy(fit, shown, n);
	fit[n] = 0;
	while (n > 1 && cu_sw(fc, fit) > max_w) {	// still too wide at the smallest face: cut, ending in dots
		n--;
		memcpy(fit, shown, n);
		memcpy(fit + n, "..", 3);
	}
	int tw = cu_sw(fc, fit);
	int px0 = align == CU_CENTER ? x - tw / 2 : align == CU_RIGHT ? x - tw : x;
	cu_draw(fc, px0, cy + fc->cap / 2, fit, c);
#ifdef GFX_FIT_TRACE
	// after the glyphs, as gfx_text does: the checker looks at the pixels
	const int clip[4] = { 0, 0, gfx_width(), gfx_height() };
	gfx_draw_trace(GFX_TRACE_TEXT, px0, cy - fc->cap / 2, tw, fc->cap, clip, fit);
#endif
	return tw;
}

static int cu_text(const font_t *f, int x, int cy, const char *s, color_t c, int align, int max_w)
{
	return cu_text_px(cu_slot_px(f), x, cy, s, c, align, max_w);
}

// The first of the fonts in which s fits max_w, else the last
static const font_t *cu_font_for(const font_t *const *fonts, int n, const char *s, int max_w)
{
	for (int i = 0; i < n; i++)
		if (cu_tw(fonts[i], s) <= max_w)
			return fonts[i];
	return fonts[n - 1];
}

// Eight segments (a signal or transmit level): `lit` of them in `on`, the rest in `off`
static void cu_meter(int x, int y, int lit, color_t on, color_t off)
{
	for (int i = 0; i < 8; i++)
		cu_bubble(x + i * 14, y, 10, 10, 2, i < lit ? on : off);
}
#define CU_METER_W	(8 * 14 - 4)

// 0..8 segments from the received level; a reception with no level shown still lights one
static int cu_rssi_segments(int16_t dbm, bool receiving)
{
	if (dbm >= 0)
		return receiving ? 1 : 0;
	int n = (dbm + 125) / 9;
	return n < 0 ? 0 : n > 8 ? 8 : n;
}

// ---- status strip and bottom bar --------------------------------------------------------------------------

static void cu_pin(int x, int cy, color_t c)
{
	cu_bubble(x, cy - 10, 14, 14, 7, c);
	for (int i = 0; i < 9; i++) {
		int half = (8 - i) * 6 / 9;
		gfx_hline(x + 7 - half, cy + 1 + i, 2 * half + 1, c);
	}
	cu_bubble(x + 5, cy - 5, 4, 4, 2, CU_BOX);
}

static void cu_signal(int x, int cy, int lit)
{
	for (int i = 0; i < 4; i++)
		gfx_fill(x + i * 5, cy + 8 - (4 + i * 4), 3, 4 + i * 4, i < lit ? CU_TAN : CU_LINE);
}

static void cu_battery(int x, int cy, int pct, color_t on)
{
	int y = cy - 8;
	cu_bubble(x, y, 29, 16, 3, CU_TAN);
	cu_bubble(x + 2, y + 2, 25, 12, 2, CU_BOX);
	int fw = 21 * pct / 100;
	if (fw > 21)
		fw = 21;
	if (fw > 0)
		cu_bubble(x + 4, y + 4, fw < 2 ? 2 : fw, 8, 1, on);
	gfx_fill(x + 29, y + 4, 3, 8, CU_TAN);
}

// The status strip. mode: the mode word, NULL = the radio's own
static void cu_strip(const radio_view_t *v, const ui_state_t *s, radio_state_t st, const char *mode)
{
	ui_strip_draws++;
	const font_t *f = ui_layout.small, *tn = ui_layout.tiny;
	int w = gfx_width(), cy = CU_STRIP_Y + CU_STRIP_H / 2;
	color_t face = kr_on() ? CU_BG : CU_BOX;
	if (!kr_on())
		cu_bubble(CU_STRIP_X_PAD, CU_STRIP_Y, w - 2 * CU_STRIP_X_PAD, CU_STRIP_H, 9, CU_BOX);

	const char *word = TR(TOP_STATE_IDLE, "IDLE");
	color_t fill = CU_SEL, ink = CU_INK;
	bool idle = false;
	if (st == RS_IDLE && s->scanning)
		word = TR(TOP_CHIP_SCAN, "SCAN");
	switch (st) {
	case RS_RX: word = "RX"; fill = CU_RXC; ink = CU_RXINK; break;
	case RS_TX: word = v->aprs_tx ? "TX APRS" : "TX"; fill = CU_RED; ink = CU_WHITE; break;
	case RS_TX_DENIED: word = TR(TOP_STATE_NO_TX, "NO TX"); fill = CU_AMBER; ink = CU_ONCOL; break;
	default: idle = true; break;
	}
	if (kr_on() && st == RS_TX) {	// Kraken's own transmit color
		fill = CU_TXC;
		ink = CU_INK;
	}
#if CONFIG_DUAL_WATCH
	if (idle && s->dual.on && s->dual.rx != UI_DUAL_NONE) {	// a channel's own receiver hears a call
		word = "RX"; fill = CU_RXC; ink = CU_RXINK; idle = false;
	}
#endif
	int pw = cu_tw(f, word) + 14;
	if (pw < 46)
		pw = 46;
	int px = CU_STRIP_X_PAD + 5;
	if (idle) {
		cu_bubble_outline(px, CU_STRIP_Y + 4, pw, 24, kr_on() ? 12 : 5, 2, kr_on() ? CU_LINE : CU_TAN, face);
		cu_text(f, px + pw / 2, cy, word, CU_TAN, CU_CENTER, pw);
	} else {
		cu_bubble(px, CU_STRIP_Y + 4, pw, 24, kr_on() ? 12 : 5, fill);
		cu_text(f, px + pw / 2, cy, word, ink, CU_CENTER, pw);
	}
	int x = px + pw + 8;

	// Right side, right to left: battery percent, battery, signal
	int rx = w - CU_STRIP_X_PAD - 5;
	if (!s->no_battery) {
		char pct[6];
		sbuf_t b;
		sb_init(&b, pct, sizeof pct);
		sb_u32(&b, s->battery_pct, 1);
		sb_chr(&b, '%');
		int tw = cu_tw(f, pct);
		uint8_t low = s->low_batt_pct ? s->low_batt_pct : 15;
		bool warn = s->battery_pct <= low;
		cu_text(f, rx - tw, cy, pct, warn ? CU_AMBER : CU_TAN, CU_LEFT, 999);
		rx -= tw + 8 + 32;	// a gap, then the battery with its nub
		cu_battery(rx, cy, s->battery_pct, warn ? CU_AMBER : CU_ACC(CU_A_GREEN, CU_TAN));
		rx -= 10;
	}
	rx -= 18;
	cu_signal(rx, cy, rssi_bars(meter_dbm(v->rssi_dbm, v)));
	int room_end = rx - 6;

	const char *mw = mode != NULL ? mode : mode_word(v);
#if CONFIG_DUAL_WATCH
	if (mode == NULL && s->dual.on && !v->aprs_tx) {
		const ui_dual_pane_t *pane = &s->dual.pane[s->dual.sel];
		mw = ui_mode_name(pane->mode);
	}
#endif
	if (v->aprs_tx)
		mw = "FM";
	// The mode comes first and always shows (shrunk to what is left); the GPS pin and the tags take what remains
	if (x + 8 < room_end)
		x += cu_text(f, x, cy, mw, CU_ACC(CU_A_TEAL, CU_TAN), CU_LEFT, room_end - x) + 8;
	ui_position_t gps;	// Capsule+: the GPS pin from the position service (on: a fix, dim: searching)
	if (ui_svc_position(&gps) && x + 16 <= room_end) {
		cu_pin(x, cy, gps.fix ? CU_TAN : CU_LINE);
		x += 18;
	}
	// What the stock strip shows as icons: key lock, unread messages, digital monitor. Whatever fits, in that order
	char tag[8];
	sbuf_t tb;
	if (s->locked) {
		const char *t = CU_ES("LOCK", "BLOQ");
		if (x + cu_tw(tn, t) <= room_end)
			x += cu_text(tn, x, cy, t, CU_AMBER, CU_LEFT, 999) + 6;
	}
	if (s->unread) {
		sb_init(&tb, tag, sizeof tag);
		sb_str(&tb, "M");
		sb_u32(&tb, s->unread > 9 ? 9 : s->unread, 1);
		if (x + cu_tw(tn, tag) <= room_end)
			x += cu_text(tn, x, cy, tag, CU_AMBER, CU_LEFT, 999) + 6;
	}
#if CONFIG_DMR
	if ((v->dmr.hear_all || v->dmr.hear_all_latch || s->hear_all) && !v->hotspot) {
		const char *t = TR(HOME_CHIP_DMON, "DMon");
		if (x + cu_tw(tn, t) <= room_end)
			cu_text(tn, x, cy, t, CU_AMBER, CU_LEFT, 999);
	}
#endif
}

// The bottom bar: left and right key names, and an optional middle text. A toast takes the bar over, as the stock
// hint row does
static void cu_bar(const ui_state_t *s, const char *left, const char *mid, const char *right)
{
	if (s->restricted && ui_frame()->scr == SCR_HOME) {	// Capsule+ Restricted Mode, as hud_keys
		left = "FAVS";
		mid = "";
		right = "LOCKED";
	}
#if CONFIG_UI_KRAKEN
	if (kr_on() && s->toast == NULL) {
		kr_bar(s, left, mid, right);
		return;
	}
#endif
	const font_t *big = ui_layout.medium;
	int w = gfx_width(), h = gfx_height();
	int y = h - CU_BAR_H - CU_STRIP_Y;
	int cy = y + CU_BAR_H / 2;
	if (s->toast != NULL) {
		static char up[64];
		cu_upper(up, sizeof up, s->toast);
		cu_bubble_sel(CU_STRIP_X_PAD, y, w - 2 * CU_STRIP_X_PAD, CU_BAR_H, 9, CU_SEL);
		cu_text(ui_layout.small, w / 2, cy, up, CU_INK, CU_CENTER, w - 2 * 14);
		return;
	}
	cu_bubble(CU_STRIP_X_PAD, y, w - 2 * CU_STRIP_X_PAD, CU_BAR_H, 9, CU_BOX);
	int lw = cu_text(big, 14, cy, left, CU_ACC(CU_A_BLUE, CU_TAN), CU_LEFT, w / 3);
	int rw = cu_text(big, w - 14, cy, right, CU_ACC(CU_A_BLUE, CU_TAN), CU_RIGHT, w / 3);
	if (mid != NULL && mid[0])
		cu_text(ui_layout.tiny, (14 + lw + w - 14 - rw) / 2, cy, mid, cu_acc ? CU_DIM : CU_TAN, CU_CENTER,
			w - 2 * 14 - lw - rw - 12);
}

// ---- Home -----------------------------------------------------------------------------------------------------

static const char *cu_tx_word(const radio_view_t *v)
{
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR) {
		switch (v->dmr.state) {
		case RDMR_TX_WAIT: return CU_ES("WAKING RPTR", "DESPERTANDO");
		case RDMR_TX_PERMIT: return CU_ES("TALK PERMIT", "PERMITIDO");
		case RDMR_TX_ENDING: return CU_ES("ENDING", "TERMINANDO");
		case RDMR_TX_DATA: return CU_ES("SENDING", "ENVIANDO");
		default: return CU_ES("ADMITTED", "ADMITIDO");
		}
	}
#endif
	return v->roger ? CU_ES("ENDING", "TERMINANDO") : CU_ES("ON AIR", "AL AIRE");
}

// Capsule Power level on Home: H, M or L (the DM-32's M+ shows as M, L- as L); a level named in watts as it is
static const char *cu_power_short(uint8_t level, uint32_t tx_hz, char *out, size_t cap)
{
	const char *name = ui_power_name(level, tx_hz);
	out[0] = 0;
	if (name == NULL || !name[0] || cap < 2)
		return out;
	size_t n = strlen(name);
	if (name[n - 1] == 'W' || (name[0] != 'H' && name[0] != 'M' && name[0] != 'L')) {
		str_copy(out, cap, name);
		return out;
	}
	out[0] = name[0];
	out[1] = 0;
	return out;
}

// Capsule Home option: "CH 12" (the codeplug channel number, as the CPS numbers it)
static const char *cu_ch_number(uint16_t n, char *out, size_t cap)
{
	sbuf_t b;
	sb_init(&b, out, cap);
	if (n) {
		sb_str(&b, CU_ES("CH ", "CA "));
		sb_u32(&b, n, 1);
	}
	return out;
}

#if CONFIG_DUAL_WATCH
static void cu_dual_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph)
{
#if CONFIG_UI_KRAKEN
	if (kr_on()) {
		kr_dual_pane(v, s, i, y, ph);
		return;
	}
#endif
	const ui_dual_pane_t *p = &s->dual.pane[i];
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), x0 = CU_STRIP_X_PAD, bw = w - 2 * CU_STRIP_X_PAD;
	bool sel = s->dual.sel == i, tx = sel && v->state == RS_TX, rx = !tx && p->rx;
	color_t main = rx ? CU_RXC : CU_TAN;
	cu_bubble(x0, y, bw, ph, 10, CU_BOX);

	// The tag: A or B, filled green on a call, red on air, outlined and empty at rest; the selected one has an arrow
	int tw = 24, tgx = x0 + 5, tgy = y + 6, tgh = ph - 12;
	color_t tag_ink = cu_p.tag_ink;
	if (rx || tx) {
		cu_bubble(tgx, tgy, tw, tgh, 6, rx ? CU_RXC : CU_RED);
		tag_ink = rx ? CU_RXINK : CU_WHITE;
	} else {
		cu_bubble_outline(tgx, tgy, tw, tgh, 6, 2, cu_p.tag_line, cu_p.tag);
	}
	cu_text(L->medium, tgx + tw / 2, y + ph * 42 / 120, i ? "B" : "A", tag_ink, CU_CENTER, tw);
	if (sel) {
		int cy = y + ph * 68 / 120;
		for (int k = 0; k < 8; k++)
			gfx_hline(tgx + tw / 2 - k / 2, cy - 4 + k, 2 * (k / 2) + 1, tag_ink);
	}
	static char opt[16];
#if CU_HOME_POWER_DUAL
	{	// Capsule: the power level at the foot of the tag ("H", "M+", "5W")
		const char *pn = cu_power_short(p->power, p->tx_hz, opt, sizeof opt);
		if (pn[0])
			cu_text(L->tiny, tgx + tw / 2, tgy + tgh - L->tiny->h - 4, pn, tag_ink, CU_CENTER, tw - 2);
	}
#endif

	int tx0 = tgx + tw + 8, tw_max = x0 + bw - 8 - tx0;
	static char buf[64], up[64];
	sbuf_t b;
	// The zone, and the channel's mode at the right of the same line
	const char *pm = ui_mode_name(p->mode);
	int mw = cu_text(L->tiny, tx0 + tw_max, y + 10, pm, main, CU_RIGHT, tw_max / 3);
	int zx = tx0 + (tw_max - mw - 8) / 2;
	if (CU_HOME_CH_NUMBER && !p->vfo && p->number) {	// Capsule: the channel number at the left
		int cw = cu_text(L->tiny, tx0, y + 10, cu_ch_number(p->number, opt, sizeof opt), CU_ACC(CU_A_TEAL, CU_TAN), CU_LEFT,
				 tw_max / 3);
		if (cw > mw)
			mw = cw;
		zx = tx0 + tw_max / 2;
	}
	cu_text(L->tiny, zx, y + 10, p->vfo ? "VFO" : p->zone, CU_TAN, CU_CENTER, tw_max - 2 * (mw + 8));
	// Name (a VFO shows its frequency, or the digits being typed)
	dual_name(s, i, buf, sizeof buf);
	cu_upper(up, sizeof up, buf);
	const font_t *nf[] = { L->large, L->medium, L->small };
	cu_text(cu_font_for(nf, 3, up, tw_max), tx0, y + 36, up, main, CU_LEFT, tw_max);
	// What PTT talks to and the channel's settings, or the caller while a call comes in
	sb_init(&b, buf, sizeof buf);
	if (rx) {
		if (false)	// Capsule+: no privacy-blocked flag on the pane
			sb_str(&b, TR(CALL_WHY_ENCRYPTED, "Encrypted: not played"));
		else
			sb_str(&b, p->caller);
	} else {
		sb_str(&b, p->target);
		if (p->target[0] && p->detail[0])
			sb_str(&b, "  ");
		sb_str(&b, p->detail);
	}
	cu_upper(up, sizeof up, buf);
	cu_text(L->small, tx0, y + 66, up, main, CU_LEFT, tw_max);
	// Frequency, and the level
	uint32_t hz = tx ? radio_tx_frequency(v) : p->rx_hz;
	sb_init(&b, buf, sizeof buf);
	sb_freq(&b, hz);
	int mx = x0 + bw - 8 - CU_METER_W;
	cu_text(L->small, tx0, y + 92, buf, CU_TAN, CU_LEFT, tw_max - CU_METER_W - 8);
	// The meter has its own place at the right and is always drawn
	if (tx)
		cu_meter(mx, y + 87, 5, CU_TXC, CU_DIM);
	else if (rx)
		cu_meter(mx, y + 87, cu_rssi_segments(p->rssi_dbm, true), CU_RXC, CU_DIM);
	else
		cu_meter(mx, y + 87, 0, CU_DIM, CU_DIM);
}

static __attribute__((noinline)) bool cu_home_dual(const radio_view_t *v, const ui_state_t *s)
{
	cu_pal();
	int h = gfx_height();
	int top = CU_BODY_Y, bot = h - CU_BAR_H - CU_STRIP_Y - CU_GAP;
	int ph = (bot - top - CU_GAP) / 2;
	gfx_clear(CU_BG);
	cu_strip(v, s, v->state, NULL);
	cu_dual_pane(v, s, 0, top, ph);
	cu_dual_pane(v, s, 1, top + ph + CU_GAP, ph);
	if (false)	// Capsule+: no Restricted Mode
		cu_bar(s, CU_ES("FAVS", "FAVS"), CU_ES("RESTRICTED", "RESTRINGIDO"), "");
	else if (false)	// Capsule+: no band scope return
		cu_bar(s, CU_ES("MENU", "MEN\xDA"), CU_ES("TO SCOPE", "ANALIZADOR"), CU_ES("BACK", "ATR\xC1S"));
	else
		cu_bar(s, CU_ES("MENU", "MEN\xDA"), "", "A/B");
	ui_draw_banner(s);
	return true;
}
#endif

// First word of a DMR ID database text when it is shaped like a call sign (letters and digits, a '/' allowed)
static void cu_split_caller(const char *name, uint32_t src, char *call, size_t cn, char *rest, size_t rn)
{
	call[0] = rest[0] = 0;
	const char *p = name;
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
		size_t n = (size_t)(p - st);
		memcpy(call, st, n);
		call[n] = 0;
		while (*p == ' ')
			p++;
		cu_upper(rest, rn, p);
	} else if (name[0]) {
		cu_upper(call, cn, name);
	} else {
		sb_init(&b, call, cn);
		sb_u32(&b, src, 1);
	}
}

// "45s AGO", "1m AGO" (or just "45s"): the seconds, minutes, hours or days since a call
static void cu_age(char *out, size_t cap, uint32_t ms, bool ago)
{
	uint32_t sec = ms / 1000u, n = sec;
	char unit = 's';
	if (sec >= 86400u) { n = sec / 86400u; unit = 'd'; }
	else if (sec >= 3600u) { n = sec / 3600u; unit = 'h'; }
	else if (sec >= 60u) { n = sec / 60u; unit = 'm'; }
	sbuf_t b;
	sb_init(&b, out, cap);
#if CONFIG_LANG_ONLY_ES
	if (ago)
		sb_str(&b, "HACE ");
#endif
	sb_u32(&b, n, 1);
	sb_chr(&b, unit);
#if !CONFIG_LANG_ONLY_ES
	if (ago)
		sb_str(&b, " AGO");
#endif
}

// The rows under the main bubble: the last calls heard, newest first. Where the radio keeps no list (an air mode) the
// one last caller it does keep
static void cu_heard(const radio_view_t *v, const ui_state_t *s, int y, int rows)
{
	const font_t *f = ui_layout.small;
	color_t hcol = CU_HEARD;	// the list sits on the black screen
	int w = gfx_width(), rowh = f->h + 2, n = 0;
	static char who[40], mid[24], age[16], up[40];
	sbuf_t b;
	if (v->ch.mode == RADIO_MODE_DMR) {
		for (uint8_t i = 0; i < ui_recent_count() && n < rows; i++) {
			const ui_recent_t *r = ui_recent_get(i);
			if (!r)
				continue;
			sb_init(&b, who, sizeof who);
			if (r->out) {
				sb_chr(&b, '>');
				if (r->name[0])
					sb_str(&b, r->name);
				else
					sb_u32(&b, r->dst, 1);
			} else {
				recent_dmr_identity(&b, r);
			}
			cu_upper(up, sizeof up, who);
			sb_init(&b, mid, sizeof mid);
			sb_str(&b, r->group ? "TG " : "PC ");
			sb_u32(&b, r->dst, 1);
			int cy = y + n * rowh + rowh / 2;
			int col2 = w * 5 / 12;
			int ax = w - 6;
			static char aged[20];
			cu_age(age, sizeof age, s->now_ms - r->ms, false);
			cu_age(aged, sizeof aged, s->now_ms - r->ms, true);
			// the age gives up its "AGO" before it runs into the talkgroup
			const char *shown = col2 + cu_tw(f, mid) + 8 + cu_tw(f, aged) <= ax ? aged : age;
			cu_text(f, ax, cy, shown, cu_acc ? CU_DIM : hcol, CU_RIGHT, w / 3);
			cu_text(f, 6, cy, up, hcol, CU_LEFT, col2 - 10);
			cu_text(f, col2, cy, mid, CU_ACC(CU_A_TEAL, hcol), CU_LEFT, ax - col2 - cu_tw(f, shown) - 6);
			n++;
		}
		return;
	}
#if CONFIG_MDC1200
	// An MDC-1200 channel keeps the last unit ID heard on it: "ID 0644   2m AGO"
	if (mdc_channel(v) && v->mdc.last_ms != 0 && (int32_t)(s->now_ms - v->mdc.last_ms) >= 0) {
		sb_init(&b, who, sizeof who);
		sb_str(&b, CU_ES("LAST ID ", "\xDALTIMO ID "));
		sb_mdc_id(&b, v->mdc.last_source);
		cu_age(age, sizeof age, s->now_ms - v->mdc.last_ms, true);
		int cy = y + rowh / 2;
		cu_text(f, w - 6, cy, age, hcol, CU_RIGHT, w / 3);
		cu_text(f, 6, cy, who, hcol, CU_LEFT, w - 12 - cu_tw(f, age) - 8);
		return;
	}
#endif
#if 0	// Capsule: its air modes' last-caller helpers (classic_air_*), which Capsule+ lacks; those modes take the stock page
	int idx = classic_air_index(v);
	if (idx >= 0) {
		const classic_recent_t *r = &classic_recent[idx];
		if (r->caller[0] && r->hz == v->ch.rx_hz && (int32_t)(s->now_ms - r->ms) >= 0) {
			cu_upper(up, sizeof up, r->caller);
			cu_age(age, sizeof age, s->now_ms - r->ms, true);
			int cy = y + rowh / 2;
			cu_text(f, w - 6, cy, age, hcol, CU_RIGHT, w / 3);
			cu_text(f, 6, cy, up, hcol, CU_LEFT, w - 12 - cu_tw(f, age) - 8);
		}
	}
#endif
}

// Conditions the Classic style also hands back to the stock screens: they carry warnings or detail this layout has no
// room for (a denied TX with its reason, trunk following, a hotspot, an emergency, a withheld encrypted call ...)
static bool cu_single_ok(const radio_view_t *v, const ui_state_t *s)
{
	if (v->hotspot || v->state == RS_TX_DENIED || s->dmr_off)
		return false;
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR &&
	    (v->dmr.sfr_role || v->dmr.focus_id || (v->state == RS_RX && (v->dmr.call.emergency))))
		return false;
#endif
#if CONFIG_DMR_TRUNK
	if (v->ch.mode == RADIO_MODE_DMR && v->t3.sys)
		return false;
#endif
#if CONFIG_P25
	if (v->ch.mode == RADIO_MODE_P25 && v->p25.trunk)
		return false;
#endif
#if CONFIG_MONITOR_SCAN
	if (v->monitor_scan.state != MC_OFF)
		return false;
#endif
	return true;
}

// ---- Capsule PIN screen (Restricted Mode) ----------------------------------------------------------------------------
// The title bubble, the prompt, four digit bubbles that fill as they are typed, the hint and a footnote
static __attribute__((noinline, unused)) bool cu_pin4(const ui_state_t *s, const char *title, const char *prompt, int typed,
	const char *status, const char *foot)
{
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), cx = w / 2;
	gfx_clear(CU_BG);
	cu_bubble(CU_STRIP_X_PAD, CU_STRIP_Y, w - 2 * CU_STRIP_X_PAD, CU_STRIP_H, 10, CU_BOX);
	char up[40];
	cu_upper(up, sizeof up, title);
	cu_text(L->small, cx, CU_STRIP_Y + CU_STRIP_H / 2, up, CU_TAN, CU_CENTER, w - 24);
	cu_text(L->small, cx, 92, prompt, CU_TAN, CU_CENTER, w - 16);
	int bw = 40, gap = 12, x = cx - (4 * bw + 3 * gap) / 2, y = 120;
	for (int i = 0; i < 4; i++, x += bw + gap) {
		bool on = i < typed;
		cu_bubble(x, y, bw, 52, 12, on ? CU_SEL : CU_BOX);
		if (on)
			cu_bubble_fill(x + bw / 2 - 7, y + 19, 14, 14, 7, CU_INK);
	}
	cu_text(L->tiny, cx, 200, status, CU_DIM, CU_CENTER, w - 16);
	if (foot != NULL)
		cu_text(L->tiny, cx, 222, foot, CU_DIM, CU_CENTER, w - 16);
	cu_bar(s, "OK", "", CU_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

// ---- Capsule Buddy Alert card ---------------------------------------------------------------------------------------
// A buddy keyed up: a card over the lower half with a gold star badge, "BUDDY ON THE AIR", the buddy large and the
// channel, and the banner's countdown as a bar along its foot
#define CU_GOLD		RGB565(255, 196, 0)
static void cu_star(int cx, int cy, int r, color_t c)
{
	// a five-pointed star, filled row by row: a row is inside where it crosses the outline an odd number of times
	static const int8_t pt[10][2] = { { 0, -100 }, { 24, -31 }, { 95, -31 }, { 38, 12 }, { 59, 81 },
					  { 0, 38 }, { -59, 81 }, { -38, 12 }, { -95, -31 }, { -24, -31 } };
	for (int y = -r; y <= r; y++) {
		int xs[10], n = 0;
		for (int i = 0; i < 10; i++) {
			int x0 = pt[i][0] * r, y0 = pt[i][1] * r, x1 = pt[(i + 1) % 10][0] * r, y1 = pt[(i + 1) % 10][1] * r;
			int yy = y * 100;
			if ((y0 <= yy && y1 > yy) || (y1 <= yy && y0 > yy))
				xs[n++] = (x0 + (yy - y0) * (x1 - x0) / (y1 - y0)) / 100;
		}
		for (int i = 0; i < n; i++)	// sort the crossings
			for (int j = i + 1; j < n; j++)
				if (xs[j] < xs[i]) { int t = xs[i]; xs[i] = xs[j]; xs[j] = t; }
		for (int i = 0; i + 1 < n; i += 2)
			gfx_fill(cx + xs[i], cy + y, xs[i + 1] - xs[i] + 1, 1, c);
	}
}

static __attribute__((noinline, unused)) bool cu_buddy_card(const ui_state_t *s)
{
	const ui_banner_t *bn = &s->banner;
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), h = gfx_height();
	int cw = w - 2 * CU_STRIP_X_PAD, ch = 132, x = CU_STRIP_X_PAD, y = h - CU_BAR_H - CU_STRIP_Y - CU_GAP - ch;
	cu_bubble_fill(x, y, cw, ch, 14, CU_GOLD);
	cu_bubble_fill(x + 3, y + 3, cw - 6, ch - 6, 12, CU_BOX);
	int cx = w / 2;
	cu_bubble_fill(cx - 22, y - 16, 44, 40, 20, CU_GOLD);	// the badge on the card's top edge
	cu_star(cx, y + 4, 14, CU_ONCOL);
	cu_text(L->tiny, cx, y + 38, CU_ES("BUDDY ON THE AIR", "AMIGO EN EL AIRE"), CU_GOLD, CU_CENTER, cw - 16);
	char up[UI_BANNER_TEXT];
	cu_upper(up, sizeof up, bn->title);
	cu_text_px(36, cx, y + 70, up, CU_TAN, CU_CENTER, cw - 16);
	cu_text(L->small, cx, y + 102, bn->text, CU_DIM, CU_CENTER, cw - 16);
	uint32_t left = (int32_t)(bn->until_ms - s->now_ms) > 0 ? bn->until_ms - s->now_ms : 0;
	int bw = cw - 40, lit = (int)((uint64_t)left * (uint32_t)bw / 8000u);
	if (lit > bw)
		lit = bw;
	gfx_fill(x + 20, y + ch - 14, bw, 3, CU_LINE);
	gfx_fill(x + 20, y + ch - 14, lit, 3, CU_GOLD);
	return true;
}

// ---- Capsule transmit timer ring ----------------------------------------------------------------------------------
// Settings > Display > Transmit timer ring: while transmitting, the main bubble's edge is a ring that runs down to the
// time-out timer (red the time left, dim the time gone, from the top middle clockwise), and the time left at its top
// left. With no time-out the time on air counts up and no ring is drawn
static __attribute__((noinline)) void cu_tx_ring(const radio_view_t *v, int x, int y, int w, int h, int r)
{
	uint32_t el = v->tx_elapsed_ms / 1000u;
	static char t[8];
	sbuf_t b;
	sb_init(&b, t, sizeof t);
	sb_mmss(&b, v->tot_s ? (el < v->tot_s ? v->tot_s - el : 0) : el);
	cu_text(ui_layout.tiny, x + 12, y + 10, t, CU_TXC, CU_LEFT, 60);
	if (!v->tot_s)
		return;
	// The edge as a path from the top middle, clockwise, corners round: straight runs and quarter circles of radius r,
	// a 4-pixel dot every pixel along it. Dim as far as the time gone, red for the time left
	static const uint8_t qc[9] = { 255, 250, 236, 212, 181, 142, 98, 50, 0 };	// cos of 0..90 degrees in 8 steps
	const int k = 4;
	int run_h = w - 2 * r, run_v = h - 2 * r, arc = (r * 314 + 100) / 200;	// a quarter circle's length
	int total = run_h + 2 * run_v + run_h + 4 * arc;
	uint32_t ms = (uint32_t)v->tot_s * 1000u;
	int gone = v->tx_elapsed_ms >= ms ? total : (int)((uint64_t)v->tx_elapsed_ms * (uint32_t)total / ms);
	int rr = r - k / 2;	// the dots' centres run this far from the corner's centre, inside the bubble
	int x0 = x + r, x1 = x + w - r - 1, y0 = y + r, y1 = y + h - r - 1;
	for (int p = 0; p < total; p++) {
		int q = (p + run_h / 2) % total, px, py;	// from the top left corner's end, clockwise
		// the corners' centres: top right (x1, y0), bottom right (x1, y1), bottom left (x0, y1), top left (x0, y0)
		if (q < run_h) { px = x0 + q; py = y + k / 2; }
		else if ((q -= run_h) < arc) { int i = q * 8 / arc; px = x1 + qc[8 - i] * rr / 255; py = y0 - qc[i] * rr / 255; }
		else if ((q -= arc) < run_v) { px = x + w - 1 - k / 2; py = y0 + q; }
		else if ((q -= run_v) < arc) { int i = q * 8 / arc; px = x1 + qc[i] * rr / 255; py = y1 + qc[8 - i] * rr / 255; }
		else if ((q -= arc) < run_h) { px = x1 - q; py = y + h - 1 - k / 2; }
		else if ((q -= run_h) < arc) { int i = q * 8 / arc; px = x0 - qc[8 - i] * rr / 255; py = y1 + qc[i] * rr / 255; }
		else if ((q -= arc) < run_v) { px = x + k / 2; py = y1 - q; }
		else { q -= run_v; int i = q * 8 / arc; px = x0 - qc[i] * rr / 255; py = y0 - qc[8 - i] * rr / 255; }
		gfx_fill(px - k / 2, py - k / 2, k, k, p < gone ? CU_DIM : CU_TXC);
	}
}

// The entry points are not inlined: merged into ui_draw_home, ui_draw_list and ui_draw_quick they grew those frames
// and the UI task's stack check (tools/stack_check.py) came out 32 bytes over
static __attribute__((noinline)) bool cu_home(const radio_view_t *v, const ui_state_t *s)
{
	cu_pal();
#if CONFIG_DUAL_WATCH
	if (s->dual.on)
		return false;	// the stock Home hands dual watch to ui_draw_home_dual, which this style also draws
#endif
	if (!cu_single_ok(v, s) || gfx_width() < 200 || gfx_height() < 300)
		return false;
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), h = gfx_height();
	bool tx = v->state == RS_TX, receiving = v->state == RS_RX;
	bool data = tx && (v->tx_auto || v->aprs_tx);
	bool analog = v->ch.mode == RADIO_MODE_FM;
	static char buf[64], l1[48], l2[48], up[64];
	static char call[24], rest[48], loc[40];
	call[0] = rest[0] = loc[0] = 0;
	sbuf_t b;
	bool rx = false;
	l1[0] = l2[0] = 0;

	// What this mode puts on the two lines under the name, and who is calling
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR) {
		rx = receiving && v->dmr.active && (v->dmr.state == RDMR_RX || v->dmr.state == RDMR_RX_OTHER) && v->dmr.call.src;
		sb_init(&b, l1, sizeof l1);
		if (rx)
			sb_target(&b, v->dmr.call.dst, !v->dmr.call.group, v->dmr.call.dst_name);
		else
			sb_target(&b, v->dmr.target_id, v->dmr.target_private, v->dmr.target_name);
		sb_init(&b, l2, sizeof l2);
		sb_str(&b, "TS");
		if (rx && v->dmr.rx_ts)
			sb_u32(&b, v->dmr.rx_ts, 1);
		else
			sb_u32(&b, v->dmr.ts, 1);
		sb_str(&b, " CC");
		sb_u32(&b, rx ? v->dmr.rx_cc : v->dmr.cc, 1);
		if (rx) {
			// src_name is cut at 16 characters, which loses the city: ask for the ID database's whole text
			static char full[49];	// DMR_IDDB_TEXT_MAX + 1
			(void)full;
			cu_split_caller(hud_caller_text(v->dmr.call.src, v->dmr.call.src_name),
					v->dmr.call.src, call, sizeof call, rest, sizeof rest);
			// "NAME CITY STATE COUNTRY": the first word is the name, the rest is where they are
			char *sp = strchr(rest, ' ');
			if (sp != NULL) {
				*sp++ = 0;
				while (*sp == ' ')
					sp++;
				str_copy(loc, sizeof loc, sp);
			}
		}
	}
#endif
	// Capsule+: the other digital modes, with the same two lines and the caller large
	if (hud_air_mode(v->ch.mode)) {
		static char note[24];
		note[0] = 0;
		rx = hud_air_lines(v, l1, sizeof l1, l2, sizeof l2, call, sizeof call, note, sizeof note) && receiving;
		if (!rx)
			call[0] = 0;
		else if (note[0])	// their name, D-STAR's slow-data message or "ENCRYPTED"
			str_copy(rest, sizeof rest, note);
	}
	if (analog) {
		sb_init(&b, l1, sizeof l1);
		if (v->bcast)	// the receiver is fixed: no width or tones
			sb_str(&b, TR(HOME_CHIP_BROADCAST_FM, "Broadcast FM"));
		else if (v->am)
			sb_str(&b, "AM");
		else {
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
		rx = receiving;
#if CONFIG_MDC1200
		// An MDC-1200 channel: the caller's unit ID, once its burst is heard, large as a digital caller is
		if (rx && mdc_channel(v) && v->mdc.source != 0) {
			sb_init(&b, call, sizeof call);
			sb_str(&b, "ID ");
			sb_mdc_id(&b, v->mdc.source);
		}
#endif
	}

	gfx_clear(CU_BG);
	cu_strip(v, s, v->state, NULL);
	int heard_rows = 4, heard_h = heard_rows * (L->small->h + 2);
	int bar_y = h - CU_BAR_H - CU_STRIP_Y;
	int heard_y = bar_y - CU_GAP - heard_h;
	int my = CU_BODY_Y, mh = heard_y - CU_GAP - my, mw = w - 2 * CU_STRIP_X_PAD;
	int mx = CU_STRIP_X_PAD, cx = w / 2, inner = mw - 24;
	cu_bubble(mx, my, mw, mh, 10, CU_BOX);
	{	// The zone, and the channel's mode at the right of the same line (Capsule, Power level on Home: the power level
		// there instead, "H", "M+", "L-": the strip above already names the mode)
		static char opt[16];
		const char *right = mode_word(v);
		color_t rc = CU_ACC(CU_A_ORANGE, CU_TAN);
		if (CU_HOME_POWER && !data && v->ch.tx_hz) {
			const char *pn = cu_power_short(v->power, radio_tx_frequency(v), opt, sizeof opt);
			if (pn[0]) {
				right = pn;
				if (tx)
					rc = CU_TXC;
			}
		}
		int mwid = cu_text(L->tiny, mx + mw - 12, my + 10, right, rc, CU_RIGHT, inner / 3);
		if (CU_HOME_CH_NUMBER && !v->vfo && v->channel_number) {	// Capsule: the channel number at the left
			int cw = cu_text(L->tiny, mx + 12, my + 10, cu_ch_number(v->channel_number, opt, sizeof opt),
					 CU_ACC(CU_A_TEAL, CU_TAN), CU_LEFT, inner / 3);
			if (cw > mwid)
				mwid = cw;
		}
		cu_text(L->tiny, cx, my + 10, v->vfo ? "VFO" : v->zone_name, CU_ACC(CU_A_TEAL, CU_TAN), CU_CENTER,
			inner - 2 * (mwid + 8));
	}

	// The name: the channel, a VFO's frequency or the digits being typed
	if (s->entry)
		home_entry_text(s, buf, sizeof buf);
	else if (v->vfo) {
		sb_init(&b, buf, sizeof buf);
		sb_freq(&b, tx ? radio_tx_frequency(v) : v->ch.rx_hz);
	} else
		str_copy(buf, sizeof buf, v->ch.name);
	cu_upper(up, sizeof up, buf);

	uint32_t hz = tx ? radio_tx_frequency(v) : v->ch.rx_hz;
	static char fl[40];
	sb_init(&b, fl, sizeof fl);
	if (!analog) {
		sb_str(&b, l2);
		sb_str(&b, "  ");
	}
	sb_freq(&b, hz);
	sb_str(&b, " MHz");

	int sq_y = my + mh - 16;
#if CONFIG_UI_KRAKEN
	if (kr_on()) {
		sb_init(&b, fl, sizeof fl);
		sb_freq(&b, hz);
		kr_home(v, s, up, l1, l2, call, rest, loc, fl, rx);
		cu_bar(s, CU_ES("MENU", "MEN\xDA"), "", hud_wx_key(v) ? "WIRES-X" : "");
		ui_draw_banner(s);
		return true;
	}
#endif
	if (tx && !data) {
		if (s->tx_ring)	// Settings > Display > Transmit timer ring
			cu_tx_ring(v, mx, my, mw, mh, 10);
		cu_text_px(40, cx, my + 48, cu_tx_word(v), CU_TXC, CU_CENTER, inner);
		cu_text(L->small, cx, my + 88, l1, CU_TAN, CU_CENTER, inner);
		cu_text(L->small, cx, my + 118, fl, cu_acc ? CU_DIM : CU_TAN, CU_CENTER, inner);
		cu_meter(cx - CU_METER_W / 2, sq_y, 5, CU_TXC, CU_DIM);
	} else if (data) {
		cu_text_px(40, cx, my + 48, TR(STATE_SENDING, "SENDING"), CU_TXC, CU_CENTER, inner);
		cu_text(L->small, cx, my + 118, fl, cu_acc ? CU_DIM : CU_TAN, CU_CENTER, inner);
		cu_meter(cx - CU_METER_W / 2, sq_y, 5, CU_TXC, CU_DIM);
	} else if (rx && call[0]) {
		// A call: the caller large, then who, then the talkgroup
		cu_text_px(44, cx, my + 50, call, CU_RXC, CU_CENTER, inner);
		static char who[48];
		sbuf_t wb;
		sb_init(&wb, who, sizeof who);
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR && rest[0]) {
			sb_str(&wb, rest);
			sb_str(&wb, " - ");
			sb_u32(&wb, v->dmr.call.src, 1);
		}
#endif
		if (hud_air_mode(v->ch.mode))
			sb_str(&wb, rest);
		if (who[0]) {
			cu_text(L->small, cx, my + 88, who, CU_TAN, CU_CENTER, inner);
			sb_init(&b, buf, sizeof buf);
			sb_str(&b, l1);
			if (l2[0]) {
				sb_chr(&b, ' ');
				sb_str(&b, l2);
			}
			if (loc[0]) {
				cu_text(L->small, cx, my + 105, loc, CU_TAN, CU_CENTER, inner);
				cu_text(L->small, cx, my + 122, buf, CU_TAN, CU_CENTER, inner);
			} else
				cu_text(L->small, cx, my + 122, buf, CU_TAN, CU_CENTER, inner);
		} else {
			cu_text(L->small, cx, my + 98, l1, CU_TAN, CU_CENTER, inner);
			cu_text(L->small, cx, my + 122, l2, CU_TAN, CU_CENTER, inner);
		}
		cu_meter(cx - CU_METER_W / 2, sq_y, cu_rssi_segments(meter_dbm(v->rssi_dbm, v), true), CU_RXC, CU_DIM);
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR && fl_of(v->dmr.call.src) >= 0)	// the caller's flag, left of the meter
			hud_flag(fl_of(v->dmr.call.src), mx + 14, sq_y - 9, 30, 20);
#endif
	} else {
		cu_text_px(40, cx, my + 48, up, rx ? CU_RXC : CU_TAN, CU_CENTER, inner);
		cu_text(L->small, cx, my + 88, l1, CU_TAN, CU_CENTER, inner);
		cu_text(L->small, cx, my + 118, fl, cu_acc ? CU_DIM : CU_TAN, CU_CENTER, inner);
		cu_meter(cx - CU_METER_W / 2, sq_y,
			 receiving ? cu_rssi_segments(meter_dbm(v->rssi_dbm, v), true) : 0, CU_RXC, CU_DIM);
	}
	cu_heard(v, s, heard_y, heard_rows);
	if (false)	// Capsule+: no Restricted Mode
		cu_bar(s, CU_ES("FAVS", "FAVS"), CU_ES("RESTRICTED", "RESTRINGIDO"), "");
	else if (false)	// Capsule+: no band scope return
		cu_bar(s, CU_ES("MENU", "MEN\xDA"), CU_ES("TO SCOPE", "ANALIZADOR"), CU_ES("BACK", "ATR\xC1S"));
	else
		cu_bar(s, CU_ES("MENU", "MEN\xDA"), "", hud_wx_key(v) ? "WIRES-X" : "");	// Capsule+: Back is A/B in dual watch only; WIRES-X on a System Fusion channel
	ui_draw_banner(s);
	return true;
}

// ---- lists: the menu and every submenu ---------------------------------------------------------------------

static __attribute__((noinline)) bool cu_list(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l)
{
	cu_pal();
	if ((l->body != NULL && (l->count == 0 || strlen(l->body) > 36 || strchr(l->body, '\n') != NULL)) || l->header != NULL || gfx_width() < 200 ||
	    gfx_height() < 300)
		return false;	// text pages and search results keep their own layout; a short note over a list is drawn
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), h = gfx_height();
	int top = CU_BODY_Y, bot = h - CU_BAR_H - CU_STRIP_Y - CU_GAP;
	int rowh = 45, step = rowh + CU_GAP;
	int rows = (bot - top + CU_GAP) / step;
	if (rows < 1)
		rows = 1;
	gfx_clear(CU_BG);
	cu_strip(v, s, v->state, NULL);
	if (l->body != NULL && l->body[0]) {	// Capsule+: the list's short note (Nearby repeaters), over the rows
		cu_text(L->small, CU_STRIP_X_PAD + 6, top + L->small->h / 2, l->body, CU_AMBER, CU_LEFT, w - 2 * CU_STRIP_X_PAD - 12);
		top += L->small->h + 6;
		rows = (bot - top + CU_GAP) / step;
		if (rows < 1)
			rows = 1;
	}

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
		cu_text(L->small, w / 2, top + 20, l->empty, CU_DIM, CU_CENTER, w - 24);

	for (int r = 0; r < rows && first + r < l->count; r++) {
		uint16_t i = (uint16_t)(first + r);
		ui_item_t it;
		it.label[0] = it.value[0] = 0;
		it.num = 0;
		it.flags = 0;
		l->item(i, &it);
		int y = top + r * step;
		bool focus = i == l->focus && !(it.flags & UI_ITEM_INFO);
		color_t bg = focus ? ((it.flags & UI_ITEM_EDIT) ? CU_AMBER : CU_SEL) : CU_BOX;
		color_t fg = focus ? ((it.flags & UI_ITEM_EDIT) ? CU_ONCOL : CU_INK) : (it.flags & UI_ITEM_DIM) ? CU_LINE : (it.flags & UI_ITEM_WARN) ? CU_AMBER : CU_TAN;
		color_t vfg = focus ? ((it.flags & UI_ITEM_EDIT) ? CU_ONCOL : CU_INK) : (it.flags & UI_ITEM_TEMP) ? CU_AMBER : CU_DIM;
		cu_bubble_sel(CU_STRIP_X_PAD, y, w - 2 * CU_STRIP_X_PAD, rowh, 11, bg);

		static char label[56], val[48], text[64];
		sbuf_t b;
		sb_init(&b, text, sizeof text);
		int lx = CU_STRIP_X_PAD + 12;
		if (it.num && cu_acc != NULL) {
			// Drive: the row's number in its own dashboard colour (white on the picked row)
			char num[2] = { (char)it.num, 0 };
			lx += cu_text_px(31, lx, y + rowh / 2, num, focus ? fg : cu_acc_turn((unsigned)(it.num - '1')), CU_LEFT, 40) + 12;
		} else if (it.num) {
			sb_chr(&b, it.num);
			sb_str(&b, "  ");
		}
		sb_str(&b, it.label);
		cu_upper(label, sizeof label, text);
		if (it.flags & UI_ITEM_EDIT) {
			sb_init(&b, val, sizeof val);
			sb_chr(&b, '<');
			sb_str(&b, it.value);
			sb_chr(&b, '>');
		} else {
			str_copy(val, sizeof val, it.value);
		}
		int avail = w - 2 * CU_STRIP_X_PAD - 28;
		int vw = 0;
		if (kr_on())
			cu_upper(val, sizeof val, val);
		if (val[0]) {
			vw = cu_text_px(22, w - CU_STRIP_X_PAD - 14, y + rowh / 2, val, vfg, CU_RIGHT, avail / 2) + 10;
		}
		cu_text_px(31, lx, y + rowh / 2, label, fg, CU_LEFT, avail - vw - (lx - CU_STRIP_X_PAD - 12));
	}

	const char *title = l->name != NULL ? l->name : l->prefix;
	static char tt[40];
	tt[0] = 0;
	if (title != NULL)
		cu_upper(tt, sizeof tt, title);
	cu_bar(s, "OK", tt, CU_ES("BACK", "ATR\xC1S"));
	int ax = kr_on() ? 70 : 52;
	int cy = h - CU_BAR_H - CU_STRIP_Y + CU_BAR_H / 2;
	if (first > 0)
		for (int k = 0; k < 7; k++)
			gfx_hline(w / 2 - ax - k / 2, cy - 4 + k, 2 * (k / 2) + 1, CU_TAN);
	if (first + rows < l->count)
		for (int k = 0; k < 7; k++)
			gfx_hline(w / 2 + ax - (6 - k) / 2, cy - 4 + k, 2 * ((6 - k) / 2) + 1, CU_TAN);
	ui_draw_banner(s);
	return true;
}

// ---- Quick settings ---------------------------------------------------------------------------------------------

static __attribute__((noinline)) bool cu_quick(const radio_view_t *v, const ui_state_t *s)
{
	cu_pal();
	if (gfx_width() < 200 || gfx_height() < 300)
		return false;
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), h = gfx_height();
	int top = CU_BODY_Y, bot = h - CU_BAR_H - CU_STRIP_Y - CU_GAP;
	int tw = (w - 2 * CU_STRIP_X_PAD - 2 * CU_GAP) / 3, th = (bot - top - 2 * CU_GAP) / 3;
	char label[24];
	gfx_clear(CU_BG);
	cu_strip(v, s, v->state, NULL);
	for (int i = 0; i < UI_QUICK_TILES; i++) {
		int x = CU_STRIP_X_PAD + (i % 3) * (tw + CU_GAP), y = top + (i / 3) * (th + CU_GAP);
		char value[12], name[40], up[48], shown[16];
		bool ok = ui_quick_tile(i, v, s, label, sizeof label, value, sizeof value);
		bool focus = i == s->quick_focus;
		bool edit = focus && s->quick_edit;
		color_t bg = focus ? (edit ? CU_AMBER : CU_SEL) : CU_BOX;
		color_t fg = focus ? (edit ? CU_ONCOL : CU_INK) : ok ? CU_TAN : CU_LINE;
		cu_bubble_sel(x, y, tw, th, 10, bg);
		sbuf_t b;
		sb_init(&b, name, sizeof name);
		sb_chr(&b, label[0]);
		sb_chr(&b, ' ');
		sb_str(&b, label + 1);
		cu_upper(up, sizeof up, name);
		cu_text(L->tiny, x + tw / 2, y + 16, up, focus || !ok || cu_acc == NULL ? fg : cu_acc_turn((unsigned)i), CU_CENTER, tw - 8);
		if (edit) {
			sb_init(&b, shown, sizeof shown);
			sb_chr(&b, '<');
			sb_str(&b, value);
			sb_chr(&b, '>');
		} else {
			str_copy(shown, sizeof shown, value);
		}
		char vup[16];
		cu_upper(vup, sizeof vup, shown);
		cu_text_px(40, x + tw / 2, y + th - th * 2 / 5, vup, fg, CU_CENTER, tw - 2);
	}
	cu_bar(s, "OK", "", CU_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

#endif	// CONFIG_UI_BUBBLE
