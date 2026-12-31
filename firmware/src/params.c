/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H", "RAMP", "EVO", "HSIN", "PULSE", "PLUK", "TRAP", "STEP"};   /* (FASE 4) TRAP, STEP: appended, so every stored WAVE keeps its value */   /* (QG-1 1.6) EVO: appended; (FASE 2) HSIN, PULSE;
                                                                                        * (FASE 3) PLUK: a decay a cycle */
/* (QG-1 1.6) TOUCH > VEL CURVE: how a key's / MIDI note's velocity reaches the engines (voice.c vel_curve) */
/* (JIANT 0.6.51) the LFO's RATE below 0: in time with the tempo, -1 the slowest, -14 the fastest (ETAPA 5: 1/2D, 1/16D) */
static const char *const N_LSYNC[14] = {"4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8D", "1/4T", "1/8", "1/8T", "1/16",
                                        "1/16T", "1/32", "1/32T", "1/64"};   /* (ETAPA 7) the two appended divisions are
                                                                              * the fast end, in order: ETAPA 5 had put
                                                                              * 1/2D and 1/16D here, so turning RATE past
                                                                              * 1/32 jumped back to a slow one */
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",   /* (append-only: seq.c AM_*) */
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD",
                                       "TRNS", "PEDAL", "ALBT"};       /* (JIANT: seq.c AM_TRNS) */   /* (ETAPA 5: ALBT is the Alberti
                                              * figure; 6 chars, as every mode name is -- a card holds 6) */
/* (JIANT 0.4) the delay's TIME: N_DIV's ten, then 48 free times past the last division (5 ms .. 1.48 s, exponential;
 * fx.c delay_samples, DTIME_MS) */
#define DT_FREE 10
static const char *const N_DTIME[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR", "5ms", "6ms", "7ms", "8ms", "9ms", "10ms", "11ms", "12ms", "13ms", "15ms", "17ms", "19ms", "21ms", "24ms", "27ms", "31ms", "35ms", "39ms", "44ms", "50ms", "56ms", "64ms", "72ms", "81ms", "91ms", "103ms", "116ms", "131ms", "148ms", "167ms", "189ms", "213ms", "241ms", "272ms", "307ms", "346ms", "391ms", "441ms", "498ms", "562ms", "634ms", "716ms", "808ms", "912ms", "1.03s", "1.16s", "1.31s", "1.48s"};
/* (FASE 2/16) N_DIV's ten entries are N_DTIME's first ten: one table, 40 B less in XIP. DTIME_ORDER
 * starts with DIV_ORDER's ten too, so enum_order() answers both with one pointer and no branch.
 * The three descriptors keep max 9 (the ten divisions), not N_DTIME's 58. */
#define N_DIV N_DTIME
static const uint16_t DTIME_MS[48] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 17, 19, 21, 24, 27, 31, 35, 39, 44, 50, 56, 64, 72, 81, 91, 103, 116, 131, 148, 167, 189, 213, 241, 272, 307, 346, 391, 441, 498, 562, 634, 716, 808, 912, 1029, 1162, 1311, 1480};
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH",
                                    "HIJAZ", "HUNGMIN"};   /* (ETAPA 5) the two the set was missing: Phrygian
                                                            * dominant and Hungarian minor */
/* (2.8) SCL > SCALE names the scale in full and its family, which is what the explorer is for: CHR is no key
 * at all, the rest are major, minor, modal, pentatonic (blues too) or symmetric (whole tone, diminished) */
static const char *const N_SCALELONG[] = {"CHROMATIC", "MAJOR", "NAT MINOR", "DORIAN", "MIXOLYDIAN", "MAJ PENTA",
                                          "MIN PENTA", "HARM MINOR", "PHRYGIAN", "LYDIAN", "LOCRIAN", "MEL MINOR",
                                          "BLUES", "WHOLE TONE", "DIM H/W", "DIM W/H",
                                          "HIJAZ", "HUNG MINOR"};   /* (ETAPA 5) */
static const char *const N_SCLFAM[] = {"ATONAL", "MAJOR", "MINOR", "MODAL", "MODAL", "PENTA", "PENTA", "MINOR",
                                       "MODAL", "MODAL", "MODAL", "MINOR", "BLUES", "SYMM", "SYMM", "SYMM",
                                       "MODAL", "MINOR"};   /* (ETAPA 5) HIJAZ is modal (it is Phrygian with a major
                                                             * third), HUNG MINOR is a minor key */
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_ELOOP[] = {"OFF", "LOOP", "ONE"};   /* (v1.12.6) the envelope's behaviour while a key is
                                                                * held: OFF the plain ADSR, LOOP back to the attack at
                                                                * the sustain (an ADSR-shaped LFO), ONE the release
                                                                * from the sustain by itself -- a key gives the note its
                                                                * full shape whether it is held or not */
static const char *const N_NRATE[] = {"1/1", "1/2", "1/4", "1/8", "1/16", "46ms"};   /* (3.5) mod.c MS_NOISE's hold:
                                     * the tempo's grid, then the free 46 ms it always was (the default, last so the
                                     * editor's list order is the knob's) */
static const char *const N_DLYTYPE[] = {"ANALOG", "DIGITAL", 0};   /* (0.6.90) DLY 3 > TYPE */
static const char *const N_EQMODE[] = {"OFF", "PEAK", "NOTCH", "LOWSH", "HIGHSH", 0};
static const char *const N_CHOTYPE[] = {"CHORUS", "PHASER", "FLANGER", 0};   /* (QG-1) CHORUS > TYPE; (4.0) the flanger */
/* seq.c kb_map; 1 = SNAP (stored projects: the former ON); 3 = SEQ: SNAP, and the sequencer's notes snap too as
 * they play (seq.c seq_step; the steps keep what was written). Append-only: older projects hold 0..2 */
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE", "SEQ"};
static const char *const N_DTYPE[] = {"SOFT", "TAPE", "HEARTH", "FLUX", "FOLD", "CRUSH"};   /* (FASE 5) CRUSH appended */   /* (QUANTUM) fx.c DT_SOFT..DT_FLUX; (FASE 2) FOLD appended */
static const char *const N_FTYPE[] = {"LP", "HP", "BP", "COMB", "VOWEL", "SCREAM", "NOTCH", "SHELF"};   /* (GAMMAWAVE) P_FTYPE: eng_analog.c FT_*;
                                                                        * (FASE 3) NOTCH, SHELF appended */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS"};
static const char *const *const N_CLOCK_1 = N_CLOCK + 1;
static const char *const N_ROUTE[] = {"CH1-6", "SEL"};   /* MIDI IN (seq.c): 1..6 -> parts, 7..16 ignored / all -> selected */
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_DASH[] = {"--"};
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "SHIMR", "RESO", "CLOUD"};   /* (JIANT 0.5: + 3) */   /* G_RTYPE: the reverb bus's model (fx.c) */
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_SLCR[] = {"OFF", "GATE", "STUT"};             /* SL_OFF .. SL_STUT (slicer.c) */
static const char *const N_SLDIV[] = {"1/8", "1/16", "1/32", "8T", "16T", "32T"};   /* SL_DEN */
static const char *const N_SLPQ[] = {"CHR", "SCL"};                      /* (JIANT 0.6.3) the SLICER's pitch steps */
static const char *const N_APSYNC[] = {"FREE", "BEAT"};                  /* (JIANT 0.6.9) AUTO PAN's RATE: Hz / the tempo */
static const char *const N_APDIV[] = {"4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8", "1/16", "1/32"};   /* .. BEAT (fx.c AP_SIXT) */
/* modulation matrix (mod.c): sources, destinations (E1..E8 = P_E0..P_E7: shown with the engine's labels) */
static const char *const N_MSRC[] = {"OFF", "LFO", "ENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR",
                                     "M1", "M2", "M3", "M4", "STEP", "NOISE", "PAT",
                                     "BAR"};   /* (QG-1 1.6) PAT: this key's poly aftertouch; (FASE 5) BAR:
                                               * the bar's phase, a ramp from the downbeat to the next one (mod.c) */   /* (JIANT: the macros, LFO held; the modulation
                                                         * sequence; 1.2.1-GW, JIANT 0.7.8: a smooth random wander) */
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "DIST", "CHO", "DLY", "REV", "RATE",
                                     "VIB", "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8",
                                     "CLIP", "PNCH", "X1", "X2", "X3", "X4", "RES",
                                     "ATK", "DEC", "REL", "HARM", "LSHP", "GLIDE", "STRUM",
                                     "ENVC"};   /* (v2.27.0) ECRV: the attack's curve (-64 swell .. 63 gate edge) */   /* (FASE 5) the envelope's three times: a source can
                                     * stretch or shorten them per block (mod.c); appended after RES, so every
                                     * stored destination number keeps its meaning */   /* (JIANT: the master, FX > MASTER);
                                     * (FASE 2) X1..X4: the engine CHARACTER bank, appended so every stored
                                     * destination number keeps its meaning; (FASE 3) RES: the track filter's
                                     * resonance (voice.c track_filter), appended for the same reason */
static const char *const N_ENGNAME[] = {"ANALOG", FELUCCA_FM4 ? "DIGITAL" : "-", "PHASE", "LOFI", "-", "VOICE", "-", "WHEEL", "-", "-",
                                             "DRUM", "NOISE", "FM6", "-", "WTABLE", "ADDTV"};   /* (JIANT: SAMPLE 4, GRAIN 8, SLICE 13 retired;
                                                                                       * QG-1 3.0: 14 WAVETABLE) */

/* (v3.4.7) SIX FIELDS, AS MANY AS param_desc_t HAS. The unit pointer left the descriptor (core.h: F_STCLK and
 * F_CENTK carry the two units now), and these macros kept a seventh 0 at the end: every descriptor in the
 * tree -- 127 TP, 75 GP, the engines' own -- initialised one element too many, which the compiler reports on
 * each one. The two macros are the whole fix; no initializer below changes. */
