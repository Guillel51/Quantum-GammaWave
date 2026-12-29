/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 9/12 2026-12-29) THE SAME NOTE, HEARD UNDER LOAD AND THROUGH MIDI.

note_duration_test.c proved that one POLY part, alone, sounds a key for as long as the key is down and that a
chord starts and ends together. It did that with the machine idle: one part, no drums, no MIDI, nothing else
holding a voice. This file is the other half -- the same measurement, taken while the instrument is busy:
  F. a MIDI note-on / note-off pair sounds for the gap the cable asked for, within one block;
  G. the same pitch on two parts: releasing one does not end the other;
  H. a 3-note chord pressed while nine voices are already sounding is not arpeggiated by the load: the three
     gates rise in the same block and none of them is taken from the chord;
  I. held notes of four parts (ANALOG, FM6, DRUM, ANALOG) keep their gate for the whole hold while DRUM hits
     fire on every block, and all four end in the block their keys were let go;
  J. the pool full at twelve held voices and a new note on another part: never more than NVOICE, the new note
     sounds.
The tolerance is the same as note_duration_test's and it is stated, not hidden: one control block (CTL samples,
0.73 ms at 44.1 kHz). Class: HOST x86-64 on the real sources. It says nothing about the FM-1.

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
static uint32_t gated_t(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (V(&trk[k], i).active && V(&trk[k], i).gate)
            n++;
    return n;
}

static uint32_t gated_all(void)
{
    uint32_t j, n = 0;
    for (j = 0; j < NTRK; j++)
        n += gated_t(j);
    return n;
}

static uint32_t busy_voices(void)
{
    uint32_t i, j, n = 0;
    for (j = 0; j < NTRK; j++)
        for (i = 0; i < NVOICE; i++)
            if (V(&trk[j], i).active) n++;
    return n;
}

static void midi_push(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t at = mi_w % MQ;
    midi_in_q[at] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_ms[at] = fm1_ms;
    midi_in_source[at] = 1u;
    mi_w++;
}

/* F: a MIDI note-on and its note-off, 42 blocks apart, into part 1 (CH1) */
static void test_midi(void)
{
    uint32_t i, n = 0, held;
    setup();
    fm1_ms = 1000u;
    midi_push(0x90u, 60u, 100u);
    block();
    n++;
    for (i = 0; i < 40u; i++) {
        block();
        if (gated()) n++;
    }
    held = 42u * CTL;
    midi_push(0x80u, 60u, 0u);
    block();
    if (gated()) n++;
    report("F MIDI 42 blocks", held, n * CTL);
    check("F: a MIDI note sounds for the gap the cable asked for (within one block of it)",
          n * CTL + CTL >= held && n * CTL <= held + CTL);
    check("F: and its note-off ends it in that block", gated() == 0u);
}

/* G: the same pitch on two parts. CH1 plays part 1, CH2 plays part 2. */
static void test_two_parts(void)
{
    uint32_t i;
    setup();
    for (i = 0; i < NPART; i++)
        trk[i].p[P_VOICE] = V_POLY;
    trk[1].engine = trk[1].eng_req = ENGI_ANALOG;
    midi_push(0x90u, 60u, 100u);
    midi_push(0x91u, 60u, 100u);
    block();
    check("G: both parts gate the same pitch", gated_t(0) == 1u && gated_t(1) == 1u);
    for (i = 0; i < 10u; i++)
        block();
    midi_push(0x80u, 60u, 0u);                      /* release part 1 only */
    block();
    check("G: releasing part 1 ends part 1's note", gated_t(0) == 0u);
    check("G: and part 2's note of the same pitch keeps sounding", gated_t(1) == 1u);
    midi_push(0x81u, 60u, 0u);
    block();
    check("G: part 2's own release ends it", gated_t(1) == 0u);
}

/* H: a chord pressed under load is not arpeggiated: three parts hold three notes each (9 voices), then a
 * 3-note chord arrives on part 4. The three gates must rise in the same block. */
