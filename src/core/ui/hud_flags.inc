// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Capsule+ (W5ADH)
//
// Country flags on DMR calls. A DMR ID begins with the mobile country code of the country that issued it, so the
// Incoming RX window and the Logbook can show that country's flag, and for a US ID the state (31 + the state's FIPS
// number). It is where the ID was registered, not where the caller is. Every country heard is remembered, and the
// first call from a new one says so. Flags are drawn with rectangles: no images in flash.

enum { FC_W, FC_K, FC_R, FC_B, FC_Y, FC_G, FC_S, FC_N };
static const uint8_t fl_rgb[FC_N][3] = {
	{ 255, 255, 255 }, { 0, 0, 0 }, { 216, 32, 48 }, { 20, 60, 180 }, { 255, 200, 0 }, { 0, 140, 70 }, { 100, 180, 232 },
};

enum {
	FK_H3, FK_V3,		// three bands: a, b, c
	FK_H2,			// two: a over b
	FK_CROSS,		// a Nordic cross: field a, cross b, inner cross c
	FK_US, FK_CA, FK_GB, FK_AU, FK_JA, FK_CH, FK_CZ, FK_GR, FK_TH, FK_BR, FK_CN, FK_KR, FK_ZA, FK_PT, FK_PH, FK_NZ,
};

// name, what to draw, its colours. The order is the bit order of the countries heard: add at the end only
static const struct {
	const char *name;
	uint8_t kind, a, b, c;
} fl_def[] = {
	{ HUD_ES("USA", "EE.UU."), FK_US, FC_R, FC_W, FC_B },
	{ HUD_ES("CANADA", "CANAD\xC1"), FK_CA, FC_R, FC_W, FC_W },
	{ HUD_ES("MEXICO", "M\xC9XICO"), FK_V3, FC_G, FC_W, FC_R },
	{ HUD_ES("BRAZIL", "BRASIL"), FK_BR, FC_G, FC_Y, FC_B },
	{ "ARGENTINA", FK_H3, FC_S, FC_W, FC_S },
	{ HUD_ES("UNITED KINGDOM", "REINO UNIDO"), FK_GB, FC_B, FC_W, FC_R },
	{ HUD_ES("IRELAND", "IRLANDA"), FK_V3, FC_G, FC_W, FC_Y },
	{ HUD_ES("GERMANY", "ALEMANIA"), FK_H3, FC_K, FC_R, FC_Y },
	{ "AUSTRIA", FK_H3, FC_R, FC_W, FC_R },
	{ HUD_ES("SWITZERLAND", "SUIZA"), FK_CH, FC_R, FC_W, FC_W },
	{ HUD_ES("ITALY", "ITALIA"), FK_V3, FC_G, FC_W, FC_R },
	{ HUD_ES("FRANCE", "FRANCIA"), FK_V3, FC_B, FC_W, FC_R },
	{ HUD_ES("SPAIN", "ESPA\xD1" "A"), FK_H3, FC_R, FC_Y, FC_R },
	{ "PORTUGAL", FK_PT, FC_G, FC_R, FC_Y },
	{ HUD_ES("NETHERLANDS", "PA\xCDSES BAJOS"), FK_H3, FC_R, FC_W, FC_B },
	{ HUD_ES("BELGIUM", "B\xC9LGICA"), FK_V3, FC_K, FC_Y, FC_R },
	{ HUD_ES("DENMARK", "DINAMARCA"), FK_CROSS, FC_R, FC_W, FC_W },
	{ HUD_ES("SWEDEN", "SUECIA"), FK_CROSS, FC_B, FC_Y, FC_Y },
	{ HUD_ES("NORWAY", "NORUEGA"), FK_CROSS, FC_R, FC_W, FC_B },
	{ HUD_ES("FINLAND", "FINLANDIA"), FK_CROSS, FC_W, FC_B, FC_B },
	{ HUD_ES("POLAND", "POLONIA"), FK_H2, FC_W, FC_R, FC_R },
	{ HUD_ES("CZECHIA", "CHEQUIA"), FK_CZ, FC_W, FC_R, FC_B },
	{ HUD_ES("GREECE", "GRECIA"), FK_GR, FC_B, FC_W, FC_W },
	{ HUD_ES("RUSSIA", "RUSIA"), FK_H3, FC_W, FC_B, FC_R },
	{ HUD_ES("UKRAINE", "UCRANIA"), FK_H2, FC_B, FC_Y, FC_Y },
	{ HUD_ES("JAPAN", "JAP\xD3N"), FK_JA, FC_W, FC_R, FC_R },
	{ HUD_ES("SOUTH KOREA", "COREA DEL SUR"), FK_KR, FC_W, FC_R, FC_B },
	{ "CHINA", FK_CN, FC_R, FC_Y, FC_Y },
	{ HUD_ES("THAILAND", "TAILANDIA"), FK_TH, FC_R, FC_W, FC_B },
	{ "INDONESIA", FK_H2, FC_R, FC_W, FC_W },
	{ HUD_ES("PHILIPPINES", "FILIPINAS"), FK_PH, FC_B, FC_R, FC_W },
	{ "INDIA", FK_H3, FC_Y, FC_W, FC_G },
	{ "AUSTRALIA", FK_AU, FC_B, FC_W, FC_R },
	{ HUD_ES("NEW ZEALAND", "NUEVA ZELANDA"), FK_NZ, FC_B, FC_W, FC_R },
	{ HUD_ES("SOUTH AFRICA", "SUD\xC1" "FRICA"), FK_ZA, FC_G, FC_R, FC_B },
};
#define FL_FLAGS	(sizeof fl_def / sizeof fl_def[0])

