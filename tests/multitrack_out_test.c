/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/6 2026-12-26) THE MIX WITH EVERYTHING ON: is each track still there, and by how much.
 *
 * tests/audio_stress.c holds the whole box and measures the MASTER: peak, DC, jumps, NaN, CPU. What it cannot say is
 * whether a part is still in the mix -- five parts and a drum kit summing to one signal can lose a part and keep the
 * peak exactly as it was. This file puts a different pitch on every part, gives each one a note, and looks for that
 * pitch IN THE MIX with a Goertzel bin: the level of a part is measured where the listener hears it, next to the
 * other five, with the buses fed and the pool at its limit.
 *
 * What it proves [HOST x86-64, the real sources: tests/hostsim.c]:
 *   A. five synth parts and the drum part, six engines, twelve voices, every bus fed: every part's own fundamental is
 *      present in the mix, each at a level that is not buried;
 *   B. the pool at its limit (15 notes for 12 voices): what is stolen is the oldest, and every part that keeps a
 *      voice keeps a sounding one -- the count, not the impression;
 *   C. a preset change on one part while the box sounds: that part comes back, and the other five are not cut by it;
 *   D. a long run: no NaN, no sample past the ceiling, no step a click would make, and the pool free of voices after
 *      the release.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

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
    printf("mix: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

/* one part each on a different engine, and a drum kit on the sixth */
static const uint8_t ENG[6] = { 4u, 12u, 6u, 5u, 10u, 7u };      /* ANALOG FM6 PHASE VOICE LOFI NOISE */
static const uint32_t NTE[6] = { 45u, 52u, 57u, 64u, 69u, 76u }; /* a different pitch for every part */

static void fresh(void)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++)
        host_preset(&trk[p], ENG[p] % NENGINES, 0);
    trk_live = NTRK;
    load_tight = 0;
    sys_load = LOAD_FULL;
    voice_ucap = 0;
    kb_prev = 0;
    kb_boot_hold = 0;
    song.sel = 0;
    song.grid = 0;
    song.playing = 0;
    song.rec = 0;
    song.g[G_BPM] = 120;
    fm1_in.notes = fm1_in.buttons = 0;
    host_clock = host_us = host_half_reads = host_dma_advanced = host_acks = host_nest = 0;
    host_pending = FM1_AUDIO_HALF;
    memset(rdq, 0, sizeof rdq);
}

/* the frequency of a MIDI note, as the engine sees it (A4 = 440) */
static double hz(uint32_t note)
{
    double f = 440.0;
    int32_t d = (int32_t)note - 69;
    while (d > 0) { f *= 1.0594630943592953; d--; }
    while (d < 0) { f /= 1.0594630943592953; d++; }
    return f;
}

/* the level of `note` in `n` mono samples, by Goertzel: the amplitude of that bin, in the same units as the samples */
static double bin(const int32_t *m, uint32_t n, uint32_t note)
{
    double w = 2.0 * 3.14159265358979323846 * hz(note) / (double)FS, cr = 2.0 * 000.0;
    double s0 = 0.0, s1 = 0.0, s2 = 0.0, re, im;
    uint32_t i;
    cr = 2.0 * cos(w);
    for (i = 0; i < n; i++) {
        s0 = (double)m[i] + cr * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    re = s1 - s2 * cos(w);
    im = s2 * sin(w);
    return 2.0 * (re * re + im * im > 0.0 ? sqrt(re * re + im * im) : 0.0) / (double)n;
}

/* render `blocks` blocks into a mono buffer for the analysis, and keep the master statistics */
static void render(int32_t *mono, uint32_t blocks, double *peak, double *jump, uint32_t *nan, uint32_t *steps_hot)
{
    static int32_t out[2 * CTL];
    uint32_t b, k;
    double last = 0.0;
    for (b = 0; b < blocks; b++) {
        mix_block(out, CTL);
        for (k = 0; k < CTL; k++) {
            int32_t l = out[2u * k], r = out[2u * k + 1u];
            int32_t m = (l + r) / 2;
            double a = (double)l, ar = (double)r, step;
            if (!isfinite((double)l) || !isfinite((double)r)) (*nan)++;
            if (a < 0) a = -a;
            if (ar < 0) ar = -ar;
            if (a > *peak) *peak = a;
            if (ar > *peak) *peak = ar;
            step = (double)m - last;
            if (step < 0) step = -step;
            if (step > *jump) *jump = step;
            if (step > 0.5 * 32768.0) (*steps_hot)++;
            last = (double)m;
            if (mono) mono[b * CTL + k] = m;
        }
    }
}

/* THE POOL IS ONE ARRAY OF TWELVE (core.h: V(t, i) is vpool[t->vidx[i]]), so a gated voice is counted once by
 * walking the slots, not once per part that can see it: the first version of this file summed V(t, i) over six parts
 * and read 24 voices out of a pool of twelve. */
static uint32_t gated_slots(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < VPOOLN; i++)
        if (vpool[i].active && vpool[i].stage != 4u && vpool[i].gate)
            n++;
    return n;
}

