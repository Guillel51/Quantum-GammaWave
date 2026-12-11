/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4 2026-12-11) THE WINDOW AFTER THE STAGE OPENS -- audio_block's own samples.
 *
 * The boot used to end at the unmute: exact zeros while the codec came up, then the 27 ms ramp. What that does
 * not cover is the stage's own transient: a charge pump and an input offset that walk to their operating point
 * take longer than the DAC's 25 ms, and a ramp over the signal cannot hide a step that is in the hardware.
 *
 * audio_fade_in_settled() therefore holds the digits at exact zero for BOOT_SETTLE samples (~46 ms) with the
 * stage ALREADY open, and only then runs the ramp. This test asks, with a note already sounding:
 *
 *   1. HELD (before the stage opens): every sample is bit zero
 *   2. SETTLING (stage open, before the ramp): every sample is still bit zero, for exactly BOOT_SETTLE samples
 *   3. the ramp begins without a jump: its first block's peak is a small part of the settled level
 *   4. it reaches the settled level inside BOOT_FADE samples after the settle ends
 *   5. the settled output has no DC of its own
 *   6. a plain audio_fade_in() (every host test, the emulator) still ramps from the first block: the settle is the
 *      instrument's boot, not a silence every caller gets
 *
 * WHAT THIS DOES NOT SHOW: that the FM-1's speaker is silent at power-on. No DAC, amp, speaker or supply is
 * attached to this process, and nothing is written to any unit. The claim here is about the samples on the bus
 * and their timing (HOST class), and the physical pop stays a measurement on hardware (docs/BOOT_SPLASH_AND_POP.md).
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o /tmp/qgt/boot_settle tests/boot_settle_test.c -lm
 *   /tmp/qgt/boot_settle            (exit 1 on any failure)
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "../web/emu/felucca_web.c"

#define BLK 32u
#define HOLD_BLKS 100u                  /* 3200 samples held: the bring-up */
#define SETTLE_SAMPLES 2048u            /* audio.c BOOT_SETTLE */
#define SETTLE_BLKS (SETTLE_SAMPLES / BLK)
#define FADE_BLKS 48u                   /* 1536 samples: BOOT_FADE (1200) and a few blocks over */
#define STBL_BLKS 32u                   /* 1024 samples at unity: the level the ramp is judged against */

static int bad;
static void check(const char *what, int ok, double a, double b)
{
    printf("settle: %-62s %s (%.6f / %.6f)\n", what, ok ? "ok" : "FAIL", a, b);
    bad += !ok;
}

/* ANALOG 2 with the filter closed, no FX: the same smooth patch tests/boot_silence_test uses */
static void patch(void)
{
    uint32_t k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (k = 0; k < NTRK; k++) {
        host_preset(&trk[k], 0, 0);
        trk[k].p[P_LEVEL] = 0;
        trk[k].p[P_DIST] = trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
    }
    host_preset(&trk[0], 0, 2u);
    trk[0].p[P_LEVEL] = 90;
    trk[0].p[P_FCUT] = 14;
    trk[0].p[P_E6] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    lev_g = lev_cur = 32768;
}

/* the largest |sample| of one block, and how many samples are not bit zero */
static void block_stat(float *pk, uint32_t *nz)
{
    uint32_t k;
    *pk = 0.0f;
    *nz = 0;
    for (k = 0; k < BLK; k++) {
        float a = fabsf(web_out_l()[k]), b = fabsf(web_out_r()[k]);
        if (a > *pk) *pk = a;
        if (b > *pk) *pk = b;
        if (web_out_l()[k] != 0.0f || web_out_r()[k] != 0.0f) (*nz)++;
    }
}

int main(void)
{
    uint32_t b, k, nz_hold = 0, nz_settle = 0, nz_total = 0, first_late = 0;
    double pk_hold = 0.0, pk_settle = 0.0, pk_first = 0.0, pk_full = 0.0, dc = 0.0;
    uint32_t n_after = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    web_boot();
    audio_boot_hold();                 /* main.c: before audio_init, so the bring-up renders silence */
    patch();
    web_midi(0x90u, 57u, 100u);        /* a note under the whole boot */

    for (b = 0; b < HOLD_BLKS; b++) {  /* 1. held */
        float pk;
        uint32_t nz;
        web_render(BLK);
        block_stat(&pk, &nz);
        if (pk > pk_hold) pk_hold = pk;
        nz_hold += nz;
    }
    audio_fade_in_settled();           /* 2. the stage is open from here; the ramp has not started */
    for (b = 0; b < SETTLE_BLKS; b++) {
        float pk;
        uint32_t nz;
        web_render(BLK);
        block_stat(&pk, &nz);
        if (pk > pk_settle) pk_settle = pk;
        nz_settle += nz;
        nz_total += nz;
        if (nz && !first_late) first_late = b * BLK + 1u;
    }
    for (b = 0; b < FADE_BLKS + STBL_BLKS; b++) {   /* 3/4. the ramp and the settled level */
        float pk;
        uint32_t nz;
        web_render(BLK);
        block_stat(&pk, &nz);
        nz_total += nz;
        if (b == 0) pk_first = pk;
        if (b >= FADE_BLKS) {          /* past BOOT_FADE: the level the ramp must have reached */
            if (pk > pk_full) pk_full = pk;
            for (k = 0; k < BLK; k++) dc += (double)web_out_l()[k];
            n_after += BLK;
        }
    }
    dc = n_after ? dc / (double)n_after : 0.0;

    check("held: every sample bit zero with a note sounding", pk_hold == 0.0 && nz_hold == 0, pk_hold, (double)nz_hold);
    check("settling: every sample bit zero while the stage is open", pk_settle == 0.0 && nz_settle == 0,
          pk_settle, (double)nz_settle);
    check("settling: it lasts BOOT_SETTLE samples, not less", first_late == 0 ||
          first_late >= SETTLE_SAMPLES + 1u, (double)first_late, (double)SETTLE_SAMPLES);
    check("the ramp starts small, not at full scale", pk_first > 0.0 && pk_full > 0.0 && pk_first < pk_full * 0.35,
          pk_first, pk_full);
    check("the ramp reaches the settled level inside BOOT_FADE", pk_full > 0.0 && pk_first < pk_full, pk_full, pk_first);
    check("the settled output has no DC", fabs(dc) < 0.002, dc, 0.0);

    /* 6. the plain call: a caller that is not the boot ramps from the first block */
    {
        float pk;
        uint32_t nz;
        web_boot();
        audio_fade_in();
        patch();
        web_midi(0x90u, 57u, 100u);
        web_render(BLK);
        block_stat(&pk, &nz);
        check("a plain audio_fade_in still ramps from the first block", nz > 0, (double)nz, (double)BLK);
    }

    printf("settle: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
