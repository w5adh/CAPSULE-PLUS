// Capsule+: what still came out in the plain look, redrawn in the HUD's (or Bubble's) pieces: text and search lists,
// message pop-ups, long text pages, volume, emergency and hotspot. Included at the end of hud_ui.inc

// These drawers' text buffers: written before every use, so they can sit in the radio's spare UI memory where it has
// some (the DM-32's main RAM has a few dozen bytes to spare)
#ifdef UI_RECENT_SECTION
#define HUD_SCRATCH	__attribute__((section(UI_RECENT_SECTION)))
#else
#define HUD_SCRATCH
#endif

// a line of wrapped text: the Bubble face is taller than the HUD's
static int hud_lh(void)
{
	return hud_small() ? (BUB_ON() ? 13 : 9) : (BUB_ON() ? 22 : 17);
}

// s in capitals wrapped to max_w: lines [first, first + rows) are drawn, the first centred on cy. Returns the lines
static int hud_wrap(int px, int x, int cy, int lh, const char *s, color_t c, int max_w, int first, int rows)
{
	static HUD_SCRATCH char line[64], up[64];
	const hud_face_t *fc = &hud_faces[hud_face(px)];
	int n = 0;
	while (s != NULL && *s) {
		size_t len = 0, brk = 0;
		while (s[len] && s[len] != '\n' && len + 1 < sizeof line) {
			line[len] = s[len];
			line[len + 1] = 0;
			hud_upper(up, sizeof up, line);
			if (hud_sw(fc, up) > max_w)
				break;
			if (s[len] == ' ')
				brk = len;
			len++;
		}
		size_t cut = len, next = len;
		if (s[len] == '\n')
			next = len + 1;
		else if (s[len] && brk)
			cut = brk, next = brk + 1;
		else if (!len)
			cut = next = 1;
		memcpy(line, s, cut);
		line[cut] = 0;
		if (n >= first && n < first + rows) {
			hud_upper(up, sizeof up, line);
			hud_text(px, x, cy + (n - first) * lh, up, c, HL, max_w);
		}
		n++;
		s += next;
		while (*s == ' ')
			s++;
	}
	return n;
}

