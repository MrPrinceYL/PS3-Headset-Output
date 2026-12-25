/*
 * PS3-Headset-Output - the lighting settings file.
 *
 * Written by the HeadsetRGB app (app/), read by the plugin (rgb.c) and by
 * the PS2 emulator part (ps2_netemu/src/hsne.c). A record holds one
 * headset's settings and the finished HID reports for them, so the two
 * readers only send what is there and know no headset protocol.
 *
 * Big-endian (the PS3's), always RGB_FILE_SIZE bytes, unused records zero.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#ifndef RGB_FILE_H
#define RGB_FILE_H

#define RGB_FILE       "/dev_hdd0/tmp/headset_rgb.bin"   /* hsnestart.S: without /dev_hdd0 */
#define RGB_MAGIC      0x48524742u                       /* "HRGB" */
#define RGB_RECS       8
#define RGB_FILE_SIZE  4096
#define RGB_DATA       464
#define RGB_COLORS     10
#define RGB_REPORT_MAX 528

struct rgb_rec {
	unsigned int   magic;                  /* RGB_MAGIC, 0 = unused */
	unsigned short vid, pid;
	unsigned char  itf;                    /* HID interface number */
	unsigned char  count;                  /* reports in data[] */
	unsigned short size;                   /* bytes used in data[] */
	unsigned char  mode, bright, speed, pad;   /* the app's settings */
	unsigned char  color[RGB_COLORS][3];
	unsigned char  pad2[2];
	/* reports: {u8 type, u8 n, u16 len, u8 bytes[n]}; type 2 output,
	 * 3 feature; bytes[0] = report id (0: not sent); the report is len
	 * bytes with the id, zeros from n on */
	unsigned char  data[RGB_DATA];
};

/* The report at data + off as SET_REPORT data in buf (RGB_REPORT_MAX bytes):
 * its length, wValue in *val, *off on the next one; 0 when it is malformed. */
static inline int rgb_report(const volatile struct rgb_rec *r, unsigned int *off,
                             volatile unsigned char *buf, unsigned int *val)
{
	const volatile unsigned char *p = r->data + *off;
	unsigned int n, len, skip, i;

	if (r->size > RGB_DATA || *off + 5 > r->size)
		return 0;
	n = p[1];
	len = (unsigned int)p[2] << 8 | p[3];
	if (!n || *off + 4 + n > r->size || n > len || len > RGB_REPORT_MAX)
		return 0;
	skip = p[4] == 0;                      /* no report ids on this device */
	for (i = skip; i < len; i++)
		buf[i - skip] = i < n ? p[4 + i] : 0;
	*val = (unsigned int)p[0] << 8 | p[4];
	*off += 4 + n;
	return (int)(len - skip);
}

#endif
