/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The longest run of late halves (fx.c: fm1_audio_late_mark, read as `audio_late_max` on the console).
 *
 *   build/host/late_run_test
 *
 * `felucca_dbg.late` is a total: it cannot tell a half left behind every few seconds (a load spike) from a stream
 * that fell behind and stayed there, which is the one the ear hears as a broken beat. The longest RUN of consecutive
 * late halves is what separates them, and this is its contract, on the host, with the real function the mix block
 * calls once per block. Class: HOST x86-64.
 */
#include <stdarg.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void check(const char *what, int ok)
{
    printf("late run: %-70s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}

/* the firmware's own state, reset between cases */
static void fresh(void) { late_seen = late_run = 0; fm1_audio_late_max = 0; }

int main(void)
{
    fresh();
    fm1_audio_late_mark(0);
    fm1_audio_late_mark(0);
    check("a stream that keeps up never opens a run", fm1_audio_late_max == 0u);

    fm1_audio_late_mark(1); fm1_audio_late_mark(2); fm1_audio_late_mark(3); fm1_audio_late_mark(4);
    check("four late halves in a row are a run of four", fm1_audio_late_max == 4u);

    fm1_audio_late_mark(4);
    check("this block made it: the run is over", fm1_audio_late_max == 4u);
    fm1_audio_late_mark(5);
    fm1_audio_late_mark(5);
    check("a single late half does not move the maximum", fm1_audio_late_max == 4u);

    fm1_audio_late_mark(6); fm1_audio_late_mark(7); fm1_audio_late_mark(8); fm1_audio_late_mark(9);
    fm1_audio_late_mark(10);
    check("a longer run does move it", fm1_audio_late_max == 5u);

    fresh();
    fm1_audio_late_mark(7);                                  /* (a jump: the audio fell far behind in one step) */
    check("a jump of many halves is one step of the run", fm1_audio_late_max == 1u);

    printf("late run: %s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
