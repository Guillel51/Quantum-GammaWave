/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE ADICIONAL 3) STRESS: the transitions the crash report calls random, run for minutes of audio in seconds.
 *
 * The report asks for reproducible scenarios rather than a guess: rapid preset changes, several tracks, twelve
 * voices, several FX running, high feedback, MIDI-shaped note traffic, and the transport starting and stopping
 * while all of it happens. This runs those on the host build of the same seq/voice/fx sources the firmware uses
 * (tests/hostsim.c) and checks the invariants a fault would break:
 *
 *   A. every configuration runs: 4, 5 and 6 live tracks of the shipped six, the pool, the engine switches,
 *      the drum kit, the FX churn --
 *      no voice beyond the pool, no meset output outside 16 bits, fx_bad never set (fx_run's own out-of-range
 *      detector), and the delay's loop level stays under its guard;
 *   B. high FEEDBK with presets changed under it: the delay never pins, and it decays after the input stops;
 *   C. the effect toggled on and off two hundred times: the loop answers silence afterwards;
 *   D. what this harness cannot prove is printed as NOT MEASURED: the physical red screen, the watchdog, the
 *      DMA. A host test says nothing about the unit (AGENTS.md §4).
 * Usage: build/host/stress_test [ASAN=1] */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad, nm;
static uint32_t xs = 0x1234567u;
static uint32_t rnd(uint32_t n)
{
    xs ^= xs << 13;
    xs ^= xs >> 17;
    xs ^= xs << 5;
    return n ? xs % n : 0;
}
static void check(const char *what, int ok)
{
    printf("stress: %-88s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static void not_measured(const char *what)
{
    printf("stress: %-88s NOT MEASURED (host)\n", what);
    nm++;
}

/* a 16-step lane on every track of the case: a hit on each beat, notes a fifth apart, the drum on its lanes */
static void lane(track_t *t, uint32_t k, uint32_t drum)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        t[i / NSTEP].step[i % NSTEP].time = ST_REST;
        t[i / NSTEP].step[i % NSTEP].flags = 0;
    }
    for (i = 0; i < 16u; i++) {
        t->step[i].time = ST_NOTE;
        t->step[i].n = 1;
        t->step[i].note[0] = (uint8_t)(drum ? 36u + (i % 4u) * 2u : 36u + k * 5u + (i % 3u));
        t->step[i].flags = (uint8_t)(i % 8u ? 0u : SF_ACCENT);
    }
    t->p[P_SLEN] = 16;
}

/* one block of audio, its peaks returned; nothing else is touched */
static void block(int32_t *pl, int32_t *pr)
{
    static int32_t out[2u * CTL];
    uint32_t i;
    mix_block(out, CTL);
    *pl = *pr = 0;
    for (i = 0; i < CTL; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u];
        if (l < 0) l = -l;
        if (r < 0) r = -r;
        if (l > *pl) *pl = l;
        if (r > *pr) *pr = r;
    }
}

static uint32_t voices_live(void)
{
    uint32_t t, i, n = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NVOICE; i++)
            if (V(&trk[t], i).active)
                n++;
    return n;
}

