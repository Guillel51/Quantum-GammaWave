/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * (FASE 2 2026-12-05) THE WORST BLOCK, NOT THE AVERAGE ONE.
 *
 * The report that started this phase is "it crashes and it underruns when I use several instruments", and an
 * average is the one number that cannot answer it: a block that takes ten times the mean drains the DMA even
 * when the mean is comfortable. `tests/load_bench.c` prints one figure per scene (the mean); `audio_stress`
 * prints p50/p99/max but reads CLOCK_PROCESS_CPUTIME_ID, which on this Windows host has ~15 ms of granularity
 * (p50 read 0.1 us, which is impossible) -- so its maximum was noise, and it was not used as evidence for
 * anything.
 *
 * This test times EVERY block of every scenario with the monotonic clock (QueryPerformanceCounter on the
 * host), keeps the distribution, and asserts the two things a musician would notice:
 *
 *   * no block in the scenario costs more than the device's 725 us budget -- in HOST time, which is a
 *     different class and is stated as such: this says the code has no pathological block, NOT that the
 *     AC791N meets the deadline. That one is tests/target_budget.py, from the target build;
 *   * no block is a spike against its own scenario: the maximum stays under 4x the p99. A preset load, an
 *     engine switch, a reverb model change or a voice steal that hides a full line clear inside the audio
 *     block shows up here as a max well over that ratio, which is exactly the shape of an underrun.
 *
 * Scenarios (AGENTS.md FASE 2 acceptance): five parts on five different engines with every bus fed; the same
 * under a preset change every 64 blocks; the same with MIDI traffic; twelve voices on one part (the pool's
 * limit and repeated stealing); and the sequencer's own dense material with drums.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../web/emu/felucca_web.c"

#define BUDGET_US 725.0                 /* 32 samples at 44.1 kHz, AGENTS.md §8 */
#define BLOCKS 1200u                    /* ~1.2 s of audio per scenario (each iteration advances 1 ms) */
#define NMAX 1000000u

static double t_us[NMAX];
static uint32_t nt;
static int fails;

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

/* the ten selectable engines (engines.c: 0 ANALOG, 2 PHASE, 3 LOFI, 5 FORMANT/VOICE, 7 WHEEL, 10 DRUM, 11 NOISE,
 * 12 FM6, 14 WAVETABLE, 15 ADDITIVE) */
static const uint8_t ENG[10] = {0, 2, 3, 5, 7, 10, 11, 12, 14, 15};
static const uint8_t SCALE[16] = {48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67, 69, 71, 72, 74};

/* play the load: five parts, five engines, five held notes each (the pool's twelve decide who sounds),
 * every bus sent to from every part */
static void load(void)
{
    uint32_t p, k;
    for (p = 0; p < 5u; p++) {
        web_test_engine(ENG[p]);                        /* the selected part takes this engine */
        web_midi(0xC0u | (p + 1u), ENG[p], 0u);
        for (k = 0; k < 5u; k++)
            web_midi(0x90u | (p + 1u), (uint32_t)SCALE[(k * 3u + p) % 16u], 96u + k * 6u);
        web_midi(0xB0u | (p + 1u), 91u, 110u);          /* REVERB */
        web_midi(0xB0u | (p + 1u), 93u, 90u);           /* CHORUS */
        web_midi(0xB0u | (p + 1u), 94u, 80u);           /* DELAY */
        web_midi(0xB0u | (p + 1u), 74u, 100u);          /* CUTOFF: the filter at work */
    }
}

