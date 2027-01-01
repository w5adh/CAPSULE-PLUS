// SPDX-License-Identifier: MIT
// Copyright (c) 2026 W5ADH
// Capsule+ Kraken style (Settings > Display > Style): the look of the Kraken firmware on the DM-32. It uses the Bubble
// look's machinery (bubble_ui.inc: lettering, lists, Quick settings, the Capsule+ screens) in Kraken's colors
// (kr_pal), and draws Home, the Incoming RX window and the key bar itself: rounded cards, a solid card for a call or
// a transmission, and the swoosh meter with its ten bubbles. Included at the end of ui_screens.c, after bubble_plus.inc.

#if CONFIG_UI_KRAKEN

#define KR_X	CU_STRIP_X_PAD
#define KR_BAR_Y	(gfx_height() - CU_BAR_H - CU_STRIP_Y)

// The meter: a wave that swells to the right, ten bubbles along it, `lit` of them in `col`
static __attribute__((noinline)) void kr_swoosh(int x, int y, int w, int h, int lit, color_t col)
{
	// the wave's top and bottom at every eighth of the width, in 64ths of the height
	static const uint8_t top[9] = { 36, 22, 17, 21, 30, 34, 29, 18, 1 };
	static const uint8_t bot[9] = { 36, 42, 48, 52, 54, 58, 61, 63, 63 };
	// the bubbles: centre (64ths of the width and height) and radius (64ths of the height)
	static const uint8_t dot[10][3] = { { 6, 32, 4 }, { 12, 31, 6 }, { 18, 30, 8 }, { 24, 33, 9 }, { 30, 39, 9 },
		{ 36, 43, 9 }, { 43, 43, 10 }, { 49, 41, 12 }, { 55, 39, 14 }, { 61, 34, 16 } };
	color_t wave = cu_mix(col, CU_BG, 1);
	for (int i = 0; i < w; i++) {
		int at = i * 8 * 64 / w, k = at / 64, f = at % 64;
		if (k > 7)
			k = 7, f = 64;
		int a = y + (top[k] * (64 - f) + top[k + 1] * f) * h / 4096;
		int z = y + (bot[k] * (64 - f) + bot[k + 1] * f) * h / 4096;
		gfx_fill(x + i, a, 1, z - a + 1, wave);
	}
	for (int i = 0; i < 10; i++) {
		int r = dot[i][2] * h / 64;
		if (r < 2)
			r = 2;
		cu_bubble(x + dot[i][0] * w / 64 - r, y + dot[i][1] * h / 64 - r, 2 * r + 1, 2 * r + 1, r, i < lit ? col : CU_BG);
	}
}

static int kr_level(int16_t dbm)
{
	return (cu_rssi_segments(dbm, true) * 10 + 4) / 8;
}

// The key bar: the left key a filled pill, the right key a card, a note between them
static __attribute__((noinline)) void kr_bar(const ui_state_t *s, const char *left, const char *mid, const char *right)
{
	int w = gfx_width(), y = KR_BAR_Y, cy = y + CU_BAR_H / 2, pw = 60;
	int lw = 0, rw = 0;
	if (left != NULL && left[0]) {
		cu_bubble(KR_X, y, pw, CU_BAR_H, CU_BAR_H / 2, CU_SEL);
		cu_text_px(19, KR_X + pw / 2, cy, left, CU_INK, CU_CENTER, pw - 8);
		lw = pw;
	}
	if (right != NULL && right[0]) {
		cu_bubble_outline(w - KR_X - pw, y, pw, CU_BAR_H, CU_BAR_H / 2, 1, CU_LINE, kr_card);
		cu_text_px(19, w - KR_X - pw / 2, cy, right, CU_TAN, CU_CENTER, pw - 8);
		rw = pw;
	}
	(void)s;
	if (mid != NULL && mid[0])
		cu_text(ui_layout.tiny, w / 2, cy, mid, CU_DIM, CU_CENTER, w - 2 * KR_X - (lw > rw ? lw : rw) * 2 - 8);
}

