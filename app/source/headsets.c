/*
 * HeadsetRGB - the headsets and their lighting reports.
 *
 * Ported from OpenRGB (https://github.com/CalcProgrammer1/OpenRGB,
 * GPL-2.0-or-later), the headset controllers in Controllers/:
 * RazerKrakenController, RazerKrakenV3Controller, RazerKrakenV4Controller,
 * RazerController, LogitechG933Controller, RoccatEloController,
 * SteelSeriesArctis5Controller, SteelSeriesArctisNova3Controller,
 * SteelSeriesSiberiaController. Copyright of the protocols' code: the
 * OpenRGB authors named in those files.
 *
 * Only headsets whose lighting is a fixed set of reports are here. Not
 * ported: those that need answers read back or a stream kept up (Corsair
 * Void, Fractal Scape, Logitech G633/G635/G733/G935, Creative XG6).
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <string.h>

#include "headsets.h"

enum { KRAKEN_71, KRAKEN_CHROMA, KRAKEN_V2, KRAKEN_V3, KRAKEN_V4, RAZER_EXT,
       G933, ELO, SIBERIA, ARCTIS5, NOVA3 };

#define OUT  2                       /* HID report types */
#define FEAT 3

const char *const mode_names[MODE_COUNT] = {
	"Headset default", "Off", "Static", "Breathing", "Spectrum",
	"Color shift orange", "Color shift blue"
};

static const char *const z_kitty2[] = { "Left ear", "Right ear", "Left logo", "Right logo" };
static const char *const z_logo[]   = { "Logo", "Strip" };

static const struct headset table[] = {
	{ 0x1532, 0x0501, 3, KRAKEN_71,     1, 0,    "Razer Kraken 7.1", 0 },
	{ 0x1532, 0x0506, 3, KRAKEN_71,     1, 0,    "Razer Kraken 7.1", 0 },
	{ 0x1532, 0x0504, 3, KRAKEN_CHROMA, 1, 0,    "Razer Kraken 7.1 Chroma", 0 },
	{ 0x1532, 0x0510, 3, KRAKEN_V2,     1, 0,    "Razer Kraken 7.1 V2", 0 },
	{ 0x1532, 0x0527, 3, KRAKEN_V2,     1, 0,    "Razer Kraken Ultimate", 0 },
	{ 0x1532, 0x0533, 3, KRAKEN_V3,     1, 0,    "Razer Kraken V3 HyperSense", 0 },
	{ 0x1532, 0x0537, 3, KRAKEN_V3,     1, 0,    "Razer Kraken V3 X", 0 },
	{ 0x1532, 0x0549, 3, KRAKEN_V3,     1, 0,    "Razer Kraken V3", 0 },
	{ 0x1532, 0x0554, 3, KRAKEN_V3,     4, 0,    "Razer Kraken Kitty V2 Pro", z_kitty2 },
	{ 0x1532, 0x0560, 3, KRAKEN_V3,     4, 0,    "Kraken Kitty Black Edition V2", 0 },
	{ 0x1532, 0x056B, 5, KRAKEN_V4,     9, 0x60, "Razer Kraken V4", 0 },
	{ 0x1532, 0x056C, 5, KRAKEN_V4,     9, 0x60, "Razer Kraken V4", 0 },
	{ 0x1532, 0x0587, 5, KRAKEN_V4,    10, 0x60, "Razer Kraken Kitty V3 Pro", 0 },
	{ 0x1532, 0x0588, 5, KRAKEN_V4,    10, 0x60, "Razer Kraken Kitty V3 Pro", 0 },
	{ 0x1532, 0x0F19, 1, RAZER_EXT,     1, 0x1F, "Razer Kraken Kitty Edition", 0 },
	{ 0x1532, 0x0F03, 0, RAZER_EXT,     1, 0x3F, "Razer Tiamat 7.1 V2", 0 },
	{ 0x046D, 0x0A5B, 3, G933,          2, 0,    "Logitech G933", z_logo },
	{ 0x1E7D, 0x3A34, 3, ELO,           1, 0,    "Roccat Elo 7.1", 0 },
	{ 0x1038, 0x1229, 3, SIBERIA,       1, 0,    "SteelSeries Siberia 350", 0 },
	{ 0x1038, 0x1250, 5, ARCTIS5,       2, 0,    "SteelSeries Arctis 5", 0 },
	{ 0x1038, 0x12AA, 5, ARCTIS5,       2, 0,    "SteelSeries Arctis 5", 0 },
	{ 0x1038, 0x12EC, 4, NOVA3,         2, 0,    "SteelSeries Arctis Nova 3", 0 },
};

