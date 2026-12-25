/*
 * PS3-Headset-Output - the headset's lighting.
 *
 * Sends the reports the HeadsetRGB app stored for the connected headset
 * (rgb_file.h): at start, when the headset is plugged in, and whenever the file
 * is written, also with the same settings (the headset may have lost them);
 * again when a transfer failed. HID SET_REPORT on the default control pipe,
 * through LV2's USB syscalls:
 *   530 init(&handle)               531 finalize(handle)
 *   532 device_list(handle, buf, max) -> count, {u8 bus, u8 dev, u8, u8} each
 *   534 descriptor(handle, id, buf, size), id = bus << 16 | dev
 *   538 open_default_pipe(handle, id) -> pipe, shared with the kernel's own
 *       HID driver (counted); 539 close_pipe(handle, pipe)
 *   540 receive_event(handle, &type, &a, &b): waits without a timeout;
 *       type 3 = transfer a is done
 *   543 transfer(handle, pipe, buf, len, setup, 8) -> transfer id; setup's
 *       16-bit fields in host order, the data is copied
 *   545 transfer_status(handle, id, &result, &count): frees the transfer.
 *       An unknown id panics the kernel: only ever called for an id a type 3
 *       event has just named
 *   549 post_event(handle, type, a, b) to our own queue
 * A transfer to an unplugged headset never completes, so all this has its own
 * thread; the main loop's rgb_tick() wakes it from the wait.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <string.h>
#include <sys/ppu_thread.h>
#include <sys/syscall.h>
#include <cell/cell_fs.h>

#include "plugin.h"
#include "rgb_file.h"

#define WAKE_POLLS   25              /* rgb_tick() calls per wake: 250 ms */
#define SETTLE       2               /* wakes a new device list must stand */
#define RECHECK      5               /* wakes the file is read again after a change
                                      * (mtime has whole seconds) */
#define TIMEOUT      8               /* wakes a transfer may take */
#define AGAIN        32              /* sent again 4, 8, 16 and 32 wakes (1..8 s) after
                                      * the headset came: just plugged in it accepts a
                                      * colour, then starts its own effect */
#define TRIES        5               /* sent again after a failure, one per wake */
#define DEVS         32
#define EV_DONE      3
#define EV_WAKE      0x48525747u

struct setup {
	uint8_t  type, request;
	uint16_t value, index, length;
};

static sys_ppu_thread_t s_thread = (sys_ppu_thread_t)-1;
static volatile int     s_run, s_wake;
static uint32_t         s_usb;

static struct rgb_rec s_file[RGB_RECS];  /* the file as last read */
static struct rgb_rec s_rec;             /* what the headset gets */
static uint32_t s_dev;                   /* its id, 0 = none or gone since */
static int      s_pipe = -1, s_xfer = -1, s_left, s_age;
static int      s_pending, s_tries, s_failed;   /* to send, left, one went wrong */
static unsigned int s_off;
static uint8_t  s_buf[RGB_REPORT_MAX];

static int usbd(uint64_t nr, uint64_t a, uint64_t b, uint64_t c, uint64_t d,
                uint64_t e)
{
	system_call_6(nr, s_usb, a, b, c, d, e);
	return_to_user_prog(int);
}

#define PTR(p) ((uint64_t)(uintptr_t)(p))

/* s_file from the disk: -1 not readable, 1 when it changed */
static int file_read(void)
{
	static struct rgb_rec now[RGB_RECS];
	uint64_t n = 0;
	int fd;

	memset(now, 0, sizeof(now));
	if (cellFsOpen(RGB_FILE, CELL_FS_O_RDONLY, &fd, NULL, 0) == CELL_FS_SUCCEEDED) {
		cellFsRead(fd, now, sizeof(now), &n);
		cellFsClose(fd);
	}
	if (n != sizeof(now))
		return -1;                    /* none, or being written */
	if (memcmp(now, s_file, sizeof(now)) == 0)
		return 0;
	memcpy(s_file, now, sizeof(now));
	return 1;
}

static void send_end(void)
{
	if (s_pipe >= 0)
		usbd(539, (uint64_t)s_pipe, 0, 0, 0, 0);
	s_pipe = s_xfer = -1;
	s_left = 0;
	if (s_failed && s_tries > 0) {
		s_tries--;
		s_pending = 1;
	}
	s_failed = 0;
}

static void send_next(void)
{
	struct setup s;
	unsigned int val;
	int len;

	s_xfer = -1;
	if (s_left > 0) {
		s_left--;
		len = rgb_report(&s_rec, &s_off, s_buf, &val);
		if (len > 0) {
			s.type = 0x21;                /* class request to an interface */
			s.request = 0x09;             /* SET_REPORT */
			s.value = (uint16_t)val;
			s.index = s_rec.itf;
			s.length = (uint16_t)len;
			s_age = 0;
			s_xfer = usbd(543, (uint64_t)s_pipe, PTR(s_buf), (uint64_t)len, PTR(&s), 8);
			if (s_xfer < 0)
				s_failed = 1;
		}
	}
	if (s_xfer < 0)
		send_end();
}

