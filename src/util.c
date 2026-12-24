/*
 * PS3-Headset-Output - XMB notifications and the log file.
 *
 * vshtask's notification function has no SDK stub. It is taken from the
 * VSH's own import table: the table of import stubs starts at
 * *(0x1008C) + 0x984 in the process ELF (the layout VSH plugins commonly
 * use). Each stub holds the library
 * name and its tables of NIDs and function descriptors. Every pointer read
 * from there is range checked, so on another layout the lookup comes back
 * empty instead of faulting.
 *
 * Licensed under GPLv2 - see LICENSE.
 */
#include <string.h>
#include <cell/cell_fs.h>

#include "plugin.h"

#define NID_VSHTASK_NOTIFY 0xA02D46E7u   /* vshtask_notify(int, const char *) */

#define STUB_COUNT    0x06   /* u16: entries                 */
#define STUB_NAME     0x10   /* u32: char *library           */
#define STUB_FNID_TAB 0x14   /* u32: u32 nid[]               */
#define STUB_FUNC_TAB 0x18   /* u32: u32 descriptor[]        */
#define ADDR_MIN      0x00010000u
#define ADDR_MAX      0x10000000u

static int plausible(uint32_t a)
{
	return a >= ADDR_MIN && a < ADDR_MAX;
}

static void *vsh_import(const char *library, uint32_t nid)
{
	uint32_t table = *(volatile uint32_t *)0x1008C;
	int guard, i;

	if (!plausible(table) || !plausible(table + 0x984))
		return NULL;
	table += 0x984;
	for (guard = 0; guard < 512; guard++, table += 4) {
		uint32_t stub = *(uint32_t *)(uintptr_t)table;
		uint32_t name, nids, funcs;
		uint16_t count;

		if (!stub)
			break;
		if (!plausible(stub))
			continue;
		count = *(uint16_t *)(uintptr_t)(stub + STUB_COUNT);
		name  = *(uint32_t *)(uintptr_t)(stub + STUB_NAME);
		nids  = *(uint32_t *)(uintptr_t)(stub + STUB_FNID_TAB);
		funcs = *(uint32_t *)(uintptr_t)(stub + STUB_FUNC_TAB);
		if (!plausible(name) || !plausible(nids) || !plausible(funcs) ||
		    !count || count > 4096 ||
		    strcmp(library, (const char *)(uintptr_t)name) != 0)
			continue;
		for (i = 0; i < count; i++)
			if (((uint32_t *)(uintptr_t)nids)[i] == nid)
				return (void *)(uintptr_t)((uint32_t *)(uintptr_t)funcs)[i];
	}
	return NULL;
}

void hs_notify(const char *msg)
{
	static int (*notify)(int, const char *);
	static int tried;

	if (!tried) {
		tried = 1;
		notify = (int (*)(int, const char *))vsh_import("vshtask",
		                                                 NID_VSHTASK_NOTIFY);
	}
	if (notify)
		notify(0, msg);
}

/* One line per step, written and closed at once: if the console hangs, the
 * file still shows how far the plugin got. */
static void log_write(const char *line, int len, int flags)
{
	int fd;
	uint64_t done;

	if (cellFsOpen(HSOUT_LOG_FILE, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | flags,
	               &fd, NULL, 0) == CELL_FS_SUCCEEDED) {
		cellFsWrite(fd, line, (uint64_t)len, &done);
		cellFsClose(fd);
	}
}

void hs_log_reset(void)
{
	log_write("", 0, CELL_FS_O_TRUNC);
}

void hs_log_hex(const char *stage, uint32_t value)
{
	static const char hex[] = "0123456789ABCDEF";
	char line[64];
	int n = 0, i;

	while (stage[n] && n < 48) {
		line[n] = stage[n];
		n++;
	}
	if (value != 0xFFFFFFFFu) {
		line[n++] = '=';
		line[n++] = '0';
		line[n++] = 'x';
		for (i = 28; i >= 0; i -= 4)
			line[n++] = hex[(value >> i) & 15];
	}
	line[n++] = '\n';
	log_write(line, n, CELL_FS_O_APPEND);
}

void hs_log(const char *stage)
{
	hs_log_hex(stage, 0xFFFFFFFFu);
}
