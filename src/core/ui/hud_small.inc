// SPDX-License-Identifier: MIT
// Copyright (c) 2026 W5ADH
// Capsule+ on the small screens (the MD-380 and MD-UV380's 160 x 128): the HUD of hud_ui.inc cut down to one or two
// panels and a 13 px key bar, its smallest text the 9 px Michroma face. The behaviour (Home's keys, the Incoming RX
// window, the Command Center, the scope) is hud_ui.inc's; these draw it. The strip, the key bars, the title band and
// the tags are hud_ui.inc's own, which size themselves (hud_small, hs). Included at the end of hud_ui.inc.

// A row of eight level segments, lit to lvl of 8
static void hsm_segs(int x, int y, int lvl, color_t on)
{
	for (int i = 0; i < 8; i++)
		gfx_fill(x + i * 4, y, 3, 5, i < lvl ? on : hc.line);
}

#if CONFIG_UI_KRAKEN_SMALL
// kraken_ui.inc
static __attribute__((noinline)) void kr_s_single(const radio_view_t *v, const ui_state_t *s, const char *call,
	const char *name, const char *loc, const char *l1, bool live, char *up, size_t upn, char *fl, size_t fln);
#if CONFIG_DUAL_WATCH
static __attribute__((noinline)) void kr_s_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph,
	const char *call, const char *who, char *buf, size_t bufn);
#endif
static __attribute__((noinline)) void kr_s_popup(const ui_state_t *s);
#endif

static int hsm_lvl(int dbm)
{
	return hu_level(dbm) * 8 / 20;
}

#if CONFIG_DUAL_WATCH
// One dual watch side: its tag and name, the talkgroup (or the caller, large, while it receives) and a line below it
static __attribute__((noinline)) void hsm_pane(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph)
{
	const ui_dual_pane_t *p = &s->dual.pane[i];
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	bool sel = s->dual.sel == i, tx = sel && v->state == RS_TX, rx = !tx && p->rx;
	color_t edge = tx ? hc.tx : rx ? hc.rx : sel ? hc.amber : hc.line;
	bool kraken = false;
#if CONFIG_UI_KRAKEN_SMALL
	kraken = kr_on();
#endif
	if (!kraken)
		hu_panel(x0, y, bw, ph, 6, i ? (HU_TR | HU_BL) : (HU_TL | HU_BR), hc.panel, edge, sel ? 2 : 1);
	static char buf[64], up[64], call[24], name[32], loc[40], plain[HUD_ALT_MAX];
	sbuf_t b;
	int ix = x0 + 4, iw = bw - 8, cy = y + 8;
	if (!kraken) {
		const char *ab = i ? "B" : "A";
		if (tx || rx || sel)
			hu_tag(ix, cy - 5, 13, 11, ab, edge, 0, tx ? hc.white : hc.ink);
		else
			hu_tag(ix, cy - 5, 13, 11, ab, 0, hc.dim, hc.dim);
		dual_name(s, i, buf, sizeof buf);
		hud_upper(up, sizeof up, buf);
		int stw = hud_text(9, ix + iw, cy, tx ? "TX" : rx ? "RX" : HUD_ES("STBY", "ESP"), tx ? hc.tx : rx ? hc.rx : hc.dim, HR, 40);
		hud_text(9, ix + 17, cy, up, sel ? hc.white : hc.dim, HL, iw - 17 - stw - 4);
	}
	int mw = 34, tw = iw - mw - 3;
#if CONFIG_UI_KRAKEN_SMALL
	if (kraken && !rx) {
		kr_s_pane(v, s, i, y, ph, "", "", buf, sizeof buf);
		return;
	}
#endif
	if (rx) {
		bool more;
		gfx_text_alt(p->caller, 0, plain, sizeof plain, &more);
		hud_split_caller(plain, 0, call, sizeof call, name, sizeof name, loc, sizeof loc);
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
#if CONFIG_UI_KRAKEN_SMALL
		if (kraken) {
			kr_s_pane(v, s, i, y, ph, call, loc[0] ? loc : name, buf, sizeof buf);
			return;
		}
#endif
		hud_text(14, ix, y + 22, call, hc.rx, HL, tw);
		if (loc[0]) {
			hu_chev(ix, y + ph - 9, 4, hc.amber);
			hud_text(9, ix + 7, y + ph - 9, loc, hc.white, HL, iw - 7);
		} else {
			hud_text(9, ix, y + ph - 9, name, hc.white, HL, iw);
		}
	} else if (tx) {
		hud_upper(up, sizeof up, sending_data(v) ? TR(STATE_SENDING, "SENDING") : TR(STATE_TALKING, "TALKING"));
		hud_text(14, ix, y + 22, up, hc.tx, HL, tw);
		hud_upper(up, sizeof up, p->target);
		hud_text(9, ix, y + ph - 9, up, hc.white, HL, iw);
	} else {
		hud_upper(up, sizeof up, p->target[0] ? p->target : p->detail);
		hud_text(14, ix, y + 22, up, sel ? hc.white : hc.dim, HL, tw);
		uint32_t hz = p->rx_hz;
		sb_init(&b, buf, sizeof buf);
		sb_freq(&b, hz);
		int fw = hud_text(9, ix + iw, y + ph - 9, buf, sel ? hc.prim : hc.dim, HR, iw / 2);
		hud_upper(up, sizeof up, p->target[0] ? p->detail : p->zone);
		hud_text(9, ix, y + ph - 9, up, hc.dim, HL, iw - fw - 4);
	}
	hsm_segs(ix + iw - mw + 2, y + 20, rx ? hsm_lvl(p->rssi_dbm) : tx ? 8 : 0, tx ? hc.tx : hc.rx);
}

