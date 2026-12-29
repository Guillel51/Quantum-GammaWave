/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST insert, then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix. */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 at 40 BPM fits */
#define CHO_LEN 2048u
/* Logarithmic reverb damping factor lookup table */
static const int16_t rev_damp_table[128] = {      /* 0 .. 17430: a byte and a half of XIP a value, not four (2 B saved each) */
    0, 100, 200, 301, 403, 505, 607, 709, 813, 916,
    1020, 1124, 1229, 1335, 1440, 1546, 1653, 1761, 1870, 1980,
    2091, 2203, 2316, 2430, 2545, 2661, 2778, 2896, 3014, 3133,
    3252, 3372, 3492, 3613, 3735, 3858, 3982, 4107, 4232, 4358,
    4485, 4612, 4740, 4869, 4998, 5128, 5259, 5390, 5522, 5655,
    5788, 5922, 6057, 6192, 6328, 6464, 6601, 6738, 6876, 7014,
    7153, 7292, 7432, 7572, 7713, 7854, 7996, 8138, 8281, 8424,
    8568, 8712, 8857, 9003, 9149, 9296, 9443, 9591, 9739, 9888,
    10037, 10187, 10337, 10488, 10639, 10790, 10942, 11094, 11247, 11399,
    11552, 11706, 11860, 12014, 12169, 12324, 12479, 12634, 12789, 12945,
    13100, 13257, 13413, 13570, 13727, 13885, 14043, 14202, 14360, 14519,
    14678, 14837, 14997, 15157, 15318, 15479, 15640, 15801, 15963, 16125,
    16287, 16450, 16613, 16776, 16939, 17102, 17266, 17430};

static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
volatile int32_t fx_vu[8];   /* (1.8) real bus peaks: sends 0..2, wet returns 3..5 (fx_buses); (2.1)
                              * 6..7 the mix's left and right peaks, the two mono meters of HOME */
/* (3.0) the delay's echo train (core.h): the wet return peaked inside each repeat's own window.
 * No allocation, no division per sample: a countdown walks the window, and the peaks decay once a
 * block so a train that has finished reads as finished. */
volatile int32_t fx_dly_rep[6];
volatile uint8_t fx_dly_gen;
volatile uint8_t fx_dly_armed;
volatile uint16_t fx_dly_frac;
static int32_t drp_pk[6];                 /* this train's peaks, 0..32767 */
static uint32_t drp_left;                 /* samples left in the window being peaked */
static uint32_t drp_t0;                   /* the write position the train started at */
static uint8_t drp_on;                    /* a train is running (the hit's own window is 0) */
static uint8_t drp_gen;                   /* the window being measured: 0 the hit, 1..6 the repeats */
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
#define REV_COMB_N (1116 + 1188 + 1277 + 1356)
#define REV_AP_N (556 + 441)
#define SH_LEN 2048u
#define CL_LEN 16384u                    /* half rate: ~0.74 s */
#define RPRE_LEN 2048u                   /* (JIANT) the reverb's pre-delay line, at half rate (4 KB): up to 92 ms */
/* (this round) ONE LINE FOR EVERY REVERB MODEL. The four reverb lines used to sit side by side, and they
 * were 48 734 B of the pool for a sound that runs one model at a time: ROOM, SPRING and RESO in rev_comb and
 * the allpasses, SHIMMER in shim_buf, CLOUD in cloud_buf. No model READS another's line, and fx_block already
 * fades a model out and calls rev_clear() before the new one starts, so the four lines are one union now --
 * (FASE 3/8) with one caveat this union cannot avoid: CLOUD's bloom runs through ROOM's network, so its combs and
 * allpasses ARE memory its line also uses: that is why the CLOUD path writes them through rv_knee
 * (rev_room_mod_soft, soft = 1) and no int16 cell of this union ever sits at the rail.
 * 32 768 B instead of 48 734, 15 966 B the pool gets back with the same samples on the wire. */
static union {
    uint32_t raw[CL_LEN / 2u];           /* 4-byte aligned: the widest line, CLOUD's */
    struct {                              /* every model that runs inside ROOM's buffers: ROOM, SPRING, RESO and
                                           * SHIMMER (ROOM with its octave loop on top). They are one struct, not
                                           * two union members: SHIMMER reads shim_buf and the combs at once. */
        int16_t comb[REV_COMB_N];
        union { int16_t ap[REV_AP_N]; int32_t sp[REV_AP_N / 2]; } u;
        int16_t shim[SH_LEN];
        /* (FASE margen) THE PRE-DELAY LINE LIVES HERE, not in a 4 KB array of its own. It runs only when the model is
         * ROOM or SPRING (fx_block: `G_RTYPE <= 1`; SHIMMER, RESO and CLOUD map the same knob to AIR or PITCH), and
         * those two models are exactly the ones that live inside this struct, which is 20 060 B of a union that
         * CLOUD's single line already makes 32 768. So the line costs nothing: the pool was paying 4 KB for a
         * buffer that the union's own half was leaving empty, with the same samples on the wire to the byte. */
        int16_t pre[RPRE_LEN];
    } room;
    int16_t cloud[CL_LEN];
} rv_buf __attribute__((section(".pool")));
#define rev_comb (rv_buf.room.comb)
#define rev_u (rv_buf.room.u)
#define rev_ap (rv_buf.room.u.ap)
#define shim_buf (rv_buf.room.shim)
#define rpre_buf (rv_buf.room.pre)
#define cloud_buf (rv_buf.cloud)
_Static_assert(CL_LEN >= REV_COMB_N && CL_LEN >= SH_LEN && CL_LEN >= REV_AP_N, "every reverb line fits the union");
_Static_assert(REV_COMB_N + SH_LEN + RPRE_LEN + REV_AP_N <= CL_LEN,
               "the models that own the room group and the pre-delay line (the only ones that use it) fit the union");
/* (this round) THE CLEAR OF THAT UNION IS NOT THE BLOCK'S WORK. rev_clear() used to zero every byte of it inside
 * the block that switched models: 32 768 B, the whole line, in a block that has 725 us. It is a change-time cost
 * and the block is the one place it must not sit. Now the change block arms a request (rev_arm: the small state
 * resets it always did, no line), the reverb stays muted while a request is open, and fx_rev_service() -- called
 * from the main loop, never from the ISR -- clears ONLY the lines the incoming model reads and closes the
 * request. The two words are the handshake: the block only ever writes rv_seq / rv_ty, the main loop only ever
 * writes rv_seen, so neither can tear the other's, and a change made while a clear is running leaves
 * rv_seen != rv_seq: the reverb stays muted and the next pass clears for the model that is now there (never for
 * the one that was replaced). The output is the one it was: the change block fades the old model to zero, and
 * the new one starts on silence. */
static volatile uint32_t rv_seq, rv_seen;   /* requests made, requests cleared (equal: no clear owed) */
static volatile uint8_t rv_ty;              /* the model the open request is for */
/* set around mix_block by the audio ISR (audio.c). A caller that is not the ISR -- the main loop, and every host
 * harness that renders the block itself -- is main context and clears at the top of the block, so the device's
 * block never does it and the harnesses keep the output the firmware has. */
volatile uint8_t fx_in_isr;
static int32_t rpre_out[CTL];                     /* .. the block out of it (the reverb's input) */
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp, dly_hp;              /* the delay's feedback: high cut (COLR), low cut (JIANT: HPF) */
    int32_t dly_env;                     /* (FASE ADICIONAL 3) the loop's level: what dly_loop_gain reads to stop
                                          * a repeat train that would otherwise grow through the resonance */
    uint32_t rpre_w, rm_ph;              /* (JIANT) the pre-delay's write count (samples); the reverb modulation's phase */
    int32_t rm_m[4], rf_lp;              /* .. the combs' offsets (Q8 samples); the reverb's input filter (FILT) */
    uint32_t gr_ph, gr_sp[2];            /* .. the GRAIN delay: grain 0's phase (Q16), each grain's spray (samples) */
    int32_t gr_s[2];                     /* .. (0.6.81) each grain's PITCH (its ratio - 1, Q16), taken as it starts */
    uint32_t dl_now, dl_old, dr_now, dr_old;   /* (0.6.81) the delay's read points (left / mid, the right echo) and the
                                         * ones faded from: TIME, WIDE, PITCH turned crossfade, never a jump */
    uint16_t dl_xf, dr_xf;               /* .. the fades left (DXF_LEN .. 0 samples) */
    uint8_t gr_on, gr_old;               /* .. the GRAIN read now, and in the read faded from */
    uint8_t primed;                      /* .. set on the first block (no fade nor glide from 0 then) */
    uint32_t dw_ph, df_ph;               /* .. (0.6.86) the tape's WOW and FLUTTER phases */
    int32_t dw_m;                        /* .. the read points' offset by them now (Q8 samples) */
    int32_t dt1, dt2, rt1, rt2;          /* .. (0.6.86) the resonant TONE (delay loop) and FILT (reverb input) filters */
    int32_t cd_cur, cw_cur, dm_cur;      /* .. the chorus's DEPTH, its side's width, the delay's MIX as they are (glide) */
    int32_t ph_s[6], ph_y;               /* .. (QG-1) the PHASER's six all-pass states and its feedback */
    int32_t flg_fb;                      /* (4.0) the FLANGER's feedback sample (its line's write) */
    uint8_t flg_on;                      /* .. set while it runs, so coming back starts clean */
    uint8_t ct_ty, ct_fade;              /* (FASE 4/9) the chorus TYPE running and its dip (0 none, 1 out, 2 in):
                                          * ENSEMBLE / PHASER / FLANGER are three different waveforms at the same
                                          * output -- switching in one sample was a 0.04 step (tests/pops_test), and
                                          * the bus fades out and in over two blocks (~1.5 ms) around the change */
    int32_t rpre_s;                      /* .. the even sample, averaged with the odd one into the line */
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 0.5: 2 SHIMMER 3 RESO 4 CLOUD) */
    uint32_t sh_w, sh_ph;                /* (JIANT 0.5) SHIMMER: its line's write count, the grains' phase (Q16, 0.6.12) */
    int32_t rs_lp[4];                    /* .. RESO: the combs' loop low-passes */
    uint32_t rs_per[4];                  /* .. (0.6.5) their periods now (Q8), gliding to the chord's */
    uint8_t rs_root;                     /* .. the note FOLW last heard + 1 (0: none yet) */
    uint16_t rs_w;                       /* .. their write index (each its own line, 1024) */
    uint32_t cl_w, cl_rng;               /* .. CLOUD: its line's write count (half rate), its random numbers */
    int32_t cl_next, cl_lp, cl_half, cl_gl, cl_gr;     /* .. the samples to the next grain, the output's low-pass, the odd sample */
    int32_t cl_aa, cl_aa2, cl_gq;        /* .. CLOUD: the decimation's anti-alias stages and the grains' own tilt */
    int32_t cl_dc;                       /* .. (1.2.1-GW, JIANT 0.9.14) its loop's DC (Q8 samples) */
    uint16_t cl_fill;                    /* .. (1.2.1-GW, JIANT 0.9.16) sound written into its line since it was cleared
                                          * (full-rate samples, to 32768) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    uint8_t sp_ns;                       /* (0.6.70) SPRING's allpass stages last block (SP_N, LOAD ECO SP_N_ECO) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
} fx;

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_N_ECO 4u                      /* (0.6.70) .. on LOAD ECO: the chain was most of its cost (heavier than ROOM) */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*). */
/* DIST TYPE (P_DTYPE): SOFT the biased tanh as before; TAPE the cubic tape curve; HEARTH the tube heat with its
 * sparks and weight; FLUX the thermal drift; (FASE 2) FOLD the triangle wavefolder -- the wave folds back on
 * itself instead of clipping, so DRIVE adds partials all the way up, where the other four saturate. Then the
 * two-pole low-pass, TONE (P_DTONE) moving it darker / brighter, and the make-up. DRIVE 0: out of the chain */
enum { DT_SOFT, DT_TAPE, DT_HEARTH, DT_FLUX, DT_FOLD, DT_CRUSH };   /* (FASE 5) CRUSH appended: the store's value stays */
/* (XIP 2026-12-09) DRIVE applied to one sample, in 64 bits and saturated to the shape's own input range -- what a wider
 * machine would have done. The sample and its difference both need it (HEARTH's sparks); they were the same eight lines. */
static int32_t dist_apply(int32_t x, int32_t g)
{
    int64_t v = ((int64_t)(x >> 2) * g) >> 10;
    return (int32_t)(v < -131072 ? -131072 : v > 131072 ? 131072 : v);
}
static __attribute__((noinline)) int32_t dist_shape(track_t *t, uint32_t type, int32_t x, int32_t g, int32_t d)
{
    /* (FASE 2) THE PRODUCT DOES NOT WRAP. `(x >> 2) * g` was an int32 multiply: with a hot part x can pass
     * 2^27 and g reaches the drive's top, the product overflowed (UBSan, tests/stress_live_test.c: -521826787 *
     * 8898) and the shape was computed from a wrapped number -- a click, not a distortion. The product is taken
     * in 64 bits and saturated to the shape's own input range, which is what a wider machine would have done. */
    int32_t v = dist_apply(x, g), a;
    switch (type) {
    case DT_HEARTH: {                                    /* GammaWave Hearth: tube Heat + HF Sparks + sub Weight */
        int32_t h = softclip(v + 4800) - softclip(4800);
        int32_t dx = x - t->dist_hold;
        int32_t sp, wt;
        t->dist_hold = x;
        sp = softclip(dist_apply(dx, g)) >> 2;         /* dx is x minus the last x, and x can be hot */
        a = x < 0 ? -x : x;
        t->dist_dc += (a - t->dist_dc) >> 7;
        wt = (x >= 0 ? t->dist_dc : -t->dist_dc) >> 3;
        return clamp(h + sp + wt, -28000, 28000);
    }
    case DT_FLUX: {                                      /* GammaWave Flux: thermal bias drift + tape head roll-off */
        int32_t jit, q;
        t->dist_hc++;
        if ((t->dist_hc & 7u) == 0u)
            t->dist_hold = (int32_t)((uint32_t)t->dist_hold * 1664525u + 1013904223u);
        jit = (t->dist_hold >> 19) * d >> 6;
        q = (v + jit) & ~(int32_t)((1u << (3u + (uint32_t)d / 20u)) - 1u);
        return softclip(q + (jit >> 1));
    }
    case DT_TAPE: {                                      /* TAPE: cubic polynomial soft tape warmth */
        int32_t x3 = (int32_t)(((int64_t)v * (((int64_t)v * v) >> 15)) >> 15);
        int32_t out = v - (x3 / 3);
        return softclip(out);
    }
    case DT_FOLD: {                                      /* (FASE 2) FOLD: a triangle wavefolder -- what passes
                                                          * the fold point comes back mirrored, so the harmonics
                                                          * climb with DRIVE instead of flattening. The period
                                                          * is a power of two (8192 down to 1024 with DRIVE), so
                                                          * the wrap and the fold are a mask and a subtraction:
                                                          * no divide in the audio path (the chip has none) */
        int32_t T = 8192 >> ((uint32_t)d >> 5), a = v < 0 ? -v : v;
        a &= 2 * T - 1;                                  /* wrapped into 0 .. 2T-1 */
        a = a > T ? 2 * T - a : a;                       /* every fold point mirrors it */
        a <<= 2 + ((uint32_t)d >> 5);                    /* the peak back to 32768: DRIVE is loudness-neutral */
        return v < 0 ? -a : a;
    }
    case DT_CRUSH: {                                     /* (FASE 5) CRUSH: the one degradation the other five cannot
                                                          * make -- resolution taken away, not harmonics added. A
                                                          * sample-and-hold decimates in time (DRIVE up: 1..8 samples
                                                          * held) and the low bits go (15..8 bits), so what is left
                                                          * is a stair that also aliases. No divide, as the chip has
                                                          * none: a countdown, a shift and a mask. */
        int32_t q = clamp(v, -28000, 28000), step = 1 << (15 - (d >> 4));
        if (!t->dist_hc) {
            t->dist_hc = 1u + (uint32_t)(d >> 4);        /* 1 .. 8 samples held */
            t->dist_hold = q & -step;                    /* the low bits gone */
        }
        t->dist_hc--;
        return t->dist_hold;
    }
    case DT_SOFT:                                        /* SOFT: musical asymmetric soft clip (even harmonics) */
    default: {
        int32_t b0 = softclip(2400);
        return softclip(v + 2400) - b0;
    }
    }
}
/* (JIANT 0.6.8, the crackles turning DIST up from 0) DST 1..8 blends the dry part into the drive (it was all drive
 * at 1: the low cut and the clip at once), the blend eased a block at a time and ramped across it; at 0 out of the
 * chain once the blend is down */
static int32_t dist_w[NTRK];                            /* the blend the last block ended at, Q12 */
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, w0, w1, dw, full;
    uint32_t type = (uint32_t)t->p[P_DTYPE], ti = trk_index(t);
    w0 = dist_w[ti];
    w1 = d >= 8 ? 4096 : d * 512;
    if (w1 != w0)                                       /* (half the way a block, then there) */
        w1 = w1 - w0 > 64 || w0 - w1 > 64 ? w0 + (w1 - w0) / 2 : w1;
    dist_w[ti] = w1;
    if (!w0 && !w1)
        return;                                         /* out of the chain */
    if (!w0)                                            /* in: the filters from silence, the low cut from here */
        t->dist_lp1 = t->dist_lp2 = 0, t->dist_hp = 0;
    dw = (w1 - w0) >> CTL_LOG2;
    full = w0 >= 4096 && w1 >= 4096;
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = clamp(32000 - d * 95 + t->p[P_DTONE] * 300, 2500, 32767);   /* tone: transparent at low drive .. ~3 kHz, Q15 */
    mk = 30000 - d * 100;                               /* make-up gain */
    if (type > DT_CRUSH)
        type = DT_SOFT;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - t->dist_hp, -230000, 230000);         /* (x >> 2) * g fits 32 bits; the clip is flat out there */
        y = dist_shape(t, type, x, g, d);
        /* (FASE 2/6 2026-12-26) DIST'S TWO POLES, SPLIT. k and mk are Q15 and the sample between them is not: a loud
         * part sits at 65 571 and 65 571 * 32 767 is past int32 by 782 B, which UBSan reached inside mix_part
         * (dsp.c:13). mulq15_wide is the same product whenever it fits, and the bounded factor is the second one. */
        t->dist_lp1 += mulq15_wide(y - t->dist_lp1, k);    /* two poles: tames the fizz */
        t->dist_lp2 += mulq15_wide(t->dist_lp1 - t->dist_lp2, k);
        y = mulq15_wide(t->dist_lp2, mk);
        /* (FASE 2/6 2026-12-27) THE CROSSFADE'S DIFFERENCE, BOUNDED. `y` is the shaper's output and `b[i]` the part's
         * sample: both 24-bit, and their difference after >> 2 times a Q12 weight does not fit int32 at the loud end
         * (UBSan reached -3327651 * 4080). 2 000 000 is what a Q12 weight can carry and 80 times the loudest real
         * sample, so nothing audible is touched; the `full` branch does not compute this term at all. */
        b[i] = full ? y : b[i] + (((clamp_sym(y - b[i], 2000000) >> 2) * (w0 + dw * (i + 1))) >> 10);
    }
}

/* (FASE ADICIONAL 3) the two numbers the delay's protection and its clear are built on, defined here because
 * fx_preset_flush below reads them: the level at which the loop's gain starts coming down, and how many blocks a
 * 128 KB line takes to clear without overrunning a block. */
#define DLY_GUARD 22000
#define DLY_FLUSH_BLKS 64u
static volatile uint32_t dly_flush_blk;
/* (2.1) A NEW PRESET: the effect state belongs to the sound that made it. This clears what the buses
 * carry in their own registers and the short lines (chorus 4 KB, the reverb's combs and allpasses 12 KB,
 * the pre-delay 4 KB): the old preset's chorus tail or spring ring cannot colour the new one. The delay
 * line is 128 KB (1.49 s) and clearing it inside a block would cost more than the block itself, so the
 * long tail is left to be overwritten by the new sound -- the honest limit, in the report.
 * Called in main context with the audio IRQ off (ui.c apply_preset_to). */
void fx_preset_flush(void)
{
    if (fx.dly_env > DLY_GUARD / 4)      /* (FASE ADICIONAL 3) a ringing loop does not outlive the preset */
        dly_flush_blk = DLY_FLUSH_BLKS;
    memset(&fx, 0, sizeof fx);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rv_buf.raw, 0, sizeof rv_buf.raw);            /* every reverb line (CLOUD, SHIMMER, ROOM, SPRING, RESO) */
    memset(rpre_buf, 0, sizeof rpre_buf);
    fx_vu[0] = fx_vu[1] = fx_vu[2] = fx_vu[3] = fx_vu[4] = fx_vu[5] = fx_vu[6] = fx_vu[7] = 0;
    {   int32_t k; for (k = 0; k < 6; k++) { fx_dly_rep[k] = 0; drp_pk[k] = 0; }
        fx_dly_gen = 0; fx_dly_frac = 0; fx_dly_armed = 0; drp_on = 0; drp_gen = 0; drp_left = 0; drp_t0 = 0; }
}

/* master: peak limiter in front of the soft clipper. Fast attack (~0.1 ms),
 * ~150 ms release, threshold where tanh is still nearly linear, so chords
 * get quieter instead of crushed. */
#define LIM_T 18000
static int32_t lim_env = LIM_T;
/* (JIANT) CLIP (G_CLIP 0..100): the mix driven x1 .. x4 into the soft clip ahead of the limiter, its level kept near
 * -4 dBFS (as DRUM's DRV); 0: out of the chain. Set each block (master_begin) */
static int32_t clip_g, clip_mk;
/* ----------------------------------------------- Q25 Direct Form II Transposed Biquad Filter --- */
/* Q14 was too coarse for a shelf at the bottom of the band: the DC cancellation left the
 * 20 Hz response at 18.7 dB for a +24 dB setting. Q24 fixed the arithmetic but not the
 * stability guard: capping a2 at 0.995 and keeping a 1/4096 Jury margin moved a 20 Hz pole
 * away from the unit circle, so +24 dB became -4.8 dB at the minimum frequency. Q27 keeps
 * the same per-sample cost (one 64-bit multiply and shift), gives 1.5e-8 coefficient steps
 * and leaves the guard at one LSB, where it only corrects a rounded pole. */
#define BQ_Q 25
#define BQ_ONE (1 << BQ_Q)
#define BQ_U (1 << 26)
#define BQ_GUARD 1
#define BQ_A2_MAX (BQ_ONE - BQ_GUARD)
#define BQ_A1_MAX (BQ_ONE + BQ_A2_MAX - BQ_GUARD)
#define BQ_B_MAX 0x7FFFFFFF
#define BQ_MARGIN BQ_GUARD
/* Delay states carry BQ_S extra fractional bits. A 20 Hz shelf has its poles ~1e-6 from
 * the unit circle; with plain integer states the per-sample truncation of the feedback
 * integrates instead of decaying (measured: DC in 1000 -> 1 971 664 out, expected 16 000;
 * a 20 Hz sine at +/-24 dB ramped into the clamp). The extra bits keep the recursion on
 * the correct side of the pole. */
#define BQ_S 11
#define BQ_SMUL (1 << BQ_S)
typedef struct {
    int32_t b0, b1, b2;                                 /* Q25 feedforward coeffs */
    int32_t a1, a2;                                     /* Q25 feedback coeffs */
    int64_t s1_l, s2_l;                                 /* stereo delay states, Q10 of a sample */
    int64_t s1_r, s2_r;
    uint16_t quiet;                                     /* silent blocks since the last input */
    uint8_t active;                                     /* 0 = pass-through bypass */
} qg_biquad_t;

/* Initialize filter in pure pass-through bypass: unity gain, zero delay */
static void qg_biquad_init(qg_biquad_t *eq)
{
    eq->b0 = BQ_ONE;                                    /* 1.0 in Q25 */
    eq->b1 = 0;
    eq->b2 = 0;
    eq->a1 = 0;
    eq->a2 = 0;
    eq->s1_l = eq->s2_l = 0;
    eq->s1_r = eq->s2_r = 0;
    eq->quiet = 0;
    eq->active = 0;
}

/* Set Peak / Bell EQ: freq (0..127), gain_db (-24..+24), q_idx (0..127 -> Q 0.5..8.0) */
/* Quantization can put a pole on (or outside) the unit circle when a1 rounds past 1 + a2.
 * Keep it inside Jury's triangle by one LSB, not by a fixed fraction of full scale: at
 * 20 Hz the true 1 + a1 + a2 is only a few Q27 steps, so the old 1/4096 margin changed the
 * filter instead of guarding it. Called by every setter, after normalizing by a0. */
