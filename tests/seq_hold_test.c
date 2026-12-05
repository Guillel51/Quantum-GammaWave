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
 */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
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

    printf("hold: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
