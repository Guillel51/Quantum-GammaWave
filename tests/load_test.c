/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE WHOLE INSTRUMENT UNDER LOAD (FASE 2/9): five parts playing at once, twelve voices, five different engines,
 * the sends and their buses, the master EQ, the modulation matrix and the LFO, an ARP step and the sequencer,
 * knobs and presets changing while it sounds, a release and a steal in the same block -- and each part's own
 * output checked apart from the mix.
 *
 * This is the reference load the phase asks for, and the test that says the numbers are not just "the counter
 * reads twelve": every part is soloed and its block must carry signal; the buses must ring with every part
 * silent (the sends really feed them); no block may clip, fall silent while the scene plays or miss the audio
 * deadline (host clock: it is not the unit's timing, tests/target_budget.py is the static one, and no number
 * here is a measurement on hardware).
 *
 * What is measured, per block of the scene: the time (p50, p95, p99, worst), the peak, blocks at the rail,
 * blocks silent, voices given up, notes refused. The golden renders are not touched: tests/golden.txt is the
 * other test's, and this one renders its own scene.
 *
 *   tests/load_test
 *
 * Class: host x86-64, the real sources through hostsim.c.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("load: %-72s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t gated_part(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += V(t, i).active && V(t, i).gate && V(t, i).stage != 4u;
    return n;
}
static uint32_t gated_all(void)
{
    uint32_t p, n = 0;
    for (p = 0; p < NPART; p++)
        n += gated_part(&trk[p]);
    return n;
}

static int32_t out[2 * CTL];
static int32_t peak_of(const int32_t *b, uint32_t n)
{
    uint32_t i;
    int32_t pk = 0;
    for (i = 0; i < 2u * n; i++) {
        int32_t a = b[i] < 0 ? -b[i] : b[i];
        if (a > pk) pk = a;
    }
    return pk;
}
static double rms_of(const int32_t *b, uint32_t n)
{
    uint32_t i;
    double s = 0.0;
    for (i = 0; i < 2u * n; i++)
        s += (double)b[i] * (double)b[i];
    return sqrt(s / (double)(2u * n));
}

/* (FASE 2) the instrument as the phase describes it: five parts, five engines, sends on four of them, the
 * master's EQ and the matrix alive, the transport running an ARP step on T5 and a plain step on T4. */
static void load_scene(uint32_t with_eq)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    voices_boot();
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], p, 0);                 /* five different engines: 0 .. 4 */
        trk[p].p[P_VOICE] = V_POLY;
        trk[p].p[P_LEVEL] = 96;
        trk[p].p[P_MUTE] = 0;
        trk[p].p[P_PAN] = (int16_t)((int32_t)p * 20 - 50);
        if (p < 4u) {                               /* FX in four parts: the three sends */
            trk[p].p[P_CHOR] = 40;
            trk[p].p[P_DLY] = 35;
            trk[p].p[P_REV] = 30;
        }
        trk[p].p[P_LRATE] = 40 + p * 6u;            /* a free LFO each, and the filter riding on it */
        trk[p].p[P_LD_FLT] = 30;
    }
    /* the matrix: T1 LFO -> CUT, T2 ENV -> REV (a per-block send on top of the knob) */
    trk[0].p[P_M1SRC] = MS_LFO; trk[0].p[P_M1DST] = MD_CUT; trk[0].p[P_M1AMT] = 40;
    trk[1].p[P_M1SRC] = MS_ENV; trk[1].p[P_M1DST] = MD_REV; trk[1].p[P_M1AMT] = 30;
    /* the master's EQ: a low shelf, so master_eq.active is 1 and its two biquads run in the mix */
    song.g[G_EQMODE] = with_eq ? 3 : 0;
    song.g[G_EQFREQ] = 40;
    song.g[G_EQGAIN] = with_eq ? 18 : 0;
    song.master_q12 = 4096;
    /* T5: an ARP step over a held triad -- T4: a plain sequencer step, so the transport's own path runs too */
    trk[4].step[0] = (step_t){ .note = {60, 64, 67}, .n = 3, .time = ST_NOTE, .vel = 104, .hit = 0 };
    trk[4].step[0].comp = CP_ARPN;
    trk[4].step[0].carg = CP_ARG(0u, 2u, 0u);
    trk[3].step[0] = (step_t){ .note = {48}, .n = 1, .time = ST_NOTE, .vel = 110, .hit = 0x01 };
    song.g[G_BPM] = 120;
    song.playing = 1;
    trk_live = NTRK;
    trk_hush = 0;
    load_tight = 0;
    sys_load = LOAD_FULL;
    voice_ucap = 0;
    voice_kills = 0;
    voice_denied = 0;
    voice_stats_reset();
    asleep_hit = 0;
}