static int qg_biquad_stabilize(qg_biquad_t *eq)
{
    int32_t lim;
    if (eq->a2 > BQ_A2_MAX) eq->a2 = BQ_A2_MAX;
    if (eq->a2 < -BQ_A2_MAX) eq->a2 = -BQ_A2_MAX;
    lim = BQ_ONE + eq->a2 - BQ_MARGIN;                  /* |a1| < 1 + a2, with one LSB */
    if (lim < 0) lim = 0;
    if (eq->a1 > lim) eq->a1 = lim;
    if (eq->a1 < -lim) eq->a1 = -lim;
    if (eq->b0 < -BQ_B_MAX || eq->b0 > BQ_B_MAX || eq->b1 < -BQ_B_MAX || eq->b1 > BQ_B_MAX ||
        eq->b2 < -BQ_B_MAX || eq->b2 > BQ_B_MAX || eq->a1 < -BQ_A1_MAX || eq->a1 > BQ_A1_MAX ||
        eq->a2 < -BQ_A1_MAX || eq->a2 > BQ_A1_MAX)
        return 0;
    return 1;
}
static void qg_biquad_clear_state(qg_biquad_t *eq)
{
    eq->s1_l = eq->s2_l = eq->s1_r = eq->s2_r = 0;
    eq->quiet = 0;
}
/* The EQ's 0..127 FREQ index is a real 20 Hz .. 20 kHz frequency (EQ_HZ), not a
 * parameter-number axis. The old 12M + idx * 16M angle only covered 123..287 Hz,
 * so the displayed 125 / 2k / 20k response belonged to a different filter. */
static uint32_t fx_eq_angle(int32_t freq_idx)
{
    uint32_t hz = EQ_HZ[clamp(freq_idx, 0, 127)];
    return hz * 97391u;                              /* 2^32 / 44100 */
}
static int32_t fx_eq_gain_q24(int32_t gain_db)
{
    return (int32_t)((int64_t)EQ_A_Q12[clamp(gain_db, -24, 24) + 24] << 14);
}
static int32_t fx_eq_sqrt_gain_q24(int32_t gain_db)
{
    return (int32_t)((int64_t)EQ_SQRT_A_Q12[clamp(gain_db, -24, 24) + 24] << 14);
}
/* At 20 Hz 1 - cos(w) is ~4e-6: a Q15 cosine rounds it to zero and a Q14 alpha
 * loses the pole's distance from the unit circle. sin(w/2) gives both without a
 * subtraction of nearly equal values. The sine is Q30 and the coefficients are
 * generated in Q26, then stored in Q25: the low corner needs the extra headroom
 * in the arithmetic, not in the 32-bit coefficient fields. */
static int64_t fx_eq_sin_q30(uint32_t w)
{
    if (w < 0x04000000u) {                             /* < 0.1 rad: x - x^3/6 + x^5/120 */
        int64_t x = ((int64_t)w * 1686629713) >> 30;  /* x in Q30 */
        int64_t x2 = (x * x) >> 30;
        int64_t x3 = (x2 * x) >> 30;
        int64_t x5 = (x3 * x2) >> 30;
        /* |x| < 0.1 rad here, so x3 < 4.3e5 and x5 < 2.6e3 in Q30: divide in 32 bits.
         * A 64-bit divide emits __udivdi3, which the pi32v2 runtime does not link. */
        return (int64_t)((int32_t)x - (int32_t)x3 / 6 + (int32_t)x5 / 120);
    }
    return (int64_t)sine_i(w) << 15;                   /* Q15 -> Q30 */
}
static int64_t fx_eq_cos_q30(uint32_t w)
{
    int64_t sh = fx_eq_sin_q30(w >> 1);                /* sin(w/2), Q30 */
    return (1LL << 30) - ((2 * sh * sh) >> 30);
}
static int32_t fx_eq_sin_q26(uint32_t w) { return (int32_t)(fx_eq_sin_q30(w) >> 4); }
static int32_t fx_eq_cos_q26(uint32_t w) { return (int32_t)(fx_eq_cos_q30(w) >> 4); }
/* 64 / 32 -> 32 without __divdi3/__udivdi3: pi32v2 links no libgcc 64-bit divide, and
 * the coefficient normalisation below is the only place that needs one. Restoring
 * division on the magnitudes (truncation toward zero, as C's '/'), 64 bit steps;
 * only parameter changes call it, never the audio path. */
static int32_t fx_div64_32(int64_t num, int32_t den)
{
    uint64_t u, d, q = 0, r = 0;
    int neg = 0, i;
    if (den == 0) return 0;
    if (num < 0) { neg = 1; u = (uint64_t)(-(num + 1)) + 1u; } else u = (uint64_t)num;
    if (den < 0) { neg = !neg; d = (uint64_t)(-(int64_t)den); } else d = (uint64_t)den;
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | ((u >> i) & 1u);
        if (r >= d) { r -= d; q |= (uint64_t)1 << i; }
    }
    if (q > 0x7fffffffu) q = 0x7fffffffu;
    return neg ? -(int32_t)q : (int32_t)q;
}
/* (v1.8.9) What all four setters do once they have a0 and the unnormalised coefficients: divide by
 * a0, correct the numerator's sum, guard, clear the delay line and arm the filter. It was copied
 * into each setter, and .ram_text is the tightest budget in this build: one copy, not four. */
static void qg_biquad_commit(qg_biquad_t *eq, int64_t b0, int64_t b1, int64_t b2,
                             int64_t a1, int64_t a2, int32_t a0)
{
    eq->b0 = fx_div64_32(b0 * BQ_ONE, a0);
    eq->b1 = fx_div64_32(b1 * BQ_ONE, a0);
    eq->b2 = fx_div64_32(b2 * BQ_ONE, a0);
    eq->a1 = fx_div64_32(a1 * BQ_ONE, a0);
    eq->a2 = fx_div64_32(a2 * BQ_ONE, a0);
    /* the numerator as one number, not three independently rounded pieces: at 20 Hz the
     * denominator is only a few LSB, so rounding b2 on its own was several dB of a deep cut */
    eq->b2 += fx_div64_32((b0 + b1 + b2) * BQ_ONE, a0) - (eq->b0 + eq->b1 + eq->b2);
    if (!qg_biquad_stabilize(eq)) {
        qg_biquad_init(eq);
        return;
    }
    qg_biquad_clear_state(eq);
    eq->active = 1;
}

/* (XIP 2026-12-09) 1/(2Q) in Q24 for a Q index of 0..127 (Q 0.5..8 in 32 steps a shift, held in a Q14 scale). The
 * peak and the notch had this arithmetic written out twice; it is one call now, the same numbers. */
static int32_t qg_inv_2q(uint32_t q_idx)
{
    uint32_t q_shift = q_idx >> 5, q_frac = q_idx & 31;
    int32_t base = 16384 >> q_shift;
    int32_t nxt = 16384 >> (q_shift + 1);
    return base - (int32_t)(((base - nxt) * q_frac) >> 5);
}
/* (XIP 2026-12-09) THE PEAK AND THE NOTCH ARE ONE FUNCTION. Both clamp the three indices, both need sin/cos of the
 * frequency and 1/(2Q), and both end in the same commit; the notch is the same filter with no gain on the feedback
 * (b0 = b2 = 1, a = 1 +- alpha) and no GAIN 0 shortcut. `notch` selects those two lines, so the shared 40 lines are
 * compiled once instead of twice, with the same numbers. */
static void qg_biquad_set_peak(qg_biquad_t *eq, int32_t freq_idx, int32_t gain_db, int32_t q_idx, int notch)
{
    freq_idx = clamp(freq_idx, 0, 127);
    q_idx = clamp(q_idx, 0, 127);
    if (!notch) {
        gain_db = clamp(gain_db, -24, 24);
        if (gain_db == 0) {
            qg_biquad_init(eq);
            return;
        }
    }
    uint32_t angle = fx_eq_angle(freq_idx);
    int32_t sn = fx_eq_sin_q26(angle);
    int32_t cs = fx_eq_cos_q26(angle);

    int32_t inv_2q = qg_inv_2q((uint32_t)q_idx);
    int32_t alpha = (int32_t)(((int64_t)sn * inv_2q) >> 14);  /* Q24 */
    int32_t b0_un, b2_un, a0_un, a2_un;
    int32_t b1_un = -2 * cs, a1_un = -2 * cs;

    if (notch) {
        b0_un = BQ_U;
        b2_un = BQ_U;
        a0_un = BQ_U + alpha;
        a2_un = BQ_U - alpha;
    } else {
        int32_t a_q24 = fx_eq_gain_q24(gain_db);
        int32_t a_inv_q24 = fx_div64_32((int64_t)BQ_U * BQ_U, a_q24);
        b0_un = BQ_U + (int32_t)(((int64_t)alpha * a_q24) >> 26);
        b2_un = BQ_U - (int32_t)(((int64_t)alpha * a_q24) >> 26);
        a0_un = BQ_U + (int32_t)(((int64_t)alpha * a_inv_q24) >> 26);
        a2_un = BQ_U - (int32_t)(((int64_t)alpha * a_inv_q24) >> 26);
    }
    if (a0_un > 100) qg_biquad_commit(eq, b0_un, b1_un, b2_un, a1_un, a2_un, a0_un);
}

/* (ETAPA 1 2026-12-07) THE TWO SHELF SETTERS WERE ONE BODY WRITTEN TWICE. Low and high shelf are the same
 * coefficients with the sign of the cross term flipped: qg_biquad_set_lowshelf and qg_biquad_set_highshelf were
 * byte-for-byte the same function except for `ct`, and the sign of `ct` inside b0/b2/a0/a2 and of the am1 term in
 * b1/a1. sigma is that sign (+1 low, -1 high) and the arithmetic is the same integer sequence: the products are
 * int64 and a negation of an int64 is exact, so every coefficient is bit-identical to the function it replaces --
 * tests/eq_*_test.py and eq_sweep_test measure the responses, and they are the proof, not this comment.
 * Calling convention: gain_db in Q14 (as before), sigma +1 for the low shelf and -1 for the high. */
static void qg_biquad_set_shelf(qg_biquad_t *eq, int32_t freq_idx, int32_t gain_db, int32_t sigma)
{
    freq_idx = clamp(freq_idx, 0, 127);
    gain_db = clamp(gain_db, -24, 24);
    if (gain_db == 0) {
        qg_biquad_init(eq);
        return;
    }
    uint32_t angle = fx_eq_angle(freq_idx);
    int32_t sn = fx_eq_sin_q26(angle), cs = fx_eq_cos_q26(angle);
    int32_t a = fx_eq_gain_q24(gain_db);
    int32_t sq = fx_eq_sqrt_gain_q24(gain_db);
    int32_t alpha = (int32_t)(((int64_t)sn * 2896) >> 12);    /* sin / sqrt(2), Q24 */
    int64_t ap1, am1, ct, sam, two_sq_alpha, b0, b1, b2, a0, a1, a2, x;
    if (a < (BQ_U >> 3)) a = BQ_U >> 3;
    if (sq < (BQ_U >> 3)) sq = BQ_U >> 3;
    ap1 = (int64_t)a + BQ_U;
    am1 = (int64_t)a - BQ_U;
    ct = (am1 * cs) >> 26;                            /* the same shift in both, as it always was */
    x = (ap1 * cs) >> 26;
    if (sigma < 0) {
        ct = -ct;                                     /* the sign goes on AFTER the shift: (-x) >> 26 and
                                                       * -(x >> 26) are not the same number, and the shelves were
                                                       * written on the shifted value */
        sam = -am1;
    } else {
        sam = am1;
    }
    two_sq_alpha = ((int64_t)2 * sq * alpha) >> 26;
    b0 = (a * ((ap1 - ct) + two_sq_alpha)) >> 26;
    b1 = ((int64_t)2 * a * (sam - x)) >> 26;
    b2 = (a * ((ap1 - ct) - two_sq_alpha)) >> 26;
    a0 = ap1 + ct + two_sq_alpha;
    a1 = -2 * (sam + x);
    a2 = ap1 + ct - two_sq_alpha;
    if (a0 > 100) qg_biquad_commit(eq, b0, b1, b2, a1, a2, (int32_t)a0);
}

/* Q25 coefficient * Q13 sample. A LOW SHELF can need b0 > 1.0 (up to ~16x at +24 dB), and a 32-bit
 * product wrapped there: the filter then produced loud noise with no note playing. The product is
 * taken in 64 bits; the states stay inside a range no stable biquad reaches (a wrapped state rings). */
#define BQ_LIM (1 << 26)
/* (v1.8.9) -T < v < T in one unsigned compare ((v + T) < 2T), for code size: .hot_text is the
 * tightest budget in this build and the states are clamped far below the overflow it would need. */
#define BQ_TINY (512 * BQ_SMUL)
static inline int qg_tiny(int64_t v) { return (uint64_t)(v + BQ_TINY) < (uint64_t)(2 * BQ_TINY); }
/* (v1.8.9) Round to nearest instead of flooring when a product comes back to the states' scale.
 * Flooring moves a negative product toward -inf every sample; with a pole 2e-6 from the unit circle
 * that constant error is multiplied by 1/(1 + a1 + a2) ~ 493 000, which is the whole -1.46 dB of the
 * measured DC gain. (v + half) >> shift is the nearest value for either sign. */
static inline int64_t bq_rnd(int64_t v, int sh) { return (v + ((int64_t)1 << (sh - 1))) >> sh; }
/* (v1.8.8) Half the state clamp, in the states' own scaled Q: no stable filter reaches past it.
 * s2_r was compared against BQ_LIM / 2 without the shift -- 1024x below the other three -- so an
 * ordinary right-channel state looked impossible and master_eq_update(), which runs every block,
 * cleared the right delay line: the left channel kept its EQ and the right lost it. One predicate
 * for the four states so the scale cannot drift again. */
#define BQ_STATE_HI (((int64_t)BQ_LIM << BQ_S) / 2)
static inline int eq_state_bad(int64_t v) { return v > BQ_STATE_HI || v < -BQ_STATE_HI; }

/* Process block of stereo samples through biquad (Direct Form II Transposed in Q25) */
static void qg_biquad_process(qg_biquad_t *eq, int32_t *l, int32_t *r, uint32_t n)
{
    if (!eq->active)
        return;                                         /* zero CPU cost when bypassed */
    uint32_t i;
    int32_t inmax = 0;
    const int64_t slim = (int64_t)BQ_LIM << BQ_S;
    int32_t *buf[2];
    int64_t *st1[2], *st2[2];
    int ch;
    buf[0] = l; buf[1] = r;
    st1[0] = &eq->s1_l; st1[1] = &eq->s1_r;
    st2[0] = &eq->s2_l; st2[1] = &eq->s2_r;
    for (i = 0; i < n; i++) {
        for (ch = 0; ch < 2; ch++) {
            int32_t *p = buf[ch];
            int64_t *s1 = st1[ch], *s2 = st2[ch];
            int32_t x = p[i] >> 2;
            int32_t ax = x < 0 ? -x : x;
            int64_t y16;
            if (ax > inmax) inmax = ax;
            y16 = bq_rnd((int64_t)eq->b0 * x, BQ_Q - BQ_S) + *s1;
            if ((uint64_t)(y16 + slim) > (uint64_t)(slim << 1)) y16 = y16 > 0 ? slim : -slim;
            int32_t y = (int32_t)((y16 + (BQ_SMUL >> 1)) >> BQ_S);
            *s1 = bq_rnd((int64_t)eq->b1 * x, BQ_Q - BQ_S)
                - bq_rnd((int64_t)eq->a1 * y16, BQ_Q) + *s2;
            *s2 = bq_rnd((int64_t)eq->b2 * x, BQ_Q - BQ_S)
                - bq_rnd((int64_t)eq->a2 * y16, BQ_Q);
            p[i] = y * 4;
        }
    }
    /* A silent block can leave a limit cycle (the -48 dB residue the LOW SHELF was reported for), and a
     * state left over from an earlier filter can otherwise take seconds to die. After 32 silent blocks
     * (~23 ms at 44.1 kHz) the filter starts from zero, whatever the old state was. */
    if (!inmax) {
        if (++eq->quiet >= 32u)
            qg_biquad_clear_state(eq);
        else if (qg_tiny(eq->s1_l) && qg_tiny(eq->s1_r) && qg_tiny(eq->s2_l) && qg_tiny(eq->s2_r))
            qg_biquad_clear_state(eq);
    } else {
        eq->quiet = 0;
    }
}

