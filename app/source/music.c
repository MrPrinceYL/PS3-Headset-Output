/*
 * HeadsetRGB - background music from WAV files, looped; the keys' sounds.
 *
 * A file is held in memory (read by the thread, the screen does not wait),
 * so the loop has no gap and playing needs no disk. 16 bit PCM, mono or
 * stereo, any usual rate: resampled to the port's 48 kHz. The egg's music is
 * MP3, decoded while it plays.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <audio/audio.h>
#include <sys/event_queue.h>
#include <sys/file.h>
#include <sys/thread.h>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_FLOAT_OUTPUT
#include "minimp3.h"                     /* github.com/lieff/minimp3, CC0 */
#include "music.h"
#include "ui.h"

#define FADE     (1.0f / 12000)          /* per sample: 0.25 s to full volume */
#define INTRO    (1.0f / (4 * 48000))    /* the app's start: 4 s */
#define SOUND_VOLUME 0.3f               /* with the music below full scale */
#define CUT      (1.0f / 240)            /* 5 ms: a sound ends for the next one */
#define MAX_SIZE (100 * 1024 * 1024)     /* 9 minutes of 48 kHz stereo */
#define CHUNK    (1024 * 1024)

/* The egg's music, NAME.mus (tools/make_egg.py): "EGGM", then big endian how
 * many samples of its MP3 to leave out at the start and how many to play, then
 * the MP3: 44.1 kHz, stereo. 160 samples of the port are 147 of it: each is
 * made of the TAPS around it by the filter of its phase. */
#define TAPS     24
#define PHASES   160
#define PHASE_STEP 147
#define MUS_HEAD 12
struct mp3 {
	mp3dec_t dec;
	u32 at, skip, total, done;       /* the next byte; samples */
	u32 pos, have, phase;            /* in pcm; the first one of the TAPS */
	float pcm[2 * TAPS + MINIMP3_MAX_SAMPLES_PER_FRAME];
};
static float s_filter[PHASES][TAPS];

/* A music file in memory. Each has a thread that reads it; the first one's then
 * plays them all. */
static struct track {
	u8 *pcm;                         /* or the .mus file */
	struct mp3 *mp3;                 /* NULL: WAV */
	u32 size, channels;
	volatile u32 frames;             /* 0: not read yet */
	u32 pos, frac, step, frac_step;  /* frame + fraction / 2^32 */
	float gain;
	s32 fd;
	int running;
	sys_ppu_thread_t thread;
} s_tracks[EGG_COUNT];                   /* [EGG_NONE] is the app's music */

static float s_volume, s_intro;
static volatile int s_play, s_end, s_next = -1;   /* s_next: the sound to start */
static const s16 *s_sound;                        /* its next sample */
static u32 s_sound_left;
static float s_sound_gain;

#define EGG_SOUND_VOLUME 0.5f            /* as on the site */
#define EGG_WAIT     48000               /* samples until its music */
static volatile int s_egg;
static volatile float s_egg_volume;
static const s16 *s_egg_sound;
static u32 s_egg_samples;

/* sounds.dat, big endian: where each sound starts and the last one ends (in
 * samples), then their 16 bit mono samples at 48 kHz */
extern const u8 sounds_bin[];

static u32 le16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 le32(const u8 *p) { return le16(p) | le16(p + 2) << 16; }

/* the file's position is at its samples afterwards */
static const char *wav_open(struct track *t)
{
	u8 b[24];
	u64 n, off = 12, pos;
	u32 size, rate = 0;

	if (sysLv2FsRead(t->fd, b, 12, &n) != 0 || n != 12 || memcmp(b, "RIFF", 4) ||
	    memcmp(b + 8, "WAVE", 4))
		return "The music file is not a WAV file.";
	for (;;) {
		if (sysLv2FsLSeek64(t->fd, off, SEEK_SET, &pos) != 0 ||
		    sysLv2FsRead(t->fd, b, 8, &n) != 0 || n != 8)
			return "The music file has no sound in it.";
		size = le32(b + 4);
		if (!memcmp(b, "data", 4))
			break;
		if (!memcmp(b, "fmt ", 4)) {
			if (size < 16 || sysLv2FsRead(t->fd, b, 16, &n) != 0 || n != 16)
				return "The music file is damaged.";
			t->channels = le16(b + 2);
			rate = le32(b + 4);
			if ((le16(b) != 1 && le16(b) != 0xFFFE) || le16(b + 14) != 16 ||
			    t->channels < 1 || t->channels > 2 || rate < 8000 || rate > 96000)
				return "The music must be WAV, 16 bit, mono or stereo.";
		}
		off += 8 + (u64)size + (size & 1);
	}
	if (!rate)
		return "The music file is damaged.";
	if (size > MAX_SIZE)
		return "The music file is too large (100 MB at most).";
	t->size = size;
	t->step = rate / 48000;
	t->frac_step = (u32)(((u64)(rate % 48000) << 32) / 48000);
	return NULL;
}

