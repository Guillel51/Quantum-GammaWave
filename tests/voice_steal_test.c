/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* VOICE STEALING: what the allocator gives up, and how (FASE 1/9).
 *
 * The owner's report: past the polyphony, some notes were taken "too abruptly". docs/FASE9_VOICE_STEALING.md
 * states the design and the measurements; this test holds the code to it, on the real sources (hostsim.c
 * includes voice.c, audio.c's guard, fx.c, seq.c and the MIDI parser). Every number is counted where the
 * allocator counts it, never inferred from the mix:
 *
 *   A. twelve voices at once, six parts (3+3+2+2+1+1), nothing given up, nothing refused;
 *   B. saturation: 24 notes into a budget of twelve, the pool holds twelve on every block, no part starved,
 *      nothing denied while a voice could be taken;
 *   C. repeated stealing: sixty rounds of note-ons over a full pool, the budget holds, the parts keep a voice,
 *      every kill accounted for by voice_kills and the per-part counters;
 *   D. long releases: a pool of dying tails is taken before a held note, the tail is the one with the least
 *      energy, and the held notes survive;
 *   E. chords and the bass: a six-note chord's lowest note (its fundamental) survives eight notes that arrive
 *      over a full pool, and the part's other notes pay instead;
 *   F. MONO and LEGATO: the lead is never a victim while anything else can go, and it keeps its pitch;
 *   G. UNISON: a new note takes one of the extra unison copies, not the lead;
 *   H. sustain: with MIDI CC64 down a released key does not free its voice (it is still held, and protected);
 *      pedal up releases it and it becomes a tail the allocator may take;
 *   I. MIDI and the ARP: sixteen MIDI notes and an ARP phrase over a full pool never exceed the budget, and
 *      nothing is left hanging after All Notes Off;
 *   J. no click: an in-place steal keeps the amplitude (env_out is unchanged across the note-on), starts the new
 *      pitch from the old one and RAMPS to it over two control ticks (no sample-level jump), and the block it
 *      starts in does not step in level against the block before it;
 *   K. conservation: after everything is let go every slot is free, voice_live is zero, and the per-part kills
 *      add up to voice_kills (a voice is never given up off the books).
 *
 * Class: host x86-64, real sources. No FM-1 was touched; RAM/CPU of the unit are not measured here.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("steal: %-80s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t gated_part(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += V(t, i).active && V(t, i).gate && V(t, i).stage != 4u;
    return n;
}
static uint32_t held_part(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active && V(t, i).gate && V(t, i).stage != 4u && V(t, i).note == note)
            return 1u;
    return 0u;
}
static uint32_t busy_all(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
    return n;
}
static uint32_t release_all(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[p], i).active && !V(&trk[p], i).gate && V(&trk[p], i).stage != 4u;
    return n;
}
static uint32_t kills_sum(void)
{
    uint32_t p, n = 0;
    for (p = 0; p < NPART; p++)
        n += vpart_taken[p];
    return n;
}

static int32_t out[2 * CTL];
static void blocks(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        mix_block(out, CTL);
}
static int32_t block_peak(void)
{
    uint32_t i;
    int32_t pk = 0;
    for (i = 0; i < 2u * CTL; i++) {
        int32_t a = out[i] < 0 ? -out[i] : out[i];
        if (a > pk) pk = a;
    }
    return pk;
}

static void fresh(uint32_t mode)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    voices_boot();
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], 0, 0);
        trk[p].p[P_VOICE] = (int16_t)mode;
        trk[p].p[P_LEVEL] = 100;
        trk[p].p[P_SUS] = 127;
        trk[p].p[P_ATK] = 0;
        trk[p].p[P_DEC] = 0;
        trk[p].p[P_REL] = 64;
        trk[p].p[P_MUTE] = 0;
    }
    trk_live = NTRK;
    trk_hush = 0;
    load_tight = 0;
    sys_load = LOAD_FULL;
    voice_ucap = 0;
    song.master_q12 = 4096;
    song.g[G_ROUTE] = 1;
    voice_kills = 0;
    voice_denied = 0;
    voice_stats_reset();
    asleep_hit = 0;
    fm1_in.notes = 0;
}

static void midi_pkt(uint32_t st, uint32_t d1, uint32_t d2)   /* as usb.c: the queue holds MQ packets */
{
    if (mi_w - mi_r >= MQ)
        blocks(1);
    midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
}
static void midi_note(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_pkt(vel ? 0x90u | ch : 0x80u | ch, note, vel);
}

