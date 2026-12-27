/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/3 2026-12-27) "IS A JOB IN FLIGHT?" ASKED BY EVERY CALLER, ON THE HOST.
 *
 * hal/fm1_multicore.h is pi32v2 assembly plus register writes, so nothing in it could be run on this host: the
 * mailbox was checked by reading its source (tests/mc_busy_test.py, mc_wait_bound_test.py). With -DFM1_MC_HOST the
 * header gives the struct, `fm1_mc_on` and fm1_mc_job_busy() -- the one predicate that both the audio path
 * (felucca.c FELUCCA_MC_BUSY, so a note is postponed, never placed under a part core 1 is rendering) and the flash
 * window (fm1_flash.h fl_enter, -6) ask. This test runs that predicate over the three states a session goes
 * through, and the third one is the defect it was written for:
 *
 *   1. nothing handed yet: job == done, core listening          -> 0, flash open
 *   2. a job handed, core 1 has not published `done` yet        -> 1, flash closed, notes postponed
 *   3. a job given up: fm1_mc_on = 0 and job != done for ever   -> 0
 *
 * State 3 is what a timeout, a refusal or a fault leaves behind (fm1_mc_hold sets fm1_mc_on = 0 and nothing ever
 * advances `done` again). fl_enter used to test the two words alone, so after the first given-up job it returned -6
 * for every save, load and erase until power-off -- and the caller reads -6 as "retry later", so nothing said so.
 */
#include <stdint.h>
#include <stdio.h>

#define FM1_MC_HOST 1
uint32_t fm1_mc_ticks_host;
#include "../firmware/hal/fm1_multicore.h"

static int bad;

static void ok(int cond, const char *what)
{
    printf("%-66s %s\n", what, cond ? "ok" : "FAIL");
    bad += !cond;
}

int main(void)
{
    fm1_mc_box_t *b = &fm1_mc_box;

    /* 1. a fresh mailbox: the two words agree and no job is in flight */
    b->job = b->done = 0;
    fm1_mc_on = 1;
    ok(fm1_mc_job_busy() == 0, "idle core: no job in flight (the flash window is open)");

    /* 2. a job handed and not finished: busy, and the core is listening */
    b->job = 1;
    ok(fm1_mc_job_busy() == 1, "a handed job nobody finished: busy, the flash window refuses");
    ok(fm1_mc_box.job != fm1_mc_box.done, "the raw pair alone still says 'in flight' (why the old test passed)");

    /* 3. THE DEFECT: the core was given up. fm1_mc_hold() clears fm1_mc_on and `done` stays behind for ever. */
    fm1_mc_on = 0;
    ok(fm1_mc_job_busy() == 0, "a given-up core has no job in flight: the flash window is open again");
    ok(b->job != b->done, "and the two words are still apart (the old guard refused for ever)");

    /* the audio path's meaning of the same answer: no deferral when nothing can be rendered elsewhere */
    ok(fm1_mc_on == 0 && fm1_mc_job_busy() == 0, "nothing to postpone a note for");

    /* after a restart the words are put back together before any job (fm1_mc_start does this) */
    b->done = b->job;
    fm1_mc_on = 1;
    ok(fm1_mc_job_busy() == 0, "a restarted core, its words aligned: idle again");

    /* the check word covers the function, the argument and the job number: any one of them alone is enough */
    {
        uint32_t c = FM1_C1_CHECK((void (*)(uint32_t))0x02001000u, 0x2000u, 7u);
        ok(c != FM1_C1_CHECK((void (*)(uint32_t))0x02001000u, 0x2000u, 8u), "a job number changes the check word");
        ok(c != FM1_C1_CHECK((void (*)(uint32_t))0x02001000u, 0x2001u, 7u), "an argument changes the check word");
        ok(c != FM1_C1_CHECK((void (*)(uint32_t))0x02002000u, 0x2000u, 7u), "a function changes the check word");
    }

    puts(bad ? "mailbox predicate FAILED" : "mailbox predicate passed");
    return bad != 0;
}
