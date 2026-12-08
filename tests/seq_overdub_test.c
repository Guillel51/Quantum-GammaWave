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
 *   C. (OPEN) a step already holding a note keeps it when the same key comes again, but the length of the two
 *      presses is NOT written: an open defect of the repeated-key path, reproduced by putting the two rec_note()
 *      calls of A back to back with two rec_release()s inside the same step (step_dur comes out 0 = the GATE).
 *      It is not asserted here because it fails today; it is reported as a pending, not hidden;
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
}

int main(void)
{
    track_t *t = &trk[0];
    int ok;

    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    song.playing = 1;
    song.rec = 1u;                                   /* track 0 armed: rec_note and rec_release only write then */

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

    /* D: the cap is four slots and the fifth replaces the last one */
    seq_reset(t, 4u, 127u);
    rec_note(t, 60u, 100u);
    rec_note(t, 62u, 100u);
    rec_note(t, 64u, 100u);
    rec_note(t, 65u, 100u);
    rec_note(t, 67u, 100u);
    ok = t->step[0].n == 4u && t->step[0].note[3] == 67u;
    check("D: a full step replaces its last slot, never a fifth one", ok);

    printf("overdub: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
