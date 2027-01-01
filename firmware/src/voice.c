/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]), but only NVOICE of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over one block (stage 4: the envelope goes to 0, the block's amplitude ramp
 * declicks it); one of the part's own is restarted in place, as before. Extra UNISON
 * voices only start when there is room. */
/* (3.5) the pool's storage: one array for every part's voices. Each part owns a window of slots (vidx/vn,
 * core.h); V(t, i) reads the same lvalue every caller already used. A slot with no sounding voice may be lent
 * to another part at a block boundary, so no voice is ever moved while it sounds. */
voice_t vpool[VPOOLN];
/* (FASE 1 2026-11-25) the engines' shared arenas (core.h): one engine's state per track, one per slot */
eng_arena_t eng_arena[NTRK];
slot_arena_t slot_arena[VPOOLN];
/* (FASE 2/6 2026-12-26) THE SPLIT FOR A >> 12 PRODUCT, defined here since FASE 3/10. The part's output ramp
 * (fx.c `(x * gl) >> 12`) and the TYPE crossfade (tf_run below) multiply a sample by a Q12 ramp: 788 753 * 4 096 and
 * -568 811 * 3 776 both leave int32, which C calls undefined and UBSan reached in mix_part and in this fade.
 * a = (a >> 12) * 4096 + (a & 4095) exactly, and the first term is a multiple of 4096, so the two halves sum to the
 * same (a*b)>>12 whenever that result fits and no intermediate leaves the type for the samples these two paths carry
 * (|a| below 2^19 keeps the high term inside int32 with a Q12 ramp). Callers pass the RAMP as b. It was in dsp.c;
 * that file is "core + unattributed" and its 18 B were the 4 B that window was over in the AC791N build. */
static inline int32_t mulq12_wide(int32_t a, int32_t b)
{
    return (a >> 12) * b + (((a & 0xFFF) * b) >> 12);
}
uint8_t slot_eng[VPOOLN];
/* (3.3.39) the slot's address, written once for WHEEL, ADDITIVE and NOISE (core.h): as a macro the modulo and the
 * add were emitted at every call site, inside `add_render` and `wheel_render`. One call is four bytes. */
void *slot_arena_at(uint32_t vi)
{
    return slot_arena[vi % VPOOLN].b;
}
/* (FASE 3) THE LIVE COUNT. The monitor's peak used to walk all NPART x NVOICE voices inside every note-on
 * (voices_busy()): on the host that scan cost more than starting the note itself (tests/alloc_bench.c,
 * 270 ns -> 143 ns a note with it moved out). The count is kept where a voice starts and where it ends
 * (voice_start, the envelope's last tick and the engine envelopes), and voice_stats() re-counts it once a
 * frame, so any path not seen here heals at the next monitor read. */
static uint32_t voice_live;                             /* voices active in the whole pool (fading ones too) */
static uint32_t voice_peak;                             /* the most since the last reset */
static uint32_t voice_denied;                           /* note-ons that found no voice at all */
/* (FASE 2 de esta ronda) WHO LOST THE VOICE. The pool's totals say a voice was taken; they do not say from which
 * part, and that is the question a listener asks when the pad disappears and the lead keeps its chord. Two 16-bit
 * counters a part (24 B of .bss, no code on any render path): the voices the pool took from it -- the allocator,
 * the overload guard, an all-notes-off, the comb and cloud lanes alike -- and the note-ons it had no voice for at
 * all. `voice_kill` already exists in every one of those paths and already counts the total, so this is one add
 * on the same line; the console prints them in `status` and MENU > ABOUT reads the same struct (load_diag).
 * They saturate: a number that wraps is worse than one that is full. */
uint16_t vpart_taken[NPART];                            /* this part's voices the pool gave up */
uint16_t vpart_denied[NPART];                           /* this part's note-ons with no voice at all */
static void vpart_add(uint16_t *c)
{
    if (*c != 0xFFFFu)
        (*c)++;
}
/* the pool's inert slot: never active (a scan that runs to NVOICE reads it and skips it), never free
 * (voice_alloc's !active test fails), never stolen (stage 4) and a note no key has (0xFF) */
static void vdead_init(void)
{
    voice_t *d = &vpool[VDEAD];
    d->note = 0xFFu;                 /* a note no key, no sequencer and no MIDI has */
    d->vel = 0;
    d->gate = 0;
    d->active = 0;
    d->stage = 0;
}
/* who owns a pool slot: 0 = nobody, p + 1 = part p's window (VDEAD is nobody's, always) */
static uint8_t vown[VPOOLN];
/* power-on: every part gets its own window of NVOICE slots (or VPOOLN / NPART when the pool is smaller) */
void voices_boot(void)
{
    uint32_t p, i, share;
    /* (ETAPA 2) the two curves every engine reads from RAM are rebuilt here, at the pool's own boot: the device's
     * felucca_init calls them too, and every host harness (tests/regress, tests/*_test.c) enters through this
     * function and nowhere else, so this is where the tables have to exist before a note renders. Both are
     * idempotent -- pure adds into .bss. */
    sine_init();
    fm6_exp2_init();
    lz4_tables_init();     /* (FASE 5c) the names and the built-in FM6 banks, unpacked into .bss (lz4_tab.c) */
    presets_pack_init();   /* (FASE 1/8) the factory library, rebuilt from its packed form (engines.c) */
    for (i = 0; i < VPOOLN; i++) {
        memset(&vpool[i], 0, sizeof(voice_t));
        vown[i] = 0;
    }
    voice_live = voice_peak = voice_denied = 0;
    for (p = 0; p < NPART; p++) {
        vpart_taken[p] = 0;
        vpart_denied[p] = 0;
    }
    vdead_init();
    /* the first share of the pool: an even split of the slots that can be granted (VDEAD never is), and at
     * least one each, because MONO and LEGATO read their voice at index 0 */
    share = VDEAD / NPART;
    if (share < 1u)
        share = 1u;
    if (share > NVOICE)
        share = NVOICE;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        for (i = 0; i < NVOICE; i++)
            t->vidx[i] = (uint8_t)VDEAD;
        for (i = 0; i < share; i++)
            t->vidx[i] = (uint8_t)(p * share + i);
        t->vn = (uint8_t)share;
        for (i = 0; i < t->vn; i++)
            vown[t->vidx[i]] = (uint8_t)(p + 1u);
    }
}

/* (3.5) one more slot for part t, at a block boundary and only ever a slot that is not sounding: a slot the
 * pool has left over, else one another part's window holds but its voice there does not use (the part with the
 * widest window gives first, its last such slot, and never below one slot). No voice is moved, so nothing that
 * is sounding can click, and the answer is the same for the same state. 1 = it grew */
static int voice_window_grow(track_t *t)
{
    uint32_t p = (uint32_t)(t - trk), s, q, i, best_q = NPART, best_i = 0, best_vn = 0;
    if (t->vn >= NVOICE)
        return 0;
    for (s = 0; s < VDEAD; s++) {
        if (!vown[s])
            goto claim;
    }
    for (q = 0; q < NPART; q++) {                    /* lend: a part with room to spare, its highest idle slot */
        track_t *o = &trk[q];
        if (o == t || o->vn <= 1u || o->vn <= best_vn)
            continue;
        for (i = o->vn; i-- > 0u;) {
            if (vpool[o->vidx[i]].active || vpool[o->vidx[i]].stage)
                continue;
            best_q = q;
            best_i = i;
            best_vn = o->vn;
            break;
        }
    }
    if (best_q == NPART)
        return 0;
    {
        track_t *o = &trk[best_q];
        s = o->vidx[best_i];
        o->vidx[best_i] = o->vidx[--o->vn];          /* the donor keeps its window packed */
        o->vidx[o->vn] = (uint8_t)VDEAD;
    }
claim:
    t->vidx[t->vn] = (uint8_t)s;
    vown[s] = (uint8_t)(p + 1u);
    /* memset is required to zero the voice state before it is used */
    memset(&vpool[s], 0, sizeof(voice_t));
    t->vn++;
    return 1;
}

/* (3.5) a part that is about to need `want` voices asks for them first: UNISON spreads its whole cap in one
 * note, so it must not be left with the slots of the last phrase. One slot at a time, each one idle, so the
 * loan is the same deterministic answer whatever the caller */
static void voice_grow_to(track_t *t, uint32_t want)
{
    while (t->vn < want && voice_window_grow(t))
        ;
}
static uint32_t vage;                                   /* voice ages: one clock for every part */
/* (FASE 5/7, paso 1) the clock t_on / t_off are stamped with: one tick per part per block, the same rate the
 * envelopes run at, so a strategy can compare times across parts without knowing which core rendered them. */
static uint32_t vclock;
/* (v1.12.5) LFO CURVE: THE PHASE, BENT -- ONE PLACE FOR EVERY WAVE.
 * The LFO could already choose a wave, a rate, a sync, a phase, a fade, a slew and an invert, and none of them
 * changed the SHAPE of the motion: a triangle always leaned the same way, a saw always fell straight. CURVE bends
 * the phase itself, before the switch below, so every wave inherits it: SAW's straight fall becomes an exponential
 * drop, TRI's lean moves, a square's duty starts to breathe -- and the LFO page's graph, which draws with this same
 * function, shows the bend while it is being turned.
 * x' = x + c x (1 - x) is monotone for |c| < 1 (its slope is 1 + c (1 - 2x), never zero or negative at |c| max
 * 0.586 here), so the cycle never runs backwards and no wave can fold on itself. amt 0 returns ph untouched: every
 * render of this tree before the knob existed is bit-identical, and the check at the call site skips it entirely. */
static uint32_t lfo_skew(uint32_t ph, int32_t amt)
{
    int32_t c = clamp(amt, -64, 63) * 600;             /* Q16: 0.586 at the ends */
    uint32_t x, y;
    if (!c)
        return ph;
    x = ph >> 16;                                      /* 0 .. 65535 */
    y = x + (uint32_t)(((int64_t)c * (int64_t)x * (int64_t)(65536u - x)) >> 32);
    if (y > 65535u)
        y = 65535u;
    return (y << 16) | (ph & 0xFFFFu);
}

static int32_t lfo_wave(track_t *t, uint32_t ph)
{
    ph = lfo_skew(ph, t->p[P_LSHP]);                   /* (v1.12.5) the curve, before the wave sees the phase */
    switch (t->p[P_LWAVE]) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(t->lfo_rnd >> 16) - 32768;
    case 5:
        return 32767 - (int32_t)(ph >> 16);
    case 7:                                         /* (FASE 2) HSIN: a half-rectified sine, 0 .. 1 */
        return (osc_sine(ph) + 32767) >> 1;
    case 8:                                         /* (FASE 2) PULSE: 25 % duty */
        return ph < 0x40000000u ? 32767 : -32767;
    case 9: {                                       /* (FASE 3) PLUK: a decay inside every cycle, not a wave -- a
                                                     * trigger tied to RATE (in time: to the beat) that falls like a
                                                     * plucked envelope. 0 .. 1, one particle of SAW's symmetry and
                                                     * none of its line: SAW falls straight, this one curves. */
        int32_t x = (int32_t)(ph >> 16);            /* 0 .. 65535 */
        uint32_t y = (uint32_t)(65536 - x) >> 8;    /* the headroom left, 0..256 */
        {   /* (v1.12.5) the head was 32768 (256^4 >> 17), one count past full scale: clamped, so every wave
             * stays inside its range with the curve at either end (tests/lfo_test.c found it) */
            int32_t v = (int32_t)(((uint64_t)y * y * y * y) >> 17);
            return v > 32767 ? 32767 : v;
        }
    }
    case 10: {                                      /* (FASE 4) TRAP: up, a plateau at the top, down, a plateau at
                                                     * the bottom. What a pumping gate wants and a TRI cannot give:
                                                     * the wave spends nearly half its cycle AT an end, not a moment
                                                     * passing through it, so the duck and the open both land. */
        int32_t x = (int32_t)(ph >> 16);            /* 0 .. 65535 */
        if (x < 16384)
            return x * 4 - 32767;                   /* up: -32767 .. 32765 */
        if (x < 20480)
            return 32767;                           /* the top: 1/16 of the cycle */
        if (x < 36864)
            return 32767 - (x - 20480) * 4;         /* down: 32767 .. -32765 */
        return -32767;                              /* the bottom: the rest of the cycle, held */
    }
    case 11:                                        /* (FASE 4) STEP: the cycle as eight ordered steps, low to high.
                                                     * Not S&H's dice -- the staircase is the same every cycle, so a
                                                     * rhythm lands -- and the size of a step (1/8 of the range) is
                                                     * what places it against a filter or a pitch. 8 adds, no state. */
        return (int32_t)((ph >> 29) * 8192u) - 28672;   /* -28672 .. 28672 */
    case 6: {                                       /* (QG-1 1.6) EVO: a smooth random walk, one new point a cycle:
                                                     * it eases from this cycle's value to the next (smoothstep), so
                                                     * the wander has no steps and costs a few multiplies */
        uint32_t h = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u, x = ph >> 16;
        int32_t a, b, sm;
        h ^= h << 13;
        h ^= h >> 17;
        h ^= h << 5;
        a = (int32_t)(t->lfo_rnd >> 16) - 32768;
        b = (int32_t)(h >> 16) - 32768;
        sm = (int32_t)(((uint64_t)x * x * (196608u - 2u * x)) >> 48);   /* x^2 (3 - 2x), x in 0..65535 */
        return clamp(a + (((b - a) * sm) >> 16), -32767, 32767);
    }
    default:
        return osc_sine(ph);
    }
}

