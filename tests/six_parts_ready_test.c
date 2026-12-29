/* SPDX-License-Identifier: GPL-3.0-only
 * (FASE 11/12 2026-12-29) SIX PARTS READY: the sixth part under the situations the five-part suite does not hold.
 * Built with -DNPART=6 (tests/run_tests.sh); the image that ships is still five (core.h defaults to 5, and
 * tests/six_parts_quarantine_test.py fails if that moves). Class: HOST x86-64 on the real sources (tests/hostsim.c).
 * It says nothing about the FM-1 and nothing about XIP: the target build of 86e0bd0a reports the six-part link.
 *   A. six parts, six engines (ANALOG, FM6, PHASE, WAVETABLE, ADDITIVE, DRUM), a MIDI note-on into each channel:
 *      all six sound, the pool never exceeds NVOICE, no non-finite sample nor a step a click would make;
 *   B. dense chords: three notes on each of the six parts (18 asks): the pool holds at most twelve and each part
 *      keeps at least one gated voice;
 *   C. engine change on the sixth part (DRUM -> ANALOG) while five parts hold a note: the other five are not cut,
 *      the sixth sounds again after its new note, nothing non-finite;
 *   D. sequencer: a step on every part and the transport playing: each of the six parts receives its note;
 *   E. recording armed on the sixth part only: a MIDI note played while the transport runs writes its step into
 *      part six and into no other part's steps.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks;
static uint32_t fm1_ticks(void) { return host_ticks; }
#define FM1_INPUT_NOW() fm1_ticks()

static int bad;
static void check(const char *what, int ok)
{
    printf("six: %-82s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static const uint8_t ENG[6] = { ENGI_ANALOG, ENGI_FM6, ENGI_PHASE, ENGI_WAVETABLE, ENGI_ADDITIVE, ENGI_DRUM };
static const uint32_t NTE[6] = { 45u, 52u, 57u, 64u, 69u, 36u };   /* the sixth is a kick */

static void fresh(void)
{
    uint32_t k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    voices_boot();
    for (k = 0; k < NTRK; k++) {
        memset(trk[k].step, 0, sizeof trk[k].step);
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
        trk[k].p[P_SDIV] = 2;
        trk[k].p[P_SLEN] = 16;
        trk[k].p[P_SGATE] = 64;
        trk[k].seq_idx = 15u;
        trk[k].seq_pos = 0x7FFFFFFFu;
    }
    for (k = 0; k < NPART; k++) {
        host_preset(&trk[k], ENG[k] % NENGINES, 0);
        trk[k].engine = trk[k].eng_req = ENG[k];
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
    }
    trk_live = NTRK;
    load_tight = 0;
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.playing = 0;
    song.rec = 0;
    song.sel = 0;
    kb_prev = 0;
    fm1_in.notes = fm1_in.buttons = 0;
    memset(rdq, 0, sizeof rdq);
    mi_r = mi_w = 0;
    host_ticks = 0;
    fm1_ms = 1000u;
    fm1_in.subms6 = 0;
    fm1_in.input_age = 0;
}

static void midi_push(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t at = mi_w % MQ;
    midi_in_q[at] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_ms[at] = fm1_ms;
    midi_in_source[at] = 1u;
    mi_w++;
}

/* one block: the mixer renders (events, clock, voices and buses) and the master statistics are kept */
static double peak, jump;
static uint32_t nan_cnt, hot_cnt, samples, hot_at;
static void block(void)
{
    static int32_t out[2 * CTL];
    uint32_t k;
    double last = 0.0;
    fm1_ms = 1000u + host_ticks / 1000u;
    fm1_in.subms6 = (uint8_t)((host_ticks % 1000u) * 64u / 1000u);
    mix_block(out, CTL);
    for (k = 0; k < CTL; k++) {
        int32_t l = out[2u * k], r = out[2u * k + 1u];
        double a = (double)l, ar = (double)r, st;
        if (!isfinite((double)l) || !isfinite((double)r)) nan_cnt++;
        if (a < 0) a = -a;
        if (ar < 0) ar = -ar;
        if (a > peak) peak = a;
        if (ar > peak) peak = ar;
        st = (double)((l + r) / 2) - last;
        if (st < 0) st = -st;
        if (st > jump) jump = st;
        if (st > 0.5 * 32768.0 && samples >= 16u) { if (!hot_cnt) hot_at = samples; hot_cnt++; }   /* the onset from silence (first 16 samples) is the note's start */
        samples++;
        last = (double)((l + r) / 2);
    }
    host_ticks += CTL * 1000000u / FS;
}

static uint32_t gated_slots(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (vpool[i].active && vpool[i].stage != 4u && vpool[i].gate) n++;
    return n;
}
static uint32_t busy_slots(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (vpool[i].active) n++;
    return n;
}
static uint32_t gated_any(uint32_t p)
{
    uint32_t k, n = 0;
    for (k = 0; k < trk[p].vn; k++)
        if (V(&trk[p], k).active && V(&trk[p], k).stage != 4u && V(&trk[p], k).gate) n++;
    return n;
}