/* A. twelve at once */
static void test_twelve(void)
{
    uint32_t p, i, k0;
    fresh(V_POLY);
    k0 = voice_kills;
    for (p = 0; p < NPART; p++)                     /* (v3.7.8) 3+3+2+2+1+1: twelve over six parts */
        for (i = 0; i < (p < 2u ? 3u : p < 4u ? 2u : 1u); i++)
            trk_note_on(&trk[p], 48u + 5u * p + i, 100);
    blocks(1);
    check("A: six parts (3+3+2+2+1+1) are twelve sounding voices", busy_all() == NVOICE && NPART == 6);
    check("A: .. the budget is the shipped one, not lowered for the test", voice_budget() == NVOICE);
    check("A: .. and not one of them was given up to fit", voice_kills == k0);
    check("A: .. every part still has its own (3+3+2+2+1+1)", ({ uint32_t q, ok = 1; for (q = 0; q < NPART; q++)
              ok &= gated_part(&trk[q]) == (q < 2u ? 3u : q < 4u ? 2u : 1u); ok; }));
}

/* B. saturation, nothing refused while a steal is possible */
static void test_saturation(void)
{
    uint32_t i, worst = 0, k0;
    fresh(V_POLY);
    k0 = voice_kills;
    for (i = 0; i < 24u; i++) {
        trk_note_on(&trk[i % NPART], 40u + 3u * i, 90);
        blocks(1);
        if (busy_all() > worst) worst = busy_all();
    }
    check("B: 24 notes into twelve voices never sound more than twelve", worst == NVOICE);
    check("B: .. and the pool did reach twelve, so the test saturated", worst == voice_budget());
    check("B: .. the extra notes were stolen for, not denied", voice_denied == 0 && voice_kills > k0);
    check("B: .. the per-part counters hold every kill", kills_sum() == voice_kills);
}

/* C. repeated stealing over a full pool */
static void test_repeated(void)
{
    uint32_t r, p, i, ok = 1, busy_ok = 1, leads_ok = 1;
    fresh(V_POLY);
    /* one MONO part holds a lead, the rest of the pool is POLY and full */
    trk[0].p[P_VOICE] = V_MONO;
    trk_note_on(&trk[0], 36, 110);
    for (p = 1; p < NPART; p++)
        for (i = 0; i < 3u; i++)
            trk_note_on(&trk[p], 50u + 4u * p + i, 100);
    blocks(1);
    for (r = 0; r < 60u; r++) {
        uint32_t t = 1u + r % 3u, note = 40u + (r * 7u) % 40u;
        trk_note_on(&trk[t], note, 70u + r % 50u);
        trk_note_off(&trk[t], 40u + ((r + 30u) * 7u) % 40u);
        blocks(1);
        busy_ok &= busy_all() <= NVOICE;
        leads_ok &= gated_part(&trk[0]) == 1u && held_part(&trk[0], 36);
    }
    check("C: sixty rounds of stealing never exceed the budget", busy_ok);
    check("C: .. the MONO lead keeps its note through all of them", leads_ok);
    check("C: .. every part still sounds (no part robbed to zero)", ({ uint32_t q; for (q = 0; q < NPART; q++) ok &= gated_part(&trk[q]) > 0u; ok; }));
    check("C: .. and the kills still add up to the per-part counters", kills_sum() == voice_kills);

    for (p = 0; p < NPART; p++)
        trk_all_off(&trk[p]);
    blocks(300);
    check("C: .. after all notes off every voice is free", busy_all() == 0u && release_all() == 0u);
}