/* the S&H value of a new LFO cycle. Parts 1..3 draw it from the shared generator (rng); part 4 has its
 * own xorshift, so the shared sequence, which also seeds the engines' noise (PHYS, VOICE, ..), does not
 * depend on part 4's LFO (the golden renders rely on it) */
#define LFO_SHARED_RNG 3u
static uint32_t lfo_rand(track_t *t)
{
    uint32_t s = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* (JIANT 0.5) ANALOG's FILTER TYPE COMB: the part's sum through a feedback comb, tuned to its newest note moved by
 * CUT (+-32 semitones; 64: the note: a resonance at the pitch), RES its feedback (up to ~0.99: long metallic rings);
 * the level kept about the dry's. One line a part (1024 samples: down to ~43 Hz) */
#define COMB_LEN 512u
/* (FASE 3 seis pistas) LOS RINGS DEL COMB, PEREZOSOS Y DE UN POOL PROPIO. Eran NTRK lineas fijas en .pool: 1 024 B por
 * pista aunque el COMB no se usara nunca, 6 144 B con seis pistas. Ahora hay COMB_RINGS lineas; una pista toma la suya
 * cuando su TIPO pasa a COMB (comb_assign) y la deja cuando su TIPO se va y su cola ya sono. Sin ring libre, la pista
 * que llega va seca (sin COMB) ese bloque y vuelve a pedir en el siguiente. El que asigna es core 0 al abrir el bloque
 * y es el unico que escribe comb_has/comb_of_part: las dos rutas de render solo leen, y no hay cerrojo entre nucleos.
 * Con tres pistas o menos en COMB a la vez el resultado es el mismo bit a bit que antes: cada una recibe su ring al
 * entrar y se le limpia igual. */
#define COMB_RINGS 3u
static int16_t comb_ring[COMB_RINGS][COMB_LEN] __attribute__((section(".pool")));
static int8_t comb_has[COMB_RINGS];              /* la parte que tiene cada ring + 1 (0: libre) */
static int8_t comb_of_part[NTRK];                /* el ring de cada parte + 1 (0: ninguno) */
static uint16_t comb_w[COMB_RINGS];
static int16_t comb_p16[NTRK];
static __attribute__((noinline)) void track_comb(track_t *t, int32_t *out, uint32_t n, int32_t cut, int32_t res)
{
    uint32_t ti = trk_index(t), i, per, age = 0, w;
    int32_t p16 = comb_p16[ti], fb = 16000 + res * 130, g = 32768 - fb;
    int8_t q = comb_of_part[ti];
    int16_t *b = q > 0 ? comb_ring[q - 1] : 0;
    if (!b)
        return;                                     /* (FASE 3) sin ring libre: este bloque va seco */
    w = comb_w[q - 1];
    for (i = 0; i < t->vn; i++)                         /* the newest note sounding (FASE 2/9: the window, not NVOICE) */
        if (V(t, i).active && V(t, i).age >= age) {
            age = V(t, i).age;
            p16 = V(t, i).pitch_cur;
        }
    comb_p16[ti] = (int16_t)p16;
    p16 = clamp(p16 + (cut - 64) * 8, 0, 2047);
    per = 0xFFFFFFFFu / ((tune_inc((uint32_t)p16) >> 8) | 1u);   /* the period, Q8 */
    per = per < (2u << 8) ? 2u << 8 : per > ((COMB_LEN - 2u) << 8) ? (COMB_LEN - 2u) << 8 : per;
    for (i = 0; i < n; i++) {
        uint32_t d = per >> 8;
        int32_t a = b[(w - d) & (COMB_LEN - 1u)], c = b[(w - d - 1u) & (COMB_LEN - 1u)];
        int32_t x = (a + (((c - a) * (int32_t)(per & 255u)) >> 8)) << 1, y = out[i] + mulq15(x, fb);
        b[w & (COMB_LEN - 1u)] = (int16_t)clamp(y >> 1, -32768, 32767);
        w++;
        y = clamp(y, -262000, 262000);                  /* (0.6.81: y * g overflowed with a loud part, ~96000 in: the
                                                         * sign flipped, a full-scale crackle; a quarter first) */
        out[i] = soft_knee((((y >> 2) * g) >> 15) * 8 + (out[i] >> 2), 24000);
    }
    comb_w[q - 1] = (uint16_t)w;
}

/* (JIANT 0.5) the FILTER of every engine but ANALOG (its own, per voice): the part's sum through a drive (DRV: x1 ..
 * x4 into the soft clip, the level kept) and a state-variable filter, LP HP BP at CUT (moved by the LFO and the loudest
 * voice's envelope through LFO DEST / ENV DEST FLT) and RES; COMB the comb above (CUT about the newest note, RES its
 * feedback). LP open (127), no drive: out of the chain.
 * (JIANT 0.6.8, the crackles turning CUT / RES) going in and out of the chain, and from one TYPE to another, crossfade
 * over the block, the state taken from the input on the way in (it was stale: a step each time CUT or RES crossed the
 * open LP) */
static int32_t tf_ic1[NTRK], tf_ic2[NTRK];
static int32_t tf_side[NTRK][4];                /* (0.6.81) a DRUM part's IMAGE sides' filter states (L ic1 ic2, R) */
/* (0.6.81) a DRUM part's IMAGE: what each side gives up (eng_drum.c dx_sl dx_sr) filtered as the part is, or the side
 * taken out of the filtered sum was unfiltered: its highs back in raw, a grit like a bitcrusher. The same filter, linear,
 * in and out with the part's fades */
static __attribute__((noinline)) void tf_sides(uint32_t ti, const tsvf_t *c, int32_t k, uint32_t ft, uint32_t was,
                                               uint32_t on, uint32_t n)
{
    uint32_t sd, i;
    for (sd = 0; sd < 2u; sd++) {
        int32_t *b = sd ? dx_sr : dx_sl, ic1 = tf_side[ti][sd * 2u], ic2 = tf_side[ti][sd * 2u + 1u];
        if (!was) {
            ic1 = 0;
            ic2 = b[0];
        }
        for (i = 0; i < n; i++) {
            int32_t x = clamp_sym(b[i], 262143), y, w = (int32_t)((i + 1u) << (12 - CTL_LOG2));   /* (FASE 2/6 2026-12-27) as the part filter above */
            int32_t v3 = clamp_sym(x - ic2, 262143), v1 = (c->a1 * ic1 + c->a2 * v3) >> 13, v2 = ic2 + ((c->a2 * ic1 + c->a3 * v3) >> 13);
            int32_t s1 = 2 * v1 - ic1, bp = (k * v1) >> 12;
            if (ft == FT_SCREAM)
                s1 = softclip(s1 >> 1) << 1;
            ic1 = clamp_sym(s1, 150000);
            ic2 = clamp_sym(2 * v2 - ic2, 150000);
            y = ft == FT_HP ? x - v2 - bp : ft == FT_BP ? bp : ft == FT_VOWEL ? (v2 >> 1) + bp - (softclip(x - bp) >> 2) :
                ft == FT_SCREAM ? v2 + (softclip(v1) >> 1) : v2;
            if (!was)
                y = x + (((y - x) * w) >> 12);
            else if (!on)
                y = y + (((x - y) * w) >> 12);
            b[i] = y;
        }
        tf_side[ti][sd * 2u] = ic1;
        tf_side[ti][sd * 2u + 1u] = ic2;
    }
}
static uint8_t tf_on[NTRK], tf_ft[NTRK];        /* the SVF in the chain the last block; the TYPE playing (0.6.71: a
                                                 * byte a track, not a bit: two cores write two tracks at once) */
static uint8_t tf_cmb[NTRK];                    /* (0.6.81) the COMB ran the last block (its line live) */
static uint8_t tf_xb[NTRK], tf_fo[NTRK];        /* (0.6.81) a TYPE's crossfade: its blocks left, the TYPE from (TF_DRY:
                                                 * no filter) */
/* (FASE 3) UN RING PARA LA PARTE ti, O -1 SI NO HAY NINGUNO LIBRE. Sin robo: el que lo tiene lo conserva hasta que su
 * TIPO se va (comb_assign lo suelta), asi que una pista que suena no pierde nunca su linea. La que llega y no encuentra
 * ring va seca ese bloque y vuelve a pedir en el siguiente. Lo llama solo comb_assign, en core 0. */
static __attribute__((noinline)) void comb_take(uint32_t ti)
{
    uint32_t r;
    for (r = 0; r < COMB_RINGS && comb_has[r]; r++)
        ;
    if (r == COMB_RINGS)
        return;                            /* (v3.5.23) no ring free: the part goes dry this block and asks again */
    comb_has[r] = (int8_t)(ti + 1u);
    comb_of_part[ti] = (int8_t)(r + 1u);
    memset(comb_ring[r], 0, sizeof comb_ring[r]);
    comb_w[r] = 0;
}
/* (FASE 3) QUIEN QUIERE UN RING Y QUIEN LO DEJA, AL ABRIR EL BLOQUE (core 0). Lo quiere la parte cuyo TIPO va a COMB o
 * cuya linea sigue viva (la cola); lo deja la que ya no es COMB y no tiene linea. */
static __attribute__((noinline)) void comb_assign(void)
{
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        int8_t r = comb_of_part[i];                /* (v3.5.26) one load of the slot, not three */
        if ((uint32_t)trk[i].p[P_FTYPE] % 8u == FT_COMB || tf_cmb[i]) {
            if (!r)
                comb_take(i);
        } else if (r) {
            comb_has[r - 1u] = 0;
            comb_of_part[i] = 0;
        }
    }
}
#define TF_XB 8u                                /* (~5 ms: one block's fade between two filters was a tick) */
#define TF_DRY 0xFFu
/* the filter of TYPE ft on a part's block; fo (not TF_DRY, an SVF TYPE): from fo's output to ft's, w0 + (i + 1) dw
 * (Q12) of the way (the SVF's three outputs from one state); own: the engine filters its notes itself (ANALOG, LOFI):
 * only the COMB here, at cut / res */
