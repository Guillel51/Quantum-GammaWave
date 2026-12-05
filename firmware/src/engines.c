/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol), the
 * factory patterns (SEQ > PATTERNS) and the parts' sounds at power-on. */
/* (FASE 1/8) THE FACTORY LIBRARY, PACKED. The eng_*.c files below still carry the readable tables, and the
 * build compiles them once with -DQG_PRESET_SOURCE=1 so tools/gen_preset_pack.py can read the bytes the
 * compiler made of them; the firmware links this pack instead (32 B of defaults, a 4-byte mask and the bytes
 * that differ, per preset: 10 404 B of preset_t become 7 680 B) and presets_pack_init() at the end of this
 * file rebuilds the exact arrays in .bss at boot. Nothing that reads a preset knows this file exists. */
#ifndef QG_PRESET_SOURCE           /* the pass that BUILDS the pack has no pack yet (build.py, two steps) */
#include "preset_pack.h"
#endif

#include "tune.c"              /* (FASE 7) the twelve cents dsp.c's pitch maths reads */
#include "dsp.c"
/* (FASE 1/4) the engines run in the audio ISR and on core 1: their loops keep clamp() and mulq15() inlined
 * (dsp.c's always_inline forms), while felucca.c's screens below call the single copy. */
#define clamp clamp_i
#define mulq15 mulq15_i
#include "eng_analog.c"
#include "eng_phase.c"
#include "eng_lofi.c"
#include "eng_formant.c"
#include "eng_wheel.c"
#include "eng_drum.c"           /* DRUM: the 8-lane DRUM-X kit (drumx_voice.c) */
#include "eng_noise.c"
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (fm6_core.c, Apache-2.0) */
#include "eng_wavetable.c"      /* WAVETABLE: a compact morphing single-cycle table (QG-1 3.0) */
#include "eng_additive.c"       /* ADDITIVE: eight partials, each with its own decay and stretch (QG-1 1.2.6) */
#include "fm4_convert.c"        /* DIGITAL's tables, and its sounds -> FM6 */
#if FELUCCA_FM4
#include "eng_digital.c"        /* DIGITAL: four-operator FM (retired; FELUCCA_FM4=1 builds it) */
#endif

/* PHYS (engine 9): retired in TONIC (its 50 KB of voice state went to the song and the drums); SAMPLE (4), GRAIN (8) and
 * SLICE (13): retired in JIANT (core.h eng_gone). The numbers stay reserved, as DIGITAL's: the stores name engines by
 * index and the table is append-only. ENG_GONE below has no presets and is never offered (eng_ok); a sound of theirs
 * that arrives anyway -- a project, a user preset, the editor's PRESET / SET G_ENGSEL, a backup -- plays as ANALOG's
 * first preset (eng_live; project.c proj_phys_gone, ui.c set_engine_of, ui_input.c). A PHYS DRUM of before 1.0 and a
 * SAMPLE PERC still load as DRUM first (core.h drum_from_phys, drum_from_perc) */
static void phys_gone_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void phys_gone_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
static const engine_t ENG_GONE = {
    .name = "-",
    .page_title = {"-", "-"},
    .edit = {
        {"-", F_INT, 0, 127, 0, 0}, {"-", F_INT, 0, 127, 0, 0}, {"-", F_INT, 0, 127, 0, 0},
        {"-", F_INT, 0, 127, 0, 0}, {"-", F_INT, 0, 127, 0, 0}, {"-", F_INT, 0, 127, 0, 0},
        {"-", F_INT, 0, 127, 0, 0}, {"-", F_INT, 0, 127, 0, 0},
    },
    .note_on = phys_gone_note_on,
    .render = phys_gone_render,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
#define ENGI_PHYS_TO 0u          /* the engine a retired engine's sound plays as: ANALOG (its first preset) */

/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
    &ENG_ANALOG,                 /* 0 */
#if FELUCCA_FM4
    &ENG_DIGITAL,                /* 1 (ENGI_DIGITAL) */
#else
    &ENG_FM4_GONE,               /* 1: reserved (DIGITAL, retired: its sounds convert to FM6, fm4_convert.c) */
#endif
    &ENG_PHASE,                  /* 2 */
    &ENG_LOFI,                   /* 3 */
    &ENG_GONE,                   /* 4: reserved (SAMPLE, retired in JIANT) */
    &ENG_FORMANT,                /* 5 VOICE (eng_formant.c: "voice" is a sounding note in voice.c) */
    &ENG_GONE,                   /* 6: reserved (TRIO, folded into ANALOG in JIANT 0.4: core.h analog_from_trio) */
    &ENG_WHEEL,                  /* 7 */
    &ENG_GONE,                   /* 8: reserved (GRAIN, retired in JIANT) */
    &ENG_GONE,                   /* 9: reserved (PHYS, retired in TONIC: its sounds play as ANALOG) */
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
    &ENG_NOISE,                  /* 11 */
    &ENG_FM6,                    /* 12 (ENGI_FM6) */
    &ENG_GONE,                   /* 13: reserved (SLICE, retired in JIANT) */
    &ENG_WAVETABLE,              /* 14 (QG-1 3.0: the wavetable oscillator) */
    &ENG_ADDITIVE,               /* 15 (QG-1 1.2.6: the additive engine) */
};

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with FELUCCA_FM4 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
    0,                           /* ANALOG */
    12,                          /* FM6 */
