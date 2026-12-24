/*
 * PS3-Headset-Output - every sound of the PS3 in a USB headset.
 * Licensed under GPLv2 - see LICENSE.
 */
#ifndef HSOUT_PLUGIN_H
#define HSOUT_PLUGIN_H

#include <stdint.h>

#define HSOUT_LOG_FILE "/dev_hdd0/tmp/headset_output.log"
#define HSOUT_POLL_MS  10

/* headset.c */
void headset_init(void);
void headset_poll(void);
void headset_shutdown(void);

/* util.c */
void hs_notify(const char *msg);
void hs_log(const char *stage);
void hs_log_hex(const char *stage, uint32_t value);
void hs_log_reset(void);

#endif