static __attribute__((noinline)) void tf_run(track_t *t, int32_t *out, uint32_t n, uint32_t ft, uint32_t fo, int32_t w0,
                                             int32_t dw, uint32_t own, int32_t ccut, int32_t cres)
{
    const int16_t *p = t->p;
    uint32_t ti = trk_index(t), i;
    int32_t cut = p[P_FCUT] << 8, envq = 0, ic1 = tf_ic1[ti], ic2 = tf_ic2[ti], k;
    tsvf_t c;
    if (ft == FT_COMB) {
        track_comb(t, out, n, ccut, cres);              /* (FASE 3) su linea se limpia al tomar el ring, no aqui */
        tf_cmb[ti] = comb_of_part[ti] != 0;             /* la linea vive solo si tiene ring */
        return;
    }
    if (own)
        return;
    for (i = 0; i < t->vn; i++)                         /* (FASE 2/9) the window: the tail is VDEAD */
        if (V(t, i).active && V(t, i).stage && V(t, i).stage < 4u && (V(t, i).env >> 9) > envq)
            envq = V(t, i).env >> 9;
    {   /* (0.6.81) the sweep kept where it is heard: CUT moved down so its top stays open at most (an open filter swept
         * up did nothing: half an LFO's cycle, a whole ENV, lost) */
        int32_t span = (p[P_LD_FLT] < 0 ? -p[P_LD_FLT] : p[P_LD_FLT]) * 256 + (p[P_ED_FLT] > 0 ? p[P_ED_FLT] * 256 : 0);
        if (cut + span > (127 << 8))
            cut = (127 << 8) - span > 0 ? (127 << 8) - span : 0;
    }
    cut += ((mulq15(t->lfo_val, t->lfo_fade) * p[P_LD_FLT]) >> 7) + ((envq * p[P_ED_FLT]) >> 7);
    {
        uint32_t on = !(ft == FT_LP && fo == TF_DRY && cut >= (127 << 8) && !p[P_FRES]), was = tf_on[ti];
        if (!on && !was)
            return;                                     /* (open: nothing to filter) */
        if (!was) {                                     /* in: the state as the input (no step) */
            ic1 = 0;
            ic2 = out[0];
        }
        tsvf_coef(&c, cut, p[P_FRES]);
        k = 8192 - p[P_FRES] * 7600 / 127;
        /* (3.0) the block's position is used by three cases only -- coming in, going out, a TYPE crossfade. In the
         * steady state (the common one: the filter just filtering) the shift is dead work in every sample, so it is
         * summed once here and read from a local. Nothing else in the loop changed: the output is the same bits. */
        {
        uint32_t need_w = !was || !on || fo != TF_DRY;
        for (i = 0; i < n; i++) {
            /* (FASE 2/6 2026-12-27) THE INPUT AND ITS DIFFERENCE, BOUNDED AS eng_analog's SVF DOES IT. The two states
             * were clamped; `x` was not, and a fuzzed scene hands this filter a voice output far outside the +-150 000
             * the module declares, so `c.a2 * v3` left int32 (UBSan named 653 * -19073830). 262 143 is the bound the
             * coefficients were sized for, as in eng_analog.c svf_mode; a single voice before the part's sum never
             * passes 24 000 (VOICE_FS), so no real sample sees either bound. clamp_sym: one unsigned compare, the same
             * two state clamps below, so the pair costs no more than the two `clamp()` calls it replaces. */
            int32_t x = clamp_sym(out[i], 262143), y, w = need_w ? (int32_t)((i + 1u) << (12 - CTL_LOG2)) : 0;   /* 0 .. 1, Q12 */
            int32_t v3 = clamp_sym(x - ic2, 262143), v1 = (c.a1 * ic1 + c.a2 * v3) >> 13, v2 = ic2 + ((c.a2 * ic1 + c.a3 * v3) >> 13);
            int32_t s1 = 2 * v1 - ic1, bp = (k * v1) >> 12;
            if (ft == FT_SCREAM)
                s1 = softclip(s1 >> 1) << 1;
            ic1 = clamp_sym(s1, 150000);
            ic2 = clamp_sym(2 * v2 - ic2, 150000);
            y = ft == FT_HP ? x - v2 - bp : ft == FT_BP ? bp : ft == FT_VOWEL ? (v2 >> 1) + bp - (softclip(x - bp) >> 2) :
                ft == FT_SCREAM ? v2 + (softclip(v1) >> 1) : ft == FT_NOTCH ? x - bp : ft == FT_SHELF ? x + v2 : v2;
            if (fo != TF_DRY) {                         /* TYPE changed: from the old one's output */
                int32_t y0 = fo == FT_HP ? x - v2 - bp : fo == FT_BP ? bp : fo == FT_VOWEL ? (v2 >> 1) + bp - (softclip(x - bp) >> 2) :
                             fo == FT_SCREAM ? v2 + (softclip(v1) >> 1) : fo == FT_NOTCH ? x - bp : fo == FT_SHELF ? x + v2 : v2;
                y = y0 + mulq12_wide(y - y0, w0 + (int32_t)(i + 1u) * dw);   /* (FASE 2/6 2026-12-26) the TYPE
                                                                              * crossfade: -568 811 * 3 776 left
                                                                              * int32 (UBSan, voice.c:445) */
            }
            y = soft_knee(y, 30000);                    /* (the dry part has no knee: the fades after it) */
            if (!was)
                y = x + (((y - x) * w) >> 12);          /* in */
            else if (!on)
                y = y + (((x - y) * w) >> 12);          /* out */
            out[i] = y;
        }
        }
        if ((dx_xon & 1u) && ENGINES[t->engine] == &ENG_DRUM)
            tf_sides(ti, &c, k, ft, was, on, n > CTL ? CTL : n);
        tf_on[ti] = (uint8_t)on;
    }
    tf_ic1[ti] = ic1;
    tf_ic2[ti] = ic2;
}

/* the FILTER after the voices. (0.6.81) A TYPE turned crossfades over TF_XB blocks from the one playing (the TYPE held
 * until it is done): between LP HP BP inside the SVF; into or out of the COMB (or into it from no filter) both run, the
 * old on a copy (was: one block, and the COMB left out: a step each way) */
static int32_t tf_tmp[CTL];
static __attribute__((noinline)) void track_filter(track_t *t, int32_t *out, uint32_t n, uint32_t own, int32_t ccut,
                                                   int32_t cres)
{
    uint32_t ti = trk_index(t), r = (uint32_t)t->p[P_FTYPE] % 8u, ft, fo, i;   /* (FASE 3) 8 types */
    uint32_t act = (tf_on[ti] && !own) || tf_cmb[ti];
    int32_t w0, dw;
    if (own && r != FT_COMB)
        r = FT_LP;                                      /* (an engine's own filter: COMB or nothing here) */
    if (!tf_xb[ti]) {
        if (r != tf_ft[ti] && (act || r == FT_COMB)) {
            tf_fo[ti] = (uint8_t)(act ? tf_ft[ti] : TF_DRY);
            tf_xb[ti] = TF_XB;
        }
        tf_ft[ti] = (uint8_t)r;
    }
    ft = tf_ft[ti];
    if (!tf_xb[ti]) {
        tf_run(t, out, n, ft, TF_DRY, 0, 0, own, ccut, cres);
        tf_cmb[ti] = ft == FT_COMB;
        return;
    }
    if (n > CTL)
        n = CTL;
    fo = tf_fo[ti];
    w0 = (int32_t)(((TF_XB - tf_xb[ti]) << 12) / TF_XB);
    dw = (4096 / (int32_t)TF_XB) >> CTL_LOG2;
    if (fo != TF_DRY && fo != FT_COMB && ft != FT_COMB && !own) {
        tf_run(t, out, n, ft, fo, w0, dw, own, ccut, cres);   /* (one SVF, two of its outputs) */
    } else {
        for (i = 0; i < n; i++)
            tf_tmp[i] = out[i];
        if (fo != TF_DRY)
            tf_run(t, tf_tmp, n, fo, TF_DRY, 0, 0, own, ccut, cres);   /* the old one */
        tf_run(t, out, n, ft, TF_DRY, 0, 0, own, ccut, cres);
        for (i = 0; i < n; i++)
            out[i] = tf_tmp[i] + (((out[i] - tf_tmp[i]) * (w0 + (int32_t)(i + 1u) * dw)) >> 12);
    }
    if (!--tf_xb[ti])
        tf_cmb[ti] = ft == FT_COMB;
}

/* the FILTER after the voices: ANALOG's and LOFI's COMB here (their own filters are per voice), every other engine's
 * whole filter (track_filter). Its own function: the audio ISR's loop stays as it was */
static __attribute__((noinline)) void track_post(track_t *t, const engine_t *e, int32_t *out, uint32_t n)
{
    if (e == &ENG_ANALOG)
        track_filter(t, out, n, 1, t->p[P_E4], t->p[P_E5]);
    else
        track_filter(t, out, n, e == &ENG_LOFI, t->p[P_FCUT], t->p[P_FRES]);
}

static uint32_t beat_samples(void);                     /* (fx.c) */
static void track_lfo_tick(track_t *t)
{
    uint32_t old = t->lfo_ph;
    int32_t r = t->p[P_LRATE];
    if (r < 0) {                                        /* (JIANT 0.6.51) in time: 4BAR .. 1/32 (params.c N_LSYNC), on
                                                         * the transport's grid while it plays (PHASE its offset), free
                                                         * while it is stopped */
        static const uint16_t U[14] = {384, 192, 96, 48, 24, 18, 16, 12, 8, 6, 4, 3, 2, 1};   /* 1/24 of a quarter */
        uint32_t len = beat_samples() * U[(uint32_t)(-r - 1) % 14u] / 24u;
        if (len < 64u)
            len = 64u;
        if (song.playing)
            t->lfo_ph = (uint32_t)(((uint64_t)(ms_clock % len) << 32) / len) +
                        (t->p[P_LPHASE] > 0 ? (uint32_t)t->p[P_LPHASE] << 25 : 0u);
        else
            t->lfo_ph += (uint32_t)(((uint64_t)CTL << 32) / len);
    } else
        t->lfo_ph += LFO_INC[r & 127];
    if (t->lfo_ph < old)
        t->lfo_rnd = lfo_rand(t);
    {   /* (FASE 2) LFO SHAPE: SLEW eases every step (S&H, EVO), INVERT flips the polarity. Both neutral at their
         * stored 127 (0 %) and applied after the wave, so every old sound is bit-identical. */
        int32_t raw = lfo_wave(t, t->lfo_ph), sl = xamt(t->p, 2);
        if (sl)
            t->lfo_val += ((raw - t->lfo_val) * (32767 / (1 + sl * sl / 8))) >> 15;
        else
            t->lfo_val = raw;
        if (t->p[P_X3] != 127) {
            int32_t a = 127 - t->p[P_X3];
            t->lfo_val -= (t->lfo_val * 2 * a) / 127;
        }
    }
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[t->p[P_LFADE] & 127] >> 9);
        t->lfo_fade = t->p[P_LFADE] ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
}

/* (1.2.1-GW, JIANT 0.9.18) the LFOs' FADE from 0 again: a project loaded (project.c project_restore_runtime; the
 * power-on: lfo_fade 0 already). PHASE set fades on each fresh phrase anyway (trk_note_on); FREE only then */
static void lfo_fade_restart(uint32_t mask)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if ((mask >> k) & 1u)
            trk[k].lfo_fade = 0;
}

/* voices the engine may use (POLY and UNISON): its cap, else all of them */
/* (JIANT 0.6.29, 0.6.30) GLO > SYSTEM > LOAD (MENU > SYSTEM > LOAD): how much of the CPU the heavy parts may take,
 * swapped while they sound, the project keeping its settings (ui.c ui_load, rp_apply). FULL: all as set. LITE: their
 * light kin: FM6 two voices, the reverb SHIMMER / CLOUD as ROOM, RESO as SPRING, the GRAIN delay plain (fx.c). ECO:
 * LITE, and every reverb a SPRING (0.6.70: its chain shortened, fx.c SP_N_ECO), no chorus, no SLICER (slicer.c: its
 * tracks straight to the mix, its pages hidden), at most ECO_POLY voices a track (an engine of hits, DRUM, as ever),
 * ECO_VOICES between all (voice_cap), the load budget sooner (audio.c TIGHT_ON_ECO) */
