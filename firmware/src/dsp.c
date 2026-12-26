/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Shared DSP building blocks for the Felucca engines (all fixed point).
 * Voice output convention: add sample * amp to out[], where a full-scale
 * oscillator at amp = 1.0 (Q15 32767) contributes VOICE_FS. */
#define VOICE_FS 24000           /* per-voice level: one voice peaks near -6 dBFS before the master */

/* (FASE 1/4) these two were inlined at every site by the inliner's copies (4 688 B of them) and the build no
 * longer lets it copy the main loop's code (tools/build.py, -inline-threshold=1). The audio block needs them
 * inline -- the drum path's inner loops are what tests/target_budget.py measures -- so there are two of each:
 * the always_inline primitive the sound files select (felucca.c around their includes) and one out-of-line
 * copy for the screens, which can afford the call. */
static inline __attribute__((always_inline)) int32_t mulq15_i(int32_t a, int32_t b) { return (a * b) >> 15; }
int32_t mulq15(int32_t a, int32_t b) { return mulq15_i(a, b); }
/* (FASE 3/9) THE SAME PRODUCT FOR THE ONE SIDE THAT IS NOT BOUNDED BY Q15. mulq15_i is exact while both
 * factors fit, and the sound paths rely on that bit for bit; but a state carried per voice can be large
 * -- a leaky pole near 1 reaches 10^7 on a loud input, and the wavetable's tilt holds the split of a
 * sample that another engine left in the voice -- and a*b then leaves int32, which is undefined in C and
 * was reached by the churn run (eng_noise.c pink, eng_wavetable.c tilt). Splitting a by 32768 keeps the
 * product inside the type: a is (a>>15)*32768 + (a & 32767) exactly, so the two halves sum to the same
 * (a*b)>>15 whenever that result fits, and no intermediate leaves int32 for |a| < 2^31 and |b| <= 32767.
 * Callers pass the BOUNDED factor as b. */
static inline int32_t mulq15_wide(int32_t a, int32_t b)
{
    return (a >> 15) * b + (((a & 0x7FFF) * b) >> 15);
}
/* (FASE 2/6 2026-12-26) THE SAME SPLIT FOR A >> 12 PRODUCT. The part's output ramp (fx.c `(x * gl) >> 12`) and the
 * filter crossfade (voice.c `((y - y0) * w) >> 12`) multiply a sample by a Q12 ramp: 788 753 * 4 096 and
 * -568 811 * 3 776 both leave int32, which C calls undefined and UBSan reached in mix_part and in the voice's fade.
 * a = (a >> 12) * 4096 + (a & 4095) exactly, and the first term is a multiple of 4096, so the two halves sum to the
 * same (a*b)>>12 whenever that result fits and no intermediate leaves the type for the samples these two paths carry
 * (|a| below 2^19 keeps the high term inside int32 with a Q12 ramp). Callers pass the RAMP as b. */
static inline int32_t mulq12_wide(int32_t a, int32_t b)
{
    return (a >> 12) * b + (((a & 0xFFF) * b) >> 12);
}
/* (F5) THE DC BLOCKER'S POLE, WRITTEN SO IT CANNOT OVERFLOW. Both additive engines filter with
 * ((v * 32744) + 16384) >> 15. The constant is 0.9994 in Q15 and the expression is fine for a normal sample,
 * but the intermediate is not bounded by the sample: 96 000 (a post-filter voice peak) times 32 744 already
 * passes 2^31, and the ASan/UBSan fuzz run reached it (signed integer overflow, eng_additive.c:197, seed 17).
 * v * 32768 is an exact multiple of 32768, so the sum splits without loss: v + ((16384 - 24v) >> 15). Every
 * in-range result is bit-identical to the old expression (checked over every 7th value of the whole range) and
 * the product is 4096x smaller. The clamp only catches a state no sample path produces (a fuzzed scene, a bad
 * restore). */
static inline int32_t dc_pole(int32_t v)
{
    if (v > 1048575) v = 1048575; else if (v < -1048575) v = -1048575;
    return v + ((16384 - v * 24) >> 15);
}
/* a * k / 65536 without 64-bit: a up to 2^31, k Q16 */
static inline __attribute__((always_inline)) int32_t mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}
static inline __attribute__((always_inline)) int32_t clamp_i(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return clamp_i(v, lo, hi); }
/* the same, bounded +-k and in one unsigned compare: v outside +-k is exactly
 * (unsigned)v + k > 2k (no overflow: unsigned wraps, and the sum is 0..2k inside the range),
 * and only then does the sign choose the bound. Also used by the SVF's two state clamps. */
static inline int32_t clamp_sym(int32_t v, int32_t k)
{
    return (uint32_t)v + (uint32_t)k > (uint32_t)(2 * k) ? (v < 0 ? -k : k) : v;
}

