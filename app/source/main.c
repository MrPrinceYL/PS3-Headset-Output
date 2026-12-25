/*
 * HeadsetRGB - sets the lighting of the USB headset connected to the PS3.
 *
 * The app only writes the settings file (src/rgb_file.h). The plugin
 * headset_output.sprx sends it to the headset, at once and at every start;
 * the patched PS2 emulator does the same for PS2 games.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <ppu-lv2.h>
#include <io/pad.h>
#include <net/net.h>
#include <net/netctl.h>
#include <sys/file.h>
#include <sysmodule/sysmodule.h>
#include <rsx/gcm_sys.h>
#include <rsx/rsx.h>
#include <sysutil/sysutil.h>
#include <sysutil/video.h>

#include "music.h"
#include "ui.h"

#define FRAME_US   16000
#define HOST_SIZE  (1024 * 1024)
#define REPEAT     20                /* frames until a held key repeats */
#define PRESET_FILE "/dev_hdd0/tmp/headset_rgb_presets.bin"
#define MUSIC_OFF_FILE "/dev_hdd0/tmp/headset_rgb_music.bin"   /* u32: 1 = off */
#define PRESET_RECS (RGB_RECS * PRESETS)
#define SCAN       60                /* frames between looks at the USB devices */

static volatile int s_quit;
static struct rgb_rec s_file[RGB_RECS], s_presets[PRESET_RECS];
static struct ui s_ui;

/* ---- the headset -------------------------------------------------------- */

LV2_SYSCALL usbd(u64 nr, u64 a, u64 b, u64 c, u64 d)
{
	lv2syscall4(nr, a, b, c, d);
	return_to_user_prog(s32);
}

#define PTR(p) ((u64)(uintptr_t)(p))

/* The first supported headset connected. The syscalls: src/rgb.c. The USB
 * service stays open: opening and closing it lock the system's whole USB
 * driver, which a USB Wi-Fi dongle (PS3-Wifi) needs all the time. */
static u32 s_usb;
static int s_usb_open;

static const struct headset *headset_scan(void)
{
	const struct headset *h = NULL;
	static u8 list[32][4], desc[18];
	s32 n, i;

	if (!s_usb_open && usbd(530, PTR(&s_usb), 0, 0, 0) != 0) {
		s_ui.error = "No access to the USB devices.";
		return NULL;
	}
	s_usb_open = 1;
	n = usbd(532, s_usb, PTR(list), 32, 0);
	for (i = 0; i < n && i < 32 && !h; i++)
		if (usbd(534, s_usb, (u64)list[i][0] << 16 | list[i][1], PTR(desc), sizeof(desc)) == 0)
			h = headset_find(desc[9] << 8 | desc[8], desc[11] << 8 | desc[10]);
	return h;
}

/* ---- the settings file -------------------------------------------------- */

/* a file; all zero when it is missing or incomplete */
static void file_load(const char *path, void *rec, u64 size)
{
	u64 n = 0;
	s32 fd;

	if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) == 0) {
		sysLv2FsRead(fd, rec, size, &n);
		sysLv2FsClose(fd);
	}
	if (n != size)
		memset(rec, 0, size);
}

/* the whole file in one write */
static void file_save(const char *path, const void *rec, u64 size)
{
	u64 n = 0;
	s32 fd;

	if (sysLv2FsOpen(path, SYS_O_WRONLY | SYS_O_CREAT, &fd, 0666, NULL, 0) == 0) {
		sysLv2FsWrite(fd, rec, size, &n);
		sysLv2FsFsync(fd);
		sysLv2FsClose(fd);
	}
	s_ui.error = n == size ? NULL : "Could not save the file in /dev_hdd0/tmp.";
}

static struct rgb_rec *file_find(const struct headset *h)
{
	int i;

	for (i = 0; i < RGB_RECS; i++)
		if (s_file[i].magic == RGB_MAGIC && s_file[i].vid == h->vid && s_file[i].pid == h->pid)
			return &s_file[i];
	return NULL;
}

/* the screen's settings into their record: the plugin applies them */
static void apply(void)
{
	struct rgb_rec *r = file_find(s_ui.headset);
	int i;

	for (i = 0; !r && i < RGB_RECS; i++)
		if (s_file[i].magic != RGB_MAGIC)
			r = &s_file[i];
	if (!r)
		r = &s_file[RGB_RECS - 1];
	headset_build(s_ui.headset, &s_ui.rec);
	if (s_ui.rec.magic)
		*r = s_ui.rec;
	else
		memset(r, 0, sizeof(*r));
	file_save(RGB_FILE, s_file, sizeof(s_file));
	s_ui.state = s_ui.error ? UI_CHANGED : UI_SAVED;
}

