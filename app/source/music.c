/*
 * HeadsetRGB - background music from a WAV file, looped; the keys' sounds.
 *
 * The file is held in memory (read by the thread, the screen does not wait),
 * so the loop has no gap and playing needs no disk. 16 bit PCM, mono or
 * stereo, any usual rate: resampled to the port's 48 kHz.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <stdlib.h>
#include <string.h>

#include <audio/audio.h>
#include <sys/event_queue.h>
#include <sys/file.h>
#include <sys/thread.h>

#include "music.h"

#define FADE     (1.0f / 12000)          /* per sample: 0.25 s to full volume */
#define INTRO    (1.0f / (4 * 48000))    /* the app's start: 4 s */
#define SOUND_VOLUME 0.3f               /* with the music below full scale */
#define CUT      (1.0f / 240)            /* 5 ms: a sound ends for the next one */
#define MAX_SIZE (100 * 1024 * 1024)     /* 9 minutes of 48 kHz stereo */
#define CHUNK    (1024 * 1024)

static u8 *s_pcm;
static u32 s_size, s_frames, s_channels;
static u32 s_pos, s_frac, s_step, s_frac_step;   /* frame + fraction / 2^32 */
static float s_gain, s_volume, s_intro;
static volatile int s_play, s_end, s_next = -1;   /* s_next: the sound to start */
static u32 s_sound, s_sound_end;                  /* its next sample; its end */
static float s_sound_gain;
static int s_running;
static s32 s_fd;
static sys_ppu_thread_t s_thread;

/* sounds.dat, big endian: where each sound starts and the last one ends (in
 * samples), then their 16 bit mono samples at 48 kHz */
extern const u8 sounds_bin[];

static u32 le16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 le32(const u8 *p) { return le16(p) | le16(p + 2) << 16; }

/* the file's position is at its samples afterwards */
static const char *wav_open(void)
{
	u8 b[24];
	u64 n, off = 12, pos;
	u32 size, rate = 0;

	if (sysLv2FsRead(s_fd, b, 12, &n) != 0 || n != 12 || memcmp(b, "RIFF", 4) ||
	    memcmp(b + 8, "WAVE", 4))
		return "The music file is not a WAV file.";
	for (;;) {
		if (sysLv2FsLSeek64(s_fd, off, SEEK_SET, &pos) != 0 ||
		    sysLv2FsRead(s_fd, b, 8, &n) != 0 || n != 8)
			return "The music file has no sound in it.";
		size = le32(b + 4);
		if (!memcmp(b, "data", 4))
			break;
		if (!memcmp(b, "fmt ", 4)) {
			if (size < 16 || sysLv2FsRead(s_fd, b, 16, &n) != 0 || n != 16)
				return "The music file is damaged.";
			s_channels = le16(b + 2);
			rate = le32(b + 4);
			if ((le16(b) != 1 && le16(b) != 0xFFFE) || le16(b + 14) != 16 ||
			    s_channels < 1 || s_channels > 2 || rate < 8000 || rate > 96000)
				return "The music must be WAV, 16 bit, mono or stereo.";
		}
		off += 8 + (u64)size + (size & 1);
	}
	if (!rate)
		return "The music file is damaged.";
	if (size > MAX_SIZE)
		return "The music file is too large (100 MB at most).";
	s_size = size;
	s_step = rate / 48000;
	s_frac_step = (u32)(((u64)(rate % 48000) << 32) / 48000);
	return NULL;
}

static float sample(u32 frame, u32 channel)
{
	const u8 *p = s_pcm + (frame * s_channels + (s_channels > 1 ? channel : 0)) * 2;

	return (s16)le16(p) * (1.0f / 32768);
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
			if (s_sound >= s_sound_end || s_sound_gain <= 0) {
				s_sound = sound_start(next);
				s_sound_end = sound_start(next + 1);
				s_sound_gain = SOUND_VOLUME;
				s_next = -1;
			}
		}
		if (s_sound >= s_sound_end)
			continue;
		out[0] += pcm[s_sound] * (1.0f / 32768) * s_sound_gain;
		out[1] += pcm[s_sound] * (1.0f / 32768) * s_sound_gain;
		s_sound++;
	}
}