static void run(const char *name, uint32_t mode)
{
    uint32_t b, seed = 0x9E3779B9u, i;
    double sum = 0.0;
    nt = 0;
    web_seed(11);
    web_boot();
    web_keys(0);
    web_render(4096);                                   /* boot, engines at rest */
    if (mode == 6u) {                                   /* the ten selectable engines must all be accepted */
        uint32_t okeng = 0;
        for (i = 0; i < 10u; i++)
            okeng += web_test_engine(ENG[i]) ? 1u : 0u;
        if (okeng != 10u) {
            printf("    FAIL %s: only %u of the 10 engines were accepted\n", name, okeng);
            fails++;
        }
    }
    load();
    if (mode == 4u)                                     /* twelve voices on one part: the pool's own limit and
                                                         * the stealing path, repeatedly */
        for (i = 0; i < 24u; i++)
            web_midi(0x90u | 1u, (uint32_t)SCALE[i % 16u] + 12u * (i / 16u), 100u);
    if (mode == 5u)
        web_test_heavy();                               /* the sequencer's material, drums included */
    /* THE AUDIO ISR, TIMED ONE HALF AT A TIME. `web_render(32)` only synthesises when its ring needs samples and
     * also runs a UI frame every 15 ms, so timing it measures the screen as often as the sound (that is what the
     * first version of this test did: p50 read 0.1 us and the maximum was a frame). This loop is the same clock
     * work web_ms() does -- one millisecond, an I2S half when it is due -- with the screen left out: every sample
     * below is the IRQ's, divided by the four 32-sample blocks a half holds. A half is 2.9 ms on the device; its
     * share of the budget is 4 x 725 us. */
    for (b = 0; b < BLOCKS && nt < NMAX; b++) {
        uint32_t ms;
        for (ms = 0; ms < 1u; ms++) {
            web_samples_due += FS;
            while (web_samples_due >= 1000u * HALF_FRAMES) {
                double t0, t1;
                web_samples_due -= 1000u * HALF_FRAMES;
                t0 = now_s();
                fm1_alnk0_irq();
                t1 = now_s();
                t_us[nt++] = (t1 - t0) * 1e6 / (HALF_FRAMES / 32.0);
                if (nt >= NMAX)
                    break;
            }
        }
        if (mode == 2u && (b % 64u) == 63u) {           /* a preset under the notes */
            web_test_engine(ENG[(b / 64u) % 5u]);
            web_midi(0xC0u | 1u, ENG[(b / 64u) % 5u], 0u);
        }
        if (mode == 6u && (b % 48u) == 47u) {           /* FASE 10: all ten engines rotate under 12 voices and FX */
            uint32_t e = ENG[(b / 48u) % 10u];
            web_test_engine(e);
            web_midi(0xC0u | 1u, e, 0u);
        }
        if (mode == 6u && (b % 16u) == 15u) {           /* a moving cutoff and new notes on every part */
            seed = seed * 1664525u + 1013904223u;
            web_midi(0xB0u | (1u + (seed >> 8) % 5u), 74u, (seed >> 16) % 128u);
            web_midi(0x90u | (1u + (seed >> 24) % 5u), 36u + (seed >> 12) % 60u, 90u);
        }
        if (mode == 6u && (b % 16u) == 7u) {
            seed = seed * 1664525u + 1013904223u;
            web_midi(0x80u | (1u + (seed >> 8) % 5u), 36u + (seed >> 16) % 60u, 0u);
        }
        if (mode == 3u && (b % 8u) == 7u) {             /* MIDI in, and notes that steal */
            seed = seed * 1664525u + 1013904223u;
            web_midi(0x90u | (1u + (seed >> 8) % 5u), 36u + (seed >> 16) % 60u, 80u + (seed >> 24) % 47u);
        }
        if (mode == 3u && (b % 8u) == 3u)
            web_midi(0x80u | (1u + (seed >> 8) % 5u), 36u + (seed >> 16) % 60u, 0u);
    }
    for (i = 0; i < nt; i++)
        sum += t_us[i];
    qsort(t_us, nt, sizeof t_us[0], cmp_d);
    {
        double p50 = t_us[nt / 2u], p99 = t_us[(nt * 99u) / 100u], mx = t_us[nt - 1u], avg = sum / nt;
        uint32_t over = 0;
        for (i = 0; i < nt; i++)
            if (t_us[i] > BUDGET_US)
                over++;
        printf("  %-46s avg %6.1f  p50 %6.1f  p99 %6.1f  max %7.1f us  (%u over %0.f)\n",
               name, avg, p50, p99, mx, over, BUDGET_US);
        if (mx > BUDGET_US) {
            printf("    FAIL %s: a block of %.1f us is past the %.0f us budget (host time)\n", name, mx, BUDGET_US);
            fails++;
        }
        if (p99 > 0.0 && mx > 4.0 * p99) {
            printf("    FAIL %s: max is %.1fx the p99 -- a spike, the shape of an underrun\n", name, mx / p99);
            fails++;
        }
    }
}

int main(void)
{
    printf("load: worst block of the FASE 2 scenarios, HOST x86-64 (not the AC791N; budget shown for scale)\n");
    run("five parts, five engines, every bus fed", 1u);
    run("the same, a preset change every 64 blocks", 2u);
    run("the same, MIDI in while it plays", 3u);
    run("twelve voices on one part (repeated stealing)", 4u);
    run("the sequencer's dense material, drums", 5u);
    run("FASE 10: five parts, ten engines, 12 voices, FX, MIDI", 6u);
    printf("\n");
    if (fails) {
        printf("load max: %d FAILED\n", fails);
        return 1;
    }
    printf("load max: every scenario's worst block is inside the budget and is not a spike\n");
    return 0;
}