#if FELUCCA_FM4
    1,                           /* DIGITAL */
#endif
    2, 3, 5, 7,                  /* PHASE LOFI VOICE WHEEL */
    11,                          /* NOISE */
    14,                          /* WAVETABLE (QG-1 3.0) */
    15,                          /* ADDITIVE (QG-1 1.2.6) */
    10,                          /* DRUM */
};

/* the engines one can pick (engine 1 only with FELUCCA_FM4), in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
static int eng_ok(uint32_t e) { return e < NENGINES && (FELUCCA_FM4 || e != ENGI_DIGITAL) && !eng_gone(e); }
/* the engine a stored engine number plays on: DIGITAL (without FELUCCA_FM4) FM6, a retired one ANALOG, a bad number ANALOG */
static uint32_t eng_live(uint32_t e)
{
    return e >= NENGINES ? 0u : eng_gone(e) ? ENGI_PHYS_TO : !eng_ok(e) ? ENGI_FM6 : e;
}
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    e = eng_live(e);                             /* (DIGITAL: FM6, PHYS: ANALOG) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

/* factory sequence patterns: SEQ > PATTERNS loads one into the selected track (ui.c pat_load); a preset
 * only suggests one with PAT(n), loading a sound never touches the steps. Absolute notes, loaded as they
 * are (DRUM plays them as GM drums, SLICE as slices; SCL TRANS and OCT transpose): 0 = rest;
 * flags 1 = accent, 2 = slide, 4 = tie (holds the previous note). Names: at most 8 characters */
