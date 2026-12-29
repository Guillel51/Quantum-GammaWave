/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 10/12 2026-12-29) GLOBAL COLOR: ONE COLOURATION FOR EVERY ENGINE, MEASURED.
 *
 * GLOBAL COLOR (G_COLOR, 0..127, default 0) is one stage in fx.c mix_part: it runs on the part's own block after
 * the engine has rendered it and before its FX sends and PAN, so every engine reaches it through the same code.
 * This test measures, on host x86-64 with the real sources, what the design promises:
 *   A. at 0 the stage is not entered: its two states stay zero for every part and engine, and the first block
 *      back at 0 clears them (the exact output at 0 is tests/golden.txt, every render of it runs at COLOR 0);
 *   B. every selectable engine sounds at 0 and sounds different at 100;
 *   C. table of rms / peak / clipped samples / DC / loudness for ANALOG, FM6 and a DRUM hit at 0, 32, 64, 96 and
 *      127: no clip, no DC added, loudness within 3 dB;
 *   D. the stage itself (gc_sample on a pure sine of a known amplitude, whole cycles): no 2nd harmonic (odd
 *      shaper), a 3rd harmonic that grows with the knob and falls fast with level, almost none on a 55 Hz bass;
 *      and through the whole chain a 55 Hz note gets no more 3rd harmonic than it had;
 *   E. the attack is not smeared: the first sample over a quarter of the peak lands within two blocks of the
 *      uncoloured one (the shelves start from zero, so their first millisecond fills in);
 *   F. stereo and PAN are untouched: at centre L == R, and hard left the right channel is as silent as at 0;
 *   G. tests/project_test.c: G_COLOR 71 survives pack + unpack through its block GC, 0 loads as 0;
 *   The stage lives in mix_block (one copy, both channels) -- see firmware/src/fx.c gc_sample and docs/GLOBAL_COLOR_DESIGN.md.
 *   H. the page exists in GLOB and its only knob is G_COLOR.
 * Class: HOST (x86-64, the firmware's own fx.c / params.c through hostsim.c). It says nothing about the FM-1's
 * DAC, its clock or its CPU headroom.
 *   tests/global_color_test
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("color: %-86s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t out[2 * CTL], buf[2 * CTL * 48u];

static void fresh(void)
{
    uint32_t p, i, k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.g[G_COLOR] = 0;
    song.playing = 0;
    song.rec = 0;
    song.sel = 0;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0; i < NSTEP; i++)
            memset(&t->step[i], 0, sizeof t->step[i]);
        t->p[P_SDIV] = 2;
        t->p[P_SLEN] = 16;
        t->p[P_AMODE] = 0;
        t->p[P_HRQ] = 0;
        t->p[P_QUANT] = 0;
        t->p[P_CHRD] = 0;
        t->rh_n = t->rh_ties = 0;
    }
    for (p = 0; p < NPART; p++)
        host_preset(&trk[p], 0, 0);
    /* the master's and the mixer's own statics outlive a memset(&song): a render starts as after a power-on */
    fx_preset_flush();
    memset(mp_seen, 0, sizeof mp_seen);
    dc_l = dc_r = dce_l = dce_r = eq_dc_l = eq_dc_r = eq_dce_l = eq_dce_r = 0;
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = 0;
    lim_env = LIM_T;
    gc_s1[0] = gc_s1[1] = gc_s2[0] = gc_s2[1] = 0;
}

/* part 1 on `engine`, a held note, COLOR set first. Sends off on the part so the measurement is the part itself. */
static void note_start(uint32_t engine, uint32_t note, int color)
{
    song.g[G_COLOR] = (int16_t)color;
    host_preset(&trk[0], (int16_t)engine, 0);
    trk[0].engine = trk[0].eng_req = engine;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk[0].p[P_PAN] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DEC] = 0;
    trk[0].p[P_SUS] = 127;
    trk_note_on(&trk[0], note, 100);
}

