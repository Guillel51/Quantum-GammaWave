/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (ETAPA 2) TIMING, KEY/MIDI RESPONSE AND FAITHFUL RECORDING.
 *
 * What this proves [HOST, x86-64, the real sources]:
 *   A. a key press is recorded at its real arrival (the first closed scan), not at the block that processed it;
 *   B. a key release measures the real held length from the first open scan;
 *   C. MIDI events keep their millisecond + fractional-millisecond arrival and preserve queue order;
 *   D. microtiming has 1/32-step resolution, and an old 1/16-step value reads at the same time (2x value);
 *   E. chords and fast passages keep every note, with no loss, duplicate or reorder;
 *   F. playback places each recorded note at step + micro, within one block, and keeps the order;
 *   G. the 5-bit microtiming survives a project round trip.
 */
#include <stdint.h>
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks;
static uint32_t fm1_ticks(void) { return host_ticks; }
#define FM1_INPUT_NOW() fm1_ticks()
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("timing: %-72s %s\n", what, ok ? "ok" : "FAIL");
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
    song.playing = 1;
    song.rec = 1;
    song.sel = 0;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0; i < NSTEP; i++)
            memset(&t->step[i], 0, sizeof t->step[i]);
        t->p[P_SDIV] = 2;
        t->p[P_SLEN] = 16;
        t->p[P_SGATE] = 64;
        t->p[P_AMODE] = 0;
        t->p[P_SSWING] = 0;
        t->p[P_HRQ] = 0;
        t->p[P_SOFS] = 0;
        t->p[P_CSTR] = 0;
        t->p[P_QUANT] = 0;
        t->p[P_CHRD] = 0;
        t->rh_n = t->rh_ties = 0;
    }
    memset(rdq, 0, sizeof rdq);
    kb_prev = 0;
    fm1_in.notes = fm1_in.buttons = 0;
    memset(fm1_in.note_t0, 0, sizeof fm1_in.note_t0);
    mi_r = mi_w = 0;
    host_ticks = 0;
    fm1_ms = 1000;
    fm1_in.subms6 = 0;
    fm1_in.input_age = 0;
    seq_start();
}

/* one audio block at the current host time, then time advances */
static void block(void)
{
    fm1_ms = 1000u + host_ticks / 1000u;
    fm1_in.subms6 = (uint8_t)((host_ticks % 1000u) * 64u / 1000u);
    events_block(CTL);
    host_ticks += block_us();
}

static uint32_t step_len(void) { return div_samples(2); }

/* wait until track 0 is in step idx and its position is at least target samples into it */
static void wait_pos(track_t *t, uint32_t idx, uint32_t target)
{
    uint32_t guard = 200000u;
    while (guard-- && !(t->seq_idx == idx && t->seq_pos >= target))
        block();
}

static uint32_t age_us_for(uint32_t samples) { return samples * 1000000u / FS; }

static void key_press(uint32_t k, uint32_t age_samples)
{
    uint32_t us = age_us_for(age_samples);
    fm1_in.note_t0[k] = host_ticks - us;
    fm1_in.notes |= 1u << k;
    block();
}

static void key_release(uint32_t k, uint32_t age_samples)
{
    uint32_t us = age_us_for(age_samples);
    fm1_in.note_t0[k] = host_ticks - us;
    fm1_in.notes &= ~(1u << k);
    block();
}

static void midi_push(uint32_t st, uint32_t d1, uint32_t d2, uint32_t age_samples)
{
    uint32_t at = mi_w % MQ, us = age_us_for(age_samples);
    uint32_t age_ms = us / 1000u, age_frac = (us % 1000u) * 64u / 1000u;
    uint32_t ev_ms = fm1_ms, ev_frac = fm1_in.subms6;
    int32_t df = (int32_t)ev_frac - (int32_t)age_frac;
    if (df < 0) {
        ev_ms--;
        df += 64;
    }
    ev_ms -= age_ms;
    midi_in_q[at] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_ms[at] = ev_ms;
    midi_in_source[at] = (uint8_t)(1u | ((uint32_t)df << 2));
    mi_w++;
}

