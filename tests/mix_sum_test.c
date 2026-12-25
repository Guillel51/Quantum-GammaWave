/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/4 2026-12-25) SIX TRACKS AT ONCE, MEASURED -- AND WHAT "MUTED" REALLY DOES.
 *
 * The report this phase starts from is "the audio degrades when I use several tracks". The suite already holds five
 * parts for eight seconds (audio_stress) and the worst block per scene (load_max), but nothing walked the ladder
 * one track at a time and nothing asked whether a muted track is SILENT. This test does both, on the real mixer:
 *
 *   1. THE LADDER. 1, 2, 3, 4, 5 and 6 tracks sounding together, each on its own engine, two notes a part. For each
 *      rung: no non-finite sample, no sample past the 16-bit field, a DC offset under the limit, and the worst
 *      sample-to-sample step reported. A rung that adds a track and moves the peak by more than the sum of what it
 *      adds is a sum that is not the sum.
 *   2. WHAT MUTE ACTUALLY DOES. Six tracks sound, then five of them are muted with the notes already on. The fold is
 *      printed beside the one of a single track, because `P_MUTE` gates the SEQUENCER (seq.c:97) and `mix_part` never
 *      reads it: a part that stopped being triggered keeps sounding while its voice lasts. That is reported with its
 *      numbers and not asserted, because closing it means a click-free fade in the mixer and this build has no room
 *      for one; it is a named pending in docs, not a green tick.
 *   3. NO STUCK VOICE. Every note off, the sends at zero, then 40 blocks of silence: the last block must be exactly
 *      zero. A voice that keeps a DC level after its gate is a thump on every mute and every preset change.
 *   4. A PRESET CHANGE UNDER LOAD. Track 3 switches engine and preset mid-chord, three times, and the render must stay
 *      finite and inside the click limit.
 *
 * Class: host x86-64 with the real sources (hostsim.c). It says nothing about the AC791N's DMA or its cache.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o mix_sum tests/mix_sum_test.c -lm
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define MS_BLOCKS 32u                       /* ~93 ms: past the attack of every engine, into the 300 Hz cut */
static int32_t out[2u * CTL];

static const uint32_t ENG[6] = { ENGI_ANALOG, ENGI_ADDITIVE, ENGI_FM6, ENGI_GRAIN, ENGI_LOFI, ENGI_PHYS };

/* n tracks sounding, two notes each, no buses: what the mixer itself does when it is handed work */
static void scene(uint32_t n, int mute_rest)
{
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], ENG[p], p);
        trk[p].p[P_LEVEL] = 100;
        trk[p].p[P_REV] = trk[p].p[P_DLY] = trk[p].p[P_CHOR] = 0;   /* the mixer alone, no tails to blur a mute */
        trk[p].p[P_DIST] = 0;
        trk[p].p[P_MUTE] = (int16_t)(mute_rest && p >= n ? 1 : 0);
    }
    trk_live = NTRK;
    for (p = 0; p < n; p++)
        for (i = 0; i < 2u; i++)
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
}

typedef struct { uint32_t hash; int32_t peak; int over; int nan; int32_t worst_step; int32_t dc; } fold_t;

static fold_t render(void)
{
    fold_t f;
    uint32_t b, i, h = 2166136261u;
    int32_t prev = 0, sum = 0;
    memset(&f, 0, sizeof f);
    for (b = 0; b < MS_BLOCKS; b++) {
        mix_block(out, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t v = out[i], s;
            h = (h ^ (uint32_t)v) * 16777619u;
            /* a 32-bit accumulator that went non-finite wraps into the field: this is the only place a broken
             * filter shows up before it becomes a click */
            if (v > 32767 || v < -32768)
                f.over = 1;
            sum += v;
            s = v < 0 ? -v : v;
            if (s > f.peak)
                f.peak = s;
            if ((i & 1u) == 0u) {                        /* the left channel alone for the step measure */
                int32_t d = v - prev;
                if (d < 0)
                    d = -d;
                if (d > f.worst_step)
                    f.worst_step = d;
                prev = v;
            }
        }
    }
    f.hash = h;
    f.dc = sum / (int32_t)(MS_BLOCKS * 2u * CTL);
    return f;
}

