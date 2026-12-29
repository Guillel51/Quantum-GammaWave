/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * (P1 FASE 2/12 2026-12-29) THE LOSS, EXERCISED, NOT ASSERTED FROM READING.
 *
 * The record says one 8 ms job timeout in fm1_mc_wait() took core 1 away from the unit for the rest of the session,
 * because nothing in the tree called fm1_mc_start() again. That was read out of the source. This test runs the
 * mailbox's own state machine on a host (FM1_MC_HOST: the same struct, the same bounded wait, the same hold) and
 * shows it happening:
 *
 *   1. a job core 1 never returns makes the wait give up and leave fm1_mc_on at 0 with fm1_mc_lost = 2;
 *   2. main-loop passes alone never bring it back (the old behaviour: the session stays on one core);
 *   3. fm1_mc_revive() does, once the start answers 1 and 3 s of TIMER4 have passed, and clears the loss flag;
 *   4. it is paced: inside 3 s it does not try again, and it does not try at all while the core is up.
 *
 * Before the fix this file does not compile (there is no fm1_mc_revive): that is the failing test.
 */
#define FM1_MC_HOST 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint32_t fm1_mc_ticks_host;                             /* the clock the test moves */
#include "../firmware/hal/fm1_multicore.h"

static int bad;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); else { printf("FAIL %s\n", what); bad++; } } while (0)

int main(void)
{
    int i, r;

    /* 1. a job that never comes back */
    fm1_mc_ticks_host = 1000u;
    fm1_mc_on = 1;
    fm1_mc_lost = 0;
    fm1_mc_max_ticks = 0;
    fm1_mc_box.job = 7u;
    fm1_mc_box.done = 6u;
    r = fm1_mc_wait();                                  /* the count ends it: the clock does not move */
    CHECK(r == -1, "the wait gives up on a job core 1 never returns");
    CHECK(fm1_mc_on == 0, "and the core is held: fm1_mc_on is 0");
    CHECK(fm1_mc_lost == 2u, "the loss is on record as 2 (a job not back)");

    /* 2. the old behaviour: the main loop runs and nothing starts it again */
    for (i = 0; i < 1000; i++) {
        fm1_mc_ticks_host += 24000u;                    /* 1000 passes, one millisecond each */
        (void)fm1_mc_box.job;                           /* (the loop of v3.6.12 did only this with core 1) */
    }
    CHECK(fm1_mc_on == 0 && fm1_mc_lost == 2u,
          "1000 passes later it is still lost, with no start: the rest of the session on one core");

    /* 3. the revive, paced at 3 s of TIMER4 */
    fm1_mc_start_answer = 0;
    fm1_mc_start_calls = 0;
    fm1_mc_revive(); r = fm1_mc_on;                                /* 1 s of clock since the failure: too soon */
    CHECK(r == 0 && fm1_mc_start_calls == 0, "inside 3 s it does not try (no spin on a dead core)");
    fm1_mc_ticks_host += 24000u * 2010u;                /* past 3 s */
    fm1_mc_start_answer = 1;
    fm1_mc_revive(); r = fm1_mc_on;
    CHECK(r == 1 && fm1_mc_start_calls == 1, "after 3 s it tries once, and the start answers");
    CHECK(fm1_mc_on == 1 && fm1_mc_lost == 0u, "the core is back and the loss flag is cleared (CORES 2 again)");

    /* 4. it does not try while the core is up, and it paces a start that fails */
    fm1_mc_revive();
    CHECK(fm1_mc_on == 1 && fm1_mc_start_calls == 1, "with the core up it does nothing");
    fm1_mc_hold();
    fm1_mc_ticks_host += 24000u * 3000u;                /* the pace of the last attempt is spent */
    fm1_mc_lost = 1u;                                   /* a bad read: same way back */
    fm1_mc_start_answer = 0;
    fm1_mc_revive(); r = fm1_mc_on;
    CHECK(r == 0 && fm1_mc_start_calls == 2, "a start that fails is one attempt, not a loop");
    fm1_mc_ticks_host += 24000u * 1000u;                /* 1 s */
    fm1_mc_revive(); r = fm1_mc_on;
    CHECK(r == 0 && fm1_mc_start_calls == 2, "and the next attempt waits its 3 s");
    fm1_mc_ticks_host += 24000u * 2100u;
    fm1_mc_start_answer = 1;
    fm1_mc_revive(); r = fm1_mc_on;
    CHECK(r == 1 && fm1_mc_start_calls == 3 && fm1_mc_on == 1 && fm1_mc_lost == 0u,
          "the second attempt after a failure does bring it back");

    printf("mc revive: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