/* ---- presets: the app's own file, rec.pad is the preset's number -------- */

static struct rgb_rec *preset_find(const struct headset *h, int n)
{
	int i;

	for (i = 0; i < PRESET_RECS; i++)
		if (s_presets[i].magic == RGB_MAGIC && s_presets[i].vid == h->vid &&
		    s_presets[i].pid == h->pid && s_presets[i].pad == n &&
		    s_presets[i].mode < MODE_COUNT)
			return &s_presets[i];
	return NULL;
}

static void presets_show(void)
{
	int i;

	for (i = 0; i < PRESETS; i++)
		s_ui.preset[i] = preset_find(s_ui.headset, i);
}

static void preset_save(int n)
{
	struct rgb_rec *r = preset_find(s_ui.headset, n), old;
	int i;

	for (i = 0; !r && i < PRESET_RECS; i++)
		if (s_presets[i].magic != RGB_MAGIC)
			r = &s_presets[i];
	if (!r) {
		s_ui.error = "No room: too many headsets have presets.";
		return;
	}
	old = *r;
	*r = s_ui.rec;
	r->magic = RGB_MAGIC;
	r->vid = s_ui.headset->vid;
	r->pid = s_ui.headset->pid;
	r->pad = (u8)n;
	file_save(PRESET_FILE, s_presets, sizeof(s_presets));
	if (s_ui.error)
		*r = old;
	else
		s_ui.done = KEY_SQUARE;
	presets_show();
}

static void preset_delete(int n)
{
	struct rgb_rec *r = preset_find(s_ui.headset, n), old = *r;

	memset(r, 0, sizeof(*r));
	file_save(PRESET_FILE, s_presets, sizeof(s_presets));
	if (s_ui.error)
		*r = old;
	else
		s_ui.done = KEY_TRIANGLE;
	presets_show();
}

/* a key in the preset list; 1: applied, saved or deleted, -1: the preset is empty */
static int preset_key(int key)
{
	int n = s_ui.menu, again = s_ui.confirm == key;

	s_ui.confirm = 0;
	s_ui.done = 0;
	s_ui.error = NULL;
	if (key == KEY_UP && n > 0) {
		s_ui.menu--;
	} else if (key == KEY_DOWN && n < PRESETS - 1) {
		s_ui.menu++;
	} else if (key == KEY_CROSS) {
		if (!s_ui.preset[n])
			return -1;
		ui_headset(&s_ui, s_ui.headset, s_ui.preset[n]);   /* closes the list */
		s_ui.rec.pad = 0;
		apply();
		return 1;
	} else if (key == KEY_SQUARE) {
		if (s_ui.preset[n] && !again) {
			s_ui.confirm = key;
		} else {
			preset_save(n);
			return 1;
		}
	} else if (key == KEY_TRIANGLE) {
		if (!s_ui.preset[n])
			return -1;
		if (!again) {
			s_ui.confirm = key;
		} else {
			preset_delete(n);
			return 1;
		}
	}
	return 0;
}

/* the list opens on the preset with the present settings, or the first empty one */
static void presets_open(void)
{
	const struct rgb_rec *r;
	int i;

	presets_show();
	s_ui.menu = 0;
	for (i = PRESETS - 1; i >= 0; i--)
		if (!s_ui.preset[i])
			s_ui.menu = i;
	for (i = 0; i < PRESETS; i++) {
		r = s_ui.preset[i];
		if (r && r->mode == s_ui.rec.mode && r->bright == s_ui.rec.bright &&
		    r->speed == s_ui.rec.speed && !memcmp(r->color, s_ui.rec.color, sizeof(r->color)))
			s_ui.menu = i;
	}
	s_ui.confirm = 0;
	s_ui.done = 0;
	s_ui.error = NULL;
}

/* ---- the screen --------------------------------------------------------- */

static gcmContextData *s_gcm;
static u32 *s_page, *s_canvas;      /* the finished picture; before scaling */
static u32 s_page_off, s_fb_off[2];
static u32 s_star_off[4], s_star_w, s_star_h, s_star_pitch;   /* see stars_init */
static u32 s_w, s_h, s_ui_w;        /* the screen; the canvas' width */
static int s_margin, s_front;