static void render(int32_t *dst, uint32_t blocks, uint32_t from)
{
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        mix_block(out, CTL);
        if (dst)
            for (i = 0; i < 2u * CTL; i++)
                dst[(from + b) * 2u * CTL + i] = out[i];
    }
}

static const uint32_t ENGS[10] = {
    ENGI_ANALOG, ENGI_PHASE, ENGI_LOFI, ENGI_FORMANT, ENGI_WHEEL,
    ENGI_NOISE, ENGI_FM6, ENGI_WAVETABLE, ENGI_ADDITIVE, ENGI_DRUM,
};
static const char *const ENG_N[10] = {
    "ANALOG", "PHASE", "LOFI", "VOICE", "WHEEL", "NOISE", "FM6", "WTABLE", "ADDTV", "DRUM",
};

static double rms_of(const int32_t *s, uint32_t n)
{
    double a = 0.0;
    uint32_t i;
    for (i = 0; i < n; i++) a += (double)s[i] * (double)s[i];
    return sqrt(a / (double)n);
}

/* Goertzel magnitude at f Hz over n frames of the mono sum, in dB relative to the signal's rms */
static double harm_db(const int32_t *s, uint32_t frames, double f)
{
    double w = 2.0 * 3.141592653589793 * f / (double)FS, c = 2.0 * cos(w), s1 = 0.0, s2 = 0.0, re, im, mag, a = 0.0;
    uint32_t i;
    for (i = 0; i < frames; i++) {
        double x = (double)(s[2u * i] + s[2u * i + 1u]) * 0.5;
        double s0 = x + c * s1 - s2;
        s2 = s1;
        s1 = s0;
        a += x * x;
    }
    re = s1 - s2 * cos(w);
    im = s2 * sin(w);
    mag = sqrt(re * re + im * im) * 2.0 / (double)frames;
    if (a <= 0.0)
        return -200.0;
    return 20.0 * log10((mag + 1e-9) / (sqrt(a / (double)frames) + 1e-9));
}

/* A: at COLOR 0 the stage is not entered at all (its states stay zero), and going back to 0 clears them at once.
 * The exactness of the output at 0 is tests/golden.txt: every golden render runs at the default globals, COLOR 0
 * included, and stays byte-identical. */
static void test_exact_zero(void)
{
    uint32_t e, k;
    int zero = 1, moved = 0, cleared = 1;
    for (e = 0; e < 10u; e++) {
        fresh(); note_start(ENGS[e], ENGS[e] == ENGI_DRUM ? 36u : 60u, 0); render(0, 8, 0);
        for (k = 0; k < 2u; k++) if (gc_s1[k] || gc_s2[k]) zero = 0;
    }
    check("A: with COLOR 0 the stage's two states stay zero in both channels, every engine", zero);
    fresh(); note_start(ENGI_ANALOG, 57, 127); render(0, 6, 0);
    for (k = 0; k < 2u; k++) if (gc_s1[k] || gc_s2[k]) moved = 1;
    check("A: with COLOR 127 the stage runs (its states move)", moved);
    song.g[G_COLOR] = 0; render(0, 1, 0);
    for (k = 0; k < 2u; k++) if (gc_s1[k] || gc_s2[k]) cleared = 0;
    check("A: the first block back at COLOR 0 clears both states", cleared);
}

/* B: every engine differs at 100 from 0, and sounds at 0 */
static void test_every_engine(void)
{
    uint32_t e, i;
    static int32_t a[8 * 2 * CTL], c[8 * 2 * CTL];
    int n_ok = 0;
    for (e = 0; e < 10u; e++) {
        double r0, r1, rd = 0.0;
        uint32_t note = ENGS[e] == ENGI_DRUM ? 36u : 60u;
        fresh(); note_start(ENGS[e], note, 0); render(a, 8, 0);
        fresh(); note_start(ENGS[e], note, 100); render(c, 8, 0);
        r0 = rms_of(a, 8u * 2u * CTL);
        r1 = rms_of(c, 8u * 2u * CTL);
        for (i = 0; i < 8u * 2u * CTL; i++) {
            double d = (double)c[i] - (double)a[i];
            rd += d * d;
        }
        rd = sqrt(rd / (double)(8u * 2u * CTL));
        printf("color: %-8s rms 0 = %8.1f  rms 100 = %8.1f  rms of the difference = %8.1f\n",
               ENG_N[e], r0, r1, rd);
        check("B: the engine sounds at COLOR 0", r0 > 1.0);
        check("B: COLOR 100 changes what the engine sounds", rd > 0.5);
        if (r0 > 1.0 && rd > 0.5) n_ok++;
    }
    check("B: all ten engines respond", n_ok == 10u);
}