static float sample(const struct track *t, u32 frame, u32 channel)
{
	const u8 *p = t->pcm + (frame * t->channels + (t->channels > 1 ? channel : 0)) * 2;

	return (s16)le16(p) * (1.0f / 32768);
}

static u32 be32(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static void mp3_rewind(struct mp3 *m)
{
	mp3dec_init(&m->dec);
	m->at = MUS_HEAD;
	m->done = 0;
}

/* from the start, with silence before it */
static void mp3_start(struct mp3 *m)
{
	mp3_rewind(m);
	memset(m->pcm, 0, sizeof(m->pcm));
	m->have = TAPS - 1;
	m->pos = m->phase = 0;
}

/* The next samples after the TAPS - 1 last ones; after the last of the file its
 * first ones, without a gap. 0: there is no music in it. */
static int mp3_more(struct mp3 *m, const u8 *file, u32 size)
{
	mp3dec_frame_info_t info;
	float *out = m->pcm + 2 * (TAPS - 1);
	u32 n, first, end = m->skip + m->total;
	int again = 0;

	memmove(m->pcm, m->pcm + 2 * m->pos, (m->have - m->pos) * 2 * sizeof(float));
	m->have -= m->pos;
	m->pos = 0;
	for (;;) {
		if (m->done >= end || m->at >= size) {
			if (again++)
				return 0;
			mp3_rewind(m);
		}
		n = mp3dec_decode_frame(&m->dec, file + m->at, size - m->at, out, &info);
		m->at = info.frame_bytes ? m->at + info.frame_bytes : size;
		if (!n || info.channels != 2)
			continue;
		first = m->done < m->skip ? m->skip - m->done : 0;
		m->done += n;
		if (m->done > end)
			n -= m->done - end;
		if (first >= n)
			continue;
		memmove(out, out + 2 * first, (n - first) * 2 * sizeof(float));
		m->have += n - first;
		return 1;
	}
}

static void mp3_filter(void)
{
	const float pi = 3.14159265f;
	float x, w, sum;
	int p, k;

	for (p = 0; p < PHASES; p++) {
		for (k = 0, sum = 0; k < TAPS; k++) {
			x = k - (TAPS / 2 - 1) - (float)p / PHASES;
			w = 0.42f + 0.5f * cosf(2 * pi * x / TAPS) + 0.08f * cosf(4 * pi * x / TAPS);
			s_filter[p][k] = fabsf(x) < 1e-6f ? 1 : sinf(pi * x) / (pi * x) * w;
			sum += s_filter[p][k];
		}
		for (k = 0; k < TAPS; k++)
			s_filter[p][k] /= sum;
	}
}

static u32 sound_start(int i)
{
	return ((const u32 *)sounds_bin)[i];
}

/* the keys' sound added to a block of music; a new one ends the old one */
static void mix_sound(float *out)
{
	const s16 *pcm = (const s16 *)(sounds_bin + 4 * (SOUND_COUNT + 1));
	u32 i;
	int next;

	for (i = 0; i < AUDIO_BLOCK_SAMPLES; i++, out += 2) {
		next = s_next;
		if (next >= 0) {
			s_sound_gain -= CUT;
			if (!s_sound_left || s_sound_gain <= 0) {
				s_sound = pcm + sound_start(next);
				s_sound_left = sound_start(next + 1) - sound_start(next);
				s_sound_gain = SOUND_VOLUME;
				s_next = -1;
			}
		}
		if (!s_sound_left)
			continue;
		out[0] += *s_sound * (1.0f / 32768) * s_sound_gain;
		out[1] += *s_sound * (1.0f / 32768) * s_sound_gain;
		s_sound++;
		s_sound_left--;
	}
}

/* the track's next sample for the port */
static void wav_next(struct track *t, float *v)
{
	u32 next = t->pos + 1 < t->frames ? t->pos + 1 : 0, c;
	float f = t->frac * (1.0f / 4294967296.0f);

	for (c = 0; c < 2; c++)
		v[c] = sample(t, t->pos, c) * (1 - f) + sample(t, next, c) * f;
	t->frac += t->frac_step;
	t->pos += t->step + (t->frac < t->frac_step);
	if (t->pos >= t->frames)
		t->pos -= t->frames;
}

static void mp3_next(struct track *t, float *v)
{
	struct mp3 *m = t->mp3;
	const float *in, *h = s_filter[m->phase];
	int k;

	v[0] = v[1] = 0;
	if (m->pos + TAPS > m->have && !mp3_more(m, t->pcm, t->size)) {
		t->frames = 0;
		return;
	}
	in = m->pcm + 2 * m->pos;
	for (k = 0; k < TAPS; k++) {
		v[0] += in[2 * k] * h[k];
		v[1] += in[2 * k + 1] * h[k];
	}
	m->phase += PHASE_STEP;
	if (m->phase >= PHASES) {
		m->phase -= PHASES;
		m->pos++;
	}
}

/* one block added, its volume going to goal by fade a sample; the track stands
 * still while it is silent */
static void mix(struct track *t, float goal, float fade, float *out)
{
	float v[2], level;
	u32 i;

	if (t->frames < 2) {
		t->gain = 0;
		return;
	}
	for (i = 0; i < AUDIO_BLOCK_SAMPLES; i++, out += 2) {
		if (t->gain < goal)
			t->gain = t->gain + fade < goal ? t->gain + fade : goal;
		else if (t->gain > goal)
			t->gain = t->gain - fade > goal ? t->gain - fade : goal;
		if (t->gain == 0)
			continue;
		level = t->gain;
		if (t == s_tracks) {
			level *= s_intro * s_intro;
			s_intro = s_intro + INTRO < 1 ? s_intro + INTRO : 1;
		}
		if (t->mp3)
			mp3_next(t, v);
		else
			wav_next(t, v);
		out[0] += v[0] * level;
		out[1] += v[1] * level;
	}
}

/* one block of all the music and the egg's sound; 1 while something is heard */
static int mix_music(float *out)
{
	static int last;
	static u32 wait, left;
	static const s16 *sound;
	int egg = s_egg, i, on = 0;

	memset(out, 0, 2 * AUDIO_BLOCK_SAMPLES * sizeof(*out));
	if (egg != last) {
		last = egg;
		wait = EGG_WAIT;
		sound = s_egg_sound;
		left = s_egg_samples;
		if (egg && s_tracks[egg].mp3)
			mp3_start(s_tracks[egg].mp3);
	}
	for (i = 0; i < AUDIO_BLOCK_SAMPLES && left; i++, left--, sound++) {
		out[2 * i] = *sound * (EGG_SOUND_VOLUME / 32768);
		out[2 * i + 1] = out[2 * i];
	}
	mix(&s_tracks[EGG_NONE], s_play && !s_end && !egg ? s_volume : 0, FADE, out);
	for (i = EGG_NONE + 1; i < EGG_COUNT; i++)
		mix(&s_tracks[i], i == egg && !wait && !s_end ? s_egg_volume : 0, CUT, out);
	wait = wait > AUDIO_BLOCK_SAMPLES ? wait - AUDIO_BLOCK_SAMPLES : 0;
	for (i = 0; i < EGG_COUNT; i++)
		on |= s_tracks[i].gain > 0;
	return on || left;
}

static void play(void)
{
	audioPortParam param;
	audioPortConfig cfg;
	sys_event_queue_t queue;
	sys_ipc_key_t key;
	sys_event_t event;
	volatile u64 *read;
	u32 port, block;
	int on = 0;
	float *out;

	if (audioInit() != 0)
		return;
	memset(&param, 0, sizeof(param));
	param.numChannels = AUDIO_PORT_2CH;
	param.numBlocks = AUDIO_BLOCK_8;
	param.level = 1;
	if (audioPortOpen(&param, &port) != 0) {
		audioQuit();
		return;
	}
	if (audioGetPortConfig(port, &cfg) == 0 && audioCreateNotifyEventQueue(&queue, &key) == 0) {
		audioSetNotifyEventQueue(key);
		memset((void *)(u64)cfg.audioDataStart, 0, cfg.portSize);
		if (audioPortStart(port) == 0) {
			read = (volatile u64 *)(u64)cfg.readIndex;
			block = (u32)(*read + 1) % AUDIO_BLOCK_8;
			s_next = -1;             /* pressed while the file was read */
			while (!s_end || on || s_sound_left) {
				if (sysEventQueueReceive(queue, &event, 100000) != 0 && s_end)
					break;
				for (; block != *read; block = (block + 1) % AUDIO_BLOCK_8) {
					out = (float *)(u64)cfg.audioDataStart +
					      block * 2 * AUDIO_BLOCK_SAMPLES;
					on = mix_music(out);
					mix_sound(out);
				}
			}
			audioPortStop(port);
		}
		audioRemoveNotifyEventQueue(key);
		sysEventQueueDestroy(queue, 0);
	}
	audioPortClose(port);
	audioQuit();
}

static void track_thread(void *arg)
{
	struct track *t = arg;
	u32 have = 0;
	u64 n = 1;

	while (t->pcm && !s_end && have < t->size && n > 0) {
		n = t->size - have < CHUNK ? t->size - have : CHUNK;
		if (sysLv2FsRead(t->fd, t->pcm + have, n, &n) != 0)
			break;
		have += (u32)n;
	}
	if (t->pcm) {
		sysLv2FsClose(t->fd);
		__asm__ volatile("sync");
		if (!t->mp3)                 /* what is there of a cut file */
			t->frames = have / (2 * t->channels);
		else if (have == t->size && !memcmp(t->pcm, "EGGM", 4)) {
			t->mp3->skip = be32(t->pcm + 4);
			t->mp3->total = be32(t->pcm + 8);
			mp3_start(t->mp3);
			__asm__ volatile("sync");
			t->frames = t->mp3->total;
		}
	}
	if (t == s_tracks && !s_end)
		play();
	sysThreadExit(0);
}

/* the file opened and its memory taken: the thread reads it */
static const char *track_open(struct track *t, const char *path)
{
	const char *error;

	if (sysLv2FsOpen(path, SYS_O_RDONLY, &t->fd, 0, NULL, 0) != 0)
		return "The music file is missing: install the app again.";
	error = wav_open(t);
	if (!error) {
		t->pcm = malloc(t->size);
		if (t->pcm)
			return NULL;
		error = "Not enough memory for the music file.";
	}
	sysLv2FsClose(t->fd);
	return error;
}

/* the same for the egg's music */
static int mus_open(struct track *t, const char *path)
{
	sysFSStat st;

	if (sysLv2FsStat(path, &st) != 0 || st.st_size <= MUS_HEAD || st.st_size > MAX_SIZE)
		return 0;
	if (!s_filter[0][TAPS / 2 - 1])
		mp3_filter();
	t->size = st.st_size;
	t->mp3 = malloc(sizeof(*t->mp3));
	t->pcm = malloc(t->size);
	if (t->mp3 && t->pcm && sysLv2FsOpen(path, SYS_O_RDONLY, &t->fd, 0, NULL, 0) == 0)
		return 1;
	free(t->mp3);
	free(t->pcm);
	t->mp3 = NULL;
	t->pcm = NULL;
	return 0;
}

static int track_start(struct track *t)
{
	t->running = sysThreadCreate(&t->thread, track_thread, t, 500, 0x10000,   /* minimp3: 16 KB */
	                             THREAD_JOINABLE, (char *)"music") == 0;
	if (!t->running && t->pcm) {
		sysLv2FsClose(t->fd);
		free(t->pcm);
		t->pcm = NULL;
	}
	return t->running;
}

const char *music_start(int play)
{
	const char *error;
	sysFSStat st;

	s_volume = 0.5f;                     /* a usual, loud recording */
	if (sysLv2FsStat(MUSIC_OWN, &st) == 0) {
		error = track_open(s_tracks, MUSIC_OWN);
	} else {
		s_volume = 0.44f;            /* ours: rms -26 dB behind the sounds */
		error = track_open(s_tracks, MUSIC_FILE);
	}
	s_play = play;
	s_intro = play ? 0 : 1;              /* turned on later: the short fade */
	if (track_start(s_tracks) || error)
		return error;
	return "The music could not be started.";
}

/* its file is read at the first time and kept */
void music_egg(int egg, const s16 *sound, u32 n)
{
	static const char *const path[EGG_COUNT] = { NULL, EGG_DIR "psycho.mus", EGG_DIR "liquid.mus" };

	s_egg_sound = sound;
	s_egg_samples = n;
	__asm__ volatile("sync");
	s_egg = egg;
	if (egg && !s_tracks[egg].running && mus_open(&s_tracks[egg], path[egg]))
		track_start(&s_tracks[egg]);
}

void music_egg_volume(float volume)
{
	s_egg_volume = volume;
}

void music_play(int play)
{
	s_play = play;
}

void sound_play(int sound)
{
	s_next = sound;
}

void music_stop(void)
{
	u64 ret;
	int i;

	s_end = 1;
	for (i = 0; i < EGG_COUNT; i++)      /* the first one plays the others */
		if (s_tracks[i].running)
			sysThreadJoin(s_tracks[i].thread, &ret);
	for (i = 0; i < EGG_COUNT; i++) {
		free(s_tracks[i].pcm);
		free(s_tracks[i].mp3);
		s_tracks[i].pcm = NULL;
		s_tracks[i].mp3 = NULL;
	}
}