// A list with a search line or a text over it: Find, DMR dial, a message, a yes / no question
static __attribute__((noinline)) void hud_list_text(const radio_view_t *v, const ui_state_t *s, const ui_list_t *l)
{
	bool sm = hud_small();
	int w = gfx_width(), bot = HUD_BAR_Y - 2, lh = hud_lh(), rowh = sm ? (BUB_ON() ? 14 : 12) : 26;
	static HUD_SCRATCH char tt[48], label[48], val[32];
	static HUD_SCRATCH ui_item_t it;
	hud_clear();
	hud_strip(v, s);
	const char *title = l->header != NULL ? l->header : l->name != NULL ? l->name : l->prefix;
	hud_upper(tt, sizeof tt, title != NULL ? title : "");
	for (char *p = tt; *p; p++)
		if (*p == '_')
			*p = '-';	// the typing cursor: the font has no underline
	bool text = l->body != NULL && l->body[0];
	int n = text ? hud_wrap(sm ? 9 : 14, 0, 0, lh, l->body, 0, w - 2 * HUD_PAD - 8, 0, 0) : 0;
	int keep = l->count > 3 ? 3 : l->count;	// rows that stay in sight under the text
	// A warning is read whole: one that doesn't fit over a single row is set in the HUD's small face (Bubble's is
	// taller), and takes the key bar's room if it still doesn't
	bool tight = text && sm && n * lh + rowh + 3 > bot - HUD_BODY_Y - 2, held = false, keys = true;
#if CONFIG_UI_BUBBLE
	if (tight && BUB_ON()) {
		bub_hold = held = true;
		lh = 9;
		n = hud_wrap(9, 0, 0, lh, l->body, 0, w - 2 * HUD_PAD - 8, 0, 0);
	}
#endif
	if (tight && n * lh + rowh + 3 > bot - HUD_BODY_Y - 2) {
		keys = s->toast != NULL;
		if (!keys)
			bot = gfx_height() - HUD_PAD;
	}
	// a text to read comes before the title band, then before all but one of the rows (they scroll)
	bool titled = tt[0] && (!text || n * lh + keep * rowh <= bot - HUD_BODY_Y - (sm ? 17 : 30));
	int top = titled ? hud_title(HUD_BODY_Y, tt, NULL, 0) : HUD_BODY_Y + 2;
	while (text && keep > 1 && n * lh + keep * rowh + 3 > bot - top)
		keep--;
	if (text) {
		int room = (bot - top - keep * rowh - 3) / lh;
		hud_wrap(sm ? 9 : 14, HUD_PAD + 4, top + lh / 2 + 1, lh, l->body, hc.white, w - 2 * HUD_PAD - 8, 0, room);
#if CONFIG_UI_BUBBLE
		if (held)
			bub_hold = false;
#endif
		top += (n < room ? n : room) * lh + 3;
		gfx_fill(HUD_PAD + 4, top - 2, w - 2 * HUD_PAD - 8, 1, hc.line);
	}
	int rows = (bot - top) / rowh;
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
		hud_wrap(sm ? 9 : 14, HUD_PAD + 4, top + lh, lh, l->empty, hc.dim, w - 2 * HUD_PAD - 8, 0, 3);
	for (int r = 0; r < rows && first + r < l->count; r++) {
		uint16_t i = (uint16_t)(first + r);
		memset(&it, 0, sizeof it);
		l->item(i, &it);
		int y = top + r * rowh, cy = y + rowh / 2 - 1;
		bool focus = i == l->focus && !(it.flags & UI_ITEM_INFO);
		if (focus)
			gfx_fill(HUD_PAD, y, w - 2 * HUD_PAD, rowh - 1, hc.amber);
		hud_upper(label, sizeof label, it.label);
		hud_upper(val, sizeof val, it.value);
		color_t fg = focus ? hc.ink : (it.flags & UI_ITEM_DIM) ? hc.line : (it.flags & UI_ITEM_WARN) ? hc.amber : hc.white;
		// the value takes what the label leaves, a quarter of the width at least
		int vmax = w - 2 * HUD_PAD - 12 - hud_sw(&hud_faces[hud_face(sm ? 9 : 14)], label);
		if (text && focus && !val[0] && rows < l->count) {	// choices out of sight: say which of how many
			sbuf_t b;
			sb_init(&b, val, sizeof val);
			sb_u32(&b, (uint32_t)i + 1u, 1);
			sb_chr(&b, '/');
			sb_u32(&b, l->count, 1);
		}
		int vw = val[0] ? hud_text(sm ? 9 : 11, w - HUD_PAD - 3, cy, val, focus ? hc.ink : hc.dim, HR,
					   vmax > w / 4 ? vmax : w / 4) + 4 : 0;
		hud_text(sm ? 9 : 14, HUD_PAD + 4, cy, label, fg, HL, w - 2 * HUD_PAD - 8 - vw);
	}
	if (keys)
		hud_keys(s, "OK", "BACK");
	ui_draw_banner(s);
}

// A long text, scrolled: a whole message, About. Returns the last first line
static __attribute__((noinline)) int hud_page(const radio_view_t *v, const ui_state_t *s, const char *title,
					      const char *text, uint16_t *first)
{
	bool sm = hud_small();
	int w = gfx_width(), lh = hud_lh();
	static HUD_SCRATCH char tt[40];
	hud_clear();
	hud_strip(v, s);
	hud_upper(tt, sizeof tt, title != NULL ? title : "");
	int top = hud_title(HUD_BODY_Y, tt, NULL, 0), rows = (HUD_BAR_Y - 2 - top) / lh;
	int tw = w - 2 * HUD_PAD - 10;
	int total = hud_wrap(sm ? 9 : 14, 0, 0, lh, text, hc.white, tw, 0, 0);	// counted, nothing drawn
	int max_first = total > rows ? total - rows : 0;
	if (*first > max_first)
		*first = (uint16_t)max_first;
	hud_wrap(sm ? 9 : 14, HUD_PAD + 4, top + lh / 2 + 1, lh, text, hc.white, tw, *first, rows);
	if (*first > 0)
		gfx_fill(w - HUD_PAD - 3, top, 3, 3, hc.amber);
	if (*first < max_first)
		gfx_fill(w - HUD_PAD - 3, HUD_BAR_Y - 6, 3, 3, hc.amber);
	hud_keys(s, max_first ? "UP/DN" : "", "BACK");
	ui_draw_banner(s);
	return max_first;
}

