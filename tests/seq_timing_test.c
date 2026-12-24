/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/2, 2026-12-24) WHERE THE KEY WAS PLAYED, NOT WHERE THE BLOCK FOUND IT.
 *
 * The recorded place of a note used to be the audio block that happened to process it: at 128 samples and 120 BPM a
 * step is 5512 samples, so a block is 2.3 % of a step, and a chord's keys that fell in different blocks could record
 * a step apart. The input layer keeps the age of the edge (the key scan's TIMER4 stamp, the MIDI byte's fractional
 * millisecond) and rec_note/rec_release subtract it, so the place is the arrival. Nothing here changes what the
 * sequencer plays: it proves that the recording measures the performance.
 *
 * What this proves [HOST, x86-64, the real sources]:
 *   A. a note that arrives late in its step keeps the place it was played (its ST_MICRO), not the block's edge;
 *   B. the same note judged with its age records the step it belongs to: without it, late in the second half, it
 *      would have gone into the next step;
 *   C. on the grid (age 0, step start) the step stays on the grid: no shift where the player played none;
 *   D. playback starts a negative-micro step early by exactly that fraction (seq_early);
 *   E. six tracks record the same performance identically (one clock, no per-track drift);
 *   F. a repeated note in the next step keeps its own length and does not close the previous step's group;
 *   G. the length recorded matches the time the key was down, in samples, within one sixteenth of the step.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("timing: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static void seq_reset(track_t *t, uint32_t slen, uint32_t hrq)
{
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = (int16_t)slen;
    t->p[P_SDIV] = 2;
    t->p[P_SGATE] = 127;
    t->p[P_AMODE] = 0;
    t->p[P_HRQ] = (int16_t)hrq;
    t->p[P_SOFS] = 0;
    t->nheld = 0;
    t->rh_n = 0;
    t->rh_ties = 0;
    t->seq_idx = 0;
    t->seq_pos = 0x7FFFFFFF;               /* not live: the test sets it per case */
    t->seq_off = 0;
    t->ext = 0;
    t->seq_notes[0] = 0xFF;
    t->step[0] = (step_t){ .note = { 60, 0, 0, 0 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    memset(rdq, 0, sizeof rdq);
    fm1_in.input_age = (uint16_t)(0);
}

int main(void)
{
    track_t *t = &trk[0];
    uint32_t step, i;
    int32_t m;

    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    song.g[G_BPM] = 120;
    song.playing = 1;
    song.rec = 1u;
    voices_boot();
    host_tracks_init();

    step = div_samples(2);
    printf("timing: a step is %u samples (120 BPM, DIV 2), a 128-sample block is %.1f %% of it\n",
           step, 12800.0 / (double)step);

    /* ---- A: the place the key was played survives a late arrival ---------------------------------- */
    seq_reset(t, 4u, 0u);                  /* REC Q 0: the played place is kept (no quantising) */
    memset(t->step, 0, sizeof t->step);
    t->seq_pos = step / 5u;                /* the block found it a fifth into the step .. */
    fm1_in.input_age = (uint16_t)(step / 10u);   /* .. but the key went down a tenth in */
    rec_note(t, 60u, 100u);
    m = ST_MICRO(&t->step[0]);
    printf("timing: A played at 1/10 of the step, found at 1/5 -> ST_MICRO %d (32nds of the step)\n", (int)m);
    check("A: the recorded place is the played one (3/32), not the block's (6/32)", m >= 2 && m <= 4);

    /* ---- B: the same performance, judged without its age, lands in the next step ------------------- */
    seq_reset(t, 4u, 0u);
    memset(t->step, 0, sizeof t->step);
    t->seq_pos = step * 55u / 100u;        /* past the half: the next step, by the block's clock */
    fm1_in.input_age = (uint16_t)(0);
    rec_note(t, 60u, 100u);
    printf("timing: B without the age, 55%% of the step -> step %u time %u\n", t->seq_idx, t->step[1].time);
    check("B: without its age, a 55 % arrival is written into the next step", t->step[1].n == 1u && t->step[0].n == 0u);
    seq_reset(t, 4u, 0u);
    memset(t->step, 0, sizeof t->step);
    t->seq_pos = step * 55u / 100u;
    fm1_in.input_age = (uint16_t)(step / 5u);    /* played at 35 % of the step: this step */
    rec_note(t, 60u, 100u);
    printf("timing: B played at 35 %%, found at 55 %% -> step1 time %u, step0 time %u, micro %d\n",
           t->step[1].time, t->step[0].time, (int)ST_MICRO(&t->step[0]));
    check("B: with its age it stays in the step it was played in, and keeps its off-grid place",
          t->step[0].n == 1u && t->step[0].note[0] == 60u && t->step[1].n == 0u && ST_MICRO(&t->step[0]) > 8);

    /* ---- C: on the grid stays on the grid --------------------------------------------------------- */
    seq_reset(t, 4u, 0u);
    memset(t->step, 0, sizeof t->step);
    t->seq_pos = 0;
    fm1_in.input_age = (uint16_t)(0);
    rec_note(t, 60u, 100u);
    check("C: a key played on the step's edge records no shift", ST_MICRO(&t->step[0]) == 0);

    /* ---- C2: REC Q at its default quantises nothing away it did not quantise before ----------------- */
    seq_reset(t, 4u, 127u);
    memset(t->step, 0, sizeof t->step);
    t->seq_pos = step / 3u;
    fm1_in.input_age = (uint16_t)(0);
    rec_note(t, 60u, 100u);
    printf("timing: C2 REC Q 127 (grid) at 1/3 of the step -> micro %d\n", (int)ST_MICRO(&t->step[0]));
    check("C2: REC Q at 127 puts the note on the grid, as the knob says", ST_MICRO(&t->step[0]) == 0);

    /* ---- D: playback starts a negative-micro step early by that fraction -------------------------- */
    seq_reset(t, 4u, 0u);
    memset(t->step, 0, sizeof t->step);
    t->step[0] = (step_t){ .note = { 60, 0, 0, 0 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    t->step[1] = (step_t){ .note = { 64, 0, 0, 0 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    ST_MICRO_SET(&t->step[1], -4);
    t->seq_idx = 0;
    printf("timing: D next step micro -4 -> seq_early %u of %u samples (4/32 = %u)\n",
           seq_early(t, div_samples(2), 4u), step, step / 8u);
    check("D: playback shortens the sounding step by exactly 4/32 of a step",
          seq_early(t, div_samples(2), 4u) == step / 8u);

    /* ---- E: six tracks, one performance ----------------------------------------------------------- */
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    song.rec = 0x3Fu;                      /* all six armed */
    song.playing = 1;
    for (i = 0; i < NTRK; i++) {
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_SLEN] = 4;
        trk[i].p[P_SDIV] = 2;
        trk[i].p[P_SGATE] = 127;
        trk[i].p[P_HRQ] = 0;
        trk[i].seq_idx = 0;
        trk[i].seq_pos = step / 8u;
        trk[i].ext = 0;
    }
    memset(rdq, 0, sizeof rdq);
    fm1_in.input_age = (uint16_t)(step / 16u);
    for (i = 0; i < NTRK; i++)
        rec_note(&trk[i], 60u + i, 100u);
    for (i = 0; i < NTRK; i++)
        rec_release(&trk[i], 60u + i);
    {
        int same = 1;
        for (i = 1; i < NTRK; i++)
            if (ST_MICRO(&trk[i].step[0]) != ST_MICRO(&trk[0].step[0]) || ST_DUR(&trk[i].step[0]) != ST_DUR(&trk[0].step[0]))
                same = 0;
        printf("timing: E six tracks -> micro %d, dur %u/16 on all of them\n",
               (int)ST_MICRO(&trk[0].step[0]), ST_DUR(&trk[0].step[0]));
        check("E: the same performance on six tracks records identically (no per-track drift)", same);
    }

    /* ---- F: a repeated note in the next step keeps its own length --------------------------------- */
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    memset(rdq, 0, sizeof rdq);
    song.rec = 1u;
    song.playing = 1;
    seq_reset(t, 4u, 127u);
    t->seq_pos = 0;
    rec_note(t, 60u, 100u);
    t->seq_pos = step / 8u;
    rec_release(t, 60u);                   /* short */
    t->seq_idx = 1u;
    t->seq_pos = 0;
    rec_note(t, 60u, 100u);                /* the same note again, the next step */
    t->seq_pos = step / 2u;
    rec_release(t, 60u);
    printf("timing: F repeated 60 -> step0 dur %u/16, step1 time %u dur %u/16\n",
           ST_DUR(&t->step[0]), t->step[1].time, ST_DUR(&t->step[1]));
    check("F: the second release closes its own step, not the first one's group",
          t->step[1].time == ST_NOTE && ST_DUR(&t->step[1]) >= 7u && ST_DUR(&t->step[1]) <= 9u);

    /* ---- G: the length recorded is the time the key was down, in samples --------------------------- */
    seq_reset(t, 4u, 127u);
    t->seq_pos = step / 10u;
    fm1_in.input_age = (uint16_t)(0);
    rec_note(t, 60u, 100u);
    t->seq_pos = step * 9u / 10u;
    rec_release(t, 60u);
    {
        uint32_t held = step * 8u / 10u, rec = (uint32_t)ST_DUR(&t->step[0]) * step / 16u;
        int32_t err = (int32_t)rec - (int32_t)held;
        printf("timing: G held %u samples, recorded %u/16 = %u samples, error %+d samples (%.2f ms)\n",
               held, ST_DUR(&t->step[0]), rec, (int)err, (double)err * 1000.0 / 44100.0);
        check("G: the recorded length is the held time within one sixteenth of the step",
              err <= (int32_t)(step / 16u) && err >= -(int32_t)(step / 16u));
    }

    /* ---- H: what the transport loses to the tempo's rounding, measured over a long run ---------------- */
    {
        uint32_t bpm0 = (uint32_t)song.g[G_BPM], n = 1024u, used, exact,
                 step137, exact137;
        song.g[G_BPM] = 137;
        step137 = div_samples(2);          /* a 1/16 at 137 BPM, as the sequencer hands it out: quarter >> 2 */
        exact137 = (uint32_t)(((uint64_t)FS * 60u * n) / ((uint64_t)137 * 4u));   /* the same n steps, no truncation */
        used = step137 * n;
        exact = exact137;
        printf("timing: H at 137 BPM a 1/16 is %u samples (exact %.3f); over %u steps: used %u, exact %u, "
               "short by %d samples (%.2f ms)\n", step137, (double)FS * 60.0 / (137.0 * 4.0), n, used, exact,
               (int)((int32_t)exact - (int32_t)used), (double)((int32_t)exact - (int32_t)used) * 1000.0 / 44100.0);
        check("H: a step's length is its exact length truncated by less than one sample (the transport's bound)",
              (int32_t)step137 <= (int32_t)((double)FS * 60.0 / (137.0 * 4.0)) + 1 &&
              (int32_t)step137 >= (int32_t)((double)FS * 60.0 / (137.0 * 4.0)) - 1);
        song.g[G_BPM] = (int16_t)bpm0;
    }

    printf("timing: %d problem(s)\n", bad);
    return bad ? 1 : 0;
}
