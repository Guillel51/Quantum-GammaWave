/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/4 2026-12-28) WHAT SEPARATES A MASK LEFT ON FROM A CHIP THAT STOPPED.
 *
 * The v3.6.0 capture could not be placed in either family: HANG (WDT), VEC FFFFFFFF, LOOP 69 916 ms, EMU 0x0E,
 * DBG 00000000. The new witnesses answer it:
 *
 *   /IRQ  (fm1_cr_marks, raised by the boot from the interrupt depth the dead run left in .noinit) -> the mask was on.
 *   emu   (10 kHz tick since the loop's last beat) >= 100 ms -> interrupts were still being taken, so the loop stopped.
 *   dbg   (core 1's pass count) -> core 1 does not take core 0's mask and does not read core 0's clocks.
 *
 * The tick alone cannot separate the two families, and that is the point: with interrupts masked TIMER5 does not run
 * either, so a mask and a dead chip both show emu under the line. Core 1's beat is the witness that can.
 *
 * The one reading this test refuses to make: a zero dbg on a build before v3.6.5 proves nothing, because .bss zeroed
 * the beat before the boot could read it. The v3.6.0 capture is exactly that case.
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/src/crash_info.h"

static int bad;
static void check(const char *what, int ok)
{
    printf("family: %-64s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

static void hang(fm1_crash_t *c, uint32_t err_ticks, uint32_t beat, int masked)
{
    memset(c, 0, sizeof *c);
    c->magic = FM1_CRASH_MAGIC;
    c->vec = 0xFFFFFFFFu;                 /* no vector: a hang, not a fault */
    c->emu = err_ticks;                   /* ticks after the loop's last beat, 10 kHz */
    c->dbg = beat;                        /* core 1's pass count, from .noinit since v3.6.5 */
    c->nested = FM1_CR_FULL | (masked ? FM1_CR_IROFF : 0u);
}

int main(void)
{
    fm1_crash_t c;

    /* 1. the mask, with the tick dead and core 1 still moving: the mark names it, and so does the beat */
    hang(&c, 0u, 4000u, 1);
    check("mask on, tick dead, core 1 moving -> MASK", cr_family(&c) == (uint32_t)CR_FAM_MASK);

    /* 2. the mask even when nothing moved: the mark is the direct answer and does not need a clock */
    hang(&c, 0u, 0u, 1);
    check("mask on, nothing moving -> MASK (the mark wins)", cr_family(&c) == (uint32_t)CR_FAM_MASK);

    /* 3. no mark, the tick died and core 1's beat died with it: the chip stopped */
    hang(&c, 0u, 0u, 0);
    check("no mask, tick dead, core 1 dead -> CHIP", cr_family(&c) == (uint32_t)CR_FAM_CHIP);

    /* 4. no mark, tick dead, core 1 alive: core 0 stopped, the silicon did not. This is CORE1_ONLY, not CHIP */
    hang(&c, 14u, 900u, 0);
    check("no mask, tick dead, core 1 alive -> not CHIP", cr_family(&c) != (uint32_t)CR_FAM_CHIP);
    check("  and the class names CORE1_ONLY", cr_stop_class(&c) == (uint32_t)CR_STOP_CORE1_ONLY);

    /* 5. no mark, the tick outlived the loop for 100 ms or more: interrupts were being taken, the loop stopped */
    hang(&c, 1000u, 7u, 0);
    check("no mask, tick alive 100 ms -> not MASK and not CHIP",
          cr_family(&c) != (uint32_t)CR_FAM_MASK && cr_family(&c) != (uint32_t)CR_FAM_CHIP);
    check("  and the class is the loop, not the core", cr_stop_class(&c) == (uint32_t)CR_STOP_LOOP_SPIN);

    /* 6. the 100 ms line itself: 999 ticks is "the tick died with the loop", 1000 is "it outlived it" */
    hang(&c, 999u, 0u, 0);
    check("999 ticks reads as a dead tick", cr_stop_class(&c) == (uint32_t)CR_STOP_CPU_GONE);
    hang(&c, 1000u, 0u, 0);
    check("1000 ticks reads as a live tick", cr_stop_class(&c) == (uint32_t)CR_STOP_LOOP_SPIN);

    /* 7. a fault is not this family */
    hang(&c, 0u, 0u, 0);
    c.vec = 0x020591C0u;
    check("a vector is not a hang of this family", cr_family(&c) == (uint32_t)CR_FAM_UNKNOWN);

    /* 8. the unit's own v3.6.0 capture, as v3.6.0 wrote it: no mark existed, emu = 14, dbg = 0 */
    hang(&c, 0x0Eu, 0u, 0);
    c.etm[0] = 69916u;
    c.nested = FM1_CR_FULL;
    check("the v3.6.0 capture reads CHIP *only if its zero beat is trusted*", cr_family(&c) == (uint32_t)CR_FAM_CHIP);
    check("  and this test says in the same breath that v3.6.0 could not write a beat at all",
          c.dbg == 0u);   /* .bss zeroed fm1_c1_beat: the field is the defect, not a reading */

    if (bad) {
        printf("hang family: %d FAIL\n", bad);
        return 1;
    }
    printf("hang family: ok (mask and stopped chip are separated by /IRQ, the 100 ms tick line and core 1's beat; "
           "a zero beat before v3.6.5 settles nothing)\n");
    return 0;
}
