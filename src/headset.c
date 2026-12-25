/*
 * PS3-Headset-Output - all system audio in a USB headset, with its volume
 * wheel. Licensed under GPLv2 - see LICENSE.
 *
 * Output
 * ------
 * The audio service (sys_audio.sprx, loaded into the VSH process) can mix
 * the main output into every USB/BT audio device it streams to, besides the
 * TV: its config listener takes setting 0x1000 of service
 * 0x8000000000001020 as that mode (0 off, 1 or 2 on). VSH registers this
 * setting only for Sony's own headsets (VID 12BA, PID 0x30..0x3F); any other
 * headset gets chat audio only. So the plugin registers the setting itself,
 * through the kernel config service VSH uses (sys_config_open /
 * sys_config_register_service), with the record VSH builds: {service,
 * id 0x1000, 0, mode 1, flags 0}. No VSH code is changed. The headset must be
 * the output device in Settings > Accessory Settings > Audio Device Settings.
 *
 * VSH registers mode 0 for the XMB video player (its own record; the newest
 * registration wins) and leaves it there, so the plugin registers its
 * record again whenever the mode reads 0 and the level is not 0.
 *
 * Ports opened with the attribute OUT_SECONDARY go to the headset's chat
 * mix, past the mode and the level, and not to the TV. A libaudio.sprx
 * patched for headset sound (toolbox apps install it) sets that attribute on
 * every port of every game and app. Setting 0x100 = 1 (state + 6) makes the
 * service mix these ports into the main output like any other.
 *
 * Volume
 * ------
 * Levels 0..10, 3 dB a step, 10 = full, 5 at boot. The service scales the
 * main mix of each device by its level byte L (state + 0x33C + index):
 * gain = 10^(0.02 * min(2L - 100, 0)), so 0.8 L - 40 dB, L 50 = unity, L 0
 * = default (also unity). It takes L from setting 0x2000 (record value = L,
 * flags = device number, mapped to the index by state + 0x344); VSH sets it
 * only for the headsets it accepts. An unmapped device number (0xFE) makes
 * the listener write outside the level bytes, so the plugin sends only
 * device numbers the service has mapped, read from its state (aud_state()
 * finds it through the listener's own code, so no address of one firmware is
 * needed); it never unregisters a level record of a device
 * number that is not mapped. The service has no mute (L 1 is -39 dB): level
 * 0 turns the mode off, so no main mix reaches the headset, and level 1
 * turns it on again.
 *
 * Volume keys
 * -----------
 * LV2 attaches every HID Consumer Control interface (a headset's wheel and
 * buttons, a keyboard's media keys) to its media key manager, which keeps up
 * to 8 devices but reads one only after a process opens it with syscall 620
 * (cmd 1, key -> handle). It announces each device as service 0x13 of the
 * kernel config service, with the key as the id: a listener is told the
 * devices already there, then every one that comes or goes. The key holds a
 * running number of LV2's HID layer, not a USB id, so it cannot be worked out.
 * cmd 0 (key -> {u16 vid, u16 pid, ...}) names the device. cmd 3 ({handle,
 * max} -> count, u16
 * usages) then returns the keys held, plus those released since the last
 * call once, so a short press between two polls is not lost; cmd 2 closes.
 * Only the opening process may read; nothing else on the console uses this
 * syscall. Volume Increment 0xE9, Volume Decrement 0xEA and Mute 0xE2 are
 * the standard usages. One notification shows the level once the keys have
 * rested for HS_NOTIFY_IDLE polls: one per notch would queue up, each stays
 * on screen for seconds.
 */

#include <stdint.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/event.h>
#include <sys/prx.h>

#include "plugin.h"

#define SYS_CONFIG_OPEN               516
#define SYS_CONFIG_GET_SERVICE_EVENT  518
#define SYS_CONFIG_ADD_LISTENER       519
#define SYS_CONFIG_REMOVE_LISTENER    520
#define SYS_CONFIG_REGISTER_SERVICE   521
#define SYS_CONFIG_UNREGISTER_SERVICE 522

#define AUDIO_CFG_SERVICE      0x8000000000001020ULL
#define AUDIO_CFG_SECONDARY    0x100ULL    /* 1 = secondary ports in the main mix */
#define AUDIO_CFG_DEVICE_MODE  0x1000ULL
#define AUDIO_CFG_DEVICE_LEVEL 0x2000ULL

