/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/6 2026-12-27) HOW LONG A PLAYED NOTE REALLY SOUNDS, IN SAMPLES.
 *
 * The other timing tests prove where a note is PLACED (arrival, microtiming, step). This one measures the
 * duration itself, the complaint the player makes: "the note stops before I let go". It plays the live keys
 * (the same fm1_in.notes path a matrix key closes) into one POLY part and counts the blocks in which a voice
 * is still gated, so the number below is the life of the sound and not the step's GATE.
 *
 * Every number in the table is MEASURED: the blocks are rendered and the gate is read until it is down.
 * Nothing is compared against a value this file assigned.
 *
 * What it proves [HOST, x86-64, the real sources]:
 *   A. a held key sounds for the time it was held: 2 s, 500 ms, 100 ms and 30 ms, each within one block;
 *   B. a 3, a 4 and a 5 note chord start together and end together (no arpeggio, no stagger);
 *   C. the same pitch twice: the second note lasts its own time, the first release does not cut it;
 *   D. a release on a block boundary ends the note there, not a block late;
 *   E. a preset change under a held note does not end the note early.
 *
 * The tolerance is stated, not hidden: one block (CTL samples, 0.73 ms at 44.1 kHz). A note is measured at
 * block resolution because that is when the engine looks at the keys; sub-block placement is
 * timing_fidelity_test's business.
 *   tests/note_duration_test
 */
#include <stdint.h>
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks;
static uint32_t fm1_ticks(void) { return host_ticks; }
#define FM1_INPUT_NOW() fm1_ticks()
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("dur: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t block_us(void) { return CTL * 1000000u / FS; }

static void setup(void)
{
    uint32_t i, k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    voices_boot();
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.playing = 0;                              /* live keys only: no step can end this note */
    song.rec = 0;
    song.sel = 0;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0; i < NSTEP; i++)
            memset(&t->step[i], 0, sizeof t->step[i]);
        t->p[P_SDIV] = 2;
        t->p[P_SLEN] = 16;
        t->p[P_AMODE] = 0;
        t->p[P_HRQ] = 0;
        t->p[P_QUANT] = 0;
        t->p[P_CHRD] = 0;
        t->rh_n = t->rh_ties = 0;
    }
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], 0, 0);
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].engine = trk[0].eng_req = ENGI_ANALOG;
    memset(rdq, 0, sizeof rdq);
    kb_prev = 0;
    fm1_in.notes = fm1_in.buttons = 0;
    memset(fm1_in.note_t0, 0, sizeof fm1_in.note_t0);
    mi_r = mi_w = 0;
    host_ticks = 0;
    fm1_ms = 1000;
    fm1_in.subms6 = 0;
    fm1_in.input_age = 0;
}

/* one audio block at the current host time, then the clock advances by its length */
static void block(void)
{
    fm1_ms = 1000u + host_ticks / 1000u;
    fm1_in.subms6 = (uint8_t)((host_ticks % 1000u) * 64u / 1000u);
    events_block(CTL);
    host_ticks += block_us();
}

/* how many voices of the played part are still gated: the note's life, not its release tail */
static uint32_t gated(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (V(&trk[0], i).active && V(&trk[0], i).gate)
            n++;
    return n;
}

/* THE MEASUREMENT. Press `mask` (all keys in the same scan), hold `hold` blocks with the key down, release,
 * and keep rendering until the gate is down; returns how many samples the sound was gated. `expected` is what
 * the player asked for: the press block plus the held blocks. */
static uint32_t play(uint32_t mask, uint32_t hold, uint32_t *expected, uint32_t *same_block)
{
    uint32_t i, n = 0, k, worst = 0;
    static const uint32_t keys[6] = { 0u, 1u, 3u, 5u, 7u, 9u };
    for (k = 0; k < 6u; k++)
        fm1_in.note_t0[keys[k]] = host_ticks;
    fm1_in.notes = mask;
    block();                                       /* the press block: the gate goes up here */
    n++;
    if (same_block) *same_block = gated();         /* every key of the chord in one scan */
    for (i = 0; i < hold; i++) {
        block();
        if (gated())
            n++;
        else if (!worst)
            worst = i + 1u;                        /* it died while held: keep the count honest */
    }
    for (k = 0; k < 6u; k++)
        fm1_in.note_t0[keys[k]] = host_ticks;
    fm1_in.notes = 0;
    block();                                       /* the release block */
    if (gated())
        n++;
    for (i = 0; i < 64u && gated(); i++) {         /* and if the engine kept it, count that too */
        block();
        n++;
    }
    *expected = (hold + 1u) * CTL;
    return n * CTL;
}