static qg_biquad_t master_eq = { BQ_ONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
/* (v1.7.0) The LOWCUT / BASS+ profile's shelf, in its own filter. It used to be written into master_eq by
 * qg_fx_update_eq(), so choosing a profile replaced whatever the master EQ was set to and left eq_last_*
 * claiming the EQ was still applied: the sound lost the shelf the graph was drawing, and it stayed lost
 * until an EQ knob moved. Two owners, one filter. The profile's shelf gets its own state and its own slot
 * in the chain, so both can be on at once and neither can overwrite the other. */
static qg_biquad_t prof_eq = { BQ_ONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

/* the mix (dry + wet, before the MASTER knob: the same saturation at any volume) through CLIP, in place; wet
 * cleared (it is in the mix now). Its own loop, only while CLIP is on: the ISR's master loop stays as it was */
static int32_t mix_l[CTL], mix_r[CTL], wet[CTL];
/* (JIANT 0.6.75) the buses run a block behind, on the second core when there is one (mix_block): what they give, kept
 * apart until the next block's mix takes it: their sides (the chorus's, the delay's, the reverbs' WIDE: left and right
 * as they were added to mix_l / mix_r), their return; the sends they work on (the block before's); their scratch */
static int32_t fx_sl[CTL], fx_sr[CTL], fx_wet[CTL], fxq_c[CTL], fxq_d[CTL], fxq_r[CTL], fx_tmp[CTL];
/* (FASE 1) x / n, exactly (truncation toward zero, as C's /), without a divide when n is the block length: every
 * audio path runs CTL-sample blocks and CTL is a power of two, so the division is a shift plus the truncation the
 * sign needs (the same shape as amp_at, dsp.c). The target has no hardware divide. */
static inline int32_t div_by_n(int32_t x, uint32_t n)
{
    if (n == CTL)
        return (x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2;
    return x / (int32_t)n;
}
static __attribute__((noinline)) void clip_block(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {                           /* (>> 4: the sums may be far above Q15; << 2 back; 0.6.14:
                                                         * rounded, not floored: -1 .. -15 of a tail's residue came
                                                         * out -1, x4 drive, a -96 offset with a hiss on the side
                                                         * that held it, while +1 .. +15 were 0) */
        int32_t l = (mix_l[i] + wet[i] + 8) >> 4, r = (mix_r[i] + wet[i] + 8) >> 4;
        /* (v1.5.16) * 4, not << 2: the master's tail can be negative, and a left shift of a negative is
         * undefined. Same value, defined. */
        mix_l[i] = ((softclip(l * clip_g >> 10) * clip_mk + 16384) >> 15) * 4;
        mix_r[i] = ((softclip(r * clip_g >> 10) * clip_mk + 16384) >> 15) * 4;
        wet[i] = 0;
    }
}
static int16_t eq_last_mode = -1, eq_last_freq = -1, eq_last_gain = -1, eq_last_q = -1;
static void master_eq_update(void)
{
    int16_t mode = song.g[G_EQMODE];
    int16_t freq = song.g[G_EQFREQ];
    int16_t gain = song.g[G_EQGAIN];
    int16_t q = song.g[G_EQQ];
    int16_t old_mode = eq_last_mode;

    if (mode == eq_last_mode && freq == eq_last_freq && gain == eq_last_gain && q == eq_last_q) {
        /* The same preset can still carry a state from a previous filter if a scene or project loaded
         * identical values. Only an impossible state is cleared here, so normal audio is untouched. */
        if (master_eq.active && (eq_state_bad(master_eq.s1_l) || eq_state_bad(master_eq.s1_r) ||
                                 eq_state_bad(master_eq.s2_l) || eq_state_bad(master_eq.s2_r)))
            qg_biquad_clear_state(&master_eq);
        return;
    }

    eq_last_mode = mode;
    eq_last_freq = freq;
    eq_last_gain = gain;
    eq_last_q = q;

    /* A new mode must not inherit the previous filter's delay line. The setters also clear it when a
     * coefficient actually changes. */
    if (mode != old_mode)
        qg_biquad_clear_state(&master_eq);
    if (mode == 0) {
        qg_biquad_init(&master_eq);
    } else if (mode == 1) {
        qg_biquad_set_peak(&master_eq, freq, gain, q, 0);
    } else if (mode == 2) {
        qg_biquad_set_peak(&master_eq, freq, 0, q, 1);
    } else if (mode == 3) {
        qg_biquad_set_shelf(&master_eq, freq, gain, 1);
    } else if (mode == 4) {
        qg_biquad_set_shelf(&master_eq, freq, gain, -1);
    }
}
static __attribute__((noinline)) void master_begin(void)
{
    int32_t a = clip_eff;
    master_eq_update();
    clip_g = a > 0 ? 4096 + a * 12288 / 100 : 0;
    if (clip_g)                                         /* (JIANT 0.5) made up at a mix's usual level (-15 dBFS), not near
                                                         * full scale: CLIP adds saturation, not loudness (the leveler) */
        clip_mk = (int32_t)((6000u << 15) / (uint32_t)softclip((6000 * clip_g) >> 12));
}
/* (1.8) Master EQ magnitude in dB, Q8, at a 0..127 frequency index. It uses the same
 * coefficient builders as the audio path, so the UI graph cannot drift from the filter. */
static uint32_t fx_isqrt64(uint64_t v)             /* no 64-bit divide: the target has no libgcc helper */
{
    uint64_t r = 0, bit = 1ull << 62;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        uint64_t t = r + bit;
        if (v >= t) {
            v -= t;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (uint32_t)r;
}

/* |n| / |d| in Q15, without a 64-bit divide. The roots are bounded to a ratio
 * of 64 (36 dB, past the +/-24 dB clamp) and the denominator to 16 bits, so
 * remainder << 15 and the quotient stay in 32 bits. */
static uint32_t fx_ratio_q15(uint32_t n, uint32_t d)
{
    uint32_t q, rem;
    if (!d)
        return 0;
    if (n / 64u > d)
        return 0x7fffffffu;
    while (d > 0xffffu) {
        d >>= 1;
        n >>= 1;
    }
    if (!d)
        return 0;
    q = n / d;
    rem = n % d;
    return (q << 15) + ((rem << 15) / d);
}

static int32_t fx_master_eq_db_at(uint32_t w)
{
    qg_biquad_t eq;
    int32_t mode = clamp(song.g[G_EQMODE], 0, 4);
    int32_t gain = clamp(song.g[G_EQGAIN], -24, 24);
    int32_t q = clamp(song.g[G_EQQ], 0, 127);
    int32_t cut = clamp(song.g[G_EQFREQ], 0, 127);
    int64_t sn, cs;
    int32_t e = 0, frac;
    int64_t cs2, sn2, nr, ni, dr, di;
    uint64_t n2, d2;
    uint32_t ns, ds, mag;
    qg_biquad_init(&eq);
    if (mode == 1)
        qg_biquad_set_peak(&eq, cut, gain, q, 0);
    else if (mode == 2)
        qg_biquad_set_peak(&eq, cut, 0, q, 1);
    else if (mode == 3)
        qg_biquad_set_shelf(&eq, cut, gain, 1);
    else if (mode == 4)
        qg_biquad_set_shelf(&eq, cut, gain, -1);
    if (!eq.active)
        return 0;
    sn = fx_eq_sin_q30(w);
    cs = fx_eq_cos_q30(w);
    cs2 = ((cs * cs) - (sn * sn)) >> 30;
    sn2 = ((2 * sn * cs) >> 30);
    nr = eq.b0 + ((eq.b1 * cs) >> 30) + ((eq.b2 * cs2) >> 30);
    ni = -((eq.b1 * sn) >> 30) - ((eq.b2 * sn2) >> 30);
    dr = BQ_ONE + ((eq.a1 * cs) >> 30) + ((eq.a2 * cs2) >> 30);
    di = -((eq.a1 * sn) >> 30) - ((eq.a2 * sn2) >> 30);
    /* Full Q14 coefficients in 64-bit squares: >>7 lost the small denominator
     * near 20 Hz and at a low-frequency peak's center (d2 became 0, so the
     * graph fell to -24 dB). The roots are taken exactly, then the ratio is
     * formed in 32 bits. */
    n2 = (uint64_t)(nr * nr + ni * ni);
    d2 = (uint64_t)(dr * dr + di * di);
    if (!d2)
        return 0;
    ns = fx_isqrt64(n2);
    ds = fx_isqrt64(d2);
    mag = fx_ratio_q15(ns, ds);
    if (!mag)
        return -24 * 256;
    while (mag >= 65536u) {
        mag >>= 1;
        e++;
    }
    while (mag < 32768u) {
        mag <<= 1;
        e--;
    }
    frac = (int32_t)(((mag - 32768u) * 256u) / 32768u);
    return clamp(6 * (e * 256 + frac), -24 * 256, 24 * 256);
}

int32_t fx_master_eq_db(int32_t freq_idx)
{
    return fx_master_eq_db_at(fx_eq_angle(freq_idx));
}

/* The same filter at a real frequency (Hz), for the graph's logarithmic X axis. 2^32 / 44100
 * is 97391; the clamp keeps the product below 2^31 (and the top of the audio band). */
int32_t fx_master_eq_hz_db(int32_t hz)
{
    hz = clamp(hz, 20, 20000);
    return fx_master_eq_db_at((uint32_t)hz * 97391u);
}

/* (JIANT 0.5) the LEVELER, always on: the mix (dry + wet, before the MASTER knob) followed block by block (its peak,
 * ~45 ms up, ~1.5 s down: no pumping) and brought toward LEV_T at 2:1 (the gain the square root of LEV_T / level, -9 .. +6 dB),
 * ramped across the block; the gain itself smoothed (~190 ms); below LEV_GATE (-40 dB) it eases back to unity, so a tail or silence is not
 * pumped up. The peak
 * limiter and the soft clip (master_out) after it catch what is left: quiet patches and CLIP's drive sit at one
 * loudness */
#define LEV_T 12000                                     /* (the mix's scale: Q15 at MASTER full) ~ -9 dBFS peaks: the
                                                         * limiter's headroom (0.5.1: was 16000, it limited 95 % of the time) */
#define LEV_GATE 400                                    /* -38 dB */
static int32_t lev_env, lev_g = 32768, lev_cur = 32768, lev_dg;   /* the gain now and its step a sample (master_out) */
/* (1.4.5) the power-on fade (audio.c): 0 at the first block, 32768 when it is over. Folded into lev_cur / lev_dg
 * below, which master_out multiplies anyway, so the ISR pays one compare a block instead of two multiplies a
 * sample and a pass over the samples. */
static int32_t boot_g = 32768, boot_g1 = 32768;   /* (FASE 4/9) the fade at the block's first and last sample */
void fx_boot_gain(int32_t g, int32_t g1) { boot_g = g; boot_g1 = g1; }
/* (1.4.5) WIDTH and the LOW CUT looked like per-sample loads worth latching once a block. Measured on the target
 * compiler's listing (tests/target_budget.py, mix_block): 2103 -> 2102 loop instructions. The compiler had already
 * hoisted them, so the latch was reverted: a knob read per sample that costs nothing stays where it reads plainly. */
static __attribute__((noinline)) void lev_block(uint32_t n)
{
    uint32_t i;
    int32_t pk = 0, g1;
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i] + wet[i], r = mix_r[i] + wet[i];
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        if (l > pk) pk = l;
        if (r > pk) pk = r;
    }
    lev_env += pk > lev_env ? (pk - lev_env) >> 6 : -((lev_env - pk) >> 11);   /* (0.5.1: ~45 ms up, ~1.5 s down: it
                                                         * rides the song's loudness, not each hit; was ~1 / ~46 ms) */
    g1 = 32768;                                         /* (below the gate: back to unity, slowly) */
    if (lev_env > LEV_GATE && pk > LEV_GATE) {         /* (0.5.1: the block itself above the gate too: a tail
                                                         * dying under it is not lifted while the slow follower falls) */
        uint32_t q = ((uint32_t)LEV_T << 12) / (uint32_t)lev_env, rt = 0, b = 1u << 30;   /* LEV_T / level, Q12 */
        q <<= 8;                                        /* (Q20: its square root Q10) */
        while (b > q) b >>= 2;
        while (b) {
            if (q >= rt + b) { q -= rt + b; rt = (rt >> 1) + b; }
            else rt >>= 1;
            b >>= 2;
        }
        g1 = clamp((int32_t)rt << 5, 11500, 65536);     /* Q15: x0.35 .. x2 */
    }
    g1 = lev_g + ((g1 - lev_g) >> (lev_env > LEV_GATE && pk > LEV_GATE ? 8 : 5));   /* (smoothed: ~190 ms; gated, under -38 dB: ~25 ms
                                                         * back to unity, no gain left on a tail's offset) */
    lev_cur = lev_g;                                    /* (master_out ramps it across the block, after the DC block) */
    lev_dg = div_by_n(g1 - lev_g, n);                   /* (FASE 1) a shift at the block length, not a divide */
    lev_g = g1;
    if (boot_g < 32768 || boot_g1 < 32768) {            /* (1.4.5) the power-on fade, folded into the gain this block
                                                         * ramps. (FASE 4/9) at BOTH ends of the ramp: scaling the
                                                         * whole block by its start gain stepped the gain 864 of
                                                         * 32768 (2.6 %) every 32 samples -- a 1.4 kHz buzz on
                                                         * anything sounding during the fade (measured: gain step
                                                         * 0.0275, tests/boot_silence_test) */
        int32_t e = lev_cur + (int32_t)n * lev_dg;
        if (boot_g1 < 32768)
            e = (int32_t)(((int64_t)e * boot_g1) >> 15);
        lev_cur = (int32_t)(((int64_t)lev_cur * boot_g) >> 15);
        lev_dg = div_by_n(e - lev_cur, n);
    }
}
/* DUCK (G_DUCK 0..100, G_DREL its release 40 .. 600 ms): a kick (eng_drum.c duck_hit) takes the parts that are not
 * DRUM down by up to 30 dB in ~2 ms, holds them there ~25 ms, and they come back with the release, shaped as a
 * sidechain pump (the gain follows 1 - (1 - env)^2: low for longer, then a quick rise). duck_g0 / duck_g1: the gain
 * (Q15) at the block's start and end, ramped by mix_part */
static int32_t duck_env, duck_g0 = 32767, duck_g1 = 32767;
static uint8_t duck_att, duck_hold;
static __attribute__((noinline)) void duck_block(void)
{
    int32_t dep = song.g[G_DUCK] * 31731 / 100, e;       /* (1 - 0.032: -30 dB at 100) */
    if (duck_hit) {
        duck_hit = 0;
        duck_att = 1;
        duck_hold = (uint8_t)(1103u / CTL);              /* (25 ms in blocks) */
    }
    duck_g0 = duck_g1;
    if (duck_att) {
        duck_env += (32767 - duck_env) >> 1;
        if (duck_env > 31000)
            duck_att = 0;
    } else if (duck_hold) {
        duck_hold--;
    } else if (duck_env) {
        duck_env = (int32_t)(((uint32_t)duck_env * dv_kb(40000u + (uint32_t)song.g[G_DREL] * 5600u)) >> 16);
    }
    e = (duck_env * (65536 - duck_env)) >> 15;           /* 1 - (1 - env)^2 */
    duck_g1 = 32767 - mulq15(dep, e > 32767 ? 32767 : e);
}
/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
static const uint8_t REV_LITE[3][5] = {{0, 1, 2, 3, 4}, {0, 1, 0, 1, 0}, {1, 1, 1, 1, 1}};   /* (0.6.29) LOAD FULL, LITE, ECO
                                                         * (voice.c sys_load): each reverb's lighter kin */
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */

/* The LOWCUT / BASS+ profile's own shelf (prof_eq, not master_eq: see its declaration) */
void qg_fx_update_eq(uint8_t mode)
{
    if (mode == 1) {
        qg_biquad_set_shelf(&prof_eq, 90, 3, -1);      /* LOWCUT profile: gentle high shelf compensation */
    } else if (mode == 2) {
        qg_biquad_set_shelf(&prof_eq, 35, 4, 1);       /* BASS+ profile: warm low shelf boost */
    } else {
        qg_biquad_init(&prof_eq);
    }
}
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r, eq_dc_l, eq_dc_r, eq_dce_l, eq_dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - (d << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += ((m - sb_lp1) * 692) >> 15;
    sb_lp2 += ((sb_lp1 - sb_lp2) * 692) >> 15;
    sb_lp3 += ((sb_lp2 - sb_lp3) * 692) >> 15;
    sb_lp4 += ((sb_lp3 - sb_lp4) * 692) >> 15;
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += (t - sb_h1) >> 5;
    u = t - sb_h1;
    sb_h2 += (u - sb_h2) >> 5;
    u -= sb_h2;
    sb_hl += (u - sb_hl) >> 3;
    return sb_hl * 3;
}

/* (2.1) GLO > MASTER reads the two master stages as they are, not as a copy: the level gain this block
 * applies (lev_cur, 32768 = unity) and the limiter's envelope (lim_env, LIM_T = open). 32-bit aligned
 * loads of values the ISR writes: no tearing on pi32v2, no lock, no cost in the block. */
int32_t fx_master_g(void) { return lev_cur; }
int32_t fx_lim_env(void) { return lim_env; }
#define FX_LIM_T LIM_T

/* (5.0) M-WIDE's power compensation, width 64..127: 32768*sqrt(2/(1+g^2)) in Q15 with g = w/64
 * (unity at 64 and below, 0.637 at 127: the widened pair keeps the power of the un-widened one).
 * A table because the square root has no place in the sample path -- it is read once a block. */
static const uint16_t MW_COMP[64] = {
    32767, 32513, 32260, 32009, 31760, 31514, 31269, 31027,
    30787, 30550, 30314, 30081, 29850, 29621, 29395, 29171,
    28949, 28729, 28512, 28297, 28085, 27874, 27666, 27460,
    27256, 27055, 26856, 26659, 26464, 26271, 26080, 25892,
    25705, 25521, 25339, 25158, 24980, 24804, 24630, 24458,
    24287, 24119, 23952, 23788, 23625, 23464, 23305, 23147,
    22992, 22838, 22686, 22535, 22386, 22239, 22094, 21950,
    21808, 21667, 21528, 21390, 21254, 21119, 20986, 20855,
};

/* the M-WIDE terms of one block (master_out): computed once, not per sample. A caller that does not go
 * through mix_block (tests/fx_probe) calls mw_prep() itself, as the block does */
static int32_t mw_on, mw_k = 32768, mw_w = 32768;
static void mw_prep(void)
{
    int16_t mwidth = song.g[G_MWIDTH];
    mw_on = mwidth != 64;
    if (mw_on) {
        uint32_t wi = (uint32_t)clamp(mwidth, 0, 127);
        mw_w = (int32_t)wi * 512;
        mw_k = wi > 64u ? MW_COMP[wi - 64u] : 32768;
    }
}

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (fx_lowcut) {                  /* two one-pole high-passes, error feedback as dc_block (the */
        uint32_t sh = fx_lowcut == 2u ? 5u : 6u;       /* rounded step stopped at |x - lc| < 32: an offset) */
        int32_t b = fx_lowcut == 2u ? spk_bass((*l + *r) >> 1) : 0;
        *l = lowcut1(*l, &lc_l1, &lce[0], sh);
        *l = lowcut1(*l, &lc_l2, &lce[1], sh) + b;
        *r = lowcut1(*r, &lc_r1, &lce[2], sh);
        *r = lowcut1(*r, &lc_r2, &lce[3], sh) + b;
    }

    /* (QG-1 v1.4) Master Mid/Side stereo width balance (G_MWIDTH: 0..127, def 64 = 100% bypass).
     * 64 is strictly neutral with zero CPU overhead. 0 = pure mono sum (M, M). 127 = wide stereo.
     * Retains G_WIDTH intact for Delay and Chorus buses. */
    /* (FASE 3/6 2026-12-11) THE WIDTH'S TERMS ARE THE BLOCK'S, NOT THE SAMPLE'S. This read `song.g[G_MWIDTH]`,
     * clamped it, multiplied by 512 and looked the compensation up in MW_COMP on EVERY sample of both channels:
     * four loads, a clamp and a multiply per sample, for three values that cannot change inside a block (the UI
     * writes song.g between blocks, like mg above). mw_prep() computes them once per block; the arithmetic and
     * the order are the ones this loop always used, so the output is bit-identical (tests/golden.txt). */
    if (mw_on) {
        int32_t mid = (*l + *r) >> 1;
        int32_t side = (*l - *r) >> 1;
        int32_t w = mw_w;                                   /* 0..65024, Q15: 32768 at 64 */
        int32_t k = mw_k;                                   /* (5.0) wider, same power: no +3.8 dB into
                                                             * the limiter when the knob is turned up */
        mid = (mid * k) >> 15;
        side = (side * w) >> 15;
        side = (side * k) >> 15;
        *l = mid + side;
        *r = mid - side;
    }
    /* (FASE 2) the bound is symmetric: clamp_sym is the same clamp in one unsigned compare (dsp.c), and this is
     * the one line of the master that runs on every sample of both channels. Bit-identical by construction: for
     * |x| <= k it returns x and outside it the sign's bound, exactly what clamp(x, -k, k) did. */
    *l = (clamp_sym(*l, 262143) * (lev_cur >> 4)) >> 11;   /* (JIANT 0.5) the leveler's gain (lev_block) */
    *r = (clamp_sym(*r, 262143) * (lev_cur >> 4)) >> 11;
    lev_cur += lev_dg;
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env)
        lim_env += (a - lim_env) >> 2;
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> 11) + 1;   /* (0.5.1: ~45 ms back, was ~90) */
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* < 32768 */
        *l = ((*l >> 4) * g) >> 11;                      /* >> 4 first: |l| may be far above Q15 */
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = softclip(*l);
    *r = softclip(*r);
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
/* (FASE 1) beat_samples is a pure function of three words, and a block asks for it up to eight times (the
 * transport's grid, each part's AUTO PAN, DRUM-X's X-MOD, the buses' WIDE echo). It divided the sample rate by the
 * tempo on every call, and pi32v2 has no hardware divide: each one was a libgcc routine. The result is kept with
 * the three inputs it came from -- the same value, one compare on a hit, the divide only when the tempo, the
 * clock or the measured MIDI tempo actually changed. */
static uint32_t beat_cv, beat_cm;
static int16_t beat_cb;
static uint8_t beat_cc;
static uint32_t beat_samples(void)
{
    uint32_t bpm = song.g[G_BPM] >= 40 ? (uint32_t)song.g[G_BPM] : 120u;   /* (1.2.1-GW, Felucca #282: a BPM 0 for a
                                                         * moment never divides) */
    uint32_t mb = midi_beat_samples;
    uint8_t clk = song.g[G_CLOCK] != 0;
    if (bpm == (uint32_t)beat_cb && mb == beat_cm && clk == beat_cc)
        return beat_cv;
    beat_cb = (int16_t)bpm;
    beat_cm = mb;
    beat_cc = clk;
    beat_cv = clk && mb ? mb : (uint32_t)FS * 60u / bpm;
    return beat_cv;
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    if (div < 4u)                                       /* (FASE 1) DIV_DEN 1, 2, 4, 8: a shift, not a divide */
        return quarter >> div;
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

#include "perform.c"                                 /* the FX hold layer's effects (the master) */
static void seq_note_on(track_t *t, uint32_t note, uint32_t vel);   /* (0.6.72: seq.c, a note MIDI OUT ALL sends) */
static void seq_note_off(track_t *t, uint32_t note);
#include "pfx.c"                                   /* .. its punch-in MIDI effects (on the notes) */
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* (JIANT) GRAIN delay (G_DPIT / G_DSPRY not 0): the line is read by two grains of GR_LEN samples, half a grain
 * apart, each faded in and out (triangles: their sum is flat), each sweeping its read point so it plays PITCH
 * semitones up / down (as a tape pitch shifter); a grain starting again jumps back, SPRY further by a random
 * amount (up to ~190 ms). In the feedback: each repeat a further PITCH away (shimmer, falling echoes), scattered.
 * The same line (dly_buf), no RAM of its own */
#define GR_LEN 2048u
#define DXF_LOG2 10u
#define DXF_LEN (1u << DXF_LOG2)                         /* (0.6.81) a read point's crossfade: ~21 ms */
static const uint32_t GR_RATIO[25] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072};   /* 2^(st/12), Q16 */
/* (0.6.81) the grains' clock, a sample: a grain starting again takes its spray and the PITCH now (turned in the middle
 * of a grain, its read point jumped: a click at every step of the knob) */
static void dly_grain_adv(void)
{
    uint32_t j;
    fx.gr_ph = (fx.gr_ph + 65536u / GR_LEN) & 0xFFFFu;
    for (j = 0; j < 2u; j++)
        if (((fx.gr_ph + j * 32768u) & 0xFFFFu) < 65536u / GR_LEN) {
            fx.gr_sp[j] = song.g[G_DSPRY] ? rng() % ((uint32_t)song.g[G_DSPRY] * 64u + 1u) : 0u;
            fx.gr_s[j] = (int32_t)GR_RATIO[clamp(song.g[G_DPIT], -12, 12) + 12] - 65536;
        }
}
static __attribute__((noinline)) int32_t dly_grain(uint32_t dl)
{
    int32_t x = 0;
    uint32_t j;
    for (j = 0; j < 2u; j++) {
        int32_t s = fx.gr_s[j];
        uint32_t e = (GR_LEN * (uint32_t)(s < 0 ? -s : s)) >> 8;   /* the read point's sweep over a grain, Q8 */
        uint32_t ph = (fx.gr_ph + j * 32768u) & 0xFFFFu, d, di, gl = dl;
        int32_t a, b, w;
        if (gl + fx.gr_sp[j] > DLY_LEN - 2u - GR_LEN * 2u)   /* (JIANT 0.5) a long TIME (1/1 and up: the whole line): */
            gl = DLY_LEN - 2u - GR_LEN * 2u - fx.gr_sp[j];  /* room for the sweep, else the read point sat clamped (no pitch).
                                                         * (0.6.19: each grain its own: grain 0's new spray moved grain 1's
                                                         * read point in the middle of its window: a click every grain) */
        d = ((gl + fx.gr_sp[j]) << 8) + ((e * ((s > 0 ? 65535u - ph : ph) >> 4)) >> 12);   /* Q8: up, the delay
                                                         * shrinks over the grain; down, it grows */
        di = d >> 8;
        if (di > DLY_LEN - 2u)
            di = DLY_LEN - 2u;
        a = dly_buf[(fx.dly_w - di) & (DLY_LEN - 1u)];
        b = dly_buf[(fx.dly_w - di - 1u) & (DLY_LEN - 1u)];
        w = (int32_t)(ph < 32768u ? ph : 65535u - ph);  /* the triangle, 0 .. 32767 */
        x += ((a + (((b - a) * (int32_t)(d & 255u)) >> 8)) * w) >> 15;
    }
    return x;
}

/* (0.6.86) the delay as an analog one (a tape, a BBD, a PT2399) feels: FEEDBK past 100 % grows into itself,
 * held by a saturation in the loop (a cubic, gain 1 for small signals, smoothly to full scale: it was a hard clip,
 * and the knob's top 84 %, so it never built up); each pass a little darker (~8 kHz, TONE lower darker still) and
 * thinner (~80 Hz, TONE higher thinner still); the read points drift by WOW (0.6 Hz, +-6 samples) and FLUTTER
 * (5.3 Hz, +-1), so each repeat bends a little further from the last. FEEDBK 0..80 as before */
/* (FASE ADICIONAL 3) THE LOOP NEVER REACHES UNITY. FEEDBK 0..120 used to map to 0 .. 37 660 in Q15: from 100 up
 * the request came back LOUDER than it left, on purpose ("the loop past 100 % grows into it and holds"), and the
 * loop held it by saturating in dly_sat(). With the resonant TONE filter in the same loop -- its peak at the cutoff
 * is about unity, and the Chamberlin state runs a few percent past it at the extreme settings -- that made the bus
 * a self-oscillator: raise FEEDBK past 100, send one note, and a steady tone stayed in the line for ever, at the
 * saturator's ceiling, surviving the note, the preset change (the line is not cleared: see fx_preset_flush) and
 * every later sound. 100 on the knob is now 0.977 of unity: the train still rings for minutes (60 dB down over
 * ~250 repeats at a 1/4 note) and always ends. The requested character is kept -- high feedback is still an
 * enormous tail -- and the runaway is not a setting any more. */
#define DLY_FB_MAX 32000
static int32_t dly_fb(int32_t v)                    /* FEEDBK (0..120) -> the loop's gain, Q15: 100 ~ 0.98 */
{
    int32_t fb = v <= 80 ? v * 230 : v <= 100 ? 18400 + (v - 80) * 718 : 32760 + (v - 100) * 245;
    return fb > DLY_FB_MAX ? DLY_FB_MAX : fb;
}
/* (FASE ADICIONAL 3) AND IF ANYTHING ELSE STILL AMPLIFIES, THE LOOP'S OWN LEVEL STOPS IT. A peak follower on the
 * signal the feedback is taken from (attack a quarter, release a 512th: a few milliseconds up, ~12 ms down) and, past
 * DLY_GUARD, the gain the block asks for is divided by how far past it the loop already is. Below the guard nothing
 * happens at all -- every normal delay is bit for bit what it was -- and above it the loop converges to the guard
 * instead of climbing into the saturator, which is the difference between a loud tail and a drone. */
static int32_t dly_loop_gain(int32_t fb)
{
    int32_t e = fx.dly_env;
    if (e <= DLY_GUARD)
        return fb;
    {
        int32_t g = (int32_t)(((int64_t)fb * DLY_GUARD) / e);
        return g < 256 ? 256 : g;
    }
}
/* (FASE ADICIONAL 3) THE LINE CAN BE CLEARED WITHOUT A STALL. fx_preset_flush has always said why it left the delay
 * line alone: 128 KB inside a block costs more than the block. It is cleared in 64 slices instead, one 1 KB slice a
 * block, with the delay's output muted while it happens (~46 ms): no long memset, no block overrun, and the loop's
 * old content -- a drone, a stuck repeat -- is gone before the next sound is heard. Main context sets the counter,
 * the audio block only decrements it: one 32-bit store either way. */
/* a preset change clears the line only when it is ringing: a normal echo tail belongs to whoever is still playing
 * (issue #106), a self-oscillation is nobody's sound and must not colour the next preset */
void fx_dly_flush_if_ringing(void)
{
    if (fx.dly_env > DLY_GUARD / 4)
        dly_flush_blk = DLY_FLUSH_BLKS;
}
static inline int32_t dly_sat(int32_t u)            /* Q15 in, out within +-32767 */
{   /* (0.6.89) exact up to half scale (a repeat the very copy of what came in), then a quadratic knee to full scale at
     * 1.5, flat there (the loop past 100 % grows into it and holds); it was a cubic everywhere (3.7 % off at half scale) */
    int32_t a = u < 0 ? -u : u, d;
    if (a <= 16384)
        return u;
    d = a - 16384;
    if (d > 32768) d = 32768;
    a = 16384 + d - ((d * d) >> 16);
    if (a > 32767) a = 32767;
    return u < 0 ? -a : a;
}
/* (0.6.86) TONE / FILT resonant: one knob, the middle open; one way a low-pass sweeping down, the other a low cut
 * sweeping up, both resonant (Q 0.7 near the middle, up to qmax from a third of the way): the band at the cutoff
 * stands out, so the knob carves where the repeats / the room sit. The level evened out (x 1/Q: the peak about
 * unity, what is around it a little lower). v -64..63; lo the cutoff index (CUTOFF_HZ) at the far low-pass end, hi at
 * the far low cut end, top the low-pass's start; kmin the damping at the most resonant (Q12) */
