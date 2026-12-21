/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (v3.5.11) THE PATTERN PAGE'S STEP GRID, IN THE SEQUENCER'S OWN FILE.
 *
 * It draws seq_steps() and the step frame and nothing else, so it is charged to the sequencer series
 * (`tools/budget.py`: graph + sequencer), which had 830 B free, instead of to the pages series, which is
 * the one the delay page's clock grid just spent its last bytes on. ui_graph.c keeps its dispatcher and
 * declares the prototype; the unity build makes the helpers it shares visible.
 */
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
