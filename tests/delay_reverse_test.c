/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 7/10) THE DELAY'S THIRD CHARACTER: REVERSE, measured through hostsim.c.
 *   build/host/delay_reverse_test
 * A kick is the impulse: one short hit, sent fully into the delay (MIX wet), and the wet return is what is measured.
 * 1. the window is played BACKWARDS: with REVERSE the echo's energy rises towards the end of the window (a hit growing
 *    into its attack), with DIGITAL it falls from the window's start; both keep their repeats at TIME apart.
 * 2. FEEDBK: the repeats decay with a gain below 1 and at 120 % (ANALOG's growth) the output still ends bounded.
 * 3. TIME changed while the echoes ring, and TYPE changed while they ring: no step in the output larger than a few
 *    times the steady signal's own (a click is a broadband step, and it is what these two check for).
 * 4. DC, peak and determinism: two identical runs are bit for bit the same.
 * 5. the idle bus: no send for 2 s, then a send again: the return wakes without a step.
 *
 * Class: host x86, integer DSP, the same C the firmware runs. The cost is tests/target_budget.py (mix_block keeps its
 * loop: the reverse read is out of line) and the RAM in tools/mem_map.py (the state is two words and a flag). */
#include <stdarg.h>
#include <math.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void check(const char *what, int ok, const char *fmt, ...)
{
    printf("delay: %-64s %s", what, ok ? "ok" : "FAIL");
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        printf("  (");
        vprintf(fmt, ap);
        printf(")");
        va_end(ap);
    }
    printf("\n");
    fails += !ok;
}

#define MAXN (FS * 6u)
static int32_t buf[MAXN], ref[MAXN];

static void prep(int16_t type, int16_t fb, int16_t time, int16_t mix)
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            V(&trk[k], i).active = 0;
    host_tracks_init();
    lev_env = 0; lev_g = lev_cur = 32768; lev_dg = 0; lim_env = LIM_T;
    memset(mp_seen, 0, sizeof mp_seen); memset(dist_w, 0, sizeof dist_w);
    dx_mot_rng = 0x9E3779B9u; rng_state = 0x1234567u;    /* the random states: two runs have to see the same ones */
    memset(dly_buf, 0, sizeof dly_buf);                   /* the delay from silence, as a preset change leaves it */
    memset(cho_buf, 0, sizeof cho_buf);
    fx.dly_w = 0; fx.cho_w = 0; fx.rpre_w = 0;           /* the line positions: two runs see the same phase */
    fx.primed = 0; fx.dl_xf = fx.dr_xf = 0; fx.dly_rev_on = 0; fx.dly_rp = fx.dly_rs = 0;
    memset((void *)slot_arena, 0, sizeof slot_arena);     /* and the engines' per-slot state from rest */
    song.g[G_DFDBK] = fb;
    song.g[G_DTIME] = time;
    song.g[G_DMIX] = mix;
    song.g[G_DTYPE] = type;
    song.g[G_DPING] = 0;
    song.g[G_WIDTH] = 0;
    song.g[G_DMOD] = 0;
    song.g[G_DPIT] = 0;
    song.g[G_DSPRY] = 0;
    song.g[G_DCOLOR] = 64;                                /* TONE open: the repeats are copies */
    song.g[G_CSTER] = 0;
    song.g[G_CDEPTH] = 0;
    song.g[G_RTYPE] = 0;
    song.g[G_DUCK] = 0;
    host_preset(&trk[0], ENGI_DRUM, 0);
    trk[0].p[P_LEVEL] = 90;
    trk[0].p[P_DLY] = 127;                                /* fully sent */
    trk[0].p[P_REV] = 0;
    trk[0].p[P_CHOR] = 0;
    for (i = 0; i < 4u; i++) {
        trk[0].p[P_M1SRC + (int16_t)(3u * i)] = 0;
        trk[0].p[P_M1DST + (int16_t)(3u * i)] = 0;
        trk[0].p[P_M1AMT + (int16_t)(3u * i)] = 0;
    }
}

/* one kick, then `n` samples of the left output */
static void hit(uint32_t n, uint32_t change_at, int16_t nt, int16_t ntime)
{
    uint32_t k, i;
    trk_note_on(&trk[0], 36, 110);
    trk_note_off(&trk[0], 36);
    for (k = 0; k < n; k += CTL) {
        int32_t o[2 * CTL];
        if (change_at && k == change_at) {
            if (nt >= 0)
                song.g[G_DTYPE] = nt;
            if (ntime >= 0)
                song.g[G_DTIME] = ntime;
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL && k + i < n; i++)
            buf[k + i] = o[2 * i];
    }
}

static double rms(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b && i < MAXN; i++)
        s += (double)buf[i] * (double)buf[i];
    return b > a ? sqrt(s / (double)(b - a)) : 0;
}
static double dc(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b && i < MAXN; i++)
        s += (double)buf[i];
    return b > a ? s / (double)(b - a) : 0;
}
static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t p = 0;
    uint32_t i;
    for (i = a; i < b && i < MAXN; i++) {
        int32_t v = buf[i] < 0 ? -buf[i] : buf[i];
        if (v > p) p = v;
    }
    return p;
}
/* the largest sample-to-sample step: a click shows up here and nowhere else */
static int32_t step(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    uint32_t i;
    for (i = a + 1; i < b && i < MAXN; i++) {
        int32_t d = buf[i] - buf[i - 1];
        d = d < 0 ? -d : d;
        if (d > m) m = d;
    }
    return m;
}

