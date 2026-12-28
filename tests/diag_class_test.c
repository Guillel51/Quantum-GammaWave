/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/10 2026-12-27) THE STOP CLASS, RUN ON THE HOST FROM THE FIRMWARE'S OWN RULE.
 *
 * cr_stop_class() (firmware/src/crash_info.h) is the one place that turns a hang record into one of the four
 * answers the campaign needed and could not get from the unit: AUDIO DEAD, LOOP SPIN, CORE 1 ONLY, CPU GONE, plus
 * NOT DETERMINED when the witnesses were never written and NONE for a record that is not a hang. tools/fm1_crash.py
 * stop_class() spells the same rule for records of units that do not run this tree; this test holds the firmware
 * side, and the table below is the contract both must keep.
 *
 * What each case pins:
 *   - the four classes, from the two witnesses (emu = TIMER5 ticks after the loop's last heartbeat, dbg = core 1's
 *     mailbox pass count) and the audio halves (etm[1] at the heartbeat, etm[2] at the reset);
 *   - the 64-half threshold: 63 halves is the block in flight, 64 is audio that outlived the loop;
 *   - the wraparound: the halves are a free-running 32-bit count, so a reset after the counter rolled reads as a
 *     small positive difference, never as a negative one;
 *   - NOT DETERMINED for a record with both witnesses zero (a record from before the instrumentation, or a torn
 *     capture), and NONE for a fault record (vec != 0xFFFFFFFF);
 *   - AFTER FAULT: a hang whose predecessor left a vector (early != 0) is flagged, and a clean predecessor is not.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o /tmp/qgt/diag_class tests/diag_class_test.c -lm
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
    if (got != want) {
        printf("FAIL %-46s got %u want %u\n", what, got, want);
        fails++;
    }
}

static fm1_crash_t hang(uint32_t emu, uint32_t dbg, uint32_t loop_halves, uint32_t reset_halves)
{
    fm1_crash_t c;
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.vec = 0xFFFFFFFFu;
    c.emu = emu;
    c.dbg = dbg;
    c.etm[0] = 1000u;
    c.etm[1] = loop_halves;
    c.etm[2] = reset_halves;
    return c;
}

int main(void)
{
    fm1_crash_t c;

    /* the four classes */
    c = hang(80000u, 7u, 1000u, 1000u + 300u);
    eq_u("tick alive, audio moved: AUDIO DEAD", cr_stop_class(&c), CR_STOP_AUDIO_DEAD);
    c = hang(80000u, 7u, 1000u, 1000u + 3u);
    eq_u("tick alive, audio did not move: LOOP SPIN", cr_stop_class(&c), CR_STOP_LOOP_SPIN);
    c = hang(0u, 9u, 1000u, 1000u);
    eq_u("no tick, core 1 beat: CORE 1 ONLY", cr_stop_class(&c), CR_STOP_CORE1_ONLY);
    c = hang(0u, 0u, 1000u, 1000u);
    eq_u("no tick, no beat: NOT DETERMINED (never written)", cr_stop_class(&c), CR_STOP_UNKNOWN);

    /* the threshold: 63 halves is the block in flight, 64 is audio that outlived the loop */
    c = hang(80000u, 1u, 1000u, 1000u + 63u);
    eq_u("63 halves: LOOP SPIN", cr_stop_class(&c), CR_STOP_LOOP_SPIN);
    c = hang(80000u, 1u, 1000u, 1000u + 64u);
    eq_u("64 halves: AUDIO DEAD", cr_stop_class(&c), CR_STOP_AUDIO_DEAD);

    /* wraparound: the halves counter rolled between the heartbeat and the reset */
    c = hang(80000u, 1u, 0xFFFFFFF0u, 0x00000040u);
    eq_u("halves wrapped: 80 halves after", cr_hang_audio_after(c.etm[1], c.etm[2]), 80u);
    eq_u("halves wrapped: AUDIO DEAD", cr_stop_class(&c), CR_STOP_AUDIO_DEAD);
    c = hang(80000u, 1u, 0xFFFFFFFEu, 0x00000001u);
    eq_u("halves wrapped by 3: LOOP SPIN", cr_stop_class(&c), CR_STOP_LOOP_SPIN);

    /* (FASE 2/4 2026-12-27) THE THRESHOLD THAT THE UNIT'S v3.6.0 CAPTURE FORCED. `emu` is TIMER5 ticks after the
     * loop's last heartbeat, so "the tick is alive" means it ran on for the watchdog's 8 s (80 000 ticks), not that it
     * managed a few: the capture carries 14 (1.4 ms) and the old rule called that LOOP SPIN. Under 100 ms the clock died
     * with the loop and only core 1's beat can say what survived. */
    c = hang(14u, 0u, 1000u, 1000u);                  /* the unit's own record */
    eq_u("14 ticks (the v3.6.0 capture): CPU GONE", cr_stop_class(&c), CR_STOP_CPU_GONE);
    c = hang(999u, 4u, 1000u, 1000u);
    eq_u("999 ticks with core 1 alive: CORE 1 ONLY", cr_stop_class(&c), CR_STOP_CORE1_ONLY);
    c = hang(1000u, 0u, 1000u, 1000u);
    eq_u("1000 ticks: the tick outlived the loop", cr_stop_class(&c), CR_STOP_LOOP_SPIN);

    /* a fault record is not a hang */
    c = hang(80000u, 7u, 1000u, 1300u);
    c.vec = 1u;
    eq_u("a fault record gets NONE", cr_stop_class(&c), CR_STOP_NONE);

    /* AFTER FAULT: the predecessor left a vector (early carries it in a hang) */
    c = hang(80000u, 7u, 1000u, 1300u);
    c.early = 0u;
    eq_u("clean predecessor: not after a fault", (uint32_t)cr_stop_after_fault(&c), 0u);
    c.early = 1u;
    eq_u("predecessor took a vector: AFTER FAULT", (uint32_t)cr_stop_after_fault(&c), 1u);
    c.vec = 1u;
    eq_u("a fault record is not 'after a fault'", (uint32_t)cr_stop_after_fault(&c), 0u);

    /* the class table is closed: every value is one of the six, and the enum count matches */
    eq_u("six classes", CR_STOP_CLASSES, 6u);
    c = hang(1u, 1u, 0u, 100u);
    eq_u("class inside the table", cr_stop_class(&c) < CR_STOP_CLASSES, 1u);

    if (fails)
        printf("diag class: %d failure(s)\n", fails);
    else
        printf("diag class: the four classes, the threshold, the wraparound, NOT DETERMINED and AFTER FAULT ok\n");
    return fails ? 1 : 0;
}
