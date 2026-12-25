/* PS3 Headset Output, PS2 emulator part (hsne.bin, patched into ps2_netemu of
 * 4.84 CEX by ../hs_netemu_patch.py at HSNE_BASE, the top of the zero tail of
 * the emulator's text segment).
 *
 * The game's sound in a USB audio headset (UAC1 speaker, 48 kHz 16-bit)
 * instead of the TV, and on the TV again once the headset is unplugged; the
 * headset's volume wheel and a PS menu entry "Headset Volume" (Off, 1..10)
 * set its level. The headset's lighting as set
 * in the HeadsetRGB app: the emulator enumerates the USB devices anew, so
 * the reports of the settings file (../../src/rgb_file.h) are sent again.
 *
 * Hooks (hsnestart.S, all chained to what was there before, so this works on
 * the original emulator and on top of other patches of the same sites, such
 * as PS3-Dualsense's "Assign Slots"):
 *   0x5ED58     FUN_5ED48 (HidUsb registers its USB driver): two drivers of
 *               ours first, the speaker and the same device's HID interface
 *   0x949A78    main menu page vtable: enter (+0x10), confirm (+0x30), back
 *               (+0x38)
 *   0x270CE4    FUN_270C24 (menu draw): text of our item ids 0x60..0x6B
 *
 * Code runs in the menu's thread and in usbd's thread (callbacks); text is
 * read only. State: one heap block (struct hs, allocated on the first headset
 * probe), its address at HS_PTR in the emulator's .bss (zeroed at start).
 * r2 is the emulator's TOC in every entry; this code never uses it. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed int s32;
typedef signed short s16;

#include "rgb_file.h"

typedef long (*fn1)(u64);
typedef long (*fn2)(u64, u64);
typedef long (*fn3)(u64, u64, u64);
typedef long (*fn4)(u64, u64, u64, u64);
typedef long (*fn5)(u64, u64, u64, u64, u64);
#define CALL1(o, a)                ((fn1)(o))((u64)(a))
#define CALL2(o, a, b)             ((fn2)(o))((u64)(a), (u64)(b))
#define CALL3(o, a, b, c)          ((fn3)(o))((u64)(a), (u64)(b), (u64)(c))
#define CALL4(o, a, b, c, d)       ((fn4)(o))((u64)(a), (u64)(b), (u64)(c), (u64)(d))
#define CALL5(o, a, b, c, d, e)    ((fn5)(o))((u64)(a), (u64)(b), (u64)(c), (u64)(d), (u64)(e))
#define U32(p, o) (*(volatile u32 *)((u64)(p) + (o)))
#define U64(p, o) (*(volatile u64 *)((u64)(p) + (o)))
#define ADDR(sym) ({ u64 a_; __asm__("lis %0," #sym "@ha\n\taddi %0,%0," #sym "@l" : "=b"(a_)); a_; })

/* .bss of the emulator ends at 0x3175478 and is zeroed at start (_start,
 * 0x154). Cobra's payload_vars start at 0x3174478 (its code reaches +0x828),
 * PS3-Dualsense's nex state is 0x3175400..0x3175478: 0x31753F8 is used by
 * neither. */
#define HS_PTR             0x31753F8ULL

