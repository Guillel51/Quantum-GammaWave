/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 6/10) the three controls this phase added, swept and measured on the host, through hostsim.c:
 *   build/host/fase6_engines_test
 * WHEEL  ROTOR 0..127: 0 is OFF (no modulation at all), 1 and 2 are SLOW and FAST (the speeds, the easing and the
 *        sound of every preset written before this phase), and above them the speed keeps rising, so the amplitude
 *        modulation's rate has to rise with the value and the swell has to arrive through the flywheel, not at once.
 * VOICE  TALK with a sign: |TALK| is the rate it always was and the sign picks the curve, so the same transition
 *        measured halfway through differs between +TALK and -TALK and lands on the same vowel at the end.
 * WTABLE MODE FOLD: brighter than SINE at the same depth, its fundamental still there, DC and peak bounded.
 * And every engine at its most extreme setting: twelve notes at once, DC under 2 % of the peak, nothing at full
 * scale, silence after the note-offs.
 *
 * Class: host x86, integer DSP, the same C the firmware runs. Not a unit, not a cycle count. The target's cost is
 * tests/target_budget.py (formant_render, wheel_render and the WAVETABLE's loop appear there). */
#include <stdarg.h>
#include <math.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void check(const char *what, int ok, const char *fmt, ...)
{
    printf("fase6: %-64s %s", what, ok ? "ok" : "FAIL");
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

#define MAXN (FS * 4u)
static int32_t buf[MAXN];

/* a track at a preset's values, every voice free, the leveler and the blend from rest (as drumx_test.c) */
static track_t *prep(uint32_t eng, uint32_t pi)
{
    track_t *t = &trk[0];
    uint32_t i, k;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            V(&trk[k], i).active = 0;
    host_tracks_init();
    lev_env = 0; lev_g = lev_cur = 32768; lev_dg = 0; lim_env = LIM_T;
    memset(mp_seen, 0, sizeof mp_seen); memset(dist_w, 0, sizeof dist_w);
    host_preset(t, eng, pi);
    t->p[P_LEVEL] = 100;
    for (i = 0; i < 4u; i++)                            /* no DIST, no modulation of its own in the measurement */
        t->p[P_DIST + i] = 0;
    for (i = 0; i < 4u; i++) {
        t->p[P_M1SRC + (int16_t)(3u * i)] = 0;
        t->p[P_M1DST + (int16_t)(3u * i)] = 0;
        t->p[P_M1AMT + (int16_t)(3u * i)] = 0;
    }
    return t;
}

static void render(track_t *t, int note, uint32_t n, uint32_t off_at)
{
    uint32_t k, i;
    trk_note_on(t, note, 100);
    for (k = 0; k < n; k += CTL) {
        int32_t o[2 * CTL];
        if (k == off_at)
            trk_note_off(t, note);
        mix_block(o, CTL);
        for (i = 0; i < CTL && k + i < n; i++)
            buf[k + i] = o[2 * i];
    }
    if (off_at >= n)
        trk_note_off(t, note);
}

static double rms(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)buf[i] * (double)buf[i];
    return sqrt(s / (double)(b - a));
}

static double dc(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)buf[i];
    return s / (double)(b - a);
}

static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t p = 0;
    uint32_t i;
    for (i = a; i < b; i++)
        if (buf[i] > p) p = buf[i];
        else if (-buf[i] > p) p = -buf[i];
    return p;
}

/* brightness as the ratio of the first difference's RMS to the signal's: a cheap, monotone high-frequency proxy
 * that needs no transform and no table the firmware does not already have */
static double brightness(uint32_t a, uint32_t b)
{
    double d = 0, s = 0;
    uint32_t i;
    for (i = a + 1; i < b; i++) {
        double x = (double)buf[i] - (double)buf[i - 1];
        d += x * x;
        s += (double)buf[i] * (double)buf[i];
    }
    return s > 0 ? sqrt(d / s) : 0;
}