// Text over at most two lines, broken at the last space that fits; returns how many it took
static int kr_two_lines(int px, int x, int cy, int step, const char *s, color_t c, int max_w)
{
	char *a = hud_wa;
	str_copy(a, sizeof hud_wa, s);
	const cu_sface_t *fc = &cu_saira[cu_face(px)];
	if (cu_sw(fc, a) <= max_w) {
		cu_text_px(px, x, cy, a, c, CU_LEFT, max_w);
		return 1;
	}
	// the longest head that ends at a space and fits
	char *cut = NULL;
	for (char *p = a; (p = strchr(p, ' ')) != NULL; p++) {
		*p = 0;
		bool fits = cu_sw(fc, a) <= max_w;
		*p = ' ';
		if (!fits)
			break;
		cut = p;
	}
	if (cut == NULL) {
		cu_text_px(px, x, cy, s, c, CU_LEFT, max_w);
		return 1;
	}
	size_t n = (size_t)(cut - a);
	a[n] = 0;
	cu_text_px(px, x, cy, a, c, CU_LEFT, max_w);
	cu_text_px(px, x, cy + step, s + n + 1, c, CU_LEFT, max_w);
	return 2;
}

// Home, single watch: the channel's card, a call's or a transmission's, and under it the meter or the calls heard
static __attribute__((noinline)) void kr_home(const radio_view_t *v, const ui_state_t *s, const char *name,
	const char *l1, const char *l2, const char *call, const char *rest, const char *loc, const char *freq, bool rx)
{
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), x = KR_X, cw = w - 2 * KR_X, y = CU_BODY_Y, end = KR_BAR_Y - CU_GAP;
	int tx0 = x + 10, iw = cw - 20, cx = w / 2;
	bool tx = v->state == RS_TX, data = tx && (v->tx_auto || v->aprs_tx);
	bool called = !tx && rx && call[0];
	const char *zone = v->vfo ? "VFO" : v->zone_name;
	char *opt = hud_wb, *who = hud_wb;	// one at a time

	if (tx || called) {
		// a solid card, and the meter under it; with the transmit timer ring the card is open, for the ring to show
		int h = end - y - 62;
		bool open = tx && !data && s->tx_ring;
		color_t fill = tx ? CU_TXC : CU_RXC;
		color_t ink = open ? CU_TXC : CU_INK;
		if (open) {
			cu_bubble_outline(x, y, cw, h, 16, 1, CU_LINE, kr_card);
			cu_tx_ring(v, x, y, cw, h, 16);
		} else {
			cu_bubble(x, y, cw, h, 16, fill);
			cu_text(L->tiny, w - x - 10, y + 13, mode_word(v), ink, CU_RIGHT, iw / 3);
			cu_text(L->tiny, cx, y + 13, zone, ink, CU_CENTER, iw / 2);
		}
		if (tx) {
			cu_text(L->medium, cx, y + 40, data ? TR(STATE_SENDING, "SENDING") : cu_tx_word(v), ink, CU_CENTER, iw);
			cu_text_px(40, cx, y + 80, name, ink, CU_CENTER, iw);
			if (!data)
				cu_text(L->medium, cx, y + 118, l1, ink, CU_CENTER, iw);
			cu_text(L->small, cx, y + h - 20, freq, ink, CU_CENTER, iw);
		} else {
			cu_text_px(44, cx, y + 46, call, ink, CU_CENTER, iw);
			int flag = -1;
#if CONFIG_DMR
			sbuf_t b;
			sb_init(&b, who, sizeof hud_wb);
			if (v->ch.mode == RADIO_MODE_DMR) {
				flag = fl_of(v->dmr.call.src);
				sb_str(&b, "ID ");
				sb_u32(&b, v->dmr.call.src, 1);
			}
#else
			who[0] = 0;
#endif
			cu_text(L->medium, tx0, y + 84, rest, ink, CU_LEFT, iw);
			cu_text(L->small, tx0, y + 108, v->ch.mode == RADIO_MODE_DMR ? who : l1, ink, CU_LEFT, iw - 36);
			if (flag >= 0)
				hud_flag(flag, w - x - 38, y + 98, 28, 19);
			if (loc[0])
				kr_two_lines(31, tx0, y + 136, 26, loc, ink, iw);
		}
		kr_swoosh(x + 6, end - 56, cw - 12, 34, tx ? 6 : kr_level(meter_dbm(v->rssi_dbm, v)), fill);
		cu_text(L->small, x + 6, end - 10, tx || v->ch.mode != RADIO_MODE_DMR ? l2 : l1, CU_TAN, CU_LEFT, cw - 12);
		return;
	}

	// at rest: the channel's card
	int h = 158;
	cu_bubble_outline(x, y, cw, h, 16, 2, CU_SEL, kr_card);
	cu_text(L->tiny, cx, y + 13, zone, CU_TAN, CU_CENTER, iw / 2);
	cu_text(L->tiny, w - x - 10, y + 13, mode_word(v), CU_SEL, CU_RIGHT, iw / 4);
	if (CU_HOME_CH_NUMBER && !v->vfo && v->channel_number)
		cu_text(L->tiny, tx0, y + 13, cu_ch_number(v->channel_number, opt, sizeof hud_wb), CU_DIM, CU_LEFT, iw / 4);
	cu_text_px(40, cx, y + 48, name, CU_TAN, CU_CENTER, iw);
	cu_text(L->medium, cx, y + 82, l1, CU_SEL, CU_CENTER, iw);
	cu_text(L->small, cx, y + 106, l2, CU_DIM, CU_CENTER, iw);
	cu_text_px(31, tx0, y + 136, freq, CU_TAN, CU_LEFT, iw);
	// the level while receiving, else the calls heard
	int by = y + h + CU_GAP, bh = end - by;
	bool none = v->ch.mode == RADIO_MODE_DMR ? ui_recent_count() == 0 : true;
