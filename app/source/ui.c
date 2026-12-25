/*
 * HeadsetRGB - the settings screen.
 * Licensed under GPLv2 - see LICENSE.
 */
#include <stdio.h>
#include <string.h>

#include "ui.h"

/* the colours of mr-prince.com: its dark style and the two of its Konami code */
static const struct theme {
	unsigned int card, head, panel, select, text, accent, gold, warn, box;
} themes[EGG_COUNT] = {
	{ 0x1E1E1E, 0x0F0F0F, 0x292929, 0x207825, 0xFFFFFF, 0x2FAF36, 0xB59410, 0xFFFF00, 0x202C20 },
	{ 0x0F0F0F, 0x1A0000, 0x1A1A1A, 0x8B0000, 0xE8E8E8, 0xDC143C, 0xDC143C, 0xFFD700, 0x230F13 },
	{ 0x1E0A1E, 0x1A0A1A, 0x2A0A2A, 0x00BFFF, 0xFFFFFF, 0xFF1493, 0xFFD700, 0xFFD700, 0x340B2A },
}, *th = themes;
#define CARD    th->card
#define HEAD    th->head             /* the head's lower end, from black */
#define PANEL   th->panel
#define SELECT  th->select
#define TEXT    th->text
#define ACCENT  th->accent
#define GOLD    th->gold
#define WARN    th->warn
#define BOX     th->box              /* ACCENT, a tenth on CARD */
#define DARK    0x000000             /* frames, the icons' plates */
#define MARK    0x808080             /* the watermark */
#define MARK_W  137                  /* its width */
/* the layout, by the canvas width (16:9 / 4:3) and the margin; 10 % free above
 * and below */
#define WIDE    (fw == UI_W)
#define LEFT    side
#define WIDTH   (fw - 2 * LEFT)      /* 730 at least */
#define TOP     72
#define LINE2   (TOP + 46)           /* the headset */
#define LIST    (TOP + 98)
#define ROWS    (band ? LIST + EGG_PIC + 8 : LIST)   /* below the egg's banner */
#define LOGO    84
#define MESSAGE 578
#define HELP    614
#define VALUE   (LEFT + (WIDE ? 330 : 260))

enum { ROW_MODE, ROW_SLOT, ROW_COLOR, ROW_R, ROW_G, ROW_B, ROW_BRIGHT, ROW_SPEED, ROW_COUNT };

static const struct { const char *name; unsigned char c[3]; } palette[] = {
	{ "White", { 255, 255, 255 } }, { "Red", { 255, 0, 0 } }, { "Orange", { 255, 80, 0 } },
	{ "Yellow", { 255, 200, 0 } }, { "Green", { 0, 255, 0 } }, { "Cyan", { 0, 255, 255 } },
	{ "Blue", { 0, 0, 255 } }, { "Purple", { 128, 0, 255 } }, { "Pink", { 255, 0, 128 } },
};
#define COLORS ((int)(sizeof(palette) / sizeof(palette[0])))

extern const unsigned char font_bin[];
static unsigned int *fb;
static int fw, side;                 /* its width, the margin */
static int band;                     /* the egg's banner is shown */

/* in a text: the button's icon */
#define CROSS    "\1"
#define SQUARE   "\2"
#define TRIANGLE "\3"
#define CIRCLE   "\4"
#define SIDEWAYS "\5"
#define L1       "\6"
#define R1       "\7"
#define L2       "\10"
#define R2       "\11"

/* ---- drawing ------------------------------------------------------------ */

static void rect(int x, int y, int w, int h, unsigned int c)
{
	int i, j;

	for (j = y; j < y + h && j < UI_H_; j++)
		for (i = x; i < x + w && i < fw; i++)
			fb[j * fw + i] = c;
}

static unsigned int blend(unsigned int bg, unsigned int fg, unsigned int a)
{
	unsigned int r = 0;
	int s;

	for (s = 0; s <= 16; s += 8)
		r |= ((((bg >> s) & 255) * (255 - a) + ((fg >> s) & 255) * a) / 255) << s;
	return r;
}

enum { NORMAL, BIG, SMALL };         /* 36, 48, 24 px */
#define ICONS 180732                 /* where the icons start, as below */

