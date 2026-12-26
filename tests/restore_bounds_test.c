/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE THREE WAYS A RESTORED RECORD REACHES AN ARRAY, CHECKED AS INVARIANTS AND NOT ONLY AS AN ASan HIT.
 *
 * tests/fuzz_proj.c already pushes garbage through proj_import -> project_restore_runtime -> render under
 * ASan/UBSan, and that finds a wild read when it lands outside a mapped object. It does not say what must be
 * true after the guard: an index that is over the table but still inside another object reads fine and never
 * shows up. This test states the invariants the audit asked for, and fails when one is broken:
 *
 *   1. an engine number, from flash or from the UI, is always inside ENGINES[] (eng_live / eng_idx / eng_ok),
 *      and a live track's t->engine is too -- the eight ENGINES[t->engine] reads in voice.c and fx.c depend
 *      on exactly that;
 *   2. a project store's own indices (the selected track, every track's engine) are inside the tables they
 *      name, whether the record is garbage with a correct checksum or a record this build wrote;
 *   3. every parameter a project brings back is inside its descriptor's range after proj_import, so a
 *      restored value cannot reach a table (a wave, a filter type, a kit) out of its own size.
 *
 * The record shapes are fixed (0x00, 0xFF, 0x55, 0xAA, a seeded random sweep with and without a valid hash,
 * and a valid capture with single bytes pushed to their extremes): deterministic, so a failure repeats.
 *   restore_bounds [SEED] */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"                                /* hostsim, the stubs, RAM flash, reset() */

/* the live state a refused restore must not touch: the tracks (their values, engines, presets and steps), the song's
 * globals, the DRUM-X kit and its sends, the macros, the motion and the project's name. FNV-1a over the objects
 * themselves: padding is not written by any path here, and both reads are in the same process. */
static uint32_t live_state(void)
{
    uint32_t h = proj_hash(trk, sizeof trk);
    h ^= proj_hash(&song, sizeof song) * 16777619u;
    h ^= proj_hash(dx_kit, sizeof dx_kit) * 16777619u;
    h ^= proj_hash(dx_snd, sizeof dx_snd) * 16777619u;
    h ^= proj_hash(dx_lay, sizeof dx_lay) * 16777619u;
    h ^= proj_hash(dx_mdl, sizeof dx_mdl) * 16777619u;
    h ^= proj_hash(macro_v, sizeof macro_v) * 16777619u;
    h ^= proj_hash(&motion, sizeof motion) * 16777619u;
    h ^= proj_hash(proj_name, sizeof proj_name) * 16777619u;
    return h;
}

static uint32_t rs = 0x9E3779B9u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

static int bad;
/* (2026-12-23) SILENT ON PASS: this test states hundreds of invariants per record, and a line for each ok would
 * bury the one that fails. A failure prints, the summary counts them, and a green run says so once. */
static void ck(const char *what, int ok)
{
    if (!ok) {
        printf("  FAIL %s\n", what);
        bad++;
    }
}

/* what must hold for a project this firmware accepted */
static void invariants(const project_t *c, const char *what)
{
    uint32_t t, i;
    char b[96];
    ck(what, c->sel < NTRK);
    for (t = 0; t < NTRK; t++) {
        const proj_trk_t *q = &c->t[t];
        snprintf(b, sizeof b, "engine of track %u inside ENGINES[]", (unsigned)t + 1u);
        ck(b, q->engine < NENGINES);
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(eng_live(q->engine), i);
            snprintf(b, sizeof b, "track %u param %u inside its range (%d)", (unsigned)t + 1u, (unsigned)i,
                     (int)q->p[i]);
            ck(b, d && q->p[i] >= d->min && q->p[i] <= d->max);
        }
    }
}

