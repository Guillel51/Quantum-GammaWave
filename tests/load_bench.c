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
#include <stdlib.h>
#include <math.h>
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

/* (FASE 3 2026-12-05) A STABLE BANK: ONE CORE, N PASSES, AND THE INTERVAL IT ACTUALLY RESOLVES.
 *
 * tests/load_bench measured three passes and printed the best one. That is not a measurement a phase can be judged
 * by: on this host the same binary gave ANALOG 11.9 us and 69.8 us per block in two runs, with nothing in the tree
 * changed, and a single number with no spread cannot say whether a 4 % difference is the change or the machine. So
 * the bank now does three things the number needs to mean something:
 *
 *  1. PIN THE PROCESS TO ONE CORE (SetProcessAffinityMask / sched_setaffinity). A run that migrates between cores
 *     carries another core's cache and frequency state with it; pinned, the same code sees the same core twice.
 *  2. N PASSES PER SCENE (default 7) and report the MEDIAN of the per-pass numbers, not their minimum. A minimum
 *     keeps the luckiest pass and hides how far the others fell; the median is what a re-run reproduces.
 *  3. PUBLISH THE INTERVAL: the 95 % half-width of that median, and -- the floor nothing can beat -- the clock's
 *     own granularity measured in this process and divided by the blocks, printed as `res`. A difference smaller
 *     than `res` is not a difference, and a change whose intervals overlap is not measured by this bank.
 *
 * It also refuses to report a silent scene. A number taken on an engine that produces no samples is arithmetic, not
 * a measurement (nine engines once gave the same hash of 176 556 bytes of zeros), so each row carries the peak
 * sample it produced and a scene whose peak is 0 is printed as SILENT and fails the run. */
#if defined(_WIN32)
__declspec(dllimport) int __stdcall SetProcessAffinityMask(void *proc, unsigned long long mask);
#else
#include <sched.h>
#endif

static int pinned_core = -1;

static void pin_one_core(void)
{
#if defined(_WIN32)
    int k;
    for (k = 0; k < 64; k++)
        if (SetProcessAffinityMask(GetCurrentProcess(), 1ull << k)) {
            pinned_core = k;                            /* the lowest core the scheduler accepted */
            return;
        }
#else
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    if (sched_setaffinity(0, sizeof set, &set) == 0)
        pinned_core = 0;
#endif
}

/* how small a step this process's CPU clock can see, in us: measured, not assumed (the Windows tick is not the
 * 15.6 ms of the API documentation in every build, and the C library's resolution is not the same either) */
static double clock_step_us(void)
{
    /* Sample the clock for a second of wall time and keep the SMALLEST positive change: the first version spun
     * a few microseconds per sample, never crossed a tick, and printed a floor of 0.00 us -- a claim that the
     * clock had infinite resolution. On this host GetProcessTimes moves in 15.6 ms steps, which is exactly why a
     * 4 000-block pass reads in multiples of 3.91 us (7.81, 11.72, 23.44) and why two runs of the same binary
     * could disagree by 6x: the pass length was being rounded to ticks. */
    double prev = now_us(), least = 1e18;
    time_t t0 = time(NULL);
    while (time(NULL) - t0 < 1) {                       /* wall time, not CPU time: this is the probe */
        double c = now_us();
        if (c > prev) {
            double d = c - prev;
            if (d < least)
                least = d;
            prev = c;
        }
    }
    return least < 1e18 ? least : 0.0;
}

typedef struct {
    double med, half, min, res;                         /* us/block: median, 95 % half-width, best pass, floor */
    uint32_t voices, passes;
    int32_t peak;
} meas_t;

static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static meas_t measure(uint32_t blocks, uint32_t passes, double step)
{
    double t[32], sum = 0.0, var = 0.0;
    uint32_t b, r, i;
    meas_t m;
    if (passes > 32u)
        passes = 32u;
    for (b = 0; b < blocks / 4u; b++)                   /* warm the caches and let the voices settle */
        mix_block(out, CTL);
    m.peak = 0;
    for (r = 0; r < passes; r++) {
        double t0 = now_us(), d;
        for (b = 0; b < blocks; b++) {
            mix_block(out, CTL);
            for (i = 0; i < 2u * CTL; i++) {
                int32_t a = out[i] < 0 ? -out[i] : out[i];
                if (a > m.peak)
                    m.peak = a;
            }
        }
        d = (now_us() - t0) / (double)blocks;
        t[r] = d;
    }
    qsort(t, passes, sizeof t[0], cmp_d);
    m.passes = passes;
    m.min = t[0];
    m.med = (passes & 1u) ? t[passes / 2u] : 0.5 * (t[passes / 2u - 1u] + t[passes / 2u]);
    for (r = 0; r < passes; r++)
        sum += t[r];
    sum /= (double)passes;
    for (r = 0; r < passes; r++)
        var += (t[r] - sum) * (t[r] - sum);
    var = passes > 1u ? var / (double)(passes - 1u) : 0.0;
    m.half = 1.96 * sqrt(var) / sqrt((double)passes);   /* the interval a re-run of this bank reproduces */
    m.res = step / (double)blocks;                      /* the floor: the clock cannot see less than this */
    if (m.half < m.res)
        m.half = m.res;                                 /* an all-equal sample set is not a zero interval */
    m.voices = busy_now();
    return m;
}

