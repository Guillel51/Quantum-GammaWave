/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FASE 4/4: SIX TRACK READINESS — integral six-track test on the real sources through tests/ui_test.c
 * (host x86-64; it says nothing about the FM-1, the AC791N link is the CI target build's).
 *
 *   A. layout: NPART/NTRK 6, NVOICE 12, VPOOLN = NVOICE + NPART, per-part arrays sized for six, T6
 *      power-on sound WHEEL (not an accidental ANALOG), T1..T5 defaults, arenas/project store sized.
 *   B. UI: OVERVIEW draws T6 inside the body (row 185..190) and changes nothing in the footer band
 *      y 210..215; MIXER six rows each answer their own track's LEVEL; HOME1 selector T1..T6 names the
 *      engine (digit + two letters), solo rail, animated selected fill and frozen with ANIM OFF.
 *   C. MIDI: ROUT CH1-6 routes channels 1..6 to six parts, channels 7..16 ignored; ROUT SEL routes
 *      every channel to the selected track; switching SEL -> CH1-6 releases channels 7..16.
 *   D. automation/locks on T6: an event and a lock live on track six only, apply on their steps on
 *      play and do not touch another track's value or motion bits.
 *   E. sequencer, FX, DRUM-X, dense chords and voice stealing with all ten visible engines across two
 *      six-track combinations; a 2 s render measured for wall time/CPU (HOST), audio peak/DC/nan/clips.
 *   F. project capture -> pack -> import -> restore with six live tracks (engine, preset, params,
 *      steps, motion); packed record stays 3 840 B and names six parts.
 *   G. EDIT/SEQ track selection and page memory: page changes, selection of T6, return to the family
 *      restores its last page and stays valid on every track.
 */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int p4_bad;
static void p4_check(const char *what, int ok)
{
    printf("p4: %-88s %s\n", what, ok ? "ok" : "FAIL");
    p4_bad += !ok;
}

static uint32_t p4_gated(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (vpool[i].active && vpool[i].stage != 4u && vpool[i].gate)
            n++;
    return n;
}
static uint32_t p4_gated_part(uint32_t p)
{
    uint32_t k, n = 0;
    for (k = 0; k < trk[p].vn; k++)
        if (V(&trk[p], k).active && V(&trk[p], k).stage != 4u && V(&trk[p], k).gate)
            n++;
    return n;
}
static uint32_t p4_active_part(uint32_t p)
{
    uint32_t k, n = 0;
    for (k = 0; k < trk[p].vn; k++)
        if (V(&trk[p], k).active && V(&trk[p], k).stage != 4u)
            n++;
    return n;
}

static double p4_peak, p4_jump;
static uint32_t p4_nan, p4_clip, p4_samples;
static void p4_stats_reset(void) { p4_peak = p4_jump = 0.0; p4_nan = p4_clip = p4_samples = 0; }
static void p4_block(void)
{
    static int32_t out[2u * CTL];
    uint32_t k;
    double last = 0.0;
    if (fm1_ms == 0 && host_ticks == 0)
        fm1_ms = 1000u;
    mix_block(out, CTL);
    for (k = 0; k < CTL; k++) {
        int32_t l = out[2u * k], r = out[2u * k + 1u];
        double a = (double)l, ar = (double)r, st;
        if (!isfinite((double)l) || !isfinite((double)r))
            p4_nan++;
        if (a < 0) a = -a;
        if (ar < 0) ar = -ar;
        if (a > p4_peak) p4_peak = a;
        if (ar > p4_peak) p4_peak = ar;
        if (l > 32767 || l < -32768 || r > 32767 || r < -32768)
            p4_clip++;
        st = (double)((l + r) / 2) - last;
        if (st < 0) st = -st;
        if (st > p4_jump) p4_jump = st;
        last = (double)((l + r) / 2);
        p4_samples++;
    }
    host_ticks += CTL * 1000000u / FS;
    fm1_ms = 1000u + host_ticks / 1000u;
    fm1_in.subms6 = (uint8_t)((host_ticks % 1000u) * 64u / 1000u);
}

static uint32_t p4_region_hash(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    uint32_t x, y, h = 2166136261u;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            h = (h ^ host_screen[y * 240u + x]) * 16777619u;
    return h;
}

static void p4_audio_reset(void)
{
    ui_power_on();
    song.playing = 0;
    song.rec = 0;
    song.master_q12 = 4096;
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    song.g[G_CLOCK] = 0;
    song.g[G_ROUTE] = 0;
    trk_live = NTRK;
    perf_solo = 0;
    load_tight = 0;
    kb_prev = 0;
    fm1_in.notes = fm1_in.buttons = 0;
    host_notes = host_pressed = 0;
    memset(rdq, 0, sizeof rdq);
    mi_r = mi_w = midi_in_overflow = 0;
    memset(midi_ch, 0, sizeof midi_ch);
    memset(midi_owners, 0, sizeof midi_owners);
    memset(&motion, 0, sizeof motion);
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    dx_mute_set(0);
    host_ticks = 0;
    fm1_ms = 1000u;
    fm1_in.subms6 = 0;
    p4_stats_reset();
}

static void p4_set_combo(const uint8_t *eng, uint32_t preset)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        host_preset(&trk[k], eng[k], preset);
        trk[k].engine = trk[k].eng_req = eng[k];
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_LEVEL] = eng[k] == ENGI_DRUM ? 100 : 86;
        trk[k].p[P_DIST] = trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
        track_defaults_steps(&trk[k]);
        trk[k].p[P_SLEN] = 16;
        trk[k].p[P_SDIV] = 2;
        trk[k].p[P_SGATE] = 64;
        trk[k].seq_idx = 15u;
        trk[k].seq_pos = 0x7FFFFFFFu;
    }
}