/* emulator (4.84 ps2_netemu), OPD addresses: {code, emulator TOC} */
#define NE_OPD_ALLOC       0x72D058ULL /* FUN_B9848(size, 4, 0) */
#define NE_OPD_CURSOR      0x7467C8ULL /* FUN_27551C(state, i) */
#define NE_OPD_TEXT_STR    0x748490ULL /* FUN_27E4A8(text, utf8) -> text handle */
#define NE_OPD_USBD_SCAN   0x729158ULL /* FUN_855A8(dev, prev, type): static descriptor; type 0 = the next */
#define NE_OPD_USBD_OPEN   0x729188ULL /* FUN_85618(dev, endpoint descriptor or 0 = control): pipe */
#define NE_OPD_USBD_CLOSE  0x729170ULL /* FUN_855E4(pipe) */
#define NE_OPD_USBD_CTRL   0x729140ULL /* FUN_85538(pipe, request, buf, cb(result, count, arg), arg) */
#define NE_OPD_USBD_INTR   0x7290F8ULL /* FUN_85428(pipe, buf, len, cb(result, count, arg), arg) */
#define NE_OPD_USBD_ISO    0x7290E0ULL /* FUN_853DC(pipe, request, cb(status, request, arg), arg); data memcpy'd */
#define NE_OPD_UFS_OPEN    0x73F298ULL /* FUN_1ECC5C(0, path) -> fd; the hard disk's root */
#define NE_OPD_UFS_READ    0x73F2C8ULL /* FUN_1ED5CC(fd, offset, buf, size) -> bytes */
#define NE_OPD_UFS_CLOSE   0x73F280ULL /* FUN_1ECB10(fd) */
#define NE_OPD_TV_OFF      0x723920ULL /* FUN_126008(1): the TV and optical output get silence */
#define NE_TV_OFF          0x2456A74ULL /* u8: what the emulator's own headset driver wants there */
#define GA_BASE            0x4009C000ULL /* SPE 1 (spu_spu2) LS + 0x1C000: struct k at + 0x500 k */
#define GA_IDX             0x4009D400ULL /* +1 per finished buffer: (w-1)&3 .. (w-3)&3 complete */

/* menu model (state +0x50): count, then u32 items[] */
#define M_COUNT            8
#define M_ITEM(i)          (0xC + 4 * (i))
#define MENU_MAX           21                    /* room in the model (up to +0x60) */
#define ID_CTRL_SETTINGS   6
#define ID_PATCH           0x40                  /* ids from here: the patches' entries */
#define ID_DBG1            0x13                  /* last two items, drawn with the */
#define ID_DBG2            0x14                  /* debug flag only (count - 2) */
#define ID_HSLVL           0x60                  /* + level 0..10 (hsnestart.S text_thunk) */
#define ID_HSVOL           0x6B                  /* "Headset Volume: N" */
#define HS_LEVEL_MAX       10
#define HS_LEVEL_DEF       5

#define HS_RING            2048          /* stereo frames, power of two */
#define HS_FILL            1024          /* ring fill aimed for (21 ms) */
#define HS_REQS            3
#define HS_PKTS            8
#define HS_PKTMAX          192           /* 48 stereo frames */
#define HS_WHEEL_ID        0x52          /* HID report: 52 01 louder, 52 02 quieter, 52 00 released (Kraken V3) */

#define HS_RGB_AGAIN       1024          /* lighting again at 128, 256, 512, 1024 requests of
                                          * 8 ms: a headset just reset accepts it, then starts
                                          * its own effect */

extern char hs_rgb_path[], hs_next_opd[], hs_opd_ctl[], hs_opd_iso[], hs_opd_hid[];

struct hsu {                     /* the speaker, from the descriptors */
	u64 i0, epd;                 /* usbd's interface (alt 0) and endpoint descriptors */
	u32 itf, alt, ep, nch, mps, fctl;
};

struct hsreq {                   /* usbd isochronous request */
	u64 data;
	s32 frame, count;
	u16 len[8];                  /* bytes << 4 */
};

struct hsctl {
	u8 rt, r;
	u16 val, idx, len;           /* host order */
};

struct hs {
	volatile u32 alive, gen;
	u32 step, pdev, as_pend;
	s32 ctl, spk, slots;
	struct hsu u;
	struct hsctl c;
	u8 rate[4];
	struct hsreq q[HS_REQS];
	u32 run[HS_REQS];
	u32 ga, last, gw, gr, frac;
	s32 favg;
	u32 vol;                     /* level + 1 (0: not set) */
	volatile u32 hid_on, hgen;
	u32 hid_pend, hmps, hrun, hprev;
	s32 hpipe;
	u64 hi0, hepd;
	u8 hbuf[64];
	u32 level, cursor;           /* menu: 0 main list, 3 levels; the entry's index */
	u32 saved[1 + MENU_MAX];     /* main list: count, items */
	char label[32];
	u32 rgb_rec, rgb_left, rgb_off;      /* lighting: record (+ 1), reports to send */
	u32 rgb_busy, rgb_n;                 /* one under way; requests since the start */
	struct rgb_rec rgb[RGB_RECS];        /* the settings file, read once */
	u8 rgb_buf[RGB_REPORT_MAX];
	s16 ring[2 * HS_RING];
	u8 buf[HS_REQS][HS_PKTS * HS_PKTMAX];
};

