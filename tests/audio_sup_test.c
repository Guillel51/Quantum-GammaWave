/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/6 2026-12-25) THE AUDIO SUPERVISOR, DRIVEN THROUGH EVERY STATE.
 *
 * firmware/hal/fm1_audio_sup.h is the decision main.c's t5_audio_sup takes once a millisecond: ALNK0's enable
 * bit against the half count the audio ISR writes. A static check (tests/audio_supervisor_test.py) says the
 * shape of the code; this program says what it answers, with its own clock and its own counts:
 *
 *   1. a stream stopped by design never asks for a reset, however many ticks pass;
 *   2. a stream enabled but never rendered once does not reset the unit on the first tick;
 *   3. a stream that advances is never a stall, at any rate (one half a second and one half a tick);
 *   4. a stream enabled and frozen resets at exactly FM1_AUDIO_SUP_TICKS + 1 ticks, not before;
 *   5. stopping the stream clears the state, so a stop/start cycle starts a fresh window (no carry-over);
 *   6. a count that moves after a long silence clears `still` (a slow stream is not a stall);
 *   7. a 32-bit wrap of the half count is movement, not a stall;
 *   8. the same stream with a moved count and then a freeze fires once, and the caller resets.
 *
 * Class: host x86-64, the header compiled as it is. This says the state machine is right; it does not say the
 * unit's TIMER5 runs at 10 kHz or that ALNK0's bit drops on the crash page. Those are read on the unit.
 * Usage: tests/audio_sup_test */
#include <stdio.h>
#include <stdint.h>

#include "fm1_audio_sup.h"

static int checks, failed;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failed++;
        printf("FAIL  %s\n", what);
    }
}

/* run n ticks with the stream on and the count frozen: how many resets did it ask for, and at which tick? */
static int frozen_ticks(fm1_audio_sup_t *s, uint32_t halves, int n, int *first)
{
    int i, fired = 0;
    *first = -1;
    for (i = 1; i <= n; i++)
        if (fm1_audio_sup_step(s, 1, halves, 1)) {
            fired++;
            if (*first < 0)
                *first = i;
        }
    return fired;
}

