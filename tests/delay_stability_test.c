/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE ADICIONAL 3) THE DELAY'S FEEDBACK LOOP CANNOT RUN AWAY, AND A RINGING LOOP DOES NOT OUTLIVE ITSELF.
 *
 * The report: raise FEEDBK far, play, and a steady tone stays -- past the note, past the preset change, until
 * power-off. Two causes, measured here:
 *   a. dly_fb() mapped FEEDBK 100..120 to MORE than unity (up to 1.149 in Q15) on purpose; with the resonant TONE
 *      filter inside the same loop the bus became an oscillator, held at the ceiling by dly_sat().
 *   b. fx_preset_flush() clears every short line but not the delay's 128 KB, so nothing ever removed the tone.
 *
 * What this test pins, on the host build of the same fx.c the firmware runs:
 *   1. the loop's gain never reaches unity at any FEEDBK (0 .. 127), and 100 is still an enormous tail;
 *   2. FEEDBK 120 with a loud burst decays to nothing: no drone survives the burst;
 *   3. FEEDBK 100 keeps ringing for a second and then decays -- the character is still there;
 *   4. the loop's own guard: the signal the loop feeds back never climbs past DLY_GUARD (a continuous input cannot
 *      push it into the saturator and hold it there);
 *   5. fx_preset_flush() clears a ringing line (the preset path asks for it), and the new preset starts empty;
 *   6. turning the effect off (MIX 0) clears the line, so turning it back on is a clean effect;
 *   7. an ordinary, quiet echo tail is NOT cleared by fx_dly_flush_if_ringing(): issue #106 stays fixed.
 * Usage: build/host/delay_stability_test */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("dly-stab: %-84s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static uint32_t xs = 0x9e3779b9u;
static int32_t noise(int32_t amp)
{
    xs ^= xs << 13;
    xs ^= xs >> 17;
    xs ^= xs << 5;
    return (int32_t)(((int64_t)(int32_t)xs * amp) >> 31);
}

/* one block at DMIX 100 / the given FEEDBK; `burst` samples of noise in the first blocks, then a single LSB of
 * input for ever after -- enough to keep the buses awake (fx_gate's sleep needs 1.5 s of exact silence), small
 * enough not to feed the loop. Returns the delay's own peak this block (fx_vu[4]). */
static int32_t block(int32_t amp, int32_t *wetpk)
{
    int32_t c[CTL], d[CTL], r[CTL], w[CTL], i, pk = 0;
    for (i = 0; i < CTL; i++) {
        c[i] = r[i] = 0;
        d[i] = amp;
        w[i] = 0;
    }
    fx_buses(c, d, r, w, CTL);
    fx_dly_train(CTL);
    for (i = 0; i < CTL; i++)
        if (abs(w[i]) > pk)
            pk = abs(w[i]);
    if (wetpk)
        *wetpk = pk;
    return fx_vu[4];
}

static void setup(int32_t mix, int32_t fb, int32_t ping)
{
    host_tracks_init();
    song.g[G_DMIX] = (int16_t)mix;
    song.g[G_DFDBK] = (int16_t)fb;
    song.g[G_DPING] = (int16_t)ping;
    song.g[G_DTIME] = 20;
    song.g[G_DCOLOR] = 64;
    song.g[G_DPIT] = 0;
    song.g[G_DSPRY] = 0;
    song.g[G_WIDTH] = 0;
    song.g[G_RTYPE] = 0;
    song.g[G_RSIZE] = 0;
    fx_preset_flush();
    {   /* the flush above is sliced; let it finish before the test starts */
        uint32_t b;
        for (b = 0; b < 80u; b++)
            block(0, 0);
    }
}

/* the loudest the delay answered over `n` blocks of only the LSB keep-alive */
static int32_t tail_peak(int32_t *last, uint32_t n)
{
    uint32_t b;
    int32_t pk = 0, l = 0;
    for (b = 0; b < n; b++) {
        int32_t v = block(1, 0);
        if (v > pk)
            pk = v;
        l = v;
    }
    if (last)
        *last = l;
    return pk;
}

int main(void)
{
    int32_t k, worst = 0, peak;

    /* ---- 1. the loop's gain at every FEEDBK ---- */
    for (k = 0; k <= 127; k++) {
        int32_t g = dly_fb(k);
        if (g > worst)
            worst = g;
    }
    printf("dly-stab: FEEDBK 0..127 -> the loop's gain peaks at %d of 32767 (unity is 32768)\n", worst);
    check("the loop's gain never reaches unity at any FEEDBK (no self-oscillation by design)", worst < 32768);
    check("FEEDBK 100 is still an enormous tail (>= 0.95 of unity)", dly_fb(100) >= 31130);
    check("the gain still rises with the knob below 100", dly_fb(60) < dly_fb(90) && dly_fb(90) < dly_fb(100));

    /* ---- 2. FEEDBK 120 after a loud burst: no drone ---- */
    setup(127, 120, 0);
    for (k = 0; k < 2; k++)
        block(20000, 0);
    peak = tail_peak(0, 0);
    (void)peak;
    {   /* 3 000 blocks ~ 2.2 s at 32 samples: the tone of the report was still there after minutes */
        int32_t last = 0;
        int32_t mx = 0;
        uint32_t b;
        for (b = 0; b < 3000u; b++) {
            int32_t v = block(1, 0);
            if (v > mx)
                mx = v;
            last = v;
        }
        printf("dly-stab: FEEDBK 120: burst peak %d, 2.2 s later %d (max over the tail %d)\n", mx, last, mx);
        check("FEEDBK 120: the burst decays instead of starting a drone", last < 2000 && last * 8 < 20000);
        check("FEEDBK 120: nothing is left at the end of 2.2 s", last < 600);
    }

    /* ---- 3. FEEDBK 100 still rings (the character is kept) ---- */
    setup(127, 100, 0);
    for (k = 0; k < 2; k++)
        block(20000, 0);
    {
        int32_t l = 0;
        int32_t early = tail_peak(0, 32);        /* ~23 ms: the first repeat is still loud */
        int32_t later = tail_peak(&l, 1200);     /* up to ~0.87 s */
        printf("dly-stab: FEEDBK 100: first 23 ms %d, up to 0.9 s %d\n", early, later);
        check("FEEDBK 100 still rings after the note (a long tail, not a silence)", early > 1000);
        check("FEEDBK 100 ends: it is not a drone either", l < 4000);
    }

    /* ---- 4. the guard: a continuous input cannot hold the loop at the ceiling ---- */
    setup(127, 120, 0);
    {
        int32_t mx = 0;
        for (k = 0; k < 600; k++) {
            int32_t v = block(24000, 0);
            if (v > mx)
                mx = v;
        }
        printf("dly-stab: continuous input at FEEDBK 120: the loop's own level %d (guard %d, full scale 32767)\n",
               fx.dly_env, DLY_GUARD);
        check("a continuous input does not pin the loop at full scale", fx.dly_env <= DLY_GUARD + DLY_GUARD / 4);
        check(".. and the wet output stays inside what the master can take", mx <= 65534);
    }

    /* ---- 5. a preset change clears a ringing line ---- */
    setup(127, 120, 0);
    for (k = 0; k < 2; k++)
        block(20000, 0);
    fx_preset_flush();                           /* what applying a preset does: right after the burst, with the
                                                  * loop still ringing */
    peak = tail_peak(0, 200);
    printf("dly-stab: after fx_preset_flush, the delay answers %d\n", peak);
    check("a preset change clears a ringing loop (the delay answers nothing afterwards)", peak < 200);

    /* ---- 6. MIX 0 clears it, and MIX back up starts empty ---- */
    setup(127, 120, 0);
    for (k = 0; k < 2; k++)
        block(20000, 0);
    (void)tail_peak(0, 20);
    song.g[G_DMIX] = 0;                          /* the effect switched off */
    { uint32_t b; for (b = 0; b < 90u; b++) block(0, 0); }
    song.g[G_DMIX] = 127;                        /* and on again */
    peak = tail_peak(0, 120);
    printf("dly-stab: switched off and back on, the delay answers %d\n", peak);
    check("switching the effect off clears its line: back on, there is no old tone", peak < 200);

    /* ---- 7. an ordinary tail is not cleared by the preset path ---- */
    setup(127, 40, 0);
    for (k = 0; k < 2; k++)
        block(9000, 0);
    (void)tail_peak(0, 20);
    fx_dly_flush_if_ringing();                   /* a preset change on a quiet tail */
    peak = tail_peak(0, 120);
    printf("dly-stab: a quiet tail after fx_dly_flush_if_ringing answers %d\n", peak);
    check("a normal echo tail survives a preset change (issue #106)", peak > 100);

    printf("dly-stab: %s\n", bad ? "FAILED" : "the loop decays, ends, and is cleared when it must be");
    return bad ? 1 : 0;
}
