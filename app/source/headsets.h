/*
 * HeadsetRGB - the headsets and their lighting.
 * Licensed under GPLv2 - see LICENSE.
 */
#ifndef HEADSETS_H
#define HEADSETS_H

#include "rgb_file.h"

enum {
	MODE_DEFAULT,                    /* no record: the headset's own effect */
	MODE_OFF, MODE_STATIC, MODE_BREATHING, MODE_SPECTRUM,
	MODE_ORANGE, MODE_BLUE,
	MODE_COUNT
};

struct headset {
	unsigned short vid, pid;
	unsigned char itf, proto, leds, tid;   /* tid: Razer transaction id */
	const char *name;
	const char *const *zones;        /* names of the colours; NULL: numbered */
};

struct mode_caps {
	int ok, colors, bright, speed;   /* speed: 1..10 */
};

extern const char *const mode_names[MODE_COUNT];

const struct headset *headset_find(unsigned vid, unsigned pid);
struct mode_caps headset_caps(const struct headset *h, int mode);
/* mode, bright, speed and color[] of r into the finished reports */
void headset_build(const struct headset *h, struct rgb_rec *r);

#endif