/* sys_audio.sprx in the VSH process */
#define AUD_MODULE       "sys_audio_Library"
#define AUD_STATE_LEVEL  0x33C         /* u8[4] per index: level L           */
#define AUD_STATE_DEVMAP 0x344         /* u8[4] per device number: index     */
#define AUD_STATE_MODE   0x36C         /* device mode, 0 = off               */
#define AUD_DEVS         4
#define AUD_MAP          32            /* device numbers in the map          */

#define HS_LEVEL_MAX     10
#define HS_LEVEL_DEF     5
#define HS_NOTIFY_IDLE   70            /* polls (~0.7 s)                     */
#define HS_SLOW_POLLS    64            /* polls (~0.6 s) between rescans     */
#define HS_MODE_RETRY    50            /* polls the listener gets per resend */

/* LV2 media key manager */
#define SYS_MEDIAKEY     620
#define MK_INFO          0
#define MK_OPEN          1
#define MK_CLOSE         2
#define MK_READ          3
#define MK_SERVICE       0x13          /* config service of the devices     */
#define MK_SLOTS         8
#define USAGE_MUTE       0xE2
#define USAGE_VOL_UP     0xE9
#define USAGE_VOL_DOWN   0xEA
#define KEY_UP           1
#define KEY_DOWN         2
#define KEY_MUTE         4

typedef struct {
	uint64_t service;
	uint64_t id;
	uint64_t reserved;
	uint8_t  value;
	uint8_t  flags;
	uint8_t  pad[0x40 - 0x1A];
} audio_cfg_record_t;

/* What the config service tells a listener; verbosity and data follow for a
 * service that is there. */
typedef struct {
	uint32_t listener;
	uint32_t registered;
	uint64_t service;
	uint64_t id;
	uint8_t  rest[0x80 - 0x18];
} cfg_event_t;

static sys_event_queue_t hs_queue;
static uint32_t hs_config;
static int      hs_ok;                     /* config service open          */
static uint32_t hs_mode_handle;            /* 0 = not registered           */
static uint32_t hs_secondary_handle;
static uint32_t hs_lvl_handle[AUD_DEVS];   /* per device number            */
static int      hs_level = HS_LEVEL_DEF;
static int      hs_unmuted = HS_LEVEL_DEF; /* level the mute key restores  */
static uint8_t *hs_state;                  /* sys_audio state, or NULL     */
static int      hs_state_tried;
static uint32_t hs_keys_listener;
static uint64_t hs_keys[MK_SLOTS];         /* media key handles, 0 = none  */
static uint64_t hs_keys_key[MK_SLOTS];     /* their keys, 0 = free slot     */

/* Register a setting of the audio service as VSH does (0x46AA94,
 * 0x46A970): unregister the previous record, register the new one. The
 * listener takes the value of the newest registration. */
static int cfg_set(uint64_t id, uint8_t value, uint8_t flags, uint32_t *handle)
{
	audio_cfg_record_t rec;
	uint32_t h = 0;
	int r;

	if (*handle) {
		system_call_2(SYS_CONFIG_UNREGISTER_SERVICE, (uint64_t)hs_config,
		              (uint64_t)*handle);
		*handle = 0;
	}
	memset(&rec, 0, sizeof(rec));
	rec.service = AUDIO_CFG_SERVICE;
	rec.id = id;
	rec.value = value;
	rec.flags = flags;
	{
		system_call_7(SYS_CONFIG_REGISTER_SERVICE, (uint64_t)hs_config,
		              AUDIO_CFG_SERVICE, id, 1,
		              (uint64_t)(uintptr_t)&rec, sizeof(rec),
		              (uint64_t)(uintptr_t)&h);
		r = (int)p1;
	}
	if (r == 0)
		*handle = h;
	return r;
}

static void cfg_unset(uint32_t *handle)
{
	if (*handle) {
		system_call_2(SYS_CONFIG_UNREGISTER_SERVICE, (uint64_t)hs_config,
		              (uint64_t)*handle);
		*handle = 0;
	}
}

static int mode_apply(void)
{
	return cfg_set(AUDIO_CFG_DEVICE_MODE, hs_level ? 1 : 0, 0, &hs_mode_handle);
}

