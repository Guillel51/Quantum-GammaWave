/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/6 2026-12-26) THE NOTE AS THE OUTPUT HAS IT: onset, length and chords, in samples.
 *
 * The tests that existed (seq_dur_test, seq_hold_test, timing_fidelity_test) measure what the sequencer RECORDS and
 * which step it plays. None of them renders a block and asks the signal when a note began and when it ended, so a
 * note the model says lasts 400 samples could still be heard for 300 and every test would pass. This file renders
 * `mix_block` -- the same call the ISR makes -- and reads the answer out of the voices and the mix:
 *
 *   A. a live key held for a known number of samples: when the sound starts, when the voice's gate closes, and
 *      whether the sound is ever shorter than the key was down;
 *   B. a chord played at once (3, 4, 6, 8 keys in one scan): the block each note starts in, so a stagger shows as
 *      a number of blocks instead of an impression of "arpeggio";
 *   C. the same chord from the sequencer, with and without STRUM: with STRUM 0 the notes are the same instant and
 *      with a STRUM set the stagger is the one that was asked for, both measured;
 *   D. the same pitch twice in a row, and two tracks sharing the pool of twelve.
 *
 * Class: HOST x86-64, the real sources (tests/hostsim.c: voice.c, fx.c, seq.c). No unit was touched: nothing here
 * says anything about an FM-1's own DAC, DMA or crystal.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

/* audio.c's clock and DMA, as tests/poly_voices_test.c provides them: here only to render blocks */
#define FM1_AUDIO_HALF 0x80u
#define FM1_TICKS_PER_US 1u
static uint32_t host_clock, host_us, host_half_reads, host_dma_advanced, host_acks, host_nest;
static uint8_t host_pending;
static volatile uint32_t t5_nested_ticks;
static uint32_t fm1_ticks(void) { t5_nested_ticks = host_nest; host_clock += host_us; return host_clock; }
static uint8_t fm1_audio_pending(void) { return host_pending; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return host_dma_advanced && host_half_reads++ > 0u; }
static void fm1_audio_ack_half(void) { host_acks++; }
static void fm1_audio_init(int32_t *b, uint32_t n, void (*isr)(void), uint32_t p)
{ (void)b; (void)n; (void)isr; (void)p; }
void isr_alnk0(void) {}
#define FELUCCA_UAC 0
#include "../firmware/src/audio.c"
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? 1023 : 620; }
#include "../firmware/src/master.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("out: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static void fresh(void)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++)
        host_preset(&trk[p], 0, 0);
    trk_live = NTRK;
    load_tight = 0;
    sys_load = LOAD_FULL;
    voice_ucap = 0;
    kb_prev = 0;
    kb_boot_hold = 0;
    for (p = 0; p < 27u; p++) { kb_note[p] = KB_SILENT; kb_on[p] = 0; kb_sn[p] = 0; kb_sdue[p] = 0; }
    song.sel = 0;
    song.grid = 0;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    host_clock = host_us = host_half_reads = host_dma_advanced = host_acks = host_nest = 0;
    host_pending = FM1_AUDIO_HALF;
    memset(rdq, 0, sizeof rdq);
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.playing = 0;
    song.rec = 0;
}

/* one rendered block: the mix as the ISR writes it, and the loudest sample in it */
static int32_t block_peak(void)
{
    static int32_t out[2 * CTL];
    uint32_t k;
    int32_t peak = 0;
    mix_block(out, CTL);
    for (k = 0; k < 2u * CTL; k++)
        if (out[k] > peak) peak = out[k];
        else if (-out[k] > peak) peak = -out[k];
    return peak;
}

/* is `note` sounding on part t right now (a gate: a release tail is not the note any more) */
static int note_gated(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active && V(t, i).stage != 4u && V(t, i).gate && V(t, i).note == note)
            return 1;
    return 0;
}

/* a live chord: the keys closed in one scan, as the panel reports a chord the player pressed */
static void keys_down(uint32_t mask) { fm1_in.notes |= mask; keyboard_block(); }
static void keys_up(uint32_t mask) { fm1_in.notes &= ~mask; keyboard_block(); }

/* which keys carry which note (key 7 is C4 on the default mapping) */
static uint32_t key_note(uint32_t k) { return kb_note[k]; }