static uint32_t silent_rows;

static void row(const char *name, meas_t m)
{
    if (!m.peak) {
        silent_rows++;
        printf("  %-12s %8s   %2u voices   SILENT: this scene produces no samples, so it is not a measurement",
               name, "--", m.voices);
        putchar(10);
        return;
    }
    printf("  %-12s %8.2f us/block  [%5.2f, %5.2f]  min %5.2f  res %5.2f  n=%u  %2u voices  peak %d",
           name, m.med, m.med - m.half, m.med + m.half, m.min, m.res, m.passes, m.voices, m.peak);
    putchar(10);
}


int main(int argc, char **argv)
{
    uint32_t blocks = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 20000u;
    uint32_t passes = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 7u;
    uint32_t e;
    double worst = 0, step;
    const char *worst_name = "";
    meas_t m[2u * NENG_N];

    setvbuf(stdout, NULL, _IONBF, 0);
    pin_one_core();
    step = clock_step_us();
    printf("load: %u blocks of %u samples per scene, %u passes each, process CPU time per block on this host",
           blocks, CTL, passes > 32u ? 32u : passes);
    putchar(10);
    printf("load: pinned to core %d%s, clock step %.2f us, so no row resolves better than %.3f us/block",
           pinned_core, pinned_core < 0 ? " (affinity refused; the interval below carries the noise)" : "",
           step, step / (double)blocks);
    putchar(10);
    printf("load: median of the passes, 95 %% interval of that median, the best pass, and res = what the clock "
           "cannot see");
    putchar(10);

    for (e = 0; e < NENG_N; e++) {                        /* mono: one held key per part */
        scene(ENG[e], 1, 1u);
        m[NENG_N + e] = measure(blocks, passes, step);
    }
    for (e = 0; e < NENG_N; e++) {                        /* poly: the pool at its twelve */
        scene(ENG[e], 1, 4u);
        m[e] = measure(blocks, passes, step);
        if (m[e].peak && m[e].med > worst) {
            worst = m[e].med;
            worst_name = ENG_NAME[e];
        }
        printf("  %-12s poly %7.2f [%5.2f, %5.2f]   mono %7.2f [%5.2f, %5.2f]   %2u voices\n",
               ENG_NAME[e], m[e].med, m[e].med - m[e].half, m[e].med + m[e].half,
               m[NENG_N + e].med, m[NENG_N + e].med - m[NENG_N + e].half,
               m[NENG_N + e].med + m[NENG_N + e].half, m[e].voices);
        if (!m[e].peak)
            silent_rows++;
    }
    printf("load: the block budget on the device is 725 us for %u samples; this host's worst sounding scene is "
           "%s at %.2f us", CTL, worst_name, worst);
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
            row(N9[e], measure(blocks, passes, step));
        }
    }

    scene(ENG[2], 1, 4u);                                 /* the widest factory presets on one engine */
    for (e = 0; e < NPART; e++)
        host_preset(&trk[e], ENG[2], 4u + e);
    row("FM6 widest", measure(blocks, passes, step));

    printf("load: one part, four voices, each bus alone (the rest off)");
    putchar(10);
    fx_scene(0, 0, 0, 0);
    row("none", measure(blocks, passes, step));
    fx_scene(90, 0, 0, 0);
    row("DIST", measure(blocks, passes, step));
    fx_scene(0, 80, 0, 0);
    row("CHORUS", measure(blocks, passes, step));
    fx_scene(0, 0, 70, 0);
    row("DELAY", measure(blocks, passes, step));
    fx_scene(0, 0, 0, 60);
    row("REVERB", measure(blocks, passes, step));

    if (silent_rows) {                                    /* a silent scene is a bug in the scene or in the
                                                         * harness, never a number to publish */
        printf("load: %u scene(s) produced no samples; the numbers above are not a measurement of this host\n",
               silent_rows);
        return 2;
    }
    return 0;
}
