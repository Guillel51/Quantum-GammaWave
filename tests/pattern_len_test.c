/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* LEN per track (firmware/src/seq.c, firmware/src/project.c): the sequencer wraps every track at its own P_SLEN,
 * so a 4-step and a 6-step pattern run against each other, and the project keeps four different lengths. A
 * track that leaves LEN at its default stores nothing in the packed project and loads 16 again, which is how
 * every project written before a longer pattern loads.
 * Run by tests/run_tests.sh (needs build/gen from one firmware build). */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"

static int check(const char *what, int ok)
{
    printf("%-66s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    static project_t q, q2;
    static project_store_t gs;
    static union { project_t v; uint8_t raw[sizeof(project_t)]; } buf;
    track_t *a = &trk[0], *b = &trk[1];
    uint32_t i, k, g, fa = 0, fb = 0;
    int bad = 0, ok;
    static const uint16_t GL[] = {16, 24, 32, 48, 64, 20, 33};   /* (FASE 6/8) 16..64 and intermediate lengths */

    /* two tracks, 4 and 6 steps, stepped together: each one wraps on its own step 0 */
    song.g[G_BPM] = 120;
    song.playing = 1;
    for (k = 0; k < 2u; k++) {
        track_t *t = k ? b : a;
        t->p[P_SLEN] = (int16_t)(k ? 6 : 4); t->p[P_SDIV] = 2; t->p[P_SGATE] = 100; t->p[P_AMODE] = 0;
        t->nheld = 0;
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFF;
        t->step[0] = (step_t){ .note = {60, 0, 0, 0}, .n = 1, .time = ST_NOTE, .flags = 0, .vel = 100, .hit = 0, .acc = 0 };
    }
    for (i = 0; i < 60u; i++) {
        uint32_t pa = a->seq_idx, pb = b->seq_idx;
        seq_tick(a, div_samples(2));
        seq_tick(b, div_samples(2));
        if (a->seq_idx != pa && a->seq_idx == 0u) fa++;
        if (b->seq_idx != pb && b->seq_idx == 0u) fb++;
    }
    bad += check("LEN 4 and LEN 6, 60 steps: each wraps at its own step 0 (15 and 10)",
                 fa == 15u && fb == 10u);

    /* the same thing through the project: four different lengths, one per track */
    memset(&q, 0, sizeof q);
    q.magic = PROJ_MAGIC; q.size = sizeof q; q.parts = NPART;
    for (k = 0; k < NTRK; k++) {
        q.t[k].engine = 0;
        for (i = 0; i < P_COUNT; i++) q.t[k].p[i] = proj_pdef(0, i);
    }
    q.t[0].p[P_SLEN] = 5; q.t[1].p[P_SLEN] = 7; q.t[2].p[P_SLEN] = 12; q.t[3].p[P_SLEN] = 64;
    q.sum = proj_sum(&q);
    memcpy(buf.raw, &q, sizeof q);
    ok = proj_import(&q2, buf.raw, (int)sizeof q);
    bad += check("FUN6 project: LEN 5 / 7 / 12 / 64 comes back per track, not shared",
                 ok && q2.t[0].p[P_SLEN] == 5 && q2.t[1].p[P_SLEN] == 7 &&
                 q2.t[2].p[P_SLEN] == 12 && q2.t[3].p[P_SLEN] == 64);

    /* compatibility: LEN at its default is not stored at all, so an older project without it loads 16 */
    bad += check("LEN's default is 16 (what a project that never set it loads)", proj_pdef(0, P_SLEN) == 16);
    for (k = 0; k < NTRK; k++)
        q.t[k].p[P_SLEN] = 16;
    q.sum = proj_sum(&q);
    memcpy(buf.raw, &q, sizeof q);
    ok = proj_import(&q2, buf.raw, (int)sizeof q);
    bad += check("a project with LEN untouched loads 16 on every track",
                 ok && q2.t[0].p[P_SLEN] == 16 && q2.t[1].p[P_SLEN] == 16 &&
                 q2.t[2].p[P_SLEN] == 16 && q2.t[3].p[P_SLEN] == 16);

    /* (FASE EXTRA 2026-12-27) THE LEN GESTURE ITSELF (src/seq.c seq_len_turn), the writer behind the SEQ grid's
     * ACC + knob 1. It must reach the 64 the buffers carry, stop at both ends, and never delete the steps a cut
     * leaves outside the new length: the step at 20 keeps its note at LEN 12, which is the "do not destroy" rule. */
    a->p[P_SLEN] = 16;
    a->step[20] = (step_t){ .note = {72, 0, 0, 0}, .n = 1, .time = ST_NOTE, .flags = 0, .vel = 100, .hit = 1, .acc = 0 };
    for (i = 0; i < 20u; i++)
        (void)seq_len_turn(a, 1);
    bad += check("the grid's LEN: 16 + 20 turns = 36", a->p[P_SLEN] == 36);
    a->p[P_SLEN] = 12;
    bad += check("a length cut keeps the step above it (the note at step 20 is still there)",
                 a->step[20].n == 1 && a->step[20].note[0] == 72);
    a->p[P_SLEN] = 64;
    bad += check("the grid's LEN stops at 64", seq_len_turn(a, 1) == 64 && a->p[P_SLEN] == 64);
    a->p[P_SLEN] = 1;
    bad += check("the grid's LEN stops at 1", seq_len_turn(a, -1) == 1 && a->p[P_SLEN] == 1);

    /* (FASE 6/8) GLOB > LENGTH: 0 keeps every pattern's own length; 1..64 links all of them to that length,
     * nothing is deleted, and 0 gives each pattern its old length back. */
    for (k = 0; k < NTRK; k++) trk[k].p[P_SLEN] = (int16_t)(12u + 10u * k);   /* 12 22 32 42 52 */
    a->step[20] = (step_t){ .note = {72, 0, 0, 0}, .n = 1, .time = ST_NOTE, .flags = SF_ACCENT | SF_SLIDE,
                            .vel = 100, .hit = 1, .acc = 1 };
    step_set_dur(&a->step[20], 7);
    ST_MICRO_SET(&a->step[20], -5);
    song.g[G_GLEN] = 0; glen_last = 0; glen_sync();
    ok = 1;
    for (k = 0; k < NTRK; k++) ok &= trk[k].p[P_SLEN] == (int16_t)(12u + 10u * k);
    bad += check("LINK 0: every pattern keeps its own LEN (12 22 32 42 52)", ok);
    song.g[G_GLEN] = 32; glen_sync();
    ok = 1;
    for (k = 0; k < NTRK; k++) ok &= trk[k].p[P_SLEN] == 32 && glen_own[k] == (uint8_t)(12u + 10u * k);
    bad += check("LINK 32: all patterns follow 32, their own lengths remembered", ok);
    song.sel = 1;                                      /* the grid's LEN writes the selected track */
    ok = seq_len_turn(&trk[1], 4) == 36;
    glen_sync();
    ok &= song.g[G_GLEN] == 36;
    for (k = 0; k < NTRK; k++) ok &= trk[k].p[P_SLEN] == 36 && glen_own[k] == (uint8_t)(12u + 10u * k);
    bad += check("linked LEN turn: 32 + 4 = 36 on every pattern, own lengths still kept", ok);
    song.g[G_GLEN] = 48; glen_sync();
    ok = 1;
    for (k = 0; k < NTRK; k++) ok &= trk[k].p[P_SLEN] == 48 && glen_own[k] == (uint8_t)(12u + 10u * k);
    bad += check("LINK 48: all follow 48 and the own lengths are still the first ones", ok);
    song.g[G_GLEN] = 0; glen_sync();
    ok = 1;
    for (k = 0; k < NTRK; k++) ok &= trk[k].p[P_SLEN] == (int16_t)(12u + 10u * k);
    ok &= a->step[20].n == 1 && a->step[20].note[0] == 72 && step_dur(&a->step[20]) == 7 &&
          ST_MICRO(&a->step[20]) == -5 && (a->step[20].flags & (SF_ACCENT | SF_SLIDE)) == (SF_ACCENT | SF_SLIDE);
    bad += check("LINK 0 again: the old lengths return and the step (dur, micro, flags) is intact", ok);

    /* (FASE 6/8) playback up to the last step and wrap-around for 16, 24, 32, 48, 64 and intermediate lengths */
    for (g = 0; g < (uint32_t)NELEM(GL); g++) {
        uint32_t len = GL[g], wraps[NTRK], badw = 0;
        ok = 1;
        song.playing = 1;
        song.g[G_GLEN] = (int16_t)len; glen_last = 0; glen_sync();
        for (k = 0; k < NTRK; k++) {
            track_t *t = &trk[k];
            wraps[k] = 0;
            memset(t->step, 0, sizeof t->step);
            t->step[0] = (step_t){ .note = {60, 0, 0, 0}, .n = 1, .time = ST_NOTE, .flags = 0, .vel = 100 };
            t->p[P_SDIV] = 2; t->p[P_SSWING] = 0; t->p[P_SGATE] = 100; t->p[P_AMODE] = 0;
            t->nheld = 0; t->seq_off = 0; t->seq_hold = 0; t->seq_n = 0;
            t->seq_idx = (uint16_t)(len - 1u); t->seq_pos = 0x7FFFFFFF;
        }
        for (i = 0; i < 2u * len; i++) {
            uint16_t was[NTRK];
            for (k = 0; k < NTRK; k++) was[k] = trk[k].seq_idx;
            for (k = 0; k < NTRK; k++) seq_tick(&trk[k], div_samples(2));
            for (k = 0; k < NTRK; k++)
                if (was[k] != trk[k].seq_idx && trk[k].seq_idx == 0u) wraps[k]++;
            if (i == 0)
                for (k = 0; k < NTRK; k++) ok &= trk[k].seq_idx == 0u;
        }
        for (k = 0; k < NTRK; k++)
            if (wraps[k] != 2u) badw++;
        for (k = 1; k < NTRK; k++)
            if (trk[k].seq_idx != trk[0].seq_idx) badw++;
        bad += check("playback: linked length reaches the last step and wraps once per pass", !badw);
    }

    /* (FASE 6/8) a chord on the last step, tied over the loop end, is not cut by the wrap; its flags, GATE and
     * micro-timing survive a global length change (24 -> 48 -> 24) */
    song.playing = 1; song.g[G_GLEN] = 24; glen_last = 0; glen_sync();
    {
        track_t *t = a;
        memset(t->step, 0, sizeof t->step);
        t->p[P_SDIV] = 2; t->p[P_SSWING] = 0; t->p[P_SGATE] = 110; t->p[P_AMODE] = 0;
        t->nheld = 0; t->seq_off = 0; t->seq_hold = 0; t->seq_n = 0;
        t->step[23] = (step_t){ .note = {60, 64, 67, 0}, .n = 3, .time = ST_NOTE, .flags = SF_ACCENT,
                                .vel = 100, .hit = 0, .acc = 0 };
        step_set_dur(&t->step[23], 12);
        ST_MICRO_SET(&t->step[23], -3);
        t->step[0] = (step_t){ .time = ST_TIE };
        t->step[1] = (step_t){ .time = ST_REST };
        t->seq_idx = 22; t->seq_pos = 0x7FFFFFFF;
        seq_tick(t, div_samples(2));                     /* step 23: the chord starts, holds over the TIE at step 0 */
        ok = t->seq_idx == 23u && t->seq_n == 3u && t->seq_off > 0u;
        seq_tick(t, div_samples(2));                     /* wrap to step 0 (TIE): still sounding, not released */
        ok &= t->seq_idx == 0u && t->seq_n == 3u && t->seq_off > 0u;
        song.g[G_GLEN] = 48; glen_sync();
        song.g[G_GLEN] = 24; glen_sync();
        ok &= t->p[P_SLEN] == 24 && t->step[23].time == ST_NOTE && t->step[23].n == 3 &&
              t->step[23].note[0] == 60 && t->step[23].note[1] == 64 && t->step[23].note[2] == 67 &&
              step_dur(&t->step[23]) == 12 && ST_MICRO(&t->step[23]) == -3 &&
              t->p[P_SGATE] == 110 && t->step[0].time == ST_TIE;
        bad += check("last-step chord over a TIE across the wrap: held, not cut; dur/TIE/micro/GATE intact", ok);
    }

    /* (FASE 6/8) persistence: the project keeps G_GLEN in its free header byte and each pattern's OWN length
     * (not the linked value), so a load restores both the link and what LINK 0 gives back. */
    song.playing = 0;
    memset(&q, 0, sizeof q);
    q.magic = PROJ_MAGIC; q.size = sizeof q; q.parts = NPART; q.phys = PROJ_PHYS;
    chain_defaults(&q.chain);
    proj_new_tracks(&q, 0u);
    for (k = 0; k < NTRK; k++) memcpy(q.fm6[k], FM6_INIT, FM6_PACKED);
    for (k = 0; k < G_COUNT; k++) q.g[k] = GP[k].def;
    memcpy(q.dx, DX_KIT_DEF, sizeof q.dx);
    for (k = 0; k < NTRK; k++) q.t[k].p[P_SLEN] = (int16_t)(16u + 8u * k);   /* 16 24 32 40 48 */
    q.g[G_GLEN] = 32;
    q.sum = proj_sum(&q);
    ok = proj_pack(&gs, &q) && gs.raw[65] == 32u;
    bad += check("project pack: LINK goes in the free header byte (65), no block or size added", ok);
    ok = proj_import(&q2, &gs, sizeof gs) && q2.g[G_GLEN] == 32;
    for (k = 0; k < NTRK; k++) ok &= q2.t[k].p[P_SLEN] == (int16_t)(16u + 8u * k);
    bad += check("project import: G_GLEN 32 back and the own lengths untouched", ok);
    ok = proj_packed_size(&q) == proj_packed_size(&q2);
    bad += check("project packed size does not grow with LINK (header byte)", ok);
    /* an older project has byte 65 zero: LINK 0, every pattern its stored length */
    {
        uint32_t sum;
        gs.raw[65] = 0;
        sum = proj_hash(gs.raw, PROJ_STORE_SIZE - 4u);
        memcpy(gs.raw + PROJ_STORE_SIZE - 4u, &sum, 4u);
        ok = proj_import(&q2, &gs, sizeof gs) && q2.g[G_GLEN] == 0;
        for (k = 0; k < NTRK; k++) ok &= q2.t[k].p[P_SLEN] == (int16_t)(16u + 8u * k);
        bad += check("an older project (header byte 65 zero) loads with LINK 0 and its own lengths", ok);
    }

    printf("pattern length per track: %s\n", bad ? "FAILED" : "passed");
    return bad;
}