#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, PN_NONE}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, PN_##n}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD(PL_LEVEL, F_DB, 0, 127, 104),
    [P_ATK] = PD(PL_ATK, F_TIME, 0, 127, 10),
    [P_DEC] = PD(PL_DEC, F_TIME, 0, 127, 70),
    [P_SUS] = PD(PL_SUS, F_PCT, 0, 127, 90),
    [P_REL] = PD(PL_REL, F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD(PL_FILTER, F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD(PL_PITCH, F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD(PL_SHAPE, F_BIPCT, -64, 63, 0),
    [P_ED_FX] = PE(PL_LOOP, N_ELOOP, 0),          /* (JIANT 0.4, P_ELOOP) ON: held, the ENV starts again at the sustain;
                                                  * (v1.12.6) ONE: the release from the sustain, gated or not. Stored
                                                  * values 0 and 1 mean exactly what they did: no new id was needed */
    [P_LRATE] = PD(PL_RATE, F_LFOHZ, -14, 127, 60),  /* (JIANT 0.6.51) below 0 in time: 4BAR .. 1/32 (N_LSYNC) */
    [P_LWAVE] = PE(PL_WAVE, N_LWAVE, 0),
    [P_LPHASE] = PD(PL_PHASE, F_INT, -1, 127, 0),   /* (JIANT 0.6.51) -1: FREE, never restarted by a note */
    [P_LFADE] = PD(PL_FADE, F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD(PL_PITCH, F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD(PL_FILTER, F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD(PL_SHAPE, F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD(PL_AMP, F_PCT, 0, 127, 0),
    [P_AMODE] = PE(PL_MODE, N_AMODE, 0),
    [P_ARATE] = { PL_RATE, F_ENUM, 0, 9, 2, PN(N_DIV)},
    [P_AOCT] = PD(PL_OCT, F_INT, 1, 4, 1),
    [P_AGATE] = PD(PL_GATE, F_PCT, 1, 127, 64),
    [P_ASWING] = PD(PL_SWING, F_PCT, 0, 100, 0),
    [P_APROB] = PD(PL_PROB, F_PCT, 0, 127, 127),
    [P_AHOLD] = PE(PL_HOLD, N_ONOFF, 0),
    [P_AORDER] = PE(PL_ORDER, N_ORDER, 0),
    [P_ROOT] = PD(PL_ROOT, F_NOTE, 0, 11, 0),
    [P_SCALE] = PE(PL_SCALE, N_SCALE, 0),
    [P_QUANT] = PE(PL_QUANT, N_QUANT, 0),
    [P_TRANS] = PD(PL_TRANS, F_SEMI, -24, 24, 0),
    [P_SLEN] = PD(PL_LEN, F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = { PL_DIV, F_ENUM, 0, 9, 2, PN(N_DIV)},
    [P_SSWING] = PD(PL_SWING, F_PCT, 0, 100, 0),
    [P_SGATE] = PD(PL_GATE, F_PCT, 1, 127, 64),
    [P_DIST] = PD(PL_DIST, F_PCT, 0, 127, 0),
    [P_CHOR] = PD(PL_CHORUS, F_PCT, 0, 127, 0),
    [P_DLY] = PD(PL_DLY, F_PCT, 0, 127, 0),
    [P_REV] = PD(PL_REV, F_PCT, 0, 127, 0),
    [P_VOICE] = PE(PL_VOICE, N_VOICE, 0),
    [P_GLIDE] = PD(PL_GLIDE, F_TIME, 0, 127, 0),
    [P_GLMODE] = PE(PL_MODE, N_GLMODE, 0),
    [P_PRIO] = PE(PL_PRIO, N_PRIO, 0),
    [P_MSTART] = PD(PL_M_STRT, F_PCT, 0, 127, 0),     /* (3.5) 0: every note starts at once, as before */
    [P_NRATE] = PE(PL_N_RATE, N_NRATE, 5),            /* (3.5) the random wander's hold: 46 ms, tempo-synced */
    [P_ALLOC] = PE(PL_ALLOC, N_ALLOC, 0),
    [P_DETUNE] = PD(PL_DETUNE, F_INT, 0, 127, 40),
    [P_PAN] = PD(PL_PAN, F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE(PL_MUTE, N_ONOFF, 0),
    [P_APDEP] = PD(PL_DEPTH, F_PCT, 0, 127, 0),       /* (JIANT 0.6.9) AUTO PAN (core.h: the old SLICER's slots) */
    [P_APRATE] = PD(PL_RATE, F_LFOHZ, 0, 127, 2),    /* (BEAT: 0..7, page_desc AP_BEAT) */
    [P_APWAVE] = { PL_WAVE, F_ENUM, 0, 6, 1, PN(N_LWAVE)},   /* AUTO PAN's seven: N_LWAVE's first seven */
    [P_APSYNC] = PE(PL_SYNC, N_APSYNC, 1),
#define MSLOT(k) [P_M##k##SRC] = PE(PL_SRC##k, N_MSRC, 0), [P_M##k##DST] = PE(PL_DEST##k, N_MDST, 0), \
                 [P_M##k##AMT] = PD(PL_AMT##k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4),
#undef MSLOT
/* the OP ENV / OP LEVEL values of DIGITAL (ids 61..80): with FELUCCA_FM4 its operator envelopes; without it
 * inert, on no page and in no editor layout, read only when a DIGITAL sound converts (fm4_convert.c). Their labels
 * stay: the editor's library files key parameters by label ("ATK#2" ..), so an old file's values still find them */
#define FMOP(k) [P_FM##k##_ATK] = PD(PL_ATK, F_TIME, 0, 127, 0), \
                [P_FM##k##_DEC] = PD(PL_DEC, F_TIME, 0, 127, 0), \
                [P_FM##k##_SUS] = PD(PL_SUS, F_PCT, 0, 127, 127), \
                [P_FM##k##_REL] = PD(PL_REL, F_TIME, 0, 127, 0), \
                [P_FM##k##_LEVEL] = PD(PL_LEVEL, F_PCT, 0, 127, 127)
    FMOP(1), FMOP(2), FMOP(3), FMOP(4),
#undef FMOP
    [P_SOFS] = PD(PL_OFFSET, F_INT, -32, 32, 0),    /* the sequence played OFS steps later (seq.c seq_src) */
    [P_POFS] = PD(PL_PITCH, F_SEMI, -24, 24, 0),   /* its notes PIT semitones up (not on a kit) */
/* the DRUM engine's lane levels (eng_drum.c, #97): 100 % = the kit as designed (the sound before 1.1) */
#define LANE(k, l) [P_LN0 + (k)] = PD(l, F_PCT, 0, 127, 127)
    LANE(0, PL_KICK), LANE(1, PL_SNARE), LANE(2, PL_CLAP), LANE(3, PL_HATCL),
    LANE(4, PL_HATOP), LANE(5, PL_TOM), LANE(6, PL_RIM), LANE(7, PL_BELL),
#undef LANE
    [P_DTYPE] = PE(PL_TYPE, N_DTYPE, 0),         /* the DIST model: SOFT TAPE HEARTH FLUX FOLD (fx.c) */
    [P_DTONE] = PD(PL_TONE, F_BIPCT, -64, 63, 0),   /* .. its tone: darker / brighter */
    [P_MSLEN] = PD(PL_LEN, F_STEPS, 1, 16, 16),  /* (JIANT) the modulation sequence (mod.c MS_STEP) */
    [P_MSDIV] = { PL_DIV, F_ENUM, 0, 9, 2, PN(N_DIV)},
    [P_MSSLW] = PD(PL_SLEW, F_PCT, 0, 127, 0),
#define MSTEP(k) [P_MS0 + (k)] = PD(PL_LEVEL, F_PCT, 0, 127, 0)
    MSTEP(0), MSTEP(1), MSTEP(2), MSTEP(3), MSTEP(4), MSTEP(5), MSTEP(6), MSTEP(7),
    MSTEP(8), MSTEP(9), MSTEP(10), MSTEP(11), MSTEP(12), MSTEP(13), MSTEP(14), MSTEP(15),
#undef MSTEP
    [P_FTYPE] = PE(PL_TYPE, N_FTYPE, 0),         /* (JIANT 0.5) the filter: LP (as before) HP BP COMB */
    [P_LSHP] = PD(PL_CURVE, F_BIPCT, -64, 63, 0),  /* (v1.12.5) the LFO's phase bend: quicker off the line .. slower */
    [P_HARM] = PD(PL_TILT, F_BIPCT, -64, 63, 0),   /* (v1.12.4) the per-voice spectral tilt: dark .. bright, 0 OFF */
    [P_FCUT] = PD(PL_CUT, F_CUTOFF, 0, 127, 127),  /* .. the other engines' (on the part): open, */
    [P_FRES] = PD(PL_RES, F_PCT, 0, 127, 0),       /* no resonance: out of the chain (its drive: DIST, the part's) */
};

static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD(PL_BPM, F_BPM, 40, 240, 120),
    [G_SWING] = PD(PL_SWING, F_PCT, 0, 100, 0),
    [G_CLOCK] = PE(PL_CLOCK, N_CLOCK, 0),
    [G_TUNE] = PD(PL_TUNE, F_INT, -50, 50, 0),
    [G_DTIME] = PE(PL_TIME, N_DTIME, 1),                 /* (JIANT 0.4: past the divisions, free times) */
    [G_DFDBK] = PD(PL_FEEDBK, F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD(PL_TONE, F_PCT, 0, 127, 64),        /* (JIANT 0.4, was COLR + HPF) the repeats: below 64 darker, above
                                                        * thinner (64 open) */
    [G_DMIX] = PD(PL_MIX, F_PCT, 0, 127, 90),
    [G_RSIZE] = PD(PL_SIZE, F_PCT, 0, 127, 90),
    [G_RDAMP] = PD(PL_DAMP, F_PCT, 0, 127, 60),
    [G_CRATE] = PD(PL_RATE, F_CHHZ, 0, 127, 40),    /* (this phase) 0.05 .. 6.00 Hz: CH_INC, see core.h */
    [G_CDEPTH] = PD(PL_DEPTH, F_PCT, 0, 127, 60),
    [G_MIDI] = { PL_MIDI, F_ENUM, 0, 1, 0, PN(N_CLOCK_1)},   /* USB, TRS: N_CLOCK's last two */
    [G_DREL] = PD(PL_REL, F_PCT, 0, 100, 30),     /* DUCK's release: 40 .. 600 ms (fx.c duck_block) */
    [G_ROUTE] = PE(PL_ROUTE, N_ROUTE, 0),          /* (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_INFO] = PD(PL_CPU, F_INT, 0, 0, 0),
    [G_SLOT] = PD(PL_SLOT, F_INT, 1, 4, 1),
    [G_NAME] = PE(PL_NAME, N_DASH, 0),
    [G_LOAD] = PE(PL_LOAD, N_GO, 0),
    [G_SAVE] = PE(PL_SAVE, N_GO, 0),
    [G_ENGSEL] = PE(PL_ENG, N_ENGNAME, 0),
    [G_CLIP] = PD(PL_CLIP, F_PCT, 0, 100, 0),     /* the master clipper: drive x1 .. x4 into the soft clip */
    [G_CLRSEQ] = PE(PL_CLRSQ, N_GO, 0),
    [G_INITSND] = PE(PL_INIT, N_GO, 0),
    /* the reverb's model on the REVERB page: the id of the old GM drum channel (G_DRCH, inert since 1.0) */
    [G_RTYPE] = PE(PL_TYPE, N_RTYPE, 0),
    /* (JIANT) the drum bus and the kick's ducking (fx.c, eng_drum.c); the ids of the GM drum part's level and
     * reverb send, inert since 1.0 */
    [G_PUNCH] = PD(PL_PUNCH, F_PCT, 0, 100, 0),    /* DRUM fattened: up to +5 dB the first 4 ms, the body +3 dB (0.5) */
    [G_DUCK] = PD(PL_DUCK, F_PCT, 0, 100, 0),     /* the kick ducks the other parts: up to -18 dB */
    /* (JIANT, FUNB) the buses: not in a project's header (project.c: after the punch-in lane) */
    [G_CSTER] = PD(PL_STEREO, F_BIPCT, -64, 63, 0), /* (0.6.9) the CHORUS's stereo: 0 as before, -64 mono, 63 ~2x (was G_DHPF) */
    [G_WIDTH] = PD(PL_WIDE, F_PCT, 0, 127, 0),    /* the delay's right echo up to 1/32 later, the chorus's taps apart */
    [G_DTYPE] = { PL_TYPE, F_ENUM, 0, 1, 0, PN(N_DLYTYPE)},   /* (0.6.90) ANALOG (saturating, resonant, past 100 % grows) / DIGITAL */
    [G_CTYPE] = { PL_TYPE, F_ENUM, 0, 2, 0, PN(N_CHOTYPE)},   /* (QG-1) the chorus bus: the ensemble / a PHASER; (4.0)
                                                          * the FLANGER (two bits in a project's DT block) */
    [G_DPING] = { PL_PING, F_ENUM, 0, 1, 0, PN(N_ONOFF)},   /* (0.6.90) PING-PONG: the repeats left, right, left .. */
    [G_DMOD] = PD(PL_MOD, F_PCT, 0, 127, 0),      /* (0.6.89: 0, the repeats exact copies, by default) */     /* (0.6.86) the delay's drift: WOW + FLUTTER (fx.c dly_wow_adv) */
    [G_RMOD] = PD(PL_MOD, F_PCT, 0, 127, 0),      /* the reverb's modulation depth (ROOM: the combs, SPRING: its wobble) */
    [G_RRATE] = PD(PL_RATE, F_LFOHZ, 0, 127, 30), /* .. its rate */
    [G_RPRE] = PD(PL_PRE, F_INT, -24, 100, 0),    /* the reverb's pre-delay, ms (0.6.12: SHIMMER / CLOUD's AIR, -24..24, below 0) */
    [G_RFILT] = PD(PL_FILT, F_BIPCT, -64, 63, 0), /* (JIANT 0.3) the reverb's input: darker (low-pass) / brighter (low cut) */
    [G_RWIDE] = PD(PL_WIDE, F_PCT, 0, 127, 0),    /* .. its width: its combs (ROOM) / taps (SPRING) apart, left and right */
    [G_DPIT] = PD(PL_PITCH, F_SEMI, -12, 12, 0),  /* the GRAIN delay: each repeat through two grains this far up / down */
    [G_DSPRY] = PD(PL_SPRAY, F_PCT, 0, 127, 0),    /* .. their spray: each grain from a random place (0: plain delay) */
    [G_STRN] = PD(PL_ALL_TR, F_INT, -14, 14, 0),  /* (JIANT 0.4) every sequence this many steps up / down its scale (0.6.45:
                                                  * named ALL TR, was STRN: nobody knew what moved their notes) */
    [G_SLMODE] = PE(PL_MODE, N_SLCR, 0),         /* (JIANT 0.6.3) the SLICER bus (slicer.c) */
    [G_SLPAT] = PD(PL_PAT, F_INT, 1, 16, 1),
    [G_SLRATE] = PE(PL_RATE, N_SLDIV, 1),
    [G_SLDEP] = PD(PL_DEPTH, F_PCT, 0, 127, 127),
    [G_SLT1] = PE(PL_T1, N_ONOFF, 1), [G_SLT1 + 1] = PE(PL_T2, N_ONOFF, 1), [G_SLT1 + 2] = PE(PL_T3, N_ONOFF, 1),
    [G_SLT1 + 3] = PE(PL_T4, N_ONOFF, 1), [G_SLT1 + 4] = PE(PL_T5, N_ONOFF, 1), [G_SLT6] = PE(PL_T6, N_ONOFF, 1),
    [G_SLFX] = PE(PL_FX, N_ONOFF, 1),            /* the delay, reverb and chorus returns: on, the tails cut too */
    [G_SLPLEN] = PD(PL_LEN, F_INT, 1, 16, 16),
    [G_SLPQ] = PE(PL_QUANT, N_SLPQ, 1),            /* the pitch steps: every semitone / the scale's */
    [G_SLP0] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 1] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 2] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 3] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 4] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 5] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 6] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 7] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 8] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 9] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 10] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 11] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 12] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP0 + 13] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_SLP0 + 14] = PD(PL_PITCH, F_SEMI, -24, 24, 0), [G_SLP15] = PD(PL_PITCH, F_SEMI, -24, 24, 0),
    [G_EQMODE] = { PL_MODE, F_ENUM, 0, 4, 0, PN(N_EQMODE)},
    [G_EQFREQ] = PD(PL_FREQ, F_CUTOFF, 0, 127, 64),
    [G_EQGAIN] = PD(PL_GAIN, F_BIPCT, -24, 24, 0),
    [G_EQQ] = PD(PL_Q, F_PCT, 0, 127, 64),
    [G_MWIDTH] = PD(PL_M_WIDE, F_PCT, 0, 127, 64),
    [G_GLEN] = PD(PL_LINK, F_STEPS, 0, NSTEP, 0),   /* (FASE 6/8) GLOB > LENGTH: 0 off, 1..64 links every pattern */
};