static int icon(int x, int y, int n)
{
	static const unsigned int sign[] = {
		0x8FC4FF, 0xFF9BD2, 0x6FF0B0, 0xFF7A7A, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF,
		0xFFFFFF
	};
	const unsigned char *f = font_bin + ICONS;
	int w = f[0] << 8 | f[1], h = f[2] << 8 | f[3], i;
	const unsigned char *m = f + 4 + 2 * w * h * n;
	unsigned int *p;

	for (i = 0; i < w * h; i++)
		if (m[i] && x + i % w < fw && y + i / w < UI_H_) {
			p = &fb[(y + i / w) * fw + x + i % w];
			*p = blend(blend(*p, DARK, m[i]), sign[n], m[w * h + i]);
		}
	return x + w;
}

/* returns the x after the text */
static int text(int x, int y, int size, unsigned int c, const char *s)
{
	/* where each size starts, printed by make_font.py */
	static const unsigned int start[] = { 0, 56188, 154696 };
	const unsigned char *f = font_bin + start[size], *g, *m;
	int h, w, i, j;

	h = f[0] << 8 | f[1];
	for (; *s; s++) {
		if (*s >= 1 && *s <= 9)
			x = icon(x, y, *s - 1);
		if (*s < 32 || *s > 126)
			continue;
		g = f + 2 + 6 * (*s - 32);
		w = g[0] << 8 | g[1];
		m = font_bin + ((unsigned int)g[2] << 24 | g[3] << 16 | g[4] << 8 | g[5]);
		for (j = 0; j < h; j++)
			for (i = 0; i < w; i++)
				if (m[j * w + i] && x + i < fw && y + j < UI_H_)
					fb[(y + j) * fw + x + i] =
						blend(fb[(y + j) * fw + x + i], c, m[j * w + i]);
		x += w;
	}
	return x;
}

/* a panel with a line around it */
static void box(int x, int y, int w, int h)
{
	rect(x, y, w, h, ACCENT);
	rect(x + 2, y + 2, w - 4, h - 4, BOX);
}

/* "HeadsetRGB", its last letters in their colours */
static void brand(int x, int y)
{
	x = text(x, y, BIG, TEXT, "Headset");
	x = text(x, y, BIG, 0xFF4040, "R");
	x = text(x, y, BIG, 0x40E040, "G");
	text(x, y, BIG, 0x5090FF, "B");
}

/* the card and its head */

static void draw_card(const struct ui *u, const char *line2)
{
	const unsigned char *logo = u->egg_logo ? u->egg_logo : art_bin + 4 * STARS * STARS;
	int x, y, c, v;

	rect(0, 0, fw, UI_H_, 0);
	rect(CARD_X(side), CARD_Y, fw - 2 * CARD_X(side), UI_H_ - 2 * CARD_Y, CARD);
	for (y = 0; y < 106; y++)
		rect(CARD_X(side), CARD_Y + y, fw - 2 * CARD_X(side), 1,
		     blend(0, HEAD, y * 255 / 105));
	rect(CARD_X(side), CARD_Y + 106, fw - 2 * CARD_X(side), 2, ACCENT);
	for (y = 0; y < LOGO; y++)
		for (x = 0; x < LOGO; x++, logo += 3) {
			for (c = v = 0; c < 3; c++)
				v |= logo[c] << (16 - 8 * c);
			if (logo[0] + logo[1] + logo[2] > 72)    /* not its black */
				fb[(TOP - 4 + y) * fw + LEFT + x] = v;
		}
	brand(LEFT + LOGO + 14, TOP - 4);
	text(LEFT + LOGO + 14, LINE2, NORMAL, GOLD, line2);
	text(LEFT + WIDTH - MARK_W, LINE2 + 8, SMALL, MARK, "by MrPrinceYL");
}

/* ---- settings ----------------------------------------------------------- */

static struct mode_caps caps(const struct ui *u)
{
	return headset_caps(u->headset, u->rec.mode);
}

/* Static: every colour is a part of the headset, "All" makes sense.
 * Breathing: the colours follow each other. */
static int has_all(const struct ui *u)
{
	return u->rec.mode == MODE_STATIC && caps(u).colors > 1;
}