const struct headset *headset_find(unsigned vid, unsigned pid)
{
	unsigned i;

	for (i = 0; i < sizeof(table) / sizeof(table[0]); i++)
		if (table[i].vid == vid && table[i].pid == pid)
			return &table[i];
	return NULL;
}

struct mode_caps headset_caps(const struct headset *h, int mode)
{
	struct mode_caps c = { 0, 0, 0, 0 };
	int p = h->proto;

	c.ok = mode == MODE_DEFAULT || mode == MODE_OFF || mode == MODE_STATIC;
	if (mode == MODE_STATIC) {
		c.colors = p == KRAKEN_71 ? 0 : h->leds;
		c.bright = p == KRAKEN_V3 || p == RAZER_EXT;
	} else if (mode == MODE_BREATHING) {
		c.ok = p <= KRAKEN_V2 || (p == KRAKEN_V3 && h->pid == 0x0533) ||
		       p == RAZER_EXT || p == NOVA3;
		c.colors = p == KRAKEN_CHROMA || p == RAZER_EXT ? 1 :
		           p <= KRAKEN_V2 ? 3 : 2;
		c.bright = p == KRAKEN_V3 || p == RAZER_EXT;
		c.speed = p == NOVA3;
	} else if (mode == MODE_SPECTRUM) {
		c.ok = p <= RAZER_EXT || p == NOVA3;
		c.bright = p >= KRAKEN_V3 && p <= RAZER_EXT;
		c.speed = p == NOVA3;
	} else if (mode == MODE_ORANGE || mode == MODE_BLUE) {
		c.ok = c.speed = p == NOVA3;
	}
	return c;
}

/* One report into the record: len bytes with the id, trailing zeros cut. */
static void put(struct rgb_rec *r, int type, const unsigned char *b, int len)
{
	unsigned char *p = r->data + r->size;
	int n = len;

	while (n > 1 && !b[n - 1])
		n--;
	if (n > 255 || r->size + 4 + n > RGB_DATA)
		return;                      /* cannot happen: the largest needs 240 */
	p[0] = (unsigned char)type;
	p[1] = (unsigned char)n;
	p[2] = (unsigned char)(len >> 8);
	p[3] = (unsigned char)len;
	memcpy(p + 4, b, n);
	r->size += 4 + n;
	r->count++;
}

static int is_black(const unsigned char *c)
{
	return !(c[0] | c[1] | c[2]);
}

/* ---- Razer Kraken 7.1 / V2 / Ultimate: writes to the headset's memory --- */
static void kraken_write(struct rgb_rec *r, int addr, const unsigned char *d, int n)
{
	unsigned char b[37] = { 0x04, 0x40 };

	b[2] = (unsigned char)n;
	b[3] = (unsigned char)(addr >> 8);
	b[4] = (unsigned char)addr;
	memcpy(b + 5, d, n);
	put(r, OUT, b, sizeof(b));
}

static void kraken(const struct headset *h, struct rgb_rec *r)
{
	int v2 = h->proto == KRAKEN_V2, n = 0, i;
	int br1 = v2 ? 0x1741 : 0x15DE, br2 = v2 ? 0x1745 : 0x15DE;
	unsigned char effect = 0;            /* off */

	if (r->mode == MODE_SPECTRUM) {
		effect = 0x05;
	} else if (r->mode == MODE_STATIC) {
		effect = 0x01;
		if (h->proto != KRAKEN_71)
			kraken_write(r, br1, r->color[0], 3);
	} else if (r->mode == MODE_BREATHING) {
		n = 1;
		if (h->proto != KRAKEN_CHROMA && !is_black(r->color[1]))
			n = is_black(r->color[2]) ? 2 : 3;
		for (i = 0; i < n; i++)
			kraken_write(r, (n == 1 ? br1 : br2) + 4 * i, r->color[i], 3);
		effect = n == 1 ? 0x0B : n == 2 ? 0x19 : 0x29;
	}
	kraken_write(r, v2 ? 0x172D : 0x1008, &effect, 1);
}

