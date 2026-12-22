/* (FASE 5 visual 2026-12-15) THE TWO SHARED DECORATIONS OF THIS PHASE: the engine icon's bevel plate and the
 * page header in relief. They sit together here -- included after icons.c and before ui_graph.c/ui_draw.c -- so
 * the two consumers call one body each instead of carrying a copy. This file carries no module of its own: the
 * cost is attributed to `core + unattributed` (the one window with room under its cap), ui and graph keep
 * their caps without moving. */

#if FELUCCA_ICONS
/* Same cell, same place and same glyph as cv_icon_bands: behind the glyph a raised face with a lit top and a
 * shaded foot, mixed from the palette's own tokens, so the engine's mark reads as a tile and not as ink printed
 * on the page. Used in the footer row and in the header; the glyph is centred exactly as cv_icon_bands centres
 * it. noinline: one body for both callers (without it the two sites got a copy each). */
static __attribute__((noinline)) int32_t cv_icon_eng(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size,
                                                       uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t b[4], sz;
    uint32_t zs = size;
    uint16_t face;
    if (icon_cell(&zs, id) < 0)
        return 0;
    sz = (int32_t)zs;
    icon_ink(zs, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    face = ux_mix(bg, T_SURF, 78);
    cv_rect(x, y, sz, sz, face);
    cv_bevel(x, y, sz, sz, ux_mix(face, T_TEXT, 30), ux_mix(face, T_BG, 55));
    return cv_icon_bands(x, y, 0, 0, zs, id, fg, face);
}
#else
static int32_t cv_icon_eng(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg,
                           uint16_t bg)
{ (void)x; (void)y; (void)w; (void)h; (void)size; (void)id; (void)fg; (void)bg; return 0; }
#endif

/* (ETAPA 1 2026-12-09) THE SIX ENGINE PAGES THAT PRINT A HEADER NOW SHARE ONE. The title sat at y=3 and the
 * amount string shared the row, both under the plate's 5 px top arc: the caps of the first letters and the last
 * figure were cut by the corner, and on TONE the four amounts ran into it. Here the title sits at y=6, the
 * values right-align at y=6 with a 4 px gap the arc never reaches, and a rule at 15 separates the head from the
 * drawing. (FASE 5 visual 2026-12-15) The header is in relief: a lit top lip, the title in title_3d and the
 * rule in shadow. */
static __attribute__((noinline)) void ux_gradbar(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t rev);
static __attribute__((noinline)) void pg_head(const char *ttl, const char *val, uint16_t vc)
{
    cv_rect(PANEL_X0 + 6, 1, PANEL_W - 12, 1, T_RAISE);
    title_3d(PANEL_X0 + 3, 3, &AF_S, ttl, T_THEME, T_SURF, 0);
    /* (v3.5.19) THE RULE UNDER THE TITLE FITS THE PLATE, AND IT HAS A GRADIENT. It was `PANEL_X0 + 2, 228`: the
     * plate is PANEL_W = 220 wide from PANEL_X0 = 10, so the rule ran from x 12 to x 240 and the last 10 px fell
     * outside the plate -- the drawing's own clip is the plate's box, which is what left it short at the right edge
     * and made it read as cut. It is PANEL_W - 4 now, from the same 2 px inset, and the shared gradient helper
     * paints it: dim at the title's side, the page's ink at the right end, the same four-pixel steps DIST's and
     * MASTER EQ's bars already use, so no new drawing code and no per-column cost. */
    ux_gradbar(PANEL_X0 + 2, 17, PANEL_W - 4, 1, ux_mix(T_SURF, T_THEME, 55), 0);
    cv_text_r(226, 3, &AF_S, val, vc, T_SURF);      /* every caller passes a string; an empty one draws nothing */
}

/* (v3.5.7) A BAR THAT MOVES GETS A GRADIENT, IN FOUR-PIXEL STEPS. Three pages drew a moving bar as one flat
 * rect: DIST's TONE / LEVEL bar and MASTER EQ's boost and cut. Eleven ux_mix calls and no table: the bar is
 * painted in 4 px slices from the dim end to the lit one, which is the cheapest gradient this panel has
 * (drawing it a column at a time would be eighty rects for a difference nobody sees at 240 px). `rev` puts the
 * lit end on the left, which is how a cut reads: the further from 0 dB, the brighter. */
static __attribute__((noinline)) void ux_gradbar(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t rev)
{
    int32_t i, n, lo;
    if (w <= 0 || h <= 0)
        return;
    n = w > 1 ? w - 1 : 1;
    lo = ux_mix(c, T_BG, 62);
    for (i = 0; i < w; i += 4) {
        int32_t len = w - i < 4 ? w - i : 4;
        int32_t k = i * 255 / n;
        cv_rect(x + i, y, len, h, ux_mix(lo, c, rev ? 255 - k : k));
    }
}

/* (FASE 5 visual 2026-12-15) The MIN and MAX marks of a card's knob gauge: two 1 px ticks at its two ends. */
static __attribute__((noinline)) void ux_gauge_marks(int32_t y, int32_t gw)
{
    cv_rect(4, y - 1, 1, 5, T_MID);
    cv_rect(5 + gw, y - 1, 1, 5, T_MID);
}

/* (FASE 7, 2026-12-20) THE WAVETABLE PHASE FIGURE, MOVED HERE FROM ui_tech.c. It had one call site and the
 * compiler copied it into graph_tech, so its bytes were charged to the graph window, which had 12 B of margin
 * and a phase waiting for 200. This file carries no module of its own: the cost goes to `core + unattributed`,
 * the window with room. noinline is what makes the move real -- without it the call site would carry a copy
 * again. Same nine points, same two rules, same word: the pixel gate sees no change.
 * (v3.5.2) WAVETABLE > PHASE HAD NO PICTURE OF ITS OWN. The page is GR_WTPHASE and no graph table entry draws it;
 * until now the generic NOTE/FREE pill was the only thing that changed, and it also covered the mode word. This is
 * the mode's own cycle: four laws, nine points each, on the page's floor. SINE keeps the engine's plain warp; KNEE
 * bends early, HOLD steps, X2 reads two cycles. One text and nine lines: the page answers MODE and nothing is hidden. */
static __attribute__((noinline)) void tech_wtphase(const track_t *t, uint16_t c)
{
    static const int8_t P[4][9] = {
        {0, 21, 30, 21, 0, -21, -30, -21, 0},
        {0, 9, 24, 30, 22, 2, -18, -30, -28},
        {0, 0, 18, 18, -12, -12, 26, 26, 0},
        {0, 30, 0, 30, 0, 30, 0, 30, 0},
    };
    static const char *const N[4] = {"SINE", "KNEE", "HOLD", "X2"};
    int32_t m = clamp((int32_t)t->p[P_LRTRG], 0, 3), i, x0 = PANEL_X0 + 6, w = PANEL_W - 12, y0 = 60, px = 0, py = 0;
    cv_text(84, 4, &AF_S, N[m], T_THEME);
    cv_rect(x0, y0 + 2, w, 1, ux_mix(T_BG, T_TEXT, 28));
    /* (v3.5.7) KNEE, HOLD AND X2 GET THEIR OWN RELIEF, AND SINE KEEPS THE FRAME IT HAD. The three that are not a
     * sine cast the curve's own shadow two rows under it, so the trace stands on the floor instead of being printed
     * on it, and each marks what makes it itself: KNEE the corner where it bends, HOLD a lit tread under every flat,
     * X2 the boundary where the second cycle begins. Same nine points and same two rules: the figure it had, with
     * depth, not a second drawing to pay for. */
    /* (v3.5.6) ONE WALK, NOT TWO. The shadow was a second nine-point loop that repeated the same x, y of the
     * lit one: on the AC791N that is a whole second body for a picture that fits in one pass. The shadow of a
     * segment is drawn before its line, as before, and the two never overlap (the shadow starts two rows under
     * the point its line starts at), so the four frames of the page are byte for byte the same. */
    uint16_t dim = ux_mix(T_BG, c, 26);
    for (i = 0; i < 9; i++) {
        int32_t x = x0 + i * w / 8, y = y0 - P[m][i];
        if (i) {
            if (m)
                cv_line_t(px, py + 2, x, y + 2, dim, 1);
            cv_line_t(px, py, x, y, c, 2);
        }
        px = x;
        py = y;
    }
    cv_rect(x0 - 2, y0 - 32, 1, 64, ux_mix(T_BG, T_TEXT, 18));   /* the phase axis, so the bend has a reference */
    if (m == 1)                                                  /* KNEE: the corner is the law */
        cv_rrect(x0 + 3 * w / 8 - 2, y0 - P[1][3] - 2, 5, 5, 2, T_TEXT, T_SURF);
    else if (m == 2)                                             /* HOLD: a tread under every flat, along the flat
                                                                  * itself -- drawn a half-step too wide it read as a
                                                                  * stray line floating past the step */
        for (i = 0; i < 4; i++)
            cv_rect(x0 + i * 2 * w / 8, y0 - P[2][i * 2] + 2, w / 4 + 1, 1, ux_mix(T_BG, c, 44));
    else if (m == 3)                                             /* X2: the second cycle starts here */
        cv_rect(x0 + w / 2, y0 - 32, 1, 64, ux_mix(T_TEXT, c, 50));
}

/* (FASE 7, 2026-12-20) THE FX BADGE AND THE PLOT FRAME, moved here from ui_tech.c with tech_wtphase above: both
 * had a symbol of their own, so their bytes leave the graph window whole (32 + 94 B). A prototype for the body
 * they call, which stays where it belongs; the two call sites and the pixels do not change. */
static void fx_emblem_ph(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl, int32_t ph);
static __attribute__((noinline)) void fx_emblem(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl)
{
    fx_emblem_ph(x, y, s, kind, lvl, (int32_t)(ui.frame & 63u));
}
static __attribute__((noinline)) void tk_axes(int32_t x0, int32_t y0, int32_t x1, int32_t y1)   /* a plot's frame: corner ticks, the axes */
{
    int32_t k;
    cv_rect(x0, y1, x1 - x0, 1, T_RAISE);
    cv_rect(x0, y0, 1, y1 - y0, T_RAISE);
    for (k = 0; k < 2; k++)
        cv_rect(k ? x1 : x1 - 4, y0, k ? 1 : 5, k ? 5 : 1, T_RAISE);
}
