/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * JIANT (FELUCCA TONIC): DRUM-X, after the idea of Sonic Charge's Microtonic (a tuned oscillator with a pitch
 * envelope and FM, a filtered noise generator, their envelopes, two patches and a MORPH between them), built anew
 * small and in fixed point for the FM-1. */
/* A DRUM-X sound (a lane of a kit) is dx_lane_t, 11 bytes: the mode and five values for each of its patches A and B:
 *   PITCH  the oscillator, MIDI 24..119 (33 Hz .. 7.9 kHz), 3/4 semitone a step
 *   PMOD   the pitch envelope: up to +4 octaves at the hit, falling with a sixth of the decay's tau (1..40 ms)
 *   DECAY  the amplitude's tau, 3 ms .. 1.5 s (exponential)
 *   NOISE  the mix: 0 the oscillator only .. 127 the noise only
 *   COLOR  the oscillator's FM index (SINE: its drive) and the noise filter's cutoff (30 Hz .. 16 kHz)
 * The mode: the oscillator (SINE, FM at 1:1, METAL at 1:1.47, BELL at 1:2.76), the noise filter (LP, BP, HP), the
 * noise's envelope (as the oscillator's, or SNAP: a quarter of its tau); (JIANT 0.4, the mode's free bits 5..7) the
 * pitch modulation, as Microtonic's: DECAY (the envelope above), LONG (its tau half the decay's, up to 250 ms: the
 * 808 boom), NOISE (a random pitch each block, scaled by the envelope: glitch, grit), SINE (a sine at 1/8 of the
 * pitch, scaled by the envelope: wobble, laser); and DRIVE (the oscillator x3 into a soft clip: dense kicks, fat toms).
 * MORPH (0 A .. 127 B) mixes the two patches value by value, read every block: it may move while a hit rings.
 * Envelopes per block (Q30 values, Q16 factors, dv_kb), ramped linearly inside it; the pitch ramps too. A hit
 * that has rung out (-84 dB) stops computing (live 0) and writes zeros. Only 32-bit products.
 * (1.0-GW) A sound's MODEL (dx_mdl): CLASSIC, the above; SNARE and CLAP, a produced trap snare / clap built at full
 * rate (dx_run_sn: a tuned body, a click, two noise bands, a held envelope, a 2x clipper; fitted to producer one-shots). */
enum { DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_RIM, DV_BELL, DV_NLANE };   /* the kit's lanes */
enum { DXW_SINE, DXW_FM, DXW_METAL, DXW_BELL };
enum { DXF_LP, DXF_BP, DXF_HP };
#define DX_MODE(w, f, snap) ((uint8_t)((w) | (f) << 2 | (snap) << 4))
enum { DXM_DECAY, DXM_LONG, DXM_NOISE, DXM_SINE };       /* (JIANT 0.4) the pitch modulation: mode bits 5..6 */
#define DX_DRIVE 0x80u                                   /* .. the oscillator driven: bit 7 */
enum { DXP_PITCH, DXP_PMOD, DXP_DECAY, DXP_NOISE, DXP_COLOR, DXP_N };
typedef struct {
    uint8_t mode;
    uint8_t a[DXP_N], b[DXP_N];                          /* 0..127 */
} dx_lane_t;
typedef struct {                                         /* a hit */
    uint32_t ph, ph2, inc;                               /* the phases; the last block's end increment */
    int32_t ea, en, ep;                                  /* amplitude, noise (Q30), pitch (Q15) envelopes */
    int32_t ic1, ic2, rng;                               /* the noise filter's state, the noise */
    int32_t mo;                                          /* WARP: the modulator's last output (its feedback) */
    uint32_t ph3;                                        /* (JIANT 0.4) the SINE pitch modulation's phase */
    int32_t lp;                                          /* (JIANT 0.5) the output's one-pole low-pass state */
    int32_t hl;                                          /* (0.6.17) the last half-rate sample (dx_run's upsampling) */
    int32_t b1, b2;                                      /* (0.6.36) TONE's band-pass state */
    uint32_t ph4;                                        /* (0.6.49) LAYER's oscillator phase */
    uint8_t live, trig, choke;
    int32_t ck, chp, t1, t2, dc, xo, es;                 /* (1.0-GW) SNARE / CLAP: the click's envelope and high-pass,
                                                          * the top's low-pass, the DC cut, the last sample clipped, the octave below's envelope */
    uint8_t age, gap;                                    /* .. the blocks since the hit, CLAP's strikes' spacing */
} dx_voice_t;

/* the oscillator's modulator ratios (Q12), by wave */
static const uint16_t DX_RATIO[4] = {4096, 4096, 6021, 11305};