// mobile country code, the fl_def index
static const uint16_t fl_mcc[][2] = {
	{ 302, 1 }, { 334, 2 }, { 724, 3 }, { 722, 4 }, { 234, 5 }, { 235, 5 }, { 272, 6 }, { 262, 7 }, { 263, 7 },
	{ 232, 8 }, { 228, 9 }, { 222, 10 }, { 208, 11 }, { 214, 12 }, { 268, 13 }, { 204, 14 }, { 206, 15 },
	{ 238, 16 }, { 240, 17 }, { 242, 18 }, { 244, 19 }, { 260, 20 }, { 230, 21 }, { 202, 22 }, { 250, 23 },
	{ 255, 24 }, { 440, 25 }, { 441, 25 }, { 450, 26 }, { 460, 27 }, { 520, 28 }, { 510, 29 }, { 515, 30 },
	{ 404, 31 }, { 405, 31 }, { 505, 32 }, { 530, 33 }, { 655, 34 },
};

// Countries without a flag here: two letters in its place (heard and counted the same; add at the end only)
static const struct { uint16_t mcc; char cc[3]; } fl_more[] = {
	{ 213, "AD" }, { 216, "HU" }, { 218, "BA" }, { 219, "HR" }, { 220, "RS" }, { 226, "RO" }, { 231, "SK" },
	{ 246, "LT" }, { 247, "LV" }, { 248, "EE" }, { 257, "BY" }, { 259, "MD" }, { 266, "GI" }, { 270, "LU" },
	{ 274, "IS" }, { 276, "AL" }, { 278, "MT" }, { 280, "CY" }, { 282, "GE" }, { 283, "AM" }, { 284, "BG" },
	{ 286, "TR" }, { 290, "GL" }, { 293, "SI" }, { 294, "MK" }, { 297, "ME" }, { 330, "PR" }, { 338, "JM" },
	{ 342, "BB" }, { 368, "CU" }, { 370, "DO" }, { 374, "TT" }, { 400, "AZ" }, { 401, "KZ" }, { 410, "PK" },
	{ 413, "LK" }, { 415, "LB" }, { 416, "JO" }, { 419, "KW" }, { 420, "SA" }, { 424, "AE" }, { 425, "IL" },
	{ 426, "BH" }, { 427, "QA" }, { 434, "UZ" }, { 437, "KG" }, { 452, "VN" }, { 454, "HK" }, { 455, "MO" },
	{ 466, "TW" }, { 470, "BD" }, { 502, "MY" }, { 525, "SG" }, { 602, "EG" }, { 603, "DZ" }, { 604, "MA" },
	{ 605, "TN" }, { 639, "KE" }, { 704, "GT" }, { 706, "SV" }, { 708, "HN" }, { 710, "NI" }, { 712, "CR" },
	{ 714, "PA" }, { 716, "PE" }, { 730, "CL" }, { 732, "CO" }, { 734, "VE" }, { 736, "BO" }, { 740, "EC" },
	{ 744, "PY" }, { 748, "UY" },
};
#define FL_COUNTRIES	(FL_FLAGS + sizeof fl_more / sizeof fl_more[0])
_Static_assert(FL_COUNTRIES <= CODEPLUG_COUNTRIES_BYTES * 8u, "the countries heard record");