static inline void sync(void)
{
	__asm__ volatile("sync" ::: "memory");
}

static void zero(volatile u8 *d, int n)
{
	while (n-- > 0)
		*d++ = 0;
}

/* *p = new if it still holds old */
static int cas64(volatile u64 *p, u64 old, u64 new)
{
	u64 cur;

	__asm__ volatile("1: ldarx %0,0,%1\n"
	                 "   cmpd %0,%2\n"
	                 "   bne- 2f\n"
	                 "   stdcx. %3,0,%1\n"
	                 "   bne- 1b\n"
	                 "2:"
	                 : "=&r"(cur) : "r"(p), "r"(old), "r"(new) : "cr0", "memory");
	return cur == old;
}

static struct hs *hs_get(void)
{
	return (struct hs *)U64(HS_PTR, 0);
}

/* the hook's previous function (the emulator's, or another patch's): OPD */
static u64 next_opd(int k)
{
	return U64(ADDR(hs_next_opd), 8 * k);
}

static u32 hs_volume(int set);

/* ---- PS menu ------------------------------------------------------------ */

static void set_cursor(u64 ctrl, u64 state, u32 i)
{
	U32(ctrl, 0x1C) = i;
	CALL2(NE_OPD_CURSOR, state, i);
}

/* level 3 (the levels) into the model, the main list kept; 0 puts it back */
static void menu_level(u64 ctrl, u64 state, struct hs *h, int level, u32 cursor)
{
	u64 m = U64(state, 0x50);
	u32 n = 0, i;

	if (!h->level)
		for (i = 0; i <= MENU_MAX; i++)
			h->saved[i] = U32(m, M_COUNT + 4 * i);
	if (!level) {
		for (i = 0; i <= MENU_MAX; i++)
			U32(m, M_COUNT + 4 * i) = h->saved[i];
	} else {
		for (i = 0; i <= HS_LEVEL_MAX; i++)
			U32(m, M_ITEM(n++)) = ID_HSLVL + i;
		U32(m, M_ITEM(n++)) = ID_DBG1;
		U32(m, M_ITEM(n++)) = ID_DBG2;
		U32(m, M_COUNT) = n;
	}
	h->level = (u32)level;
	set_cursor(ctrl, state, cursor);
}

/* page 1 entered: the main list again if the levels were left open, and the
 * entry (before "Controller Settings") while a headset streams */
void hm_enter(u64 ctrl, u64 state)
{
	struct hs *h = hs_get();
	u64 m = U64(state, 0x50);
	u32 n, i, at;

	if (h && h->level)
		menu_level(ctrl, state, h, 0, h->cursor);
	n = U32(m, M_COUNT);
	if (h && hs_volume(-1) <= HS_LEVEL_MAX && n < MENU_MAX) {
		for (i = 0; i < n && U32(m, M_ITEM(i)) != ID_HSVOL; i++)
			;
		for (at = 0; at < n && U32(m, M_ITEM(at)) != ID_CTRL_SETTINGS; at++)
			;
		while (at && at < n && U32(m, M_ITEM(at - 1)) >= ID_PATCH &&
		       U32(m, M_ITEM(at - 1)) < ID_HSVOL)
			at--;            /* patch entries: higher id first (netemu_chain) */
		if (i == n && at < n) {
			for (i = n; i > at; i--)
				U32(m, M_ITEM(i)) = U32(m, M_ITEM(i - 1));
			U32(m, M_ITEM(at)) = ID_HSVOL;
			U32(m, M_COUNT) = n + 1;
		}
	}
	CALL2(next_opd(0), ctrl, state);
}

void hm_cross(u64 ctrl, u64 state)
{
	struct hs *h = hs_get();
	u64 m = U64(state, 0x50);
	u32 cur = U32(ctrl, 0x1C), id;
	int k;

	id = cur < U32(m, M_COUNT) ? U32(m, M_ITEM(cur)) : 0;
	if (!h || id < ID_HSLVL || id > ID_HSVOL) {
		CALL2(next_opd(1), ctrl, state);
		return;
	}
	if (id == ID_HSVOL) {
		k = (int)hs_volume(-1);
		if (k > HS_LEVEL_MAX)
			return;                  /* headset gone */
		h->cursor = cur;
		menu_level(ctrl, state, h, 3, (u32)k);
	} else {
		hs_volume((int)(id - ID_HSLVL));
		menu_level(ctrl, state, h, 0, h->cursor);
	}
}