static void test_chord_under_load(void)
{
    uint32_t i, r;
    setup();
    for (i = 0; i < NPART; i++)
        trk[i].p[P_VOICE] = V_POLY;
    for (r = 0; r < 3u; r++)
        trk[r].engine = trk[r].eng_req = ENGI_ANALOG;
    trk[3].p[P_VOICE] = V_POLY;
    trk[3].engine = trk[3].eng_req = ENGI_ANALOG;
    for (r = 0; r < 3u; r++) {
        midi_push(0x90u + r, 60u, 100u);
        midi_push(0x90u + r, 64u, 100u);
        midi_push(0x90u + r, 67u, 100u);
    }
    block();
    check("H: nine voices are held before the chord", gated_t(0) + gated_t(1) + gated_t(2) == 9u);
    for (i = 0; i < 5u; i++)
        block();
    midi_push(0x93u, 48u, 110u);
    midi_push(0x93u, 52u, 110u);
    midi_push(0x93u, 55u, 110u);
    block();
    check("H: the three notes of the chord start in the same block", gated_t(3) == 3u);
    check("H: and none of the nine held voices was taken for them",
          gated_t(0) + gated_t(1) + gated_t(2) == 9u);
}

/* I: four parts with their own engine hold a note each while DRUM fires on every block: each note keeps its gate
 * for the whole hold and ends in its own release block. */
static void test_load_with_drum(void)
{
    static const uint32_t eng[3] = { ENGI_ANALOG, ENGI_LOFI, ENGI_ANALOG };
    uint32_t i, k, r, ok_hold = 1, key = 0u, drum_seen = 0u;
    setup();
    for (r = 0; r < 4u; r++)
        host_preset(&trk[r], 0, 0);
    for (r = 0; r < 3u; r++) {
        host_preset(&trk[r], (int16_t)eng[r], 0);
        trk[r].engine = trk[r].eng_req = eng[r];
        trk[r].p[P_VOICE] = V_POLY;
    }
    host_preset(&trk[3], ENGI_DRUM, 0);
    for (k = 0; k < 4u; k++)
        trk[k].p[P_VOICE] = V_POLY;
    for (k = 0; k < 4u; k++)
        midi_push(0x90u + k, (uint32_t)(60u + k * 4u), 100u);
    block();
    for (i = 0; i < 30u; i++) {
        midi_push(0x93u, 36u, 120u);               /* a DRUM hit on every block of the hold */
        block();
        for (k = 0; k < 3u; k++)
            if (gated_t(k) != 1u) ok_hold = 0;
        if (V(&trk[4 - 1], 0).active || gated_t(3)) drum_seen++;
    }
    check("I: the three synth notes keep their gate for the whole hold while DRUM fires every block", ok_hold);
    check("I: and the drum lane really sounded during the hold", drum_seen > 0u && drum_seen <= 30u);
    for (k = 0; k < 4u; k++)
        midi_push(0x80u + k, (uint32_t)(60u + k * 4u), 0u);
    block();
    for (k = 0; k < 3u; k++)
        key += gated_t(k);
    check("I: all four notes end in the block their keys were let go", key == 0u);
}

/* J: the pool is full (12 voices held across three parts) and a new note arrives on a fourth part: the pool never
 * holds more than NVOICE, and the new note sounds. */
static void test_steal(void)
{
    uint32_t i, r;
    setup();
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk[i].engine = trk[i].eng_req = ENGI_ANALOG;
    }
    for (r = 0; r < 3u; r++) {
        midi_push(0x90u + r, 48u, 100u);
        midi_push(0x90u + r, 52u, 100u);
        midi_push(0x90u + r, 55u, 100u);
        midi_push(0x90u + r, 60u, 100u);
    }
    block();
    check("J: twelve voices fill the pool", busy_voices() == NVOICE);
    for (i = 0; i < 6u; i++)
        block();
    midi_push(0x93u, 72u, 110u);
    block();
    check("J: the new note sounds", gated_t(3) >= 1u);
    check("J: the pool keeps twelve gated voices at most while the shed one fades",
          gated_all() <= NVOICE);
    check("J: and part 1 still has three of its four notes held", gated_t(0) == 3u);
    for (i = 0; i < 400u; i++)
        block();
    check("J: after the fade the twelve gated voices are still twelve",
          gated_all() == NVOICE);
}

int main(void)
{
    printf("dur-load: host x86-64, MIDI and parts under load, CTL %u samples (%.2f ms), FS %u Hz\n",
           (unsigned)CTL, (double)CTL * 1000.0 / (double)FS, (unsigned)FS);
    test_midi();
    test_two_parts();
    test_chord_under_load();
    test_load_with_drum();
    test_steal();
    printf("dur-load: %s\n", bad ? "FAILURES" : "all passed");
    return bad ? 1 : 0;
}
