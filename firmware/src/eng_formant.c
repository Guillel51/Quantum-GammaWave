/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* VOICE: formant oscillator, sung vowels from the keyboard. 4 voices.
 * After D. H. Klatt, "Software for a cascade/parallel formant synthesizer",
 * JASA 67 (1980): a glottal source (derivative of a Rosenberg (1971) pulse,
 * no DC) into four two-pole resonators in cascade, F1 -> F2 -> F3 -> F4.
 * Design follows klattsch by Tony Gies (MIT, design reference only, no code
 * copied). Formant data from Klatt (1980) and Hillenbrand et al. (1995).
 *
 *   source  rising half-sine while opening (Tp), falling quarter-sine while
 *           closing (Tn), 0 while closed; the closure step goes through blep()
 *   BUZZ    open quotient 0.9 .. 0.35 and a one-pole spectral tilt
 *   BREATH  noise, louder while the glottis is open, mixed before the
 *           resonators; at the top the voicing fades out (whisper)
 *   F1..F4  y = A x + B y1 + C y2, C = -r^2, B = 2 r cos(2 pi F / FS),
 *           A = 1 - B - C (unity gain at DC), Q30 coefficients per block;
 *           F4 is fixed at 3300 Hz and moves only with SHIFT / key tracking
 *   PRES    out = y + k (y - y[-1]), a first-difference shelf; k follows BUZZ
 *
 * Voice state: ph[0] glottal phase, ph[1..2] F4 y1 / y2, s[0..5] F1..F3
 * y1 / y2, s[6] tilt, s[7] TALK progress (Q24, bits 0..24) and the note's
 * random vowel (bits 25..31). Formant key tracking is fixed at 30 / 127. */
#define FMT_FOLOW 30
#define FMT_TALK_MASK 0x01FFFFFF

/* formants (Hz) of A E I O U: adult male means, Hillenbrand et al., JASA 97
 * (1995) (/a/ hod, /E/ head, /i/ heed, /o/ hoed, /u/ who'd); bandwidths (Hz)
 * in the range of Klatt (1980) and of measured vowel bandwidths */
static const uint16_t VOWEL_F[5][3] = {
    {768, 1333, 2522}, {580, 1799, 2605}, {342, 2322, 3000}, {497, 910, 2459}, {378, 997, 2343},
};
static const uint8_t VOWEL_B[5][3] = {
    {90, 100, 160}, {70, 100, 170}, {50, 120, 200}, {70, 80, 150}, {60, 80, 150},
};
/* 2^(k/12), Q16, k = 0..12 */
static const uint32_t SEMI_Q16[13] = {
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072,
};

/* 2^(st16 / 192) in Q16 (st16 in 1/16 semitone), clamped to 1/16 .. 16.
 * Divisions by constants are written as multiplies: -Os keeps them as divides */
static uint32_t fmt_ratio(int32_t st16)
{
    int32_t o, k;
    uint32_t r;
    st16 = clamp(st16, -4 * 192, 4 * 192 - 1) + 4 * 192;   /* 0 .. 8 octaves */
    o = (st16 * 2731) >> 19;                            /* / 192, exact for 0 .. 1535 */
    k = st16 - o * 192;
    r = SEMI_Q16[k >> 4] + (((SEMI_Q16[(k >> 4) + 1] - SEMI_Q16[k >> 4]) * (uint32_t)(k & 15)) >> 4);
    return o >= 4 ? r << (o - 4) : r >> (4 - o);
}