void hm_circle(u64 ctrl, u64 state)
{
	struct hs *h = hs_get();

	if (h && h->level)
		menu_level(ctrl, state, h, 0, h->cursor);
	else
		CALL2(next_opd(2), ctrl, state);
}

/* item text of ids 0x60..0x6B (hsnestart.S text_thunk) */
long hm_text(u64 text, u32 id)
{
	struct hs *h = hs_get();
	int i = 0, j;

	if (!h)
		return CALL2(NE_OPD_TEXT_STR, text, ADDR(hs_name));
	j = id == ID_HSVOL ? (int)hs_volume(-1) : (int)(id - ID_HSLVL);
	if (id == ID_HSVOL) {            /* "Headset Volume: " */
		U64(h->label, 0) = 0x4865616473657420ULL;
		U64(h->label, 8) = 0x566F6C756D653A20ULL;
		i = 16;
	}
	if (j > HS_LEVEL_MAX)
		j = 0;
	if (!j) {
		h->label[i++] = 'O';
		h->label[i++] = 'f';
		h->label[i++] = 'f';
	} else {
		if (j >= 10)
			h->label[i++] = '1';
		h->label[i++] = (char)('0' + j % 10);
	}
	h->label[i] = 0;
	return CALL2(NE_OPD_TEXT_STR, text, (u64)h->label);
}

/* ---- USB headset: two extra (per-interface) USB drivers are registered
 * before the emulator's HidUsb (hsnestart.S hreg_thunk; usbd offers each
 * device once per driver): the first claims the speaker's streaming
 * interface, the second the same device's HID interface (volume wheel). The
 * SPU2 SPE leaves each finished 256-frame buffer in its local store (4
 * structs, 0x500 apart, a counter +1 per buffer); the isochronous completions
 * (usbd's thread) copy the new ones into a ring and send 8 packets of 48
 * frames each. */
static u32 ule16(const volatile u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

static u32 le24(const volatile u8 *p)
{
	return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16;
}

/* the first streaming interface alt with 16-bit PCM, 1-2 channels, 48 kHz and an
 * isochronous OUT endpoint big enough for 1 ms */
static int hs_parse(u64 dev, struct hsu *u)
{
	const volatile u8 *p, *epd = 0;
	u32 itf = 0, alt = 0, as = 0, pcm = 0, fmt = 0, nch = 0, mps = 0, fctl = 0, i, n;

	for (p = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, 0, 2);;
	     p = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, (u64)p, 0)) {
		if (!p || p[1] == 4) {
			if (as && alt && pcm && fmt && epd && mps >= 96 * nch) {
				u->itf = itf;
				u->alt = alt;
				u->epd = (u64)epd;
				u->ep = epd[2];
				u->nch = nch;
				u->mps = mps;
				u->fctl = fctl;
				break;
			}
			if (!p || p[0] < 9)
				return 0;
			itf = p[2];
			alt = p[3];
			as = p[5] == 1 && p[6] == 2;
			pcm = fmt = nch = mps = fctl = 0;
			epd = 0;
			continue;
		}
		if (!as || p[0] < 4)
			continue;
		if (p[1] == 0x24 && p[2] == 1 && p[0] >= 7)
			pcm = ule16(p + 5) == 1;
		else if (p[1] == 0x24 && p[2] == 2 && p[0] >= 8 && p[3] == 1 &&
		         (p[4] == 1 || p[4] == 2) && p[5] == 2 && p[6] == 16) {
			n = p[7];
			if (!n)
				fmt = p[0] >= 14 && le24(p + 8) <= 48000 && le24(p + 11) >= 48000;
			else
				for (i = 0; i < n && 11 + 3 * i <= p[0]; i++)
					if (le24(p + 8 + 3 * i) == 48000)
						fmt = 1;
			nch = p[4];
		} else if (p[1] == 5 && p[0] >= 7 && !(p[2] & 0x80) && (p[3] & 3) == 1) {
			epd = p;
			mps = ule16(p + 4) & 0x7FF;
		} else if (p[1] == 0x25 && p[2] == 1)
			fctl = p[3] & 1;
	}
	for (p = 0; (p = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, (u64)p, 4));)
		if (p[0] >= 9 && p[2] == u->itf && p[3] == 0) {
			u->i0 = (u64)p;
			return 1;
		}
	return 0;
}