typedef struct { tsvf_t c; int32_t k, g, hp; } tone_t;
static int tone_set(tone_t *t, int32_t v, int32_t top, int32_t lo, int32_t base, int32_t hi, int32_t kmin, int half)
{
    int32_t a = v < 0 ? -v : v;
    if (!v) return 0;
    t->k = a >= 21 ? kmin : 5793 - (5793 - kmin) * a / 21;
    t->hp = v > 0;
    tsvf_coef_k(&t->c, (v < 0 ? top - (top - lo) * a / 64 : base + (hi - base) * a / 63) << 8, t->k);
    t->g = t->k >= 4096 ? 32767 : half ? (32767 + t->k * 8) >> 1 : t->k * 8;   /* (1/Q, Q15; half: half way to it) */
    return 1;
}
/* (FASE 5) THE TONE COEFFICIENTS ARE BUILT AT KNOB SPEED, NOT AT BLOCK SPEED. tone_set was called twice per
 * block -- 1 378 times a second -- and each call runs three divides and a tsvf_coef_k tangent, on a chip with no
 * divide. The result only depends on the two knobs it reads (the delay's TONE and DIGITAL, the reverb's FILT) and
 * the arguments are constants, so the coefficients are kept for the value they were built for and rebuilt once
 * when a knob turns. Nothing else changes: the same coefficients reach tone_run, so the render is bit-identical.
 * (This is the cache that wanted 2 160 B in FASE 1 and did not fit; the keycaps' Huffman table paid for it.) */
typedef struct { tone_t t; int32_t key; int32_t on; int8_t ok; } tone_cache_t;
static tone_cache_t tc_dly, tc_rev;
static inline int32_t tone_run(const tone_t *t, int32_t in, int32_t *ic1, int32_t *ic2)
{
    int32_t v3 = in - *ic2;
    int32_t v1 = (t->c.a1 * *ic1 + t->c.a2 * v3) >> 13;
    int32_t v2 = *ic2 + ((t->c.a2 * *ic1 + t->c.a3 * v3) >> 13);
    *ic1 = clamp(2 * v1 - *ic1, -150000, 150000);
    *ic2 = clamp(2 * v2 - *ic2, -150000, 150000);
    /* (FASE 2/6 2026-12-26) the part's gain is a Q15 ramp and the sample can sit at 65 571: the product left int32
     * (UBSan: 65 571 * 32 767 inside mix_part, dsp.c:13). mulq15_wide splits the sample, exact whenever it fits. */
    return mulq15_wide(t->hp ? in - v2 - ((t->k * v1) >> 12) : v2, t->g);
}
static void dly_wow_adv(uint32_t n, int32_t *m0, int32_t *dm)   /* the block's drift: from *m0, *dm a sample */
{
    int32_t m, d = song.g[G_DMOD];                      /* (0.6.86) MOD: 0 none, 20 a tape's (the default), 127 seasick */
    fx.dw_ph += (uint32_t)(0.6 * 4294967296.0 / FS) * n;
    fx.df_ph += (uint32_t)(5.3 * 4294967296.0 / FS) * n;
    m = ((osc_sine(fx.dw_ph) * d) >> 12) + ((osc_sine(fx.df_ph) * d) >> 15);   /* (Q8: WOW +-d / 3.9, FLUTTER +-d / 16 samples) */
    *m0 = fx.dw_m;
    *dm = div_by_n(m - fx.dw_m, n);                     /* (FASE 1) a shift at the block length, not a divide */
    fx.dw_m = *m0 + *dm * (int32_t)n;
}
/* the line buf (written at w) d samples back, plus m (Q8): on a sample exact; between two (MOD's drift) a 4-point
 * Hermite (0.6.89: the linear one was a low-pass on every pass, the repeats dulled; as DaisySP's DelayLine ReadHermite,
 * MIT) */
static inline int32_t dly_rd_of(const int16_t *buf, uint32_t w, uint32_t d, int32_t m)
{
    int32_t q = (int32_t)(d << 8) + m, f = q & 255, xm1, x0, x1, x2, c1, c2, c3;
    uint32_t i = w - (uint32_t)(q >> 8);
    x0 = buf[i & (DLY_LEN - 1u)];
    if (!f)
        return x0;
    xm1 = buf[(i + 1u) & (DLY_LEN - 1u)];               /* (newer) */
    x1 = buf[(i - 1u) & (DLY_LEN - 1u)];                /* (older: further back by f) */
    x2 = buf[(i - 2u) & (DLY_LEN - 1u)];
    c1 = (x1 - xm1) >> 1;
    c2 = xm1 - ((5 * x0) >> 1) + 2 * x1 - (x2 >> 1);
    c3 = ((x2 - xm1) >> 1) + ((3 * (x0 - x1)) >> 1);
    return x0 + ((((((c3 * f) >> 8) + c2) * f >> 8) + c1) * f >> 8);
}
static inline int32_t dly_rd(uint32_t d, int32_t m) { return dly_rd_of(dly_buf, fx.dly_w, d, m); }
/* (1.2.1-GW, JIANT 0.8.4) the farthest back a read may sit, in samples short of the line's length: MOD's drift (at 127
 * up to 4.46 samples further, dly_wow_adv), the Hermite's two older taps, one to spare. Past it the read wrapped onto
 * the newest samples (at the longest TIME with MOD on: the input leaked into the wet, -7.5 dB at MOD 127) */
#define DLY_EDGE 8u
static uint32_t delay_samples(void)
{
    uint32_t g = (uint32_t)song.g[G_DTIME];
    uint32_t s = g < DT_FREE ? div_samples(g) : (uint32_t)DTIME_MS[(g - DT_FREE) % 48u] * 441u / 10u;   /* (JIANT 0.4: free) */
    return s < 16u ? 16u : s > DLY_LEN - DLY_EDGE ? DLY_LEN - DLY_EDGE : s;
}

/* (JIANT 0.5) the combs' feedback from SIZE: 0.76 .. 0.99, the top of the knob a long tail (was 0.957 at most) */
static int32_t rev_size(void)
{
    int32_t g = song.g[G_RSIZE];
    return 25000 + g * 40 + g * g / 7;
}
/* (FASE 5e) CLOUD'S THREE FIXES, and what each one answers. The complaints were "metallic, strange, unnatural",
 * and the probes point at three things the model did to itself:
 *   CL_AA   the line is written at half rate through a 2-tap average, which is no anti-alias filter at all: content
 *           from 11 to 22 kHz folded straight back into the wash, and the grains that read an octave up doubled it.
 *           Two one-pole stages (~7 kHz, -11 dB at the fold) band-limit the line before it is decimated: 20 680 is
 *           the same coefficient the rest of fx.c uses for 7 kHz at the instrument's rate.
 *   CL_GQ   the grains went into the bloom network with their top end wide open, and ROOM's combs turned it into
 *           narrow, ringing modes. One more one-pole (~5.5 kHz) sits under DAMP's own: the wash arrives round and
 *           AIR (which adds back m - cl_lp, exactly what this stage takes off) opens it again when the knob asks.
 *   CL_BLOOM_DRIFT  the combs behind the grains sat at a fixed length (MOD only moved them a fraction of a sample
 *           with its square law), so the network rang on its own resonances: a metal plate, not a cloud. CLOUD's
 *           bloom now always drifts (3 samples at its slowest), MOD deepens it: the modes never settle. */
#define CL_AA 20680
#define CL_GQ 17812
#define CL_BLOOM_DRIFT 768
/* (FASE 3/8 2026-11-27) THE SOFT KNEE THE int16 LINES WRITE THROUGH. Linear to -2.5 dBFS (bit for bit what the line
 * always wrote there), then tanh up to ~-0.6 dBFS: a hot send rounds off like tape, never a hard clamp.
 * CLOUD's line has written through it since 1.2.1-GW. Its network -- the four combs and the two allpasses the grains
 * bloom into -- wrote through `clamp(.., -32768, 32767)` instead, and cloud_hot_test's probe found where that costs:
 * at a 40 000 send the four combs summed past the int16 range and the allpasses sat at exactly -32768 (4 307 held
 * rail values in a 4 s render), a hard corner per sample: the crackle the tester heard at high SIZE / RATE, worst on
 * CLOUD. The ceiling (32 473, tanh(2): -0.08 dBFS) is under the rail, so no int16 cell ever holds 32767 or -32768,
 * and the knee is the identity below 24 576, so every render that never drove the network that far is bit for bit
 * what it was (the goldens' sends included: at a 40 000 send the plain network's combs peak at 18 608). */
static inline int32_t rv_knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= 24576)
        return x;
    a = 24576 + (softclip(clamp(a - 24576, 0, 16384) * 4) >> 2);
    return x < 0 ? -a : a;
}
/* ROOM (G_RTYPE 0): 4 damped combs + 2 allpasses (Freeverb-like, mono), added to out (WIDE: rev_room_mod).
 * (FASE 3/8) `soft` picks what the two int16 cells are written through: the plain clamp (0: every model that owns
 * these buffers, bit for bit what it always was) or the knee (1: CLOUD, whose line is the SAME memory as this
 * network and whose grains drive it past the int16 range at any hot send). */
/* (FASE 5/8) ONE COMB, UNROLLED, ITS STATE IN A LOCAL. In the k loop the compiler loaded fx.comb_i[k] twice a
 * sample (the read of the line and the write back into it cannot be proven not to touch `fx`, which is plain RAM)
 * and wrote the position back every sample, and it re-read REV_COMB[k] each time. `fx` is this function's alone
 * between entry and exit, so the six positions and the four low-pass states live in locals for the whole block
 * and go back once: one load and one store per position per block instead of two and one per sample, and the
 * four limits are constants. The arithmetic is the same expression, in the same order, sample by sample, so the
 * renders are bit for bit the ones this network produced before. */
#define REV_COMB_ONE(CB, IX, LP, LIM)                                                        \
    do {                                                                                     \
        int32_t o_ = (CB)[IX];                                                               \
        LP = o_ + mulq15(LP - o_, inv);                                                      \
        (CB)[IX] = soft ? (int16_t)rv_knee(in + mulq15(LP, size))                             \
                        : (int16_t)clamp(in + mulq15(LP, size), -32768, 32767);               \
        if (++IX >= (LIM))                                                                   \
            IX = 0;                                                                          \
        a += o_;                                                                             \
    } while (0)
static inline __attribute__((always_inline)) void rev_room_core(const int32_t *rev_in, int32_t *out, uint32_t n, int soft)
{
    uint32_t i;
    int32_t size = rev_size(), damp = 32767 - rev_damp_table[song.g[G_RDAMP]];
    const int32_t inv = 32767 - damp;                    /* (the table's own value: what the inner mulq15 used) */
    uint32_t ci0 = fx.comb_i[0], ci1 = fx.comb_i[1], ci2 = fx.comb_i[2], ci3 = fx.comb_i[3];
    uint32_t ai0 = fx.ap_i[0], ai1 = fx.ap_i[1];
    int32_t lp0 = fx.comb_lp[0], lp1 = fx.comb_lp[1], lp2 = fx.comb_lp[2], lp3 = fx.comb_lp[3];
    const uint32_t l0 = REV_COMB[0], l1 = REV_COMB[1], l2 = REV_COMB[2], l3 = REV_COMB[3];
    const uint32_t q0 = REV_AP[0], q1 = REV_AP[1];
    int16_t *const c0 = rev_comb, *const c1 = c0 + REV_COMB[0], *const c2 = c1 + REV_COMB[1],
                  *const c3 = c2 + REV_COMB[2], *const p0 = rev_ap, *const p1 = p0 + REV_AP[0];
    for (i = 0; i < n; i++) {
        int32_t a = 0, o;
        int32_t in = mulq15(rev_in[i], 2580);           /* 1/8 at -4 dB: level as before the allpass fix */
        REV_COMB_ONE(c0, ci0, lp0, l0);
        REV_COMB_ONE(c1, ci1, lp1, l1);
        REV_COMB_ONE(c2, ci2, lp2, l2);
        REV_COMB_ONE(c3, ci3, lp3, l3);
        o = p0[ai0];
        {   int32_t v = a + (o >> 1);
            p0[ai0] = soft ? (int16_t)rv_knee(v) : (int16_t)clamp(v, -32768, 32767);
            a = o - a;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++ai0 >= q0)
                ai0 = 0;    }
        o = p1[ai1];
        {   int32_t v = a + (o >> 1);
            p1[ai1] = soft ? (int16_t)rv_knee(v) : (int16_t)clamp(v, -32768, 32767);
            a = o - a;
            if (++ai1 >= q1)
                ai1 = 0;    }
        out[i] += a;
    }
    fx.comb_i[0] = (uint16_t)ci0; fx.comb_i[1] = (uint16_t)ci1;
    fx.comb_i[2] = (uint16_t)ci2; fx.comb_i[3] = (uint16_t)ci3;
    fx.ap_i[0] = (uint16_t)ai0;   fx.ap_i[1] = (uint16_t)ai1;
    fx.comb_lp[0] = lp0; fx.comb_lp[1] = lp1; fx.comb_lp[2] = lp2; fx.comb_lp[3] = lp3;
}
#undef REV_COMB_ONE
/* every model but CLOUD: the network through the clamp it always used (its renders are bit for bit the same) */
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    rev_room_core(rev_in, out, n, 0);
}

/* (JIANT) ROOM with its networks modulated (G_RMOD > 0): each comb read up to ~5.7 ms nearer (between samples, the
 * depth square law, the offset ramped sample by sample: no steps), by a slow sine of G_RRATE a quarter apart per
 * comb: the resonances drift and detune, the ringing smears into a chorused, wide tail. WIDE wd (0.3): combs 1, 3
 * against 2, 4 as a side (left +, right -) into mix_l / mix_r. Its own loop: with MOD and WIDE 0 the plain one runs
 * (MOD 0 here: offsets 0, the plain one's sound) */
static inline void rev_room_mod_core(const int32_t *rev_in, int32_t *out, uint32_t n, int32_t wd, int soft, int32_t base)
{
    uint32_t i, k;
    int32_t size = rev_size(), damp = 32767 - rev_damp_table[song.g[G_RDAMP]], m1[4], dm[4];
    /* (FASE 5e) `base` is the drift a model asks for even with MOD at zero: CLOUD's bloom passes some (CL_BLOOM_DRIFT),
     * so the four combs behind its grains never sit still; ROOM passes 0 and is bit for bit what it was. Q8 samples. */
    int32_t depth = base + (song.g[G_RMOD] ? 64 + song.g[G_RMOD] * song.g[G_RMOD] * 4 : 0);   /* Q8 samples */
    fx.rm_ph += LFO_INC[song.g[G_RRATE] & 127];
    for (k = 0; k < 4u; k++) {
        m1[k] = (int32_t)(((uint32_t)(osc_sine(fx.rm_ph + k * 0x40000000u) + 32768) * (uint32_t)depth) >> 16);
        if ((uint32_t)fx.rm_m[k] > 0xFFFFu)             /* (0.6.76) past any depth (252 Q8): a wrong word would read */
            fx.rm_m[k] = m1[k];                         /* far outside the combs; from the new offset */
        dm[k] = (m1[k] - fx.rm_m[k]) / (int32_t)CTL;    /* (Q8, per sample) */
    }
    for (i = 0; i < n; i++) {
        int32_t a = 0, sd = 0;
        int16_t *c = rev_comb;
        int32_t in = mulq15(rev_in[i], 2580);
        for (k = 0; k < 4u; k++) {
            int32_t m = fx.rm_m[k] += dm[k];
            uint32_t L = REV_COMB[k], j0 = fx.comb_i[k] + ((uint32_t)m >> 8), j1;
            int32_t o0, o1, o;
            if (j0 >= L)
                j0 -= L;
            j1 = j0 + 1u >= L ? 0u : j0 + 1u;
            o0 = c[j0];
            o1 = c[j1];
            o = o0 + (((o1 - o0) * (m & 255)) >> 8);    /* (a shorter delay: nearer the write) */
            fx.comb_lp[k] = o + mulq15(fx.comb_lp[k] - o, 32767 - damp);
            c[fx.comb_i[k]] = soft ? (int16_t)rv_knee(in + mulq15(fx.comb_lp[k], size))
                                   : (int16_t)clamp(in + mulq15(fx.comb_lp[k], size), -32768, 32767);
            if (++fx.comb_i[k] >= L)
                fx.comb_i[k] = 0;
            a += o;
            sd += (k & 1u) ? -o : o;
            c += L;
        }
        if (wd) {
            sd = (sd * wd) >> 7;
            fx_sl[i] += sd;
            fx_sr[i] -= sd;
        }
        c = rev_ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[fx.ap_i[k]];
            int32_t v = a + (o >> 1);
            c[fx.ap_i[k]] = soft ? (int16_t)rv_knee(v) : (int16_t)clamp(v, -32768, 32767);
            a = o - a;
            if (++fx.ap_i[k] >= REV_AP[k])
                fx.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
    for (k = 0; k < 4u; k++)
        fx.rm_m[k] = m1[k];                             /* (exact at the block's end) */
}
static __attribute__((noinline)) void rev_room_mod(const int32_t *rev_in, int32_t *out, uint32_t n, int32_t wd)
{
    rev_room_mod_core(rev_in, out, n, wd, 0, 0);
}
/* CLOUD's modulated network, through the knee, with the drift its bloom always runs */
static __attribute__((noinline)) void rev_room_mod_soft(const int32_t *rev_in, int32_t *out, uint32_t n, int32_t wd)
{
    rev_room_mod_core(rev_in, out, n, wd, 1, CL_BLOOM_DRIFT);
}

/* (0.6.70) SPRING's chain shortened / lengthened (LOAD): the stages coming back start silent, not with what they held */
static __attribute__((noinline)) void sp_chain(int32_t *ap, uint32_t ns)
{
    uint32_t j, k;
    for (j = 0; j < 4u; j++)
        for (k = ns + 1u; k <= SP_N; k++)
            ap[j * (SP_N + 1u) + k] = 0;
    fx.sp_ns = (uint8_t)ns;
}
/* SPRING (see the top), added to out */
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)song.g[G_RSIZE];
    int32_t g = 19661 + (int32_t)s * 85 + (int32_t)(s * s) / 16;   /* the loop's gain: 0.6 .. 0.96 (0.5: was 0.93) */
    int32_t kl = 26000 - song.g[G_RDAMP] * 160;         /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    uint32_t ns = sys_load == LOAD_ECO ? SP_N_ECO : SP_N;   /* (0.6.70) LOAD ECO: a shorter chain */
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -256, 256);   /* SIZE glides (a sample a block at most) */
    L = fx.sp_size >> 8;
    fx.sp_ph += 2u * LFO_INC[song.g[G_RMOD] ? song.g[G_RRATE] & 127 : 24];   /* the wobble: a slow sine, 1.5 samples */
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * (3 + song.g[G_RMOD] / 2)) >> 8);   /* deep (MOD: up to 66); the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    if (ns != fx.sp_ns)
        sp_chain(ap, ns);
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);
        o = fx.sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;           /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= ns; k++) {                     /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = (x - ap[j + k]) * SP_A;         /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}
/* (JIANT 0.3) SPRING's WIDE, after its block: a tap a quarter along the loop against 3/4 as the side (left +,
 * right -; both older than the block, not written in it) */
static __attribute__((noinline)) void rev_spring_side(uint32_t n, int32_t wd)
{
    const int16_t *ln = rev_comb;
    uint32_t i, L = (uint32_t)fx.sp_size >> 8, L3 = (L * 3u) >> 2, wp = (uint32_t)fx.sp_w - n;
    for (i = 0; i < n; i++, wp++) {
        int32_t sd = ((ln[(wp - L3) & SP_MASK] - ln[(wp - (L >> 2)) & SP_MASK]) * 3 * wd) >> 7;
        fx_sl[i] += sd;
        fx_sr[i] -= sd;
    }
}


/* (JIANT 0.5) three more models on the reverb send, no parameter of their own (the REVERB pages' knobs, read per model):
 *   SHIMMER (2)  ROOM with its output an octave up fed back into it (two crossfaded grains reading its own line twice
 *                as fast: a pitch shifter): each pass round the loop an octave higher, a halo of rising partials.
 *                MOD the shimmer's amount; SIZE DAMP PRE as ROOM
 *   RESO (3)     four combs tuned to the song's scale (ROOT and SCALE: its I III V VII from C3), a sympathetic string
 *                each: whatever is sent rings in the key. SIZE their sustain (to ~0.995), DAMP their brightness, MOD the
 *                voicing open (the V and VII an octave up), PRE as ever. In ROOM's comb memory
 *   CLOUD (4)    a granular cloud: the send recorded (half rate, ~0.74 s) and read by up to six grains, each from a
 *                random point of the last SIZE of it, 70 .. 380 ms long, faded in and out, at the pitch of the note or
 *                (MOD: the more, the oftener) an octave up / down or a fifth up; RATE their density, DAMP the tone,
 *                WIDE them left and right. SIZE full: FREEZE (the line stops being written: the cloud holds) */
static uint32_t scale_mask(const track_t *t);           /* seq.c */
static int32_t shim_fb[CTL];
/* (0.6.12) AIR (G_RPRE on SHIMMER and CLOUD, -24..24 st): the pitch moved, the tone with it. A semitone count as a
 * speed, Q16: 2^(st / 12) (-24 .. 36) */
static uint32_t semi_q16(int32_t st)
{
    static const uint16_t R[12] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858};
    int32_t o = (st + 48) / 12 - 4, k = (st + 48) % 12;   /* (an octave down, Q15: then shifted) */
    uint32_t r = (uint32_t)R[k] << 1;                   /* 2^(k / 12), Q16 */
    return o >= 0 ? r << o : r >> -o;
}
static int32_t rev_air(void)
{
    return song.g[G_RTYPE] == 2 || song.g[G_RTYPE] == 4 ? clamp(song.g[G_RPRE], -24, 24) : 0;
}
static int32_t sh_tlp;                                  /* (0.6.12) SHIMMER's tone: AIR's low-pass / its shelf */
static __attribute__((noinline)) void rev_shimmer(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int32_t in[CTL], t[CTL], amt = song.g[G_RMOD] * 190;   /* Q15: up to ~0.74 */
    int32_t air = rev_air(), st = clamp(12 + air, -12, 24), tk = air < 0 ? 32767 + air * 1150 : 9000;
    int32_t step = (int32_t)semi_q16(st) - 65536;       /* (the delay changes by 1 - speed a sample, Q16) */
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        in[i] = rev_in[i] + mulq15(shim_fb[i], amt);
        t[i] = 0;
    }
    rev_room(in, t, n);
    for (i = 0; i < n; i++) {
        int32_t x = 0, y = t[i];
        if (air) {                                      /* AIR: down a low-pass (dark), up a high shelf (air) */
            sh_tlp += mulq15(y - sh_tlp, tk);
            y = air < 0 ? sh_tlp : y + (((y - sh_tlp) >> 3) * air) / 3;
        }
        out[i] += y;
        shim_buf[fx.sh_w & (SH_LEN - 1u)] = (int16_t)clamp(y >> 1, -32768, 32767);
        for (j = 0; j < 2u; j++) {                      /* two grains, the delay sliding: read at octave + AIR's speed */
            uint32_t q = fx.sh_ph + j * ((SH_LEN / 2u) << 16), ph = (q >> 16) & (SH_LEN - 1u), d = SH_LEN - 1u - ph;
            int32_t w = (int32_t)(ph < SH_LEN / 2u ? ph : SH_LEN - 1u - ph);   /* the triangles: their sum flat */
            int32_t f = (int32_t)((q >> 8) & 255u), x0 = shim_buf[(fx.sh_w - d) & (SH_LEN - 1u)];
            int32_t x1 = shim_buf[(fx.sh_w - d + 1u) & (SH_LEN - 1u)];
            x += ((x0 + (((x1 - x0) * f) >> 8)) * w) >> 9;
        }
        fx.sh_ph += (uint32_t)step;
        fx.sh_w++;
        shim_fb[i] = x;                                 /* (into the next block's input) */
    }
}
#define RS_LEN 1024u                                     /* each comb's line, in rev_comb: down to ~43 Hz */
_Static_assert(sizeof rev_comb / 2u >= 4u * RS_LEN, "RESO in ROOM's buffers");
/* (JIANT 0.6.5) RESO's two knobs of its own, in the slots of PRE and DAMP (no pre-delay, a fixed tone on RESO):
 * PITCH (G_RPRE 0..14) the chord that many steps of the scale up; FOLW (G_RDAMP 0..6) OFF / T1..T6: the chord built on
 * the lowest note that track sounds (held after it stops), so it moves with the sequence. The strings glide there */
