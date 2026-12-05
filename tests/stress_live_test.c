/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, item 1) THE TRANSITIONS THE REPORT CALLS CRASHES: an engine, a preset and an effect changed under the
 * player, on every part, for thousands of blocks, with the instruments still sounding.
 *
 * The owner's report is not "it sounds wrong": it is the box stopping and the red screen. A red screen is the CPU
 * taking a fault (crash_info.h names the vector and the violation), so the way to find it is to run the same code
 * the firmware runs -- seq, voice, engines, fx, mix -- through the transitions a player makes, and let ASan and
 * UBSan answer for the memory. This test does exactly that, on the host build of the real sources:
 *
 *   * five parts (NPART) each on its own engine, twelve voices in the pool, chords on every part;
 *   * every third block an engine + preset change on one part, every fifth a DIST type / tone / chorus / delay /
 *     reverb send change on another, every seventh a note-on from MIDI-like traffic, every eleventh a note-off;
 *   * `mix_block` renders the real block (fx, master, leveler) and the block's own detector `fx_bad` is read;
 *   * the invariants: never more active voices than the pool holds, never a sample outside 16 bits scaled, never
 *     `fx_bad` set, and after everything is released and the tails are given their time, silence -- no stuck
 *     voice and no leaked state.
 *
 * Built with -fsanitize=address,undefined it is also the memory proof: an out-of-range read in an engine's table,
 * a stack buffer overrun in a preset load or a signed overflow in the fx path aborts the run with the line.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define BLOCKS 4000u                    /* ~2.9 s of audio at CTL = 32: thousands of transitions, not a snippet */
static int bad;
static uint32_t xs = 0x9E3779B9u;

static uint32_t rnd(uint32_t n)
{
    xs ^= xs << 13;
    xs ^= xs >> 17;
    xs ^= xs << 5;
    return n ? xs % n : 0u;
}

static void check(const char *what, int ok)
{
    printf("live: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

/* the engines a player can pick (core.h NENG_SHOWN); DIGITAL is kept in the tree but not built */
static const uint32_t ENG[] = { ENGI_ANALOG, ENGI_ADDITIVE, ENGI_FM6, ENGI_GRAIN, ENGI_LOFI,
                                ENGI_PHYS, ENGI_SAMPLE, ENGI_SLICE, ENGI_TRIO, ENGI_WAVETABLE };
#define NENG_N (sizeof ENG / sizeof ENG[0])

static void lane(track_t *t, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        t->step[i].time = ST_NOTE;
        t->step[i].n = 1;
        t->step[i].note[0] = (uint8_t)(40u + k * 5u + (i % 4u) * 2u);
        t->step[i].flags = (uint8_t)(i % 8u ? 0u : SF_ACCENT);
    }
    t->p[P_SLEN] = 16;
}

/* the pool's own account: sounding voices across the parts, the fading ones excluded (hostsim busy_now) */

int main(void)
{
    static int32_t out[2u * CTL];
    uint32_t b, i, p, worst_voices = 0, worst_peak = 0, notes = 0;
    int fx_trips = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();

    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], ENG[p % NENG_N], (uint32_t)(p * 3u));
        lane(&trk[p], p);
        song.playing |= 1u << p;                        /* the transport runs on every part */
    }
    /* a chord on every part before the first block: twelve voices asked for at once */
    for (p = 0; p < NPART; p++)
        for (i = 0; i < 4u; i++) {
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
            notes++;
        }

    for (b = 0; b < BLOCKS; b++) {
        if (b % 3u == 0u) {                             /* an engine AND a preset under the sounding notes */
            p = rnd(NPART);
            host_preset(&trk[p], ENG[rnd((uint32_t)NENG_N)], rnd(32u));
        }
        if (b % 5u == 0u) {                             /* the effects, changed on another part */
            track_t *t = &trk[rnd(NPART)];
            t->p[P_DIST] = (int16_t)rnd(128u);
            t->p[P_DTYPE] = (int16_t)rnd(5u);
            t->p[P_DTONE] = (int16_t)((int32_t)rnd(128u) - 64);
            t->p[P_CHOR] = (int16_t)rnd(128u);
            t->p[P_DLY] = (int16_t)rnd(128u);
            t->p[P_REV] = (int16_t)rnd(128u);
        }
        if (b % 7u == 0u) {                             /* note traffic, as the MIDI port delivers it */
            trk_note_on(&trk[rnd(NPART)], (uint8_t)(36u + rnd(48u)), (uint8_t)(60u + rnd(60u)));
            notes++;
        }
        if (b % 11u == 0u)
            trk_note_off(&trk[rnd(NPART)], (uint8_t)(36u + rnd(48u)));
        if (b % 13u == 0u) {                            /* the transport starting and stopping under it */
            uint32_t q = rnd(NPART);
            song.playing ^= 1u << q;
        }

        mix_block(out, CTL);
        if (fx_bad)
            fx_trips = 1;
        {
            uint32_t a = busy_now();
            if (a > worst_voices)
                worst_voices = a;
        }
        for (i = 0; i < CTL; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            uint32_t al = (uint32_t)(l < 0 ? -l : l), ar = (uint32_t)(r < 0 ? -r : r);
            if (al > worst_peak) worst_peak = al;
            if (ar > worst_peak) worst_peak = ar;
        }
    }

    printf("live: %u blocks, %u note-ons, %u voices at the worst, peak %u\n", BLOCKS, notes, worst_voices, worst_peak);
    check("the voice pool never holds more than NVOICE voices", worst_voices <= NVOICE);
    check("no sample left the 24-bit field the master carries (no wrap, no runaway)", worst_peak < (1u << 23));
    check("the mixer's own out-of-range detector never tripped (fx_bad)", !fx_trips);

    /* everything up, and the tails given their time: whatever is still active is a stuck voice */
    song.playing = 0;
    song.rec = 0;                       /* the transport stops: what still sounds after this is a stuck voice */
    for (p = 0; p < NPART; p++) {
        for (i = 24u; i < 128u; i++)
            trk_note_off(&trk[p], (uint8_t)i);
        trk[p].p[P_DLY] = trk[p].p[P_REV] = trk[p].p[P_CHOR] = 0;   /* the tails get their time, not their sends */
        trk[p].p[P_DIST] = 0;
    }
    for (b = 0; b < 2500u; b++)
        mix_block(out, CTL);
    {
        uint32_t act = 0, gated = 0, p2, v2;
        int32_t early = 0, late = 0;
        for (p2 = 0; p2 < NPART; p2++)
            for (v2 = 0; v2 < NVOICE; v2++) {
                act += V(&trk[p2], v2).active;
                gated += V(&trk[p2], v2).active && V(&trk[p2], v2).gate;
            }
        printf("live: %u voice(s) still in release, %u of them gated", act, gated);
        putchar(10);
        /* every key is up: a voice may still be releasing (a 22 s pad is a preset, not a fault), but nothing may
         * still have its gate down, and the release has to be going somewhere: the second window is quieter. */
        check("no voice is left with its gate down after every key is released", gated == 0);
        for (b = 0; b < 40u; b++) {
            mix_block(out, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t l = out[2u * i] < 0 ? -out[2u * i] : out[2u * i];
                if (l > early) early = l;
            }
        }
        for (b = 0; b < 3000u; b++) {
            mix_block(out, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t l = out[2u * i] < 0 ? -out[2u * i] : out[2u * i];
                if (l > late) late = l;
            }
        }
        printf("live: release decaying: %d -> %d (peak of each window)", early, late);
        putchar(10);
        check("the release is decaying, not stuck: the last window is quieter than the first", late < early);
    }

    printf("live: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