/* D. a pool of long release tails: the tail with the least energy goes first */
static int tail_note(const track_t *t, uint32_t note)   /* -1: not ringing, else the envelope it has left */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active && !V(t, i).gate && V(t, i).stage != 4u && V(t, i).note == note)
            return V(t, i).env_out;
    return -1;
}
static void test_long_release(void)
{
    uint32_t i, k0;
    int old_tail, new_tail;
    fresh(V_POLY);
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_REL] = 127;                      /* the longest release: 127 is the slowest step */
        trk[i].p[P_SUS] = 127;
    }
    for (i = 0; i < 10u; i++)                       /* ten held notes */
        trk_note_on(&trk[i % 4u], 45u + i, 100);
    trk_note_on(&trk[4], 80, 120);                  /* a long, loud tail */
    blocks(2);
    trk_note_off(&trk[4], 80);
    trk_note_on(&trk[4], 84, 12);                   /* .. and a tail nobody can hear */
    blocks(2);
    trk_note_off(&trk[4], 84);
    old_tail = tail_note(&trk[4], 80);
    new_tail = tail_note(&trk[4], 84);
    k0 = voice_kills;
    trk_note_on(&trk[4], 60, 100);                  /* one more note, over the full pool */
    blocks(1);
    check("D: two release tails ring, one audible and one nearly silent",
          old_tail > 0 && new_tail >= 0 && new_tail < old_tail);
    check("D: a new note over the full pool takes a tail, not a held note", voice_kills == k0 + 1u);
    check("D: .. the inaudible tail is the one given up; the audible one keeps ringing",
          tail_note(&trk[4], 84) < 0 && tail_note(&trk[4], 80) >= 0);
    check("D: .. and the ten held notes all survived", ({ uint32_t q, n = 0; for (q = 0; q < NPART; q++) if (q != 4u) n += gated_part(&trk[q]); n == 10u; }));
}

/* E. the fundamental of a chord is not the victim while other notes of it can be */
static void test_chord_bass(void)
{
    uint32_t i, keep = 1;
    fresh(V_POLY);
    /* six-note chord on part 0: 36 is its fundamental and the quietest note of the chord */
    for (i = 0; i < 6u; i++)
        trk_note_on(&trk[0], 36u + 4u * i, i ? 120u : 30u);
    blocks(1);
    for (i = 0; i < 6u; i++) {                      /* fill the rest of the budget */
        trk_note_on(&trk[1], 60u + i, 90);
        trk_note_on(&trk[2], 72u + i, 90);
    }
    blocks(1);
    for (i = 0; i < 8u; i++) {
        trk_note_on(&trk[3], 55u + 2u * i, 110);
        blocks(1);
        keep &= held_part(&trk[0], 36);
    }
    check("E: the chord's fundamental is still sounding after eight more notes", keep);
    check("E: .. the budget was never exceeded while it happened", busy_all() <= NVOICE);
    check("E: .. and the chord part kept more than one note", gated_part(&trk[0]) >= 2u);
}

/* F. MONO and LEGATO keep the lead */
static void test_mono_legato(void)
{
    uint32_t mode, i;
    for (mode = V_MONO; mode <= V_LEGATO; mode++) {
        uint32_t ok = 1;
        fresh((uint32_t)mode);
        trk[0].p[P_VOICE] = (int16_t)mode;
        trk[0].p[P_GLIDE] = 0;
        trk_note_on(&trk[0], 40, 100);
        for (i = 0; i < 12u; i++)
            trk_note_on(&trk[1 + i % (NPART - 1u)], 60u + i, 100);
        blocks(1);
        for (i = 0; i < 20u; i++) {
            trk_note_on(&trk[1 + i % (NPART - 1u)], 50u + (i * 3u) % 30u, 100);
            trk_note_off(&trk[1 + i % (NPART - 1u)], 50u + ((i + 10u) * 3u) % 30u);
            blocks(1);
            ok &= gated_part(&trk[0]) == 1u && held_part(&trk[0], 40);
            ok &= V(&trk[0], 0).pitch16 == (int32_t)40 * 16;   /* the lead keeps its pitch, not just a gate */
        }
        check(mode == V_MONO ? "F: MONO keeps its lead through twenty notes on other parts"
                             : "F: LEGATO keeps its lead through twenty notes on other parts", ok);
    }
}

/* G. UNISON: an extra copy goes before the lead */
static void test_unison(void)
{
    uint32_t i, lead = 0, extras = 0;
    fresh(V_POLY);
    trk[0].p[P_VOICE] = V_UNISON;
    trk[0].p[P_DETUNE] = 40;
    trk_note_on(&trk[0], 48, 100);
    blocks(2);
    for (i = 0; i < NVOICE; i++)
        if (V(&trk[0], i).active && V(&trk[0], i).stage != 4u)
            extras++;
    for (i = 1; i < NPART; i++)                      /* fill the budget with held notes */
        while (busy_all() < NVOICE)
            trk_note_on(&trk[i], 60u + 5u * (uint8_t)busy_all(), 90);
    blocks(1);
    trk_note_on(&trk[3], 77, 100);
    blocks(1);
    lead = V(&trk[0], 0).active && V(&trk[0], 0).gate && V(&trk[0], 0).note == 48;
    check("G: UNISON spreads its whole cap in one note", extras >= 2u);
    check("G: a new note over the full pool keeps the UNISON lead and takes a copy", lead);
    check("G: .. the budget was not exceeded", busy_all() <= NVOICE);
}

