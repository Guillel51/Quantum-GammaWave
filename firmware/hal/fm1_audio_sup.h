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
/* (FASE 6/6 2026-12-26) THE WINDOW FOR A STREAM THE PERIPHERAL ITSELF SAYS IS OFF. `running` is ALNK0's enable bit,
 * and it was the only thing that let this detector skip a stream: "stopped on purpose" (the crash page, UBOOT) and
 * "the peripheral stopped" look the same in that bit. A DMA that froze, a clock that died, a register that reads 0
 * after a glitch -- in all three the bit says off and the detector used to look at nothing, which is exactly the
 * family the owner's report is about. The halves are counted by the audio ISR and TIMER5 is a different clock, so the
 * count is evidence the bit cannot fake: if it does not move, the audio is dead whether the bit says on or off. The
 * window is longer than the enabled one on purpose -- an off peripheral has a legitimate moment (the reset request
 * itself, the update entry) and a false reset there would cost the record that explains it. */
#define FM1_AUDIO_SUP_OFF_TICKS 2000u   /* 0.2 s: four times the enabled window, still one fifth of the WDT's 8 s */

typedef struct {
    uint32_t seen;                 /* the half count the last tick saw */
    uint32_t still;                /* consecutive ticks with the stream on and that count unchanged */
    uint32_t off;                  /* (FASE 6/6) consecutive ticks with the stream OFF and that count unchanged */
} fm1_audio_sup_t;

/* (P0 2026-12-26) THE SUPERVISOR DOES NOT ADJUDICATE THE BOOT, AND `armed` IS THAT RULE.
 * This detector was, by construction, able to reset the unit during its own bring-up: the boot enables ALNK0 in
 * audio_init and arms TIMER5 a few stages later, so the first half second of every boot ran with the peripheral on and
 * the counter at whatever the reset left. If the engine's first half did not arrive inside the window -- a slow flash
 * read holding the ISR, a DAC that has not settled, a first block that takes longer than the boot assumes -- the
 * supervisor asked for a core reset, the next boot did the same, and the boot-loop guard took the unit to USB update
 * mode with a dark screen. That is the shape of the v3.5.79 report, and no unit is needed to close it: a stream that
 * has not rendered yet is the boot's business, not a stall. `armed` is set once, where the boot hands the instrument
 * over to its main loop; before that this looks at nothing and keeps no window. A stall AFTER that is still caught and
 * still resets, which is the whole reason the detector exists.
 *
 * 0: nothing. 1: the stream is enabled and has not advanced for the window (a stall with the bit on). 2: (FASE 6/6)
 * the count has not advanced for the longer window while the peripheral says it is OFF -- the audio is dead and the
 * bit cannot tell us why. The caller treats 1 as before; 2 is the same reset, except that a complete fault record is
 * left alone: that record is the incident, and overwriting it with a hang would lose the PC that explains it. */
static inline int fm1_audio_sup_step(fm1_audio_sup_t *s, int running, uint32_t halves, int armed)
{
    if (!armed) {                   /* still booting: not the detector's to judge */
        s->seen = s->still = s->off = 0;
        return 0;
    }
    if (halves != s->seen) {        /* it moved: alive, and both windows start again */
        s->seen = halves;
        s->still = s->off = 0;
        return 0;
    }
    if (!running) {                 /* the peripheral says off AND the count is frozen: dead, not stopped by design */
        s->still = 0;               /* the other window starts again when the stream comes back */
        return ++s->off > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;
    }
    s->off = 0;
    return ++s->still > FM1_AUDIO_SUP_TICKS;    /* enabled and not a half for 0.5 s: stalled */
}

#endif
