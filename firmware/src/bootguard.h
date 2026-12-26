/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE BOOT-LOOP GUARD'S DECISION, WITH NO REGISTER IN IT (P0 2026-12-26).
 *
 * What happened: a boot that ends before its first 30 s leaves `pending` up (main.c arms it in fm1_cstart and only
 * the main loop clears it). The next boot counts that as a failure, and the one after it goes straight into
 * "usb_update_mode" -- a core reset into the bootloader with the panel never initialised. That is what the owner
 * saw: the splash, one restart, and then a dark unit that is not a dead unit but one waiting for M-Flasher.
 *
 * Two things were wrong with the rule, and both are here instead of in the boot:
 *
 *   1. THE FIRST FAILURE DID NOT BUY A SAFE BOOT. It counted, and the boot that followed tried the same restored
 *      session again: whatever state the last run had written (a page, a project section, a preset bank) was read
 *      back and drawn by the very code that had just failed. A second identical failure was then inevitable.
 *      BG_SAFE is that escape: no session restore, no second core, the defaults plus the UI. A unit that recovers
 *      this way boots normally next time, because the failure count is cleared only by a run that lived 30 s.
 *   2. THE SECOND FAILURE WENT TO UBOOT WITHOUT SAYING SO. It still does -- UBOOT is the only path M-Flasher can
 *      write through -- but main.c now paints the fact that it is in it (SAFE BOOT / USB UPDATE) and this header
 *      keeps the counter honest: reaching UBOOT clears `failed`, so the guard cannot latch the unit in a loop with
 *      no way back once the cause is gone.
 *
 * tests/bootguard_test.c drives every transition with its own counts; class: host x86-64.
 */
#ifndef BOOTGUARD_H
#define BOOTGUARD_H
#include <stdint.h>

#define BG_GO 0      /* the previous boot lived: nothing to do */
#define BG_SAFE 1    /* one failed boot: boot without the restored session or the second core */
#define BG_UBOOT 2   /* two in a row: USB update mode (M-Flasher), the only writer path */

/* pending: the word fm1_cstart left up (1 = the last run did not reach its first 30 s).
 * failed: counted across boots, in .noinit. Returns one of BG_*, and updates *failed. */
static inline int bg_step(uint32_t pending, uint32_t *failed)
{
    if (!pending)                /* the last run reached 30 s: the counter starts from zero */
        return BG_GO;
    if (++*failed < 2u)
        return BG_SAFE;          /* one failure: try the unit's defaults, not the state that failed */
    *failed = 0;                 /* two in a row: reset the count BEFORE leaving for UBOOT, so a unit whose */
    return BG_UBOOT;             /* cause is gone boots normally after M-Flasher (no latched failure) */
}

#endif