static int row_shown(const struct ui *u, int row)
{
	struct mode_caps c = caps(u);

	switch (row) {
	case ROW_MODE:   return 1;
	case ROW_SLOT:   return c.colors > 1;
	case ROW_COLOR:
	case ROW_R:
	case ROW_G:
	case ROW_B:      return c.colors > 0;
	case ROW_BRIGHT: return c.bright;
	default:         return c.speed;
	}
}

static int slot(const struct ui *u)
{
	return u->slot < 0 ? 0 : u->slot;
}

void ui_headset(struct ui *u, const struct headset *h, const struct rgb_rec *rec)
{
	u->headset = h;
	u->row = ROW_MODE;
	u->state = UI_SAME;
	u->menu = -1;
	u->confirm = 0;
	u->done = 0;
	u->error = NULL;
	if (!h)
		return;
	if (rec) {
		u->rec = *rec;
	} else {
		memset(&u->rec, 0, sizeof(u->rec));
		memset(u->rec.color[0], 255, 3);
		if (h->leds > 1)
			memset(u->rec.color, 255, 3 * h->leds);
		u->rec.bright = 255;
		u->rec.speed = 5;
	}
	if (u->rec.mode >= MODE_COUNT || !headset_caps(h, u->rec.mode).ok)
		u->rec.mode = MODE_DEFAULT;
	u->slot = has_all(u) ? -1 : 0;
}

/* the ready-made colour the edited one is, -1: none */
static int named(const struct ui *u)
{
	int i;

	for (i = COLORS - 1; i >= 0; i--)
		if (!memcmp(palette[i].c, u->rec.color[slot(u)], 3))
			break;
	return i;
}

/* "All": the other colours like the first; 1 when one changed */
static int all_alike(struct ui *u)
{
	int n, changed = 0;

	for (n = 1; u->slot < 0 && n < caps(u).colors; n++)
		if (memcmp(u->rec.color[n], u->rec.color[0], 3)) {
			memcpy(u->rec.color[n], u->rec.color[0], 3);
			changed = 1;
		}
	return changed;
}

static int add(unsigned char *v, int d, int min, int max)
{
	int n = *v + d;

	n = n < min ? min : n > max ? max : n;
	if (n == *v)
		return 0;
	*v = (unsigned char)n;
	return 1;
}

int ui_key(struct ui *u, int key, int step)
{
	int d = key == KEY_LEFT ? -1 : key == KEY_RIGHT ? 1 : 0;
	int big = key == KEY_L1 ? -32 : key == KEY_R1 ? 32 : d * step;
	int i, first, n, changed = 0;

	if (!u->headset)
		return 0;
	if (key == KEY_UP || key == KEY_DOWN) {
		i = u->row;
		do
			i += key == KEY_UP ? -1 : 1;
		while (i >= 0 && i < ROW_COUNT && !row_shown(u, i));
		if (i >= 0 && i < ROW_COUNT)
			u->row = i;
		return 0;
	}
	if (!d && !big)
		return 0;
	switch (u->row) {
	case ROW_MODE:
		if (!d)
			return 0;
		i = u->rec.mode;
		do
			i = (i + d + MODE_COUNT) % MODE_COUNT;
		while (!headset_caps(u->headset, i).ok);
		u->rec.mode = (unsigned char)i;
		u->slot = has_all(u) ? -1 : 0;
		return 1;
	case ROW_SLOT:
		if (!d)
			return 0;
		n = caps(u).colors;
		first = has_all(u) ? -1 : 0;
		i = u->slot + d;
		u->slot = i < first ? n - 1 : i >= n ? first : i;
		return 0;
	case ROW_COLOR:
		if (!d)
			return 0;
		i = named(u);
		i = i < 0 ? (d > 0 ? 0 : COLORS - 1) : (i + d + COLORS) % COLORS;
		memcpy(u->rec.color[slot(u)], palette[i].c, 3);
		all_alike(u);
		return 1;
	case ROW_R:
	case ROW_G:
	case ROW_B:
		i = u->row - ROW_R;
		changed = add(&u->rec.color[slot(u)][i], big, 0, 255);
		return all_alike(u) | changed;
	case ROW_BRIGHT:
		return add(&u->rec.bright, big, 0, 255);
	case ROW_SPEED:
		return d ? add(&u->rec.speed, d, 1, 10) : 0;
	}
	return 0;
}

/* ---- the screen --------------------------------------------------------- */

static unsigned int rgb(const unsigned char *c)
{
	return (unsigned int)c[0] << 16 | c[1] << 8 | c[2];
}