/* 2^(x / 4096), 0 <= x < 16 * 4096, Q16 (a cubic for the fraction: within 0.01 %) */
static uint32_t dv_exp2(uint32_t x)
{
    uint32_t f = x & 4095u, m;
    m = 65536u + ((f * (45594u + ((f * (14851u + ((f * 5092u) >> 12))) >> 12))) >> 12);
    return m << (x >> 12);
}
/* tau (us) -> per-block decay, Q16: e^(-CTL / (tau fs)), to the fourth order */
static uint32_t dv_kb(uint32_t us)
{
    uint32_t x = 47554467u / (us | 1u), x2, x3, x4, k;
    if (x > 46000u)
        x = 46000u;
    x2 = (x * x) >> 16;
    x3 = (x2 * x) >> 16;
    x4 = (x3 * x) >> 16;
    k = 65536u - x + (x2 >> 1) - x3 / 6u + x4 / 24u;
    return k > 65535u ? 65535u : k;
}
/* (FASE 5/10 2026-12-29) THE CONSTANTS dv_kb() IS CALLED WITH, EVALUATED ONCE. `dv_kb` is a division and a fourth
 * order series: cheap to write, not to run. Every block of a ringing hit asked it the same five or six questions --
 * a choked hit's 1.5 ms, a SNAP lane's 3 ms and 3.5 ms, the octave below's 10 ms and the pitch envelope's 4 ms --
 * and the answer cannot change: the argument is a literal. They are literals now, and `drumx_test` checks each one
 * against `dv_kb()` so the two can never drift apart. The chart of what remains is a measurement: `tests/drum_bench`
 * (HOST x86-64) before and after, in `docs/FASE5_DSP_2026-12-29.md`. */
enum { DV_K1500 = 40428u, DV_K2500 = 49033u, DV_K3000 = 51460u, DV_K3500 = 53268u,
       DV_K4000 = 54665u, DV_K10000 = 60950u };

static void dx_trigger(dx_voice_t *v) { v->trig = 1; v->choke = 0; }
static void dx_choke(dx_voice_t *v) { if (v->live) v->choke = 1; }

/* a decay value (0..127) -> its tau in us: 3 ms x 2^(9 d / 127) */
static uint32_t dx_tau(uint32_t d) { return ((dv_exp2(d * 9u * 4096u / 127u) >> 8) * 3000u) >> 8; }

/* (0.6.49) LAYER's oscillator: a triangle (no table, a few operations; its odd partials add to the clang) */

/* (0.6.49) the oscillator's loop with LAYER (dx_run's FM ENV / FEEDBK loop and a triangle at sqrt 2 of it, frequency
 * modulated by it, its index up as LAYER's square; up to ~70 % of the mix): a function of its own (dx_run's loops as
 * they were) */
static __attribute__((noinline)) void dx_layer(dx_voice_t *v, int32_t *y, uint32_t n, uint32_t *php, uint32_t *ph2p,
                                               int32_t *op, int32_t inc, int32_t dinc, int32_t ga, int32_t dga, int32_t ix,
                                               int32_t dix, uint32_t ratio, int32_t fbk, int32_t lay)
{
    uint32_t i, ph = *php, ph2 = *ph2p, ph4 = v->ph4;
    int32_t o = *op, lx = lay * lay * 600, lm = lay * 3;
    if (ix || dix)
        for (i = 0; i < n; i++, inc += dinc, ga += dga, ix += dix) {
            int32_t o2;
            o = sine_i(ph + (uint32_t)(sine_i(ph2) * ix) * 512u + (uint32_t)(o * fbk));
            o2 = osc_tri(ph4 + (uint32_t)o * (uint32_t)lx);   /* (v1.5.16) the wrap is unsigned on purpose: the
                                                                   * product overflows int32, and that is undefined */
            y[i] = mulq15(o + (((o2 - o) * lm) >> 6), ga >> 8);
            ph += (uint32_t)inc << 4;
            ph2 += ((uint32_t)inc >> 8) * ratio;
            ph4 += ((uint32_t)inc >> 6) * 1448u;         /* (x 22.6: x 16 the step, sqrt 2) */
        }
    else                                                 /* (no FM on it: the modulator not run) */
        for (i = 0; i < n; i++, inc += dinc, ga += dga) {
            int32_t o2;
            o = sine_i(ph + (uint32_t)(o * fbk));
            o2 = osc_tri(ph4 + (uint32_t)o * (uint32_t)lx);   /* (v1.5.16) the wrap is unsigned on purpose: the
                                                                   * product overflows int32, and that is undefined */
            y[i] = mulq15(o + (((o2 - o) * lm) >> 6), ga >> 8);
            ph += (uint32_t)inc << 4;
            ph4 += ((uint32_t)inc >> 6) * 1448u;
        }
    *php = ph;
    *ph2p = ph2;
    *op = o;
    v->ph4 = ph4;
}

/* one block of lane L's hit v into y (n <= CTL): Q15, peaks near full scale. morph 0..127; tune16 1/16 semitones;
 * dofs / cofs / nofs move DECAY / COLOR / NOISE (-64..63). warp (DRUM's FOLD since JIANT 0.5, was WARP, 0..127): the
 * oscillator through a wavefolder after its envelope, x1 .. x9 into three folds at +-T: the hit's loud start folds
 * into bright partials, its tail unfolds back to the plain wave (a West Coast drum); 0: the patch as it is.
 * fm (DRUM's FM ENV, JIANT 0.6.36; was FM, 0..127): how much FM the hit strikes with, its index following the pitch
 * envelope (1..40 ms) down to the lane's own: an attack's beater / click / metal edge, the tail as the kit has it
 * (the old FM, a fixed harmonic FM over the whole hit, muddied every sound). The oscillator and the noise each run their own loop (the wave and the
 * filter picked once a block), skipped when the mix leaves them out; gains and the pitch step per sample */