static u32 ls32(u64 a)
{
	u32 v = *(volatile u32 *)a;

	__asm__ volatile("eieio" ::: "memory");
	return v;
}

static void hs_copy(struct hs *h, u32 s)
{
	u64 base = GA_BASE + 0x500ULL * s, l, r;
	u32 b, i, j;
	s16 *d;

	if (h->gw - h->gr > HS_RING - 256)
		return;                      /* full: the consumer stalled */
	for (b = 0; b < 4; b++)          /* 4 blocks: 64 frames left, then 64 right, s16 */
		for (i = 0; i < 16; i++) {
			l = *(volatile u64 *)(base + 0x100 * b + 8 * i);
			r = *(volatile u64 *)(base + 0x100 * b + 0x80 + 8 * i);
			for (j = 0; j < 4; j++) {
				d = &h->ring[2 * (h->gw & (HS_RING - 1))];
				d[0] = (s16)(l >> (48 - 16 * j));
				d[1] = (s16)(r >> (48 - 16 * j));
				h->gw++;
			}
		}
}

static void hs_poll(struct hs *h)
{
	u32 w, k;

	if (!h->ga) {
		for (k = 0; k < 4; k++)      /* the SPU2's structs: PCM EA and DMA tag */
			if (ls32(GA_BASE + 0x500 * k + 0x440) != 0xE0000000u + 0x1000 * k ||
			    ls32(GA_BASE + 0x500 * k + 0x450) != k + 4)
				return;
		h->last = ls32(GA_IDX);
		zero((volatile u8 *)h->ring, 4 * HS_FILL);
		h->gr = 0;
		h->gw = HS_FILL;
		h->favg = HS_FILL << 8;
		h->frac = 0;
		h->ga = 1;
		return;
	}
	w = ls32(GA_IDX);
	if (w - h->last > 3)
		h->last = w - 3;             /* late: the older ones are being refilled */
	for (; h->last != w; h->last++)
		hs_copy(h, h->last & 3);
}

/* 8 packets of exactly 48 frames (the headset clicked on 47/49-frame packets):
 * the SPU2's clock (~47.97 kHz) is followed by linear interpolation, the step
 * (Q16 around 1.0, +-1 %) proportional to the averaged ring fill's error */
static void hs_fill(struct hs *h, u32 k)
{
	u8 *p = h->buf[k];
	u32 i, f, nch = h->u.nch, lv = h->vol ? h->vol - 1 : HS_LEVEL_DEF, step = 65536;
	s32 l, r, m, g, adj;
	const s16 *a, *b;

	/* level 10 = 0 dB, 3 dB a step, 0 = off */
	g = !lv ? 0 : (s32)((lv & 1 ? 23198 : 32768) >> ((HS_LEVEL_MAX - lv) / 2));
	hs_poll(h);
	if (h->ga) {
		h->favg += ((s32)((h->gw - h->gr) << 8) - h->favg) >> 4;
		adj = (((h->favg >> 8) - HS_FILL) * 3) / 4;
		if (adj > 655)
			adj = 655;
		else if (adj < -655)
			adj = -655;
		step = (u32)(65536 + adj);
	}
	for (i = 0; i < HS_PKTS; i++) {
		for (f = 0; f < 48; f++) {
			l = r = 0;
			if (h->gw - h->gr >= 2 && h->gw - h->gr <= HS_RING) {
				a = &h->ring[2 * (h->gr & (HS_RING - 1))];
				b = &h->ring[2 * ((h->gr + 1) & (HS_RING - 1))];
				m = (s32)(h->frac >> 1);             /* Q15 fraction */
				l = a[0] + (((b[0] - a[0]) * m) >> 15);
				r = a[1] + (((b[1] - a[1]) * m) >> 15);
				l = (l * g) >> 15;
				r = (r * g) >> 15;
				h->frac += step;
				h->gr += h->frac >> 16;
				h->frac &= 0xFFFF;
			}
			if (nch == 2) {
				p[0] = (u8)l;
				p[1] = (u8)(l >> 8);
				p[2] = (u8)r;
				p[3] = (u8)(r >> 8);
				p += 4;
			} else {
				m = (l + r) >> 1;
				p[0] = (u8)m;
				p[1] = (u8)(m >> 8);
				p += 2;
			}
		}
		h->q[k].len[i] = (u16)(48 * 2 * nch << 4);
	}
}