/* ---- Razer Kraken V3 ---------------------------------------------------- */
static void kraken_v3(const struct headset *h, struct rgb_rec *r)
{
	/* 13 bytes by the HID descriptor (0533); four LEDs need OpenRGB's 15 */
	unsigned char mode[15] = { 0x40, 0x01, 0x00, 0x0F, 0x08 };
	unsigned char bright[15] = { 0x40, 0x02 };
	unsigned char color[15] = { 0x40, 0x03 };
	int n, len = h->leds > 1 ? 15 : 13;

	if (r->mode == MODE_SPECTRUM) {
		mode[4] = 0x03;
	} else if (r->mode == MODE_BREATHING) {
		n = is_black(r->color[1]) ? 1 : 2;
		mode[2] = 0x01;
		mode[3] = 0x00;
		mode[4] = mode[5] = (unsigned char)n;
		memcpy(mode + 6, r->color, 3 * n);
	}
	put(r, OUT, mode, len);
	bright[4] = r->bright;
	put(r, OUT, bright, len);
	if (r->mode == MODE_STATIC || r->mode == MODE_OFF) {
		if (r->mode == MODE_STATIC)
			memcpy(color + 3, r->color, 3 * h->leds);
		put(r, OUT, color, len);
	}
}

/* ---- Razer Kraken V4 ---------------------------------------------------- */
static void kraken_v4(const struct headset *h, struct rgb_rec *r, int size, int class,
                      int id, const unsigned char *arg, int n)
{
	unsigned char b[64] = { 0x02 };      /* no checksum, as OpenRGB */

	b[2] = h->tid;
	b[6] = (unsigned char)size;
	b[7] = (unsigned char)class;
	b[8] = (unsigned char)id;
	b[9] = h->pid == 0x056C || h->pid == 0x0588 ? 0x80 : 0x00;
	memcpy(b + 10, arg, n);
	put(r, OUT, b, sizeof(b));
}

static void kraken_v4_mode(const struct headset *h, struct rgb_rec *r)
{
	unsigned char bright[4] = { 0xC1, 0x00, 0x01, r->bright };
	unsigned char wave[4] = { 0xC0, 0x00, 0x01, 0x04 };
	unsigned char color[5 + 3 * RGB_COLORS] = { 0 };

	if (r->mode == MODE_SPECTRUM) {
		kraken_v4(h, r, 5, 0, 0, wave, sizeof(wave));
		kraken_v4(h, r, 5, 0, 0, bright, sizeof(bright));
		return;
	}
	color[4] = h->leds - 1;
	if (r->mode == MODE_STATIC)
		memcpy(color + 5, r->color, 3 * h->leds);
	kraken_v4(h, r, 5 + 3 * h->leds, 0x0F, 0x03, color, 5 + 3 * h->leds);
}

/* ---- Razer extended matrix (90-byte feature reports, no id) ------------- */
static void razer(const struct headset *h, struct rgb_rec *r, int size, int id,
                  const unsigned char *arg, int n)
{
	unsigned char b[91] = { 0 };
	int i;

	b[2] = h->tid;
	b[6] = (unsigned char)size;
	b[7] = 0x0F;
	b[8] = (unsigned char)id;
	memcpy(b + 9, arg, n);
	for (i = 3; i < 89; i++)
		b[89] ^= b[i];
	put(r, FEAT, b, sizeof(b));
}

static void razer_ext(const struct headset *h, struct rgb_rec *r)
{
	unsigned char bright[3] = { 0x00, 0x05, r->bright };    /* backlight */
	unsigned char e[9] = { 0x00, 0x05 };
	int size = 6;

	if (r->mode == MODE_SPECTRUM) {
		e[2] = 0x03;
	} else if (r->mode == MODE_STATIC || r->mode == MODE_BREATHING) {
		size = 9;
		e[2] = r->mode == MODE_STATIC ? 0x01 : 0x02;
		e[3] = r->mode == MODE_STATIC ? 0x00 : 0x01;
		e[5] = 0x01;
		memcpy(e + 6, r->color[0], 3);
	}
	razer(h, r, size, 0x02, e, sizeof(e));
	razer(h, r, 3, 0x04, bright, sizeof(bright));
}