/* one block; the music stands still while it is silent */
static void mix(float *out)
{
	float goal = s_play && !s_end && s_frames > 1 ? s_volume : 0, f;
	u32 i, c, next;

	for (i = 0; i < AUDIO_BLOCK_SAMPLES; i++, out += 2) {
		if (s_gain < goal)
			s_gain = s_gain + FADE < goal ? s_gain + FADE : goal;
		else if (s_gain > goal)
			s_gain = s_gain - FADE > goal ? s_gain - FADE : goal;
		if (s_gain == 0) {
			out[0] = out[1] = 0;
			continue;
		}
		next = s_pos + 1 < s_frames ? s_pos + 1 : 0;
		f = s_frac * (1.0f / 4294967296.0f);
		for (c = 0; c < 2; c++)
			out[c] = (sample(s_pos, c) * (1 - f) + sample(next, c) * f) *
			         s_gain * s_intro * s_intro;
		s_intro = s_intro + INTRO < 1 ? s_intro + INTRO : 1;
		s_frac += s_frac_step;
		s_pos += s_step + (s_frac < s_frac_step);
		if (s_pos >= s_frames)
			s_pos -= s_frames;
	}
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
			while (!s_end || s_gain > 0 || s_sound < s_sound_end) {
				if (sysEventQueueReceive(queue, &event, 100000) != 0 && s_end)
					break;
				for (; block != *read; block = (block + 1) % AUDIO_BLOCK_8) {
					out = (float *)(u64)cfg.audioDataStart +
					      block * 2 * AUDIO_BLOCK_SAMPLES;
					mix(out);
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

static void music_thread(void *arg)
{
	u32 have = 0;
	u64 n = 1;

	(void)arg;
	while (s_pcm && !s_end && have < s_size && n > 0) {
		n = s_size - have < CHUNK ? s_size - have : CHUNK;
		if (sysLv2FsRead(s_fd, s_pcm + have, n, &n) != 0)
			break;
		have += (u32)n;
	}
	if (s_pcm) {
		sysLv2FsClose(s_fd);
		s_frames = have / (2 * s_channels);   /* what is there of a cut file */
	}
	if (!s_end)
		play();
	sysThreadExit(0);
}

/* the music file opened and its memory taken: the thread reads it */
static const char *music_open(void)
{
	const char *error;

	s_volume = 0.5f;                     /* a usual, loud recording */
	if (sysLv2FsOpen(MUSIC_OWN, SYS_O_RDONLY, &s_fd, 0, NULL, 0) != 0) {
		s_volume = 0.44f;            /* ours: rms -26 dB behind the sounds */
		if (sysLv2FsOpen(MUSIC_FILE, SYS_O_RDONLY, &s_fd, 0, NULL, 0) != 0)
			return "The music file is missing: install the app again.";
	}
	error = wav_open();
	if (!error) {
		s_pcm = malloc(s_size);
		if (s_pcm)
			return NULL;
		error = "Not enough memory for the music file.";
	}
	sysLv2FsClose(s_fd);
	return error;
}

const char *music_start(int play)
{
	const char *error = music_open();

	s_play = play;
	s_intro = play ? 0 : 1;              /* turned on later: the short fade */
	s_running = sysThreadCreate(&s_thread, music_thread, NULL, 500, 0x4000,
	                            THREAD_JOINABLE, (char *)"music") == 0;
	if (s_running || error)
		return error;
	sysLv2FsClose(s_fd);
	free(s_pcm);
	s_pcm = NULL;
	return "The music could not be started.";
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

	if (!s_running)
		return;
	s_end = 1;
	sysThreadJoin(s_thread, &ret);
	free(s_pcm);
	s_pcm = NULL;
}