// A message, call or zone pop-up over whatever is showing
static __attribute__((noinline)) void hud_banner(const ui_state_t *s)
{
	const ui_banner_t *bn = &s->banner;
	bool sm = hud_small();
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD, lh = hud_lh() + (sm || BUB_ON() ? 0 : 1), tw = bw - 10, px = sm ? 9 : 14;
	int nt = hud_wrap(px, 0, 0, lh, bn->title, 0, tw, 0, 0), nx = hud_wrap(px, 0, 0, lh, bn->text, 0, tw, 0, 0);
	nt = nt > 2 ? 2 : nt;
	nx = nx > 3 ? 3 : nx;
	int most = (HUD_BAR_Y - 1 - HUD_BODY_Y - 8) / lh - 1 - nt;	// never up over the strip
	if (nx > most)
		nx = most > 0 ? most : 0;
	int h = (nt + nx + 1) * lh + 8, y = HUD_BAR_Y - 1 - h;
	color_t edge = bn->warn ? hc.amber : hc.prim;
	gfx_fill(0, y - 1, w, h + 2, hc.bg);
	hu_panel(x0, y, bw, h, sm ? 5 : 10, HU_TL | HU_BR, hc.panel, edge, 2);
	int cy = y + 4 + lh / 2;
	hud_wrap(px, x0 + 5, cy, lh, bn->title, edge, tw, 0, nt);
	hud_wrap(px, x0 + 5, cy + nt * lh, lh, bn->text, hc.white, tw, 0, nx);
	const char *act = (bn->kind == UI_BANNER_MESSAGE || bn->kind == UI_BANNER_ZONE_OFFER) ? "# OPEN" :
		(bn->kind == UI_BANNER_CALL_ALERT || bn->kind == UI_BANNER_PRIVATE) ? "# ACTIONS" : "BACK HIDE";
	cy += (nt + nx) * lh;
	hud_text(px, x0 + 5, cy, act, hc.dim, HL, tw - 30);
	if (!bn->hold) {
		static HUD_SCRATCH char sec[8];
		sbuf_t b;
		sb_init(&b, sec, sizeof sec);
		uint32_t left = (int32_t)(bn->until_ms - s->now_ms) > 0 ? bn->until_ms - s->now_ms : 0;
		sb_u32(&b, (left + 999u) / 1000u, 1);
		sb_chr(&b, 'S');
		hud_text(px, x0 + bw - 6, cy, sec, hc.dim, HR, 30);
	}
}

static void hud_segments(int x, int y, int w, int h, int level)
{
	int pitch = w / RADIO_VOLUME_MAX;
	for (int i = 0; i < RADIO_VOLUME_MAX; i++)
		gfx_fill(x + i * pitch, y, pitch - 1, h, i < level ? hc.prim : hc.line);
}

// The knob's volume bar over the key bar (or the top bar, on screens that fill the bottom)
static __attribute__((noinline)) void hud_volbar(const ui_state_t *s, bool top)
{
	bool sm = hud_small();
	int w = gfx_width(), y = top ? HUD_PAD : HUD_BAR_Y, h = top ? HUD_STRIP_H : HUD_BAR_H, cy = y + h / 2 - 1;
	static HUD_SCRATCH char num[4];
	sbuf_t b;
	sb_init(&b, num, sizeof num);
	sb_u32(&b, (uint32_t)s->volbar, 1);
	gfx_fill(0, y, w, h, hc.bg);
	hu_panel(HUD_PAD, y, w - 2 * HUD_PAD, h, sm ? 4 : 8, HU_TL | HU_BR, hc.panel, hc.prim, 1);
	int lw = hud_text(sm ? 9 : 14, HUD_PAD + 5, cy, "VOL", hc.white, HL, 40) + HUD_PAD + 10;
	hud_text(sm ? 9 : 14, w - HUD_PAD - 5, cy, num, hc.white, HR, 24);
	hud_segments(lw, cy - (sm ? 3 : 5), w - lw - (sm ? 20 : 34), sm ? 7 : 11, s->volbar);
}

static __attribute__((noinline)) void hud_volume(const radio_view_t *v, const ui_state_t *s)
{
	bool sm = hud_small();
	int w = gfx_width();
	static HUD_SCRATCH char num[8];
	sbuf_t b;
	sb_init(&b, num, sizeof num);
	if (s->volume)
		sb_u32(&b, s->volume, 1);
	else
		sb_str(&b, "MUTED");
	hud_clear();
	hud_strip(v, s);
	int top = hud_title(HUD_BODY_Y, "VOLUME", NULL, 0), h = HUD_BAR_Y - 2 - top;
	hud_text(sm ? 18 : 30, w / 2, top + h * 35 / 100, num, hc.prim, HC, w - 20);
	hud_segments(sm ? 10 : 24, top + h * 65 / 100, w - (sm ? 16 : 44), sm ? 14 : 30, s->volume);
	hud_keys(s, "OK", "BACK");
	ui_draw_banner(s);
}

