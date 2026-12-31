/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ADDITIVE: a real additive engine, eight partials per voice, each with its own phase and its own
 * spectral envelope. QG-1 1.2.6.
 *
 * The eight engines before it are all "one oscillator, shaped": ANALOG and PHASE filter or wrap a
 * waveform, FM6 and WAVETABLE build the spectrum out of one phase, WHEEL is additive but fixed to the
 * nine tonewheel footages of an organ. This one sums eight sines whose harmonic numbers, amplitudes and
 * decay are the sound:
 *
 *   SPECTR (E0)    SPECTRUM: where the eight amplitudes sit on a road of eight profiles (ORGAN, SAW, SQUARE,
 *                  BELL, GLASS, REED, HOLLOW, METAL), interpolated per block like WAVETABLE's MORPH,
 *                  so the matrix's E1 and an LFO sweep the timbre instead of switching it. The
 *                  profiles themselves are 64 B of flash: eight harmonics, one byte each.
 *   TILT     (E1)  scales each partial by harmonic number (dark at 0, bright at 127): partial k
 *                  gets 1 + (TILT - 64) * k / 2 %-ish, clamped, so a sweep is continuous.
 *   DECAY    (E2)  spectral decay: partial k's amplitude falls by DECAY * k per block, so the upper
 *                  partials die first (the way a struck body does) while the fundamental holds.
 *                  This is what a filtered noise burst cannot do: it is per partial, not per voice.
 *   STRETCH  (E3)  inharmonicity: partial k is k * (1 + STRETCH * (k^2 - 1) / 8128), up to ~1.5x at
 *                  the eighth when fully stretched, so the same spectrum turns from organ to bell.
 *   CUT / RES / DRIVE / SUB: the same 2-pole filter, soft drive and octave-down sine as WAVETABLE and
 *                  ANALOG, so a sound from here sits in the same mix as the others.
 *
 * Partial amplitudes are the profile's, tilted and normalised to a total of 32767 (Q15), once per
 * block and part (add_block); each voice carries the eight phases (32 B) and the eight decay counters
 * (16 B) keyed by its pool slot, as WHEEL does. A partial whose gain is 0 costs one phase addition and
 * no table read, so a bell that has decayed to its fundamental costs 1/8 of its attack.
 *
 * Band limit: a partial is faded out between ~4.5 and 6 kHz and not rendered above it, rather than
 * folded down an octave (the tonewheel organ's trick): a folded partial would sit between the
 * harmonics, and this engine's whole point is that its spectrum is exactly its partials.
 *
 * Cost: per sample, eight table reads and multiply-adds (fewer once the top partials have decayed)
 * plus one 2-pole filter and a DC blocker; the profile, tilt, decay and stretch run once per block.
 * Measurement: tests/eng_bench (host x86-64, read with the other nine), tests/additive_test.c. */
#define AD_NP 8
#define AD_LO 438304000u          /* ~4.5 kHz: from here up a partial is faded out (band limiting) */
#define AD_HI 584366000u          /* ~6 kHz: at and above it a partial is not rendered at all */

/* the eight profiles, one byte per harmonic, in the order SPECTRUM walks them. Each is a family the
 * other engines cannot make on their own: odd-only drawbars, a 1/k saw, a 1/k odd square, an
 * inharmonic bell (with STRETCH), a bright glass, a formant reed, a hollow third, a metal cluster. */
static const uint8_t AD_PROF[AD_NP][AD_NP] = {
    {127, 0, 66, 0, 34, 0, 18, 0},        /* ORGAN */
    {127, 64, 42, 32, 25, 21, 18, 16},    /* SAW */
    {127, 0, 42, 0, 25, 0, 18, 0},        /* SQUARE */
    {127, 0, 26, 0, 62, 34, 0, 46},       /* BELL */
    {127, 18, 48, 74, 92, 60, 34, 22},    /* GLASS */
    {127, 40, 88, 30, 64, 20, 38, 12},    /* REED */
    {127, 0, 96, 0, 0, 0, 22, 0},         /* HOLLOW */
    {127, 96, 74, 110, 52, 88, 40, 66},   /* METAL */
};

typedef struct {                  /* per part, once per block (add_block) */
    int32_t g[AD_NP];             /* the partial gains, Q15, normalised to 32767 in total */
    uint32_t eph;                 /* (CHARACTER) EVOLVE: the slow sine that walks the spectrum */
} ad_trk_t;

/* (ETAPA 8) the walked spectrum: add_block() and the page both call it (the block's own maths, below) */
int32_t ad_motion(const track_t *t, int32_t *g);

typedef struct {                  /* per voice, keyed by pool slot (as WHEEL's drw_v): 68 B */
    uint32_t ph[AD_NP];           /* 32 B: one phase a partial (STRETCH makes them inharmonic) */
    uint16_t dk[AD_NP];           /* 16 B: the decay left, Q16 (65535 = the profile as SPECTRUM has it) */
    int16_t gp[AD_NP];            /* 16 B: each partial's gain at the end of the last block (ramp start) */
    uint32_t sub;                 /* .. the octave-down sine (SUB) */
} ad_vc_t;

static ad_trk_t ad_t[NPART];
/* one entry per pool slot: it follows the voice. (FASE 1 2026-11-25) in the slot's engine arena (core.h):
 * WHEEL and NOISE never own the same slot at once, and voice.c clears it when another engine takes it. */
_Static_assert(sizeof(ad_vc_t) <= SLOT_ARENA_BYTES, "the ADDITIVE voice state outgrew the slot's engine arena");
_Static_assert(_Alignof(ad_vc_t) <= 4, "slot_arena_t is 4-aligned; ADDITIVE needs no 8-byte alignment");
#define ad_slot(vi) ((ad_vc_t *)slot_arena_at(vi))


/* (FASE 3) THE RULE PROFILE, generated, never stored. Two generations of an eight-cell rule of our own (a
 * left/right/step XOR family, in the spirit of the elementary automata, not one of their tables) seeded by the
 * part and SPECTR, then each harmonic reads three cells: the sound is a family of metallic, hollow or noisy
 * spectra that costs 10 operations a block and no flash or RAM at all. RULE (CHARACTER 2, 0 = off) blends it
 * with the profile road; at 0 nothing is added, so every existing sound renders bit for bit as before. */
static uint32_t ad_rule_row(uint32_t seed)
{
    uint32_t row = (seed | 1u) & 0xFFu, g;
    for (g = 0; g < 2u; g++)
        row = ((row << 1) ^ (row >> 1) ^ (row >> 3) ^ (row >> 6)) & 0xFFu;
    return row;
}
static int32_t ad_rule_amp(uint32_t row, uint32_t k)
{
    uint32_t a = (row >> k) & 1u, b = (row >> ((k + 1u) & 7u)) & 1u, c = (row >> ((k + 5u) & 7u)) & 1u;
    return 24 + (int32_t)a * 58 + (int32_t)b * 28 + (int32_t)c * 17;   /* 24 .. 127, one byte's worth */
}

/* the eight gains SPECTRUM, TILT, RULE and DRAW make for partial position `pr` (0..889), normalised to 32767:
 * add_block's maths, once, so the page (ui_graph.c ag_gains) and the sound cannot disagree */
static void ad_shape(const int16_t *p, uint32_t part, int32_t pr, int32_t *g)
{
    int32_t tilt = p[P_E1] - 64, sc[AD_NP], sum = 0;
    int32_t ra = xamt(p, 1), row = ra ? (int32_t)ad_rule_row((uint32_t)p[P_E0] * 8u + part) : 0;
    uint32_t f0, f1, k, scale;
    int32_t fx;
    f0 = (uint32_t)(pr / 127);
    f1 = f0 + 1u < AD_NP ? f0 + 1u : f0;
    fx = (pr % 127) * 256 / 127;                          /* Q8 between the two profiles */
    for (k = 0; k < AD_NP; k++) {
        int32_t a = AD_PROF[f0][k] * 258, b = AD_PROF[f1][k] * 258;   /* 0..32766, Q15 */
        int32_t v = a + (((b - a) * fx) >> 8);
        if (tilt) {                                   /* the tilt: partial k a factor (1 + tilt * k / 32) */
            int32_t q = 1024 + tilt * (int32_t)(k + 1u) * 16;
            v = (v * (q < 96 ? 96 : q > 8192 ? 8192 : q)) >> 10;
        }
        if (ra)                                       /* (FASE 3) RULE: the generated profile, blended in. The
                                                       * blend stays 127-scaled and the normalisation below
                                                       * divides it out, so nothing here needs a divide */
            v = v * (127 - ra) + ad_rule_amp((uint32_t)row, k) * 258 * ra;
        sc[k] = v;
        sum += v;
    }
    /* normalised to a total of 32767 (Q15): a spectrum's level does not jump when SPECTRUM moves, and
     * one partial alone is as loud as eight */
    scale = sum > 0 ? (32767u << 8) / (uint32_t)sum : 0u;
    for (k = 0; k < AD_NP; k++) {                     /* (FASE 3) DRAW: harmonic k's own level. 127 is the
                                                       * untouched path, bit for bit; the others use 258/32768
                                                       * for 1/127 (0.006 % of a step, no divide per partial) */
        int32_t lv = clamp(p[P_LN0 + k], 0, 127), v = (int32_t)(((uint32_t)sc[k] * scale) >> 8);
        g[k] = lv == 127 ? v : (v * lv * 258 + 16384) >> 15;
    }
}

/* once per block and part: where the morph falls between two profiles, the tilt, and the eight gains
 * normalised to 32767. Nothing here runs per sample. */
static void add_block(track_t *t)
{
    ad_trk_t *T = &ad_t[trk_index(t)];
    if (xamt(t->p, 0))                                    /* (CHARACTER) EVOLVE: SPECTRUM drifts, slowly */
        T->eph += 0x00200000u;                            /* ~1.4 s a cycle */
    /* (ETAPA 8) one law, not two: ad_motion is the walk plus ad_shape, and the block and the page both run it */
    (void)ad_motion(t, T->g);
}

/* (v3.3.40) ad_gains() IS GONE, AND THE ELF HAD ALREADY LET IT GO. It was "the eight gains at SPECTRUM's own
 * place, without EVOLVE's walk", written for the page that drew a still spectrum; when the page moved to
 * ad_motion() (below) it kept the place the block is playing, and nothing called ad_gains any more. The AC791N
 * link discarded it, so engine_size attributed 12 symbols to ADDTV while the source still declared 13, and the
 * symbol it was missing was this one. Removing the definition recovers no byte -- the linker had already dropped
 * it -- and it is what lets "each engine claims exactly its own bytes" stay true on both sides.
 */
/* (ETAPA 8) SPECTRAL MOTION: THE EIGHT GAINS THE BLOCK IS PLAYING, EVOLVE's walk included.
 *
 * ad_gains() answers for SPECTRUM alone, which is what a still page needed; with EVOLVE anywhere below 127 the
 * spectrum drifts, add_block moves the profile each block, and the page kept drawing the place the knob names
 * while the voices played another one -- the page was a still of the sound, not the sound. This runs the same
 * arithmetic add_block does -- the walk on the engine's own phase (ad_t[].eph, state that already exists) and
 * then ad_shape, the block's own maths -- so there is no second copy of any law, no FFT, no buffer and no state
 * beyond what the engine already keeps. It returns the walked place in the units ad_shape takes, 0..889.
 *
 * Read-only and cheap by construction: it runs once per frame on the drawing core, not per sample, and it
 * touches nothing the audio ISR writes except reading eph. */
int32_t ad_motion(const track_t *t, int32_t *g)
{
    uint32_t part = trk_index(t);
    const int16_t *p = t->p;
    int32_t pr = clamp(p[P_E0], 0, 127) * (AD_NP - 1);
    int32_t ev = xamt(p, 0);
    if (ev)                                            /* add_block's own line, on the live phase */
        pr = clamp(pr + ((sine_i(ad_t[part].eph) * ev) >> 14), 0, 127 * (AD_NP - 1));
    ad_shape(p, part, pr, g);
    return pr;
}
/* (FASE 4/9) LIVE STATE FOR THE PAGE: the partial phases and the decay left of the first sounding voice of the
 * part -- the two numbers add_render runs. ph[k] is the phase of one cycle in 0..255; dk[k] the decay left in
 * 0..127 (127: the strike, the profile as SPECTR has it). Returns the voice's note, or -1 with the part silent. */
int32_t ad_live(const track_t *t, int32_t *ph, int32_t *dk)
{
    uint32_t i, k;
    for (i = 0; i < NVOICE; i++) {
        const ad_vc_t *V;
        if (t->vidx[i] == VDEAD || !V(t, i).active)
            continue;
        V = ad_slot(t->vidx[i]);
        for (k = 0; k < AD_NP; k++) {
            ph[k] = (int32_t)(V->ph[k] >> 24);
            dk[k] = (int32_t)(V->dk[k] >> 9);
        }
        return V(t, i).note;
    }
    return -1;
}
/* its redraw signature: the phases at three bits and the decay left at four, 0 when the part is silent */
uint32_t ad_live_sig(const track_t *t)
{
    int32_t ph[AD_NP], dk[AD_NP];
    uint32_t k, h = 0;
    if (ad_live(t, ph, dk) < 0)
        return 0;
    for (k = 0; k < AD_NP; k++)
        h = (h ^ ((uint32_t)(ph[k] >> 5) | (uint32_t)(dk[k] >> 4) << 8)) * 16777619u;
    return h;
}

static void add_note_on(track_t *t, voice_t *v)
{
    ad_vc_t *V = ad_slot(VSLOT(v));
    uint32_t k;
    (void)t;
    for (k = 0; k < AD_NP; k++) {
        V->ph[k] = 0;                                 /* every partial starts at the cycle's start */
        V->dk[k] = 65535;
        V->gp[k] = 0;
    }
    V->sub = 0;
}

static __attribute__((noinline)) void add_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const ad_trk_t *T = &ad_t[trk_index(t)];
    ad_vc_t *V = ad_slot(VSLOT(v));
    const int16_t *p = t->p;
    int32_t acc[CTL], ic1 = v->s[0], ic2 = v->s[1], dcx = v->s[2], dcy = v->s[3];
    int32_t cut = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) * 4);
    int32_t drv = p[P_E6], drive = 32768 + drv * 512;
    int32_t sub = p[P_E7] * 258, stretch = clamp(p[P_E3], 0, 127), dec = clamp(p[P_E2], 0, 127);
    uint32_t i, k, sph = V->sub;
    tsvf_t flt;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    tsvf_coef(&flt, cut, p[P_E5]);
    for (k = 0; k < AD_NP; k++) {
        uint32_t inc = m->inc, ph = V->ph[k];
        uint32_t d = V->dk[k];
        int32_t g1, g0;
        /* the harmonic number: k + 1, stretched up as STRETCH asks (k^2 - 1 grows faster than k, so the
         * upper partials go sharp together, a bell's signature) */
        if (k) {
            /* (k + 1) times the note, stretched: rq is that harmonic number in 1/1024ths, plus up to
             * ~0.5 of it more by the eighth partial at STRETCH 127 */
            uint32_t rq = (k + 1u) * 1024u +
                          (uint32_t)(((uint32_t)(k + 1u) * (k + 1u) - 1u) * (uint32_t)stretch * 48u) / 127u;
            inc = (uint32_t)(((uint64_t)inc * rq) >> 10);    /* rq / 1024: 1 .. 8.5 */
        }
        /* the decay: the fundamental (k = 0) never decays, and harmonic k + 1 loses DECAY * k / 4 of
         * 32768 per block, so the upper partials die first while the fundamental holds. At DECAY 127 the
         * eighth is down ~70 dB in a second; at 0 nothing decays (an organ). Measured in
         * tests/additive_test: at DECAY 90, harmonic 4 at -27.6 dB and harmonic 1 at -0.1 dB after 0.8 s. */
        d -= (d * (uint32_t)((dec * (int32_t)k) >> 2)) >> 15;   /* (DECAY * k / 4) / 32768 a block */
        V->dk[k] = (uint16_t)d;
        g1 = mulq15(T->g[k], (int32_t)(d >> 1));       /* Q15: the profile times the decay left */
        /* band limiting: a partial between 4.5 and 6 kHz fades out (the slope, once a block), and one
         * above 6 kHz is not rendered. Folding it down an octave, as the tonewheel organ's top does,
         * would put it between the harmonics: this engine sums sines, so it can simply stop in time. */
        if (inc >= AD_HI)
            g1 = 0;
        else if (inc > AD_LO)
            g1 = (int32_t)(((uint32_t)g1 * ((AD_HI - inc) >> 19)) / 280u);
        g0 = V->gp[k];                                 /* the block's first sample: the last block's */
        V->gp[k] = (int16_t)g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (SINE[ph >> 22] * g1) >> 15;
            }
        } else {                                      /* a gain ramp over the block: no step at its edge */
            int32_t gq = g0 * 32, dg = g1 - g0;   /* (FASE 3/9) a negative g0 shifted left is UB in C; * 32 is
                                                   * the same bits the compiler makes of the shift */
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (SINE[ph >> 22] * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    if (sub) {                                        /* SUB: a sine an octave down */
        uint32_t inc = m->inc >> 1;
        for (i = 0; i < n; i++) {
            sph += inc;
            acc[i] += (SINE[sph >> 22] * sub) >> 15;
        }
    }
    V->sub = sph;
    for (i = 0; i < n; i++) {
        int32_t s = acc[i];
        if (drv)
            s = softclip(((s >> 2) * (drive >> 2)) >> 11);
        s = soft_knee(tsvf_lp(&flt, s >> 1, &ic1, &ic2), 16000) * 2;
        {                                             /* the DC blocker (~5 Hz), rounded as WAVETABLE's */
            int32_t y = s - dcx + dc_pole(dcy);
            dcx = s;
            dcy = y;
            s = y;
        }
        out[i] += voice_amp(s, m, i);
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = dcx;
    v->s[3] = dcy;
}

#ifdef QG_PRESET_SOURCE
static const preset_t AD_PRESETS[] = {
    /* name, {SPECTRUM, TILT, DECAY, STRETCH, CUT, RES, DRIVE, SUB}, {A D S R}, fenv, mono */
    {0, {0, 64, 0, 0, 108, 10, 0, 0}, {0, 64, 127, 45}, 0, 0, FX(0, 26, 8, 28), PAT(5),
     {XP(P_LRATE, 18), XP(P_LWAVE, 1), XP(P_LD_AMP, 6), XP(P_LSHP, 20), XP(P_LSHP, 20)}},
    {12, {55, 78, 78, 42, 118, 14, 0, 0}, {0, 72, 24, 66}, 8, 0, FX(0, 30, 26, 62), PAT(3),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 14), XP(P_LEVEL, 118), XP(P_HARM, 24), XP(P_HARM, 24)}},
    {23, {44, 90, 56, 20, 110, 26, 22, 28}, {0, 76, 0, 40}, 18, 0, FX(8, 20, 40, 34), PAT(3),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 22), XP(P_ELOOP, 2), XP(P_ELOOP, 2)}},
    {37, {14, 54, 8, 12, 82, 24, 4, 12}, {52, 88, 120, 92}, 0, 0, FX(0, 52, 32, 84), PAT(5),
     {XP(P_LRATE, 11), XP(P_LWAVE, 6), XP(P_M1SRC, 1), XP(P_M1DST, 12), XP(P_M1AMT, 30), XP(P_LD_FLT, 14)}},
    {50, {24, 66, 58, 0, 100, 8, 2, 0}, {0, 66, 40, 44}, 20, 0, FX(0, 16, 22, 32), PAT(3),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 16), XP(P_HARM, 12), XP(P_HARM, 12)}},
    {58, {62, 40, 48, 96, 92, 18, 10, 24}, {0, 84, 12, 96}, 6, 0, FX(6, 34, 30, 88), PAT(7),
     {XP(P_LRATE, -1), XP(P_LWAVE, 6), XP(P_LD_FLT, 16), XP(P_HARM, -20), XP(P_HARM, -20)}},
    {68, {1, 44, 26, 0, 58, 30, 26, 92}, {0, 58, 112, 30}, 0, 1, FX(22, 0, 0, 8), PAT(2),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 20), XP(P_HARM, 8), XP(P_HARM, 8)}},
    {82, {127, 96, 64, 74, 114, 40, 40, 26}, {2, 70, 30, 58}, 22, 0, FX(24, 12, 28, 44), PAT(1),
     {XP(P_LRATE, 44), XP(P_LWAVE, 4), XP(P_M1SRC, 7), XP(P_M1DST, 3), XP(P_M1AMT, 10), XP(P_HARM, 26)}},
    /* (1.3.4) the two sounds the bank asked for: odd partials through a soft knee make a reed a reed (SPECTR low,
     * TILT up), and STRETCH holds a choir's partials apart while the slow LFO opens its filter */
    {96, {8, 92, 20, 30, 76, 44, 18, 20}, {18, 80, 100, 50}, 35, 1, FX(0, 18, 24, 30), PAT(6),
     {XP(P_LRATE, 26), XP(P_LWAVE, 1), XP(P_LD_FLT, 10), XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 12)}},
    {106, {26, 30, 10, 74, 96, 12, 0, 0}, {70, 92, 116, 96}, -20, 0, FX(0, 58, 36, 80), PAT(4),
     {XP(P_LRATE, 6), XP(P_LWAVE, 6), XP(P_LD_AMP, 8), XP(P_M1SRC, 1), XP(P_M1DST, 12), XP(P_M1AMT, 26)}},
    /* (FASE 3) the two new roads: RULE's generated spectrum, and DRAW's own partial levels (the preset sets
     * the first four: the other four stay where the track has them, DRAW is a per-track control) */
    {116, {120, 92, 72, 60, 112, 36, 34, 24}, {2, 72, 26, 56}, 20, 0, FX(22, 12, 26, 42), PAT(1),
     {XP(P_X1, 22), XP(P_LRATE, 40), XP(P_LWAVE, 4), XP(P_M1SRC, 7), XP(P_M1DST, 3), XP(P_M1AMT, 10)}},
    {127, {12, 40, 16, 0, 84, 8, 4, 30}, {0, 64, 127, 20}, 0, 0, FX(0, 34, 18, 30), PAT(5),
     {XP(P_LN0, 127), XP(P_LN1, 90), XP(P_LN2, 64), XP(P_LN3, 40), XP(P_LRATE, 12), XP(P_LD_AMP, 6)}},
    /* (v2.29.0) THE SHALLOWEST ENGINE GETS TWO ROADS IT DID NOT HAVE. Twelve sounds, all of them bells and keys:
     * nothing used STRETCH past 74 or DRIVE past 40. SILT BOWL pulls the partials apart (STRETCH 112, TILT 104,
     * low RES) so no pitch centre is left -- a struck bowl of silt -- and IRON HYMN is the opposite corner: a
     * driven, sub-heavy mono reed (DRIVE 84, SUB 74) that the bank could not make before. */
    {3162, {30, 104, 86, 112, 96, 26, 6, 14}, {64, 82, 122, 104}, 10, 0, FX(0, 22, 30, 86), PAT(5),
     {XP(P_LRATE, 7), XP(P_LWAVE, 6), XP(P_LD_FLT, 14), XP(P_HARM, 10)}},  /* SILT BOWL */
    {3172, {6, 34, 38, 8, 92, 30, 84, 74}, {0, 88, 26, 48}, 16, 1, FX(34, 0, 14, 26), PAT(1),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 18), XP(P_LEVEL, 122)}},  /* IRON HYMN */

    /* (FASE 7) THREE CORNERS THE ADDITIVE BANK DID NOT HAVE. The 14 sounds left SPECTR under 30 only for the two
     * basses and never pushed STRETCH past 112 with a high CUT: ODD COLUMN is the odd-partial column (SPECTR 118,
     * TILT 84, no DRIVE), FURNACE REED is the driven reed (DRIVE 84 with SUB 40 and a tight RES 52), and DEEP
     * LATTICE holds the partials far apart (STRETCH 122) over a full SUB so the low end has a body the gongs and
     * the bowls never use. */
    {3182, {118, 84, 42, 108, 112, 26, 0, 0}, {6, 74, 96, 70}, 0, 0, FX(0, 30, 26, 62), PAT(5),
     {XP(P_LRATE, 14), XP(P_LWAVE, 1), XP(P_LD_FLT, 12), XP(P_M1SRC, 1), XP(P_M1DST, 12), XP(P_M1AMT, 20)}},  /* ODD COLUMN */
    {3193, {24, 96, 26, 44, 74, 52, 84, 40}, {0, 86, 20, 44}, 16, 1, FX(32, 0, 12, 24), PAT(1),
     {XP(P_M1SRC, 3), XP(P_M1DST, 2), XP(P_M1AMT, 18), XP(P_LEVEL, 122)}},  /* FURNACE REED */
    {3206, {58, 22, 104, 122, 118, 10, 0, 102}, {80, 92, 120, 110}, 0, 0, FX(0, 44, 30, 92), PAT(7),
     {XP(P_LRATE, 8), XP(P_LWAVE, 6), XP(P_LD_FLT, 14), XP(P_HARM, -12)}},  /* DEEP LATTICE */
};
#else
#include "preset_counts.h"   /* (FASE 1/8) PRESET_N_AD_PRESETS: the size of the .bss array the boot decoder fills */
uint16_t AD_PRESETS[PRESET_N_AD_PRESETS];   /* (3.3.3) the name offsets: each record is decoded on
                                          * demand by preset_take() (engines.c), not kept decoded */