#define T_ 4
static const struct {
    const char *name;
    uint8_t note[16], flags[16];
} PATTERNS[] = {
    {"ACID", {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50},          /* 1 */
     {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1}},
    {"OFFBEAT", {0, 36, 0, 36, 0, 36, 0, 48, 0, 36, 0, 36, 0, 39, 0, 43},          /* 2 bass */
     {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    {"MELODY", {60, 0, 67, 0, 72, 67, 0, 64, 62, 0, 69, 0, 74, 69, 0, 67},         /* 3 pluck */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    {"LEAD", {72, 0, 0, 74, 0, 0, 76, 0, 79, 0, 76, 0, 74, 0, 0, 0},               /* 4 */
     {1, T_, 0, 2, T_, 0, 0, 0, 1, 0, 2, 0, 0, T_, T_, 0}},
    {"PAD", {60, 0, 0, 0, 0, 0, 0, 0, 57, 0, 0, 0, 55, 0, 0, 0},                   /* 5 long notes */
     {0, T_, T_, T_, T_, T_, T_, 0, 0, T_, T_, 0, 0, T_, T_, 0}},
    {"KEYS", {0, 0, 60, 0, 0, 63, 0, 0, 0, 0, 60, 0, 0, 65, 0, 63},                /* 6 offbeat stabs */
     {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"BELL", {72, 0, 0, 79, 0, 0, 84, 0, 0, 0, 76, 0, 0, 0, 0, 0},                 /* 7 sparse */
     {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"SUB", {36, 0, 0, 0, 0, 0, 0, 36, 0, 0, 34, 0, 0, 0, 0, 0},                   /* 8 low, held */
     {1, T_, T_, T_, 0, 0, 0, 0, 0, 0, 0, T_, T_, T_, 0, 0}},
    /* SLICE (eng_slice.c): note = C4 + slice */
    {"CHOP", {60, 61, 62, 67, 64, 65, 60, 69, 68, 70, 62, 67, 72, 72, 74, 64},     /* 9 16 slices re-ordered */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"STUTTER", {60, 60, 61, 61, 62, 0, 63, 63, 64, 65, 65, 0, 66, 66, 66, 67},    /* 10 8 slices, repeats */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"SLICES", {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75},   /* 11 in order */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* DRUM (General MIDI: 36 kick, 38 snare, 42 closed / 46 open hi-hat) */
    {"BEAT", {36, 42, 42, 42, 38, 42, 36, 42, 36, 42, 42, 36, 38, 42, 46, 42},     /* 12 */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* 16ths up a C minor arpeggio, twice: the line the ARP presets (RAVE, ARP 8BIT, ARP LEAD) suggest
     * now that the arpeggiator is the track's and a preset no longer switches it on */
    {"ARP", {48, 51, 55, 60, 63, 67, 72, 75, 48, 51, 55, 60, 63, 67, 72, 75},       /* 13 */
     {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
    /* (QUANTUM GAMMAWAVE // QG-1) Solar / Gravity / Eclipse / Wraith signature patterns */
    {"SOLAR", {36, 36, 48, 36, 39, 36, 51, 48, 36, 36, 55, 36, 43, 41, 48, 39},      /* 14 solar bassline */
     {1, 0, 2, 0, 1, 0, 2, 0, 1, 0, 2, 0, 1, 2, 0, 1}},
    {"GRAVITY", {60, 63, 67, 72, 70, 67, 63, 60, 58, 62, 67, 74, 72, 67, 63, 62},    /* 15 orbital arp */
     {1, 0, 0, 1, 2, 0, 0, 0, 1, 0, 0, 1, 2, 0, 0, 0}},
    {"ECLIPSE", {48, 0, 0, 55, 0, 56, 0, 51, 48, 0, 60, 0, 58, 0, 55, 0},            /* 16 darksynth lead */
     {1, T_, 0, 1, 0, 2, 0, 0, 1, 0, 1, T_, 2, 0, 1, 0}},
    {"WRAITH", {60, 0, 63, 0, 67, 0, 68, 67, 60, 0, 65, 0, 63, 0, 58, 0},            /* 17 choir/formant hook */
     {1, T_, 0, 0, 1, T_, 2, 0, 1, T_, 0, 0, 1, T_, 2, 0}},
};
#undef T_
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

/* the parts at power-on (engine, preset, PATTERNS[n - 1] in the sequencer, 0 = empty: all are): bass, pad, lead, drums */
static const uint8_t TRK_DEF[NPART][3] = {{0, 4, 0}, {ENGI_FM6, 4, 0}, {3, 3, 0}, {ENGI_DRUM, 0, 0}, {2, 0, 0}, {7, 0, 0}};
/* ANALOG ACID, FM6 PAD (was DIGITAL PAD), LOFI PULSE LD (3: BYTE first), DRUM KIT; (JIANT 0.6) PHASE's first, WHEEL's first */
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }

/* --------------------------------------------------------- the factory library, decoded --- */
/* (FASE 1/8) 306 preset_t records of 34 B were 10 404 B of XIP, and most of every record repeats its engine's
 * common values: no matrix slots, a default envelope, no legacy id. tools/gen_preset_pack.py packs each table
 * as the common value of every payload byte, a 4-byte mask of the bytes that differ and the bytes themselves;
 * this rebuilds the arrays the engine table points at, once, from voices_boot() -- the entry every host
 * harness and felucca_init go through -- so every reader (apply_preset_to, PR_NAME, the browsers, the
 * generators) keeps reading a plain preset_t. The pack is built from these same tables compiled by the real
 * compiler and the tool verifies its own decode against those bytes: a table it cannot reproduce stops the
 * build, it never reaches the unit. */
#ifndef QG_PRESET_SOURCE           /* in the -DQG_PRESET_SOURCE pass the tables above are the library */
/* (3.3.3) THE LIBRARY KEEPS ITS NAMES; THE RECORD IS DECODED WHEN A SOUND IS LOADED.
 *
 * Until now every factory library was rebuilt into .bss at boot as 34-byte preset_t records: 319 of them,
 * 10 846 B, and the sixth part needed 2 816 B more than the tree had. Almost all of that storage was dead
 * weight: name readers (the browser, the footer, the generator, the console -- 43 call sites) only ever use
 * the 2-byte offset into PRESET_NAMES, which pn_name() already decodes on demand from XIP, and the payload is
 * read in exactly one place that matters, apply_preset_to(), when a sound is loaded.
 *
 * So .bss holds the offsets and nothing else: 319 x 2 = 638 B. preset_take() decodes one record into storage
 * THE CALLER OWNS, which is what makes the lifetimes provable: there is no shared buffer to invalidate, no
 * "valid until the next call" pointer, and two records can be live at once without aliasing, because each one
 * lives in its own preset_t. The pack's bit stream is sequential within an engine, so a record is decoded by
 * walking from the engine's entry 0: at most 73 records of 34 bytes, in a control-block action, never in the
 * audio path (apply_preset_to takes its record before it closes the interrupt).
 *
 * The pack and the engine table are two different orders, so PACK_OF_ENG says which library belongs to which
 * engine slot; a slot with no library (a retired engine) is -1 and is never asked for a preset. */
static void payload_fill(preset_t *dst, const preset_pack_t *p, uint32_t idx);
static const int8_t PACK_OF_ENG[NENGINES] = {
    0,                      /* 0  ANALOG */
    10,                     /* 1  DIGITAL (fm4_convert.c): its library is in the pack even when the engine is
                             * retired, because the conversion to FM6 reads DIGITAL_PRESETS to find the match */
    1,                      /* 2  PHASE */
    2,                      /* 3  LOFI */
    -1,                     /* 4  SAMPLE, retired */
    3,                      /* 5  FORMANT (VOICE) */
    -1,                     /* 6  TRIO, folded into ANALOG */
    4,                      /* 7  WHEEL */
    -1,                     /* 8  GRAIN, retired */
    -1,                     /* 9  PHYS, retired */
    5,                      /* 10 DRUM */
    6,                      /* 11 NOISE */
    7,                      /* 12 FM6 */
    -1,                     /* 13 SLICE, retired */
    8,                      /* 14 WAVETABLE */
    9,                      /* 15 ADDITIVE */
};
/* the slot an engine pointer belongs to (a scan of sixteen entries, on a preset load) */
static int32_t eng_slot_of(const engine_t *en)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (ENGINES[e] == en)
            return (int32_t)e;
    return -1;
}
static uint16_t *const PRESET_NAMES_DST[PRESET_PACK_N] = {
#define QG_DST(t) t,
    QG_PRESET_TABLES(QG_DST)
#undef QG_DST
};
/* (3.3.3) one bit a preset: the legacy alias flag the list skips (319 bits = 40 B) */
#define PRESET_TOTAL (PRESET_N_ANALOG_PRESETS + PRESET_N_PHASE_PRESETS + PRESET_N_LOFI_PRESETS +                       PRESET_N_FORMANT_PRESETS + PRESET_N_WHEEL_PRESETS + PRESET_N_DRUM_PRESETS +                       PRESET_N_NOISE_PRESETS + PRESET_N_FM6_PRESETS + PRESET_N_WT_PRESETS +                       PRESET_N_AD_PRESETS + PRESET_N_DIGITAL_PRESETS)
/* the sizes above and the pack must agree, or the bitmap and the lists walk different libraries */
typedef char qg_preset_total_check[PRESET_TOTAL == 319 ? 1 : -1];
static uint8_t PRESET_LEGACY[(PRESET_TOTAL + 7u) / 8u];
int32_t eng_legacy_bit(const engine_t *en, uint32_t i)
{
    int32_t slot = eng_slot_of(en), pk = slot >= 0 ? PACK_OF_ENG[slot] : -1;
    uint32_t at;
    if (pk < 0 || i >= PRESET_PACK[pk].n)
        return 0;
    for (at = 0, slot = 0; slot < pk; slot++)
        at += PRESET_PACK[slot].n;
    at += i;
    return (PRESET_LEGACY[at >> 3] >> (at & 7u)) & 1;
}
static uint8_t presets_ready;
void presets_pack_init(void)
{
    uint32_t e, i, base = 0;
    if (presets_ready)
        return;
    presets_ready = 1;
    for (e = 0; e < PRESET_PACK_N; e++) {
        const preset_pack_t *p = &PRESET_PACK[e];
        const uint8_t *nm = PRESET_BLOB + p->nm;
        uint16_t *out = PRESET_NAMES_DST[e];
        /* the names are a plain array per library: the payload is a bit stream this no longer touches, so boot
         * copies 2 bytes a preset and stops (319 x 2 = 638 B, against 10 846 before). */
        for (i = 0; i < p->n; i++) {
            preset_t rec;
            uint32_t at = base + i;
            *out++ = (uint16_t)((uint32_t)nm[2u * i] | (uint32_t)nm[2u * i + 1u] << 8);
            /* the one flag the lists need without a record: the legacy alias bit. Decoding here costs the CPU
             * of a boot (319 records) and saves the storage of 319 of them. */
            memset(&rec, 0, sizeof rec);
            rec.name = (uint16_t)((uint32_t)nm[2u * i] | (uint32_t)nm[2u * i + 1u] << 8);
            payload_fill(&rec, p, (uint32_t)i);
            if (rec.legacy)
                PRESET_LEGACY[at >> 3] |= (uint8_t)(1u << (at & 7u));
        }
        base += p->n;
    }
}
/* the payload (the 32 bytes after the name) of pack entry idx, decoded into dst->payload's bytes */
static void payload_fill(preset_t *dst, const preset_pack_t *p, uint32_t idx)
{
    const uint8_t *dflt = PRESET_BLOB + p->dflt, *wid = PRESET_BLOB + p->wd, *vals = PRESET_BLOB + p->vals;
    uint8_t *out = (uint8_t *)dst + 2;               /* past `name`: preset_t is name, then the 32 payload bytes */
    uint32_t i, j, acc = 0, nb = 0;
    if (idx >= p->n)
        idx = 0;
    for (i = 0; i <= idx; i++) {
        const uint8_t *b = PRESET_BLOB + p->bits + i * 4u;
        uint32_t m = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        out = (uint8_t *)dst + 2;
        for (j = 0; j < 32u; j++) {
            uint32_t w;
            if (!((m >> j) & 1u)) {
                *out++ = dflt[j];
                continue;
            }
            w = wid[j];
            while (nb < w) {
                acc |= (uint32_t)*vals++ << nb;
                nb += 8u;
            }
            *out++ = (uint8_t)(acc & ((1u << w) - 1u));
            acc >>= w;
            nb -= w;
        }
    }
}
/* the same, by the pack's own index (fm4_convert.c asks for DIGITAL before the engine symbols exist) */
void preset_take_pk(preset_t *dst, uint32_t pk, uint32_t idx)
{
    const preset_pack_t *p;
    const uint8_t *nm;
    if (pk >= PRESET_PACK_N) {
        memset(dst, 0, sizeof *dst);
        return;
    }
    p = &PRESET_PACK[pk];
    if (idx >= p->n)
        idx = 0;
    nm = PRESET_BLOB + p->nm + 2u * idx;
    dst->name = (uint16_t)((uint32_t)nm[0] | (uint32_t)nm[1] << 8);
    payload_fill(dst, p, idx);
}
/* the record of preset idx of engine en, decoded into the caller's storage */
void preset_take(preset_t *dst, const engine_t *en, uint32_t idx)
{
    int32_t slot = eng_slot_of(en), pk = slot >= 0 ? PACK_OF_ENG[slot] : -1;
    const preset_pack_t *p;
    uint32_t i, base = 0, at;
    const uint8_t *nm;
    if (pk < 0) {
        memset(dst, 0, sizeof *dst);
        return;
    }
    p = &PRESET_PACK[pk];
    if (idx >= p->n)
        idx = 0;
    for (at = 0, i = 0; i < pk; i++)
        at += PRESET_PACK[i].n;                      /* where this library starts in the offset map */
    (void)at;
    nm = PRESET_BLOB + p->nm + 2u * idx;
    dst->name = (uint16_t)((uint32_t)nm[0] | (uint32_t)nm[1] << 8);
    payload_fill(dst, p, idx);
}
/* (FASE 1/8) WHO CALLS THIS: felucca_init -> voices_boot, and every host harness that reads a factory preset
 * enters through voices_boot() too (tests/poly_test.c, tests/fm4_test.c, tests/digital_test.c,
 * tests/fm4_div0_test.c, tests/ui_render.c and tests/project_test.c joined the ones that already did: while the
 * tables were in flash they could read them without booting). A constructor would have been automatic, but the
 * harnesses neutralise the attribute (`#define __attribute__(x)` in tests/hostsim.c and the rest) so the host
 * build never runs one -- the same rule the sine and the FM6 curve have lived under since ETAPA 2. */
#endif
#undef clamp
#undef mulq15