enum { LOAD_FULL, LOAD_LITE, LOAD_ECO };
static volatile uint8_t sys_load;
#define LITE_FM6_POLY 2u
#define ECO_POLY 4u
#define ECO_VOICES 6u            /* (0.6.70) LOAD ECO: the voices all parts share (NVOICE else) */
/* the cap the engine and the load setting give a part: what trk_nvoice returned before the pool */
static uint32_t trk_vcap(const track_t *t)
{
    uint32_t c = ENGINES[t->engine]->poly;
    if (sys_load && t->engine == ENGI_FM6 && c > LITE_FM6_POLY)
        c = LITE_FM6_POLY;
    if (sys_load == LOAD_ECO && !ENGINES[t->engine]->oneshot && (!c || c > ECO_POLY))
        c = ECO_POLY;
    {
        uint32_t u = voice_user_budget();
        return c && c < u ? c : u;
    }
}
/* (3.5) the voices it can use right now: its cap, and never more than the slots its window holds */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t c = trk_vcap(t);
    return c < t->vn ? c : t->vn;
}

/* the part's voice mode: P_VOICE, POLY for an engine of hits (engine_t.oneshot: DRUM) */
static uint32_t trk_vmode(const track_t *t)
{
    return ENGINES[t->engine]->oneshot ? V_POLY : (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
/* (JIANT 0.6.16) the load budget: audio.c sets it when a half took more than 65 % of its time (the render), clears
 * it after a while under 60 %. While it is set the sound may not grow: a new note takes a voice (the oldest released
 * first) instead of adding one (voice_room), CLOUD spawns half its grains (fx.c). Ahead of the overload guard (80 %:
 * a voice faded) and of a late half (a click): the load stops climbing before it gets there */
static volatile uint8_t load_tight;
/* (0.6.17) what the audio did since power-on, for MENU > ABOUT (audio.c fills it): the slowest half's share of its
 * time (%), the halves that came late (each a click), the voices the overload guard faded */
/* (3.0) valid: set the first time a block really measured its own time. On the host and in the browser
 * emulator fm1_ticks() does not advance inside the render, so the load reads 0; the monitor used to print
 * that 0 % as if it were a measurement. A counter nothing wrote is N/A, never a number. */
static struct { volatile uint32_t peak, late, shed, valid; } load_diag;
/* (FASE 3) MENU > AUDIO > VOICES: the cap the user picked (8 / 10 / 12, 12 when the setting is absent).
 * It caps the shared budget and each part alike, so 10 voices means ten in total, not ten per part. */
volatile uint8_t voice_ucap;
/* (JIANT 0.6.70) the budget shared by all parts: the user's cap, LOAD ECO ECO_VOICES (4 parts with reverb and delay
 * still crackled on ECO: the peaks are the voices, a tail ringing on each part as the next hits come) */
static uint32_t voice_cap(void)
{
    uint32_t u = voice_user_budget();
    return sys_load == LOAD_ECO && ECO_VOICES < u ? ECO_VOICES : u;
}
/* (v1.5.13) the budget in force: the user's setting (8 / 10 / 12), cut to ECO_VOICES while LOAD ECO is selected.
 * GLO MONITOR prints this, not NVOICE, so a chord is compared with the cap the allocator really applies. */
uint32_t voice_budget(void) { return voice_cap(); }
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < trk[p].vn; i++)                 /* (FASE 2/9) a slot beyond a window is VDEAD: never busy */
            n += V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active && V(t, i).gate && (low == NVOICE || V(t, i).note < V(t, low).note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
/* (2026-11-08) How much of a voice the listener can still hear: the amp envelope of its last control tick times the
 * part's level. The same measure quiet_tail uses for a dying release, extended to voices that are still held: a pad
 * note at velocity 24 reads 6143 here while the lead beside it reads 30718, and taking the pad is not something
 * anybody hears. */
static uint32_t v_energy(const track_t *t, const voice_t *v)
{
    return (uint32_t)v->env_out * (uint32_t)(t->p[P_LEVEL] + 1);
}
/* (FASE 1/9) A NOTE THE PLAYER JUST STRUCK. Its attack is still climbing, so its envelope reads low
 * and every "quietest first" rule used to take it before a sustained note nobody had stopped playing.
 * The allocator's victim pass and the overload guard both skip it while there is anything else to take. */
static int v_fresh(const voice_t *v)
{
    return v->gate && (uint32_t)(vage - v->age) < 4u;
}
/* (3.9) FAIR SHARE. The pool is shared, so the first part to play a chord could hold most of it and every later
 * note -- another track's chord, the same player's new key -- paid for it. A part's sounding voices are counted
 * once here and a candidate that would leave its part above its fair share (the budget split evenly between the
 * parts) goes after one that does not, within the same class and before the loudness test. Nothing is reserved:
 * a part alone still gets every voice it can, the share only decides who gives one up when two can. */
static uint8_t trk_live;                                /* MENU > TRACKS: defined, with its default, below (925) */
static uint32_t vshare(void)
{
    /* (FASE 2) THE PARTS THAT CAN SOUND. TRACKS 4 (the shipped default) leaves T5 and T6 asleep: they hold no
     * voice, so counting them in the split made a four-part instrument treat three voices on a part as "over its
     * share" while four slots sat in parts that cannot play. The share only breaks ties (nothing is reserved), so
     * this changes no allocation, only whose voice is given up when two could be. */
    uint32_t n = trk_live < NPART ? (trk_live ? trk_live : 1u) : NPART;
    uint32_t s = (voice_cap() + n - 1u) / n;
    return s ? s : 1u;
}
/* (FASE 1/9) WHAT LOSING A VOICE COSTS, ONE ORDER FOR THE WHOLE ALLOCATOR. The old pass sorted by class and
 * then jumped straight to "the part over its fair share" before loudness, so a part one note over its share
 * could lose a loud sustained note while a nearly inaudible one sat in the next part, still inside the same
 * class. The order below is the one a listener would give:
 *   1. the class (a released tail before a UNISON copy before a held note; the bass and the MONO / LEGATO
 *      lead are not candidates at all);
 *   2. freshness (a note struck two blocks ago is the player's newest sound);
 *   3. AUDIBILITY, in 1/32-of-full-scale buckets (env_out x the part's level): an inaudible note always goes
 *      before an audible one, whatever the fair share says;
 *   4. the fair share (a part holding more than its even split of the budget gives first), which only decides
 *      between voices that sound alike;
 *   5. the raw energy, then age (the older one), so the answer is deterministic. */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4, best_e = 0, best_bucket = 0xFFFFFFFFu, best_over = 2,
             best_fresh = 2, best_age = 0;
    uint32_t share = vshare();
    /* (FASE 1 2026-12-20) ONE PASS PER PART, NOT THREE OVER THE WHOLE POOL. This used to count the busy voices
     * of all five parts (60 slots), then call lowest_held() on each POLY part (12 more) and then walk every part
     * again for the candidates. The count and the bass are only ever read for the part whose candidate is being
     * weighed, so they are taken in the same pass that reads that part's slots: same values, same order of
     * comparison, and a part skipped by `soft` is not counted at all (it had no candidate to weigh). */
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode, low = NVOICE, cnt = 0, over;
        if (soft && t == self)
            continue;
        mode = trk_vmode(t);
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &V(t, i);
            if (!v->active || v->stage == 4u)
                continue;
            cnt++;
            if (mode == V_POLY && v->gate && (low == NVOICE || v->note < V(t, low).note))
                low = i;                            /* lowest_held(), here */
        }
        over = cnt > share ? 0u : 1u;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &V(t, i);
            uint32_t c, e, bucket, fresh;              /* over: the part's, from the count above (not a second one here) */
            if (!v->active || v->stage == 4u)
                continue;                               /* a fading slot is already on its way out: never re-kill it */
            if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the chord's fundamental */
            else
                continue;                               /* held bass, or the MONO / LEGATO / UNISON lead */
            e = v_energy(t, v);
            bucket = e >> 10;                           /* ~1/32 of full scale: audibility, not an exact rank */
            fresh = (uint32_t)v_fresh(v);
            if (c < cat || (c == cat && (fresh < best_fresh || (fresh == best_fresh &&
                    (bucket < best_bucket || (bucket == best_bucket &&
                     (over < best_over || (over == best_over && (e < best_e ||
                      (e == best_e && (best == NVOICE || v->age < best_age)))))))))))
            {
                cat = c;
                best = i;
                best_e = e;
                best_bucket = bucket;
                best_over = over;
                best_fresh = fresh;
                best_age = v->age;
                *pp = t;
            }
        }
    }
    return best;
}

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
/* (FASE 2, issue #107) THE MONITOR'S OWN PEAK. The peak of the polyphony used to be whatever the UI happened to
 * sample on its next frame, so a chord that rose and fell between two frames read as if it never happened, and a
 * voice taken for the budget read as a voice that simply stopped. The peak and the kills are counted where the
 * voices start and end (the allocator), and the UI reads them; sounding / release / fading are read on demand. */
static void voice_peak_now(void)                        /* O(1): the count is kept, not scanned.
                                                          * (FASE 3) The count includes the voices in
                                                          * their ~6 ms fade, and those are already replaced:
                                                          * reporting them made the peak read 17 on a budget
                                                          * of 12. The peak is what sounded, so it is taken
                                                          * in voice_stats (sounding + release) once a frame;
                                                          * a burst shorter than a frame is not polyphony the
                                                          * player heard. */
{
    (void)voice_live;
}
/* what the MONITOR prints: sounding (a key or the sequencer holds it), release (let go, still ringing), fading
 * (given up by the allocator or the overload guard: the ~6 ms fade), the peak since the last reset, and the
 * voices the allocator has taken since power-on. Every figure has a writer; N/A is never printed here. */
static void voice_stats(uint32_t *sounding, uint32_t *release, uint32_t *fading, uint32_t *peak, uint32_t *steals,
                        uint32_t *denied)
{
    uint32_t p, i;
    *sounding = *release = *fading = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &V(&trk[p], i);
            if (!v->active)
                continue;
            if (v->stage == 4u)
                (*fading)++;
            else if (v->gate)
                (*sounding)++;
            else
                (*release)++;
        }
    voice_live = *sounding + *release + *fading;         /* self-healing: the count matches the pool again */
    if (*sounding + *release > voice_peak)              /* (FASE 3) the fading ones are replaced voices, not
                                                          * polyphony: the peak is what sounded, and it can
                                                          * never read above the budget */
        voice_peak = *sounding + *release;
    *peak = voice_peak;
    *steals = voice_kills;
    *denied = voice_denied;
}
__attribute__((unused)) static void voice_stats_reset(void)
{
    voice_peak = voices_busy();                         /* the peak starts again from what is sounding now */
    voice_kills = 0;
    voice_denied = 0;
    {   /* (FASE 2 de esta ronda) the per-part counters start again with the peak */
        uint32_t p;
        for (p = 0; p < NPART; p++) {
            vpart_taken[p] = 0;
            vpart_denied[p] = 0;
        }
    }
}
static void voice_kill(voice_t *v)                      /* fade out over ~6 ms (env_tick stage 4; 0.6.74, was a block) */
{
    v->gate = 0;
    if (v->stage != 4u)
        v->kfade = 0;                                   /* (0.6.74: the fade from its start) */
    v->stage = 4;
    voice_kills++;
    {   /* (FASE 2 de esta ronda) and to whom it belonged: `vown` already knows the slot's owner in O(1), so no
         * caller has to pass the part and no signature changes */
        uint32_t owner = vown[VSLOT(v)];
        if (owner)
            vpart_add(&vpart_taken[owner - 1u]);
    }
}

/* (FASE 5/7, paso 2) THE STEALING POLICY, SELECTABLE. The allocator used to have one policy hard-wired: the
 * quietest release tail (quiet_tail, <-40 dB, released) and, if there was none, voice_victim's own order. Four
 * policies share the same scan now, so the same sequence can be run under each and the note that gets cut can be
 * compared -- which is the only way to say a policy is better without a unit to listen to. VSTEAL_AUTO is the
 * shipped behaviour, byte for byte: quiet_tail, then voice_victim. The others read the fields FASE 5/7 paso 1
 * added (t_on, t_off, prio) and the envelope level the pool already kept:
 *   RELEASE  a released voice (gate = 0), the quietest one first
 *   QUIET    the quietest voice of any phase (energy = env_out x the part's level)
 *   OLDEST   the oldest voice by t_on, among those with no musical priority
 *   HYBRID   released before held, then the quietest, then the oldest
 * A voice with prio != 0 is never taken by an alternative policy, and a stage-4 slot (already fading) never is. */