/* The egg (ui.h): its file (tools/make_egg.py), read once and kept. The
 * picture's frames are scaled into s_pic, one at each vsync: they are shown for
 * six. The tile of its background is scaled frame by frame, a ninth at each
 * vsync, into the one of the two s_tile that is not shown. */
#define EGG_TILE   256
#define EGG_FILE_PIC 144
#define PIC_MAX    52
static const u8 *s_egg_dat[EGG_COUNT];
static u32 s_pics, s_tiles;         /* frames; 0: none */
static const u8 *s_tile_in;         /* a byte a pixel: which of s_tile_rgb */
static u32 s_tile_rgb[256];
static u32 *s_pic, *s_tile[2], s_pic_off, s_tile_off[2];
static const u8 *s_pic_rgb;
static u32 s_pic_w, s_pic_h, s_pic_pitch, s_tile_w, s_tile_h;   /* pixels */
static u32 s_time;                  /* vsyncs since it started */

static void egg_tile(u32 *out, u32 frame, u32 y, u32 end)
{
	const u8 *in = s_tile_in + frame * EGG_TILE * EGG_TILE, *row;
	u32 x;

	for (; y < end; y++) {
		row = in + y * EGG_TILE / s_tile_h * EGG_TILE;
		for (x = 0; x < s_tile_w; x++)
			out[y * s_tile_w + x] = s_tile_rgb[row[x * EGG_TILE / s_tile_w]];
	}
}

/* w x h pixels, each the average of 4 x 4 points of the frame */
static void egg_pic(u32 frame)
{
	const u8 *in = s_pic_rgb + frame * EGG_FILE_PIC * EGG_FILE_PIC * 3, *row, *p;
	u32 *out = s_pic + frame * s_pic_pitch * s_pic_h;
	static u32 at[4 * 1920 * EGG_PIC / UI_W_43];   /* where each quarter pixel is */
	u32 x, y, i, k, c, v, sum[3];

	for (x = 0; x < s_pic_w * 4; x++)
		at[x] = x * EGG_FILE_PIC / (s_pic_w * 4) * 3;

	for (y = 0; y < s_pic_h; y++)
		for (x = 0; x < s_pic_w; x++) {
			sum[0] = sum[1] = sum[2] = 0;
			for (i = 0; i < 4; i++) {
				row = in + (y * 4 + i) * EGG_FILE_PIC / (s_pic_h * 4) * EGG_FILE_PIC * 3;
				for (k = 0; k < 4; k++) {
					p = row + at[x * 4 + k];
					sum[0] += p[0];
					sum[1] += p[1];
					sum[2] += p[2];
				}
			}
			for (c = v = 0; c < 3; c++)
				v = v << 8 | sum[c] / 16;
			out[y * s_pic_pitch + x] = v;
		}
}

static const u8 *egg_file(int egg)
{
	static const char *const path[EGG_COUNT] = { NULL, EGG_DIR "psycho.dat", EGG_DIR "liquid.dat" };
	sysFSStat st;
	u64 n = 0;
	s32 fd;
	u8 *p;

	if (s_egg_dat[egg] || sysLv2FsStat(path[egg], &st) != 0 || st.st_size < 16 ||
	    !(p = memalign(16, st.st_size)))
		return s_egg_dat[egg];
	if (sysLv2FsOpen(path[egg], SYS_O_RDONLY, &fd, 0, NULL, 0) == 0) {
		sysLv2FsRead(fd, p, st.st_size, &n);
		sysLv2FsClose(fd);
	}
	if (n == st.st_size && !memcmp(p, "EGG2", 4) && ((u32 *)p)[1] <= PIC_MAX &&
	    n == 16 + 84 * 84 * 3 + (u64)((u32 *)p)[3] * 2 + 256 * 3 +
	         (u64)((u32 *)p)[2] * EGG_TILE * EGG_TILE +
	         (u64)((u32 *)p)[1] * EGG_FILE_PIC * EGG_FILE_PIC * 3)
		s_egg_dat[egg] = p;
	else
		free(p);
	return s_egg_dat[egg];
}