int main(int argc, char **argv)
{
    static project_t a, c;
    static project_store_t st;
    uint32_t i, j, e;
    if (argc > 1) rs = (uint32_t)atoi(argv[1]) | 1u;
    reset();

    /* 1. every engine number there is, not only the ones a record can hold: the helpers are the only door */
    for (e = 0; e < 1024u; e++) {
        char b[64];
        snprintf(b, sizeof b, "eng_live(%u) inside ENGINES[]", (unsigned)e);
        ck(b, eng_live(e) < NENGINES);
        snprintf(b, sizeof b, "eng_idx(%u) inside ENGINES[]", (unsigned)e);
        ck(b, eng_idx(e) < NENGINES);
        snprintf(b, sizeof b, "eng_rank(%u) inside ENGINE_ORDER[]", (unsigned)e);
        ck(b, eng_rank(e) < NENG_SHOWN);
        snprintf(b, sizeof b, "eng_vis(%u) inside ENGINES[]", (unsigned)e);
        ck(b, eng_vis(e) < NENGINES);
        snprintf(b, sizeof b, "eng_step(%u, +-1) inside ENGINES[]", (unsigned)e);
        ck(b, eng_live(eng_step(e, 1)) < NENGINES && eng_live(eng_step(e, -1)) < NENGINES);
    }

    /* 2. records this build could not have written, with the checksum a corrupt part can still carry */
    for (i = 0; i < 600u; i++) {
        uint8_t fill = (uint8_t)(i < 4u ? (i == 0 ? 0x00 : i == 1 ? 0xFF : i == 2 ? 0x55 : 0xAA) : rnd());
        uint32_t sum;
        for (j = 0; j < sizeof st.raw; j++)
            st.raw[j] = i < 4u ? fill : (uint8_t)((rnd() % 3u) ? rnd() : fill);
        if (i & 1u) {
            uint32_t m = 0x46554E30u + 1u + rnd() % 8u;              /* "FUN1".."FUN8": an accepted magic */
            memcpy(st.raw, &m, 4);
        }
        sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u);
        memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
        if (proj_import(&c, &st, PROJ_STORE_SIZE)) {
            invariants(&c, "a garbage record that imported kept its indices inside the tables");
            proj_bound(&c);                                          /* the same clamp proj_fetch applies */
            invariants(&c, "and after proj_bound");
            project_restore_runtime(&c);
            for (j = 0; j < NTRK; j++) {
                char b[64];
                snprintf(b, sizeof b, "restored track %u plays an engine inside ENGINES[]", (unsigned)j + 1u);
                ck(b, trk[j].engine < NENGINES);
            }
        }
    }

    /* 3. a record this build writes, with one byte per track pushed to both ends */
    for (i = 0; i < 200u; i++) {
        uint32_t t;
        for (t = 0; t < NTRK; t++) {
            trk[t].eng_req = (uint8_t)(rnd() % NENGINES);
            apply_preset_to(&trk[t], rnd() % 8u);
        }
        project_capture(&a);
        if (!proj_pack(&st, &a)) continue;
        {
            uint32_t k = 1u + rnd() % 32u;
            for (j = 0; j < k; j++) {
                uint32_t off = rnd() % PROJ_STORE_SIZE;
                st.raw[off] = (uint8_t)(rnd() & 1u ? 0xFF : 0x00);
            }
        }
        if (proj_import(&c, &st, PROJ_STORE_SIZE)) {
            invariants(&c, "a mutated valid record kept its indices inside the tables");
            proj_bound(&c);
            invariants(&c, "and after proj_bound");
        }
    }

    /* 4. (FASE 3/6) TRANSACTIONAL: a record the restore refuses leaves the live state as it was. project_restore_runtime()
     * is the one place a restored record reaches the engines, the song, the kits and the shared proj_scratch; it
     * validates first (proj_ok + proj_engines_ok) and only then applies. That contract is stated here as an equality of
     * the live state before and after each refusal, so a future move of one of those two checks after the first write
     * fails this test instead of half-restoring a corrupt project into a playing instrument. */
    {
        static project_t v;
        uint32_t before, after, n;
        for (i = 0; i < NTRK; i++) {
            trk[i].eng_req = (uint8_t)(i % NENGINES);
            apply_preset_to(&trk[i], i % 8u);
            trk_note_on(&trk[i], 48u + 7u * i, 100u);
        }
        project_capture(&v);
        before = live_state();

        memset(&c, 0xFF, sizeof c);                          /* not a record: no magic, no size, no hash */
        ck("a 0xFF record is refused", project_restore_runtime(&c) != 0);
        ck("and the live state did not move (0xFF record)", live_state() == before);

        c = v;
        c.magic ^= 0x00010000u;                              /* a good record with its magic damaged */
        ck("a bad magic is refused", project_restore_runtime(&c) != 0);
        ck("and the live state did not move (bad magic)", live_state() == before);

        c = v;
        c.t[1].engine = 250u;                                /* engine past the last one, hash made valid again */
        c.sum = proj_sum(&c);
        ck("an engine past ENGINES[] is refused", project_restore_runtime(&c) != 0);
        ck("and the live state did not move (engine 250)", live_state() == before);

        c = v;
        c.t[0].engine = NENGINES;                            /* one past the last: the boundary itself */
        c.sum = proj_sum(&c);
        ck("engine == NENGINES is refused", project_restore_runtime(&c) != 0);
        ck("and the live state did not move (engine == NENGINES)", live_state() == before);

        c = v;
        c.size += 4u;                                        /* a size this build never wrote */
        ck("a wrong size is refused", project_restore_runtime(&c) != 0);
        ck("and the live state did not move (wrong size)", live_state() == before);

        /* the positive control: the same record, intact, does apply -- so a refusal above is not the harness */
        for (n = 0; n < NTRK; n++)
            trk[n].p[P_LEVEL] = (int16_t)(n < 2u ? 100 : 3);      /* a state the record does not carry */
        after = live_state();
        c = v;
        ck("the intact record restores", project_restore_runtime(&c) == 0);
        ck("and the live state moved (positive control)", live_state() != after);
        after = live_state();
        /* and rejecting one again after a good one still leaves THAT state alone */
        c = v;
        c.magic = 0u;
        ck("a bad record after a good one is refused", project_restore_runtime(&c) != 0);
        ck("and the good restore's state is kept", live_state() == after);
    }

    printf("restore_bounds: %s (%d failed)\n", bad ? "FAILED" : "all passed", bad);
    return bad ? 1 : 0;
}