// The country of a caller's DMR ID, -1 none known
static int fl_of(uint32_t id)
{
	if (id < 1000000u || id > 9999999u)
		return -1;	// not a user's ID
	unsigned m = id / 10000u;
	if (m >= 310u && m <= 316u)
		return 0;	// the United States
	for (unsigned i = 0; i < sizeof fl_mcc / sizeof fl_mcc[0]; i++)
		if (fl_mcc[i][0] == m)
			return fl_mcc[i][1];
	for (unsigned i = 0; i < sizeof fl_more / sizeof fl_more[0]; i++)
		if (fl_more[i].mcc == m)
			return (int)(FL_FLAGS + i);
	return -1;
}

static const char *fl_name(int k)
{
	return k < (int)FL_FLAGS ? fl_def[k].name : HUD_ES("COUNTRY", "PA\xCDS");
}

// A US ID's state, NULL none
static const char *fl_state(uint32_t id)
{
	static const char *const state[] = {	// by FIPS number, from 1
		"ALABAMA", "ALASKA", NULL, "ARIZONA", "ARKANSAS", "CALIFORNIA", NULL, "COLORADO", "CONNECTICUT", "DELAWARE",
		"WASHINGTON DC", "FLORIDA", "GEORGIA", NULL, "HAWAII", "IDAHO", "ILLINOIS", "INDIANA", "IOWA", "KANSAS",
		"KENTUCKY", "LOUISIANA", "MAINE", "MARYLAND", "MASSACHUSETTS", "MICHIGAN", "MINNESOTA", "MISSISSIPPI",
		"MISSOURI", "MONTANA", "NEBRASKA", "NEVADA", "NEW HAMPSHIRE", "NEW JERSEY", HUD_ES("NEW MEXICO", "NUEVO M\xC9XICO"), HUD_ES("NEW YORK", "NUEVA YORK"),
		HUD_ES("NORTH CAROLINA", "CAROLINA DEL NORTE"), HUD_ES("NORTH DAKOTA", "DAKOTA DEL NORTE"), "OHIO", "OKLAHOMA", "OREGON", HUD_ES("PENNSYLVANIA", "PENSILVANIA"), NULL, "RHODE ISLAND",
		HUD_ES("SOUTH CAROLINA", "CAROLINA DEL SUR"), HUD_ES("SOUTH DAKOTA", "DAKOTA DEL SUR"), "TENNESSEE", "TEXAS", "UTAH", "VERMONT", "VIRGINIA", NULL, "WASHINGTON",
		"WEST VIRGINIA", "WISCONSIN", "WYOMING",
	};
	uint32_t n = id / 1000u;
	return fl_of(id) == 0 && n > 3100u && n - 3100u <= sizeof state / sizeof state[0] ? state[n - 3101u] : NULL;
}

// The colours one flag draws with, a bit each
static unsigned fl_colors(int k)
{
	if (k < 0 || k >= (int)FL_FLAGS)
		return 0;
	return 1u << fl_def[k].a | 1u << fl_def[k].b | 1u << fl_def[k].c;
}

static color_t fl_c(unsigned i)
{
	return i == FC_K ? RGB565(0, 0, 0) : RGB565(fl_rgb[i][0], fl_rgb[i][1], fl_rgb[i][2]);
}

static void fl_disc(int cx, int cy, int r, color_t c)
{
	for (int dy = -r; dy <= r; dy++) {
		int dx = 0;
		while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r)
			dx++;
		gfx_fill(cx - dx, cy + dy, 2 * dx + 1, 1, c);
	}
}