/* (JIANT 0.6.36) EDIT > TONE, the kit's (project.c keeps it in the kit's reserved byte 7: 0 in older projects, off):
 * low nibble BP, a band-pass on the metal sounds (the hats, the rim, the cowbell), 1..15 its centre ~1.5 .. 9 kHz;
 * high nibble FEEDBK, every sound's oscillator fed back into its own phase (1..15: warm, growl, grit, noise) */
static uint8_t dx_tone;
static dx_lane_t dx_kit[8];                              /* (defined below with the factory kit: the BP knows its lanes) */
/* (JIANT 0.6.49) EDIT > LAYER, each sound's (the kit's: project.c keeps it, FUNC's 'D' 'L' block; 0 before it): low
 * nibble LAYER, a second oscillator (a triangle) at sqrt 2 of the pitch (the most out of tune with it there is) frequency-modulated
 * by the first, more as it goes up (1..15: a metal edge .. a clang with no note: the sound melts into the rhythm and
 * stays out of the harmony); high nibble FEEDBK, the sound's own oscillator fed back (on top of TONE's, the kit's) */
#define DX_LAY_INIT {0, 6, 0, 9, 9, 0, 0, 11}            /* (the factory kit's: DX_LAY_DEF) */
static uint8_t dx_lay[8] = DX_LAY_INIT;
/* (1.0-GW) EDIT > SOUND 3 > MODE's last four (the section's kit: project.c, FUNC's 'D' 'X' block; 0 before it): each
 * sound's MODEL (bits 0..1: CLASSIC, SNARE, CLAP) and, on SNARE / CLAP, its CLIP (bits 2..5, 0..15: x1 .. x8.5 into the
 * clipper) */
enum { DXX_CLASSIC, DXX_SNARE, DXX_CLAP };
static uint8_t dx_mdl[8];
#define DXX_MODEL(x) ((uint32_t)(x) & 3u)
#define DXX_CLIP(x) (((uint32_t)(x) >> 2) & 15u)
#define DX_LAY_L(x) ((uint32_t)(x) & 15u)
#define DX_LAY_FB(x) ((uint32_t)(x) >> 4)
#define DX_TONE_BP(t) ((uint32_t)(t) & 15u)
#define DX_TONE_FB(t) ((uint32_t)(t) >> 4)
/* (1.0-GW) SNARE / CLAP, at full rate: a trap snare as producers make one (a tuned drum, a stick's click and the
 * snares' rattle, held and pushed into a clipper), fitted to producer one-shots. The patch's values as the sound's:
 *   PITCH  the body (a sine; an octave below it, an eighth of it), MIDI 24..119 as CLASSIC's
 *   PMOD   how far the body starts above it: 0..12 semitones, falling in ~4 ms (CLAP: its strikes' spread instead,
 *          ~3.6 .. 11.6 ms apart: tight .. wide; its body as it is)
 *   DECAY  the hold: 0..63 ms at full level, then the tails (SNAP: ~3 ms, gated; else a third / two thirds of the hold)
 *   NOISE  the body against the noise: 0 the body only .. 127 the noise only
 *   COLOR  the noise's band, 600 Hz .. 4.8 kHz (a second an octave up, a third of it), the top rolled off at 3.5x it
 * CLAP: the noise struck three times, PMOD apart (each hit its own spacing, up to 2 ms more), the first two short
 * (2.5 ms), the last held, then its tail. CLIP (dx_mdl): the sum x1 .. x8.5 into a cubic clipper at twice the rate (flat at full scale).
 * Envelopes per block (Q30), ramped inside it; the rest per sample. */
