/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Sequential pages moved out of ui_graph.c: MUTATE and SL PITCH are self-contained drawings that
 * share the page studio's helpers; keeping them here leaves ui_graph.c (the pages module) inside
 * its XIP cap while the image stays under the app budget. */
/* (0.6.43) SEQ > MUTATE: a row a track, the next 32 bars: SOUND's changes an orange mark on top, PATTERN's a violet one
 * under it; the bar now ACCENT; the selected track's row lit; ORBIT / DRIFT at the right; FROZEN over it all */
static __attribute__((noinline)) void graph_mutate (const track_t *gt, uint16_t gc) {
    uint32_t k, b, now = song.playing ? bar_n : 0u;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        uint32_t s = MUT_BARS[(uint32_t)clamp(t->p[P_MSND], 0, 6)], q = MUT_BARS[(uint32_t)clamp(t->p[P_MPAT], 0, 6)];
        int32_t y = 4 + (int32_t)k * 16, on = (s || q) && k < trk_live;
        char nm[3] = {'T', (char)('1' + k), 0};
        cv_text(PANEL_X0, y + 1, &AF_S, nm, k == song.sel ? T_THEME : on ? T_MID : T_DIM);
        for (b = 0; b < 32u; b++) {
            uint32_t bar = now + 1u + b;
            int32_t x = PANEL_X0 + 22 + (int32_t)b * 5;
            cv_rect(x, y + 6, 4, 1, T_RAISE);
            if (on && s && bar % s == 0u) cv_rect(x, y + 1, 4, 4, mut_freeze ? T_DIM : heat_col(190));
            if (on && q && bar % q == 0u) cv_rect(x, y + 8, 4, 4, mut_freeze ? T_DIM : heat_col(90));
        }
        cv_text_r(PANEL_X0 + PANEL_W, y + 1, &AF_S, t->p[P_MMODE] ? "DRIFT" : "ORBIT",
                  k == song.sel ? T_ACCENT : T_DIM, T_SURF);
    }
    cv_rect(PANEL_X0 + 22, 2, 4, 96, surf_tint( T_ACCENT, 12 + (clamp((int32_t)TSEL->p[P_MAMT], 0, 127) >> 1)));   /* (the next bar's column) */
    if (mut_freeze) cv_text(PANEL_X0 + 70, 98, &AF_S, "FROZEN  [OCT-]", T_ACCENT);
}


/* SL PITCH (JIANT 0.6.3): the repeats' 16 pitch steps as bars from the middle (+-24 semitones), past LEN dim, the one
 * KNOB 2 edits underlined, the one playing (STUT running) lit */
static __attribute__((noinline)) void graph_slpitch (const track_t *gt, uint16_t c) {
    uint32_t i, len = (uint32_t)clamp(song.g[G_SLPLEN], 1, 16), now = song.g[G_SLMODE] == SL_STUT ? sl.idx % len : 0xFFu;
    int32_t y0 = 46, hmax = 38;
    cv_rect(10, y0, 220, 1, T_RAISE);
    cv_rect(218, 10, 10, 4, song.g[G_SLPQ] ? T_ACCENT : T_RAISE);
    for (i = 0; i < 16u; i++) {
        int32_t x = bar_x(i), v = song.g[G_SLP0 + i], h = v * hmax / 24;
        uint16_t col = i >= len ? T_RAISE : i == now ? T_ACCENT : ux.chamfer ?
                       heat_col(128 + v * 5) : c;
        if (h > 0)
            cv_rrect(x, y0 - h, 9, h, 2, col, T_SURF);
        else if (h < 0)
            cv_rrect(x, y0 + 1, 9, -h, 2, col, T_SURF);
        else
            cv_rect(x, y0 - 1, 9, 3, col);
        if (i == sl_ui_step)
            cv_rect(x, y0 + hmax + 6, 9, 2, T_TEXT);
    }
}

/* (v3.5.11) THE PATTERN PAGE'S STEP GRID, MOVED OUT OF ui_graph.c. It is a sequencer drawing: it reads
 * seq_steps() and the step frame and nothing else, and it is charged to the series that owns the steps. The
 * pages module keeps the bytes for the delay page's clock grid; the sequencer series had 818 B free. */
static __attribute__((noinline)) void graph_steps(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN];
    int32_t sm = graph_ht < 100;                     /* MENU > LARGE's strip: rows 14 px apart, bars 10 px */
    int32_t bh = sm ? 10 : 14, pitch = sm ? 14 : 24, y0 = sm ? 2 : 4;
    for (i = 0; i < NSTEP; i++) {
        int32_t x = bar_x(i), y = y0 + (int32_t)(i / 16u) * pitch;
        const step_t *st = &seq_steps(t)[i];
        if (i >= len)
            continue;
        if (i % 16u == 0u && i + 16u <= len)
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS | AL_N(16), "step bars' row centred");
        if (step_on(st))
            cv_rrect(x, y, 9, bh, 2, step_heat(st, st->flags & SF_ACCENT, c), T_SURF);
        else if (st->time == ST_TIE)
            cv_rrect(x, y + bh - 6, 9, 6, 1, T_MID, T_SURF);
        else
            cv_rrect(x, y + bh - 3, 9, 3, 1, T_RAISE, T_SURF);
        if (i == ui.cursor)
            cv_rect(x, y + bh + 2 - sm, 9, 2, T_ACCENT);
        else if (song.playing && i == seq_src(t, t->seq_idx))
            cv_rect(x, y + bh + 2 - sm, 9, 2, T_TEXT);
    }
    if (graph_ht >= 100) {                          /* the page's four values, one bar each */
        const page_t *pg = cur_page();
        int32_t sum = ((uint16_t)t->p[pg->id[0]] & 127) + ((uint16_t)t->p[pg->id[1]] & 127)
                    + ((uint16_t)t->p[pg->id[2]] & 127)
                    + (pg->id[3] < P_COUNT ? ((uint16_t)t->p[pg->id[3]] & 127) : 0);
        cv_rect(PANEL_X0 + 4, 95, sum >> 3, 3, T_ACCENT);
    }
}
