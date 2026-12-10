/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2) HOW LONG A HELD NOTE CAN BE: the pattern, not sixteen steps.
 *
 * The report was "the notes seem to stop at 16 steps". The step model ends a held note at the step before its
 * own start, because a TIE chain that wrapped onto it would erase where the note begins -- so a note can be as
 * long as the PATTERN and no longer, and the pattern goes to 64 steps. What had never been pinned is that the
 * chain crosses the loop boundary (a note started at step 14 of a 16-step pattern ties into steps 15, 0, 1 ..)
 * and that the cap is the length, not the number sixteen.
 *
 * What this proves [HOST, x86-64, the real sources]:
 *   A. a note held from step 14 of a 16-step pattern ties through 15, 0, 1, 2, 3 -- across the loop -- and stops
 *      at the first step that is not a tie;
 *   B. the same recording on a 32-step pattern ties for twenty steps: the cap is the pattern's LEN, not 16;
 *   C. a hold that reaches every other step of the pattern stops where it started and leaves that step's note;
 *   D. playback keeps the note over the wrap: the sound is not re-triggered at step 0.
 *   E. the TRANSPORT writes those ties by itself: the same hold driven through seq_tick, which is what runs while
 *      the pattern plays, and not through rec_hold called by hand;
 *   F. the MIDI port's own entry (midi_note_event, the function USB and TRS feed) records the note and its hold,
 *      so a note played in from outside crosses the loop like one played on the keys;
 *   G. the project keeps it: the tie chain and the tail's held length survive proj_pack / proj_import, and
 *      project_restore_runtime puts them back in the tracks.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#define PROJ_FUNB_WRITER 1              /* (as project_test) proj_pack_vb: the FUNB writer */
#include "../firmware/src/project.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("hold: %-70s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static void seq_reset(track_t *t, uint32_t slen)
{
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = (int16_t)slen;
    t->p[P_SDIV] = 2;
    t->p[P_SGATE] = 64;
    t->p[P_AMODE] = 0;
    t->p[P_HRQ] = 127;
    t->p[P_SOFS] = 0;
    t->nheld = 0;
    t->seq_idx = 0;
    t->seq_pos = 0x7FFFFFFF;
    t->seq_off = 0;
    t->rh_n = t->rh_ties = 0;
    /* (v3.3.40) THE HOLD QUEUE IS PART OF THE STATE A CASE STARTS FROM. rdq[].on counts the presses of a recorded
     * group still down, and the earlier cases press notes they never release: three of them were still counted
     * when F's single note-off arrived, so rec_release read "the group is not closed" and the case failed on
     * state the case before it left. seq_stop() does not clear the count today (a key held over STOP sends no
     * note-off), and clearing it there was measured at +2 288 B of .text: the store shifts the code and the
     * linker's branch relaxation extends branches across the whole image (XIP code 469 680 -> 471 968 B, RAM
     * code reach 9 420 -> 7 132 B). A case starts as if stopped; the firmware-side clear is a follow-up with
     * that cost written next to it. */
    memset(rdq, 0, sizeof rdq);
    t->step[0] = (step_t){ .note = { 60, 0, 0, 0 }, .n = 1, .time = ST_NOTE, .vel = 100 };
}

/* how many steps of the pattern are TIEs, and how many are not */
static void ties(const track_t *t, uint32_t len, uint32_t *n_tie, uint32_t *n_other)
{
    uint32_t i;
    *n_tie = *n_other = 0;
    for (i = 0; i < len; i++) {
        if (t->step[i].time == ST_TIE)
            (*n_tie)++;
        else
            (*n_other)++;
    }
}

