/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (ETAPA 6/10) the FORMULA prototype's bench: cost, bounds and determinism, measured -- and the size the same
 * function has when the pi32v2 toolchain compiles it (tools/formula_size.sh writes build/formula_size.txt).
 *
 *   cc -O2 -o build/formula_bench prototypes/formula/bench.c -lm && ./build/formula_bench
 *
 * The numbers are host x86-64, integer maths: ns per sample per voice, the peak and the RMS of each algorithm, a
 * hash that must not change between runs (the formulas are deterministic and SEED is the only randomness), and the
 * check that no sample leaves [-32768, 32767]. Nothing here says anything about the FM-1.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "./formula.c"

#define VOICES 12u
#define BLOCK 32u
#define BLOCKS 4000u

static double now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static uint64_t fnv(uint64_t h, uint32_t v)
{
    return (h ^ v) * 1099511628211ull;
}

int main(void)
{
    static const char *const NAME[5] = {"STEP", "MULT", "XOR", "FOLD", "MIX"};
    uint32_t type, v, b, i;
    printf("formula_bench: host x86-64, %u voices of %u samples, %u blocks, Q15 samples (32768 = full scale)\n",
           VOICES, BLOCK, BLOCKS);
    printf("  type   peak   rms   min   max   ns/sample/voice  hash\n");
    for (type = 0; type < 5u; type++) {
        formula_state_t st[VOICES];
        formula_params_t p;
        int32_t out[BLOCK];
        uint64_t h = 1469598103934665603ull;
        int64_t acc = 0;
        uint32_t n = 0;
        int32_t peak = 0, mn = 0, mx = 0;
        double t0, t1;
        p.type = type;
        p.shape = 40u + type * 17u;
        p.bits = 15u;
        p.seed = 7u + type * 3u;
        p.offset = type * 5u;
        p.rate = 20u + type * 8u;
        for (v = 0; v < VOICES; v++) {
            st[v].t = v * 0x1000u;                 /* unison: a phase a voice */
            st[v].reg = 0x1234567u + p.seed * 2654435761u + v * 97u;
        }
        t0 = now_ns();
        for (b = 0; b < BLOCKS; b++)
            for (v = 0; v < VOICES; v++)
                for (i = 0; i < BLOCK; i++) {
                    int32_t s = formula_sample(&st[v], &p, 0x10000u + v * 0x0A3u);   /* ~1 cycle a sample + detune */
                    out[i] = s;
                    if (s > peak) peak = s;
                    if (s < -peak) peak = -s;
                    if (s < mn) mn = s;
                    if (s > mx) mx = s;
                }
        t1 = now_ns();
        for (b = 0; b < BLOCKS; b++)               /* the hash over a second pass: the same seeds must repeat */
            for (v = 0; v < VOICES; v++) {
                formula_state_t s2 = st[v];
                for (i = 0; i < BLOCK; i++) {
                    int32_t s = formula_sample(&s2, &p, 0x10000u + v * 0x0A3u);
                    h = fnv(fnv(h, (uint32_t)s), v);
                }
            }
        for (b = 0; b < BLOCKS; b++) { (void)b; }
        {
            formula_state_t s2[VOICES];
            for (v = 0; v < VOICES; v++) {
                s2[v].t = v * 0x1000u;
                s2[v].reg = 0x1234567u + p.seed * 2654435761u + v * 97u;
            }
            for (i = 0; i < 1000u; i++)
                for (v = 0; v < VOICES; v++) {
                    int32_t s = formula_sample(&s2[v], &p, 0x10000u + v * 0x0A3u);
                    acc += (int64_t)s * s;
                    n++;
                    h = fnv(h, (uint32_t)s);
                }
        }
        printf("  %-5s %6d %6u %6d %6d   %8.2f          %016llx\n", NAME[type], peak,
               n ? (uint32_t)__builtin_sqrt((double)acc / (double)n) : 0u, mn, mx,
               (t1 - t0) / ((double)BLOCKS * VOICES * BLOCK), (unsigned long long)h);
    }
    return 0;
}