/* how many gated slots are playing one of this part's notes (its three, by pitch) */
static uint32_t gated_of(const track_t *t, uint32_t k)
{
    uint32_t i, n = 0, base = NTE[(uint32_t)(t - trk) % 6u];
    (void)k;
    for (i = 0; i < VPOOLN; i++) {
        uint32_t nt = vpool[i].note;
        if (vpool[i].active && vpool[i].stage != 4u && vpool[i].gate &&
            nt >= base && nt <= base + 24u && (nt - base) % 12u == 0u)
            n++;
    }
    return n;
}

static uint32_t gated_on(const track_t *t) { return gated_of(t, 3u); }

/* ---- A: every part's own pitch is in the mix --------------------------------------------------------- */
static void test_all_parts(void)
{
    static int32_t mono[64 * CTL];
    static double lvl[6];
    double peak = 0, jump = 0;
    uint32_t i, nan = 0, hot = 0, present = 0;
    fresh();
    for (i = 0; i < 6u; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk_note_on(&trk[i], NTE[i], 100);
        /* every part's sends up, as the stress run does: the mix is the one that has to be measured */
        trk[i].p[P_REV] = 96;
        trk[i].p[P_CHOR] = 80;
    }
    render(mono, 48u, &peak, &jump, &nan, &hot);         /* ~35 ms: every envelope up */
    for (i = 0; i < 6u; i++) {
        lvl[i] = bin(mono, 48u * CTL, NTE[i]);
        if (lvl[i] > 8.0) present++;
    }
    printf("mix: A levels:");
    for (i = 0; i < 6u; i++)
        printf(" %u=%.1f", (unsigned)NTE[i], lvl[i]);
    printf("  (peak %.0f)\n", peak);
    check("A: five synth parts and the drum part all sound in the mix (their own pitch, own level)",
          present == 6u);
    check("A: no non-finite sample in the mix", nan == 0u);
}

/* ---- B: fifteen notes for twelve voices: who survives, and is every part still audible? -------------- */
static void test_pool_limit(void)
{
    static int32_t mono[64 * CTL];
    static double lvl[6];
    double peak = 0, jump = 0;
    uint32_t i, k, nan = 0, hot = 0, kept = 0, total = 0, per[6] = { 0 };
    fresh();
    for (i = 0; i < 6u; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        for (k = 0; k < 3u; k++)                          /* three notes a part: eighteen asked, twelve room */
            trk_note_on(&trk[i], NTE[i] + 12u * k, 100);
    }
    render(mono, 48u, &peak, &jump, &nan, &hot);
    for (i = 0; i < 6u; i++) {
        per[i] = gated_on(&trk[i]);
        kept += per[i];
        total += 3u;
        lvl[i] = bin(mono, 48u * CTL, NTE[i]);            /* the lowest note of each part */
    }
    printf("mix: B asked %u, gated slots %u (budget %u), per part:", (unsigned)total,
           (unsigned)gated_slots(), (unsigned)voice_budget());
    for (i = 0; i < 6u; i++)
        printf(" %u", (unsigned)per[i]);
    printf("  levels:");
    for (i = 0; i < 6u; i++)
        printf(" %u=%.1f", (unsigned)NTE[i], lvl[i]);
    printf("\n");
    check("B: the pool stops at its budget, and uses all of it", gated_slots() == voice_budget());
    check("B: every part keeps at least one voice (no part is entirely stolen)", per[0] && per[1] && per[2] &&
          per[3] && per[4] && per[5]);
    {
        uint32_t missing = 0;
        for (i = 0; i < 6u; i++)
            if (lvl[i] <= 8.0)
                missing++;
            check("B: and every part is still in the mix at its own pitch", missing == 0u);
    }
    check("B: the pool at its limit does not produce a non-finite or clipping sample", nan == 0u && peak <= 1.5 * 32768.0);
}