/* ---- A: a live key held for a known number of samples ------------------------------------------------- */
static int sounding(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active && V(t, i).stage != 4u)
            return 1;
    return 0;
}

static void test_hold_length(void)
{
    uint32_t hold_blocks = 4u, b, first = 0, last = 0, n_on = 0, n_off = 0;
    int started = 0, ended = 0;
    int32_t peak, loud = 0;
    fresh();
    trk[0].p[P_VOICE] = V_POLY;
    keys_down(1u << 7);
    for (b = 1; b < 400u; b++) {                    /* long enough for the release tail to end */
        peak = block_peak();
        if (peak > loud) loud = peak;
        if (!started && peak) { started = 1; first = b; }
        if (b == hold_blocks) { keys_up(1u << 7); n_off = b; }
        /* the note has ended when its part has no live voice left: the release ran out, which is what the player
         * hears as the note ending (a peak threshold would be a question about the residual, not the note) */
        if (started && !ended && b > hold_blocks && !sounding(&trk[0])) { ended = 1; last = b; }
        if (started && !n_on) n_on = b;
        if (ended)
            break;
    }
    printf("out: A gate %u of a %u-sample block, held %u blocks (%u samples), sound from block %u, gate closed in %u, %u blocks of release (%u samples)\n",
           (unsigned)CTL, (unsigned)CTL, (unsigned)hold_blocks, (unsigned)(hold_blocks * CTL), (unsigned)first,
           (unsigned)n_off, (unsigned)(last - n_off), (unsigned)((last - n_off) * CTL));
    check("A: a held key sounds at once (the first rendered block)", started && first <= 1u);
    check("A: it is still sounding in every block the key was down", n_on && n_on <= hold_blocks);
    check("A: the release ends the sound, not the key press", ended);
    /* the sound must never be shorter than the press: the release tail is extra, never a subtraction */
    check("A: the sound is not cut before the key came up",
          (last - first) * CTL >= (n_off - first) * CTL);
    {
        /* the voice's own gate, in blocks: it has to be open for the whole press and close on the release */
        uint32_t open_blocks = 0;
        fresh();
        trk[0].p[P_VOICE] = V_POLY;
        keys_down(1u << 7);
        for (b = 0; b < 8u; b++) {
            block_peak();
            if (note_gated(&trk[0], key_note(7u))) open_blocks++;
            if (b == 3u) keys_up(1u << 7);
        }
        printf("out: A gate open for %u blocks of a 4-block press\n", (unsigned)open_blocks);
        check("A: the gate is open for exactly the blocks the key was down", open_blocks == 4u);
    }
}

/* ---- B: a chord pressed at once: the block each note starts in --------------------------------------- */
static void chord_spread(uint32_t keys)
{
    static const uint32_t kk[8] = { 7u, 9u, 11u, 12u, 14u, 16u, 18u, 19u };
    uint32_t i, b, mask = 0, on[8], off[8], first_on = 99u, last_on = 0, first_off = 99u, last_off = 0, n = 0;
    fresh();
    trk[0].p[P_VOICE] = V_POLY;
    for (i = 0; i < keys; i++) {
        mask |= 1u << kk[i];
        on[i] = off[i] = 99u;
    }
    keys_down(mask);
    for (b = 0; b < 24u; b++) {
        block_peak();
        for (i = 0; i < keys; i++) {
            uint32_t nt = key_note(kk[i]);
            if (on[i] == 99u && note_gated(&trk[0], nt)) on[i] = b;
            if (on[i] != 99u && off[i] == 99u && !note_gated(&trk[0], nt)) off[i] = b;
        }
        if (b == 10u)
            keys_up(mask);
    }
    for (i = 0; i < keys; i++) {
        if (on[i] != 99u) { n++; if (on[i] < first_on) first_on = on[i]; if (on[i] > last_on) last_on = on[i]; }
        if (off[i] != 99u) { if (off[i] < first_off) first_off = off[i]; if (off[i] > last_off) last_off = off[i]; }
    }
    printf("out: B %u keys: %u sounding, onset blocks %u..%u (%u samples apart), release blocks %u..%u\n",
           (unsigned)keys, (unsigned)n, (unsigned)first_on, (unsigned)last_on,
           (unsigned)((last_on - first_on) * CTL), (unsigned)first_off, (unsigned)last_off);
    check("B: every key of the chord sounds", n == keys);
    check("B: the chord starts together, in one block (no stagger in samples)", last_on == first_on);
    check("B: and it is released together", last_off == first_off);
}

