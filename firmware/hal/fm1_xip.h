/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM-1 XIP window: flash offset off (>= 0x4000, the app area start) reads
 * at CPU address 0x02000000 + off - 0x4000 through the SFC/cache. Data
 * outside the plain (unencrypted) window reads decrypted: see
 * fm1_flash.h fl_plain_window_init. */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"

#define FM1_XIP(off) (0x02000000u + (uint32_t)(off) - 0x4000u)

FM1_INLINE const uint8_t *fm1_xip_ptr(uint32_t off) { return (const uint8_t *)FM1_XIP(off); }

/* (v3.4.13) WHICH REGION AN ADDRESS IS IN. The crash report names where the PC was and may not guess: these
 * are the two windows the firmware's code runs from -- the XIP image (above) and the RAM code the linker
 * places in RAMTEXT (app.ld, 0x01C00000..0x01C7FFFF). The boundaries stay here, with the rest of the map, so
 * no other file carries a bare hardware address (the tree's lint rejects one outside hal/). */
#define FM1_XIP_LO 0x02000000u
#define FM1_XIP_HI 0x02100000u
#define FM1_RAM_LO 0x01C00000u
#define FM1_RAM_HI 0x01C80000u
FM1_INLINE int fm1_addr_in_xip(uint32_t a) { return a >= FM1_XIP_LO && a < FM1_XIP_HI; }
FM1_INLINE int fm1_addr_in_ram(uint32_t a) { return a >= FM1_RAM_LO && a < FM1_RAM_HI; }
