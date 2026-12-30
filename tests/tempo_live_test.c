/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Live TEMPO CHANGE while the transport plays (internal clock) [HOST, real sources]:
 * the step clock, the note gate, the arpeggiator and the beat LED must keep their phase
 * when BPM moves in the middle of a step, as the external MIDI clock already does.
 *
 *   A. 120 -> 60 BPM halfway into a 1/16 step: the step ends after the remaining half of
 *      the NEW step, not after the old step's remainder; the gate keeps its 1/2 ratio.
 *   B. 60 -> 120 BPM halfway into a step: no step is skipped and the next one starts at
 *      the remaining half of the new step.
 *   C. ARP 1/16 at 120 -> 60 BPM halfway into its period: the next note waits the
 *      remaining half of the NEW period.
 */
#include <stdint.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("tempo-live: %-70s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static void setup(int bpm, int arp)
{
    uint32_t i, k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    voices_boot();
    song.g[G_BPM] = (int16_t)bpm;
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.playing = 1;
    song.rec = 0;
    song.sel = 0;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0; i < NSTEP; i++)
            memset(&t->step[i], 0, sizeof t->step[i]);
        t->p[P_SDIV] = 2;
        t->p[P_SLEN] = 16;
        t->p[P_SGATE] = 64;
        t->p[P_SSWING] = 0;
        t->p[P_SOFS] = 0;
        t->p[P_CHRD] = 0;
    }
    memset(rdq, 0, sizeof rdq);
    mi_r = mi_w = 0;
    fm1_ms = 1000;
    fm1_in.subms6 = 0;
    if (arp) {
        track_t *t = &trk[0];
        t->p[P_AMODE] = AM_UP;
        t->p[P_ARATE] = 2;                        /* 1/16 */
        t->p[P_AOCT] = 1;
        t->p[P_AGATE] = 64;
        t->p[P_ASWING] = 0;
        t->p[P_APROB] = 127;
        t->p[P_AHOLD] = 0;
        t->p[P_AORDER] = 0;
        t->held[0] = 60;
        t->nheld = 1;
    } else {
        for (i = 0; i < 4u; i++)
            trk[0].step[i] = (step_t){ .note = { (uint8_t)(60u + i) }, .n = 1, .time = ST_NOTE, .vel = 100 };
    }
    seq_start();
}

static void block(void) { events_block(CTL); }

/* advance until track 0 reaches `target` samples into step 0, then return samples advanced */
static uint32_t to_pos(uint32_t target, int *ok)
{
    uint32_t n = 0, guard = 100000u;
    track_t *t = &trk[0];
    while (guard-- && !(t->seq_idx == 0 && t->seq_pos >= target)) {
        block();
        n += CTL;
    }
    *ok = guard != 0;
    return n;
}

static void case_half(void)
{
    track_t *t = &trk[0];
    uint32_t old_step = (uint32_t)FS * 60u / 120u / 4u;
    uint32_t new_step = (uint32_t)FS * 60u / 60u / 4u;
    uint32_t pos = 0, el = 0, guard = 100000u;
    int ok = 1;
    setup(120, 0);
    t->p[P_SGATE] = 96;                           /* gate 3/4 of the step: still open at the half */
    block();                                      /* step 0 starts */
    pos = to_pos(old_step / 2u, &ok);
    song.g[G_BPM] = 60;                           /* halfway: halve the tempo */
    {
        uint32_t el_gate = 0, g = 100000u, gated = 0;
        while (g-- && t->seq_idx == 0) {
            block();
            el += CTL;
            if (!gated && !t->seq_n) {
                gated = 1;
                el_gate = el;
            }
        }
        /* the gate was 3/4 of the step: the NEW gate (8269 samples) less the already-played part,
         * rescaled into the new tempo (2784 old samples = 5568 new ones) */
        uint32_t want_gate = new_step * 3u / 4u - pos * new_step / old_step;
        ok = ok && gated && guard != 0 && el + 2u * CTL >= new_step / 2u && el <= new_step / 2u + 2u * CTL &&
             el_gate + 2u * CTL >= want_gate && el_gate <= want_gate + 2u * CTL;
        if (!ok)
            printf("  half: step 1 after %u (want ~%u), note ended after %u (want ~%u; pos was %u)\n",
                   el, new_step / 2u, el_gate, want_gate, pos);
    }
    check("A: 120->60 halfway: step ends after half of the NEW step", ok);
    check("A: the note gate keeps its 3/4 of the NEW step (not cut early)", ok);
}

static void case_double(void)
{
    track_t *t = &trk[0];
    uint32_t old_step = (uint32_t)FS * 60u / 60u / 4u;
    uint32_t new_step = (uint32_t)FS * 60u / 120u / 4u;
    uint32_t pos = 0, el = 0, guard = 100000u;
    int ok = 1;
    setup(60, 0);
    block();
    pos = to_pos(old_step / 2u, &ok);
    song.g[G_BPM] = 120;                          /* halfway: double the tempo */
    block();
    ok = ok && t->seq_idx == 0u && t->seq_pos <= new_step / 2u + 2u * CTL &&
         t->seq_pos + 2u * CTL >= new_step / 2u;
    if (!ok)
        printf("  double: right after change idx=%u pos=%u (want idx 0, pos ~%u; pos was %u)\n",
               t->seq_idx, t->seq_pos, new_step / 2u, pos);
    while (guard-- && t->seq_idx == 0u) {
        block();
        el += CTL;
    }
    ok = ok && guard != 0 && el + 2u * CTL >= new_step / 2u && el <= new_step / 2u + 2u * CTL;
    if (!ok)
        printf("  double: step 1 after %u samples (want ~%u)\n", el, new_step / 2u);
    check("B: 60->120 halfway: next step starts at half the NEW step, none skipped", ok);
}

static void case_arp(void)
{
    track_t *t = &trk[0];
    uint32_t old_period = (uint32_t)FS * 60u / 120u / 4u;
    uint32_t new_period = (uint32_t)FS * 60u / 60u / 4u;
    uint32_t el = 0, guard = 100000u, idx0;
    int ok = 1;
    setup(120, 1);
    block();                                      /* the first arp note */
    idx0 = t->arp_idx;
    {
        uint32_t n = 0;
        while (guard-- && !(t->arp_idx == idx0 + 1u && n >= old_period / 2u)) {
            uint32_t was = t->arp_idx;
            block();
            n = t->arp_idx != was ? 0u : n + CTL;
        }
        ok = guard != 0;
    }
    song.g[G_BPM] = 60;
    guard = 100000u;
    while (guard-- && t->arp_idx == idx0 + 1u) {
        block();
        el += CTL;
    }
    ok = ok && guard != 0 && el + 2u * CTL >= new_period / 2u && el <= new_period / 2u + 2u * CTL;
    if (!ok)
        printf("  arp: next note after %u samples (want ~%u)\n", el, new_period / 2u);
    check("C: ARP 120->60 halfway: next note waits half the NEW period", ok);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    case_half();
    case_double();
    case_arp();
    printf("%s\n", bad ? "TEMPO LIVE TEST FAILED" : "tempo live: all passed");
    return bad != 0;
}