/* the three formants of vowel position pos (0..127 << 8, A E I O U), Hz * 16 */
static void vowel_at(int32_t pos, int32_t *f, int32_t *b)
{
    int32_t x = (clamp(pos, 0, 127 << 8) * 33027) >> 20, i = x >> 8, fr = x & 255, j;   /* * 4 / 127 */
    if (i >= 4) {
        i = 3;
        fr = 256;
    }
    for (j = 0; j < 3; j++) {
        f[j] = (VOWEL_F[i][j] << 4) + (((VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr) >> 4);
        b[j] = (VOWEL_B[i][j] << 4) + (((VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) >> 4);
    }
}

typedef struct { int32_t a, b, c; } fres_t;
static int32_t formant_nz = 0x2545F491;                 /* breath noise, one xorshift for all voices */

/* Klatt resonator coefficients (Q30) for F, BW in Hz * 16 */
static void fres_coef(fres_t *r, uint32_t f16, uint32_t bw16)
{
    int32_t s = sine_i(f16 * 3044u);                    /* sin(pi F / FS), Q15 (2^32 / (2 FS) / 16) */
    int32_t x = (int32_t)(bw16 * 4781u);                /* pi BW / FS, Q30 (<= 0.2) */
    int32_t x2 = (int32_t)(((int64_t)x * x) >> 30), x3 = (int32_t)(((int64_t)x2 * x) >> 30);
    int32_t x4 = (int32_t)(((int64_t)x3 * x) >> 30);
    int32_t e = (1 << 30) - x + (x2 >> 1) - (int32_t)(((int64_t)x3 * 178956971) >> 30)   /* exp(-x): x^3 / 6, */
                + (int32_t)(((int64_t)x4 * 44739243) >> 30);                            /* x^4 / 24 */
    int32_t cs = (1 << 30) - 2 * s * s;                 /* cos(2 pi F / FS) = 1 - 2 sin^2, Q30 */
    r->b = (int32_t)(((int64_t)e * cs) >> 29);          /* 2 r cos */
    r->c = -(int32_t)(((int64_t)e * e) >> 30);          /* -r^2 */
    r->a = (1 << 30) - r->b - r->c;
}

static void formant_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->s[7] = (int32_t)((noise32(&formant_nz) >> 25) << 25);   /* TALK starts over; a random vowel (RAND) */
    if (!v->env && !v->env_out) {                       /* a fresh voice (not a retrigger): from rest */
        uint32_t i;
        v->ph[0] = 0;                                   /* the opening starts at zero: no click */
        v->ph[1] = v->ph[2] = 0;
        for (i = 0; i < 7u; i++)
            v->s[i] = 0;
    }
}

static void formant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    fres_t r1, r2, r3, r4;
    int32_t fa[3], ba[3], fb[3], bb[3], k, j, buzz, oq, tilt, gv, gn, og, ogk;
    uint32_t inc = m->inc, i, te, tp, rp, rn, ratio, bws, f0;
    uint32_t ph = v->ph[0];
    int32_t y1 = v->s[0], y2 = v->s[1], y3 = v->s[2], y4 = v->s[3], y5 = v->s[4], y6 = v->s[5];
    int32_t y7 = (int32_t)v->ph[1], y8 = (int32_t)v->ph[2], lp = v->s[6], nst = formant_nz;
    int32_t f3a = xamt(p, 0), art = xamt(p, 1), nas = p[P_MORPH];   /* (FASE 2) CHARACTER: F3+, ARTIC, NASAL */

    /* vowel: VOWEL -> VOWL2 over TALK after note-on; ENV / LFO -> FLT move both.
     * (FASE 6) THE CURVE IS THE SIGN: a positive TALK is the transition it always was (the mouth opens fast, then
     * settles); a negative one keeps the same rate and moves the weight to the far end -- the voice holds the first
     * vowel and forms the second one late, which is what a sigh or a dipped portamento does. |TALK| is the rate, so
     * every value 0..127 in a preset, a project or a motion reads exactly as before, and 0 is still OFF. */
    k = 0;
    if (p[P_E2]) {
        int32_t tk = p[P_E2];
        uint32_t g = ((uint32_t)v->s[7] & FMT_TALK_MASK) + ENV_LIN[(uint32_t)(tk < 0 ? -tk : tk) & 127u];
        g = g > (1u << 24) ? 1u << 24 : g;
        v->s[7] = (int32_t)(((uint32_t)v->s[7] & ~(uint32_t)FMT_TALK_MASK) | g);
        k = (int32_t)(g >> 9);                          /* Q15, 0 .. 32768 */
        k = tk > 0 ? (k * (65536 - k)) >> 15            /* ease out, as before */
                   : (k * k) >> 15;                     /* (FASE 6) ease in: the vowel forms late */
    }
    {   /* RAND: both vowels move towards this note's random vowel (0 = off, 127 = fully random) */
        int32_t rv = (int32_t)(((uint32_t)v->s[7] >> 25) << 8), v0 = p[P_E0] << 8, v1 = p[P_E1] << 8;
        v0 += ((rv - v0) * p[P_E7] * 258) >> 15;
        v1 += ((rv - v1) * p[P_E7] * 258) >> 15;
        vowel_at(v0 + m->cutoff, fa, ba);
        vowel_at(v1 + m->cutoff, fb, bb);
    }
    /* SHIFT (semitones) and FOLOW (key tracking around C4, fixed), one ratio for all four */
    ratio = fmt_ratio(p[P_E3] * 16 + ((FMT_FOLOW * (v->pitch_cur - 60 * 16) * 516) >> 16));   /* FOLOW / 127 */
    bws = fmt_ratio((64 - p[P_E6]) * 4);                /* Q: bandwidth x2.5 .. x0.4 */
    f0 = (uint32_t)(((uint64_t)inc * 705600u) >> 32);   /* F0 in Hz * 16 */
    for (j = 0; j < 3; j++) {
        int32_t f = fa[j] + (((fb[j] - fa[j]) * k) >> 15), b = ba[j] + (((bb[j] - ba[j]) * k) >> 15);
        f = (int32_t)(((int64_t)f * ratio) >> 16);
        if (j == 2 && f3a)                           /* (FASE 2) F3+ raises the singer's formant, up to 2x */
            f = f * (256 + f3a * 256 / 127) >> 8;
        if (j == 1 && nas)                           /* (FASE 2) NASAL: F2 up (a smaller oral cavity), up to +50 % */
            f = f * (256 + nas * 128 / 127) >> 8;
        b = (int32_t)(((((int64_t)b * ratio) >> 16) * bws) >> 16);
        if (j == 0 && (uint32_t)f < f0 + (f0 >> 4) && f > 0) {   /* sung high: F1 follows F0 (sopranos do), */
            b = (int32_t)(((int64_t)b * (int32_t)(f0 + (f0 >> 4))) / f);   /* same Q: no boom on the fundamental */
            f = (int32_t)(f0 + (f0 >> 4));
        }
        fa[j] = clamp(f, 60 * 16, 7000 * 16);
        ba[j] = clamp(b, 20 * 16, 1500 * 16);
    }
    fres_coef(&r1, (uint32_t)fa[0], (uint32_t)ba[0]);
    fres_coef(&r2, (uint32_t)fa[1], (uint32_t)ba[1]);
    fres_coef(&r3, (uint32_t)fa[2], (uint32_t)ba[2]);
    fres_coef(&r4, (uint32_t)clamp((int32_t)((3300u * 16u * (uint64_t)ratio) >> 16), 60 * 16, 7000 * 16),
              (uint32_t)clamp((int32_t)((((250u * 16u * (uint64_t)ratio) >> 16) * bws) >> 16), 20 * 16, 1500 * 16));

    /* source: BUZZ (+ SHP modulation, + velocity) -> open quotient and tilt */
    buzz = clamp((p[P_E4] << 8) + m->shape - (64 << 8) + (v->vel - 96) * 40, 0, 127 << 8);
    oq = 58982 - ((buzz * 284) >> 8);                   /* Q16: 0.90 .. 0.35 */
    tilt = 2500 + ((buzz * 109) >> 8);                  /* one-pole coefficient Q14: dark .. open */
    te = (uint32_t)oq << 16;                            /* closure (end of the open phase) */
    tp = (te >> 8) * 166u;                              /* opening: 65 % of it, closing 35 % */
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - p[P_E5] * p[P_E5] * 2;                 /* BREATH: voicing fades at the top */
    gn = p[P_E5] * 258;                                 /* noise: Q15, up to 1.0 */
    if (art)                                            /* (FASE 2) ARTIC: a consonant's breath on the attack, then
                                                         * a trace of it while the note is held */
        gn = clamp(gn + art * (v->stage == 1 ? 300 : 40), 0, 32767);
    og = 13000 - ((p[P_E6] - 64) * 50);                 /* output: narrower bands ring louder */
    og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - v->pitch_cur) / 4)) >> 16);   /* 1.5 dB / oct: low notes are sparse pulses */
    ogk = (og >> 2) * (4 + (buzz >> 10));               /* presence k = 1 .. 4.9 */

    for (i = 0; i < n; i++) {
        int32_t e, x, a, s;
        if (ph < tp)                                    /* opening: + sin(pi u) * Tn / Tp */
            e = (sine_i(((ph >> 16) * rp) << 1) * 17644) >> 15;
        else if (ph < te)                               /* closing: - sin(pi / 2 u) */
            e = -sine_i(((ph - tp) >> 16) * rn);
        else
            e = 0;
        e += blep(ph - te, inc) >> 1;                   /* the closure step, band-limited */
        lp += ((e - lp) * tilt) >> 14;
        x = (lp * gv) >> 15;
        if (gn) {
            int32_t nz = (((int32_t)(noise32(&nst) >> 16) - 32768) * gn) >> 15;
            x += ph < te ? nz : nz >> 1;                /* aspiration follows the glottal opening */
        }
        /* F1 -> F2 -> F3 -> F4, Q30, rounded; the signal x 64 inside: the rounding
         * dead band of F1 (+-0.5 / A, ~340 at 270 Hz) stays below 6 LSB. (v1.10.0) the 64 is a multiply on a
         * widened value: `x << 6` on a negative sample is undefined behaviour, and UBSan strict stops there */
        a = (int32_t)(((int64_t)r1.a * ((int64_t)x * 64) + (int64_t)r1.b * y1 + (int64_t)r1.c * y2 + (1 << 29)) >> 30);
        y2 = y1;
        y1 = a;
        a = (int32_t)(((int64_t)r2.a * a + (int64_t)r2.b * y3 + (int64_t)r2.c * y4 + (1 << 29)) >> 30);
        y4 = y3;
        y3 = a;
        a = (int32_t)(((int64_t)r3.a * a + (int64_t)r3.b * y5 + (int64_t)r3.c * y6 + (1 << 29)) >> 30);
        y6 = y5;
        y5 = a;
        a = (int32_t)(((int64_t)r4.a * a + (int64_t)r4.b * y7 + (int64_t)r4.c * y8 + (1 << 29)) >> 30);
        y8 = y7;
        y7 = clamp(a, -(1 << 28), 1 << 28);             /* int32 state stays far from overflow */
        s = soft_knee(clamp((int32_t)(((int64_t)y7 * og + (int64_t)(y7 - y8) * ogk) >> 21), -200000, 200000), 24000);
        ph += inc;
        out[i] += voice_amp(s, m, i) * 2;   /* (v1.10.0) << 1 on a negative sample is UB: same value, defined */
    }
    v->ph[0] = ph;
    v->ph[1] = (uint32_t)y7;
    v->ph[2] = (uint32_t)y8;
    formant_nz = nst;
    v->s[0] = y1;
    v->s[1] = y2;
    v->s[2] = y3;
    v->s[3] = y4;
    v->s[4] = y5;
    v->s[5] = y6;
    v->s[6] = lp;
}