/* (ETAPA 2) the sine, rebuilt here instead of stored: the app slot keeps SINE_D2, the 1 025 points' second
 * differences in three bits each (384 B, was 2 050 B of the one resource this firmware runs out of first), and this turns
 * them back into the exact same integers with adds. It lives in .bss and every caller below reads it as before,
 * so a lookup is a RAM read instead of an XIP one. Same arrangement as WT_GEN and FM6's exp2 curve. */
int16_t SINE[SINE_N];
void sine_init(void)
{
    int32_t i, v = SINE_V0, d = SINE_D1;
    uint32_t acc = 0, bits = 0;
    const uint8_t *p = SINE_D2;
    SINE[0] = (int16_t)v;
    for (i = 1; i < (int32_t)SINE_N; i++) {
        v += d;
        SINE[i] = (int16_t)v;
        if (i <= (int32_t)SINE_D2_N) {              /* (FASE 2/5) three bits a change, +3 (tools/gen_tables.py): */
            while (bits < 3u) {                     /* the same integers as the byte table, 639 B less XIP */
                acc = acc << 8 | *p++;
                bits += 8u;
            }
            d += (int32_t)((acc >> (bits - 3u)) & 7u) - 3;
            bits -= 3u;
        }
    }
}
/* sine, linearly interpolated between the 1024 table points (plain lookup: THD -55 dB) */
static inline __attribute__((always_inline)) int32_t sine_i(uint32_t ph)
{
    uint32_t i = ph >> 22;
    int32_t a = SINE[i], b = SINE[(i + 1u) & 1023u];
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
static inline int32_t osc_sine(uint32_t ph) { return sine_i(ph); }

/* polyBLEP residual (Q15) around a wrap of a phase accumulator */
static inline int32_t blep(uint32_t ph, uint32_t inc)
{
    if (ph >= inc && ph <= ~inc)
        return 0;
    uint32_t d = inc >> 15;
    if (!d)
        return 0;
    if (ph < inc) {
        int32_t x = (int32_t)(ph / d);                       /* 0..32767 */
        return x + x - ((x * x) >> 15) - 32768;
    }
    {
        int32_t x = -(int32_t)((0xFFFFFFFFu - ph) / d);       /* -32767..0 */
        return ((x * x) >> 15) + x + x + 32768;
    }
}

static inline int32_t osc_saw(uint32_t ph, uint32_t inc)
{
    return ((int32_t)(ph >> 16) - 32768) - blep(ph, inc);
}

static inline int32_t osc_pulse(uint32_t ph, uint32_t inc, uint32_t pw)
{
    return (osc_saw(ph, inc) - osc_saw(ph + pw, inc)) >> 1;
}

static inline int32_t osc_tri(uint32_t ph)
{
    int32_t s = (int32_t)(ph >> 15);                 /* 0..131071 */
    return s < 65536 ? s - 32768 : 98303 - s;
}

/* tanh(x / 32768) * 32767, linearly interpolated (a plain lookup gives
 * 256-unit steps, audible on quiet signals) */
static inline __attribute__((always_inline)) int32_t softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256)
        y = TANH_Q15[256];                           /* continuous with the table */
    else
        y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* xorshift32 */
static inline __attribute__((always_inline)) uint32_t noise32(int32_t *st)
{
    uint32_t s = (uint32_t)*st;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *st = (int32_t)s;
    return s;
}

/* Trapezoidal SVF (A. Simper), unconditionally stable. Coefficients per
 * block in Q13; signals stay within +-150000 so products fit in 32 bits. */
