/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_PROBE_H
#define SRCL_PROBE_H
#include <linux/ioctl.h>
#include <linux/types.h>
#define SRCL_PROBE_VERSION 1U
/* Read-only bridge handshake. No raw addresses, handles or write commands. */
struct srcl_probe_info {
    __u32 version;
    __u32 size;
    __u32 features;
    __u32 reserved;
};
#define SRCL_PROBE_INFO _IOR('S', 0x40, struct srcl_probe_info)
#endif