#ifdef QG_PRESET_SOURCE
static const preset_t FORMANT_PRESETS[] = {
    /* VOWEL VOWL2 TALK SHIFT | BUZZ BREATH Q RAND */
    {1460, {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 66, 18, 88), PAT(5),
     {XP(P_LRATE, 14), XP(P_LD_AMP, 8), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 10)}},
    {1470, {32, 0, 0, 2, 90, 8, 72, 0}, {6, 70, 105, 55}, 0, 1, FX(6, 22, 48, 38), PAT(4),
     {XP(P_LRATE, 22), XP(P_LWAVE, 1), XP(P_LD_PIT, 6), XP(P_M1SRC, 7), XP(P_M1DST, 11), XP(P_M1AMT, 12)}},
    {1479, {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(24, 0, 8, 6), PAT(8),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 20), XP(P_HARM, -8)}},
    {1488, {0, 95, 88, 3, 50, 120, 50, 0}, {50, 90, 110, 90}, 0, 0, FX(0, 42, 32, 68), PAT(5),
     {XP(P_LRATE, 26), XP(P_LWAVE, 4), XP(P_LD_FLT, 12), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 12)}},
    /* (GAMMAWAVE / WRAITH) occult choir & vocal growl patches */
    {1496, {18, 78, 42, -5, 76, 35, 74, 24}, {70, 95, 118, 100}, 0, 0, FX(14, 62, 30, 90), PAT(5),
     {XP(P_LRATE, 12), XP(P_LWAVE, 6), XP(P_LD_FLT, 14), XP(P_LD_AMP, 6), XP(P_LEVEL, 86)}},
    {1508, {110, 12, 82, -7, 118, 14, 92, 18}, {0, 65, 75, 32}, 25, 1, FX(46, 8, 22, 18), PAT(2),
     {XP(P_LRATE, 32), XP(P_LWAVE, 4), XP(P_LD_SHP, 12), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 16)}},
    {1518, {64, 120, 96, -4, 112, 40, 88, 55}, {4, 72, 90, 44}, 18, 1, FX(52, 24, 34, 32), PAT(4),
     {XP(P_LRATE, 38), XP(P_LWAVE, 4), XP(P_LD_FLT, 16), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 14)}},
    {1529, {12, 48, 28, 3, 45, 50, 62, 12}, {82, 92, 115, 98}, 0, 0, FX(0, 72, 40, 92), PAT(5),
     {XP(P_LRATE, 16), XP(P_LWAVE, 6), XP(P_LD_AMP, 8), XP(P_LD_FLT, 10), XP(P_LEVEL, 117)}},
    /* (1.2-GW, issue #17: ambient and expressive) a soft choir (an 'oo' that opens a little), breath in the air */
    {1540, {10, 40, 0, 0, 30, 40, 50, 20}, {90, 90, 120, 100}, 0, 0, FX(0, 80, 25, 95), PAT(5),
     {XP(P_LRATE, 10), XP(P_LWAVE, 1), XP(P_LD_SHP, 10), XP(P_LEVEL, 120), XP(P_HARM, -10)}},
    {1551, {60, 90, 20, 12, 20, 80, 60, 30}, {95, 90, 120, 105}, 0, 0, FX(0, 85, 35, 100), PAT(5),
     {XP(P_LRATE, 8), XP(P_LWAVE, 1), XP(P_LD_SHP, 14), XP(P_LEVEL, 125), XP(P_HARM, 14)}},
    /* (QUANTUM // QG-1) a talking lead, a low drone, a vocoder-like pad */
    {1561, {40, 100, 90, 0, 110, 10, 80, 0}, {0, 70, 100, 35}, 0, 1, FX(20, 0, 38, 22), PAT(4),
     {XP(P_LRATE, 44), XP(P_LWAVE, 4), XP(P_LD_FLT, 12), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 16)}},
    {1571, {5, 10, 10, -5, 60, 20, 70, 10}, {90, 90, 125, 110}, 0, 0, FX(0, 58, 20, 92), PAT(5),
     {XP(P_LRATE, 12), XP(P_LD_AMP, 6), XP(P_LD_FLT, 8), XP(P_HARM, -14)}},
    {1582, {30, 70, 40, 0, 70, 30, 65, 20}, {70, 90, 115, 95}, 0, 0, FX(0, 75, 30, 90), PAT(5),
     {XP(P_LRATE, 12), XP(P_LWAVE, 1), XP(P_LD_SHP, 12), XP(P_LSHP, 20)}},
    /* (QG-1 EXPANSION: Hurdy Gurdy Resonance & Ethnic Vocal Textures) */
    {1593, {15, 45, 30, -2, 85, 30, 75, 10}, {10, 70, 120, 50}, 0, 1, FX(18, 14, 22, 32), PAT(4),
     {XP(P_LRATE, 30), XP(P_LWAVE, 1), XP(P_LD_PIT, 6), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 14)}},
    {1605, {5, 25, 15, -6, 75, 15, 80, 20}, {95, 90, 125, 110}, 0, 0, FX(0, 48, 30, 92), PAT(5),
     {XP(P_LRATE, 10), XP(P_LWAVE, 6), XP(P_LD_FLT, 16), XP(P_LD_AMP, 6), XP(P_LEVEL, 120), XP(P_HARM, -12)}},
    {1617, {45, 85, 60, 4, 90, 25, 70, 15}, {20, 75, 105, 60}, 0, 1, FX(0, 34, 36, 66), PAT(3),
     {XP(P_LRATE, 24), XP(P_LWAVE, 1), XP(P_LD_PIT, 6), XP(P_M1SRC, 7), XP(P_M1DST, 11), XP(P_M1AMT, 10)}},
    {1629, {20, 60, 35, 0, 55, 40, 65, 15}, {85, 90, 118, 100}, 0, 0, FX(0, 66, 36, 92), PAT(5),
     {XP(P_LRATE, 13), XP(P_LD_AMP, 8), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 10)}},
    {1642, {10, 30, 0, -4, 65, 15, 75, 25}, {100, 92, 127, 110}, 0, 0, FX(10, 38, 26, 92), PAT(5),
     {XP(P_LRATE, 11), XP(P_LWAVE, 6), XP(P_LD_FLT, 18), XP(P_LD_AMP, 8), XP(P_LEVEL, 115), XP(P_HARM, -16)}},
    {1652, {25, 75, 50, 2, 80, 20, 68, 10}, {60, 90, 115, 95}, 0, 0, FX(0, 76, 42, 88), PAT(5),
     {XP(P_LRATE, 15), XP(P_LWAVE, 1), XP(P_LD_FLT, 12), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 10)}},

    /* (QG-1 1.6) TOUCH: the vowel opens with velocity and with the player's pressure */
    {1663, {12, 58, 22, 3, 40, 70, 66, 18}, {96, 90, 122, 104}, 0, 0, FX(0, 70, 28, 92), PAT(5),
     {XP(P_LRATE, -2), XP(P_LWAVE, 6), XP(P_LD_FLT, 12), XP(P_M1AMT, 22), XP(P_HARM, 10)}},

    /* (6.0) the remaster's new sounds: one per family, each with its own motion and sends */
    {1676, {14, 45, 20, 0, 60, 45, 78, 18}, {70, 95, 120, 106}, 0, 0, FX(0, 60, 26, 88), PAT(5),
     {XP(P_LRATE, 14), XP(P_LD_AMP, 7), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 8)}},  /* B: texture */
    {1685, {16, 44, 6, -3, 62, 28, 76, 12}, {90, 92, 116, 100}, 4, 0, FX(0, 56, 24, 90), PAT(5),
     {XP(P_LRATE, 10), XP(P_LWAVE, 6), XP(P_LD_FLT, 14), XP(P_LD_AMP, 6), XP(P_LSHP, 18)}},  /* B: drone */
    {1692, {40, 96, 72, 4, 96, 8, 80, 20}, {0, 78, 54, 40}, 24, 1, FX(22, 0, 36, 22), PAT(1),
     {XP(P_LRATE, 40), XP(P_LWAVE, 4), XP(P_LD_FLT, 12), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 16)}},  /* D: robotic */
    {1706, {24, 60, 18, 2, 52, 44, 64, 26}, {48, 88, 96, 84}, 12, 0, FX(10, 46, 34, 78), PAT(5),
     {XP(P_LRATE, 17), XP(P_LWAVE, 1), XP(P_LD_FLT, 12), XP(P_HARM, -18)}},  /* D: broken choir */
    {1718, {52, 88, 10, 5, 66, 20, 72, 8}, {64, 90, 110, 96}, 6, 0, FX(0, 58, 32, 86), PAT(5),
     {XP(P_LRATE, 12), XP(P_LWAVE, 6), XP(P_LD_FLT, 16), XP(P_M1SRC, 7), XP(P_M1DST, 2), XP(P_M1AMT, 8)}},  /* G: voice pad */
};
#else
#include "preset_counts.h"   /* (FASE 1/8) PRESET_N_FORMANT_PRESETS: the size of the .bss array the boot decoder fills */
preset_t FORMANT_PRESETS[PRESET_N_FORMANT_PRESETS];     /* (FASE 1/8) the factory library, decoded in place at boot
                                        * (engines.c presets_pack_init, from the pack
                                        * tools/gen_preset_pack.py builds out of the table above) */