static uint32_t reso_pitch(void) { return song.g[G_RTYPE] == 3 ? (uint32_t)clamp(song.g[G_RPRE], 0, 14) : 0u; }
static uint32_t reso_folw(void) { return song.g[G_RDAMP] >= 1 && song.g[G_RDAMP] <= 6 ? (uint32_t)song.g[G_RDAMP] : 0u; }
static __attribute__((noinline)) void rev_reso(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    const track_t *t = &trk[0];
    uint32_t i, k, per[4], mask, s, fol = reso_folw(), up = reso_pitch();
    int32_t sz = song.g[G_RSIZE], dk = 32767 - 60 * 200, note[4], deg = 0, nn;
    int32_t fb = sz <= 100 ? 26000 + sz * 52 : clamp(31200 + (sz - 100) * 58, 0, 32740);   /* (0.5.1: the top of SIZE
                                                         * rings on for tens of seconds: 0.9992 at 127, was 0.995) */
    for (k = 0; k < NTRK; k++)                           /* the song's scale: the first melodic track's (they share it) */
        if (ENGINES[eng_idx(trk[k].eng_req)] != &ENG_DRUM) { t = &trk[k]; break; }
    mask = scale_mask(t) & 0xFFFu;
    if (!mask) mask = 0xFFFu;
    nn = 48 + t->p[P_ROOT];
    if (fol) {                                           /* FOLW: the lowest note the track sounds */
        const track_t *ft = &trk[fol - 1u];
        uint32_t lo = 0xFFu;
        for (k = 0; k < NVOICE; k++)
            if (V(ft, k).active && V(ft, k).gate && V(ft, k).note < lo)
                lo = V(ft, k).note;
        if (lo != 0xFFu)
            fx.rs_root = (uint8_t)(lo + 1u);
        if (fx.rs_root) {
            nn = 48 + (int32_t)(fx.rs_root - 1u) % 12;          /* (its pitch class from C3, down onto the scale) */
            for (k = 0; k < 12u && !((mask >> (uint32_t)((nn - t->p[P_ROOT] + 120) % 12)) & 1u); k++)
                nn--;
        }
    }
    for (k = 0; k < up; nn++)                            /* PITCH: that many steps of the scale up */
        if ((mask >> (uint32_t)((nn + 1 - t->p[P_ROOT] + 120) % 12)) & 1u)
            k++;
    for (k = 0, s = 0; k < 4u && s < 48u; s++, nn++)     /* the I, III, V, VII from there up */
        if ((mask >> (uint32_t)((nn - t->p[P_ROOT] + 120) % 12)) & 1u) {
            if (deg % 2 == 0)
                note[k++] = nn;
            deg++;
        }
    for (; k < 4u; k++) note[k] = note[k - 1] + 12;
    if (song.g[G_RMOD] > 64) { note[2] += 12; note[3] += 12; }   /* MOD: the voicing open */
    for (k = 0; k < 4u; k++) {
        uint32_t inc = pitch_inc((uint32_t)clamp(note[k] * 16, 0, 2047));
        per[k] = 0xFFFFFFFFu / ((inc >> 8) | 1u);          /* the period, Q8 */
        if (per[k] > (RS_LEN - 2u) << 8) per[k] = (RS_LEN - 2u) << 8;
        if (!fx.rs_per[k])
            fx.rs_per[k] = per[k];
        fx.rs_per[k] += (uint32_t)(((int32_t)per[k] - (int32_t)fx.rs_per[k]) / 6);   /* (a glide, ~6 blocks) */
        per[k] = fx.rs_per[k];
    }
    for (i = 0; i < n; i++) {
        int32_t in = mulq15(rev_in[i], 3600), a = 0;
        for (k = 0; k < 4u; k++) {
            int16_t *c = rev_comb + k * RS_LEN;
            uint32_t d = per[k] >> 8, f = per[k] & 255u;
            int32_t x0 = c[(fx.rs_w - d) & (RS_LEN - 1u)], x1 = c[(fx.rs_w - d - 1u) & (RS_LEN - 1u)];
            int32_t o = x0 + (((x1 - x0) * (int32_t)f) >> 8);
            fx.rs_lp[k] = o + mulq15(fx.rs_lp[k] - o, 32767 - dk);
            c[fx.rs_w & (RS_LEN - 1u)] = (int16_t)clamp(in + mulq15(fx.rs_lp[k], fb), -32768, 32767);
            a += o;
        }
        fx.rs_w++;
        out[i] += a;
    }
}
#define CL_N 12u
#define CL_WMAX 320                                      /* (1.2.1-GW, JIANT 0.9.14 / 0.9.16) the grains' windows summed:
                                                          * 1.25 grains' worth at most */
#define CL_BACK (CL_LEN - 6000u - 1024u)                 /* .. the farthest back a grain may start (rev_cloud) */
static struct { uint32_t pos, inc; uint16_t len, age; int16_t pl, pr; } cl_g[CL_N];
static uint32_t cl_rand(void) { fx.cl_rng = fx.cl_rng * 1664525u + 1013904223u; return fx.cl_rng >> 8; }
/* CLOUD (G_RTYPE 4, JIANT 0.5, made wet in 0.5.1): a granular wash. The input and the cloud's own tail fed back
 * (SIZE: the tail ~0.09, the grains ~0.43: the wash builds on itself) are written at half rate into a 0.74 s line;
 * up to 12 overlapping
 * grains (RATE: their density; 45 .. 140 ms long, triangle windows) read it from anywhere behind the write, MOD of
 * them an octave up, down or a fifth up; each grain panned at random (WIDE: how far, left and right). The grains go
 * through ROOM's network (SIZE its decay, DAMP its tone; MOD chorusing it, WIDE its combs apart): the grains are not
 * heard dry, they bloom into a tail around the sound. SIZE full freezes the line (the cloud holds) */
static __attribute__((noinline)) void rev_cloud(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    static const uint32_t PITCH[4] = {65536u, 131072u, 32768u, 98184u};   /* x1, an octave up, down, a fifth up (Q16) */
    uint32_t i, k, freeze = song.g[G_RSIZE] >= 127 && fx.cl_fill >= 24576u;   /* (1.2.1-GW, JIANT 0.9.16: a FREEZE
                                                         * of an empty line held silence, "CLOUD off at SIZE 100 %"; now
                                                         * the line first takes a line's worth of sound, ~0.56 s. 0.74 s
                                                         * (32768) held the wash only 6.1 dB under what it took at RATE 127,
                                                         * over cloud_hot_test's 6 dB: the same hold, from less line) */
    int32_t gap = 1700 - song.g[G_RRATE] * 11, dk = 32767 - song.g[G_RDAMP] * 220, wd = song.g[G_RWIDE], air = rev_air();
    uint32_t ar = semi_q16(air);                         /* (0.6.12) AIR: the grains up / down, the tone with them */
    if (air < 0) dk = clamp(dk + air * 1100, 1500, 32767);
    int32_t fb = 0, fg = song.g[G_RSIZE] * 110, g[CTL], t[CTL];   /* (0.6.14: the tail no more back into the line, was
                                                         * SIZE x24: past SIZE ~80 the loop rang on for ever, any share
                                                         * of it sustained; now it dies out: ~5 s at 110, at 126 a
                                                         * faint wash for long, nearly the FREEZE; Q15: the grains,
                                                         * ~0.43, back into the line) */
    for (i = 0; i < n; i++) {
        int32_t l = 0, r = 0, m;
        if (!freeze) {                                   /* the line: the input and the tail, two samples into one */
            int32_t x = (rev_in[i] >> 1) + mulq15(shim_fb[i], fb) + mulq15(fx.cl_lp, fg);
            fx.cl_dc += ((x * 256) - fx.cl_dc) >> 9;      /* (1.2.1-GW, JIANT 0.9.14) a low cut (~14 Hz, Q8) in the loop: */
            x -= (fx.cl_dc + 128) >> 8;                  /* ROOM's floors gave it a DC that went round for ever */
            /* (FASE 5e) the band limit the 2:1 decimation never had (CL_AA), two stages, before the sample is halved */
            fx.cl_aa += mulq15(x - fx.cl_aa, CL_AA);
            fx.cl_aa2 += mulq15(fx.cl_aa - fx.cl_aa2, CL_AA);
            x = fx.cl_aa2;
            if (fx.cl_w & 1u)
                cloud_buf[(fx.cl_w >> 1) & (CL_LEN - 1u)] = (int16_t)rv_knee((fx.cl_half + x) >> 1);
            else
                fx.cl_half = x;
            fx.cl_w++;
            if (fx.cl_fill < 24576u && (fx.cl_fill || x)) fx.cl_fill++;
        }
        if (--fx.cl_next <= 0) {                         /* a grain is born, in the first one free */
            fx.cl_next = gap / 2 + (int32_t)(cl_rand() % (uint32_t)gap);
            uint32_t cap = load_tight ? CL_N / 2u : CL_N;   /* (0.6.16: the load budget: half the grains) */
            for (k = 0; k < cap && cl_g[k].len; k++) {}
            if (k < cap) {
                uint32_t pk = cl_rand() % 100u < (uint32_t)song.g[G_RMOD] * 3u / 4u ? 1u + cl_rand() % 3u : 0u;
                int32_t pan = (int32_t)(cl_rand() % 257u) - 128;   /* -128 .. 128, times WIDE */
                pan = pan * wd >> 7;
                uint32_t inc = (uint32_t)(((uint64_t)(PITCH[pk] >> 1) * ar) >> 16), back;
                cl_g[k].len = (uint16_t)(2000u + cl_rand() % 4200u);
                if (inc > 32768u && (((uint64_t)cl_g[k].len * (inc - 32768u)) >> 16) > CL_BACK)   /* (1.2.1-GW, JIANT */
                    cl_g[k].len = (uint16_t)(((uint64_t)CL_BACK << 16) / (inc - 32768u));   /* 0.9.14) AIR up: shorter,
                                                         * so that it fits behind the write head (past CL_BACK the span
                                                         * below went negative: grains read across the write, a click) */
                back = inc > 32768u ? (uint32_t)(((uint64_t)cl_g[k].len * (inc - 32768u)) >> 16) : 0u;   /* (faster than
                                                         * the line is written: started that much further back) */
                cl_g[k].pos = ((fx.cl_w >> 1) - 200u - back - cl_rand() % (CL_LEN - 6000u - back)) << 16;
                cl_g[k].inc = inc + (cl_rand() % 1281u) - 640u;  /* (FASE 5e: the line at half rate; each grain
                                                         * up to ~17 cents off. It was +-64, ~2 cents: twelve
                                                         * grains that close were one pitch, and one pitch a comb
                                                         * reinforces is the ring the owner heard as metal) */
                cl_g[k].age = 0;
                cl_g[k].pl = (int16_t)(128 - pan);       /* (0 .. 256: 128 the centre) */
                cl_g[k].pr = (int16_t)(128 + pan);
            }
        }
        if (!(i & 1u)) {                                 /* (0.6.12) the grains every other sample, as the line is
                                                         * written (half rate): half the work; in between, the two
                                                         * averaged (a linear step, half a sample late) */
            int32_t gl = 0, gr = 0, ws = 0;
            for (k = 0; k < CL_N; k++) {
                if (!cl_g[k].len) continue;
                {
                    uint32_t p = cl_g[k].pos >> 16, f = (cl_g[k].pos >> 8) & 255u, a = cl_g[k].age, L = cl_g[k].len;
                    int32_t x0 = cloud_buf[p & (CL_LEN - 1u)], x1 = cloud_buf[(p + 1u) & (CL_LEN - 1u)];
                    int32_t tri = (int32_t)((a < L - a ? a : L - a) * 512u / L);   /* 0 .. 256 */
                    int32_t w = (tri * tri) >> 7;   /* (FASE 5e) the SQUARED triangle: a Hann-like window, 0 .. 512.
                                                     * The straight triangle leaves a slope corner where every grain
                                                     * opens and closes -- a click per grain, twelve voices of them:
                                                     * the granular "buzz" under the wash. The square rounds both
                                                     * ends to zero, and 9 (not 8) keeps the centre at unity. */
                    int32_t x = (x0 + (((x1 - x0) * (int32_t)f) >> 8)) * w;
                    x >>= 9;
                    ws += w >> 1;                   /* (the old 0 .. 256 scale, so CL_WMAX means the same overlap) */
                    gl += (x * cl_g[k].pl) >> 7;
                    gr += (x * cl_g[k].pr) >> 7;
                    cl_g[k].pos += cl_g[k].inc << 1;
                    cl_g[k].age = (uint16_t)(a + 2u);
                    if (cl_g[k].age >= cl_g[k].len) cl_g[k].len = 0;
                }
            }
            if (ws > CL_WMAX) {                          /* (1.2.1-GW, JIANT 0.9.14 / 0.9.16) the overlap at most */
                int32_t q = (CL_WMAX << 11) / ws;        /* CL_WMAX / 256 grains' worth: the windows' sum grows with */
                gl = (gl * q) >> 11;                     /* RATE (up to 12 grains), and x SIZE's feedback (0.43) it */
                gr = (gr * q) >> 11;                     /* passed 1 from RATE ~90: the line ran away into its clamps, */
            }                                            /* the crackle when pushed. Now it always dies away */
            l = (gl + fx.cl_gl) >> 1;
            r = (gr + fx.cl_gr) >> 1;
            fx.cl_gl = gl;
            fx.cl_gr = gr;
        } else {
            l = fx.cl_gl;
            r = fx.cl_gr;
        }
        m = (l + r) >> 1;
        fx.cl_gq += mulq15(m - fx.cl_gq, CL_GQ);          /* (FASE 5e) the grains' tilt: what the combs ring on */
        fx.cl_lp = fx.cl_gq + mulq15(fx.cl_lp - fx.cl_gq, 32767 - dk);
        g[i] = fx.cl_lp;                                 /* (into the network; 1.2.1-GW: at half the level it was, x2
                                                         * at its output: 6 dB more room before ROOM's int16 lines) */
        if (air > 0)                                     /* (AIR up: the grains' highs lifted) */
            g[i] += ((m - fx.cl_lp) * air) / 24;
        t[i] = 0;
        if (wd) {                                        /* the grains' own place, left and right (a side) */
            int32_t sd = ((l - r) * wd) >> 9;
            fx_sl[i] += sd;
            fx_sr[i] -= sd;
        }
    }
    /* (FASE 5e) ALWAYS the drifting network, MOD or not: see CL_BLOOM_DRIFT. The knee, because CLOUD's line is
     * this network's memory. */
    rev_room_mod_soft(g, t, n, wd * 2);
    for (i = 0; i < n; i++) {
        out[i] += t[i] * 3 + (g[i] >> 1);                /* the bloom (+3.5 dB, 0.5.1), the grains themselves under it */
        shim_fb[i] = t[i];                               /* (the tail into the line, next block) */
    }
}
/* the model ty's block into out */
static void rev_run(uint32_t ty, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    switch (ty) {
    case 1: rev_spring(rev_in, out, n); if (song.g[G_RWIDE]) rev_spring_side(n, song.g[G_RWIDE]); break;
    case 2: rev_shimmer(rev_in, out, n); break;
    case 3: rev_reso(rev_in, out, n); break;
    case 4: rev_cloud(rev_in, out, n); break;
    default:
        if (song.g[G_RMOD] || song.g[G_RWIDE]) rev_room_mod(rev_in, out, n, song.g[G_RWIDE]);
        else rev_room(rev_in, out, n);
        break;
    }
}

/* the reverb's states to silence (no line in it: every field is a word or two) */
static void rev_state_clear(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = fx.rs_lp[i] = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
    for (i = 0; i < CTL; i++)
        shim_fb[i] = 0;
    sh_tlp = 0;
    for (i = 0; i < CL_N; i++)
        cl_g[i].len = 0;
    fx.cl_gl = fx.cl_gr = 0;
    fx.cl_dc = 0;
    fx.cl_aa = fx.cl_aa2 = fx.cl_gq = 0;
    fx.cl_fill = 0;
}
/* the lines model ty reads, and only them -- the union's other member is another model's memory and this one
 * never looks at it. ROOM (and ROOM_MOD): the four combs and the two allpasses, 11 870 B. SPRING: its 4 096-sample
 * loop and the 4-stage chain in rev_u, 10 188 B. RESO: its four 1 024-sample combs, 8 192 B. SHIMMER: ROOM's and
 * its own 2 048-sample octave line (the whole room struct, 15 966 B). CLOUD: its 0.74 s line, 32 768 B. */
static void rev_clear_for(uint32_t ty)
{
    switch (ty) {
    case 1: memset(rev_comb, 0, SP_LEN * sizeof rev_comb[0]); memset(&rev_u, 0, sizeof rev_u); break;
    case 2: memset(&rv_buf.room, 0, sizeof rv_buf.room); break;
    case 3: memset(rev_comb, 0, 4u * RS_LEN * sizeof rev_comb[0]); break;
    case 4: memset(cloud_buf, 0, sizeof cloud_buf); break;
    default: memset(rev_comb, 0, sizeof rev_comb); memset(&rev_u, 0, sizeof rev_u); break;
    }
    rev_state_clear();
}
/* every line at once: the tests' reset, and the fault path's. Closes any open request, so the caller can run a
 * model straight after it (main context: fx_trip asks again, see below) */
static void rev_clear(void)
{
    memset(&rv_buf, 0, sizeof rv_buf);
    rev_state_clear();
    rv_seen = rv_seq;
}
/* a model change, in the block: the state resets now (cheap, no line), the lines' clear asked of the main loop */
static void rev_arm(uint32_t ty)
{
    rev_state_clear();
    rv_ty = (uint8_t)ty;
    rv_seq++;
}
/* (this round) the deferred clear, from the main loop: never from the ISR. One pass clears for the model the
 * request names at the moment it started; a change made while it ran leaves rv_seen != rv_seq, so the reverb stays
 * muted and the next pass clears for the model that is there now. */
void fm1_mc_revive(void);              /* (P1 FASE 2/12) below, with the reason: core 1 held after a loss */

void fx_rev_service(void)
{
    uint32_t s = rv_seq;
    /* (P1 FASE 2/12 2026-12-29) THE WAY BACK FOR CORE 1 IS HERE, NOT IN main.c. main.c sits in
     * `core + unattributed`, which has 26 B, and the call there measured 112 B of growth in the target build of
     * a5a298ec (47 446 over a cap of 47 360) for one statement. This function is called by the main loop on every
     * pass (main.c: fx_rev_service), lives in `fx + slicer` (136 B free) and already runs in main context, which is
     * what fm1_mc_start needs: it waits up to 20 ms, so it can never run from the audio ISR. Reviving here costs the
     * loop nothing it did not already pay. */
    fm1_mc_revive();                                  /* (paced on TIMER4 inside: main.c has no counter this file can trust) */
    if (s == rv_seen)
        return;
    rev_clear_for(rv_ty);
    rv_seen = s;
}



static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */
static int32_t c1_buf[CTL];                              /* (0.6.71) the second core's part_buf (mix_part) */

/* (0.5.1) the chorus ensemble: three taps of buf (written at w), the LFO phase ph a third apart each, base delays
 * 300 / 420 / 540 samples plus the sweep (depth Q8); returns the middle (Q15 x2 at unity), *sd the left - right */
static inline int32_t cho_tap(const int16_t *buf, uint32_t w, int32_t r)
{
    uint32_t ri = (uint32_t)r >> 8;
    int32_t f = r & 255, c0 = buf[(w - ri) & (CHO_LEN - 1u)], c1 = buf[(w - ri - 1u) & (CHO_LEN - 1u)];
    return c0 + (((c1 - c0) * f) >> 8);
}
static inline int32_t cho_ens(const int16_t *buf, uint32_t w, uint32_t ph, int32_t depth, int32_t *sd)
{
    int32_t a = cho_tap(buf, w, (300 << 8) + ((osc_sine(ph) + 32768) * depth >> 8));
    int32_t b = cho_tap(buf, w, (420 << 8) + ((osc_sine(ph + 0x55555555u) + 32768) * depth >> 8));
    int32_t c = cho_tap(buf, w, (540 << 8) + ((osc_sine(ph + 0xAAAAAAAAu) + 32768) * depth >> 8));
    *sd = a - b;
    return ((a + b + c) * 21845) >> 15;                 /* (x2 / 3 each: the sum at x2, as the one tap was) */
}
/* (4.0) CHORUS > TYPE FLANGER: the same line, a short delay swept by the chorus's LFO (48 .. 302 samples,
 * 1.1 .. 6.8 ms at DEPTH 127) and the output written back into the line (0.6), the moving comb that makes the
 * jet: the notches sit an odd multiple of 1 / (2 d) apart and travel with the sweep. *fb hands the sample the
 * caller writes back, so the whole loop is one multiply and the delay line already there. */
static inline int32_t cho_flanger(const int16_t *buf, uint32_t w, uint32_t ph, int32_t amt, int32_t *fb)
{
    /* (v1.7.0) The sweep multiplied (sin + 32768), up to 65 535, by amt, up to 65 024: the product reaches
     * 4.3e9 and wrapped in 32 bits, so halfway through the LFO the tap fell to an 8-sample delay instead of
     * travelling 48 .. 302 -- the notches jumped, the sweep did not move them. 64 bits, one multiply. */
    int32_t y = cho_tap(buf, w, (48 << 8) + (int32_t)(((int64_t)(osc_sine(ph) + 32768) * amt) >> 16));
    *fb = y;
    return y;
}
/* (QG-1) CHORUS > TYPE PHASER: four first-order all-passes (H = (a + z^-1) / (1 + a z^-1)) swept together by the chorus's
 * LFO, their notches ~200 Hz .. ~3 kHz at DEPTH 100 %, a little feedback; out x + the chain (the notches inside the bus,
 * the same x2 as the ensemble), *sd stage 2 - stage 4 (the sides moving apart). No line, no taps: lighter than it */
static int32_t fx_ph_g, fx_ph_d;                      /* wet gain and depth, both ramped per sample */
/* (XIP 2026-12-09) the phaser from its first sample: the all-pass states and the last output go. A bypass, a model
 * change and a preset change reset it; the three wrote the same two statements. */
static void fx_ph_clear(void)
{
    memset(fx.ph_s, 0, sizeof fx.ph_s);
    fx.ph_y = 0;
}
static inline int32_t cho_phaser(int32_t x, uint32_t ph, int32_t depth, int32_t *sd)
{
    /* Six first-order all-passes, H = (a + z^-1) / (1 + a z^-1), swept together; DEPTH sets the sweep
     * (a 0.20 .. 0.95) and the mix is the full chain, so the notches are deeper than the old four-stage
     * return (the complaint was little intensity). Both DEPTH and the mix ramp per sample: changing DEPTH
     * no longer steps the output, and DEPTH 0 fades to a bit-exact dry signal before the states are reset.
     * Feedback 0.366: three clear notches, still inside the stable all-pass range. */
    int32_t d = clamp(depth, 0, 12192);
    int32_t sweep, a, v, y2 = 0, k, tgt, step;
    step = 128;
    if (fx_ph_d < d)
        fx_ph_d = d - fx_ph_d < step ? d : fx_ph_d + step;
    else if (fx_ph_d > d)
        fx_ph_d = fx_ph_d - d < step ? d : fx_ph_d - step;
    tgt = fx_ph_d ? 32768 : 0;
    if (fx_ph_g < tgt)
        fx_ph_g = tgt - fx_ph_g < step ? tgt : fx_ph_g + step;
    else if (fx_ph_g > tgt)
        fx_ph_g = fx_ph_g - tgt < step ? tgt : fx_ph_g - step;
    if (!fx_ph_g) {                                     /* truly bypassed: no stale tail */
        fx_ph_clear();
        *sd = 0;
        return x;
    }
    sweep = (osc_sine(ph) + 32768) >> 1;                /* 0 .. 32767 */
    a = 6554 + ((sweep * (24576 * fx_ph_d / 12192)) >> 15);  /* Q15: 0.20 .. 0.95 */
    v = x + ((fx.ph_y * 12000) >> 15);                  /* 0.366: deeper notches, all-pass stays stable */
    for (k = 0; k < 6; k++) {
        int32_t y = ((a * v) >> 15) + fx.ph_s[k];
        fx.ph_s[k] = v - ((a * y) >> 15);
        v = y;
        if (k == 1)
            y2 = v;
    }
    fx.ph_y = v;
    *sd = y2 - v;
    return x + ((v * fx_ph_g) >> 15);                   /* dry + the full chain when on */
}

/* process the three buses for one block; sends in, wet stereo-equal out */
/* (0.6.14) the buses' gate: their feedback (the delay's low-pass, ROOM's combs, CLOUD's grains) rounds to a small
 * signal that never reaches 0 (a limit cycle, ~-55 dB, the CLIP's drive lifting it into a hiss with nothing playing).
 * Nothing sent to them for 1.5 s and their output that small: faded to 0 in ~25 ms; anything sent opens it at once (the
 * residue is all it hides). CLOUD's FREEZE (SIZE 127) is meant to hold: never gated */