void headset_init(void)
{
	sys_event_queue_attribute_t attr;
	int r;

	sys_event_queue_attribute_initialize(attr);
	r = sys_event_queue_create(&hs_queue, &attr, SYS_EVENT_QUEUE_LOCAL, 0x20);
	if (r != 0) {
		hs_log_hex("queue_FAIL", (uint32_t)r);
		return;
	}
	{
		system_call_2(SYS_CONFIG_OPEN, (uint64_t)hs_queue,
		              (uint64_t)(uintptr_t)&hs_config);
		r = (int)p1;
	}
	if (r != 0) {
		hs_log_hex("config_FAIL", (uint32_t)r);
		sys_event_queue_destroy(hs_queue, 0);
		return;
	}
	hs_ok = 1;
	r = mode_apply();
	hs_log_hex(r == 0 ? "all_audio" : "all_audio_FAIL", (uint32_t)r);
	r = cfg_set(AUDIO_CFG_SECONDARY, 1, 0, &hs_secondary_handle);
	if (r != 0)
		hs_log_hex("secondary_FAIL", (uint32_t)r);
	{
		system_call_7(SYS_CONFIG_ADD_LISTENER, (uint64_t)hs_config,
		              MK_SERVICE, 0, 0, 0, 1 /* every change */,
		              (uint64_t)(uintptr_t)&hs_keys_listener);
		r = (int)p1;
	}
	if (r != 0)
		hs_log_hex("keys_FAIL", (uint32_t)r);
}

/* level 0..10 -> L: 3 dB a step below full (L 50); 0 -> L 1 (mode is off) */
static uint8_t level_to_l(int lv)
{
	static const uint8_t l[HS_LEVEL_MAX + 1] =
		{ 1, 16, 20, 24, 28, 31, 35, 39, 43, 46, 50 };
	return l[lv];
}

/* The service's state, found through its code: the config listener (the only
 * function that starts this way) reads it from a TOC slot, and its function
 * descriptor in the data segment gives the TOC. The words checked hold the
 * offsets used here (record value, device map, level) and those of the
 * function that stores the mode, so another layout is refused. */
static uint8_t *aud_find(uint32_t text, uint32_t text_size, uint32_t data,
                         uint32_t data_size)
{
	static const struct { uint8_t at; uint32_t word; } listener[] = {
		{ 0, 0x2F240010 }, { 1, 0x7C0802A6 }, { 6, 0x2FA42000 }, { 9, 0x392B0300 },
		{ 10, 0x2FA40100 }, { 14, 0x89290044 }, { 18, 0x2FA41000 },
		{ 23, 0x88060018 }, { 24, 0x39290300 }, { 27, 0x9809003C }
	};
	static const uint32_t mode[] = { 0x812A0004, 0x9869036C, 0x816A0004, 0x988B036D };
	const uint32_t *w = (const uint32_t *)(uintptr_t)text;
	const uint32_t *d = (const uint32_t *)(uintptr_t)data;
	const uint32_t *fn = NULL;
	uint32_t n = text_size / 4, i, k, a;
	int mode_ok = 0;

	for (i = 0; i + 32 <= n; i++) {
		if (w[i] == mode[0]) {
			for (k = 1; k < 4 && w[i + k] == mode[k]; k++)
				;
			mode_ok |= k == 4;
		}
		if (w[i] != listener[0].word || (w[i + 8] & 0xFFFF0000) != 0x80E20000)
			continue;
		for (k = 1; k < sizeof(listener) / sizeof(listener[0]) &&
		            w[i + listener[k].at] == listener[k].word; k++)
			;
		if (k == sizeof(listener) / sizeof(listener[0]))
			fn = w + i;
	}
	if (!fn || !mode_ok)
		return NULL;
#define IN_DATA(p, size) ((p) >= data && (p) + (size) <= data + data_size && !((p) & 3))
	for (i = 0; i + 2 <= data_size / 4; i++) {
		if (d[i] != (uint32_t)(uintptr_t)fn)
			continue;
		a = d[i + 1] + (uint32_t)(int32_t)(int16_t)(fn[8] & 0xFFFF);   /* TOC slot */
		if (!IN_DATA(a, 4))
			continue;
		a = *(const uint32_t *)(uintptr_t)a;                    /* -> the pointer */
		if (!IN_DATA(a, 4))
			continue;
		a = *(const uint32_t *)(uintptr_t)a;                    /* the state */
		if (IN_DATA(a, 0x400))
			return (uint8_t *)(uintptr_t)a;
	}
#undef IN_DATA
	return NULL;
}