/* The emulator's own switch, made for Sony's wireless headset (USB 12BA:003x,
 * FUN_CB984): the SPU2 SPE reads it for every buffer (LS 0x35150) and hands
 * the audio hardware the game's sound (0) or a buffer of silence (1; EA
 * 0x800004000, cleared at start, written by nobody). What the SPE leaves for
 * us does not change. One store, so any thread may do it. */
static void hs_tv(int off)
{
	CALL1(NE_OPD_TV_OFF, off ? 1 : *(volatile u8 *)NE_TV_OFF);
}

/* a request is not under way any more; without any the headset is silent */
static void hs_drop(struct hs *h)
{
	if (--h->slots <= 0)
		hs_tv(0);
}

static void hs_rgb_start(struct hs *h);

static long hs_submit(struct hs *h, u32 k)
{
	struct hsreq *q = &h->q[k];

	hs_fill(h, k);
	q->data = (u64)h->buf[k];
	q->frame = 0;
	q->count = HS_PKTS;
	sync();
	return CALL4(NE_OPD_USBD_ISO, h->spk, (u64)q, ADDR(hs_opd_iso), (u64)h->gen << 3 | k);
}

void hs_iso_cb(long status, u64 res, u64 arg)
{
	struct hs *h = hs_get();
	u32 k = arg & 7;

	(void)res;
	if (!h || !h->alive || arg >> 3 != h->gen || k >= HS_REQS)
		return;
	if ((s32)status) {
		if (++h->run[k] >= 8) {      /* this request keeps failing: let it go */
			hs_drop(h);
			return;
		}
	} else
		h->run[k] = 0;
	if (h->ga)
		hs_tv(1);                    /* each time: a reset of the game clears it */
	if (hs_submit(h, k))
		hs_drop(h);
	if (h->rgb_n < HS_RGB_AGAIN) {
		h->rgb_n++;
		if (h->rgb_n >= 128 && !(h->rgb_n & (h->rgb_n - 1)) && !h->rgb_busy)
			hs_rgb_start(h);
	}
}

static long hs_ctl(struct hs *h, u32 rt, u32 r, u32 val, u32 idx, u32 len, u64 buf)
{
	h->c.rt = (u8)rt;
	h->c.r = (u8)r;
	h->c.val = (u16)val;
	h->c.idx = (u16)idx;
	h->c.len = (u16)len;
	sync();
	return CALL5(NE_OPD_USBD_CTRL, h->ctl, (u64)&h->c, buf, ADDR(hs_opd_ctl), h->gen);
}

/* ---- lighting ----------------------------------------------------------- */

/* the settings file, once, in the first headset's probe (thread context) */
static void hs_rgb_load(struct hs *h)
{
	long fd = CALL2(NE_OPD_UFS_OPEN, 0, ADDR(hs_rgb_path));

	if ((s32)fd < 0)
		return;
	if ((s32)CALL4(NE_OPD_UFS_READ, fd, 0, (u64)h->rgb, RGB_FILE_SIZE) != RGB_FILE_SIZE)
		zero((volatile u8 *)h->rgb, sizeof h->rgb);
	CALL1(NE_OPD_UFS_CLOSE, fd);
}

/* the record of this device (VID/PID from its device descriptor) */
static void hs_rgb_find(struct hs *h, u64 dev)
{
	const volatile u8 *d = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, 0, 1);
	u32 i;

	h->rgb_rec = 0;
	for (i = 0; d && d[0] >= 18 && i < RGB_RECS; i++)
		if (h->rgb[i].magic == RGB_MAGIC && h->rgb[i].vid == ule16(d + 8) &&
		    h->rgb[i].pid == ule16(d + 10))
			h->rgb_rec = i + 1;
}

