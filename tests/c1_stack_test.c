/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/4 2026-12-27) THE SECOND CORE'S STACK, MEASURED INSTEAD OF ESTIMATED.
 *
 * The 7 608 B of 14 080 that the tree carried for core 1 was a static estimate of its call chain and was documented
 * as one: it did not include indirect calls and it was not a reading of the unit. Core 1 now paints its own stack
 * when it starts (hal/fm1_multicore.h, inside .c1_text where the loop costs no image byte), and fm1_c1_stk_report()
 * reads the deepest word the paint lost. This test drives the same arithmetic on a host buffer: the paint intact,
 * one frame written, the count that comes back.
 *
 * Class of this evidence: HOST. It proves the arithmetic and the range rules, not the depth of the real core 1.
 */
#define FM1_STACK_NO_HW
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_stack.h"

static int bad;
static void check(const char *what, int ok)
{
    printf("c1stack: %-58s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

#define N 1024u                                   /* 4 KiB, a quarter of core 1's real stack */
static uint32_t buf[N];

int main(void)
{
    uint32_t i, free_w;

    for (i = 0; i < N; i++)
        buf[i] = FM1_STK_PATTERN;
    free_w = fm1_stk_intact(buf, N);
    check("a fresh paint reads as fully unused", free_w == N);

    /* the deepest frame: one word written 300 words from the bottom */
    buf[300] = 0x01C7FE00u;
    free_w = fm1_stk_intact(buf, N);
    check("the first changed word is the deepest use", free_w == 300u);
    check("used bytes = size - intact words", (N * 4u) - free_w * 4u == (N - 300u) * 4u);

    /* the pattern is not a value the firmware writes on purpose: a return address, a zero and a counter all break it */
    buf[300] = FM1_STK_PATTERN;
    buf[700] = 0u;
    check("a zero is not the pattern", fm1_stk_intact(buf, N) == 700u);
    buf[700] = FM1_STK_PATTERN;
    buf[0] = 1u;
    check("the lowest word counts too", fm1_stk_intact(buf, N) == 0u);

    /* an all-used stack reads as fully used, which is what the 90% warning is for */
    memset(buf, 0, sizeof buf);
    check("a full stack reads as fully used", fm1_stk_intact(buf, N) == 0u);

    if (bad) {
        printf("c1 stack test FAILED (%d)\n", bad);
        return 1;
    }
    printf("c1 stack test passed\n");
    return 0;
}