/* H. sustain pedal */
static void test_sustain(void)
{
    uint32_t i, t;
    fresh(V_POLY);
    t = (uint32_t)(midi_track(0) - trk);
    midi_pkt(0xB0u, 64, 127);                        /* CC64 down */
    midi_note(0, 55, 100);
    blocks(2);
    midi_note(0, 55, 0);                             /* key up, pedal down: it must stay held */
    blocks(2);
    check("H: with the pedal down a released key still holds its voice", held_part(&trk[t], 55));
    for (i = 0; i < 12u; i++)
        trk_note_on(&trk[1 + i % (NPART - 1u)], 64u + i, 100);  /* fill the pool */
    blocks(1);
    {
        uint32_t ok = held_part(&trk[t], 55);
        for (i = 0; i < 8u; i++) {
            trk_note_on(&trk[2], 45u + 2u * i, 110);
            blocks(1);
            ok &= held_part(&trk[t], 55);
        }
        check("H: .. and eight notes over the full pool do not take it", ok);
    }
    midi_pkt(0xB0u, 64, 0);                          /* pedal up */
    blocks(2);
    check("H: pedal up lets it go into its release", !held_part(&trk[t], 55) && release_all() > 0u);
}

/* I. MIDI and the ARP */
static void test_midi_arp(void)
{
    uint32_t i, worst = 0, hang = 0;
    fresh(V_POLY);
    for (i = 0; i < 16u; i++) {
        midi_note(0, 40u + i, 90);                   /* one channel, routed to every part */
        blocks(1);
        if (busy_all() > worst) worst = busy_all();
    }
    check("I: sixteen MIDI notes over the pool never exceed the budget", worst == NVOICE);
    for (i = 0; i < 16u; i++)
        midi_note(0, 40u + i, 0);
    midi_pkt(0xB0u, 123, 0);                         /* All Notes Off */
    blocks(2);
    check("I: .. and All Notes Off leaves nothing held", busy_all() == release_all());
    blocks(400);                                     /* long releases are allowed to ring out */
    check("I: .. the release tails end on their own", release_all() == 0u);

    /* ARP: a held chord on one part, the rest of the pool busy, the transport running */
    fresh(V_POLY);
    trk[0].p[P_AMODE] = 1;                           /* ARP UP */
    trk[0].p[P_AHOLD] = 0;
    song.playing = 1;
    song.g[G_BPM] = 120;
    trk_note_on(&trk[0], 48, 100);
    trk_note_on(&trk[0], 52, 100);
    trk_note_on(&trk[0], 55, 100);
    for (i = 0; i < 24u; i++) {
        if (busy_all() < NVOICE)
            trk_note_on(&trk[1 + i % (NPART - 1u)], 60u + i, 90);
        blocks(4);
        if (busy_all() > NVOICE) hang = 1;
    }
    check("I: an ARP phrase over a full pool never exceeds the budget", !hang);
    for (i = 0; i < NPART; i++)
        trk_all_off(&trk[i]);
    song.playing = 0;
    blocks(300);
    check("I: .. and stops clean after All-Off", busy_all() == 0u && release_all() == 0u);
}