static __attribute__((noinline)) void hsm_dual(const radio_view_t *v, const ui_state_t *s)
{
	int top = HUD_BODY_Y, bot = HUD_BAR_Y - 1;
	int ph = (bot - top) / 2;
	hud_clear();
	hud_strip(v, s);
	hsm_pane(v, s, 0, top, ph - 1);
	hsm_pane(v, s, 1, top + ph, ph - 1);
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), "A/B");
}
#endif

// Single watch: the channel and its talkgroup (or the caller, with the place) in one panel, the frequency at its foot,
// and the last call heard (or the call's time) below
static __attribute__((noinline)) void hsm_single(const radio_view_t *v, const ui_state_t *s)
{
	int w = gfx_width();
	static char buf[64], up[64], opt[20], fl[24], l1[48], big[48], sub[48];
	static char call[24], name[32], loc[40];
	sbuf_t b;
	bool tx = v->state == RS_TX, data = tx && sending_data(v);
	bool analog = v->ch.mode == RADIO_MODE_FM, live = false;
	call[0] = name[0] = loc[0] = l1[0] = 0;
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR) {
		live = v->state == RS_RX && v->dmr.active && (v->dmr.state == RDMR_RX || v->dmr.state == RDMR_RX_OTHER) &&
		       v->dmr.call.src;
		sb_init(&b, l1, sizeof l1);
		if (live)
			sb_target(&b, v->dmr.call.dst, !v->dmr.call.group, v->dmr.call.dst_name);
		else
			sb_target(&b, v->dmr.target_id, v->dmr.target_private, v->dmr.target_name);
		if (live) {
			hud_split_caller(hud_caller_text(v->dmr.call.src, v->dmr.call.src_name), v->dmr.call.src, call,
					 sizeof call, name, sizeof name, loc, sizeof loc);
			hud_alias_fill(v->dmr.call.src, call, sizeof call, name, sizeof name, loc, sizeof loc);
		}
	}
#endif
	if (hud_air_mode(v->ch.mode)) {
		char l2[16];
		live = hud_air_lines(v, l1, sizeof l1, l2, sizeof l2, call, sizeof call, name, sizeof name);
	}
	if (analog) {
		sb_init(&b, l1, sizeof l1);
		if (v->ch.tx_tone.type != TONE_NONE) {
			sb_str(&b, "T");
			sb_tone(&b, &v->ch.tx_tone);
			sb_chr(&b, ' ');
		}
		if (v->ch.rx_tone.type != TONE_NONE) {
			sb_str(&b, "R");
			sb_tone(&b, &v->ch.rx_tone);
		}
	}
	bool rxing = v->state == RS_RX || (v->monitor && analog);
	hud_clear();
	hud_strip(v, s);
#if CONFIG_UI_KRAKEN_SMALL
	if (kr_on()) {
		kr_s_single(v, s, call, name, loc, l1, live, up, sizeof up, fl, sizeof fl);
		hud_keys(s, HUD_ES("MENU", "MEN\xDA"), hud_wx_key(v) ? "WIRES-X" : "");
		return;
	}