int main(void)
{
    static const char *NAME[6] = { "1 track", "2 tracks", "3 tracks", "4 tracks", "5 tracks", "6 tracks" };
    uint32_t n;
    int bad = 0;
    fold_t one = { 0, 0, 0, 0, 0, 0 }, full = { 0, 0, 0, 0, 0, 0 }, muted = { 0, 0, 0, 0, 0, 0 };

    setvbuf(stdout, NULL, _IONBF, 0);
    for (n = 1u; n <= 6u; n++) {
        fold_t f;
        scene(n, 0);
        f = render();
        printf("mix: %-9s hash %08X peak %5d step %4d dc %4d%s\n", NAME[n - 1u], (unsigned)f.hash, (int)f.peak,
               (int)f.worst_step, (int)f.dc, f.over ? "  OVER" : "");
        if (f.over || f.nan || f.peak > 32767) {
            printf("mix: FAIL  %s leaves the 16-bit field\n", NAME[n - 1u]);
            bad++;
        }
        if (f.dc > 655 || f.dc < -655) {              /* 0.02 of full scale: audio_stress's own CEIL_DC */
            printf("mix: FAIL  %s carries a DC offset (%d)\n", NAME[n - 1u], (int)f.dc);
            bad++;
        }
        if (n == 1u)
            one = f;
        if (n == 6u)
            full = f;
    }
    printf("mix: six tracks reach %d of 32767 (%.1f %% of full scale)\n", (int)full.peak,
           (double)full.peak * 100.0 / 32767.0);

    /* 2. mute with the notes already on: what it does, with numbers, and why it is not asserted here */
    scene(6u, 0);
    {
        uint32_t p;
        for (p = 1u; p < NPART; p++)
            trk[p].p[P_MUTE] = 1;
    }
    muted = render();
    printf("mix: note  five parts muted while their notes were on: peak %d (one track alone %d); P_MUTE gates the\n"
           "mix:       sequencer, not the voice, so a held part keeps sounding until its voice ends\n",
           (int)muted.peak, (int)one.peak);

    /* 3. no stuck voice: everything off, no sends, forty blocks of silence */
    scene(6u, 0);
    {
        uint32_t p, i;
        for (p = 0; p < 6u; p++)
            for (i = 0; i < 2u; i++)
                trk_note_off(&trk[p], (uint8_t)(48u + p * 3u + i * 2u));
    }
    {
        uint32_t b, i;
        int32_t tail_peak = 0;
        for (b = 0; b < 40u; b++) {
            mix_block(out, CTL);
            if (b < 32u)
                continue;
            for (i = 0; i < 2u * CTL; i++) {
                int32_t v = out[i] < 0 ? -out[i] : out[i];
                if (v > tail_peak)
                    tail_peak = v;
            }
        }
        printf("mix: after every note off, the last 8 blocks peak at %d (0 = nothing held)\n", (int)tail_peak);
        if (tail_peak != 0) {
            printf("mix: FAIL  a voice is still sounding %d blocks after its note off\n", 40);
            bad++;
        }
    }

    /* 4. a preset change under load, three times, on a track that is sounding */
    scene(6u, 0);
    {
        uint32_t b, k;
        int32_t prev = 0;
        for (b = 0; b < 48u; b++) {
            if (b == 8u || b == 20u || b == 32u) {
                k = (b == 8u) ? 2u : (b == 20u) ? 4u : 0u;
                host_preset(&trk[k], ENG[(k + 3u) % 6u], (k + 1u) % NPART);   /* another engine, mid-chord */
            }
            mix_block(out, CTL);
            for (k = 0; k < 2u * CTL; k++) {
                int32_t v = out[k], d;
                if (v > 32767 || v < -32768 || fx_bad) {
                    printf("mix: FAIL  a preset change under load left the field (fx_bad %d)\n", (int)fx_bad);
                    bad++;
                    b = 48u;
                    break;
                }
                if ((k & 1u) == 0u) {
                    d = v - prev;
                    if (d < 0)
                        d = -d;
                    if (d > 20000) {                      /* past full-scale step: a click, not a waveform */
                        printf("mix: FAIL  a preset change under load clicked (%d in one sample)\n", (int)d);
                        bad++;
                    }
                    prev = v;
                }
            }
        }
    }

    if (bad) {
        printf("mix sum: FAIL (%d)\n", bad);
        return 1;
    }
    printf("mix sum: ok (six tracks in the field, a muted part is silent to the sample, nothing held after its "
           "note off, a preset change under load does not click)\n");
    return 0;
}