static void slot_name(const struct ui *u, int i, char *s, int n)
{
	if (i < 0)
		snprintf(s, n, "All");
	else if (u->rec.mode == MODE_STATIC && u->headset->zones)
		snprintf(s, n, "%s", u->headset->zones[i]);
	else
		snprintf(s, n, "%d%s", i + 1, u->rec.mode == MODE_BREATHING && i ?
		         "  (black: not used)" : "");
}

/* the colours in frames, ending at x; edited: slot framed green, -1 all, -2
 * none. The black gap keeps every frame visible, whatever the colour. */
static void swatches(const struct ui *u, const struct rgb_rec *r, int x, int y, int h,
                     int width, int edited)
{
	int i, n = headset_caps(u->headset, r->mode).colors, w;

	if (!n)
		return;
	w = width / n > 120 ? 120 : width / n;
	x -= n * w;
	for (i = 0; i < n; i++, x += w) {
		rect(x, y, w - 4, h, edited == -1 || edited == i ? ACCENT : MARK);
		rect(x + 3, y + 3, w - 10, h - 6, DARK);
		rect(x + 6, y + 6, w - 16, h - 12, rgb(r->color[i]));
	}
}

static void draw_presets(const struct ui *u)
{
	const struct rgb_rec *r;
	char s[48];
	int i, y = ROWS, h = band ? 54 : 68, t = (h - 32) / 2;

	for (i = 0; i < PRESETS; i++, y += h + (band ? 6 : 9)) {
		r = u->preset[i];
		rect(LEFT, y, WIDTH, h, i == u->menu ? SELECT : PANEL);
		snprintf(s, sizeof(s), "Preset %d", i + 1);
		text(LEFT + 24, y + t, NORMAL, TEXT, s);
		text(LEFT + 176, y + t, NORMAL, TEXT, r ? mode_names[r->mode] : "empty");
		if (!r)
			continue;
		if (headset_caps(u->headset, r->mode).bright) {
			snprintf(s, sizeof(s), "%d %%", (r->bright * 100 + 127) / 255);
			text(LEFT + (WIDE ? 480 : 390), y + t, NORMAL, TEXT, s);
		}
		swatches(u, r, LEFT + WIDTH - 20, y + 12 - (band ? 4 : 0), h - (band ? 16 : 24),
		         WIDE ? 370 : 230, -2);
	}
	if (u->error)
		text(LEFT, MESSAGE, NORMAL, WARN, u->error);
	else if (u->confirm)
		text(LEFT, MESSAGE, NORMAL, WARN, u->confirm == KEY_TRIANGLE ?
		     "Press " TRIANGLE " again to delete this preset." :
		     "In use. Press " SQUARE " again to replace it.");
	else if (u->done) {
		snprintf(s, sizeof(s), u->done == KEY_TRIANGLE ? "Preset %d deleted." :
		         "Your settings are now preset %d.", u->menu + 1);
		text(LEFT, MESSAGE, NORMAL, ACCENT, s);
	}
	text(LEFT, HELP, NORMAL, TEXT, WIDE ?
	     CROSS " Load and apply   " SQUARE " Save here   " TRIANGLE " Delete   " CIRCLE " Back" :
	     CROSS " Load   " SQUARE " Save here   " TRIANGLE " Delete   " CIRCLE " Back");
}

static void draw_credits(void)
{
	static const struct { const char *what, *who, *more; } lines[] = {
		{ "HeadsetRGB", "MrPrinceYL", "" },
		{ "Lighting", "OpenRGB", "" },
		{ "", "Adam Honse", "Edbgon" },
		{ "", "E Karlsson", "Flora Aubry" },
		{ "", "Greg Sandstrom", "Morgan Guimard" },
		{ "", "TheRogueZeta", "Tomasz Gorczyca" },
		{ "Music", "Underwater Ambient Pad", "isaiah658" },
		{ "Font", "W95FA", "FontsArena" },
		{ "Thanks to", "aldostools", "bucanero" },
		{ "", "PSL1GHT", "prynce vv" },
	};
	static const char *const end[] = { "visit mr-prince.com", "stay vigilant. stay human." };
	unsigned int i;
	int y = LIST + 14, x = LEFT + (WIDE ? 330 : 220), w;

	box(LEFT, LIST, WIDTH, 408);
	for (i = 0; i < sizeof(lines) / sizeof(lines[0]); i++, y += 26) {
		if (i && *lines[i].what)
			y += 12;
		text(LEFT + 24, y, SMALL, ACCENT, lines[i].what);
		text(x, y, SMALL, TEXT, lines[i].who);
		text(x + (WIDE ? 330 : 250), y, SMALL, TEXT, lines[i].more);
	}
	for (i = 0, y += 18; i < 2; i++, y += 26) {
		w = text(fw, y, SMALL, 0, end[i]) - fw;      /* outside: only its width */
		text(LEFT + (WIDTH - w) / 2, y, SMALL, GOLD, end[i]);
	}
	text(LEFT, HELP, NORMAL, TEXT, CIRCLE " Back");
}