static int near(int32_t a, int32_t b, int32_t tol) { return a >= b - tol && a <= b + tol; }

static int test_key(void)
{
    track_t *t = &trk[0];
    uint32_t step = step_len(), target = step * 5u / 16u, rel = step * 13u / 16u;
    int ok;
    setup();
    block();                                        /* start step 0 */
    wait_pos(t, 1u, target);
    key_press(7u, t->seq_pos - target);             /* C4: key 7 */
    ok = t->step[1].n == 1u && t->step[1].note[0] == 60u && near(ST_MICRO(&t->step[1]), 10, 1);
    if (!ok)
        printf("  key: step1 n=%u note=%u micro=%d (want 10)\n", t->step[1].n, t->step[1].note[0], ST_MICRO(&t->step[1]));
    check("A: key press recorded at its real arrival (5/16 step -> +10/32)", ok);
    wait_pos(t, 1u, rel);
    key_release(7u, t->seq_pos - rel);
    ok = near(ST_DUR(&t->step[1]), 8, 1);
    if (!ok)
        printf("  key: dur=%u (want 8/16)\n", ST_DUR(&t->step[1]));
    check("B: key release measures the real held length (8/16 step)", ok);
    return bad;
}

static int test_subblock(void)
{
    track_t *t = &trk[0];
    uint32_t step = step_len(), arrival = step * 6u / 16u, target = arrival + 300u;
    int ok;
    setup();
    block();
    wait_pos(t, 1u, target);                         /* 300+ samples (6.8 ms, >8 blocks) after the arrival */
    key_press(7u, t->seq_pos - arrival);             /* the key was seen 300+ samples before this block */
    ok = t->step[1].n == 1u && near(ST_MICRO(&t->step[1]), 12, 0);
    if (!ok)
        printf("  key age: step1 n=%u micro=%d (want 12; arrived %u samples before the block)\n",
               t->step[1].n, ST_MICRO(&t->step[1]), t->seq_pos - arrival);
    check("A2: an arrival more than 8 blocks old records at its true 6/16 step (+12/32)", ok);
    key_release(7u, 0u);                             /* let the key go: no state leaks into the next test */
    return bad;
}

static int test_midi(void)
{
    track_t *t = &trk[0];
    uint32_t step = step_len(), target = step * 3u / 16u, rel = step * 7u / 16u;
    int ok;
    setup();
    block();
    wait_pos(t, 1u, target);
    midi_push(0x90u, 64u, 100u, t->seq_pos - target);
    block();
    ok = t->step[1].n == 1u && t->step[1].note[0] == 64u && near(ST_MICRO(&t->step[1]), 6, 1);
    if (!ok)
        printf("  midi: step1 n=%u note=%u micro=%d (want 6)\n", t->step[1].n, t->step[1].note[0], ST_MICRO(&t->step[1]));
    check("C: MIDI note-on keeps its sub-ms arrival (3/16 step -> +6/32)", ok);
    wait_pos(t, 1u, rel);
    midi_push(0x80u, 64u, 0u, t->seq_pos - rel);
    block();
    ok = near(ST_DUR(&t->step[1]), 4, 1);
    if (!ok)
        printf("  midi: dur=%u (want 4/16)\n", ST_DUR(&t->step[1]));
    check("C: MIDI note-off measures the held length (4/16 step)", ok);

    /* two events in one block keep their order and both are recorded */
    setup();
    block();
    wait_pos(t, 2u, step * 2u / 16u);
    midi_push(0x90u, 60u, 100u, t->seq_pos - step * 2u / 16u);
    midi_push(0x90u, 67u, 100u, t->seq_pos - step * 2u / 16u);
    block();
    ok = t->step[2].n == 2u && t->step[2].note[0] == 60u && t->step[2].note[1] == 67u;
    check("C: simultaneous MIDI notes keep queue order, no loss or duplicate", ok);
    return bad;
}

