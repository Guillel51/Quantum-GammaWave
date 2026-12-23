/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 2026-12-23) THE HOLD BEFORE THE RESET, AGAINST A CLOCK THAT DOES NOT COME.
 *
 * firmware/src/crash_hold.h holds the red screen for a while after a fault and then lets the reset happen.
 * It used to wait on fm1_ticks() alone, which is a wait with no end when the thing that just failed was a
 * timer, when a flash operation holds TIMER4, or when a wrap makes the comparison read backwards. This
 * program is the control for that shape: the same macro, a clock the test owns, and the three ways it can go.
 *
 * Class: host x86-64. The ceiling is a count of spins, so this proves that the wait returns and why, not how
 * many milliseconds the unit spends in it. The unit's number has to be read on the unit.
 * Usage: build/host/crash_hold_test */
#include <stdio.h>
#include <stdint.h>
#include "crash_hold.h"

static int bad;
static void check(const char *what, int ok, unsigned got)
{
    printf("hold: %-74s %s (%u)\n", what, ok ? "ok" : "FAIL", got);
    bad += !ok;
}

static uint32_t clk;                                  /* the test's clock */
static uint32_t tick(void) { return clk++; }          /* one tick every read: it always moves */
static uint32_t stuck(void) { return clk; }           /* it never moves */
static uint32_t step_big(void) { clk += 1000u; return clk; }

int main(void)
{
    int cut;
    /* 1. a clock that never moves: the wait must end anyway, and say it was cut */
    clk = 0u;
    cut = CRASH_HOLD_WAIT(stuck(), 0u, 1300u, 1u);
    check("a frozen clock cuts the hold instead of spinning forever", cut == 1, (unsigned)cut);
    /* 2. a clock that reaches the target: the full hold is measured, not cut */
    clk = 0u;
    cut = CRASH_HOLD_WAIT(step_big(), 0u, 1300u, 1u);
    check("a clock that reaches the target is not cut", cut == 0, (unsigned)cut);
    /* 3. a clock that moves too slowly for the target: cut, and only the ceiling ends it */
    clk = 0u;
    cut = CRASH_HOLD_WAIT(tick(), 0u, 20000u, 1u);    /* 20 000 000 ticks against 4 M spins */
    check("a clock too slow for the request is cut by the ceiling", cut == 1, (unsigned)cut);
    /* 4. the ceiling is high enough to be a hold and low enough to be a bound (docs/POLICY: tens of ms) */
    check("the ceiling is a real hold, not a token wait", CRASH_HOLD_SPINS >= 1000000u && CRASH_HOLD_SPINS <= 64000000u,
          (unsigned)CRASH_HOLD_SPINS);
    printf("hold: %s\n", bad ? "FAILED" : "all checks ok");
    return bad != 0;
}