// A screen of one large word and up to three lines: emergency, hotspot
static __attribute__((noinline)) void hud_notice(const radio_view_t *v, const ui_state_t *s, const char *word,
	color_t c, const char *l1, const char *l2, const char *l3, const char *left, const char *right)
{
	bool sm = hud_small();
	int w = gfx_width(), x0 = HUD_PAD, bw = w - 2 * HUD_PAD, y = HUD_BODY_Y, h = HUD_BAR_Y - 2 - y;
	static HUD_SCRATCH char up[48];
	hud_clear();
	hud_strip(v, s);
	hu_panel(x0, y, bw, h, sm ? 7 : 12, HU_TL | HU_BR, hc.panel, c, 2);
	hud_upper(up, sizeof up, word);
	hud_text(sm ? 18 : 30, w / 2, y + h * 20 / 100, up, c, HC, bw - 10);
	const char *ln[3] = { l1, l2, l3 };
	for (int i = 0; i < 3; i++) {
		hud_upper(up, sizeof up, ln[i] != NULL ? ln[i] : "");
		hud_text(i == 0 ? (sm ? 11 : 18) : (sm ? 9 : 14), w / 2, y + h * (46 + 19 * i) / 100, up,
			 i == 0 ? hc.white : hc.dim, HC, bw - 10);
	}
	hud_keys(s, left, right);
}

// ---- the pages that draw themselves (signal graph, trim, APRS scope, typing): the same strip, title band and keys
static __attribute__((noinline)) int hud_top(const radio_view_t *v, const ui_state_t *s, const char *prefix, const char *name)
{
	static HUD_SCRATCH char t[40], r[24];
	const char *title = prefix != NULL ? prefix : name != NULL ? name : "";
	const char *right = prefix != NULL ? name : NULL;
	hud_upper(t, sizeof t, title);
	r[0] = 0;
	if (right != NULL) {
		// the typing mode: the font has capitals only, so "abc" can't stand for small letters
		const char *mode = strstr(right, "abc") != NULL ? "SMALL" : strstr(right, "ABC") != NULL ? "CAPS" : NULL;
		hud_upper(r, sizeof r, mode != NULL ? mode : right);
	}
	hud_strip(v, s);
	return hud_title(HUD_BODY_Y, t, r[0] ? r : NULL, hc.amber);
}

static __attribute__((noinline)) void hud_hint(const char *text)
{
	static HUD_SCRATCH char alt[64], named[64], up[64];
	bool more = true;
	int w = gfx_width(), px = hud_small() ? 9 : 11;
	for (int level = 0; more; level++) {
		gfx_text_alt(text, level, alt, sizeof alt, &more);
		hud_upper(up, sizeof up, key_names(alt, named, sizeof named, false));
		// this font is wide: single spaces, and the arrow keys' short name
		char *o = up;
		for (const char *p = up; *p; ) {
			if (strncmp(p, "UP/DOWN", 7) == 0 || strncmp(p, "UP DOWN", 7) == 0) {
				memcpy(o, "UP/DN", 5);
				o += 5, p += 7;
			} else if (p[0] == ' ' && p[1] == ' ') {
				p++;
			} else {
				*o++ = *p++;
			}
		}
		*o = 0;
		if (hud_sw(&hud_faces[hud_face(px)], up) <= w - 4)
			break;
	}
	gfx_fill(0, HUD_BAR_Y, w, gfx_height() - HUD_BAR_Y, hc.bg);
	hud_text(px, w / 2, HUD_BAR_Y + HUD_BAR_H / 2 - 1, up, hc.dim, HC, w - 4);
}

static int hud_label_px(const font_t *f)
{
	return f->h >= 32 ? hs(24) : f->h >= 20 ? hs(14) : hs(11);
}

static bool hud_labels(void)
{
#if CONFIG_UI_BUBBLE
	if (BUB_ON())
		return false;
#endif
	return hud_active();
}

int ui_label_w(const font_t *f, const char *s)
{
	static HUD_SCRATCH char up[48];
	if (!hud_labels())
		return gfx_text_width(f, s);
	hud_upper(up, sizeof up, s);
	return hud_sw(&hud_faces[hud_face(hud_label_px(f))], up);
}

// gfx_text in the HUD font (same place: x, and y the top of a line of f)
void ui_label(const font_t *f, int x, int y, const char *s, color_t c)
{
	static HUD_SCRATCH char up[48];
	if (!hud_labels()) {
		gfx_text(f, x, y, s, c);
		return;
	}
	hud_upper(up, sizeof up, s);
	hud_text(hud_label_px(f), x, y + f->h / 2, up, c, HL, gfx_width() - x);
}