/* (2.1) P_LRTRG on a LOFI track: the formula's clock. NOTE (the default) starts every note from the formula's
 * designed start, which is what every factory LOFI BYTE/FLOAT sound expects; FREE leaves the formula running on
 * the track clock and each note joins it where it is, so successive notes land on different points of it (the way
 * bytebeat is heard when it is left running). It was a plain ON/OFF called RTRG whose ON only mattered on a
 * retrigger of a sounding voice -- in POLY, where every note is a fresh voice, it changed nothing at all. */
static const char *const N_TCLK[] = {"NOTE", "FREE", 0};
static const param_desc_t LOFI_RTRG = { PL_T_CLK, F_INT, 0, 1, 0, PN(N_TCLK)};
/* (FASE 3) WAVETABLE's phase MODE, in the same retired slot: SINE is the warp the engine always had (bit for
 * bit), KNEE/HOLD/X2 replace the shape of the bend WARP asks for. WARP itself stays on CHARACTER 1 and is the
 * depth every mode reads, so the matrix and the LFO move it as before. */
static const char *const N_WTMODE[] = {"SINE", "KNEE", "HOLD", "X2", 0};
static const param_desc_t WTMODE_DESC = { PL_MODE, F_ENUM, 0, 3, 0, PN(N_WTMODE)};
/* (FASE 3) ADDITIVE > DRAW: the level of each of the eight partials. Stored in DRUM's LEVELS slots (P_LN0..7),
 * which a non-DRUM track never reads; 127 is the profile untouched, so every existing sound renders bit for bit. */
#define AD_DESC(k) {PL_H##k, F_PCT, 0, 127, 127, PN_NONE}
static const param_desc_t AD_DRAW[8] = {AD_DESC(1), AD_DESC(2), AD_DESC(3), AD_DESC(4),
                                        AD_DESC(5), AD_DESC(6), AD_DESC(7), AD_DESC(8)};
/* (FASE 5b) ANALOG > SYNC / SUB: two knobs in the same two slots AD_DRAW's first two use (P_LN0, P_LN1), which a
 * DRUM track reads as its kit's levels and no other engine read before. SYNC 0 is osc 2 free -- the sound every
 * ANALOG preset has -- and 1..127 multiplies osc 2's rate by 1..8.9 while osc 1 restarts it, the hard sync the
 * SYNC wave does with INT/DTN. SUB is an octave-down sine at that level. Both 0 by default: every existing
 * sound renders sample for sample -- and so does an old project, whose 100 % in those bytes is handed down from
 * DRUM's LEVELS: the knob is F_PCTINV, its neutral is the stored 127, and eng_analog.c reads the distance from
 * there (an_sync / an_sub), so 127 there means 0 here. */
static const param_desc_t AN_SYNC = { PL_SYNC, F_PCTINV, 0, 127, 127, PN_NONE};
static const param_desc_t AN_SUB = { PL_SUB, F_PCTINV, 0, 127, 127, PN_NONE};
static const param_desc_t TRK_CHANCE = { PL_CHANCE, F_PCTINV, 0, 127, 0, PN_NONE};   /* (0.6.37) P_TCHAN: 0 = 100 % */
static const param_desc_t MORPH_DESC = { PL_MORPH, F_PCT, 0, 127, 0, PN_NONE};   /* (0.6.45) P_MORPH */
/* (ETAPA 1 XIP 2026-12-11) C.LEN IS A NUMBER, SO IT IS NOT A TABLE. The list was 65 pointers -- 260 B -- to
 * 64 strings that spell their own index: "OFF" then "1".."64". The only reader of a name list is
 * param_format, which now prints the value itself when an F_ENUM has no list; the bytes of the table and of
 * its strings leave the image and the card reads the same words it read. */
static const param_desc_t CLEN_DESC = { PL_C_LEN, F_ENUM, 0, 64, 0, PN_NONE};   /* (0.6.47) P_CLEN */
static const param_desc_t DXIMG_DESC = { PL_IMAGE, F_INT, 0, 127, 0, PN_NONE};       /* (0.6.48) P_DXIMG */
static const char *const N_MUTBARS[] = {"OFF", "1", "2", "4", "8", "16", "32"};
static const char *const N_MUTMODE[] = {"ORBIT", "DRIFT"};
static const param_desc_t MUT_DESC[4] = {                /* (0.6.43) MUTATE: P_MSND P_MPAT P_MAMT P_MMODE */
    { PL_SOUND, F_ENUM, 0, 6, 0, PN(N_MUTBARS)}, { PL_PATTERN, F_ENUM, 0, 6, 0, PN(N_MUTBARS)},
    { PL_AMOUNT, F_PCT, 0, 127, 0, PN_NONE}, { PL_MODE, F_ENUM, 0, 1, 0, PN(N_MUTMODE)}};
static const char *const N_CHRD[] = {"OFF", "TRIAD", "7TH", "ADD9", "SUS2", "SUS4", "MAJ", "MIN", "7", "MAJ7", "MIN7",
                                     "POWER", 0};
static const char *const N_CVOI[] = {"CLOSE", "LEAD", "OPEN", "+BASS", "DROP2", "DROP3", "QUART", "SPREAD", 0};
static const param_desc_t CHORD_DESC[3] = {              /* (0.6.81) SCL > CHORD: P_CHRD P_CVOI P_CSTR */
    { PL_CHORD, F_ENUM, 0, 11, 0, PN(N_CHRD)}, { PL_VOICING, F_ENUM, 0, 7, 0, PN(N_CVOI)}, { PL_STRUM, F_PCT, 0, 127, 0, PN_NONE}};
static const param_desc_t HUM_DESC[3] = {                /* (0.6.87) SEQ > HUMAN: P_HVEL P_HTIM P_HGAT (127 = 0 %) */
    { PL_VEL, F_PCTINV, 0, 127, 127, PN_NONE}, { PL_TIME, F_PCTINV, 0, 127, 127, PN_NONE}, { PL_GATE, F_PCTINV, 0, 127, 127, PN_NONE}};
static const param_desc_t RECQ_DESC = { PL_REC_Q, F_PCT, 0, 127, 0, PN_NONE};   /* (ETAPA 2) P_HRQ: 0 % by default, the played timing is kept; 100 % snaps to the grid */
/* (FASE 2) a CHARACTER slot's descriptor for an engine (0: the engine does not have that slot) */
static const param_desc_t *ch_desc(const engine_t *e, uint32_t k)
{
    return e->ch && k < e->ch_n ? &e->ch[k] : 0;
}
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)]; /* (FASE 8 2026-12-10) read once: eight branches asked the
                                     * table for the same engine, and each call is an index, a scale and a load */
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    if (id == P_X0 || id == P_X1) {                   /* (FASE 2) CHARACTER 1 / 2 */
        const param_desc_t *d = ch_desc(e, id == P_X0 ? 0u : 1u);
        if (d)
            return d;
    }
    if (id == P_MORPH && !(e == &ENG_ANALOG ||
                            e == &ENG_PHASE ||
                            e == &ENG_LOFI)) {
        const param_desc_t *d = ch_desc(e, 2u);   /* CHARACTER 3 */
        if (d)
            return d;
    }
    if (id == P_LRTRG && e == &ENG_LOFI)   /* (0.6.12) LOFI's RTRG in DIGITAL's slot */
        return &LOFI_RTRG;
    if (id == P_LRTRG && e == &ENG_WAVETABLE)   /* (FASE 3) WTABLE's phase mode */
        return &WTMODE_DESC;
    if (id >= P_LN0 && id <= P_LN7 && e == &ENG_ADDITIVE)   /* (FASE 3) DRAW */
        return &AD_DRAW[id - P_LN0];
    if (id >= P_LN0 && id <= P_LN1 && e == &ENG_ANALOG)   /* (FASE 5b) SYNC / SUB */
        return id == P_LN0 ? &AN_SYNC : &AN_SUB;
    if (id == P_TCHAN && !(FELUCCA_FM4 && t->eng_req % NENGINES == ENGI_DIGITAL))   /* (0.6.37) SHIFT's CHANCE */
        return &TRK_CHANCE;
    if (!(FELUCCA_FM4 && t->eng_req % NENGINES == ENGI_DIGITAL))   /* (0.6.43) MUTATE's four */
        switch (id) {
        case P_MSND: return &MUT_DESC[0];
        case P_MPAT: return &MUT_DESC[1];
        case P_MAMT: return &MUT_DESC[2];
        case P_MMODE: return &MUT_DESC[3];
        case P_MORPH: return &MORPH_DESC;
        case P_CLEN: return &CLEN_DESC;
        case P_DXIMG: return &DXIMG_DESC;
        case P_CHRD: return &CHORD_DESC[0];
        case P_CVOI: return &CHORD_DESC[1];
        case P_CSTR: return &CHORD_DESC[2];
        case P_HVEL: return &HUM_DESC[0];
        case P_HTIM: return &HUM_DESC[1];
        case P_HGAT: return &HUM_DESC[2];
        case P_HRQ: return &RECQ_DESC;
        default: break;
        }
    return &TP[id];
}

/* the descriptor of parameter id for engine e without the engine's desc hook (the device display
 * only; range and default are the same): what the editor protocol, user presets and projects use */
static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
    const engine_t *en = ENGINES[e < NENGINES ? e : 0u];
    if (id == P_X0 || id == P_X1) {
        const param_desc_t *d = ch_desc(en, id == P_X0 ? 0u : 1u);
        if (d)
            return d;
    }
    if (id == P_MORPH && !(en == &ENG_ANALOG || en == &ENG_PHASE || en == &ENG_LOFI)) {
        const param_desc_t *d = ch_desc(en, 2u);
        if (d)
            return d;
    }
    return id >= P_E0 ? &en->edit[id - P_E0] : &TP[id];
}