#endif

static const param_desc_t AD_CH[2] = {
    { PL_EVOLVE, F_PCT, 0, 127, 127, PN_NONE},            /* (CHARACTER) a slow walk of SPECTRUM, inverted as the
                                                      * first two slots are: 127 still, down from there drifts */
    { PL_RULE, F_PCTINV, 0, 127, 127, PN_NONE},           /* (FASE 3) the generated profile blended in: 127 off */
};

static const engine_t ENG_ADDITIVE = {
    .name = "ADDTV",                                 /* six characters: the engine field fits six */
    .page_title = {"PARTIAL", "TONE", "CHAR"},
    .edit = {
        { PL_SPECTR, F_PCT, 0, 127, 0, PN_NONE},          /* MD_E1: the matrix's first engine destination */
        { PL_TILT, F_PCT, 0, 127, 64, PN_NONE},
        { PL_DECAY, F_PCT, 0, 127, 0, PN_NONE},
        { PL_STRETCH, F_PCT, 0, 127, 0, PN_NONE},
        { PL_CUT, F_PCT, 0, 127, 110, PN_NONE},
        { PL_RES, F_PCT, 0, 127, 8, PN_NONE},
        { PL_DRIVE, F_PCT, 0, 127, 0, PN_NONE},
        { PL_SUB, F_PCT, 0, 127, 0, PN_NONE},
    },
    .presets = AD_PRESETS,
    .npresets = NELEM(AD_PRESETS),
    .ch = AD_CH,
    .ch_n = 2,
    .note_on = add_note_on,
    .render = add_render,
    .knob = {P_E0, P_E1, P_E4, P_E7},
    .block = add_block,
    .keep = 0x0f,                                    /* the filter's and the blocker's state */
};
