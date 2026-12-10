/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) THE CRASH RECORD'S TYPE, SEPARATE FROM THE INTERRUPT CONTROLLER.
 *
 * fm1_irq.h needs the record, and so do the decoder (src/crash_info.h) and the tests, which build on the
 * host where fm1_irq.h's pi32v2 inline asm cannot. The type and its log therefore live here, with no
 * register access and no dependencies beyond stdint.h; fm1_irq.h includes this and only adds the code
 * that fills it.
 */
#pragma once
#include <stdint.h>

#define FM1_CRASH_MAGIC 0x43525348u          /* "CRSH" */
typedef struct {
    uint32_t magic, count, vec, pc, rets, emu, dbg, sp, psr, icfg, uptime_ms;
    uint32_t etm[4];                          /* the branch trace: where it came from, four PCs back */
    uint32_t early;                          /* consecutive crashes < 3 s after boot */
    /* (FASE 3/9) what the report was missing to name a cause: which core, what the main loop was doing
     * (the same breadcrumbs a WDT reset leaves), how much stack the run had used, whether the report
     * itself faulted, and the reset that started the run */
    uint32_t core, nested, stk_used, stage, page, home, reset;
} fm1_crash_t;

#define FM1_CRASH_LOG 1u                     /* how many records the console can still print (FASE 8/9: was 4;
                                              * the extra three cost 276 B of .noinit, and the window cannot
                                              * grow: it ends at 0x01C7FD50 where boot_info/mailboxes start.
                                              * fm1_crash, the record the crash page reads, is untouched) */
/* Not static: .noinit holds whatever the last run (or power-on) left, and a
 * file-local object would let the compiler assume its zero initial value and
 * fold the magic check away. */
fm1_crash_t fm1_crash __attribute__((section(".noinit")));
fm1_crash_t fm1_crash_log[FM1_CRASH_LOG] __attribute__((section(".noinit")));   /* the last ones, by `count` */
uint32_t fm1_crash_log_ord __attribute__((section(".noinit")));

/* (FASE 6) THE REGISTERS THE FAULT ITSELF CARRIED, kept apart from the record on purpose. .noinit is exactly
 * at its 15 696 B (proj_slot 15 360 + these diagnostics), so growing fm1_crash_t by eight words would break a
 * window with no margin at all -- the same reason FM1_CRASH_LOG sits at one record. These words are read by the
 * red screen while the fault is being reported (firmware/src/main.c) and by nothing after the reboot, so they
 * live in .bss, which has room. On a bad pointer the address is usually in r0/r1 and the base in r4, which is
 * what a fault that reads off the end of a table leaves behind. */
uint32_t fm1_fault_r[8];                     /* r0..r7 of the interrupted context */

/* (FASE 3/9) ONE ENTRY PER CRASH OR HANG, so the red screen is not the only evidence: after a reboot the
 * console's `crash` still prints the last four (vec, pc, cause, the stage of the main loop, the stack). */
static void fm1_crash_log_add(const fm1_crash_t *c)
{
    uint32_t i = c->count % (uint32_t)FM1_CRASH_LOG;
    fm1_crash_log[i] = *c;
    fm1_crash_log_ord++;
}
