/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4 2026-12-05) DOES A CHANGE TO THE WAVETABLE SOUND THE SAME? A HASH OF THE RENDER, NOT A CLAIM.
 *
 * tests/hostsim.c depends on the preset tables the target build generates (`build/gen/preset_pack.h`), and on a
 * checkout without them every engine renders silence -- which is worthless as an equivalence test: nine engines
 * gave the same hash of 176 556 bytes of zeros. This harness does what tests/load_max_test.c does instead: it
 * sets a track's parameters itself, calls trk_note_on() and renders blocks with mix_block(), so the engine runs
 * whatever the preset tables say.
 *
 * It walks MORPH, WARP (with each of the four PHASE shapes), UNI (a second detuned copy), SUB, and the filter,
 * which is every path that reaches wt_pts(): the plain read, the warped read, the X2 crossfade and the second
 * copy. Every sample of every block goes into one FNV-1a hash, so a single LSB that moves changes the number.
 *
 *   tests/wt_equiv_test            prints the hash
 *   (build it twice, once per source tree, and compare the two lines: same hash, same sound)
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#if defined(_WIN32)
/* process CPU time, as tests/load_bench.c: wall time on this host swings 2-3x between runs of the same binary */
__declspec(dllimport) int __stdcall GetProcessTimes(void *proc, void *created, void *exited, void *kernel, void *user);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
static double now_us(void)
{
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

static uint32_t fnv(uint32_t h, uint32_t v)
{
    return (h ^ v) * 16777619u;
}
/* the loudest sample seen: a hash of silence is still a hash, and an equivalence test on silence proves nothing */
static int32_t peak;

/* one scene: parameters in, every sample of `blocks` blocks out */
static uint32_t scene(uint32_t morph, uint32_t warp, uint32_t pshape, uint32_t uni, uint32_t sub, uint32_t cut)
{
    int32_t o[2 * CTL];
    uint32_t h = 2166136261u, i, b;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    trk[0].eng_req = trk[0].engine = ENGI_WAVETABLE;
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DEC] = 60;
    trk[0].p[P_SUS] = 100;
    trk[0].p[P_REL] = 40;
    trk[0].p[P_E0] = (int16_t)morph;          /* MORPH */
    trk[0].p[P_E1] = 12;                      /* DETUNE: the unison copy is not the same phase */
    trk[0].p[P_E2] = (int16_t)uni;            /* UNI */
    trk[0].p[P_E3] = (int16_t)sub;            /* SUB */
    trk[0].p[P_E4] = (int16_t)cut;            /* CUT */
    trk[0].p[P_E5] = 40;                      /* RES */
    trk[0].p[P_E6] = 0;                       /* DRIVE off: the wave is what is being compared */
    trk[0].p[P_E7] = 96;                      /* TILT */
    trk[0].p[P_LRTRG] = (int16_t)pshape;      /* (FASE 3) the PHASE shape: the X2 path reads twice */
    trk[0].p[P_MORPH] = (int16_t)warp;        /* CHARACTER: WARP bends the read point */
    trk_note_on(&trk[0], 60, 100);
    for (b = 0; b < 24u; b++) {
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            if (a > peak)
                peak = a;
            h = fnv(h, (uint32_t)o[i]);
        }
    }
    return h;
}

/* the same scene, timed: K blocks, the least of five passes, so a descheduled block cannot be read as cost */
static void bench(uint32_t blocks)
{
    int32_t o[2 * CTL];
    double best = 1e18;
    uint32_t k, r;
    for (r = 0; r < 5u; r++) {
        double t0, d;
        (void)scene(63, 40, 0, 0, 0, 40);        /* a fresh voice, then the same work every pass */
        t0 = now_us();
        for (k = 0; k < blocks; k++)
            mix_block(o, CTL);
        d = (now_us() - t0) / (double)blocks;
        if (d < best)
            best = d;
    }
    printf("wt_cost: %u blocks, %.2f us/block (process CPU, least of 5)\n", blocks, best);
}

int main(int argc, char **argv)
{
    uint32_t h = 2166136261u, m, ps, u, s, c;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1 && strcmp(argv[1], "bench") == 0) {
        bench(argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 40000u);
        return 0;
    }
    for (m = 0; m <= 127u; m += 7u)
        for (ps = 0; ps < 4u; ps++)
            h = fnv(h, scene(m, (m * 3u) % 128u, ps, 0, 0, 40));
    for (u = 0; u < 2u; u++)
        for (s = 0; s < 2u; s++)
            for (c = 0; c <= 127u; c += 21u)
                h = fnv(h, scene(63, 40, 0, u, s, c));
    /* the harness has to be able to tell two sounds apart, and has to be rendering sound at all */
    {
        uint32_t a = scene(0, 0, 0, 0, 0, 40), b = scene(127, 0, 0, 0, 0, 40);
        printf("wt_equiv: %08X  peak %d  sensitive %s\n", h, peak, a != b ? "yes" : "NO");
        if (a == b || !peak) {
            printf("wt_equiv: THE HARNESS IS NOT MEASURING A SOUND (silence or a parameter that does nothing)\n");
            return 2;
        }
    }
    return 0;
}
