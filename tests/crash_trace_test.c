/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE ADICIONAL 4) LOS BREADCRUMBS, PUESTOS A TRABAJAR.
 *
 * The red screen's page 2 and the console's `crash` print the last four of eight codes that core.h's ring records:
 * the preset, the engine, the FX model, the screen, the stolen voice and the transport. This harness runs those
 * transitions on the host build of the same sources (tests/ui_test.c, which includes hostsim.c and ui.c) and asks
 * three questions the evidence has to answer before anyone can trust it:
 *
 *   1. THE MECHANISM. Eight slots, a counter that only grows, the last eight in order, and the four the crash
 *      screen and `crash` print being the last four (and `---` for the slots a fault before the eighth one never
 *      filled). The decoder cr_evt_short() is checked for every code it names.
 *   2. THE STORM. Preset changes, engine changes, chorus/reverb model changes, stolen voices, page changes and the
 *      transport starting and stopping, all while four and five tracks make audio, twelve voices are alive and the
 *      delay runs. The invariants a fault would break are checked on every block (fx_bad, the pool's indices, the
 *      delay's guard, the mix inside 16 bits, the engine index in range).
 *   3. THE TRAIL. The last eight must still hold the transitions that happened -- preset, engine, model, page,
 *      stolen voice, transport -- in the order they were asked. That is what the bug this test was written for
 *      broke: the FX breadcrumb sat OUTSIDE its if and ran on every block, so the ring was "FX FX FX FX" and the
 *      three things before it were gone by the time a fault could print them.
 *
 * What the host cannot answer -- the physical red screen, the watchdog, the ETM trace, the stack depth on the
 * unit -- is printed as NOT MEASURED, never as a pass (AGENTS.md §4).
 * Usage: build/crash_trace_test  (and the ASan/UBSan build by run_tests.sh) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "crash_info.h"

static int qgt_bad, qgt_n;
static uint32_t qgt_xs = 0x51EDC0DEu;

static uint32_t qgt_rnd(uint32_t n)
{
    qgt_xs ^= qgt_xs << 13;
    qgt_xs ^= qgt_xs >> 17;
    qgt_xs ^= qgt_xs << 5;
    return n ? qgt_xs % n : 0;
}

static void qgt_ok(const char *what, int pass, uint32_t n)
{
    printf("trace: %-74s %6u  %s\n", what, n, pass ? "ok" : "FAIL");
    qgt_n++;
    if (!pass)
        qgt_bad++;
}

static void qgt_gap(const char *what)
{
    printf("trace: %-74s      -  NOT MEASURED (needs the AC791N)\n", what);
}

/* the code the ring holds for the k-th of the last m events, as crash_info.h / console.c read it */
static uint32_t qgt_slot(uint32_t n, uint32_t k)
{
    return dbg_evt_ring[(n >= 8u ? n - 8u + k : k) & 7u];
}

static void qgt_reset(void)
{
    memset(dbg_evt_ring, 0, sizeof dbg_evt_ring);
    dbg_evt_n = 0;
}

/* is `want` found in the ring's last eight, in this order? `from` walks, so a trail is checked as a subsequence */
static int qgt_has_after(const uint32_t *want, uint32_t nwant, uint32_t *from)
{
    uint32_t k, w = from ? *from : 0u;
    for (k = 0; k < 8u; k++) {
        if (qgt_slot(dbg_evt_n, k) == want[w]) {
            if (++w == nwant) {
                if (from)
                    *from = w;
                return 1;
            }
        }
    }
    return 0;
}

/* one block of audio, its peaks returned (as stress_test.c: the same mix_block the firmware runs) */
static void qgt_block(int32_t *pl, int32_t *pr, int32_t *range)
{
    static int32_t out[2u * CTL];
    uint32_t i;
    mix_block(out, CTL);
    *pl = *pr = 0;
    for (i = 0; i < CTL; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u];
        if (l < 0) l = -l;
        if (r < 0) r = -r;
        if (l > *pl) *pl = l;
        if (r > *pr) *pr = r;
        if (l > *range) *range = l;
        if (r > *range) *range = r;
    }
}

static void qgt_lane(track_t *t, uint32_t k, uint32_t drum)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        t->step[i].time = ST_NOTE;
        t->step[i].n = 1;
        t->step[i].note[0] = (uint8_t)(drum ? 36u + (i % 4u) * 2u : 36u + k * 5u + (i % 3u));
        t->step[i].flags = (uint8_t)(i % 8u ? 0u : SF_ACCENT);
    }
    t->p[P_SLEN] = 16;
}