enum { VSTEAL_AUTO, VSTEAL_RELEASE, VSTEAL_QUIET, VSTEAL_OLDEST, VSTEAL_HYBRID, VSTEAL_MODES };
static uint32_t vsteal_mode;
void voice_steal_mode_set(uint32_t m) { vsteal_mode = m < VSTEAL_MODES ? m : VSTEAL_AUTO; }
uint32_t voice_steal_mode_get(void) { return vsteal_mode; }
/* (FASE 5/7) THE VICTIM'S KEY. Two numbers, the first coarser than the second, smaller = better victim; the pool
 * and the part compare exactly the same pair, so the best voice of a part is really the best candidate on the
 * table. Only HYBRID ranks by phase (a released voice before a held one); QUIET, RELEASE and OLDEST rank by one
 * number -- the energy, or the note's start -- and RELEASE is a filter below, not a third case here. */
static void steal_key(track_t *t, const voice_t *v, uint32_t *k1, uint32_t *k2)
{
    *k1 = vsteal_mode == VSTEAL_HYBRID && v->gate;
    *k2 = vsteal_mode == VSTEAL_OLDEST ? v->t_on : (uint32_t)v->env_out * (uint32_t)(t->p[P_LEVEL] + 1);
}
/* (FASE 5/7) THE ONE NOTE A POLICY NEVER TAKES: a part's lowest held note, its bass. The pool scan applies it per
 * part, so a policy cannot do what the shipped allocator avoided -- cutting the floor out from under a part. */
static uint32_t part_low(track_t *t)
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < t->vn; i++)
        if (V(t, i).gate && (low == NVOICE || V(t, i).note < V(t, low).note))
            low = i;
    return low;
}
/* the best candidate of one part (NVOICE: none). *k1o / *k2o carry its key, so the caller does not recompute it.
 * (v3.0.7) THE DYING-TAIL THRESHOLD IS AN ARGUMENT, AND quiet_tail IS GONE. The AUTO policy used to walk the pool in
 * a function of its own (quiet_tail) looking for the quietest released voice below -40 dB (env_out < 120): the same
 * scan with one extra test. Both are this function now, told what to look for:
 *   thr     0 = any level (QUIET, OLDEST, HYBRID); 120 = only a tail about to die (AUTO, the shipped policy)
 *   gate_ok 0 = released voices only (AUTO, RELEASE); 1 = either phase (QUIET, OLDEST, HYBRID)
 *   low     the part's bass to leave alone; NVOICE = protect nothing (AUTO never did, and tests/probe):
 *           AUTO is the function it always was, reached through the shared scanner instead of a copy of it. */
static uint32_t steal_turn;                         /* (3.3.40) where the next tie starts (see below) */
static uint32_t steal_scan_part(track_t *t, uint32_t low, uint32_t mode, uint32_t *k1o, uint32_t *k2o)
{
    uint32_t n, i = steal_turn, best = NVOICE, bk1 = 0xFFFFFFFFu, bk2 = 0xFFFFFFFFu;
    /* (3.3.40) A TIE ROTATES. Two voices with exactly the same key (the same level, or the same start) used to be
     * settled by slot order, so the scan took slot 0 every time and one voice paid for every steal in the pool --
     * the others never aged out of that position. The scan starts one slot after the last victim and wraps, so
     * among equals the cost moves round the part. The comparison is unchanged, and so is the winner whenever the
     * keys differ: this only decides the case the policy itself calls a tie. */
    for (n = 0; n < NVOICE; n++) {
        const voice_t *v;
        uint32_t slot = i, k1, k2;
        if (slot >= NVOICE)
            slot = 0;
        i = slot + 1u;                              /* the walk keeps going whatever the tests below skip */
        v = &V(t, slot);
        if (slot == low || !v->active || v->stage == 4u || v->prio)
            continue;                                  /* the bass, a fading slot and a protected note are out */
        if (v->gate && mode != VSTEAL_QUIET && mode != VSTEAL_OLDEST && mode != VSTEAL_HYBRID)
            continue;                                  /* AUTO and RELEASE only give up a note that is letting go */
        if (mode == VSTEAL_AUTO && v->env_out >= 120)
            continue;                                  /* AUTO: only a tail below -40 dB is imperceptible */
        steal_key(t, v, &k1, &k2);
        if (k1 < bk1 || (k1 == bk1 && k2 < bk2)) {
            bk1 = k1;
            bk2 = k2;
            best = slot;
        }
    }
    if (k1o)
        *k1o = bk1;
    if (k2o)
        *k2o = bk2;
    if (best != NVOICE)
        steal_turn = best + 1u;                     /* the next tie starts after this victim */
    return best;
}
static uint32_t steal_scan(track_t **pp, uint32_t mode)
{
    uint32_t p, best = NVOICE, bk1 = 0xFFFFFFFFu, bk2 = 0xFFFFFFFFu;
    uint32_t quiet = mode == VSTEAL_AUTO;              /* the dying tail: the threshold, and no bass to protect */
    for (p = 0; p < NPART; p++) {
        uint32_t k1, k2, k = steal_scan_part(&trk[p], quiet ? NVOICE : part_low(&trk[p]), mode, &k1, &k2);
        if (k == NVOICE)
            continue;
        if (k1 < bk1 || (k1 == bk1 && k2 < bk2)) {
            bk1 = k1;
            bk2 = k2;
            best = k;
            *pp = &trk[p];
        }
    }
    return best;
}

/* one entry point for every "make room" decision: the policy's scan, then the allocator's own order, which is the
 * fallback that guarantees a decision (so a policy can never leave the note waiting without a voice) */
static uint32_t steal_pick(track_t *t, int soft, track_t **pp)
{
    uint32_t k = steal_scan(pp, vsteal_mode);
    return k != NVOICE ? k : voice_victim(t, soft, pp);
}

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    /* (FASE 4) THE SCAN ONLY WHEN THE POOL COULD BE AT ITS CAP. voice_live counts every active voice (fading
     * ones too), so it is an upper bound of voices_busy(): below the cap, the scan cannot change this branch.
     * Measured with tests/alloc_bench.c: a note starts without walking 6 x 12 slots. */
    if (voice_live < voice_cap() || voices_busy() < voice_cap()) {
        /* (v1.5.17) THE LOAD GOVERNOR DOES NOT CUT A TAIL HERE ANY MORE. load_tight used to take a released
         * tail with the budget free (below, and in voice_alloc), to keep the voice count flat above 65 % of a
         * half. A tail in release renders every sample a new note does, so the kill bought no CPU at all -- it
         * only stopped the count from growing towards the cap the user chose -- and it paid for that with a
         * decay cut 6 ms short, which is what one hears. The protection that matters stays: the cap (this is
         * the contract the allocator keeps) and the overload guard in audio.c, which sheds a voice after two
         * halves above 80 %. tests/poly_six_test.c E measures this with the governor set. */
        return 1;
    }
    k = steal_pick(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * NPART < NVOICE parts protects one voice at most) */
    voice_kill(&V(vp, k));
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    /* (FASE 1/9) A REVIVED FADE PAYS AGAIN. A stage-4 slot is not sounding (voices_busy() does not count it),
     * so restarting it makes it one more voice than the budget has: the fade that voice_room asks for here is
     * the payment, not a second cut for the same note. Measured with tests/regress.c chk_retrigger_budget: drop
     * this call and a same-note retrigger of a fading slot reads thirteen voices on a budget of twelve. */
    if (v->stage == 4u)
        voice_room(t, 0);
    return v;
}