#endif

static const param_desc_t FORMANT_CH[3] = {
    {"F3+", F_PCTINV, 0, 127, 127, 0}, {"ARTIC", F_PCTINV, 0, 127, 127, 0},
    {"NASAL", F_PCT, 0, 127, 0, 0},
};

static const engine_t ENG_FORMANT = {
    .name = "VOICE",
    .page_title = {"VOWL", "TONE", "CHAR"},
    .edit = {
        {"VOWEL", F_INT, 0, 127, 0, 0},
        {"VOWEL2", F_INT, 0, 127, 64, 0},
        {"TALK", F_INT, -127, 127, 0, 0},           /* (FASE 6) it keeps a time unit's rate table; the sign picks the
                                                     * curve, so a stored value 0..127 sounds exactly as it did */
        {"SHIFT", F_SEMI, -12, 12, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0},
        {"BREATH", F_PCT, 0, 127, 10, 0},
        {"Q", F_PCT, 0, 127, 64, 0},
        {"RAND", F_PCT, 0, 127, 0, 0},
    },
    .presets = FORMANT_PRESETS,
    .npresets = NELEM(FORMANT_PRESETS),
    .ch = FORMANT_CH,
    .ch_n = 3,
    .note_on = formant_note_on,
    .render = formant_render,
    .knob = {P_E0, P_E4, P_E5, P_E2},
    .poly = 4,
};