/* ---- Logitech G933 ------------------------------------------------------ */
static void g933(struct rgb_rec *r)
{
	unsigned char b[20];
	int z, on = r->mode == MODE_STATIC;

	for (z = 0; z < 2; z++) {
		memset(b, 0, sizeof(b));
		b[0] = 0x11;
		b[1] = 0xFF;
		b[2] = 0x04;
		b[3] = on ? 0xCA : 0x3F;
		b[4] = (unsigned char)z;
		put(r, OUT, b, sizeof(b));
	}
	for (z = 0; z < 2; z++) {
		memset(b, 0, sizeof(b));
		b[0] = 0x11;
		b[1] = 0xFF;
		b[2] = 0x04;
		b[3] = 0x3A;
		b[4] = (unsigned char)z;
		b[5] = on ? 0x01 : 0x00;
		if (on) {
			memcpy(b + 6, r->color[z], 3);
			b[9] = 0x02;
		}
		put(r, OUT, b, sizeof(b));
	}
}

/* ---- Roccat Elo 7.1 ----------------------------------------------------- */
static void elo(struct rgb_rec *r)
{
	unsigned char b[16] = { 0xFF, 0x01 };

	put(r, OUT, b, sizeof(b));
	b[1] = 0x02;
	put(r, OUT, b, sizeof(b));
	b[1] = 0x03;
	b[3] = 0x01;
	put(r, OUT, b, sizeof(b));
	b[1] = 0x04;                         /* black, as OpenRGB's start */
	b[3] = 0x00;
	put(r, OUT, b, sizeof(b));
	b[1] = 0x01;
	put(r, OUT, b, sizeof(b));
	b[1] = 0x04;
	if (r->mode == MODE_STATIC)
		memcpy(b + 4, r->color[0], 3);
	put(r, OUT, b, sizeof(b));
}

/* ---- SteelSeries Siberia 350 -------------------------------------------- */
static void siberia(struct rgb_rec *r)
{
	unsigned char m[4][16] = {
		{ 0x01, 0x00, 0x95, 2, 0x80, 0xBF },
		{ 0x01, 0x00, 0x80, 2, 0x52, 0x20 },
		{ 0x01, 0x00, 0x83, 3 },
		{ 0x01, 0x00, 0x93, 2, 0x03, 0x80 },
	};
	int i;

	if (r->mode == MODE_STATIC)
		memcpy(m[2] + 4, r->color[0], 3);
	for (i = 0; i < 4; i++)
		put(r, OUT, m[i], 16);
}

/* ---- SteelSeries Arctis 5 ----------------------------------------------- */
static void arctis5(struct rgb_rec *r)
{
	int z;

	for (z = 0; z < 2; z++) {
		unsigned char init[37]  = { 0x06, 0x81, 0x43, 0x01, 0x22 };
		unsigned char color[37] = { 0x06, 0x8A, 0x42, 0x00, 0x20, 0x41, 0x00, 0, 0, 0,
		                            0xFF, 0x32, 0xC8, 0xC8 };
		unsigned char zone[37]  = { 0x06, 0x8A, 0x42, 0x00, 0x20, 0x41, 0x08,
		                            (unsigned char)z, 0x01 };
		unsigned char sel[37]   = { 0x06, 0x8A, 0x42, 0x00, 0x20, 0x60, (unsigned char)z };
		unsigned char apply[37] = { 0x06, 0x8A, 0x42, 0x00, 0x20, 0x05 };

		put(r, OUT, init, 37);
		init[4] = 0x23;
		put(r, OUT, init, 37);
		if (r->mode == MODE_STATIC)
			memcpy(color + 7, r->color[z], 3);
		put(r, OUT, color, 37);
		put(r, OUT, zone, 37);
		put(r, OUT, sel, 37);
		put(r, OUT, apply, 37);
	}
}