// Country k (fl_of) in a w x h box: its flag, or its two letters
static __attribute__((noinline)) void hud_flag(int k, int x, int y, int w, int h)
{
	gfx_fill(x - 1, y - 1, w + 2, h + 2, hc.dim);
	if (k >= (int)FL_FLAGS) {
		gfx_fill(x, y, w, h, hc.panel);
		hud_text(h >= 24 ? 14 : 9, x + w / 2, y + h / 2, fl_more[k - (int)FL_FLAGS].cc, hc.white, HC, w - 2);
		return;
	}
	unsigned kind = fl_def[k].kind;
	color_t a = fl_c(fl_def[k].a), b = fl_c(fl_def[k].b), c = fl_c(fl_def[k].c);
	int mx = x + w / 2, my = y + h / 2;
	switch (kind) {
	case FK_H3:
	case FK_H2: {
		int n = kind == FK_H3 ? 3 : 2;
		gfx_fill(x, y, w, h / n, a);
		gfx_fill(x, y + h / n, w, h - h / n, b);
		if (n == 3)
			gfx_fill(x, y + 2 * h / 3, w, h - 2 * h / 3, c);
		break;
	}
	case FK_V3:
		gfx_fill(x, y, w / 3, h, a);
		gfx_fill(x + w / 3, y, w - 2 * (w / 3), h, b);
		gfx_fill(x + w - w / 3, y, w / 3, h, c);
		break;
	case FK_CROSS: {
		int t = h / 4, vx = x + w * 5 / 16;
		gfx_fill(x, y, w, h, a);
		gfx_fill(x, my - t / 2, w, t, b);
		gfx_fill(vx, y, t, h, b);
		if (c != b) {
			gfx_fill(x, my - t / 4, w, t / 2 ? t / 2 : 1, c);
			gfx_fill(vx + t / 4, y, t / 2 ? t / 2 : 1, h, c);
		}
		break;
	}
	case FK_US:
		for (int i = 0; i < 7; i++)
			gfx_fill(x, y + i * h / 7, w, (i + 1) * h / 7 - i * h / 7, i & 1 ? b : a);
		gfx_fill(x, y, w * 9 / 20, h * 4 / 7, c);
		for (int r = 2; r < h * 4 / 7 - 1; r += 4)
			for (int q = 2 + ((r / 4) & 1) * 2; q < w * 9 / 20 - 1; q += 4)
				gfx_pixel(x + q, y + r, b);
		break;
	case FK_CA: {
		static const uint8_t leaf[] = { 0, 1, 1, 4, 3, 6, 7, 5, 3, 1, 0, 0 };	// half-widths
		gfx_fill(x, y, w, h, b);
		gfx_fill(x, y, w / 4, h, a);
		gfx_fill(x + w - w / 4, y, w / 4, h, a);
		for (int i = 0, n = h * 3 / 4; i < n; i++) {
			int r = leaf[i * 12 / n] * h / 24;
			gfx_fill(mx - r, y + h / 8 + i, 2 * r + 1, 1, a);
		}
		break;
	}
	case FK_GB:
		gfx_fill(x, y, w, h, a);
		for (int i = 0; i < w; i++) {
			int d = i * (h - 1) / (w - 1);
			for (int t = -h / 12; t <= h / 12; t++) {
				color_t col = t == 0 || t == -1 ? c : b;
				if (d + t >= 0 && d + t < h)
					gfx_pixel(x + i, y + d + t, col);
				if (h - 1 - d + t >= 0 && h - 1 - d + t < h)
					gfx_pixel(x + i, y + h - 1 - d + t, col);
			}
		}
		gfx_fill(x, my - h / 6, w, h / 3, b);
		gfx_fill(mx - h / 6, y, h / 3, h, b);
		gfx_fill(x, my - h / 10, w, h / 5, c);
		gfx_fill(mx - h / 10, y, h / 5, h, c);
		break;
	case FK_AU:		// the union in the corner, and stars
	case FK_NZ:
		gfx_fill(x, y, w, h, a);
		gfx_fill(x, y + h / 4 - 1, w / 2, 3, b);
		gfx_fill(x + w / 4 - 1, y, 3, h / 2, b);
		gfx_fill(x, y + h / 4, w / 2, 1, c);
		gfx_fill(x + w / 4, y, 1, h / 2, c);
		{
			static const uint8_t star[][2] = { { 12, 25 }, { 37, 4 }, { 33, 13 }, { 44, 12 }, { 37, 25 } };	// of 48 x 32
			for (int i = kind == FK_NZ; i < 5; i++)	// New Zealand's four are red, and no star under the union
				gfx_fill(x + star[i][0] * w / 48, y + star[i][1] * h / 32, i ? 2 : 3, i ? 2 : 3,
					 kind == FK_NZ ? c : b);
		}
		break;
	case FK_JA:
		gfx_fill(x, y, w, h, a);
		fl_disc(mx, my, h * 3 / 10, b);
		break;
	case FK_CH:
		gfx_fill(x, y, w, h, a);
		gfx_fill(mx - h / 3, my - h / 10, 2 * (h / 3), h / 5, b);
		gfx_fill(mx - h / 10, my - h / 3, h / 5, 2 * (h / 3), b);
		break;
	case FK_CZ:
		gfx_fill(x, y, w, h / 2, a);
		gfx_fill(x, my, w, h - h / 2, b);
		for (int i = 0; i < h; i++)
			gfx_fill(x, y + i, (i < h / 2 ? i + 1 : h - i) * w / h, 1, c);
		break;
	case FK_GR:
		for (int i = 0; i < 9; i++)
			gfx_fill(x, y + i * h / 9, w, (i + 1) * h / 9 - i * h / 9, i & 1 ? b : a);
		gfx_fill(x, y, h * 5 / 9, h * 5 / 9, a);
		gfx_fill(x, y + h * 2 / 9, h * 5 / 9, h / 9, b);
		gfx_fill(x + h * 2 / 9, y, h / 9, h * 5 / 9, b);
		break;
	case FK_TH:
		gfx_fill(x, y, w, h, a);
		gfx_fill(x, y + h / 6, w, h - 2 * (h / 6), b);
		gfx_fill(x, y + h / 3, w, h - 2 * (h / 3), c);
		break;
	case FK_BR:
		gfx_fill(x, y, w, h, a);
		for (int i = 1; i < h - 1; i++) {
			int r = (i < h / 2 ? i : h - 1 - i) * (w / 2 - 2) / (h / 2 - 1);
			gfx_fill(mx - r, y + i, 2 * r + 1, 1, b);
		}
		fl_disc(mx, my, h / 5, c);
		break;
	case FK_CN:
		gfx_fill(x, y, w, h, a);
		fl_disc(x + w / 5, y + h * 3 / 10, h / 7, b);
		for (int i = 0; i < 4; i++)
			gfx_fill(x + w * (i == 0 || i == 3 ? 36 : 44) / 100, y + h * (1 + 2 * i) / 16, 2, 2, b);
		break;
	case FK_KR: {
		int r = h * 3 / 10;
		gfx_fill(x, y, w, h, a);
		fl_disc(mx, my, r, b);
		for (int dy = 0; dy <= r; dy++)
			for (int dx = -r; dx <= r; dx++)
				if (dx * dx + dy * dy <= r * r + r)
					gfx_pixel(mx + dx, my + dy + 0, c);
		for (int i = 0; i < 4; i++)
			gfx_fill(i & 1 ? x + w - w / 5 : x + w / 12, i < 2 ? y + h / 6 : y + h - h / 6 - 2, w / 8, 2, fl_c(FC_K));
		break;
	}
	case FK_PT:
		gfx_fill(x, y, w, h, b);
		gfx_fill(x, y, w * 2 / 5, h, a);
		fl_disc(x + w * 2 / 5, my, h / 5, c);
		break;
	case FK_PH:
		gfx_fill(x, y, w, h / 2, a);
		gfx_fill(x, my, w, h - h / 2, b);
		for (int i = 0; i < h; i++)
			gfx_fill(x, y + i, (i < h / 2 ? i + 1 : h - i) * w / h, 1, c);
		break;
	case FK_ZA:
		gfx_fill(x, y, w, h / 2, b);
		gfx_fill(x, my, w, h - h / 2, c);
		gfx_fill(x, my - h / 6, w, h / 3, fl_c(FC_W));
		gfx_fill(x, my - h / 10, w, h / 5, a);
		for (int i = 0; i < h; i++)
			gfx_fill(x, y + i, (i < h / 2 ? i + 1 : h - i) * w / h, 1, a);
		break;
	default:
		break;
	}
}