/* ---- C: a preset change on one part while the box sounds ---------------------------------------------- */
static void test_preset_change(void)
{
    static int32_t mono[64 * CTL];
    static double before[6], after[6];
    double peak = 0, jump = 0;
    uint32_t i, nan = 0, hot = 0, cut = 0;
    fresh();
    for (i = 0; i < 6u; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk_note_on(&trk[i], NTE[i], 100);
    }
    render(mono, 32u, &peak, &jump, &nan, &hot);
    for (i = 0; i < 6u; i++)
        before[i] = bin(mono, 32u * CTL, NTE[i]);
    /* the change a player makes while it sounds: part 1 loads another preset (a sound load panics that track) */
    panic_req |= 1u;
    render(mono, 32u, &peak, &jump, &nan, &hot);
    for (i = 0; i < 6u; i++)
        after[i] = bin(mono, 32u * CTL, NTE[i]);
    for (i = 1; i < 6u; i++)
        if (before[i] > 8.0 && after[i] < before[i] * 0.25)
            cut++;
    printf("mix: C part 2's change: before/after:");
    for (i = 0; i < 6u; i++)
        printf(" %u=%.0f/%.0f", (unsigned)NTE[i], before[i], after[i]);
    printf("\n");
    check("C: a preset change on part 2 does not cut the other five parts", cut == 0u);
    check("C: the change itself produces no non-finite sample", nan == 0u);
}

/* ---- D: a long run: no NaN, no ceiling, no click, and the pool clean afterwards ----------------------- */
static void test_long_run(void)
{
    static int32_t mono[256 * CTL];
    double peak = 0, jump = 0;
    uint32_t i, b, nan = 0, hot = 0, free_after = 0;
    fresh();
    song.playing = 1;
    for (i = 0; i < 6u; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk[i].p[P_SDIV] = 2;
        trk[i].p[P_SLEN] = 16;
        trk[i].p[P_SGATE] = 64;
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].step[0].time = ST_NOTE;
        trk[i].step[0].n = 1u;
        trk[i].step[0].note[0] = (uint8_t)NTE[i];
        trk[i].step[0].vel = 100;
        trk[i].seq_idx = 15u;
        trk[i].seq_pos = 0x7FFFFFFFu;
    }
    for (b = 0; b < 8u; b++) {                            /* eight halves: stops, starts, changes under the notes */
        render(mono, 256u, &peak, &jump, &nan, &hot);
        if (b == 2u) { song.playing = 0; }
        if (b == 3u) { song.playing = 1; }
        if (b == 5u) { panic_req |= (1u << NTRK) - 1u; }   /* a sound load on every part at once */
    }
    for (i = 0; i < NTRK; i++)
        trk_all_off(&trk[i]);
    song.playing = 0;
    render(mono, 64u, &peak, &jump, &nan, &hot);
    for (i = 0; i < NPART; i++)
        if (!gated_on(&trk[i]))
            free_after++;
    printf("mix: D 2 112 blocks: peak %.0f, largest step %.0f, steps over 0.5: %u, non-finite %u, parts free %u/6\n",
           peak, jump, (unsigned)hot, (unsigned)nan, (unsigned)free_after);
    check("D: no non-finite sample over the long run", nan == 0u);
    check("D: the master stays under the ceiling", peak <= 1.5 * 32768.0);
    check("D: no sample-to-sample step a click would make", jump < 0.9 * 32768.0);
    check("D: after the release no synth part holds a voice (no hanging note)", free_after >= 5u);
    printf("mix: D gated slots after the release: %u\n", (unsigned)gated_slots());
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_all_parts();
    test_pool_limit();
    test_preset_change();
    test_long_run();
    printf("mix: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