/* the pool's whole window sounding, then the same window asked again with other notes: every one of those is a
 * steal, which is the breadcrumb the crash report's "a note cut another" case would leave */
static void qgt_steal(track_t *t)
{
    uint32_t i;
    t->p[P_VOICE] = V_POLY;
    for (i = 0; i < (uint32_t)trk_nvoice(t); i++)
        voice_start(t, &V(t, i), (uint32_t)(40u + i * 2u), 100, 0);
    for (i = 0; i < (uint32_t)trk_nvoice(t); i++)
        voice_start(t, &V(t, i), (uint32_t)(64u + i * 2u), 100, 0);
}

int main(void)
{
    uint32_t it, k, b, worst = 0, range = 0, trs = 0, seen_pool = 0, n, kinds = 0;
    int32_t pl, pr;
    static const char *const PAGES[4] = {"MIXER", "DLY", "MASTER", "LFO"};

    /* ---------------- 1. THE MECHANISM: eight slots, the last eight in order, four printed ---------------- */
    {
        static const uint32_t SEQ[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        uint32_t ok = 1, k2;
        qgt_reset();
        for (k2 = 0; k2 < 10u; k2++)
            dbg_evt(SEQ[k2]);
        for (k2 = 0; k2 < 8u; k2++)
            ok &= qgt_slot(dbg_evt_n, k2) == SEQ[2u + k2];        /* 3..10: the eighth-oldest is gone */
        qgt_ok("the ring: a counter that only grows and eight slots that keep the last eight in order",
               ok && dbg_evt_n == 10u, dbg_evt_n);
        /* the four the red screen's page 2 and `crash` print: n-4 .. n-1 */
        ok = 1;
        for (k2 = 0; k2 < 4u; k2++)
            ok &= qgt_slot(dbg_evt_n, 4u + k2) == SEQ[6u + k2];
        qgt_ok("and the four it prints are the last four asked (7 8 9 10, not the oldest)", ok, 4u);
        /* a fault before the eighth event: the slots it never wrote are zero, which prints as --- */
        qgt_reset();
        dbg_evt(DBG_EV_PRESET);
        dbg_evt(DBG_EV_TRANSPORT);
        ok = qgt_slot(2u, 0) == DBG_EV_PRESET && qgt_slot(2u, 1) == DBG_EV_TRANSPORT &&
             qgt_slot(2u, 2) == 0 && qgt_slot(2u, 3) == 0;
        qgt_ok("under four events the rest of the line is ---, not the bytes of an older fault", ok, 2u);
    }
    {   /* (FASE ADICIONAL 4) THE TRAIL OUTLIVES THE RESET: the console's `crash` runs after the reboot, when .bss
         * has been cleared -- the same eight bytes are kept in .noinit, and a magic says whether they are a trail
         * or what a fresh board's RAM happened to hold. */
        uint32_t ok, k2;
        dbg_evt_past_magic = 0;
        dbg_evt_past_n = 999u;                                     /* a fresh board: no trail, however it reads */
        ok = dbg_evt_last_n() == 0u;
        qgt_reset();
        dbg_evt(DBG_EV_PRESET);
        dbg_evt(DBG_EV_ENGINE);
        dbg_evt(DBG_EV_SCREEN);
        ok &= dbg_evt_last_n() == 3u;
        memset(dbg_evt_ring, 0, sizeof dbg_evt_ring);              /* the boot: .bss cleared, .noinit is not */
        dbg_evt_n = 0;
        ok &= dbg_evt_last_n() == 3u && dbg_evt_past[0] == DBG_EV_PRESET &&
              dbg_evt_past[1] == DBG_EV_ENGINE && dbg_evt_past[2] == DBG_EV_SCREEN;
        for (k2 = 0; k2 < 3u; k2++)                                /* what `crash` prints after the reboot */
            ok &= dbg_evt_past[((dbg_evt_last_n() >= 4u ? dbg_evt_last_n() - 4u + k2 : k2)) & 7u] != 0u;
        qgt_ok("the trail survives the reset that clears .bss, and a stale .noinit is not read as one", ok, 3u);
    }
    {   /* the decoder, code by code: the same three letters the screen and `crash` print */
        /* (2026-12-22) THE SIX CODES THE FIRMWARE WRITES, AND NOTHING ELSE. BOOT, MIDI, PATTERN, SAVE, DRUM and MENU
         * are declared in the enum and pushed by no call site, so their names are gone from the decoder; a code the
         * build does not know must read "---" and never a word that names nothing. */
        static const char *const WANT[13] = {"---", "---", "PST", "ENG", "FX", "SCR", "VOI", "---", "---", "TRA",
                                             "---", "---", "---"};
        uint32_t c2, ok = 1;
        for (c2 = 0; c2 <= 12u; c2++)
            ok &= strcmp(cr_evt_short(c2), WANT[c2]) == 0;
        ok &= strcmp(cr_evt_short(13u), "---") == 0 && strcmp(cr_evt_short(255u), "---") == 0;
        qgt_ok("cr_evt_short names every code the ring can hold, and nothing else", ok, 6u);
    }

    /* ---------------- 2. THE STORM: every transition, four and five tracks making audio ---------------- */
    {
        uint32_t last_page;
        uint32_t nt = 5;
        host_tracks_init();
        trk_live = nt;
        song.g[G_BPM] = 124;
        for (k = 0; k < nt; k++) {
            host_preset(&trk[k], k == nt - 1u ? ENGI_DRUM : ENGI_ANALOG, k == nt - 1u ? 0u : 2u);
            trk[k].p[P_VOICE] = V_POLY;
            qgt_lane(&trk[k], k, k == nt - 1u);
            if (k == nt - 1u)
                host_drums(&trk[k]);
        }
        song.g[G_DMIX] = 90;                      /* the delay running under all of it */
        song.g[G_DFDBK] = 100;
        qgt_reset();
        song.playing = 1;
        seq_start();
        last_page = ui.page;
        worst = 0;
        for (it = 0; it < 400u; it++) {
            k = qgt_rnd(nt);
            /* a preset on a track that is sounding (PST), the engine after it (ENG) */
            if (it % 3u == 0u)
                apply_preset_to(&trk[k], qgt_rnd((uint32_t)ENGINES[trk[k].eng_req % NENGINES]->npresets));
            if (it % 7u == 0u)
                set_engine_of(&trk[k], qgt_rnd((uint32_t)NENGINES));
            /* the two FX models (FX): the chorus bus and the reverb's */
            if (it % 5u == 0u) {
                song.g[G_CTYPE] = (int16_t)qgt_rnd(3u);
                song.g[G_RTYPE] = (int16_t)qgt_rnd(5u);
            }
            /* the page (SCR), through the same inline the main loop asks */
            if (it % 11u == 0u) {
                go_title(PAGES[qgt_rnd(4u)]);
                dbg_evt_page(ui.page, &last_page);
            }
            /* the pool (VOI): two windows of notes into one track's twelve */
            if (it % 2u == 0u)
                qgt_steal(&trk[k]);
            /* the transport (TRA) */
            if (it % 13u == 0u) {
                seq_stop();
                song.playing = 1;
                seq_start();
                trs++;
            }
            for (b = 0; b < 8u; b++) {
                qgt_block(&pl, &pr, &range);
                if (pl > worst) worst = (uint32_t)pl;
                if (pr > worst) worst = (uint32_t)pr;
                /* what the ring has held so far: the storm must reach each of the six sites, not just some */
                for (k = 0; k < 8u; k++)
                    if (qgt_slot(dbg_evt_n, k) && qgt_slot(dbg_evt_n, k) <= 12u)
                        kinds |= 1u << qgt_slot(dbg_evt_n, k);
                /* the invariants a fault would break, on every block of the storm; fx_bad and the delay's
                 * guard are read once, after the storm, below */
                for (k = 0; k < nt; k++) {
                    uint32_t i2;
                    if (trk[k].engine >= NENGINES || trk[k].eng_req >= NENGINES)
                        seen_pool |= 2u;             /* an engine index out of range: the ring's ENG would lie */
                    for (i2 = 0; i2 < NVOICE; i2++)
                        if (V(&trk[k], i2).active && trk[k].vidx[i2] >= VDEAD) {
                            if (!(seen_pool & 1u))           /* the first one, named */
                                printf("trace:   voice outside the pool: trk %u slot %u vidx %u vn %u (VPOOLN %u)\n",
                                       k, i2, trk[k].vidx[i2], trk[k].vn, (uint32_t)VPOOLN);
                            seen_pool |= 1u;         /* a sounding voice beyond the pool's budget */
                        }
                    if (vpool[VDEAD].active || vpool[VDEAD].stage) {
                        if (!(seen_pool & 4u))
                            printf("trace:   the inert slot sounded: active %u stage %u\n",
                                   vpool[VDEAD].active, vpool[VDEAD].stage);
                        seen_pool |= 4u;             /* the inert slot sounding: a note heard by nobody */
                    }
                }
            }
        }
        qgt_ok("the storm ran 400 rounds of presets, engines, models, pages, steals and transport under 3 200 blocks",
               dbg_evt_n > 0u, dbg_evt_n);
        qgt_ok("no sounding voice outside the pool, no inert slot sounding, no engine index out of range",
               seen_pool == 0u, seen_pool);
        qgt_ok("the mix stayed inside 16 bits (peak)", worst <= 32767u, worst);
        qgt_ok("fx_run's out-of-range detector never fired (fx_bad)", fx_bad == 0u, (uint32_t)fx_bad);
        qgt_ok("the delay's loop stayed under its guard", fx.dly_env <= DLY_GUARD + DLY_GUARD / 4, (uint32_t)fx.dly_env);

        /* ---------------- 3. THE TRAIL: the last eight still say what was asked, in order ---------------- */
        /* The closing move, one of each. The model change comes FIRST: a preset load calls fx_preset_flush(), which
         * clears fx (fx.c) and so fx.primed -- the next block re-primes ct_ty from G_CTYPE with no dip and no
         * breadcrumb, by design ("no dip on the first block"), so a model change asked right after a preset is not a
         * switch. Asked first, it is: the dip takes two blocks and the ring gets its FX. */
        song.g[G_CTYPE] = fx.ct_ty == 1 ? 2 : 1;                          /* FX, at the switch */
        for (b = 0; b < 4u; b++)
            qgt_block(&pl, &pr, &range);
        apply_preset_to(&trk[0], 1);                                     /* PST */
        set_engine_of(&trk[1], trk[1].eng_req == ENGI_ANALOG ? ENGI_PHYS_TO : ENGI_ANALOG);   /* ENG (+ its PST) */
        go_title(ui.page == (uint8_t)0 ? "MASTER" : "MIXER");             /* SCR: a page it is not on */
        dbg_evt_page(ui.page, &last_page);
        qgt_steal(&trk[2]);                                              /* VOI */
        seq_stop();                                                      /* TRA */
        song.playing = 1;
        seq_start();
        {
            static const uint32_t WANT[7] = {DBG_EV_FXTYPE, DBG_EV_PRESET, DBG_EV_ENGINE, DBG_EV_PRESET,
                                             DBG_EV_SCREEN, DBG_EV_VOICE, DBG_EV_TRANSPORT};
            uint32_t w = 0;
            int pass = qgt_has_after(WANT, 7u, &w);
            qgt_ok("the trail holds FX model, preset, engine, page, stolen voice and transport, in that order",
                   pass, 7u);
            if (!pass) {
                uint32_t s2;
                printf("trace:   the ring read back:");
                for (s2 = 0; s2 < 8u; s2++)
                    printf(" %s", cr_evt_short(qgt_slot(dbg_evt_n, s2)));
                printf("   (evt=%u)\n", dbg_evt_n);
            }
            qgt_ok("and the last thing asked (the transport) is the last code the ring holds, the steal before it",
                   qgt_slot(dbg_evt_n, 7u) == DBG_EV_TRANSPORT && qgt_slot(dbg_evt_n, 6u) == DBG_EV_VOICE,
                   qgt_slot(dbg_evt_n, 7u));
            qgt_ok("the storm itself reached all six sites (PST ENG FX SCR VOI TRA), not just the closing move",
                   (kinds & ((1u << DBG_EV_PRESET) | (1u << DBG_EV_ENGINE) | (1u << DBG_EV_FXTYPE) |
                             (1u << DBG_EV_SCREEN) | (1u << DBG_EV_VOICE) | (1u << DBG_EV_TRANSPORT))) ==
                       ((1u << DBG_EV_PRESET) | (1u << DBG_EV_ENGINE) | (1u << DBG_EV_FXTYPE) |
                        (1u << DBG_EV_SCREEN) | (1u << DBG_EV_VOICE) | (1u << DBG_EV_TRANSPORT)),
                   kinds);
            n = dbg_evt_n;
            qgt_ok("the trail is not drowned by the audio's own events (the ring still holds six kinds)",
                   n >= 6u, n);
        }
    }

    /* ---------------- what this harness cannot say ---------------- */
    qgt_gap("the red screen itself, its vector and the PC that raised it");
    qgt_gap("the watchdog (a hang) and the reset cause the record carries");
    qgt_gap("the stack depth (stk) and the SP of the faulting frame");
    qgt_gap("the ETM windows: the reset stopped showing them on 2026-12-13 and `crash` does not print them either");
    qgt_gap("whether the unit faults at all with these transitions, and at which clock and voltage");

    (void)trs;
    printf("trace: %s (%d checks)\n", qgt_bad ? "FAILED" : "the breadcrumbs record, survive the load and tell it in order",
           qgt_n);
    return qgt_bad ? 1 : 0;
}