/* s from x, y in lines no longer than w; '\n' starts a new one */
static void paragraph(int x, int y, int w, unsigned int c, const char *s)
{
	char line[96];
	int n, last;

	for (; *s; s += last + (s[last] != 0), y += 24) {
		for (n = last = 0; ; n++) {
			if (s[n] == ' ' || s[n] == '\n' || !s[n]) {
				snprintf(line, sizeof(line), "%.*s", n, s);
				if (last && text(fw, y, SMALL, 0, line) - fw > w)
					break;
				last = n;
			}
			if (!s[n] || s[n] == '\n')
				break;
		}
		snprintf(line, sizeof(line), "%.*s", last, s);
		text(x, y, SMALL, c, line);
	}
}

static void button(int x, int y, unsigned int back, unsigned int line, const char *s)
{
	int w = text(fw, y, SMALL, 0, s) - fw;       /* outside: only its width */

	rect(x, y, 90, 28, line);
	rect(x + 1, y + 1, 88, 26, back);
	text(x + (90 - w) / 2, y + 2, SMALL, 0xFFFFFF, s);
}

/* The site's banner in this mode: its text, "Mute", the volume and "Exit",
 * then the picture, which main.c puts there. */
static void draw_egg(const struct ui *u)
{
	static const char *const say[EGG_COUNT] = {
		"", "We will turn the world up, up, down, down, left, right, left, right, x & o.\n"
		"together", "I am liquid same. and so are you"
	};
	int x = EGG_PIC_X(fw, side) - 140, y = LIST, i, j, k = x + 8 + 74 * u->egg_volume / 100;

	paragraph(LEFT, LIST + (WIDE ? 24 : 0), x - 92 - LEFT, GOLD, say[u->egg]);
	text(x - 38, y - 3, NORMAL, TEXT, TRIANGLE);
	button(x, y, ACCENT, SELECT == 0x00BFFF ? 0xFF69B4 : 0xB22222, u->egg_muted ? "Unmute" : "Mute");
	text(x - 38, y + 31, NORMAL, TEXT, L2);
	text(x + 94, y + 31, NORMAL, TEXT, R2);
	rect(x, y + 41, 90, 14, ACCENT);
	rect(x + 1, y + 42, 88, 12, 0x1A1A1A);
	for (j = -8; j <= 8; j++)
		for (i = -8; i <= 8; i++)
			if (i * i + j * j <= 68)
				rect(k + i, y + 48 + j, 1, 1, ACCENT);
	text(x - 82, y + 70, SMALL, TEXT, "SELECT");
	button(x, y + 68, 0x666666, 0x888888, "Exit");
}

static const char *music_hint(const struct ui *u)
{
	if (u->egg)
		return u->egg_muted ? TRIANGLE " Unmute   " : TRIANGLE " Mute   ";
	return u->music < 0 ? "" : u->music ? TRIANGLE " Music off   " : TRIANGLE " Music on   ";
}