/* POLY allocation (within the engine's voice cap). DRUM: reuse its lane; other engines: the same note.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np, best, low, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    /* (3.5) the window is the limit now, not the engine: when every slot the part holds is sounding and the
     * engine could take one more, ask the pool for a slot before stealing one of its own. A slot that is not
     * sounding changes hands, so nothing moves and nothing clicks; in the shipped pool nothing is left to ask */
    np = trk_nvoice(t);
    /* (FASE 6) a part whose window or cap is 0 has no voice to give: a project imported with vn = 0 used to
     * divide by zero here (the round-robin update) and hand back a pointer the caller wrote through. ASan
     * found it in tests/fuzz_proj.c. Dropping the note is what a part with no voices should do. */
    if (!np)
        return 0;
    if (np == t->vn && np < NVOICE) {
        uint32_t busy = 0;
        for (i = 0; i < np; i++)
            busy += V(t, i).active != 0;
        if (busy == np && voice_window_grow(t))
            np = trk_nvoice(t);
    }
    best = np;
    if (t->engine == ENGI_DRUM) {
        voice_t *v = drum_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
    for (i = 0; i < np; i++) {
        if (V(t, i).active && V(t, i).note == note)
            return voice_reuse(t, &V(t, i));
        nfree += !V(t, i).active;
    }
    /* (FASE 3) ONE SCAN, AND NONE UNDER THE LOAD BUDGET. This walked all NPART x NVOICE voices twice for
     * every note started with a free slot (the condition and the victim test), and it walked them even when
     * load_tight alone decided the branch. Under the budget -- where a busy unit spends its notes -- the
     * scan is now skipped until a victim is actually needed, and otherwise the count is taken once. */
    if (nfree) {
        track_t *vp = 0;
        uint32_t k;
        /* (FASE 4) voice_live is an upper bound of voices_busy(): under the cap the pool cannot be full, and the
         * exact scan (and the victim search behind it) runs only when it could be. Same branch, same steals. */
        if (voice_live >= voice_cap() && voices_busy() >= voice_cap()) {   /* (0.6.18: a dying tail when the
                                                                           * budget is full) */
            k = steal_pick(t, 0, &vp);
            if (k < np && vp == t)
                return &V(t, k);                        /* our own: restart it in place (no click) */
            if (k < NVOICE)
                voice_kill(&V(vp, k));
        }
    }
    if (t->p[P_ALLOC] || t->p[P_GLIDE]) {
        for (i = 0; i < np; i++) {
            int32_t d = V(t, i).pitch_cur - (int32_t)note * 16;
            if (V(t, i).active)
                continue;
            d = d < 0 ? -d : d;
            if (!V(t, i).pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!V(t, k).active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &V(t, best);
    low = part_low(t);                                   /* the lowest held note is protected */
    /* (FASE 5/7, paso 2) A SELECTED POLICY DECIDES HERE TOO. Most steals never reach the pool: with the part's
     * window full and no free slot, the victim is one of this part's own, and that tiers were hard-wired (fading,
     * then quiet release, then quiet held). When a policy is selected it replaces those tiers for this part, with
     * the same protections: the lowest held note stays, a fading slot is never taken twice, prio is respected. */
    if (vsteal_mode != VSTEAL_AUTO) {
        uint32_t pick = steal_scan_part(t, low, vsteal_mode, 0, 0);
        if (pick < np)
            return voice_reuse(t, &V(t, pick));
    }
    /* (FASE 1/9) THE PART'S OWN SLOTS, BY WHAT LOSING EACH ONE COSTS. This used to take the OLDEST release,
     * or the oldest non-bass, without looking at how loud either was, and its last resort was voice 0 whatever
     * played there. Now: a slot already fading (its budget is spent, it is on the way to silence and taking it
     * does not need another kill), then the quietest release, then the quietest held note that is not the bass;
     * age only breaks a tie. A one-voice part (cap 1) still replaces its own note, as MONO does. */
    for (i = 0; i < np; i++)
        if (V(t, i).active && V(t, i).stage == 4u &&
            (best >= np || V(t, i).env_out < V(t, best).env_out))
            best = i;
    if (best >= np)
        for (i = 0; i < np; i++)
            if (V(t, i).active && !V(t, i).gate && V(t, i).stage != 4u &&
                (best >= np || V(t, i).env_out < V(t, best).env_out ||
                 (V(t, i).env_out == V(t, best).env_out && V(t, i).age < V(t, best).age)))
                best = i;
    if (best >= np) {
        /* the winner's measures are kept in locals: the comparison reads them once a slot, not six times */
        uint32_t be = 0, bf = 1, bage = 0;
        int have = 0;
        for (i = 0; i < np; i++) {
            const voice_t *c = &V(t, i);
            uint32_t e, fr;
            if (i == low || !c->active || !c->gate)
                continue;
            e = v_energy(t, c);
            fr = (uint32_t)v_fresh(c);
            if (!have || fr < bf || (fr == bf && (e < be || (e == be && c->age < bage)))) {
                have = 1;
                best = i;
                be = e;
                bf = fr;
                bage = c->age;
            }
        }
    }
    if (best >= np) {
        if (np != 1u || low >= np)
            return 0;                                    /* nothing cheap enough to take: deny, never cut blind */
        best = low;                                      /* a one-voice part: the new note replaces its own */
    }
    return voice_reuse(t, &V(t, best));
}

/* glide: RATE = a fixed speed, TIME = the same time for any interval */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d * 256 / ticks > 0 ? d * 256 / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

/* (JIANT 0.6.81) SCL TRANS: the track's every note this many semitones up or down as it sounds (the keys, the
 * sequence, MIDI, the ARP alike; recorded as played: it was the keys' alone, the sequence did not follow). Kits: none */
/* (P0 2026-12-26) THE LIVE ENGINE'S INDEX, WITHOUT THE DIVIDE. `t->engine` is validated where it is written
 * (main.c's felucca_init through eng_idx, voice.c eng_idx, a project's engines, the UI's % NENGINES), so the
 * modulo was belt and braces in the hottest paths: pi32v2 divides in its div unit (~9 cycles) and this ran per
 * track per block and in trk_trans. A compare and a select keep exactly the same safety -- out of range means
 * engine 0, as `% NENGINES` did for the only values that can arrive -- and cost no divide. Three sites, and the
 * measured XIP of `voice + mod` after it is in the commit. */
#define ENG_LIVE(e) ((e) < NENGINES ? (e) : 0u)
static int32_t trk_trans(const track_t *t)
{
    const engine_t *e = ENGINES[ENG_LIVE(t->engine)];
    return e->oneshot || e->keys ? 0 : t->p[P_TRANS];
}
/* (v1.12.4) TILT: ONE POLE BETWEEN A VOICE AND THE PART, WHICH IS WHERE NOBODY HAD ONE.
 * The part's FILTER (track_filter) is a resonant SVF on the part's sum; FX > DIST's TONE and the master EQ sit
 * after the mix; the engines that have a tone of their own (the E knobs, P_DTONE) can only do it inside their maths.
 * A voice's tilt is none of those: a first-order high shelf whose DC gain is exactly 1, so the fundamental and the
 * body stay where they were and only the top of THAT note moves -- twelve voices tilt twelve times, a chord keeps
 * its balance, and the drums and FM6, which do not run the part filter at all, get the same knob as a saw.
 * amt 0 is not "almost off": k is then 64, lp + hp is x to the bit, and voice.c skips the call entirely, which is
 * why every render of this tree before the parameter existed is still identical.
 * The cost is one pole (4 B a slot) and four instructions a sample, only while a voice has it on. */
static __attribute__((noinline)) void tilt_voice(voice_t *v, int32_t *out, uint32_t n, int32_t amt)
{
    int32_t lp = v->tilt_lp, k = 64 + (clamp(amt, -64, 63) * 3) / 4;   /* 16 .. 111: -12 dB .. +4.9 dB, 1.0 at 0 */
    uint32_t i;
    for (i = 0; i < n; i++) {
        /* (FASE 2/6 2026-12-26) A SAMPLE THE POLE WAS NEVER MEANT TO SEE IS CLAMPED, NOT MULTIPLIED. Both halves of the
         * shelf leave int32 on a fuzzed scene: x - lp, and then hp * k with k up to 111, which the UBSan run reached as
         * -529 058 041 * 74 (voice.c:1150). One voice before the part's sum never passes VOICE_FS's order (24 000), so
         * the bound of 1 048 575 is 40 times the loudest real sample and no audio path sees it: what it does is keep
         * the pole's own state and the product inside the type. */
        int32_t x = clamp_sym(out[i], 1048575), hp;
        lp += (x - lp) >> 3;                            /* the pole: ~880 Hz at 44.1 kHz, the tilt's own pivot */
        hp = x - lp;
        out[i] = lp + ((hp * k) >> 6);
    }
    v->tilt_lp = lp;
}

static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    int stolen = sounding && v->note != note;            /* (FASE 1/9) before v->note is overwritten below */
    /* (FASE 3) A SOUNDING VOICE TAKEN FOR ANOTHER NOTE IS A STEAL, and it used to be invisible: a part
     * whose window is full replaces its own oldest voice in place (no fade, no voice_kill), so 20 notes into
     * 12 voices reported zero steals. The note it was playing is cut all the same, and the monitor has to say
     * so. A retrigger of the same note is a repeat, not a steal. */
    if (stolen) {
        voice_kills++;
        dbg_evt(DBG_EV_VOICE);                     /* (FASE ADICIONAL 3) a voice was taken from a note */
        vpart_add(&vpart_taken[(uint32_t)(t - trk)]);    /* (FASE 2 de esta ronda) and to the part that owned
                                                         * it: this in-place path is the one a full window takes,
                                                         * so it is the one that most needs a name */
    }
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
#if FELUCCA_VRESET
    if (!sounding) {                                /* (3.6) a voice that is not sounding starts from silence: the
                                                     * oscillator and filter state of whatever note used this slot
                                                     * before is not inherited. Off by default: it changes the sound
                                                     * of the shipped layout (36 renders), see docs/VOICE_POOL.md */
        uint32_t z;
        for (z = 0; z < 3u; z++)
            v->ph[z] = 0;
        for (z = 0; z < 8u; z++)
            v->s[z] = 0;
        v->fine = 0;
        v->tilt_lp = 0;                             /* (v1.12.4) a lent slot does not inherit the pole either */
    }
#endif
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    int32_t pc0 = v->pitch_cur;
    uint32_t keep = e->keep;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    if (!v->active)                                     /* (FASE 3) a voice starting from silence: one more live */
        voice_live++;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->t_on = vclock;                              /* (FASE 5/7) the note's age, in control ticks */
    v->t_off = 0;
    v->prio = 0;
    v->fin_d = 0;
    v->gacc = 0;
    v->pitch16 = ((int32_t)note + trk_trans(t)) * 16 + t->pfx_rpit;   /* (pfx.c RANDOM: 0 but while it is held) */
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->pat = 0;                                         /* (QG-1 1.6) a new key starts with no poly pressure */
    v->mrnd = t->m_rnd;
    /* (3.5) M.STRT: this note's first sample waits a random 0..20 ms (0 with M.STRT at 0: bit-identical). A voice
     * that was not sounding only -- a retrigger of a sounding one is a musical repeat and must not move -- and the
     * wait comes from this note's own RAND and age, so no state is shared and two notes never wait the same. The
     * voice is silent while it waits and its envelope has not begun: it cannot click. */
    v->mstart = 0;
    if (!sounding && t->p[P_MSTART]) {
        uint32_t span = (uint32_t)t->p[P_MSTART] * 27u / 127u;        /* 27 blocks ~ 19.6 ms at 44.1 kHz */
        uint32_t h = ((uint32_t)v->mrnd * 2654435761u) ^ (v->age * 2246822519u);
        v->mstart = (uint8_t)(1u + (h >> 15) % (span + 1u));          /* never 0: the note does move */
    }
    t->m_vi = (uint8_t)vindex(t, v);                 /* (3.6) the window index, as v - t->v was: mod.c reads
                                                     * V(t, m_vi), and a pool slot is not a window index */
    glide_set(t, v, glide);
    /* (FASE 1/9) A STEAL THAT STAYS IN ONE SLOT DOES NOT JUMP IN PITCH. When the window is full and the
     * cheapest voice to take is one of the part's own, the note is restarted there: the envelope and the phase
     * were already kept (no click), but the pitch moved in a single sample, which is the "cut too abruptly" one
     * hears. The new pitch is reached over two control ticks (~1.5 ms at CTL 32) from the phase the voice is
     * already in: no gap, no amplitude step, and the new note is at its pitch by the end of its first block. A
     * GLIDE or a LEGATO slide still wins -- this only fills the silence where there was no glide. */
    if (stolen && !glide && !e->oneshot && trk_vmode(t) == V_POLY) {
        int32_t d = v->pitch16 - pc0;
        v->pitch_cur = pc0;
        v->gacc = 0;
        v->gstep = (d < 0 ? -d : d) * 128;              /* Q8, two ticks */
    }
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
    }                                                   /* sounding: the attack starts from the current level */
    {   /* (FASE 1 2026-11-25) the slot's engine state: WHEEL's wheels, ADDITIVE's partials and NOISE's CHARACTER
         * filters share one arena, so a slot taken by another engine starts from zero instead of reading the last
         * engine's bytes. Same engine: untouched, which keeps WHEEL's free-running wheels and its seeding as they
         * were (the goldens of every engine are bit-identical). Engines that keep no per-slot state only move the
         * tag; the memset runs once per slot per engine, never per note of the same engine. */
        uint32_t sl = VSLOT(v);
        if (slot_eng[sl] != t->engine) {
            memset(slot_arena[sl].b, 0, sizeof slot_arena[sl].b);
            slot_eng[sl] = (uint8_t)t->engine;
        }
    }
    e->note_on(t, v);
    if (sounding && !e->sampled) {                     /* retrigger / steal: keep phases and filter */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
        if (e == &ENG_LOFI && t->p[P_LRTRG] && t->p[P_E1] >= RW_BYTE) {   /* (2.1) T.CLK = FREE: join the formula */
            uint32_t ft = (fm1_ms * 8u) & 0x00FFFFFFu;                    /* (the same clock lofi_note_on reads) */
            v->s[2] = (int32_t)ft;
            v->ph[0] = 0u;
            v->ph[1] = ft << 8;
        }
    }
}

/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv, i;
    if (mode == V_UNISON && t->vn < trk_vcap(t))
        voice_grow_to(t, trk_vcap(t));              /* (3.5) the whole spread, not what the last phrase left */
    nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
    for (i = 0; i < nv; i++) {
        voice_t *v = &V(t, i);
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
            if (nv > 1u && i && !ENGINES[t->engine]->sampled) {   /* random start phases: */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                seed = seed * 1664525u + 1013904223u;
                v->ph[0] += seed;
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = ((int32_t)note + trk_trans(t)) * 16 + t->pfx_rpit;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = *ms_p(t, t->nmono - 1u);
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && *ms_p(t, i) < n)
            n = *ms_p(t, i);
        if (t->p[P_PRIO] == 2 && *ms_p(t, i) > n)
            n = *ms_p(t, i);
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (*ms_p(t, j) != note)
            *ms_p(t, k++) = *ms_p(t, j);
    t->nmono = (uint8_t)k;
}

static int pfx_note(track_t *t, uint32_t note, uint32_t vel);   /* pfx.c (in fx.c) */

/* (FASE 1) A NOTE THAT ARRIVES WHILE CORE 1 IS RENDERING WAITS FOR THE NEXT BLOCK. The key scan runs from
 * TIMER5, nested inside the audio ISR, and the render has handed parts 3..6 to core 1: an allocation there
 * (voice_window_grow hands a slot from another part, voice_start writes the voice, a steal writes another
 * part's) raced the core that was reading those same windows. Grounds: core 1's job is `job != done` in the
 * mailbox; when it is, the note is kept here and replayed at the next block start (voice_defer_flush, called
 * from events_block before the block hands out any work), when core 1 is idle. A full queue drops the note
 * (a note-off is never dropped: it is applied at once, because a stuck note is worse than a race of one
 * block on an event the player already ended). (ETAPA 1) THE QUEUE HOLDS THE WHOLE KEYBED. Its scan is 27
 * keys, and with an 8-entry queue a chord over it wrote the pool from a nested interrupt while core 1 was
 * reading the same windows. 32 entries cover every key transition of one scan; the struct is four bytes. */
#define VQ_N 32u
static struct { uint8_t t, off, note, vel; } vq[VQ_N];
static uint8_t vq_n, vq_replay;
static void trk_note_on(track_t *t, uint32_t note, uint32_t vel);
static void trk_note_off(track_t *t, uint32_t note);
static int voice_mc_busy(void) { return !vq_replay && FELUCCA_MC_BUSY(); }
/* 1 = kept for the next block, 0 = apply it now */
static int voice_defer(track_t *t, uint32_t off, uint32_t note, uint32_t vel)
{
    if (vq_n >= VQ_N)
        return 0;                                      /* (F4, #107) full: it is applied at once, as a note-off
                                                        * already was. Dropping it lost keys of a chord -- twelve
                                                        * keys inside one core-1 job came out as the eight that fit,
                                                        * which is the "polyphony stops at 7" the report measured
                                                        * on the unit -- and a key the player pressed is never the
                                                        * thing to give up for a mailbox. The race this guards
                                                        * against is one block of window state, the same one the
                                                        * note-off took already; a lost note is not recoverable. */
    vq[vq_n].t = (uint8_t)(uint32_t)(t - trk);
    vq[vq_n].off = (uint8_t)off;
    vq[vq_n].note = (uint8_t)note;
    vq[vq_n].vel = (uint8_t)vel;
    vq_n++;
    return 1;
}
/* block start, core 0, before the block's jobs: replay in order, with the pool at rest */
static void voice_defer_flush(void)
{
    uint32_t i;
    if (!vq_n)
        return;
    vq_replay = 1;
    for (i = 0; i < vq_n; i++) {
        track_t *t = &trk[vq[i].t];
        if (vq[i].off)
            trk_note_off(t, vq[i].note);
        else
            trk_note_on(t, vq[i].note, vq[i].vel);
    }
    vq_n = 0;
    vq_replay = 0;
}
static uint8_t trk_hush;
static uint8_t trk_live = 4;
static volatile uint8_t asleep_hit;                     /* (0.6.28) a note went to a track asleep (ui_input: the hint) */                            /* (JIANT 0.6.18) MENU > TRACKS: the tracks that play (4 LOW CPU, the
                                                         * default; 6 HIGH): the ones past it get no notes and stop,
                                                         * their sounds and steps kept (fx.c mix_part) */                                /* (0.6.15) bit k: track k muted by GLO's solo / the FX layer's
                                                         * black key (perform.c): no new notes, as MUTE (a MIDI mute: a
                                                         * silenced track's voices end, it costs nothing) */
static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)
{
    if (voice_mc_busy() && voice_defer(t, 0, note, vel))
        return;                                         /* (FASE 1) core 1 is rendering: next block */
    uint32_t any = 0, i, mode = trk_vmode(t);
    if ((uint32_t)(t - trk) >= trk_live && !t->p[P_MUTE]) {
        asleep_hit = 1;                                 /* (0.6.28) a note for a track asleep: the UI says so */
        return;
    }
    if (t->p[P_MUTE] || ((trk_hush >> (trk_index(t))) & 1u) ||
        (t->engine == ENGI_DRUM && drum_muted(note)))   /* (DRUM: its group mutes) */
        return;
    if (pfx_note(t, note, vel))                         /* the punch-in effects (pfx.c): a repeat holds the track */
        return;
    if (t->xf_on || t->eng_req != t->engine) {          /* engine switch under way: after the fade */
        for (i = 0; i < t->xp_n && *xp_note_p(t, i) != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < XP_N)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        *xp_note_p(t, i) = (uint8_t)note;
        *xp_vel_p(t, i) = (uint8_t)vel;
        return;
    }
    mod_note(t, note, vel);                             /* the matrix's VEL / KEY / RAND */
    for (i = 0; i < NVOICE; i++)
        any |= V(t, i).gate;
    if (!any && t->p[P_LPHASE] >= 0) {                 /* fresh phrase, PHASE set: the LFO from PHASE, FADE from 0.
                                                         * (1.2.1-GW, JIANT 0.9.18) FREE (PHASE -1) restarts neither:
                                                         * it runs on, its FADE once from a project's load
                                                         * (lfo_fade_restart; it faded in again on every note) */
        t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        if (!v) {                                       /* (FASE 2, #107) a note with no voice is a figure of its own */
            voice_denied++;
            vpart_add(&vpart_denied[(uint32_t)(t - trk)]);
            return;
        }
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0 && !ENGINES[t->engine]->oneshot);
        voice_peak_now();                               /* (FASE 2) the peak, kept where the voices start */
        return;
    }
    {
        uint32_t sounding = t->mono_note && V(t, 0).active && V(t, 0).gate, want;
        mono_remove(t, note);
        if (t->nmono >= MONO_STACK_N)
            mono_remove(t, *ms_p(t, 0));
        *ms_p(t, t->nmono++) = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
        voice_peak_now();                               /* (FASE 2) UNISON is a peak too */
    }
}