// ---- the countries heard ---------------------------------------------------------------------------------------------

static struct {
	uint8_t seen[CODEPLUG_COUNTRIES_BYTES];
	uint32_t new_src;	// the caller who is the first from their country, while their call is up
	bool loaded, unsaved;
} fl;

static void fl_load(void)
{
	if (fl.loaded)
		return;
	fl.loaded = true;
	if (codeplug_kv_get(CODEPLUG_KEY_COUNTRIES, fl.seen, sizeof fl.seen) <= 0)
		memset(fl.seen, 0, sizeof fl.seen);
}

static unsigned fl_count(void)
{
	unsigned n = 0;
	for (unsigned i = 0; i < sizeof fl.seen * 8u; i++)
		n += (fl.seen[i / 8] >> (i % 8)) & 1u;
	return n;
}

// A new over from src: true when nobody from their country has been heard before
static bool fl_heard(uint32_t src)
{
	fl.new_src = 0;
	int k = fl_of(src);
	if (k < 0)
		return false;
	fl_load();
	if (fl.seen[k / 8] >> (k % 8) & 1u)
		return false;
	fl.seen[k / 8] |= (uint8_t)(1u << (k % 8));
	fl.new_src = src;
	fl.unsaved = true;
	return true;
}

// Written on the housekeeping task; tried again while another write is under way
static void fl_save_poll(void)
{
	if (fl.unsaved && ui_svc_countries_save(fl.seen))
		fl.unsaved = false;
}
