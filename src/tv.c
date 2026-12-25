/*
 * PS3-Headset-Output - the TV is silent while a headset plays the sound.
 *
 * The audio service always plays its main mix on the TV too and has no
 * setting against it. VSH can mute the console's audio outputs themselves
 * (HDMI, analog, optical), past the service, so the headset keeps its sound:
 * its library "sdk" exports the function (NID 0x5C306D39, logged as
 * avset_setaudiomute; 4.84: 0x5E14AC), (list, count) with 5 bytes per
 * output: the output, 3 unused, 1 = muted. It has its own lock. It is only
 * called once a headset plays, long after VSH has set the outputs up.
 *
 * VSH takes the mute away when it sets the outputs up again (a game's start,
 * another resolution), so it is sent again every AGAIN steps. The call waits
 * for the output's answer, about 3 s at worst: it has its own thread.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <sys/ppu_thread.h>
#include <sys/timer.h>

#include "plugin.h"

#define NID_SET_AUDIO_MUTE 0x5C306D39u
#define STEP_MS 50
#define AGAIN   10

static const uint8_t s_outputs[] = { 0x00, 0x10, 0x20, 0x21 };  /* HDMI, analog, optical */
static int (*s_set)(const uint8_t *list, uint32_t count);
static sys_ppu_thread_t s_thread = (sys_ppu_thread_t)-1;
static volatile int s_run;

static int tv_mute(int on)
{
	uint8_t list[5 * sizeof(s_outputs)] = { 0 };
	unsigned int i;

	for (i = 0; i < sizeof(s_outputs); i++) {
		list[5 * i] = s_outputs[i];
		list[5 * i + 4] = (uint8_t)on;
	}
	return s_set(list, sizeof(s_outputs));
}

static void tv_thread(uint64_t arg)
{
	int muted = 0, wait = 0, on, r, last = 0;

	(void)arg;
	while (s_run) {
		on = headset_connected();
		if (on != muted || (on && ++wait >= AGAIN)) {
			r = tv_mute(on);
			if (on != muted || r != last)
				hs_log_hex(on ? "tv_off" : "tv_on", (uint32_t)r);
			last = r;
			muted = on;
			wait = 0;
		}
		sys_timer_usleep(STEP_MS * 1000);
	}
	if (muted)
		tv_mute(0);
	sys_ppu_thread_exit(0);
}

void tv_init(void)
{
	s_set = (int (*)(const uint8_t *, uint32_t))vsh_import("sdk", NID_SET_AUDIO_MUTE);
	if (!s_set) {
		hs_log("tv_unsupported_firmware");
		return;
	}
	s_run = 1;
	if (sys_ppu_thread_create(&s_thread, tv_thread, 0, 1000, 0x2000,
	                          SYS_PPU_THREAD_CREATE_JOINABLE, "headset_tv") != 0) {
		s_run = 0;
		s_thread = (sys_ppu_thread_t)-1;
		hs_log("tv_FAIL");
	}
}

void tv_shutdown(void)
{
	uint64_t code;

	if (s_thread == (sys_ppu_thread_t)-1)
		return;
	s_run = 0;
	sys_ppu_thread_join(s_thread, &code);
	s_thread = (sys_ppu_thread_t)-1;
}
