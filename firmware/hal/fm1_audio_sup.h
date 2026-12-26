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
#define FM1_AUDIO_SUP_OFF_TICKS 40000u  /* 4 s: LONGER THAN THE LONGEST LEGITIMATE OFF PERIOD IN THE FIRMWARE. The crash
                                        * page stops ALNK0 on purpose and lives 3.5 s (crash_hold 1 300 ms + the two
                                        * pages) before it reboots, and UBOOT's detach stops it for 30 ms. A window
                                        * shorter than that would reset the unit out of its own crash page and bury
                                        * the record -- a shorter window is a defect, not a faster detector. 4 s is
                                        * half the watchdog's 8 s, so a genuinely dead DMA still reports first. */

typedef struct {
    uint32_t seen;                 /* the half count the last tick saw */
    /* (FASE 6/6) ONE COUNTER, NOT TWO. The two windows never run at the same time -- a tick either saw the peripheral
     * enabled or did not -- so "how long has this count been frozen" is one fact, and its deadline is whichever window
     * the enable bit selects. Two counters would have to be cleared against each other on every transition, and the
     * second word (plus its clear, plus a branch) did not fit: `core + unattributed`, where this is inlined, was 4 B
     * over its cap with them and is exactly at it with one. */
    uint32_t still;                /* consecutive ticks with that count unchanged, on or off */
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
 * 0: nothing. 1: the count has not advanced for the enabled window (ALNK0 says on). 2: (FASE 6/6) it has not advanced
 * for the longer off window (ALNK0 says off, and the ISR's count says the audio is dead anyway). The caller resets on
 * either -- the next boot writes the record 0x14 carries -- and tells them apart only in the record's marks. */
static inline int fm1_audio_sup_step(fm1_audio_sup_t *s, int running, uint32_t halves, int armed)
{
    if (!armed) {                   /* still booting: not the detector's to judge */
        s->seen = s->still = 0;
        return 0;
    }
    if (halves != s->seen) {        /* it moved: alive, and the window starts again */
        s->seen = halves;
        s->still = 0;
        return 0;
    }
    s->still++;
    if (running)                    /* enabled: the shorter window, and a stall is a stall */
        return s->still > FM1_AUDIO_SUP_TICKS;
    /* the peripheral says off AND the count is frozen: the window is longer (an off peripheral has a legitimate
     * moment), and past it the audio is dead whichever way the bit reads -- that is answer 2. */
    return s->still > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;
}

#endif