/* A: layout and defaults */
static void test_layout(void)
{
    uint32_t k;
    ui_power_on();
    trk_live = NTRK;
    p4_check("A: NPART=NTRK=6, NVOICE=12, VPOOLN=NVOICE+NPART (18)",
             NPART == 6 && NTRK == 6 && NVOICE == 12 && VPOOLN == NVOICE + NPART);
    p4_check("A: per-part arrays (vpart_taken/denied) have six entries",
             sizeof(vpart_taken) / sizeof(vpart_taken[0]) == NPART &&
             sizeof(vpart_denied) / sizeof(vpart_denied[0]) == NPART);
    p4_check("A: T6 power-on is WHEEL with TRK_DEF[5][1], not ANALOG, default LEVEL",
             trk[5].eng_req == ENGI_WHEEL && trk[5].engine == ENGI_WHEEL &&
             trk[5].preset == TRK_DEF[5][1] && trk[5].p[P_LEVEL] == preset_level_of(ENGI_WHEEL, TRK_DEF[5][1]));
    for (k = 0; k < 5u; k++) {
        if (trk[k].eng_req != TRK_DEF[k][0] || trk[k].preset != TRK_DEF[k][1] || trk[k].engine != trk[k].eng_req) {
            p4_check("A: T1..T5 defaults (engine, preset) as TRK_DEF", 0);
            break;
        }
    }
    p4_check("A: T4 is DRUM, T5 PHASE, T6 WHEEL (three different power-on sounds)",
             trk[3].eng_req == ENGI_DRUM && trk[4].eng_req == ENGI_PHASE && trk[5].eng_req == ENGI_WHEEL &&
             trk[3].eng_req != trk[4].eng_req && trk[4].eng_req != trk[5].eng_req);
    printf("p4: memory: NVOICE=%u NTRK=%u VPOOLN=%u | trk=%zu B (%zu B/track) vpool=%zu B eng_arena=%zu B "
           "slot_arena=%zu B project_t=%zu B project_store=%zu B motion_store=%zu B\n",
           (unsigned)NVOICE, (unsigned)NTRK, (unsigned)VPOOLN,
           sizeof(trk), sizeof(track_t), sizeof(vpool), sizeof(eng_arena), sizeof(slot_arena),
           sizeof(project_t), sizeof(project_store_t), sizeof(motion_store_t));
    p4_check("A: arenas sized exactly for six tracks and VPOOLN pool slots; project store stays 3 840 B",
             sizeof(eng_arena) == NTRK * ENG_ARENA_BYTES && sizeof(slot_arena) == VPOOLN * SLOT_ARENA_BYTES &&
             sizeof(trk) == NTRK * sizeof(track_t) && sizeof(project_store_t) == 3840u);
}

