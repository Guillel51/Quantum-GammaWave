/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (3.3.40) A KEY PRESSED TWICE IN THE SAME STEP IS ONE NOTE, AND ITS LENGTH DOES NOT START OVER.
 *
 * rec_note() writes into the step's four slots and rec_release() measures the length from the group's first key.
 * Both paths are reached by one helper now (st_add_note), so the overdub rules are pinned here rather than left
 * to a comment: a repeated pitch in the same step is not a second note, two different pitches are a chord, and
 * the note-off of a key that was pressed twice only closes the group when the last press is up -- the length it
 * writes is still the one measured from the FIRST press.
 *
 * What this proves [HOST, x86-64, the real sources]:
 *   A. the same pitch pressed twice in one step leaves one slot, not two;
 *   B. two pitches in one step are two slots (the overdub a POLY part is for);
 *   C. a key pressed twice inside one step keeps the length measured from its FIRST press, once the last press is
 *      up (3.3.40 fixed this: the length was measured and then thrown away, so a repeated note played as the whole
 *      GATE); and a stray note-off after the group closed writes nothing;
 *   D. the fourth note goes in and the fifth replaces the last slot (the model's cap), never a fifth slot.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"

static int bad;
static void check(const char *what, int ok)
{
    printf("overdub: %-70s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static void seq_reset(track_t *t, uint32_t slen, uint32_t gate)
{
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = (int16_t)slen;
    t->p[P_SDIV] = 2;
    t->p[P_SGATE] = (int16_t)gate;
    t->p[P_AMODE] = 0;
    t->p[P_HRQ] = 127;                      /* on the grid: this test is about slots, not micro */
    t->p[P_SOFS] = 0;
    t->nheld = 0;
    t->seq_idx = 0;
    t->seq_pos = 0x7FFFFFFF;
    t->seq_off = 0;
    t->seq_notes[0] = 0xFF;
    memset(rdq, 0, sizeof rdq);             /* the hold groups start empty: case A presses without releasing */
    t->rh_n = 0;                            /* and so does the recorded hold's key list, which rec_note only
                                             * rewinds when its step changes (a stale list would look like keys
                                             * that are still down) */
    t->rh_start = 0xFF;
    t->rh_ties = 0;
    t->rh_last = 0xFF;
}

int main(void)
{
    track_t *t = &trk[0];
    uint32_t step;
    int ok;

    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    song.playing = 1;
    song.rec = 1u;
    step = div_samples(2u);                                   /* track 0 armed: rec_note and rec_release only write then */

    /* A: the same key twice in the step it started in */
    seq_reset(t, 4u, 127u);
    rec_note(t, 60u, 100u);
    rec_note(t, 60u, 110u);
    check("A: 60 pressed twice in the same step is one slot",
          t->step[0].n == 1u && t->step[0].note[0] == 60u);

    /* B: two different pitches are a chord */
    seq_reset(t, 4u, 127u);
    rec_note(t, 60u, 100u);
    rec_note(t, 64u, 100u);
    ok = t->step[0].n == 2u && t->step[0].note[0] == 60u && t->step[0].note[1] == 64u;
    check("B: two pitches in the same step are two slots", ok);

    /* C: the repeated press does not wipe the length measured from the first one */
    seq_reset(t, 4u, 127u);
    t->seq_idx = 0u;
    t->seq_pos = 0u;
    t->ext = 0u;
    rec_note(t, 60u, 100u);
    t->seq_pos = step / 4u;                          /* the same key again, still in this step */
    rec_note(t, 60u, 100u);
    rec_release(t, 60u);                             /* first press up: the group is still held */
    ok = step_dur(&t->step[0]) == 0u;
    check("C: the first release alone writes no length", ok);
    t->seq_pos = step / 2u;
    rec_release(t, 60u);                             /* last press up: the length is written now */
    printf("overdub: C dur %u/16 over %u samples; on=%u slen=%u idx=%u seq_idx=%u pos=%d ext=%d ties=%u last=%u time=%u\n",
           step_dur(&t->step[0]), step, rdq[0].on, rdq[0].slen, rdq[0].idx, t->seq_idx, (int)t->seq_pos,
           (int)t->ext, t->rh_ties, t->rh_last, t->step[0].time);
    ok = t->step[0].n == 1u && t->step[0].note[0] == 60u &&
         step_dur(&t->step[0]) >= 7u && step_dur(&t->step[0]) <= 8u;
    check("C: a key pressed twice keeps the length of its FIRST press (8/16)", ok);

    /* C2: a note-off with no group behind it finds no length to write */
    t->seq_pos = step * 3u / 4u;
    rec_release(t, 60u);
    check("C2: a stray note-off after the group closed writes nothing", step_dur(&t->step[0]) == 8u);

    /* D: the cap is four slots, and the fifth key is NOT stored.
     * (FASE 1/7 2026-12-26) THIS CASE SAID THE OPPOSITE AND WAS RED. FASE 3/6 changed the rule on purpose: a step
     * holds four (step_t.note[4]) and the fifth used to overwrite note[3], so a five-key hold played a note the
     * player never put there and lost one he did (tests/timing_out_test.c case E measured it). `st_add_note` now
     * returns without storing the one that does not fit, and this case still expected note[3] == 67. The tree was
     * red on it, which is too late to see at release time: the rule is the four FIRST keys and no fifth. */
    seq_reset(t, 4u, 127u);
    rec_note(t, 60u, 100u);
    rec_note(t, 62u, 100u);
    rec_note(t, 64u, 100u);
    rec_note(t, 65u, 100u);
    rec_note(t, 67u, 100u);
    ok = t->step[0].n == 4u && t->step[0].note[0] == 60u && t->step[0].note[3] == 65u;
    check("D: a full step keeps its four slots and the fifth key is not stored", ok);

    printf("overdub: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
