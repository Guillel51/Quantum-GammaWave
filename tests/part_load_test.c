/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3, C) WHAT EACH PART COSTS INSIDE THE BLOCK, AND HOW LOPSIDED THE FIVE ARE.
 *
 * tests/load_bench says what an engine costs when every part plays it. The question a scheduler asks is different:
 * with five parts playing five different engines at once, which part owns the block? This measures it on the host by
 * running the same material twice -- once with all five parts sounding, once with one part solo and the rest muted --
 * and printing the time of each part, its share, the worst block of the run and the gap between the cheapest and the
 * dearest part. That is the input the core split needs: a scheduler that assumes every track costs the same sends half
 * the work to one core and half to the other and calls it balanced.
 *
 *   tests/part_load_test [blocks]        (default 4000 blocks of 32 samples)
 *
 * HOST x86-64 wall time. It orders the parts and shows the imbalance; it is not the FM-1's time and it does not
 * predict the split between the two cores (that is `tests/tracks_cost` on CI, which forks a process per part).
 */
#include <time.h>
#if defined(_WIN32)
__declspec(dllimport) int __stdcall QueryPerformanceCounter(long long *count);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long *freq);
static double now_us(void)
{
    static long long f;
    long long c;
    if (!f)
        QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c * 1e6 / (double)f;
}
#else
static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}
#endif
#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t out[2u * CTL];
static const char *const NAME[NPART] = { "T1 ANALOG PAD", "T2 FM6 LEAD", "T3 TRIO", "T4 WAVETABLE",
                                         "T5 LOFI" };

static void scene(void)
{
    static const uint32_t ENG[NPART] = { ENGI_ANALOG, ENGI_FM6, ENGI_TRIO, ENGI_WAVETABLE, ENGI_LOFI };
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], ENG[p], p * 2u);
        for (i = 0; i < 16u; i++) {
            trk[p].step[i].time = ST_NOTE;
            trk[p].step[i].n = 1;
            trk[p].step[i].note[0] = (uint8_t)(45u + p * 4u + (i % 4u) * 3u);
        }
        trk[p].p[P_SLEN] = 16;
        trk[p].p[P_VOICE] = V_POLY;
        song.playing |= 1u << p;
        trk[p].p[P_DIST] = 24;
        trk[p].p[P_CHOR] = 20;
        trk[p].p[P_DLY] = 16;
        trk[p].p[P_REV] = 18;
    }
    for (p = 0; p < NPART; p++)                            /* a chord on every part: the pool at its twelve */
        for (i = 0; i < 3u; i++)
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 4u), 100u);
}

static void solo(int p)
{
    uint32_t q;
    for (q = 0; q < NPART; q++)
        trk[q].p[P_MUTE] = (int16_t)(q == (uint32_t)p ? 0 : 1);
}

static void all_on(void)
{
    uint32_t q;
    for (q = 0; q < NPART; q++)
        trk[q].p[P_MUTE] = 0;
}

/* meant and worst of `blocks`, after a warm-up */
static void time_run(uint32_t blocks, double *mean, double *worst)
{
    uint32_t b, i;
    double t0, best_block, tot;
    for (b = 0; b < blocks / 4u; b++)
        mix_block(out, CTL);
    t0 = now_us();
    best_block = 0;
    tot = 0;
    for (b = 0; b < blocks; b++) {
        double a = now_us();
        mix_block(out, CTL);
        i = (uint32_t)(0);
        (void)i;
        {
            double d = now_us() - a;
            tot += d;
            if (d > best_block)
                best_block = d;
        }
    }
    *mean = tot / (double)blocks;
    *worst = best_block;
    (void)t0;
}

int main(int argc, char **argv)
{
    uint32_t blocks = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 4000u;
    double mean[NPART], worst[NPART], tot_mean, tot_worst, sum = 0, lo = 1e18, hi = 0;
    uint32_t p;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("parts: %u blocks of %u samples, wall time per block on this host", blocks, CTL);
    putchar(10);

    all_on();
    time_run(blocks, &tot_mean, &tot_worst);
    for (p = 0; p < NPART; p++) {
        solo((int)p);
        time_run(blocks, &mean[p], &worst[p]);
        sum += mean[p];
    }
    all_on();
    printf("  %-16s %8.1f us  share %5.1f %%  worst block %8.1f us", "ALL FIVE", tot_mean,
           100.0, tot_worst);
    putchar(10);
    for (p = 0; p < NPART; p++) {
        printf("  %-16s %8.1f us  share %5.1f %%  worst block %8.1f us", NAME[p], mean[p],
               100.0 * mean[p] / (tot_mean > 0 ? tot_mean : 1.0), worst[p]);
        putchar(10);
        if (mean[p] < lo)
            lo = mean[p];
        if (mean[p] > hi)
            hi = mean[p];
    }
    printf("parts: solo sum %.1f us vs all five %.1f us (%.0f %% of it)", sum, tot_mean,
           100.0 * sum / (tot_mean > 0 ? tot_mean : 1.0));
    putchar(10);
    printf("parts: dearest part is %.2fx the cheapest; a scheduler that splits by track count, not by this, "
           "hands the two cores unequal work", hi / (lo > 0 ? lo : 1.0));
    putchar(10);
    return 0;
}