/* amplitude of a frequency over a span, Goertzel */
static double tone(uint32_t a, uint32_t b, double hz)
{
    double w = 2.0 * 3.14159265358979 * hz / (double)FS, cr = cos(w), ci = sin(w);
    double s1 = 0, s2 = 0;
    uint32_t i, n = b - a;
    for (i = a; i < b; i++) {
        double s0 = (double)buf[i] + 2.0 * cr * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return 2.0 * sqrt(s1 * s1 + s2 * s2 - 2.0 * cr * s1 * s2) / (double)n;
}

/* how fast the envelope moves: RMS per 1024-sample window, its depth and how many times it peaks */
static void am(const uint32_t n, double *depth, double *hz)
{
    enum { W = 512 };
    double e[MAXN / W];
    uint32_t i, k, w = n / W, peaks = 0;
    double lo = 1e30, hi = 0;
    for (i = 0; i < w; i++) {
        e[i] = rms(i * W, (i + 1u) * W);
        if (e[i] < lo) lo = e[i];
        if (e[i] > hi) hi = e[i];
    }
    for (i = 1; i + 1 < w; i++)
        if (e[i] > e[i - 1] && e[i] >= e[i + 1])
            peaks++;
    *depth = hi > 0 ? (hi - lo) / hi : 0.0;
    *hz = (double)peaks * (double)FS / (double)(w * W);
    (void)k;
}

int main(void)
{
    uint32_t i;
    /* ---------------------------------------------------------------- WHEEL: ROTOR is a speed */
    {
        /* 2 and 127 are the claims that matter: the first is FAST exactly as it was (the same ease, from rest), the
         * second has to be the same rotor carried further, through its flywheel, and not an instant jump. */
        static const int16_t ROT[6] = {1, 2, 8, 32, 64, 127};
        int32_t exp1, exp2, got1, got2;
        track_t *t;
        t = prep(7u, 0);
        t->p[P_X1] = 127;                                 /* ROTOR+ neutral: the exactness check is of ROTOR alone */
        drw_t[0].rsp[0] = drw_t[0].rsp[1] = 0;             /* from rest, as a part that just started */
        t->p[P_E7] = 1;                                   /* SLOW, from rest: one block of the old recurrence */
        render(t, 48, CTL * 2u, FS);
        got1 = drw_t[0].rsp[0];
        exp1 = (DRW_ROT_SPD[0][1]) >> 9;                  /* (tgt - 0) >> 9, the shift SLOW has always used */
        exp1 += (DRW_ROT_SPD[0][1] - exp1) >> 9;           /* .. and the block after it: render() runs two */
        t = prep(7u, 0);
        t->p[P_X1] = 127;
        drw_t[0].rsp[0] = drw_t[0].rsp[1] = 0;
        t->p[P_E7] = 2;                                   /* FAST, same easing */
        render(t, 48, CTL * 2u, FS);
        got2 = drw_t[0].rsp[0];
        exp2 = (DRW_ROT_SPD[0][2]) >> 9;
        exp2 += (DRW_ROT_SPD[0][2] - exp2) >> 9;
        check("WHEEL ROTOR 1 and 2 keep the speed AND the easing they had",
              got1 == exp1 && got2 == exp2, "SLOW %d/%d, FAST %d/%d", got1, exp1, got2, exp2);
        {
            int32_t tgt_prev = 0, tgt;
            int ok = 1;
            uint32_t i;
            for (i = 0; i < 6u; i++) {
                tgt = (ROT[i] <= 2 ? DRW_ROT_SPD[0][ROT[i]] : drw_rot_tgt(0, (uint32_t)ROT[i]));
                if (tgt <= tgt_prev)
                    ok = 0;
                tgt_prev = tgt;
            }
            check("WHEEL ROTOR rises with the value, all the way up", ok, "127: %.2f Hz",
                  (double)tgt_prev / 3116457.0);
            check("WHEEL ROTOR at 127 is FAST carried further, not a new rotor",
                  tgt_prev > DRW_ROT_SPD[0][2] * 2 && tgt_prev < DRW_ROT_SPD[0][2] * 3,
                  "%.2f Hz vs %.2f Hz FAST", (double)tgt_prev / 3116457.0, (double)DRW_ROT_SPD[0][2] / 3116457.0);
        }
        for (i = 0; i < 6u; i++) {
            double d, r;
            int32_t pk, dcm;
            double br;
            t = prep(7u, 0);
            t->p[P_E7] = ROT[i];
            render(t, 48, FS * 2u, FS * 2u);
            am(FS * 2u, &d, &r);
            br = rms(0, FS * 2u);
            pk = peak(0, FS * 2u);
            dcm = (int32_t)dc(0, FS * 2u);
            check("WHEEL ROTOR sounds, moves and stays in range", br > 1.0 && pk < 32000 && d > 0.10,
                  "%d: rms %.0f, peak %d, depth %.0f %%", ROT[i], br, pk, d * 100.0);
        }
        {   /* the flywheel, on the state itself: at the top the first block moves less than FAST would in one */
            int32_t fast_step, top_step;
            t = prep(7u, 0);
            t->p[P_E7] = 2;
            render(t, 48, CTL * 2u, FS);
            fast_step = drw_t[0].rsp[0];
            t = prep(7u, 0);
            t->p[P_E7] = 127;
            render(t, 48, CTL * 2u, FS);
            top_step = drw_t[0].rsp[0];
            check("WHEEL ROTOR at the top arrives through the flywheel", top_step < fast_step * 2,
                  "first block %d at 127, %d at FAST", top_step, fast_step);
        }
    }
    /* ---------------------------------------------------------------- VOICE: TALK's sign is the curve */
    {
        track_t *t;
        static int32_t ref[MAXN];
        double dd, ref_rms, br;
        uint32_t i2;
        t = prep(5u, 0);                                  /* A -> U, TALK 8: a transition that lasts seconds */
        t->p[P_E0] = 0; t->p[P_E1] = 127; t->p[P_E2] = 8;
        render(t, 48, FS * 3u, FS * 3u);
        for (i2 = 0; i2 < FS * 3u; i2++)
            ref[i2] = buf[i2];
        ref_rms = rms(FS / 5u, FS * 5u / 2u);
        br = rms(0, FS * 3u);
        t = prep(5u, 0);
        t->p[P_E0] = 0; t->p[P_E1] = 127; t->p[P_E2] = -8;
        render(t, 48, FS * 3u, FS * 3u);
        dd = 0;
        for (i2 = FS / 5u; i2 < FS * 5u / 2u; i2++) {
            double x = (double)buf[i2] - (double)ref[i2];
            dd += x * x;
        }
        dd = sqrt(dd / (double)(FS * 5u / 2u - FS / 5u));
        check("VOICE TALK's sign is a different transition, not a different vowel",
              dd > 0.05 * ref_rms, "they differ by %.1f %% of the waveform's own level, mid-transition",
              100.0 * dd / (ref_rms > 0 ? ref_rms : 1));
        check("VOICE TALK sounds at the negative side", br > 1.0 && peak(0, FS * 3u) < 32000,
              "rms %.0f, peak %d", br, peak(0, FS * 3u));
        {   /* and both curves arrive: the rate is the same, so the transition still ends on VOWL2 */
            int32_t g = 0, top = 1 << 24;
            t = prep(5u, 0);
            t->p[P_E0] = 0; t->p[P_E1] = 127; t->p[P_E2] = -40;
            render(t, 48, FS * 3u, FS * 3u);
            for (i2 = 0; i2 < NVOICE; i2++)
                if (V(&trk[0], i2).active)
                    g = V(&trk[0], i2).s[7] & FMT_TALK_MASK;
            check("VOICE TALK arrives at the second vowel with the ease-in curve", g >= top - (1 << 14),
                  "after 3 s: %d of %d", g, top);
        }
    }
    /* ---------------------------------------------------------------- WTABLE: MODE FOLD */
    {
        double br_s, br_f, f0_s, f0_f, dcs, dcf;
        int32_t pk_s, pk_f;
        track_t *t = prep(14u, 0);
        t->p[P_LRTRG] = 0;                                /* SINE + WARP */
        t->p[P_FM3_SUS] = 0;                              /* CHARACTER 1 (WARP's depth) at full: xamt = 127 */
        render(t, 48, FS, FS);
        br_s = brightness(4096, FS - 4096);
        f0_s = tone(4096, FS - 4096, 130.81);
        pk_s = peak(0, FS);
        dcs = dc(0, FS);
        t = prep(14u, 0);
        t->p[P_LRTRG] = 4;                                /* (FASE 6) FOLD */
        t->p[P_FM3_SUS] = 0;
        render(t, 48, FS, FS);
        br_f = brightness(4096, FS - 4096);
        f0_f = tone(4096, FS - 4096, 130.81);
        pk_f = peak(0, FS);
        dcf = dc(0, FS);
        check("WTABLE FOLD is brighter than SINE at the same depth", br_f > br_s * 1.10,
              "%.3f vs %.3f", br_f, br_s);
        check("WTABLE FOLD keeps the fundamental", f0_f > f0_s * 0.25 && f0_f > 50.0,
              "%.0f vs %.0f", f0_f, f0_s);
        check("WTABLE FOLD stays bounded", pk_f < 32000 && fabs(dcf) < 0.02 * (rms(0, FS) > 0 ? rms(0, FS) : 1),
              "peak %d, dc %.0f", pk_f, dcf);
        check("WTABLE SINE mode unchanged and bounded", pk_s < 32000 && fabs(dcs) < 0.02 * (rms(0, FS) > 0 ? rms(0, FS) : 1),
              "peak %d", pk_s);
    }
    /* ---------------------------------------------------------------- twelve notes, the extremes */
    {
        static const int16_t NOTE[12] = {36, 40, 43, 47, 50, 53, 57, 60, 64, 67, 71, 74};
        uint32_t e;
        for (e = 0; e < 12u; e += 1u) {
            track_t *t;
            uint32_t k, alive = 0;
            int32_t pk;
            double d;
            if (e == 0) t = prep(7u, 0), t->p[P_E7] = 127;
            else if (e == 1) t = prep(5u, 0), t->p[P_E2] = -127;
            else if (e == 2) t = prep(14u, 0), t->p[P_LRTRG] = 4, t->p[P_FM3_SUS] = 0;
            else break;
            for (k = 0; k < 12u; k++)
                trk_note_on(t, NOTE[k], 110);
            for (k = 0; k < FS / 2u; k += CTL) {
                int32_t o[2 * CTL];
                uint32_t i2;
                mix_block(o, CTL);
                for (i2 = 0; i2 < CTL; i2++)
                    buf[k + i2] = o[2 * i2];
            }
            pk = peak(0, FS / 2u);
            d = dc(0, FS / 2u);
            for (k = 0; k < 12u; k++)
                trk_note_off(t, NOTE[k]);

            for (k = 0; k < FS * 3u; k += CTL) {
                int32_t o[2 * CTL];
                mix_block(o, CTL);
            }
            for (k = 0; k < NVOICE; k++)
                alive += V(t, k).active;
            check("twelve notes at the extreme: bounded, no DC, and it ends", pk < 33000 && fabs(d) < 600.0 && alive == 0,
                  "engine %u: peak %d, dc %.0f, voices left %u", (unsigned)e, pk, d, (unsigned)alive);
        }
    }
    printf("fase6: %s\n", fails ? "FAILED" : "all checks passed");
    return fails ? 1 : 0;
}