static void two_notes(uint32_t p)                       /* (FASE 1) 3+3+2+2+2: twelve over five parts */
{
    uint32_t k, n = p < 2u ? 3u : 2u;
    for (k = 0; k < n; k++) trk_note_on(&trk[p], (uint8_t)(40u + p * 5u + 12u * k), k ? 96u : 104u);
}

int main(void)
{
    uint32_t p, b, n = 1500, i, voices;
    uint64_t t0, dt, sum = 0, v[1500];
    uint64_t deadline = (uint64_t)CTL * 1000000ull / FS * 1000ull;
    uint32_t late = 0, rail = 0, silent = 0, pkmax = 0, kills0, denies0;
    double rms[NPART];
    int32_t pk;

    setvbuf(stdout, NULL, _IONBF, 0);
    load_scene(1);
    for (p = 0; p < NPART; p++) {
        two_notes(p);
    }
    for (i = 0; i < 8u; i++)
        mix_block(out, CTL);                        /* the attack, the LFO and the transport settled */

    voices = gated_all();
    kills0 = voice_kills;
    denies0 = voice_denied;
    printf("load: five parts, five engines, %u gated, master EQ %d, FX on 4 parts, ARP+SEQ running\n",
           voices, master_eq.active);
    check("five parts hold twelve gated voices at once (3+3+2+2+2)", voices == 12u);
    check("the five parts really carry five different engines",
          trk[0].engine != trk[1].engine && trk[1].engine != trk[2].engine && trk[2].engine != trk[3].engine &&
          trk[3].engine != trk[4].engine &&
          trk[0].engine != trk[2].engine && trk[0].engine != trk[3].engine && trk[0].engine != trk[4].engine &&
          trk[1].engine != trk[3].engine && trk[1].engine != trk[4].engine &&
          trk[2].engine != trk[4].engine);
    check("the master EQ's biquads are in the mix, not bypassed", master_eq.active == 1);

    /* ---- the scene, block by block: knobs and presets moving while it plays --------------------------- */
    for (b = 0; b < n; b++) {
        if (b % 64u == 0u) {                        /* a knob under load: the filter, the level, the pan */
            trk[2].p[P_FCUT] = (int16_t)(40 + (b / 64u) % 80u);
            trk[3].p[P_LEVEL] = (int16_t)(80 + (b / 64u) % 40u);
            trk[1].p[P_PAN] = (int16_t)(((int32_t)(b / 64u) % 9) * 12 - 48);
        }
        if (b == 400u || b == 1000u) {              /* a preset change under a held twelve-voice chord */
            uint32_t e = trk[3].engine, np = ENGINES[e]->npresets;
            host_preset(&trk[3], e, np ? ((uint32_t)trk[3].preset + 1u) % np : 0u);
        }
        if (b == 700u) {                            /* a release and a steal settling together */
            for (p = 0; p < NPART; p += 2u)
                trk_note_off(&trk[p], 40u + p * 5u);
            trk_note_on(&trk[0], 84u, 110u);
            trk_note_on(&trk[2], 86u, 110u);
            trk_note_on(&trk[4], 88u, 110u);
        }
        t0 = now_ns();
        mix_block(out, CTL);
        dt = now_ns() - t0;
        v[b] = dt;
        sum += dt;
        if (dt > deadline) late++;
        pk = peak_of(out, CTL);             /* (3.3.4) peak_of walks the stereo buffer: n is frames, not samples */
        if (pk >= 32767) rail++;
        if (!pk) silent++;
        if ((uint32_t)pk > pkmax) pkmax = (uint32_t)pk;
    }
    for (i = 0; i < n; i++)
        for (b = i + 1; b < n; b++)
            if (v[b] < v[i]) { uint64_t t = v[i]; v[i] = v[b]; v[b] = t; }
    printf("load: %u blocks  p50 %.1f us  p95 %.1f us  p99 %.1f us  worst %.1f us  deadline %.1f us  late %u\n",
           n, (double)v[n / 2u] / 1000.0, (double)v[n * 95u / 100u] / 1000.0, (double)v[n * 99u / 100u] / 1000.0,
           (double)v[n - 1u] / 1000.0, (double)deadline / 1000.0, late);
    printf("load: peak %u  at the rail %u blocks  silent %u blocks  steals +%u  refused +%u  gated now %u\n",
           pkmax, rail, silent, voice_kills - kills0, voice_denied - denies0, gated_all());
    check("the mix does not clip on the rail", rail == 0u);
    check("no block is silent while the scene is playing", silent == 0u);
    check("the twelve keep sounding after the knobs, the presets and the steals", gated_all() == 12u);
    check("a note over the budget is taken, not refused", voice_denied == 0u);
    check("the scene fits the audio deadline on the host clock (p99)", v[n * 99u / 100u] <= deadline);
    (void)sum;

    /* ---- each part on its own: every one must be carrying signal ------------------------------------- */
    for (p = 0; p < NPART; p++) {
        uint32_t k;
        for (k = 0; k < NPART; k++)
            trk[k].p[P_MUTE] = k != p;
        for (i = 0; i < 4u; i++)                    /* the FX returns of the others still ring for a block */
            mix_block(out, CTL);
        rms[p] = rms_of(out, CTL);
        printf("load: solo T%u  rms %7.1f  peak %6d\n", p + 1u, rms[p], peak_of(out, CTL));
    }
    check("every one of the five parts carries signal on its own output",
          rms[0] > 100.0 && rms[1] > 100.0 && rms[2] > 100.0 && rms[3] > 100.0 && rms[4] > 100.0);

    /* ---- the buses: with every part muted the returns must still ring (the sends feed them) ----------- */
    for (p = 0; p < NPART; p++)
        trk[p].p[P_MUTE] = 1;
    for (i = 0; i < 3u; i++)
        mix_block(out, CTL);
    pk = peak_of(out, CTL);                 /* (3.3.4) frames, not samples: the helper already doubles */
    printf("load: buses with every part muted  peak %d\n", pk);
    check("the sends still feed the FX buses with every part silent", pk > 200);
    for (p = 0; p < NPART; p++)
        trk[p].p[P_MUTE] = 0;

    /* ---- the same scene without the master EQ: what the EQ's two biquads cost, measured in this run ---- */
    {
        uint64_t best_on = v[0], best_off = ~(uint64_t)0, s_on = 0, s_off = 0, t;
        uint32_t m = 400u;
        for (i = 0; i < m; i++) {
            t0 = now_ns();
            mix_block(out, CTL);
            t = now_ns() - t0;
            s_on += t;
            if (t < best_on) best_on = t;
        }
        load_scene(0);
        for (p = 0; p < NPART; p++)
            two_notes(p);
        for (i = 0; i < 40u; i++)
            mix_block(out, CTL);
        for (i = 0; i < m; i++) {
            t0 = now_ns();
            mix_block(out, CTL);
            t = now_ns() - t0;
            s_off += t;
            if (t < best_off) best_off = t;
        }
        printf("load: full scene  EQ on %.1f us/block  EQ off %.1f us/block (means; host clock)\n",
               (double)s_on / (double)m / 1000.0, (double)s_off / (double)m / 1000.0);
        check("the scene with the EQ in it still fits the deadline", (double)s_on / (double)m <= (double)deadline);
        check("the EQ off still sounds (the comparison is not an empty scene)", gated_all() == 12u);
    }

    printf("load: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