static uint8_t *aud_state(void)
{
	sys_prx_module_info_t info;
	sys_prx_segment_info_t seg[4];
	sys_prx_id_t id;

	if (hs_state_tried)
		return hs_state;
	id = sys_prx_get_module_id_by_name(AUD_MODULE, 0, NULL);
	if (id < 0)
		return NULL;                  /* not loaded yet: ask again later */
	hs_state_tried = 1;
	memset(&info, 0, sizeof(info));
	memset(seg, 0, sizeof(seg));
	info.size = sizeof(info);
	info.segments = (sys_prx_user_segment_vector_t)(uintptr_t)seg;
	info.segments_num = 4;
	if (sys_prx_get_module_info(id, 0, &info) == 0 && info.segments_num >= 2)
		hs_state = aud_find((uint32_t)seg[0].base, (uint32_t)seg[0].filesz,
		                    (uint32_t)seg[1].base, (uint32_t)seg[1].memsz);
	hs_log(hs_state ? "volume" : "volume_unsupported_firmware");
	return hs_state;
}

/* The service maps a headset's device number while it plays into it, from its
 * plugging in (or choice in the settings) to its removal. */
int headset_connected(void)
{
	const volatile uint8_t *map = hs_state;
	int d;

	if (!map)
		return 0;
	for (d = 0; d < AUD_MAP; d++)
		if (map[AUD_STATE_DEVMAP + d] < AUD_DEVS)
			return 1;
	return 0;
}

/* Send the level for every device number the service has mapped, again
 * where the service lost it (a replugged headset). */
static void level_sync(int force)
{
	uint8_t l = level_to_l(hs_level);
	int d, idx;

	if (!hs_state)
		return;
	for (d = 0; d < AUD_DEVS; d++) {
		idx = hs_state[AUD_STATE_DEVMAP + d];
		if (idx >= AUD_DEVS)
			continue;             /* not mapped: never send, never drop */
		if (force || !hs_lvl_handle[d] || hs_state[AUD_STATE_LEVEL + idx] != l)
			cfg_set(AUDIO_CFG_DEVICE_LEVEL, l, (uint8_t)d, &hs_lvl_handle[d]);
	}
}

static int mediakey(uint64_t cmd, void *in, void *out, void *out2)
{
	system_call_5(SYS_MEDIAKEY, cmd, 0, (uint64_t)(uintptr_t)in,
	              (uint64_t)(uintptr_t)out, (uint64_t)(uintptr_t)out2);
	return_to_user_prog(int);
}

/* The devices that came and went since the last call, from the config
 * service's events; the only listener of hs_config is ours. */
static void mediakey_events(void)
{
	sys_event_t ev[8];
	cfg_event_t e;
	int got, i, k;

	while (sys_event_queue_tryreceive(hs_queue, ev, 8, &got) == 0 && got > 0)
		for (i = 0; i < got; i++) {
			system_call_4(SYS_CONFIG_GET_SERVICE_EVENT, (uint64_t)hs_config,
			              ev[i].data2 & 0xFFFFFFFF,
			              (uint64_t)(uintptr_t)&e, sizeof(e));
			if ((int)p1 != 0 || e.service != MK_SERVICE || e.id == 0)
				continue;
			for (k = 0; k < MK_SLOTS && hs_keys_key[k] != e.id; k++)
				;
			if (!e.registered) {
				if (k < MK_SLOTS)
					hs_keys_key[k] = hs_keys[k] = 0;
				continue;
			}
			if (k < MK_SLOTS)
				continue;
			for (k = 0; k < MK_SLOTS && hs_keys_key[k]; k++)
				;
			if (k < MK_SLOTS)
				hs_keys_key[k] = e.id;
		}
}

/* Open the devices not open yet. LV2 announces one just before it can be
 * opened: the next call gets it. */
static void mediakey_open(void)
{
	uint16_t info[8];
	uint64_t handle;
	int k;

	for (k = 0; k < MK_SLOTS; k++) {
		handle = 0;
		if (!hs_keys_key[k] || hs_keys[k] ||
		    mediakey(MK_OPEN, &hs_keys_key[k], &handle, NULL) != 0)
			continue;
		hs_keys[k] = handle;
		if (mediakey(MK_INFO, &hs_keys_key[k], info, NULL) == 0)
			hs_log_hex("keys", (uint32_t)info[0] << 16 | info[1]);
	}
}