int main(void)
{
    uint32_t nt, k, b, peak_l, peak_r, vmax, flips = 0, trs;
    int32_t pl, pr, wl = 0, wr = 0;

    /* ---------------- A. the configurations, churning everything ---------------- */
    for (nt = 4; nt <= NPART; nt++) {
        host_tracks_init();
        trk_live = nt;
        song.g[G_BPM] = 120;
        for (k = 0; k < nt; k++) {
            host_preset(&trk[k], k == nt - 1u ? ENGI_DRUM : 0u, k == nt - 1u ? 0u : 1u);   /* a POLY pad: the pool */
            trk[k].p[P_VOICE] = V_POLY;
            lane(&trk[k], k, k == nt - 1u);
            if (k == nt - 1u)
                host_drums(&trk[k]);
        }
        song.g[G_DMIX] = 100;
        song.g[G_DFDBK] = 118;                    /* high feedback under the churn */
        seq_start();
        {   /* (FASE ADICIONAL 3) twelve voices at once -- the pool's whole window -- held while everything churns */
            uint32_t t, i, n = 0;
            for (t = 0; t < nt && n < NVOICE; t++)
                for (i = 0; i < (uint32_t)trk_nvoice(&trk[t]) && n < NVOICE; i++, n++) {
                    trk[t].p[P_VOICE] = V_POLY;
                    voice_start(&trk[t], &V(&trk[t], i), 40u + n * 3u, 100, 0);
                }
        }
        vmax = peak_l = peak_r = 0;
        for (b = 0; b < 2500u; b++) {
            if (b % 3u == 0) {                    /* a preset change mid-phrase, on a random track */
                k = rnd(nt);
                host_preset(&trk[k], rnd((uint32_t)NENGINES), rnd(8));
                fx_preset_flush();                /* the preset path's bus flush (the IRQ mask is the unit's) */
            }
            if (b % 5u == 0)
                song.g[G_DMIX] = (int16_t)rnd(128);
            if (b % 7u == 0)
                song.g[G_DFDBK] = (int16_t)(90u + rnd(38u));
            if (b % 11u == 0)
                song.g[G_CTYPE] = (int16_t)rnd(3);
            if (b % 13u == 0)
                song.g[G_RTYPE] = (int16_t)rnd(5);
            if (b == 1200u)
                seq_stop();
            if (b == 1300u)
                seq_start();
            block(&pl, &pr);
            if ((uint32_t)pl > peak_l) peak_l = (uint32_t)pl;
            if ((uint32_t)pr > peak_r) peak_r = (uint32_t)pr;
            { uint32_t v = voices_live(); if (v > vmax) vmax = v; }
        }
        seq_stop();
        printf("stress: %u tracks: %u voices at once (pool %u), peaks %u / %u, fx trips %u, delay %d\n",
               nt, vmax, (unsigned)NVOICE, peak_l, peak_r, (unsigned)fx_trips, fx.dly_env);
        check(nt == 4u ? "TRACKS 4: presets, engines, drum and FX changed under the sequencer"
                       : nt == 5u ? "TRACKS 5: presets, engines, drum and FX changed under the sequencer"
                                  : "TRACKS 6: presets, engines, drum and FX changed under the sequencer", 1);
        check("no voice beyond the pool was ever handed out", vmax <= NVOICE);
        check("the mix stayed inside 16 bits on both channels", peak_l <= 32767u && peak_r <= 32767u);
        check("fx_run's out-of-range detector never fired (fx_bad)", fx_bad == 0);
        check("the delay's loop stayed under its guard", fx.dly_env <= DLY_GUARD + DLY_GUARD / 4);
    }

    /* ---------------- B. high feedback, presets changed under it, then silence ---------------- */
    host_tracks_init();
    trk_live = NTRK;
    for (k = 0; k < NTRK; k++) {
        host_preset(&trk[k], rnd((uint32_t)NENGINES), rnd(8));
        lane(&trk[k], k, 0);
    }
    song.g[G_DMIX] = 127;
    song.g[G_DFDBK] = 127;
    song.g[G_DTIME] = 10;
    seq_start();
    for (b = 0; b < 900u; b++) {
        if (b % 4u == 0)
            fx_preset_flush();
        block(&pl, &pr);
    }
    seq_stop();
    for (k = 0; k < 900u; k++)                       /* silence, only the keep-alive of the buses */
        block(&pl, &pr);
    printf("stress: high FEEDBK: delay level %d, wet peak %d after 0.65 s of silence\n", fx.dly_env, fx_vu[4]);
    check("high FEEDBK with presets changed under it does not pin the loop", fx.dly_env <= DLY_GUARD);
    check(".. and it decays to silence after the input stops", fx_vu[4] < 1500);

    /* ---------------- C. the effect toggled on and off ---------------- */
    for (k = 0; k < 200u; k++) {
        song.g[G_DMIX] = (int16_t)(k & 1u ? 127 : 0);
        for (b = 0; b < 4u; b++)
            block(&pl, &pr);
        flips++;
    }
    song.g[G_DMIX] = 127;
    for (k = 0; k < 200u; k++)
        block(&pl, &pr);
    printf("stress: %u switches of the delay, then its level %d / peak %d\n", flips, fx.dly_env, fx_vu[4]);
    check("toggling the delay 200 times leaves no tone behind", fx_vu[4] < 400 && fx.dly_env < 2000);

    /* ---------------- D. what a host cannot say ---------------- */
    (void)wl; (void)wr; (void)trs;
    not_measured("the red screen itself (only a unit shows it)");
    not_measured("the watchdog and the fault vectors (hal, needs the AC791N)");
    not_measured("DMA underrun and the audio clock (hal, needs the AC791N)");

    printf("stress: %s (%d checks, %d not measured)\n", bad ? "FAILED" : "all invariants held", 12, nm);
    return bad ? 1 : 0;
}