static __attribute__((noinline)) void dx_run_sn(const dx_lane_t *L, dx_voice_t *v, int32_t morph, int32_t tune16,
                                                int32_t dofs, int32_t cofs, int32_t nofs, uint32_t mdl, int32_t vel,
                                                int32_t *y, uint32_t n)
{
    int32_t q[DXP_N];
    uint32_t i, snap = (L->mode >> 4) & 1u, hold;
    uint32_t clap = DXX_MODEL(mdl) == DXX_CLAP, ph = v->ph, ph2 = v->ph2, kb, kn;
    int32_t p16, depth, inc, inc1, dinc;
    int32_t eb, en, eb1, en1, deb, den, es, es1, des, ck = v->ck, chp = v->chp, x, xo = v->xo, dc = v->dc, t1 = v->t1, t2 = v->t2;
    int32_t ic1 = v->ic1, ic2 = v->ic2, b1 = v->b1, b2 = v->b2, rng = v->rng, gb, gn, drv = 16 + (int32_t)DXX_CLIP(mdl) * 8;
    int32_t cf, ct;
    tsvf_t c1, c2, c3;
    if (!v->live && !v->trig) {
        for (i = 0; i < n; i++)
            y[i] = 0;
        return;
    }
    morph = clamp(morph, 0, 127);                         /* vel is 0..127: bounded once, in eng_drum.c's call block */                        /* (the patch's values as CLASSIC takes them) */
    /* (FASE 5/12 2026-12-29) AT THE ENDS OF MORPH, NO DIVISION AT ALL. This walks every one of the kit's parameters
     * and divides by 127 for each, once a block, for every lane sounding: on pi32v2 each of those is a software
     * division (the core has no divide unit). MORPH is 0 on most presets and 127 on the other end of the knob, and at
     * both ends the arithmetic below is exact with no division: 0 makes the difference zero, and 127/127 is the
     * difference itself, so `L->a + 0` and `L->a + (L->b - L->a)` ARE `L->a` and `L->b`, for any integer, with the
     * same round-toward-zero a division would give because there is nothing to round. The middle of the knob keeps
     * the division it always had. */
    if (morph == 0)
        for (i = 0; i < DXP_N; i++)
            q[i] = L->a[i];
    else if (morph == 127)
        for (i = 0; i < DXP_N; i++)
            q[i] = L->b[i];
    else
        for (i = 0; i < DXP_N; i++)
            q[i] = L->a[i] + ((L->b[i] - L->a[i]) * morph) / 127;
    q[DXP_DECAY] = clamp(q[DXP_DECAY] + dofs, 0, 127);
    q[DXP_COLOR] = clamp(q[DXP_COLOR] + cofs, 0, 127);
    q[DXP_NOISE] = clamp(q[DXP_NOISE] + nofs, 0, 127);
    hold = ((uint32_t)q[DXP_DECAY] * 689u) / 1000u;
    p16 = 384 + q[DXP_PITCH] * 12 + tune16;
    depth = clap ? 0 : q[DXP_PMOD] * 192 / 127;
    cf = 15514 + q[DXP_COLOR] * 85;
    ct = clamp(cf + 6487, 26493, 31026);
    if (v->trig) {                                       /* the hit: from the top */
        v->trig = 0;
        v->live = 1;
        v->ea = v->en = v->es = 1 << 30;
        v->ep = 32767;
        ph = ph2 = 0;
        ic1 = ic2 = b1 = b2 = t1 = t2 = dc = xo = chp = 0;
        ck = 16384 + vel * 129;                          /* the beater: half at the softest stroke, full at 127 */
        if (!rng)
            rng = 0x2545F491;
        v->age = 0;
        v->gap = (uint8_t)(5u + (uint32_t)q[DXP_PMOD] * 11u / 127u + ((uint32_t)rng >> 30));   /* (CLAP: 5..19 blocks, PMOD
                                                          * and 0..3 more: no two alike) */
        v->inc = pitch_inc((uint32_t)clamp(p16 + depth, 0, 2047));
    }
    /* the envelopes: held, then their tails; CLAP's noise struck again after 1 and 2 gaps (the first two 2.5 ms, the
     * last held) */
    kb = v->choke ? DV_K1500 : v->age < hold ? 65535u
       : snap ? DV_K3000 : dv_kb(3000u + (uint32_t)q[DXP_DECAY] * 150u);
    kn = v->choke ? kb : snap ? DV_K3500 : dv_kb(3000u + (uint32_t)q[DXP_DECAY] * 300u);
    eb = v->ea;
    en = v->en;
    eb1 = kb == 65535u ? eb : mulq16(eb, kb);
    es = v->es;                                          /* (the octave below: its own ~10 ms tail) */
    es1 = v->choke ? mulq16(es, kb) : v->age < hold ? es : mulq16(es, DV_K10000);
    if (clap && !v->choke && v->age < 2u * v->gap) {
        en1 = mulq16(en, DV_K2500);
        if ((v->age + 1u) % v->gap == 0u)
            en1 = 1 << 30;
    } else if (!v->choke && v->age < (clap ? 2u * v->gap : 0u) + hold)
        en1 = en;                                        /* (held) */
    else
        en1 = mulq16(en, kn);
    if (v->age < 255u)
        v->age++;
    v->ep = (int32_t)(((uint32_t)v->ep * DV_K4000) >> 16);
    inc = (int32_t)(v->inc >> 1);                        /* (>> 1: the ramp's step fits; << 1 again below) */
    inc1 = (int32_t)(pitch_inc((uint32_t)clamp(p16 + ((depth * v->ep) >> 15), 0, 2047)) >> 1);
    dinc = (inc1 - inc) / (int32_t)n;
    gn = q[DXP_NOISE] * 45;                              /* (Q12: 1.4 x NOISE / 127; the body 1.4 x the rest) */
    gb = 5734 - gn;
    deb = ((eb1 >> 15) - (eb >> 15)) / (int32_t)n;       /* (Q15 ramps) */
    den = ((en1 >> 15) - (en >> 15)) / (int32_t)n;
    des = ((es1 >> 15) - (es >> 15)) / (int32_t)n;
    eb >>= 15;
    en >>= 15;
    es >>= 15;
    tsvf_coef_k(&c1, cf, 2731);                          /* (the band: Q 1.5) */
    tsvf_coef_k(&c2, cf + 3589, 4096);                   /* (an octave up: Q 1) */
    tsvf_coef_k(&c3, ct, 5793);                          /* (the top: Butterworth) */
    for (i = 0; i < n; i++, inc += dinc, eb += deb, en += den, es += des) {
        int32_t r = (int32_t)noise32(&rng) >> 16, body, nz, v1, v2, v3, h, m, a;
        body = mulq15(sine_i(ph), eb) + mulq15((sine_i(ph2) * 3932) >> 15, es);   /* (the octave below: 0.12) */
        ph += (uint32_t)inc << 1;
        ph2 += (uint32_t)inc;
        v3 = r - ic2;                                    /* the band (tsvf_lp's, its band-pass) */
        v1 = (c1.a1 * ic1 + c1.a2 * v3) >> 13;
        v2 = ic2 + ((c1.a2 * ic1 + c1.a3 * v3) >> 13);
        ic1 = clamp(2 * v1 - ic1, -150000, 150000);
        ic2 = clamp(2 * v2 - ic2, -150000, 150000);
        nz = (v1 * 5420) >> 12;                          /* (x 2.04 (RBJ's 0 dB band x sqrt Q x 2.5) x 0.65) */
        v3 = r - b2;                                     /* the band an octave up */
        a = (c2.a1 * b1 + c2.a2 * v3) >> 13;
        v2 = b2 + ((c2.a2 * b1 + c2.a3 * v3) >> 13);
        b1 = clamp(2 * a - b1, -150000, 150000);
        b2 = clamp(2 * v2 - b2, -150000, 150000);
        nz += (a * 3584) >> 12;                          /* (x 2.5 x 0.35) */
        h = r - chp;                                     /* the click: the noise above ~2 kHz, gone in ~2 ms */
        chp += (h * 1017) >> 12;
        ck = (ck * 31553) >> 15;
        x = ((body * gb) >> 12) + ((mulq15(nz, en) * gn) >> 12) + (mulq15(h, ck) >> 1);
        x = (x * drv) >> 4;                              /* CLIP, then the clipper at twice the rate */
        m = clamp((xo + x) >> 2, -24576, 24576);         /* (Q14, +-1.5: y = x - 4/27 x^3, flat at +-1) */
        a = clamp(x >> 1, -24576, 24576);
        xo = x;
        m -= ((((m * m) >> 14) * m) >> 14) * 4855 >> 15;
        a -= ((((a * a) >> 14) * a) >> 14) * 4855 >> 15;
        h = m + a;                                       /* (Q15: the two's mean) */
        v3 = h - t2;                                     /* the top (tsvf_lp's) */
        v1 = (c3.a1 * t1 + c3.a2 * v3) >> 13;
        v2 = t2 + ((c3.a2 * t1 + c3.a3 * v3) >> 13);
        t1 = clamp(2 * v1 - t1, -150000, 150000);
        t2 = clamp(2 * v2 - t2, -150000, 150000);
        dc += (v2 * 256 - dc) >> 9;                      /* the DC cut (~14 Hz) (v1.5.16: v2 is signed) */
        y[i] = clamp(((v2 - (dc >> 8)) * 23000) >> 15, -32767, 32767);
    }
    v->ph = ph; v->ph2 = ph2; v->ck = ck; v->chp = chp; v->xo = xo; v->dc = dc; v->t1 = t1; v->t2 = t2;
    v->ic1 = ic1; v->ic2 = ic2; v->b1 = b1; v->b2 = b2; v->rng = rng;
    v->ea = eb1;
    v->en = en1;
    v->es = es1;
    v->inc = (uint32_t)inc1 << 1;
    if (v->age > hold + 4u && v->ea < (1 << 19) && v->en < (1 << 19) && v->es < (1 << 19) && ck < 8) {   /* (-66 dB, as CLASSIC) */
        v->live = 0;
        v->hl = 0;
    }
}
static __attribute__((noinline)) void dx_run(const dx_lane_t *L, dx_voice_t *v, int32_t morph, int32_t tune16,
                                             int32_t dofs, int32_t cofs, int32_t nofs, int32_t warp, int32_t fm, int32_t vel,
                                             int32_t *y, uint32_t n)
{
    int32_t q[DXP_N], p16, depth, ea1, en1, ep1, og, ng, ga, dga, gn, dgn, kd, inc, dinc;
    uint32_t i, k, wave = L->mode & 3u, flt = (L->mode >> 2) & 3u, ta, tn, tp, kb, inc1;
    tsvf_t c;
    uint32_t nf = n, ln = L >= dx_kit && L < dx_kit + 8 ? (uint32_t)(L - dx_kit) : 0u;
    int32_t lay = (int32_t)DX_LAY_L(dx_lay[ln]), lfb = (int32_t)DX_TONE_FB(dx_tone) + (int32_t)DX_LAY_FB(dx_lay[ln]);
    if (!v->live && !v->trig) {
        for (i = 0; i < n; i++)
            y[i] = 0;
        return;
    }
    n >>= 1;                                             /* (0.6.17) at half rate (22 kHz): the hit is low-passed
                                                          * at ~8 kHz below anyway; the block back to full rate at
                                                          * the end, linearly (half the work of the heaviest lanes) */
    morph = clamp(morph, 0, 127);
    if (morph == 0)                                       /* (FASE 5/12) the ends of MORPH: see dx_run_sn */
        for (k = 0; k < DXP_N; k++)
            q[k] = L->a[k];
    else if (morph == 127)
        for (k = 0; k < DXP_N; k++)
            q[k] = L->b[k];
    else
        for (k = 0; k < DXP_N; k++)
            q[k] = L->a[k] + ((L->b[k] - L->a[k]) * morph) / 127;
    q[DXP_DECAY] = clamp(q[DXP_DECAY] + dofs, 0, 127);
    q[DXP_COLOR] = clamp(q[DXP_COLOR] + cofs, 0, 127);
    q[DXP_NOISE] = clamp(q[DXP_NOISE] + nofs, 0, 127);
    ta = dx_tau((uint32_t)q[DXP_DECAY]);
    tn = (L->mode >> 4) & 1u ? ta >> 2 : ta;
    tp = ((L->mode >> 5) & 3u) == DXM_LONG ? (uint32_t)clamp((int32_t)(ta / 2u), 4000, 250000)
                                           : (uint32_t)clamp((int32_t)(ta / 6u), 1000, 40000);
    p16 = 384 + q[DXP_PITCH] * 12 + tune16;
    depth = q[DXP_PMOD] * 6;
    /* (FASE 4 2026-12-20) A HARD HIT IS NOT A LOUD SOFT ONE. Velocity reached this engine as level only: the
     * lane's hit started the same way at 40 and at 127, so a soft stroke was the loud stroke turned down, with
     * the same beater and the same punch. Two things follow the hand now, and only these two, with no new
     * sample of the hit: the pitch envelope's depth (a hard hit drops further into its fundamental, the punch
     * a drummer hears) and the click (the beater's noise above ~2 kHz, half of it at the softest stroke). Both
     * are a function of the note's own velocity, so a sequence renders the same way every time. */
    depth = (depth * (64 + vel)) >> 7;                   /* vel is 0..127: bounded once, in eng_drum.c's call block */                   /* x 0.5 .. x 1.5 of the patch's PMOD */
    if (v->trig) {                                       /* the hit: from the top */
        v->trig = 0;
        v->live = 1;
        v->ea = v->en = 1 << 30;
        v->ep = 32767;
        v->ph = v->ph2 = v->ph4 = 0;
        v->ic1 = v->ic2 = 0;
        v->b1 = v->b2 = 0;
        v->mo = 0;
        if (!v->rng)
            v->rng = 0x2545F491;
        v->inc = pitch_inc((uint32_t)clamp(p16 + depth, 0, 2047));
    }
    kb = v->choke ? DV_K1500 : dv_kb(ta);                /* (a choked hit: gone in ~5 ms) */
    ea1 = mulq16(v->ea, kb);
    /* (FASE 5/10) SNAP is the only mode whose noise tau differs from the amplitude's (a quarter of it): asked once,
     * not twice. Same value, one division less per ringing hit per block. */
    en1 = mulq16(v->en, v->choke || tn == ta ? kb : dv_kb(tn));
    ep1 = (int32_t)(((uint32_t)v->ep * dv_kb(tp)) >> 16);
    {
        uint32_t pm = (L->mode >> 5) & 3u;
        int32_t off = (depth * ep1) >> 15;              /* DECAY, LONG: the envelope */
        if (pm == DXM_NOISE) {                          /* (JIANT 0.4) a random pitch each block, the envelope's depth */
            int32_t r = v->rng ? v->rng : 0x2545F491;
            off = (off * ((int32_t)noise32(&r) >> 17)) >> 14;
            v->rng = r;
        } else if (pm == DXM_SINE) {                    /* .. a sine at 1/8 of the pitch */
            v->ph3 += v->inc << 2;
            off = (off * sine_i(v->ph3)) >> 15;
        }
        inc1 = pitch_inc((uint32_t)clamp(p16 + off, 0, 2047));
    }
    ng = q[DXP_NOISE] * 258;
    og = ((32767 - ng) * 11) >> 4;                       /* (x 11 / 16: about the DRUM kits' level) */
    ng = (ng * 11) >> 4;
    ga = mulq15(og, v->ea >> 15) << 8;                   /* the oscillator's gain, Q23, stepped */
    dga = ((mulq15(og, ea1 >> 15) << 8) - ga) / (int32_t)n;
    gn = mulq15(ng, v->en >> 15) << 8;                   /* the noise's */
    dgn = ((mulq15(ng, en1 >> 15) << 8) - gn) / (int32_t)n;
    inc = (int32_t)(v->inc >> 4) * 2;                    /* (>> 4: the step fits; x 2: half rate) */
    dinc = ((int32_t)(inc1 >> 4) * 2 - inc) / (int32_t)n;
    if (og) {                                            /* the oscillator */
        uint32_t ph = v->ph;
        int32_t fold = clamp(warp, 0, 127);
        fm = clamp(fm, 0, 127);
        warp = fm || lfb || lay ? 0x100 : 0;            /* (FM ENV, FEEDBK, LAYER: the loop below; the flag stripped there) */
        if (wave == DXW_SINE && q[DXP_COLOR] && !warp) {   /* drive x1 .. x2.5 into the soft clip */
            int32_t g = 4096 + q[DXP_COLOR] * 48;
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(softclip((sine_i(ph) * g) >> 12), ga >> 8);
                ph += (uint32_t)inc << 4;
            }
        } else if (wave == DXW_SINE && !warp) {
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(sine_i(ph), ga >> 8);
                ph += (uint32_t)inc << 4;
            }
        } else if (!warp) {                              /* FM: up to ~1.5 cycles of phase */
            uint32_t ph2 = v->ph2, ratio = DX_RATIO[wave];
            int32_t idx = q[DXP_COLOR] * 3;
            for (i = 0; i < n; i++, inc += dinc, ga += dga) {
                y[i] = mulq15(sine_i(ph + (uint32_t)(sine_i(ph2) * idx) * 512u), ga >> 8);
                ph += (uint32_t)inc << 4;
                ph2 += ((uint32_t)inc >> 8) * ratio;
            }
            v->ph2 = ph2;
        } else {                                         /* (0.6.36) FM ENV: the FM struck with the hit and gone with
                                                          * the pitch envelope (1..40 ms): a beater, a click, a metal
                                                          * edge on the attack, the tail clean; a SINE gets its octave
                                                          * as the modulator, the other waves their own ratio and
                                                          * COLOR's index under it */
            uint32_t ph2 = v->ph2, ratio = wave == DXW_SINE ? 8192u : DX_RATIO[wave];
            int32_t base = wave == DXW_SINE ? 0 : q[DXP_COLOR] * 3;
            int32_t ix = base + ((fm * 3 * v->ep) >> 15), dix = ((base + ((fm * 3 * ep1) >> 15)) - ix) / (int32_t)n;
            int32_t o = v->mo, fbk = (lfb > 15 ? 15 : lfb) * 4096;   /* (FEEDBK: up to half a turn) */
            if (lay) {                                   /* (0.6.49) LAYER: a second one at sqrt 2, FM'd by the first */
                dx_layer(v, y, n, &ph, &ph2, &o, inc, dinc, ga, dga, ix, dix, ratio, fbk, lay);
            } else
                for (i = 0; i < n; i++, inc += dinc, ga += dga, ix += dix) {
                    o = sine_i(ph + (uint32_t)(sine_i(ph2) * ix) * 512u + (uint32_t)(o * fbk));
                    y[i] = mulq15(o, ga >> 8);
                    ph += (uint32_t)inc << 4;
                    ph2 += ((uint32_t)inc >> 8) * ratio;
                }
            v->ph2 = ph2;
            v->mo = o;
        }
        v->ph = ph;
        if (L->mode & DX_DRIVE)                         /* (JIANT 0.4) DRIVE: x3 into the soft clip, the level near */
            for (i = 0; i < n; i++)
                y[i] = (softclip(y[i] * 3) * 22000) >> 15;
        if (fold) {                                      /* (JIANT 0.5) FOLD: after the envelope, so it follows it */
            int32_t g = 16 + (fold * 5 >> 3);            /* (JIANT 0.5: x1 .. x5.9, Q4; was x16.9: aliased hiss) */
            for (i = 0; i < n; i++) {
                int32_t v = clamp((y[i] * g) >> 4, -5 * 16384, 5 * 16384), a;
                for (a = 0; a < 3; a++)
                    v = v > 16384 ? 32768 - v : v < -16384 ? -32768 - v : v;
                y[i] = (v * 3) >> 1;
            }
        }
    } else {
        for (i = 0; i < n; i++)
            y[i] = 0;
    }
    if (ng) {                                            /* the noise through its filter */
        int32_t ic1 = v->ic1, ic2 = v->ic2, rng = v->rng;
        kd = flt == DXF_BP ? 2400 : 6000;                /* (BP a little resonant) */
        tsvf_coef_k(&c, (q[DXP_COLOR] + 14) << 8, kd);   /* (+ an octave of the table: the same Hz at half rate) */
/* (one loop per filter: the choice is not made per sample) */
#define DX_NOISE(OUT)                                                                                              \
        for (i = 0; i < n; i++, gn += dgn) {                                                                       \
            int32_t r = (((int32_t)noise32(&rng) >> 17) * 23170) >> 15, v3 = r - ic2, v1, v2;   /* +-11585: 1/sqrt2,  \
                                                          * half rate (the same power in half the band: +3 dB) */      \
            v1 = (c.a1 * ic1 + c.a2 * v3) >> 13;                                                                   \
            v2 = ic2 + ((c.a2 * ic1 + c.a3 * v3) >> 13);                                                           \
            ic1 = clamp(2 * v1 - ic1, -150000, 150000);                                                            \
            ic2 = clamp(2 * v2 - ic2, -150000, 150000);                                                            \
            y[i] += mulq15(clamp((OUT) * 2, -32767, 32767), gn >> 8);                                            \
        }
        if (flt == DXF_LP)
            DX_NOISE(v2)
        else if (flt == DXF_BP)
            DX_NOISE(v1)
        else
            DX_NOISE(r - ((kd * v1) >> 12) - v2)
#undef DX_NOISE
        v->ic1 = ic1;
        v->ic2 = ic2;
        v->rng = rng;
    }
    if (DX_TONE_BP(dx_tone) && (L == &dx_kit[DV_HATC] || L == &dx_kit[DV_HATO] || L == &dx_kit[DV_RIM] ||
                                L == &dx_kit[DV_BELL])) {   /* (0.6.36) TONE's BP on the metal sounds */
        int32_t b1 = v->b1, b2 = v->b2;
        tsvf_t cb;
        tsvf_coef_k(&cb, (int32_t)(92u + DX_TONE_BP(dx_tone) * 2u) << 8, 1800);   /* (half rate: + an octave) */
        for (i = 0; i < n; i++) {
            int32_t v3 = y[i] - b2, v1 = (cb.a1 * b1 + cb.a2 * v3) >> 13, v2 = b2 + ((cb.a2 * b1 + cb.a3 * v3) >> 13);
            b1 = clamp(2 * v1 - b1, -150000, 150000);
            b2 = clamp(2 * v2 - b2, -150000, 150000);
            y[i] = clamp(v1 + (v1 >> 1), -32767, 32767);   /* (its centre a little louder: the band sings) */
        }
        v->b1 = b1;
        v->b2 = b2;
    }
    {                                                    /* (JIANT 0.5) the edge taken off: a one-pole low-pass at
                                                          * ~8 kHz on the sound (FM, FOLD and bright noise at 16 kHz
                                                          * were knife-sharp, the dice's above all) */
        int32_t lp = v->lp;
        for (i = 0; i < n; i++) {
            lp += ((y[i] - lp) * 29400) >> 15;           /* (~8 kHz at 22 kHz; 22300 at 44.1) */
            y[i] = lp;
        }
        v->lp = lp;
    }
    for (i = n; i-- > 0;) {                              /* (0.6.17) back to full rate: each half-rate sample and the
                                                          * mean of it and the one before (the last block's: v->hl) */
        int32_t a = y[i], b = i ? y[i - 1] : v->hl;
        y[2u * i + 1u] = a;
        y[2u * i] = (a + b) >> 1;
    }
    if (nf & 1u)                                         /* (an odd block: its last sample held) */
        y[nf - 1u] = y[nf - 2u];
    v->hl = y[nf - 1u];
    v->ea = ea1;
    v->en = en1;
    v->ep = ep1;
    v->inc = inc1;
    if (v->ea < (1 << 19) && v->en < (1 << 19)) {       /* -66 dB (0.6.14: was -84: a tail computed below hearing) */
        v->live = 0;
        v->hl = 0;
    }
}