/* the mode on, or off with EGG_NONE; without its file only the colours change */
static void egg_set(int egg)
{
	const u8 *p = egg ? egg_file(egg) : NULL;
	const u32 *head = (const u32 *)p;
	u32 i;

	s_ui.egg = egg;
	s_ui.egg_muted = 0;
	s_ui.egg_volume = 67;                /* the site's slider: it starts at 0.10, */
	music_egg_volume(0.10f);             /* 100 is 0.15 */
	s_ui.egg_logo = p ? p + 16 : NULL;
	music_egg(egg, p ? (const s16 *)(p + 16 + 84 * 84 * 3) : NULL, p ? head[3] : 0);
	s_pics = s_tiles = 0;
	s_time = 0;
	if (!p)
		return;
	if (!s_pic) {
		s_pic_w = EGG_PIC * s_w / s_ui_w;
		s_pic_h = EGG_PIC * s_h / UI_H_;
		s_pic_pitch = (s_pic_w + 15) & ~15;
		s_tile_w = (2 * EGG_TILE * s_w / s_ui_w + 15) & ~15;
		s_tile_h = 2 * EGG_TILE * s_h / UI_H_;
		s_pic = rsxMemalign(64, s_pic_pitch * s_pic_h * 4 * PIC_MAX);
		for (i = 0; i < 2; i++)
			s_tile[i] = rsxMemalign(64, s_tile_w * s_tile_h * 4);
		if (!s_pic || !s_tile[0] || !s_tile[1] ||
		    rsxAddressToOffset(s_pic, &s_pic_off) != 0 ||
		    rsxAddressToOffset(s_tile[0], &s_tile_off[0]) != 0 ||
		    rsxAddressToOffset(s_tile[1], &s_tile_off[1]) != 0) {
			s_pic = NULL;
			return;
		}
	}
	p += 16 + 84 * 84 * 3 + head[3] * 2;
	for (i = 0; i < 256; i++, p += 3)
		s_tile_rgb[i] = (u32)p[0] << 16 | p[1] << 8 | p[2];
	s_tile_in = p;
	s_pic_rgb = p + head[2] * EGG_TILE * EGG_TILE;
	egg_pic(0);
	s_pics = head[1];
	s_tiles = head[2];
	if (s_tiles)
		egg_tile(s_tile[0], 0, 0, s_tile_h);
	__asm__ volatile("sync");
}

static int stars_init(void);

static int screen_init(void)
{
	void *host = memalign(1024 * 1024, HOST_SIZE);
	videoConfiguration cfg;
	videoResolution res;
	videoState st;
	void *fb;
	int i;

	s_canvas = memalign(16, UI_W * UI_H_ * 4);
	if (!host || !s_canvas)
		return -1;
	rsxInit(&s_gcm, 0x10000, HOST_SIZE, host);
	if (!s_gcm || videoGetState(0, 0, &st) != 0 || st.state != 0 ||
	    videoGetResolution(st.displayMode.resolution, &res) != 0)
		return -1;
	s_w = res.width;
	s_h = res.height;
	s_ui_w = st.displayMode.aspect == VIDEO_ASPECT_4_3 ? UI_W_43 : UI_W;
	/* a tube TV hides up to a tenth at each side, HD ones little */
	s_margin = s_ui_w * (s_h <= 576 ? 192 : 90) / 1600;
	memset(&cfg, 0, sizeof(cfg));
	cfg.resolution = st.displayMode.resolution;
	cfg.format = VIDEO_BUFFER_FORMAT_XRGB;
	cfg.pitch = s_w * 4;
	cfg.aspect = st.displayMode.aspect;
	if (videoConfigure(0, &cfg, NULL, 0) != 0)
		return -1;
	gcmSetFlipMode(GCM_FLIP_VSYNC);
	for (i = 0; i < 2; i++) {
		fb = rsxMemalign(64, s_w * s_h * 4);
		if (!fb || rsxAddressToOffset(fb, &s_fb_off[i]) != 0 ||
		    gcmSetDisplayBuffer(i, s_fb_off[i], s_w * 4, s_w, s_h) != 0)
			return -1;
	}
	s_page = rsxMemalign(64, s_w * s_h * 4);
	if (!s_page || rsxAddressToOffset(s_page, &s_page_off) != 0)
		return -1;
	if (stars_init() != 0)
		return -1;
	gcmResetFlipStatus();
	return 0;
}