/* Keys of one device held or pressed since the last call: KEY_*; -1 when
 * the device is gone. */
static int mediakey_read(uint64_t handle)
{
	struct { uint64_t handle; uint32_t max; uint32_t pad; } in;
	uint32_t count = 0, i;
	uint16_t usage[16];
	int keys = 0;

	in.handle = handle;
	in.max = 16;
	in.pad = 0;
	if (mediakey(MK_READ, &in, &count, usage) != 0)
		return -1;
	for (i = 0; i < count && i < 16; i++) {
		if (usage[i] == USAGE_VOL_UP)
			keys |= KEY_UP;
		else if (usage[i] == USAGE_VOL_DOWN)
			keys |= KEY_DOWN;
		else if (usage[i] == USAGE_MUTE)
			keys |= KEY_MUTE;
	}
	return keys;
}

static void level_notify(void)
{
	char msg[24] = "Headset Volume: ";
	int n = 16;

	if (hs_level == HS_LEVEL_MAX) {
		msg[n++] = '1';
		msg[n++] = '0';
	} else {
		msg[n++] = (char)('0' + hs_level);
	}
	msg[n] = 0;
	hs_notify(msg);
}

/* A new key press: the next level. */
static int level_after(int press)
{
	if (press & KEY_MUTE)
		return hs_level ? 0 : hs_unmuted;
	if ((press & KEY_UP) && hs_level < HS_LEVEL_MAX)
		return hs_level + 1;
	if ((press & KEY_DOWN) && hs_level > 0)
		return hs_level - 1;
	return hs_level;
}

void headset_poll(void)
{
	static uint32_t s_tick, s_retry, s_quiet;
	static int s_prev;
	int keys = 0, press, old, i;

	if (!hs_ok)
		return;
	if (++s_tick % HS_SLOW_POLLS == 0) {
		mediakey_events();
		if (aud_state()) {
			level_sync(0);
			mediakey_open();
		}
	}
	/* VSH registers mode 0 for the XMB video player and leaves it there:
	 * take it back at once, unless the level is 0 (mute). A byte read in
	 * this process; after a registration the listener thread gets
	 * HS_MODE_RETRY polls to take it. */
	if (s_retry)
		s_retry--;
	else if (hs_level && hs_state && hs_state[AUD_STATE_MODE] == 0) {
		mode_apply();
		s_retry = HS_MODE_RETRY;
	}

	for (i = 0; i < MK_SLOTS; i++) {
		int k;

		if (!hs_keys[i])
			continue;
		k = mediakey_read(hs_keys[i]);
		if (k < 0)
			hs_keys[i] = 0;       /* unplugged, or to open again */
		else
			keys |= k;
	}
	press = keys & ~s_prev;
	s_prev = keys;
	if (press) {
		old = hs_level;
		hs_level = level_after(press);
		if (hs_level)
			hs_unmuted = hs_level;
		level_sync(1);
		if (!old != !hs_level) {      /* to or from mute */
			mode_apply();
			s_retry = HS_MODE_RETRY;
		}
		s_quiet = 1;
	} else if (s_quiet && ++s_quiet > HS_NOTIFY_IDLE) {
		s_quiet = 0;
		level_notify();
	}
}

/* Plugin unload: close the key devices, withdraw the records. A level
 * record of a device number that is not mapped stays (see the top). */
void headset_shutdown(void)
{
	int i;

	if (!hs_ok)
		return;
	if (hs_keys_listener) {
		system_call_2(SYS_CONFIG_REMOVE_LISTENER, (uint64_t)hs_config,
		              (uint64_t)hs_keys_listener);
		hs_keys_listener = 0;
	}
	for (i = 0; i < MK_SLOTS; i++)
		if (hs_keys[i]) {
			mediakey(MK_CLOSE, &hs_keys[i], NULL, NULL);
			hs_keys[i] = 0;
		}
	for (i = 0; i < AUD_DEVS; i++)
		if (hs_state && hs_state[AUD_STATE_DEVMAP + i] < AUD_DEVS)
			cfg_unset(&hs_lvl_handle[i]);
	cfg_unset(&hs_secondary_handle);
	cfg_unset(&hs_mode_handle);
	hs_ok = 0;
}