static void trk_note_off(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
    if (voice_mc_busy() && voice_defer(t, 1, note, 0))
        return;                                         /* (FASE 1) core 1 is rendering: next block */
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (*xp_note_p(t, i) != note) {
            *xp_note_p(t, k) = *xp_note_p(t, i);
            *xp_vel_p(t, k++) = *xp_vel_p(t, i);
        }
    t->xp_n = (uint8_t)k;
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, V(t, 0).vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (V(t, i).gate) {
                        V(t, i).gate = 0;
                        V(t, i).stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (V(t, i).note == note && V(t, i).gate) {
            V(t, i).gate = 0;
            V(t, i).stage = 3;
        }
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &V(t, i);
        v->gate = 0;
        if (!v->active)
            v->stage = 0;
        else if (v->stage != 4u)                         /* (FASE 4/5) a fading voice stays on its fade:
                                                          * turning it back to release counted it as busy again */
            v->stage = 3;
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
}

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 4u                                    /* 4 x 32 samples: 2.9 ms */
/* (0.6.41) smoother: an engine switch fades out over XF_ENG (11.6 ms) and what was held (keys, the sequencer's notes:
 * xf_held, before the load's release) starts on the new engine, fading in over XF_ENG; an engine's list value
 * (WAVE, CHIP, TYPE .. F_ENUM) changed while it sounds: a dip, XF_DIP out on the old value and in on the new one, the
 * voices going on (it clicked: the wave swapped mid-cycle); (0.6.81) a value with names too (FM6's ALG, its SLOT) */
#define XF_ENG 16u
#define XF_DIP 4u                                       /* (0.6.81: 2.7 ms each way, was 1.3: a tick) */
static int eng_kit(uint32_t e) { return ENGINES[ENG_LIVE(e)]->oneshot; }
static uint32_t xf_held(const track_t *t, uint8_t *nt, uint8_t *vl)   /* the notes held (up to XP_N): their count */
{
    uint32_t i, k, n = 0;
    if (eng_kit(t->engine) || eng_kit(t->eng_req))
        return 0;                                       /* (hits: nothing held) */
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &V(t, i);
        if (!v->active || !v->gate)
            continue;
        for (k = 0; k < n && nt[k] != v->note; k++)
            ;
        if (k == n && n < XP_N) { nt[n] = v->note; vl[n++] = v->vel; }
    }
    return n;
}
static void engine_block(track_t *t)
{
    vclock++;                                   /* (FASE 5/7, paso 1) the control clock: one tick per part per block */
    uint32_t i, any = 0;
    if (!t->xf_on && t->eng_req == t->engine && !eng_kit(t->engine)) {   /* a list value changed while it sounds */
        const engine_t *e = ENGINES[ENG_LIVE(t->engine)];
        /* (FASE 1 2026-12-20) FIRST, THE CHEAP QUESTION: DID ANY OF THE EIGHT MOVE? The loop below asks the
         * engine for a descriptor (an indirect call through e->desc) for each of the eight values, and did it
         * on every block of every track -- 8 x 5 tracks x 1 378 blocks a second -- to find out that none of
         * them had changed. The byte compare is exact, not a heuristic: the loop can only break on a value
         * that differs from pe_old, so when all eight are equal there is nothing to find. */
        if (memcmp(&t->p[P_E0], t->pe_old, 8u * sizeof t->pe_old[0]))
            for (i = 0; i < 8u; i++) {
                const param_desc_t *d = e->desc ? e->desc(t, i) : 0;
                if (t->p[P_E0 + i] != t->pe_old[i] && ((d ? d : &e->edit[i])->fmt == F_ENUM || (d ? d : &e->edit[i])->names != PN_NONE))
                    break;
            }
        else
            i = 8u;                                 /* nothing changed: no dip to start */
        for (any = 0; i < 8u && any < NVOICE; any++)
            if (V(t, any).active && V(t, any).env_out)
                break;
        if (i < 8u && any < NVOICE) {
            t->xf_on = 1; t->xf = t->xf_len = XF_DIP; t->xf_dip = 1;
            return;                                     /* (pe_old: the old value, for the dip's way out) */
        }
        any = 0;
    }
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= V(t, i).active;
            if (any) {
                t->xf_on = 1;
                t->xf = t->xf_len = XF_ENG;
                t->xf_dip = 0;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        if (t->xf_dip) {                                /* the dip's end: the same voices, in again on the new value */
            t->xf_on = t->xf_dip = 0;
            t->xin = t->xin_len = XF_DIP;
            for (i = 0; i < 8u; i++)
                t->pe_old[i] = t->p[P_E0 + i];
            return;
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &V(t, i);
            if (v->active)
                voice_live--;                           /* (FASE 3) the live count */
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
            /* (FASE 3/9) AND ITS STATE DOES NOT CROSS ENGINES. v->s[] is the running filter, the tilt's split,
             * the DC blocker: each engine keeps its own numbers there, at its own scale (engine_t.keep, for a
             * re-trigger inside one engine). Handed to the engine that arrives next, a 10^7 state was the
             * input of a Q15 multiply: signed overflow in the churn run (eng_wavetable tilt) and, before it, a
             * blast the limiters had to catch. The voices of a switched track are dead here, so the state is
             * cleared with them. */
            memset(v->s, 0, sizeof v->s);
        }
        any = t->engine != eng_idx(t->eng_req);
        t->engine = eng_idx(t->eng_req);
        /* (FASE 1 2026-11-25) the old engine's voices are all ended above (active = gate = 0), so its per-track
         * state -- FM6's notes or the DRUM kit's lanes -- is dead: clear the arena before the new engine writes
         * over it. Without this, a stale DRUM lane owner would point into whatever the next engine left there. */
        memset(eng_arena[trk_index(t)].b, 0, ENG_ARENA_BYTES);
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on(t, *xp_note_p(t, i), *xp_vel_p(t, i));
            if (n && any)                               /* (0.6.41) on the new engine: in, not at once */
                t->xin = t->xin_len = XF_ENG;
        }
    }
    for (i = 0; i < 8u; i++)                            /* the engine's own values, for a later fade */
        t->pe_old[i] = t->p[P_E0 + i];
}

/* (0.6.13) a sound loaded (a preset, a user preset, a section: seq.c panic_req): what still sounds fades out over
 * XF_BLOCKS on the values it had (as an engine switch does), not its release on the new sound's (its filter, its
 * levels: the old notes jumped bright and loud, sharp highs at every preset change); the notes asked for meanwhile
 * after it. (2.38.0) THE VALUES IT HAD ARE THE TRACK'S OWN, KEPT BY THE ISR (track_t.pc_old, refreshed at the end of
 * every block that rendered voices in track_render): the fade holds whichever path changed the sound -- ui.c's
 * load_begin, project.c, userpreset.c, song_play.c's engine per step -- and every track of a section, not one. What
 * it replaces was load_begin's copy, one track at a time, and read from the main loop with the IRQ on: an engine
 * switch from anywhere else (a song's step, a project) faded on the NEW values and clicked (ANALOG -> LOFI, 5 028
 * against the 3 237 of its settled texture, tests/hostsim.c xfade_test) */
