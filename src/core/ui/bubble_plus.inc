// SPDX-License-Identifier: MIT
// Copyright (c) 2026 W5ADH
// Capsule+ in Capsule's Bubble look (Settings > Display > Visual style): Home with the Command Center and the
// Incoming RX window, Sat Select and Sat Track, the band scope and the Buddies list, drawn with bubble_ui.inc's
// bubbles, Saira lettering and the chosen colour scheme. The behaviour is the HUD's (hud_ui.inc): only the drawing
// differs. Included at the end of ui_screens.c, after hud_ui.inc and bubble_ui.inc.

#if CONFIG_UI_BUBBLE

// Home: the Command Center (SK1 held), else Capsule's own single or dual watch screen, with the Incoming RX window
// over it. False: a page the Bubble look doesn't draw (the stock layout in its font)
static __attribute__((noinline)) bool bub_home(const radio_view_t *v, const ui_state_t *s)
{
	bool pop = hp.shown && hud_pop_context(s);
	bool drawn;
	if (hp.cmd) {
		hud_home_cmd(v, s);	// drawn through the primitives below
		drawn = true;
	}
#if CONFIG_DUAL_WATCH
	else if (s->dual.on) {
		drawn = cu_home_dual(v, s);
	}
#endif
	else {
		drawn = cu_home(v, s);
	}
	if (!drawn)
		return false;
	if (pop)
		hud_popup(s);
	if (hp.cmd || pop)
		ui_draw_banner(s);
	return true;
}

// The HUD's colour roles in the chosen scheme: the Capsule+ screens (and the start-up screen) draw with hc, so they
// follow it. Called after cu_pal (custom_palette)
static void bub_hc_map(void)
{
	hc.bg = hc.black = hc.wall_dim = CU_BG;
	hc.panel = hc.band = hc.deep = hc.rxd = CU_BOX;
	hc.prim = hc.bright = hc.white = CU_TAN;
	hc.dim = CU_DIM;
	hc.line = hc.wall = CU_LINE;
	hc.rx = CU_RXC;
	hc.tx = CU_TXC;
	hc.amber = CU_SEL;
	hc.ink = CU_INK;
}

// Text at the HUD's size px, in Saira: about a third larger, as Saira's capitals are smaller and narrower for the
// size (it still shrinks to fit max_w)
static int bub_text(int px, int x, int cy, const char *s, color_t c, int align, int max_w)
{
	return cu_text_px(px * 4 / 3 + 1, x, cy, s, c, align, max_w);
}

// A panel: a plain bubble, or one filled with its face colour (the selection); a call, a transmission or a
// highlighted panel keeps its colour as a ring
static void bub_panel(int x, int y, int w, int h, color_t face, color_t line, int lw)
{
	int big = hud_small() ? 6 : 10, r = h < 2 * big ? h / 2 : big;
	if (face != hc.panel) {
		cu_bubble_fill(x, y, w, h, r, face);
		return;
	}
	if (line == hc.rx || line == hc.tx || (line == hc.amber && hc.amber != hc.prim))
		cu_bubble_outline(x, y, w, h, r, lw > 1 ? 2 : 1, line, CU_BOX);
	else
		cu_bubble(x, y, w, h, r, CU_BOX);
}

// A small word in a pill: filled, or outlined on its bubble
static void bub_tag(int x, int y, int w, int h, const char *word, color_t fill, color_t line, color_t ink)
{
	int r = h / 2 < 6 ? h / 2 : 6;
	if (fill && ink == fill)
		ink = CU_BOX;	// Navy, Red White Blue, Drive Night: white ink on a white pill left it blank
	if (fill)
		cu_bubble_fill(x, y, w, h, r, fill);
	else
		cu_bubble_outline(x, y, w, h, r, 1, line, CU_BOX);
	cu_text_px(hud_small() ? 11 : 13, x + w / 2, y + h / 2, word, ink, CU_CENTER, w - (hud_small() ? 2 : 4));
}

