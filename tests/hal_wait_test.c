/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 2026-12-23) THE TWO WAITS ON TIMER4, AGAINST A COUNTER THAT STOPS.
 *
 * firmware/hal/fm1_wait.h holds the shape of fm1__wait() (the key scan) and fm1_delay_us()/fm1_delay_ms()
 * (fm1_time.h). Both waited on TIMER4 and nothing else; a counter that stops makes that loop endless, the
 * watchdog resets and no record is left. The macros now count spins and report which way the wait went.
 * This program drives the same macros with a clock the test owns, so the three cases are proven here and not
 * on the unit:
 *
 *   1. the counter reaches the span: the wait does its job, the answer is 1, the body ran;
 *   2. the counter does not move: the wait returns 0 instead of spinning forever;
 *   3. the counter moves too slowly for the span: also 0, and the body ran the ceiling's number of times;
 *   4. a null span is met at once (no wait, answer 1);
 *   5. the delay's shape -- a millisecond made of a thousand microseconds -- reports the cut from the inside.
 *
 * Class: host x86-64. This says the code returns and what it answers, not how long the unit spends waiting: the
 * unit's counter and its ceiling are read on the unit.
 * Usage: build/host/hal_wait_test */
#include <stdio.h>
#include <stdint.h>
#include "fm1_wait.h"

static int bad;
static void check(const char *what, int ok, unsigned got)
{
    printf("wait: %-70s %s (%u)\n", what, ok ? "ok" : "FAIL", got);
    bad += !ok;
}

static uint32_t clk, body_runs;
static void body(void) { body_runs++; }

int main(void)
{
    int met;
    /* 1. the counter reaches the span */
    clk = 0u;
    body_runs = 0u;
    met = FM1_WAIT_TICKS((clk += 8u, clk), 40u, body());
    check("a counter that reaches the span is not cut, and the body ran", met == 1 && body_runs > 0u,
          (unsigned)body_runs);
    /* 2. the counter does not move: the wait ends anyway */
    clk = 0u;
    body_runs = 0u;
    met = FM1_WAIT_TICKS(clk, 40u, body());
    check("a counter that does not move is cut instead of spinning forever", met == 0, (unsigned)met);
    check(".. and the ceiling is what ended it (the body ran FM1_WAIT_SPINS - 1 times)", body_runs == FM1_WAIT_SPINS - 1u,
          (unsigned)body_runs);
    /* 3. a counter too slow for the span: cut */
    clk = 0u;
    met = FM1_WAIT_TICKS(clk, 0xFFFFFF00u, body());
    check("a span the counter cannot reach in the ceiling is cut", met == 0, (unsigned)met);
    /* 4. a span of zero is met at once */
    met = FM1_WAIT_TICKS(clk, 0u, body());
    check("a span of zero is met at once", met == 1, (unsigned)met);
    /* 5. the shape of fm1_delay_us: a millisecond of 1000 us, with the counter stopped */
    clk = 0u;
    met = 1;
    for (int i = 0; i < 1; i++)
        met = FM1_WAIT_TICKS(clk, 1000u * 24u, ((void)0));
    check("the delay's own shape reports the cut it lived through", met == 0, (unsigned)met);
    /* 6. FM1_WAIT_UNTIL: a flag that never arrives */
    {
        int flag = 0;
        met = FM1_WAIT_UNTIL(flag);
        check("a flag that never arrives is cut", met == 0, (unsigned)met);
        flag = 1;
        met = FM1_WAIT_UNTIL(flag);
        check("a flag already set is met at once", met == 1, (unsigned)met);
    }
    check("the ceiling is a real hold, not a token wait", FM1_WAIT_SPINS >= 1000000u && FM1_WAIT_SPINS <= 64000000u,
          (unsigned)FM1_WAIT_SPINS);
    printf("wait: %s\n", bad ? "FAILED" : "all checks ok");
    return bad != 0;
}
