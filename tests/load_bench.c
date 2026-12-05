/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, item 2 y 7) WHAT A BLOCK COSTS, BY ENGINE, BY VOICE COUNT AND BY EFFECT.
 *
 * tests/eng_bench measures one engine on one part with the rest silent; tests/fx_bench measures one fixed scene.
 * This one measures the load the unit actually carries: every part sounding, the sequencer running, the effects fed,
 * one engine at a time -- and then the same scene with one held key per part (mono) so the price of polyphony is a
 * difference and not a guess -- and finally one part with each bus alone, so each effect has its own number.
 *
 *   tests/load_bench [blocks]      (default 20000 blocks of 32 samples per scene)
 *
 * The number printed is PROCESS CPU TIME per block on this host (see below: wall time was not stable enough to
 * judge anything): it orders the engines and shows what a change costs. It is NOT the FM-1's time; the device's
 * budget is 725 us for 32 samples (AGENTS.md §8) and the ratio the bench prints is this host's, which is why it
 * reads far below 1.0.
 */
#include <time.h>
/* (FASE 4 2026-12-05) PROCESS CPU TIME, NOT WALL TIME. The phase asked for this bench to be stable before any
 * engine was judged by it, and it was not: the same binary, unchanged, measured ANALOG at 32.2 us and at 96.4 us
 * per block in two runs of this machine, and WAVETABLE at 45.5 and 89.7. That is the host preempting the run, not
 * the engine. Every clock below is the CPU the process actually used, so a descheduled block costs what it costs
 * and nothing else; the least noisy of three runs stays on top of it. It is still this host's time and never the
 * AC791N's (AGENTS.md §4). */
#if defined(_WIN32)
__declspec(dllimport) int __stdcall GetProcessTimes(void *proc, void *created, void *exited, void *kernel, void *user);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
static double now_us(void)
{
    /* kernel + user, in 100 ns units: the time this process has been running */
    unsigned long long a, b, c, d;
    GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d);
    return (double)(c + d) / 10.0;
}
#else
static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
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

static void scene(uint32_t engine, int fx, uint32_t keys)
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
    for (p = 0; p < NPART; p++)                           /* four keys down on each part: the pool at its twelve;
                                                         * one: what a single held note per part costs */
        for (i = 0; i < keys; i++)
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
}

/* one part sounding with only the buses asked for on: what each effect costs by itself */
static void fx_scene(int dist, int chor, int dly, int rev)
{
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], ENGI_ANALOG, (p * 3u) % 16u);
        trk[p].p[P_VOICE] = V_POLY;
    }
    trk[0].p[P_DIST] = (int16_t)dist;
    trk[0].p[P_CHOR] = (int16_t)chor;
    trk[0].p[P_DLY] = (int16_t)dly;
    trk[0].p[P_REV] = (int16_t)rev;
    for (i = 0; i < 4u; i++)
        trk_note_on(&trk[0], (uint8_t)(48u + i * 3u), 100u);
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

static void row(const char *name, double us, uint32_t voices)
{
    printf("  %-12s %8.1f us/block   %2u voices", name, us, voices);
    putchar(10);
}

int main(int argc, char **argv)
{
    uint32_t blocks = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 20000u;
    uint32_t e, v;
    double t[2u * NENG_N], worst = 0;
    int w = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("load: %u blocks of %u samples per scene, wall time per block on this host", blocks, CTL);
    putchar(10);

    for (e = 0; e < NENG_N; e++) {                        /* mono: one held key per part */
        scene(ENG[e], 1, 1u);
        t[NENG_N + e] = block_us(blocks);
    }
    for (e = 0; e < NENG_N; e++) {                        /* poly: the pool at its twelve */
        scene(ENG[e], 1, 4u);
        t[e] = block_us(blocks);
        v = busy_now();
        if (t[e] > worst) {
            worst = t[e];
            w = (int)e;
        }
        printf("  %-12s poly %7.1f   mono %7.1f us/block   %2u voices", ENG_NAME[e], t[e], t[NENG_N + e], v);
        putchar(10);
    }
    printf("load: the block budget on the device is 725 us for %u samples; this host's worst scene is %s at %.1f us",
           CTL, ENG_NAME[w], worst);
    putchar(10);

    /* (FASE 4 2026-12-05) THE NINE ENGINES THE PHASE ASKS FOR, by the index the stores, the editor protocol
     * and the projects use (engines.c: ANALOG 0, FM6 12, PHASE 2, WHEEL 7, VOICE 5, LOFI 3, DRUM 10, NOISE 11,
     * ADDITIVE 15). Every part carries that engine with its own preset and four held keys, the buses off: the
     * difference between two rows is the engine. block_us() keeps the least noisy of three runs. */
    printf("load: the phase's nine engines, every part on that engine, four keys each, buses off");
    putchar(10);
    {
        static const uint32_t E9[] = {0, 12, 2, 7, 5, 3, 10, 11, 15};
        static const char *const N9[] = {"ANALOG", "FM6", "PHASE", "WHEEL", "VOICE",
                                         "LOFI", "DRUM-X", "NOISE", "ADDTV"};
        for (e = 0; e < 9u; e++) {
            scene(E9[e], 0, 4u);
            row(N9[e], block_us(blocks), busy_now());
        }
    }

    scene(ENG[2], 1, 4u);                                 /* the widest factory presets on one engine */
    for (e = 0; e < NPART; e++)
        host_preset(&trk[e], ENG[2], 4u + e);
    row("FM6 widest", block_us(blocks), busy_now());

    printf("load: one part, four voices, each bus alone (the rest off)");
    putchar(10);
    fx_scene(0, 0, 0, 0);
    row("none", block_us(blocks), 4u);
    fx_scene(90, 0, 0, 0);
    row("DIST", block_us(blocks), 4u);
    fx_scene(0, 80, 0, 0);
    row("CHORUS", block_us(blocks), 4u);
    fx_scene(0, 0, 70, 0);
    row("DELAY", block_us(blocks), 4u);
    fx_scene(0, 0, 0, 60);
    row("REVERB", block_us(blocks), 4u);
    return 0;
}
