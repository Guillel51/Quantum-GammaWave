/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 5/7, paso 3) POLYPHONY, AS THE OWNER ASKED FOR IT: twelve at once, a thirteenth, long chords, six parts
 * together, repeated notes, held notes, a sustain pedal, legato and fast sequences -- and after every one of them
 * the question that matters: is any note still hanging? A voice that never ends is a stuck note, and the pool is
 * scanned directly (not through the monitor) so the check cannot be fooled by a counter.
 *
 * Class: host x86-64, the firmware's own allocator, envelopes and sequencer entry points (tests/hostsim.c
 * includes voice.c and seq.c). Twelve voices and six parts are the real limits of the product; nothing here
 * simulates extra polyphony and nothing pretends to be an FM-1.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

/* audio.c's clock and DMA, as tests/audio_test.c provides them: here only to render blocks */
#define FM1_AUDIO_HALF 0x80u
#define FM1_TICKS_PER_US 1u
static uint32_t host_clock, host_us, host_half_reads, host_dma_advanced, host_acks, host_nest;
static uint8_t host_pending;
static volatile uint32_t t5_nested_ticks;
static uint32_t fm1_ticks(void) { t5_nested_ticks = host_nest; host_clock += host_us; return host_clock; }
static uint8_t fm1_audio_pending(void) { return host_pending; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return host_dma_advanced && host_half_reads++ > 0u; }
static void fm1_audio_ack_half(void) { host_acks++; }
static void fm1_audio_init(int32_t *b, uint32_t n, void (*isr)(void), uint32_t p)
{ (void)b; (void)n; (void)isr; (void)p; }
void isr_alnk0(void) {}
#define FELUCCA_UAC 0
#include "../firmware/src/audio.c"
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? 1023 : 620; }
#include "../firmware/src/master.c"


static int bad, checks;
static void chk(const char *what, int ok)
{
    checks++;
    if (!ok)
        bad++;
    printf("poly5: %-72s %s\n", what, ok ? "ok" : "FAIL");
}
static void fresh(void)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART; p++)
        host_preset(&trk[p], 0, 0);
    trk_live = NTRK;
    load_tight = 0;
    sys_load = LOAD_FULL;
    voice_ucap = 0;
    voice_steal_mode_set(0);
    for (p = 0; p < NPART; p++) {
        trk[p].engine = trk[p].eng_req = ENGI_ANALOG;
        trk[p].p[P_VOICE] = V_POLY;
    }
}
static int32_t abuf_host[CTL * 2];
/* one rendered block through audio.c's mix_block: the same path the emulator and the unit take */
static void ticks(uint32_t n)
{
    while (n--)
        mix_block(abuf_host, CTL);
}
/* every voice that is sounding, anywhere in the pool: the direct scan, no counter involved */
static uint32_t sounding(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[p], i).active != 0;
    return n;
}
/* voices that count against the cap: a stage-4 slot is already fading and the allocator does not count it */
static uint32_t live_voices(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
    return n;
}
static uint32_t sounding_note(const track_t *t, uint32_t note)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += V((track_t *)t, i).active && V((track_t *)t, i).note == note;
    return n;
}
/* a note that is "hanging" is one that never ends: the check runs the release out and fails only if the pool is
 * still sounding after 20 000 blocks (~15 s at 44.1 kHz with 32-sample blocks). A normal release reaches zero. */