/* one canvas row to w pixels, 3 colours of 8.8 bits each */
static void row_scale(u32 *out, const u32 *src, u32 w)
{
	u32 x, a, b, c, sx, f, red, green, blue;

	for (x = 0; x < w; x++, out += 3) {
		red = green = blue = 0;
		for (a = x * s_ui_w, b = a + s_ui_w; a < b; a = c) {
			sx = a / w;
			c = (sx + 1) * w < b ? (sx + 1) * w : b;
			f = c - a;
			red += (src[sx] >> 16 & 255) * f;
			green += (src[sx] >> 8 & 255) * f;
			blue += (src[sx] & 255) * f;
		}
		out[0] = (red << 8) / s_ui_w;
		out[1] = (green << 8) / s_ui_w;
		out[2] = (blue << 8) / s_ui_w;
	}
}

/* The canvas scaled to the screen's resolution into s_page. Every
 * pixel is the average of the canvas below it, first along a row, then down:
 * text stays readable at 576 and 480 lines. */
static void screen_draw(void)
{
	static u32 row[1920 * 3], sum[1920 * 3], line[1920];
	u32 w = s_w < 1920 ? s_w : 1920, x, y, i, sy, a, b, c, f, have = UI_H_;

	for (y = 0; y < s_h; y++) {
		memset(sum, 0, sizeof(sum));
		/* positions in 1/s_h of a canvas row (1/w of a column below) */
		for (a = y * UI_H_, b = a + UI_H_; a < b; a = c) {
			sy = a / s_h;
			c = (sy + 1) * s_h < b ? (sy + 1) * s_h : b;
			f = ((c - a) << 8) / UI_H_;
			if (sy != have) {
				row_scale(row, s_canvas + sy * s_ui_w, w);
				have = sy;
			}
			for (i = 0; i < w * 3; i++)
				sum[i] += row[i] * f;
		}
		for (x = 0; x < w; x++)
			line[x] = (sum[x * 3] >> 16) << 16 | (sum[x * 3 + 1] >> 16) << 8 |
			          sum[x * 3 + 2] >> 16;
		memcpy(s_page + y * s_w, line, w * 4);
	}
	__asm__ volatile("sync");
}

/* The background's four frames, each the GIF's tile (twice as large, at the
 * screen's resolution) repeated over the screen and one tile more: it moves by
 * being copied from another place. */
static int stars_init(void)
{
	static u32 line[1920 + 1024];
	const u8 *in = art_bin;
	u32 i, x, y, k, v, h, *page;

	s_star_w = 2 * STARS * s_w / s_ui_w;
	s_star_h = 2 * STARS * s_h / UI_H_;
	s_star_pitch = ((s_w + s_star_w + 15) & ~15) * 4;
	h = s_h + s_star_h;
	if (s_star_pitch > sizeof(line))
		return -1;
	for (i = 0; i < 4; i++, in += STARS * STARS) {
		page = rsxMemalign(64, s_star_pitch * h);
		if (!page || rsxAddressToOffset(page, &s_star_off[i]) != 0)
			return -1;
		for (y = 0; y < s_star_h; y++) {
			for (x = 0; x < s_star_pitch / 4; x++) {
				for (k = v = 0; k < 16 && x < s_star_w; k++)
					v += in[(y * 4 + k / 4) * STARS / (s_star_h * 4) * STARS +
					        (x * 4 + k % 4) * STARS / (s_star_w * 4)];
				line[x] = x < s_star_w ? v / 16 * 0x10101 : line[x - s_star_w];
			}
			for (k = y; k < h; k += s_star_h)
				memcpy(page + k * (s_star_pitch / 4), line, s_star_pitch);
		}
	}
	return 0;
}

/* The egg's background, moving like the stars: its tile side by side. Its
 * frames change every 0.15 s; the next one is prepared meanwhile. */
static void egg_compose(u64 t)
{
	u32 step = s_time % 9, frame = s_time / 9, x, y, ox, oy, sx, sy, w, h;

	ox = t * 8 * s_w / (60 * s_ui_w) % s_tile_w;
	oy = t * 4 * s_h / (60 * UI_H_) % s_tile_h;
	for (y = 0; y < s_h; y += h) {
		sy = y ? 0 : oy;
		h = s_tile_h - sy < s_h - y ? s_tile_h - sy : s_h - y;
		for (x = 0; x < s_w; x += w) {
			sx = x ? 0 : ox;
			w = s_tile_w - sx < s_w - x ? s_tile_w - sx : s_w - x;
			rsxSetTransferImage(s_gcm, GCM_TRANSFER_LOCAL_TO_LOCAL, s_fb_off[s_front],
			                    s_w * 4, x, y, s_tile_off[frame & 1], s_tile_w * 4,
			                    sx, sy, w, h, 4);
		}
	}
	egg_tile(s_tile[~frame & 1], (frame + 1) % s_tiles, s_tile_h * step / 9,
	         s_tile_h * (step + 1) / 9);
	__asm__ volatile("sync");
}