/* C: the numeric table on ANALOG, FM6 and DRUM: RMS, peak, clip, DC delta, loudness delta */
static void table(const char *name, uint32_t engine, uint32_t note)
{
    static const int cols[5] = { 0, 32, 64, 96, 127 };
    uint32_t k, i;
    int32_t dc0 = 0;
    double r0 = 1.0;
    printf("color: %s, note %u, 40 blocks after 8 of settle\n", name, (unsigned)note);
    printf("color:   knob     rms     peak  clip   dc-d0(m)  rms vs 0 dB\n");
    for (k = 0; k < 5u; k++) {
        int32_t pk = 0, clip = 0;
        double r, dcl = 0.0;
        uint32_t frames = 40u * CTL, b2;
        fresh(); note_start(engine, note, cols[k]);
        render(0, 8, 0);
        render(buf, 40, 0);
        r = rms_of(buf, frames);
        for (i = 0; i < 2u * frames; i++) {
            int32_t v = buf[i] < 0 ? -buf[i] : buf[i];
            if (v > pk) pk = v;
            if (v >= 32767) clip++;
        }
        for (b2 = 0; b2 < 1378u; b2++) {               /* one second: 220 whole cycles at 220 Hz, so no fundamental leaks */
            render(buf, 1, 0);
            for (i = 0; i < CTL; i++) dcl += (double)buf[2u * i] + (double)buf[2u * i + 1u];
        }
        dcl /= (double)(2u * 1378u * CTL);
        if (cols[k] == 0) { dc0 = (int32_t)(dcl * 1000.0); r0 = r; }
        printf("color: %6d %8.1f %8d %5d %9d %12.2f\n", cols[k], r, (int)pk, (int)clip,
               (int)(dcl * 1000.0) - dc0, 20.0 * log10((r + 1e-9) / (r0 + 1e-9)));
        check("C: no clipped sample at every knob position", clip == 0);
        if (note == 57u)                               /* the drum is a decaying hit, not a steady periodic tone */
            check("C: COLOR adds no DC (|dc - dc at 0| < 0.01 % of full scale = 3.3, mean over 1 s)",
                  (int)(dcl * 1000.0) - dc0 < 3300 && (int)(dcl * 1000.0) - dc0 > -3300);
        check("C: loudness stays within 3 dB of COLOR 0", 20.0 * log10((r + 1e-9) / (r0 + 1e-9)) < 3.0 &&
              20.0 * log10((r + 1e-9) / (r0 + 1e-9)) > -3.0);
    }
}