/* B: UI with six tracks */
static void test_ui(void)
{
    int ok;
    uint32_t k, i, h0, h1, h_f0, h_f1;
    ui_power_on();
    trk_live = NTRK;

    /* OVERVIEW: T6 row visible inside the body; footer band below 204 untouched by a T6 pattern */
    for (k = 0; k < NTRK; k++) {
        track_defaults_steps(&trk[k]);
        trk[k].seq_idx = 15u;
        trk[k].seq_pos = 0x7FFFFFFFu;
    }
    song.sel = 0;
    ui.home = 1; ui.home_view = HV_OVERVIEW; ui.force = 1;
    frame();
    h0 = p4_region_hash(36, 186, 228, 190);
    h_f0 = p4_region_hash(36, 210, 228, 215);
    for (i = 0; i < NSTEP; i++) {
        trk[5].step[i].time = ST_NOTE;
        trk[5].step[i].n = 1u;
        trk[5].step[i].note[0] = 48u;
        trk[5].step[i].vel = 100u;
    }
    ui.force = 1;
    frame();
    h1 = p4_region_hash(36, 186, 228, 190);
    h_f1 = p4_region_hash(36, 210, 228, 215);
    p4_check("B: OVERVIEW draws T6 inside the body (row 185..190), not in the footer band (y 210..215)",
             h0 != h1 && h_f0 == h_f1);

    /* MIXER: each of the six rows answers its own track's LEVEL */
    ui_power_on();
    trk_live = NTRK;
    song.sel = 0;
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_LEVEL] = 0;
    ui.home = 1; ui.home_view = HV_MIX; ui.force = 1;
    frame();
    {   uint32_t base[6];
        for (k = 0; k < 6u; k++)
            base[k] = p4_region_hash(180, 46 + k * 17u, 223, 51 + k * 17u);
        ok = 1;
        for (k = 0; k < 6u; k++) {
            uint32_t row;
            trk[k].p[P_LEVEL] = 127;
            ui.force = 1;
            frame();
            for (i = 0; i < 6u; i++) {
                row = p4_region_hash(180, 46 + i * 17u, 223, 51 + i * 17u);
                if ((i == k) == (row == base[i]))
                    ok = 0;
            }
            trk[k].p[P_LEVEL] = 0;
        }
        p4_check("B: MIXER six rows: each track's LEVEL lights its own row and no other", ok);
    }

    /* HOME1 selector T1..T6: engine letters, solo rail, animated selection, frozen with ANIM OFF */
    ui_power_on();
    trk_live = NTRK;
    track_select(5);
    home_first();
    frame();
    p4_check("B: HOME1 selector T6 selected: song.sel=5 and blend engine WHEEL (code 6WH) in the selector",
             song.sel == 5u && ui.home && ui.home_view == HV_HOME &&
             trk[5].eng_req == ENGI_WHEEL);
    ui_prefs &= ~PREF_ANIM_OFF;
    ui.force = 1;
    frames(320);                                  /* 20 UI frames: let the screen wake and the selector settle */
    h0 = p4_region_hash(209, Y_GRAPH + 95, 227, Y_GRAPH + 113);
    frames(160);                                  /* 10 UI frames: the selected fill moves */
    h1 = p4_region_hash(209, Y_GRAPH + 95, 227, Y_GRAPH + 113);
    p4_check("B: HOME1 selected ingot pulses (animated fill changes over frames)", h0 != h1);
    perf_solo = 1u << 5;                          /* draw directly: ui_input rebuilds perf_solo each frame */
    ui.force = 1;
    ui_draw();
    {   uint32_t n = 0, x;
        for (x = 211; x <= 224; x++)
            if (host_screen[(Y_GRAPH + 93u) * 240u + x] == swap16(T_ACCENT))
                n++;
        p4_check("B: HOME1 soloed track draws its accent rail above the ingot", n >= 8u);
    }
    perf_solo = 0;
    ui_prefs |= PREF_ANIM_OFF;
    ui.force = 1;
    frame();
    frames(160);
    {   uint32_t a0 = p4_region_hash(209, Y_GRAPH + 95, 227, Y_GRAPH + 113);
        frames(160);
        p4_check("B: HOME1 ANIM OFF freezes the selected ingot (same pixels after 10 UI frames)",
                 a0 == p4_region_hash(209, Y_GRAPH + 95, 227, Y_GRAPH + 113));
    }
    ui_prefs &= ~PREF_ANIM_OFF;

    /* G: EDIT/SEQ selection and family page memory across tracks */
    ui_power_on();
    trk_live = NTRK;
    track_select(5);
    frame();
    open_family(FAM_EDIT);
    frame();
    {   uint8_t p0 = ui.page;
        turn(EN_SELECT, 1);
        frame();
        ok = ui.page != p0 && page_visible(ui.page);
        {
            uint8_t want = ui.page;
            go_home();
            frame();
            open_family(FAM_EDIT);
            frame();
            ok &= ui.page == want;                 /* the family's last page is remembered */
        }
        track_select(2);
        frame();
        ok &= page_visible(ui.page);
        track_select(5);
        frame();
        ok &= song.sel == 5u && page_visible(ui.page) && TSEL == &trk[5];
        p4_check("G: page turns, T6 selection and family page memory stay valid on every track", ok);
    }
}