/* The next picture into the hidden buffer: the background, moving by 8 canvas
 * pixels a second, with the GIF's own times (1.6 s, then about 0.05 s for each
 * frame of its shooting star); the card on it. */
static void screen_compose(void)
{
	static u64 t;
	u32 f = t % 105, x, y;

	s_front ^= 1;
	if (s_tiles)
		egg_compose(t);
	else
		rsxSetTransferImage(s_gcm, GCM_TRANSFER_LOCAL_TO_LOCAL, s_fb_off[s_front], s_w * 4, 0, 0,
	                    s_star_off[f < 96 ? 0 : (f - 96) / 3 + 1], s_star_pitch,
	                    t * 8 * s_w / (60 * s_ui_w) % s_star_w,
	                    t * 4 * s_h / (60 * UI_H_) % s_star_h, s_w, s_h, 4);
	x = (CARD_X(s_margin) * s_w + s_ui_w - 1) / s_ui_w;
	y = (CARD_Y * s_h + UI_H_ - 1) / UI_H_;
	rsxSetTransferImage(s_gcm, GCM_TRANSFER_LOCAL_TO_LOCAL, s_fb_off[s_front], s_w * 4, x, y,
	                    s_page_off, s_w * 4, x, y, s_w - 2 * x, s_h - 2 * y, 4);
	if (s_pics && !s_ui.credits)         /* 0.1 s a frame */
		rsxSetTransferImage(s_gcm, GCM_TRANSFER_LOCAL_TO_LOCAL, s_fb_off[s_front], s_w * 4,
		                    EGG_PIC_X(s_ui_w, s_margin) * s_w / s_ui_w, EGG_PIC_Y * s_h / UI_H_,
		                    s_pic_off + s_time / 6 % s_pics * s_pic_pitch * s_pic_h * 4,
		                    s_pic_pitch * 4, 0, 0, s_pic_w, s_pic_h, 4);
	s_time++;
	if (s_time < s_pics) {
		egg_pic(s_time);
		__asm__ volatile("sync");
	}
	t++;
}

/* One frame, also without a change: the system's start screen, its PS menu
 * and the controllers' input all wait for the program's flips. The system draws
 * its notifications and the PS menu into the program's buffers, so each frame
 * is composed anew. */
static void screen_flip(void)
{
	int i;

	screen_compose();
	gcmResetFlipStatus();
	if (gcmSetFlip(s_gcm, s_front) != 0) {
		usleep(FRAME_US);
		return;
	}
	rsxFlushBuffer(s_gcm);
	gcmSetWaitFlip(s_gcm);
	for (i = 0; i < 100 && gcmGetFlipStatus() != 0; i++)
		usleep(1000);
}

/* ---- the network -------------------------------------------------------- */

/* The app itself needs no network. The system may close the connection during
 * a program that does not use it, and webMAN and FTP with it: so the app is a
 * user of the network. Without a network nothing else changes. */
static int s_net;                   /* how many of the steps are done */

static void net_hold(void)
{
	if (sysModuleLoad(SYSMODULE_NETCTL) != 0)
		return;
	s_net = 1;
	if (netInitialize() != 0)
		return;
	s_net = 2;
	if (netCtlInit() == 0)
		s_net = 3;
}

static void net_release(void)
{
	if (s_net > 2)
		netCtlTerm();
	if (s_net > 1)
		netDeinitialize();
	if (s_net > 0)
		sysModuleUnload(SYSMODULE_NETCTL);
}

/* ---- main --------------------------------------------------------------- */

static void sysutil_event(u64 status, u64 param, void *arg)
{
	(void)param;
	(void)arg;
	if (status == SYSUTIL_EXIT_GAME)
		s_quit = 1;
}

