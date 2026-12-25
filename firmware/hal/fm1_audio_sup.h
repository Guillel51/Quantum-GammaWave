/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE AUDIO SUPERVISOR'S DECISION, WITH NO REGISTER IN IT (FASE 1/6 2026-12-25).
 *
 * "DMA active but not advancing" had no detector of its own: halves, load and max_us all come from the audio
 * ISR, so an ISR that stopped and a unit that stopped look the same from inside it. The detector therefore runs
 * in the 10 kHz TIMER5 tick (a second clock, a second interrupt), and it asks two things that do not come from
 * the ISR it is watching:
 *
 *   running  ALNK0's enable bit (hal/fm1_audio.h, fm1_audio_running()), i.e. the peripheral itself.
 *   halves   the count the audio ISR writes once per half (felucca_dbg.halves).
 *
 * A stream stopped on purpose (the crash page, UBOOT) clears the enable bit, so `running` is 0 and the state is
 * reset: nothing fires. After that the rule is one line: enabled and the count has not moved for more than
 * FM1_AUDIO_SUP_TICKS ticks is a stall. It covers the two ways the stream dies -- the ISR stopped after it had
 * rendered (the count is old) and the ISR that never ran at all (the count is still 0) -- without a special case,
 * because a stream that is enabled was started: the half it has not produced yet is what the window is for. It
 * returns 1 so the caller can reset the core and let the next boot write the hang record.
 *
 * The state machine has no MMIO in it on purpose: tests/audio_sup_test.c (host x86-64) drives every transition
 * with its own clock and counts, so the window, the first-half rule, the stop/start cycle and the recovery after
 * a moved count are measured here and not reasoned about. Class of that evidence: host, not the unit: how often
 * TIMER5 really runs and whether ALNK0's bit really drops are read on the unit.
 */
#ifndef FM1_AUDIO_SUP_H
#define FM1_AUDIO_SUP_H
#include <stdint.h>

#define FM1_AUDIO_SUP_TICKS 500u   /* 0.5 s at the 10 kHz tick: a block is 725 us, so this is not a slow block */

typedef struct {
    uint32_t seen;                 /* the half count the last tick saw */
    uint32_t still;                /* consecutive ticks with the stream on and that count unchanged */
} fm1_audio_sup_t;

/* 1: reset the core (the stream is enabled and has not advanced for more than the window). 0: nothing. */
static inline int fm1_audio_sup_step(fm1_audio_sup_t *s, int running, uint32_t halves)
{
    if (!running) {                 /* stopped by design (crash page, UBOOT, boot): not a stall */
        s->seen = s->still = 0;
        return 0;
    }
    if (halves != s->seen) {        /* it moved: alive, and the window starts again */
        s->seen = halves;
        s->still = 0;
        return 0;
    }
    return ++s->still > FM1_AUDIO_SUP_TICKS;    /* enabled and not a half for 0.5 s: stalled */
}

#endif
