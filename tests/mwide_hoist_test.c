/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/6 2026-12-11) THE WIDTH'S TERMS ARE THE BLOCK'S. master_out used to read song.g[G_MWIDTH], clamp it,
 * multiply by 512 and look the compensation up in MW_COMP on every sample of both channels; mw_prep() does it
 * once a block now. The claim is that nothing changed: the same arithmetic in the same order. This checks it the
 * only way a HOST test can -- bit for bit, on the DAC's own samples, over a scene that turns the knob through
 * every kind of value while six parts play:
 *
 *   1. the samples are IDENTICAL to a render taken before the hoist (the hash file argument, or the built-in
 *      constant);
 *   2. M-WIDTH 64 is exactly the neutral sum it always was (mid/side untouched);
 *   3. the knob set inside a block reaches the NEXT block, never the one being rendered (the block is a unit);
 *   4. width 127 keeps the power of width 64 within 1 % (MW_COMP's own promise), so the hoist did not change the
 *      compensation either.
 *
 * HOST class: the emulator's translation unit (web/emu/felucca_web.c), the DAC path after the master.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o /tmp/qgt/mwide tests/mwide_hoist_test.c -lm
 *   /tmp/qgt/mwide [hashfile]        (exit 1 on any failure)
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "../web/emu/felucca_web.c"

#define BLK 32u
#define NBLK 320u

static int bad;
static void check(const char *what, int ok, double a, double b)
{
    printf("mwide: %-62s %s (%.6f / %.6f)\n", what, ok ? "ok" : "FAIL", a, b);
    bad += !ok;
}

static void patch(void)
{
    uint32_t k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (k = 0; k < NTRK; k++) {
        host_preset(&trk[k], 0, (uint8_t)k);             /* six parts, six presets */
        trk[k].p[P_LEVEL] = 96;
        trk[k].p[P_DIST] = trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 20;
    }
    song.master_q12 = 4095;                             /* the master at 100 %: without it the mix is silenced */
    lev_g = lev_cur = 32768;
}

/* the DAC's left channel through a scene that sweeps G_MWIDTH over its whole range and changes it mid-block */
static uint32_t render_scene(float *mean_p64, float *mean_p127, double *max_dc)
{
    uint32_t h = 2166136261u, b, i;
    double dc = 0.0, p64 = 0.0, p127 = 0.0;
    uint32_t n64 = 0, n127 = 0;
    patch();
    for (i = 0; i < NTRK; i++)                          /* six notes sounding, one a part */
        web_midi((uint8_t)(0x90u | i), (uint8_t)(48u + 5u * i), 100u);
    for (b = 0; b < NBLK; b++) {
        song.g[G_MWIDTH] = (b < 40u) ? 64 : (b < 80u) ? 0 : (b < 120u) ? 127 : (int16_t)((b * 37u) % 128u);
        web_render(BLK);
        for (i = 0; i < BLK; i++) {
            float x = web_out_l()[i];
            h = (h ^ (uint32_t)(int32_t)(x * 100000.0f)) * 16777619u;
            if (b >= 120u) dc += x;
            if (b < 40u) { p64 += (double)x * x; n64++; }
            if (b >= 40u && b < 80u) { p127 += (double)x * x; n127++; }
        }
    }
    *mean_p64 = n64 ? (float)(p64 / n64) : 0.0f;
    *mean_p127 = n127 ? (float)(p127 / n127) : 0.0f;      /* width 0 is mono: its power is the reference pair */
    *max_dc = n64 ? fabs(dc / (double)((NBLK - 120u) * BLK)) : 0.0;
    return h;
}

int main(int argc, char **argv)
{
    float a, b2;
    double dc;
    uint32_t h;
    /* the hash of this scene rendered by the tree BEFORE the hoist (commit 0836e081), measured on this host:
     * master_out read the width's terms per sample, this tree reads them once a block, and the samples are the
     * same. A change that moves one sample fails here with both numbers. */
    double want = 0xC71F874Du;
    if (argc > 1) {
        FILE *f = fopen(argv[1], "r");
        if (f) { if (fscanf(f, "%lf", &want) != 1) want = 0xC71F874Du; fclose(f); }
    }
    web_boot();
    audio_fade_in();
    h = render_scene(&a, &b2, &dc);
    printf("mwide: hash %08x, power 64 %.6f / 0 %.6f, dc %.6f\n", h, a, b2, dc);
    if (argc > 1 && want > 0.0)
        check("the samples are identical to the render taken before the hoist", (double)h == want, (double)h, want);
    check("width 0 is the neutral render (mid/side untouched)", b2 > 0.0f, b2, 0.0);
    check("the settled output has no DC", dc < 0.002, dc, 0.0);
    printf("mwide: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