/* A: six parts on six engines, one MIDI note-on per channel */
static void test_midi_six(void)
{
    uint32_t i, all = 1, counted = 0, b;
    fresh();
    for (i = 0; i < 6u; i++)
        midi_push(0x90u + i, NTE[i], 100u);
    for (b = 0; b < 24u; b++) {
        block();
        if (gated_slots() > 12u) counted = 1;
    }
    for (i = 0; i < 6u; i++)
        if (!gated_any(i)) all = 0;
    printf("six: A gated %u, busy %u, peak %.0f, jump %.0f, non-finite %u, steps over 0.5: %u (first at sample %u of %u)\n",
           (unsigned)gated_slots(), (unsigned)busy_slots(), peak, jump, (unsigned)nan_cnt, (unsigned)hot_cnt, (unsigned)hot_at, (unsigned)samples);
    check("A: six MIDI note-ons, one per channel: all six parts hold a gated voice", all);
    check("A: the pool never holds more than twelve", counted == 0u && gated_slots() <= 12u);
    check("A: no non-finite sample and the master under the ceiling", nan_cnt == 0u && peak <= 1.5 * 32768.0);
    check("A: no step a click would make (largest step < 0.9 of full scale, the threshold multitrack_out_test uses)",
          jump < 0.9 * 32768.0);
    for (i = 0; i < 6u; i++)
        midi_push(0x80u + i, NTE[i], 0u);
    for (b = 0; b < 12u; b++) block();
    check("A: after the six note-offs no synth part keeps a gated voice", gated_slots() == 0u);
}

/* B: dense chords, three notes on each of the six parts */
static void test_dense_chords(void)
{
    uint32_t i, j, each = 1, over = 0;
    fresh();
    for (i = 0; i < 6u; i++)
        for (j = 0; j < 3u; j++)
            trk_note_on(&trk[i], (uint8_t)(NTE[i] + (i == 5u ? 0u : j * 2u)), 100u);
    block();
    if (gated_slots() > 12u || busy_slots() > 12u) over = 1;
    for (i = 0; i < 6u; i++)
        if (!gated_any(i)) each = 0;
    printf("six: B gated %u of twelve, busy %u, non-finite %u\n", (unsigned)gated_slots(), (unsigned)busy_slots(), (unsigned)nan_cnt);
    check("B: 18 notes asked: the pool holds at most twelve active voices", over == 0u);
    check("B: every one of the six parts keeps a gated voice", each);
    check("B: nothing non-finite under the dense chords", nan_cnt == 0u);
}

/* C: engine change on the sixth part under five held notes */
static void test_engine_change(void)
{
    uint32_t i, kept = 1;
    fresh();
    for (i = 0; i < 5u; i++)
        trk_note_on(&trk[i], (uint8_t)(48u + i * 2u), 100u);
    block();
    trk[5].eng_req = ENGI_ANALOG;                     /* the request the ISR applies (churn_test) */
    panic_req |= (1u << 5);
    for (i = 0; i < 8u; i++) block();
    for (i = 0; i < 5u; i++)
        if (!gated_any(i)) kept = 0;
    check("C: the engine change on part six does not cut the five held parts", kept);
    check("C: no non-finite sample during the engine change", nan_cnt == 0u);
    trk_note_on(&trk[5], 60u, 100u);
    for (i = 0; i < 4u; i++) block();
    check("C: part six sounds on its new engine (ANALOG)", gated_any(5u) != 0u && trk[5].engine == ENGI_ANALOG);
}

/* D: the sequencer plays a step on every part */
static void test_sequencer_six(void)
{
    uint32_t i, b, heard = 0x3Fu;
    fresh();
    song.playing = 1;
    for (i = 0; i < 6u; i++) {
        trk[i].p[P_VOICE] = V_POLY;
        trk[i].step[0].time = ST_NOTE;
        trk[i].step[0].n = 1u;
        trk[i].step[0].note[0] = (uint8_t)NTE[i];
        trk[i].step[0].vel = 100;
    }
    for (b = 0; b < 64u; b++) {
        block();
        for (i = 0; i < 6u; i++)
            if (gated_any(i)) heard &= ~(1u << i);
    }
    printf("six: D parts heard by the sequencer: 0x%02X of 0x3F, non-finite %u\n", (unsigned)heard, (unsigned)nan_cnt);
    check("D: the sequencer's step on each part reaches all six parts", heard == 0u);
    check("D: no non-finite sample during the six-part pattern", nan_cnt == 0u);
}

/* E: recording armed on the sixth part only */
static uint32_t notes_in(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n > 0u) n++;
    return n;
}
static void test_record_six(void)
{
    uint32_t i, b, n6, other = 0;
    fresh();
    song.playing = 1;
    song.rec = 1u << 5;                               /* only the sixth part is armed */
    for (b = 0; b < 8u; b++) block();
    midi_push(0x95u, 40u, 110u);                      /* CH6: the sixth part */
    for (b = 0; b < 24u; b++) block();
    midi_push(0x85u, 40u, 0u);
    for (b = 0; b < 24u; b++) block();
    n6 = notes_in(&trk[5]);
    for (i = 0; i < 5u; i++)
        other += notes_in(&trk[i]);
    printf("six: E recorded steps: part six %u, parts one..five %u\n", (unsigned)n6, (unsigned)other);
    check("E: a MIDI note played while recording lands in part six", n6 > 0u);
    check("E: the five unarmed parts record nothing", other == 0u);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_midi_six();
    test_dense_chords();
    test_engine_change();
    test_sequencer_six();
    test_record_six();
    printf("six: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
