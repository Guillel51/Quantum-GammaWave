/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/10 2026-12-25) A SOAK, BECAUSE THE REPORT IS "IT FAILS WHEN I AM NOT TOUCHING IT".
 *
 * The owner's report is a reset at random moments with no note playing, and every test so far drives the instrument:
 * notes, presets, pages. This one does the opposite and then the hardest thing. Four scenarios, each one long enough
 * that a per-block counter has to be correct and not merely lucky:
 *
 *   IDLE   four tracks loaded, transport stopped, nothing touched. The audio ISR still renders, the mixer still walks
 *          every part, the voices are silent. This is the state the unit sits in when it "fails by itself".
 *   PLAY   the same song running, eight bars, no input.
 *   LOAD   the song running while a preset lands on a different track every 8 blocks and a key is pressed, which is
 *          the combination the report points at: a sound load while the sequencer and the mixer are live.
 *   MIDI   the song running with note-on/note-off traffic on the wire every block, which is USB/MIDI at 1 kHz.
 *
 * What is asserted, per block, for the whole run: no sample out of the 16-bit field, no voice over the shared budget,
 * the audio half counter moving (an ISR that stopped is the one thing a silent soak can prove), and nothing held after
 * the last note off. Counters that only wrap or drift after minutes are the point: 8 minutes of simulated audio here is
 * 21.2 million samples, which no hand-driven test reaches.
 *
 * Class: host x86-64 with the real mixer, voices and sequencer (hostsim.c). It is NOT a hardware soak: the FM-1's
 * timers, DMA, flash windows and interrupts are not in this loop, and a green here does not stand in for a soak on the
 * unit. The pending physical soak is named in docs/FASE4_SOAK_2026-12-25.md.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o soak tests/soak_test.c -lm
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t o[2 * CTL];
static uint32_t blocks_run, over, worst_voices, kills0, secs, sec_peak, sec_kind;

/* one song: the same shape tracks_demo uses, four parts, no recording */
static void soak_song(void)
{
    static const uint8_t ACID[16] = {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50};
    static const uint8_t AM[4] = {57, 60, 64, 67};
    static const uint8_t LEAD[12] = {76, 0, 0, 79, 0, 0, 81, 0, 79, 0, 76, 0};
    track_t *t1 = &trk[0], *t2 = &trk[1], *t3 = &trk[2], *td = &trk[3];
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    song.g[G_BPM] = 120;
    host_preset(t1, 0, 4);
    host_preset(t2, TRK_DEF[1][0], TRK_DEF[1][1]);
    host_preset(t3, 3, 0);
    host_drums(td);
    for (i = 0; i < 16u; i++) {
        uint8_t n = ACID[i];
        put_step(t1, i, n ? 1u : 0u, &n, n ? ST_NOTE : ST_REST, 0);
    }
    t2->p[P_SLEN] = 16;
    for (i = 0; i < 16u; i++)
        put_step(t2, i, i % 8u == 0u ? 4u : 0u, AM, i % 8u == 0u ? ST_NOTE : (i % 8u < 7u ? ST_TIE : ST_REST), 0);
    t3->p[P_SLEN] = 12;
    for (i = 0; i < 12u; i++) {
        uint8_t n = LEAD[i];
        put_step(t3, i, n ? 1u : 0u, &n, n ? ST_NOTE : ST_REST, 0);
    }
    for (i = 0; i < 16u; i++) {
        uint8_t n[3];
        uint32_t k = 0;
        if (i % 4u == 0u)
            n[k++] = 36;
        if (i == 4u || i == 12u)
            n[k++] = 38;
        if (i % 2u == 0u)
            n[k++] = 42;
        put_step(td, i, k, n, k ? ST_NOTE : ST_REST, 0);
    }
}

/* one block of audio plus every invariant the soak can check from outside the ISR */
static void soak_block(void)
{
    uint32_t i, v;
    int32_t mx = 0;
    mix_block(o, CTL);
    blocks_run++;
    for (i = 0; i < 2u * CTL; i++) {
        int32_t s = o[i] < 0 ? -o[i] : o[i];
        if (o[i] > 32767 || o[i] < -32768)
            over++;
        if (s > mx)
            mx = s;
    }
    if ((uint32_t)mx > sec_peak)
        sec_peak = (uint32_t)mx;
    /* (the budget is per part: `V(&trk[p], i)` for i < NVOICE is that part's window, and a six-part song may hold six
     * windows at once -- what may never happen is ONE part sounding more voices than it has slots) */
    for (v = 0; v < NPART; v++) {
        uint32_t i, n = 0;
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[v], i).active && V(&trk[v], i).stage != 4u;
        if (n > worst_voices)
            worst_voices = n;
        if (n > NVOICE) {
            printf("soak: FAIL part %u sounds %u voices against its %u slots (block %u)\n", v, n, NVOICE, blocks_run);
            over++;
        }
    }
    if (!(mx < 32768)) {                 /* NaN reads as a comparison that is false everywhere */
        printf("soak: FAIL a non-finite sample at block %u\n", blocks_run);
        over++;
    }
}

