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
    cv_rect(PANEL_X0 + 22, 2, 4, 96, surf_tint( T_ACCENT, 25));   /* (the next bar's column) */
    {   int32_t amt = clamp((int32_t)TSEL->p[P_MAMT], 0, 127);
        cv_rect(PANEL_X0, 98, PANEL_W, 2, T_RAISE);
        cv_rect(PANEL_X0, 98, amt * PANEL_W / 127, 2, T_ACCENT);
    }
    if (mut_freeze) cv_text(PANEL_X0 + 70, 98, &AF_S, "FROZEN  [OCT-]", T_ACCENT);
}


/* SL PITCH (JIANT 0.6.3): the repeats' 16 pitch steps as bars from the middle (+-24 semitones), past LEN dim, the one
 * KNOB 2 edits underlined, the one playing (STUT running) lit */
static __attribute__((noinline)) void graph_slpitch (const track_t *gt, uint16_t c) {
    uint32_t i, len = (uint32_t)clamp(song.g[G_SLPLEN], 1, 16), now = song.g[G_SLMODE] == SL_STUT ? sl.idx % len : 0xFFu;
    int32_t y0 = 46, hmax = 38;
    cv_rect(10, y0, 220, 1, T_RAISE);
    cv_text_r(228, 8, &AF_S, clamp((int32_t)song.g[G_SLPQ], 0, 1) ? "SCL" : "CHR", T_ACCENT, T_SURF);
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
