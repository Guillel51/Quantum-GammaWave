/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE CRASH 2/2 2026-12-25) THE INCIDENT A HANG REPLACES, RUN AND NOT READ.
 *
 * `.noinit` cannot hold the four records `FM1_CRASH_LOG` used to print (proj_slot owns 15 360 of its 15 696 B), so
 * what comes back is two words: the count and the PC of the record `fm1_crash_log_add` overwrites. The rules this
 * test drives, all of them in the real hal/fm1_crash.h:
 *
 *   1. A HANG KEEPS ITS PREDECESSOR. Two hangs in a row leave count 6 and prev {5, pc(5)}; the page and the console
 *      both read that pair.
 *   2. NO PREDECESSOR IS INVENTED. A record that did not survive (magic gone) leaves the pair at zero, so the page's
 *      row is skipped instead of printing two zeros that name nothing.
 *   3. THE FAULT PATH IS NOT A PREDECESSOR. fm1_irq.h calls fm1_crash_log_add(&fm1_crash) -- the record written in
 *      place -- and that call must leave the pair alone; it is the same incident, not the one before it.
 *   4. THE PAIR IS READ IN THE TARGET BUILD. The v3.5.59 ELF shipped without it: console.c is compiled out there, the
 *      array had no reader and the compiler dropped it with its two stores. tests/crash_stability_test.py holds the
 *      source to a reader that is always built (the red page's second page); this test is the behaviour.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o crash_prev tests/crash_prev_test.c
 *   ./crash_prev
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"

static int bad;

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("crash prev: FAIL  %s\n", what);
        bad++;
    }
}

static void record(uint32_t count, uint32_t pc)
{
    fm1_crash_t h;
    memset(&h, 0, sizeof h);
    h.magic = FM1_CRASH_MAGIC;
    h.count = count;
    h.pc = pc;
    h.vec = 0xFFFFFFFFu;                       /* what a hang stores: no vector was taken */
    fm1_crash_log_add(&h);
}

int main(void)
{
    /* 1. a record that did not survive leaves no predecessor */
    memset((void *)&fm1_crash, 0, sizeof fm1_crash);
    fm1_cr_prev[0] = fm1_cr_prev[1] = 0xDEADBEEFu;
    record(1u, 0x02001234u);
    check(fm1_cr_prev[0] == 0u && fm1_cr_prev[1] == 0u, "an unreadable record invented a predecessor");

    /* 2. the second hang keeps the first */
    record(2u, 0x02005678u);
    check(fm1_crash.count == 2u, "the record did not take the new incident");
    check(fm1_cr_prev[0] == 1u, "the predecessor's count is not the one it replaced");
    check(fm1_cr_prev[1] == 0x02001234u, "the predecessor's PC is not the one it replaced");

    /* 3. the fault path writes in place: no new predecessor */
    fm1_crash_log_add(&fm1_crash);
    check(fm1_cr_prev[0] == 1u && fm1_cr_prev[1] == 0x02001234u,
          "the in-place fault path counted itself as a predecessor");

    /* 4. a third hang moves the pair forward and keeps the record whole */
    record(3u, 0x02009ABCu);
    check(fm1_cr_prev[0] == 2u && fm1_cr_prev[1] == 0x02005678u, "the pair did not advance");
    check(fm1_crash.count == 3u && fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.vec == 0xFFFFFFFFu,
          "the new record is not the one the page reads");
    /* three records landed and the in-place call is one more: the ordinal counts calls, and that is what tells one
     * `crash` reply from the next. */
    check(fm1_crash_log_ord == 4u, "the log ordinal does not count one per call that landed");

    if (bad) {
        printf("crash prev: FAIL (%d)\n", bad);
        return 1;
    }
    printf("crash prev: ok (a hang keeps the count and PC it replaces, an unreadable record keeps none, the in-place "
           "fault path is not a predecessor)\n");
    return 0;
}