#endif

	int x0 = HUD_PAD, ww = w - 2 * HUD_PAD, y0 = HUD_BODY_Y, wh = 72;
	color_t edge = tx ? hc.tx : rxing ? hc.rx : hc.amber;
	hu_panel(x0, y0, ww, wh, 7, HU_TL | HU_BR, hc.panel, edge, 2);
	int ix = x0 + 4, iw = ww - 8, cy = y0 + 8, nx = ix;
	if (!v->vfo && v->channel_number && s->home_ch_number) {	// Settings > Display > Channel number on Home
		sb_init(&b, opt, sizeof opt);
		sb_str(&b, "CH");
		sb_u32(&b, v->channel_number, 1);
		int tw = hud_sw(&hud_faces[0], opt) + 8;
		hu_tag(ix, cy - 5, tw, 11, opt, hc.prim, 0, hc.ink);
		nx += tw + 4;
	}
	if (s->entry)
		home_entry_text(s, buf, sizeof buf);
	else if (v->vfo)
		str_copy(buf, sizeof buf, "VFO");
	else
		str_copy(buf, sizeof buf, v->ch.name);
	hud_upper(up, sizeof up, buf);
	int stw = hud_text(9, ix + iw, cy, tx ? "TX" : rxing ? "RX" : s->scanning ? HUD_ES("SCAN", "SCAN") : HUD_ES("STBY", "ESP"),
			   tx ? hc.tx : rxing ? hc.rx : hc.dim, HR, 40);
	hud_text(9, nx, cy, up, hc.white, HL, ix + iw - stw - 4 - nx);
	if (tx) {
		hud_upper(up, sizeof up, data ? TR(STATE_SENDING, "SENDING") : TR(STATE_TALKING, "TALKING"));
		hud_text(18, ix, y0 + 25, up, hc.tx, HL, iw);
		hud_upper(up, sizeof up, l1);
		hud_text(9, ix, y0 + 42, up, hc.white, HL, iw);
	} else if (hud_unknown(v)) {
		hud_text(18, ix, y0 + 24, HUD_ES("UNKNOWN", "ESTACI\xD3N"), hc.rx, HL, iw);
		hud_text(14, ix, y0 + 39, HUD_ES("CALLER", "DESCONOCIDA"), hc.rx, HL, iw);
		hud_text(9, ix, y0 + 50, HUD_ES("NO ID RECEIVED", "SIN ID RECIBIDO"), hc.dim, HL, iw);
	} else if (live) {
		hud_text(18, ix, y0 + 24, call, hc.rx, HL, iw);
		bool id_only = call[0] >= '0' && call[0] <= '9' && !name[0];
		hud_text(9, ix, y0 + 39, id_only ? HUD_ES("NOT IN DATABASE", "SIN REGISTRO") : name, id_only ? hc.dim : hc.white, HL, iw);
		int fk = -1, px = 7;
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR)
			fk = fl_of(v->dmr.call.src);
#endif
		if (fk >= 0) {	// the flag on the location row, else the amber marker
			hud_flag(fk, ix, y0 + 46, 14, 9);
			px = 17;
		} else if (loc[0]) {
			hu_chev(ix, y0 + 50, 4, hc.amber);
		}
		if (hud_air_mode(v->ch.mode)) {	// no location on these: who they called
			hud_upper(up, sizeof up, l1);
			hud_text(9, ix, y0 + 50, up, hc.white, HL, iw);
		} else if (loc[0])
			hud_text(9, ix + px, y0 + 50, loc, hc.white, HL, iw - px);
		else if (fk >= 0 && fk < (int)FL_FLAGS)
			hud_text(9, ix + px, y0 + 50, fl_name(fk), hc.amber, HL, iw - px);
	} else {
		hud_upper(big, sizeof big, l1);
		sub[0] = 0;
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR && v->dmr.target_id) {
			sb_init(&b, big, sizeof big);
			sb_str(&b, v->dmr.target_private ? "PC " : "TG ");
			sb_u32(&b, v->dmr.target_id, 1);
			hud_upper(sub, sizeof sub, ui_name_is_id(v->dmr.target_name, v->dmr.target_id, v->dmr.target_private) ?
				  "" : v->dmr.target_name);
		}