/* the next report, one after the other; a refused one ends it */
static void hs_rgb_next(struct hs *h)
{
	const struct rgb_rec *r;
	u32 val;
	int n;

	if (!h->rgb_left)
		return;
	h->rgb_left--;
	r = &h->rgb[h->rgb_rec - 1];
	n = rgb_report(r, &h->rgb_off, h->rgb_buf, &val);
	if (n <= 0 || hs_ctl(h, 0x21, 0x09, val, r->itf, (u32)n, (u64)h->rgb_buf))
		h->rgb_left = 0;
	else
		h->rgb_busy = 1;
}

static void hs_rgb_start(struct hs *h)
{
	h->rgb_off = 0;
	h->rgb_left = h->rgb_rec ? h->rgb[h->rgb_rec - 1].count : 0;
	hs_rgb_next(h);
}

/* step 0 SET_INTERFACE (speaker alt), 1 SET_CUR 48000 on its endpoint, 2 stream,
 * then the lighting's reports */
static void hs_next(struct hs *h)
{
	long r = 0;
	u32 k;

	if (h->step == 0)
		r = hs_ctl(h, 0x01, 0x0B, h->u.alt, h->u.itf, 0, 0);
	else if (h->step == 1 && h->u.fctl) {
		h->rate[0] = 0x80;           /* 48000, 3 bytes LE */
		h->rate[1] = 0xBB;
		h->rate[2] = 0;
		r = hs_ctl(h, 0x22, 0x01, 0x0100, h->u.ep, 3, (u64)h->rate);
	} else {
		h->step = 2;
		h->ga = 0;
		h->slots = 0;
		for (k = 0; k < HS_REQS; k++) {
			h->run[k] = 0;
			if (!hs_submit(h, k))
				h->slots++;
		}
		if (!h->slots)
			h->alive = 0;
		h->rgb_busy = h->rgb_n = 0;
		hs_rgb_start(h);
		return;
	}
	if (r)
		h->alive = 0;
}

void hs_ctl_cb(long result, long count, u64 arg)
{
	struct hs *h = hs_get();

	(void)count;
	if (!h || !h->alive || arg != h->gen)
		return;
	if (h->step >= 2) {
		h->rgb_busy = 0;
		hs_rgb_next(h);
		return;
	}
	if ((s32)result && h->step == 0) {
		h->alive = 0;                /* no speaker alt: nothing to stream */
		return;
	}
	h->step++;                       /* a refused SET_CUR: the device's rate */
	hs_next(h);
}

/* the first HID interface (alt 0) with an interrupt IN endpoint */
static int hs_hid_find(u64 dev, struct hs *h)
{
	const volatile u8 *p, *i = 0;

	for (p = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, 0, 2); p;
	     p = (const volatile u8 *)CALL3(NE_OPD_USBD_SCAN, dev, (u64)p, 0)) {
		if (p[1] == 4)
			i = p[0] >= 9 && p[3] == 0 && p[5] == 3 ? p : 0;
		else if (i && p[1] == 5 && p[0] >= 7 && (p[2] & 0x80) && (p[3] & 3) == 3) {
			h->hi0 = (u64)i;
			h->hepd = (u64)p;
			h->hmps = ule16(p + 4) & 0x7FF;
			if (h->hmps > sizeof h->hbuf)
				h->hmps = sizeof h->hbuf;
			return 1;
		}
	}
	return 0;
}

static long hs_hid_read(struct hs *h)
{
	return CALL5(NE_OPD_USBD_INTR, h->hpipe, (u64)h->hbuf, h->hmps, ADDR(hs_opd_hid), h->hgen);
}

/* volume wheel: one level per notch, on the press (52 01 / 52 02) */
void hs_hid_cb(long result, long count, u64 arg)
{
	struct hs *h = hs_get();
	u32 b, lv;

	if (!h || !h->hid_on || arg != h->hgen)
		return;
	if ((s32)result) {
		if (++h->hrun >= 50) {
			h->hid_on = 0;
			return;
		}
	} else {
		h->hrun = 0;
		if (count >= 2 && h->hbuf[0] == HS_WHEEL_ID) {
			b = h->hbuf[1] & 3;
			lv = h->vol ? h->vol - 1 : HS_LEVEL_DEF;
			if ((b & 1) && !(h->hprev & 1) && lv < HS_LEVEL_MAX)
				lv++;
			else if ((b & 2) && !(h->hprev & 2) && lv)
				lv--;
			h->vol = lv + 1;
			h->hprev = b;
		}
	}
	if (hs_hid_read(h))
		h->hid_on = 0;
}