#if CONFIG_MDC1200
	if (mdc_channel(v) && v->mdc.last_ms != 0)
		none = false;
#endif
	if (v->state == RS_RX || none) {
		kr_swoosh(x + 6, by + 12, cw - 12, 40, v->state == RS_RX ? kr_level(meter_dbm(v->rssi_dbm, v)) : 0, CU_RXC);
		return;
	}
	cu_bubble_outline(x, by, cw, bh, 14, 1, CU_LINE, CU_BOX);
	cu_heard(v, s, by + 6, (bh - 12) / (L->small->h + 2));
}

#if CONFIG_DUAL_WATCH
// One side of dual watch: a card, the chosen side's ringed, its letter in a round badge by the frequency
static __attribute__((noinline)) void kr_dual_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph)
{
	const ui_dual_pane_t *p = &s->dual.pane[i];
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), x = KR_X, cw = w - 2 * KR_X, tx0 = x + 10, iw = cw - 20;
	bool sel = s->dual.sel == i, tx = sel && v->state == RS_TX, rx = !tx && p->rx;
	color_t ring = tx ? CU_TXC : CU_SEL, main = tx ? CU_TXC : rx ? CU_SEL : sel ? CU_TAN : CU_DIM;
	bool on = sel || rx;
	cu_bubble_outline(x, y, cw, ph, 16, on ? 2 : 1, on ? ring : CU_LINE, on ? kr_card : CU_BOX);

	char *buf = hud_wa, *up = hud_wb;
	sbuf_t b;
	const char *pm = tx ? "TX" : rx ? "RX" : ui_mode_name(p->mode);
	int mw = cu_text(L->tiny, x + cw - 10, y + 12, pm, on ? ring : CU_DIM, CU_RIGHT, iw / 3);
	cu_text(L->tiny, tx0, y + 12, p->vfo ? "VFO" : p->zone, CU_DIM, CU_LEFT, iw - mw - 8);
	dual_name(s, i, buf, sizeof hud_wa);
	cu_upper(up, sizeof hud_wb, buf);
	cu_text_px(31, tx0, y + 36, up, main, CU_LEFT, iw);
	sb_init(&b, buf, sizeof hud_wa);
	if (rx) {
		sb_str(&b, p->caller);
	} else {
		sb_str(&b, p->target);
		if (p->target[0] && p->detail[0])
			sb_str(&b, "  ");
		sb_str(&b, p->detail);
	}
	cu_upper(up, sizeof hud_wb, buf);
	cu_text(L->small, tx0, y + 63, up, on ? ring : CU_DIM, CU_LEFT, iw);
	int cy = y + ph - 18;
	cu_bubble(tx0, cy - 11, 23, 23, 11, on ? ring : CU_LINE);
	cu_text(L->small, tx0 + 11, cy, i ? "B" : "A", on ? CU_INK : CU_TAN, CU_CENTER, 20);
	sb_init(&b, buf, sizeof hud_wa);
	sb_freq(&b, tx ? radio_tx_frequency(v) : p->rx_hz);
	cu_text(L->medium, tx0 + 30, cy, buf, sel || rx ? CU_TAN : CU_DIM, CU_LEFT, iw - 30 - 74);
	if (tx || rx)
		kr_swoosh(x + cw - 78, cy - 10, 70, 20, tx ? 6 : kr_level(p->rssi_dbm), ring);
}
#endif

