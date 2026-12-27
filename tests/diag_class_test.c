/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/7 2026-12-27) WHAT STOPPED, ONE CLASS PER SCENARIO. Host x86-64: crash_info.h is pure arithmetic, so the
 * table below is every case the instrumentation of this phase claims to tell apart. The unit's own words are the
 * inputs -- the TIMER5 tick count after the loop's last pass, the audio halves after it, core 1's own count and the
 * previous record's vector -- and the expected class comes from the scenario it describes. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>          /* (hal/fm1_crash.h's copy needs it on a host) */
#include "crash_info.h"

static int bad, ok;
static void chk(const char *n, uint32_t got, uint32_t want)
{
    if (got != want) {
        printf("FAIL %s: got %u want %u\n", n, (unsigned)got, (unsigned)want);
        bad++;
    } else {
        ok++;
    }
}

int main(void)
{
    /* A/C/D/E/J: the tick stopped with the loop and core 1 did not move either */
    chk("CPU gone: no tick, no core 1, no audio", cr_stop_class(0, 0, 0, 0), CR_STOP_CPU_GONE);
    /* H/J: the tick kept firing, the audio did not follow: the loop is the thing that stopped */
    chk("loop spin: 3 000 ticks, audio together", cr_stop_class(3000, 7, 2, 0), CR_STOP_LOOP_SPIN);
    chk("loop spin: one tick only", cr_stop_class(1, 0, 0, 0), CR_STOP_LOOP_SPIN);
    /* F/G: the tick and the audio both went on, the loop did not */
    chk("audio dead: tick alive, halves > 64", cr_stop_class(900, 4, 65, 0), CR_STOP_AUDIO_DEAD);
    chk("audio dead: exactly the threshold", cr_stop_class(900, 4, 64, 0), CR_STOP_AUDIO_DEAD);
    chk("audio together: one below the threshold", cr_stop_class(900, 4, 63, 0), CR_STOP_LOOP_SPIN);
    /* B/K/L: core 0 answered nothing, core 1's own count moved */
    chk("core 1 only: beat moved, no tick", cr_stop_class(0, 12, 0, 0), CR_STOP_CORE1_ONLY);
    /* M: the record this boot replaced was a CPU exception */
    chk("after a fault: vec 1, tick gone", cr_stop_class(0, 0, 0, 1), CR_STOP_CPU_GONE | CR_STOP_AFTER_FAULT);
    chk("after a fault: vec 1, loop spin", cr_stop_class(500, 0, 0, 1), CR_STOP_LOOP_SPIN | CR_STOP_AFTER_FAULT);
    /* a previous record that was a hang is not a fault */
    chk("after a hang: vec FFFFFFFF", cr_stop_class(0, 0, 0, 0xFFFFFFFFu), CR_STOP_CPU_GONE);
    /* the counters wrap: the subtraction is done by the caller, so a wrapped beat is still a beat */
    chk("wrapped halves: 4 halves after the loop", cr_stop_class(10, 1, 4, 0), CR_STOP_LOOP_SPIN);

    printf("diag class: %d checks, %d failed\n", ok + bad, bad);
    return bad ? 1 : 0;
}
