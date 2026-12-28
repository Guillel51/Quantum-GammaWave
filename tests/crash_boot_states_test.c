/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 7/10 2026-12-28) THE SAME FIRMWARE, SIX DIFFERENT POWER-ONS.
 *
 * hal/fm1_crash.h and src/crash_info.h are portable, so the decisions the boot makes about a previous run can be
 * driven on the host instead of argued about in the source. Each case below is a state a real .noinit can hold after
 * a power cycle, and the question is always the same: does the firmware invent evidence it does not have?
 *
 *   1. cold, RAM never held anything      0xFF everywhere: no record, no class, no page
 *   2. a watchdog record from the last run  the hang, with the class the witnesses name
 *   3. a CPU exception's record             a fault: not a hang of any family
 *   4. a torn record                       the magic arrived, the rest did not
 *   5. a mask left on                      the mark alone must say MASK
 *   6. the same incident already shown     no page twice; a boot loop is broken after two rounds
 *
 * The 0xFF case is the one that has bitten this tree before: a cold .noinit reads `vec = 0xFFFFFFFF` across RAM that
 * did not survive, which is the hang's own vector. Every reader must ask the magic first.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define FM1_STACK_NO_HW
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/src/crash_info.h"

static int fails;

static void eq_u(const char *what, uint32_t got, uint32_t want)
{
    printf("  %-62s %s", what, got == want ? "ok" : "FAIL");
    if (got != want) {
        printf(" (got %u, want %u)", got, want);
        fails++;
    }
    printf("\n");
}

static void cold(void) { memset(&fm1_crash, 0xFF, sizeof fm1_crash); }

static void hang_record(void)
{
    memset(&fm1_crash, 0, sizeof fm1_crash);
    fm1_crash.magic = FM1_CRASH_MAGIC;
    fm1_crash.count = 7u;
    fm1_crash.vec = 0xFFFFFFFFu;
    fm1_crash.emu = 40000u;                  /* 4 s of ticks after the loop: the clock outlived it */
    fm1_crash.dbg = 12u;                     /* core 1 kept passing the mailbox */
    fm1_crash.etm[1] = 100000u;              /* the loop's last half count */
    fm1_crash.etm[2] = 100900u;              /* .. and the one found at the reset: 900 halves, audio outlived it */
    fm1_crash.emu = 40000u;
    fm1_crash.stage = 5u;                    /* DRAW */
}

int main(void)
{
    /* 1. a cold power-on: nothing in RAM survived */
    cold();
    eq_u("cold 0xFF: no record to copy out", (uint32_t)fm1_crash_copy_out((uint8_t *)&fm1_crash.usp), 0u);
    eq_u("cold 0xFF: no family (a hang's vector is not a record)", cr_family(&fm1_crash), CR_FAM_UNKNOWN);
    eq_u("cold 0xFF: no page", cr_boot_show(&fm1_crash, 0u, 0u), 0u);
    eq_u("cold 0xFF: no stop class invented",
         cr_stop_class(&fm1_crash), (uint32_t)CR_STOP_UNKNOWN);

    /* 2. a watchdog record: the witnesses name the class */
    hang_record();
    eq_u("wdt: the family is not the mask", cr_family(&fm1_crash) != CR_FAM_MASK, 1u);
    eq_u("wdt: 900 halves after the loop = the audio outlived it", cr_hang_audio_kept(fm1_crash.etm[1], fm1_crash.etm[2]), 1u);
    eq_u("wdt: the tick outlived the loop, audio dead -> AUDIO DEAD", cr_stop_class(&fm1_crash), (uint32_t)CR_STOP_AUDIO_DEAD);
    eq_u("wdt: the page shows it once", cr_boot_show(&fm1_crash, 0u, 0u), 1u);
    eq_u("wdt: the same incident again does not show", cr_boot_show(&fm1_crash, 7u, 0u), 0u);
    eq_u("wdt: a boot loop is broken after two rounds", cr_boot_show(&fm1_crash, 0u, 2u), 0u);

    /* three halves is the block in flight, not an audio that outlived the loop (the 2026-12-24 capture) */
    eq_u("3 halves after the loop is 'together', not 'audio kept'", cr_hang_audio_kept(1000u, 1003u), 0u);

    /* 3. a CPU exception: a vector, never a hang */
    hang_record();
    fm1_crash.vec = 1u;
    fm1_crash.pc = 0x020591C0u;
    eq_u("fault: no hang class", cr_stop_class(&fm1_crash), (uint32_t)CR_STOP_NONE);
    eq_u("fault: no family of this kind", cr_family(&fm1_crash), CR_FAM_UNKNOWN);

    /* 4. a torn record: the magic arrived, the rest is the old RAM */
    cold();
    fm1_crash.magic = FM1_CRASH_MAGIC;
    fm1_crash.vec = 0xFFFFFFFFu;
    fm1_crash.emu = 0xFFFFFFFFu;             /* impossible: 8 s is 80 000 ticks */
    eq_u("torn: an impossible tick count names no class",
         cr_stop_class(&fm1_crash) == CR_STOP_AUDIO_DEAD || cr_stop_class(&fm1_crash) == CR_STOP_LOOP_SPIN, 0u);

    /* 5. the mask, as the boot raised it from the dead run's interrupt depth */
    hang_record();
    fm1_crash.nested = FM1_CR_IROFF;
    eq_u("mask left on: MASK", cr_family(&fm1_crash), CR_FAM_MASK);

    /* 6. both witnesses zero: nothing may be named */
    hang_record();
    fm1_crash.emu = fm1_crash.dbg = 0u;
    eq_u("no witnesses: UNKNOWN", cr_stop_class(&fm1_crash), (uint32_t)CR_STOP_UNKNOWN);

    printf(fails ? "crash boot states: %d FAILED\n" : "crash boot states: passed\n", fails);
    return fails != 0;
}