static __attribute__((noinline)) void xf_keep(track_t *t)   /* (2.38.0) one loop, not the render path's two */
{
    memcpy(t->pc_old, t->p, sizeof t->pc_old);
}
static void trk_fade_out(track_t *t)
{
    uint32_t i, any = 0;
    if (t->xf_on)
        return;
    for (i = 0; i < NVOICE; i++)
        any |= V(t, i).active;
    if (any) {
        t->xf_on = 1;
        t->xf = t->xf_len = t->eng_req != t->engine ? XF_ENG : XF_BLOCKS;   /* (0.6.41: another engine, longer) */
        t->xf_dip = 0;
    }
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15.
 * (v2.27.0) crv is the attack's curvature: the matrix destination ECRV, -64..63, 0 when no slot names it. The
 * attack was the one stage with a fixed shape -- a straight line -- while the decay and the release were
 * already exponential. A positive crv starts fast and eases in (the edge of a gate, a pick); a negative one
 * starts slow and rushes at the top (a swell, a bowed pad). It bends the ramp's own step by where the ramp is,
 * so the level still rises monotonically and lands exactly on the peak; at 0 the sum is the same integer as
 * before, so every existing sound is bit-identical. */
static int32_t env_tick(track_t *t, voice_t *v, int32_t crv)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
    switch (v->stage) {
    case 1: {
        int32_t inc = (int32_t)ENV_LIN[p[P_ATK] & 127];
        if (crv) {
            int32_t d = (32768 - (v->env >> 8)) * crv;  /* +-2^21: twice the step at the foot, the plain step at the
                                                         * top (crv > 0), or the other way round (crv < 0) */
            inc += (int32_t)(((int64_t)inc * d) >> 22);   /* >> 22, not 21: half .. one and a half times the
                                                         * step, so the ends of the knob are musical and not a
                                                         * crawl (at >> 21 the swell stalled at one unit a tick */
            if (inc < 1)
                inc = 1;                                /* a tick always moves: no stuck attack */
        }
        v->env += inc;
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    }
    case 2:
        v->env += mulq16(sus - v->env, ENV_EXP[p[P_DEC] & 127]);
        if (p[P_ELOOP] == 1 && v->gate && v->env - sus < (1 << 18))   /* (JIANT 0.4) LOOP: at the sustain (within
                                                         * 1/64), held: the attack again from here (an ADSR-shaped LFO) */
            v->stage = 1;
        else if (p[P_ELOOP] == 2 && v->env >= sus && v->env - sus < (1 << 18))   /* (v1.12.6) ONE: the same point,
                                                         * but it goes on to the release instead of round: a key
                                                         * gives its note the whole shape and the voice frees itself
                                                         * while the key is still down. Held or not, the same shape:
                                                         * ENV DEST's LOOP knob reads OFF / LOOP / ONE and the two
                                                         * values a project could already hold mean what they did */
            v->stage = 3;
        break;
    case 3:
        v->env -= mulq16(v->env, ENV_EXP[p[P_REL] & 127]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            if (v->active)
                voice_live--;                           /* (FASE 3) the live count */
            v->active = 0;
        }
        break;
    case 4:                                             /* given up (another part, the load): it fades out. (JIANT
                                                         * 0.6.74) A half cosine over 6 blocks (~4.4 ms), each block's
                                                         * ramp between (KFADE: each block's gain over the last's):
                                                         * gentle in and out. One block (0.7 ms, full to 0, as before)
                                                         * clicked on every steal, a bass note most; longer would keep
                                                         * more voices rendering under load */
    {
        static const uint8_t KFADE[6] = {239, 206, 171, 128, 69, 0};
        v->env = (int32_t)(((int64_t)v->env * KFADE[v->kfade < 6u ? v->kfade : 5u]) >> 8);
        v->kfade++;
        if (v->kfade >= 6u || !v->env) {
            v->env = 0;
            v->stage = 0;
            if (v->active)
                voice_live--;                           /* (FASE 3) the live count */
            v->active = 0;
        }
        break;
    }
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* TUNE in cents: whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t tune = song.g[G_TUNE] >= 0 ? song.g[G_TUNE] * 16 / 100 : -((-song.g[G_TUNE] * 16 + 99) / 100);
    int32_t tune_fine = (song.g[G_TUNE] * 16 - tune * 100) * 2367 / 16000;   /* rest, in 1/4096 (1 ct = 2.367) */
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
    if (ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
    } else {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    uint32_t nr = 0, fade = t->xf_on && t->xf;
    int16_t p_new[P_COUNT];
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (fade) {                                         /* (2.38.0) the sound as it was: the common part it rendered
                                                         * with last block and the old engine's own values */
        memcpy(p_new, t->p, sizeof p_new);
        memcpy(t->p, t->pc_old, sizeof t->pc_old);
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = t->pe_old[i];
    }
    track_lfo_tick(t);
    {   /* (0.6.50) MORPH slewed (at most 3 of the knob's steps a block) and ramped by the engines across the block */
        int32_t g = clamp(p[P_MORPH], 0, 127) << 8, c = t->mo_cur;
        t->mo_prev = (uint16_t)c;
        t->mo_cur = (uint16_t)(c + clamp(g - c, -(3 << 8), 3 << 8));
    }
    dx_xon = 0;                                         /* (0.6.48) a DRUM part's IMAGE and SENDs (eng_drum.c) */
    if (e == &ENG_DRUM)
        drum_side_begin(t, n);
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
        e->block(t);
    for (i = 0; i < t->vn; i++) {                       /* (FASE 2/9) the part's window, not all NVOICE: slots past vn
                                                         * are VDEAD, inert by construction, and the loop ran them every
                                                         * block for every part (five parts x twelve, a quarter of the pool) */
        voice_t *v = &V(t, i);
        vmod_t m;
        int32_t env, pitch;
        if (!v->active)
            continue;
        /* (FASE 5/7, paso 1) the release's age, stamped once where every path that lifts a gate ends up: the
         * note-off, the panic, the engine swap and a steal all leave gate = 0 behind them. Recorded only. */
        if (!v->gate && !v->t_off)
            v->t_off = vclock ? vclock : 1u;
        if (v->mstart) {                                /* (3.5) M.STRT: still waiting; the envelope has not begun */
            v->mstart--;
            continue;
        }
        {
            env = env_tick(t, v, t->ecrv);   /* (v2.27.0) the block's curve (mod.c mod_begin); 0 = the line */
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                if (e->done(t, v)) {
                    if (v->active)
                        voice_live--;                   /* (FASE 3) the live count */
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->env = v->env_out = 0;
                    continue;
                }
                if (v->stage != 4u) {                   /* (0.6.74: given up, env_tick's fade) */
                    v->env = 1 << 24;                   /* (the ADSR's release never ends it) */
                    env = 32767;
                }
            }
            if (e->amp) {                               /* the engine's own amplitude curve */
                int was_active = v->active;
                env = e->amp(t, v, env);
                if (was_active && !v->active)           /* (FASE 4) an engine amp (LOFI STEP, DRUM-X) ended its voice here:
                                                         * keep the live count; (FASE 6) the last block still renders, as it
                                                         * always did: skipping it changed 17 LOFI/DRUM goldens */
                    voice_live--;
            }
            m.envq15 = e->ownenv ? 0 : env;
            {   /* (FASE 2) ENV VEL (non-DRUM): 127 = no velocity, 0 = the full curve it always had */
                int32_t velq = v->vel * 258;
                if (!e->ownenv && e != &ENG_DRUM && t->p[P_DXIMG])
                    velq = 32767 - (((32767 - velq) * (127 - t->p[P_DXIMG])) / 127);
                m.amp1 = e->ownenv ? env : mulq15(env, velq);
            }
            if (p[P_LD_AMP])
                m.amp1 = mulq15(m.amp1, 32767 - mulq15((lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            if (fade)                                   /* linear to 0 over the fade */
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)(t->xf_len ? t->xf_len : XF_BLOCKS);
            else if (t->xin)                            /* (0.6.41) in, linear, after a switch or a dip */
                m.amp1 = m.amp1 * (int32_t)(t->xin_len - t->xin + 1u) / (int32_t)(t->xin_len + 1u);
            if (v->fin_d) {                             /* (0.6.81) a chord glide's new note, in as it glides */
                int32_t r = v->pitch16 - v->pitch_cur;
                r = r < 0 ? -r : r;
                if (r >= (int32_t)v->fin_d) r = v->fin_d - 1;
                m.amp1 = m.amp1 * ((int32_t)v->fin_d - r) / (int32_t)v->fin_d;
                if (!r) v->fin_d = 0;
            }
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16) {               /* glide */
            int32_t d = v->pitch16 - v->pitch_cur;
            int32_t st;
            if (v->gstep) {                             /* TIME: Q8, the fraction carried (0.6.82) */
                int32_t q = v->gacc + v->gstep;
                st = q >> 8;
                v->gacc = (uint8_t)(q & 255);
            } else {
                st = (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);   /* slide: ~45 ms */
                if (st < 1)
                    st = 1;
            }
            v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
        }
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled)
            continue;                                   /* held at a silent sustain (SUS 0): nothing to render */
        pitch = v->pitch_cur + t->pfx_pit + tune + bend16 + ((lfo * p[P_LD_PIT] * 3) >> 15) + ((m.envq15 * p[P_ED_PIT] * 3) >> 15);
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = tune_inc(m.pitch16);
        {   /* (3.0) the residual is the same sum in three places: once per voice per block, not three times */
            int32_t fin = v->fine + tune_fine + bend_fine;
            m.fine = fin;
            if (fin)                                     /* residual below 1/16 semitone */
                m.inc += (uint32_t)((int32_t)(m.inc >> 12) * fin);
        }
        m.cutoff = ((lfo * p[P_LD_FLT]) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7);
        if (v->vel > 110)                               /* accent opens the filter with the env */
            m.cutoff += (m.envq15 * 24) >> 7;
        m.shape = (64 << 8) + ((lfo * p[P_LD_SHP]) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7);
        m.tilt = p[P_HARM];                         /* (v1.12.4) TILT: the knob, before the matrix adds to it */
        if (MOD.on)                                     /* the modulation matrix (mod.c) */
            mod_voice(t, v, &m, v->fine + tune_fine + bend_fine);
        e->render(t, v, out, n, &m);
        if (m.tilt)                                 /* (v1.12.4) TILT: 0 is not "almost off", it is no call at all */
            tilt_voice(v, out, n, m.tilt);
        nr++;
    }
    if (nr && e == &ENG_DRUM)                           /* (0.6.16) DRUM-X: DRV and the knee on the kit's sum */
        drum_bus(t, out, n);
    if (nr && (t->p[P_FTYPE] || t->p[P_FCUT] < 127 || t->p[P_FRES] || tf_on[trk_index(t)] ||
               ((e == &ENG_WHEEL || e == &ENG_DRUM) && (t->p[P_LD_FLT] || t->p[P_ED_FLT])) ||   /* (0.6.81: their
                                                         * only filter, for the LFO / ENV -> FILTER) */
               tf_xb[trk_index(t)] || tf_cmb[trk_index(t)]))
        /* (JIANT 0.5) the FILTER (track_post); 0.6.8: and a block more to leave the chain (track_filter's fade) */
        track_post(t, e, out, n);
    if (fade)
        memcpy(t->p, p_new, sizeof p_new);
    else if (nr)                                        /* (2.38.0) the sound it had, for the next fade's block */
        xf_keep(t);
    if (!fade && t->xin)
        t->xin--;                                       /* (0.6.41) the fade-in's next block */
    if (fade)
        t->xf--;                                        /* (2.38.0: was with the snapshot's clear) */
    return nr;
}
