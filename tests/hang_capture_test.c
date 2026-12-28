/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/4 2026-12-27) THE UNIT'S WATCHDOG CAPTURE OF v3.6.0, AS A REGRESSION.
 *
 * The photo read:
 *
 *   CRASH v3.6.0   CAUSE WATCHDOG   VEC FFFFFFFF NO VECTOR   CORE 0 PAGE 0
 *   LOOP 69916ms AUD+0 TOGETHER   PC 00000000 N/A   RETS 00000000   SP 00000000
 *   ID 0C000C2E WATCHDOG   STK 0 ENG 0 AUD 20   GR 0 H0 L0   EMU 0000000E DBG 00000000   C1 00 PK 00
 *   page 2: TR 00011110 / 000394EB / 000394EB / 00000000, PV 11 00000000
 *
 * What the firmware writes and what the page prints, from the code this test compiles:
 *   LOOP   = etm[0] = felucca_dbg.loop_ms, the loop's last heartbeat, 69 916 ms (0x1111C).
 *   TR[0]  = etm[0] too, because the second page prints the same four words. The 12 ms the photo shows
 *            between LOOP and TR[0] (0x1111C - 0x11110) is therefore a misread digit (C read as 0), not a
 *            sampling offset: one word cannot print two values.
 *   AUD+0 TOGETHER = etm[2] - etm[1] = 0 halves: no audio rendered after that heartbeat, so the sound did
 *            not outlive the loop; etm[3] = 0 keeps the page from adding "IN ISR".
 *   EMU    = 0x0E = 14 TIMER5 ticks after that heartbeat: 1.4 ms. The 10 kHz tick did NOT outlive the loop for
 *            the 8 s the watchdog allows (that would be 80 000 ticks), so the clock died with the loop.
 *   DBG    = fm1_c1_beat, which was in `.bss` and was zeroed by crt0 before this boot read it: the value can only
 *            be 0, so the field said nothing about core 1. v3.6.5 moves it to .noinit.
 *
 * The classification is the point of this test: with emu = 14 the old rule answered LOOP SPIN -- "the tick kept
 * running inside the same iteration" -- for a run whose own witness says the tick ran 1.4 ms more. The rule now
 * asks whether the tick reached 100 ms; under that line the clock stopped with the loop, and the answer is the
 * one that matches the evidence.
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/src/crash_info.h"

static int bad;
static void check(const char *what, int ok)
{
    printf("hang: %-62s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

int main(void)
{
    fm1_crash_t c;

    /* the record as the boot of v3.6.0 wrote it from the dead run's breadcrumbs */
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.count = 11u;                                /* PV 11 */
    c.vec = 0xFFFFFFFFu;                          /* VEC FFFFFFFF NO VECTOR: a hang, no vector taken */
    c.pc = c.rets = c.usp = 0u;                   /* this route writes none of them */
    c.emu = 0x0Eu;                                /* EMU 0000000E: 14 ticks, 1.4 ms */
    c.dbg = 0u;                                   /* DBG 00000000 (the .bss defect) */
    c.etm[0] = 69916u;                            /* LOOP 69916ms */
    c.etm[1] = 4100u;                             /* halves the loop had seen: AUD+0 needs them equal */
    c.etm[2] = 4100u;                             /* halves at the reset -- the ISR rendered none after it */
    c.etm[3] = 0u;                                /* the fault was not taken inside the audio ISR */
    c.nested = FM1_CR_FULL;                       /* the boot completed the record */

    check("the capture is a hang, not a fault", cr_stop_class(&c) != (uint32_t)CR_STOP_NONE);
    check("no audio half after the loop's last heartbeat", cr_hang_audio_after(c.etm[1], c.etm[2]) == 0u);
    check("so the page says TOGETHER, not that the audio outlived it", !cr_hang_audio_kept(c.etm[1], c.etm[2]));
    check("14 ticks are not a clock that outlived the loop", c.emu < CR_HANG_CLOCK_ALIVE);
    /* the fix under test: the old rule read emu != 0 as "the tick kept running" and said LOOP SPIN here */
    check("the class is CPU GONE, not LOOP SPIN", cr_stop_class(&c) == (uint32_t)CR_STOP_CPU_GONE);

    /* a run whose second core was still passing the mailbox, same dead clock */
    c.dbg = 40000000u;
    check("with core 1 alive the class is CORE 1 ONLY", cr_stop_class(&c) == (uint32_t)CR_STOP_CORE1_ONLY);

    /* the clock that really did outlive the loop: 8 s of ticks at 10 kHz */
    c.emu = 80000u;
    check("80 000 ticks with the audio frozen is LOOP SPIN", cr_stop_class(&c) == (uint32_t)CR_STOP_LOOP_SPIN);
    c.etm[2] = c.etm[1] + 200u;                   /* 200 halves: the sound kept rendering */
    check("80 000 ticks with the audio moved is AUDIO DEAD", cr_stop_class(&c) == (uint32_t)CR_STOP_AUDIO_DEAD);

    /* never-written witnesses keep their own answer */
    c.emu = 0u;
    c.dbg = 0u;
    check("two zero witnesses are NOT DETERMINED, not a class", cr_stop_class(&c) == (uint32_t)CR_STOP_UNKNOWN);

    /* the boundary: 999 is with the loop, 1000 is past it */
    c.emu = CR_HANG_CLOCK_ALIVE - 1u;
    c.etm[2] = c.etm[1];                           /* the audio did not move: the class is not AUDIO DEAD */
    check("999 ticks: the clock died with the loop", cr_stop_class(&c) == (uint32_t)CR_STOP_CPU_GONE);
    c.emu = CR_HANG_CLOCK_ALIVE;
    check("1000 ticks: the clock outlived it", cr_stop_class(&c) == (uint32_t)CR_STOP_LOOP_SPIN);

    if (bad) {
        printf("hang capture test FAILED (%d)\n", bad);
        return 1;
    }
    printf("hang capture test passed\n");
    return 0;
}