static int test_chord_and_fast(void)
{
    track_t *t = &trk[0];
    uint32_t step = step_len(), i, n = 0;
    int ok = 1;
    setup();
    block();
    wait_pos(t, 2u, step * 4u / 32u);
    for (i = 0; i < 3u; i++)
        fm1_in.note_t0[7u + 2u * i] = host_ticks - age_us_for(t->seq_pos - step * 4u / 32u);
    fm1_in.notes |= (1u << 7) | (1u << 9) | (1u << 11);
    block();
    ok &= t->step[2].n == 3u && near(ST_MICRO(&t->step[2]), 4, 1);
    for (i = 0; i < t->step[2].n; i++)
        if (t->step[2].note[i] == 60u || t->step[2].note[i] == 62u || t->step[2].note[i] == 64u)
            n++;
    ok &= n == 3u;
    check("E: a three-key chord records all notes at one microtime", ok);

    /* fast passage: one note per step with alternating micro offsets, no loss or reorder */
    setup();
    block();
    for (i = 0; i < 8u; i++) {
        uint32_t target = step * (i & 1u ? 12u : 4u) / 32u;
        wait_pos(t, i, target);
        key_press(7u + (i % 4u), t->seq_pos - target);
        key_release(7u + (i % 4u), 0u);
    }
    ok = 1;
    for (i = 0; i < 8u; i++)
        ok &= t->step[i].n == 1u && t->step[i].note[0] == (uint8_t)(60u + (i % 4u)) &&
              near(ST_MICRO(&t->step[i]), i & 1u ? 12 : 4, 1);
    check("E: eight fast notes keep every step, pitch and microtime", ok);
    return bad;
}

static int test_playback(void)
{
    track_t *t = &trk[0];
    uint32_t step = step_len(), b, n = 0, at[16], v0;
    int32_t want[2];
    int ok;
    setup();
    for (b = 0; b < NSTEP; b++)
        memset(&t->step[b], 0, sizeof t->step[b]);
    t->step[1] = (step_t){ .note = { 60 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    t->step[3] = (step_t){ .note = { 67 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    ST_MICRO_SET(&t->step[1], 10);
    ST_MICRO_SET(&t->step[3], -8);
    song.rec = 0;
    seq_start();
    for (b = 0; b < 4u * step / CTL + 8u && n < 16u; b++) {
        v0 = vage;
        seq_tick(t, CTL);
        for (; v0 < vage && n < 16u; v0++, n++)
            at[n] = b * CTL;
    }
    want[0] = (int32_t)step + 10 * (int32_t)step / 32;
    want[1] = 3 * (int32_t)step - 8 * (int32_t)step / 32;
    ok = n == 2u && near((int32_t)at[0], want[0], 2 * (int32_t)CTL) &&
         near((int32_t)at[1], want[1], 2 * (int32_t)CTL);
    if (!ok)
        printf("  play: n=%u at0=%u want %d at1=%u want %d\n", n, at[0], want[0], at[1], want[1]);
    check("F: playback places +10/32 and -8/32 notes within one block, in order", ok);
    return bad;
}

static int test_project(void)
{
    project_t a, c;
    project_store_t p;
    step_t old;
    int ok;
    setup();
    memset(&old, 0, sizeof old);
    old.cwhen = 4u << 4;                            /* old +4/16, ctime bit 7 = 0 */
    ok = ST_MICRO(&old) == 8;
    check("D: an old +4/16 value reads as +8/32 (same time)", ok);
    trk[0].step[2] = (step_t){ .note = { 62 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    ST_MICRO_SET(&trk[0].step[2], -15);
    trk[0].step[3] = (step_t){ .note = { 65 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    ST_MICRO_SET(&trk[0].step[3], 15);
    proj_blank(&a);
    a.t[0].step[2] = trk[0].step[2];
    a.t[0].step[3] = trk[0].step[3];
    ok = proj_pack(&p, &a) && proj_import(&c, &p, sizeof p) &&
         ST_MICRO(&c.t[0].step[2]) == -15 && ST_MICRO(&c.t[0].step[3]) == 15;
    check("G: 5-bit microtiming survives the project round trip", ok);
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_key();
    test_subblock();
    test_midi();
    test_chord_and_fast();
    test_playback();
    test_project();
    printf("%s\n", bad ? "TIMING FIDELITY TEST FAILED" : "timing fidelity tests passed");
    return bad != 0;
}
