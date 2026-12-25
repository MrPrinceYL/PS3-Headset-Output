/*
 * HeadsetRGB - the settings screen, drawn into an xRGB canvas of 720
 * lines: 1280 wide, 960 on a 4:3 screen (square pixels on both).
 * Licensed under GPLv2 - see LICENSE.
 */
#ifndef UI_H
#define UI_H

#include "headsets.h"

#define UI_W 1280
#define UI_W_43 960
#define UI_H_ 720

enum { KEY_UP = 1, KEY_DOWN = 2, KEY_LEFT = 4, KEY_RIGHT = 8, KEY_L1 = 16, KEY_R1 = 32,
       KEY_CROSS = 64, KEY_SQUARE = 128, KEY_TRIANGLE = 256,
       KEY_L2 = 512, KEY_R2 = 1024, KEY_SELECT = 2048 };

/* the modes of mr-prince.com's Konami code (tools/make_egg.py) */
enum { EGG_NONE, EGG_PSYCHO, EGG_LIQUID, EGG_COUNT };

#define PRESETS 5                        /* for each headset */

struct ui {
	const struct headset *headset;   /* NULL: none connected */
	struct rgb_rec rec;              /* its settings (and reports) */
	int row, slot;                   /* slot: the colour edited, -1 = all */
	enum { UI_SAME, UI_CHANGED, UI_SAVED } state;   /* against the file */
	int music;                       /* 1 playing, 0 paused, -1 = no music file */
	int credits;                     /* 1: shown over everything */
	int menu;                        /* the preset list: line selected, -1 = closed */
	int confirm;                     /* the key pressed once on a used preset, or 0 */
	int done;                        /* the key that just saved or deleted it, or 0 */
	const struct rgb_rec *preset[PRESETS];   /* NULL: empty */
	const char *error;
	int egg;                         /* EGG_PSYCHO, EGG_LIQUID or EGG_NONE */
	int egg_muted, egg_volume;       /* its music: 0..100 */
	const unsigned char *egg_logo;   /* NULL: the usual one */
};

/* the headset changed: its record, or a fresh one */
void ui_headset(struct ui *u, const struct headset *h, const struct rgb_rec *rec);
/* one key press (step: how far left/right goes); 1 when a setting changed */
int ui_key(struct ui *u, int key, int step);
/* art.dat: the stars (4 frames of STARS x STARS grey bytes), then the logo */
#define STARS 200
extern const unsigned char art_bin[];

/* The picture is the card at CARD_X, CARD_Y (as far from the other sides);
 * around it are the stars. margin: left and right, what a TV hides there. */
#define CARD_X(margin) ((margin) - 24)
#define CARD_Y 52
/* the egg's picture, EGG_PIC wide and high; its place is left free */
#define EGG_PIC 96
#define EGG_PIC_X(width, margin) ((width) - (margin) - EGG_PIC)
#define EGG_PIC_Y 170
void ui_draw(const struct ui *u, unsigned int *canvas, int width, int margin);

#endif