/* the keys held on any controller (-1: circle) */
static int keys_read(void)
{
	static padData pad[MAX_PADS];    /* no new data: the last ones stay */
	padInfo info;
	padData now;
	int i, k = 0;

	ioPadGetInfo(&info);
	for (i = 0; i < MAX_PADS; i++) {
		if (!info.status[i]) {
			memset(&pad[i], 0, sizeof(pad[i]));
			continue;
		}
		if (ioPadGetData(i, &now) == 0 && now.len > 0)
			pad[i] = now;
		if (pad[i].BTN_CIRCLE)
			return -1;
		k |= (pad[i].BTN_UP ? KEY_UP : 0) | (pad[i].BTN_DOWN ? KEY_DOWN : 0) |
		     (pad[i].BTN_LEFT ? KEY_LEFT : 0) | (pad[i].BTN_RIGHT ? KEY_RIGHT : 0) |
		     (pad[i].BTN_L1 ? KEY_L1 : 0) | (pad[i].BTN_R1 ? KEY_R1 : 0) |
		     (pad[i].BTN_CROSS ? KEY_CROSS : 0) | (pad[i].BTN_SQUARE ? KEY_SQUARE : 0) |
		     (pad[i].BTN_TRIANGLE ? KEY_TRIANGLE : 0) |
		     (pad[i].BTN_L2 ? KEY_L2 : 0) | (pad[i].BTN_R2 ? KEY_R2 : 0) |
		     (pad[i].BTN_SELECT ? KEY_SELECT : 0);
		if (pad[i].len >= 8)     /* the left stick like the direction buttons */
			k |= (pad[i].ANA_L_V < 0x30 ? KEY_UP : 0) |
			     (pad[i].ANA_L_V > 0xD0 ? KEY_DOWN : 0) |
			     (pad[i].ANA_L_H < 0x30 ? KEY_LEFT : 0) |
			     (pad[i].ANA_L_H > 0xD0 ? KEY_RIGHT : 0);
	}
	return k;
}

/* The one key to act on, 0 = none, and how long it is held. Cross, square and
 * triangle count when they go down, whatever else is held; a direction held
 * meanwhile stays off until it is pressed anew. prev -1: nothing is new. */
static int key_pick(int keys, int prev, int *held)
{
	static int last, off;
	int down = keys > 0 && prev >= 0 ? keys & ~prev : 0;
	int dirs = keys > 0 ? keys & (KEY_CROSS - 1) : 0, key = down & ~(KEY_CROSS - 1);

	if (key) {
		off = dirs;
	} else {
		off = down ? 0 : off & dirs;
		key = off ? 0 : dirs;
	}
	*held = key && key == last && !(down & key) ? *held + 1 : 0;
	last = key;
	return (key & -key) == key ? key : 0;
}

/* The Konami code of mr-prince.com, cross and circle for b and a. Each new key
 * goes through here before it acts; 1: it was the cross, circle is next. That
 * cross does not act, and what the directions before it changed is put back. */
static int s_code;

static int code_key(int key)
{
	static const int code[8] = { KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN,
	                             KEY_LEFT, KEY_RIGHT, KEY_LEFT, KEY_RIGHT };
	static struct { int key; struct ui ui; } last[8];   /* the key, the state before it */
	static u32 n;
	const struct ui *old = &last[n % 8].ui;
	int i;

	s_code = key == KEY_CROSS;
	for (i = 0; i < 8; i++)
		s_code &= last[(n + i) % 8].key == code[i];
	if (s_code && old->headset == s_ui.headset) {
		s_ui.rec = old->rec;
		s_ui.row = old->row;
		s_ui.slot = old->slot;
		s_ui.state = old->state;
		s_ui.menu = old->menu;
		s_ui.confirm = old->confirm;
		s_ui.done = old->done;
	}
	last[n % 8].key = key;
	last[n++ % 8].ui = s_ui;
	return s_code;
}

/* one of the two modes by chance, then never the same twice in a row */
static void egg_next(void)
{
	u64 t;

	__asm__ volatile("mftb %0" : "=r"(t));
	egg_set(s_ui.egg ? EGG_PSYCHO + EGG_LIQUID - s_ui.egg : (t >> 4 & 1) ? EGG_PSYCHO : EGG_LIQUID);
}

/* The mode's own keys: L2/R2 its volume, select ends it. 1: something changed. */
static int egg_keys(int keys)
{
	static int prev = -1, held;
	int down = keys > 0 && prev >= 0 ? keys & ~prev : 0, d, v = s_ui.egg_volume;

	prev = keys;
	if (!s_ui.egg || keys <= 0)
		return 0;
	if (down & KEY_SELECT) {
		egg_set(EGG_NONE);
		sound_play(SOUND_CLICK);
		return 1;
	}
	d = (keys & KEY_R2 ? 1 : 0) - (keys & KEY_L2 ? 1 : 0);
	held = down & (KEY_L2 | KEY_R2) ? 0 : held + 1;
	if (!d || held % 3)
		return 0;
	v = v + d < 0 ? 0 : v + d > 100 ? 100 : v + d;
	if (v == s_ui.egg_volume)
		return 0;
	s_ui.egg_volume = v;
	if (!s_ui.egg_muted)
		music_egg_volume(v * 0.0015f);
	return 1;
}