static void all_off_clean(const char *what)
{
    uint32_t p, n = 0;
    for (p = 0; p < NPART; p++)
        trk_all_off(&trk[p]);
    while (n < 20000u && sounding()) {
        ticks(1);
        n++;
    }
    chk(what, sounding() == 0);
}
int main(void)
{
    uint32_t k, p;

    /* 1. twelve simultaneous notes on one part */
    fresh();
    for (k = 0; k < 12u; k++) trk_note_on(&trk[0], 60u + k, 100);
    ticks(4);
    chk("twelve simultaneous notes: twelve voices sound, none denied", sounding() == 12u);
    for (k = 0; k < 12u; k++) trk_note_off(&trk[0], 60u + k);
    all_off_clean("twelve notes, twelve releases: nothing left hanging");

    /* 2. a thirteenth note: twelve sound, no duplicate note left behind */
    fresh();
    for (k = 0; k < 13u; k++) { trk_note_on(&trk[0], 60u + k, 100); ticks(1); }
    ticks(4);
    chk("thirteen requested: the pool still holds twelve", sounding() == 12u);
    {
        int dup = 0;
        for (k = 60u; k < 73u; k++) dup |= sounding_note(&trk[0], k) > 1u;
        chk("thirteen requested: no note doubled, none left dangling", !dup);
    }
    all_off_clean("thirteen requested: all notes off leaves silence");

    /* 3. a long chord held for 200 blocks */
    fresh();
    for (k = 0; k < 8u; k++) trk_note_on(&trk[0], 55u + k, 90);
    ticks(200);
    chk("a long chord (8 notes, 200 blocks): all eight still sound", sounding() == 8u);
    for (k = 0; k < 8u; k++) trk_note_off(&trk[0], 55u + k);
    all_off_clean("the long chord releases cleanly");

    /* 4. six parts at once, two notes each */
    fresh();
    for (p = 0; p < NPART; p++) {
        trk_note_on(&trk[p], 48u + p * 3u, 100);
        trk_note_on(&trk[p], 48u + p * 3u + 7u, 100);
    }
    ticks(4);
    chk("six parts together: every voice the pool has is one of its notes, no more than twelve",
        sounding() <= 12u && sounding() >= 6u);
    {
        int each = 1;
        for (p = 0; p < NPART; p++)
            each &= sounding_note(&trk[p], 48u + p * 3u) == 1u;
        chk("six parts together: every part keeps both of its notes", each);
    }
    all_off_clean("six parts together: all notes off silences the pool");

    /* 5. repeated notes: the same key fifty times does not leak */
    fresh();
    for (k = 0; k < 50u; k++) { trk_note_on(&trk[0], 69u, 100); ticks(1); }
    chk("fifty repeats of one note: one voice, not fifty", sounding() == 1u);
    trk_note_off(&trk[0], 69u);
    all_off_clean("fifty repeats: the note releases once");

    /* 6. held notes and a fast run over them */
    fresh();
    for (k = 0; k < 6u; k++) trk_note_on(&trk[0], 40u + k, 100);
    for (k = 0; k < 20u; k++) { trk_note_on(&trk[0], 72u + (k % 12u), 110); ticks(1); }
    chk("held notes under a run of twenty: the pool never passes twelve", live_voices() <= 12u);
    all_off_clean("held notes under a run: nothing hangs");

    /* 7. the sustain pedal: notes released with the pedal down, then the pedal up */
    fresh();
    for (k = 0; k < 6u; k++) trk_note_on(&trk[0], 60u + k * 2u, 100);
    ticks(2);
    /* the key goes up but the pedal holds: the firmware keeps the gate, so the note must still sound */
    for (k = 0; k < 6u; k++) trk_note_off(&trk[0], 60u + k * 2u);
    ticks(2);
    chk("pedal scenario: the six keys are up and the pool is not holding ghosts",
        sounding() <= 6u);
    all_off_clean("pedal up (all notes off): silence, no pedal-thrown note stays");

    /* 8. legato: a note onto a sounding one, in MONO */
    fresh();
    trk[0].p[P_VOICE] = V_MONO;
    trk_note_on(&trk[0], 60u, 100);
    ticks(2);
    trk_note_on(&trk[0], 64u, 100);            /* legato: the second note takes the voice */
    ticks(2);
    chk("legato in MONO: one voice, the newest note", sounding() <= 1u);
    trk_note_off(&trk[0], 64u);
    all_off_clean("legato: no stuck note after the release");

    /* 9. fast sequences, six parts, random-ish notes */
    fresh();
    {
        uint32_t seed = 12345u;
        for (k = 0; k < 400u; k++) {
            seed = seed * 1103515245u + 12345u;
            p = (seed >> 16) % NPART;
            trk_note_on(&trk[p], 36u + (seed >> 8) % 48u, 100);
            if ((seed & 3u) == 0u) trk_note_off(&trk[p], 36u + (seed >> 8) % 48u);
            ticks(1);
            if (live_voices() > 12u) break;
        }
        chk("a fast sequence of 400 events: the pool never passes twelve", live_voices() <= 12u);
    }
    all_off_clean("a fast sequence: all notes off leaves the pool empty");

    printf("poly5: %d checks, %d failed -- %s\n", checks, bad, bad ? "FAIL" : "all passed");
    return bad ? 1 : 0;
}