int main(void)
{
    track_t *t = &trk[0];
    uint32_t i, n_tie, n_other;

    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    song.rec = 1u;                                     /* armed on track 1 */

    /* ---- A. 16-step pattern, the note starts at 14 and is held over the loop ---- */
    seq_reset(t, 16u);
    t->seq_idx = 14u;
    rec_note(t, 60u, 100u);
    for (i = 15u; i < 16u; i++)                        /* 15 */
        rec_hold(t, i, 16u);
    for (i = 0u; i < 4u; i++)                          /* 0, 1, 2, 3 */
        rec_hold(t, i, 16u);
    ties(t, 16u, &n_tie, &n_other);
    check("A: the note starts on step 14", t->step[14].time == ST_NOTE && t->step[14].n == 1u);
    check("A: it ties across the loop (15, 0, 1, 2, 3)", n_tie == 5u && t->step[15].time == ST_TIE &&
          t->step[0].time == ST_TIE && t->step[1].time == ST_TIE && t->step[2].time == ST_TIE &&
          t->step[3].time == ST_TIE);
    check("A: and stops at the next step that is not a tie", t->step[4].time != ST_TIE);

    /* ---- B. 32-step pattern, twenty steps held: the cap is LEN, not sixteen ---- */
    seq_reset(t, 32u);
    rec_note(t, 60u, 100u);
    for (i = 1u; i < 20u; i++)
        rec_hold(t, i, 32u);
    ties(t, 32u, &n_tie, &n_other);
    check("B: twenty steps held make nineteen ties", n_tie == 19u);
    check("B: the note is still one, from step 0 to step 19", t->step[0].time == ST_NOTE && t->step[20].time != ST_TIE);

    /* ---- C. the whole pattern: the chain stops where it started ---- */
    seq_reset(t, 16u);
    memset(t->step, 0, sizeof t->step);                /* the seeded step 0 is for the playback checks */
    rec_note(t, 62u, 100u);
    for (i = 1u; i < 16u; i++)
        rec_hold(t, i, 16u);
    rec_hold(t, 0u, 16u);                              /* back at the start: it must not erase it */
    ties(t, 16u, &n_tie, &n_other);
    check("C: fifteen ties and the note's own step", n_tie == 15u && n_other == 1u);
    check("C: the start step still holds its note", t->step[0].time == ST_NOTE && t->step[0].note[0] == 62u);

    /* ---- D. playback: the note sounds over the wrap and is not re-triggered ---- */
    {
        uint32_t step = div_samples(2u), played = 0, k;
        seq_reset(t, 16u);
        t->seq_idx = 14u;
        rec_note(t, 60u, 100u);
        for (k = 15u; k < 16u; k++)
            rec_hold(t, k, 16u);
        for (k = 0u; k < 3u; k++)
            rec_hold(t, k, 16u);
        for (k = 0u; k < 16u; k++) {                   /* walk the pattern once, counting triggers of 60 */
            uint32_t v;
            t->seq_idx = (uint16_t)k;
            seq_tick(t, step);
            for (v = 0; v < NVOICE; v++)
                if (V(t, v).active && V(t, v).note == 60u && V(t, v).gate)
                    played |= 1u << k;
        }
        check("D: the note is not re-triggered at step 0 of the next loop", (played & 1u) == 0u);
    }

    /* ---- E. real time: the transport's own ticks write the ties, across the loop ---- */
    {
        uint32_t k;
        seq_reset(t, 16u);
        memset(t->step, 0, sizeof t->step);
        song.playing = 1u;
        t->seq_idx = 13u;
        t->seq_pos = 0u;                               /* the transport at the top of step 13 */
        rec_note(t, 64u, 100u);                        /* pressed on step 13 of a 16-step pattern */
        for (k = 0u; k < 5u; k++)                      /* five blocks of one step: 14, 15, 0, 1, 2 (seq_tick
                                                        * walks the index itself, as it does on the unit) */
            seq_tick(t, div_samples(2u));
        song.playing = 0u;
        ties(t, 16u, &n_tie, &n_other);
        check("E: the transport ties the held note across the loop (14, 15, 0, 1, 2)", n_tie == 5u &&
              t->step[14].time == ST_TIE && t->step[15].time == ST_TIE && t->step[0].time == ST_TIE &&
              t->step[1].time == ST_TIE && t->step[2].time == ST_TIE && t->step[3].time != ST_TIE);
        check("E: and step 13 still holds the note itself", t->step[13].time == ST_NOTE && t->step[13].note[0] == 64u);
    }

    /* ---- F. MIDI: the port's own entry, not a key ---- */
    {
        uint32_t k;
        seq_reset(t, 16u);
        memset(t->step, 0, sizeof t->step);
        song.playing = 1u;
        t->seq_idx = 12u;
        t->seq_pos = 0u;
        midi_note_event(0u, 67u, 100u);                 /* channel 1 -> part 1 (midi_track), note-on */
        check("F: a MIDI note-on is recorded into the armed track", t->step[12].time == ST_NOTE &&
              t->step[12].n == 1u && t->step[12].note[0] == 67u);
        for (k = 0u; k < 5u; k++)                       /* 13, 14, 15, 0, 1 */
            seq_tick(t, div_samples(2u));
        midi_note_event(0u, 67u, 0u);                   /* note-off, early in step 1 */
        song.playing = 0u;
        ties(t, 16u, &n_tie, &n_other);
        check("F: its hold ties over the loop (13, 14, 15, 0) and the early release puts step 1 back",
              n_tie == 4u && t->step[13].time == ST_TIE && t->step[15].time == ST_TIE &&
              t->step[0].time == ST_TIE && t->step[1].time != ST_TIE && t->step[12].time == ST_NOTE);
    }

    /* ---- H. STOP with the key still down: the press count is the transport's, not the recording's ----
     * The case above starts from seq_reset(), which clears rdq[] so the cases stay independent. That is the
     * test's own state, not the firmware's: what this case proves is seq_stop() -- the path a STOP takes. A MIDI
     * key held over the stop sends no note-off, rdq[].on stayed up, and the NEXT recording's early release saw
     * "the group is not closed" and left step 1 as a TIE. No manual reset between the two halves here. */
    {
        uint32_t k;
        int clear = 1;
        seq_reset(t, 16u);
        memset(t->step, 0, sizeof t->step);
        song.playing = 1u;
        t->seq_idx = 12u;
        t->seq_pos = 0u;
        midi_note_event(0u, 67u, 100u);                 /* note-on, never released */
        for (k = 0u; k < 3u; k++)                       /* 13, 14, 15 */
            seq_tick(t, div_samples(2u));
        seq_stop();                                    /* the transport stops with the key down */
        for (k = 0u; k < NPART; k++)
            clear &= rdq[k].on == 0u;
        check("H: STOP clears the pending presses (rdq[].on), so no group starts closed", clear);
        memset(t->step, 0, sizeof t->step);             /* the next take, on the same stopped sequencer */
        song.playing = 1u;
        t->seq_idx = 12u;
        t->seq_pos = 0u;
        midi_note_event(0u, 64u, 100u);                 /* a new note, recorded from step 12 */
        for (k = 0u; k < 5u; k++)                       /* 13, 14, 15, 0, 1 */
            seq_tick(t, div_samples(2u));
        midi_note_event(0u, 64u, 0u);                   /* note-off early in step 1: the group closes */
        song.playing = 0u;
        ties(t, 16u, &n_tie, &n_other);
        check("H: after the stop, the next recording's early release still restores step 1",
              n_tie == 4u && t->step[13].time == ST_TIE && t->step[14].time == ST_TIE &&
              t->step[15].time == ST_TIE && t->step[0].time == ST_TIE && t->step[1].time != ST_TIE &&
              t->step[12].time == ST_NOTE && t->step[12].note[0] == 64u);
    }

    /* ---- G. persistence: the crossing note is what the project stores and what loads back ---- */
    {
        project_t a, c;
        project_store_t st;
        int ok;
        seq_reset(t, 16u);
        memset(t->step, 0, sizeof t->step);
        t->seq_idx = 14u;
        rec_note(t, 60u, 100u);
        rec_hold(t, 15u, 16u);
        rec_hold(t, 0u, 16u);
        rec_hold(t, 1u, 16u);
        step_set_dur(&t->step[1], 9u);                  /* (the tail's held length, as the note-off writes it) */
        memset(&a, 0, sizeof a);                        /* the project as the firmware makes it (project_capture is
                                                         * not in PROJ_HOST: project_test fills it the same way) */
        a.magic = PROJ_MAGIC;
        a.size = sizeof a;
        a.parts = NPART;
        a.phys = PROJ_PHYS;
        chain_defaults(&a.chain);
        for (i = 0; i < NTRK; i++)                      /* the patches as the firmware keeps them: an untouched
                                                         * one is FM6_INIT, not five hundred zero bytes */
            memcpy(a.fm6[i], FM6_INIT, FM6_PACKED);
        a.t[0].engine = trk[0].engine;
        a.t[0].preset = trk[0].preset;
        a.t[0].p[P_SLEN] = trk[0].p[P_SLEN];
        memcpy(a.t[0].step, trk[0].step, sizeof trk[0].step);
        a.sum = proj_sum(&a);
        ok = proj_pack(&st, &a) && proj_import(&c, &st, sizeof st);
        check("G: the project keeps the tie chain over the loop", ok && c.t[0].step[15].time == ST_TIE &&
              c.t[0].step[0].time == ST_TIE && c.t[0].step[1].time == ST_TIE && c.t[0].step[2].time != ST_TIE);
        check("G: and the tail's held length, which the old loader dropped", step_dur(&c.t[0].step[1]) == 9u &&
              step_dur(&c.t[0].step[14]) == 0u);
        check("G: the imported pattern is the recorded one, step for step",
              !memcmp(c.t[0].step, a.t[0].step, sizeof a.t[0].step) && c.t[0].p[P_SLEN] == 16);
    }

    printf("hold: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
