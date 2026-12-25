/*
 * PS3-Headset-Output - VSH plugin: every sound of the PS3 (XMB, games,
 * videos, apps) in a USB headset, with its own volume wheel. See README.md.
 * Licensed under GPLv2 - see LICENSE.
 */
#include <sys/ppu_thread.h>
#include <sys/prx.h>
#include <sys/syscall.h>
#include <sys/timer.h>

#include "plugin.h"

int hsout_start(uint64_t arg);
int hsout_stop(void);

SYS_MODULE_INFO(HEADSET_OUTPUT, 0, 1, 0);
SYS_MODULE_START(hsout_start);
SYS_MODULE_STOP(hsout_stop);

#define THREAD_PRIO  1000
#define THREAD_STACK 0x4000

static sys_ppu_thread_t s_thread = (sys_ppu_thread_t)-1;
static volatile int     s_running;

static void hsout_thread(uint64_t arg)
{
	(void)arg;
	hs_log_reset();
	hs_log("start");
	headset_init();
	rgb_init();
	tv_init();
	while (s_running) {
		sys_timer_usleep(HSOUT_POLL_MS * 1000);
		headset_poll();
		rgb_tick();
	}
	tv_shutdown();
	rgb_shutdown();
	headset_shutdown();
	hs_log("stop");
	sys_ppu_thread_exit(0);
}

/* the loader expects the start/stop entry to leave through this */
static inline void prx_thread_exit(uint64_t val)
{
	system_call_1(41, val);
}

int hsout_start(uint64_t arg)
{
	(void)arg;
	s_running = 1;
	if (sys_ppu_thread_create(&s_thread, hsout_thread, 0, THREAD_PRIO,
	                          THREAD_STACK, SYS_PPU_THREAD_CREATE_JOINABLE,
	                          "headset_output") != 0) {
		s_running = 0;
		return SYS_PRX_NO_RESIDENT;
	}
	prx_thread_exit(0);
	return SYS_PRX_RESIDENT;
}

static void hsout_stop_thread(uint64_t arg)
{
	uint64_t code;

	(void)arg;
	s_running = 0;
	if (s_thread != (sys_ppu_thread_t)-1)
		sys_ppu_thread_join(s_thread, &code);
	sys_ppu_thread_exit(0);
}

int hsout_stop(void)
{
	sys_ppu_thread_t t;
	uint64_t code;

	if (sys_ppu_thread_create(&t, hsout_stop_thread, 0, THREAD_PRIO,
	                          THREAD_STACK, SYS_PPU_THREAD_CREATE_JOINABLE,
	                          "headset_output_stop") == 0)
		sys_ppu_thread_join(t, &code);
	prx_thread_exit(0);
	return SYS_PRX_STOP_OK;
}
