/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/9) THE SILENT BOOT, END TO END THROUGH audio_block -- the DAC's own samples, not a gain formula.
 *
 * The instrument's boot holds the output (main.c: audio_boot_hold right after audio_init) until every stage that
 * runs with interrupts off is done, then fades it in over BOOT_FADE samples (~27 ms). While held, nothing at all
 * may reach the DAC -- not an oscillator's first block, not a note a loaded project starts, not a DC settling
 * -- because the codec is unmuted 25 ms in (hal/fm1_audio.h) and whatever is on the bus at that instant is
 * what the speaker plays. This test asks, with a note already sounding:
 *
 *   1. HELD: every sample is exactly 0 (bit zero, not -80 dB: a DC offset under the mute would step out of it)
 *   2. the fade starts at zero, and rises to unity without ever going back
 *   3. unity is reached in BOOT_FADE samples, not later and not abruptly
 *   4. the fade is smooth: its gain has no step between samples (a step would be a click of its own)
 *   5. the fade adds no step to the material: no jump in the fade exceeds the steady material's
 *   6. no DC offset in the settled output
 *
 * The fade's own gain is measured, not assumed: the same note is rendered a second time in a child process with
 * the fade already over (the boot's ramp runs from sample 0 instead of from the end of the hold), so the
 * sample-by-sample ratio of the two renders IS the fade's gain, at the same note age, on the same material.
 *
 * WHAT THIS DOES NOT SHOW: the FM-1's analog power-on pop. A codec or amplifier thump is a step in hardware this
 * file cannot see (no DAC, no amp, no speaker, no power supply). The boot being silent HERE, and the software
 * ramp being ordered correctly (tests/boot_order_test.py), does not mean the unit is silent in a room. That
 * remains a physical measurement on a real FM-1 (docs/FASE4_AUDIO_2026-11-30.md, "qué queda abierto").
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o /tmp/qgt/boot_silence tests/boot_silence_test.c -lm
 *   /tmp/qgt/boot_silence            (exit 1 on any failure)
 *
 * HOST class: the emulator's translation unit (web/emu/felucca_web.c), DAC path after the master and OUT_SHIFT.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>
#include "../web/emu/felucca_web.c"

#define BLK 32u
#define HOLD_BLKS 100u                  /* 3200 samples held: 72 ms, well past the codec's 25 ms unmute */
#define FADE_BLKS 48u                   /* 1536 samples: BOOT_FADE (1200) and a few blocks over */
#define STBL_BLKS 24u                   /* 768 samples at unity: the reference the fade is judged against */
#define NB (HOLD_BLKS + FADE_BLKS + STBL_BLKS)
#define NS (NB * BLK)
#define BOOT_FADE 1200u

static int bad;
static void check(const char *what, int ok, double a, double b)
{
    printf("boot: %-64s %s (%.6f / %.6f)\n", what, ok ? "ok" : "FAIL", a, b);
    bad += !ok;
}

/* ANALOG 2 with the filter closed, no FX: smooth, and the same patch tests/pops_test measures clicks on */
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

static void blocks_into(float *l, float *r, uint32_t nblk)
{
    uint32_t b, k;
    for (b = 0; b < nblk; b++) {
        web_render(BLK);
        for (k = 0; k < BLK; k++) {
            l[b * BLK + k] = web_out_l()[k];
            r[b * BLK + k] = web_out_r()[k];
        }
    }
}

/* the same note, the fade over before the note's material begins: the reference the ratio is taken against */
static void reference(float *l, float *r)
{
    web_boot();
    audio_fade_in();
    patch();
    web_midi(0x90u, 57u, 100u);
    blocks_into(l, r, NB);
}

int main(int argc, char **argv)
{
    static float la[NS], ra[NS], lb[NS], rb[NS];
    uint32_t i, nz = NS, last_short = 0;
    double hold_peak = 0.0, first_sample, fade_step = 0.0, steady_step = 0.0, dc = 0.0;
    double gmax_step = 0.0, g_at_first = 1.0, gmin = 2.0, gmax = -1.0, g_at_unity = 0.0;
    int st = 0;
    pid_t pid;
    char tmp[] = "/tmp/qgt_bootXXXXXX";
    int tfd;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1) {                              /* the reference render, in a fresh process */
        FILE *f = fopen(argv[1], "wb");
        if (!f) return 2;
        reference(lb, rb);
        if (fwrite(lb, sizeof lb, 1, f) != 1 || fwrite(rb, sizeof rb, 1, f) != 1) return 3;
        fclose(f);
        return 0;
    }

    web_boot();
    audio_boot_hold();                 /* main.c: the boot holds the output before the codec is brought up */
    patch();
    web_midi(0x90u, 57u, 100u);        /* a note while the output is still held */

    for (i = 0; i < HOLD_BLKS; i++) {  /* 1. held: exact zeros, with the note already running underneath */
        uint32_t k;
        web_render(BLK);
        for (k = 0; k < BLK; k++) {
            la[i * BLK + k] = web_out_l()[k];
            ra[i * BLK + k] = web_out_r()[k];
            if (fabs((double)la[i * BLK + k]) > hold_peak) hold_peak = fabs((double)la[i * BLK + k]);
            if (la[i * BLK + k] != 0.0f || ra[i * BLK + k] != 0.0f) {
                if (nz == NS) nz = i * BLK + k;
            }
        }
    }
    audio_fade_in();                   /* main.c: once the interrupts-off stages are done */
    printf("boot: held, arming\n");
    blocks_into(la + HOLD_BLKS * BLK, ra + HOLD_BLKS * BLK, FADE_BLKS + STBL_BLKS);

    check("held: every sample exactly 0 (a note is sounding)", hold_peak == 0.0 && nz == NS, hold_peak, (double)nz);
    first_sample = (double)la[HOLD_BLKS * BLK];
    check("the fade's first sample is 0", first_sample == 0.0, first_sample, 0.0);

    /* the reference, in its own process: web_boot() twice in one process carries state (tests/pops_test) */
    tfd = mkstemp(tmp);
    if (tfd < 0) { perror("mkstemp"); return 2; }
    close(tfd);
    pid = fork();
    if (pid == 0) {
        execl("/proc/self/exe", "boot_silence", tmp, (char *)0);
        _exit(4);
    }
    waitpid(pid, &st, 0);
    {
        FILE *f = fopen(tmp, "rb");
        if (!f || !WIFEXITED(st) || WEXITSTATUS(st) != 0 ||
            fread(lb, sizeof lb, 1, f) != 1 || fread(rb, sizeof rb, 1, f) != 1) {
            printf("boot: reference render failed\n");
            return 2;
        }
        fclose(f);
        unlink(tmp);
    }

    /* the fade's gain, sample by sample: A / B on the same material at the same note age */
    for (i = HOLD_BLKS * BLK; i < NS; i++) {
        double b = (double)lb[i];
        if (fabs(b) < 2e-3)                             /* too small to divide: no information in this sample */
            continue;
        double g = (double)la[i] / b, bg = (double)lb[i - 1];
        if (fabs(bg) >= 2e-3) {
            double gprev = (double)la[i - 1] / bg;
            if (fabs(g - gprev) > gmax_step && fabs((double)lb[i] - bg) < 0.5 * fabs(b))
                gmax_step = fabs(g - gprev);            /* where the material itself moves slowly: the gain's step */
        }
        if (g_at_first == 1.0) g_at_first = fabs(g);
        if (fabs(g) < gmin) gmin = fabs(g);
        if (fabs(g) > gmax) gmax = fabs(g);
        if (fabs(g) < 0.98) last_short = i - HOLD_BLKS * BLK;
        else g_at_unity = (double)(i - HOLD_BLKS * BLK);
    }
    check("gain starts at 0 and never overshoots unity", gmin <= 0.02 && gmax <= 1.02 && gmax >= 0.98, gmin, gmax);
    check("gain has no step between samples (no click of its own)", gmax_step <= 0.02, gmax_step, 0.02);
    check("unity reached in BOOT_FADE samples", last_short + 1u <= BOOT_FADE + 32u && last_short + 1u >= BOOT_FADE - 64u,
          (double)(last_short + 1u), (double)BOOT_FADE);
    printf("boot: gain %.4f .. %.4f, unity at sample %u (BOOT_FADE %u), biggest gain step %.5f\n", gmin, gmax,
           (uint32_t)g_at_unity, BOOT_FADE, gmax_step);

    /* 5. no step of its own in the delivered samples, against the steady material */
    for (i = HOLD_BLKS * BLK + 1u; i < (HOLD_BLKS + FADE_BLKS) * BLK; i++) {
        double d = fabs((double)la[i] - (double)la[i - 1u]);
        if (d > fade_step) fade_step = d;
    }
    for (i = (HOLD_BLKS + FADE_BLKS) * BLK + 1u; i < NS; i++) {
        double d = fabs((double)la[i] - (double)la[i - 1u]);
        if (d > steady_step) steady_step = d;
    }
    check("no step in the fade above the steady material's", fade_step <= steady_step * 1.10 + 1e-6, fade_step,
          steady_step);

    /* 6. no DC offset once settled */
    {
        uint32_t from = (HOLD_BLKS + FADE_BLKS) * BLK;
        double s = 0.0;
        for (i = from; i < NS; i++) s += la[i];
        dc = s / (double)(NS - from);
        check("settled output has no DC offset", fabs(dc) < 0.005, dc, 0.005);
    }

    printf("boot: steady step %.5f, dc %.6f\n", steady_step, dc);
    if (bad)
        printf("boot: FAILED (%d checks)\n", bad);
    else
        printf("boot: silent while held, ramped in, no step of its own -- the ANALOG power-on pop is NOT claimed\n");
    return bad ? 1 : 0;
}