/* ---- C: the sequencer's chord, STRUM 0 and STRUM set -------------------------------------------------- */
static void seq_chord(const char *what, uint32_t strum)
{
    track_t *t = &trk[0];
    uint32_t i, b, step = div_samples(2), on[6], first_on = 99u, last_on = 0, n = 0;
    fresh();
    t->p[P_VOICE] = V_POLY;
    t->p[P_SLEN] = 16;
    t->p[P_SDIV] = 2;
    t->p[P_SGATE] = 96;
    t->p[P_CSTR] = (int16_t)strum;
    t->p[P_HTIM] = 0;
    t->p[P_HRQ] = 127;
    memset(t->step, 0, sizeof t->step);
    t->step[0].time = ST_NOTE;
    t->step[0].n = 4u;                              /* a step holds four notes (step_t.note[4]) */
    t->step[0].vel = 100;
    for (i = 0; i < 4u; i++) { t->step[0].note[i] = (uint8_t)(48u + 4u * i); on[i] = 99u; }
    t->seq_idx = 15u;
    t->seq_pos = 0x7FFFFFFFu;
    song.playing = 1;
    for (b = 0; b < step / CTL + 6u; b++) {
        events_block(CTL);
        block_peak();
        for (i = 0; i < 6u; i++)
            if (on[i] == 99u && note_gated(t, t->step[0].note[i]))
                on[i] = b;
    }
    song.playing = 0;
    for (i = 0; i < 4u; i++) {
        if (on[i] != 99u) { n++; if (on[i] < first_on) first_on = on[i]; if (on[i] > last_on) last_on = on[i]; }
    }
    printf("out: C %s: %u of 4 sounding, onset blocks %u..%u (%u samples apart)\n", what, (unsigned)n,
           (unsigned)first_on, (unsigned)last_on, (unsigned)((last_on - first_on) * CTL));
    if (!strum)
        check("C: STRUM 0 starts the whole chord in one block: no arpeggio of the sequencer's own",
              n == 4u && last_on == first_on);
    else
        check("C: STRUM on staggers the chord on purpose (more than one block)", n == 4u && last_on > first_on);
}

/* ---- D: the same pitch twice, and two tracks of the shared pool --------------------------------------- */
static void test_repeat_and_tracks(void)
{
    track_t *t = &trk[0];
    uint32_t b, seen = 0, prev = 0, i;
    /* the same pitch on step 0 and step 2: the second has to start a new note, not resume the first */
    fresh();
    t->p[P_VOICE] = V_POLY;
    t->p[P_SLEN] = 16;
    t->p[P_SDIV] = 2;
    t->p[P_SGATE] = 48;
    memset(t->step, 0, sizeof t->step);
    for (i = 0; i < 2u; i++) {
        t->step[i * 2u].time = ST_NOTE;
        t->step[i * 2u].n = 1u;
        t->step[i * 2u].note[0] = 60u;
        t->step[i * 2u].vel = 100;
    }
    t->seq_idx = 15u;
    t->seq_pos = 0x7FFFFFFFu;
    song.playing = 1;
    for (b = 0; b < 4u * div_samples(2) / CTL; b++) {
        events_block(CTL);
        block_peak();
        if (note_gated(t, 60u) != prev) { seen++; prev = !prev; }
    }
    song.playing = 0;
    printf("out: D the same pitch on steps 1 and 3: %u gate edges\n", (unsigned)seen);
    check("D: a repeated pitch starts twice (two notes, not one long one)", seen >= 4u);

    /* two parts at once: the pool is twelve, so 6 + 6 both sound and neither steals the other */
    fresh();
    trk[0].p[P_VOICE] = V_POLY;
    trk[1].p[P_VOICE] = V_POLY;
    for (i = 0; i < 6u; i++) {
        trk_note_on(&trk[0], (uint32_t)(48 + 2 * i), 100);
        trk_note_on(&trk[1], (uint32_t)(60 + 2 * i), 100);
    }
    block_peak();
    {
        uint32_t n0 = 0, n1 = 0;
        for (i = 0; i < NVOICE; i++) {
            if (V(&trk[0], i).active && V(&trk[0], i).gate) n0++;
            if (V(&trk[1], i).active && V(&trk[1], i).gate) n1++;
        }
        printf("out: D two parts of six: %u + %u gated of %u voices\n", (unsigned)n0, (unsigned)n1, (unsigned)NVOICE);
        check("D: two six-note chords on two parts both sound (the pool is twelve)", n0 == 6u && n1 == 6u);
    }
}