/* a stored value as the parameter takes it (projects, user presets, motion): inside d's range. FM6's SLOT is never
 * stored as a bank slot (JIANT 0.6.11, from Felucca 1.4.1): 9..40 (B1..B32) is 8, OWN, and the patch comes with what is
 * loaded */
static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    v = clamp(v, d->min, d->max);
    return d->names == PN_N_FM6_PATCH && v > (int32_t)FM6_OWN ? (int32_t)FM6_OWN : v;
}

/* v is a value a knob passes over: an alias, or one of FM6's bank slots without a voice */
static int enum_skip(const param_desc_t *d, int32_t v)
{
    return d->names == PN_N_FM6_PATCH && !fm6_slot_ok(v);
}
/* a knob moved an F_ENUM from `from` to v: past any value it skips in that direction; with none left to the end, the
 * last one it does not skip on the way from `from` (else `from`) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

/* #48: the note divisions in the order of their length, longest first (triplets between their neighbours), on the
 * knobs and the gauges; the stored values (N_DIV, N_SLDIV indices: projects, presets, the editor protocol) stay.
 * -> the shown order of d's values (index: position, entry: value), 0 = the values' own order */
static const uint8_t SLDIV_ORDER[6] = {0, 3, 1, 4, 2, 5};              /* 1/8 8T 1/16 16T 1/32 32T */
static const uint8_t RWAVE_ORDER[8] = {5, 6, 0, 1, 2, 3, 4, 7};   /* (JIANT 0.4) LOFI's WAVE: BYTE first (0.5.1: FLOAT
                                                         * next), then PLS .. WRAM and SYNC (FASE 6, eighth value:
                                                         * the order table kept seven, so the last rank read 1 B
                                                         * past it -- a real out-of-bounds read, fixed in FASE 1) */
static const uint8_t DTIME_ORDER[58] = {9, 8, 7, 6, 0, 1, 4, 2, 5, 3, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57};   /* 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32 (the
                                                         * divisions' order, 10 entries), then the free times */
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == PN_N_SLDIV ? SLDIV_ORDER : d->names == PN_N_DTIME ? DTIME_ORDER :
           d->names == PN_N_RWAVE ? RWAVE_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)   /* v's place in the shown order (+ min): the gauges */
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    if (d->fmt == F_PCTINV) return d->max + d->min - v;   /* (the gauge full at 0) */
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
/* a knob turned `steps` (signed) from v: clamped, over the shown order, past aliases (enum_step) */
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (d->fmt == F_PCTINV) steps = -steps;         /* (right: more chance, less skipped) */
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

/* (V10.38, adapted) a random interval stays musical: unison, fourth, fifth, octave (and the octave and
 * fifth some factory sounds use), up or down, inside the descriptor's range. A value outside it falls
 * back to unison; param_semi_snap finds the nearest one for a preset the generator keeps. */
int32_t param_semi_pick(uint32_t r, int32_t lo, int32_t hi)
{
    static const int8_t SEMI_OK[12] = {0, 7, 12, -12, 5, -5, -7, 0, 7, 19, -19, 0};
    int32_t v = SEMI_OK[r % 12u];
    return v < lo || v > hi ? 0 : v;
}

int32_t param_semi_snap(int32_t v)
{
    static const int8_t C[9] = {0, 5, -5, 7, -7, 12, -12, 19, -19};
    uint32_t i;
    int32_t best = 0;
    for (i = 1; i < 9u; i++)
        if ((C[i] - v) * (C[i] - v) < (best - v) * (best - v))
            best = C[i];
    return best;
}

/* value string (<= 5 chars) and unit for a parameter value */
/* (P1 FASE 3/12, 2026-12-29) TWO BODIES, NOT FOUR. F_BIPCT and F_SEMI printed the same signed number twice -- the
 * value, then a second format of it behind a '+' -- and F_LFOHZ and F_CHHZ printed their Hz with the same two
 * branches. `param_format` is in `params.c`, which the build counts in `core + unattributed` (the module at its cap),
 * and the four copies were 60 bytes of it. These two helpers hold the same text: the same digits, the same sign, the
 * same unit. */
static void fmt_plus(char *val, int32_t v)               /* the value, with a '+' in front when it is above zero */
{
    if (v > 0) {
        val[0] = '+';
        fmt_int(val + 1, v);
    } else {
        fmt_int(val, v);
    }
}

static void fmt_hz(char *val, uint32_t h)                /* 0.00..9.99 Hz, then 10.0 Hz up in one decimal */
{
    if (h < 1000u)
        fmt_fix(val, (int32_t)h, 2);
    else
        fmt_fix(val, (int32_t)(h / 10u), 1);
}