/* What a key did, for the ear: before is the state it found; done: it saved
 * something (1) or could not do anything (-1). */
static void key_sound(const struct ui *before, int done, int held)
{
	if (s_ui.error && !before->error)
		sound_play(SOUND_ERROR);
	else if (done < 0 || (s_ui.confirm && s_ui.confirm != before->confirm))
		sound_play(SOUND_WRONG);
	else if (done > 0)
		sound_play(SOUND_CORRECT);
	else if (held % 9 == 0 && memcmp(before, &s_ui, sizeof(s_ui)))
		sound_play(SOUND_CLICK);       /* held: not at every step */
}

int main(void)
{
	const struct headset *h;
	const char *music_error;
	u32 music_off;
	int keys, key, prev = -1, held = 0, scan = 0, draw = 1, done;
	struct ui before;

	if (screen_init() != 0)
		return 1;
	ioPadInit(7);
	sysUtilRegisterCallback(0, sysutil_event, NULL);
	net_hold();
	file_load(RGB_FILE, s_file, sizeof(s_file));
	file_load(PRESET_FILE, s_presets, sizeof(s_presets));
	file_load(MUSIC_OFF_FILE, &music_off, sizeof(music_off));
	music_error = music_start(music_off != 1);
	s_ui.music = music_error ? -1 : music_off != 1;
	while (!s_quit) {
		sysUtilCheckCallback();
		if (scan-- <= 0) {
			scan = SCAN;
			h = headset_scan();
			if (h != s_ui.headset) {
				ui_headset(&s_ui, h, h ? file_find(h) : NULL);
				draw = 1;
			}
		}
		keys = keys_read();
		if (keys < 0 && prev >= 0) {     /* circle: back, or the credits */
			if (s_code) {
				egg_next();
			} else {
				if (s_ui.headset && s_ui.menu >= 0 && !s_ui.credits)
					s_ui.menu = -1;
				else
					s_ui.credits = !s_ui.credits;
				s_ui.confirm = 0;
				s_ui.error = NULL;
				sound_play(SOUND_CLICK);
			}
			code_key(0);
			draw = 1;
		}
		draw |= egg_keys(keys);
		if (keys > 0)
			keys &= KEY_L2 - 1;
		key = key_pick(keys, prev, &held);
		if (key && (held == 0 || (held >= REPEAT && held % 3 == 0))) {
			if (held == 0)
				s_ui.error = NULL;
			memcpy(&before, &s_ui, sizeof(before));
			done = 0;
			if (held == 0 && code_key(key)) {
				;
			} else if (s_ui.headset && s_ui.menu >= 0) {
				done = preset_key(key);
			} else if (key == KEY_TRIANGLE && s_ui.egg) {
				s_ui.egg_muted = !s_ui.egg_muted;
				music_egg_volume(s_ui.egg_muted ? 0 : s_ui.egg_volume * 0.0015f);
			} else if (key == KEY_TRIANGLE) {
				if (music_error) {
					s_ui.error = music_error;
				} else {
					s_ui.music = !s_ui.music;
					music_play(s_ui.music);
					music_off = !s_ui.music;
					file_save(MUSIC_OFF_FILE, &music_off, sizeof(music_off));
				}
			} else if (!s_ui.headset || s_ui.credits) {
				;
			} else if (key == KEY_CROSS) {
				apply();
				done = 1;
			} else if (key == KEY_SQUARE) {
				presets_open();
			} else if (ui_key(&s_ui, key, held > 3 * REPEAT ? 5 : 1)) {
				s_ui.state = UI_CHANGED;
			}
			key_sound(&before, done, held);
			draw = 1;
		}
		prev = keys;
		if (draw) {
			ui_draw(&s_ui, (unsigned int *)s_canvas, s_ui_w, s_margin);
			screen_draw();
			draw = 0;
		}
		screen_flip();
	}
	music_stop();
	if (s_usb_open)
		usbd(531, s_usb, 0, 0, 0);
	net_release();
	ioPadEnd();
	gcmSetWaitFlip(s_gcm);
	rsxFinish(s_gcm, 1);
	return 0;
}
