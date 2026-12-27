/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/10 2026-12-27) THE TWO WORDS A HANG NOW CARRIES, PROVEN ON THE HOST.
 *
 * A hang record used to stop at `stage 5 DRAW`; the milestone inside the frame, and whether the panel's wire kept
 * moving after the loop died, are what the next physical capture needs. The packing lives in main.c and the reading
 * in crash_info.h, so this test builds a record by hand with the same bit positions and checks both directions:
 * the in_audio bit an old decoder reads, the milestone above it, the wire's byte, and that a FAULT record answers
 * "none" instead of decoding its own branch trace and its cr_pack() as a milestone. */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/hal/fm1_xip.h"
#define CR_CODE_HI FM1_XIP_HI
#include "../firmware/src/crash_info.h"

static int bad;
static void check(const char *what, int ok)
{
    printf("hang: %-58s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

int main(void)
{
    fm1_crash_t c;
    uint32_t s;

    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.vec = 0xFFFFFFFFu;
    c.nested = FM1_CR_FULL;

    /* every milestone survives the trip through etm[3], and the in_audio bit does not move it */
    for (s = 0; s <= 7u; s++) {
        c.etm[3] = (s & 7u) << 1;                        /* main.c: prev_in_audio | (step << 1) */
        c.icfg = 0u;
        if (cr_hang_draw_step(&c) != s) {
            printf("hang: milestone %u did not survive\n", s);
            bad++;
        }
    }
    c.etm[3] = (uint32_t)DRAW_FRAME_WIRE << 1 | 1u;      /* the audio ISR's own bit is set too */
    check("the in_audio bit does not move the milestone",
          cr_hang_draw_step(&c) == DRAW_FRAME_WIRE);
    check("bit 0 keeps meaning what it did (in_audio)", (c.etm[3] & 1u) == 1u);
    check("a name for every milestone",
          !strcmp(cr_draw_step_name(DRAW_FRAME_WIRE), "WIRE") &&
          !strcmp(cr_draw_step_name(DRAW_FRAME_GRAPH), "GRAPH") &&
          !strcmp(cr_draw_step_name(0u), "NONE") &&
          !strcmp(cr_draw_step_name(7u), "DONE"));

    /* the wire's count, with its neighbours in icfg untouched */
    c.icfg = ((uint32_t)7u << 8) | 42u | ((uint32_t)9u << 16);
    check("the wire's count reads from icfg's low byte", cr_hang_dma_after(&c) == 42u);
    c.icfg = 255u | ((uint32_t)7u << 8);
    check("a clamped count reads 255", cr_hang_dma_after(&c) == 255u);
    c.icfg = 0u;
    check("zero means the wire stopped with the loop", cr_hang_dma_after(&c) == 0u);

    /* a FAULT record has no milestone and no wire count: its words are the trace and cr_pack() */
    c.vec = 1u;
    c.etm[3] = 0x02001000u;
    c.icfg = cr_pack(3u, 2u, 5u, 0u, 40u, 0u);
    check("a fault record answers NONE, not a milestone", cr_hang_draw_step(&c) == DRAW_FRAME_NONE);
    check("a fault record answers 0 for the wire", cr_hang_dma_after(&c) == 0u);
    check("and its icfg keeps cr_pack's lost-halves field", cr_ic_lost(c.icfg) == 0u);

    /* the record's width is the protocol: 0x14 sends 96 bytes and this test builds the same type */
    check("the record is still 96 bytes", sizeof(fm1_crash_t) == 96u);

    if (bad) {
        printf("hang draw test FAILED (%d)\n", bad);
        return 1;
    }
    printf("hang draw test passed\n");
    return 0;
}