/* the factory kit (DRUM's): {mode, A, B}, A and B {PITCH PMOD DECAY NOISE COLOR}. dx_kit is the music's
 * kit: a section's (project.c keeps it in the project, the song stages it with the section), edited on EDIT >
 * SOUND (ui_input.c); DX_KIT_DEF what a project without one gets */
#define DX_KIT_INIT {                                                                                                     \
    {DX_MODE(DXW_SINE, DXF_LP, 1), {9, 70, 72, 4, 20}, {14, 100, 88, 10, 60}},        /* KICK */                    \
    {DX_MODE(DXW_FM, DXF_BP, 0), {40, 30, 52, 80, 90}, {46, 18, 64, 104, 70}},       /* SNARE */                    \
    {DX_MODE(DXW_SINE, DXF_BP, 0), {60, 0, 46, 127, 84}, {54, 0, 58, 127, 76}},      /* CLAP */                     \
    {DX_MODE(DXW_METAL, DXF_HP, 0), {100, 0, 22, 96, 116}, {108, 0, 14, 112, 122}},  /* HAT CL */                   \
    {DX_MODE(DXW_METAL, DXF_HP, 0), {100, 0, 62, 96, 112}, {108, 0, 74, 112, 118}},  /* HAT OP */                   \
    {DX_MODE(DXW_SINE, DXF_LP, 1), {30, 40, 66, 10, 30}, {36, 60, 76, 20, 50}},      /* TOM */                      \
    {DX_MODE(DXW_BELL, DXF_HP, 1), {63, 10, 14, 16, 46}, {70, 24, 20, 30, 60}},     /* RIM */                       \
    {DX_MODE(DXW_METAL, DXF_BP, 1), {64, 0, 44, 34, 50}, {68, 0, 54, 46, 62}},       /* BELL (0.6.49: shorter, noisier) */\
}
static const dx_lane_t DX_KIT_DEF[8] = DX_KIT_INIT;
/* (0.6.49) the factory kit's LAYERs (FEEDBK 0): the snare, the hats and the bell (no note to them); the rest clean (CPU) */
static const uint8_t DX_LAY_DEF[8] = DX_LAY_INIT;
static dx_lane_t dx_kit[8] = DX_KIT_INIT;
/* a stored kit as the voice takes it: values 0..127, the mode's fields in range (wave 0..3, filter 0..2, snap) */
static int dx_kit_ok(const dx_lane_t *k)
{
    uint32_t l, i;
    for (l = 0; l < 8u; l++) {
        if (((k[l].mode >> 2) & 3u) > DXF_HP)          /* (JIANT 0.4: bits 5..7 the pitch modulation, DRIVE) */
            return 0;
        for (i = 0; i < DXP_N; i++)
            if (k[l].a[i] > 127u || k[l].b[i] > 127u)
                return 0;
    }
    return 1;
}