/* D: the stage on a pure sine: whole cycles (1000 samples at 220.5 Hz, 1600 at 55.125 Hz), so no leakage */
static void stage_sine(const char *name, double f0, uint32_t cycles, uint32_t frames, int32_t amp)
{
    static int32_t y[2048];
    uint32_t k, i, n = frames + 256u;
    double h2[2], h3[2];
    for (k = 0; k < 2u; k++) {
        int32_t l1 = 0, l2 = 0;
        double w = 2.0 * 3.141592653589793 * f0 / (double)FS;
        double c1 = 2.0 * cos(w), c2 = 2.0 * cos(2.0 * w), c3 = 2.0 * cos(3.0 * w);
        double a1 = 0.0, a2 = 0.0, a3 = 0.0, d3 = 0.0, r1 = 0.0, i1 = 0.0, v, s0;
        for (i = 0; i < n; i++) {
            int32_t x = (int32_t)((double)amp * sin(w * (double)i));
            if (k)
                x = gc_sample(x, 127, &l1, &l2);
            if (i >= 256u) y[i - 256u] = x;
        }
        for (i = 0; i < frames; i++) {
            v = (double)y[i];
            s0 = v + c1 * r1 - i1; i1 = r1; r1 = s0;               /* fundamental */
            s0 = v + c2 * a1 - a2; a2 = a1; a1 = s0;               /* 2nd */
            s0 = v + c3 * a3 - d3; d3 = a3; a3 = s0;               /* 3rd */
        }
        {
            double re = r1 - i1 * cos(w), im = i1 * sin(w), m1 = sqrt(re * re + im * im) * 2.0 / (double)frames;
            double c2w = cos(2.0 * w), c3w = cos(3.0 * w), s2w = sin(2.0 * w), s3w = sin(3.0 * w);
            double re2 = a1 - a2 * c2w, im2 = a2 * s2w, m2 = sqrt(re2 * re2 + im2 * im2) * 2.0 / (double)frames;
            double re3 = a3 - d3 * c3w, im3 = d3 * s3w, m3 = sqrt(re3 * re3 + im3 * im3) * 2.0 / (double)frames;
            h2[k] = 20.0 * log10((m2 + 1e-9) / (m1 + 1e-9));
            h3[k] = 20.0 * log10((m3 + 1e-9) / (m1 + 1e-9));
        }
    }
    printf("color: stage %-16s f0 %.3f Hz (%u cycles) amp %5d: h2/f0 %.1f -> %.1f dB, h3/f0 %.1f -> %.1f dB\n",
           name, f0, (unsigned)cycles, (int)amp, h2[0], h2[1], h3[0], h3[1]);
    check("D: the stage adds no 2nd harmonic (odd shaper, h2 below -70 dB)", h2[1] < -70.0);
    if (amp >= 30000 && f0 > 100.0) {
        check("D: full scale 220 Hz at COLOR 127: 3rd harmonic between -34 and -26 dB", h3[1] < -26.0 && h3[1] > -34.0);
    } else if (f0 > 100.0 && amp >= 15000) {
        check("D: half scale 220 Hz at COLOR 127: 3rd harmonic between -46 and -38 dB", h3[1] < -38.0 && h3[1] > -46.0);
    } else if (f0 > 100.0) {
        check("D: a quarter-scale note at COLOR 127 keeps its 3rd harmonic below -50 dB", h3[1] < -50.0);
    } else {
        check("D: a 55 Hz sine at COLOR 127 gets almost no 3rd harmonic (below -48 dB)", h3[1] < -48.0);
    }
}

/* D2: on the real chain a 55 Hz note gets no more 3rd harmonic than it had (the bass stays clean) */
static void bass_clean(void)
{
    uint32_t frames = 40u * CTL;
    double h3[2];
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        fresh(); note_start(ENGI_ANALOG, 33, k ? 127 : 0);
        render(0, 8, 0); render(buf, 40, 0);
        h3[k] = harm_db(buf, frames, 55.0 * 3.0);
    }
    printf("color: ANALOG 55 Hz through the chain: h3 %.1f -> %.1f dB\n", h3[0], h3[1]);
    check("D: a 55 Hz note gets no more than +1 dB of 3rd harmonic at COLOR 127", h3[1] < h3[0] + 1.0);
}