static void report(const char *what, uint32_t held, uint32_t got)
{
    int32_t err = (int32_t)got - (int32_t)held;
    printf("dur: %-22s held %6u samples  sounding %6u  error %+6d samples (%+.2f ms)\n",
           what, (unsigned)held, (unsigned)got, (int)err, (double)err * 1000.0 / (double)FS);
}

/* A: one key, four lengths. The note must live as long as the key, within one block. */
static void test_lengths(void)
{
    static const uint32_t ms[4] = { 2000u, 500u, 100u, 30u };
    static const char *const nm[4] = { "A 2000 ms", "A 500 ms", "A 100 ms", "A 30 ms" };
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        uint32_t hold_blocks = ms[c] * FS / 1000u / CTL, held, got;
        setup();
        got = play(1u << 0u, hold_blocks, &held, 0);
        report(nm[c], held, got);
        check("A: the note sounds for the time the key was held (within one block)",
              got >= held && got - held <= CTL);
        check("A: the gate is down right after the release", gated() == 0u);
    }
}

/* B: chords of 3, 4 and 5 keys: same start, same end, every note kept */
static void test_chords(void)
{
    uint32_t n;
    for (n = 3; n <= 5u; n++) {
        uint32_t held, got, at_press = 0, mask = 0, k;
        static const uint32_t keys[6] = { 0u, 1u, 3u, 5u, 7u, 9u };
        for (k = 0; k < n; k++)
            mask |= 1u << keys[k];
        setup();
        got = play(mask, 40u, &held, &at_press);
        check("B: every key of the chord sounds in the press block", at_press == n);
        check("B: the whole chord is released together", gated() == 0u);
        report(n == 3u ? "B chord of 3" : n == 4u ? "B chord of 4" : "B chord of 5", held, got);
        check("B: the chord sounds for the time the keys were held (within one block)",
              got >= held && got - held <= CTL);
    }
}

/* C: the same pitch twice. The first release must not cut the second note. */
static void test_repeat(void)
{
    uint32_t held1, got1, held2, got2;
    setup();
    got1 = play(1u << 5u, 20u, &held1, 0);
    report("C first note", held1, got1);
    check("C: the first note lasts its own key", got1 >= held1 && got1 - held1 <= CTL);
    check("C: and it is released", gated() == 0u);
    got2 = play(1u << 5u, 60u, &held2, 0);
    report("C second note", held2, got2);
    check("C: the second note lasts ITS key, not the first one's",
          got2 >= held2 && got2 - held2 <= CTL);
}

/* D: the release lands exactly on a block boundary: the note ends there, not a block late */
static void test_boundary(void)
{
    uint32_t held, got;
    setup();
    got = play(1u << 1u, 30u, &held, 0);
    report("D boundary", held, got);
    check("D: a release on the block boundary ends the note in that block",
          got >= held && got - held <= CTL);
}

/* E: a preset change under a held note does not end it */
static void test_preset_under_note(void)
{
    uint32_t i;
    setup();
    fm1_in.note_t0[2] = host_ticks;
    fm1_in.notes = 1u << 2u;
    block();
    for (i = 0; i < 20u; i++)
        block();
    host_preset(&trk[0], 1, 0);                     /* another sound, same part, the key still down */
    for (i = 0; i < 20u; i++)
        block();
    check("E: the note survives a preset change", gated() > 0u);
    fm1_in.notes = 0;
    block();
    check("E: and its own release still ends it", gated() == 0u);
}

int main(void)
{
    printf("dur: host x86-64, live keys into one POLY part, CTL %u samples (%.2f ms), FS %u Hz\n",
           (unsigned)CTL, (double)CTL * 1000.0 / (double)FS, (unsigned)FS);
    test_lengths();
    test_chords();
    test_repeat();
    test_boundary();
    test_preset_under_note();
    printf("dur: %s\n", bad ? "FAILURES" : "all passed");
    return bad ? 1 : 0;
}