#define FXG_QUIET ((uint32_t)FS * 3u / 2u / CTL)
#define FXG_FLOOR 64
#define FXG_QUIET2 ((uint32_t)FS * 4u / CTL)         /* (and after 4 s, a residue up to ~-36 dB: RESO's strings, a
                                                       * pitched delay's; after 8 s, ~-30 dB: CLOUD's grains) */
#define FXG_FLOOR2 512
#define FXG_QUIET3 ((uint32_t)FS * 8u / CTL)
#define FXG_FLOOR3 1024
static uint32_t fxg_quiet;
static int32_t fxg_dpk;                              /* (0.6.89) the delay line's peak this block (fx_buses) */
static int32_t fxg_g = 32767;
static uint8_t fxg_shut;                             /* (FASE 3) the gate has faded the buses to 0 and nothing
                                                      * has been sent for 8 s: fx_buses skips the block */
static void fx_gate(int32_t *wet, uint32_t n)
{
    int32_t pk = 0, g0 = fxg_g, d;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t a = wet[i] < 0 ? -wet[i] : wet[i];
        if (a > pk) pk = a;
    }
    int dly = fxg_dpk >= FXG_FLOOR && !fx.gr_on;       /* (0.6.89) a plain delay's tail still there: only the first floor
                                                         * (its residue: the loop's DC block keeps it under it); the
                                                         * higher ones cut a long FEEDBK tail off at 4 or 8 s */
    fxg_dpk = 0;
    if (((fxg_quiet > FXG_QUIET && pk < FXG_FLOOR) || (!dly && fxg_quiet > FXG_QUIET2 && pk < FXG_FLOOR2) ||
         (!dly && fxg_quiet > FXG_QUIET3 && pk < FXG_FLOOR3)) &&
        !(song.g[G_RTYPE] == 4 && song.g[G_RSIZE] >= 127))
        fxg_g = g0 > 1024 ? g0 - 1024 : 0;
    else if (g0 < 32767 && (g0 > 0 || fxg_quiet == 0u || dly))   /* (0.6.89: or the delay growing by itself) */   /* (0.6.19) closing and the residue swells again (a pitched
                                                         * delay's feedback): back up as it went down, ~25 ms (it
                                                         * snapped open: a click); */
        fxg_g = g0 < 32767 - (fxg_quiet ? 1024 : 4096) ? g0 + (fxg_quiet ? 1024 : 4096) : 32767;
    else if (g0 == 0 && !(song.g[G_RTYPE] == 4 && song.g[G_RSIZE] >= 127))   /* .. closed: it stays closed until
                                                         * something is sent (CLOUD's FREEZE: open) */
        fxg_g = 0;                                      /* (something sent: the branch above opens it) */
    else
        fxg_g = 32767;
    fxg_shut = (uint8_t)(!fxg_g && fxg_quiet > FXG_QUIET3);
    if (g0 == 32767 && fxg_g == 32767)
        return;
    d = div_by_n(fxg_g - g0, n);                        /* (FASE 1) a shift at the block length, not a divide */
    for (i = 0; i < n; i++, g0 += d)
        wet[i] = mulq15(wet[i], g0);
}
/* (0.6.81) a value's step a sample from cur toward to: a quarter of the way over the block, one at least (never past) */
static int32_t fx_glide(int32_t cur, int32_t to, uint32_t n)
{
    int32_t d = to - cur, s = div_by_n(d >> 2, n);        /* (FASE 1) shifts at the block length */
    if (!s && d)
        s = d > 0 ? 1 : -1;
    if (s * (int32_t)n > d && d > 0) s = div_by_n(d, n);
    if (s * (int32_t)n < d && d < 0) s = div_by_n(d, n);
    return s;
}
/* (FASE 3) a block of the buses asleep: nothing is sent and the gate has already faded their output to zero, so
 * the samples this block would produce are exactly zero (wet = wet * 0 whatever the lines hold). The lines are
 * left as they are -- the gate muted them at -54 dB or below and it fades back in from 0 when something is sent,
 * as it always did -- and only the positions and the LFO keep their place, so waking is a fresh block and never a
 * jump. Out of line: fx_buses is inlined in the flash and the RAM copies and this is not per-sample work. */
static __attribute__((noinline)) void fx_sleep(uint32_t n, int32_t *wet)
{
    uint32_t rt = (uint32_t)song.g[G_RTYPE] <= 4u ? (uint32_t)song.g[G_RTYPE] : 0u;
    rt = REV_LITE[sys_load % 3u][rt];
    if ((uint8_t)rt != fx.rtype) {                      /* a model change taken asleep (the gate's output is 0
                                                         * either way: no crossfade to hear) */
        rev_arm(rt);
        fx.rtype = (uint8_t)rt;
    }
    memset(wet, 0, n * sizeof *wet);
    fx_vu[3] = fx_vu[4] = fx_vu[5] = 0;
    fxg_dpk = 0;
    fx.cho_w += n;
    fx.dly_w += n;
    fx.rpre_w += n;
    fx.cho_ph += chorus_inc(song.g[G_CRATE]) * n / CTL;   /* (this phase) RATE capped at 6 Hz (core.h) */
}

static inline __attribute__((always_inline)) void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    uint32_t i, dl = delay_samples();
    int32_t dcd, dcw, ddm;
    if (!fx_in_isr)
        fx_rev_service();                   /* (this round) main context: a model change's clear runs here */
    int32_t vin0 = 0, vin1 = 0, vin2 = 0, any;
    {   /* (7.0) one pass over the three buses where 0.6.14 walked them twice: the peaks, and from them the
         * "anything sent?" the gate needs. Same numbers by construction, a third fewer reads on the busiest
         * function of the audio path (host profile: 45 % of the block). */
        for (i = 0; i < n; i++) {
            int32_t a = cho_in[i] < 0 ? -cho_in[i] : cho_in[i];
            int32_t b = dly_in[i] < 0 ? -dly_in[i] : dly_in[i];
            int32_t c = rev_in[i] < 0 ? -rev_in[i] : rev_in[i];
            if (a > vin0) vin0 = a;
            if (b > vin1) vin1 = b;
            if (c > vin2) vin2 = c;
        }
        /* the three absolute peaks ARE the question: |x| > 0 exactly when x is not zero, so reading the arrays a
         * second time to OR their samples (what 0.6.14 did) told nothing the peaks had not already said */
        any = vin0 | vin1 | vin2;
        fx_vu[0] = vin0;
        fx_vu[1] = vin1;
        fx_vu[2] = vin2;
        /* (0.6.14) anything sent to the buses this block: their gate open (fx_gate) */
        fxg_quiet = any ? 0u : fxg_quiet < 0xFFFFFFu ? fxg_quiet + 1u : fxg_quiet;
    }                                                   /* (0.6.19: it opens over ~6 ms, fx_gate: at once, the
                                                         * residue in the lines stepped in: a tick on the next note) */
    /* (FASE 3) THE BUSES SLEEP WHEN NOTHING IS SENT AND THEIR GATE HAS ALREADY MUTED THEM. fx_gate fades wet to
     * 0 after 1.5 s of silence, but the buses kept working: the reverb's networks (rev_room alone was 22 % of the
     * block's host profile) plus the chorus taps and the delay's loop, all over input that is exactly zero and
     * state the gate multiplies by zero at the output. Here they are cleared once, into that already-muted
     * silence, and then skipped: a linear network with zero state and zero input returns exactly zero for ever,
     * so every sample the sleep covers would have been faded to nothing anyway -- the output is unchanged, and
     * what comes back is silence instead of a residue the gate had muted. Nothing is cut: the gate reaches 0
     * only after 1.5 s without a send and with wet below -54 dB. The LFO phase, the wow and the line positions
     * keep their place (a block's worth a block), so waking is a fresh block and never a jump, and a send, a
     * knob turn, CLOUD's FREEZE (its gate stays open) or any non-zero send wakes them at once, gate opening from
     * 0 as before. */
    if (!any && fxg_shut) {                             /* (out of line: fx_buses is inlined twice) */
        if (dly_flush_blk) {                            /* (FASE ADICIONAL 3) a clear asked for while asleep still
                                                         * happens: the slice a block continues here, where the
                                                         * delay is not being read anyway */
            uint32_t q = (DLY_FLUSH_BLKS - dly_flush_blk) * (DLY_LEN / DLY_FLUSH_BLKS);
            memset(&dly_buf[q], 0, (DLY_LEN / DLY_FLUSH_BLKS) * sizeof dly_buf[0]);
            dly_flush_blk--;
        }
        fx_sleep(n, wet);
        return;
    }
    int32_t fb = dly_fb(song.g[G_DFDBK]), tn = song.g[G_DCOLOR] - 64;   /* (JIANT 0.4) TONE: one knob, low-pass .. open .. low cut */
    int32_t wm, dwm, dig = song.g[G_DTYPE] == 1;        /* (0.6.89: TONE in the middle: each repeat the very copy) */
    tone_t *dtn = &tc_dly.t, *rtn = &tc_rev.t;
    int32_t dkey = tn * 2 | (int32_t)dig;              /* (v1.5.16) tn can be negative: * 2, not << 1 */
    if (!tc_dly.ok || dkey != tc_dly.key) {             /* (FASE 5) a knob turn, not a block */
        tc_dly.key = dkey;
        tc_dly.ok = 1;
        tc_dly.on = dig ? tone_set(dtn, tn > 63 ? 63 : tn, 113, 43, 18, 93, 5793, 0)   /* (0.6.90) DIGITAL: TONE plain (Q 0.7) */
                       : tone_set(dtn, tn > 63 ? 63 : tn, 113, 43, 18, 93, 2900, 1);   /* (0.6.89 half the level evened: the band
                                                         * at the cutoff above unity, the extremes self-oscillate) */
    }
    int dton = tc_dly.on;
    if (!dton) fx.dt1 = fx.dt2 = 0;   /* (8 kHz .. 250 Hz | 73 Hz .. 3 kHz, Q 1.4) */
    int32_t dmix = song.g[G_DMIX] * 258;
    /* (FASE ADICIONAL 3) the delay's state belongs to the settings that made it. Switched off (MIX 0) the line is
     * cleared at once -- the wet is muted while a slice a block goes, so it is not heard -- and a preset change that
     * found the loop ringing (fx_preset_flush) asked for the same clear; both end in this slice walk. The delay's
     * mix is forced to 0 for the length of it and glides back up afterwards, which is the recovery the report asks
     * for: an effect that is turned off is a clean effect the next time it is turned on. */
    {
        static int16_t dmix_seen;
        int16_t dm = song.g[G_DMIX];
        if (!dm && dmix_seen)
            dly_flush_blk = DLY_FLUSH_BLKS;
        dmix_seen = dm;
    }
    if (dly_flush_blk) {
        uint32_t q = (DLY_FLUSH_BLKS - dly_flush_blk) * (DLY_LEN / DLY_FLUSH_BLKS);
        memset(&dly_buf[q], 0, (DLY_LEN / DLY_FLUSH_BLKS) * sizeof dly_buf[0]);
        dly_flush_blk--;
        dmix = 0;
        fx.dm_cur = 0;
        fx.dly_lp = fx.dly_hp = fx.dt1 = fx.dt2 = 0;
        fx.dly_env = 0;
    }
    int32_t cdepth = song.g[G_CDEPTH] * 6, rt;
    uint32_t cinc = chorus_inc(song.g[G_CRATE]) / CTL;   /* (this phase) 0.05 .. 6.00 Hz, clamped */
    int32_t hk = 5, wd = song.g[G_WIDTH];             /* (the loop's DC block: ~1 Hz, 0.6.89); WIDTH */
    int32_t gr = !sys_load && (song.g[G_DPIT] || song.g[G_DSPRY]);   /* (JIANT) the GRAIN delay (LOAD LITE / ECO: plain) */
    /* (0.6.90) PING-PONG (not with the GRAIN): the line read at TIME (left) and twice TIME (right, the loop's tap), the
     * loop's gain squared, the right x FEEDBK: the repeats left, right, left .., each FEEDBK softer; TIME at most half
     * the line (0.74 s); WIDE out of it */
    int32_t png = song.g[G_DPING] == 1 && !gr, fb2 = (int32_t)(((int64_t)fb * fb) >> 15);
    if (dig && fb > 32767) fb = 32767;                  /* (0.6.90) DIGITAL: 100 % at most, a repeat held for ever */
    if (dig && fb2 > 32767) fb2 = 32767;
    if (png && dl > (DLY_LEN - DLY_EDGE) / 2u) dl = (DLY_LEN - DLY_EDGE) / 2u;   /* (1.2.1-GW: DLY_EDGE, was 4) */
    int32_t cho = sys_load != LOAD_ECO;                /* (0.6.30) LOAD ECO: no chorus */
    int32_t pdep = song.g[G_CDEPTH] * 96;   /* (QG-1) the PHASER, its sweep */
    int32_t famt = song.g[G_CDEPTH] * 512;   /* (4.0) the FLANGER: 0 .. 254 samples of sweep (Q8) */
    /* (FASE 4/9) WHICH MODEL THIS BLOCK RENDERS: the one that is running, not the one just asked for. The
     * request dips the bus first (ct_fade 1), switches at zero (ct_fade 2) and comes back in; only at the
     * switch does ct_ty and this pair change, so at no sample does a full-gain bus change its waveform. */
    int32_t phz, flg;
    int32_t cs = song.g[G_CSTER], cw = 80 + wd / 2;    /* (0.6.9) the chorus's side: 0 as before, - to mono, + ~2x */
    cw = cs >= 0 ? cw + cs * 2 : (cw * (64 + cs)) >> 6;
    uint32_t dr = dl + (wd && !png ? div_samples(3) * (uint32_t)wd / 127u : 0u);   /* the right echo: up to 1/32 later */
    if (dr > DLY_LEN - DLY_EDGE)
        dr = DLY_LEN - DLY_EDGE;                       /* (1.2.1-GW: inside the line, MOD's drift too) */
    /* (0.6.81) a new read point (TIME, WIDE) or read (the GRAIN in or out): faded into over DXF_LEN samples from the
     * old one, the next change once that fade is done (each step of the knob jumped the read: a click) */
    if (!fx.primed) {
        fx.primed = 1;
        fx.dl_now = dl; fx.dr_now = dr; fx.gr_on = (uint8_t)gr;
        fx.cd_cur = cdepth; fx.cw_cur = cw; fx.dm_cur = dmix;
        fx.ct_ty = (uint8_t)(song.g[G_CTYPE] == 1 ? 1 : song.g[G_CTYPE] == 2 ? 2 : 0);   /* (FASE 4/9) no dip on the first block */
    }
    {   /* (FASE 4/9) a TYPE change dips the chorus bus: fade out over this block, switch at zero, fade in
         * over the next one. A change requested during the dip lands on the same switch. */
        uint8_t ty = (uint8_t)(song.g[G_CTYPE] == 1 ? 1 : song.g[G_CTYPE] == 2 ? 2 : 0);
        if (fx.ct_fade == 0u && fx.ct_ty != ty)
            fx.ct_fade = 1u;
        if (fx.ct_fade == 2u) {
            if (fx.ct_ty != ty)
                dbg_evt(DBG_EV_FXTYPE);              /* (FASE ADICIONAL 3) the chorus bus changed model. (FASE
                                                      * ADICIONAL 4) INSIDE the if: without the braces it ran on
                                                      * every block, so the eight-entry ring was FX, FX, FX ..
                                                      * after one block and the preset, the engine, the stolen
                                                      * voice or the page a fault followed were already gone --
                                                      * the breadcrumb was recording the audio's heartbeat. */
            fx.ct_ty = ty;
        }
        phz = fx.ct_ty == 1u;
        flg = fx.ct_ty == 2u;
    }
    if (!fx.dl_xf && (dl != fx.dl_now || (uint32_t)gr != fx.gr_on)) {
        fx.dl_old = fx.dl_now; fx.gr_old = fx.gr_on;
        fx.dl_now = dl; fx.gr_on = (uint8_t)gr;
        fx.dl_xf = DXF_LEN;
    }
    if (!fx.dr_xf && dr != fx.dr_now) {
        fx.dr_old = fx.dr_now;
        fx.dr_now = dr;
        fx.dr_xf = DXF_LEN;
    }
    /* .. and the chorus's DEPTH, its width and the delay's MIX glide across the block (a quarter of the way) */
    dcd = fx_glide(fx.cd_cur, cdepth, n);
    dcw = fx_glide(fx.cw_cur, cw, n);
    ddm = fx_glide(fx.dm_cur, dmix, n);
    dly_wow_adv(n, &wm, &dwm);
    if (!tc_rev.ok || song.g[G_RFILT] != tc_rev.key) {   /* (FASE 5) a knob turn, not a block */
        tc_rev.key = song.g[G_RFILT];
        tc_rev.ok = 1;
        tc_rev.on = tone_set(rtn, song.g[G_RFILT], 121, 50, 14, 79, 1600, 1);   /* (JIANT) the reverb's tone: FILT < 0 a low-pass
                                                         * (~12 kHz .. ~350 Hz), > 0 a low cut (~60 Hz .. ~1.5 kHz); 0.6.86
                                                         * resonant (Q 2.5) */
    }
    if (tc_rev.on) {
        for (i = 0; i < n; i++)
            rpre_out[i] = tone_run(rtn, rev_in[i], &fx.rt1, &fx.rt2);
        rev_in = rpre_out;
    } else
        fx.rt1 = fx.rt2 = 0;
    if (song.g[G_RPRE] > 0 && song.g[G_RTYPE] <= 1) {   /* (JIANT) the reverb's pre-delay (in place; RESO: PITCH;
                                                         * 0.6.12: SHIMMER, CLOUD: AIR) */
        uint32_t pd = (uint32_t)song.g[G_RPRE] * 20u;   /* (ms -> half-rate samples: 2000 at 100) */
        for (i = 0; i < n; i++) {                       /* half rate: two samples averaged in, read back between */
            uint32_t h = fx.rpre_w >> 1;
            int32_t a = rpre_buf[(h - pd) & (RPRE_LEN - 1u)], b = rpre_buf[(h - pd + 1u) & (RPRE_LEN - 1u)];
            if (fx.rpre_w & 1u)
                rpre_buf[h & (RPRE_LEN - 1u)] = (int16_t)clamp((fx.rpre_s + (rev_in[i] >> 3)) >> 1, -32768, 32767);
            else
                fx.rpre_s = rev_in[i] >> 3;
            rpre_out[i] = ((fx.rpre_w & 1u) ? (a + b) >> 1 : a) * 8;
            fx.rpre_w++;
        }
        rev_in = rpre_out;
    }
    int32_t chpk = 0, dlpk = 0;
    int32_t cg = fx.ct_fade == 2u ? 0 : 32768;      /* (FASE 4/9) the chorus bus's dip, per sample: the last sample
                                                     * of the fade-in lands exactly on unity, so the block after it
                                                     * continues the same gain (no step at the seam either) */
    int32_t cgst = n > 1u ? (int32_t)(n - 1u) : 1;
    int32_t cgd = fx.ct_fade == 2u ? 32768 / cgst : fx.ct_fade == 1u ? -(32768 / cgst) : 0;
    for (i = 0; i < n; i++) {
        int32_t y = 0, x, side = 0, xr = 0, wr = 0, ch = 0, dlout = 0;
        /* chorus (0.5.1: an ensemble): three taps of the line, ~7, 9.5 and 12 ms, each swept by the LFO a third of a
         * turn apart; the first left, the second right, the third in the middle: always stereo (WIDTH wider) */
        uint32_t ci = fx.cho_w & (CHO_LEN - 1u);    /* (FASE 1) masked once: the write and the tap */
        /* (4.0) in FLANGER the line carries the send plus the last output (0.6), the feedback of the comb */
        cho_buf[ci] = (int16_t)clamp((cho_in[i] >> 1) + (flg ? mulq15(fx.flg_fb, 19661) : 0), -32768, 32767);
        fx.cho_ph += cinc;
        fx.cd_cur += dcd; fx.cw_cur += dcw; fx.dm_cur += ddm;
        if (!cho && (fx_ph_g || fx_ph_d)) {           /* leaving the phaser: fade in from dry next time */
            fx_ph_g = fx_ph_d = 0;
            fx_ph_clear();
        }
        if (flg != (int32_t)fx.flg_on) {               /* the mode changed: the comb starts from silence */
            fx.flg_fb = 0;
            fx.flg_on = (uint8_t)flg;
        }
        if (cho) {
            int32_t sd = 0;
            ch = phz ? cho_phaser(cho_buf[ci], fx.cho_ph, pdep, &sd)
                 : flg ? cho_flanger(cho_buf, fx.cho_w, fx.cho_ph, famt, &fx.flg_fb)
                 : cho_ens(cho_buf, fx.cho_w, fx.cho_ph, fx.cd_cur, &sd);
            if (!phz) { fx_ph_g = fx_ph_d = 0; memset(fx.ph_s, 0, sizeof fx.ph_s); fx.ph_y = 0; }
            if (!flg)
                fx.flg_fb = 0;
            ch = (ch * cg) >> 15;                   /* (FASE 4/9) the dip */
            sd = (sd * cg) >> 15;
            y += ch;
            { int32_t a = ch < 0 ? -ch : ch; if (a > chpk) chpk = a; }
            sd = (sd * fx.cw_cur) >> 7;
            side += sd;
            cg += cgd;
        }
        fx.cho_w++;
        /* delay with a low-passed (COLR) and low-cut (HPF) feedback */
        if (fx.gr_on || (fx.dl_xf && fx.gr_old))
            dly_grain_adv();
        wm += dwm;
        x = fx.gr_on ? dly_grain(fx.dl_now) : dly_rd(fx.dl_now, wm);
        if (fx.dl_xf) {                                 /* (0.6.81) the old read point fading out */
            int32_t xo = fx.gr_old ? dly_grain(fx.dl_old) : dly_rd(fx.dl_old, wm);
            x += ((xo - x) * (int32_t)fx.dl_xf) >> DXF_LOG2;
            fx.dl_xf--;
        }
        if (png) {                                      /* (0.6.90) PING-PONG: the right, twice as far back */
            xr = dly_rd(fx.dl_now * 2u, wm);
            if (fx.dl_xf) {
                int32_t xo = dly_rd(fx.dl_old * 2u, wm);
                xr += ((xo - xr) * (int32_t)fx.dl_xf) >> DXF_LOG2;
            }
            wr = 2;
        } else if (wd || fx.dr_xf || fx.dr_now != fx.dl_now) {   /* (JIANT) the right echo later (0.6.81: on until it has
                                                         * faded back onto the left's, WIDE to 0 stepped; read before
                                                         * the line is written, as the left: at WIDE 0, the same sample) */
            xr = dly_rd(fx.dr_now, wm);
            if (fx.dr_xf) {
                int32_t xo = dly_rd(fx.dr_old, wm);
                xr += ((xo - xr) * (int32_t)fx.dr_xf) >> DXF_LOG2;
                fx.dr_xf--;
            }
            wr = 1;
        }
        fx.dly_lp = x;                                  /* (0.6.89: no fixed low-pass in the loop; the DC block's
                                                         * state 8 bits finer below: rounded coarse, it held a DC of up
                                                         * to 364 in the loop) */
        { int32_t ax = x < 0 ? -x : x; if (ax > fxg_dpk) fxg_dpk = ax; }   /* (the delay's own level: fx_gate) */
        if (wr == 2) {                                  /* (PING-PONG: the loop from the right tap; its level, too) */
            int32_t ax = xr < 0 ? -xr : xr; if (ax > fxg_dpk) fxg_dpk = ax;
            fx.dly_hp += (((xr * 256) - fx.dly_hp) * hk + 16384) >> 15;
        } else
            fx.dly_hp += (((x * 256) - fx.dly_hp) * hk + 16384) >> 15;
        {
            int32_t lf = (wr == 2 ? xr : x) - ((fx.dly_hp + 128) >> 8), w;
            if (dton) lf = tone_run(dtn, lf, &fx.dt1, &fx.dt2);
            {   /* (FASE ADICIONAL 3) the loop's level, for dly_loop_gain: fast up, slow down */
                int32_t ae = lf < 0 ? -lf : lf;
                fx.dly_env += (ae - fx.dly_env) >> (ae > fx.dly_env ? 2 : 9);
            }
            /* (FASE ADICIONAL 3) while a clear is running the loop is opened: the slices are wiped ahead of the
             * write pointer, and reading the old tail back into them would refill what was just cleared. */
            w = (dly_in[i] >> 1) + mulq15(clamp(lf, -32767, 32767),
                                          dly_flush_blk ? 0 : dly_loop_gain(wr == 2 ? fb2 : fb));
            dly_buf[fx.dly_w & (DLY_LEN - 1u)] = (int16_t)(dig ? clamp(w, -32767, 32767) : dly_sat(w));   /* (DIGITAL: clean, a clip
                                                         * at full scale only) */
        }
        if (wr == 2)
            xr = mulq15(clamp(xr, -65535, 65535),
                        dly_flush_blk ? 0 : dly_loop_gain(fb > 32767 ? 32767 : fb));   /* (the right: one repeat later, FEEDBK softer) */
        if (wr) {                                       /* mid and side */
            side += mulq15(x - xr, fx.dm_cur);
            x = (x + xr) >> 1;
        }
        fx.dly_w++;
        dlout = mulq15(x * 2, fx.dm_cur);
        y += dlout;
        wet[i] = y;
        { int32_t a = dlout < 0 ? -dlout : dlout; if (a > dlpk) dlpk = a; }
        if (side) {                                     /* (the side: left +, right -) */
            if (fxg_g < 32767)                          /* (0.6.14: gated as the rest, fx_gate) */
                side = mulq15(side, fxg_g);
            fx_sl[i] += side;
            fx_sr[i] -= side;
        }
    }
    if (fx.ct_fade == 1u)
        fx.ct_fade = 2u;                    /* (FASE 4/9) the bus is at zero: next block switches and comes back */
    else if (fx.ct_fade == 2u)
        fx.ct_fade = 0u;
    rt = (uint32_t)song.g[G_RTYPE] <= 4u ? song.g[G_RTYPE] : 0;
    rt = REV_LITE[sys_load % 3u][rt];                   /* (0.6.29) LOAD LITE: SHIMMER, CLOUD as ROOM, RESO as SPRING; ECO:
                                                         * all SPRING */
    if (rt != fx.rtype) {                               /* the model changed: the old one's block fades out, */
        int32_t *t = fx_tmp, g = 65536, d = 65536 / (int32_t)n;   /* its buffers are cleared, the new */
        for (i = 0; i < n; i++)                                     /* one starts from silence */
            t[i] = 0;
        rev_run(fx.rtype, rev_in, t, n);
        for (i = 0; i < n; i++, g -= d)
            wet[i] += mulq16(t[i], (uint32_t)g);
        rev_arm(rt);
        fx.rtype = (uint8_t)rt;
        fx_gate(wet, n);
        {
            int32_t pk = 0;
            for (i = 0; i < n; i++) {   /* the reverb's own contribution: the faded old model, not chorus/delay */
                int32_t a = t[i] < 0 ? -t[i] : t[i];
                if (a > pk) pk = a;
            }
            fx_vu[3] = chpk;
            fx_vu[4] = dlpk;
            fx_vu[5] = pk;
        }
        return;
    }
    if (rv_seen != rv_seq) {            /* (this round) a clear is owed: the new model has no clean lines yet.
                                         * Only its own part is missing -- the change block faded the old model to
                                         * 0 -- so the chorus and the delay stay, gated as every block, and the
                                         * reverb re-enters from silence once fx_rev_service has run. Nothing of
                                         * the clear itself is in this block: see fx_rev_service */
        fx_gate(wet, n);
        fx_vu[3] = chpk;
        fx_vu[4] = dlpk;
        fx_vu[5] = 0;
        return;
    }
    {
        int32_t rev_before[32];
        for (i = 0; i < n; i++)
            rev_before[i] = wet[i];
        rev_run(rt, rev_in, wet, n);
        fx_gate(wet, n);
        {
            int32_t pk = 0;
            for (i = 0; i < n; i++) {   /* reverb alone: the wet delta, not chorus/delay */
                int32_t d = wet[i] - rev_before[i];
                int32_t a = d < 0 ? -d : d;
                if (a > pk) pk = a;
            }
            fx_vu[3] = chpk;
            fx_vu[4] = dlpk;
            fx_vu[5] = pk;
        }
    }
}

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> level / pan / sends -> buses -> (the SLICER's bus) -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL];   /* (mix_l mix_r wet: above, clip_block) */
/* (JIANT 0.6.71) what the second core's parts add, summed into the above after it is done (mix_block) */
static struct { int32_t l[CTL], r[CTL], c[CTL], d[CTL], rv[CTL], sl[CTL], sr[CTL]; } c1_mix;
/* a part's level (Q12) over the block from l0 to l1, ducked: its start << 8, its step a sample in *dl (a block is
 * CTL: no divide) */
static __attribute__((noinline)) int32_t duck_ramp(int32_t l0, int32_t l1, int32_t *dl)
{
    int32_t a = ((l0 * (duck_g0 >> 3)) >> 12) * 256;
    *dl = ((((l1 * (duck_g1 >> 3)) >> 12) * 256) - a) >> CTL_LOG2;
    return a;
}
/* (JIANT 0.6.8, the crackles turning LEVEL / PAN) each part's LEVEL (Q12 << 8) and PAN (-64..63 << 8) as the mix has
 * them: a quarter of the way to the knob's a block (~3 ms), ramped across it, never a step */
static int32_t mp_lvl[NTRK], mp_pan[NTRK];
static uint8_t mp_seen[NTRK];                             /* the part's first block: at once (0.6.71: a byte a part,
                                                          * two cores write two parts at once) */
/* (JIANT 0.6.9) AUTO PAN: the part's PAN swung by an LFO of its own, DPTH up to the whole field either way, its RATE
 * FREE (the LFO's rates) or on the tempo (BEAT: 4 bars .. 1/32, in time with the bar while playing, as X-MOD), SIN TRI
 * SAW SQR or S&H; through mp_pan's glide (no step even on SQR / S&H). Per part: the phase and the S&H value */
static uint32_t ap_ph[NTRK], ap_free[NTRK];
static int16_t ap_sh[NTRK];
static uint32_t ap_rng = 0x2545F491u;
static const uint8_t AP_SIXT[8] = {128, 64, 32, 16, 8, 4, 2, 1};   /* a cycle in 1/32 notes: 4 BARS .. 1/32 (N_APDIV) */
static __attribute__((noinline)) int32_t autopan(const track_t *t, uint32_t ti, uint32_t n)   /* the offset, pan << 8 */
{
    const int16_t *p = t->p;
    uint32_t ph, old = ap_ph[ti], w = (uint32_t)clamp(p[P_APWAVE], 0, 4);
    int32_t v;
    if (p[P_APSYNC]) {                                    /* BEAT: from the transport's grid (free while stopped) */
        uint32_t len = beat_samples() * AP_SIXT[clamp(p[P_APRATE], 0, 7)] / 8u, pos;
        if (len < 64u)
            len = 64u;
        ap_free[ti] += n;
        pos = song.playing ? ms_clock : ap_free[ti];
        ph = (pos % len) * (0xFFFFFFFFu / len);
    } else {
        ph = old + LFO_INC[p[P_APRATE] & 127] * (n / CTL);   /* (the LFO's rates: once a block, as track_lfo_tick) */
    }
    ap_ph[ti] = ph;
    switch (w) {
    case 1: v = ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 98303 - (int32_t)(ph >> 15); break;   /* TRI */
    case 2: v = (int32_t)(ph >> 16) - 32768; break;                                                   /* SAW */
    case 3: v = ph < 0x80000000u ? 32767 : -32767; break;                                             /* SQR */
    case 4:                                                                                             /* S&H */
        if (ph < old) {                                   /* (a new cycle: a new place) */
            ap_rng = ap_rng * 1664525u + 1013904223u;
            ap_sh[ti] = (int16_t)((int32_t)(ap_rng >> 16) - 32768);
        }
        v = ap_sh[ti];
        break;
    default: v = osc_sine(ph); break;                                                                  /* SIN */
    }
    return ((v >> 7) * clamp(p[P_APDEP], 0, 127)) >> 1;   /* (+-256 x 127 / 2: +-64 << 8 at full depth) */
}

/* (JIANT 0.6.48) a DRUM part's IMAGE and SENDs (eng_drum.c dx_sl dx_sr dx_sb), after mix_part's loop put its sum in: what
 * each side gives up (at the part's LEVEL ramp lq and PAN gains gl gr, as that loop), each bus fed by its sounds; pm0 ..
 * pm1 the FX layer's mute over the block (perform.c perf_mute: 32768 open) */
static __attribute__((noinline)) void drum_mix(int32_t *ol, int32_t *or_, uint32_t n, int32_t lq, int32_t dl, int32_t gl,
                                               int32_t dgl, int32_t gr, int32_t dgr, int32_t pm0, int32_t pm1,
                                               int32_t *const sd[3])   /* (0.6.71: this core's sends) */
{
    uint32_t i, b, on = dx_xon;
    int32_t *sl = dx_sl, *sr = dx_sr, (*sb)[CTL] = dx_sb;   /* (1.2.1-GW, JIANT 0.7.8: this core's) */
    int32_t dpm = n ? div_by_n(pm1 - pm0, n) : 0, mute = pm0 != 32768 || pm1 != 32768;
    if (n > CTL)
        n = CTL;
    if (mute)                                           /* (the FX layer's mute: on what is taken and sent too) */
        for (i = 0; i < n; i++) {
            uint32_t g = (uint32_t)(pm0 + dpm * (int32_t)i) << 1;
            sl[i] = mulq16(sl[i], g);
            sr[i] = mulq16(sr[i], g);
            sb[0][i] = mulq16(sb[0][i], g);
            sb[1][i] = mulq16(sb[1][i], g);
            sb[2][i] = mulq16(sb[2][i], g);
        }
    if (on & 1u) {                                      /* what each side gives up, at the part's LEVEL and PAN */
        int32_t q = lq, l = gl, r = gr;
        for (i = 0; i < n; i++, q += dl, l += dgl, r += dgr) {
            ol[i] -= ((((sl[i] >> 2) * (q >> 8)) >> 10) * l) >> 12;
            or_[i] -= ((((sr[i] >> 2) * (q >> 8)) >> 10) * r) >> 12;
        }
    }
    for (b = 0; b < 3u; b++)                            /* each bus its sounds' */
        if ((on >> (b + 1u)) & 1u) {
            const int32_t *x = sb[b];
            int32_t *d = sd[b], q = lq;
            for (i = 0; i < n; i++, q += dl)
                d[i] += ((x[i] >> 2) * (q >> 8)) >> 10;
        }
}

/* one synth part into the dry mix and the sends; a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
static inline __attribute__((always_inline)) void mix_part(track_t *t, uint32_t n)   /* (0.6.78: inlined in both
                                                         * copies of mix_part_m, flash and RAM) */
{
    uint32_t i, c1 = MC_CPU() & 1u;                     /* (0.6.71) on the second core: its own buffers */
    int32_t *b = c1 ? c1_buf : part_buf;
    t->vu -= (t->vu + 31) >> 5;                         /* (v1.9) the meter envelope: 1/32 a block, ~23 ms */
    if ((uint32_t)(t - trk) >= trk_live) {              /* (0.6.18) TRACKS 4: asleep, nothing rendered. (0.6.19) Its
                                                         * voices first fade out over a block (voice_kill: they were
                                                         * cut at once, a click), its mute let go (perform.c) */
        uint32_t k, on = 0;
        for (k = 0; k < t->vn; k++)                    /* (FASE 2/9) the window: its tail is VDEAD */
            if (V(t, k).active) {
                if (V(t, k).stage != 4u)
                    voice_kill(&V(t, k));
                on = 1;
            }
        pf.mg[trk_index(t)] = 32768;
        if (!on) {
            mp_seen[trk_index(t)] = 0;
            t->peak = 0;
            return;
        }
    }
    /* (FASE 2/9) NOTHING SOUNDING, NOTHING TO RENDER. A part with no voice of its own, no DIST state to run out and
     * no fade in progress used to pay, every block: the matrix's scan and write-back into t->p, a 32-sample clear, the
     * window's voice scan, the engine's per-part block hook and the filter's decision -- all with nothing reading the
     * buffer or the modulated values. Six idle parts were a fifth of the work of a full scene (tests/load_test.c), and
     * on the unit that is CPU the audio half cannot lend to anything else. The LFO keeps ticking (its phase is heard
     * on the next note) and a modulation sequence keeps its clock (mod_silent); t->p is left as stored, its LEVEL and
     * PAN re-seated on the next sound as the silent path below already does. */
#ifndef FELUCCA_SILENT_SKIP
#define FELUCCA_SILENT_SKIP 1     /* 0: the measurement beside it (tests/load_test.c), not a shipped profile */
#endif
#if FELUCCA_SILENT_SKIP
    if (!t->tail && !t->xf_on && !t->xin) {
        uint32_t k, any = 0;
        for (k = 0; k < t->vn; k++)
            any |= V(t, k).active;
        if (!any) {
            int32_t g = clamp(t->p[P_MORPH], 0, 127) << 8, c = t->mo_cur;
            /* the matrix still runs for a part that has slots: its sources are resolved once a block (tests/mod_test
             * counts it) and a STEP source keeps its clock; with no slot the call returns after one scan. What is not
             * paid is the buffer, the voices and the filter's decision: nothing reads them. */
            if (mod_begin(t))
                mod_end(t);
            track_lfo_tick(t);
            if (ENGINES[t->engine]->block)              /* WHEEL's rotor keeps turning: its phase is heard when the
                                                         * next note starts (the golden renders caught this one) */
                ENGINES[t->engine]->block(t);
            t->mo_prev = (uint16_t)c;                   /* MORPH keeps slewing while silent: the next note must not
                                                         * start on the value it had before the knob moved */
            t->mo_cur = (uint16_t)(c + clamp(g - c, -(3 << 8), 3 << 8));
            mp_seen[trk_index(t)] = 0;
            t->peak = 0;
            return;
        }
    }
#endif
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
    if (track_render(t, b, n))
        t->tail = 16;                                   /* blocks of DIST state to run out after the last voice */
    else if (!t->tail || !t->p[P_DIST] || !--t->tail) {
        mp_seen[trk_index(t)] = 0;       /* (silent: the next sound at its LEVEL and PAN) */
        t->peak = 0;
        if (MOD.on)
            mod_end(t);
        return;
    }
    {
        uint32_t ti = trk_index(t);
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127] << 8, pan = t->p[P_PAN] * 256, l0, p0, lq, dl, gl, gr, dgl, dgr;
        /* (FASE 4/4 2026-12-25) MUTE IS A LEVEL, NOT A TRIGGER. `P_MUTE` used to gate the sequencer only (seq.c:97),
         * so muting a part whose notes were already on left it sounding at full level: five parts muted read 17 842
         * of 32 767 against 17 851 for all six (tests/mix_sum_test.c). The mixer already walks `mp_lvl` toward `lvl`
         * four steps at a time, so asking for level 0 silences the part THROUGH THAT RAMP -- no click, no new state,
         * and the sends follow because they are fed after this gain. Unmuting walks it back the same way. */
        if (t->p[P_MUTE])
            lvl = 0;
        if (t->p[P_APDEP] > 0)                          /* (0.6.9) AUTO PAN */
            pan = clamp(pan + autopan(t, ti, n), -(64 << 8), 63 << 8);
        if (!mp_seen[ti]) {
            mp_lvl[ti] = lvl;
            mp_pan[ti] = pan;
            mp_seen[ti] = 1;
        }
        l0 = mp_lvl[ti];
        p0 = mp_pan[ti];
        mp_lvl[ti] += (lvl - l0) >> 2;
        mp_pan[ti] += (pan - p0) >> 2;
        if (mp_lvl[ti] - lvl < 256 && lvl - mp_lvl[ti] < 256) mp_lvl[ti] = lvl;   /* (there: exactly) */
        if (mp_pan[ti] - pan < 64 && pan - mp_pan[ti] < 64) mp_pan[ti] = pan;
        lq = l0;
        dl = (mp_lvl[ti] - l0) >> CTL_LOG2;
        gl = 4096 - (p0 > 0 ? p0 >> 2 : 0);                 /* (pan << 8: x64 is >> 2) */
        gr = 4096 + (p0 < 0 ? p0 >> 2 : 0);
        dgl = ((4096 - (mp_pan[ti] > 0 ? mp_pan[ti] >> 2 : 0)) - gl) >> CTL_LOG2;
        dgr = ((4096 + (mp_pan[ti] < 0 ? mp_pan[ti] >> 2 : 0)) - gr) >> CTL_LOG2;
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
        int32_t xmax = c > d ? c : d, *ol = c1 ? c1_mix.l : mix_l, *or_ = c1 ? c1_mix.r : mix_r;
        int32_t *sc = c1 ? c1_mix.c : send_c, *sd = c1 ? c1_mix.d : send_d, *sr = c1 ? c1_mix.rv : send_r;
        if (slicer_routes((uint32_t)(t - trk))) {       /* (JIANT 0.6.3) into the SLICER's bus, not the dry mix */
            ol = c1 ? c1_mix.sl : sl_l;
            or_ = c1 ? c1_mix.sr : sl_r;
        }
        if (c | d | r)                                  /* (FASE 1) a dry part: no divide, no clamp */
            xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        if ((duck_g0 < 32767 || duck_g1 < 32767) && ENGINES[t->engine] != &ENG_DRUM)   /* DUCK: the kick's */
            lq = duck_ramp(l0 >> 8, mp_lvl[ti] >> 8, &dl);
        track_dist(t, b, n);
        int32_t pm0 = 32768, pm1 = 32768;               /* (0.6.48: drum_mix's; pf.mg counts only while muting) */
        if ((pf.mute >> (t - trk)) & 1u) {
            pm0 = pf.mg[ti];
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer */
            pm1 = pf.mg[ti];
        }
        if (dx_xon && ENGINES[t->engine] == &ENG_DRUM)  /* (0.6.48) IMAGE, SENDs: from the same ramps as below */
        {
            int32_t *const sx[3] = {sc, sd, sr};
            drum_mix(ol, or_, n, lq, dl, gl, dgl, gr, dgr, pm0, pm1, sx);
        }
        for (i = 0; i < n; i++, lq += dl, gl += dgl, gr += dgr) {
            int32_t x = ((b[i] >> 2) * (lq >> 8)) >> 10, a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
            if (a > pk)
                pk = a;
            if (c | d | r) {                            /* (FASE 1) a dry part pays nothing for the sends */
                int32_t xs = clamp_sym(x, xmax);        /* sends: mulq15 would overflow (FASE 2: xmax is
                                                         * symmetric, so the one-compare clamp is the same bound) */
                /* (FASE 2/6 2026-12-26) THE CLAMP ALONE DID NOT CLOSE IT. xmax is 65571 and a send can be 32767
                 * (Q15 full scale), so xs * c reached 2 148 401 757 -- past int32's 2 147 483 647 by 918 110, which
                 * is undefined in C and reached the UBSan run through this loop (dsp.c:13, mix_part). mulq15_wide is
                 * the same product split at 2^15, exact whenever the result fits and defined when it does not; the
                 * send factor is the bounded one, which is what it asks for. */
                if (c)
                    sc[i] += mulq15_wide(xs, c);
                if (d)
                    sd[i] += mulq15_wide(xs, d);
                if (r)
                    sr[i] += mulq15_wide(xs, r);
            }
            ol[i] += mulq12_wide(x, gl);           /* (FASE 2/6 2026-12-26) `(x * gl) >> 12` left int32 on a
                                                    * loud part (UBSan: 788 753 * 4 096): the split is the same
                                                    * product, and gl is the bounded Q12 ramp */
            or_[i] += mulq12_wide(x, gr);
        }
        t->peak = pk;
        if (pk > t->vu)                                 /* the attack is immediate: a hit shows at once */
            t->vu = pk;
    }
    if (MOD.on)
        mod_end(t);                                     /* the stored values back */
}