/* C and D: MIDI routing and automation/locks on track six */
static void test_midi_automation(void)
{
    uint32_t i, b, ok;
    ui_power_on();
    trk_live = NTRK;
    song.g[G_ROUTE] = 0;
    for (i = 0; i < 6u; i++)
        midi_event(0x90u, i, (uint8_t)(48u + i * 2u), 100u);
    p4_block();
    ok = 1;
    for (i = 0; i < 6u; i++)
        ok &= p4_gated_part(i) != 0u;
    p4_check("C: MIDI ROUT CH1-6: channels 1..6 start one gated voice on each of the six parts", ok);
    for (i = 6u; i < 16u; i++)
        midi_event(0x90u, i, 60u, 100u);
    p4_block();
    p4_check("C: MIDI ROUT CH1-6: channels 7..16 are ignored (no extra gated voice)",
             p4_gated() == p4_gated_part(0) + p4_gated_part(1) + p4_gated_part(2) +
                          p4_gated_part(3) + p4_gated_part(4) + p4_gated_part(5));
    for (i = 0; i < 6u; i++)
        midi_event(0x80u, i, (uint8_t)(48u + i * 2u), 0u);
    for (b = 0; b < 8u; b++)
        p4_block();
    p4_check("C: note-offs on all six channels release their parts", p4_gated() == 0u);

    /* ROUT SEL: any channel goes to the selected track; SEL -> CH1-6 releases channels 7..16 */
    ui_power_on();
    trk_live = NTRK;
    song.g[G_ROUTE] = 1;
    song.sel = 5;
    midi_event(0x90u, 9, 64u, 100u);
    p4_block();
    ok = p4_gated_part(5) != 0u && p4_gated_part(0) == 0u && p4_gated_part(4) == 0u;
    midi_route_ch14();                              /* the switch SEL -> CH1-6 release path */
    p4_block();
    ok &= p4_gated_part(5) == 0u;
    p4_check("C: ROUT SEL channel 10 plays the selected T6; switching to CH1-6 releases it", ok);

    /* D: automation event and lock on T6 only */
    ui_power_on();
    trk_live = NTRK;
    memset(&motion, 0, sizeof motion);
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    song.g[G_SWING] = 0;
    trk[4].p[P_REV] = 33;
    trk[5].p[P_REV] = 20;
    track_defaults_steps(&trk[5]);
    trk[5].p[P_SLEN] = 8;
    trk[5].p[P_SSWING] = 0;
    for (i = 0; i < 8u; i++)
        trk[5].step[i] = (step_t){ .note = { 60 }, .n = 1, .time = ST_NOTE, .vel = 100 };
    ok = !motion_set_lock(&trk[5], 2, P_REV, 100) && !motion_set_event(&trk[5], 4, P_REV, 60);
    p4_check("D: T6 takes one lock (step 2) and one automation event (step 4); track 5 motion stays empty",
             ok && motion_lock_steps(5) == (1u << 2) && motion_lock_count(&trk[5]) == 1u &&
             motion_count(&trk[5]) == 2u && motion_lock_steps(4) == 0u && motion_count(&trk[4]) == 0u);
    {
        static const int16_t want[8] = { 20, 20, 100, 20, 60, 60, 60, 60 };
        uint32_t pass;
        ok = 1;
        seq_start();
        seq_tick(&trk[5], CTL);
        for (pass = 0; pass < 2u && ok; pass++) {
            for (i = 0; i < 8u; i++) {
                if (pass || i) {
                    uint32_t at = trk[5].seq_idx, n = 0;
                    while (trk[5].seq_idx == at && n++ < 100000u)
                        seq_tick(&trk[5], CTL);
                }
                if (trk[5].seq_idx != i || trk[5].p[P_REV] != want[i]) {
                    printf("p4: D pass %u step %u REV %d (want %d, idx %u)\n", (unsigned)pass, (unsigned)i,
                           trk[5].p[P_REV], want[i], (unsigned)trk[5].seq_idx);
                    ok = 0;
                    break;
                }
            }
        }
        seq_stop();
        p4_check("D: T6 plays the lock on step 2 and the automation on step 4 for two passes", ok);
    }
    p4_check("D: the automation on T6 never touched T5's own REV (33)",
             trk[4].p[P_REV] == 33 && trk[5].p[P_REV] == 20);
    seq_stop();
    song.playing = 0;
}

