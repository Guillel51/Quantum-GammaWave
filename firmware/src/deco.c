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
static __attribute__((noinline)) void pg_head(const char *ttl, const char *val, uint16_t vc)
{
    cv_rect(PANEL_X0 + 6, 1, PANEL_W - 12, 1, T_RAISE);
    title_3d(PANEL_X0 + 3, 3, &AF_S, ttl, T_THEME, T_SURF, 0);
    cv_rect(PANEL_X0 + 2, 17, 228, 1, ux_mix(T_SURF, T_BG, 70));
    cv_text_r(226, 3, &AF_S, val, vc, T_SURF);      /* every caller passes a string; an empty one draws nothing */
}

/* (FASE 5 visual 2026-12-15) The MIN and MAX marks of a card's knob gauge: two 1 px ticks at its two ends. */
static __attribute__((noinline)) void ux_gauge_marks(int32_t y, int32_t gw)
{
    cv_rect(4, y - 1, 1, 5, T_MID);
    cv_rect(5 + gw, y - 1, 1, 5, T_MID);
}