#endif
		if (!big[0])
			hud_upper(big, sizeof big, v->zone_name);
		hud_text(18, ix, y0 + 25, big, rxing ? hc.rx : hc.white, HL, iw);
		hud_text(9, ix, y0 + 41, sub[0] ? sub : v->vfo ? "" : v->zone_name, hc.prim, HL, iw);
	}
	gfx_fill(ix, y0 + wh - 15, iw, 1, hc.line);
	int fy = y0 + wh - 8;
	uint32_t hz = tx && v->ch.tx_hz ? v->ch.tx_hz : v->ch.rx_hz;
	sb_init(&b, fl, sizeof fl);
	sb_freq(&b, hz);
	int pw = 0;
	if (!data && v->ch.tx_hz) {
		const char *pn = ui_power_name(v->power, v->ch.tx_hz);
		if (pn != NULL && pn[0])
			pw = hud_text(9, ix + iw, fy, pn, tx ? hc.tx : hc.amber, HR, 40) + 6;
	}
	hud_text(11, ix, fy, fl, tx ? hc.tx : hc.prim, HL, iw - pw);

	// below: the call's time and level while busy, else the last call heard
	int by = y0 + wh + 2, bh = HUD_BAR_Y - 2 - by;
	hu_panel(x0, by, ww, bh, 5, HU_TR | HU_BL, hc.panel, hc.dim, 1);
	int bx = x0 + 4, bw = ww - 8, bcy = by + bh / 2;
	if (tx || live) {
		uint32_t secs = tx ? v->tx_elapsed_ms / 1000u : 0;
#if CONFIG_DMR
		if (!tx && v->ch.mode == RADIO_MODE_DMR)
			secs = v->dmr.call_ms / 1000u;
#endif
		sb_init(&b, opt, sizeof opt);
		sb_mmss(&b, secs);
		int tw = hud_text(11, bx, bcy, opt, tx ? hc.tx : hc.rx, HL, 50) + 6;
		hud_upper(up, sizeof up, l1);
		hud_text(9, bx + tw, bcy, up, hc.white, HL, bw - tw - 38);
		hsm_segs(bx + bw - 31, bcy - 2, tx ? 8 : hsm_lvl(v->rssi_dbm), tx ? hc.tx : hc.rx);
	} else {
		bool any = false;
#if CONFIG_DMR
		if (ui_recent_count() > 0) {
			const ui_recent_t *r = ui_recent_get(0);
			if (r != NULL) {
				static char who[24];
				sb_init(&b, who, sizeof who);
				sb_str(&b, HUD_ES("LAST ", "\xDALT "));
				char *p0 = b.p;
				for (const char *c = r->name; *c && *c != ' '; c++)
					sb_chr(&b, *c >= 'a' && *c <= 'z' ? (char)(*c - 32) : *c);
				if (b.p == p0)
					sb_u32(&b, r->src, 1);
				hud_text(9, bx, bcy, who, hc.white, HL, bw - 38);
				any = true;
			}
		}
#endif
		if (!any)
			hud_text(9, bx, bcy, rxing ? HUD_ES("RECEIVING", "RECIBIENDO") : s->scanning ? HUD_ES("SCANNING", "BUSCANDO") : HUD_ES("LISTENING", "ESCUCHA"), rxing ? hc.rx : hc.prim,
				 HL, bw - 38);
		hsm_segs(bx + bw - 31, bcy - 2, rxing ? hsm_lvl(v->rssi_dbm) : 0, hc.rx);
	}
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), hud_wx_key(v) ? "WIRES-X" : "");
}

// The Incoming RX window over the body: the call sign, name and ID with a small meter, the place, the talkgroup
static __attribute__((noinline)) void hsm_popup(const ui_state_t *s)
{
	if (hp.src == HUD_SRC_UNKNOWN) {
		hud_popup_unknown(s);
		return;
	}
#if CONFIG_UI_KRAKEN_SMALL
	if (kr_on()) {
		kr_s_popup(s);
		return;
	}
#endif
	int w = gfx_width();
	int x0 = HUD_PAD, bw = w - 2 * HUD_PAD, y0 = HUD_BODY_Y, h = HUD_BAR_Y - 2 - y0;
	gfx_fill(0, y0 - 1, w, h + 2, hc.bg);
	color_t edge = hp.buddy ? hc.amber : hc.rx;
	hu_panel(x0, y0, bw, h, 7, HU_TL | HU_BR, hc.panel, edge, 2);
	int ix = x0 + 4, iw = bw - 8, cy = y0 + 7;
	int tags = 0;
	if (hp.pane <= 1) {
		hu_tag(ix + iw - 13, cy - 5, 13, 10, hp.pane ? "B" : "A", hc.rx, 0, hc.ink);
		tags = 16;
	}
	if (hp.held) {
		hu_tag(ix + iw - tags - 30, cy - 5, 30, 10, HUD_ES("HELD", "FIJO"), hc.amber, 0, hc.ink);
		tags += 33;
	}
	hu_chev(ix, cy, 5, edge);
	if (!hp.buddy && fl.new_src == hp.src) {
		static char nc[24];
		sbuf_t nb;
		sb_init(&nb, nc, sizeof nc);
		sb_str(&nb, HUD_ES("NEW FLAG #", "PA\xCDS NUEVO #"));
		sb_u32(&nb, fl_count(), 1);
		hud_text(9, ix + 9, cy, nc, hc.amber, HL, iw - 9 - tags);
	} else {
		hud_text(9, ix + 9, cy, hp.buddy ? HUD_ES("BUDDY ON THE AIR", "AMIGO EN EL AIRE") : HUD_ES("INCOMING RX", "RX ENTRANTE"), edge, HL, iw - 9 - tags);
	}
	hud_text(18, ix, y0 + 22, hp.call, hc.rx, HL, iw - 34);
	int mr = 15, mcx = ix + iw - mr - 1, mcy = y0 + 33;
	hu_signal(mcx, mcy, mr, 3, false, hp.live, hp.dbm, "", false);
	bool id_only = hp.call[0] >= '0' && hp.call[0] <= '9' && !hp.name[0];
	hud_text(9, ix, y0 + 37, id_only ? HUD_ES("NOT IN DATABASE", "SIN REGISTRO") : hp.name, id_only ? hc.dim : hc.white, HL, iw - 2 * mr - 6);
	static char idt[20], up[48];
	sbuf_t b;
	sb_init(&b, idt, sizeof idt);
	sb_str(&b, "ID ");
	sb_u32(&b, hp.src, 1);
	hud_text(9, ix, y0 + 47, idt, hc.dim, HL, iw - 2 * mr - 6);
	gfx_fill(ix, y0 + 54, iw, 1, hc.line);
	hu_chev(ix, y0 + 60, 4, hc.amber);
	int fk = fl_of(hp.src);	// the flag says the country: a US caller's state beside it
	const char *st = fl_state(hp.src);
	hud_text(9, ix + 7, y0 + 60, st != NULL ? st : fk >= 0 && fk < (int)FL_FLAGS ? fl_name(fk) : HUD_ES("LOCATION", "UBICACI\xD3N"),
		 hc.amber, HL, iw - (fk >= 0 ? 27 : 7));
	if (fk >= 0)
		hud_flag(fk, ix + iw - 17, y0 + 56, 16, 11);
	if (hp.loc[0])
		hud_text2(11, ix, y0 + 71, 11, hp.loc, hc.white, iw);
	else
		hud_text(9, ix, y0 + 71, HUD_ES("NOT KNOWN", "DESCONOCIDA"), hc.line, HL, iw);
	hud_upper(up, sizeof up, hp.tg);
	hud_text(9, ix + iw, y0 + h - 6, up, hc.white, HR, iw);
	hud_keys(s, hp.held ? HUD_ES("FREE", "SOLTAR") : HUD_ES("HOLD", "FIJAR"), HUD_ES("CLOSE", "CERRAR"));
}