/* J. the in-place steal does not step: amplitude kept, pitch ramped, phase kept */
static void test_no_click(void)
{
    /* what the slot that will be taken looked like, before the note */
    int32_t pitch0[NVOICE], env0[NVOICE], ph0[NVOICE];
    uint8_t note0[NVOICE];
    voice_t *v = 0;
    uint32_t i, k = NVOICE;
    int32_t p0, p1;
    fresh(V_POLY);
    for (i = 0; i < NVOICE; i++)                 /* one part takes the whole budget */
        trk_note_on(&trk[0], 40u + i, 100);
    blocks(8);
    for (i = 0; i < NVOICE; i++) {
        voice_t *q = &V(&trk[0], i);
        pitch0[i] = q->pitch_cur;
        env0[i] = q->env_out;
        ph0[i] = (int32_t)q->ph[0];
        note0[i] = q->note;
    }
    p0 = block_peak();
    trk_note_on(&trk[0], 84, 100);                 /* no free slot and nothing cheaper: an in-place steal */
    for (i = 0; i < NVOICE; i++)                   /* the slot that now holds the new note */
        if (V(&trk[0], i).active && V(&trk[0], i).note == 84u && V(&trk[0], i).gate)
            v = &V(&trk[0], i), k = i;
    check("J: an in-place steal keeps the voice's amplitude (no step in the envelope)",
          v && v->env_out == env0[k]);
    check("J: .. and starts the new pitch from the old one, not with a jump", v && v->pitch_cur == pitch0[k] &&
          v->pitch16 == (int32_t)84 * 16 && note0[k] != 84u);
    check("J: .. with a ramp of two control ticks, and the phase it already had", v && v->gstep > 0 &&
          (int32_t)v->ph[0] == ph0[k]);
    blocks(1);
    p1 = block_peak();
    check("J: .. the block of the steal is not a level jump against the one before it",
          p0 > 0 && p1 < p0 * 3 && p1 * 3 > p0);
    blocks(1);
    check("J: .. and the note reaches its pitch by its second block", v && v->pitch_cur == v->pitch16);
}

/* K. every slot comes back */
static void test_conservation(void)
{
    uint32_t p, i, round;
    fresh(V_POLY);
    for (round = 0; round < 40u; round++) {
        trk_note_on(&trk[round % NPART], 40u + round, 100);
        if (round % 3u == 0)
            trk_note_off(&trk[round % NPART], 40u + (round > 3u ? round - 3u : 0u));
        blocks(1);
    }
    for (p = 0; p < NPART; p++)
        trk_all_off(&trk[p]);
    blocks(400);
    check("K: after forty rounds and all-off every voice is inactive", busy_all() == 0u);
    check("K: .. and no slot is left fading", release_all() == 0u);
    {
        uint32_t ok = 1;
        for (p = 0; p < NPART; p++)
            for (i = 0; i < NVOICE; i++)
                if (V(&trk[p], i).active || V(&trk[p], i).stage)
                    ok = 0;
        check("K: .. the pool has no state left behind", ok);
    }
    check("K: every kill is booked to a part", kills_sum() == voice_kills);
    check("K: no note-on was ever refused in this scene", voice_denied == 0u);
}

/* (3.3.40) L. A TIE ROTATES. Twelve tails with exactly the same key (same level, same phase) used to be settled by
 * slot order: slot 0 paid for every steal. The scan now starts one slot after the last victim, so among equals the
 * cost moves round the part -- measured here on the scan itself, which is the function that decides. */
static void test_tie_rotates(void)
{
    uint32_t i, picks = 0, seen = 0, first, distinct = 0;
    memset(trk, 0, sizeof trk);
    trk[0].vn = NVOICE;
    for (i = 0; i < NVOICE; i++) {
        V(&trk[0], i).active = 1u;
        V(&trk[0], i).gate = 0u;
        V(&trk[0], i).env_out = 100u;               /* the same level: AUTO's tail threshold is met by all */
        V(&trk[0], i).stage = 0u;
        V(&trk[0], i).prio = 0u;
    }
    first = steal_scan_part(&trk[0], NVOICE, VSTEAL_AUTO, 0, 0);
    for (i = 0; i < NVOICE; i++) {
        uint32_t k = steal_scan_part(&trk[0], NVOICE, VSTEAL_AUTO, 0, 0);
        if (k < NVOICE)
            seen |= 1u << k;
        picks++;
    }
    for (i = 0; i < NVOICE; i++)
        distinct += (seen >> i) & 1u;
    check("L: twelve identical tails give a valid victim every time", picks == NVOICE && first < NVOICE);
    check("L: and the victim rotates instead of one slot paying for every steal", distinct > 1u);
}

int main(void)
{
    test_twelve();
    test_saturation();
    test_repeated();
    test_long_release();
    test_chord_bass();
    test_mono_legato();
    test_unison();
    test_sustain();
    test_midi_arp();
    test_no_click();
    test_conservation();
    test_tie_rotates();
    printf("voice_steal_test: %s\n", bad ? "FAILED" : "all checks ok");
    return bad != 0;
}