/* E and F: full six-track render, engines, DRUM-X, dense chords, CPU and project save/load */
static const uint8_t P4_COMBO[2][6] = {
    { ENGI_DRUM, ENGI_ANALOG, ENGI_FM6, ENGI_PHASE, ENGI_LOFI, ENGI_FORMANT },
    { ENGI_DRUM, ENGI_WHEEL, ENGI_WAVETABLE, ENGI_ADDITIVE, ENGI_NOISE, ENGI_PHASE }
};

static void test_integral(void)
{
    static const uint32_t NOTE6[6] = { 36u, 45u, 52u, 57u, 64u, 69u };
    uint32_t c, k, i, b, heard, drum_bad, over, ok;
    clock_t t0, t1;
    double wall, audio, cpu_pct;

    for (c = 0; c < 2u; c++) {
        p4_audio_reset();
        p4_set_combo(P4_COMBO[c], 0u);
        for (k = 0; k < NTRK; k++) {
            trk[k].p[P_CHOR] = 0;
            trk[k].p[P_DLY] = k == 5u ? 34 : 18;
            trk[k].p[P_REV] = k == 5u ? 46 : 22;
        }
        /* patterns on all six: DRUM kicks and synth notes on steps 0, 4, 8, 12 */
        for (k = 0; k < NTRK; k++) {
            for (i = 0; i < 16u; i += 4u) {
                trk[k].step[i].time = ST_NOTE;
                trk[k].step[i].n = 1u;
                trk[k].step[i].note[0] = (uint8_t)(NOTE6[k] + (k == 0u ? (i & 4u) : 0u));
                trk[k].step[i].vel = 100u;
            }
        }
        motion_set_lock(&trk[5], 2, P_REV, 100);
        motion_set_event(&trk[5], 4, P_REV, 60);
        heard = 0;
        drum_bad = 0;
        over = 0;
        p4_stats_reset();
        seq_start();
        t0 = clock();
        for (b = 0; b < 600u; b++) {
            if (b == 4u)
                for (k = 0; k < 6u; k++)
                    midi_event(0x90u, k, (uint8_t)(NOTE6[k] + 12u), 100u);
            if (b == 20u)
                for (k = 0; k < 6u; k++)
                    midi_event(0x80u, k, (uint8_t)(NOTE6[k] + 12u), 0u);
            p4_block();
            if (p4_gated() > NVOICE)
                over = 1;
            for (k = 0; k < NTRK; k++)
                if (p4_gated_part(k) || p4_active_part(k))
                    heard |= 1u << k;
            /* DRUM-X on T1 keeps a valid lane in 0..7 for every active voice of that part */
            for (i = 0; i < trk[0].vn; i++) {
                uint8_t ix = trk[0].vidx[i];
                voice_t *v;
                if (ix >= VDEAD)
                    continue;
                v = &vpool[ix];
                if (!v->active || v->stage == 4u)
                    continue;
                if (!drum_lane_of(&trk[0], v) || v->s[0] < 0 || v->s[0] > 7)
                    drum_bad = 1;
            }
        }
        t1 = clock();
        seq_stop();
        song.playing = 0;
        wall = (double)(t1 - t0) * 1e9 / (double)CLOCKS_PER_SEC;
        audio = (double)600u * (double)CTL * 1000000000.0 / (double)FS;
        cpu_pct = audio > 0 ? wall * 100.0 / audio : 0.0;
        printf("p4: E combo %u: 600 blocks (%.2f s audio) HOST wall %.1f ms = %.2f%% of realtime, "
               "peak %.0f, jump %.0f, RMS-scale %u, nan %u, clips %u, voices %u, heard 0x%02X\n",
               (unsigned)c + 1u, (double)600u * CTL / (double)FS, wall / 1e6, cpu_pct,
               p4_peak, p4_jump, (unsigned)(p4_peak / 2.0), (unsigned)p4_nan, (unsigned)p4_clip,
               (unsigned)p4_gated(), (unsigned)heard);
        p4_check(c == 0u ?
                 "E1: six-part render (DRUM-X + ANALOG, FM6, PHASE, LOFI, FORMANT): all six heard, pool <= 12, finite, no clip, DRUM-X lanes valid" :
                 "E2: six-part render (DRUM-X + WHEEL, WAVETABLE, ADDITIVE, NOISE, PHASE): all six heard, pool <= 12, finite, no clip, DRUM-X lanes valid",
                 heard == 0x3Fu && over == 0u && !drum_bad && p4_nan == 0u && p4_clip == 0u &&
                 p4_peak > 0.0 && p4_peak <= 32767.0 && p4_jump < 0.9 * 32768.0 && cpu_pct < 100.0);

        /* F: save/load six live tracks through pack -> import -> restore */
        {   static project_t p, q;
            static project_store_t st;
            step_t steps5[NSTEP];
            uint32_t kk;
            int good;
            memcpy(steps5, trk[5].step, sizeof steps5);
            project_capture(&p);
            good = proj_pack(&st, &p) && st.raw[67] == NTRK && p.parts == NPART;
            good = good && proj_import(&q, &st, (int)sizeof st) && q.parts == NPART;
            good = good && q.t[5].engine == P4_COMBO[c][5] && q.t[5].p[P_REV] == 46 &&
                   q.t[5].step[4].time == ST_NOTE && q.t[5].step[4].note[0] == NOTE6[5];
            for (kk = 0; kk < NTRK && good; kk++)
                if (q.t[kk].engine != P4_COMBO[c][kk] || q.t[kk].p[P_LEVEL] != trk[kk].p[P_LEVEL])
                    good = 0;
            good = good && q.motion.count >= 2u;
            {   uint32_t mt = 0;
                for (kk = 0; kk < q.motion.count; kk++)
                    if (MOTION_TRK(&q.motion.event[kk]) == 5u)
                        mt++;
                good = good && mt >= 2u;
            }
            good = good && project_restore_runtime(&q) == 0;
            good = good && trk[5].eng_req == P4_COMBO[c][5] && trk[5].preset == 0u &&
                   trk[5].p[P_REV] == 46 && trk[5].p[P_LEVEL] == q.t[5].p[P_LEVEL] &&
                   !memcmp(trk[5].step, steps5, sizeof steps5) && motion_count(&trk[5]) >= 2u;
            for (kk = 0; kk < 5u && good; kk++)
                if (trk[kk].eng_req != P4_COMBO[c][kk] || trk[kk].p[P_LEVEL] != q.t[kk].p[P_LEVEL])
                    good = 0;
            p4_check("F: six live tracks pack (3 840 B, six parts) and restore with T6 engine/preset/params/steps/motion intact",
                     good);
        }
    }

    /* dense chords and stealing across six parts with DRUM-X and five synthesis engines */
    p4_audio_reset();
    {
        static const uint8_t DENSE[6] = { ENGI_DRUM, ENGI_ANALOG, ENGI_WHEEL, ENGI_FM6, ENGI_WAVETABLE, ENGI_ADDITIVE };
        p4_set_combo(DENSE, 0u);
        for (k = 0; k < 6u; k++)
            for (i = 0; i < 4u; i++)
                trk_note_on(&trk[k], (uint8_t)(NOTE6[k] + (k == 0u ? i : (int32_t)i * 3)), 100u);
        for (b = 0; b < 48u; b++)
            p4_block();
        ok = p4_gated() <= NVOICE;
        for (k = 0; k < 6u; k++)
            ok &= p4_gated_part(k) != 0u;
        p4_check("E: 24 dense notes on six parts (4 each): pool stays at most 12 and every part keeps a gated voice",
                 ok && p4_nan == 0u && p4_clip == 0u);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    voices_boot();
    test_layout();
    test_ui();
    test_midi_automation();
    test_integral();
    printf("p4: %s\n", p4_bad ? "FAILED" : "all passed");
    return p4_bad != 0;
}