/* ---- SteelSeries Arctis Nova 3 ------------------------------------------ */
static void nova3(struct rgb_rec *r)
{
	static const unsigned char speed[10][2] = {
		{ 0x30, 0x75 }, { 0x2E, 0x68 }, { 0x2C, 0x5B }, { 0x20, 0x4E }, { 0x1E, 0x41 },
		{ 0x1C, 0x34 }, { 0x1A, 0x27 }, { 0x0E, 0x1A }, { 0x0C, 0x0D }, { 0x94, 0x02 }
	};
	static const unsigned char rainbow[] = {
		0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00,
		0x2B, 0x00, 0xFF, 0x00, 0x2B, 0x00, 0xFF, 0xFF, 0x2B, 0x00,
		0x00, 0xFF, 0x2B, 0xFF, 0x00, 0xFF, 0x2B, 0xFF, 0x00, 0x00, 0x26
	};
	static const unsigned char orange[] = {
		0xFF, 0xEA, 0x00, 0xFF, 0xEA, 0x00, 0x00, 0xFF, 0x4D, 0x00,
		0x7F, 0xFF, 0xEA, 0x00, 0x7F
	};
	static const unsigned char blue[] = {
		0x8C, 0x00, 0xFF, 0x8C, 0x00, 0xFF, 0x00, 0x3B, 0xD1, 0xFF,
		0x7F, 0x8C, 0x00, 0xFF, 0x7F
	};
	unsigned char b[521], sel[64], apply[64];
	int z, s = r->speed >= 1 && r->speed <= 10 ? r->speed - 1 : 8;

	for (z = 0; z < 2; z++) {
		memset(b, 0, sizeof(b));
		memset(sel, 0, sizeof(sel));
		memset(apply, 0, sizeof(apply));
		if (r->mode != MODE_OFF) {
			b[0x00] = 0x06;
			b[0x01] = 0xAA;
			b[0x02] = z == 0 ? 0x01 : 0x00;
			memcpy(b + 0x0D, speed[s], 2);
			b[0x15] = 0x55;
			b[0x17] = 0x96;
			b[0x25] = 0x03;
			if (r->mode == MODE_STATIC) {
				b[0x0D] = 0x98;
				b[0x0E] = 0x3A;
				b[0x1D] = 0x01;
				b[0x25] = 0x02;
				memcpy(b + 0x2D, r->color[z], 3);
				b[0x30] = 0xFF;
			} else if (r->mode == MODE_BREATHING) {
				memcpy(b + 0x29, r->color[z], 3);
				b[0x30] = 0x7F;
				memcpy(b + 0x31, r->color[z], 3);
				b[0x34] = 0x7F;
			} else if (r->mode == MODE_SPECTRUM) {
				b[0x25] = 0x07;
				memcpy(b + 0x26, rainbow, sizeof(rainbow));
			} else {
				memcpy(b + 0x26, r->mode == MODE_ORANGE ? orange : blue, sizeof(orange));
			}
			put(r, OUT, b, sizeof(b));
		}
		sel[0] = 0x06;
		sel[1] = 0xA5;
		sel[2] = z == 0 ? 0x02 : 0x01;
		sel[3] = r->mode == MODE_OFF ? 0x00 : 0x0A;
		put(r, OUT, sel, sizeof(sel));
		apply[0] = 0x06;
		apply[1] = z == 0 ? 0x09 : 0xA3;
		put(r, OUT, apply, sizeof(apply));
	}
}

void headset_build(const struct headset *h, struct rgb_rec *r)
{
	r->magic = r->mode == MODE_DEFAULT ? 0 : RGB_MAGIC;
	r->vid = h->vid;
	r->pid = h->pid;
	r->itf = h->itf;
	r->count = 0;
	r->size = 0;
	memset(r->data, 0, sizeof(r->data));
	if (r->mode == MODE_DEFAULT)
		return;
	switch (h->proto) {
	case KRAKEN_71:
	case KRAKEN_CHROMA:
	case KRAKEN_V2:  kraken(h, r); break;
	case KRAKEN_V3:  kraken_v3(h, r); break;
	case KRAKEN_V4:  kraken_v4_mode(h, r); break;
	case RAZER_EXT:  razer_ext(h, r); break;
	case G933:       g933(r); break;
	case ELO:        elo(r); break;
	case SIBERIA:    siberia(r); break;
	case ARCTIS5:    arctis5(r); break;
	case NOVA3:      nova3(r); break;
	}
}