// The Incoming RX window as one solid card with the meter under it (the HUD's hp says who)
static __attribute__((noinline)) void kr_popup(const ui_state_t *s)
{
	const ui_layout_t *L = &ui_layout;
	int w = gfx_width(), x = KR_X, cw = w - 2 * KR_X, y = CU_BODY_Y, end = KR_BAR_Y - 2;
	int tx0 = x + 10, iw = cw - 20, cx = w / 2, h = end - y - 44;
	color_t fill = hp.buddy ? CU_AMBER : CU_RXC, ink = CU_INK;
	gfx_fill(0, y - 1, w, end - y + 2, CU_BG);
	cu_bubble(x, y, cw, h, 16, fill);
	// who or what this is, the side and HELD
	char *top = hud_wb, *idt = hud_wb, *up = hud_wb;	// drawn as each is built
	sbuf_t b;
	sb_init(&b, top, sizeof hud_wb);
	if (hp.buddy) {
		sb_str(&b, HUD_ES("BUDDY ON THE AIR", "AMIGO EN EL AIRE"));
	} else if (fl.new_src == hp.src) {
		sb_str(&b, HUD_ES("NEW COUNTRY! #", "PA\xCDS NUEVO! #"));
		sb_u32(&b, fl_count(), 1);
	} else {
		sb_str(&b, HUD_ES("INCOMING RX", "RX ENTRANTE"));
	}
	if (hp.pane <= 1)
		sb_str(&b, hp.pane ? "  B" : "  A");
	int held = hp.held ? cu_text(L->tiny, x + cw - 10, y + 13, HUD_ES("HELD", "FIJO"), ink, CU_RIGHT, 50) + 8 : 0;
	cu_text(L->tiny, tx0, y + 13, top, ink, CU_LEFT, iw - held);
	// the call sign, the name, the ID and the flag
	cu_text_px(44, cx, y + 44, hp.call, ink, CU_CENTER, iw);
	bool id_only = hp.call[0] >= '0' && hp.call[0] <= '9' && !hp.name[0];
	cu_text(L->medium, tx0, y + 77, id_only ? HUD_ES("NOT IN DATABASE", "SIN REGISTRO") : hp.name, ink, CU_LEFT, iw);
	sb_init(&b, idt, sizeof hud_wb);
	sb_str(&b, "ID ");
	sb_u32(&b, hp.src, 1);
	int fk = fl_of(hp.src);
	cu_text(L->small, tx0, y + 100, idt, ink, CU_LEFT, iw - 36);
	if (fk >= 0)
		hud_flag(fk, x + cw - 38, y + 90, 28, 19);
	bool room = s->banner.kind == UI_BANNER_NONE;	// a call notice covers the card's lower half
	if (room) {
		// where: the state or country, then the town
		const char *st = fl_state(hp.src);
		const char *land = st != NULL ? st : fk >= 0 && fk < (int)FL_FLAGS ? fl_name(fk) : HUD_ES("LOCATION", "UBICACI\xD3N");
		cu_text(L->tiny, tx0, y + 121, land, ink, CU_LEFT, iw);
		kr_two_lines(31, tx0, y + 143, 26, hp.loc[0] ? hp.loc : HUD_ES("NOT KNOWN", "DESCONOCIDA"), ink, iw);
	}
	// the talkgroup at the card's foot
	hud_upper(up, sizeof hud_wb, hp.tg);
	cu_text(L->small, tx0, y + h - 13, up, ink, CU_LEFT, iw);
	kr_swoosh(x + 6, end - 40, cw - 12, 36, hp.live ? kr_level(hp.dbm) : 0, fill);
	hud_keys(s, hp.held ? HUD_ES("FREE", "SOLTAR") : HUD_ES("HOLD", "FIJAR"), HUD_ES("CLOSE", "CERRAR"));
}

#endif	// CONFIG_UI_KRAKEN