/* The headset with a record among the connected devices: send the record.
 * Only called while no transfer is under way. */
static void apply(const uint8_t (*list)[4], int n)
{
	uint8_t desc[18];
	uint32_t id;
	uint16_t vid, pid;
	int i, k;

	for (i = 0; i < n; i++) {
		id = (uint32_t)list[i][0] << 16 | list[i][1];
		if (usbd(534, id, PTR(desc), sizeof(desc), 0, 0) != 0)
			continue;
		vid = (uint16_t)(desc[9] << 8 | desc[8]);
		pid = (uint16_t)(desc[11] << 8 | desc[10]);
		for (k = 0; k < RGB_RECS; k++) {
			if (s_file[k].magic != RGB_MAGIC || s_file[k].vid != vid ||
			    s_file[k].pid != pid)
				continue;
			memcpy(&s_rec, &s_file[k], sizeof(s_rec));
			s_dev = id;
			s_off = 0;
			s_left = s_rec.count;
			s_pipe = usbd(538, id, 0, 0, 0, 0);
			hs_log_hex("rgb", (uint32_t)vid << 16 | pid);
			if (s_pipe >= 0) {
				send_next();
			} else {
				hs_log_hex("rgb_pipe", (uint32_t)s_pipe);
				s_failed = 1;
				send_end();
			}
			return;
		}
	}
}

static void wake(void)
{
	static uint8_t list[DEVS][4], now[DEVS][4];
	static int count, settle = SETTLE, recheck = RECHECK, written, since;
	static uint64_t mtime;
	CellFsStat st;
	int n, r, i, here = 0, changed = 0;

	if (s_xfer >= 0 && ++s_age > TIMEOUT) {
		hs_log("rgb_timeout");
		s_failed = 1;
		send_end();
	}
	memset(now, 0, sizeof(now));
	n = usbd(532, PTR(now), DEVS, 0, 0, 0);
	if (n < 0 || n > DEVS)
		return;
	for (i = 0; i < n; i++)
		here |= s_dev == ((uint32_t)now[i][0] << 16 | now[i][1]);
	if (!here)
		s_dev = 0;
	if (n != count || memcmp(now, list, sizeof(now)) != 0) {
		count = n;
		memcpy(list, now, sizeof(list));
		settle = SETTLE;
	}
	if (cellFsStat(RGB_FILE, &st) == CELL_FS_SUCCEEDED) {
		if ((uint64_t)st.st_mtime != mtime) {
			mtime = (uint64_t)st.st_mtime;
			recheck = RECHECK;
			written = 1;
		}
		if (recheck > 0) {
			recheck--;
			r = file_read();
			if (r > 0 || (r == 0 && written)) {
				changed = 1;
				written = 0;
			}
		}
	}
	if (settle > 0) {
		if (--settle == 0 && !s_dev) {
			changed = 1;
			since = 0;
		}
	} else if (since < AGAIN) {
		since++;
		if (since >= 4 && (since & (since - 1)) == 0)
			changed = 1;
	}
	if (changed) {
		s_pending = 1;
		s_tries = TRIES;
	}
	if (s_pending && settle == 0 && s_xfer < 0) {
		s_pending = 0;
		apply((const uint8_t (*)[4])list, count);
	}
}

static void rgb_thread(uint64_t arg)
{
	uint64_t type, a, b;
	int32_t result, count;

	(void)arg;
	while (s_run && usbd(540, PTR(&type), PTR(&a), PTR(&b), 0, 0) == 0) {
		if (type == EV_WAKE) {
			s_wake = 0;
			wake();
		} else if (type == EV_DONE && s_xfer >= 0 && (int)a == s_xfer) {
			result = 0;
			usbd(545, (uint64_t)s_xfer, PTR(&result), PTR(&count), 0, 0);
			if (result) {
				hs_log_hex("rgb_result", (uint32_t)result);
				s_failed = 1;
			}
			send_next();
		}
	}
	send_end();
	sys_ppu_thread_exit(0);
}

void rgb_init(void)
{
	system_call_1(530, PTR(&s_usb));

	if ((int)p1 != 0) {
		hs_log_hex("rgb_usb", (uint32_t)p1);
		return;
	}
	s_run = 1;
	if (sys_ppu_thread_create(&s_thread, rgb_thread, 0, 1500, 0x4000,
	                          SYS_PPU_THREAD_CREATE_JOINABLE,
	                          "headset_rgb") != 0) {
		s_run = 0;
		usbd(531, 0, 0, 0, 0, 0);
	}
}

/* from the main loop, every HSOUT_POLL_MS */
void rgb_tick(void)
{
	static int tick;

	if (s_run && !s_wake && ++tick >= WAKE_POLLS) {
		tick = 0;
		s_wake = 1;
		if (usbd(549, EV_WAKE, 0, 0, 0, 0) != 0)
			s_wake = 0;
	}
}

void rgb_shutdown(void)
{
	uint64_t code;

	if (!s_run)
		return;
	s_run = 0;
	usbd(549, EV_WAKE, 0, 0, 0, 0);
	sys_ppu_thread_join(s_thread, &code);
	usbd(531, 0, 0, 0, 0, 0);
}
