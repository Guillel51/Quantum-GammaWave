/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, item 2) WHAT A BLOCK COSTS WHEN THE WHOLE BOX IS PLAYING, ONE ENGINE AT A TIME.
 *
 * tests/eng_bench measures one engine on one part with the rest silent; tests/fx_bench measures one fixed scene.
 * The report is about the other case: every part sounding, the pool at its twelve voices, the sequencer running and
 * the effects fed -- and the question "which engine, or which effect, is the one that does not fit the block".
 *
 *   tests/load_bench [blocks]      (default 1200 blocks of 32 samples)
 *
 * For each of the engines a player can pick: all five parts on it, four keys down on each (twenty asked, the pool
 * grants its twelve), the transport running, every track's DIST/chorus/delay/reverb set to a bus that is doing
 * something, then N blocks through the real mix_block. Then the same for the widest factory presets, and the same
 * scenes with the effects switched off, so the cost of the FX chain is a difference and not a guess.
 *
 * The number printed is PROCESS CPU TIME per block, measured with clock() on this host: it orders the engines and
 * shows what a change costs, and it is NOT the FM-1's time. The 725 us line is the device's budget for 32 samples
 * (AGENTS.md §8); the ratio printed beside it is this host's, which is why it reads far below 1.0 -- what matters
 * here is the order and the gaps between scenes.
 */
#include <time.h>
#if defined(_WIN32)
/* the high-resolution timer without windows.h: its CP_NONE macro collides with core.h's enum */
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

static const uint32_t ENG[] = { ENGI_ANALOG, ENGI_ADDITIVE, ENGI_FM6, ENGI_GRAIN, ENGI_LOFI,
                                ENGI_PHYS, ENGI_SAMPLE, ENGI_SLICE, ENGI_TRIO, ENGI_WAVETABLE };
static const char *const ENG_NAME[] = { "ANALOG", "ADDITIVE", "FM6", "GRAIN", "LOFI",
                                        "PHYS", "SAMPLE", "SLICE", "TRIO", "WAVETABLE" };
#define NENG_N (sizeof ENG / sizeof ENG[0])

static int32_t out[2u * CTL];

static void scene(uint32_t engine, int fx)
{
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], engine, (p * 3u) % 16u);
        for (i = 0; i < 16u; i++) {                       /* a lane on every part: the sequencer is playing */
            trk[p].step[i].time = ST_NOTE;
            trk[p].step[i].n = 1;
            trk[p].step[i].note[0] = (uint8_t)(40u + p * 5u + (i % 4u) * 2u);
        }
        trk[p].p[P_SLEN] = 16;
        trk[p].p[P_VOICE] = V_POLY;                       /* the pool, not the mode, decides the voices */
        song.playing |= 1u << p;
        if (fx) {
            trk[p].p[P_DIST] = 90;
            trk[p].p[P_CHOR] = 80;
            trk[p].p[P_DLY] = 70;
            trk[p].p[P_REV] = 60;
        }
    }
    for (p = 0; p < NPART; p++)                           /* four keys down on each part: the pool at its twelve */
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
}

static double block_us(uint32_t blocks)
{
    uint32_t b, r;
    double best = 1e18;
    for (b = 0; b < blocks / 4u; b++)                     /* warm the caches and let the voices settle */
        mix_block(out, CTL);
    for (r = 0; r < 3u; r++) {                            /* the least noisy of three: a shared machine */
        double t0 = now_us(), d;
        for (b = 0; b < blocks; b++)
            mix_block(out, CTL);
        d = (now_us() - t0) / (double)blocks;
        if (d < best)
            best = d;
    }
    return best;
}

int main(int argc, char **argv)
{
    uint32_t blocks = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 20000u;
    uint32_t e, busy = 0;
    double t[2u * NENG_N], worst = 0;
    int w = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("load: %u blocks of %u samples per scene, host CPU time (clock()), five parts, twelve voices\n", blocks, CTL);

    for (e = 0; e < NENG_N; e++) {
        scene(ENG[e], 1);
        t[e] = block_us(blocks);
        scene(ENG[e], 0);
        t[NENG_N + e] = block_us(blocks);
        if (t[e] > worst) {
            worst = t[e];
            w = (int)e;
        }
        busy = busy_now();
        printf("  %-10s fx on %8.1f us/block   fx off %8.1f us/block   voices %u\n",
               ENG_NAME[e], t[e], t[NENG_N + e], busy);
    }
    printf("load: the block budget on the device is 725 us for %u samples; this host's worst scene is %s at %.1f us "
           "(%.2f of that budget, host ratio)\n", CTL, ENG_NAME[w], worst, worst / 725.0);

    /* the widest factory presets on one engine, one part each: the chords and layers are what cost */
    scene(ENG[2], 1);
    for (e = 0; e < NPART; e++)
        host_preset(&trk[e], ENG[2], 4u + e);
    printf("load: FM6 with the widest presets      %8.1f us/block\n", block_us(blocks));
    return 0;
}