typedef struct { int32_t a1, a2, a3; } tsvf_t;
static inline __attribute__((always_inline)) void tsvf_coef_k(tsvf_t *c, int32_t cut, int32_t k)   /* cut: 0..127 << 8, k: damping Q12 */
{
    int32_t i, g, den;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = SVF_G[i];
    if (i < 127)                                       /* between table points: sweeps without 128 steps */
        g += ((SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    den = 4096 + ((g * (g + k)) >> 12);
    c->a1 = (int32_t)((4096u << 13) / (uint32_t)den);
    c->a2 = (c->a1 * g) >> 12;
    c->a3 = (c->a2 * g) >> 12;
}
static inline void tsvf_coef(tsvf_t *c, int32_t cut, int32_t reso)   /* reso 0..127: damping 2.0 .. ~0.15 */
{
    tsvf_coef_k(c, cut, 8192 - reso * 7600 / 127);
}

static inline int32_t tsvf_lp(const tsvf_t *c, int32_t in, int32_t *ic1, int32_t *ic2)
{
    int32_t v3 = in - *ic2;
    int32_t v1 = (c->a1 * *ic1 + c->a2 * v3) >> 13;
    int32_t v2 = *ic2 + ((c->a2 * *ic1 + c->a3 * v3) >> 13);
    *ic1 = clamp_sym(2 * v1 - *ic1, 150000);
    *ic2 = clamp_sym(2 * v2 - *ic2, 150000);
    return v2;
}

/* amplitude ramp over the block. Blocks are always CTL long, so x / CTL is a
 * shift (rounded towards zero, as a division); the compiler at -Os keeps
 * even constant divisions as a hardware divide, once per sample and voice */
#define CTL_LOG2 5
#if (1 << CTL_LOG2) != CTL
#error "CTL_LOG2 does not match CTL"
#endif
static inline int32_t amp_at(const vmod_t *m, uint32_t i)
{
    int32_t x = (m->amp1 - m->amp0) * (int32_t)i;
    return m->amp0 + ((x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2);
}

/* a voice's sample s (Q15) at the amplitude ramp's sample i, scaled to the voice level (VOICE_FS);
 * engines whose signal peaks near half scale add it << 1 */
/* (FASE 4 2026-12-05) A CONSTANT AMPLITUDE IS NOT A RAMP. amp_at() is two multiplies, two shifts and a
 * branchless rounding per sample, and it is called once per sample per voice from every engine (twenty call
 * sites). When amp0 == amp1 -- a held note inside a block, which is most blocks of most notes -- amp_at()
 * returns amp0 for every i, so the whole walk is `mulq15_wide(mulq15_wide(s, amp0), VOICE_FS)`. The test is
 * one comparison per sample and the result is bit-identical: amp_at() with amp1 == amp0 computes x = 0, and
 * 0 + ((0 + 0) >> 5) is 0, so the value it returns is exactly amp0. */
/* (FASE 2/6 2026-12-26) THE RAMP IS OUT OF LINE; THE HELD NOTE STAYS INLINE. engines.c includes dsp.c and the eng_*.c
 * files in one translation unit, so an inline here was copied at every one of the eighteen voice_amp() sites. The
 * common case (amp0 == amp1, a held note inside a block) is two multiplies and stays where it is, and the ramp -- the
 * rare one -- becomes one function the eighteen sites call. Nothing about the value changes: it is the same amp_at()
 * and the same two mulq15_wide, and tests/audio_quality.c keeps its hashes. It is what paid for the bounds that closed
 * the nine UBSan sites of this phase in `engines`, whose window had 32 B free and needed 104. */
static __attribute__((noinline)) int32_t voice_amp_ramp(int32_t s, const vmod_t *m, uint32_t i)
{
    return mulq15_wide(mulq15_wide(s, amp_at(m, i)), VOICE_FS);
}
static inline int32_t voice_amp(int32_t s, const vmod_t *m, uint32_t i)
{
    if (m->amp0 == m->amp1)
        return mulq15_wide(mulq15_wide(s, m->amp0), VOICE_FS);
    /* (FASE 2 2026-12-05) THE FIRST PRODUCT IS SPLIT. m->amp is Q15 and bounded, but `s` is not always a
     * sample: an engine's state reaches here one block after a switch (a leaky noise pole near 1, the
     * wavetable's tilt split of another engine's scale), and then s * amp leaves int32, which is undefined
     * in C. It is reproducible: UBSan on tests/stress_live_test.c, seed included, reported
     * `signed integer overflow: -876598195 * 15429` right here. mulq15_wide splits the unbounded factor and
     * is bit-identical whenever the product fits, which is every in-range sample, so the sound does not move
     * (tests/golden.txt stays as it is). The second stage multiplies a bounded Q15 by VOICE_FS and was
     * already safe; it is written the same way so neither stage can overflow again. */
    return voice_amp_ramp(s, m, i);
}

/* linear up to k, then a soft knee: only the peaks above k saturate (|y| - k must stay < 2^30) */
static inline int32_t soft_knee(int32_t y, int32_t k)
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k)
        return y;
    a = k + (softclip((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}

/* phase increment of pitch16 (1/16 semitone) plus ct cents: whole 1/16 semitones from the table,
 * the rest (and fine, in 1/4096) as a factor (1 ct = 2.367 / 4096) */
static inline uint32_t cents_inc(int32_t pitch16, int32_t ct, int32_t fine)
{
    int32_t d16, rem;
    ct += tune_cents(pitch16);            /* (FASE 7) the note's own temperament, then the detune on top */
    d16 = ct * 16 / 100;
    rem = ct * 16 - d16 * 100;            /* rem: 1/1600 semitone */
    uint32_t inc = pitch_inc(clamp(pitch16 + d16, 0, 2047));
    return inc + (uint32_t)((int32_t)(inc >> 12) * (rem * 2367 / 16000 + fine));
}