int main(void)
{
    fm1_audio_sup_t s = {0, 0};
    int i, first, fired;

    /* 1. (FASE 6/6) A STREAM THE PERIPHERAL SAYS IS OFF, WITH THE INSTRUMENT RUNNING, IS NOT "BY DESIGN" ANY MORE.
     * The halves are frozen and the enable bit is 0: a frozen DMA, a dead ALNK0 clock or a register that reads 0 after
     * a glitch. Nothing fires inside the first OFF_TICKS ticks (the peripheral's own off moment), and after it the
     * answer is 2 -- the same reset, minus the one case the caller protects (a complete fault record). */
    s.seen = 1234u;
    for (i = 0; i < (int)FM1_AUDIO_SUP_OFF_TICKS; i++)
        ok(fm1_audio_sup_step(&s, 0, 1234u, 1) == 0, "a stream off for one tick asked for a reset");
    ok(s.still == FM1_AUDIO_SUP_OFF_TICKS, "the off window did not count the ticks it saw");
    ok(fm1_audio_sup_step(&s, 0, 1234u, 1) == 2, "a frozen stream with the peripheral off was never reported");
    ok(s.seen == 1234u, "the off window did not remember the count it judged");
    /* the count moves while the peripheral says off: alive, and both windows start again */
    ok(fm1_audio_sup_step(&s, 0, 1235u, 1) == 0, "a moved count with the peripheral off asked for a reset");
    ok(s.still == 0, "a moved count did not clear the window");

    /* 2. enabled and never rendered: the first half is pending, and the window covers it */
    s.seen = s.still = 0;
    ok(fm1_audio_sup_step(&s, 1, 0u, 1) == 0, "a stream that never rendered reset on the first tick");
    ok(s.still == 1, "the first tick with no movement did not start the window");

    /* 4. from there, enabled and frozen: exactly TICKS + 1 ticks after the first one, not one less */
    fired = frozen_ticks(&s, 0u, 2000, &first);
    ok(fired >= 1, "a frozen stream never asked for a reset");
    ok(first == (int)FM1_AUDIO_SUP_TICKS, "the reset came at the wrong tick (one sampled tick is already counted)");

    /* 5. (FASE 6/6) A STOP IS NOT A CLEAR. With the peripheral off the count does not move either, so the ticks keep
     * counting -- that is the whole point of the off window -- and the restart below moves the count, which is what
     * clears it. */
    ok(fm1_audio_sup_step(&s, 0, 0u, 1) == 0, "a stop asked for a reset");
    ok(s.still > (uint32_t)FM1_AUDIO_SUP_TICKS, "a stop did not keep the window running");
    ok(fm1_audio_sup_step(&s, 1, 7000u, 1) == 0, "the first tick after a stop asked for a reset");
    ok(s.still == 0, "a moved count did not clear the window");

    /* 3. a stream that advances is never a stall, slow or fast */
    for (i = 0; i < 5000; i++)
        ok(fm1_audio_sup_step(&s, 1, 7000u + (uint32_t)(i / 500), 1) == 0, "an advancing stream asked for a reset");

    /* 6. a long silence, then one half: the window starts again */
    s.seen = s.still = 0;
    (void)frozen_ticks(&s, 100u, 400, &first);
    ok(first < 0, "the window fired earlier than it should");
    ok(fm1_audio_sup_step(&s, 1, 101u, 1) == 0, "the tick that saw a moved count asked for a reset");
    ok(s.still == 0, "a moved count did not clear the still counter");
    fired = frozen_ticks(&s, 101u, 400, &first);
    ok(fired == 0, "the window was not restarted after the count moved");

    /* 7. the half count wraps: movement, not a stall */
    s.seen = 0xFFFFFFFFu;
    s.still = 999u;
    ok(fm1_audio_sup_step(&s, 1, 0u, 1) == 0, "a wrapped count read as a stall");
    ok(s.still == 0, "a wrapped count did not clear the still counter");

    /* 8. the real sequence: alive, then frozen, and the reset asked for at the window's own tick */
    s.seen = s.still = 0;
    for (i = 0; i < 300; i++)
        ok(fm1_audio_sup_step(&s, 1, 5000u + (uint32_t)i, 1) == 0, "a live stream asked for a reset");
    fired = frozen_ticks(&s, 5299u, 502, &first);
    /* every tick past the window asks again -- the caller resets on the first answer, so the second one never runs */
    ok(fired == 2, "the frozen stream did not ask for a reset in each tick past the window");
    ok(first == (int)FM1_AUDIO_SUP_TICKS + 1, "the reset after a live stream came at the wrong tick");

    /* 9. (P0 2026-12-26) DISARMED: the boot owns the stream until it hands the instrument over. A first half that has
     * not arrived during the bring-up must never reset the unit -- that is the boot loop this gate closes. (FASE 6/6)
     * This is also the only "stopped by design" that is left: with the instrument handed over, a stream that does not
     * advance is dead whichever way its enable bit reads. */
    s.seen = s.still = 0;
    for (i = 0; i < 5000; i++) {
        ok(fm1_audio_sup_step(&s, 1, 0u, 0) == 0, "a disarmed supervisor asked for a reset during the boot");
        ok(fm1_audio_sup_step(&s, 0, 0u, 0) == 0, "a disarmed, off stream asked for a reset during the boot");
    }
    ok(s.seen == 0 && s.still == 0, "a disarmed supervisor kept a window");
    ok(fm1_audio_sup_step(&s, 1, 4242u, 1) == 0, "the first tick after arming asked for a reset");

    /* 10. (FASE 6/6) THE TWO WINDOWS DO NOT BLEED INTO EACH OTHER: off, then on and frozen, fires at the enabled
     * window's own tick -- not at the off one's, which is longer. */
    s.seen = s.still = 0;
    ok(fm1_audio_sup_step(&s, 0, 77u, 1) == 0, "the first off tick asked for a reset");
    fired = 0;
    for (i = 1; i <= 2000 && !fired; i++)
        if (fm1_audio_sup_step(&s, 1, 77u, 1) == 1)
            fired = i;
    ok(fired == (int)FM1_AUDIO_SUP_TICKS + 1, "an off tick before an enabled stall moved its window");

    /* 11. (FASE 6/6) A REAL SEQUENCE: alive, the peripheral goes off, the count freezes, and the answer after the off
     * window is 2 -- once the caller acts, nothing else is asked. */
    s.seen = s.still = 0;
    for (i = 0; i < 300; i++)
        ok(fm1_audio_sup_step(&s, 1, 9000u + (uint32_t)i, 1) == 0, "a live stream asked for a reset");
    fired = 0;
    for (i = 1; i <= (int)FM1_AUDIO_SUP_OFF_TICKS + 4; i++) {
        int r = fm1_audio_sup_step(&s, 0, 9299u, 1);
        if (r) {
            ok(r == 2, "the frozen, off stream answered with the enabled-window code");
            ok(i == (int)FM1_AUDIO_SUP_OFF_TICKS + 1, "the off stream was reported at the wrong tick");
            fired++;
            break;
        }
    }
    ok(fired == 1, "the frozen, off stream never answered");

    printf("audio supervisor: %d checks, %d FAILED\n", checks, failed);
    return failed ? 1 : 0;
}