// The Command Center: A and B, the position and the next pass, the four shortcuts
static __attribute__((noinline)) void hsm_cmd(const radio_view_t *v, const ui_state_t *s)
{
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD, half = bw / 2;
	hud_clear();
	hud_strip(v, s);
	int y = hud_title(HUD_BODY_Y, HUD_ES("COMMAND CENTER", "CENTRO DE MANDO"), NULL, 0);
	static char buf[48], up[48], g1[24], g2[24], s1[24], s2[24];
	for (int i = 0; i < 2; i++) {
		int x = x0 + (i ? half + 1 : 0), cw = i ? bw - half - 1 : half - 1;
		bool on = true, sel = true;
#if CONFIG_DUAL_WATCH
		on = s->dual.on || i == 0;
		sel = s->dual.on ? s->dual.sel == i : i == 0;
		if (s->dual.on)
			dual_name(s, i, buf, sizeof buf);
		else
#endif
			str_copy(buf, sizeof buf, i ? "" : v->vfo ? "VFO" : v->ch.name);
		hu_panel(x, y, cw, 24, 4, i ? HU_TR | HU_BL : HU_TL | HU_BR, hc.panel, on && sel ? hc.amber : hc.line, on && sel ? 2 : 1);
		hu_tag(x + 3, y + 3, 11, 9, i ? "B" : "A", on && sel ? hc.amber : 0, hc.dim, on && sel ? hc.ink : hc.dim);
		hud_text(9, x + 17, y + 7, on ? (sel ? HUD_ES("ACTIVE", "ACTIVO") : HUD_ES("STBY", "ESP")) : HUD_ES("OFF", "NO"), on && sel ? hc.amber : hc.dim, HL, cw - 20);
		hud_upper(up, sizeof up, on ? buf : HUD_ES("PRESS SK2", "PULSA SK2"));
		hud_text(9, x + 3, y + 18, up, on ? (sel ? hc.white : hc.dim) : hc.line, HL, cw - 6);
	}
	y += 26;
	int gk = hud_cmd_gps(g1, sizeof g1, g2, sizeof g2);
	int sk = hud_cmd_sat(s1, sizeof s1, s2, sizeof s2);
	const char *lab[2] = { "GPS", HUD_ES("PASS", "PASO") }, *val[2] = { g1, s1 };
	color_t vc[2] = { gk == 2 ? hc.white : gk == 1 ? hc.amber : hc.dim, sk == 2 ? hc.rx : sk == 1 ? hc.white : hc.line };
	for (int i = 0; i < 2; i++) {
		int x = x0 + (i ? half + 1 : 0), cw = i ? bw - half - 1 : half - 1;
		hu_panel(x, y, cw, 24, 4, i ? HU_TR | HU_BL : HU_TL | HU_BR, hc.panel, hc.dim, 1);
		hud_text(9, x + 3, y + 6, lab[i], hc.prim, HL, cw - 6);
		hud_text(11, x + 3, y + 17, val[i], vc[i], HL, cw - 6);
	}
	y += 26;
	static const char *const keys[4] = { "RADIO", HUD_ES("SCAN", "SCAN"), "SAT", HUD_ES("SCOPE", "ESPECTRO") };
	int kh = (HUD_BAR_Y - 2 - y) / 2, kw = half - 1;
	for (int k = 0; k < 4; k++) {
		int x = x0 + (k & 1 ? half + 1 : 0), yy = y + (k >> 1) * kh;
		bool live = k != 2 || CONFIG_SATELLITE_TLE;
		hu_panel(x, yy, k & 1 ? bw - half - 1 : kw, kh - 1, 3, HU_TL | HU_BR, hc.panel, live ? hc.prim : hc.line, 1);
		char d[2] = { (char)('1' + k), 0 };
		color_t key = BUB_ON() ? hc.amber : hc.prim;	// as the large Command Center: its ink reads on this
		hu_fill(x + 2, yy + 2, 10, kh - 5, 2, HU_TR | HU_BL, live ? key : hc.line);
		hud_text(9, x + 7, yy + kh / 2, d, hc.ink, HC, 10);
		hud_text(9, x + 16, yy + kh / 2, live ? keys[k] : "--", live ? hc.white : hc.line, HL, kw - 18);
	}
	hud_keys(s, HUD_ES("MENU", "MEN\xDA"), HUD_ES("BACK", "ATR\xC1S"));
}

