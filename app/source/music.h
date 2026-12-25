/*
 * HeadsetRGB - background music, looped: the package's track or the
 * user's own WAV file; the keys' sounds.
 * Licensed under GPLv2 - see LICENSE.
 */
#ifndef MUSIC_H
#define MUSIC_H

#include <ppu-types.h>

#define MUSIC_OWN  "/dev_hdd0/tmp/headset_rgb_music.wav"      /* played instead, if there */
#define MUSIC_FILE "/dev_hdd0/game/HSETRGB00/USRDIR/music.wav"

enum { SOUND_CLICK, SOUND_CORRECT, SOUND_WRONG, SOUND_ERROR, SOUND_COUNT };

#define EGG_DIR    "/dev_hdd0/game/HSETRGB00/USRDIR/egg/"   /* not in every package */

/* Starts the playing thread; NULL or what is wrong with the music (the sounds
 * play without it). */
const char *music_start(int play);
void music_play(int play);               /* fades in / out; pauses in place */
void music_stop(void);                   /* fades out and ends the thread */
void sound_play(int sound);              /* also while the music is off */

/* The egg (ui.h): its sound (n samples: 48 kHz, mono; they must stay) at once,
 * its music from the start after a second, in place of the other music.
 * EGG_NONE ends it. */
void music_egg(int egg, const short *sound, u32 n);
void music_egg_volume(float volume);     /* 0 pauses it */

#endif