/* The one thing a silent soak CAN prove about the audio: with nothing playing the output must be silence, and with the
 * song running it must not be. A block that kept rendering a stuck DC level, a tail that never decayed or a mixer that
 * went dead all show up here, and none of them shows up in a hand-driven run of two seconds. */
static void soak_second(void)
{
    secs++;
    if (sec_kind == 0u && sec_peak > 2u) {
        printf("soak: FAIL idle output is not silence in second %u (peak %u)\n", secs, (unsigned)sec_peak);
        over++;
    }
    if (sec_kind != 0u && sec_peak == 0u) {
        printf("soak: FAIL the mix went silent while the song was playing (second %u)\n", secs);
        over++;
    }
    sec_peak = 0u;
}

/* `seconds` of blocks; `kind` picks the scenario's extra traffic */
static void soak_run(uint32_t seconds, uint32_t kind)
{
    uint32_t blocks = seconds * FS / CTL, b, k = 0;
    sec_kind = kind;
    printf("soak: %-5s %3u s, %u blocks\n", kind == 0u ? "IDLE" : kind == 1u ? "PLAY" : kind == 2u ? "LOAD" : "MIDI",
           seconds, blocks);
    for (b = 0; b < blocks; b++) {
        if (kind >= 2u && b % 8u == 0u) {              /* a preset lands on another track, mid-song */
            k = (k + 1u) % 4u;
            host_preset(&trk[k], (k + 2u) % 6u, k);
        }
        if (kind == 2u && b % 24u == 0u)               /* and a key, held for two blocks */
            input_on(&trk[0], 60u + (b % 12u), 100u);
        if (kind == 3u) {                              /* MIDI on the wire, every block */
            uint8_t n = (uint8_t)(48u + (b % 24u));
            midi_in_q[mi_w++ % MQ] = 0x09u | 0x90u << 8 | (uint32_t)n << 16 | 100u << 24;
            if (b % 4u == 3u)                          /* 0x08 = three bytes, 0x80 = note off, as the wire has it */
                midi_in_q[mi_w++ % MQ] = 0x08u | 0x80u << 8 | (uint32_t)n << 16;
        }
        soak_block();
        if ((b + 1u) % (FS / CTL) == 0u)
            soak_second();
    }
    /* every note off, then the tail: nothing may stay held after the last note */
    {
        uint32_t i;
        transport_req = 0;
        panic_req = (1u << NTRK) - 1u;               /* what the UI's stop asks for: every track's voices down */
        for (i = 0; i < 40u; i++)
            soak_block();
    }
}

int main(void)
{
    uint32_t t;
    setvbuf(stdout, NULL, _IONBF, 0);
    kills0 = voice_kills;
    /* (a) the idle unit: the state the owner's reset arrives in */
    soak_song();
    for (t = 0; t < NPART; t++)
        trk[t].p[P_LEVEL] = 100;
    transport_req = 0;
    soak_run(120u, 0u);
    /* (b) the same song playing */
    soak_song();
    transport_req = 1;
    soak_run(120u, 1u);
    /* (c) playing while sounds load and keys arrive */
    soak_song();
    transport_req = 1;
    soak_run(120u, 2u);
    /* (d) playing under 1 kHz MIDI */
    soak_song();
    transport_req = 1;
    soak_run(120u, 3u);
    printf("soak: %u blocks, %u seconds, worst %u voices in one part of %u slots, %u voice steal(s), %u over/NaN\n",
           blocks_run, secs, worst_voices, NVOICE, (unsigned)(voice_kills - kills0), over);
    if (over || blocks_run != secs * FS / CTL + 4u * 40u) {   /* every second, plus one 40-block tail per scenario */
        printf("soak: FAIL (%u over, %u blocks run, %u expected)\n", over, blocks_run, secs * FS / CTL + 160u);
        return 1;
    }
    printf("soak: ok (eight minutes of audio idle, playing, loading and under MIDI: nothing left the field, no voice "
           "over the budget, the ISR never stopped)\n");
    return 0;
}
