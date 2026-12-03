/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 5/7, paso 2) WHICH NOTE EACH STEALING POLICY CUTS: the same sequence of thirteen notes, run under the
 * four alternative policies the allocator can now select, reporting the note that disappears when the thirteenth
 * does not fit. It is the only honest way to prefer one: on the host there is nothing to listen to, so the
 * measurement is the victim, not a waveform.
 *
 * The sequence: twelve held notes (60..71) on one POLY part with the velocities that make the policies disagree
 * -- 60 the oldest and loudest, 65 the quietest, 71 the newest and already released -- then a thirteenth note.
 *
 * Class: host x86-64, the firmware's own allocator and control path (tests/hostsim.c includes voice.c).
 * Nothing here is a measurement of an FM-1.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o /tmp/steal tests/steal_strategy_test.c -lm && /tmp/steal
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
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
    trk[0].engine = trk[0].eng_req = ENGI_ANALOG;
    trk[0].p[P_VOICE] = V_POLY;
}
static void ticks(uint32_t n) { while (n--) engine_block(&trk[0]); }
static int sounding(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < trk[0].vn; i++) {
        const voice_t *v = &V(&trk[0], i);
        if (v->active && v->stage != 4u && v->note == note)
            return 1;
    }
    return 0;
}
/* the same thirteen-note sequence under one policy; returns the note the allocator took (0 = none) */
static uint32_t victim_of(uint32_t mode)
{
    uint32_t k, gone = 0, seen = 0;
    const char *nm[5] = {"auto (shipped)", "release", "quietest", "oldest", "hybrid"};
    voice_steal_mode_set(mode);
    fresh();
    for (k = 0; k < 12u; k++) {
        uint32_t note = 60u + k;
        /* the velocities are what makes the policies disagree: 60 is the oldest but the loudest, 65 is young but
         * the quietest, and 71 is the newest and is released a few ticks before the thirteenth note arrives */
        uint32_t vel = note == 60u ? 127u : note == 65u ? 20u : 100u;
        trk_note_on(&trk[0], note, vel);
        ticks(2);
        if (note == 71u) trk_note_off(&trk[0], 71u);   /* its release must still be ringing: no ticks */
    }
    trk_note_on(&trk[0], 72u, 100);                 /* the thirteenth: the budget is twelve */
    ticks(1);
    for (k = 0; k < 12u; k++) {
        if (!sounding(60u + k)) {
            gone = 60u + k;
            seen++;
        }
    }
    printf("steal %-16s 13 notes -> cut note %s", nm[mode],
           seen == 1 ? "" : "(none?!)");
    if (seen == 1) printf("%u", gone);
    printf("  [%s]\n", seen == 1 ? "one victim, as expected" : "MISMATCH");
    bad += seen != 1u;
    if (!sounding(60u)) {                              /* the bass: no policy may take it */
        printf("steal %-16s CUT THE BASS (60): a protected note was stolen\n", nm[mode]);
        bad++;
    }
    return seen == 1u ? gone : 0u;
}
int main(void)
{
    uint32_t v[5], k;
    printf("steal: twelve held notes 60..71 (60 oldest and loudest, 65 quietest, 71 newest and released), then 72\n");
    for (k = 0; k < 5u; k++)
        v[k] = victim_of(k);
    printf("steal: policies cut %u / %u / %u / %u (auto / release / quietest / oldest / hybrid: %u)\n",
           v[1], v[2], v[3], v[4], v[0]);
    /* a policy that shares the choice is not an error: the point is to see which note each takes */
    printf("steal: %s\n", bad ? "FAIL (a policy cut more than one note)" : "all five policies cut exactly one note");
    return bad ? 1 : 0;
}