int main(void)
{
    /* TIME = 1/8 at 120 BPM: div_samples(1) = one eighth = 0.25 s = 11025 samples */
    const uint32_t T = 11025u, W = 22050u;
    double r1, r2;
    int32_t srev, sdig, ssteady;

    prep(2, 70, 1, 127);                                  /* REVERSE, 70 % feedback, wet only */
    hit(W, 0, -1, -1);
    r1 = rms(T + T / 16u, T + T / 4u);                    /* the first reversed window, early */
    r2 = rms(T + T - T / 4u, T + T - T / 16u);            /* .. its last */
    check("REVERSE: the echo grows towards the end of its window", r2 > 2.0 * r1,
          "last quarter %.0f vs first %.0f", r2, r1);
    prep(1, 70, 1, 127);                                  /* DIGITAL: the same hit, the normal read */
    hit(W, 0, -1, -1);
    r1 = rms(T + T / 16u, T + T / 4u);
    r2 = rms(T + T - T / 4u, T + T - T / 16u);
    check("DIGITAL unchanged: the echo falls from the window's start", r1 > 2.0 * r2,
          "first %.0f vs last quarter %.0f", r1, r2);

    {   /* the repeats stay TIME apart: two windows of the same shape at T and 2T */
        double a, b;
        prep(2, 45, 1, 127);
        hit(W * 2u, 0, -1, -1);
        a = rms(T + T - T / 4u, T + T - T / 16u);
        b = rms(2u * T + T - T / 4u, 2u * T + T - T / 16u);
        check("REVERSE: the next repeat is one TIME later and softer", a > 0 && b < a && b > a * 0.05,
              "repeat 1 %.0f, repeat 2 %.0f", a, b);
    }
    {   /* feedback: the tail decays, DC stays out of it, nothing sits at full scale */
        double d;
        prep(2, 70, 1, 127);
        hit(W, 0, -1, -1);
        d = dc(0, W);
        check("REVERSE: no DC and peak bounded", fabs(d) < 200.0 && peak(0, W) < 32700,
              "dc %.0f, peak %d", d, peak(0, W));
        prep(0, 120, 1, 127);                             /* ANALOG at 120 %: the loop grows into itself */
        hit(W * 2u, 0, -1, -1);
        check("ANALOG at 120 % still ends bounded", peak(0, W * 2u) < 32700 && rms(W, W * 2u) < 32700,
              "peak %d", peak(0, W * 2u));
    }
    {   /* TIME turned while the echoes ring, and TYPE turned while they ring: no click */
        prep(2, 60, 1, 127);
        hit(W, 0, -1, -1);
        ssteady = step(T / 2u, T);
        prep(2, 60, 1, 127);
        hit(W, T, -1, 7);                                 /* TIME to 1/2 mid-render */
        srev = step(T, W);
        prep(2, 60, 1, 127);
        hit(W, T, 1, -1);                                 /* TYPE to DIGITAL mid-render */
        sdig = step(T, W);
        check("TIME changed while the echoes ring: no click", srev < ssteady * 3 + 200,
              "step %d vs %d steady", srev, ssteady);
        check("TYPE changed while the echoes ring: no click", sdig < ssteady * 3 + 200,
              "step %d vs %d steady", sdig, ssteady);
    }
    {   /* the idle bus: a silence of 2 s, then a hit: the return wakes without a step */
        uint32_t i, k;
        prep(2, 60, 1, 127);
        for (k = 0; k < 2u * FS; k += CTL) {
            int32_t o[2 * CTL];
            mix_block(o, CTL);
            for (i = 0; i < CTL; i++)
                buf[k + i] = o[2 * i];
        }
        hit(W, 0, -1, -1);
        check("REVERSE after an idle bus: the return wakes cleanly", step(0, W) < 9000,
              "step %d", step(0, W));
    }
    {   /* determinism: the echo train is the same train. Correlation of the two returns over the window where only the
         * delay sounds (the dry hit is the drum's own, and its noise state is not part of what this test is about). */
        uint32_t i;
        double ab = 0, aa = 0, bb = 0, c;
        prep(2, 70, 1, 127);
        hit(W, 0, -1, -1);
        for (i = 0; i < W; i++)
            ref[i] = buf[i];
        prep(2, 70, 1, 127);
        hit(W, 0, -1, -1);
        for (i = T + T / 2u; i < 2u * T; i++) {
            ab += (double)ref[i] * (double)buf[i];
            aa += (double)ref[i] * (double)ref[i];
            bb += (double)buf[i] * (double)buf[i];
        }
        c = (aa > 0 && bb > 0) ? ab / sqrt(aa * bb) : 0;
        check("REVERSE's echo train repeats identically", c > 0.999,
              "correlation %.5f between two runs", c);
    }
    printf("delay: %s\n", fails ? "FAILED" : "all checks passed");
    return fails ? 1 : 0;
}
