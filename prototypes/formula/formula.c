/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (ETAPA 6/10) QUANTUM FORMULA -- the prototype, kept OUT of the production image on purpose.
 *
 * A formula oscillator in the spirit of bytebeat / floatbeat / funcbeat: the sample is an expression of a counter,
 * evaluated in bounded integer maths, with the note's pitch driving the counter's rate and a seed fixing the
 * realisation. No tables, no samples, no float, no division and no per-sample branch that depends on data: five
 * algorithms that are structurally different, each with its own family of timbres.
 *
 *   TYPE 0  STEP    a square wave whose pulse width and octave are stepped by the counter's middle bits
 *   TYPE 1  MULT    the counter multiplied by itself at a shifted rate (the classic bytebeat "t*t" chirp)
 *   TYPE 2  XOR     a xorshift register clocked by the pitch: metallic, inharmonic, deterministic from SEED
 *   TYPE 3  FOLD    a triangle folded an integer number of times (wavefolder, no branch in the fold)
 *   TYPE 4  MIX     STEP + XOR, the register deciding the pulse's phase (a broken, moving square)
 *
 * Per sample: t += inc (Q16 phase), and the formula reads t's 32 bits. Every operation is on uint32 (wrap defined)
 * or on a clamped int32; nothing can leave [-32768, 32767], so no voice can clip the bus on its own. The envelope,
 * the filter, the LFO and the matrix stay the host's business (voice.c applies them), exactly as the other engines.
 *
 * This file is a measurement, not a shipped engine: prototypes/formula/bench.c runs it on the host, and the same
 * source is compiled for pi32v2 to size it. Whether it enters the firmware is a budget decision (docs/FASE_6_10).
 */
#include <stdint.h>

typedef struct {
    uint32_t t;          /* the counter: the note's phase, 32 bits, free to wrap */
    uint32_t reg;        /* the shift register's state (TYPE 2 and 4) */
} formula_state_t;

typedef struct {
    uint32_t type;       /* 0..4 */
    uint32_t shape;      /* 0..127: the algorithm's own colour (pulse width, fold depth, multiplier) */
    uint32_t bits;       /* 4..16: the amplitude's resolution, a bit-crusher */
    uint32_t seed;       /* 0..127: the realisation (register start, step pattern phase) */
    uint32_t offset;     /* 0..127: DC/phase offset folded back into the formula */
    uint32_t rate;       /* 0..127: how many octaves the counter runs above the note */
} formula_params_t;

/* a 32-bit xorshift, the one the NOISE engine already uses on the host and the target: two shifts and an xor */
static inline uint32_t f32(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline int32_t f_clamp(int32_t v)
{
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

/* one sample. inc is the note's phase step (Q16 of a cycle a sample): 32 bits wrap exactly like a counter */
static inline int32_t formula_sample(formula_state_t *st, const formula_params_t *p, uint32_t inc)
{
    uint32_t v, t;
    st->t += inc << (p->rate >> 5);               /* RATE: 0..127 -> 0..3 octaves, a shift, never a multiply */
    t = st->t;
    switch (p->type) {
    default:
    case 0:                                        /* STEP: a square with a stepped pulse width */
        v = (t >> 8) & 0xFFu;
        v = v < (16u + (p->shape << 3)) ? 0xFFu : 0u;
        v = v ^ (t >> (24u - (p->shape >> 5)));    /* the octave stepping: an xor of the top bits */
        v = (v & 0xFFu) << 8;
        break;
    case 1:                                        /* MULT: the counter times itself, shifted down */
        v = (t * (t >> (4u + (p->shape >> 4))) + (p->seed << 11)) >> 16;
        v = (v ^ (v >> 7)) & 0xFFFFu;
        break;
    case 2:                                        /* XOR: the register, clocked by the counter's low bit */
        if (t & 0x10000u)
            f32(&st->reg);
        v = (st->reg >> 16) ^ (st->reg << 3);
        v &= 0xFFFFu;
        break;
    case 3: {                                      /* FOLD: a triangle folded with a mask, no branch */
        int32_t tri = (int32_t)((t >> 12) & 0x7FFFu) - 16384;
        int32_t depth = 1 + (int32_t)(p->shape >> 4);
        int32_t m = tri * depth;
        m = ((m & 0x7FFF) ^ -(m >> 15)) & 0x7FFF;  /* fold: reflect the sign, integer, defined */
        v = (uint32_t)(m - 16384) & 0xFFFFu;
        break;
    }
    case 4:                                        /* MIX: the register decides the square's phase */
        if (t & 0x4000u)
            f32(&st->reg);
        v = ((t ^ st->reg) & 0xFFFFu) < (0x4000u + (p->shape << 7)) ? 0xFFFFu : 0u;
        break;
    }
    v += p->offset << 9;                           /* OFFSET: a phase/level offset inside the same range */
    v >>= 16u - (p->bits & 15u);                   /* BITS: 0..15 -> keep 16 down to 1 bit */
    return f_clamp((int32_t)v - 32768);
}