static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d == &TP[P_LPHASE] && v < 0) {                  /* (0.6.51) the LFO's PHASE FREE */
        str_cpy(val, "FREE", 6);
        fmt_named = 1;
        return;
    }
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 || d->max == 120 ? v : (v * 100 + 63) / 127);   /* (0.6.86: DLY FEEDBK 0..120 %, 100 the
                                                                              * loop's gain 1) */
        *unit = "%";
        break;
    case F_PCTINV:
        fmt_int(val, ((d->max - v) * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_BIPCT:
        /* (v1.12.1) BOTH ENDS READ 100 %. The range is -64..63, so one denominator cannot serve both: v * 100 / 64
         * gave 98 % at the knob's top (v = 63) and -100 % at its foot, which is what PITCH, FILTER and SHAPE of
         * LFO DEST showed -- and PAN, AMT and every other bipolar with them. Each side is measured against its own
         * end, so the top reads +100 % and the bottom -100 %. */
        fmt_plus(val, v < 0 ? v * 100 / 64 : v * 100 / 63);
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            else
                fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (v < 0) {                                    /* (0.6.51) the LFO in time */
            str_cpy(val, N_LSYNC[(uint32_t)(-v - 1) % 14u], 6);
            break;
        }
        fmt_hz(val, h);
        *unit = "Hz";
        break;
    }
    case F_CHHZ: {                                  /* (this phase) the CHORUS's RATE, capped at 6.00 Hz */
        fmt_hz(val, CH_HZ_X100[v < 0 ? 0 : v > 127 ? 127 : v]);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            /* (FASE 2, 2026-12-20) THE TABLE HAS 128 ENTRIES AND v IS A STORED INT16. An older user preset's
             * record keeps its values in int16 fields, and a restored one could hand this branch 130: the read
             * then went past the table's end (UBSan: "index 128 out of bounds for type 'const int16_t[128]'",
             * ASan: a global-buffer-overflow in LEVEL_DB_X10). LEVEL's own range is 0..127, so anything above takes
             * the top entry, which is what a knob at its end shows. */
            fmt_fix(val, LEVEL_DB_X10[v > 127 ? 127 : v], 1);
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_plus(val, v);
        *unit = "st";
        break;
    case F_ENUM:
        /* (this phase) EIGHT CHARACTERS, NOT FIVE. The cap was 6 bytes, so a choice whose name did not fit it was
         * truncated in the STRING itself -- CHORUS read "CHORU", REVERB's SPRING "SPRIN" -- and the four cards
         * drew the fragment as if it were the name. Every caller's buffer is 12 bytes (the smallest that reaches
         * this branch is 10, on a numeric-only site), so the name is kept whole up to eight characters and the
         * card's own fit (the small face, then an ellipsis) decides the rest. */
        {   const char *const *nm = param_names(d);         /* (ETAPA 1 XIP) no list: the value, OFF at 0 (C.LEN) */
            if (!nm) {
                if (v <= 0)
                    str_cpy(val, "OFF", 6);
                else
                    fmt_int(val, v);
                break;
            }
            str_cpy(val, nm[(uint32_t)(v < d->min ? d->min : v > d->max ? d->max : v)], 9);
        }
        break;   /* no F_ENUM descriptor ever carried a unit: the three that did are F_STCLK / F_CENTK */
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        /* (FASE 2, 2026-12-20) A NEGATIVE VALUE MUST NOT INDEX BACKWARDS. `v % 12` on a negative v stays negative
         * in C (a stored -8 gave -8), so the read went *before* N_NOTE's twelve pointers: UBSan names it "index
         * -8 out of bounds for type 'const char *const[12]'", ASan a global-buffer-overflow. The modulo is done on
         * the unsigned value; the note a knob below zero shows is the one the same distance above it holds. */
        str_cpy(val, N_NOTE[(uint32_t)v % 12u], 6);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    default:
        {   const char *const *nm = param_names(d);
            if (nm) {                           /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (nm[k])
                k++;
            str_cpy(val, nm[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 6);
            } else {
                fmt_int(val, v);
            }
        }
        *unit = param_unit(d);
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK };   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_MOD, GR_PATS, GR_SONG, GR_TOOLS, GR_CHANCE, GR_MOTION, GR_EVENTS, GR_DXSND, GR_MSEQ, GR_SLPIT,
       GR_FMOP, GR_FMOP2, GR_FMENV,
       GR_COMP, GR_MUTATE, GR_MORPH, GR_DXIMG, GR_FUGUE, GR_SHAPE, GR_DIAG,
       GR_SCL_SCALE, GR_SCL_CHORD, GR_SCL_TUNE, GR_FX_BUSES, GR_SEQTOOLS, GR_MACROS, GR_TILT,          /* (FASE EXTRA) MODMAP removed: nine screens in FAM_LFO */
       GR_SCENES, GR_FILTER, GR_DRAW, GR_WTPHASE, GR_CHORUS, GR_GLIDE, GR_ECHO,
       GR_DLY, GR_LEVELS, GR_BARS, GR_RTRG, GR_SYNCW};                                    /* (FASE 7) appended like every one before it: no stored number moves */   /* (FASE 1/10) GR_GLIDE: the portamento in
                                     * perspective on VOICE and VOICE 2, appended like the ones before it */   /* (v1.8.5) the MORPH rail, appended as GR_TILT was: no stored number moves */   /* (v1.12.7)
                                     * GR_TILT: the response TILT draws on its own page, appended so every stored /
                                     * internal number above keeps its meaning */   /* (FASE 8) MACROS: M1..M4 */   /* (6.1) SCL's three pages and FX>
                                     * BUSES: the routing console (ui_scl.c, ui_fxb.c) */   /* (2.8) SCL's tools: the
                                     * scale's notes and intervals, the chords the key has, their voicings, the
                                     * intervals from the root, the degrees' progressions and the keys (ui_graph.c) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;
/* (FASE 7) SCL > TUNE: the profile (N_TUNE, tune.c), the note of the circle being edited, its deviation and the
 * whole profile's offset. The three are numbers a knob can hold; tune_ui_sync() is what turns them into sound. */
static const param_desc_t TSLOT_DESC = PE(PL_PROFILE, N_TUNE, 0);
static const param_desc_t TNOTE_DESC = PD(PL_NOTE, F_NOTE, 0, 11, 0);
static const param_desc_t TCT_DESC = PD(PL_CENTS, F_SEMI, -99, 99, 0);
static const param_desc_t TALL_DESC = PD(PL_REF, F_SEMI, -99, 99, 0);
/* (FASE 7) .. and they are the page's own four numbers, not song parameters: page_desc hands the encoders what
 * tune.c keeps, the way GR_MOD's KNOB 1 is the slot (tests/control_map knows the page as one of those). */
/* (6.1) FX > BUSES: the link KNOB 1 selects, and the ids KNOB 2..4 edit for it (page_desc). Its rows are the
 * parameters the other FX pages already own, so the console sets exactly what the engine reads. */
static const char *const N_FXBT[] = {"TRACK", "BUSES", "DLY", "REV", "CHO", "SLI", "PUNCH", "MASTER"};
static const param_desc_t FXBT_DESC = PE(PL_VIEW, N_FXBT, 0);
/* (this round) it opens on BUSES, not on TRACK. The page's three blocks print the three bus globals and its
 * knobs 2..4 edit the selected link: on TRACK they edited one track's sends while the numbers stood still, which
 * is the "always 60 / 90 / 60" report. KNOB 1 still walks every link. */
static int16_t fxb_tab = 1;
int fxb_sel(void) { return fxb_tab; }
void fxb_step(int32_t d)
{
    fxb_tab = (int16_t)clamp((int32_t)fxb_tab + d, 0, (int32_t)(sizeof N_FXBT / sizeof N_FXBT[0]) - 1);
}

/* (0.6.18) GLO > SYSTEM's TRKS: how many tracks play, the setting of MENU > AUDIO > TRACKS (ui.c ui_rec_prefs bit 7,
 * kept with the settings, not in the song). An id past the globals (no song.g of its own): trks_ui mirrors the setting
 * (ui.c rp_apply), a turn writes it back (ui_input.c knob_turn) */
#define G_TRKS 0xFEu
static const char *const N_TRKS[] = {"4 TRK", "5 TRK"};   /* (3.4) ECO / BALANCED: ui.c ui_trks (FASE 1: five is the ceiling) */
static const param_desc_t TRKS_DESC = PE(PL_TRACKS, N_TRKS, 0);
static int16_t trks_ui;
/* (0.6.30) .. and LOAD, next to it (ui.c ui_load, voice.c sys_load): the heavy parts lightened or gone while they
 * sound, ECO the lightest. load_ui mirrors it as trks_ui does */
#define G_LOADP 0xFDu
/* (FASE 8) MACROS: the project's M1..M4 (mod.c macro_v), the matrix's sources M1..M4. They are not song.g: the
 * page reads them from the matrix and writes them back (ui_input.c), so the knob, the LFO-held layer and the
 * matrix always show the same number. */
#define G_MAC1 0xF9u
#define G_MAC2 0xFAu
#define G_MAC3 0xFBu
#define G_MAC4 0xFCu
static uint32_t macro_get(uint32_t i);            /* (mod.c, included after this file) */
static void macro_set(uint32_t i, int32_t v);
static int16_t macro_ui[4];
static const param_desc_t MAC1_DESC = PD(PL_M1, F_PCT, 0, 127, 0);
static const param_desc_t MAC2_DESC = PD(PL_M2, F_PCT, 0, 127, 0);
static const param_desc_t MAC3_DESC = PD(PL_M3, F_PCT, 0, 127, 0);
static const param_desc_t MAC4_DESC = PD(PL_M4, F_PCT, 0, 127, 0);
static const param_desc_t *const MAC_DESC[4] = {&MAC1_DESC, &MAC2_DESC, &MAC3_DESC, &MAC4_DESC};
#define IS_MAC_ID(id) ((id) >= G_MAC1 && (id) <= G_MAC4)
/* (FASE 6) MORPH SCENES: the page's four controls. Not song.g and not p[] - a scene is a copy of the sound
 * (morph.c) - so the page reads and writes it through morph.c's own state, the way MACROS does with the
 * matrix's M1..M4. F5..F8: virtual ids, past every song.g the stores carry */
#define G_MSCP 0xF5u
#define G_MSCA 0xF6u
#define G_MSCB 0xF7u
#define G_MSCG 0xF8u
#define IS_MSC_ID(id) ((id) >= G_MSCP && (id) <= G_MSCG)
static const char *const N_MSCS[] = {"1", "2", "3", "4"};
/* (v1.8.5) KNOB 4's list: the two captures of the edit buffer, DIFF (reserved), then A < T1..T6 and
 * B < T1..T6 -- an end taken from another track's sound (morph.c msc_capture_trk). 16 entries: an encoder
 * walks them, the card shows the four-character name */
static const char *const N_MSCG[] = {"--", "STORE A", "STORE B", "DIFF",
                                     "A < T1", "A < T2", "A < T3", "A < T4", "A < T5", "A < T6",
                                     "B < T1", "B < T2", "B < T3", "B < T4", "B < T5", "B < T6"};
static const param_desc_t MSCP_DESC = PD(PL_MORPH, F_PCT, 0, 127, 64);
static const param_desc_t MSCA_DESC = PE(PL_A, N_MSCS, 0);
static const param_desc_t MSCB_DESC = PE(PL_B, N_MSCS, 1);
static const param_desc_t MSCG_DESC = PE(PL_SCENE, N_MSCG, 0);
static const char *const N_LOAD[] = {"ECO", "LITE", "FULL"};
static const param_desc_t LOAD_DESC = PE(PL_LOAD, N_LOAD, 2);
static int16_t load_ui;
/* (FASE 1/10) THE PAGES' TITLES BY OFFSET. page_t carried a 4-byte pointer to a title and 0 B of padding
 * behind it (12 B a page, 1092 B for 91 pages); an offset is 2 B and drops the struct's alignment to 2, so a page
 * is 10 B and the table 910 B -- 182 B less with the same titles, read through PG_TITLE(). */
/* the two pages ui_layer.c keeps of its own (LY_SCL, LY_SEQ): their titles are offsets too */

static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ELOOP}},   /* JIANT 0.4: LOOP */
    {"ENV CURVE", FAM_ENV, SC_TRACK, GR_ADSR, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v2.29.1) ECRV had no home of its own:
                                     * it was a matrix destination only, so the attack's shape a version added was
                                     * invisible unless the player opened MOD and found it in the DEST list. KNOB 1 is
                                     * the curve (page_desc), stored in a matrix slot with no source (mod.c
                                     * mod_ecrv_set), which is the same number MOD shows. The graph is the ENV's
                                     * own GR_ADSR, so nothing new is drawn and no layer or gradient changed.
                                     * (after ENV DEST, so the hand that knows the section finds the two pages it
                                     * had where they were and the new one at the end) */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE}},
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
    {"LFO CURVE", FAM_LFO, SC_TRACK, GR_LFO, {P_LSHP, P_X2, P_X3, P_LPHASE}},   /* (3.0) the fourth card is RETRIG:
                                     * the LFO's PHASE read as OFF/ON (page_desc), because a note restarting the LFO at
                                     * PHASE or joining it free is what the retrigger is -- one page for the LFO's shape, its
                                     * edge, its sign and when it starts */   /* (this phase) SLEW and INVERT live here
                                     * with CURVE: one page for the LFO's shape, its edge and its sign, instead of
                                     * a page for the bend and an almost empty one for the other two */   /* (v1.12.5) the LFO's phase bent: the
                                     * graph is the LFO's own, so turning the knob bends the drawn wave as it bends
                                     * the sound -- the same lfo_wave draws both. Below 0 the cycle sits longer at
                                     * its start, above 0 it leaves at once and lingers at the end: SAW becomes an
                                     * exponential ramp, TRI leans, a square starts to breathe. 0 draws and sounds
                                     * exactly as before */
    {"MOD", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},   /* KNOB 1: the slot (mod_ui_slot) */
    {"MSEQ", FAM_LFO, SC_TRACK, GR_MSEQ, {0xFF, P_MS0, P_MSLEN, P_MSSLW}},   /* JIANT: KNOB 1 the step (ms_ui_step) */
    {"MSEQ 2", FAM_LFO, SC_TRACK, GR_NONE, {P_MSDIV, 0xFF, 0xFF, 0xFF}},
    {"MACROS", FAM_LFO, SC_GLOBAL, GR_MACROS, {G_MAC1, G_MAC2, G_MAC3, G_MAC4}},   /* (FASE 8) M1..M4: what the
                                     * matrix's sources of the same name read, KNOB 1..4 */
    {"SCENES", FAM_LFO, SC_TRACK, GR_SCENES, {G_MSCP, G_MSCA, G_MSCB, G_MSCG}},   /* (FASE 6) four scenes of this
                                       * track's sound and the position between A and B (morph.c) */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"BUSES", FAM_FX, SC_GLOBAL, GR_FX_BUSES, {G_CSTER, G_DMIX, G_RSIZE, G_CDEPTH}},   /* (FASE 3 VISUAL) the empty
                                     * plate was KNOB 1 of the console: the chorus stereo belongs to the same buses */   /* (6.1) the routing console:
                                     * KNOB 1 the link, 2..4 its parameters (page_desc) */
    {"DIST", FAM_FX, SC_TRACK, GR_NONE, {P_DIST, P_DTYPE, P_DTONE, P_LEVEL}},   /* (FASE 3 VISUAL) the fourth card
                                     * was a "--": the level that drive feeds */   /* JIANT: the drive's type and tone */
    {"AUTO PAN", FAM_FX, SC_TRACK, GR_NONE, {P_APDEP, P_APRATE, P_APSYNC, P_APWAVE}},   /* (JIANT 0.6.9) the track's pan swung */
    {"DLY", FAM_FX, SC_GLOBAL, GR_DLY, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},      /* (FASE 7) GR_DLY: the echo train
                                     * its own four knobs make. GR_NONE fell through to the generic plate -- four
                                     * concentric frames -- and the owner read it as "cuadrados cada vez mas chicos":
                                     * it was the fallback, and it showed nothing the bus does */
    {"DLY 2", FAM_FX, SC_GLOBAL, GR_DLY, {G_WIDTH, G_DPIT, G_DSPRY, G_DMOD}},     /* same train, same four bus values
                                     * (TIME / FEEDBK / TONE / MIX are the bus's, not this page's): the second page
                                     * keeps its own four knobs and shows the bus the same way the first one does */
    /* (MINI FASE FX 2026-12-07) THE TWO EMPTY CARDS OF THIS PAGE ARE TWO KNOBS. Slots 3 and 4 carried 0xFF and the
     * page drew two "--" plates with no control behind them -- the owner reported them as unfinished. TIME and
     * FEEDBK live in song.g like TYPE and PING, are the two values this page is about (how far the train reaches,
     * how many repeats it has), and moving them here moves the picture on this page too. */
    {"DLY 3", FAM_FX, SC_GLOBAL, GR_ECHO, {G_DTYPE, G_DPING, G_DTIME, G_DFDBK}},   /* (0.6.90) ANALOG / DIGITAL, PING-PONG */   /* JIANT: width, the grains (0.4: the low cut
                                                                                 * in DLY's TONE; G_DHPF stored, unused) */
    {"REVERB", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RPRE}},   /* TYPE: ROOM / SPRING */
    {"REVERB 2", FAM_FX, SC_GLOBAL, GR_NONE, {G_RMOD, G_RRATE, G_RFILT, G_RWIDE}},   /* JIANT: modulation, tone, width */
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_CHORUS, {G_CRATE, G_CDEPTH, G_CSTER, G_CTYPE}},   /* (this phase) the page draws
                                     * the bus: three taps at RATE, as deep as DEPTH, apart by STEREO, shaped by TYPE */   /* (0.6.9: STEREO; QG-1: TYPE) */
    /* (0.6.81) the SLICER after the buses, before MASTER: DELAY, REVERB and CHORUS nearer at hand */
    {"SLICER", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLMODE, G_SLPAT, G_SLRATE, G_SLDEP}},   /* (0.6.3) one, on a bus */
    {"SL BUS", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLT1, G_SLT1 + 1, G_SLT1 + 2, G_SLT1 + 3}},   /* what goes in */
    {"SL BUS 2", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLT1 + 4, G_SLT6, G_SLFX, 0xFF}},
    {"SL PITCH", FAM_FX, SC_GLOBAL, GR_SLPIT, {0xFF, G_SLP0, G_SLPLEN, G_SLPQ}},   /* KNOB 1 the step (sl_ui_step) */
    {"MASTER", FAM_FX, SC_GLOBAL, GR_NONE, {G_CLIP, G_PUNCH, G_DUCK, G_DREL}},   /* JIANT: clipper, drum bus, ducking */
    {"MASTER EQ", FAM_FX, SC_GLOBAL, GR_NONE, {G_EQMODE, G_EQFREQ, G_EQGAIN, G_EQQ}},   /* QG-1 v1.4: Peak/Notch/Shelf Parametric EQ */
    /* (MINI FASE FX 2026-12-07) THE THREE "--" OF THIS PAGE ARE THE EQ IT SITS BESIDE. 2/2 of the master EQ drew
     * one card and three empty plates: a page that looks unfinished on the instrument the owner plays. The three
     * values of the master EQ are the neighbours of the width (this page IS MASTER EQ 2/2), so they are here as
     * well, with the same ids the 1/2 page uses: one value, two doors, and no empty card. */
    {"STEREO M/S", FAM_FX, SC_GLOBAL, GR_NONE, {G_MWIDTH, G_EQFREQ, G_EQGAIN, G_EQQ}},            /* QG-1 v1.4: Dedicated Master Stereo Width */
    {"SCALE", FAM_SCL, SC_TRACK, GR_SCL_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_TRANS}},   /* (6.1) the note circle and
                                     * the keyboard: the key, its family and what snaps to it */
    {"CHORD", FAM_SCL, SC_TRACK, GR_SCL_CHORD, {P_CHRD, P_CVOI, P_CSTR, P_ROOT}},   /* (0.6.81) a key plays a chord;
                                     * (6.1) its voices and its strum on one page */
    {"TUNE", FAM_SCL, SC_TRACK, GR_SCL_TUNE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (FASE 7) the twelve cents of the
                                     * instrument: PROFILE, NOTE, CENTS and REF are page_desc's (tune.c) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
    {"CHARACTER", FAM_EDIT, SC_ENGINE, GR_NONE, {P_X0, P_X1, P_XCH, 0xFF}},   /* (FASE 2) the engine's own, two or
                                     * three slots; the third only on the engines without a native MORPH */
    {"RETRIG", FAM_EDIT, SC_TRACK, GR_RTRG, {P_LRTRG, 0xFF, 0xFF, 0xFF}},
    {"MORPH", FAM_EDIT, SC_TRACK, GR_MORPH, {P_MORPH, P_E0, P_HARM, P_DETUNE}},   /* (0.6.45) ANALOG PHASE LOFI: the wave
                                     * morphs. (3.0) The page had three dead knobs and three blank cards under the graph: the
                                     * wave being morphed (E0), the spectral TILT and the voices' DETUNE are the three
                                     * things that change what the crossfade sounds like, so they are the cards. */   /* (0.6.12) LOFI BYTE / FLOAT: RTRG */
    /* (JIANT 0.6.54) DRUM: the whole kit first (KIT = EDIT 1, KIT 2 = EDIT 2, KIT 3, X-MOD, FILTER), then a sound
     * (SOUND 1..4, KNOB 1 the sound on each), (0.6.58) then the stereo and the volumes (LEVELS, LEVELS 2, STEREO) */
    {"KIT 3", FAM_EDIT, SC_TRACK, GR_DXIMG, {0xFF, 0xFF, 0xFF, 0xFF}},     /* TONE's BP and FEEDBK (the kit's) */
    {"X-MOD", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},     /* (JIANT 0.5.1) the kit's LFO on MORPH, RAND */
    {"OPERATOR", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},    /* FM6 only: KNOB 1 the operator, then its */
    {"OP ENV", FAM_EDIT, SC_TRACK, GR_FMENV, {0xFF, 0xFF, 0xFF, 0xFF}},     /* bytes of the track's patch (ui_fm6op.c): */
    {"OPERATOR 2", FAM_EDIT, SC_TRACK, GR_FMOP2, {0xFF, 0xFF, 0xFF, 0xFF}}, /* CRS FINE LEVEL / STG RATE LEVEL / MODE DTUN VEL */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_FILTER, {P_FTYPE, P_E4, P_E5, P_E6}},   /* (JIANT 0.5) ANALOG: TYPE CUT RES DRV */
    {"TILT", FAM_EDIT, SC_TRACK, GR_TILT, {P_DETUNE, P_HARM, P_MSTART, P_GLIDE}},   /* (3.0) the two dead slots of the
                                     * card row are this page's own voice: how far a note starts scattered (M.STRT) and
                                     * the portamento time it starts with, both read at the attack, both audible */   /* (this phase) DETUNE and TILT on one page:
                                     * how far apart the part's voices sit (voice.c's unison spread, +-40 cents across
                                     * them) and how the voice leans dark .. bright. Both were a page each -- DETUNE's
                                     * with three empty slots -- and the graph draws the two of them */   /* (v1.12.4) the voice's own spectral tilt:
                                     * below 0 leans the voice dark (the top goes away), above 0 bright (the top comes
                                     * forward): every engine, including the drums and FM6, whose parts do not own the
                                     * filter above. It is not the FILTER: the pole is fixed, DC stays at unity and
                                     * nothing resonates -- it rides on the note, so a chord tilts as twelve voices */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_FILTER, {P_FTYPE, P_FCUT, P_FRES, P_DIST}},   /* .. every other engine's (on the part;
                                                         * DRV: the part's DIST, after it) */
    {"SOUND", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* DRUM: a sound of the kit (ui_dx.c) */
    {"SOUND 2", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SOUND 3", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (JIANT 0.4) MODE, the pitch modulation, DRIVE */
    {"SOUND 4", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (JIANT 0.6.54) LAYER, FEEDBK, SEND */
    {"LEVELS", FAM_EDIT, SC_TRACK, GR_LEVELS, {P_LN0, P_LN1, P_LN2, P_LN3}},   /* DRUM only: the sounds' levels (was LANES) */
    {"LEVELS 2", FAM_EDIT, SC_TRACK, GR_LEVELS, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"DRAW", FAM_EDIT, SC_TRACK, GR_DRAW, {P_LN0, P_LN1, P_LN2, P_LN3}},   /* (FASE 3) ADDITIVE's eight
                                     * partial levels, in the slots DRUM's LEVELS uses: per track, per project, eight
                                     * bytes, 127 = the profile untouched. KNOBS 1..4 are harmonics 1..4 */
    {"DRAW 2", FAM_EDIT, SC_TRACK, GR_DRAW, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"SYNC", FAM_EDIT, SC_TRACK, GR_SYNCW, {P_LN0, P_LN1, 0xFF, 0xFF}},   /* (FASE 5b) ANALOG: hard sync of osc 2
                                     * and the octave-down sub, in DRUM's LEVELS slots as DRAW is. 0 / 0 is the
                                     * engine exactly as it was, so the page's knobs are inert until they move */   /* .. and 5..8 */
    {"PHASE", FAM_EDIT, SC_TRACK, GR_WTPHASE, {P_LRTRG, 0xFF, 0xFF, 0xFF}},   /* (FASE 3) WAVETABLE's phase
                                     * mode, in LOFI's retired RTRG slot: SINE (the warp the engine had), KNEE, HOLD,
                                     * X2. WARP is still the depth, on CHARACTER 1 */
    {"STEREO", FAM_EDIT, SC_TRACK, GR_DXIMG, {P_DXIMG, 0xFF, 0xFF, 0xFF}}, /* (0.6.58) IMAGE: the kit's stereo placings */
    {"OP1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"OP2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"OP3 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"OP4 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"OP LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"VOICE", FAM_EDIT, SC_TRACK, GR_GLIDE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},   /* (FASE 1/10) GR_GLIDE: the
                                     * portamento drawn as the road the voice walks into depth (ui_graph.c) */
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_GLIDE, {P_MSTART, P_NRATE, P_DXIMG, P_ALLOC}},   /* (3.5) the note's start scatter and
                                                 * the random source's rate: how a part varies from note to note; (FASE 3)
                                                 * the fourth knob is ALLOC, the voice allocator (ROT rotates the oldest /
                                                 * REUSE retriggers the same voice), which the DSP has always read
                                                 * (voice.c) and no page offered: it took the slot that was left empty */
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_TUNE}},
    {"SYSTEM", FAM_GLO, SC_GLOBAL, GR_NONE, {G_TRKS, G_LOADP, G_ROUTE, G_INFO}},   /* (0.6.18) TRACKS 4 / 6; (0.6.30)
                                                         * LOAD ECO / LITE / FULL (the USB card: the header's icon) */
    {"MONITOR", FAM_GLO, SC_GLOBAL, GR_DIAG, {0xFF, 0xFF, 0xFF, 0xFF}},            /* (QG-1) Diagnostics, voices & DSP */
    {"SCL 2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_STRN, 0xFF, 0xFF, 0xFF}},   /* (JIANT 0.4) every sequence up / down the
                                     * scale (6.1: it is a global, and SCL is three pages now) */
    {"LENGTH", FAM_GLO, SC_GLOBAL, GR_NONE, {G_GLEN, 0xFF, 0xFF, 0xFF}},   /* (FASE 6/8) global length / link */
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* browser: PRESETS knob / KNOB 1 */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {0xFF, G_SLOT, G_LOAD, G_SAVE}},   /* (0.6.12) PROJECT 1-8, SECT A-D */
    {"ARRANGE", FAM_SAVE, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.12) the project's song (SEQ > SONG) */
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_ARATE, P_AOCT, P_AGATE}},
    {"ARP 2", FAM_ARP, SC_TRACK, GR_ARP, {P_ASWING, P_APROB, P_AHOLD, P_AORDER}},
    /* (0.6.90) SEQ: STEP (the piano roll) and the pages that edit it, one after another: NOTE, TIMING, STRETCH, COMP,
     * COMP 2, WHEN; then the track's: PATTERN, SHIFT, HUMAN, PLAYHEADS, AUTOMATION, AUTO LIST, MUTATE; PHRASES, SONG and
     * CHANCE out of the cycle (ui.c page_visible) */
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* (0.6.90) the piano roll first, the pages that edit it right after (NOTE TIMING STRETCH COMP COMP 2 WHEN), then the track's */
    {"NOTE", FAM_SEQ, SC_STEP, GR_ROLL, {4, 5, 6, 7}},   /* (0.6.81) the piano roll's edits: FOCUS PITCH MOVE LEN */
    {"TIMING", FAM_SEQ, SC_STEP, GR_ROLL, {8, 9, 10, 0xFF}},   /* (0.6.88) STEP, its OFFSET off the grid, REC Q */
    {"STRETCH", FAM_SEQ, SC_TRACK, GR_SHAPE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.85) STRETCH REPEAT NUDGE, OCT+ (ui_tools.c) */
    {"COMP", FAM_SEQ, SC_STEP, GR_COMP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.39) STEP TYPE and its two values */
    {"COMP 2", FAM_SEQ, SC_STEP, GR_COMP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.82) the step's second component */
    {"WHEN", FAM_SEQ, SC_STEP, GR_COMP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.82) STEP, WHEN A / B, LEN (ui.c comp_slot) */
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
    {"SHIFT", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SOFS, P_POFS, P_TCHAN, P_CLEN}},   /* the sequence offset, the track's chance */
    {"HUMAN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_HVEL, P_HTIM, P_HGAT, 0xFF}},   /* (0.6.87) each note a little different */
    {"PLAYHEADS", FAM_SEQ, SC_TRACK, GR_FUGUE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.52) three more playheads (fugue.c; was FUGUE) */
    {"PHRASES", FAM_SEQ, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},    /* pattern loader (ui.c pat_load); 0.6.37: hidden */
    {"MIXER", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* GLO button; LEVEL PAN REV MUTE */
    {"SONG", FAM_SEQ, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CHANCE", FAM_SEQ, SC_STEP, GR_CHANCE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* a step's CHANCE RATCH; 0.6.37: hidden */
    {"AUTOMATION", FAM_SEQ, SC_TRACK, GR_MOTION, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"AUTO LIST", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* 1.1.5: the locks and events, edited */
    {"MUTATE", FAM_SEQ, SC_TRACK, GR_MUTATE, {P_MSND, P_MPAT, P_MAMT, P_MMODE}},   /* (0.6.43) project.c mutate_poll */
    {"TOOLS", FAM_SEQ, SC_TRACK, GR_SEQTOOLS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (6.2) SEQUENCER TOOLS: DUP HALF ROT
                                     * REV CLEAR on the pattern, with undo (ui_seqtools.c) */
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
static uint8_t mod_ui_slot;      /* the MOD page: the matrix slot (0..7) KNOB 2..4 edit */
static uint8_t ms_ui_step;       /* (JIANT) the MSEQ page: the step (0..15) KNOB 2 edits */
static const char *const N_RFOLW[] = {"OFF", "T1", "T2", "T3", "T4", "T5", "T6"};
static const param_desc_t RESO_PITCH = PD(PL_PITCH, F_INT, 0, 14, 0);   /* (0.6.5) RESO: the chord's steps up the scale (G_RPRE) */
static const param_desc_t RESO_FOLW = PE(PL_FOLLOW, N_RFOLW, 0);          /* .. the track whose notes it follows (G_RDAMP) */
static const param_desc_t REV_PRE = PD(PL_PRE, F_INT, 0, 100, 0);       /* ROOM / SPRING: the pre-delay, ms (G_RPRE) */
static const param_desc_t REV_AIR = PD(PL_AIR, F_SEMI, -24, 24, 0);    /* (0.6.12) SHIMMER / CLOUD: pitch and tone, down dark,
                                                                       * up airy (G_RPRE; fx.c rev_air) */
static const param_desc_t AP_BEAT = PE(PL_RATE, N_APDIV, 2);          /* (0.6.9) AUTO PAN's RATE on the tempo (SYNC BEAT) */
static uint8_t sl_ui_step;       /* (JIANT 0.6.3) the SL PITCH page: the step KNOB 2 edits */

/* (6.2) SEQ > TOOLS: the operation, its TIMES and the two actions the page's knobs turn (ui_seqtools.c). */
enum { SQOP_DUP, SQOP_HALF, SQOP_ROTL, SQOP_ROTR, SQOP_REV, SQOP_CLR, SQOP_EUCLID, SQOP_MIRROR, SQOP_THIN,
       SQOP_CRESC, SQOP_COUNT };
static const char *const N_SQOP[] = {"DUP", "HALF", "ROT <", "ROT >", "REV", "CLEAR",
                                     "EUCLID", "MIRROR", "THIN", "CRESC"};   /* (v1.5.18, appended: the stored
                                     * numbers of a project's tools keep their meaning; these are not stored) */
static int16_t sq_op, sq_amt = 1;
static const param_desc_t SQOP_DESC = PE(PL_OP, N_SQOP, 0);
static const param_desc_t SQAMT_DESC = PD(PL_TIMES, F_INT, 1, 8, 0);
static const char *const N_SQGO[] = {"--", "TURN: GO"};
static const param_desc_t SQGO_DESC = PE(PL_APPLY, N_SQGO, 0);
static const char *const N_SQUNDO[] = {"--", "TURN: UNDO"};
static const param_desc_t SQUNDO_DESC = PE(PL_UNDO, N_SQUNDO, 0);
/* (FASE 2) LFO SHAPE's two, and VOICE 2's VEL (an amount: stored 0 = 100 % velocity, 127 = none) */
/* (3.0) LFO CURVE's fourth card: RETRIG, the LFO's own. ON: a note restarts the LFO from PHASE; OFF: FREE, the LFO
 * runs on and a note joins it where it is. It was only reachable as PHASE's -1 on the LFO page, which reads as a
 * number; the card says what it does and keeps the phase PHASE asks for (0 if it was FREE). */
static int16_t lfo_rt_ui;
/* (FASE 5/6 2026-12-26) the same two words as N_ONOFF above: one table, not two (8 B of XIP) */
#define N_RT N_ONOFF
static const param_desc_t RETRIG_DESC = PE(PL_RETRIG, N_RT, 1);
static void lfo_retrig_put(int32_t on)
{
    int16_t *ph = &TSEL->p[P_LPHASE];
    if (on) {
        if (*ph < 0) *ph = 0;                         /* ON from FREE: PHASE 0, the default the face starts with */
    } else {
        *ph = -1;                                     /* FREE */
    }
}
static const param_desc_t SLEW_DESC = { PL_SLEW, F_PCTINV, 0, 127, 127, PN_NONE};
static const param_desc_t INVERT_DESC = { PL_INVERT, F_PCTINV, 0, 127, 127, PN_NONE};
static const param_desc_t VEL_DESC = { PL_VEL, F_PCTINV, 0, 127, 0, PN_NONE};
/* (v2.29.1) ENV CURVE's one knob: the attack's own bend, the range MD_ECRV has (-64 a slow start, a swell .. 63
 * the edge of a gate, 0 the straight line every envelope drew before v2.27.0). It is not a song parameter:
 * the number lives in the track's matrix slot, which is where mod_ecrv_set/get keep it, so it survives a
 * project save exactly as any other slot does and MOD shows the same value on the same track. */
static const param_desc_t ECRV_DESC = { PL_CURVE, F_BIPCT, -64, 63, 0, PN_NONE};
static int16_t ecrv_ui, ecrv_ui_l;      /* the card's number, and the slot's last read: they differ only after a turn */
static uint8_t ecrv_ui_ok;              /* the page has read the slot once since boot / the track changed */
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg->id[slot];
    if (IS_MSC_ID(id)) {                              /* (FASE 6) MORPH SCENES: the position, the pair, the actions */
        *valp = id == G_MSCP ? &msc_ui_p : id == G_MSCA ? &msc_ui_a : id == G_MSCB ? &msc_ui_b : &msc_ui_g;
        return id == G_MSCP ? &MSCP_DESC : id == G_MSCA ? &MSCA_DESC : id == G_MSCB ? &MSCB_DESC : &MSCG_DESC;
    }
    if (IS_MAC_ID(id)) {                              /* (FASE 8) MACROS: the project's M1..M4, the matrix's sources */
        uint32_t m = id - G_MAC1;
        macro_ui[m] = (int16_t)macro_get(m);
        *valp = &macro_ui[m];
        return MAC_DESC[m];
    }
    if (pg->id[0] == P_X0) {                           /* (FASE 2) CHARACTER: the engine's slots */
        const engine_t *e = ENGINES[eng_idx(TSEL->eng_req)];
        if (slot == 2u) {
            const param_desc_t *d = ch_desc(e, 2u);
            if (!d) {
                goto none;
            }
            *valp = &TSEL->p[P_XCH];
            return d;
        }
        {
            const param_desc_t *d = slot < 2u ? ch_desc(e, slot) : 0;
            if (!d) {
                goto none;
            }
            *valp = &TSEL->p[P_XID[slot]];
            return d;
        }
    }
    if (pg->id[0] == P_LSHP && pg->id[1] == P_X2 && slot == 3u) {   /* (3.0) LFO CURVE: RETRIG. The LFO's restart was a
                                     * value hidden inside PHASE (LFO page: -1 FREE, never restarted by a note); the card
                                     * says it as OFF/ON and writes the same byte, so the two pages never disagree */
        lfo_rt_ui = (int16_t)(TSEL->p[P_LPHASE] >= 0);
        *valp = &lfo_rt_ui;
        return &RETRIG_DESC;
    }
    if (pg->id[0] == P_LSHP && pg->id[1] == P_X2 && slot >= 1u && slot <= 2u) {   /* (this phase) LFO CURVE: SLEW,
                                     * INVERT. Slot 0 is CURVE itself and falls through to PARAMS below */
        /* pointers, not copies: the target's clang 4.0.1 does not fold a const struct with
         * pointer members into another static initializer (a copy is not a C constant expression) */
        static const param_desc_t *const D[2] = {&SLEW_DESC, &INVERT_DESC};
        /* (1.4.1) KNOBS 3 AND 4 ARE EMPTY, AND SAID SO. This page has two parameters and the table
         * ({P_X2, P_X3, 0xFF, 0xFF}) names them; the branch returned D[slot & 1] and &p[slot ? P_X3 : P_X2]
         * for EVERY slot, so knob 2 read INVERT, knob 3 read SLEW and knob 4 read INVERT again, and all
         * three wrote the same byte (P_X3): turning any of them moved the other two. The owner's report is
         * exactly that. Slots the table leaves empty answer with nothing, as every other page does. */
        *valp = &TSEL->p[slot == 1u ? P_X2 : P_X3];
        return D[slot - 1u];
    }
    /* A TRACK PARAMETER ID IS NOT A GLOBAL ONE. P_DXIMG (P_FM3_REL) is 74 and G_MWIDTH (MASTER > STEREO M/S,
     * v1.4) is also 74, so this branch -- which runs before the scope check and matches a bare number -- answered
     * MASTER > STEREO M/S's KNOB 1 with VEL and wrote the selected track's FM3 release instead of the master width:
     * the stereo width page was dead, G_MWIDTH stayed at its default, and a track's FM synth changed under the knob.
     * The ENV VEL descriptor is for a track page that names P_DXIMG, so a global page never takes it. */
    if (pg->scope != SC_GLOBAL && id == P_DXIMG && !FELUCCA_FM4 && TSEL->eng_req % NENGINES != ENGI_DRUM) {
        *valp = &TSEL->p[P_DXIMG];                     /* (FASE 2) ENV VEL: how much velocity scales the amp */
        return &VEL_DESC;
    }
    if (pg->graph == GR_SEQTOOLS) {                    /* (6.2) SEQ > TOOLS: OP, TIMES, APPLY, UNDO */
        static const param_desc_t *const D[4] = {&SQOP_DESC, &SQAMT_DESC, &SQGO_DESC, &SQUNDO_DESC};
        static int16_t GO, UNDO;
        *valp = slot == 0u ? &sq_op : slot == 1u ? &sq_amt : slot == 2u ? &GO : &UNDO;
        return D[slot & 3u];
    }
    if (pg->graph == GR_FX_BUSES) {                    /* (6.1) the console: KNOB 1 the link, 2..4 its parameters */
        static const uint8_t FXB_ID[8][3] = {
            {P_DLY, P_REV, P_CHOR},                    /* TRACK: the selected track's three sends */
            {G_DMIX, G_RSIZE, G_CDEPTH},               /* BUSES: the three buses' mix, size and depth */
            {G_DTIME, G_DFDBK, G_DMIX},                /* DLY */
            {G_RSIZE, G_RDAMP, G_RPRE},                /* REV */
            {G_CRATE, G_CDEPTH, G_CSTER},              /* CHO */
            {G_SLMODE, G_SLPAT, G_SLDEP},              /* SLI */
            {G_PUNCH, G_DUCK, G_DREL},                 /* PUNCH */
            {G_CLIP, G_MWIDTH, G_EQGAIN},              /* MASTER */
        };
        if (slot == 0u) {
            *valp = &fxb_tab;
            return &FXBT_DESC;
        }
        id = FXB_ID[fxb_tab & 7u][slot - 1u];
        if (fxb_tab == 0) {
            *valp = &TSEL->p[id];
            return track_desc(TSEL, id);
        }
    }
    if (pg->graph == GR_SCL_TUNE) {                    /* (FASE 7) SCL > TUNE's four knobs (tune.c) */
        *valp = slot == 0u ? &tune_ui_slot : slot == 1u ? &tune_ui_note : slot == 2u ? &tune_ui_ct : &tune_ui_all;
        return slot == 0u ? &TSLOT_DESC : slot == 1u ? &TNOTE_DESC : slot == 2u ? &TCT_DESC : &TALL_DESC;
    }
    if (pg->graph == GR_ADSR && pg->id[0] == 0xFFu) {   /* (v2.29.1) ENV CURVE: the attack's bend, one knob. It
                                     * reads what the slots give and writes a slot with no source (mod.c), so the
                                     * number is the same one MOD shows and a project saves. The refresh is what
                                     * keeps the two pages in step: the slot's value is read again whenever it moved
                                     * under us (an edit on MOD), and a turn here is applied on the next call */
        int32_t cur = mod_ecrv_get(TSEL);
        if (slot) {
            goto none;
        }
        if (!ecrv_ui_ok || cur != (int32_t)ecrv_ui_l) {
            ecrv_ui = ecrv_ui_l = (int16_t)cur;
            ecrv_ui_ok = 1;
        } else if (ecrv_ui != ecrv_ui_l && mod_ecrv_set(TSEL, ecrv_ui)) {
            ecrv_ui_l = ecrv_ui;
        }
        *valp = &ecrv_ui;
        return &ECRV_DESC;
    }
    if (pg->graph == GR_WTPHASE) {                     /* (FASE 3) WAVETABLE > PHASE: the mode */
        if (slot) {
            goto none;
        }
        *valp = &TSEL->p[P_LRTRG];
        return &WTMODE_DESC;
    }
    if (pg->graph == GR_DRAW) {                        /* (FASE 3) ADDITIVE > DRAW: harmonics 1..8 */
        uint32_t k = (pg->id[0] == P_LN4 ? 4u : 0u) + slot;
        *valp = &TSEL->p[P_LN0 + k];
        return &AD_DRAW[k];
    }
    if (id == 0xFFu) {
        goto none;
    }
    if (id == G_TRKS) {                               /* (0.6.18) not a song global: the device's setting */
        *valp = &trks_ui;
        return &TRKS_DESC;
    }
    if (id == G_LOADP) {                              /* (0.6.30) the same */
        *valp = &load_ui;
        return &LOAD_DESC;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        goto none;
    }
    if (pg->scope == SC_GLOBAL) {
        if (pg->graph == GR_SLPIT && id == G_SLP0)    /* the pitch of the step shown */
            id += sl_ui_step & 15u;
        *valp = &song.g[id];
        if (song.g[G_RTYPE] == 3 && (id == G_RPRE || id == G_RDAMP))   /* (0.6.5) RESO: PITCH, FOLW in their slots */
            return id == G_RPRE ? &RESO_PITCH : &RESO_FOLW;
        if (id == G_RPRE)                             /* (0.6.12) SHIMMER / CLOUD: AIR; ROOM / SPRING: PRE */
            return song.g[G_RTYPE] == 2 || song.g[G_RTYPE] == 4 ? &REV_AIR : &REV_PRE;
        return &GP[id];
    }
    if (pg->graph == GR_MOD) {                        /* SRC DST AMT of the slot shown */
        if (mod_ui_slot >= 4u) {                      /* (FASE 8) slots 5..8: t->mx, with no parameter id of their own */
            static const param_desc_t MSRC_D = PE(PL_SRC, N_MSRC, 0);
            static const param_desc_t MDST_D = PE(PL_DST, N_MDST, 0);
            static const param_desc_t MAMT_D = PD(PL_AMT, F_BIPCT, -64, 63, 0);
            *valp = &TSEL->mx[mod_ui_slot - 4u][slot - 1u];
            return slot == 1u ? &MSRC_D : slot == 2u ? &MDST_D : &MAMT_D;
        }
        id += 3u * mod_ui_slot;
    }
    if (pg->graph == GR_MSEQ && id == P_MS0)          /* the level of the step shown */
        id += ms_ui_step & 15u;
    *valp = &TSEL->p[id];
    if (id == P_APRATE && TSEL->p[P_APSYNC])         /* (0.6.9) AUTO PAN on the tempo: a division */
        return &AP_BEAT;
    return track_desc(TSEL, id);
none:                                              /* (FASE 8 2026-12-10) the empty answer, once: six branches
                                     * wrote the same store and the same 0, and each copy cost its own
                                     * two instructions at its own return site */
    *valp = 0;
    return 0;
}

/* (FASE 1/10) THE FACTORY PRESETS' NAMES, ONCE. Every preset_t carried a four-byte pointer to its name; with
 * 306 presets that was 1224 B of pointers to 291 distinct strings. One blob and a 16-bit offset per preset is
 * 612 B of offsets and the same bytes of text (3141), so the tables keep every name and cost 612 B less -- and a
 * preset is still read exactly as it was, through PR_NAME() (core.h), which adds the offset to this blob.
 *
 * The order is the eleven tables' own (additive, analog, drum, fm6, formant, lofi, noise, phase, wavetable, wheel,
 * digital): a name two engines share appears once. A name added after the first release of the packed form is
 * appended at the end (v2.29.0), because the offsets are absolute and inserting in the middle would move them. */
/* (FASE 5c) the two pointer-free tables are LZ4-packed (tools/gen_lz4_tables.py) and this is the file that
 * carries the decoder and the .bss copies: every harness that reads a preset name includes params.c, so the
 * buffers exist before PR_NAME() is first used -- no harness needs to know about it. */
#ifndef QG_PRESET_SOURCE
#include "lz4_tab.c"
#endif

#ifdef QG_PRESET_SOURCE    /* (FASE 5c) the app carries it LZ4-packed (lz4_tab.c), not as a literal */
const char PRESET_NAMES[] =
    "ADDTV ORGAN\0GLASS BELL\0CRYSTAL PLUCK\0SPECTRAL PAD\0TINE EP\0GONG DEEP\0HARMONIC BASS\0"
    "METAL CLUSTER\0REED HORN\0AIR CHOIR\0RULE METAL\0ORGAN DRAW\0SAW LEAD\0SOFT PAD\0SQR BASS\0"
    "PWM STR\0ACID\0SINE KEY\0RAVE\0SUB BASS\0PLUCK\0BRASS\0WIND\0STRINGS\0SYNC LEAD\0RING BELL\0"
    "FAT BASS\0INGOT SUB\0WORM REESE\0GRAVE GROWL\0HEARTH LD\0WRAITH PAD\0SCREAM 303\0"
    "SOLAR BASS\0PDRESO ACID\0BITSINE ARP\0SINGULARITY\0PHOTOSPHERE\0ANALOG DRFT\0EVOLVE PAD\0"
    "SOLINA\0DEEP DRONE\0808 BOOM\0DRILL SLIDE\0REESE QUAKE\0TUBE KEYS\0FOLD LEAD\0HYPER SAW\0"
    "COMB PLUCK\0VOWEL BASS\0SCREAM LEAD\0QUANTUM PAD\0TRAP PLUCK\0CHERENKOV LD\0BOREALIS PAD\0"
    "NEBULA DRONE\0AURA STRINGS\0SOLARIS GLOW\0WOOD PLUCK\0BAMBOO FLUTE\0HARP PLUCK\0"
    "QUANTUM BLOOM\0ABYSSAL DRONE\0PRISM KEYS\0AURORA PLUCK\0OCEANIC PAD\0EMBER LEAD\0"
    "NEON RIDER\0VELVET SCREAM\0GLASS BLADE\0NIGHT SHIFT\0MOLTEN CORE\0PAPER LANTERN\0SLOW TIDE\0"
    "AMBER GLASS\0TIN ROOF\0CLOCKWORK\0PUENTE DE LUZ\0SIESTA DORADA\0AURORA DRIFT\0NOTCH PAD\0"
    "PUMP PAD\0STAIR LEAD\0CRUSH BASS\0DRUM-X\0909 PUNCH\0808 SUB\0LINNDRUM\0ACOUSTIC\0"
    "SUB FLOOR\0LOFI VINYL\0INDUSTRIAL\0ELECTRO\0QUANTUM BEAT\0HEARTH KIT\0CYBER DRUM\0"
    "CONCRETE KICK\0GLASS SNARE\0TIN HAT\0TOMS OF MUD\0RITUAL PERC\0NEON CLAP\0SILT KEYS\0BELL\0"
    "FM BASS\0PAD\0MARIMBA\0ORGAN\0SOFT EP\0REED PIANO\0FM PIANO\0GLASS KEYS\0CRYSTAL BELL\0"
    "KALIMBA\0VIBES\0MUSIC BOX\0WARM PAD\0GLASS PAD\0CELESTA\0TEMPLE BELL\0TIBET BOWL\0"
    "GONG SHIMMER\0KOTO HARP\0SITAR RESON\0IRON PLUCK\0STEEL DRUM\0EVOLVE BELL\0VELVET EP\0"
    "AURORA FM\0EMBER TINES\0FROST MUSIC\0FERROUS PAD\0ALLOY BASS\0SUBMARINE BELL\0PAPER ORGAN\0"
    "CINTA MAGNETICA\0TEMPLE CIRCUIT\0CHOIR AAH\0VOX LEAD\0WOW BASS\0WHISPER\0BLACK CHOIR\0"
    "FERAL VOW\0GHOUL RIOT\0SAINT GLOW\0SOFT CHOIR\0ANGEL AIR\0ROBO TALK\0MONK DRONE\0"
    "VOCODE PAD\0GURDY WHEEL\0TIBETAN VOX\0ETHNIC CALL\0MYSTIC CHOIR\0VOX DRONE\0SOLAR HYMN\0"
    "BREATH CHOIR\0VEIL PAD\0ASHRAM\0TALK BOX WIRE\0BROKEN HYMN\0LUZ DE TUNEL\0BYTEBEAT\0"
    "BYTE VAR\0BYTE BENT\0PULSE LD\0WAVE BASS\08BIT KEYS\0WAVE LEAD\0STEP LEAD\0BYTE TONE\0"
    "FLOAT FM\0FLOAT ARP\0FLOAT PAD\0DATAMOSH\0GEIGER BIT\0CHIP ARP\0CRUSH KEYS\0VIB PULSE\0"
    "STEP PAD\0SHAMAN CHANT\0COSMIC BYTE\0ANCIENT FLT\0CYBER DRONE\0SPACE LULLABY\0RITUAL PULSE\0"
    "TAPE DRONE\0POCKET CONSOLE\0CASIO DREAM\0BRASS BUG\0CIUDAD DE PLAYA\0RAIN\0ARCADE\0METAL\0"
    "CHERENKOV\0REACTOR\0VOID WASH\0OCEAN\0DUST HAZE\0RISER\0GEIGER CNT\0QUANTUM FOAM\0"
    "COSMIC WINDS\0POLAR AURORA\0STATIC HAZE\0ABYSS DRONE\0SOLAR WIND\0SANDSTORM\0COLD FUSION\0"
    "BIT SWARM\0META DUST\0LLUVIA DE CENIZA\0STRING\0RESO\0WIRE\0GROWL\0FB BASS\0PLASMA CORE\0"
    "WARP REESE\0CRYPT BELL\0WITCHFIRE\0CRYSTAL PAD\0HAZE STRINGS\0QBIT KEYS\0PD EPIANO\0PD 808\0"
    "ION SWEEP\0SHRINE BELL\0CHIME TREE\0FOLK PLUCK\0BALAFON\0ETHNIC PLUCK\0WRAITH DRONE\0"
    "EVOLVING GLASS\0MERCURY BLOOM\0IRON FILAMENT\0BELL FOUNDRY\0NULL POINT\0CHORAL GLASS\0"
    "PIEDRA Y VIENTO\0STRAY SIGNAL\0ROTOR GLASS\0SYNC CATHEDRAL\0MORPH LEAD\0VOCAL AAH\0"
    "METAL BELL\0HOLLOW WOOD\0BRASS SWELL\0PULSE ORGAN\0QUANTUM MASS\0VELVET MORPH\0"
    "SPECTRAL REED\0CHROME PLUCK\0BARRO Y LUZ\0MAREJADA\0PRISMA\0CORAL GLASS\0VOCAL TIDE\0"
    "ARCO SOLAR\0MORPH SUB\0ELECTRIC TINE\0GLASS CHIME\0TIDAL MIRROR\0KNEE REED\0HOLD GLASS\0"
    "OCTAVE X2\0FULL ORGAN\0JAZZ PERC\0GOSPEL\0SOFT FLUTE\0ROCK DRIVE\0DOOM CATH\0BAKELITE\0"
    "DRONE ORGAN\0QUANTUM DRAW\0CHAPEL SOFT\0HURDY GURDY\0GURDY DRONE\0MEDIEVAL VIEL\0"
    "FOLK DRONE\0NORDIC ORGAN\0GOTHIC SHRINE\0CATHEDRAL REED\0TIDAL ORGAN\0TONE CABINET\0"
    "SALT REED\0BARKING PIPE\0CORAL ORGAN\0E.PIANO\0BASS\0FUNK KEY\0"
    /* (v2.29.0) APPENDED, NOT INSERTED. A preset holds the offset of its name, so a name added in the middle of
     * this blob would move every offset after it: the four new sounds' names go at the end, where they cost
     * nothing but their own bytes, and no existing preset changes. */
    "TUNED HISS\0CLANG PAD\0SILT BOWL\0IRON HYMN\0"
    /* (FASE 7) THE NINE NAMES OF THE NEW SOUNDS, ALSO AT THE END (see the note above: a name in the middle
     * would move every offset after it). The tables below carry their offsets: 3182 .. 3280. */
    "ODD COLUMN\0FURNACE REED\0DEEP LATTICE\0"
    "RUST KIT\0DEEP HOUSE\0SWARM KIT\0"
    "SUB TONE\0PERC 3RD\0BROKEN ROTOR\0";
#endif

/* (FASE 4/16) THE TWO TABLES AND THEIR ACCESSORS, AFTER EVERY N_* TABLE IS DEFINED. The descriptor keeps
 * one byte each; these are the indirections that turn them back into the pointer a reader wants. Out of
 * line on purpose: a call costs less in graph / ui than inlining the table lookup at every draw site. */
#include "param_names.h"
const char *param_label(const param_desc_t *d)
{
    return d->label ? PD_LABELS + d->label : 0;
}
const char *const *param_names(const param_desc_t *d)
{
    return d->names ? PD_NAMES_TAB[d->names - 1] : 0;
}