// The small screens' strip: one slim bubble with the state's pill, the mode, the signal bars and the battery
static void bub_strip_small(const radio_view_t *v, const ui_state_t *s)
{
	ui_strip_draws++;
	int w = gfx_width(), y = HUD_PAD, h = HUD_STRIP_H, cy = y + h / 2;
	bool kr = false;
#if CONFIG_UI_KRAKEN_SMALL
	kr = kr_on();
#endif
	color_t face = kr ? CU_BG : CU_BOX;
	if (!kr)
		cu_bubble(HUD_PAD, y, w - 2 * HUD_PAD, h, 5, CU_BOX);
	radio_state_t st = v->state;
	if (st == RS_IDLE && v->monitor && v->ch.mode != RADIO_MODE_DMR)
		st = RS_RX;
	bool rx = st == RS_RX, tx = st == RS_TX;
#if CONFIG_DUAL_WATCH
	if (st == RS_IDLE && s->dual.on && s->dual.rx != UI_DUAL_NONE)
		rx = true;
#endif
	const char *word = tx ? "TX" : rx ? "RX" : st == RS_TX_DENIED ? HUD_ES("NO TX", "SIN TX") : s->scanning ? HUD_ES("SCAN", "SCAN") : HUD_ES("IDLE", "LIBRE");
	int px = HUD_PAD + 3;
	if ((tx || rx) && kr)
		cu_bubble(px, y + 1, 34, h - 2, 5, tx ? CU_TXC : CU_RXC);
	else if (tx || rx)
		cu_bubble_fill(px, y + 2, 34, h - 4, (h - 4) / 2, tx ? CU_TXC : CU_RXC);
	else if (kr)
		cu_bubble_outline(px, y + 1, 34, h - 2, 5, 1, CU_LINE, face);
	else
		cu_bubble_outline(px, y + 2, 34, h - 4, (h - 4) / 2, 1, CU_TAN, face);
	cu_text_px(11, px + 17, cy, word, tx || rx ? CU_INK : CU_TAN, CU_CENTER, 34);	// 26 cut "IDLE" to "ID.."
	int rx0 = w - HUD_PAD - 4;
	if (!s->no_battery) {
		static char pc[8];
		sbuf_t b;
		sb_init(&b, pc, sizeof pc);
		sb_u32(&b, s->battery_pct, 1);
		sb_chr(&b, '%');
		rx0 -= cu_text_px(11, rx0, cy, pc, CU_TAN, CU_RIGHT, 34) + 2;
		uint8_t low = s->low_batt_pct ? s->low_batt_pct : 15;
		color_t bc = s->battery_pct <= low ? CU_SEL : CU_TAN;
		rx0 -= 15;
		cu_bubble_outline(rx0, cy - 4, 13, 8, 2, 1, bc, face);
		gfx_fill(rx0 + 13, cy - 2, 1, 4, bc);
		int fw = 9 * s->battery_pct / 100;
		if (fw > 0)
			gfx_fill(rx0 + 2, cy - 2, fw, 4, bc);
		rx0 -= 4;
	}
	rx0 -= 12;
	uint8_t bars = rssi_bars(meter_dbm(v->rssi_dbm, v));
	for (int i = 0; i < 4; i++)
		gfx_fill(rx0 + i * 3, cy + 4 - (i + 1) * 2, 2, (i + 1) * 2, i < bars ? CU_TAN : CU_LINE);
	cu_text_px(13, px + 39, cy, mode_word(v), CU_TAN, CU_LEFT, rx0 - 4 - (px + 39));
}

// The small screens' key bar: one slim bubble with the two keys' words at its ends (a toast fills it)
static void bub_bar_small(const ui_state_t *s, const char *left, const char *right)
{
	ui_hint_draws++;
	int w = gfx_width(), y = HUD_BAR_Y, h = HUD_BAR_H, cy = y + h / 2;
	if (s->toast != NULL) {
		cu_bubble_fill(HUD_PAD, y, w - 2 * HUD_PAD, h, 5, CU_SEL);
		cu_text_px(13, w / 2, cy, s->toast, CU_INK, CU_CENTER, w - 10);
		return;
	}
#if CONFIG_UI_KRAKEN_SMALL
	if (kr_on()) {	// the left key a filled pill, the right one a card
		if (left != NULL && left[0]) {
			cu_bubble(HUD_PAD, y, 56, h, h / 2, CU_SEL);
			cu_text_px(13, HUD_PAD + 28, cy, left, CU_INK, CU_CENTER, 50);
		}
		if (right != NULL && right[0]) {
			cu_bubble_outline(w - HUD_PAD - 56, y, 56, h, h / 2, 1, CU_LINE, CU_BOX);
			cu_text_px(13, w - HUD_PAD - 28, cy, right, CU_TAN, CU_CENTER, 50);
		}
		return;
	}
#endif
	cu_bubble(HUD_PAD, y, w - 2 * HUD_PAD, h, 5, CU_BOX);
	if (left != NULL && left[0])
		cu_text_px(13, HUD_PAD + 6, cy, left, CU_TAN, CU_LEFT, w / 2 - 8);
	if (right != NULL && right[0])
		cu_text_px(13, w - HUD_PAD - 6, cy, right, CU_TAN, CU_RIGHT, w / 2 - 8);
}

static void bub_strip(const radio_view_t *v, const ui_state_t *s)
{
	if (hud_small()) {
		bub_strip_small(v, s);
		return;
	}
	cu_strip(v, s, v->state, NULL);
}

static void bub_bar(const ui_state_t *s, const char *left, const char *mid, const char *right)
{
	if (s->restricted && ui_frame()->scr == SCR_HOME) {	// Restricted Mode, as hud_keys
		left = "FAVS";
		mid = "";
		right = HUD_ES("LOCKED", "BLOQUEADO");
	}
	if (hud_small()) {
		bub_bar_small(s, left, right);
		return;
	}
	ui_hint_draws++;
	cu_bar(s, left, mid, right);
}

// A screen's title: a slim bubble with the name, and a note on the right
static int bub_title(int y, const char *name, const char *right, color_t rcol)
{
	int w = gfx_width(), x0 = CU_STRIP_X_PAD, bw = w - 2 * CU_STRIP_X_PAD;
	if (hud_small()) {
		x0 = HUD_PAD;
		bw = w - 2 * HUD_PAD;
		cu_bubble(x0, y, bw, 12, 5, CU_BOX);
		int rw = right != NULL && right[0] ? cu_text_px(11, x0 + bw - 5, y + 6, right, rcol, CU_RIGHT, 76) + 5 : 0;
		cu_text_px(13, x0 + 6, y + 6, name, CU_TAN, CU_LEFT, bw - 11 - rw);
		return y + 14;
	}
	cu_bubble(x0, y, bw, 24, 9, CU_BOX);
	int rw = right != NULL && right[0] ? cu_text_px(15, x0 + bw - 10, y + 12, right, rcol, CU_RIGHT, 90) + 8 : 0;
	cu_text_px(17, x0 + 10, y + 12, name, CU_TAN, CU_LEFT, bw - 20 - rw);
	return y + 27;
}

#endif	// CONFIG_UI_BUBBLE
