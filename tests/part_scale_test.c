/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 5, tarea 1/3) HOW ONE ENGINE'S COST SCALES WITH THE PARTS PLAYING IT.
 *
 * The load bench (tests/load_bench.c) answers "which engine is the most expensive with twelve voices in one part".
 * The phase asks a different question: what happens when one, two, three, four and five parts play at once, and does
 * the cost grow with the parts or faster than the parts -- a shared pool walked once per part, a filter bank, an FX
 * send resolved five times -- which would be a defect and not a price. This test renders the same scene with 1..5
 * parts of one engine, each part its own three voices and its own LFO, and prints the microseconds per block; the
 * RATIO column is the cost of N parts over the cost of one, and the test fails when that ratio outgrows the parts by
 * more than a quarter, which no engine may do: five parts of one engine cost five times one part plus the mix.
 *
 * Host x86-64 only: the numbers are this machine's, the classes are separate, and nothing here says anything about
 * the AC791N's cost or the FM-1 itself. Build:
 *   clang -O2 -w -DFELUCCA_VERSION='"v...\\"' -Ibuild/gen -Ifirmware/src -Itests \
 *         -o build/ui_local/part_scale_test.exe tests/part_scale_test.c -lm
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

typedef struct { const char *name; uint32_t eng; } eng_name_t;

static int32_t out[2u * CTL];

static void scene(uint32_t eng, uint32_t parts, uint32_t voices)
{
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        if (p >= parts)
            break;
        host_preset(&trk[p], eng, p);
        trk[p].p[P_VOICE] = V_POLY;
        song.playing |= 1u << p;
        for (i = 0; i < voices; i++)
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 4u), 100u);
    }
}

static double us_block(uint32_t eng, uint32_t parts, uint32_t voices, uint32_t blocks, uint32_t reps)
{
    uint32_t b, r;
    double best = 1e9;
    for (r = 0; r < reps; r++) {
        scene(eng, parts, voices);
        for (b = 0; b < blocks / 4u; b++)
            mix_block(out, CTL);                      /* the caches, the filter, the first envelopes */
        clock_t t0 = clock();
        for (b = 0; b < blocks; b++)
            mix_block(out, CTL);
        {
            double us = (double)(clock() - t0) * 1e6 / (double)CLOCKS_PER_SEC / (double)blocks;
            if (us < best)
                best = us;
        }
    }
    return best;
}

int main(int argc, char **argv)
{
    static const eng_name_t E[] = {
        {"ANALOG", ENGI_ANALOG}, {"ADDITIVE", ENGI_ADDITIVE}, {"FM6", ENGI_FM6},     {"WAVETABLE", ENGI_WAVETABLE},
        {"LOFI", ENGI_LOFI},     {"TRIO", ENGI_TRIO},         {"GRAIN", ENGI_GRAIN}, {"PHYS", ENGI_PHYS},
    };
    uint32_t blocks = 20000, reps = 3, k, parts;
    double one;
    if (argc > 1)
        blocks = (uint32_t)atoi(argv[1]);
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("part scale: %u blocks a scene, %u takes, three voices a part, host x86-64", blocks, reps);
    putchar(10);
    printf("%-10s %4s %9s %7s", "ENGINE", "PTS", "us/block", "RATIO");
    putchar(10);
    for (k = 0; k < sizeof E / sizeof E[0]; k++) {
        one = 0;
        for (parts = 1; parts <= NPART; parts++) {
            double us = us_block(E[k].eng, parts, 3, blocks, reps);
            if (parts == 1u)
                one = us;
            printf("%-10s %4u %9.1f %7.2f", E[k].name, (unsigned)parts, us, one > 0 && us > 0 ? us / one : 0.0);
            putchar(10);
        }
        /* five parts of one engine may not cost more than 5.25 times one part */
        {
            double five = us_block(E[k].eng, NPART, 3, blocks, reps);
            double r = one > 0 ? five / one : 0.0;
            if (r > 5.25) {
                printf("%-10s the five parts cost %.2f x one part: more than the parts themselves", E[k].name, r);
                putchar(10);
                return 1;
            }
        }
    }
    return 0;
}