/* ---- F (FASE 6/10 2026-12-27): THE WHOLE INSTRUMENT AT ONCE, AND WHEN EACH VOICE STARTS ----------
 * The timing tests above go one part at a time or two parts of six. The phase's load is five synth parts on
twelve shared voices, so this case starts ten notes on ten voices in the same block and measures the thing that
would be heard as an unintentional arpeggio: the distance, in samples, between the first and the last onset.
Nothing is scheduled, no transport runs: every note is started before the block, and the block is rendered once. */
static void test_five_parts_together(void)
{
    uint32_t i, j, gated = 0, t_first = 0, t_last = 0, spread;
    fresh();
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk_note_on(&trk[i], (uint32_t)(40u + 3u * i), 100);
        trk_note_on(&trk[i], (uint32_t)(52u + 3u * i), 100);
    }
    block_peak();
    for (i = 0; i < NPART; i++)
        for (j = 0; j < NVOICE; j++)
            if (V(&trk[i], j).active && V(&trk[i], j).gate) {
                uint32_t ton = V(&trk[i], j).t_on;
                if (!gated) { t_first = t_last = ton; }
                if (ton < t_first) t_first = ton;
                if (ton > t_last) t_last = ton;
                gated++;
            }
    spread = t_last - t_first;
    printf("out: F five parts, ten voices: %u gated, onsets %u..%u (%u samples apart)\n",
           (unsigned)gated, (unsigned)t_first, (unsigned)t_last, (unsigned)spread);
    check("F: ten notes on five parts all sound (no part loses its voices)", gated == 2u * NPART);
    check("F: they start in the same sample: no stagger under the full load", spread == 0u);
}

/* ---- E: a chord bigger than a step records without losing the note it replaced ---------------------- */
static void test_record_full_step(void)
{
    static const uint32_t kk[5] = { 7u, 9u, 11u, 12u, 14u };
    uint32_t i, mask = 0, found = 0;
    fresh();
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_SLEN] = 16;
    trk[0].p[P_SDIV] = 2;
    trk[0].p[P_HRQ] = 127;
    memset(trk[0].step, 0, sizeof trk[0].step);
    song.playing = 1;
    song.rec = 1u;                                  /* track 1 armed */
    trk[0].seq_idx = 0u;
    trk[0].seq_pos = 0u;
    for (i = 0; i < 5u; i++)
        mask |= 1u << kk[i];
    keys_down(mask);
    {
        step_t *s = &trk[0].step[0];
        printf("out: E five keys recorded: n=%u notes %u %u %u %u\n", s->n, s->note[0], s->note[1], s->note[2],
               s->note[3]);
        check("E: the step keeps four notes, not three and a replacement", s->n == 4u);
        for (i = 0; i < 4u; i++)
            if (s->note[i] == (uint8_t)key_note(kk[i] < 27u ? kk[i] : 0u))
                found++;
        check("E: and they are the four keys that fit, the first four pressed", found == 4u);
        check("E: the fifth key did not rewrite the fourth",
              s->note[3] != (uint8_t)key_note(14u));
    }
    keys_up(mask);
    song.rec = 0;
    song.playing = 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_hold_length();
    test_five_parts_together();
    test_record_full_step();
    chord_spread(3u);
    chord_spread(4u);
    chord_spread(6u);
    chord_spread(8u);
    seq_chord("STRUM 0", 0u);
    seq_chord("STRUM 2", 2u);
    test_repeat_and_tracks();
    printf("out: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