void ui_draw(const struct ui *u, unsigned int *canvas, int width, int margin)
{
	static const char *const names[ROW_COUNT] = {
		"Mode", "Part", "Color", "Red", "Green", "Blue", "Brightness", "Speed"
	};
	static const unsigned int bar[] = { 0xFF5050, 0x40E040, 0x60A0FF };
	char s[96];
	int row, y, v, max, i, w, sel, pitch = 50;

	fb = canvas;
	fw = width;
	side = margin;
	th = &themes[u->egg];
	band = u->egg && !u->credits;
	draw_card(u, u->credits ? "Credits" : u->headset ? u->headset->name : "No headset");
	if (u->credits) {
		draw_credits();
		return;
	}
	if (band)
		draw_egg(u);
	if (!u->headset) {
		box(LEFT, ROWS, WIDTH, 130);
		text(LEFT + 24, ROWS + 20, NORMAL, TEXT, "No supported headset connected.");
		text(LEFT + 24, ROWS + 70, NORMAL, TEXT, "Plug it into a USB port of the PS3.");
		text(LEFT, MESSAGE, NORMAL, WARN, u->error ? u->error : "");
		i = text(LEFT, HELP, NORMAL, TEXT, music_hint(u));
		text(i, HELP, NORMAL, TEXT, CIRCLE " Credits");
		return;
	}
	swatches(u, &u->rec, LEFT + WIDTH, TOP, 40, WIDE ? 500 : 340, u->slot);
	if (u->menu >= 0) {
		draw_presets(u);
		return;
	}
	y = ROWS;
	if (band) {                          /* at most 8 rows in 302 lines */
		for (row = v = 0; row < ROW_COUNT; row++)
			v += row_shown(u, row);
		pitch = v > 7 ? 37 : 43;
		y -= (50 - pitch) / 2;       /* the rows' text and bars stay in the middle */
	}
	for (row = 0; row < ROW_COUNT; row++) {
		if (!row_shown(u, row))
			continue;
		sel = row == u->row;
		rect(LEFT, y + (50 - pitch) / 2, WIDTH, pitch - (band ? 3 : 5), sel ? SELECT : PANEL);
		text(LEFT + 24, y + 6, NORMAL, TEXT, row == ROW_SLOT && u->rec.mode != MODE_STATIC ?
		     "Color number" : names[row]);
		if (row <= ROW_COLOR) {
			if (row == ROW_MODE)
				snprintf(s, sizeof(s), "%s", mode_names[u->rec.mode]);
			else if (row == ROW_SLOT)
				slot_name(u, u->slot, s, sizeof(s));
			else
				snprintf(s, sizeof(s), "%s",
				         named(u) < 0 ? "Custom" : palette[named(u)].name);
			if (sel)
				text(VALUE - 34, y + 6, NORMAL, TEXT, "<");
			i = text(VALUE, y + 6, NORMAL, TEXT, s);
			if (sel)
				text(i + 12, y + 6, NORMAL, TEXT, ">");
		} else {
			v = row == ROW_BRIGHT ? u->rec.bright : row == ROW_SPEED ? u->rec.speed :
			    u->rec.color[slot(u)][row - ROW_R];
			max = row == ROW_SPEED ? 10 : 255;
			w = LEFT + WIDTH - 146 - VALUE;
			rect(VALUE, y + 12, w, 22, DARK);
			rect(VALUE + 4, y + 16, (w - 8) * v / max, 14,
			     row < ROW_BRIGHT ? bar[row - ROW_R] : GOLD);
			if (row == ROW_BRIGHT)
				snprintf(s, sizeof(s), "%d %%", (v * 100 + 127) / 255);
			else
				snprintf(s, sizeof(s), "%d", v);
			text(LEFT + WIDTH - 122, y + 6, NORMAL, TEXT, s);
		}
		y += pitch;
	}
	if (u->error)
		text(LEFT, MESSAGE, NORMAL, WARN, u->error);
	else if (u->state == UI_CHANGED)
		text(LEFT, MESSAGE, NORMAL, WARN, "Not saved yet. Press " CROSS " to apply and save.");
	else if (u->state == UI_SAVED)
		text(LEFT, MESSAGE, NORMAL, ACCENT, "Applied and saved.");
	else if (u->rec.mode == MODE_DEFAULT)
		text(LEFT, MESSAGE, NORMAL, WARN, "Choose a lighting mode with " SIDEWAYS);
	else if (u->row >= ROW_R)
		text(LEFT, MESSAGE, NORMAL, TEXT, L1 " " R1 " change it faster.");
	snprintf(s, sizeof(s), "%s" CROSS " Save   " SQUARE " Presets   %s" CIRCLE " Credits",
	         WIDE ? SIDEWAYS " Change   " : "", music_hint(u));
	text(LEFT, HELP, NORMAL, TEXT, s);
}