/* (JIANT 0.5.1) DRUM-X X-MOD's LFO, a block: its cycle RATE's bars or notes of the tempo, on the transport's grid while
 * it plays (ms_clock: in time with the bar), free while stopped; dx_mot_v (eng_drum.c) the MORPH offset, +-DPTH/2 */
static uint32_t dx_mot_free, dx_mot_cyc;
static int32_t dx_mot_sh;
static __attribute__((noinline)) void dx_mot_block(uint32_t n)
{
    static const uint8_t Q8[9] = {0, 64, 32, 16, 8, 4, 2, 1, 1};   /* the cycle in 1/16 notes x 4 .. (1/32: half) */
    uint32_t r = dx_mot[XM_RATE], len, pos, ph, cyc;
    int32_t w;
    dx_mot_free += n;
    if (!r || r > 8u || !dx_mot[XM_DPTH]) {
        dx_mot_v = 0;
        return;
    }
    len = beat_samples() * Q8[r] / 4u;                  /* (a quarter = 4 sixteenths) */
    if (r == 8u)
        len = beat_samples() / 8u;
    if (len < 64u)
        len = 64u;
    pos = song.playing ? ms_clock : dx_mot_free;
    cyc = pos / len;
    ph = (uint32_t)(((uint64_t)(pos % len) << 32) / len);
    switch (dx_mot[XM_SHPE]) {
    case 1: w = ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 98303 - (int32_t)(ph >> 15); break;   /* TRI */
    case 2: w = (int32_t)(ph >> 16) - 32768; break;                                                   /* SAW */
    case 3: w = 32767 - (int32_t)(ph >> 16); break;                                                   /* RAMP */
    case 4:                                                                                             /* S&H */
        if (cyc != dx_mot_cyc) {
            dx_mot_rng = dx_mot_rng * 1664525u + 1013904223u;
            dx_mot_sh = (int32_t)(dx_mot_rng >> 16) - 32768;
        }
        w = dx_mot_sh;
        break;
    default: w = osc_sine(ph); break;                                                                  /* SINE */
    }
    dx_mot_cyc = cyc;
    dx_mot_v = (w * dx_mot[XM_DPTH]) >> 16;             /* (+-DPTH / 2) */
}

/* the master with the FX layer's effects between its level and master_out (perform.c) */
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++) {
        mix_l[i] = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
        mix_r[i] = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
    }
    perf_block(mix_l, mix_r, n);
    mw_prep();                                        /* (FASE 3/6) the width's terms: once a block */
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

/* (JIANT 0.6.71) the second core (hal/fm1_multicore.h). Each block, while core 0 renders its parts, core 1 renders
 * some synth parts of its own into its own buffers (c1_buf, c1_mix; mod.c, fm6_core.c, voice.c keep theirs a core);
 * they are added in after it is done: the same sum, the same sound as one core. The DRUM parts go together, on one core
 * or the other (DRUM-X's kit and its IMAGE / SEND buffers are one for all; 0.6.71: always core 0). The parts go to
 * whichever core has less to do, by what each took the last blocks (0.6.73: measured; was their sounding voices and
 * engines, mc_split). A core 1 that misread, faulted or did not come back is held for good: its block of those parts is
 * dropped and core 0 renders every part from the next one. REC held at power-on: core 0 alone (mc_off). MENU > ABOUT
 * says which (mc_status) */
#if FELUCCA_DUAL_CORE
#define mc_run(f, a) fm1_mc_run(f, a)
#define mc_wait() fm1_mc_wait()
#define mc_live() (fm1_mc_on != 0)
#else
static int mc_run(void (*f)(uint32_t), uint32_t a)      /* (the host: at once, as core 1) */
{
    if (!mc_host)
        return 0;
    mc_host_cpu = 1;
    f(a);
    mc_host_cpu = 0;
    return 1;
}
static int mc_wait(void)                     /* (FASE 2) a test can make one job fail, as fm1_mc_wait's timeout */
{
    if (!mc_host_lost)
        return 0;
    mc_host_lost = 0;
    return -1;
}
#define mc_live() (mc_host != 0)
#endif
static volatile uint8_t mc_off;                          /* REC held at power-on: one core this session (main.c) */
/* (FASE 3) MENU > CPU MODE while it runs. To one core the switch is immediate and cannot glitch: the next block
 * reads mc_off and renders every part here (mix_block below), and the second core is then stopped from the main
 * loop (cpu_mode_step), once it is between jobs. To two cores the start is asked for here and performed in the
 * main loop too, never in the ISR, and only when nothing has barred the core: one that failed, or was given up
 * after a crash since power-on, stays down whatever the setting says (fm1_mc_barred). AUTO keeps the power-on
 * key as the session's opt-out, so it changes nothing while the unit is running. */