/* E: the attack is not smeared */
static void test_attack(void)
{
    static int32_t a[4 * 2 * CTL], c[4 * 2 * CTL];
    uint32_t i, pk0 = 0, pk1 = 0, t0 = 0, t1 = 0;
    fresh(); note_start(ENGI_ANALOG, 57, 0); render(a, 4, 0);
    fresh(); note_start(ENGI_ANALOG, 57, 127); render(c, 4, 0);
    for (i = 0; i < 4u * 2u * CTL; i += 2u) {
        uint32_t v0 = (uint32_t)(a[i] < 0 ? -a[i] : a[i]), v1 = (uint32_t)(c[i] < 0 ? -c[i] : c[i]);
        if (v0 > pk0) pk0 = v0;
        if (v1 > pk1) pk1 = v1;
    }
    for (i = 0; i < 4u * 2u * CTL; i += 2u) {
        uint32_t v0 = (uint32_t)(a[i] < 0 ? -a[i] : a[i]), v1 = (uint32_t)(c[i] < 0 ? -c[i] : c[i]);
        if (!t0 && v0 * 4u > pk0) t0 = i / 2u;
        if (!t1 && v1 * 4u > pk1) t1 = i / 2u;
    }
    printf("color: attack to a quarter of the peak: COLOR 0 at sample %u, COLOR 127 at sample %u\n",
           (unsigned)t0, (unsigned)t1);
    check("E: the attack lands within two blocks (64 samples) of the uncoloured one",
          (t0 > t1 ? t0 - t1 : t1 - t0) <= 64u);
}

/* F: stereo and PAN untouched */
static void test_stereo(void)
{
    uint32_t i;
    int lr = 1, left = 0, same_r = 1;
    int32_t r0 = 0, r1 = 0;
    fresh(); note_start(ENGI_ANALOG, 60, 127); render(0, 4, 0); render(buf, 8, 0);
    for (i = 0; i < 8u * CTL; i++) {
        if (buf[2u * i] != buf[2u * i + 1u]) lr = 0;
        if (buf[2u * i]) left = 1;
    }
    check("F: at PAN centre L and R are identical with COLOR 127, and the note sounds", lr && left);
    fresh(); note_start(ENGI_ANALOG, 60, 0); trk[0].p[P_PAN] = -64; render(0, 40, 0); render(buf, 8, 0);
    for (i = 0; i < 8u * CTL; i++) { int32_t v = buf[2u * i + 1u] < 0 ? -buf[2u * i + 1u] : buf[2u * i + 1u]; if (v > r0) r0 = v; }
    fresh(); note_start(ENGI_ANALOG, 60, 127); trk[0].p[P_PAN] = -64; render(0, 40, 0); render(buf, 8, 0);
    left = 0;
    for (i = 0; i < 8u * CTL; i++) {
        int32_t v = buf[2u * i + 1u] < 0 ? -buf[2u * i + 1u] : buf[2u * i + 1u];
        if (v > r1) r1 = v;
        if (buf[2u * i]) left = 1;
    }
    (void)same_r;
    printf("color: PAN hard left: peak of the right channel %d at COLOR 0, %d at COLOR 127; left sounds: %d\n",
           (int)r0, (int)r1, left);
    check("F: PAN hard left: the right channel is the same at COLOR 127 as at 0 and the left sounds",
          r1 == r0 && left);
}

/* H: the page exists and its knob writes song.g[G_COLOR] */
static void test_page(void)
{
    uint32_t i, found = 0;
    const page_t *pg = 0;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, "COLOR")) { found = 1; pg = &PAGES[i]; break; }
    check("H: the GLOB family has a COLOR page", found && pg->fam == FAM_GLO && pg->scope == SC_GLOBAL);
    if (!found)
        return;
    check("H: its only knob is G_COLOR", pg->id[0] == G_COLOR && pg->id[1] == 0xFFu);
}

int main(void)
{
    printf("color: host x86-64, fx.c mix_part through hostsim, CTL %u samples, FS %u Hz\n", (unsigned)CTL, (unsigned)FS);
    test_exact_zero();
    test_every_engine();
    table("ANALOG", ENGI_ANALOG, 57);
    table("FM6", ENGI_FM6, 57);
    table("DRUM hit 36", ENGI_DRUM, 36);
    stage_sine("220.5 Hz full", 220.5, 5, 1000, 32000);
    stage_sine("220.5 Hz half", 220.5, 5, 1000, 16000);
    stage_sine("220.5 Hz quarter", 220.5, 5, 1000, 8000);
    stage_sine("55.125 Hz full", 55.125, 2, 1600, 32000);
    bass_clean();
    test_attack();
    test_stereo();
    test_page();
    printf("color: %s\n", bad ? "FAILURES" : "all passed");
    return bad ? 1 : 0;
}