// Home on the small screen: the Command Center, dual watch or single watch, with the Incoming RX window over it
static __attribute__((noinline)) bool hsm_home(const radio_view_t *v, const ui_state_t *s)
{
	bool pop = hp.shown && hud_pop_context(s);
	if (hp.cmd)
		hsm_cmd(v, s);
#if CONFIG_DUAL_WATCH
	else if (s->dual.on)
		hsm_dual(v, s);
#endif
	else
		hsm_single(v, s);
	if (pop)
		hsm_popup(s);
	ui_draw_banner(s);
	return true;
}

// A menu: a title band and rows of 21 px, the focus filled amber
static __attribute__((noinline)) bool hsm_list(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l)
{
	int w = gfx_width();
	int top = HUD_BODY_Y, bot = HUD_BAR_Y - 1;
	hud_clear();
	hud_strip(v, s);
	const char *title = l->name != NULL ? l->name : l->prefix;
	if ((title == NULL || !title[0]) && ui_frame()->scr == SCR_HUB)
		title = HUD_ES("MAIN MENU", "MEN\xDA PRINCIPAL");
	static char tt[40], label[48], val[48], nb[6];
	if (title != NULL && title[0]) {
		hud_upper(tt, sizeof tt, title);
		top = hud_title(HUD_BODY_Y, tt, NULL, 0);
	}
	if (l->body != NULL && l->body[0]) {	// a list's short note, as hud_list
		hud_upper(tt, sizeof tt, l->body);
		hud_text(9, 4, top + 5, tt, hc.amber, HL, w - 8);
		top += 11;
	}
	int rowh = 21, rows = (bot - top) / rowh;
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
		hud_text(9, w / 2, top + 12, l->empty, hc.dim, HC, w - 8);
	for (int r = 0; r < rows && first + r < l->count; r++) {
		uint16_t i = (uint16_t)(first + r);
		static ui_item_t it;	// not on the stack: the UI task's is tight (stack_check)
		it.label[0] = it.value[0] = 0;
		it.num = 0;
		it.flags = 0;
		l->item(i, &it);
		int y = top + r * rowh;
		bool focus = i == l->focus && !(it.flags & UI_ITEM_INFO);
		bool edit = focus && (it.flags & UI_ITEM_EDIT);
		color_t fg = focus ? hc.ink : (it.flags & UI_ITEM_DIM) ? hc.line : (it.flags & UI_ITEM_WARN) ? hc.amber : hc.white;
		hu_panel(HUD_PAD, y, w - 2 * HUD_PAD, rowh - 2, 5, HU_TL | HU_BR, focus ? hc.amber : hc.panel,
			 focus ? hc.white : hc.dim, 1);
		sbuf_t b;
		sb_init(&b, nb, sizeof nb);
		if (it.num)
			sb_chr(&b, it.num);
		else
			sb_u32(&b, i + 1u, 2);
		int cy = y + (rowh - 2) / 2;
		int nw = hud_text(9, HUD_PAD + 4, cy, nb, focus ? hc.ink : hc.prim, HL, 28) + 5;
		hud_upper(label, sizeof label, it.label);
		hud_upper(val, sizeof val, it.value);
		int vw = 0;
		if (val[0]) {
			static char shown[52];
			sb_init(&b, shown, sizeof shown);
			if (edit)
				sb_chr(&b, '<');
			sb_str(&b, val);
			if (edit)
				sb_chr(&b, '>');
			vw = hud_text(9, w - HUD_PAD - 4, cy, shown, focus ? hc.ink : hc.prim, HR, (w - 2 * HUD_PAD) / 2) + 5;
		}
		hud_text(11, HUD_PAD + 4 + nw, cy, label, fg, HL, w - 2 * HUD_PAD - 8 - nw - vw);
	}
	hud_keys(s, "OK", HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

// Quick: the nine tiles, three by three
static __attribute__((noinline)) bool hsm_quick(const radio_view_t *v, const ui_state_t *s)
{
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	int y = HUD_BODY_Y, bot = HUD_BAR_Y - 1;
	hud_clear();
	hud_strip(v, s);
	int cw = (bw + 2) / 3, ch = (bot - y) / 3;
	for (int i = 0; i < UI_QUICK_TILES; i++) {
		static HUD_SCRATCH char label[64], value[24], up[64], shown[32];
		bool ok = ui_quick_tile(i, v, s, label, sizeof label, value, sizeof value);
		bool focus = i == s->quick_focus, edit = focus && s->quick_edit;
		int x = x0 + (i % 3) * cw, yy = y + (i / 3) * ch, ww = i % 3 == 2 ? bw - 2 * cw : cw - 2;
		hu_panel(x, yy, ww, ch - 2, 4, HU_TR | HU_BL, focus ? hc.amber : hc.panel, focus ? hc.white : ok ? hc.dim : hc.line,
			 1);
		const char *nm = label[0] >= '0' && label[0] <= '9' ? label + 1 : label;
		hud_upper(up, sizeof up, nm);
		hud_text(9, x + 3, yy + 6, up, focus ? hc.ink : hc.dim, HL, ww - 6);
		sbuf_t b;
		sb_init(&b, shown, sizeof shown);
		if (edit)
			sb_chr(&b, '<');
		sb_str(&b, value);
		if (edit)
			sb_chr(&b, '>');
		hud_upper(up, sizeof up, shown);
		hud_text(11, x + ww / 2, yy + ch - 12, up, focus ? hc.ink : ok ? hc.white : hc.line, HC, ww - 4);
	}
	hud_keys(s, "OK", HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
	return true;
}

// The start-up and programming screen: the Capsule mark in its ring at the left, the wordmark and build at the right
static __attribute__((noinline)) bool hsm_splash(const char *board_name, const char *line1, const char *line2)
{
	int w = gfx_width(), h = gfx_height();
	hud_clear();
	int cx = 33, cy = h / 2 - 6;
	for (int y = -24; y <= 24; y++) {
		int hw = 0;
		while ((hw + 1) * (hw + 1) + y * y <= 24 * 24)
			hw++;
		gfx_fill(cx - hw, cy + y, 2 * hw + 1, 1, hc.deep);
	}
	hu_ring(cx, cy, 30, 4, 20, 14, hc.amber, false);
	hud_circle(cx, cy, 24, hc.prim);
	hud_capsule_icon_small(cx, cy);
	int tx = 68, tw = w - tx - 3;
	hud_text(14, tx, 22, "CAPSULE+", hc.white, HL, tw);
	static char pill[24];
	const char *ver = CAPSULE_PLUS_VERSION;
	if (strcmp(ver, "dev") == 0)
		str_copy(pill, sizeof pill, HUD_ES("TEST BUILD", "PRUEBA"));
	else {	// just the version: "BUILD V1.3.4" is wider than the room beside the mark, and was cut to "V1.."
		sbuf_t b;
		sb_init(&b, pill, sizeof pill);
		sb_str(&b, "V");
		sb_str(&b, ver);
	}
	int pw = hud_sw(&hud_faces[0], pill) + 6;
	if (pw > tw)
		pw = tw;
	hu_fill(tx, 32, pw, 12, 2, HU_TR | HU_BL, hc.amber);
	hud_text(9, tx + pw / 2, 38, pill, hc.ink, HC, pw - 2);
	static char up[48];
	if (line1 != NULL && line1[0]) {
		hud_upper(up, sizeof up, line1);
		hud_text(11, tx, 58, up, hc.white, HL, tw);
	}
	if (line2 != NULL && line2[0]) {
		hud_upper(up, sizeof up, line2);
		hud_text(9, tx, 71, up, hc.dim, HL, tw);
	}
	for (int k = 0; k < 12; k++)
		gfx_fill(4 + k * 13, h - 18, 11, 4, k < 9 ? hc.prim : hc.line);
	if (board_name != NULL) {
		hud_upper(up, sizeof up, board_name);
		hud_text(9, w / 2, h - 8, up, hc.dim, HC, w - 8);
	}
	return true;
}

// The band scope: the span in the title band, the trace over a grid with the peak marked, a short waterfall, the
// edge and centre frequencies, and the peak's frequency and level below
static __attribute__((noinline)) void hsm_scope(const radio_view_t *v, const ui_state_t *s, const radio_scope_view_t *sc)
{
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD;
	static char t1[24], t2[24];
	sbuf_t b;
	hud_clear();
	hud_strip(v, s);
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
	int y = hud_title(HUD_BODY_Y, HUD_ES("SCOPE", "ESPECTRO"), t1, hc.prim);
	if (sc->on && sc->sweep != hsc.sweep) {
		hsc.sweep = sc->sweep;
		memmove(hsc.fall[1], hsc.fall[0], sizeof hsc.fall - sizeof hsc.fall[0]);
		memcpy(hsc.fall[0], sc->dbm, sizeof hsc.fall[0]);
		if (hsc.rows < HUD_SCOPE_FALL)
			hsc.rows++;
	}
	int ph = 62;
	hu_panel(x0, y, bw, ph, 4, HU_TL | HU_BR, hc.panel, hc.dim, 1);
	int gx = x0 + 3, gw = bw - 7, gy = y + 3, gh = 30;
	gfx_fill(gx, gy, gw, gh, hc.deep);
	for (int i = 0; i <= 2; i++)
		gfx_fill(gx, gy + i * (gh - 1) / 2, gw, 1, hc.band);
	for (int i = 0; i <= 4; i++)
		gfx_fill(gx + i * (gw - 1) / 4, gy, 1, gh, hc.band);
	int n = sc->n ? sc->n : RADIO_SCOPE_BINS;
	int prev = -1;
	for (int x = 0; x < gw; x++) {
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
		gfx_fill(gx + x, top, 1, bot - top + 1, hc.rx);
		prev = ty;
	}
	int pk = hud_scope_peak(sc);
	if (pk >= 0 && sc->on) {
		int mx = gx + pk * (gw - 1) / (n - 1);
		gfx_fill(mx, gy, 1, gh, hc.amber);
		for (int k = 0; k < 3; k++)
			gfx_fill(mx - 2 + k, gy + k, 5 - 2 * k, 1, hc.amber);
	}
	int fy = gy + gh + 2, fh = HUD_SCOPE_FALL;
	gfx_fill(gx, fy, gw, fh, hc.band);
	int cw = (gw + n - 1) / n;
	for (int r = 0; r < hsc.rows; r++)
		for (int i = 0; i < n; i++) {
			color_t c = hud_fall_col(hsc.fall[r][i]);
			if (c)
				gfx_fill(gx + i * gw / n, fy + r, c == hc.wall ? 1 : cw, 1, c);
		}
	int ly = fy + fh + 6;
	uint32_t lo = sc->lo_hz, step = sc->step_hz;
	hud_mhz(t2, sizeof t2, lo, false);
	hud_text(9, gx, ly, t2, hc.dim, HL, gw / 3);
	hud_mhz(t2, sizeof t2, lo + step * (uint32_t)(n / 2), false);
	hud_text(9, gx + gw / 2, ly, t2, hc.dim, HC, gw / 3);
	hud_mhz(t2, sizeof t2, lo + step * (uint32_t)(n - 1), false);
	hud_text(9, gx + gw, ly, t2, hc.dim, HR, gw / 3);
	y += ph + 1;
	int bh = HUD_BAR_Y - 1 - y, cy = y + bh / 2 - 1;
	hu_panel(x0, y, bw, bh, 4, HU_TR | HU_BL, hc.panel, hc.prim, 1);
	int ix = x0 + 4, iw = bw - 8;
	if (!sc->on) {
		hud_text(11, ix, cy, HUD_ES("PAUSED", "EN PAUSA"), hc.amber, HL, iw / 2);
		hud_text(9, ix + iw, cy, HUD_ES("OK: SWEEP", "OK: BARRER"), hc.dim, HR, iw / 2);
	} else if (pk >= 0) {
		int kw = hud_text(9, ix, cy, "PK", hc.amber, HL, 20) + 4;
		hud_mhz(t2, sizeof t2, lo + (uint32_t)pk * step, false);
		hud_text(11, ix + kw, cy, t2, hc.amber, HL, iw - kw - 34);
		int8_t d = sc->dbm[pk];
		hsm_segs(ix + iw - 31, cy - 2, hu_level(d) * 8 / 20, hc.prim);
	} else {
		hud_text(11, ix, cy, HUD_ES("SWEEPING", "BARRIENDO"), hc.dim, HL, iw);
	}
	hud_keys(s, sc->on ? HUD_ES("TUNE", "SINTON") : HUD_ES("SWEEP", "BARRER"), HUD_ES("BACK", "ATR\xC1S"));
	ui_draw_banner(s);
}