/* the second driver (hsnestart.S hs_hops): the HID interface of the device whose
 * speaker the first one took */
long hs_hid_probe(u64 dev, u64 out)
{
	struct hs *h = hs_get();

	if (!h || !out || !(h->alive || h->as_pend) || (u32)dev != h->pdev || h->hid_on || h->hid_pend ||
	    !hs_hid_find(dev, h))
		return -1;
	h->hid_pend = 1;
	*(volatile u64 *)out = h->hi0;
	return 0;
}

long hs_hid_attach(u64 dev)
{
	struct hs *h = hs_get();

	if (!h || !h->hid_pend || (u32)dev != h->pdev)
		return -1;
	h->hid_pend = 0;
	h->hpipe = (s32)CALL2(NE_OPD_USBD_OPEN, dev, h->hepd);
	if (h->hpipe < 0)
		return -1;
	h->hgen++;
	h->hrun = 0;
	h->hprev = 0;
	sync();
	h->hid_on = 1;
	if (hs_hid_read(h))
		h->hid_on = 0;
	return 0;
}

long hs_probe(u64 dev, u64 out)
{
	struct hs *h = hs_get();
	struct hsu u;
	u32 i;
	u64 q;

	if ((h && (h->alive || h->as_pend)) || !out)
		return -1;
	zero((volatile u8 *)&u, sizeof(u));
	if (!hs_parse(dev, &u))
		return -1;
	if (!h) {
		q = (u64)CALL3(NE_OPD_ALLOC, sizeof(struct hs), 4, 0);
		if (!q)
			return -1;
		zero((volatile u8 *)q, sizeof(struct hs));
		((struct hs *)q)->vol = HS_LEVEL_DEF + 1;
		hs_rgb_load((struct hs *)q);
		sync();
		cas64((volatile u64 *)HS_PTR, 0, q);
		h = hs_get();
	}
	for (i = 0; i < sizeof(u) / 4; i++)
		((u32 *)&h->u)[i] = ((u32 *)&u)[i];
	hs_rgb_find(h, dev);
	h->pdev = (u32)dev;
	h->as_pend = 1;
	*(volatile u64 *)out = u.i0;
	return 0;
}

long hs_attach(u64 dev)
{
	struct hs *h = hs_get();
	long ctl, spk;

	if (!h || (u32)dev != h->pdev || h->alive || !h->as_pend)
		return -1;
	h->as_pend = 0;
	ctl = CALL2(NE_OPD_USBD_OPEN, dev, 0);
	spk = CALL2(NE_OPD_USBD_OPEN, dev, h->u.epd);
	if ((s32)ctl < 0 || (s32)spk < 0) {
		if ((s32)ctl >= 0)
			CALL1(NE_OPD_USBD_CLOSE, ctl);
		if ((s32)spk >= 0)
			CALL1(NE_OPD_USBD_CLOSE, spk);
		return -1;
	}
	h->ctl = (s32)ctl;
	h->spk = (s32)spk;
	h->step = 0;
	h->gen++;
	sync();
	h->alive = 1;
	hs_next(h);
	return 0;
}

/* both drivers: the headset is gone */
long hs_detach(u64 dev)
{
	struct hs *h = hs_get();

	if (h && (u32)dev == h->pdev) {
		if (h->alive)
			hs_tv(0);
		h->alive = 0;
		h->gen++;                    /* completions still in flight are stale */
		h->hid_on = 0;
		h->hgen++;
		h->as_pend = h->hid_pend = 0;
	}
	return 0;
}

/* set >= 0: the level; returns the level, or > HS_LEVEL_MAX without a streaming headset */
static u32 hs_volume(int set)
{
	struct hs *h = hs_get();

	if (!h || !h->alive)
		return HS_LEVEL_MAX + 1;
	if (set >= 0 && set <= HS_LEVEL_MAX)
		h->vol = (u32)set + 1;
	return h->vol ? h->vol - 1 : HS_LEVEL_DEF;
}