#define MC_WANT_STOP 2u
static uint8_t mc_want;                                  /* 0 none, 1 start it, MC_WANT_STOP stop it */
static void cpu_mode_apply(uint32_t mode)
{
#if FELUCCA_DUAL_CORE
    if (mode == 2u) {                                    /* SAFE SINGLE */
        mc_want = MC_WANT_STOP;
        mc_off = 1;                                      /* (the next block is already one core) */
        return;
    }
    if (mode == 1u && mc_off && !fm1_mc_barred()) {
        mc_want = 1;                                     /* DUAL CORE */
        return;
    }
    mc_want = 0;
#else
    (void)mode;
#endif
}
static void cpu_mode_step(void)                          /* once a frame, from main's loop */
{
#if FELUCCA_DUAL_CORE
    uint8_t w = mc_want;
    if (!w)
        return;
    mc_want = 0;
    if (w == MC_WANT_STOP) {
        fm1_core1_stop();
        return;
    }
    if (!mc_off || fm1_mc_barred())
        return;
    fm1_irq_off();
    fm1_guard_unlock_top();
    if (fm1_mc_start())
        mc_off = 0;                                      /* (its parts and the buses from the next block) */
    fm1_guard_lock_top();
    fm1_irq_on();
#endif
}
/* (P1 FASE 2/12 2026-12-29) LOSING CORE 1 WAS FOR EVER. fm1_mc_wait() gives the second core up after 8 ms -- or a
 * bad read, or a fault -- with fm1_mc_hold(), which stops it and clears fm1_mc_on, and nothing in the tree ever
 * called fm1_mc_start() again: one slow block (an autosave, a flash window, a preset that reloads a bank) moved every
 * part, the buses and the UI onto core 0 until the unit was switched off, twice the load on the same CPU, shedding and
 * a loop with no time. The watchdog could not see it: the main loop kept passing and kept feeding it. That is the
 * shape of a unit that gets slower and then stops without a crash page.
 *
 * This is the way back. It lives HERE, not in main.c, because `fx + slicer` has room and `core + unattributed` does
 * not (26 B), and it is called once per pass from the main loop -- never from the audio ISR: fm1_mc_start() waits up
 * to 20 ms for the second core to answer, which no block can afford. The retry is paced at 3 s, and it is only tried
 * while the core is held (`fm1_mc_on == 0`) and after a real loss (`fm1_mc_lost != 0`): a unit that never had a
 * second core keeps trying nothing, and `fm1_mc_barred()` (a soft reset that lost it twice) still refuses in
 * fm1_mc_start. On success the loss flag is cleared, so MENU > ABOUT says CORES 2 again and the next block hands the
 * parts back. */
#if FELUCCA_DUAL_CORE && !defined(FM1_MC_HOST)          /* (one core, or a host: nothing to revive) */
static uint32_t mc_retry_t;                              /* the last attempt, TIMER4 ticks */
void fm1_mc_revive(void)
{
    uint32_t t = fm1_ticks();
    if (fm1_mc_on || !fm1_mc_lost)
        return;
    if (t - mc_retry_t < 24u * 1000u * 3000u)            /* 3 s: unsigned, and far under the 179 s wrap */
        return;
    mc_retry_t = t;
    if (fm1_mc_start())
        fm1_mc_lost = 0;
}
#else
void fm1_mc_revive(void) { }
#endif

static volatile int8_t mc_cur = -1;                      /* the part core 1 is in (a job given up: its matrix put back) */
static uint8_t mc_mask_last;                             /* the parts core 1 had the last block (MENU > ABOUT, tests) */
static uint32_t mc_jobs;                                 /* (0.6.72) blocks core 1 rendered parts in (console status) */
static void mix_part_m(track_t *t, uint32_t n);         /* (below) */
#define MC_FX 0x80u                                       /* (0.6.75) mc_job: the buses too */
#define MC_PM ((1u << NPART) - 1u)                        /* (FASE 3) mc_job: one bit a part, six at most (was 0x1F
                                                           * with NPART 5: the sixth part could not be addressed) */
_Static_assert(NPART <= 6, "MC_PM holds one bit per part");
static void fx_run(uint32_t n);                          /* (below) */
static __attribute__((noinline)) void mc_job(uint32_t a)  /* core 1: the buses (MC_FX), the parts of mask a & MC_PM, a >> 8
                                                         * samples */
{
    uint32_t i, n = a >> 8;
    if (a & MC_FX)
        fx_run(n);
    if (a & MC_PM)                                   /* (FASE 4) only when a part adds into them: with no part the
                                                      * buffers are not joined, and clearing them was 896 B of
                                                      * stores on core 1 every block for nothing */
        for (i = 0; i < n; i++)
            c1_mix.l[i] = c1_mix.r[i] = c1_mix.c[i] = c1_mix.d[i] = c1_mix.rv[i] = c1_mix.sl[i] = c1_mix.sr[i] = 0;
    for (i = 0; i < NPART; i++)
        if ((a >> i) & 1u) {
            mc_cur = (int8_t)i;
            mix_part_m(&trk[i], n);
        }
    mc_cur = -1;
}
/* (FASE 4) mc_cost stays as the definition of the weight -- a part's voices by engine -- and as the mirror
 * tests/ui_test.c checks the split against; the block no longer calls it (mc_split below counts every part in one
 * pass over the pool). */
static uint32_t mc_cost(const track_t *t)
{
    /* (FASE 4) COUNTED OVER THE POOL, NOT OVER THE WINDOW. This walked NPART's NVOICE slots with the per-part
     * indirection (V(t, k) is vpool[t->vidx[k]], a dependent load each), 6 x 12 = 72 of them every block, twice
     * over inside mc_split -- and most of those slots are the inert one (a part's window is three or four wide).
     * vown[] already says who owns each of the 18 slots (voice.c, kept by the window's grant and lend), so the
     * same count comes from 18 slots with no indirection. Measured by tests/target_budget.py: BLOCK_PATH. */
    const engine_t *e = ENGINES[t->engine];
    uint32_t s, v = 0, w = e == &ENG_FM6 ? 4u : e == &ENG_LOFI || e == &ENG_NOISE ? 2u : 3u;
    uint8_t own = (uint8_t)((uint32_t)(t - trk) + 1u);
    for (s = 0; s < VDEAD; s++)
        v += (uint32_t)(vown[s] == own) & (uint32_t)(vpool[s].active != 0);
    return v ? 1u + v * w : 0u;
}
/* (0.6.73) what each part really took, measured as it renders (on either core: TIMER4, 24 MHz), smoothed over a few
 * blocks; the split goes by it, the voices only breaking ties and starting a part that was silent (the host has no
 * clock: the voices alone) */
#if FELUCCA_DUAL_CORE
#define MC_TICKS() fm1_mc_ticks()
#define MC_VW 24u                                        /* a voice-weight unit in ticks (~1 us) */
#else
#define MC_TICKS() 0u
#define MC_VW 1u
#endif
static uint32_t mc_tk[NTRK], mc_fx_tk;                  /* (and the buses': fx_run) */
static inline __attribute__((always_inline)) void mix_part_t(track_t *t, uint32_t n)   /* mix_part, timed */
{
    uint32_t t0 = MC_TICKS(), i = trk_index(t), d;
    mix_part(t, n);
    d = MC_TICKS() - t0;
    mc_tk[i] = d > mc_tk[i] ? mc_tk[i] + ((d - mc_tk[i]) >> 1) : mc_tk[i] - ((mc_tk[i] - d) >> 3);   /* (up fast) */
}
static void mix_part_m(track_t *t, uint32_t n) { mix_part_t(t, n); }   /* (core 1: from the flash) */
#if FELUCCA_HOTRAM                                       /* (0.6.78) core 0's copy, in RAM (app.ld .hot_text) */
static __attribute__((noinline)) void mix_part_m0(track_t *t, uint32_t n) { mix_part_t(t, n); }
#else
#define mix_part_m0 mix_part_m
#endif
/* the parts for core 1 this block (a bit each): whichever core has less to do takes the dearest left. The DRUM parts
 * go together, as one (DRUM-X's kit and its IMAGE / SEND buffers are one for all): on one core or the other */
static __attribute__((noinline)) uint32_t mc_split(uint32_t c1)   /* c1: what core 1 has already (0.6.75: the buses) */
{
    uint32_t i, j, c0 = 0, mask = 0, cost[NPART + 1], unit[NPART + 1], nu = 0, left = 0, vc[NPART] = {0};
    /* (FASE 4) THE PARTS' VOICES IN ONE PASS OVER THE POOL. mc_cost() walks a part's NVOICE window with the
     * per-part indirection (V(t, k) is vpool[t->vidx[k]]): 6 x 12 = 72 dependent loads, twice over inside this
     * function, every block, and most of those slots are the inert one. vown[] says who owns each of the 18 pool
     * slots (voice.c keeps it on every grant and lend), so one pass over 18 slots with no indirection gives every
     * part's count; the split then reads vc[]. Same numbers, the audio thread does less of them. */
    for (i = 0; i < VDEAD; i++)
        if (vown[i] && vpool[i].active)
            vc[vown[i] - 1u]++;
    cost[0] = unit[0] = 0;
    nu = 1;                                              /* (item 0: the DRUM parts) */
    for (i = 0; i < NPART && i < trk_live; i++) {
        const engine_t *e = ENGINES[trk[i].engine];
        uint32_t w = e == &ENG_FM6 ? 4u : e == &ENG_LOFI || e == &ENG_NOISE ? 2u : 3u;
        uint32_t v = vc[i] ? 1u + vc[i] * w : 0u, c = v ? mc_tk[i] + v * MC_VW : 0u;
        if (!c)
            continue;
        if (ENGINES[trk[i].engine] == &ENG_DRUM) {
            cost[0] += c;
            unit[0] |= 1u << i;
        } else {
            cost[nu] = c;
            unit[nu++] = 1u << i;
        }
    }
    for (i = 0; i < nu; i++)
        if (unit[i])
            left |= 1u << i;
    while (left) {
        for (j = nu, i = 0; i < nu; i++)
            if (((left >> i) & 1u) && (j == nu || cost[i] > cost[j]))
                j = i;
        left &= ~(1u << j);
        if (c1 < c0) {
            c1 += cost[j];
            mask |= unit[j];
        } else {
            c0 += cost[j];
        }
    }
    return mask;
}
/* (0.6.75) the buses, a block behind: on the sends of the block before (fxq_*), their return into fx_wet, their sides
 * into fx_sl / fx_sr; mix_block puts them in the mix. On core 1 while core 0 renders its parts (mc_job), else on core
 * 0 at the same place: the same sound either way (a block, 0.7 ms, later than before 0.6.75: inaudible) */
/* (0.6.76) out of range: the buses' return or side past FX_SANE, 2^20. The most they reach: ~45000 at any setting,
 * ~290000 with any word of their state (fx) wrong (their lines are 16-bit and clamped: nothing grows through the
 * feedback); core 1's known misread, 0x00200000 in a 32-bit load (a send, a sum, a spilled value), is 2^21. The bias +
 * OR: one bit test for the whole block */
#define FX_SANE (1u << 20)
static volatile uint8_t fx_bad;
static uint32_t fx_trips;                                /* (console status: fx_trips) */
static int fx_insane(uint32_t n)
{
    uint32_t i, m = 0;
    for (i = 0; i < n; i++)                             /* (fx_sr is -fx_sl) */
        m |= ((uint32_t)fx_wet[i] + FX_SANE) | ((uint32_t)fx_sl[i] + FX_SANE);
    return m >= 2u * FX_SANE;
}
/* (3.0) The delay's echo train, measured one block at a time from what the line really returns:
 * `fx_vu[4]` is the wet peak fx_buses has already taken, so this costs nothing per sample -- and it
 * lives here, in flash, called once a block, because the hot copy (fx_run0, RAM) has two kilobytes of
 * headroom for the whole section and a meter has no business eating them. A transient at the delay's
 * send arms the train (a second one within half a period is the same train: fast notes keep echoing),
 * each window lasts one TIME, and a window holds the loudest block that fell inside it. */
static __attribute__((noinline)) void fx_dly_train(uint32_t n)
{
    uint32_t dl = delay_samples(), k;
    int32_t pk = fx_vu[4];
    if (!dl)
        dl = 1u;
    if (fx_vu[1] > 400 && (!drp_on || (uint32_t)(fx.dly_w - drp_t0) > dl / 2u)) {
        /* (2.1) A new hit re-phases the train, it does not erase it. This used to clear drp_pk and
         * fx_dly_rep here, so a second note inside half a delay time wiped the repeats the first one
         * had already measured: a single note bounced and a phrase showed nothing, because the six bars
         * were reset before any of them could be read. The peaks keep their maxima now -- a repeat that
         * came back is still in the line when the next hit lands -- and only the window phase restarts,
         * so every new activity gets its own answer over the one that is fading. */
        drp_t0 = fx.dly_w;
        drp_gen = 0;
        drp_on = 1;
        drp_left = dl;
    }
    if (drp_on) {                                       /* the block's peak goes to the window that holds
                                                         * most of it: a block is 0.7 ms, so the worst
                                                         * case is a third of a millisecond of error, and a
                                                         * repeat is never read in two bars at once */
        if (drp_left < n && drp_left * 2u < n) {         /* most of this block is past the boundary */
            if (drp_gen >= 6u) {                        /* six repeats shown: the train is over */
                drp_on = 0;
                drp_gen = 0;
                drp_left = 0;
            } else {
                drp_gen++;
                drp_left = dl;
            }
        }
        if (drp_on && drp_gen >= 1u) {                  /* the hit's own window peaks nothing: it is repeat 0 */
            k = (uint32_t)drp_gen - 1u;
            if (pk > drp_pk[k])
                drp_pk[k] = pk;
            drp_left = drp_left > n ? drp_left - n : 0u;
            if (!drp_left) {
                if (drp_gen >= 6u) {                    /* six repeats shown: the train is over */
                    drp_on = 0;
                    drp_gen = 0;
                } else {
                    drp_gen++;
                    drp_left = dl;
                }
            }
        } else if (drp_on)
            drp_left = drp_left > n ? drp_left - n : 0u;
    }
    for (k = 0; k < 6; k++) {                           /* held while it rings, then the fade: a repeat */
        if (!drp_on && drp_pk[k] > 0)                   /* that has died reads as gone, not as lit */
            drp_pk[k] -= (drp_pk[k] >> 7) + 1;
        fx_dly_rep[k] = drp_pk[k];
    }
    fx_dly_gen = drp_on ? drp_gen : 0u;
    fx_dly_armed = drp_on ? 1u : 0u;                 /* the hit's window is armed too: the page lights at once */
    fx_dly_frac = (uint16_t)(((dl - (drp_left > dl ? dl : drp_left)) * 256u) / dl);
}
static inline __attribute__((always_inline)) void fx_run_t(uint32_t n)
{
    uint32_t i, t0 = MC_TICKS(), d;
    for (i = 0; i < n; i++)
        fx_sl[i] = fx_sr[i] = 0;
    fx_buses(fxq_c, fxq_d, fxq_r, fx_wet, n);
    if (fx_insane(n))
        fx_bad = 1;                                     /* (mix_block: fx_trip) */
    fx_dly_train(n);                                    /* (3.0) the echo train, one step a block */
    d = MC_TICKS() - t0;
    mc_fx_tk = d > mc_fx_tk ? mc_fx_tk + ((d - mc_fx_tk) >> 1) : mc_fx_tk - ((mc_fx_tk - d) >> 3);
}
static void fx_run(uint32_t n) { fx_run_t(n); }         /* (core 1: from the flash) */
#if FELUCCA_HOTRAM                                       /* (0.6.78) core 0's copy, in RAM */
static __attribute__((noinline)) void fx_run0(uint32_t n) { fx_run_t(n); }
#else
#define fx_run0 fx_run
#endif

static __attribute__((noinline)) void mc_join(uint32_t n)   /* core 1's parts into the mix */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        mix_l[i] += c1_mix.l[i];
        mix_r[i] += c1_mix.r[i];
        send_c[i] += c1_mix.c[i];
        send_d[i] += c1_mix.d[i];
        send_r[i] += c1_mix.rv[i];
        sl_l[i] += c1_mix.sl[i];
        sl_r[i] += c1_mix.sr[i];
    }
}
static __attribute__((noinline)) void mc_lost(void)    /* core 1 given up mid-job: a part's matrix values put back */
{
    int32_t k = mc_cur;
    if (k >= 0 && k < (int32_t)NPART && mod_c[1].on) {
        mod_c[0] = mod_c[1];
        mod_end(&trk[k]);
    }
    mc_cur = -1;
#if FELUCCA_DUAL_CORE
    fm1_mc_bar_set();                                    /* one core until power-off (hal/fm1_multicore.h) */
#else
    mc_host = 0;                                         /* (FASE 2) the host's fm1_mc_hold: the same switch to one
                                                          * core fx_trip makes, so the failure path is testable */
#endif
}

/* (0.6.76) the buses went out of range (fx_run): their block muted, every line and state of theirs silenced (one
 * long block, once), and core 1 given up as a wrong read if it ran them: a wrong word in a reverb's or the delay's
 * state could ring for seconds or grow through the feedback; no check word can catch that */
static __attribute__((noinline)) void fx_trip(uint32_t c1, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        fx_wet[i] = fx_sl[i] = fx_sr[i] = 0;
    memset(fxq_c, 0, sizeof fxq_c);
    memset(fxq_d, 0, sizeof fxq_d);
    memset(fxq_r, 0, sizeof fxq_r);
    /* (FASE 1) the memset below already clears the whole line: this loop cleared the same 65 536 halves first
     * (131 072 B of stores) inside the audio block, on the fault path that has the least time to spare. */
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rpre_buf, 0, sizeof rpre_buf);
    memset(cloud_buf, 0, sizeof cloud_buf);
    memset(fx.ph_s, 0, sizeof fx.ph_s);
    fx.ph_y = 0;
    rev_clear();
    fx.dt1 = fx.dt2 = fx.rt1 = fx.rt2 = 0;
    fx.dly_lp = fx.dly_hp = fx.rf_lp = fx.rpre_s = fx.cl_lp = fx.cl_half = 0;
    fx.cl_aa = fx.cl_aa2 = fx.cl_gq = 0;
    fx_bad = 0;
    fx_trips++;
    if (c1) {
#if FELUCCA_DUAL_CORE
        fm1_mc_lost = 1u;                                /* CORES 1 (BAD READ) */
        fm1_mc_hold();
#else
        mc_host = 0;
#endif
        mc_lost();
    }
}

static const char *mc_status(void)                      /* MENU > ABOUT's line */
{
#if FELUCCA_DUAL_CORE
    static const char *const LOST[4] = {"CORES 1 (SINCE A FAULT)", "CORES 1 (BAD READ)", "CORES 1 (NO ANSWER)",
                                        "CORES 1 (FAULT)"};
    if (fm1_mc_on)
        return "CORES 2";
    if (mc_off)
        return "CORES 1 (REC AT POWER-ON)";
    if (fm1_mc_lost)
        return LOST[fm1_mc_lost & 3u];
    return fm1_mc_barred() ? LOST[0] : "CORES 1 (NO START)";
#else
    return mc_host ? "CORES 2" : "CORES 1";
#endif
}

static __attribute__((noinline)) void mix_block(int32_t *out, uint32_t n)   /* (0.6.71: kept out of the ISR's
                                                                               * body, as before: target_budget.py) */
{
    uint32_t i, c1m = 0, c1j = 0;
    int perf;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = sl_l[i] = sl_r[i] = 0;
    {   /* (1.8) bank 2's F5 is CRUSH, not the MIDI randomizer */
        uint32_t midi = perf_kill ? 0u : (perf_held | perf_latched) & PF_MIDI;
        if (pfx_bank)
            midi &= ~PF_BIT(PF_RND);
        pfx_rec_held = midi;
        pfx_block(n, midi | scene_pfx);
    }
    events_block(n);
    if (song.playing)                                   /* (JIANT) the modulation sequences' clock (mod.c): the block's end on
                                                         * the transport's grid (through tempo changes, an external clock) */
        ms_clock = clk_pos == CLK_START ? ms_clock + n : clk_n * div_samples(2) + clk_pos + n;
    macro_master();                                     /* CLIP / PNCH with the matrix (mod.c) */
    dx_mot_block(n);                                    /* (0.5.1) DRUM-X X-MOD's LFO */
    master_begin();
    duck_block();
    perf = perf_begin(n);                               /* the FX hold layer at work (perform.c) */
    comb_assign();                                      /* (FASE 3) los rings del COMB, en core 0 y antes de repartir */
    if (!mc_off && mc_live()) {                         /* (0.6.71) core 1 at its parts meanwhile; (0.6.75) and the buses */
        c1m = mc_split(mc_fx_tk + 4u * MC_VW);
        if (mc_run(mc_job, c1m | MC_FX | n << 8))
            c1j = 1;
        else
            c1m = 0;
    }
    if (!c1j)
        fx_run0(n);                                     /* (0.6.75) the buses here: one core */
    for (i = 0; i < NPART; i++)
        if (!((c1m >> i) & 1u))
            mix_part_m0(&trk[i], n);
    if (c1j) {
        if (!mc_wait()) {
            if (c1m)
                mc_join(n);
            mc_jobs++;
        } else {
            mc_lost();                                  /* (its parts' block and the buses' dropped; one core from here) */
            for (i = 0; i < n; i++)
                fx_wet[i] = fx_sl[i] = fx_sr[i] = 0;
        }
    }
    if (fx_bad)
        fx_trip(c1j, n);
    mc_mask_last = (uint8_t)c1m;
    if (pfx_any)
        pfx_end();                                      /* (DEC- / DEC+ back) */
    if (perf)
        perf_pre(mix_l, mix_r, sl_l, sl_r, send_d, send_r, n);   /* (THROW: the SLICER's bus too) */
    for (i = 0; i < n; i++) {                           /* (0.6.75) the buses' return and sides (the block before's sends); */
        wet[i] = fx_wet[i];                             /* this block's sends for the next */
        mix_l[i] += fx_sl[i];
        mix_r[i] += fx_sr[i];
        fxq_c[i] = send_c[i];
        fxq_d[i] = send_d[i];
        fxq_r[i] = send_r[i];
    }
    if (slicer_fx())                                    /* (JIANT 0.6.3) FX ON: the returns through the SLICER */
        for (i = 0; i < n; i++) {
            sl_l[i] += wet[i];
            sl_r[i] += wet[i];
            wet[i] = 0;
        }
    slicer_bus(sl_l, sl_r, n);                          /* (its clock always; the bus when on) */
    if (slicer_on())
        for (i = 0; i < n; i++) {
            mix_l[i] += sl_l[i];
            mix_r[i] += sl_r[i];
        }
    if (clip_g)
        clip_block(n);
    if (master_eq.active || prof_eq.active) {
        /* A low shelf at +24 dB also boosts DC by ~16x. Remove it before the EQ, not after it, so a
         * DC offset in a preset cannot drive the leveler down and hide the whole mix. */
        for (i = 0; i < n; i++) {
            mix_l[i] = dc_block(mix_l[i], &eq_dc_l, &eq_dce_l);
            mix_r[i] = dc_block(mix_r[i], &eq_dc_r, &eq_dce_r);
        }
        if (master_eq.active)
            qg_biquad_process(&master_eq, mix_l, mix_r, n);
        if (prof_eq.active)
            qg_biquad_process(&prof_eq, mix_l, mix_r, n);
    }
    lev_block(n);                                       /* (JIANT 0.5) the leveler: the loudness held */
    {   /* (2.1) HOME's two mono meters: the left and the right peak of the mix the master is about to
         * take. Measured here, once, because both exits below need it -- the FX layer's path (perf ->
         * perf_master) returns before the loop at the end of this function, so a meter read there showed
         * zero whenever the layer was on: the reading was missing, the signal was not. Each channel its
         * own peak and its own envelope; nothing is copied from one channel onto the other. MASTER is
         * applied after this, so the meters read the mix, not the volume knob. */
        int32_t pkl = 0, pkr = 0, a;
        for (i = 0; i < n; i++) {
            a = mix_l[i] < 0 ? -mix_l[i] : mix_l[i];
            if (a > pkl) pkl = a;
            a = mix_r[i] < 0 ? -mix_r[i] : mix_r[i];
            if (a > pkr) pkr = a;
        }
        fx_vu[6] -= (fx_vu[6] + 31) >> 5;               /* the envelope the tracks' vu uses: immediate */
        fx_vu[7] -= (fx_vu[7] + 31) >> 5;               /* attack, ~23 ms release at the block rate */
        if (pkl > fx_vu[6]) fx_vu[6] = pkl;
        if (pkr > fx_vu[7]) fx_vu[7] = pkr;
    }
    if (perf) {
        perf_master(out, n);
        return;
    }
    mw_prep();                                        /* (FASE 3/6) the width's terms: once a block, as in perf_master */
    for (i = 0; i < n; i++) {
        int32_t l = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
        int32_t r = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}
