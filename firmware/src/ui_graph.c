/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI: the panel (Y_GRAPH .. Y_GRAPH + H_GRAPH) between the cards and the footer: a SURF area
 * (rounded, on BG) holding the page graphs (ADSR, LFO, steps, piano roll, drum grid, scale, FX, SLICER,
 * MOD, lists: presets, user presets, patterns, project slots, song), the HOME oscilloscope, the
 * instrument diagrams; the MIXER page draws four SURF columns instead. Each graph is redrawn only when
 * graph_signature() changes. The look:
 * curves THEME (2 px), guides and empty marks RAISE, captions MID / DIM, the active thing ACCENT,
 * bars rounded; a list's selected row is a THEME bar with INK text. */
/* (3.3.40) THE WELL AND ITS FILL ARE ONE CALL. Six pages drew a gauge as two cv_rect calls with the same
 * four coordinates -- the well in RAISE, then the level -- and scaled the value by 127 or 255 in each of
 * them, so the same divide was compiled once per page. Here it is once, and each site is one call. */
/* (3.3.40) THE SAME DIVIDE FOURTEEN TIMES. v * 100 / 127 -- the percent of a 0..127
 * parameter -- was written inline on every page that shows one. A signed divide by 127
 * is a multiply-high and a shift with the sign fix, some 24 B at each site; here it is
 * once, and the call is the rest. */
static __attribute__((noinline)) int32_t pct127(int32_t v) { return v * 100 / 127; }
static __attribute__((noinline)) int32_t pct_r(int32_t v) { return (p127(v) * 100 + 63) / 127; }

static __attribute__((noinline)) void cv_gauge(int32_t x, int32_t y, int32_t w, int32_t h,
                                               int32_t v, int32_t max, uint16_t track, uint16_t fill)
{
    cv_rect(x, y, w, h, track);
    if (v > 0)
        cv_rect(x, y, v > max ? w : v * w / max, h, fill);
}
#define GOY 11                                       /* graphs drawn on a 100 px scale sit at y 11..111 */
/* (FASE 2/3, 2026-12-14) THE PANEL'S OWN RULES. Ten graphs draw one 220 px line across the body -- a floor, a
 * centre, a 0 dB mark -- and each site set the same five arguments for a different y. One call, two arguments,
 * the way pct127() and cv_gauge() above already do it. */
static __attribute__((noinline)) void panel_rule(int32_t y, uint16_t col) { cv_rect(PANEL_X0, y, PANEL_W, 1, col); }
/* the height ADSR and LFO are drawn on: 100 px, or (MENU > LARGE's strip: draw_graph) the strip's ~ 56 */
static int32_t graph_ht = 100;
static uint8_t flt_moving;
/* (v2.42.11) ui_tech.c is compiled into this file (see the include at the end), and its FX badges live there; the
 * chorus sweep draws its own badge now, so the declaration has to come before the use. */
static void fx_emblem(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl);
/* (v3.3.40) the same badge, with the phase of the repeat it draws instead of the frame counter */
static void fx_emblem_ph(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl, int32_t ph);
#include "rowb.h"                              /* JIANT FM's organic line art (drawn by code) */
#include "ui_fm6op.c"                                /* (0.6.10, from Felucca 1.5) EDIT > OPERATOR, OP ENV, OPERATOR 2 */
static uint16_t heat_col(int32_t v);
/* GAMMA / JIANT (thermal): a curve's colour at canvas row y, hot at the top (y0) and cold at the bottom (y1); else c */
static uint16_t heat_y(int32_t y, int32_t y0, int32_t y1, uint16_t c)
{
    return ux.chamfer && y1 > y0 ? heat_col(24 + (y1 - y) * 232 / (y1 - y0)) : c;
}
/* GAMMA / JIANT: a hit or note as hot as it plays (velocity x chance; an accent white hot); else ACCENT or c */
static uint16_t step_heat(const step_t *st, int acc, uint16_t c)
{
    int32_t v = (st->vel ? st->vel : 100) * (int32_t)step_chance(st) / 100;
    if (!ux.chamfer)
        return acc ? T_ACCENT : c;
    return heat_col(acc ? 236 : 40 + v * 160 / 127);
}
#include "ui_being.c"                                /* (JIANT 0.5) the beings: the engine pages' creatures */

/* Matches voice.c: attack is linear, decay and release are exponential
 * (env += (target - env) * k each tick, ~99 % after the set time). Time
 * axis is the parameter value (the times themselves are exponential). */
#define ENV_K(n) (32768 - 150733 / (n))            /* the exp(-4.6 / n) step: the curve's own factor, one place */
/* (v1.12) WHERE THE VOICE IS ON A DRAWN EXPONENTIAL, IN THE CURVE'S OWN TERMS. The playhead used to place itself by
 * inverting a straight line -- (1000 - lvl) * n / (from - to) -- while the curve it sits on decays by ENV_K every
 * sample: with the default decay the dot ran up to thirteen pixels ahead of the ink, and on a release the same.
 * This walks the same recurrence the drawing loop walks, sample by sample, and interpolates between the two samples
 * the level falls between, so the dot is on the curve by construction. `from` > `to`, both 0..1000, n >= 1. */
static int32_t env_x_of(int32_t lvl, int32_t n, int32_t from, int32_t to)
{
    int32_t i, e = 32768, k = ENV_K(n), prev = from, px = 0, ok = 0;
    if (lvl >= from)
        return 0;                                  /* still at the section's first sample */
    if (lvl <= to)
        return n;                                  /* past its last */
    for (i = 1; i <= n; i++) {
        int32_t lv;
        e = (e * k) >> 15;
        lv = to + ((from - to) * e >> 15);
        if (lv <= lvl) {                           /* between sample i-1 (prev) and i (lv) */
            int32_t d = prev - lv;
            px = (i - 1) * 100 + (d > 0 ? (prev - lvl) * 100 / d : 0);   /* samples and hundredths, one unit */
            ok = 1;
            break;
        }
        prev = lv;
    }
    if (!ok)
        px = n * 100;
    return px < 0 ? 0 : (px > n * 100 ? n * 100 : px);   /* hundredths of a sample: the caller divides */
}

/* (v2.0.1) THE FX PAGES KEEP ui_tech.c's GRAPHS. For a while these six pages were redirected to a set of static
 * drawings added here, which hid the technical graphs (tech_dly, tech_rev, tech_chorus, tech_master) that already
 * answered the same knobs with animation. They are back in charge: the pages are GR_NONE again, ui_tech.c draws
 * them from the page id, and tests/ui_test's "the rings follow the bus's return" is the gate that caught it. */
/* (v2.2) QUANTUM DEPTH. The ENV screen asked for the one thing a flat curve cannot say: that these shapes stand in
 * space, one behind another. A real 3D engine is out of the question on this part (no matrix unit worth the flash,
 * and every curve would cost a transform a point), so this is the old trick, done once and reused: a layer is the
 * SAME curve drawn smaller, lifted and shifted a step for every layer behind it, mixed towards the palette's cool end,
 * and the front one is drawn 2 px with a lit floor under it while the ones behind are 1 px and dimmer. It is pure 2D
 * geometry -- scale, shear, lift, colour -- so the cost of a layer is the cost of a polyline.
 *
 * Two rules keep it honest: the levels come from a function the page passes in (never from a timer), and the buffer is
 * one static array of samples, filled per layer and never allocated. The page asks for the curve once and gets the
 * whole stack; nothing here knows what an envelope, an LFO or a chorus is. */
#define QZ_N 81                                     /* samples a layer: 2.7 px apart across the 220 px panel --
                                                     * twice the 41 the stack had, so the arm of an attack is an
                                                     * arm and not a staircase; not more, because at 111 the
                                                     * compiler unrolls these loops and the image grows 1 776 B */
#define QZ_LAYERS 6                                 /* (v2.3.4) the most layers a page has asked for */
static int16_t qz_v[QZ_N];                          /* one layer's levels, 0..1000 (82 B, shared by every page) */
typedef struct {
    int32_t x0, y0, w, h;                           /* the FRONT layer's box: x0,y0 its left foot, w x h */
    int32_t n;                                      /* layers, 1..QZ_LAYERS */
    int32_t dx, dy;                                 /* what a layer recedes: this many px right, this many up */
    int32_t sx, sy;                                 /* and this many per-mille smaller (60 = 6 %) */
    uint16_t front, back;                           /* the colour ramp: the front is the page's own ink */
    uint16_t glow;                                  /* the front layer's floor, 0 for none */
} qz_t;
/* the level of a curve, 0..1000, at u = 0..1000 across the layer: k is which layer (0 = front) */
typedef int32_t (*qz_lvl_t)(void *ctx, int32_t k, int32_t u);
/* (v2.3.3) THE STACK GOES DARK, NOT COOL. A layer behind is the same curve one step further away, and distance on a
 * 16-bit panel reads as a darker line, not as a bluer one: each repetition mixes further towards the page's own
 * ground -- T_BG, so MONO stays black and PAPER fades towards its paper instead of towards white-on-white -- with
 * the step set so the second layer is already clearly behind and the fifth is barely there. */
static uint16_t qz_ink(const qz_t *q, int32_t k)
{
    int32_t pct;
    (void)q->back;
    if (k <= 0 || q->n < 2)
        return q->front;
    pct = 58 - (k - 1) * 44 / (q->n - 1);           /* 58 % down to 14 % over however deep the stack is */
    return bg_tint( q->front, pct < 14 ? 14 : pct);
}
/* (v2.3.3) A LAYER FURTHER BACK IS DRAWN DARKER, NOT MERELY THINNER. MORPH and TILT keep the pass state of the two
 * layers they stand behind the front one, and each of them spans a fraction of the panel (`sy`): that fraction is the
 * depth it sits at, so the ink fades in the same order the layers recede -- the near one still reads, the far one is
 * a shade above the page's ground. */
static __attribute__((noinline)) uint16_t qz_back_ink(uint16_t ink, int32_t sy)
{
    int32_t pct = 46 + (sy - 700) * 40 / 300;       /* sy 760 -> 54 %, 880 -> 70 %, 1000 -> 86 % */
    return bg_tint( ink, pct < 18 ? 18 : (pct > 94 ? 94 : pct));
}
static __attribute__((noinline)) void qz_set(qz_t *q, int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t n, uint16_t front, uint16_t back)
{
    q->x0 = x0;
    q->y0 = y0;
    q->w = w < 8 ? 8 : w;
    q->h = h < 8 ? 8 : h;
    q->n = n < 1 ? 1 : (n > QZ_LAYERS ? QZ_LAYERS : n);
    /* (v2.3.3) MORE DEPTH, AND INSIDE THE PANEL. Each layer steps a sixteenth of the panel right and a fourteenth of
     * its height up, and shrinks 9.5 %: the shrink lowers the layer's top by more than the lift raises it, so the
     * four back curves stay inside the box instead of walking out through its top edge (the first cut lifted a
     * quarter of the height a layer and the back two were cut off at the frame). */
    q->dx = q->w / 16;                              /* the shear: each layer steps right ... */
    q->dy = q->h / 14;                              /* ... and up, so the stack has a vanishing point */
    q->sx = 95;                                     /* and shrinks 9.5 % a layer: the depth is real geometry */
    q->sy = 95;
    q->front = front;
    q->back = back;
    q->glow = bg_tint( front, 24);
}
static __attribute__((noinline)) void qz_curve(const qz_t *q, qz_lvl_t fn, void *ctx)
{
    int32_t k, i;
    /* (v2.25.0) THE FRONT CURVE STANDS ON A GRADED FLOOR, NOT A BAR. The under-glow was two rows of one flat colour,
     * so at a short attack -- where the curve's own rise is a clean vertical edge -- the strip under it read as a
     * hard band that ended where the ink ended, and the depth stack had nothing under its front layer to stand on.
     * Three rows now, each mixed further into the page's ground (the same T_BG mix the depth layers use, so MONO
     * stays black and PAPER fades towards its paper): the floor follows the curve and dissolves into the page
     * instead of stopping at a line. Two more ux_mix() calls per curve, computed once, and one more 1-row rect a
     * sample in the front layer only. */
    uint16_t gl0 = q->glow, gl1 = 0, gl2 = 0;
    if (gl0) {
        gl1 = bg_tint( gl0, 38);
        gl2 = bg_tint( gl0, 76);
    }
    /* (FASE 4/10) THE STACK IS ONE CURVE IN EVERY LAYER. Every page that calls qz_curve -- ADSR, LOFI's T.CLK,
     * ENV/LFO DEST -- gives all its layers the same shape (the layers differ only in size, lift and ink; env_lvl,
     * lofi_ramp_lvl and dest_cycle all ignore k). Sampling the level function once here instead of once per layer
     * removes 405 env_lvl calls from a six-layer ADSR and 162..243 from the three-layer pages, with the same qz_v
     * values and the same pixels. */
    for (i = 0; i < QZ_N; i++)
        qz_v[i] = (int16_t)p1000(fn(ctx, 0, i * 1000 / (QZ_N - 1)));
    for (k = q->n - 1; k >= 0; k--) {                /* back to front, so the near layer is never covered */
        int32_t sw = q->w * 1000 / (1000 + k * q->sx);
        int32_t sh = q->h * 1000 / (1000 + k * q->sy);
        int32_t ox = q->x0 + k * q->dx, oy = q->y0 + (q->h - sh) - k * q->dy;
        uint16_t ink = qz_ink(q, k);
        int32_t px = 0, py = 0;
        /* (v2.25.0) THE COLUMN STEP IS NOT HOISTED, AND HERE IS WHY. `sw / (QZ_N - 1)` in the sample's x costs 162
         * integer divides a layer, and computing it once looked free -- it is not: `i * sw / (QZ_N - 1)` rounds
         * after the multiply, so every sample keeps its own fraction of the width, and `i * (sw / (QZ_N - 1))`
         * truncates it. The columns move by up to a pixel, the depth layers' flat parts stop meeting their release
         * and the stack reads as broken -- the pixel gate caught it on 42 frames. A divide saved per sample is not
         * worth a curve that no longer joins. */
        /* (FASE FX 2026-11-27) ONE SAMPLE A COLUMN, AND THE SEGMENTS JOINED. QZ_N samples over a ~210 px
         * panel is a sample every 2.2 px, and a 2 px stroke between two of them leaves holes wherever the
         * curve is steeper than it is wide -- which is exactly an ADSR's attack at ATK 0..20, drawn as a
         * dotted staircase (the owner's "se pixelea"). Every column now gets its own sample and its own
         * one-pixel step to the next, so a vertical rise is a solid run of ink at any ATK, LFO rate or
         * MORPH shape. The cost is sw calls of a function that is a few adds; the page is drawn at 20..60
         * fps and this replaced 95 calls with ~210, measured in ui_render's cost pass. */
        for (i = 0; i < QZ_N; i++) {                /* the under-glow: what the front curve stands on */
            int32_t sx = ox + i * sw / (QZ_N - 1);
            int32_t y = oy + sh - qz_v[i] * sh / 1000;
            if (k == 0 && gl0) {                     /* the front curve's floor: three rows, each one further
                                                      * into the page's ground (a fill would hide the layers) */
                int32_t fw = sw / (QZ_N - 1) + 1;
                cv_rect(sx, y + 1, fw, 1, gl0);
                cv_rect(sx, y + 2, fw, 1, gl1);
                if (y + 3 < q->y0 + q->h)            /* never past the box the page gave the stack */
                    cv_rect(sx, y + 3, fw, 1, gl2);
            }
            if (i) {
                /* (FASE FX 2026-11-27) A STEEP SEGMENT IS FILLED COLUMN BY COLUMN, NOT STROKED ONCE. QZ_N
                 * samples over the 220 px panel is one every 2.7 px, and a stroke from one sample to the next
                 * lives at those two columns only: where the curve rises faster than it runs -- an ADSR's
                 * attack at ATK 0..20, a fast LFO, a sharp MORPH -- the rise came out as separated vertical
                 * dashes with the columns between them empty, which is the "se pixelea" the owner reported on
                 * ENV (visible on every one of its five layers). Each column from the old sample to the new
                 * one now gets its own interpolated point, so the rise is a continuous line at any slope. The
                 * loop runs only on a steep step (|dy| > 2) and over the one to three columns of that step;
                 * the per-column resampling of the whole curve cost 2.6 kB of XIP, this costs the loop. */
                int32_t dy2 = y > py ? y - py : py - y, dx2 = sx - px;
                /* (v2.25.0) THE VERTICAL RUN IS THE FRONT CURVE'S, NOT THE STACK'S. Every layer took the same
                 * near-vertical shortcut, so a short attack -- six layers rising at almost the same x -- drew a
                 * comb of six tall bars behind the front edge: the "pixelated" look left on ENV at ATK 0..20. The
                 * layer the user is editing keeps the clean vertical edge; the ones behind it are interpolated
                 * like any other segment, so the stack reads as five curves receding instead of six bars. */
                if (k == 0 && dy2 > 3 * dx2 && dx2 >= 1) {
                    /* (FASE 2/3) THE RISE IS ONE STROKE, AND IT EXISTS. This branch used to stamp a vertical
                     * run from min(py, y) TO y: on a falling segment that was py..y, but on a RISING one -- an
                     * ADSR's attack at ATK 0..20, the first quarter of an LFO -- it was y..y, a zero-length
                     * line. The front curve's rise was therefore never painted: the owner's "with ATTACK low
                     * the left side of the graph is practically invisible", and the reason --env read 7..9 px of
                     * deviation on the attack. Worse, one run per sample left the columns between two samples
                     * empty, so even a painted rise would have been a dashed staircase. The step is now the same
                     * 2 px stroke every other segment gets: continuous at any slope, ordered whichever way the
                     * curve goes, and smaller than the run plus its neighbour it replaces. */
                    cv_line_t(px, py, sx, y, ink, 2);
                } else if (dy2 > 2 && dx2 > 1) {
                    int32_t xx, yy = py;
                    for (xx = px; xx < sx; xx++) {
                        int32_t yy2 = py + (y - py) * (xx + 1 - px) / dx2;
                        cv_line_t(xx, yy, xx + 1, yy2, ink, k ? 1 : 2);
                        yy = yy2;
                    }
                } else if (!k && dx2 >= 1) {
                    /* (FASE ADICIONAL 2) THE FRONT CURVE IS TRACED IN SIXTEENTHS OF A ROW. With one sample a column
                     * the only step left is the row itself, and on an ADSR's decay or a slow LFO that is a visible
                     * staircase. Each column now lands between the two rows it really passes between (cv_pset_frac),
                     * with a second, quieter row under it so the stroke keeps its 2 px weight. Nothing is stored and
                     * the layers behind the front one keep the plain line: the curve the user edits is the smoothest
                     * thing on the page, the stack recedes in steps the way distance would. */
                    int32_t xx, y16 = py * 16, step16 = (y - py) * 16 / dx2, last = py;
                    for (xx = px; xx < sx; xx++) {
                        int32_t yb = y16 >> 4;
                        cv_line_a(xx, yb, xx, yb, ink, 100, 1);              /* its own row: the curve's ink */
                        cv_line_a(xx, yb + 1, xx, yb + 1, ink, 58, 1);       /* the stroke's weight */
                        if (yb != last)                                     /* the corner of the step: a quarter */
                            cv_line_a(xx, last, xx, last, ink, 42, 1);
                        last = yb;
                        y16 += step16;
                    }
                } else {
                    cv_line_t(px, py, sx, y, ink, k ? 1 : 2);
                }
            }
            px = sx;
            py = y;
        }
    }
}
/* exp(-4.6 u) in nine steps, Q15: the envelope's own decay (the DSP falls to 1 % over a stage, ENV_K is built from
 * the same constant), sampled instead of walked a pixel at a time. */
static const uint16_t ENV_E[9] = {32768, 18448, 10386, 5846, 3291, 1853, 1043, 587, 330};
static int32_t env_fall(int32_t t1000)              /* 0..1000 across a stage -> Q15 of exp(-4.6 t) */
{
    int32_t f = p1000(t1000) * 8 / 1000, r = p1000(t1000) * 8 % 1000;
    if (f >= 8)
        return ENV_E[8];
    return ENV_E[f] + (ENV_E[f + 1] - ENV_E[f]) * r / 1000;
}

/* one ADSR, in the page's own pixels and % (built in graph_adsr / tech_dest, read by env_lvl). All layers of a
 * stack carry this same shape since FASE 4/10, so the context is five scalars, not five QZ_LAYERS arrays: 20 B of
 * .bss instead of 100 B in each of the two callers. */
typedef struct { int32_t a, d, r, t, s; } env_ctx_t;
static __attribute__((noinline)) int32_t env_lvl(void *ctx, int32_t k, int32_t u)
{
    const env_ctx_t *e = (const env_ctx_t *)ctx;
    int32_t a = e->a, d = e->d, t = e->t, r = e->r, sus = e->s;
    (void)k;
    int32_t tot = a + d + t + r, x = u * tot / 1000;
    if (tot <= 0)
        return 0;
    if (x < a)
        return a > 0 ? 1000 * x / a : 1000;
    x -= a;
    if (x < d)
        return sus + (1000 - sus) * env_fall(d > 0 ? x * 1000 / d : 1000) / 32768;
    x -= d;
    if (x < t)
        return sus;
    x -= t;
    return r > 0 ? sus * env_fall(p1000(x * 1000 / r)) / 32768 : 0;
}
static __attribute__((noinline)) void graph_adsr(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    /* (v2.29.1) ENV CURVE carries no ids of its own (its one card is the curve, a matrix slot, not a p[] parameter):
     * the graph it stands on is the ENV's, so its four values are the envelope's. Without this the ids would index
     * past the end of p[] -- and that page's whole point is that it shows the same envelope the ENV does. */
    static const uint8_t env_ids[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    const uint8_t *eid = pg->id[0] == 0xFFu ? env_ids : pg->id;
    /* (FASE 7 2026-12-02) THE ATTACK KEEPS A SHAPE AT ITS OWN FLOOR. The x axis here is a sketch in pixels, not a
     * scale of seconds (a is 4..54 px, r 6..66 for the same two knobs), and with a = 4 px an envelope at ATK 1 ms was
     * a vertical edge one sample wide: the curve, its peak pip and the ATK label all landed on the same four columns
     * and the page read as empty on the left. Twelve px is the width its own label needs (three glyphs of AF_S), so
     * the rise is a slope the eye can follow and the knob still moves it all the way to 54. Same sketch, one legible
     * floor: nothing here claims a time. */
    int32_t a = 12 + t->p[eid[0]] * 42 / 127, d = 6 + t->p[eid[1]] * 50 / 127, r = 6 + t->p[eid[3]] * 60 / 127;
    int32_t top = 6 * graph_ht / 100, bot = 88 * graph_ht / 100, sus = t->p[eid[2]] * 1000 / 127;   /* 0..1000 */
    int32_t x0 = 12, x1 = x0 + a, x3 = 226 - r, i, px, py;
    const voice_t *bv;                                                  /* the loudest voice, found once */
#define EGY(lvl) (bot - (lvl) * (bot - top) / 1000)
    /* (v2.2) THE ENVELOPE STANDS IN SPACE. One curve says the shape; a stack of them says where it came from. The
     * four values this page edits are kept in a five-deep ring, and the ring is what the depth engine draws: the
     * current shape in front, full size and 2 px, and the four shapes the user had before it receding behind it --
     * smaller, lifted, sheared and mixed towards the palette's cool end. Nothing is invented: every layer is a real
     * ADSR the page really held, and the front one is the one the DSP is playing. The ring only shifts when a knob
     * changes, so a still page draws a still stack. */
    {
        /* (v2.2) THE INSTRUMENT'S ENVELOPES, STANDING IN SPACE. The page's own envelope is drawn in front -- full
         * size, 2 px, with the lit floor under it -- and behind it stand the other tracks' amplitude envelopes, one
         * layer each, smaller, lifted and mixed towards the palette's cool end. It is the same four values read from
         * six tracks: nothing is a timer and nothing is invented, and a knob on any track changes its own layer. */
        /* (v2.3.3) THE SAME ENVELOPE, FIVE TIMES, GETTING FURTHER AND DARKER. The stack used to be four real ADSRs --
         * this track's in front and three OTHERS behind -- so turning a knob moved only the front layer and the rest
         * sat frozen, which read as a broken picture rather than as depth. Every layer is this page's own four
         * values now: the knob moves the whole stack together, and what separates the layers is distance (shear,
         * lift, size and the darker ink qz_ink gives each one), not data. The front layer is still exactly the ADSR
         * the DSP is playing. */
        static env_ctx_t ec;                        /* 20 B of .bss, filled every draw: no allocation */
        qz_t q;
        ec.a = a;
        ec.d = d;
        ec.r = r;
        ec.s = sus;
        ec.t = x3 - x1 - d > 0 ? x3 - x1 - d : 1;        /* the flat part, the same width in every layer */
        qz_set(&q, x0, top, x3 + r - x0, bot - top, QZ_LAYERS, heat_y((bot + top) / 2, top, bot, c), T_BG);
        qz_curve(&q, env_lvl, &ec);
    }
    panel_rule(bot + 2, T_RAISE);
    (void)px;
    (void)py;
    /* (v2.0.1) THE LOUDEST VOICE IS FOUND ONCE: the playhead and the stage's accent both need it, and the page used
     * to walk the twelve voices twice for the same answer. */
    {
        const voice_t *b0 = 0;
        for (i = 0; i < NVOICE; i++)
            if (V(t, i).stage && V(t, i).stage < 4u && (!b0 || V(t, i).env > b0->env))
                b0 = &V(t, i);
        bv = b0;
    }
    if (eid[0] == P_ATK) {                              /* (JIANT 0.5) the track's envelope now: the loudest voice's */
        int32_t lvl, x;                                 /* level as a dot on the curve, a line down to the axis */
        if (bv) {
            lvl = (int32_t)(((int64_t)bv->env * 1000) >> 24);
            if (bv->stage == 1u)                       /* the attack is drawn straight: level over its length */
                x = x0 + a * lvl / 1000;
            else if (bv->stage == 2u)                  /* the decay and the release are the curve's own, not a line */
                x = x1 + (sus < 1000 ? env_x_of(lvl, d, 1000, sus) / 100 : 0);
            else
                x = x3 + (sus > 0 ? env_x_of(lvl, r, sus, 0) / 100 : r);
            cv_rect(x, EGY(lvl), 1, bot + 2 - EGY(lvl), T_MID);
            cv_rrect(x - 3, EGY(lvl) - 3, 7, 7, 3, T_TEXT, T_SURF);
        }
    }
    /* (v2.1) THE FOUR CORNERS. The stage's start and end points are on the curve as small lit pips, so the shape has
     * joints and not only a silhouette: the attack's peak, the decay's arrival, the release's start and its foot. */
    {
        int32_t cx4[4], cy4[4], q;
        cx4[0] = x1; cy4[0] = top;
        cx4[1] = x1 + d; cy4[1] = EGY(sus);
        cx4[2] = x3; cy4[2] = EGY(sus);
        cx4[3] = x3 + r; cy4[3] = bot;
        for (q = 0; q < 4; q++)
            cv_rrect(cx4[q] - 2, cy4[q] - 2, 5, 5, 2, q == 1 || q == 2 ? T_ACCENT : T_TEXT, T_SURF);
    }
    /* (v1.12.8) THE STAGES ARE ON THE CURVE. The page drew the shape and nothing else: the four segments of the
     * envelope, which is the one thing the cards cannot say at a glance, had no mark at all. A quiet guide stands
     * where each segment ends and begins, its letter sits under its own segment (accent on the stage the loudest
     * voice is in now), and the level now is a % beside the live stage's name on the top row. Everything is read
     * from the same a, d, r and sus the curve was built from, so a label cannot name a segment that is not there. */
    {
        static const char *const SN[4] = {"ATK", "DEC", "SUS", "REL"};
        int32_t g, seg_live = -1, mid[4];
        /* every label is three glyphs of AF_S (21 px): measured once, as a number, instead of six text_w calls */
        mid[0] = (x0 + x1) / 2 - 10;                         /* centred on its own segment, and never past it */
        mid[1] = (x1 + x3) / 2 - 10;
        mid[2] = x3 - 25;                                    /* SUS ends on the release's own boundary */
        mid[3] = x3 + 4;                                     /* REL starts after it */
        if (mid[0] < 12)
            mid[0] = 12;
        if (mid[1] + 21 > mid[2] - 4)                        /* no room between DEC and SUS: the guide stays */
            mid[1] = -1000;
        if (mid[2] < x1 + 4)
            mid[2] = -1000;
        if (mid[3] + 21 > 228) {
            mid[3] = 207;
            if (mid[3] < x3 + 2)
                mid[3] = -1000;
        }
        if (bv && eid[0] == P_ATK)
            seg_live = (int32_t)bv->stage - 1;
        cv_rect(x1, top, 1, bot - top, T_LINE);          /* a quiet guide, not a box: the curve stays the subject */
        cv_rect(x3, top, 1, bot - top, T_LINE);
        if (graph_ht - (bot + 3) >= 8)                 /* the strip has no room under the curve: guides only */
            for (g = 0; g < 4; g++)
                if (mid[g] > -1000)
                    cv_text_on(mid[g], bot + 3, &AF_S, SN[g], g == seg_live ? T_ACCENT : T_DIM, T_SURF);
    }
#undef EGY
}

/* LFO: the wave as it runs (JIANT 0.5): the phase now at the playhead (a quarter in), two cycles across, scrolling
 * at the LFO's own rate; behind the playhead dimmer (what it played), the level now a dot, its depth after FADE */
/* (v1.12.7) TILT: THE KNOB AS A PICTURE. The page had one knob and an empty card: a tilt is a shelf, and a shelf is
 * the one response that can be drawn honestly without an FFT -- flat at the bottom, flat at the top, a smooth bend
 * at the pivot, and the top's own height is 20 log10(k/64) of what the DSP does. Left of the pivot the line IS the
 * 0 dB axis (DC gain is exactly 1 by construction, not by approximation), right of it the plateau the knob sets, and
 * the bend is drawn as the straight chord between them: an asymptotic sketch, labelled as such by its shape, not a
 * measured response. The dot is where the top sits; the knob moves it. Cheap: one rectangle a column, a few
 * multiplies, nothing per sample. */
/* (FASE 5) one pass of TILT's response for a given knob position. `amt` -64..63 is the same value the DSP uses, so
 * the three passes are three real settings and not three copies of one: the ends of the knob's travel behind, the
 * one it is on in front. lift/scale/ink are the depth. */
static void tilt_pass(uint16_t c, int32_t amt, int32_t sy, int32_t dy, int32_t th, int back)
{
    int32_t x, cy = graph_ht / 2 + dy, a = 38 * graph_ht / 100 * sy / 1000;
    int32_t k = 64 + (clamp(amt, -64, 63) * 3) / 4;   /* 16..111: the same gain the DSP uses */
    int32_t xp = PANEL_X0 + PANEL_W / 2, band = PANEL_W / 6;
    int32_t right = cy - ((k - 64) * a) / 64;         /* the plateau, in the graph's own px */
    for (x = 0; x < PANEL_W; x++) {
        int32_t d = x - (xp - PANEL_X0), y;
        if (d <= -band)
            y = cy;                                   /* the body: untouched, exactly */
        else if (d >= band)
            y = right;                                /* the top: the knob's own plateau */
        else
            y = cy + ((right - cy) * (d + band)) / (2 * band);
        cv_rect(PANEL_X0 + x, y, 1, th, back ? qz_back_ink(heat_y(y, cy - a, cy + a, c), sy)
                                              : heat_y(y, cy - a, cy + a, c));
    }
    if (!back)
        cv_rrect(xp - band + 2, right - 3, 7, 7, 3, T_TEXT, T_SURF);   /* the top's level, where the knob puts it */
}
/* (v2.3.4) THE FILTER PAGE DRAWS ITS RESPONSE, IN DEPTH. It had no graph at all -- four knobs and an empty panel --
 * so the one page that is entirely about a shape showed nothing. The curve is the part's own filter, read from the
 * page's own ids (ANALOG keeps CUT/RES in E4/E5, every other engine in FCUT/FRES), drawn four times: the curve and
 * three copies flatter, higher and darker behind it, the same depth MORPH and TILT have. */
static int32_t flt_mag(int32_t type, int32_t u, int32_t uc, int32_t q, int32_t dr)
{
    int32_t d = u - uc, dabs = d < 0 ? -d : d, roll = d > 0 ? d : 0, g, bump;
    int32_t lp = 1000 * 1000 / (1000 + roll * roll / 220);
    switch (type) {
    case 1:                                          /* HP: the mirror of LP */
        g = 1000 - lp;
        break;
    case 2:                                          /* BP: one peak at the cutoff, nothing either side */
        g = lp * (1200 - lp) / 320;
        break;
    case 3:                                          /* COMB: the notch train, one every 160 units */
        g = 520 + 480 * (((u + uc) / 160) % 2 ? 1 : -1);
        break;
    case 4: {                                        /* VOWEL: the voice's three formants. (v2.11.1) They used to
                                                      * be three fixed peaks, so CUT and RES moved nothing in the
                                                      * graph although the DSP's vowel is an SVF whose cutoff and
                                                      * resonance are the vowel: the cluster now slides with CUT
                                                      * and RES lifts and sharpens it, as it sounds. */
        int32_t base = 140 + uc * 230 / 1000, w = 150 - q * 70 / 127;
        int32_t k, sum = 0;
        for (k = 0; k < 3; k++) {
            int32_t f = k == 0 ? base : k == 1 ? base * 17 / 10 : base * 25 / 10;
            int32_t a = k == 0 ? 360 : k == 1 ? 260 : 170;
            int32_t dd = u - f;
            dd = dd < 0 ? -dd : dd;
            if (dd < w)
                sum += (w - dd) * (a + q * a / 300) / w;
        }
        g = 120 + sum;
        break;
    }
    case 5:                                          /* SCREAM: a spike at the cutoff on a slope, no tail */
        g = lp * 3 / 4 + (dabs < 150 ? 880 - dabs * 5 : 0);
        break;
    case 6:                                          /* NOTCH: one hole where the cutoff is */
        g = 1000 - (dabs < 210 ? 820 - dabs * 3 : 0);
        break;
    case 7:                                          /* SHELF: flat, and a step down past the corner */
        g = 400 + 600 * lp / 1000;
        break;
    default:                                         /* LP */
        g = lp;
        break;
    }
    bump = 150 - dabs;                               /* RESONANCE: at the cutoff and nowhere else */
    if (bump > 0)
        g += (q * bump / 150) * 5 / 10;
    g += dr * 140 / 127;                             /* DRIVE: the hotter the part, the higher the curve */
    return clamp(g, 0, 1180);
}
/* (FASE 4) THE RESPONSE FILLS THE PANEL IT HAS. It used to be scaled against a fixed 1180 (flt_mag's ceiling), so a
 * type whose curve never reaches the bottom -- SHELF sits between 400 and 1000, NOTCH's hole is the only dip -- drew
 * in the upper third of a panel with two thirds of empty band under it: the same "page with an empty card" the
 * filter page was given this graph to fix. Each type is now scaled to its own span (lo..hi, the pass's own curve,
 * with a twelfth of margin either side) and the floor line is that span's bottom, not an absolute 0 dB the sketch
 * never claimed to have. The four depth passes share one span, so the copies stay copies. */
/* (FASE 4/10) THE RESPONSE IS MEASURED ONCE A FRAME. graph_filter used to call flt_mag() once per column to find
 * the span and then three more times per column for the depth passes (the front pass is the fourth): 880 calls,
 * each with a divide, for one curve that does not change between passes. flt_curve keeps the curve of the page
 * being drawn, in flt_mag's own 0..1180 range; filter_pass reads it with the same arithmetic, so every pixel is
 * the same and the work is a quarter of what it was. It lives on graph_filter's stack (440 B, UI main loop, never
 * the audio ISR) so the cache costs no .bss and leaves the RAM window with more margin than before. */
static void filter_pass(const int16_t *flt_curve, int32_t sy, int32_t dy, int back, int32_t lo, int32_t hi)
{
    int32_t x, r, top = graph_ht * 12 / 100, bot = graph_ht * 82 / 100;
    int32_t span = hi > lo ? hi - lo : 1;
    static uint8_t row_y[PANEL_W];                   /* (v3.3.25) the curve, one row per column */
    /* (2026-12-06) A WALL, NOT A TRACE. Four strokes a pixel thick, lifted and dimmed behind the front one, read
     * as four oscilloscope traces -- the owner's report on this page. The response is drawn as the surface the
     * filter really is: the area under the curve, filled with the panel's heat ramp so the height IS the gain and
     * the colour says it twice. The copies behind stay, and they are what gives the extrusion its depth: each one
     * is dimmed and shortened by `sy`. */
    /* (v3.3.25) THE WALL IS FILLED BY ROWS, NOT BY COLUMNS. A column used to be one flat rect whose ink came from
     * the curve's own row -- and heat_y() returns 0xFFFF at the top of its ramp, so every column whose curve sat at
     * the top of its span was painted WHITE from the curve down to the floor: the white slab the owner reported on
     * EDIT, which no sweep frame had ever shown because none had drawn a FILTER page. Filling by row instead gives
     * the wall the hot-top to cold-floor ramp it was meant to have, keeps the height driving the colour (a taller
     * wall reaches warmer rows), never touches the ramp's white end (FLT_HEAT tops out at 236, the white-1 step),
     * and costs fewer rects than the columns did: one span per run of columns per row. */
#define FLT_HEAT(r) heat_col(24 + (bot - (r)) * 212 / (bot - top))
    for (x = 0; x < PANEL_W; x++) {
        int32_t g = flt_curve[x] * sy / 1000;
        row_y[x] = (uint8_t)clamp(bot - (g - lo) * (bot - top) / span, top, bot);
    }
    for (r = top; r < bot; r++) {
        /* (FASE 5/9) THE WALL FADES INTO ITS FLOOR. Full heat at the crest, 66 % at the bottom, so the surface
         * separates from the background instead of ending on a hard slab; the rear passes fade too. */
        uint16_t ink = ux_mix(T_BG, (uint16_t)FLT_HEAT(r), 66 + 34 * (bot - r) / (bot - top));
        int32_t x0 = -1;
        if (back)
            ink = qz_back_ink(ink, sy);
        for (x = 0; x <= PANEL_W; x++) {
            int up = x < PANEL_W && row_y[x] <= r;
            if (up && x0 < 0)
                x0 = x;
            else if (!up && x0 >= 0) {
                cv_rect(PANEL_X0 + x0, r, x - x0, 1, ink);
                x0 = -1;
            }
        }
    }
    if (!back)                                       /* the front pass carries the lit ridge on top */
        for (x = 0; x < PANEL_W; x++) {
            uint16_t ridge = tint_text((uint16_t)FLT_HEAT(row_y[x]), 88);
            cv_rect(PANEL_X0 + x, (int32_t)row_y[x] - 1, 1, 2, ridge);
            if (row_y[x] + 1 < bot)                  /* its own shade: the crest has an edge, not a smear */
                cv_rect(PANEL_X0 + x, (int32_t)row_y[x] + 1, 1, 1, ux_mix(T_BG, ridge, 62));
        }
#undef FLT_HEAT
}
static __attribute__((noinline)) void graph_filter(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t an_edit2 = pg->id[0] == P_E4;                /* ANALOG EDIT 2: CUT RES DRIVE INT */
    int32_t type = clamp((int32_t)t->p[P_FTYPE], 0, 7);
    int32_t cut = p127((int32_t)t->p[an_edit2 ? P_E4 : pg->id[1]]);
    int32_t res = p127((int32_t)t->p[an_edit2 ? P_E5 : pg->id[2]]);
    int32_t dr = p127((int32_t)t->p[an_edit2 ? P_E6 : pg->id[3]]), k;
    /* (FASE 6) CUT and RES ease toward the knob so a move is seen as a transition, not a jump. Type and DRIVE snap:
     * a type is a shape, not an amount, and DRIVE is a ledge. */
    static int16_t a_cut = -1, a_res;
    if (a_cut < 0 || ui.force) { a_cut = (int16_t)cut; a_res = (int16_t)res; }
    a_cut = (int16_t)(a_cut + clamp(cut - a_cut, -3, 3));
    a_res = (int16_t)(a_res + clamp(res - a_res, -3, 3));
    flt_moving = (uint8_t)(a_cut != cut || a_res != res);
    cut = a_cut; res = a_res;
    int32_t bot = graph_ht * 82 / 100, top = graph_ht * 12 / 100;
    /* (3.3.40) THE SWEEP KEEPS THE TAIL THE PEAK NEEDS. */
    int32_t uc = 40 + cut * 820 / 127, xc = PANEL_X0 + clamp(uc * (PANEL_W - 1) / 1000, 0, PANEL_W - 1);
    int32_t q = res, f_lo, f_hi;
    int16_t flt_curve[PANEL_W];
    {   /* (FASE 4) the span the curve is read on: its own, over the sweep */
        int32_t x0, lo = 2000, hi = -2000;
        for (x0 = 0; x0 < PANEL_W; x0++) {
            int32_t v = flt_mag(type, x0 * 1000 / (PANEL_W - 1), uc, q, dr);
            flt_curve[x0] = (int16_t)v;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        if (hi - lo < 120) { int32_t m = (hi + lo) / 2; lo = m - 60; hi = m + 60; }
        f_lo = lo - (hi - lo) / 12;
        f_hi = hi + (hi - lo) / 12;
    }
    panel_rule(bot, T_RAISE);
    if (type == 4) {
        static const uint8_t ff[3] = {10, 17, 25};
        static const uint16_t fm[3] = {360, 260, 170};
        int32_t base = (140 + uc * 230 / 1000) * (PANEL_W - 1) / 1000;
        for (k = 0; k < 3; k++) {
            int32_t x = PANEL_X0 + clamp(base * ff[k] / 10, 0, PANEL_W - 1);
            int32_t a = fm[k], h = clamp((a + q * a / 300) * (bot - top) / 1180, 2, bot - top);
            uint16_t core = heat_y(bot - h, top, bot, T_ACCENT);
            cv_rect(x - 6, bot - h / 2, 13, h / 2, qz_back_ink(core, 620));
            cv_rect(x - 3, bot - h, 7, h, qz_back_ink(core, 880));
            cv_rect(x - 1, bot - h, 3, h, core);
            cv_rect(x - 7, bot - 2, 15, 2, T_RAISE);
        }
    }
    for (k = 2; k >= 1; k--)
        filter_pass(flt_curve, 1000 - k * 90, -k * 5, k, f_lo, f_hi);
    filter_pass(flt_curve, 1000, 0, 0, f_lo, f_hi);
    {   /* (FASE 6) frequency axis and cutoff indicator: 100 Hz / 1 kHz / 10 kHz on the EQ grid, plus the corner. */
        static const uint8_t fx[3] = {2, 6, 9};
        static const char *const fl[3] = {"100", "1K", "10K"};
        cv_rect(xc, top, 1, bot - top, bg_tint( c, 30));
        cv_rect(xc - 2, top > 4 ? top - 4 : 0, 5, 3, c);
        /* (FASE 5/9) THE AXIS READS ON EVERY THEME. The labels sat in T_DIM straight on the panel: on QUANTUM
         * they vanished into the wall's glow and on GREY/MONO into the ground. Each now sits on a small plate
         * mixed from that theme's own SURF and BG, and its ink is INK or TEXT, whichever that plate's luma needs:
         * no fixed colour, no palette that can hide a number. */
        uint16_t plate = ux_mix(T_BG, T_SURF, 72);
        uint16_t pfg = T_TEXT;                       /* PAPER's INK is its light BG: TEXT is the token that
                                                      * always sits against BG/SURF, light or dark */
        uint16_t pedge = ux_mix(plate, T_TEXT, 24);
        for (k = 0; k < 3; k++) {
            int32_t tx = PANEL_X0 + PANEL_W * fx[k] / 10;
            cv_pill(tx - 13, bot + 2, 26, 15, 2, &AF_S, fl[k], CAP_IN(S, 15), pfg, plate, pedge);
        }
    }
    if (an_edit2) {
        int32_t tx = PANEL_X0 + PANEL_W / 2 + (int32_t)t->p[P_E7] * (PANEL_W / 2 - 6) / 24;
        cv_rect(PANEL_X0 + 4, 5, PANEL_W - 8, 1, T_RAISE);
        cv_rect(tx - 1, 0, 3, 10, c);
    }
    {   /* (FASE 5/9) DRIVE IS ITS OWN METER. A continuous 2..9 px rail was too close to RES's bump to read. Eight
         * cells under the axis fill in DRIVE's own order, each with a lit top and a dark foot: the knob snaps, the
         * count is exact, and CUT (vertical line) and RES (crown) keep their shapes. The old height rail stays
         * behind the cells as the surface's floor. */
        int32_t i, cw = (PANEL_W - 16) / 8;
        int32_t on = dr * 8 / 127;
        for (i = 0; i < 8; i++) {
            int32_t sx = PANEL_X0 + 8 + i * cw;
            uint16_t cell = i < on ? T_ACCENT : T_RAISE;
            cv_rect(sx, bot - 4, cw - 2, 4, cell);
            if (i < on)
                cv_rect(sx, bot - 4, cw - 2, 1, tint_text(cell, 70));
        }
        if (q > 8) {
            int32_t hh = 3 + q * 22 / 127;
            cv_rect(xc - 1, bot - 4 - hh, 3, hh, bg_tint( T_ACCENT, 40 + q * 60 / 127));
        }
    }
}
/* (this phase) THE CHORUS BUS, DRAWN FROM ITS FOUR KNOBS. The page had no graph (GR_NONE), so RATE, DEPTH,
 * STEREO and TYPE were numbers with nothing to look at. The bus is three taps of one delay line swept by an LFO a
 * third of a cycle apart (fx.c cho_ens), so the picture is exactly that: three traces over one cycle, their sweep
 * as wide as DEPTH, RATE setting how fast the cycle walks, STEREO how far the right tap sits from the left (two
 * traces, the pair closing to one line at 0 and opening at the ends) and TYPE the shape the tap takes -- the
 * ensemble's sine, the phaser's three notches, the flanger's tight comb. Two darker copies behind, lifted and mixed
 * towards the ground, give the depth the rest of the instrument's pages have; nothing is random and no layer moves
 * on its own: every value read here is the one the DSP runs. */
/* (FASE 3 VISUAL) QUE PAGINAS VISTEN EL CONTROL COMUN DE FX. DELAY y CHORUS por su grafo; M-WIDE
 * ("STEREO M/S") y MASTER no tienen grafo propio, asi que se reconocen por su primer knob. El control en
 * si (degradado y medidor de nueve celdas con tapa) se dibuja dentro de `draw_column`, que ya tiene la
 * placa, la etiqueta y el valor: una sola copia para las 173 pantallas, y estas cuatro cambian solo el
 * indicador. Aqui vive la pregunta, asi que su coste cae en `graph (the pages)`. */
static int fx_ctl_page(void)
{
    const page_t *pg = cur_page();
    if (pg->graph == GR_DLY || pg->graph == GR_CHORUS)
        return 1;
    if (pg->graph != GR_NONE)
        return 0;
    return pg->id[0] == G_MWIDTH || pg->id[0] == G_CLIP;   /* M-WIDE ("STEREO M/S") and MASTER */
}
/* (FASE 3 VISUAL) EL INDICADOR DEL CONTROL COMUN DE FX. Tres bandas de degradado (frias arriba, el tema en la
 * lectura) y nueve celdas con la tapa donde esta el knob, sobre el mismo `ratio` que la barra de 3 px que
 * dibujaban estas cuatro paginas: no mide nada nuevo y una pagina en silencio dibuja un cuadro quieto. Vive
 * aqui, en `graph (the pages)`, porque es el modulo de DELAY, CHORUS, M-WIDE y MASTER; `draw_column` solo
 * paga la llamada, para no empujar `ui (the rest)` contra su tope. */
static __attribute__((noinline)) void fx_ctl_meter(int32_t gw, int32_t ratio, int hot)
{
    int32_t gi, lit = ratio * 9 / 1000;
    /* (v3.4.25) THE THREE COLOUR BANDS ARE GONE. They were three rows of a tinted ramp under the value (38, 41,
     * 44), read as stray coloured lines inside the card, and only the four pages that use this control had them:
     * CHORUS, MASTER, M-WIDE and MASTER EQ 2/2. The nine cells and the cap already read the same ratio. */
    for (gi = 0; gi < 9; gi++) {
        int32_t sx = 5 + gi * (gw + 1) / 9, ex = 5 + (gi + 1) * (gw + 1) / 9 - 1;
        cv_rect(sx, 47, ex - sx > 1 ? ex - sx : 1, 4,
                gi < lit ? (hot ? T_ACCENT : T_THEME) : surf_tint( T_BG, 55));
    }
    cv_rect(5 + (ratio * (gw - 3)) / 1000, 45, 3, 8, T_TEXT);
    cv_rect(5 + (ratio * (gw - 3)) / 1000, 45, 1, 8, T_BG);
}
static __attribute__((noinline)) void graph_chorus(const track_t *t, uint16_t c)
{
    /* (FASE FX 2026-11-27) THREE TAPS THAT ARE SEEN TO MOVE, AND EVERY KNOB IN THE PICTURE.
     * The page drew ONE periodic wave per layer: a sine that fills half the panel made of identical crests is
     * a picture of a sine, and sliding it a few pixels a frame changes nothing the eye can catch -- the report
     * was right that it "does not move", and RATE only changed how fast the invisible slide happened, while
     * STEREO and TYPE changed almost nothing. What the bus actually is (fx.c cho_ens) is three taps of one
     * delay line swept by one LFO a third of a cycle apart, so the picture is now those three taps, each with
     * a bright head that travels along the trace and wraps: motion that cannot be mistaken for a still frame,
     * and it is the DSP's own geometry, not a decoration. RATE sets the cycle (1.2 s at 0 to 0.15 s at 127),
     * DEPTH the sweep, STEREO the right lane's offset (0 closes the pair into one line), TYPE the shape the
     * three taps take: the ensemble's sine, the phaser's notches, the flanger's tight comb. Two dimmer copies
     * behind give the depth the rest of the instrument's pages have. Nothing is random and no layer moves on
     * its own: every value read here is the one the DSP runs, and a stopped bus stills the heads. */
    int32_t x, k, t3, cy = graph_ht / 2, a, side, thead;
    uint32_t rate = (uint32_t)p127((int32_t)song.g[G_CRATE]);
    uint32_t type = (uint32_t)clamp((int32_t)song.g[G_CTYPE], 0, 2);
    int32_t dep = p127((int32_t)song.g[G_CDEPTH]);
    int32_t st = clamp((int32_t)song.g[G_CSTER], -64, 63);
    uint32_t span = 0xFFFFFFFFu / (uint32_t)(PANEL_W / 2);          /* one cycle across half the panel */
    uint32_t step = span * (type == 0 ? 1u : type == 1 ? 3u : 5u);  /* CHORUS / PHASER / FLANGER */
    uint32_t per = chorus_per_ms((int32_t)rate);                    /* ms a cycle: the DSP's own CH_HZ_X100 */
    uint32_t ph = (uint32_t)fm1_ms * (0xFFFFFFFFu / (per ? per : 1u));
    uint32_t third = 0xFFFFFFFFu / 3u;                              /* the taps sit 120 deg apart */
    int32_t pyb = 0, pyt[3], pyr = 0;
    (void)t;
    a = (12 + dep * 34 / 127) * graph_ht / 100;                     /* DEPTH: 12 .. 46 % of the panel */
    if (type == 2)                                                  /* the flanger's sweep is tighter */
        a = a * 72 / 100;
    side = (st + 64) * (int32_t)(span / 8u) / 128;                  /* STEREO: 0 closes the pair */
        /* (FASE ADICIONAL 2) THE PANEL IS A ROOM, NOT A SHEET. The chorus page was the only effect graph drawn on a
     * flat ground while FX's cards, FX > BUSES and the ENV stack all stand on the console's gradient; the same
     * row-by-row ramp now sits under the taps, so the traces read as lifted off a floor instead of printed on it.
     * It is the primitive the rest of the instrument uses -- a handful of fills, no per-pixel work. */
    /* (FASE 6) NO DARK BAND UNDER THE SWEEP. The console's ground ramp was painted here at (18..44) over the page's
     * own plate: behind the traces it read as a dark rectangle lying on the panel -- the owner's "quedó un fondo oscuro
     * detrás de la gráfica". The page already stands on the console's gradient (draw_graph's own plate), so the
     * sweep does not need a second, darker floor: the centre line and the graded foot of the front trace are what
     * give it a ground, exactly as the other FX pages do. */
    panel_rule(cy, T_RAISE);                     /* the centre, the dry signal */
    for (k = 2; k >= 0; k--) {                                      /* two copies behind, THEN the taps */
        int32_t lift = k * (graph_ht / 16 + 1);
        uint16_t col = k ? bg_tint( heat_y(cy, cy - a, cy + a, c), 46 - k * 12)
                         : heat_y(cy, cy - a, cy + a, c);
        if (k) {                                                    /* depth: one dim wave a copy */
            for (x = 0; x < PANEL_W; x++) {
                int32_t y = cy - lift - osc_sine(ph + (uint32_t)x * step) * a / 32768;
                if (x)
                    cv_line_t(PANEL_X0 + x - 1, pyb, PANEL_X0 + x, y, col, 1);
                pyb = y;
            }
            continue;
        }
        /* (FASE ADICIONAL 2) THE TAP STANDS ON A GRADED FLOOR. The front trace was a 2 px stroke on the ramp and
         * nothing else, so it read as a line drawn over a picture rather than as the nearest of three waves. Three
         * rows under it, each one further into the panel's ground (the mix pair is computed once, not per column),
         * give it the same footing the ENV's front curve has: the wave lifts off the floor and the two copies
         * behind it sit in the distance. Three one-row fills a column on the front trace only. */
        uint16_t gl1 = bg_tint( col, 30), gl2 = bg_tint( col, 14), gl3 = bg_tint( col, 6);
        uint16_t glit = tint_text( col, 68);                        /* (FASE 3) the ridge's lit edge */
        /* (FASE 4/10) THE TAPS' INKS AND THE RIGHT LANE'S ARE MIXED ONCE A FRAME, NOT ONCE A COLUMN: the old
         * expressions ran 440 and 220 ux_mix() calls on a page that draws every frame (CHORUS is live by nature). */
        uint16_t tcol[3] = {col, bg_tint( col, 62), bg_tint( col, 38)};
        uint16_t rcol = surf_tint( col, 55);

        for (t3 = 0; t3 < 3; t3++)                                  /* the three taps, a third apart */
            pyt[t3] = 0;
        for (x = 0; x < PANEL_W; x++) {
            for (t3 = 0; t3 < 3; t3++) {                            /* tap t3 at phase + t3/3 */
                uint32_t px = ph + (uint32_t)x * step + (uint32_t)t3 * third;
                int32_t w = osc_sine(px), y;
                if (type == 1)                                      /* PHASER: the notches, a third as deep */
                    w = w / 2 + osc_sine(px * 3u) / 3;
                else if (type == 2)                                 /* FLANGER: a tight comb over the sweep */
                    w = w * 3 / 4 + osc_sine(px * 5u) / 5;
                y = cy - w * a / 32768;
                if (x)
                    cv_line_t(PANEL_X0 + x - 1, pyt[t3], PANEL_X0 + x, y, tcol[t3], t3 ? 1 : 2);
                if (!t3) {                                      /* the floor under the near tap */
                    /* (FASE 3, 2026-12-23) THE NEAR TRACE IS A RIDGE, NOT A STROKE. The audit left "line relief"
                     * as the CHORUS candidate (+bytes) and it is one row: the lit edge above the tap's own 2 px
                     * body, over the three graded rows that were already there as its shadow. One rect a column on
                     * the front tap only (240 a frame, the page is live by nature), the ink mixed once a frame with
                     * the floor's, so a ridge reads as raised from the left like every plate in the instrument. */
                    cv_rect(PANEL_X0 + x, y - 1, 1, 1, glit);
                    cv_rect(PANEL_X0 + x, y + 2, 1, 1, gl1);
                    cv_rect(PANEL_X0 + x, y + 3, 1, 1, gl2);
                    cv_rect(PANEL_X0 + x, y + 4, 1, 1, gl3);
                }
                pyt[t3] = y;
            }
        }
        if (side) {                                                 /* the right lane, offset by STEREO */
            for (x = 0; x < PANEL_W; x++) {
                int32_t y = cy - osc_sine(ph + (uint32_t)x * step + (uint32_t)side) * a / 32768;
                if (x)
                    cv_line_t(PANEL_X0 + x - 1, pyr, PANEL_X0 + x, y, rcol, 1);
                pyr = y;
            }
        }
        /* the heads: one per tap, a third of the panel apart, wrapping with the LFO. A still page cannot
         * show these, and their speed is RATE's. */
        thead = (int32_t)((ph >> 24) * (uint32_t)PANEL_W / 256u);
        for (t3 = 0; t3 < 3; t3++) {
            int32_t hx = (thead + t3 * (int32_t)PANEL_W / 3) % (PANEL_W ? PANEL_W : 1);
            int32_t hy = cy - osc_sine(ph + (uint32_t)hx * step + (uint32_t)t3 * third) * a / 32768;
            /* (FASE ADICIONAL 2) THE HEADS ARE LIT, NOT PAINTED. A flat 5 px square on the trace read as a
             * cursor; a halo one step into the ground, the solid bead and one lit row on its top edge read as a
             * bead standing in the panel's light -- the same three values the plates and the knobs use, three
             * small rects, no gradient and no state. */
            {
                uint16_t hc = t3 ? T_THEME : T_TEXT;
                cv_rrect(PANEL_X0 + hx - 4, hy - 4, 9, 9, 4, bg_tint( hc, 28), T_BG);
                cv_rrect(PANEL_X0 + hx - 2, hy - 2, 5, 5, 2, hc, T_BG);
                cv_rect(PANEL_X0 + hx - 1, hy - 2, 3, 1, tint_acc(hc, 45));
            }
        }
    }
    cv_rrect(PANEL_X0 + PANEL_W / 2 - 3, cy - 3, 7, 7, 3, T_TEXT, T_SURF);   /* the centre: the dry path */
    /* (FASE 2) THE MODEL'S BADGE, ON THE PICTURE THE PAGE SHOWS: the chorus's own three sweeps, phaser's notches or
     * flanger's comb, in the panel's top-right corner, lit by the bus's live return. Drawn after the traces so they do
     * not paint over it, and on every chorus page -- not only while DETUNE is up (see tilt_spread, ui_tech.c). */
    /* (FASE 1 FX, 2026-12-06) THE OWNER'S "MOVER EL MINI ICONO A LA PARTE INFERIOR". It sat in the panel's
     * top-right corner, on the first crests of the sweep; the foot of the panel is empty on this page -- the
     * traces are centred and the heads stay around the centre line -- so the plate goes there, clear of every
     * trace, on the same 3 px margin the other FX badges keep. */
    /* (v3.3.21) LOWER AND SMALLER: the owner's "bajar la altura del mini icono de Chorus, se superpone con la
     * gráfica". At 20 px on row graph_ht-27 the plate's top third sat on the sweeps' lower crests whenever DEPTH
     * lifted the traces; 16 px on the last free rows (foot at graph_ht-4, the panel's own 3 px margin) leaves the
     * traces alone at every DEPTH. */
    /* (MINI FASE FX 2026-12-11) TWO ROWS LOWER: the owner's "bajar un poco más el mini icono" of CHORUS. The
     * plate keeps its 16 px and its right margin; v3.4.41 lowers it one more row, so its foot sits 1 px above
     * the panel's rim and still clears the sweeps at every DEPTH. */
    fx_emblem(PANEL_X0 + PANEL_W - 20, graph_ht - 16, 16, 20 + (int32_t)type,   /* (v3.4.41) one row lower again:
                                                                                 * the mini icon of CHORUS, as asked */
              (int32_t)p255(46 + (int32_t)fx_vu[3] * 209 / 255));
}
/* (this phase) DETUNE, ON THE SAME PAGE, AS A DIFFERENT MOVEMENT. The part's voices sit k * DETUNE * 56 / 889 cents
 * apart (voice.c's unison spread), which on this graph's axis is a slide, not a bend: the page draws TILT's own
 * transfer curve twice more, shifted left and right by as many pixels as the knob spreads the voices, dimmer and one
 * pixel thin, behind the front one. TILT bends the curve, DETUNE widens it, and both move at once while the two
 * knobs are turned because they are the two values the DSP runs. */
static void tilt_spread(uint16_t c, int32_t amt, int32_t dx)
{
    int32_t x, cy = graph_ht / 2, a = 38 * graph_ht / 100, band = PANEL_W / 6;
    int32_t k = 64 + (clamp(amt, -64, 63) * 3) / 4;
    int32_t right = cy - ((k - 64) * a) / 64, dy = dx / 4;
    for (x = 0; x < PANEL_W; x++) {
        int32_t s = x - dx, d = s - PANEL_W / 2, y;
        if (s < 0 || s >= PANEL_W)
            continue;
        if (d <= -band)
            y = cy;
        else if (d >= band)
            y = right;
        else
            y = cy + ((right - cy) * (d + band)) / (2 * band);
        y += dy;                                      /* DETUNE also opens the voices apart vertically */
        cv_rect(PANEL_X0 + x, y, 1, 1, qz_back_ink(heat_y(y, cy - a, cy + a, c), 820));   /* dimmer than the front, still a reading */
    }
    /* (FASE 2) THE CHO BADGE MOVED OUT OF HERE. It was drawn in this helper, which only runs while DETUNE is not 0,
     * so a chorus page with DETUNE at 0 -- every factory preset -- had no badge at all: the owner's "falta el mini
     * icono en Chorus". tilt_spread() draws TILT's spread and nothing else; the badge is graph_chorus's (above). */
}
static __attribute__((noinline)) void graph_tilt(const track_t *t, uint16_t c)
{
    int32_t cy = graph_ht / 2, a = 38 * graph_ht / 100, amt = t->p[P_HARM];
    int32_t xp = PANEL_X0 + PANEL_W / 2;
    panel_rule(cy, T_RAISE);       /* 0 dB */
    cv_rect(xp, cy - a - 4, 1, 2 * a + 8, T_MID);     /* the pivot: ~880 Hz, where the bend sits */
    /* (FASE 5) the two ends of TILT's travel behind, the setting it is on in front: the page says how far the
     * knob has gone, not only where it is. At the ends themselves the same curve is already in front, so the
     * pass equal to the current one is skipped and nothing is drawn twice. */
    /* (v2.3.4) THE SAME DEPTH MORPH HAS: the curve TILT is set to, four times, each one flatter, higher and darker
     * than the last. It used to put the two ENDS of the knob's travel behind (and skipped the near one at the ends),
     * which left a single line at either extreme and layers that did not move with the knob. */
    {
        int32_t k, det = p127(t->p[P_DETUNE]);
        for (k = 3; k >= 1; k--)
            tilt_pass(c, amt, 1000 - k * 80, -k * 5, 1, k);
        if (det) {                                    /* (this phase) DETUNE: how wide the unison sits */
            int32_t off = 2 + det * (PANEL_W / 10) / 127;
            tilt_spread(c, amt, -off);
            tilt_spread(c, amt, off);
        }
        tilt_pass(c, amt, 1000, 0, 1, 0);
    }
    {   /* FASE 6: M.STRT and GLIDE are the page's other two knobs, so their bars show both values. */
        int32_t by = graph_ht - 4, ms = t->p[P_MSTART], gl = t->p[P_GLIDE];
        cv_rect(PANEL_X0, by, 2 + ms * 98 / 127, 3, T_MID);
        cv_rect(PANEL_X0 + 110, by, 2 + gl * 98 / 127, 3, T_ACCENT);
    }
}

/* (v2.2) THE LFO IN DEPTH. The page drew one wave; a modulation is a wave AND where it has been, which is what the
 * depth engine is for: three layers of the same wave, each a step of phase further back, receding up and to the
 * right in the palette's cool end, with the wave of now in front at 2 px. The playhead and the level dot stay on the
 * front one, so the animation is unchanged -- what the engine adds is the third dimension it was always drawing flat.
 * WAVE, RATE, DEPTH, FADE, PHASE and SYNC are the same values the DSP runs: a layer is a phase step, not a timer. */
static __attribute__((noinline)) void graph_lfo(const track_t *t, uint16_t c)
{
    int32_t x, g, cy = graph_ht / 2, a = 38 * graph_ht / 100, py = cy, xp = PANEL_W / 4;
    /* (this phase) SLEW AND INVERT ARE DRAWN. Both were only numbers: CURVE's page now carries them, and the page
     * is the wave, so they belong in it. The wave is walked left to right, which is the same walk the DSP does in
     * time, so SLEW is the very one-pole the engine applies (its own coefficient: 32767 / (1 + sl * sl / 8)) run
     * along the picture, and INVERT is the same subtraction voice.c does with the stored byte. The playhead and the
     * level dot read the smoothed, flipped value, so a knob turn moves the picture the way it moves the sound. */
    int32_t sl = xamt(t->p, 2), inv = t->p[P_X3];
    uint32_t span = 0xFFFFFFFFu / (PANEL_W / 2u), ph = t->lfo_ph - (uint32_t)xp * span;
    /* (FASE 1/3) THE SLEW KEEPS A FLOOR. At SLEW's top the one-pole's coefficient is 32767/2016 and the drawn wave
     * collapsed onto the centre line: a flat stroke with a dot on it. The picture stops smoothing at 1/8 (coefficient
     * 4 095, a visible wave), which is the same decision ENV's attack took -- the sketch keeps the shape legible at
     * the extreme, and the page's own CURVE number still reads the value the engine runs. */
    int32_t coef = 32767 / (1 + sl * sl / 8);
    if (coef < 4096) coef = 4096;
    int32_t now = cy - mulq15(t->lfo_val, t->lfo_fade) * a / 32768;   /* (the engine's value: smoothed, flipped) */
    panel_rule(cy, T_RAISE);
    for (g = 3; g >= 0; g--) {                       /* (v2.3.4) four layers: the wave and three behind it */
        /* (v2.3.3) the echo goes DARK, not cool, and stands further back: a layer one step behind is the same wave
         * earlier in its cycle, lifted a sixteenth of the panel and mixed further towards the page's ground, so the
         * three read as one wave receding instead of three strands of one colour.
         * (v2.3.4) S&H IS NOT PHASE-SHIFTED BEHIND. Stepping a sample-and-hold wave back by a fraction of its cycle
         * gives a DIFFERENT random value, so the four layers read as four unrelated staircases crossing each other --
         * the illegible screen of the report. The echoed layers keep the front's phase there: the same steps, lifted
         * and darker, which is what depth looks like on a staircase. */
        int32_t sh = t->p[P_LWAVE] == 4;
        /* a staircase lifted a sixth of the panel per layer becomes four staircases in the same picture; the S&H echo
         * sits a couple of pixels above the front instead and lets the darker ink do the depth */
        int32_t lift = g * (sh ? graph_ht / 40 + 1 : graph_ht / 16 + 2), sm;
        uint16_t gi = g ? bg_tint( heat_y(cy, cy - a, cy + a, c), 56 - (g - 1) * 14)
                        : heat_y(cy, cy - a, cy + a, c);
        uint16_t gp = g ? gi : surf_tint( gi, 45);   /* (FASE 4/10) the played part's ink, mixed once a layer,
                                                          * not once per column (it was 110 ux_mix calls a frame) */
        py = cy - lift;
        sm = 0;
        for (x = 0; x < PANEL_W; x++) {              /* (lfo_wave only reads the track) */
            uint32_t px = ph + (uint32_t)x * span + (uint32_t)(sh ? 0 : g) * (span * (uint32_t)xp / 2u);
            int32_t w = lfo_wave((track_t *)t, px);
            if (sh)                                  /* S&H: a value per cycle part, held */
                w = (int32_t)((((px >> 29) + 1u) * 2654435761u) >> 16) - 32768;
            if (sl)                                  /* SLEW: the engine's own coefficient, along the picture */
                sm += ((w - sm) * coef) >> 15;
            else
                sm = w;
            if (inv != 127)                          /* INVERT: the byte's own subtraction (127 is neutral) */
                sm -= (sm * 2 * (127 - inv)) / 127;
            {
            int32_t y = cy - lift - sm * a / 32768;
            if (x)
                cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, x < xp ? gp : gi, g ? 1 : 2);
            py = y;
            }
        }
    }
    cv_rect(PANEL_X0 + xp, cy - a - 4, 1, 2 * a + 8, T_MID);   /* the playhead */
    cv_rrect(PANEL_X0 + xp - 3, now - 3, 7, 7, 3, T_TEXT, T_SURF);
}

/* step bar x of step i of a 16-step row: 4 groups, as the footer (9 px bars, 13 px apart, 4 px between groups),
 * the row centred: x 12 .. 228 */
static int32_t bar_x(uint32_t i) { return 12 + (int32_t)(i % 16u) * 13 + (int32_t)(i % 16u / 4u) * 4; }

/* PATTERN page: the 64 steps as 4 rows of 16 bars (an accent: the accent colour, a tie: a lower bar,
 * empty: a stub), the cursor and the playhead under them */
/* (ETAPA 6) CHANCE: the whole pattern's probability at a glance, not just the cursor's step.
 * The page used to be the piano roll with a die drawn on the knob, so 16 steps' chances -- the one
 * thing the page is about -- were invisible: the card was mostly empty and a step's probability could
 * only be read one at a time. This draws the bank of 16 as columns measured from the bottom, the
 * ratchet's parts as pips above the baseline, a 25/50/75/100 % guide, the cursor framed and the
 * step the transport is on marked under it. Colour says the chance: T_THEME at 100 %, warmer as it
 * falls (heat_col 0..200), so the risky steps read at a glance without a legend. */
static __attribute__((noinline)) void graph_chance(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], base = ((uint32_t)ui.cursor / 16u) * 16u, play = seq_src(t, t->seq_idx);
    int32_t gh = graph_ht < 40 ? 40 : graph_ht;    /* (a short card -- MENU > LARGE's strip -- never makes a
                                                    * negative height: the bars just live in less room) */
    int32_t yb = gh - 10, hmax = gh - 18, x0 = 28, pitch = 12, w = 10, g;
    cv_rect(x0 - 4, yb, 196, 1, T_MID);                        /* the floor every bar stands on */
    for (g = 0; g < 4; g++)                                     /* the beats: five separators, 4 steps apart */
        cv_rect(x0 - 3 + g * 4 * pitch, yb - hmax, 1, hmax + 3, g ? T_RAISE : T_MID);
    for (g = 1; g <= 4; g++) {                                  /* the guides: 25, 50, 75 and 100 % */
        int32_t y = yb - hmax * g / 4;
        cv_rect(x0 - 4, y, 196, 1, T_RAISE);
        cv_rect(x0 - 10, y, 5, 1, g == 4 ? T_MID : T_DIM);      /* the tick, wider at the ceiling */
    }
    for (i = 0; i < 16u; i++) {
        int32_t x = x0 + (int32_t)i * pitch, ch, h;
        uint32_t st_i = base + i;
        const step_t *st = st_i < NSTEP ? &seq_steps(t)[st_i] : 0;
        if (!st || st_i >= len) {                               /* past the pattern's length: a stub */
            cv_rect(x + 3, yb - 2, 4, 2, T_RAISE);
            continue;
        }
        ch = (int32_t)step_chance(st);
        h = ch * hmax / 100;
        cv_rect(x, yb - hmax, w, hmax, T_SURF);                 /* the well the bar fills */
        if (h) {
            cv_rrect(x, yb - h, w, h, h > 6 ? 2 : 0, ch >= 100 ? T_THEME : heat_col((uint32_t)ch * 2u), T_SURF);
            if (h > 3)
                cv_rect(x + 1, yb - h + 1, w - 2, 1, tint_text(ch >= 100 ? T_THEME : heat_col((uint32_t)ch * 2u), 40));
        }
        if (st->time == ST_TIE)                                 /* a tie still offers no die roll */
            cv_rect(x, yb - 1, w, 1, T_MID);
        if (st->time == ST_NOTE && (st->n || st->hit)) {        /* RATCH x1..x4 as pips under the bar */
            uint32_t r = step_ratchet(st), k;
            for (k = 0; k < r && k < 4u; k++)
                cv_rect(x + 1 + (int32_t)k * 2, yb + 1, 1, 3, T_MID);
        }
        if (st_i == (uint32_t)ui.cursor)                        /* the cursor: a 1 px frame, as SCL's keys */
            cv_frame(x - 1, yb - hmax - 1, w + 2, hmax + 2, T_TEXT);
        else if (song.playing && st_i == play)                  /* the step the transport is on */
            cv_rect(x, yb + 5, w, 2, T_TEXT);
    }
}

/* (0.6.39) SEQ > COMP: the cursor's 16 steps as on PATTERN, each with its mark under it (an ARP component: heat
 * orange, TRIG: violet, a CHANCE under 100 %: MID, a RATCH: THEME); below, the cursor step's TYPE drawn: an ARP's
 * notes as a ladder in its ORDER (the one playing ACCENT), TRIG's loops as boxes (the ones it plays filled, the loop
 * now framed), CHANCE as a bar, RATCH as its parts */
static uint16_t comp_mark(const step_t *st)
{
    uint32_t c = st->comp ? st->comp : st->comp2;      /* (0.6.82: the second, when it is the only one) */
    if (cp_isarp(c)) return heat_col(200);
    if (c == CP_TRIG) return heat_col(90);
    if (c > CP_TRIG) return heat_col(20 + (c - CP_RAND) * 22u);   /* (0.6.42) the others */
    if (step_chance(st) < 100u) return T_MID;
    if (step_ratchet(st) > 1u) return T_THEME;
    return 0;
}
static __attribute__((noinline)) void graph_comp(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], v = comp_view(), ct;
    const step_t *cs = &t->step[ui.cursor];
    int32_t y0 = 4, bh = 14, x, w;
    char b[32];
    uint32_t cl = (uint32_t)clamp(t->p[P_CLEN], 0, NSTEP), cnow = cl && song.playing ? (t->cpos + cl - 1u) % cl : 0xFFu;
    for (i = ui.bank * 16u; i < ui.bank * 16u + 16u && i < NSTEP; i++) {
        const step_t *st = &seq_steps(t)[i];
        uint16_t mk;
        x = bar_x(i);
        if (cl && i < cl && i == cnow) cv_rect(x, y0 + bh + 12, 9, 2, T_MID);   /* (0.6.47) C.LEN: the lane playing */
        if (i >= len) {                                 /* (past LEN: only C.LEN's components) */
            if (i < cl && (mk = comp_mark(st)) != 0) cv_rect(x, y0 + bh + 3, 9, 3, mk);
            continue;
        }
        if (step_on(st)) cv_rrect(x, y0, 9, bh, 2, step_heat(st, st->flags & SF_ACCENT, c), T_SURF);
        else if (st->time == ST_TIE) cv_rrect(x, y0 + bh - 6, 9, 6, 1, T_MID, T_SURF);
        else cv_rrect(x, y0 + bh - 3, 9, 3, 1, T_RAISE, T_SURF);
        if ((mk = comp_mark(st)) != 0 && (!cl || i < cl)) cv_rect(x, y0 + bh + 3, 9, 3, mk);
        if (st->comp == CP_JUMP && CP_JTO(st->carg) / 16u == ui.bank)   /* (0.6.42) JUMP: a line to the step it names */
            cv_line(x + 4, y0 + bh + 4, bar_x(CP_JTO(st->carg)) + 4, y0 + bh + 4, mk);
        if (st->comp && st->comp2)                      /* (0.6.82) two components: a second mark */
            cv_rect(x, y0 + bh + 6, 9, 1, comp_mark(&(step_t){.comp = st->comp2}));
        if (i == ui.cursor) cv_rect(x, y0 + bh + 8, 9, 2, T_ACCENT);
        else if (song.playing && i == seq_src(t, t->seq_idx)) cv_rect(x, y0 + bh + 8, 9, 2, T_TEXT);
    }
    if (comp_slot() == 2u) {                            /* (0.6.82) WHEN: the two, the loop now */
        static const char *const WN[4] = {"ALWAYS", "ON 1:2", "ON 2:2", "SKIPPED"};
        uint32_t k;
        for (k = 0; k < 2u; k++) {
            uint32_t c = k ? cs->comp2 : cs->comp;
            str_cpy(b, k ? "B " : "A ", sizeof b);
            str_cpy(b + 2, c ? COMP_NAMES[COMP_ARPN + c - CP_ARPN] : "-", 12);
            if (c) { str_cpy(b + str_len(b), "  ", 3); str_cpy(b + str_len(b), WN[CW_OF(cs, k)], 9); }
            cv_text(PANEL_X0 + 2, 40 + (int32_t)k * 16, &AF_S, b, c ? T_MID : T_DIM);
        }
        cv_text(PANEL_X0 + 2 + (int32_t)CT_LEN(cs), 80, &AF_S, "A SILENCING ONE (TRIG, FILL) WINS", T_DIM);
        if (song.playing) {
            cv_num_r(228, 40, &AF_S, (int32_t)t->loops + 1, "LOOP ",
                     t->loops & 1u ? T_THEME : T_ACCENT, T_SURF);
        }
        return;
    }
    ct = comp_type(cs);
    str_cpy(b, v >= COMP_ARPN && v <= COMP_ARPS ? "ARP " : "", sizeof b);
    str_cpy(b + str_len(b), v ? COMP_NAMES[v] : "NO COMPONENT  K2: TYPE", sizeof b - 8u);
    {   uint8_t ca = comp_arg(cs);
        int32_t dx = v >= COMP_ARPN && v <= COMP_ARPS && !drum_track(t)
                   ? (CP_ORD(ca) * 13 + CP_RATE(ca) * 3 + CP_RNG(ca)) & 7 : 0;
        cv_text(PANEL_X0 + 2 + dx, 36, &AF_S, b, v ? T_MID : T_DIM);
    }
    if (cl) {                                           /* (0.6.47) the lane's own length (SHIFT > C.LEN) */
        cv_num_r(228, 36, &AF_S, (int32_t)cl, "C.LEN ", T_ACCENT, T_SURF);
    }
    if (v >= COMP_ARPN && v <= COMP_ARPS) {             /* the ladder: one cycle (up to 16 notes), as it plays */
        step_t sh = *cs;
        uint32_t n, lo = 127u, hi = 0u, now = 0xFFu;
        sh.carg = (uint8_t)comp_arg(cs);
        uint8_t nt[16];
        if (drum_track(t)) {                            /* (0.6.82) a kit: its sounds in turn, or tuned up the scale */
            cv_text(PANEL_X0 + 2, 60, &AF_S, ct == CP_ARPS ? "THE HITS UP THE SCALE" : "THE SOUNDS IN TURN", T_DIM);
            return;
        }
        if (!cs->n) { cv_text(PANEL_X0 + 2, 60, &AF_S, "A STEP WITH NOTES PLAYS IT", T_DIM); return; }
        if (CP_ORD(sh.carg) == 3u) sh.carg = (uint8_t)(sh.carg & ~3u);   /* (RND: drawn UP, the order is the dice's) */
        n = CP_ORD(sh.carg) == 2u ? 2u * 16u : 16u;
        for (i = 0; i < 16u && i < n; i++) {
            nt[i] = (uint8_t)cp_arp_note(t, &sh, ct, sh.carg, i);
            if (nt[i] < lo) lo = nt[i];
            if (nt[i] > hi) hi = nt[i];
        }
        n = i;
        if (song.playing && t->arp_from == ui.cursor + 1u && t->arp_k)
            now = (uint32_t)(t->arp_k - 1u) % n;
        w = PANEL_W / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t hgt = 8 + (hi > lo ? (int32_t)(nt[i] - lo) * 40 / (int32_t)(hi - lo) : 20);
            cv_rrect(PANEL_X0 + (int32_t)i * w + 1, 98 - hgt, w - 2, hgt, 2,
                     i == now ? T_ACCENT : heat_col(60 + (uint32_t)(nt[i] - lo) * 150u / (hi > lo ? hi - lo : 1u)), T_SURF);
        }
    } else if (v == COMP_TRIG) {                        /* the loops: a of b filled, the loop now framed */
        const uint8_t *cd = CP_TRIGS[comp_arg(cs) % CP_NTRIG];
        uint32_t nb = cd[0] ? cd[1] : 4u, cur = song.playing ? (cd[0] ? t->loops % nb : (t->loops < 3u ? t->loops : 3u)) : 0xFFu;
        w = 24;
        for (i = 0; i < nb; i++) {
            int on = cd[0] ? i == cd[0] - 1u : (cd[1] == 1u ? i == 0u : i > 0u);
            x = PANEL_X0 + (PANEL_W - (int32_t)nb * (w + 4)) / 2 + (int32_t)i * (w + 4);
            if (i == cur) cv_rrect(x - 2, 58, w + 4, w + 4, 3, T_ACCENT, T_SURF);
            cv_rrect(x, 60, w, w, 3, on ? heat_col(90) : T_RAISE, i == cur ? T_ACCENT : T_SURF);
        }
    } else if (v > COMP_TRIG) {                         /* (0.6.42) what it does, in a line, and its picture */
        static const char *const SAY[COMP_N - COMP_RAND] = {
            "THE NOTE AT RANDOM IN THE SCALE", "AN OCTAVE UP OR DOWN", "THE REST OF THE LOOP MOVED",
            "THE NOTE GLIDES OVER THE STEP", "REPEATS, EACH SOFTER", "AGAIN ON THE EMPTY STEPS AFTER",
            "THEN TO ANOTHER STEP", "THEN BACK TO STEP 1", "ONLY WHILE [FX] IS HELD", "CUTS WHAT THE TRACK SOUNDS"};
        int32_t a = (int32_t)comp_arg(cs), cx = PANEL_X0 + PANEL_W / 2;
        cv_text(PANEL_X0 + 2, 50, &AF_S, SAY[v - COMP_RAND], T_DIM);
        if (v == COMP_RAND || v == COMP_TONAL || v == COMP_OCT) {   /* the span it moves in, the note in the middle */
            int32_t r = v == COMP_RAND ? a * 4 : v == COMP_TONAL ? (a - 7) * 4 : (a % 6u == 1u || a % 6u == 3u ? -24 : 24);
            int32_t lo = v == COMP_RAND ? -r : r < 0 ? r : 0, hi = v == COMP_RAND ? r : r > 0 ? r : 0;
            cv_rrect(cx - 10, 82 - hi, 20, hi - lo + 4, 3, T_RAISE, T_SURF);
            cv_rrect(cx - 10, 82, 20, 4, 1, heat_col(200), T_SURF);
            if (v != COMP_RAND) cv_rrect(cx - 10, 82 - r, 20, 4, 1, T_ACCENT, T_SURF);
        } else if (v == COMP_BEND) {                    /* the glide */
            int32_t d = (a - 12) * 2;
            cv_line_t(PANEL_X0 + 20, 82, PANEL_X0 + PANEL_W - 20, 82 - d, heat_col(200), 3);
        } else if (v == COMP_ECHO) {                    /* the repeats fading */
            uint32_t h = 2u + (uint32_t)a % 7u, dv = CT_DIVS[CT_DIV(cs) % CT_NDIV];
            if (dv && h > dv) h = dv;                    /* (0.6.82) DIV: as many as fit, that far apart */
            w = (PANEL_W - 8) / (int32_t)(dv ? dv : h);
            for (i = 0; i < h; i++) {
                int32_t hh = 34 * (int32_t)(h - i) / (int32_t)h;
                cv_rrect(PANEL_X0 + 4 + (int32_t)i * w, 98 - hh, w - 6, hh, 3, heat_col(200 - i * 160u / h), T_SURF);
            }
        }
    } else if (v == COMP_CHANCE) {
        cv_rrect(PANEL_X0 + 2, 64, PANEL_W - 4, 12, 3, T_RAISE, T_SURF);
        cv_rrect(PANEL_X0 + 2, 64, (PANEL_W - 4) * (int32_t)step_chance(cs) / 100 + 1, 12, 3, heat_col(160), T_SURF);
    } else if (v == COMP_RATCH) {
        uint32_t r = step_ratchet(cs);
        w = (PANEL_W - 8) / (int32_t)r;
        for (i = 0; i < r; i++) cv_rrect(PANEL_X0 + 4 + (int32_t)i * w, 60, w - 6, 30, 3, heat_col(120 + i * 30u), T_SURF);
    }
}

/* (0.6.45) EDIT > MORPH: a cycle of the wave as it morphs (from WAVE towards the next ones), heat coloured by its
 * height; under it the two waves it is between */
/* (0.6.48) EDIT > IMAGE (a DRUM track): the eight sounds from left to right as IMAGE places them (as wide as DRV,
 * DIST and the FILTER let it play: dx_img_k), a row each, the kick on top, on a line from the middle */
static __attribute__((noinline)) void graph_dximg(const track_t *t)
{
    static const char *const AB[DV_NLANE] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
    int32_t img = p127(t->p[P_DXIMG]), k = img ? dx_img_k(t) : 0, cx = PANEL_X0 + PANEL_W / 2;
    uint32_t l;
    cv_rect(cx, 0, 1, 96, T_RAISE);
    for (l = 0; l < DV_NLANE; l++) {
        int32_t p = img ? dx_img_pan(l, img) * k >> 8 : 0, y = (int32_t)l * 12;
        int32_t x = cx + p * (PANEL_W / 2 - 14) / 64;
        uint16_t c = k < 256 && img ? T_MID : heat_col(60u + l * 22u);   /* (narrowed by DRV DIST FILTER: grey) */
        cv_rect(p < 0 ? x : cx, y + 6, p < 0 ? cx - x : x - cx, 1, c);
        cv_shadow(x - 13, y, 26, 12, 2, c);
        /* (FASE 2/3) inside its cell, not 1 px above; (3.3.40) pill and word in one call */
        cv_pill(x - 13, y, 26, 12, 2, &AF_S, AB[l], CAP_IN(S, 13), T_INK, c, T_SURF);
    }
}

/* (FASE 5) what MORPH's panel is about to draw, worked out once: pos/f the wave, a0/a1 its two ends, and the
 * state each engine's wave needs. graph_morph fills it and draws from it; tests/morph_depth.c fills the same one
 * and reads the geometry straight out of the same function, so the bench measures what the panel paints and not a
 * second copy of the maths. */
typedef struct {
    int32_t pos, f, sy, dy;
    uint32_t a0, a1, e, sp;              /* (this phase) sp: PWM / SYNC / RING / SAW3, 0 = the wave MORPH slides */
    int dirt, pmw;
    pd_t pa, pb;
    an_dirt_t dt;
} morph_st;
#define QMD_N 4                   /* (v2.3.4) the layers MORPH draws: the curve and three copies behind it */
static morph_st morph_last[QMD_N];  /* the passes of the last draw: front first (see graph_morph) */
static int32_t morph_n;           /* how many were drawn */
/* (FASE 5) the y of one column (0..110) of the wave this state describes: the height scaled by sy (per-mille of
 * the panel's 34 px) about the line at 46, lifted by dy. Invisible: no colour, no canvas. */
static int32_t morph_y(const track_t *t, const morph_st *st, uint32_t i)
{
    const uint32_t e = st->e;
    uint32_t ph = (i % 110u) * (0xFFFFFFFFu / 110u), inc = 0xFFFFFFFFu / 220u;
    int32_t s;
    if (ENGINES[e] == &ENG_PHASE) {
        s = pd_wave(&st->pa, ph >> 16);
        if (st->f) s += ((pd_wave(&st->pb, ph >> 16) - s) * st->f) >> 8;
    } else if (ENGINES[e] == &ENG_LOFI) {
        s = lofi_mto(st->a0, ph, 0x80000000u, WRAM[((uint32_t)t->p[P_E2] >> 3) & 15u], 0, 1u);
        if (st->f) s += ((lofi_mto(st->a1, ph, 0x80000000u, WRAM[((uint32_t)t->p[P_E2] >> 3) & 15u], 0, 1u) - s) * st->f) >> 8;
    } else if (st->sp) {                             /* (this phase) PWM SYNC RING SAW3 */
        /* These four were the one MORPH panel with no wave in it: a straight ramp from x to y that only said
         * "MORPH is here", drawn before the depth stack and returning without it. Each shape is now the one
         * analog_ext() makes, from the page's own MORPH (the modulation the DSP adds on top of it -- SHAPE, mo_cur --
         * is not invented here), and it goes through the same four layers as every other engine's MORPH. */
        uint32_t mr = (uint32_t)p127(t->p[P_MORPH]);
        if (st->sp == 1u) {                          /* PWM: the pulse, 50 % .. 99 % wide (an_pw's law) */
            int32_t q = clamp((int32_t)mr * 512, -16384, 65000);
            uint32_t w = 0x80000000u + (uint32_t)(q << 15);
            s = ph < w ? 26000 : -26000;
        } else if (st->sp == 2u) {                   /* SYNC: osc 2 restarted by every cycle of osc 1 */
            uint32_t r16 = 16u + mr * 64u / 127u;    /* the ratio an_mext() asks for */
            s = osc_saw((uint32_t)(((uint64_t)ph * r16) >> 4), inc);
        } else if (st->sp == 3u) {                   /* RING: osc 1 x osc 2, at that ratio */
            uint32_t r16 = 16u + mr * 64u / 127u;
            s = (osc_saw(ph, inc) * osc_sine((uint32_t)(((uint64_t)ph * r16) >> 4))) >> 15;
        } else {                                     /* SAW3: three saws, the pair spread by MORPH (and DTUNE) */
            uint32_t d = (uint32_t)((int32_t)t->p[P_E1] + (int32_t)mr * 40 / 127) * 40u;
            s = (osc_saw(ph, inc) + osc_saw(ph + d, inc) + osc_saw(ph - d, inc)) / 3;
        }
    } else if (st->pmw) {
        int32_t mo = osc_saw(ph * 2u, inc);
        s = osc_sine(ph + (uint32_t)mo * (uint32_t)(16384u + (uint32_t)t->p[P_MORPH] * 128u));
    } else if (st->dirt)
        s = an_dirt((uint32_t)t->p[P_E0], ph, &st->dt);
    else
        s = an_morph(st->pos, ph, inc);
    return 46 + st->dy - s * 34 * st->sy / (32768 * 1000);
}
/* (FASE 5) one pass drawn: the same y morph_y gives, joined up. `back`: a wave of the travel, drawn dim. */
static void morph_pass(const track_t *t, const morph_st *st, int32_t th, int back)
{
    int32_t px = 0, py = 0;
    uint32_t i;
    for (i = 0; i <= 110u; i++) {
        uint32_t ph = (uint32_t)(i % 110u) * (0xFFFFFFFFu / 110u);
        int32_t x = PANEL_X0 + (int32_t)i * 2, y = morph_y(t, st, i);
        (void)ph;
        if (i)
            cv_line_t(px, py, x, y, back ? qz_back_ink(heat_col(80 + (uint32_t)(46 - y + 34) * 2u), st->sy)
                                         : heat_col(80 + (uint32_t)(46 - y + 34) * 2u), th);
        px = x;
        py = y;
    }
}

static __attribute__((noinline)) void graph_morph (const track_t *t, uint16_t gc) {
    const int16_t *p = t->p;
    uint32_t e = t->eng_req % NENGINES, i, a0 = 0, a1 = 0;
    int32_t px = 0, py = 0, pos, f;
    const char *n0 = "", *n1 = "";
    char b[24];
    /* (v3.4.7) ONLY PHASE HAS THEM. pa/pb are written in the PHASE branch above and morph_y reads them for
     * ENG_PHASE only, but the state was copying both for every engine: the copy read a local nobody had
     * written (the compiler was right). Zeroing them cost 24 B of XIP in `graph (the pages)`, so the copy
     * itself is gated instead: a struct that is never written is never read, and no bytes are spent on a
     * value no engine uses. */
    pd_t pa, pb;
    an_dirt_t dt = {0, 0, 0, 0, 0};
    int dirt = 0, pmw = 0;
    uint32_t sp = 0;                                  /* (this phase) PWM..SAW3, and its label */
    const char *spn = 0;
    if (ENGINES[e] == &ENG_PHASE) {
        uint32_t dcw = (uint32_t)(p[P_E2] << 8) * 65535u / (127u << 8);
        pos = (int32_t)(p[P_E0] & 7) * 256 + p[P_MORPH] * 768 / 127;
        dcw = (dcw * 56000u) >> 16;
        a0 = ((uint32_t)pos >> 8) & 7u; a1 = (a0 + 1u) & 7u;
        pd_setup(&pa, a0, dcw); pd_setup(&pb, a1, dcw);
        n0 = N_PD_WAVE[a0]; n1 = N_PD_WAVE[a1];
    } else if (ENGINES[e] == &ENG_LOFI) {
        pos = clamp(p[P_E1] * 256 + p[P_MORPH] * 768 / 127, 0, RW_WRAM * 256);
        a0 = (uint32_t)pos >> 8; a1 = a0 + 1u < RW_BYTE ? a0 + 1u : a0;
        n0 = N_RWAVE[a0]; n1 = N_RWAVE[a1];
    } else if (p[P_E0] == AW_PM) {                    /* (FASE 2) PM: a sine whose phase osc 2 bends, MORPH the index */
        pmw = 1;
        pos = 0;
        n0 = n1 = N_ANALOG_WAVE[AW_PM];
    } else if (p[P_E0] >= AW_TUBE) {                  /* (1.0-GW) TUBE FOLD: the sine as MORPH makes it dirty */
        an_dirt_set(&dt, p[P_MORPH] << 8);
        dirt = 1;
        pos = 0;
        n0 = n1 = N_ANALOG_WAVE[(uint32_t)p[P_E0] % NELEM(N_ANALOG_WAVE)];
    } else {
        if (p[P_E0] >= 4 && p[P_E0] <= 7) {             /* (this phase) PWM SYNC RING SAW3: their own wave, and
                                                         * now the shared depth stack, the travel bar and the label
                                                         * the other waves have. It used to draw a straight ramp
                                                         * and return, which is why these four were the only MORPH
                                                         * screens with no depth and no shape of their own. */
            static const char *const WHAT[4] = {"PWM  WIDTH", "SYNC  RATIO", "RING  RATIO", "SAW3  SPREAD"};
            sp = (uint32_t)(p[P_E0] - 4) + 1u;
            spn = WHAT[(p[P_E0] - 4) & 3];
            pos = 0;
            f = (int32_t)p[P_MORPH] * 255 / 127;    /* the bar's marker sits where the knob is */
            n0 = n1 = "";
        }
        pos = clamp(p[P_E0] * 256 + p[P_MORPH] * 768 / 127, 0, 1536);
        a0 = ((uint32_t)pos >> 8) & 3u; a1 = (a0 + 1u) & 3u;
        n0 = N_ANALOG_WAVE[a0]; n1 = N_ANALOG_WAVE[a1];
        f = pos & 255;
    }
    if (!sp)
        f = pos & 255;
    panel_rule(46, T_RAISE);
    {
        morph_st st;
        st.pos = pos; st.f = f; st.a0 = a0; st.a1 = a1; st.e = e;
        st.sp = sp;
        st.dirt = dirt; st.pmw = pmw; st.dt = dt;
        if (ENGINES[e] == &ENG_PHASE) { st.pa = pa; st.pb = pb; }   /* (v3.4.7) the only engine that reads them */
        /* the state of each pass, kept for tests/morph_depth.c: it reads the geometry the panel just drew from,
         * instead of working the maths out a second time and drifting from it */
        /* (v2.3.4) THE DEPTH IS THERE AT EVERY VALUE, AND IT FOLLOWS THE KNOB. The stack used to be the two ENDS of
         * the crossfade, drawn only while the knob sat between them: at MORPH 0 there was one line and no depth at
         * all, and turning the knob moved the front while the two ends stayed where they were. The four layers are
         * the same curve at four depths now -- flatter and higher the further back, each in a darker ink -- so the
         * stack exists at 0, at 127 and everywhere between, and all of it moves when the knob turns. */
        st.pos = pos; st.f = f; st.sy = 1000; st.dy = 0;
        {
            int32_t k;
            morph_n = QMD_N;
            for (k = 0; k < QMD_N; k++) {
                morph_last[k] = st;
                morph_last[k].sy = 1000 - k * 80;    /* 6.4 % flatter a layer */
                morph_last[k].dy = -k * 5;           /* and 5 px higher */
            }
            for (k = QMD_N - 1; k >= 1; k--)
                morph_pass(t, &morph_last[k], 1, k);
            morph_pass(t, &morph_last[0], 2, 0);
        }
    }
    if (0)
    for (i = 0; i <= 110u; i++) {
        uint32_t ph = (uint32_t)(i % 110u) * (0xFFFFFFFFu / 110u), inc = 0xFFFFFFFFu / 220u;
        int32_t s, x = PANEL_X0 + (int32_t)i * 2, y;
        if (ENGINES[e] == &ENG_PHASE) {
            s = pd_wave(&pa, ph >> 16);
            if (f) s += ((pd_wave(&pb, ph >> 16) - s) * f) >> 8;
        } else if (ENGINES[e] == &ENG_LOFI) {
            s = lofi_mto(a0, ph, 0x80000000u, WRAM[((uint32_t)p[P_E2] >> 3) & 15u], 0, 1u);
            if (f) s += ((lofi_mto(a1, ph, 0x80000000u, WRAM[((uint32_t)p[P_E2] >> 3) & 15u], 0, 1u) - s) * f) >> 8;
        } else if (pmw) {
            int32_t mo = osc_saw(ph * 2u, inc);       /* osc 2, twice osc 1: a harmonically rich modulator */
            s = osc_sine(ph + (uint32_t)mo * (uint32_t)(16384u + (uint32_t)p[P_MORPH] * 128u));
        } else if (dirt)
            s = an_dirt((uint32_t)p[P_E0], ph, &dt);
        else
            s = an_morph(pos, ph, inc);
        y = 46 - s * 34 / 32768;
        if (i) cv_line_t(px, py, x, y, heat_col(80 + (uint32_t)(46 - y + 34) * 2u), 2);
        px = x; py = y;
    }
    if (spn) {
        str_cpy(b, spn, sizeof b);
    } else {
        str_cpy(b, n0, sizeof b);
        if (f && a1 != a0) { str_cpy(b + str_len(b), " > ", 4); str_cpy(b + str_len(b), n1, 8); }
    }
    cv_text(PANEL_X0 + 2, 90, &AF_S, b, T_MID);
    /* (3.4) WHERE the morph is, not only what it sounds like: the bottom of the panel is the travel from A to
     * B and the marker is the position the knob is on, so the panel answers the question the page is about --
     * how far between the two waves this sound sits -- without another number to read. */
    cv_gauge(PANEL_X0 + 1, 82, PANEL_W - 2, 5, f, 255, T_RAISE, tint_acc(T_RAISE, 120));
    cv_rect(PANEL_X0 + (PANEL_W - 3) * f / 255, 79, 2, 11, T_ACCENT);
    /* (AUDITORIA EDIT 2026-12-18) TILT y DETUNE tambien mueven el panel: dos rieles con su marca. */
    {
        int32_t tilt = clamp(p[P_HARM], -64, 63), det = p127(p[P_DETUNE]);
        cv_rect(PANEL_X0 + 1, 101, PANEL_W - 2, 1, T_RAISE);
        cv_rect(PANEL_X0 + (PANEL_W - 4) / 2 + tilt * ((PANEL_W - 8) / 2) / 64, 99, 4, 5, T_ACCENT);
        cv_rect(PANEL_X0 + 1, 107, PANEL_W - 2, 1, T_RAISE);
        cv_rect(PANEL_X0 + det * (PANEL_W - 4) / 127, 105, 4, 5, T_MID);
    }
}

/* STEP page (a melodic track): a piano roll of the cursor's 16-step page. PR_ROWS semitone rows of PR_RH px,
 * the highest on top; on the left the C rows named (S, DIM) and a keyboard strip (white keys RAISE, black keys a
 * shorter DIM; a key held on the track: its row ACCENT). Rows in the track's scale (SCL ROOT / SCALE; CHR: the white
 * keys) are tinted LANE, a C row closes with a RAISE line; step lines GRID, every 4th RAISE. A note is a 9 x 3 bar in
 * its column (an accent: TEXT, the row's full height; the cursor step's notes: ACCENT), chords stacked, lane hits as
 * their notes (a RATCH step's bars in its 2..4 parts, 1 px apart); a TIE carries the bars of the note before through
 * its column; a REST is empty; a slide is a TEXT diagonal from the end of its bar into the next note (not from a
 * RATCH step: it never slides out). Notes outside
 * the view: a 1 px mark on the edge. The cursor: a TEXT column frame; the playhead: a 1 px ACCENT line. The view
 * (proll.lo, the bottom row) fits the notes of the page, else centres on the cursor's note, and follows in steps (a
 * third of the way per frame); graph_signature() holds it, so a page that does not change is not drawn again. */
#define PR_ROWS 21                                  /* semitones shown (1.75 octaves) */
#define PR_RH 5                                     /* px per row */
#define PR_Y0 9                                     /* the top row (canvas y) */
#define PR_X0 35                                    /* the first step column */
#define PR_CW 12                                    /* px per step */
#define PR_KX 24                                    /* the keyboard strip, 9 px */
static struct {
    uint8_t lo, trk, init, moving;                    /* lo: the note of the bottom row; moving: on its way */
    uint32_t frame;
} proll;
static const uint8_t KEY_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

static int32_t pr_note(const step_t *st, uint32_t j)   /* the step's note j (0..3), then its lane hits (-1: none) */
{
    if (j < 4u)
        return j < st->n ? st->note[j] : -1;
    return (st->hit >> (j - 4u)) & 1u ? DRUM_LANE_NOTE[j - 4u] : -1;
}
static uint32_t pr_src(const track_t *t, uint32_t si, uint32_t len)   /* the step whose notes sound at si (NSTEP: none) */
{
    uint32_t k;
    for (k = 0; k < len && seq_steps(t)[si].time == ST_TIE; k++)
        si = (si + len - 1u) % len;
    return step_on(&seq_steps(t)[si]) ? si : NSTEP;
}
/* the rows lit by keys held on the selected track (bit r: row r from the top) */
static uint32_t pr_held(void)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        if (kb_on[k] && kb_trk[k] == song.sel) {
            uint32_t i;
            for (i = 0; i < kb_on[k]; i++) {            /* (0.6.81: a chord's every note) */
                int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - kb_snd[k][i];
                if (r >= 0 && r < PR_ROWS)
                    m |= 1u << r;
            }
        }
    return m;
}
/* once a frame: the view toward the page's notes (centred; once there it stays while they fit); at once on a redraw
 * forced, a gap in the frames, another track or MENU > ANIM OFF */
static void pr_follow(const track_t *t)
{
    uint32_t i, j, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    int32_t lo = 127, hi = -1, tgt, d, cur = proll.lo;
    int snap = ui.force || !proll.init || proll.trk != song.sel || ui.frame != proll.frame + 1u || ANIM_SNAP();
    if (proll.init && proll.frame == ui.frame)
        return;
    for (i = 0; i < 16u && base + i < len; i++) {
        uint32_t s = pr_src(t, base + i, len);
        for (j = 0; s < NSTEP && j < 4u + NLANE; j++) {
            int32_t n = pr_note(&seq_steps(t)[s], j);
            if (n < 0)
                continue;
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    }
    if (hi < 0)
        lo = hi = last_note;
    if (hi - lo <= PR_ROWS - 1)                     /* all fit: centred, then kept while they fit */
        tgt = !snap && !proll.moving && lo >= cur && hi <= cur + PR_ROWS - 1 ? cur : (lo + hi + 1) / 2 - PR_ROWS / 2;
    else {                                            /* too wide: the cursor's (lowest) note in the middle */
        const step_t *st = &seq_steps(t)[ui.cursor];
        tgt = (st->n ? st->note[0] : (lo + hi) / 2) - PR_ROWS / 2;
    }
    tgt = clamp(tgt, 0, 128 - PR_ROWS);
    d = tgt - cur;
    proll.lo = (uint8_t)(snap ? tgt : cur + (d / 3 ? d / 3 : d > 0 ? 1 : d < 0 ? -1 : 0));
    proll.moving = proll.lo != tgt;
    proll.trk = (uint8_t)song.sel;
    proll.frame = ui.frame;
    proll.init = 1;
}
static int32_t pr_row_y(int32_t n) { return PR_Y0 + ((int32_t)proll.lo + PR_ROWS - 1 - n) * PR_RH; }
/* a bar w px wide in `hits` equal parts, 1 px apart (a RATCH step; 1: the bar) */
static __attribute__((noinline)) void pr_split(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t hits)
{
    int32_t k, pw = (w - (int32_t)hits + 1) / (int32_t)hits;
    if (hits < 2u) {
        cv_rect(x, y, w, h, c);
        return;
    }
    for (k = 0; k < (int32_t)hits; k++)
        cv_rect(x + k * (pw + 1), y, pw, h, c);
}
/* the bars of step s in column x (in its RATCH parts, hits; a TIE's carried bars: 1): a 1 px edge mark for a note
 * out of view; first: row y of the step's first note */
static __attribute__((noinline)) void pr_bars(const step_t *st, int32_t x, int32_t w, uint16_t c, int acc_all, int32_t *first, uint32_t hits)
{
    uint32_t j;
    int32_t ybot = PR_Y0 + PR_ROWS * PR_RH;
    for (j = 0; j < 4u + NLANE; j++) {
        int32_t n = pr_note(st, j), y;
        int acc;
        if (n < 0)
            continue;
        acc = acc_all || (j >= 4u && ((st->acc >> (j - 4u)) & 1u));
        y = pr_row_y(n);
        if (*first < -1000)
            *first = y;
        if (y < PR_Y0)
            pr_split(x, PR_Y0, w, 1, c, hits);
        else if (y >= ybot)
            pr_split(x, ybot - 1, w, 1, c, hits);
        else if (acc)
            pr_split(x, y, w, PR_RH, c == T_ACCENT ? c : T_TEXT, hits);
        else
            pr_split(x, y + 1, w, PR_RH - 2, c, hits);
    }
}
static __attribute__((noinline)) void graph_roll(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, ncol, mask = scale_mask(t), held = pr_held();
    const page_t *pg = cur_page();
    const step_t *cs = &TSEL->step[ui.cursor];
    int32_t hw = pg->graph == GR_SHAPE ? (int32_t)shp_i + (int32_t)shp_r * 2
               : pg->id[0] == 8u ? (int32_t)((uint32_t)TSEL->p[P_HRQ] >> 3)
                 + (int32_t)step_dur(cs) * 2 + ST_MICRO(cs) + 16 : 0;
    uint64_t locks = motion_lock_steps(trk_index(t));
    int32_t r, ybot = PR_Y0 + PR_ROWS * PR_RH, gw;
    char nb[8];
    ncol = base < len ? (len - base < 16u ? len - base : 16u) : 0u;
    gw = (int32_t)ncol * PR_CW + 1;
    for (r = 0; r < PR_ROWS; r++) {                 /* rows: the lane, the key, the C names */
        int32_t n = (int32_t)proll.lo + PR_ROWS - 1 - r, y = PR_Y0 + r * PR_RH;
        uint32_t pc = (uint32_t)n % 12u;
        int in = mask == 0xFFFu ? !KEY_BLACK[pc] : (int)((mask >> ((uint32_t)(n - t->p[P_ROOT] + 120) % 12u)) & 1u);
        if (in)
            cv_rect(PR_X0, y, gw, PR_RH, T_LANE);
        if ((held >> r) & 1u)
            cv_rect(PR_KX, y, 9, PR_RH - 1, T_ACCENT);
        else
            cv_rect(PR_KX, y, KEY_BLACK[pc] ? 5 : 9, PR_RH - 1, KEY_BLACK[pc] ? T_DIM : T_RAISE);
        if (pc == 0u) {
            cv_rect(PR_X0, y + PR_RH - 1, gw, 1, T_RAISE);
            note_name(nb, (uint32_t)n);
            GFX_HOOK_ALIGN(0, y, 23, y + PR_RH, AL_V, "piano roll C label on its row");
            GFX_HOOK_ALIGN(0, y, 23, y + PR_RH, AL_R | AL_PASS, "piano roll C labels' right edge");
            {   /* its ink ends at x 23, a column before the keys (by the advance, C1's 1 ended 2 px short) */
                int32_t b[4];
                text_ink(&AF_S, nb, b);
                cv_text_on(23 - b[2], y - 5, &AF_S, nb, T_DIM, T_SURF);   /* (the widest, "C-1", inside the panel) */
            }
        }
    }
    for (i = 0; i <= ncol; i++)                       /* step lines, the beats brighter */
        cv_rect(PR_X0 + (int32_t)i * PR_CW, PR_Y0, 1, ybot - PR_Y0, i % 4u ? T_GRID : T_RAISE);
    for (i = 0; i < ncol; i++) {
        uint32_t si = base + i;
        int32_t x = PR_X0 + (int32_t)i * PR_CW;
        if (si == ui.cursor)
            cv_frame(x, PR_Y0 - 2, PR_CW + 1 + hw, ybot - PR_Y0 + 4, T_TEXT);
        if (song.playing && si == seq_src(t, t->seq_idx))
            cv_rect(x + 6, PR_Y0, 1, ybot - PR_Y0, T_ACCENT);
        if ((locks >> si) & 1u)                       /* a parameter lock: a mark under the step */
            cv_rect(x + 3, ybot + 3, 7, 2, T_ACCENT);
    }
    for (i = 0; i < ncol; i++) {                      /* the notes */
        uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
        const step_t *st, *ns = &seq_steps(t)[nx];
        int32_t x = PR_X0 + (int32_t)i * PR_CW, y = -10000;
        uint16_t col;
        if (s == NSTEP)
            continue;                                 /* a REST, empty, or a TIE after one */
        st = &seq_steps(t)[s];
        col = s == ui.cursor || si == ui.cursor ? T_ACCENT : step_heat(st, 0, c);   /* (JIANT: as hot as it plays) */
        if (s == ui.cursor && ui.pr_focus && ui.pr_focus <= st->n && cur_page()->id[0] == 4u) {   /* (0.6.81) SEQ >
                                                         * NOTE: the chord dimmed, the note in focus lit */
            step_t one = *st;
            int32_t yy = -10000;
            pr_bars(st, s == si ? x + 2 : x - 1, s == si ? 9 : 12, T_MID, 0, &y, s == si ? step_ratchet(st) : 1u);
            one.n = 1; one.note[0] = st->note[ui.pr_focus - 1u]; one.hit = 0;
            pr_bars(&one, s == si ? x + 2 : x - 1, s == si ? 9 : 12, T_ACCENT, 1, &yy, s == si ? step_ratchet(st) : 1u);
        } else if (s == si) {                         /* (0.6.88: its TIMING off the grid, shown off it) */
            int32_t mo = ST_MICRO(st) * PR_CW / 32;
            pr_bars(st, x + 2 + mo < PR_X0 ? PR_X0 : x + 2 + mo, 9, col, (st->flags & SF_ACCENT) != 0u, &y, step_ratchet(st));
        }
        else                                          /* a TIE: the bars on through the gap before */
            pr_bars(st, x - 1, 12, col, (st->flags & SF_ACCENT) != 0u, &y, 1u);
        if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&   /* (a ratcheted step never slides out) */
            ns->time == ST_NOTE && ns->n && y >= PR_Y0 && y < ybot) {
            int32_t ny = clamp(pr_row_y(ns->note[0]), PR_Y0, ybot - PR_RH);
            cv_line(x + 10, y + 2, x + 14, ny + 2, T_TEXT);   /* the slide into the next note */
        }
    }
    if (ui.entry_open && !ui.ent_arp && ui.ent_nn && ui.ent_len > 1u) {   /* (0.6.81) a chord held, KNOB 1 its length:
                                                         * the length to be written, outlined from the cursor on */
        uint32_t k, j;
        for (k = 0; k < ui.ent_len && k < len; k++) {
            uint32_t si = (ui.cursor + k) % len;
            int32_t x;
            if (si < base || si >= base + ncol) continue;
            x = PR_X0 + (int32_t)(si - base) * PR_CW;
            for (j = 0; j < ui.ent_nn; j++) {
                int32_t y = pr_row_y(ui.ent_notes[j]);
                if (y < PR_Y0 || y >= ybot) continue;
                cv_frame(k ? x - 1 : x + 2, y, k ? 13 : 10, PR_RH, T_ACCENT);
            }
        }
    }
    if (song.g[G_STRN]) {                             /* (0.6.45) ALL TR (SCL 2): the notes sound moved, shown */
        cv_num_r(PANEL_X0 + PANEL_W, 0, &AF_S, song.g[G_STRN] < 0 ? -song.g[G_STRN] : song.g[G_STRN],
                 song.g[G_STRN] < 0 ? "ALL TR -" : "ALL TR +", T_ACCENT, T_SURF);
    }
}
/* SEQ > STEP on a DRUM track: the grid, 8 lanes x the 16 steps of the page shown. Lanes by their two-letter
 * names (BD SD CP CH OH TM RS CB; CG CL CY on the other kits). A hit is a rounded square (accented: the
 * accent; a RATCH step's: its 2..4 parts as bars), an empty step a dot (brighter on the beats and on the selected lane); the selected lane is
 * underlaid RAISE, the cursor framed in TEXT; a TEXT bar over the step playing */
static __attribute__((noinline)) void graph_grid(const track_t *t, uint16_t c)
{
    uint32_t l, i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    uint64_t locks = motion_lock_steps(trk_index(t));
    int32_t y0 = 6;
    for (i = 0; i < 16u && base + i < len; i++)     /* a parameter lock: a mark over the step */
        if ((locks >> (base + i)) & 1u)
            cv_rect(41 + (int32_t)i * 12, 1, 8, 2, T_ACCENT);
    for (l = 0; l < NLANE; l++) {
        int32_t y = y0 + 4 + (int32_t)l * 14;
        int sel = l == ui.lane;
        uint16_t row = sel ? T_RAISE : T_SURF;
        if (sel) {
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS, "drum lane fill centred");
            cv_rrect(6, y, 228, 14, 3, T_RAISE, T_SURF);   /* (6 .. 234, as a list row; the hits 40 .. 230) */
        }
        GFX_HOOK_ALIGN(0, y + 2, 0, y + 12, AL_V, "drum lane label on its hits' line");
        cv_text_on(10, y - 1, &AF_S, drum_lane_txt(t, l, 1), sel ? T_ACCENT : T_MID, row);   /* ink rows 2 .. 11, as the hits */
        for (i = 0; i < 16u && base + i < len; i++) {
            const step_t *st = &seq_steps(t)[base + i];
            uint32_t b = 1u << l;
            int32_t x = 40 + (int32_t)i * 12;
            if ((step_lanes(st) & b) && step_ratchet(st) > 1u)
                pr_split(x, y + 2, 10, 10, step_heat(st, step_accents(st) & b, c), step_ratchet(st));
            else if (step_lanes(st) & b)
                cv_rrect(x, y + 2, 10, 10, 2, step_heat(st, step_accents(st) & b, c), row);
            else
                cv_rect(x + 4, y + 6, 2, 2, i % 4u == 0u || sel ? T_MID : T_DIM);
            if (sel && base + i == ui.cursor)          /* the cursor: a 1 px frame */
                cv_frame(x - 1, y + 1, 12, 12, T_TEXT);
        }
    }
    if (song.playing && seq_src(t, t->seq_idx) < len && seq_src(t, t->seq_idx) / 16u == ui.bank)
        cv_rect(40 + (int32_t)(seq_src(t, t->seq_idx) % 16u) * 12, y0 - 1, 10, 3, T_TEXT);
}
/* (QG-1 1.7) SCL: the scale on a real keyboard, in the 16-bit chrome HOME already speaks.
 * Every key is a bevel -- a flat face, one lighter edge, one darker edge -- where the page
 * used to paint flat rectangles, and the card uses its whole height: the footer line carries
 * the two values this page owns (TRANS, CHORD), which is what used to leave the lower half of
 * the card empty (measured: 60 px of nothing under the keys).
 *   - seven white keys, 30 px wide and 1 px apart, from x 12 to 228, y 26 to 100;
 *   - five black keys 18 px wide and 46 tall, centred on the seam after their white key, so
 *     every accidental sits where a piano puts it;
 *   - in the scale the face is the track's colour and the root the accent; out of the scale the
 *     key stays recessed in the card. (3.2) the naturals name their note and nothing else: the
 *     degree digit that sat beside it read as a key number, not as a scale degree;
 *   - the title (ROOT + SCALE, QUANTIZED) sits above the keys, never on one.
 * Every figure read here is the parameter the engine plays. */
static void panel_note(const char *a, const char *b, const char *c);
/* (QG-1) FX: four send channels and the three master modules that act on them, each in its own box.
 * (v1.12) What changed and why:
 *   - the channel names are whole ("CHORUS", "DELAY", "REVERB", not the CHOR/REV the 53 px card could
 *     not hold next to a 12 px icon): the name is its own line now, the icon sits over the value, and
 *     the slim meter keeps the right-hand column, so nothing is abbreviated and nothing is clipped;
 *   - the value is AF_S, one size down from the AF_M it was: four 2-digit numbers plus their meters fit
 *     without touching the card's edge on any palette or style;
 *   - the single "MASTER: EQ:BYP SLICER:OFF WIDTH:100%" ribbon at the bottom is gone. It packed three
 *     unrelated readouts into one 16 px strip (the "empty square" under the meters) and WIDTH is the
 *     STEREO M/S page's own control. In its place, three independent modules, each with its box, its
 *     icon and its real value: EQ (song.g[G_EQMODE], G_EQGAIN), DEPTH (song.g[G_SLDEP], the slicer's
 *     gate) and SLICER (song.g[G_SLMODE], lit while sl.idx is running). No animation, no invented
 *     number: every figure is read from the same global the DSP reads. */
/* (1.3.1) THE MODULE BARS' BALLISTICS: the meters' own law (immediate attack, a quarter of the way down per
 * frame) without the peak hold, which a value does not have. It lives here because these three bars are the
 * only values in the firmware drawn as a fill that has to follow a knob in real time. */
static void fx_ease(int32_t *st, int32_t target)
{
    if (*st < 0)
        *st = target;                                  /* first frame after a page change: no sweep in */
    else if (target >= *st)
        *st = target;
    else
        *st -= (*st - target + 3) >> 2;
}

/* (FASE 4) THE FADER BESIDE THE METER -- what the card is SET TO, next to what the bus is DOING. The FX page
 * shows four sends and its meters, and the meters only ever answered the second question: a bus that is silent
 * is a flat bar whatever the fader says, so "why is CHORUS not audible" had no answer on screen (the fader was
 * only a number, 2 px of which the % sign of "100 %" already used). This is a 2 px slot, the meter's own height,
 * 4 px to its left: dark when nothing is asked for, and filled from the foot with a ramp that goes from the
 * theme's dark to the accent as it climbs, so the head of the bar is where the level is. Two pixels wide on
 * purpose: it reads as a fader's slot, it does not compete with the 12 px plasma meter 4 px away, and six solid
 * bands are the whole cost (a ramp per pixel would be 43 fills a card a frame). */
static void fx_fader_bar(int32_t x, int32_t y, int32_t h, int32_t pct)
{
    int32_t rows = p100(pct) * h / 100, j, step;
    cv_rect(x, y, 2, h, T_BG);                     /* the slot */
    cv_rect(x, y, 2, 1, T_LINE);                   /* and its lip: the bar is a place, even empty */
    if (rows <= 0)
        return;
    step = rows > 6 ? (rows + 5) / 6 : 1;
    for (j = 0; j < rows; j += step) {
        int32_t n = j + step > rows ? rows - j : step;
        cv_rect(x, y + h - j - n, 2, n,
                tint_acc(T_THEME, 15 + j * 85 / rows));   /* dark at the foot, the accent at the head */
    }
}

/* (FASE ADICIONAL 4) THE FX PAGE'S METERS ARE A SCREEN'S, NOT A SESSION'S. vu/hold/hold_t are the bars' ballistics
 * and they must carry from frame to frame -- that is what makes a meter readable -- but they were file-lifetime
 * state with no way back: a screen drawn after another one started its bars from the peaks and the hold lines the
 * previous screen had left, so the sweep's frames (and the pixel baseline) depended on the order of the screens.
 * ui_fx_meter_reset() puts them back to nothing, which is exactly the state the device powers on with. */
static uint8_t fxm_vu[4], fxm_hold[4], fxm_hold_t[4];   /* (the harness's power-on resets them: it includes this
                                                        * file, so it is the same translation unit) */
static int32_t fxm_trk = -1;

static __attribute__((noinline)) void graph_fx(const track_t *t, uint16_t c)
{
    static const char *const FX_LABELS[4] = {"DIST", "CHORUS", "DELAY", "REVERB"};
    static const char *const DIST_TYPES[6] = {"SOFT", "TAPE", "HRTH", "FLUX", "FOLD", "CRSH"};   /* (FASE 5) CRSH: appended with the model */
    static const uint16_t FX_ICON[4] = {ICON_DIST, ICON_CHORUS, ICON_DELAY, ICON_REVERB};
    /* (FASE ADICIONAL 4) THE CARD'S GLYPH IS THE EFFECT THAT IS RUNNING, not the card's name. CHORUS > TYPE draws
     * ENSEMBLE / PHASER / FLANGER (fx.c: the same line, a swept ensemble or four all-passes) and REVERB > TYPE draws
     * ROOM / SPRING / SHIMR / RESO / CLOUD; both cards kept the ensemble's and the spring's glyph whatever was
     * selected. Each type has its own drawing now (assets/icons.json), and the spark still comes from the bus's
     * real return below, so the glyph says WHAT and the spark says HOW MUCH. */
    static const uint16_t CH_ICON[3] = {ICON_CHORUS, ICON_X_PHASER, ICON_X_FLANGER};
    static const uint16_t RV_ICON[5] = {ICON_REVERB, ICON_REVERB, ICON_X_SHIMMER, ICON_REVERB, ICON_REVERB};
    /* (4.0) one ballistics for every bar in the firmware: fx_meter_step (core.h), the helper the FX meter test
     * pins -- an immediate attack, a quarter of the way down per frame, a 30-frame hold. The FX page had grown
     * its own one-pixel release here while that helper sat unused outside its test; now a bus's bar and HOME's
     * mixer's read the same real peaks (fx_vu / trk[].vu) and step them the same way. */
    int32_t pk = t->vu < 0 ? -t->vu : t->vu;   /* the track's post-FX envelope (fx.c mix_part) */
    /* DIST is an insert on the selected track: when it is off (P_DIST == 0) track_dist() leaves the
     * signal untouched and its meter must stay dark, instead of following the dry track the way it
     * used to. The other three buses already read fx.c's real measured peaks, which fall to zero
     * when their send (or their mix) is zero. */
    if (t->p[P_DIST] == 0) pk = 0;
    int32_t bus[4] = {pk, fx_vu[3], fx_vu[4], fx_vu[5]};   /* DIST, chorus, delay, reverb returns */
    int32_t send[4] = {pk, fx_vu[0], fx_vu[1], fx_vu[2]};  /* what each bus actually receives */
    uint32_t i;
    if (fxm_trk != (int32_t)(t - trk)) {           /* the meters belong to one track */
        memset(fxm_vu, 0, sizeof fxm_vu);
        memset(fxm_hold, 0, sizeof fxm_hold);
        memset(fxm_hold_t, 0, sizeof fxm_hold_t);
        fxm_trk = (int32_t)(t - trk);
    }

    /* (1.3) THE PANEL USES ITS WHOLE HEIGHT, and every meter sits inside its card. The four cards were 62 px tall
     * inside a plate that stopped at row 68, and the three modules filled a 28 px strip under them: rows 99..121
     * were empty while the page's meters were the narrowest on the instrument. The cards are 80 tall now (4..84),
     * the plate follows them, the modules are 30 tall and live in the rows the page was wasting (88..118), and
     * mx is cx + 39: the old track started at cx + 43 and was 12 px wide on a 53 px card, so all four bars hung
     * two pixels past the card's edge -- the "corridos" the owner saw. 39 + 12 + 3 = 54, the card's own width. */
    cv_rrect(3, 2, 234, 79, 6, T_SURF, T_BG);
    /* (1.2.6) THE PANEL IS THE CONSOLE'S GRADIENT, like FX > BUSES' (fxb_grad): the plate's own ramp is a light
     * bevel, and on this page the owner read it as a flat box next to a screen that is a gradient. ux_ground_rows
     * walks the accent from 10 to 45 % over the panel's height, solid, so the page's light comes from below. */
    ux_ground_rows(5, 3, 230, 77, 22, 62, 10, 45, 3, 81, 100);
    for (i = 0; i < 4u; i++) {
        int32_t cx = 6 + (int32_t)i * 57;
        int32_t val = p127(t->p[P_DIST + i]);
        /* (1.3.1) THE METER STARTS UNDER THE NAME, with air between them: "CHORUS" and "REVERB" are six
         * glyphs of AF_S and their line runs to cx + 39, right over the meter's column (cx + 35), so the bar
         * used to cut through the last two letters. The name is one row higher (ink 8 .. 16, its line ends on
         * 17) and the meter opens on 22: six rows of air, and the bar is still 16 x 43 (22 .. 64). */
        /* (FASE 5e) THE FADER'S INDICATOR AND THE PERCENTAGE NO LONGER SHARE A COLUMN. The bar that shows how much
         * of the effect is applied sat at mx - 5, five pixels left of the meter (cx + 35), and the value's line
         * started at cx + 3: "100 %" is 27 px at AF_S, so its % ran from cx + 28 to cx + 34 -- straight through the
         * fader's slot at cx + 30/31 -- and its ink also reached the rows the meter and the slot open on (22). The
         * meter is 13 px wide at cx + 39 now, the slot sits at cx + 35 with a 4 px gap after the longest value, and
         * the value's own line moved up to 17: three separate zones, whatever the digits. */
        int32_t mx = cx + 39, my = 22, mh = 43;
        /* (v1.8.4) THE METER'S FULL SCALE IS THE SIGNAL'S, 32767. These bars were clamped to 7000, a scale
         * from when the track's envelope was a 0..7000 peak; fx.c has measured |x| of the part's own sample
         * (Q15, 0..32767) since v1.9, so ANY note -- 17 638 was the probe's plain one, 252 % of 7000 -- put
         * DIST at the top before a hand touched it, and the owner read it as "1 % of distortion pegs the
         * meter". It was the scale, not the drive. The four cards, their clip dots and the send ticks now use
         * the same 32767 the mixer's meters and the MASTER VU use. */
        int32_t lvl = p32767(bus[i]);        /* the return, not the fader */
        int32_t inpx = p32767(send[i]) * mh / 32767;
        char num[8];

        cv_rrect(cx, 4, 54, 75, 5, T_SURF, T_BG);
        ux_ground_rows(cx + 2, 5, 50, 73, 22, 62, 10, 45, 5, 78, 100);   /* (1.2.6) its own gradient */
        /* (1.2.6) its texts sit on the gradient now, not on a flat T_SURF: the background they are blended over is
         * the ramp's own colour at that row, or the letters would be drawn on a tone they are not lying on. */
        cv_text_on(cx + 3, 5, &AF_S, FX_LABELS[i], T_TEXT, ux_ground_at(0, 73, 10, 45));   /* the whole name, on its own line */
        /* (1.3) the value owns the card's left column and the icon sits under it: with the meter 16 px wide the
         * value could not stay right-aligned to it without running into the icon (the old pair was 12 px apart). */
        /* (FASE ADICIONAL 2) THE FOUR CARDS' GLYPHS ANSWER THEIR OWN BUS. Every effect page has painted its
         * parameter glyph with depth and one spark walking its foot while the page's bus carries signal
         * (icons.c, cv_icon_card); the FX page's four cards -- the bus console itself -- were the last place
         * still drawing the flat 12 px icon. They use the same primitive now, with the same spark, driven by the
         * return this card's own meter is already showing: a silent bus keeps the frame the cache holds, and the
         * four glyphs move only when their effect is heard. */
        {
            uint32_t ic = FX_ICON[i];
            if (i == 1u)
                ic = CH_ICON[(uint32_t)song.g[G_CTYPE] % 3u];
            else if (i == 3u)
                ic = RV_ICON[(uint32_t)song.g[G_RTYPE] % 5u];
            cv_icon_card(cx + 3, 33, 0, 0, 12, ic, T_MID, ux_ground_at(28, 73, 10, 45),
                         icon_spark(lvl), lvl);
        }
        /* (3.1) the four sends are MIDI 0..127 inside (presets, automation, the DSP's own maths keep
         * that range) and 0..100 % on screen: the conversion happens here, once, for the label. */
        fmt_int(num, (val * 100 + 63) / 127);
        str_cat(num, sizeof num, "%");
        /* (FASE 5e) the value's line ends at cx + 33 with three digits ("100 %" is 27 px from cx + 3), so the
         * fader's slot at cx + 35 keeps its gap, and its ink clears the meter's top row. */
        cv_text_on(cx + 3, 17, &AF_S, num, val ? T_TEXT : T_DIM, ux_ground_at(12, 73, 10, 45));
        /* (1.3) the type / SEND label moved down with the card: it was at y 40 on a 62 px card and is at 71 on an
         * 80 px one, so the meter gets the rows between the value and it instead of the label splitting them. */
        /* (ETAPA XIP/TEMAS) THE TYPE / SEND LABEL MOVES UP FIVE ROWS. At 66 its ink ran to 75 with the card's
         * rim at 79 and the ramp's last band at 76: the word sat on the edge and the band's own boundary read
         * as a rule struck through it. At 61 it keeps six rows above the rim and sits inside the ramp's body. */
        cv_text_on(cx + 3, 56, &AF_S, i == 0 ? DIST_TYPES[(uint32_t)t->p[P_DTYPE] % 6u] : "SEND",
                   i == 0 ? T_ACCENT : T_MID, ux_ground_at(51, 73, 10, 45));
        /* (FASE 4/16) ONE LAMP, THREE READINGS: accent at clip, theme while the bus carries signal
         * (its own return, not the track envelope) OR the effect is enabled (val > 0, even if silent),
         * line when it is bypassed (val == 0). Same existing lvl and val, one cv_rect instead of three. */
        cv_rect(cx + 47, 6, 3, 3, lvl >= 32700 ? T_ACCENT : (lvl > 64 || val) ? T_THEME : T_LINE);

        /* (3.6) The meter is an instrument, not a decoration. fx.c measures each bus's peak once a
         * block (fx_vu) while the UI redraws at ~30 fps: drawing that raw peak made the bar jump with
         * whichever block the frame happened to land on, and the peak-hold arrays were never written at
         * all -- vu[] and hold[] stayed 0, so the trail, the hold line and the input tick were dead code
         * drawing nothing, with the same bar drawn three times at three different lengths. Now vu[i]
         * follows the real level with an immediate attack and a ~4-frame release, hold[i] keeps its
         * highest point for 30 frames and then falls a pixel a frame, and one thin tick marks what the
         * bus actually receives. Every figure is the DSP's own. */
        cv_rect(mx, my, 13, mh, T_BG);                /* the track: 13 of the card's 54 px, 2 px from its edge */
        {   /* (3.7) HOME's own meter: the segmented plasma bar, with the same attack/decay ballistics */
            /* (FASE FX 2026-11-27) THE CURVE, NOT THE RAW AMPLITUDE. It was fx_meter_target(), linear in
             * the peak, so a quiet part sat in the bottom few pixels: see fx_meter_curve (core.h). */
            int32_t target = fx_meter_curve_soft(lvl);
            uint16_t heat0 = i == 0 ? 60u : (uint16_t)(96u + (uint32_t)i * 24u);
            gw_segbar(mx + 2, my, 9, mh, 8, fx_meter_step(&fxm_vu[i], &fxm_hold[i], &fxm_hold_t[i], target, 255), heat0, 1);
        }
        /* (FASE 4) and the fader's own setting beside the meter, in the 5 px the value's line leaves free
         * between cx + 29 (where "100 %" ends) and mx - 1: the two bars now answer both questions at a
         * glance -- what is asked for (thin, left) and what is coming back (plasma, right). */
        fx_fader_bar(mx - 4, my, mh, (val * 100 + 63) / 127);   /* (5e) its own column, 4 px left of the meter */
        if (i && inpx > 0)                            /* what the bus receives, over the return */
            cv_rect(mx + 5, my + mh - inpx, 3, 1, T_MID);
        if (lvl >= 32700)                             /* full scale: the head of the meter clips */
            cv_rect(mx + 2, my, 9, 2, T_ACCENT);
    }

    /* (1.3.1) THE THREE MASTER MODULES ARE INSTRUMENTS: each one now shows the thing it measures and moves
     * with it. They are 76 x 39 at 82 .. 120 (the rows the page used to leave empty), with the value on its
     * own line and a 68 x 9 bar under it.
     *   - EQ is bipolar: the bar's centre is 0 dB, the fill runs from the centre to the gain's position and
     *     the head sits there. Flat and bypassed read at a glance (no fill, head on the centre, DIM).
     *   - DEPTH keeps a quarter scale over the fill, so 25 / 50 / 75 % are readable, and its head marks the
     *     exact gate.
     *   - SLICER lights the 16 steps of the pattern it will actually gate (sl_pattern) and the running one
     *     stands a pixel taller in the accent colour, so the page and the audio agree frame by frame.
     * All three ease with the meters' ballistics (fx_ease: immediate attack, a quarter down per frame), so a
     * knob turned fast does not tear the bar and a value that stops still settles in a couple of frames. */
    {
        static const int32_t MX3[3] = {3, 82, 161};
        static const uint16_t IC[3] = {ICON_TONE, ICON_LEVEL, ICON_STEPS};
        static const char *const NM[3] = {"EQ", "DEPTH", "SLICER"};
        static int32_t bar[3] = {-1, -1, -1};         /* the three fills, 0..68 px, eased */
        uint32_t m;
        char vb[12];
        for (m = 0; m < 3u; m++) {
            /* (FASE 2/8) THE SEVEN BOXES ARE ONE FAMILY. The three modules were a different ground: a 3 px corner
             * and a ramp of their own (14..50 over T_SURF, 6..32 over the accent, 37 rows) beside the four
             * cards' 5 px corner and 22..62 / 10..45 -- and two of their texts asked ux_ground_at for the
             * accent band (10..45) while their body had been filled with (6..32), so the icon and the name sat
             * on a tone that was not under them (a halo the layout lint cannot see). Same corner, same ramp,
             * same direction; only the height differs, and the row asked of ux_ground_at is the module's own. */
            cv_rrect(MX3[m], 82, 76, 39, 5, T_SURF, T_BG);
            ux_ground_rows(MX3[m] + 2, 83, 72, 37, 22, 62, 10, 45, 83, 119, 100);   /* (1.2.6) the bottom row too */
            cv_icon_on(MX3[m] + 4, 83, 12, IC[m], T_MID, ux_ground_at(0, 37, 10, 45));
            cv_text_on(MX3[m] + 19, 81, &AF_S, NM[m], T_DIM, ux_ground_at(0, 37, 10, 45));
            cv_rect(MX3[m] + 4, 108, 68, 9, T_BG);        /* the bar's track, under the value */
        }
        /* EQ: its mode (N_EQMODE) and where the gain sits, from the centre out */
        {
            uint32_t em = (uint32_t)clamp(song.g[G_EQMODE], 0, 4);
            int32_t gdb = (int32_t)clamp(song.g[G_EQGAIN], -24, 24);
            int32_t px = (gdb + 24) * 62 / 48 + (gdb >= 0 ? 3 : 0);   /* -24 .. +24 dB, marker 4 wide */
            fx_ease(&bar[0], px);
            if (em) {
                int32_t c = 34;                        /* the centre: 0 dB */
                str_cpy(vb, N_EQMODE[em], sizeof vb);
                cv_text_on(MX3[0] + 4, 94, &AF_S, vb, T_THEME, ux_ground_at(11, 37, 10, 45));
                if (bar[0] >= c)                          /* boost: centre -> right, dim at the centre */
                    ux_gradbar(MX3[0] + 4 + c, 110, bar[0] - c, 5, T_THEME, 0);
                else                                      /* cut: left -> centre, lit at the far end */
                    ux_gradbar(MX3[0] + 4 + bar[0], 110, c - bar[0], 5, T_THEME, 1);
                cv_rect(MX3[0] + 4 + bar[0], 108, 4, 9, T_ACCENT);   /* where the gain sits */
            } else {
                cv_text_on(MX3[0] + 4, 94, &AF_S, "BYP", T_DIM, ux_ground_at(11, 37, 10, 45));
                cv_rect(MX3[0] + 4 + 32, 110, 2, 5, T_DIM);  /* flat and bypassed: the centre only */
            }
            cv_rect(MX3[0] + 4 + 34, 108, 1, 9, T_LINE);      /* the 0 dB line, over the fill */
        }
        /* DEPTH: the slicer's gate (song.g[G_SLDEP], 0..127), filled with its quarter scale */
        {
            int32_t d = p127(song.g[G_SLDEP]), w = d * 68 / 127, q;
            fx_ease(&bar[1], w);
            fmt_int(vb, pct127(d));
            str_cpy(vb + str_len(vb), "%", 2);
            cv_text_on(MX3[1] + 4, 94, &AF_S, vb, d ? T_TEXT : T_DIM, ux_ground_at(11, 37, 10, 45));
            if (bar[1] > 0)
                cv_rect(MX3[1] + 4, 110, bar[1], 5, song.g[G_SLMODE] ? T_THEME : T_DIM);
            if (bar[1] > 0)                            /* the head, and where it is going */
                cv_rect(MX3[1] + 2 + bar[1], 108, 2, 9, d ? T_ACCENT : T_DIM);
            for (q = 1; q < 4; q++)                    /* 25 / 50 / 75 % over the fill */
                cv_rect(MX3[1] + 4 + q * 17, 110, 1, 5, T_BG);
        }
        /* SLICER: OFF / GATE / STUT, the pattern it will gate and the step running now (slicer.c sl.idx) */
        {
            uint32_t sm = (uint32_t)clamp(song.g[G_SLMODE], 0, 2), k, pat = sl_pattern();
            str_cpy(vb, N_SLCR[sm], sizeof vb);
            cv_text_on(MX3[2] + 4, 94, &AF_S, vb, sm ? T_THEME : T_DIM, ux_ground_at(11, 37, 10, 45));
            for (k = 0; k < 16u; k++) {
                int32_t sx = MX3[2] + 4 + (int32_t)k * 4;
                int on = sm && ((pat >> k) & 1u), now = sm && k == (sl.idx & 15u);
                if (now)                               /* the step the audio is on: taller, accent */
                    cv_rect(sx, 107, 3, 10, T_ACCENT);
                else if (on)
                    cv_rect(sx, 109, 3, 8, T_THEME);
                else
                    cv_rect(sx, 111, 3, 6, T_RAISE);
            }
        }
    }
}
/* SLICER and SL BUS pages (JIANT 0.6.3: one, on a bus): the pattern's 16 steps, a 'x' step a full bar; a '.' step: GATE
 * a bar as high as it stays open (DEPTH), STUT hatched (it repeats the last 'x'); the step playing underlined. Under
 * them what goes in: T1..T6 and FX, lit ON. Grey when OFF */
static __attribute__((noinline)) void graph_slicer (const track_t *gt, uint16_t c) {
    uint32_t i, pat = sl_pattern(), mode = (uint32_t)song.g[G_SLMODE], cur = sl.idx;
    int32_t open = 52 - song.g[G_SLDEP] * 52 / 127;     /* px a closed GATE step keeps */
    int32_t k;
    uint16_t col = mode == SL_OFF ? T_DIM : c;
    if (ux.chamfer && !ux.style) {
        /* QUANTUM GAMMAWAVE // QG-1: 4-Track Analog Audio Waveform Tape Deck (y = 4..69) */
        int32_t lane, x, head_x = 18 + (int32_t)(cur & 15u) * 13;
        gw_oct_panel(8, 4, 224, 65, 4, T_BG, T_LINE, 1, T_THEME);
        /* Top Yellow Tape Loop Bracket */
        cv_rect(52, 6, 136, 2, bg_col(228));
        for (k = 0; k < 2; k++)
            cv_rect(k ? 186 : 52, 6, 2, 5, bg_col(228));
        /* 4 Continuous Scrolling Analog Audio Waveform Lanes (T1 DUB, T2 PLAY, T3 PLAY, T4 PLAY) */
        for (lane = 0; lane < 4; lane++) {
            int32_t cy = 17 + lane * 14, on = song.g[G_SLT1 + lane] != 0;
            uint16_t lc = !on ? T_DIM : lane == 0 ? bg_col(176) : lane == 1 ? T_ACCENT : lane == 2 ? bg_col(224) : bg_col(112);
            cv_rect(12, cy, 216, 1, T_GRID);
            /* Left Track Dub/Play LED */
            cv_rect(13, cy - 2, 4, 5, lane == 0 ? bg_col(184) : on ? T_ACCENT : T_RAISE);
            for (x = 20; x < 226; x += 2) {
                uint32_t step = (uint32_t)((x - 20) * 16 / 206);
                int32_t gate = ((pat >> step) & 1u) ? 5 : (open * 5 / 52);
                uint32_t sidx = (scope_w - 226u + (uint32_t)x + (uint32_t)lane * 37u) & (SCOPE_N - 1u);
                int32_t env = ((scope_buf[sidx] < 0 ? -scope_buf[sidx] : scope_buf[sidx]) * gate / 9000) +
                              (((bg_sin((uint32_t)(x * (1100 + lane * 420)) + ui.frame * 900u) < 0
                                    ? -bg_sin((uint32_t)(x * (1100 + lane * 420)) + ui.frame * 900u)
                                    : bg_sin((uint32_t)(x * (1100 + lane * 420)) + ui.frame * 900u)) * gate) >> 15);
                env = clamp(env, 1, 5);
                cv_rect(x, cy - env, 1, 2 * env + 1, lc);
            }
        }
        /* Vertical White-Hot Analog Tape Head */
        cv_rect(head_x, 6, 2, 61, T_TEXT);
        for (k = 0; k < 2; k++)
            cv_rect(head_x - 2, k ? 65 : 5, 6, 3, T_THEME);
    } else {
        for (i = 0; i < 16u; i++) {
            int32_t x = bar_x(i), y;
            if ((pat >> i) & 1u) {
                cv_rrect(x, 8, 9, 54, 2, mode == SL_OFF ? T_RAISE : col, T_SURF);
            } else if (mode == SL_STUT) {
                for (y = 8; y < 62; y += 4)
                    cv_rect(x, y, 9, 1, col);
            } else {
                cv_rrect(x, 59, 9, 3, 1, T_RAISE, T_SURF);
                if (open > 3)
                    cv_rrect(x, 62 - open, 9, open, 2, T_RAISE, T_SURF);
            }
            if (mode != SL_OFF && i == cur)         /* (FASE 7) on the bars' own foot: at 65 it was three rows
                                                      * below them and, at the left edge, read as a stray tick */
                cv_rect(x, 63, 9, 2, T_ACCENT);
        }
    }
    /* (FASE 9) THE SLICER'S BADGE. The tape deck fills 4..90 and the bus chips 74..90; rows 92..112 of the panel
     * are empty on this page, so the plate goes there, clear of every drawing, lit by the gate the slicer is
     * opening now (the same pattern the steps above read). */
    /* (FASE 7) INSIDE THE PANEL. At y = 96 with a 22 px plate the badge ran to row 118 and the panel's foot is at
     * 112: the last two rows were painted over the border and the glyph read as cut. A 20 px plate at 91 ends on
     * 110, one row clear of the panel's foot, under the bus chips. */
    /* (MINI FASE FX 2026-12-11) A LITTLE SMALLER AND A LITTLE HIGHER: the owner's "reducir apenas y desplazarlo
     * ligeramente hacia arriba" of the SLICER badge, on every page that draws it. 20 -> 18 px, two rows up;
     * v3.4.41 takes it to 17 px and one row higher again, keeping the right margin and the drawing. */
    cv_rect(12, 96, ((int32_t)song.g[G_SLRATE] + 1) << 3, 4, T_ACCENT);
    fx_emblem(228 - 17 - 2, 88, 17, 31, mode == SL_OFF ? 0 : (int32_t)((pat & 1u) ? 190 : 90));   /* (v3.4.41) a
                                                                                                  * little smaller and
                                                                                                  * a little higher */
    for (i = 0; i < NTRK + 1u; i++) {                   /* T1..T6, FX: in or not. G_SLT6 is G_SLT1 + 5, so the
                                                         * NTRK tracks are G_SLT1 + i and only FX is extra; with
                                                         * NPART 6 the old NTRK + 2 drew a seventh chip "7" at
                                                         * x 232, past the 240-px screen (v3.7.8) */
        int32_t x = 8 + 32 * (int32_t)i, on = song.g[i == NTRK ? G_SLFX : G_SLT1 + i] != 0;
        uint16_t fill = on ? (mode == SL_OFF ? T_MID : c) : T_RAISE, ink = on ? T_INK : T_DIM;
        char b[3] = {(char)('1' + i), 0, 0};
        if (i == NTRK) { b[0] = 'F'; b[1] = 'X'; }
        GFX_HOOK_ALIGN(x, 74, x + 26, 90, AL_HV, "SLICER bus chip label centred");
        cv_pill(x, 74, 26, 16, 4, &AF_S, b, CAP_IN(S, 16), ink, fill, T_SURF);
    }
}
/* (FASE 3) ARP: the keys the player is holding, the note the arpeggiator is sounding and the route it
 * walks, read from the sequencer's own state (track_t's held/arp_note/arp_ch/arp_idx/arp_walk) and the
 * parameters the engine plays. Nothing here is a decorative pattern: the keyboard lights the keys that
 * are down, the route strip lists the notes the arp built (sorted or as played, over OCT octaves) and
 * marks the place arp_pick took this step, and the three meters are GATE, SWING and PROB as stored.
 * A page with the arp off says so and draws no route. */
/* (v3.3.31) THE CHORD THE PLAYER IS HOLDING, NAMED. The ARP page drew one thing at a time: the keyboard lit
 * what was down, but nothing said WHICH chord it was, what its root was, which note was in the bass or how many
 * notes it had, and the route mixed what the arp built with what the arp was sounding. This page separates the
 * two: the input is the chord, named from its own pitch classes, and the output is the note the arp is playing.
 * The name is a template match over the twelve pitch classes (triads, sevenths and sixths): exact masks only, so
 * a chord the table does not know is named by nothing at all instead of by a guess. */
static const char *const ARP_SUF[] = {"", "m", "dim", "aug", "sus2", "sus4", "7", "maj7", "m7", "dim7", "m7b5", "6", "m6"};
static const uint16_t ARP_TMP[] = {0x091, 0x089, 0x049, 0x111, 0x085, 0x0A1, 0x491, 0x891, 0x489, 0x249, 0x449, 0x291, 0x289};
#define ARP_NTMP 13u
/* the words the page prints for the bass's degree and for the three values */
static const char *const ARP_INV[] = {"ROOT", "1st", "2nd", "3rd"};
static const char *const ARP_METER[] = {"GATE ", "SWING ", "PROB "};
/* the chord of the held notes: 1 when it has a name, with its root pitch class and the inversion the bass makes
 * (0 root position, 1 first inversion, ...). `bass` is the lowest note held, in MIDI. */
static int arp_chord_name(const track_t *t, char *nm, uint32_t sz, uint32_t *root, uint32_t *inv, int32_t *bass)
{
    uint32_t pc[16], n = 0, m = 0, i, j, k;
    int32_t lo = 128;
    for (i = 0; i < t->nheld && i < 16u; i++) {
        uint32_t p = t->held[i] % 12u, x;
        if ((int32_t)t->held[i] < lo)
            lo = t->held[i];
        if ((m >> p) & 1u)
            continue;
        m |= 1u << p;
        for (x = n; x > 0u && pc[x - 1u] > p; x--)     /* ascending, so the root search starts at the lowest one */
            pc[x] = pc[x - 1u];
        pc[x] = p, n++;
    }
    *bass = n ? lo : 0;
    if (!n)
        return 0;
    for (i = 0; i < n; i++) {
        uint32_t r = pc[i], rel = 0, b, d, v;
        for (j = 0; j < n; j++)
            rel |= 1u << ((pc[j] + 12u - r) % 12u);
        for (k = 0; k < ARP_NTMP; k++) {
            if (rel != ARP_TMP[k])
                continue;
            b = (uint32_t)((lo % 12 + 12 - (int32_t)r) % 12);
            d = 0;
            for (v = 0; v < 12u; v++)                  /* the bass's degree in the chord's own stack */
                if (rel & (1u << v)) {
                    if (v == b)
                        break;
                    d++;
                }
            str_cpy(nm, N_NOTE[r], sz);
            str_cat(nm, sz, ARP_SUF[k]);
            *root = r, *inv = d;
            return 1;
        }
    }
    return 0;
}
/* a note as "C#4": its name and its octave, in the 8 B slot the caller hands over */
static void arp_note_str(char *b, int32_t note)
{
    b[0] = 0;
    if (note <= 0)
        return;
    str_kv(b, 8, N_NOTE[(uint32_t)note % 12u], note / 12 - 1);
}
/* the note the NEXT step will pick, when the mode lets it be known before it happens: -1 when it cannot (RND
 * rolls its coin on the step itself, CHORD sounds the whole list at once, TRANS follows the keys) */
static int32_t arp_next_note(const track_t *t, const uint32_t *list, uint32_t len, uint32_t m)
{
    if (!len || m == AM_TRNS || m == AM_RND || m == AM_CHORD)
        return -1;
    if (m == AM_WALK)
        return (int32_t)list[t->arp_walk < len ? t->arp_walk : len - 1u];
    return (int32_t)list[arp_step_index(m, t->arp_idx, len) % len];
}
static uint32_t arp_route_now(const track_t *t, uint32_t len);
/* the list slot being sounded right now, taken from the note itself: the same place the formula points at when
 * the two agree, and otherwise the slot whose note IS the one the synth is playing. 0xFFFFFFFF when nothing is
 * sounding or the place is not knowable (RND before its first pick). */
static uint32_t arp_true_cur(const track_t *t, const uint32_t *list, uint32_t len)
{
    uint32_t i, cand, fallback = 0xFFFFFFFFu;
    if (!len || !t->arp_note)
        return 0xFFFFFFFFu;
    cand = arp_route_now(t, len);
    for (i = 0; i < len; i++)
        if (list[i] == (uint32_t)t->arp_note) {
            if (i == cand)
                return i;
            if (fallback == 0xFFFFFFFFu)
                fallback = i;
        }
    return fallback;
}

/* the place in the route this step took: the same formulas arp_pick uses, with arp_idx having already
 * advanced one past the pick. RND cannot be known before it is drawn (a sentinel), CHORD takes all. */
static uint32_t arp_route_now(const track_t *t, uint32_t len)
{
    uint32_t m = (uint32_t)p15(t->p[P_AMODE]), i = t->arp_idx ? t->arp_idx - 1u : 0u;
    if (!m || !len)
        return 0xFFFFFFFFu;
    if (m == AM_RND)
        return 0xFFFFFFFEu;                       /* the next pick is not knowable: no place is marked */
    if (m == AM_WALK)
        return (uint32_t)t->arp_walk < len ? t->arp_walk : len - 1u;
    if (m == AM_CHORD)
        return 0u;
    return arp_step_index(m, i, len);
}
static __attribute__((noinline)) void graph_arp(const track_t *t, uint16_t c)
{
    static const uint8_t WN[7] = {0, 2, 4, 5, 7, 9, 11};          /* C D E F G A B */
    static const uint8_t BK[5] = {1, 3, 6, 8, 10};                  /* the five accidentals */
    static const uint8_t BW[5] = {0, 1, 3, 4, 5};                   /* the white key before each */
    uint32_t i, j, o, m = (uint32_t)p15(t->p[P_AMODE]), oct = (uint32_t)clamp(t->p[P_AOCT], 1, 4);
    uint32_t len = 0, list[64], cnt, cur, start = 0, nh = t->nheld;
    int32_t gate = clamp(t->p[P_AGATE], 1, 127), swing = p100(t->p[P_ASWING]);
    int32_t prob = p127(t->p[P_APROB]), base, lo = 128, hi = -1, bass = 0;
    char b[24], q[10], b2[12];

    for (i = 0; i < nh; i++) {
        list[len++] = t->held[i];
        if (t->held[i] < lo) lo = t->held[i];
        if ((int32_t)t->held[i] > hi) hi = t->held[i];
    }
    cnt = len;
    len = 0;                                    /* the list is rebuilt from its held notes, as arp_step does */
    if (!t->p[P_AORDER])
        for (i = 1; i < cnt; i++)
            for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                uint32_t x = list[j]; list[j] = list[j - 1]; list[j - 1] = x;
            }
    for (o = 0; o < oct; o++)
        for (i = 0; i < cnt && len < 64u; i++)
            list[len++] = (uint32_t)p127((int32_t)list[i] + 12 * (int32_t)o);
    if (m == AM_REPEAT) { list[0] = nh ? t->held[nh - 1u] : 0u; len = 1; }
    if (m == AM_UP8 && len && len < 64u)
        list[len++] = (uint32_t)p127((int32_t)list[0] + 12 * (int32_t)oct);
    if (m == AM_TRNS || !m) len = 0;
    cur = arp_true_cur(t, list, len);        /* the slot that is really sounding, not the formula's */

    /* header: the mode and whether the keys are being held or latched */
    str_cpy(b, "ARP  ", sizeof b);
    str_cat(b, sizeof b, N_AMODE[m]);
    if (t->p[P_AHOLD])
        str_cpy(q, "LATCH", sizeof q);
    else {
        fmt_int(q, (int32_t)nh);
        str_cat(q, sizeof q, nh == 1u ? " KEY" : " KEYS");
    }
    scl_head(b, q, t->p[P_AHOLD] ? T_ACCENT : nh ? T_MID : T_DIM);
    cv_rect(12, 17, 216, 1, T_LINE);

    /* ---- INPUT: the chord itself, named, with its root, bass, inversion and size ---- */
    cv_rect(116, 22, 1, 36, T_LINE);                     /* the wall between what goes in and what comes out */
    cv_text(10, 18, &AF_S, "IN", T_MID);
    cv_text(122, 18, &AF_S, "OUT", T_MID);
    {
        char cn[16], bs[8];
        uint32_t root = 0, inv = 0, named;
        named = (uint32_t)arp_chord_name(t, cn, (uint32_t)sizeof cn, &root, &inv, &bass);
        arp_note_str(bs, bass);
        if (named && inv) {                              /* a slash chord names its bass: C/E */
            str_cat(cn, sizeof cn, "/");
            str_cat(cn, sizeof cn, N_NOTE[(uint32_t)bass % 12u]);
        }
        cv_text(10, 30, &AF_M, named ? cn : nh ? "?" : "--", named ? T_TEXT : T_DIM);
        cv_text_next(10, 50, &AF_S, "ROOT ", T_MID, named ? N_NOTE[root] : "--", named ? T_TEXT : T_DIM);
        cv_text_next(58, 50, &AF_S, "BASS ", T_MID, nh ? bs : "--", nh ? T_TEXT : T_DIM);
        cv_text_next(10, 62, &AF_S, "INV ", T_MID, named ? ARP_INV[inv > 3u ? 3u : inv] : "--",
                     named ? T_TEXT : T_DIM);
        if (nh) {
            fmt_int(b2, (int32_t)cnt);
            str_cat(b2, sizeof b2, cnt > 1u ? " NOTES" : " NOTE");
        } else {
            str_cpy(b2, "NO KEYS", sizeof b2);
        }
        cv_text(58, 62, &AF_S, b2, nh ? T_TEXT : T_DIM);
    }
    /* ---- OUTPUT: what the arpeggiator is actually playing, and its next step only when it can be known ---- */
    {
        char n[8], nv[24];
        uint32_t k;
        int32_t nx;
        arp_note_str(n, (int32_t)t->arp_note);
        cv_text(122, 30, &AF_M, t->arp_note ? n : "--", t->arp_note ? T_ACCENT : T_DIM);
        nv[0] = 0;
        for (k = 0; k < 3u; k++)
            if (t->arp_ch[k]) {
                if (nv[0])
                    str_cat(nv, sizeof nv, " ");
                arp_note_str(nv + str_len(nv), (int32_t)t->arp_ch[k]);
            }
        cv_text_next(122, 50, &AF_S, "VOICES ", T_MID, nv[0] ? nv : "--", nv[0] ? T_TEXT : T_DIM);
        nx = arp_next_note(t, list, len, m);
        if (nx >= 0) {                                   /* only a mode whose next pick is known beforehand */
            arp_note_str(n, nx);
            cv_text_next(122, 62, &AF_S, "NEXT ", T_MID, n, T_ACCENT);
        }
    }
    /* ---- ROUTE: the notes the arp built, with a playhead that is the one sounding ---- */
    if (len) {
        int32_t per = (int32_t)div_samples((uint32_t)clamp(t->p[P_ARATE], 0, 9)), pos, gw, g;
        if (cur < len && cur >= 8u)
            start = cur - 7u;
        if (per < 1)
            per = 1;
        pos = t->arp_pos > (uint32_t)per ? per : (int32_t)t->arp_pos;
        gw = pos * 24 / per;
        for (i = 0; i < 8u && start + i < len; i++) {
            uint32_t idx = start + i, note = list[idx];
            int on = m == AM_CHORD || idx == cur;
            int32_t x = 10 + (int32_t)i * 25;
            char n[6];
            arp_note_str(n, (int32_t)note);
            cv_rrect(x, 76, 24, 13, 2, on ? T_ACCENT : T_RAISE, T_SURF);
            /* what the synth is sounding THIS step: the note and the three voices are framed on their chips */
            if (note == (uint32_t)t->arp_note || note == (uint32_t)t->arp_ch[0] ||
                note == (uint32_t)t->arp_ch[1] || note == (uint32_t)t->arp_ch[2]) {
                int32_t k;
                for (k = 0; k < 4; k++) {
                    int32_t v = k & 1;
                    cv_rect(x + (k == 3 ? 23 : 0), 76 + (k == 1 ? 12 : 0), v ? 1 : 24, v ? 13 : 1, T_TEXT);
                }
            }
            cv_text_in(x, 76 + CAP_IN(S, 13), 24, &AF_S, n, on ? T_INK : T_MID, on ? T_ACCENT : T_RAISE);
            /* the clock under the chip: the slot fills as its time runs and the tick is where GATE closes the
             * note. arp_pos and arp_off are the sequencer's own counters, so swing is in them already */
            cv_rect(x, 89, 24, 2, T_RAISE);
            if (on) {
                if (gw > 0)
                    cv_rect(x, 89, gw, 2, T_ACCENT);
                if (t->arp_off) {
                    g = (pos + (int32_t)t->arp_off) * 24 / per;
                    if (g < 24)
                        cv_rect(x + g, 89, 1, 4, T_TEXT);
                }
            }
        }
    }
    /* (ETAPA 2) THE KEYBOARD IS BACK, AND IT IS SCL'S. The ARP page lost its keybed and no page ever rebuilt it:
     * this is scl_keys() itself -- the same bevelled keys, the same accidentals, the same lighting from the voices
     * the engine is sounding (scl_live_mask) -- with the notes the arp has built marked on the scale strip, the
     * chord's root as the strip's root and the note that is sounding now picked in the accent. One call, one
     * keyboard, no second implementation: SCL's own pages keep their bed and are untouched. */
    {
        uint32_t kmask = 0, ksel = 0, kroot = (uint32_t)((t->p[P_ROOT] % 12) + 12) % 12u;
        for (i = 0; i < len; i++)
            kmask |= 1u << (list[i] % 12u);
        if (t->arp_note)
            ksel = 1u << ((uint32_t)t->arp_note % 12u);
        cv_rect(10, 92, 220, 1, bg_tint( T_TEXT, 26));      /* the bed's own foot */
        scl_keys(t, 12, 95, 216, 19, kmask, kroot, ksel, 1);
    }
    /* the counter: the playhead's place out of the list's length; a mode whose pick cannot be known ahead of
     * time says so instead of inventing a place */
    if (len && cur < len) {
        fmt_int(q, (int32_t)cur + 1);
        str_add_int(q, sizeof q, "/", (int32_t)len);
    } else {
        str_cpy(q, !len ? (m == AM_TRNS ? "TRNS" : m ? "NO KEYS" : "OFF") : m == AM_CHORD ? "ALL" : "RND", sizeof q);
    }
    cv_text_r(230, 62, &AF_S, q, (len && cur < len) ? T_MID : T_DIM, T_SURF);
    /* ORDER, the one value the header's knobs do not carry: RATE, OCT and GATE are up there already */
    /* (FASE 2 TIPOGRAFÍA) THE ORDER LINE IS GONE AS A WORD. Its value is the ORDER card of the ARP 2 page, and
     * on a 122-row canvas the row it took put the label on the INV row's feet and the chips on its own. The
     * counter keeps the right of the last row, where it costs nobody anything. */
    (void)b;
    /* (FASE 2 TIPOGRAFÍA) THE THREE VALUES ROW IS GONE AND ITS NUMBERS ARE STILL SHOWN: GATE is card 1's own
     * value, SWING and PROB are the ARP 2 page's cards. The row repeated them 10 px under ORDER, which the 3D
     * face's shadow turns into a collision. The room frees the chips and the keybed. */
    (void)swing;
    (void)prob;
    (void)gate;
}

#include "qg_graph_extra.c"
/* (v3.5.11) PATTERN's step grid: defined in seq_grid.c, charged to the sequencer series (firmware/src/felucca.c
 * includes it after this file), used by the dispatcher below. */
static __attribute__((noinline)) void graph_steps(const track_t *t, uint16_t c);
/* (QG-1) GLO MONITOR: real system diagnostics, core load, active voices, DSP & buses.
 * Only displays authentic measurements; displays "N/A" if counter is zero or uninstrumented.
 * (QG-1 v1.5) seven rows now: how the parts split between the cores (mc_mask_last, from fx.c mc_split) and how long
 * core 1's last job really took (hal/fm1_multicore.h fm1_mc_job_us, stamped by core 1 itself around the job and
 * published before `done`), plus the late blocks and the voices shed for them (audio.c load_diag). Every figure has
 * a writer; none is a constant. */
static __attribute__((noinline)) void graph_diag (const track_t *gt, uint16_t c) {
    uint32_t i, n1 = 0, n0, step = 0, slen = 1, sounding, release, fading, peak, steals, denied, cap, freev;
    uint8_t tg[NTRK] = {0}, tr[NTRK] = {0};        /* FASE 3/4: per-track voices and DRUM-X lanes */
    uint32_t dxn = 0;
    char b[80], e[64];             /* b: the main value of each row; e: VOICES' second line */
    if (ui.force)                                   /* (FASE 2, #107) the peak is since this screen was opened */
        voice_stats_reset();
    voice_stats(&sounding, &release, &fading, &peak, &steals, &denied);
    for (i = 0; i < VDEAD; i++) {                   /* one pass: the monitor reads the pool, not the tracks */
        const voice_t *tvv = &vpool[i];
        uint32_t p = vown[i];
        if (!tvv->active || !p)
            continue;
        if (tvv->gate && tvv->stage != 4u) {
            tg[p - 1u]++;
            if (trk[p - 1u].engine == ENGI_DRUM)
                dxn++;
        } else
            tr[p - 1u]++;
    }
    for (i = 0; i < NPART; i++)                     /* the parts core 1 took in the last block */
        n1 += (mc_mask_last >> i) & 1u;
    if (n1 > trk_live) n1 = trk_live;
    n0 = trk_live - n1;

    if (ux.chamfer && !ux.style) {
        gw_oct_panel(8, 4, 224, 102, 4, T_BG, T_LINE, 1, c);
    } else {
        cv_rrect(8, 4, 224, 102, 4, T_SURF, T_BG);
    }

    /* Row 1: MULTICORE STATUS. mc_status() already spells the whole state ("CORES 2", "CORES 1 (FAULT)"), the
     * fallback and the fault included, so the caption must not repeat it */
    cv_text(16, 5, &AF_S, "MULTICORE", T_MID);
    {                                               /* FASE 3/4: one row builder for the three states */
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        rowb_str(&r, mc_status());
        if (fx_trips) {                             /* the buses reset out of range (fx.c fx_trip): a fault */
            rowb_str(&r, " TRIP ");
            rowb_int(&r, (int32_t)fx_trips);
        } else if (mc_jobs) {                       /* (FASE 3/8) work core 1 really did */
            rowb_str(&r, " J ");
            rowb_int(&r, (int32_t)mc_jobs);
        }
        cv_text_r(224, 5, &AF_S, b, fx_trips ? T_ACCENT : T_THEME, T_SURF);
    }

    /* Row 2: the audio's own load (audio.c song.cpu_q8, averaged) and the worst block since power-on.
     * (3.0) With nothing measured -- the host and the browser emulator do not advance the tick inside the
     * render -- it says N/A: a 0 % there was a measurement that never happened. */
    cv_text(16, 18, &AF_S, "CPU LOAD", T_MID);
    if (load_diag.valid) {
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        rowb_int(&r, (int32_t)(song.cpu_q8 * 100u / 256u));
        rowb_str(&r, "% (PK ");
        rowb_int(&r, (int32_t)load_diag.peak);
        rowb_str(&r, "%)");
        if (load_diag.shed) {                       /* (v1.5.23, FASE 2) the overload guard's own count: how many
                                                     * voices it took since power-on. It was only in MENU > ABOUT,
                                                     * so the screen that shows the load could not say what the load
                                                     * had cost. */
            rowb_str(&r, " SHD ");
            rowb_int(&r, (int32_t)load_diag.shed);
        }
    } else {
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        rowb_str(&r, "N/A");
    }
    cv_text_r(224, 18, &AF_S, b, !load_diag.valid ? T_MID : song.cpu_q8 > 200u ? T_ACCENT : T_TEXT, T_SURF);

    /* Row 3: HOW THE PARTS SPLIT, and how long core 1's last job took (its own stamp on the shared TIMER4) */
    cv_text(16, 31, &AF_S, "CORE SPLIT", T_MID);
    {
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        rowb_str(&r, "C0 ");
        rowb_int(&r, (int32_t)n0);
        rowb_str(&r, " C1 ");
        rowb_int(&r, (int32_t)n1);
#if FELUCCA_DUAL_CORE                              /* the figure only exists with a second core built in */
        if (mc_live()) {                            /* .. and once core 1 has actually run a job */
            rowb_str(&r, " ");
            rowb_int(&r, (int32_t)fm1_mc_job_us());
            rowb_str(&r, "us");
        }
#endif
        if (mc_fx_tk) {                             /* the buses' own block ticks (fx.c fx_run) */
            rowb_str(&r, " ");
            rowb_int(&r, (int32_t)mc_fx_tk);
            rowb_str(&r, " TK");
        } else
            rowb_str(&r, " N/A TK");
    }
    cv_text_r(224, 31, &AF_S, b, n1 ? T_THEME : T_TEXT, T_SURF);

    /* Row 4 + 5: POLYPHONY, told apart: what holds a note, what is ringing out, what the allocator is fading, the
     * peak since the screen was opened, and how many voices it has taken. (FASE 2, #107: the old figure was a
     * single count sampled at the UI's frame, so a release read as a voice and a peak between two frames was
     * invisible.) The row grew with the counters and ran under the label: the main figure and the pool stay on
     * the label's line, and the release / fade / steal / denied counters take the dedicated line below it, so no
     * value can reach "POLYPHONY" even while a hand holds the keys. */
    cv_text(16, 43, &AF_S, "VOICES", T_MID);
    cap = voice_budget();                           /* (v1.5.13) the cap in force, not the pool's size: LOAD ECO
                                                     * shares 6 voices between the parts and this row printed 12
                                                     * anyway, which is the figure a player compares a chord to */
    {
        rowb_t r, r2;
        uint32_t used = sounding + release;          /* active: a held note plus its release tail; fading is separate */
        freev = cap > used ? cap - used : 0u;
        rowb_init(&r, b, sizeof b);
        rowb_int(&r, (int32_t)used);
        rowb_str(&r, "/");
        rowb_int(&r, (int32_t)cap);
        rowb_str(&r, " ACT  FREE ");
        rowb_int(&r, (int32_t)freev);
        rowb_str(&r, "  PK ");
        rowb_int(&r, (int32_t)peak);                 /* the most active voices since the screen opened */
        rowb_init(&r2, e, sizeof e);
        {   /* the four counters, in one loop instead of four branches with their own separators */
            static const char *const CN[4] = {"REL", "FADE", "STL", "DEN"};
            uint32_t cv[4] = {release, fading, steals, denied}, k;
            for (k = 0; k < 4u; k++)
                if (cv[k]) {                        /* a note that found no voice at all: never a silent steal */
                    rowb_str(&r2, r2.n ? " " : "");
                    rowb_str(&r2, CN[k]);
                    rowb_str(&r2, " ");
                    rowb_int(&r2, (int32_t)cv[k]);
                }
            if (dxn) {                              /* FASE 3/4: DRUM-X lanes sounding now */
                rowb_str(&r2, " DX ");
                rowb_int(&r2, (int32_t)dxn);
            }
        }
    }
    cv_text_r(224, 43, &AF_S, b, freev ? T_TEXT : T_ACCENT, T_SURF);
    if (e[0])
        cv_text_on(16, 55, &AF_S, e, T_TEXT, T_SURF);

    /* Row 5: ACTIVE TRACKS T1..T6 VOICE BLOCKS (a muted track reads dim, a sounding one accent). (v1.5.23) The block
     * was one colour for "any voice", so a part holding a chord and a part whose chord had already been let go read
     * the same. Now the block is accent while a key or the sequencer holds a voice and theme-coloured when only its
     * release tails are left, with a bar under it as long as the tails still ringing: the two things the POLYPHONY row
     * counts for the whole instrument, per part. */
    for (i = 0; i < 6u; i++) {
        int32_t tx = 16 + (int32_t)i * 35, live = i < trk_live;
        uint32_t g = live ? tg[i] : 0u, r = live ? tr[i] : 0u;
        char tb[4] = {'T', (char)('1' + i), 0, 0};
        cv_text(tx, 68, &AF_S, tb, !live ? T_LINE : vpart_taken[i] ? T_ACCENT : T_DIM);
        cv_rrect(tx + 16, 68, 14, 10, 2, live && !trk[i].p[P_MUTE] ? T_RAISE : T_LINE, T_SURF);
        if (g)                                      /* FASE 3/4: per-track load as its sounding voices */
            cv_rect(tx + 17, 70, (int32_t)(g > 12u ? 12u : g), 6, T_ACCENT);
        if (r)
            cv_rect(tx + 16, 79, (int32_t)(r > 14u ? 14u : r), 1, T_MID);
    }

    /* Row 6: the sequencer's real position (seq.c seq_src: the step the selected part plays now) */
    cv_text(16, 78, &AF_S, "SEQ", T_MID);
    slen = (uint32_t)clamp(gt->p[P_SLEN], 1, NSTEP);
    step = seq_src(gt, gt->seq_idx);
    {
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        rowb_str(&r, song.playing ? "PLAY " : "STOP ");
        rowb_int(&r, (int32_t)(step < slen ? step + 1u : 0u));
        rowb_str(&r, "/");
        rowb_int(&r, (int32_t)slen);
        rowb_str(&r, "  ");
        rowb_int(&r, bar_n + (song.playing ? 1u : 0u));   /* (the bar it is on now) */
        rowb_str(&r, " BAR");
    }
    cv_text_r(224, 78, &AF_S, b, song.playing ? T_ACCENT : T_TEXT, T_SURF);

    /* Row 7: the three FX returns (fx.c fx_vu[3..5], the buses' measured peaks) and the blocks that missed
     * their deadline with the voices shed for them. A bus that has never returned anything is a dash, not a 0. */
    cv_text(16, 90, &AF_S, "FX RET", T_MID);
    {
        rowb_t r;
        rowb_init(&r, b, sizeof b);
        for (i = 0; i < 3u; i++) {                  /* chorus, delay, reverb: what each bus returns */
            int32_t v = p32767((int32_t)fx_vu[3 + i]);
            rowb_str(&r, i ? " " : "");
            if (!v)
                rowb_str(&r, "-");
            else
                rowb_int(&r, v * 99 / 32767);       /* 0..99: the return's own peak */
        }
        rowb_str(&r, "  LATE ");
        rowb_int(&r, (int32_t)load_diag.late);
        rowb_str(&r, "/");
        rowb_int(&r, (int32_t)load_diag.shed);
    }
    cv_text_r(224, 90, &AF_S, b, load_diag.late || load_diag.shed ? T_ACCENT : T_TEXT, T_SURF);
}

/* (FASE 8) MACROS page: the project's four macros (mod.c macro_v) -- the matrix's sources M1..M4 -- as a value
 * bar each, with the destinations the SELECTED track's slots drive with them: the matrix connection, shown where
 * the macro is edited. KNOB 1..4 set M1..M4 (params.c G_MAC1.., ui_input.c). A macro no slot reads says so. */
/* (1.0) MACROS: the page now speaks the cards' language. Every macro is a plate with its own ramp, the M1..M4
 * in a pill (as a card's K), the value in the 15 px face, the bar a rounded gauge in the palette's heat colour,
 * the destinations as chips -- and, while its knob is being turned, the row's frame takes the accent and a pip
 * travels the gauge: the same "this is the one you touched" the cards use, and only while hot (the UI redraws
 * every frame then, so the animation costs nothing when the page is still). */
static __attribute__((noinline)) void graph_macros (const track_t *gt, uint16_t c) {
    uint32_t i, k, tr = (uint32_t)song.sel;
    const char *L[4] = {"M1", "M2", "M3", "M4"};
    for (i = 0; i < 4u; i++) {
        int32_t y = 2 + (int32_t)i * 29, v = (int32_t)macro_get(i), used = 0;
        int32_t hot = ui.hot_t && ui.hot_col == i, gw = 78, gx = 78;   /* (clear of a three-digit value) */
        const char *r[2] = {0, 0};
        char vb[8];
        for (k = 0; k < NMSLOT && used < 2; k++) {      /* what this track drives with the macro */
            if ((uint32_t)mslot(&trk[tr], k, 0) != MS_M1 + i || !mslot(&trk[tr], k, 1))
                continue;
            r[used++] = mod_dst_name(&trk[tr], mslot(&trk[tr], k, 1));
        }
        cv_rrect(4, y, 232, 27, 3, T_SURF, T_BG);       /* the row's plate (its own ramp); touched, its pill and
                                                          * its gauge take the accent (hot, below) */
        cv_pill(10, y + 7, 25, 13, 3, &AF_S, L[i], CAP_IN(S, 13), used ? T_INK : T_MID,
                used ? (hot ? T_ACCENT : T_KEY) : T_RAISE, T_SURF);
        fmt_int(vb, v);
        cv_text_on(41, y + 5, &AF_M, vb, used ? c : T_DIM, T_SURF);       /* the value, in the cards' face */
        cv_rrect(gx, y + 10, gw, 7, 1, T_GRID, T_SURF);                  /* the gauge: a track and a fill */
        if (v) {
            int32_t fw = v * gw / 127;
            cv_rrect(gx, y + 10, fw < 3 ? 3 : fw, 7, 1,
                     hot ? T_ACCENT : used ? (ux.chamfer ? heat_col(v * 1000 / 127 * 256 / 1000) : T_THEME) : T_MID,
                     T_SURF);   /* a card's gauge colour: heat on the chamfered palettes, the theme on the others */
        }
        if (!used)
            cv_text_on(162, y + 8, &AF_S, "NO ROUTES", T_DIM, T_SURF);
        for (k = 0; k < (uint32_t)used && k < 2u; k++) {                  /* the destinations, as chips */
            int32_t w = text_w(&AF_S, r[k]) + 8, cx = 162 + (int32_t)k * 36;
            if (cx + w > 232)
                break;
            cv_rrect(cx, y + 7, w, 13, 3, hot ? T_RAISE : T_KEY, T_SURF);
            cv_text_on(cx + 4, y + 7, &AF_S, r[k], T_INK, hot ? T_RAISE : T_KEY);
        }
    }
}

/* (v1.8.5) QUANTUM MORPH (LFO > SCENES): the rail from A to B, the share walked filled, the position as a
 * marker and a percentage, and what each end holds -- its scene number and whether it was captured (an empty
 * end draws no fill: the pair is not armed and turning MORPH would do nothing). Read only: the four knobs under
 * the panel are the page's, and the fill's colour follows HEAT when the palette is chamfered, as the MACROS
 * gauges do. Cheap by construction: a handful of rectangles and two numbers a frame, no per-id loop. */
static __attribute__((noinline)) void graph_scenes (const track_t *gt, uint16_t gc) {
    int32_t x0 = PANEL_X0 + 4, x1 = PANEL_X0 + PANEL_W - 4, w = x1 - x0;
    int32_t pos = p127(msc_pos), mx = x0 + w * pos / 127, k;
    uint32_t hv[2];
    char b[8];
    hv[0] = (msc_have >> msc_a) & 1u;
    hv[1] = (msc_have >> msc_b) & 1u;
    cv_text_on(PANEL_X0, 1, &AF_S, "QUANTUM MORPH", msc_on ? T_MID : T_DIM, T_SURF);
    fmt_int(b, pct127(pos));
    cv_text_r(x1, 1, &AF_S, "%", msc_on ? T_MID : T_DIM, T_SURF);
    cv_text_r(x1 - text_w(&AF_S, "%") - 2, 1, &AF_S, b, msc_on ? T_MID : T_DIM, T_SURF);
    cv_rrect(x0, 26, w, 14, 3, T_GRID, T_SURF);                       /* the rail */
    if (msc_on && pos > 0) {
        int32_t fw = mx - x0;
        cv_rrect(x0, 26, fw < 3 ? 3 : fw, 14, 3,
                 ux.chamfer ? heat_col(90u + (uint32_t)pos) : T_THEME, T_SURF);
    }
    for (k = 0; k < 2; k++) {                                         /* the two stops, their scene numbers */
        int32_t sx = k ? x1 - 13 : x0, c = (int32_t)hv[k];
        fmt_int(b, (int32_t)(k ? msc_b : msc_a) + 1);
        cv_rrect(sx, 21, 13, 24, 2, c ? (k ? T_ACCENT : T_THEME) : T_RAISE, T_SURF);
    }
    cv_rect(mx - 1, 18, 3, 30, msc_on ? T_ACCENT : T_DIM);            /* the position */
    for (k = 0; k < 2; k++) {                                         /* what each end holds */
        int32_t y = 54 + k * 24, c = (int32_t)hv[k];
        cv_rrect(PANEL_X0 + 2, y, 218, 20, 3, T_SURF, T_BG);   /* (v2.3.12) 218, not 228: PANEL_X0 is 10, so
                                                               * 228 ended on column 239 -- one past the panel,
                                                               * which is the bar the report saw over the frame
                                                               * on both sides. 12..229 is the page's own area */   /* (v2.3.10) inside the border: the row used to
                                                                * start on the panel's own rounded edge and end on
                                                                * it, so its bar ran into the frame on both sides */
        cv_text_on(PANEL_X0 + 8, y + 4, &AF_M, k ? "B" : "A", c ? T_MID : T_DIM, T_SURF);
        fmt_int(b, (int32_t)(k ? msc_b : msc_a) + 1);
        cv_text_on(PANEL_X0 + 28, y + 5, &AF_S, "SCENE", T_DIM, T_SURF);
        cv_text_on(PANEL_X0 + 84, y + 4, &AF_M, b, c ? T_MID : T_DIM, T_SURF);
        cv_text_r(PANEL_X0 + 212, y + 5, &AF_S, c ? "STORED" : "KNOB 4: STORE", c ? T_KEY : T_DIM, T_SURF);   /* its right edge, so no state of it can reach the frame */
    }
    /* the footline: what a pair does, and the controllers that move it -- the page documents itself */
    cv_text_on(PANEL_X0, 101, &AF_S, msc_on ? "CC 78: MORPH   CC 79/80: STORE" : "STORE BOTH ENDS TO MORPH",
               msc_on ? T_DIM : T_MID, T_SURF);
}

/* (FASE 8) MOD page: the matrix's eight slots as rows "1 LFO > CUT +50" and, on the right, the value the slot's
 * source has now -- a bar from the middle for a bipolar source (LFO, KEY, RAND, NOISE: its side is the polarity of
 * the moment) and from the left for the others. The amount's own sign (param_format, F_BIPCT) is the assignment's
 * polarity, always shown. The slot KNOB 2..4 edit is selected; a slot that does nothing (SRC, DST or AMT at 0) is
 * dim and has no bar.
 * (FASE EXTRA) MOD MAP IS GONE. It was this page read a second way -- only the assigned slots, with a chip counting
 * the routes that share a destination -- with no control of its own: a view of the page beside it, and one of the
 * ten screens the LFO family was spending (nine are left). What the chip answered, the MOD page answers here: the
 * slot KNOB 1 picks takes the accent, all eight are on the one screen and each bar is the route applying now. */
static __attribute__((noinline)) void graph_mod(const track_t *t, uint16_t c)
{
    uint32_t k;
    for (k = 0; k < NMSLOT; k++) {
        int32_t s = mslot(t, k, 0), d = mslot(t, k, 1), a = mslot(t, k, 2);
        int32_t on = s && d && a, sel = k == mod_ui_slot, y;
        int32_t hot = sel && ui.hot_t;
        uint16_t bg = sel ? T_THEME : T_SURF, col = sel ? T_INK : on ? c : T_DIM;
        char b[10], nb[3];
        const char *unit;
        y = 2 + (int32_t)k * 15;
        cv_rrect(4, y, 232, 13, 3, sel ? T_THEME : T_SURF, T_BG);         /* every slot its own plate */
        if (!sel)                                                         /* a tab, so a slot reads as one; inside
                                                                           * the plate's edge, clear of the digit */
            cv_rect(7, y + 3, 2, 7, on ? T_THEME : T_DIM);
        nb[0] = (char)('1' + k);
        nb[1] = 0;
        GFX_HOOK_ALIGN(0, y, 0, y + 13, AL_V, "mod row text centred up/down");
        cv_text_on(13, y - 1, &AF_S, nb, sel ? T_INK : on ? T_THEME : T_MID, bg);
        GFX_HOOK_ALIGN(0, y, 0, y + 13, AL_V, "mod row text centred up/down");
        cv_text_on(22, y - 1, &AF_S, N_MSRC[clamp(s, 0, MS_N - 1)], col, bg);
        cv_line(58, y + 6, 64, y + 6, col);              /* an arrow */
        cv_line(61, y + 3, 64, y + 6, col);
        cv_line(61, y + 9, 64, y + 6, col);
        cv_text_on(70, y - 1, &AF_S, mod_dst_name(t, d), col, bg);
        param_format(&TP[P_M1AMT], a, b, &unit);         /* F_BIPCT: "+50" / "-50", the polarity */
        cv_text_r(152, y - 1, &AF_S, b, on ? (sel ? T_INK : a > 0 ? T_ACCENT : T_MID) : T_DIM, bg);
        if (on) {                                        /* (v1.8.0) WHAT THE ROUTE APPLIES, not the source alone:
                                                          * the bar is source x depth, signed, so a route with AMT at
                                                          * -50 moves left for the same source a +50 one moves right
                                                          * with, and a shallow route draws a short bar. The centre
                                                          * is "no modulation" for every source, bipolar or not: a
                                                          * unipolar source at AMT -100 must not read as "nothing"
                                                          * because it cannot go below zero. */
            int32_t v = mod_contrib(mod_src_live(t, k), a), x0 = 160, x1 = 230, yc = y + 6;
            int32_t xm = (x0 + x1) / 2, px = xm + v * (xm - x0) / 32767;
            cv_rrect(x0, yc, x1 - x0, 1, 0, sel ? T_INK : T_GRID, bg);
            cv_rect(xm, y + 4, 1, 5, sel ? T_INK : T_GRID);          /* the zero, so the sign reads */
            if (v) {
                cv_rrect(px < xm ? px : xm, yc, px > xm ? px - xm : xm - px, 1, 0,
                         sel ? T_INK : v > 0 ? T_ACCENT : T_MID, bg);
                cv_rect(px, y + 3, 1, 7, hot ? T_TEXT : sel ? T_INK : v > 0 ? T_ACCENT : T_MID);   /* the pip */
            }
        }
        (void)unit;
    }
}

static uint32_t steps_hash(const track_t *t)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < NSTEP; i++) {
        const step_t *st = &seq_steps(t)[i];
        h = (h ^ (st->note[0] + st->n * 128u + st->time * 1024u + st->flags * 4096u + st->note[1] * 65536u)) *
            16777619u;
        h = (h ^ (st->hit | (uint32_t)st->acc << 8 | (uint32_t)st->note[2] << 16 | (uint32_t)st->note[3] << 24)) * 16777619u;
    }
    return h;
}

static uint32_t str_hash(uint32_t h, const char *s)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}



/* (3.4) LOFI's EDIT pages: the chip's own panel. The two pages used to fall back to the generic being (WAVE 1 /
 * WAVE 2 / MIXER), which says nothing about this engine. What is drawn here is its identity, from the
 * parameters the DSP reads and from nothing else: the trace the track is producing, the converter and the
 * waveform it is set to (their names come from the engine's own EDIT descriptors, so a new waveform needs no
 * change here), the pulse width on its period, the crusher's staircase, and a T.CLK timeline that shows what
 * NOTE and FREE do -- a note restarts the formula, or the formula keeps running and the note joins it where it
 * is (eng_lofi.c lofi_note_on, voice.c's retrigger). */
/* (FASE 9) THE FLAT RAMPS GET THE ENV'S DEPTH. LOFI's T.CLK timeline and PHASE's bent ramp were single 2 px
 * strokes on a panel whose ENV page had been a stack of four since v2.3.3: the same figure in the same section
 * of the UI read as a picture of a curve on one page and as a curve on the other. Both are the same reading as
 * before -- the formula's clock restarting per note or running on, the phase bent where DCW puts the knee --
 * drawn through the existing qz_set()/qz_curve() stack, with each curve's own level function and the front
 * layer in the page's ink. No new geometry: qz_* is the engine ENV, ADSR and the FX pages already use. */
typedef struct { int32_t fr; } lofi_rq_t;
static int32_t lofi_ramp_lvl(void *ctx, int32_t k, int32_t u)
{
    (void)k;
    return ((const lofi_rq_t *)ctx)->fr ? u : (u % 250) * 4;   /* NOTE: four ramps, FREE: one long one */
}
static __attribute__((noinline)) void graph_lofi(const track_t *t, uint16_t c)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    int32_t chip = clamp(t->p[P_E0], 0, 4), wv = clamp(t->p[P_E1], 0, 6);
    int32_t duty = p127(t->p[P_E2]), crush = p127(t->p[P_E3]);
    int32_t fr = clamp(t->p[P_LRTRG], 0, 1), i;

    gw_oct_panel(8, 2, 224, 68, 4, T_BG, T_LINE, 1, c);
    cv_text_on(14, 4, &AF_S, "LOFI CHIP", T_THEME, T_BG);
    {   const char *const *nm;
        if ((nm = param_names(&e->edit[0])) && nm[chip])
            cv_text_r(170, 4, &AF_S, nm[chip], T_ACCENT, T_BG);
        if ((nm = param_names(&e->edit[1])) && nm[wv])
            cv_text_r(228, 4, &AF_S, nm[wv], T_MID, T_BG);
    }
    cv_rect(12, 20, 216, 1, T_LINE);
    {   /* (FASE 4/7) WAVE WAS A WORD AND NOT A SHAPE. The band under the header is now the wave at the chip's
         * own DUTY: lofi_mto() is the engine's sample, with the WRAM table DUTY selects. BYTE and FLOAT are
         * formulas, not one cycle; their band is the formula's beat envelope instead of a pulse that would name
         * the wrong source. One column every 8 px keeps the band cheap and still readable at 240 px. */
        uint32_t phw = 0, dw = 0x20000000u * (1u + (uint32_t)t->p[P_E2] / 32u);
        const uint8_t *wr = WRAM[((uint32_t)t->p[P_E2] >> 3) & 15u];
        uint16_t wc = bg_tint( c, 70);
        cv_rect(12, 26, 216, 1, bg_tint( T_TEXT, 22));
        for (i = 0; i < 27; i++) {
            int32_t sw,
                    yy;
            if (wv < 5) {
                sw = lofi_mto((uint32_t)wv, phw, dw, wr, 0, 1u);
                yy = 25 - sw * 5 / 32768;
            } else {
                uint32_t hh = (uint32_t)(wv * 2654435761u + (uint32_t)i * 40503u + (uint32_t)t->p[P_E3] * 97u);
                yy = 24 - (int32_t)(hh & 7u);
            }
            cv_rect(12 + i * 8, yy, 7, 2, wc);
            phw += 0xFFFFFFFFu / 13u;
        }
        cv_rect(12, 32, 216, 1, T_GRID);
    }
    gw_live_trace(14, 212, 33, 12, 148);             /* the master trace: the sound this track is making */
    cv_rect(12, 47, 216, 1, T_LINE);

    /* (this phase) THE STRIP HAD ITS TWO READINGS ON ONE ROW: the pulse width's bar sat at 53..60 and the
     * converter's five steps climbed from 60 to 50, so the staircase crossed the bar and the line above it and the
     * three read as one tangle. Each now keeps its own band -- the pulse from 50 to 55, the staircase standing from
     * the panel's floor at 66 up to 56 -- so neither touches the other nor the trace's rule. */
    cv_gauge(14, 50, 96, 5, duty, 127, T_RAISE, c);
    for (i = 0; i < 5; i++) {                        /* the converter's staircase: five steps, lit as far as CRUSH
                                                      * keeps them, each one its own tower on the floor */
        int32_t bh = 2 + i * 2;
        cv_rect(150 + i * 9, 66 - bh, 7, bh, crush * 5 / 128 > i ? c : T_RAISE);
    }
    cv_rect(150, 66, 43, 1, bg_tint( c, 22));    /* their floor, so the steps stand on something */

    gw_oct_panel(8, 74, 224, 44, 4, T_BG, T_LINE, fr, T_ACCENT);
    cv_text_on(14, 76, &AF_S, "T.CLK", T_THEME, T_BG);
    cv_text_r(226, 76, &AF_S, fr ? "FREE" : "NOTE", fr ? T_ACCENT : T_MID, T_BG);
    /* five notes across the timeline, at the spacing the formula's period has */
    for (i = 0; i < 5; i++)
        cv_rect(18 + (int32_t)i * 43, 88, 1, 10, T_LINE);
    {   /* NOTE: the phase restarts at each note; FREE: runs on -- now as the ENV's depth stack */
        qz_t q;
        lofi_rq_t rq;
        rq.fr = fr;
        qz_set(&q, 18, 88, 212, 10, 4, fr ? T_ACCENT : c, T_BG);   /* above the caption at 103 */
        qz_curve(&q, lofi_ramp_lvl, &rq);
    }

    cv_text_on(14, 103, &AF_S, fr ? "runs on, note joins" : "each note restarts", T_DIM, T_BG);
}

/* (3.3.40) LOFI > TONE WAS THE CHIP PAGE'S PICTURE. Its four knobs are the deformations eng_lofi.c applies on the
 * byte/float path -- MOTN's slow drift of the clock, VIB's wobble on the pitch, BEND's fold of the phase and
 * MASK's bit flip -- and none of them is in the chip drawing. Here is that path: the folded, masked wave on top
 * and the phase transfer BEND folds underneath, MASK's levels ruled across it. All of it is the engine's own
 * arithmetic (lofi_bend_set, lofi_mask, the vibrato's shift), read from t->p[] each frame. */
/* (3.3.40) THE THREE PAGES WALKED THE SAME COLUMNS FIVE TIMES. ANALOG>CHAR, LOFI>TONE and LOFI>CHAR each
 * carried its own copy of the loop that steps x across the panel, works out a level and calls cv_line_t: the
 * same scaffolding five times, and TONE also two 32-bit divisions built before its loop. One walker does the
 * stepping, the colour and the line, and the level is a kind: 0 TONE's folded wave, 1 CHAR's quantized word,
 * 2 CHAR's held staircase, 3 CHARACTER's shelf, 4 CHARACTER's tracked cutoff. `a` carries the kind's own
 * numbers, in its own order; the pixels are the same ones, the arithmetic its own self. */
#define PG_SPAN (224 - (PANEL_X0 + 6))              /* the three pages' panel: 208 columns, a constant divisor */
/* (ETAPA 1 2026-12-09) ONE WALKER, ONE PICTURE. This dispatch fed five drawings; TONE and CHAR have their own bodies
 * now and the fourth and fifth kinds went with the keyboard, so only the shelf is left (ANALOG > CHARACTER's TONE).
 * The other four branches and their arithmetic are gone: they were drawing nothing. */
/* (3.3.40) the three pages stand on the same floor: one band ramp over the panel, mixed towards the page's ink */
static __attribute__((noinline)) void pg_ground(int32_t y, int32_t h, uint16_t c, int32_t to_bg)
{
    ux_ground_ramp(0, y, 240, h, 6, T_SURF, tint_bg(c, to_bg), 100);   /* (v3.5.1) edge to edge: no page strip */
}

/* (3.3.40) A PAGE'S HEADER FIGURES, one copy. TONE appended "NAME v" four times in a loop and PHASE four
 * times inline, each with its own fmt_int and two str_cpy: this is the one place that builds them now. */
static void cat_amt(char *b, uint32_t n, const char *nm, int32_t v)
{
    char t[8];
    str_cat(b, n, nm);
    fmt_int(t, v);
    str_cat(b, n, t);
}

/* (ETAPA 1 2026-12-09) A 3D TOWER: the body in its colour, the top face lit, the right side in shadow and the shadow it
 * casts on the plate's floor. ANALOG's tracking ramp, LOFI's rung ladder and WHEEL's drawbars are the same object with
 * their own numbers, so it is drawn once. */
static void pg_tower(int32_t x, int32_t base, int32_t w, int32_t h, uint16_t col)
{
    if (h < 1)
        h = 1;
    cv_rect(x, base - h, w, h, col);                                     /* the body */
    cv_rect(x, base - h, w - 1, 1, tint_text(col, 58));             /* the lit top face */
    cv_rect(x + w - 2, base - h + 1, 2, h - 1, tint_bg(col, 58));   /* the side in shadow */
}

static __attribute__((noinline)) void graph_lofi_tone(const track_t *t, uint16_t c)
{
    int32_t motn = t->p[P_E4], vib = t->p[P_E5], bend = t->p[P_E6], mask = t->p[P_E7];
    uint32_t msk = (uint32_t)mask >> 1;                   /* lofi_mask: the word MASK flips */
    int32_t xk = 32768 - bend * 250;                      /* lofi_bend_set: the knee */
    uint32_t k0 = (32768u << 16) / (uint32_t)xk, k1 = (32767u << 16) / (uint32_t)(65535 - xk);
    uint16_t body = bg_tint( c, 68), dim = bg_tint( T_TEXT, 22);
    int32_t x, k;
    char b[32];

    b[0] = 0;                                        /* the four amounts, in four letters */
    cat_amt(b, sizeof b, "M ", motn);
    cat_amt(b, sizeof b, " V ", vib);
    cat_amt(b, sizeof b, " B ", bend);
    cat_amt(b, sizeof b, " K ", mask);
    pg_head("TONE", b, T_THEME);
    pg_ground(19, 80, c, 78);

    /* the TONE path: lofi_bend folds the phase, VIB wobbles it, MASK XORs the byte; the body is its volume */
    for (x = 16; x <= 224; x += 4) {
        int32_t p = (x - 16) * 65535 / 208;
        int32_t f = p < xk ? (int32_t)(((uint32_t)p * k0) >> 16)
                           : 32768 + (int32_t)(((uint32_t)(p - xk) * k1) >> 16);
        uint32_t fp = ((uint32_t)f + (((uint32_t)((x & 63) - 32) * (uint32_t)vib) << 2)) << 16;
        int32_t v = (osc_sine(fp) >> 8) ^ (int32_t)msk;
        int32_t y = 94 - (((v + 128) * 52) >> 8) - (motn >> 5);
        cv_rect(x, y, 4, 95 - y, body);                     /* the body */
        cv_rect(x, y, 4, 1, c);                             /* its crest */
    }
    cv_rect(10, 96, 228, 1, T_RAISE);                        /* the floor the wave stands on */

    /* the MASK word: the six bits it flips, lit where the mask has them */
    cv_text(14, 99, &AF_S, "MASK", T_DIM);
    for (k = 0; k < 6; k++)
        cv_rect(58 + k * 10, 102, 8, 6, (msk >> (5 - k)) & 1u ? T_ACCENT : dim);
}

/* (3.3.40) LOFI > CHAR: BITS+ and RATE+. eng_lofi.c takes the word down (8 -> 1 bit) and divides the sample rate
 * (each sample held up to 9 x longer), and the page showed the chip's picture for it. Here the word is the rung
 * ladder (lit rungs = the levels it still has) and the rate is the staircase in time, one step per held sample. */
static __attribute__((noinline)) void graph_lofi_chr(const track_t *t, uint16_t c)
{
    int32_t ba = xamt(t->p, 0), ra = xamt(t->p, 1);     /* BITS+ / RATE+, 127 = neutral */
    int32_t bits = clamp(8 - ba * 12 / 127, 1, 8), hold = 1 + ra * 8 / 127;
    uint16_t body = bg_tint( c, 46), dim = bg_tint( T_TEXT, 20);
    int32_t k;
    char b[24];

    b[0] = 0;
    fmt_int(b, bits);                                    /* the word and the rate, one string */
    str_add_int(b, sizeof b, " bits  ", hold);
    str_cat(b, sizeof b, " x");
    pg_head("CHAR", b, T_ACCENT);
    pg_ground(19, 82, c, 74);

    /* BITS+: eight rungs, the levels that are left solid and lit */
    for (k = 0; k < 8; k++)
        cv_rect(16, 93 - k * 7 + (k >= bits), 44, k < bits ? 3 : 1, k < bits ? c : dim);
    {   /* RATE+: one flat run per held sample, each as wide as RATE+ holds it, a body under its crest */
        int32_t st, x = 78, w = 5 + hold * 3;
        for (st = 0; st < 6 && x < 226; st++) {
            int32_t y = 84 - (st < 3 ? st : 5 - st) * 12, ww = x + w > 226 ? 226 - x : w;
            cv_rect(x, y + 1, ww, 95 - y, body);
            cv_rect(x, y, ww, 1, c);
            x += w;
        }
    }
    cv_rect(10, 96, 228, 1, T_RAISE);                       /* the floor */
}

/* WHEEL: the nine drawbars as rounded bars over RAISE slots (the bars of the knob just turned: the accent),
 * their footages under them */
/* PHASE's wave: the engine's own pd_wave, for the three pages; gw_plot adds body, crest and the ENV ghost.
 * The UI is single-threaded, so the sample context lives here and graph_phase only fills it. */
static struct {
    pd_t b1, b2, g;
    int32_t mode, w2, dtn, line, fb, ha, no, p1;
    uint32_t dcw16;
} phq;
static int32_t ph_samp(const void *vc, int32_t i)
{
    uint32_t u = (uint32_t)i * 131072u / 216u, ph = (u + fm1_ms * 48u) & 0xFFFFu;
    int32_t s;
    (void)vc;
    if (phq.mode == 1) {
        int32_t s2 = pd_wave(&phq.b2, ph + (uint32_t)phq.dtn * 220u), s1;
        uint32_t pp = ph + (uint32_t)((((phq.fb * 240 / 127) * phq.p1) >> 15));
        if (phq.line == 2)
            pp += (uint32_t)((s2 * (int32_t)phq.dcw16 * 3) >> 17);
        s1 = pd_wave(&phq.b1, pp & 0xFFFFu);
        phq.p1 = s1;
        s = phq.line == 0 ? (s1 + s2) / 2 : phq.line == 1 ? mulq15(s1, s2) : s1;
        if (phq.w2)
            s = clamp(s + mulq15(osc_sine((u >> 1) & 0xFFFFu), phq.w2 * 200), -32767, 32767);
    } else if (phq.mode == 2) {
        int32_t s0 = pd_wave(&phq.b1, ph);
        uint32_t hs = 0x9E3779B9u * (uint32_t)(i * 2654435761u + 1u);
        s = phq.ha ? clamp(s0 + mulq15(s0, s0) * phq.ha / 360, -32767, 32767) : s0;
        if (phq.no)
            s = clamp(s + ((int32_t)((hs >> 24) & 255u) - 128) * phq.no * 90 / 127, -32767, 32767);
    } else {
        s = pd_wave((u >> 16) ? &phq.b2 : &phq.b1, ph);
    }
    return s;
}
static int32_t ph_gsamp(const void *vc, int32_t i)
{
    uint32_t ph = ((uint32_t)i * 131072u / 216u + fm1_ms * 48u) & 0xFFFFu;
    (void)vc;
    ph = (ph + (uint32_t)phq.dtn * 220u) & 0xFFFFu;
    return pd_wave(&phq.g, ph);
}
/* (FASE 3/3) PHASE's three pages: PHS (the phase fold and the wave it makes), LINE (the second line
 * mixed, ringed or in phase modulation with line 1, plus SUB and FB) and CHAR (HARM's harmonic content
 * and NOISE's breath). Every figure comes from P_E0..P_E7 and the character slots the DSP reads. */
static __attribute__((noinline)) void graph_phase(const track_t *t, uint16_t c)
{
    static const char *const LN[3] = {"MIX", "RING", "PM"};
    uint8_t pid = cur_page()->id[0];
    int32_t mode = pid == P_X0 ? 2 : pid == P_E4 ? 1 : 0;
    int32_t w = (int32_t)(t->p[P_E0] & 7), w2 = clamp(t->p[P_E1], 0, 8);
    int32_t dcw = p127(t->p[P_E2]), env = p127(t->p[P_E3]);
    int32_t dtn = p127(t->p[P_E4]), line = clamp(t->p[P_E5], 0, 2);
    int32_t sub = p127(t->p[P_E6]), fb = p127(t->p[P_E7]);
    int32_t ha = xamt(t->p, 0), no = xamt(t->p, 1);
    int32_t x, mid = mode == 1 ? 62 : 52, amp = mode == 1 ? 26 : 32;
    int32_t ghost = (mode == 0 && env > 0) || (mode == 1 && line == 0);
    uint32_t dcw16 = ((uint32_t)dcw * 65535u / 16383u) * 56000u >> 16;
    phq.mode = mode; phq.w2 = sub; phq.dtn = dtn; phq.line = line; phq.fb = fb; phq.ha = ha; phq.no = no;
    phq.dcw16 = dcw16; phq.p1 = 0;
    /* (FASE 6/7) THE WAVE WAS A FIXED FOLDED TRIANGLE. W, W2 and DCW changed the header and not one pixel of
     * the shape. The page now asks the engine's own pd_setup()/pd_wave() for the wave it plays, with DCW's own
     * bend; W2 is the second cycle. ENV opens the same bend behind it as a dim ghost curve. */
    pd_setup(&phq.b1, (uint32_t)w, dcw16);
    pd_setup(&phq.b2, w2 ? (uint32_t)w2 - 1u : (uint32_t)w, dcw16);
    if (ghost) {
        if (mode == 0) {
            int32_t de = dcw + env > 127 ? 127 : dcw + env;
            pd_setup(&phq.g, (uint32_t)w, ((uint32_t)de * 65535u / 16383u) * 56000u >> 16);
        } else
            phq.g = phq.b2;
    }
    pg_head(mode == 2 ? "CHAR" : mode == 1 ? "LINE" : "PHASE", "", T_THEME);
    if (mode == 1)
        for (x = 0; x < 3; x++)
            cv_pill(30 + x * 62, 21, 56, 12, 3, &AF_S, LN[x], CAP_IN(S, 12), line == x ? T_INK : T_MID,
                    line == x ? c : T_RAISE, line == x ? c : T_SURF);
    cv_rect(12, mid, 216, 1, bg_tint( T_TEXT, 24));
    cv_rect(12, mid + amp + 2, 216, 1, T_RAISE);
    gw_plot(ph_samp, 0, ghost ? ph_gsamp : 0, 0, 12, 216, mid, amp, mid,
            tint_text(c, 55), surf_tint( c, 42), tint_text(c, 72));
    cv_rect(12 + (int32_t)((fm1_ms * 48u) & 255u) * 216 / 256, mid - amp - 3, 1, amp * 2 + 6,
            bg_tint( T_ACCENT, 55));
    if (mode == 1 && line == 2) {
        cv_rect(12, mid - amp - 3, 216, 1, T_ACCENT);
        cv_rect(12, mid + amp + 3, 216, 1, T_ACCENT);
    }
    for (x = 0; x < 4 - mode; x++) {
        int32_t vv = mode == 0 ? (x == 0 ? w : x == 1 ? w2 : x == 2 ? dcw : env)
                  : mode == 1 ? (x == 0 ? dtn : x == 1 ? sub : fb) : (x ? no : ha);
        cv_gauge(14 + x * 52, 96, 40, 10, vv, mode == 0 && x < 2 ? 9 + x : 127, T_RAISE, c);
    }
}

/* (FASE 8) ANALOG'S EDIT PAGES. EDIT 1, EDIT 2 and CHARACTER were the last ANALOG screens on the generic being.
 * One cycle of the wave WAVE names (SAW / SQR / TRI / SIN, the shapes the panel offers) and osc 2 at DETUNE's
 * cents behind it, so the two knobs the page puts first are the two things it shows. No filter here: FILTER has
 * its own page and this one does not control it. */
static __attribute__((noinline)) void graph_analog(const track_t *t, uint16_t c)
{
    const int16_t *p = t->p;
    int32_t w = clamp(p[P_E0], 0, 10), det = p127(p[P_E1]);
    int32_t mix = p127(p[P_E2]), noi = p127(p[P_E3]);
    int32_t x0 = PANEL_X0 + 6, mid = 50, amp = 12 + 14 * mix / 127, i, py = mid, py2 = mid;
    uint32_t inc = 0xFFFFFFFFu / 108u;                     /* two cycles: the shape is read as a wave, not a ramp */
    uint32_t ph = 0, ph2 = 0;
    uint16_t body = bg_tint( c, 34), back = surf_tint( c, 44);
    extern int32_t an_ui_wave(int32_t w, uint32_t ph, uint32_t *ph2, uint32_t inc, int32_t det, int32_t morph);
    /* (FASE 4/7) THE PAGE HAD ONE SHAPE FOR ELEVEN WAVES. SAW, SQR, TRI and SIN were drawn and the other seven --
     * PWM, SYNC, RING, SAW3, TUBE, FOLD and PM -- all fell to a saw: WAVE changed its name and not the picture. Each
     * mode is now the law analog_ext()/analog_dirty() plays, from this page's DETUNE and MIX: the two oscillators, the
     * reset rule of SYNC (a lit rule at every cycle of osc 1), RING's product, SAW3's three saws, the dirty sine and
     * PM's bent phase. MIX is the front trace's blend and osc 2 stays behind it; the body is the trace's own volume,
     * so depth and the sound read from the same numbers. */
    pg_ground(18, 74, c, 80);
    cv_rect(x0 - 6, 92, 232, 1, bg_tint( T_TEXT, 42));                    /* the floor the ribbons stand on */
    cv_rect(x0 - 6, mid, 232, 1, bg_tint( T_TEXT, 22));                   /* the axis the wave turns on */
    for (i = 0; i <= 216; i++) {
        int32_t a, b, y, y2, rst = w == 5 && ph + inc < ph;
        int32_t v = an_ui_wave(w, ph, &ph2, inc, det, p[P_MORPH]);
        a = (int16_t)((uint32_t)v >> 16);
        b = (int16_t)v;
        y = mid - a * amp / 32768;
        y2 = mid - b * amp / 32768;
        if (i) {
            int32_t b0 = y < mid ? y : mid, b1 = y < mid ? mid : y;
            cv_rect(x0 + i, b0, 1, b1 - b0, body);                            /* the trace's volume */
            cv_line_t(x0 + i - 1, py2 - 5, x0 + i, y2 - 5, back, 2);         /* osc 2, above and back */
            cv_line_t(x0 + i - 1, py, x0 + i, y, c, 2);                      /* the selected wave */
            if (rst)
                cv_rect(x0 + i, mid - amp - 6, 1, amp * 2 + 12, T_ACCENT);   /* SYNC: the reset rule */
        }
        py = y;
        py2 = y2;
        ph += inc;
    }
    if (noi) {                                          /* (FASE 6) NOISE is added to the oscillator in eng_analog.c:
                                                         * draw that high-frequency component around the axis, its
                                                         * width and brightness following the knob. */
        uint32_t nh = 0x9E3779B9u * (uint32_t)(noi + 3) ^ (uint32_t)w * 16777619u;
        int32_t pny = mid, namp = 1 + noi * 20 / 127;
        uint16_t nc = bg_tint( T_ACCENT, 35 + noi * 45 / 127);
        for (i = 0; i <= 216; i++) {
            int32_t ny;
            nh = nh * 1664525u + 1013904223u;
            ny = mid - ((int32_t)(nh >> 24) - 128) * namp / 128;
            if (i)
                cv_line_t(x0 + i - 1, pny, x0 + i, ny, nc, 1);
            pny = ny;
        }
    }
}

/* (3.3.40) ANALOG > CHARACTER CARRIED EDIT 1'S PICTURE. Its two knobs are KTR+ and TONE and neither of them is in
 * the oscillator pair: analog_dispatch() bends the cutoff as the note climbs (KTR+) and analog_character() adds a
 * one-pole high shelf after the filter (TONE). This page is drawn as those two make it -- the shelf's response on
 * top, the pass band KTR+ opens over a keyboard below -- read from t->p[] every frame, no state kept. KTR 0
 * leaves the line flat (the fixed tracking, as before the knob) and TONE 0 leaves the shelf flat. */
static __attribute__((noinline)) void graph_analog_chr(const track_t *t, uint16_t c)
{
    int32_t ktr = xamt(t->p, 0), tone = xamt(t->p, 1);     /* 127 = 0 %: the amounts analog_character() reads */
    int32_t type = clamp((int32_t)t->p[P_FTYPE], 0, 7);
    int32_t cut = p127((int32_t)t->p[P_E4]), res = p127((int32_t)t->p[P_E5]);
    int32_t drv = p127((int32_t)t->p[P_E6]), x0 = PANEL_X0 + 16, w = PANEL_W - 32;
    /* (FASE 5/9) THE PICTURE SITS ON ITS FLOOR. It started at 14 % and stopped at 80 % of a 100 px panel, with
     * its curves in the upper third and a dead band under them. The bed now runs from 30 % to 84 %, the front
     * surface is filled down to 88 %, and three guide rules and an axis give the eye a floor: the same response,
     * read lower, with the four cards and the header untouched. */
    int32_t top = graph_ht * 30 / 100, bot = graph_ht * 84 / 100, base = graph_ht * 88 / 100, k, x;
    /* (v3.4.66) NO BLACK BED, AND THE PICTURE IN THE MIDDLE. The solid T_SURF/T_BG box read as a black rectangle
     * pasted on the page in QUANTUM and NIGHT. The shared ground ramp now runs under the response, and the block is
     * shifted by the rows that separate its centre from the panel's, so it sits in the middle of the graph area. */
    int32_t oy = ((int32_t)graph_h() - (base - top)) / 2 - top;
    uint16_t bline = ux_mix(T_BG, T_TEXT, 30);
    top += oy, bot += oy, base += oy;
    pg_ground(oy, graph_ht - 4, c, 52);                   /* the theme's tone, not a black floor */
    /* (FASE 6) KTR+ and TONE on the actual filter response. Three keyboard slices (-2..+2 octaves) show KTR moving
     * the cutoff with pitch; TONE is the one-pole high shelf analog_character() adds, so the right side rises
     * smoothly with the knob. The slices are offset in perspective and the front one is filled: surface, depth and
     * interpolation, not just height. */
    for (k = 0; k < 3; k++) {
        int32_t d = (k - 1) * 12, shift = d * ktr * 151 / 4096;
        int32_t uc = 40 + p127(cut + shift) * 820 / 127;
        int32_t dx = (k - 1) * 6, dy = (k - 1) * 4, py = bot;
        uint16_t ink = k == 1 ? c : surf_tint( c, 62);
        uint16_t fill = ux_mix(c, T_BG, 62);                  /* the trace's own tone at ~38 %, over the ground */
        for (x = 0; x <= w; x++) {
            int32_t u = x * 1000 / w, g = flt_mag(type, u, uc, res, drv);
            g = clamp(g * (256 + tone * u / 1000) / 256, 0, 1180);
            int32_t y = clamp(bot - g * (bot - top) / 1180 + dy, top + dy, bot + dy);
            if (k == 1 && base - y > 1)
                cv_rect(x0 + x, y + 1, 1, base - y - 1, fill);
            if (x) cv_line_t(x0 + x - 1 + dx, py, x0 + x + dx, y, ink, k == 1 ? 2 : 1);
            py = y;
        }
    }
    cv_rect(x0 - 12, base, w + 24, 1, bline);           /* the floor, lit at its front edge */
    cv_rect(x0 - 6, base + 2, w + 12, 1, bg_tint( T_TEXT, 22));
    cv_rect(x0 - 8, top - 2, 1, base - top + 4, bg_tint( T_TEXT, 22));   /* the level axis */

}

/* (FASE 6/7) NOISE'S OWN PAGE. SRC, MOVE and CHAR fell on graph_being -- the creature every engine without a
 * drawing shared -- so the engine whose sound IS its source had no picture. Bars from the numbers eng_noise.c
 * plays: the source at MODE, COLR's tilt and the SVF's response at FREQ with PEAK's bump. The source bars move in
 * time as a reading of the noise, not a literal waveform; MOVE carries DENSE. Twelve bars a row, runtime
 * counts: no per-pixel divide and no unrolled loop, which is what fits the call-reach budget. */
static __attribute__((noinline)) void graph_noise(const track_t *t, uint16_t c)
{
    int32_t mode = clamp(t->p[P_E0], 0, 4), cut = p127(t->p[P_E2]);
    int32_t colr = p127(t->p[P_E1]), res = p127(t->p[P_E3]);
    int32_t x0 = PANEL_X0 + 8, i, k = cut * 14 >> 7, ph = (int32_t)(fm1_ms >> 6);
    /* (FASE RECURSOS 2026-12-15) MODE dibuja su fuente con una tabla chica (ANLG/DST/LFSR/META/RING); DENSE
     * vive en MOVE y no cambia esta pagina. */
    static const uint8_t NSRC[5][16] = {
        {1, 6, 2, 5, 0, 7, 3, 6, 1, 5, 7, 2, 4, 3, 1, 6},
        {0, 0, 5, 0, 0, 0, 7, 0, 0, 4, 0, 0, 0, 6, 0, 0},
        {7, 2, 7, 2, 7, 2, 7, 2, 7, 2, 7, 2, 7, 2, 7, 2},
        {6, 0, 0, 6, 2, 2, 6, 0, 0, 5, 2, 2, 6, 0, 6, 0},
        {2, 7, 3, 7, 1, 7, 4, 7, 2, 7, 5, 7, 1, 7, 2, 7},
    };
    ux_ground_ramp(x0 - 4, 14, 208, 88, 6, T_SURF, tint_bg(c, 84), 100);
    for (i = 0; i < 14; i++) {                           /* the source: MODE shape, moving in time */
        int32_t hh = 1 + (int32_t)NSRC[mode][(i + ph) & 15u] * 31 / 7, bx = x0 + i * 15;
        cv_rect(bx, 42 - hh, 10, hh, heat_y(42 - hh, 20, 42, c));             /* the face, lit by its height */
        cv_rect(bx + 2, 42 - hh - 3, 10, 3, tint_text(c, 46));           /* its top face */
    }
    cv_rect(x0 - 2, 46, 208, 1, T_RAISE);
    cv_rect(x0 - 2, 49, 208, 1, bg_tint( c, 14));                        /* its far edge, for depth */
    for (i = 0; i < 6; i++) {                            /* COLR: white flat, pink, brown */
        int32_t hh = 3 + (5 - i) * colr * 16 / (127 * 5), bx = x0 + i * 34;
        uint16_t col = heat_col(200u - (uint32_t)i * 24u);
        cv_rect(bx, 62 - hh, 30, hh, col);
        cv_rect(bx + 2, 62 - hh - 3, 30, 3, tint_text(col, 40));
    }
    for (i = 0; i < 14; i++) {                           /* the SVF: a knee at FREQ, PEAK's bump on it */
        int32_t hh = i <= k ? 24 : 3, bx = x0 + i * 15;
        if (i == k) hh += res * 10 / 127;
        cv_rect(bx, 98 - hh, 10, hh, i == k ? T_ACCENT : heat_y(98 - hh, 64, 98, c));
        if (i <= k)                                                  /* the skirt under the response, so the knee */
            cv_rect(bx, 98, 10, 1, bg_tint( c, 30));              /* meets the floor without a hard cut */
    }
    cv_rect(x0 - 2, 99, 208, 1, bg_tint( T_TEXT, 36));
    if (res > 6)                                          /* PEAK's own crown on the corner */
        cv_rect(x0 + k * 15 + 3, 98 - 24 - res * 10 / 127 - 2, 4, 2, tint_text(T_ACCENT, 60));
}

/* (FASE 2/3, 2026-12-15) NOISE > MOVE AND CHAR CARRIED SRC'S PICTURE. graph_noise() reads E0..E5 (MODE, COLOR,
 * FREQ, PEAK, DENSE) only, so MOVE's TRK/DRIFT/CRUSH and the character page's BAND/EVOL/HPF changed nothing on
 * the glass: three pages, one drawing. Each now draws its own knobs from the numbers eng_noise.c plays:
 *   MOVE: the held sample in time -- CRUSH holds it 1..16 samples (a taller block means slower), DENSE sets how
 *         many of them are impulses, and DRIFT is the level's own wander, a slow line over the blocks;
 *   CHAR: the source's spectrum after the character stage -- BAND narrows it to a band around the middle, HPF
 *         takes the low end out, EVOL is the wander DRIFT gains, drawn as the span the tops wave in. */
/* (v3.5.7) A BAR HAS A BODY, A LIT LIP AND A SHADED EDGE. Noise's MOVE and CHAR pages drew their blocks as one
 * flat rect, so a row of them read as a chart printed on the glass. Three faces cost two more cv_rect calls a bar
 * and no table: the lip is the body mixed toward the text, the edge the body mixed toward the background, which is
 * how a lit top and a side in shade are read without a gradient per pixel. It is the same trick the cards' gauge and
 * the preset pop-up already use, so nothing new is invented for the pages that call it. */
static __attribute__((noinline)) void bar3d(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, h, c);
    if (h > 1)
        cv_rect(x, y, w, 1, ux_mix(c, T_TEXT, 46));
    if (w > 1 && h > 1)
        cv_rect(x + w - 1, y + 1, 1, h - 1, ux_mix(c, T_BG, 52));
}
static __attribute__((noinline)) void graph_noise_tail(const track_t *t, uint16_t c, int32_t chr)
{
    int32_t a = chr ? xamt(t->p, 0) : p127(t->p[P_E5]);      /* MOVE DENSE / CHAR BAND */
    int32_t amt = chr ? xamt(t->p, 1) : p127(t->p[P_E6]);    /* MOVE DRIFT / CHAR EVOL */
    int32_t b = chr ? p127(t->p[P_XCH]) : p127(t->p[P_E7]);  /* MOVE CRUSH / CHAR HPF */
    int32_t x0 = PANEL_X0 + 8, fl = 102, i, x;
    uint32_t h = 0x9E3779B9u * (uint32_t)(b + 3) ^ (uint32_t)a * 0x85EBCA6Bu;

    pg_head(chr ? "CHAR" : "MOVE", "", c);
    if (!chr) {                                            /* MOVE: one block per held sample, CRUSH's clock */
        /* (FASE 5 visual 2026-12-15) TRK (P_E4) had no mark: the note-tracking gate is a rail with its notch
         * where the knob sits, so all four MOVE knobs answer the picture. */
        int32_t trk = p127(t->p[P_E4]);
        cv_rect(x0, 53, 204, 1, surf_tint( T_BG, 70));
        cv_rect(x0 + trk * 200 / 127, 51, 4, 5, c);
        for (x = x0 - (int32_t)((fm1_ms >> 6) & 15u); x < 220;) {
            int32_t w = 5 + b * 9 / 127, hh;             /* (v3.5.1) CRUSH bends the block's WIDTH, not the
                                                         * whole row: 15 * (1 + b / 8) made one 120 px tower. */
            h = h * 1664525u + 1013904223u;
            hh = 6 + (int32_t)((h >> 24) & 15u) * (a + 6) / 54;
            if (hh > 30) hh = 30;
            /* (v3.5.1) ONE ROW, NOT A WALL. CRUSH bends the block's width above; the flat body stays until the
             * column's depth has bytes of its own (graph has 218 B of margin at v3.5.0). */
            bar3d(x, fl - hh, w, hh, c);          /* (v3.5.7) a held sample stands, it is not printed */
            x += w + 2;
        }
    } else {                                               /* CHAR: flat source, BAND falls off, HPF cuts the low end */
        int32_t hw = 7 - a * 6 / 127, cut = b * 6 / 127;
        for (i = cut; i < 14; i++) {                       /* HPF: the bars below cut are simply not there */
            int32_t d = i > 7 ? i - 7 : 7 - i;
            int32_t hh = d > hw ? 40 * hw / d : 40;        /* BAND: outside the band the bars fall away */
            bar3d(x0 + i * 15, fl - hh, 10, hh, heat_y(fl - hh, 60, 102, c));   /* (v3.5.7) the same body */
        }
    }
    for (i = 0; i < 24; i++)                               /* DRIFT / EVOL: the wobble, as deep as its amount */
        cv_rect(x0 + i * 9, fl - 40 + (((i * 7 + (int32_t)(fm1_ms >> 7)) & 15) - 8) * amt / 24, 8, 2,
                ux_mix(T_TEXT, c, 70));
}

/* (FASE 6/7) ANALOG > SYNC, THE ONE PAGE OF THE ENGINE WITH NO PICTURE. SYNC is osc 2's saw restarted by every
 * cycle of osc 1 (eng_analog.c analog_ext), its ratio (16 + DETUNE) * (16 + SYNC) >> 4, up to 8.9x; SUB is an
 * octave-down sine at its own level. The page draws exactly that: the master saw, the slave saw resetting where
 * the master's cycle begins (a lit rule at every reset). SYNC 0 is osc 2 free, which is why the slave then runs at
 * DETUNE's ratio and the resets are not drawn. SUB (the page's second knob) is the sine band under the traces,
 * its level the height of its body: this comment said it was not drawn, and it is -- the figure and the knob agree
 * now (docs/FASE2_3_EDIT_AUDIT_2026-12-14.md). */
static __attribute__((noinline)) void graph_sync(const track_t *t, uint16_t c)
{
    int32_t sy = 127 - p127(t->p[P_LN0]), det = p127(t->p[P_E1]);
    int32_t r16 = ((16 + det) * (16 + sy)) >> 4;        /* the engine's ratio, x16 */
    int32_t x0 = PANEL_X0 + 4, mid = 40, amp = 16, i, k, half = 108;   /* two cycles of the master */
    int32_t sub = 127 - p127(t->p[P_LN1]), pm = 0;   /* P_LN1 is a percentage read backwards */
    uint32_t minc = 65536u / 108u, sinc;               /* master phase, 16 bits a cycle */
    uint16_t shad = bg_tint( c, 28), mstr = surf_tint( c, 45);   /* the trace's two inks, mixed once */
    uint16_t body = bg_tint( c, 15);               /* SUB's body, once (it used to be mixed a column) */
    /* (no clamp on r16: (16 + 0) * (16 + 0) >> 4 is 16, so the `if (r16 < 16)` that stood here could not fire) */
    sinc = (uint32_t)r16 * 65536u / (16u * 108u);
    cv_num_r(228, 3, &AF_S, r16 / 16, "x", sy ? T_ACCENT : T_DIM, T_SURF);
    /* (this phase) THE SYNCHRONISATION HAS ITS REFERENCES. The page drew two saws and a reset rule and nothing that
     * said what they were synchronised TO: now the master's cycle carries a phase grid (four ticks a cycle) with a lit
     * marker at the reset, so the moment osc 2 is restarted is a line the eye can follow, and the slave trace has the
     * shadow its own depth casts. The SUB below keeps its sine and adds the level as a lit body under it, so the knob
     * that sets it moves a quantity and not only a number. */
    cv_rect(x0, mid, half * 2, 1, T_RAISE);
    for (k = 0; k < 8; k++) {                          /* the phase grid: the tick an octave in (k 4) is the reset
                                                        * rule's, drawn below over it, so it is not drawn twice */
        if (k == 4)
            continue;
        cv_rect(x0 + k * (half * 2 / 8), mid - amp, 1, amp * 2 + 1, T_GRID);
    }
    for (k = 0; k < 2; k++) {                          /* osc 1's saw, and osc 2's reset with each cycle */
        int32_t xs = x0 + k * half, py = mid, py2 = mid;
        uint32_t mp = 0, sp = 0;
        for (i = 0; i <= half; i++) {
            int32_t ym = mid - (32768 - (int32_t)(mp & 0xFFFFu)) * amp / 32768;
            int32_t ys = mid - (32768 - (int32_t)(sp & 0xFFFFu)) * amp / 32768;
            if (i) {
                cv_line_t(xs + i - 1, py2 + 3, xs + i, ys + 3, shad, 3);   /* the slave's shadow */
                cv_line_t(xs + i - 1, py, xs + i, ym, mstr, 1);
                cv_line_t(xs + i - 1, py2, xs + i, ys, c, 2);
            }
            py = ym;
            py2 = ys;
            mp += minc;
            sp += sinc;
        }
        if (k)
            cv_rect(xs, mid - amp - 2, 1, amp * 2 + 5, T_ACCENT);          /* the reset rule */
    }
    cv_rect(x0, 66, half * 2, 1, T_RAISE);                 /* SUB: an octave down, at its own level */
    sinc = 0xFFFFFFFFu / (uint32_t)(half * 2);             /* one cycle over the width, in the phase unit sine_i takes */
    for (i = 0; i <= half * 2; i++) {
        int32_t y = 88 - osc_sine((uint32_t)i * sinc) * (sub * 14 / 127) / 32768;
        if (i) {
            if (y < 96)                                     /* a body with a height; at the floor there is none */
                cv_rect(x0 + i, y + 1, 1, 96 - y, body);    /* its body: the level as volume */
            cv_line_t(x0 + i - 1, pm, x0 + i, y, sub ? c : T_RAISE, sub ? 2 : 1);
        }
        pm = y;
    }
    cv_num_r(232, 66, &AF_S, pct127(sub), 0, sub ? T_TEXT : T_DIM, T_SURF);
}

/* (ETAPA 7/10) ANALOG'S OWN PAGE: BUILT, MEASURED, AND OUT OF THE IMAGE. It was written and rendered (two
 * oscillators by INT/DETUNE, the MIX sum, the SYNC marks, NOI/CUT/RES/DRV bars) and cost 882 B of XIP plus 64 B of
 * shape tables: with WAVETABLE's 426 B it left the app area at 3 120 B free, under the 4 096 B reserve, and pushed
 * the RAM code's reach to 7 560 B (the build fails under 8 KiB). The stage's rule is not to ship a graphic that
 * breaks a budget, so ANALOG keeps the generic being for now and the drawing goes to the next stage WITH its cost
 * already known: either the reserve is lowered deliberately, or XIP is freed first (docs/FASE_5_10).
 */

/* (FASE 5/9) THE TWO ADDITIVE ENGINES GET A PICTURE EACH, AND NOT THE SAME ONE ON ALL THREE PAGES.
 * ADDITIVE sums eight sines whose spectrum is the sound (eng_additive.c) and WHEEL sums nine tonewheel bars
 * (eng_wheel.c). They shared one drawing each -- eight bars, nine bars -- shown whatever page was up, so
 * SPECTR / TILT / DECAY / STRETCH, CUT / RES / DRIVE / SUB, EVOLVE / RULE, and on WHEEL the registration,
 * the percussion, the rotor and the character were all changed blind. Now each page shows what its four knobs
 * do, from the DSP's own numbers:
 *
 *   PARTIAL  the spectrum on a FREQUENCY axis (log, the partials move apart with STRETCH), with the profile
 *            after 0.8 s of DECAY drawn behind each bar, TILT's slope crossing it, and the harmonic ruler
 *   TONE     the same spectrum on the FILTER's own axis, under the filter's response (CUT, RES), with DRIVE's
 *            transfer curve (softclip itself) and SUB's level in the corner
 *   CHAR     EVOLVE's road of the eight profiles with the cursor walking it, RULE's generated profile and the
 *            eight DRAW levels, all three as what they are
 *
 *   BARS     the nine drawbars as towers with their footage and their 0..8 digit, grouped SUB / BODY / TOP with
 *            the offsets, the percussion strike on its bar, and the registration's own waveform below
 *   TONE     PERC's envelope on its own time axis, CLICK's burst at the contact, DRIVE's transfer curve, and
 *            the two rotors turning at the speeds the DSP runs (their phases are drw_t's)
 *   CHAR     LEAK's crosstalk drawn as side lobes on every bar (the same sum wheel_block makes), ROTOR+'s
 *            multiplying rings and P.DCY's tail length
 *
 * Every number read here is the one the DSP runs: ad_motion(), drw_motion() and drw_perc() are the engines' own
 * functions (eng_additive.c, eng_wheel.c), not a second copy of their laws, so a bar cannot show a level the
 * voice does not play; drw_t[] is read only for the rotors' live phase and ad_t[].eph for EVOLVE's place.
 * (ETAPA 8) SPECTRAL MOTION: the spectrum is the one the block is *playing*, not the one the knob names --
 * ad_motion() walks EVOLVE on the engine's live phase and drw_motion() applies each rotor's amplitude to its
 * bars -- and graph_signature() already hashes both phases, so the page is redrawn while it moves and a still
 * page costs nothing. No FFT, no buffer, no new state. */

/* (FASE 5/9) e^-x on x = i/4, 0..8: the spectral decay ADDITIVE's DECAY makes on harmonic k over 0.8 s
 * (the engine's own law: d -= d * (DECAY * k / 4) / 32768 a block, 1103 blocks) */
static const uint16_t AG_DEC[33] = {32768, 25520, 19875, 15479, 12055, 9388, 7312, 5694, 4435, 3454, 2690,
                                    2095, 1631, 1271, 990, 771, 600, 467, 364, 283, 221, 172, 134, 104, 81, 63,
                                    49, 38, 30, 23, 18, 14, 11};
/* log2(r) x 1024, r = 1.0, 1.5, .. 8.5 (the half step the stretch's ratio is interpolated on) */
static const uint16_t AG_LG2R[16] = {0, 599, 1024, 1354, 1623, 1851, 2048, 2222, 2378, 2518, 2647, 2765, 2875,
                                     2977, 3072, 3162};
/* log2(r) x 1024 of a ratio r x 1024 (1.0 .. 8.5): a straight line between the table's half steps */
static int32_t ag_lg2r(int32_t r)
{
    int32_t i = (r - 1024) / 512, f;
    if (i < 0)
        return 0;
    if (i >= 15)
        return AG_LG2R[15];
    f = (r - 1024) % 512;
    return AG_LG2R[i] + (AG_LG2R[i + 1] - AG_LG2R[i]) * f / 512;
}
/* a 3-D column: the shadow lane under it, the body in bands (lit at the head, the accent at the foot), a lit
 * 1 px edge on the left and the shaded one on the right, and a bright head line. Rects only: a rounded cell
 * would make every label that stands beside a bar "spill" in the layout lint, and the depth is in the light. */
static void ag_col(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint16_t lit)
{
    int32_t k, n = h >= 24 ? 5 : h >= 12 ? 3 : 1;
    if (h <= 0)
        return;
    for (k = 0; k < n; k++) {
        int32_t a = y + h * k / n, b = y + h * (k + 1) / n;
        cv_rect(x, a, w, b - a, ux_mix(c, lit, (n - 1 - k) * 30 / (n > 1 ? n - 1 : 1)));
    }
    cv_rect(x, y, 1, h, ux_mix(c, lit, 62));
    cv_rect(x + w - 1, y + 1, 1, h - 1, tint_bg(c, 45));
    cv_rect(x, y, w, 1, lit);
}
/* the empty slot a column stands in: its floor and its back, so a silent partial still reads as a position */
static void ag_slot(int32_t x, int32_t y, int32_t w, int32_t h)
{
    cv_rect(x, y, w, h, surf_tint( T_BG, 26));
    cv_rect(x, y + h - 1, w, 1, T_RAISE);
}
/* ADDITIVE's spectrum as the engine has it: partial k's gain (ad_motion, the block's own maths with EVOLVE's
 * walk on the live phase -- the level the voices are playing, and the place they are playing it at), its
 * stretched ratio x 1024, the peak for the scale and that walked place, 0..889, in ad_shape's own units */
static int32_t ag_spec(const track_t *t, int32_t *g, int32_t *rq, int32_t *pr)
{
    int32_t k, mx = 1, str = p127(t->p[P_E3]);
    *pr = ad_motion(t, g);
    for (k = 0; k < 8; k++) {
        uint32_t r = (uint32_t)(k + 1) * 1024u +
                     ((uint32_t)((k + 1) * (k + 1)) - 1u) * (uint32_t)str * 48u / 127u;
        rq[k] = (int32_t)r;
        if (g[k] > mx)
            mx = g[k];
    }
    return mx;
}
#define AG_C4 345                        /* C4 on the filter's axis: 0..1000 over CUT 0..127 (30 Hz .. 16 kHz) */
#define AG_OCT 110                       /* one octave on that axis */
/* PARTIAL: the sum's eight partials as 3-D towers on the frequency axis (log: STRETCH pulls them apart where they
 * really sit), their height the level the voice plays now (the decay left lowers them while a key sounds); the
 * rail under them puts each partial's phase in its place, lit for the partials the sum carries (the header counts
 * them). x is FREQUENCY so a bell's eighth partial is seen to leave the octave it belongs to. */
static __attribute__((noinline)) void ag_page_partial(const track_t *t, uint16_t c)
{
    int32_t k, x0 = 18, span = 172, base = 82, g[8], rq[8], pos[8], ph[8], dk[8], in[8], mx, pr, act = 0, live;
    int32_t tilt = p127(t->p[P_E1]) - 64, dec = p127(t->p[P_E2]);
    int hot = ui.hot_t && cur_page()->id[0] == P_E0;
    char b[24];
    live = ad_live(t, ph, dk);
    mx = ag_spec(t, g, rq, &pr);
    (void)pr;
    { uint16_t rail = surf_tint( c, 40);
    for (k = 0; k < 8; k++) {
        pos[k] = x0 + ag_lg2r(rq[k]) * span / 3166 - 5;
        in[k] = g[k] > 0 && (live < 0 || dk[k] > 0);
        act += in[k];
        if (in[k]) {
            cv_rect(pos[k], 100, 11, 4, rail);
            cv_rect(pos[k] + (live >= 0 ? ph[k] : 0) * 9 / 256, 100, 2, 4, c);   /* silent: the marker at phase 0 */
        }
    } }
    str_kv(b, sizeof b, "SUM ", act);
    str_cat(b, sizeof b, "/8");
    pg_head("SPECTRUM", b, act ? T_THEME : T_DIM);
    /* the ruler: the octaves the partials would sit on if the spectrum were harmonic */
    cv_rect(x0 - 8, base + 1, span + 12, 1, T_RAISE);
    for (k = 1; k <= 3; k++) {
        int32_t x = x0 + k * 1024 * span / 3166;
        cv_rect(x, base - 3, 1, 4, T_GRID);
        fmt_int(b, 1 << k);
        str_cat(b, sizeof b, "x");
        cv_text(x - 6, base + 4, &AF_S, b, T_DIM);
    }
    /* each partial: the 3-D tower, its height the level the voice plays now (the decay left scales it) */
    /* each partial and the phase rail under it: one lit cell per partial in the sum, the marker at its phase 0..255.
     * (FASE RECURSOS, 2026-12-15) the rail rides the tower's own loop: the tower stands at base 82 and the rail at
     * 100, so the order of the fills inside one k cannot change a pixel. */
    for (k = 0; k < 8; k++) {
        int32_t h = g[k] * 52 / mx;
        if (h)
            h = h < 3 ? 3 : h;
        if (live >= 0)
            h = h * (dk[k] + 4) / 131;
        if (in[k] && h) {
            pg_tower(pos[k], base, 11, h, hot ? T_ACCENT : c);
            cv_rect(pos[k], base - h, 11, 1, bg_col(88 + k * 18));   /* its own harmonic hue on the head */
        }
    }
    /* (FASE 5/7) THE SUM: the same eight partials added, one cycle of the fundamental, at the right of the towers.
     * Each partial uses its harmonic number, STRETCH's ratio and its live phase and decay, so the curve is the
     * waveform the eight controls make. The axis is one fundamental cycle; a stretched partial is not periodic in
     * it, which is what makes the sum move. */
    {
        int32_t sx = 196, sy = 52;
        gw_sum_wave(g, ph, dk, sx, 32, sy, 26, p127(t->p[P_E3]), mx, live, c);
    }
    str_kv(b, sizeof b, "TILT ", tilt);
    cv_text(14, 109, &AF_S, b, tilt ? T_TEXT : T_DIM);
    str_kv(b, sizeof b, "DEC ", pct127(dec));
    str_cat(b, sizeof b, "%");
    cv_text(76, 109, &AF_S, b, dec ? T_TEXT : T_DIM);
    str_kv(b, sizeof b, "STR ", pct127(p127(t->p[P_E3])));
    str_cat(b, sizeof b, "%");
    cv_text_r(228, 109, &AF_S, b, t->p[P_E3] ? T_TEXT : T_DIM, T_SURF);
}
/* TONE: the same eight partials on the FILTER's axis -- where each one sits at C4, and the 2-pole low-pass the
 * engine runs over them -- with DRIVE's transfer curve and SUB in the corner. */
static __attribute__((noinline)) void ag_page_tone(const track_t *t, uint16_t c)
{
    int32_t k, x0 = 14, w = 172, base = 86, g[8], rq[8], ph[8], dk[8], in[8], mx, cut = p127(t->p[P_E4]), live;
    int32_t res = p127(t->p[P_E5]), drv = p127(t->p[P_E6]);
    int32_t sub = p127(t->p[P_E7]), uc = 40 + cut * 920 / 127, x, py = 0, pr;
    int hot = ui.hot_t && cur_page()->id[0] == P_E4;
    char b[24];
    live = ad_live(t, ph, dk);
    mx = ag_spec(t, g, rq, &pr);
    (void)pr;
    { uint16_t lit = tint_surf(c, 35), dim = surf_tint( T_BG, 20);
    for (k = 0; k < 8; k++) {                        /* the partial on the cutoff's axis, a 3-D tower */
        int32_t u = AG_C4 + ag_lg2r(rq[k]) * AG_OCT / 1024, h = g[k] * 44 / mx;
        int32_t xc = x0 + p1000(u) * (w - 1) / 1000;
        in[k] = g[k] > 0 && (live < 0 || dk[k] > 0);
        if (live >= 0)
            h = h * (dk[k] + 4) / 131;
        if (h) {                                     /* (FASE 4/9) lit when the partial is in the sum, dim when not */
            pg_tower(xc - 3, base, 6, h, in[k] ? lit : dim);
            cv_rect(xc - 3, base - h, 6, 1, bg_col(88 + k * 18));
        }
    } }
    /* (FASE 6 2026-12-02) THE RESPONSE IS A SURFACE, NOT A LINE. A 2 px stroke said where the filter cuts and
     * nothing about what it does to the sound between the partials; the area under it is the pass band, so it is
     * filled now -- three bands, each mixed further into the panel, the same graded relief qz_curve gives the ENV
     * -- with a lit crest on the curve itself and a shaded foot where it meets the axis. It is the same
     * flt_mag() the engine runs, column by column: no new geometry, only the volume of what was already drawn. */
    {
        uint16_t body = surf_tint( hot ? T_ACCENT : c, 26);
        uint16_t body2 = surf_tint( c, 8), crest = tint_text(hot ? T_ACCENT : c, 55);
        for (x = 0; x < w; x++) {
            int32_t m = flt_mag(0, x * 1000 / (w - 1), uc, res, drv), y = base - m * 44 / 1180;
            /* THE SURFACE IS A RIBBON UNDER THE CREST, NOT A SLAB. Filling the whole pass band turned the plot
             * into one olive block and buried the eight partials drawn in it: the response is read from its edge,
             * so the volume under it is five rows deep, each mixed further into the panel, and the plot stays
             * transparent below so the spectrum keeps its own contrast. */
            cv_rect(x0 + x, y + 1, 1, 2, body);
            cv_rect(x0 + x, y + 3, 1, 2, body2);
            if (x)
                cv_line_t(x0 + x - 1, py, x0 + x, y, crest, 2);
            else
                cv_rect(x0 + x, y, 1, 2, crest);
            py = y;
        }
    }
    cv_rect(x0, base + 1, w, 1, T_RAISE);
    {   /* CUT is a place on this axis, and so is the band limit ADDITIVE fades its partials into (4.5 kHz) */
        int32_t xc = x0 + p1000(uc) * (w - 1) / 1000, xb = x0 + (AG_C4 + AG_OCT * 2) * (w - 1) / 1000;
        cv_rect(xc, base - 46, 1, 6, T_ACCENT);
        cv_rect(xc, base - 2, 1, 3, T_ACCENT);
        if (xb < x0 + w - 6)
            for (x = xb; x < x0 + w; x += 2)
                cv_rect(x, base - 44, 1, 43, T_GRID);
    }
    /* DRIVE: the curve the engine runs over the sum (softclip), and SUB's level under it */
    {
        int32_t dx = 194, dy = 26, dw = 34, dh = 30, i;
        cv_rect(dx - 2, dy - 2, dw + 4, dh + 4, surf_tint( T_BG, 30));
        cv_rect(dx, dy + dh / 2, dw, 1, T_GRID);
        for (i = 1; i < dw; i++) {
            int32_t in = (i * 2 - dw) * 32767 / dw;
            int32_t out = drv ? softclip((int32_t)(((int64_t)in * (32768 + drv * 512)) >> 15)) : in;
            int32_t y = dy + dh / 2 - out * (dh / 2) / 32768;
            cv_rect(dx + i, y, 1, 1, drv ? c : tint_surf(c, 50));
        }
        cv_text(dx - 2, dy - 12, &AF_S, "DRIVE", T_MID);
        cv_gauge(dx, dy + dh + 6, dw, 4, sub, 127, T_RAISE, c);
        cv_text(dx - 2, dy + dh + 12, &AF_S, "SUB", T_MID);
        cv_num_r(228, dy + dh + 12, &AF_S, pct127(sub), 0, sub ? T_TEXT : T_DIM, T_SURF);
    }
    cv_text(14, 5, &AF_S, "SPECTRUM x FILTER", T_MID);
    str_kv(b, sizeof b, "CUT ", pct127(cut));
    cv_text(14, 104, &AF_S, b, T_TEXT);
    str_kv(b, sizeof b, "RES ", pct127(res));
    cv_text(84, 104, &AF_S, b, res ? T_TEXT : T_DIM);
}
/* CHAR: EVOLVE's walk along the road of the eight profiles, RULE's generated spectrum and DRAW's eight levels */
static __attribute__((noinline)) void ag_page_char(const track_t *t, uint16_t c)
{
    uint32_t k, part = trk_index(t);
    int32_t ru = xamt(t->p, 1), ev = xamt(t->p, 0);
    int32_t g[8], rq[8], cx, prw;
    /* (3.3.41) ag_spec() RETURNS THE PEAK it just walked: mx is its result, not a second search over g[].
     * This function threw it away and recomputed the same maximum in its own eight-step loop. */
    int32_t mx = ag_spec(t, g, rq, &prw);
    char b[24];
    /* the road: the eight profiles AD_PROF holds, each its eight harmonics as a cell of the road */
    for (k = 0; k < 8; k++) {
        int32_t px = 12 + (int32_t)k * 27, j;
        cv_rect(px - 2, 18, 25, 26, surf_tint( T_BG, 34));
        /* (FASE 6b 2026-12-02) EACH PROFILE IS A TILE WITH A LIT EDGE. Eight 2 px columns per cell read as a
         * texture: at 240x240 the eye could not tell which harmonic was which nor where the cell ended. Every
         * column keeps its own tone by height and gains a one-row lit cap, and the cell gets a foot on the road,
         * so the eight profiles are eight objects with a top and a base instead of grey stripes. */
        for (j = 0; j < 8; j++) {
            int32_t h = AD_PROF[k][j] * 20 / 127;
            if (h) {
                uint16_t bh = surf_tint( T_TEXT, 30 + (int32_t)k * 4);
                cv_rect(px + j * 3, 42 - h, 2, h, bh);
                cv_rect(px + j * 3, 42 - h, 2, 1, tint_text(bh, 65));
            }
        }
        cv_rect(px - 2, 43, 25, 1, surf_tint( c, 26));
    }
    /* (ETAPA 8) the cursor: the place ad_motion just walked -- the engine's own, not a second copy of the
     * walk -- over the road of eight cells, 0..889 in 12 + k * 27 px */
    cx = 12 + prw * 27 / 127 + 10;
    for (k = 0; k < 2; k++)
        cv_rect(cx - (k ? 3 : 1), k ? 12 : 14, k ? 6 : 2, k ? 2 : 34, T_ACCENT);
    cv_rect(cx + 1, 15, 1, 33, surf_tint( T_ACCENT, 34));   /* (FASE 6b) the cursor's shaded side */
    cv_rect(cx - 3, 12, 6, 1, tint_text(T_ACCENT, 60));
    fmt_int(b, prw * 100 / (127 * (AD_NP - 1)));
    cv_text(14, 5, &AF_S, "EVOLVE ROAD", T_MID);
    cv_text_r(228, 5, &AF_S, b, T_THEME, T_SURF);
    /* (FASE 4/9) EVOLVE's reach: the place SPECTR names, +- the walk's own amplitude (sine_i x ev / 2^14), drawn
     * under the road so the knob has a size on the page even while the walk's phase is still */
    if (ev) {
        int32_t p0 = p127(t->p[P_E0]) * (AD_NP - 1), rch = ev * 2;
        int32_t lo = clamp(p0 - rch, 0, 127 * (AD_NP - 1)), hi = clamp(p0 + rch, 0, 127 * (AD_NP - 1));
        cv_rect(22 + lo * 27 / 127, 45, (hi - lo) * 27 / 127 + 1, 3, surf_tint( c, 45));
    }
    /* RULE: the generated profile against what the engine plays (the blend's two ends) */
    {
        int32_t row = ru ? (int32_t)ad_rule_row((uint32_t)t->p[P_E0] * 8u + part) : 0;
        uint16_t bg = surf_tint( T_BG, 28), body = tint_surf(c, 40), crest = tint_text(c, 45);
        int32_t rule = xamt(t->p, 1) / 2;
        for (k = 0; k < 8; k++) {
            int32_t px = 14 + (int32_t)k * 27, h2 = g[k] * 22 / mx;
            int32_t h1 = ru ? ad_rule_amp((uint32_t)row, k) * 22 / 127 : 0;
            cv_rect(px, 50, 22, 26, bg);
            cv_rect(px, 74, 22, 1, T_RAISE);
            if (h2) {
                cv_rect(px + 2, 74 - h2, 8, h2, body);
                cv_rect(px + 2, 74 - h2, 8, 1, crest);   /* (FASE 6b) the played profile's crest */
            }
            if (h1)
                cv_rect(px + 12, 74 - h1, 8, h1, ru > rule ? T_ACCENT : c);
        }
        cv_text(14, 80, &AF_S, ru ? "RULE" : "RULE OFF", ru ? T_TEXT : T_DIM);
        cv_num_r(228, 80, &AF_S, pct127(ru), 0, ru ? T_THEME : T_DIM, T_SURF);
    }
    /* DRAW: the eight per-harmonic levels the engine multiplies in (P_LN0..P_LN7), as 3-D towers; the partial
     * in the sum is lit, the one the profile leaves silent stays dim */
    cv_text(14, 96, &AF_S, "DRAW", T_MID);
    { uint16_t dbg = surf_tint( T_BG, 30), dim = tint_surf(c, 60);
    for (k = 0; k < 8; k++) {
        int32_t x2 = 62 + (int32_t)k * 20, lv = p127(t->p[P_LN0 + (int16_t)k]);
        cv_rect(x2, 96, 14, 11, dbg);
        if (lv) {                                    /* lit top face and shaded side, as the partials' towers */
            int32_t h = 1 + (lv >= 127 ? 9 : lv * 8 / 127);
            uint16_t col = g[k] ? c : dim;
            cv_rect(x2 + 1, 106 - h, 11, h, col);
            cv_rect(x2 + 1, 106 - h, 11, 1, tint_text(col, 58));
            cv_rect(x2 + 12, 106 - h, 1, h - 1, tint_bg(col, 58));
        }
    } }
}
/* (FASE 3/3, 2026-12-15) ADDITIVE > DRAW and DRAW 2: the four harmonic levels the page edits, as the DSP
 * multiplies them in (P_LN0..P_LN7), with the partial the profile/TILT/DECAY leaves in the sum marked on each
 * bar. They fell on graph_card_bars(): four generic level bars with no spectrum behind them. */
static __attribute__((noinline)) void ag_page_draw(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t g[8], rq[8], pr, mx = ag_spec(t, g, rq, &pr), sec = pg->id[0] == P_LN4, j, ph[8], dk[8];
    int32_t live = ad_live(t, ph, dk), act = 0, base = 83;
    char lb[3] = "H1", b[24];
    (void)pr;
    (void)rq;
    for (j = 0; j < 4; j++) {
        int32_t k = j + (sec ? 4 : 0);
        if (g[k] > 0 && (live < 0 || dk[k] > 0))
            act++;
    }
    str_cpy(b, sec ? "H5-H8 OUT " : "H1-H4 OUT ", sizeof b);
    str_add_int(b, sizeof b, "", act);
    str_cat(b, sizeof b, "/4");
    pg_head(pg->title, b, act ? T_THEME : T_DIM);
    cv_rect(14, 17, 216, 1, T_RAISE);
    for (j = 0; j < 4; j++) {
        int32_t k = j + (sec ? 4 : 0), x = 18 + j * 54, lv = p127(t->p[P_LN0 + k]);
        int32_t h = lv * 56 / 127, hp = g[k] * 56 / mx, tx = x + 1, ty = base - h, q;
        int32_t on = g[k] > 0 && (live < 0 || dk[k] > 0), fw = 28;
        uint16_t hue = bg_col(88 + (int32_t)k * 18);
        uint16_t col = on ? c : T_MID, bcol = on ? ux_mix(c, hue, 30) : tint_bg(T_MID, 30), lit = tint_text(bcol, 62);
        uint16_t dark = tint_bg(bcol, 62);
        ag_slot(x, 18, 34, 68);
        /* the phase rail: lit marker where this harmonic is now, dim at rest; only while the voice sounds */
        cv_rect(x + 2, 20, 30, 1, surf_tint(T_BG, 55));
        if (on)
            cv_rect(x + 2 + (live >= 0 ? ph[k] : 0) * 26 / 256, 19, 3, 3, T_ACCENT);
        else if (g[k] > 0)
            cv_rect(x + 2, 19, 3, 3, T_DIM);
        if (h) {
            cv_rect(tx + 3, base, fw + 3, 2, surf_tint(T_BG, 42));      /* the shadow on the slot's floor */
            cv_rect(tx + fw, ty - 2, 3, h + 1, dark);                    /* right side in shade */
            cv_rect(tx + fw + 2, ty - 1, 1, h, tint_bg(bcol, 76));
            cv_rect(tx + 3, ty - 3, fw - 1, 1, tint_text(lit, 45));      /* the top face, lit from above-left */
            cv_rect(tx + 2, ty - 2, fw, 1, lit);
            cv_rect(tx + 1, ty - 1, fw, 1, tint_text(bcol, 72));
            for (q = 0; q < 5; q++) {                                    /* the front in five graded bands */
                int32_t a = ty + h * q / 5, e = ty + h * (q + 1) / 5;
                uint16_t bc = ux_mix(bcol, T_TEXT, (4 - q) * 15 + 4);
                if (e > a)
                    cv_rect(tx, a, fw, e - a, bc);
            }
            cv_rect(tx, ty, 1, h, tint_text(lit, 70));                   /* left edge lit */
            cv_rect(tx + fw - 1, ty + 1, 1, h - 1, dark);                /* front right edge in shade */
            cv_rect(tx, ty, fw, 2, hue);                                 /* head cap: the harmonic's own hue */
            cv_rect(tx, ty, fw, 1, tint_text(hue, 55));
        }
        if (hp) {                                                       /* the partial the profile plays now, same scale */
            int32_t my = base - hp;
            cv_rect(tx - 1, my, fw + 5, 1, on ? T_ACCENT : T_DIM);
            cv_rect(tx - 1, my - 1, 1, 3, on ? T_ACCENT : T_DIM);
            cv_rect(tx + fw + 3, my - 1, 1, 3, on ? T_ACCENT : T_DIM);
        }
        lb[1] = (char)('1' + k);
        cv_text(x + 1, 88, &AF_S, lb, lv ? T_TEXT : T_DIM);
        cv_num_r(x + 33, 99, &AF_S, pct127(lv), 0, lv ? T_TEXT : T_DIM, T_SURF);
    }
}

/* (v3.4.17) ONE PAGE DISPATCH FOR TWO ENGINES. ADDITIVE and WHEEL choose their page the same way -- CHARACTER,
 * TONE, else the third -- and their two bodies were the same 62 B of instructions with three other callees
 * (xip_audit: "graph_wheel (62 B), graph_additive (62 B)"). One body, the three pages as arguments: the only
 * thing that changes between them is which three functions the dispatch ends up calling. */
typedef void (*graph_page_fn)(const track_t *t, uint16_t c);
static __attribute__((noinline)) void graph_page3(const track_t *t, uint16_t c, graph_page_fn a, graph_page_fn b,
                                                  graph_page_fn d)
{
    const page_t *pg = cur_page();
    cv_oy = 0;                                       /* (FASE 5/9) the panel's own rows: no being's lift */

    if (pg->id[0] == P_X0)
        a(t, c);
    else if (pg->id[0] == P_E4)
        b(t, c);
    else
        d(t, c);
}
/* WHEEL: the registration's own waveform -- the nine bars' sines at their footages, one cycle across the width,
 * from the gains the block just made (drw_t[].g, LEAK included). It is the sound's shape, not a decorative scope:
 * the 16' contributes one lobe, the 1' eight of them, and a registration with only the sub bar is one slow wave. */
static void wh_wave(const int32_t *g, uint16_t c)
{
    static const uint16_t RQ[9] = {512, 1536, 1024, 2048, 3072, 4096, 5120, 6144, 8192};   /* drw_ratio x 1024 */
    int32_t x, k, sum = 0, prev = 113, cy = 113;
    uint16_t e1 = tint_surf(c, 55), e2 = tint_surf(c, 70);
    for (k = 0; k < 9; k++)
        sum += g[k];
    if (sum <= 0)
        sum = 1;
    for (x = 0; x < 208; x++) {
        uint32_t a = (uint32_t)((uint64_t)x * 0xFFFFFFFFull / 208u);
        int32_t acc = 0, y;
        for (k = 0; k < 9; k++)
            acc += (int32_t)(((int64_t)g[k] * sine_i((uint32_t)(((uint64_t)a * RQ[k]) >> 10))) >> 15);
        y = cy - acc * 3 / sum;
        if (x) {
            cv_line(14 + x - 1, prev, 14 + x, y, e1);                   /* the echo */
            cv_line(14 + x - 1, prev + 1, 14 + x, y + 1, e2);
            cv_line(14 + x - 1, prev, 14 + x, y, c);
        }
        prev = y;
    }
    cv_rect(14, cy, 208, 1, T_GRID);
}
/* P.DCY's decay time in blocks (206 = 0.15 s): one law for TONE and CHAR */
static __attribute__((noinline)) int32_t wh_tau(uint32_t pdec)
{
    return pdec ? (int32_t)(65536u / (65536u - (pdec > 65535u ? 65535u : pdec))) : 206;
}
/* the nine drawbar gains, in Q15, for the pages that draw the registration */
static __attribute__((noinline)) void wh_levels(const track_t *t, int32_t *g)
{
    int32_t k;
    for (k = 0; k < 9; k++)
        g[k] = drw_level(t->p, (uint32_t)k) * 4096;
}
/* one rotor as it turns: a rim, six spokes and a lit blade, at the phase the DSP has for it (drw_t.rph) */
static void wh_rotor(int32_t cx, int32_t cy, int32_t r, uint32_t ph, uint16_t c, int on, int32_t sp)
{
    int32_t i;
    uint16_t rim = on ? tint_surf(c, 55) : T_RAISE;
    uint16_t sp0 = tint_text(c, 40), spn = tint_surf(c, 45), hub = tint_text(c, 30);
    for (i = 0; i < 12; i++)                            /* the rim: twelve points, a quarter of a turn each 3 */
        cv_rect(cx + (int32_t)((int64_t)r * sine_i(ph + (uint32_t)i * 0x10000000u) >> 15),
                cy + (int32_t)((int64_t)r * sine_i(ph + 0x40000000u + (uint32_t)i * 0x10000000u) >> 15), 1, 1,
                rim);
    for (i = 0; i < sp; i++) {                          /* (FASE 2) as many spokes as the rotor's speed: the fast
                                                         * one reads denser than the slow one at a glance */
        uint32_t a = ph + (uint32_t)i * (0xFFFFFFFFu / (uint32_t)sp);
        int32_t ex = cx + (int32_t)((int64_t)r * sine_i(a + 0x40000000u) >> 15);
        int32_t ey = cy + (int32_t)((int64_t)r * sine_i(a) >> 15);
        cv_line(cx, cy, ex, ey, i == 0 ? sp0 : spn);
        if (i == 0)
            cv_rect(ex - 1, ey - 1, 3, 3, on ? T_TEXT : T_RAISE);
    }
    cv_rect(cx - 1, cy - 1, 3, 3, hub);
}
static const char *const WH_FT[9] = {"16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"};
/* a bar meter's scale: the height a gain of v Q15 takes in `full` pixels, through the square root of its
 * amplitude (so the nine quiet bars of FULL still read; the engine's sums are linear, a meter's are not) */
static int32_t wh_hgt(int32_t v, int32_t full)
{
    int32_t r = 0, b = 1 << 13, t;
    if (v <= 0)
        return 0;
    t = (int32_t)(((int64_t)v * full * full) / 32767);    /* the pixel height squared */
    while (b) {
        if ((r + b) * (r + b) <= t)
            r += b;
        b >>= 1;
    }
    return r;
}
/* e^-(k/8) in Q15 (k = 0..31, eight steps a tau): the decay shape, not a straight line pretending to be one */
static const uint16_t WH_EXP8[32] = {
    32767, 28926, 25537, 22546, 19904, 17572, 15513, 13695, 12091, 10675, 9425, 8320, 7346, 6486, 5726, 5056,
    4463, 3940, 3479, 3071, 2711, 2394, 2113, 1866, 1647, 1454, 1284, 1134, 1001, 884, 780, 689 };
/* BARS: the nine drawbars. Each its well, its body with gradient and lit top, its 0..8 digit, its footage,
 * the group the three offsets act on and the percussive strike over the bar it hits; the registration's
 * waveform under them. */
static __attribute__((noinline)) uint32_t wh_adv(int32_t rot)
{
    return fm1_ms * (rot == 2 ? 28700000u : 3436000u);
}
static __attribute__((noinline)) void wh_page_bars(const track_t *t, uint16_t c)
{
    int32_t k, base = 78, x0 = 16, pitch = 24, g[9], hot = ui.hot_t && cur_page()->id[0] == P_E0;
    int32_t pk, plev, clk, rot = (int32_t)((uint32_t)t->p[P_E7] % 3u);
    uint32_t pdec;
    char b[24];
    drw_perc(t->p, &pk, &plev, &pdec, &clk);
    wh_levels(t, g);
    cv_text(14, 5, &AF_S, "DRAWBARS", T_MID);
    cv_text_r(228, 5, &AF_S, N_DRW_REG[(uint32_t)t->p[P_E0] & 15u], T_THEME, T_SURF);
    { uint16_t well = surf_tint( T_BG, 26);
    for (k = 0; k < 9; k++) {
        int32_t x = x0 + k * pitch, lv = g[k] >> 12;
        int32_t h = wh_hgt(g[k], 38), ing = k < 2 ? hot && ui.hot_col == 0u : k < 4 ? hot && ui.hot_col == 1u
                                                : hot && ui.hot_col == 2u;
        uint16_t col = ing ? T_ACCENT : c;
        if (lv)
            h = h < 3 ? 3 : h;
        cv_rrect(x - 4, base - 43, 15, 44, 2, well, T_SURF);   /* the well */
        if (h)
            ag_col(x - 2, base - h, 11, h, col, tint_text(col, 45));          /* body, side lights and top face */
        fmt_int(b, lv);
        cv_text(x - 3, 18, &AF_S, b, lv ? T_TEXT : T_DIM);
        cv_text(x - 3, base + 5, &AF_S, WH_FT[k], T_MID);
        if (pk == k) {                                                             /* the strike: a diamond over its bar,
                                                                                    * its height the level PERC plays */
            int32_t hit = 18 + plev * 12 / 32768;
            cv_rrect(x + 2, 32 - hit, 7, 4, 2, T_ACCENT, T_SURF);
            cv_rect(x + 5, 28 - hit, 1, 4, T_ACCENT);
            if (clk)                                                               /* CLICK's contact burst */
                cv_rect(x + 1, 24, 2, 1, T_TEXT);
            (void)pdec;
        }
    } }
    if (rot) {
        int32_t px = 14 + (int32_t)(wh_adv(rot) >> 24) * 212 / 256;
        cv_rect(px, 35, 1, 44, bg_tint( T_ACCENT, 60));
    }
    wh_wave(g, tint_text(c, 30));
}
static __attribute__((noinline)) void wh_ms_txt(char *b, int32_t ms)
{
    fmt_int(b, ms);
    str_cat(b, 24, "ms");
}
/* TONE: PERC's envelope on a fixed 0.6 s axis, P.DCY, CLICK's burst, DRIVE's transfer curve and the
 * rotor turning at the speed ROTOR names (OFF, SLOW, FAST), with the three positions marked under it. */
static __attribute__((noinline)) void wh_page_tone(const track_t *t, uint16_t c)
{
    int32_t k, x, base = 58, perc = (int32_t)((uint32_t)t->p[P_E4] % 7u), rot = (int32_t)((uint32_t)t->p[P_E7] % 3u);
    int32_t pk, plev, clkv, tau, taup, h0;
    uint32_t pdec;
    char b[24];
    drw_perc(t->p, &pk, &plev, &pdec, &clkv);
    (void)pk;
    tau = wh_tau(pdec);
    taup = tau * 112 / 826;
    h0 = plev * 32 / 32768;
    pg_head("TONE", "", T_THEME);
    cv_text(14, 22, &AF_S, N_DRW_PERC[perc], perc ? T_THEME : T_DIM);
    cv_rect(12, base + 1, 100, 1, T_RAISE);
    if (clkv) {                                     /* CLICK: the contact burst before the decay starts */
        int32_t h = 2 + clkv * 14 / 32768;
        cv_rect(9, base - h, 1, h, T_ACCENT);
        cv_rect(10, base - h / 2, 1, h / 2, tint_surf(T_ACCENT, 55));
    }
    {   /* decay surface: e^(-t/tau) in two bands and a crest */
        uint16_t crest = tint_text(c, 40), surf = tint_surf(c, 38);
        for (x = 12; x < 112; x++) {
            int32_t d = (x - 12) * 826 / 112, e = taup > 0 ? d * 8 / taup : 31, y;
            if (e > 31)
                e = 31;
            y = base - h0 * WH_EXP8[e] / 32768;
            if (base - y > 1)
                cv_rect(x, y + 1, 1, base - y - 1, surf);
            cv_rect(x, y, 1, 1, x == 12 ? T_TEXT : crest);
        }
    }
    wh_ms_txt(b, tau * 726 / 1000);
    cv_text_r(112, 66, &AF_S, b, perc ? T_TEXT : T_DIM, T_SURF);
    {   /* DRIVE: y = 6/(2+g) tanh(g x/2), the curve the voice runs (eng_wheel.c wheel_render) */
        int32_t dx = 122, dy = 38, dw = 52, dh = 28, i;
        int32_t dg = t->p[P_E6] ? 256 + t->p[P_E6] * 6 : 0;
        cv_rect(dx - 3, dy - 3, dw + 6, dh + 6, surf_tint( T_BG, 30));
        cv_rect(dx - 3, dy - 3, dw + 6, 1, T_SURF);
        cv_rect(dx, dy + dh / 2, dw, 1, T_GRID);
        { uint16_t dcol = dg ? c : tint_surf(c, 50);
        for (i = 1; i < dw; i++) {
            int32_t in = (i * 2 - dw) * 256 / dw, y;
            int32_t out = dg ? 6 * 256 * in / (2 * 256 + dg) : in;
            y = dy + dh / 2 - clamp(out, -256, 256) * (dh / 2) / 256;
            cv_rect(dx + i, y, 1, 1, dcol);
        } }
    }
    {   /* the rotor: one dial at the DSP speed, its two named speeds and the three-position track */
        uint32_t ph = rot ? wh_adv(rot) : 0x20000000u;
        cv_text_in(180, 20, 50, &AF_S, "ROTOR", T_MID, T_SURF);
        wh_rotor(205, 50, 18, ph, c, rot != 0, rot == 2 ? 8 : rot == 1 ? 4 : 0);
        cv_text(168, 74, &AF_S, "SLOW", rot == 1 ? T_ACCENT : T_DIM);
        cv_text(201, 74, &AF_S, "FAST", rot == 2 ? T_ACCENT : T_DIM);
        if (rot)
            cv_rect(rot == 2 ? 203 : 170, 84, 22, 2, T_ACCENT);
    }
}
/* CHAR: LEAK (the neighbouring bars bleeding into each one, drawn as side lobes), P.DCY (the percussion's
 * tail, 0.15 s .. 0.6 s, moved by the third character slot) and ROTOR+ (the rotors' speed multiplier). */
static __attribute__((noinline)) void wh_page_char(const track_t *t, uint16_t c)
{
    int32_t k, base = 58, x0 = 16, pitch = 24, leak = xamt(t->p, 0), g[9];
    int32_t pk, plev, clk, tau, ms, ra, lv, i, rot = (int32_t)((uint32_t)t->p[P_E7] % 3u);
    int32_t e;
    uint32_t pdec;
    char b[24];
    drw_perc(t->p, &pk, &plev, &pdec, &clk);
    (void)pk; (void)plev; (void)clk;
    tau = wh_tau(pdec);
    ms = tau * 726 / 1000;
    wh_levels(t, g);
    str_kv(b, sizeof b, "LEAK ", pct_r(leak));
    str_cat(b, sizeof b, "%");
    pg_head("CHAR", b, T_THEME);
    { uint16_t well = surf_tint( T_BG, 20), body = tint_text(c, 45);
      uint16_t lc = tint_surf(c, 55), lcl = tint_text(lc, 55);
    for (k = 0; k < 9; k++) {
        int32_t x = x0 + k * pitch, h = wh_hgt(g[k], 28);
        int32_t prev = g[(k + 8) % 9], next = g[(k + 1) % 9];
        int32_t lobe = leak ? wh_hgt((prev + next) * leak / 420, 28) : 0;
        cv_rect(x - 4, base + 1, 15, 1, T_RAISE);
        cv_rect(x - 4, base - 28, 15, 29, well);
        if (h)
            ag_col(x - 3, base - h, 13, h, c, body);
        if (lobe) {                                     /* the crosstalk: what the neighbours put in this bar */
            for (e = 0; e < 2; e++) {
                int32_t lx = x + (e ? 11 : -7);
                cv_rect(lx, base - lobe, 2, lobe, lc);
                cv_rect(lx, base - lobe, 2, 1, lcl);
            }
        }
        cv_text(x - 3, base + 4, &AF_S, WH_FT[k], T_MID);
    } }
    cv_text(14, 76, &AF_S, "P.DCY", T_MID);
    wh_ms_txt(b, ms);
    cv_text_r(228, 76, &AF_S, b, T_TEXT, T_SURF);
    {   /* P.DCY: how long the percussion rings, the tail on a 0.1..0.6 s axis (drw_perc's pdec) */
        int32_t wd = clamp((ms - 100) * 212 / 500, 0, 212);
        cv_gauge(14, 88, 212, 6, wd, 212, T_RAISE, c);
        cv_rect(14, 97, 212, 1, surf_tint( T_BG, 40));
        for (i = 0; i < 2; i++)
            cv_rect(i ? 226 : 56, 97, 1, 3, T_MID);
    }
    ra = xamt(t->p, 1);
    lv = 1 + ra * 3 / 127;
    cv_text(14, 106, &AF_S, "ROTOR+", T_MID);
    fmt_int(b, lv);
    str_cat(b, sizeof b, "x");
    cv_text(62, 106, &AF_S, b, ra ? T_TEXT : T_DIM);
    for (i = 0; i < 4; i++) {
        int32_t px = 92 + i * 12;
        cv_rrect(px - 1, 105, 11, 10, 2, surf_tint( T_BG, 26), T_SURF);
        if (i < lv)
            ag_col(px, 107, 9, 6, c, tint_text(c, 55));
        else
            cv_rect(px, 107, 9, 6, T_RAISE);
    }
    if (rot)
        wh_rotor(205, 108, 9, wh_adv(rot), c, 1, rot == 2 ? 8 : 4);
}
/* The FM charts' parts: an operator box 21 x 17 (rows 23 px apart, columns 24), junction dots, Manhattan routes */
#define FM_BH 17
static void fm_dot(int32_t x, int32_t y, uint16_t c) { cv_rect(x - 1, y - 1, 3, 3, c); }
/* a Manhattan route, 1 px: down from (x0, y0) to the jog row jy, across to x1, down to y1 */
static __attribute__((noinline)) void fm_route(int32_t x0, int32_t y0, int32_t x1, int32_t jy, int32_t y1, uint16_t c)
{
    cv_rect(x0, y0, 1, jy - y0, c);
    cv_rect(x0 < x1 ? x0 : x1, jy, (x0 < x1 ? x1 - x0 : x0 - x1) + 1, 1, c);
    cv_rect(x1, jy, 1, y1 - jy, c);
}
/* a feedback loop on the operator box at (x, y): out of its side, up, back in on top with an arrow. The tap and the
 * riser sit in the box's free column -- past the 2 px shadow it projects, which ends at x + 12 -- so the loop leaves
 * a clean edge instead of being drawn over the box's own pixels. `side`: +1 the right (default), -1 the left, for an
 * operator with a box in this row to its right (24 px pitch: the gap on the left is the one left free). */
static __attribute__((noinline)) void fm_loop(int32_t x, int32_t y, uint16_t c, int32_t side)
{
    int32_t e = x + side * 13;
    cv_rect(e, y - 4, 1, 10, c);
    cv_rect(side > 0 ? x : e, y - 4, 14, 1, c);
    cv_rect(x, y - 4, 1, 4, c);
    cv_line(x - 2, y - 3, x - 1, y - 2, c); cv_line(x + 2, y - 3, x + 1, y - 2, c);
}
/* the output bus under the carriers (the leftmost at cl, the rightmost at cr) at y bus, an arrow out on the right */
static __attribute__((noinline)) void fm_bus(int32_t cl, int32_t cr, int32_t bus)
{
    int32_t k;
    cv_rect(cl, bus, cr + 24 - cl, 1, T_MID);
    for (k = 0; k < 2; k++)
        cv_line(cr + 20, bus + (k ? 3 : -3), cr + 23, bus, T_MID);
}

#ifndef FM6_CHART_HOOK
#define FM6_CHART_HOOK(kind, a, b) ((void)0)   /* ui_render.c (host tests): the chart's parts one by one (its lint) */
#endif
enum { FMH_BOX, FMH_ROUTE, FMH_CAR, FMH_BUS, FMH_FB, FMH_LABEL, FMH_END };
/* FM6's 32 algorithms as charts. FM6_CELL: per operator 1..6 its cell, the column in 24 px steps (bits 0..2) and
 * the row above the output bus (bits 4..5; row 0 = the carriers). The routes, the carriers and the feedback
 * operator are fm6_core.c's FM6_ALG itself (fm6_routes, fm6_car_ops, fm6_fb_op). ui_test.c checks the cells
 * against them (a modulator one row above what it modulates, the carriers on the bottom row and only they, one
 * operator per cell) and the routes against the 32 algorithms written out; ui_render.c lints every chart as drawn
 * (no route through a box or touching another route, no two boxes overlapping, all inside the panel). The cells:
 * a search for the fewest and shortest bends, the operators numbered left to right. */
static const uint8_t FM6_CELL[32][6] = {
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x31}, {0x00, 0x10, 0x02, 0x12, 0x22, 0x32}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x21},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x21}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12},
    {0x00, 0x10, 0x01, 0x11, 0x12, 0x22}, {0x00, 0x10, 0x01, 0x12, 0x11, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x13, 0x23},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x03, 0x12, 0x13, 0x14},
    {0x00, 0x10, 0x02, 0x11, 0x12, 0x13}, {0x00, 0x10, 0x01, 0x11, 0x20, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x21, 0x22},
    {0x01, 0x10, 0x11, 0x21, 0x12, 0x22}, {0x01, 0x12, 0x10, 0x20, 0x11, 0x21}, {0x01, 0x10, 0x12, 0x11, 0x21, 0x31},
    {0x00, 0x10, 0x20, 0x01, 0x02, 0x11}, {0x00, 0x01, 0x10, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x10, 0x02, 0x03, 0x12},
    {0x00, 0x10, 0x01, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x11, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x13},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x13}, {0x00, 0x01, 0x11, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x11, 0x03, 0x13, 0x14},
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x02}, {0x00, 0x01, 0x02, 0x12, 0x03, 0x13}, {0x00, 0x01, 0x02, 0x12, 0x22, 0x03},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x14}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x05}};
/* algorithm a's routes: m[i] bit j: operator j + 1 modulates operator i + 1. FM6_ALG runs the operators sixth
 * first, each reading a bus (or none) and writing one (or adding to it): who wrote a bus modulates its reader */
static void fm6_routes(uint32_t a, uint8_t *m)
{
    const uint8_t *f = FM6_ALG[a & 31u];
    uint8_t bus[4] = {0, 0, 0, 0};
    uint32_t k;
    for (k = 0; k < 6u; k++) {
        uint32_t op = 5u - k, in = (f[k] >> 4) & 3u, o = f[k] & 3u;
        m[op] = in ? bus[in] : 0u;
        bus[o] = (uint8_t)(((f[k] & FM6_OADD) ? bus[o] : 0u) | 1u << op);
    }
}
/* the operator with feedback in algorithm a (0..5: operator 1..6) */
static uint32_t fm6_fb_op(uint32_t a)
{
    uint32_t k;
    for (k = 0; k < 5u && (FM6_ALG[a & 31u][5u - k] & 0xC0u) != 0xC0u; k++)
        ;
    return k;
}
/* the carriers of algorithm a: bit k operator k + 1 (fm6_carriers counts the sixth first) */
static uint32_t fm6_car_ops(uint32_t a)
{
    uint32_t c = fm6_carriers(a), r = 0, k;
    for (k = 0; k < 6u; k++)
        r |= (c >> (5u - k) & 1u) << k;
    return r;
}
/* the algorithm FM6 plays on track t (0..31): ALG, or the patch's at PAT */
static uint32_t fm6_alg_of(const track_t *t)
{
    return t->p[P_E0] >= 1 && t->p[P_E0] <= 32 ? (uint32_t)t->p[P_E0] - 1u : fm6_patch[trk_index(t)][FP_ALG] & 31u;
}
/* FM6's EDIT pages: the algorithm, drawn as graph_fm draws DIGITAL's, "ALG 05" top left. Carriers THEME with INK
 * numerals, modulators RAISE with THEME ones; an operator at output level 0: a DIM numeral (a carrier on RAISE).
 * Routes THEME, the feedback loop MID (DIM at feedback 0), the output bus MID. The knob just turned in ACCENT:
 * ALG and PTCH the label, FB the loop, MLVL the routes, MRAT MEG VMOD the modulators, DTUN the carriers. */
/* (FASE 3/3) FM6 > CHAR: the test sine through the engine's own CHARACTER chain (eng_fm6.c fm6_render):
 * TONE is a one-pole high shelf (xamt 0) and FOLD a soft-clipped wavefolder (xamt 1), both after the voice
 * amplitude and neutral at 0. The ghost is the untouched sine; the bright line is TONE and FOLD applied.
 * The rolling state is local to the paint: this is a transfer picture, not audio. */
typedef struct { int32_t lp, ta, fa; } fm6ch_t;
static int32_t fm6_ch_samp(const void *cc, int32_t i)
{
    fm6ch_t *q = (fm6ch_t *)cc;
    int32_t y = sine_i((uint32_t)i * 39768236u), o = y;
    if (q->ta) {
        q->lp += (y - q->lp) >> 6;
        o = soft_knee(y + (((y - q->lp) * q->ta) >> 8), 30000);
    }
    if (q->fa)
        o = softclip((o * (4096 + q->fa * 24)) >> 12);
    return o;
}
static void graph_fm6_char(const track_t *t, uint16_t c)
{
    fm6ch_t a = {0, xamt(t->p, 0), xamt(t->p, 1)}, g = {0, 0, 0};
    int32_t x0 = PANEL_X0 + 2, w = 216;
    pg_head("CHAR", "TONE / FOLD", T_MID);
    cv_rect(x0, 60, w, 1, bg_tint( T_TEXT, 24));
    gw_plot(fm6_ch_samp, &a, fm6_ch_samp, &g, x0, w - 1, 60, 32, 60, c, surf_tint( c, 42),
            surf_tint( T_TEXT, 45));
}
static __attribute__((noinline)) void graph_fm6(const track_t *t, uint16_t c, uint32_t sel)   /* sel < 6: the operator picked (ui_fm6op.c) */
{
    if (sel >= 6u && cur_page()->id[0] == P_X0) {
        graph_fm6_char(t, c);
        return;
    }
    uint32_t alg = fm6_alg_of(t), k, j, car = fm6_car_ops(alg), top = 0, hi = 0, fbop = fm6_fb_op(alg), hotset = 0;
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    const uint8_t *pt = fm6_patch[trk_index(t)];
    int32_t x[6], y[6], bus, cl = 240, cr = 0, fb = clamp(pt[FP_FB] + t->p[P_E1], 0, 7);
    uint8_t m[6], fan[6] = {0, 0, 0, 0, 0, 0};
    uint16_t rc = hot == P_E2 ? T_ACCENT : c;
    char b[11] = {'A', 'L', 'G', ' ', (char)('0' + (alg + 1u) / 10u), (char)('0' + (alg + 1u) % 10u), 0};
    if (!t->p[P_E0])                                 /* (0.6.46) ALG on PAT: the patch's number, and that it is the patch's */
        str_cpy(b + 6, " PAT", 5);
    if (hot == P_E3 || hot == P_E4 || hot == P_E5)
        hotset = 63u & ~car;
    else if (hot == P_E6)
        hotset = car;
    fm6_routes(alg, m);
    for (k = 0; k < 6u; k++) {
        uint32_t col = FM6_CELL[alg][k] & 7u, row = FM6_CELL[alg][k] >> 4;
        hi = col > hi ? col : hi;
        top = row > top ? row : top;
        for (j = 0; j < 6u; j++)
            fan[j] += (uint8_t)(m[k] >> j & 1u);
    }
    bus = 50 + (27 + 23 * (int32_t)top) / 2;         /* the chart centred on the 100 px scale */
    for (k = 0; k < 6u; k++) {
        x[k] = 120 + (int32_t)(FM6_CELL[alg][k] & 7u) * 24 - (int32_t)hi * 12;
        y[k] = bus - 6 - FM_BH - 23 * (int32_t)(FM6_CELL[alg][k] >> 4);
        if (car >> k & 1u) { cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 9u; k++)                          /* (1.7) the chart's reticle: a 16-bit grid, 24 px steps */
        cv_rect(24 + (int32_t)k * 23, 20, 1, 82, T_GRID);
    cv_rect(PANEL_X0, 20, PANEL_W, 1, T_LINE);

    for (k = 0; k < 6u; k++) {                       /* into k: its sources down to its jog row, across, down */
        for (j = 0; j < 6u; j++)
            if (m[k] >> j & 1u) {
                FM6_CHART_HOOK(FMH_ROUTE, j, k);
                /* (FASE 2/3) the band between two rows is four rows, and the lint keeps a pixel between a part and a
                 * box it does not serve. The jog goes at y - 3 (leaving the 2 px shadow of the row above its own
                 * row); the dot where the wires branch or meet, 3 x 3, goes one row lower so its top row clears
                 * that shadow -- its bottom row lands on its own box's ring, which is the box it is for. */
                fm_route(x[j], y[j] + FM_BH + 2, x[k], y[k] - 3, y[k], rc);
                if (fan[j] > 1u) fm_dot(x[j], y[k] - 3, rc);          /* one operator modulating several */
                if (m[k] & (m[k] - 1u)) fm_dot(x[k], y[k] - 2, rc);   /* several modulating one */
            }
        if (car >> k & 1u) {
            FM6_CHART_HOOK(FMH_CAR, k, 0);
            cv_rect(x[k], y[k] + FM_BH + 2, 1, bus - y[k] - FM_BH - 2, T_MID);
            if (x[k] != cl) fm_dot(x[k], bus, T_MID);
        }
    }
    FM6_CHART_HOOK(FMH_BUS, 0, 0);
    fm_bus(cl, cr, bus);
    FM6_CHART_HOOK(FMH_FB, fbop, 0);
    {   /* (FASE 2/3) the loop's side: the right unless a box -- its 2 px shadow included, and a pixel of room, as
         * the lint keeps -- is in the way of the rectangle it needs (x +- 13, four rows above the box and six
         * below its top), then the left. The pitch leaves only the gap on one side free */
        int32_t sd, use = 1, ok;
        for (sd = 1; sd >= -1; sd -= 2) {
            int32_t lx0 = x[fbop] + (sd > 0 ? 0 : sd * 13), lx1 = x[fbop] + (sd > 0 ? sd * 13 : 0);
            uint32_t m2;
            if (lx0 > x[fbop] - 2) lx0 = x[fbop] - 2;                       /* the arrow heads, either side */
            if (lx1 < x[fbop] + 2) lx1 = x[fbop] + 2;
            ok = 1;
            for (m2 = 0; m2 < 6u && ok; m2++)
                if (m2 != fbop && lx0 - 1 <= x[m2] + 12 && x[m2] - 10 <= lx1 + 1 &&
                    y[fbop] - 5 <= y[m2] + 18 && y[m2] <= y[fbop] + 6)
                    ok = 0;
            if (ok) { use = sd; break; }
        }
        fm_loop(x[fbop], y[fbop], hot == P_E1 ? T_ACCENT : fb ? T_MID : T_DIM, use);
    }
    for (k = 0; k < 6u; k++) {
        uint32_t on = pt[(5u - k) * FP_OP + FP_OL] != 0, fill_c = (car >> k & 1u) && on;
        uint16_t f = hotset >> k & 1u ? T_ACCENT : c, fill = k == sel ? T_ACCENT : fill_c ? f : T_RAISE;
        char n[2] = {(char)('1' + k), 0};
        FM6_CHART_HOOK(FMH_BOX, k, 0);
        cv_shadow(x[k] - 10, y[k], 21, FM_BH, 2, fill);
        gw_bevel(x[k] - 10, y[k], 21, FM_BH, fill, tint_text(fill, 40), tint_bg(fill, 42));
        {   /* (FASE 3/3) the operator's output level (patch FP_OL, 0..99): a 2 px bar inside its left rim */
            int32_t lv = pt[(5u - k) * FP_OP + FP_OL], h = lv * 12 / 99;
            cv_rect(x[k] - 8, y[k] + FM_BH - 3 - (h > 0 ? h : 1), 2, h > 0 ? h : 1,
                    fill_c || k == sel ? T_INK : on ? T_TEXT : T_DIM);
        }
        GFX_HOOK_ALIGN(x[k] - 10, y[k], x[k] + 11, y[k] + FM_BH, AL_HV, "FM6 operator number in its box");
        cv_text_in(x[k] - 10, y[k] + CAP_IN(S, FM_BH), 21, &AF_S, n, fill_c || k == sel ? T_INK : on ? f : T_DIM, fill);
    }
    FM6_CHART_HOOK(FMH_LABEL, 0, 0);
    cv_text(10, 4 - GOY, &AF_S, b, hot == P_E0 || hot == P_E7 ? T_ACCENT : T_MID);
    if (sel < 6u) {                                  /* the operator picked: "OP3 x1.50" */
        char fq[16] = {'O', 'P', (char)('1' + sel), ' ', 0};
        fop_freq(pt + (5u - sel) * FP_OP, fq + 4);
        cv_text_r(228, 4 - GOY, &AF_S, fq, T_TEXT, T_SURF);
    } else if (fm6_bank_slot(fm6_slot[trk_index(t)]) >= 0) {   /* (0.6.11) SLOT B1..B32: the bank voice's name */
        char nm[11];
        for (k = 0; k < 10u; k++)
            nm[k] = (char)pt[FP_NAME + k];
        for (nm[10] = 0; k && nm[k - 1] == ' '; k--)
            nm[k - 1] = 0;
        cv_text_r(228, 4 - GOY, &AF_S, nm, T_TEXT, T_SURF);
    }
    if (cur_page()->id[0] == P_E0 || cur_page()->id[0] == P_E4) {
        /* (AUDITORIA EDIT 2026-12-18) las cuatro tarjetas de EDIT 1/2: una barra bajo cada una. */
        for (k = 0; k < 4u; k++) {
            int16_t *vp = 0;
            const param_desc_t *d = page_desc(cur_page(), k, &vp);
            int32_t v, w;
            if (!d || !vp || d->max <= d->min)
                continue;
            v = clamp(*vp, d->min, d->max);
            w = (v - d->min) * 42 / (d->max - d->min);
            cv_rect(PANEL_X0 + (int32_t)k * 59, 106, 42, 2, T_RAISE);
            if (w > 0)
                cv_rect(PANEL_X0 + (int32_t)k * 59, 106, w, 2, T_ACCENT);
        }
    }
    FM6_CHART_HOOK(FMH_END, alg, 0);
}

/* OP ENV (ui_fm6op.c): the picked operator's envelope as the patch has it: from L4 to L1 at R1, L2 at R2, L3 at R3, held
 * there while the key is down (a RAISE mark where it is let go), back to L4 at R4. A stage's width grows as its rate
 * falls (4..48 px: 99 is a step, 0 the longest), the levels 0..99 linearly (dB). The curve THEME, the stage KNOB 3 / 4
 * edit (STAGE) ACCENT with a dot at its target; "OP3" top left, the stage's rate and level top right */
/* (v2.3.5) THE OPERATOR'S ENVELOPE, IN THE SAME DEPTH. OP ENV was the last EDIT page that draws a CURVE and had no
 * stack: five segments, one 2 px polyline, flat. The same six points are drawn four times now -- each layer flatter
 * about the baseline, lifted, and darker -- the geometry and the ramp MORPH, TILT and the filter response use, so the
 * page reads as one instrument with the rest. The stage picked stays on the front line (the accent), where it was. */
static void fm6env_pass(const int32_t *x, const int32_t *y, int32_t bot, int32_t sy, int32_t dy, int32_t th, uint16_t ink)
{
    int32_t k;
    for (k = 0; k < 5; k++) {
        int32_t ya = bot + dy - (bot - y[k]) * sy / 1000;
        int32_t yb = bot + dy - (bot - y[k + 1]) * sy / 1000;
        cv_line_t(x[k], ya, x[k + 1], yb, ink, th);
    }
}
static __attribute__((noinline)) void graph_fm6env(const track_t *t, uint16_t c)
{
    static const char *const STG[4] = {"ATK", "DEC", "SUS", "REL"};
    const uint8_t *op = fop_bytes((uint32_t)(t - trk));
    int32_t top = 24, bot = 88, x[6], y[6], k;
    uint32_t sg = fop_stg & 3u;
    char b[24] = {'O', 'P', (char)('1' + fop_op % 6u), 0};
#define FEGY(l) (bot - (int32_t)(l) * (bot - top) / 99)
#define FEGW(r) (12 + (99 - (int32_t)(r)) * (99 - (int32_t)(r)) * 36 / 9801)   /* (FASE 1/3) THE STAGE\
 * KEEPS A LEGIBLE WIDTH, as ENV's attack does: at RATE 99 the knee was 4 px, so the stage, its level\
 * change and its own shadow fell in the same four columns and the picture read as a vertical edge.\
 * 12 px is the narrowest a stage can be and still be seen as a stage; the curve still reaches the same\
 * levels at the same rates, only the sketch's floor changed. */
    x[0] = 12;
    y[0] = FEGY(op[FP_L1 + 3]);
    for (k = 0; k < 3; k++) {
        x[k + 1] = x[k] + FEGW(op[FP_R1 + k]);
        y[k + 1] = FEGY(op[FP_L1 + k]);
    }
    x[5] = 228;
    x[4] = x[5] - FEGW(op[FP_R1 + 3]);
    y[4] = y[3];
    y[5] = y[0];
    for (k = 1; k < 4; k++)                          /* (1.7) the level guides, a quarter of the scale each */
        cv_rect(PANEL_X0, top + k * (bot - top) / 4, PANEL_W, 1, T_GRID);
    panel_rule(bot + 2, T_RAISE);
    cv_rect(x[4], top, 1, bot - top + 1, T_RAISE);   /* the key let go */
    {
        int32_t sl;
        for (sl = 3; sl >= 1; sl--)
            fm6env_pass(x, y, bot, 1000 - sl * 80, -sl * 4, 1, qz_back_ink(c, 1000 - sl * 80));
        for (k = 0; k < 5; k++)                      /* (3: the hold, no stage of its own) */
            cv_line_t(x[k], y[k], x[k + 1], y[k + 1], k != 3 && (uint32_t)(k < 3 ? k : 3) == sg ? T_ACCENT : c, 2);
    }
    k = sg < 3u ? (int32_t)sg + 1 : 5;
    fm_dot(x[k], y[k], T_ACCENT);
#undef FEGY
#undef FEGW
    cv_text(10, 4 - GOY, &AF_S, b, T_MID);
    str_cpy(b, STG[sg], sizeof b);
    str_add_int(b, sizeof b, "  R ", op[FP_R1 + sg]);
    str_add_int(b, sizeof b, "  L ", op[FP_L1 + sg]);
    cv_text_r(228, 4 - GOY, &AF_S, b, T_TEXT, T_SURF);
}

#if FELUCCA_FM4
/* DIGITAL's eight algorithms as FM charts, read from src/eng_digital.c's switch (alg) (ui_test.c checks
 * these tables against it). FM_CELL: per operator 1..4 its grid cell, the column in 24 px steps (bits 0..2)
 * and the row above the output bus (bits 4..5; row 0 = the carriers). FM_MOD: per destination operator d a
 * nibble at bit 4 d of the operators modulating it (bit k = operator k + 1). Operator 4 feeds itself (FB). */
static const uint8_t FM_CELL[8][4] = {
    {0x00, 0x10, 0x20, 0x30}, {0x01, 0x11, 0x20, 0x22}, {0x01, 0x10, 0x20, 0x12}, {0x01, 0x12, 0x10, 0x20},
    {0x00, 0x10, 0x02, 0x12}, {0x00, 0x02, 0x04, 0x12}, {0x00, 0x02, 0x04, 0x14}, {0x00, 0x02, 0x04, 0x06}};
static const uint16_t FM_MOD[8] = {0x0842, 0x00C2, 0x004A, 0x0806, 0x0802, 0x0888, 0x0800, 0x0000};
/* Modulators above what they modulate, the carriers on the bottom row over the output bus (an arrow out).
 * Carriers THEME with INK numerals, modulators RAISE with THEME ones; an operator at LEVEL 0: DIM numeral.
 * Routes by IDX: DIM at 0, MID, THEME from 64; op 4's feedback loop MID (DIM at FB 0). The knob just turned
 * (an operator's ratio or level, IDX, FB): ACCENT. Junction dots where routes split or merge. */
static __attribute__((noinline)) void graph_fm(const track_t *t, uint16_t c)
{
    uint32_t alg = (uint32_t)t->p[P_E0] & 7u, k, j, mods = FM_MOD[alg], car = 0, hop = 9;
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    int32_t x[4], y[4], lo = 7, hi = 0, top = 0, bus, cl = 240, cr = 0, idx = t->p[P_E4];
    uint16_t ec = hot == P_E4 ? T_ACCENT : !idx ? T_DIM : idx < 64 ? T_MID : c;
    if (hot >= P_E1 && hot <= P_E3) hop = hot - P_E1 + 1u;
    else if (hot >= P_FM1_ATK && hot < P_E0) hop = (hot - P_FM1_ATK) / 5u;
    for (k = 0; k < 4u; k++) {
        int32_t col = FM_CELL[alg][k] & 7, row = FM_CELL[alg][k] >> 4;
        lo = col < lo ? col : lo; hi = col > hi ? col : hi; top = row > top ? row : top;
    }
    bus = 50 + (27 + 23 * top) / 2;                  /* the chart centred on the 100 px scale */
    for (k = 0; k < 4u; k++) {
        x[k] = 120 + (FM_CELL[alg][k] & 7) * 24 - (lo + hi) * 12;
        y[k] = bus - 6 - FM_BH - 23 * (FM_CELL[alg][k] >> 4);
        if (FM_CELL[alg][k] < 0x10) { car |= 1u << k; cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 4u; k++) {                       /* into k: sources down to its jog row, across, down */
        uint32_t m = (mods >> (4u * k)) & 15u;
        for (j = 0; j < 4u; j++) if (m >> j & 1u) {
            uint32_t fan = mods & (0x1111u << j);
            /* (v2.3.16) the same geometry as FM6's chart: the wire leaves below the box's 2 px shadow, the jog
             * runs in the free row and the dot where they meet sits one row under it */
            fm_route(x[j], y[j] + FM_BH + 2, x[k], y[k] - 3, y[k], ec);
            if (fan & (fan - 1u)) fm_dot(x[j], y[k] - 3, ec);   /* one operator modulating several */
        }
        if (m & (m - 1u)) fm_dot(x[k], y[k] - 2, ec);           /* several modulating one */
        if (car >> k & 1u) {
            cv_rect(x[k], y[k] + FM_BH + 2, 1, bus - y[k] - FM_BH - 2, T_MID);
            if (x[k] != cl) fm_dot(x[k], bus, T_MID);
        }
    }
    fm_bus(cl, cr, bus);                             /* the output bus and its arrow */
    fm_loop(x[3], y[3], hot == P_E6 ? T_ACCENT : t->p[P_E6] ? T_MID : T_DIM, 1);   /* op 4's feedback, the right side */
    for (k = 0; k < 4u; k++) {
        char b[2] = {(char)('1' + k), 0};
        uint32_t on = t->p[P_FM1_LEVEL + k * 5u] != 0, fill_c = (car >> k & 1u) && on;
        uint16_t f = k == hop ? T_ACCENT : c, fill = fill_c ? f : T_RAISE;
        cv_shadow(x[k] - 10, y[k], 21, FM_BH, 3, fill);
        GFX_HOOK_ALIGN(x[k] - 10, y[k], x[k] + 11, y[k] + FM_BH, AL_HV, "DIGITAL operator number in its box");
        cv_pill(x[k] - 10, y[k], 21, FM_BH, 3, &AF_S, b, CAP_IN(S, FM_BH),
                fill_c ? T_INK : on ? f : T_DIM, fill, T_SURF);
    }
}
#endif
/* Save-bank validity is expensive (CRC/import). Refresh it once per redraw or
 * twice per second, rather than parsing four projects on every UI frame. */
static char graph_pname[4][13];                       /* .. and the slots' names ("" none) */
static uint32_t graph_pname_sig;
static uint16_t graph_pname_mask;                     /* one bit a slot: it holds a project */
static uint32_t graph_pname_ms;
static uint8_t graph_pname_ready;
/* (v3.5.13) THE BANK'S NAMES ARE READ IN THE LOOP, NOT INSIDE THE RENDER. graph_project_used() used to call
 * project_name() from the middle of draw_graph: project_name() is proj_import() on the slot, i.e. a read of the SPI
 * NOR through the driver, which turns XIP off and on again INSIDE the frame. That is the one place where the screen's
 * own code could fault with the image gone -- and it is the page whose capture says PAGE 68 (PROJECT, graph SLOTS):
 * a fault there is reported at the caller's address in draw_graph, which is what case A looks like. It also wrote
 * proj_scratch under whatever a save in flight held there, which is the shared-buffer half of the same defect. The
 * read moved out here: one caller, in the main loop's step before ui_draw(), never from a drawing function. */
static void graph_bank_refresh(void)
{
    static uint8_t name_was_busy;
    uint32_t i;
    uint16_t mask = 0, busy = (uint16_t)busy_save();
    /* (v3.5.19) A FORCED FRAME IS NOT A REASON TO READ THE FLASH. The condition was `ready && !ui.force && age <
     * 500 ms`, and ui.force is set by every detent, every button and every preset load: while an encoder turned, this
     * re-read four projects through the SPI driver -- which turns XIP off and on -- several times a frame. That is a
     * stall of the whole core in the middle of the loop, and it lands exactly when the owner is playing. The names
     * only change when a save writes them, so the cache is refreshed by the save instead: while one is in flight the
     * cache is the truth, and the first frame after it ends re-reads once. A 500 ms age still covers a slot written
     * by any other path. */
    if (busy) {                                        /* the slots are being written: the cache is the truth */
        name_was_busy = 1;
        return;
    }
    if (graph_pname_ready && !name_was_busy && fm1_ms - graph_pname_ms < 500u)
        return;
    name_was_busy = 0;
    for (i = 0; i < 4u; i++) {
        graph_pname[i][0] = 0;
        mask |= (uint16_t)((project_name(i, graph_pname[i]) != 0) << i);
    }
    graph_pname_mask = mask;
    graph_pname_sig = fnv(2166136261u, graph_pname, sizeof graph_pname);
    graph_pname_ms = fm1_ms;
    graph_pname_ready = 1;
}
/* the first use of a run fills the cache from the loop's own call (main.c) before the first frame; a caller that
 * gets there first (a host harness that draws without the loop) reads it once here and never again, because after
 * that the ready flag is set and the 500 ms loop refresh owns it. */
static int graph_project_used(uint32_t slot)
{
    if (!graph_pname_ready)
        graph_bank_refresh();
    return (graph_pname_mask >> (slot & 3u)) & 1u;
}
static const char *graph_project_name(uint32_t slot)  /* (after graph_project_used) */
{
    return graph_pname[slot & 3u];
}

/* MENU > LARGE's strip under the tall cards (ui.c LK_TALL): HOME's scope, ENV's ADSR, LFO's wave, PATTERN's steps,
 * MIXER's tracks drawn small; on the other pages the page's title and number (their charts need the whole panel) */
enum { SK_NONE, SK_SCOPE, SK_ADSR, SK_LFO, SK_STEPS, SK_TRK, SK_TITLE };
static uint32_t strip_kind(void)
{
    uint32_t g;
    if (large_kind() != LK_TALL)
        return SK_NONE;
    if (ui.home)
        return SK_SCOPE;
    g = cur_page()->graph;
    return g == GR_ADSR ? SK_ADSR : g == GR_LFO ? SK_LFO : g == GR_STEPS ? SK_STEPS : g == GR_TRK ? SK_TRK : SK_TITLE;
}
/* the page's title and its number in its family ("ENV DEST 2/2", EDIT: the engine's "OSC 1/2"); the piano roll: its
 * scale ("C MIN"); ti holds 20 (the footer, the strip) */
static void page_title(char *ti)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i, n = 0, k = 0;
    const char *pt = pg->scope == SC_ENGINE ? e->page_title[pg->id[0] == P_E0 ? 0u : pg->id[0] == P_X0 ? 2u : 1u] : 0;   /* EDIT: the engine's */
    if (pg->fam == FAM_FX && !page_over) {              /* (0.6.24) FX: the page within its section */
        uint32_t h = ui.page;
        while (h > 0u && !fx_head(h))
            h--;
        for (i = h; i < NPAGES && PAGES[i].fam == FAM_FX && (i == h || !fx_head(i)); i++)
            if (page_visible(i)) {
                n++;
                if (i == ui.page)
                    k = n;
            }
        pt = str_eq(PAGES[h].title, "FX") ? pg->title : PAGES[h].title;   /* (the section's name: "DLY 2/2", "SLICER
                                                         * 4/4"; 0.6.81: TRACK's its pages' own, "AUTO PAN 3/3" was
                                                         * "FX 3/3") */
    } else
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == pg->fam && page_visible(i)) {
            n++;
            if (i == ui.page)
                k = n;
        }
    /* the callers pass `char ti[20]`; `sizeof ti` inside this function is the pointer's size (4 on the AC791N,
     * 8 on the host), so "MASTER EQ" + " 1/2" lost its separator and slash and read "MASTER EQ12" */
    str_cpy(ti, pt ? pt : grid_on() ? "GRID" : pg->title, 20u);
    if (n > 1) {
        str_add_int(ti, 20u, " ", (int32_t)k);
        str_add_int(ti, 20u, "/", (int32_t)n);
    }
    if (pg->graph == GR_ROLL && !drum_track(t)) {  /* the piano roll: its tinted rows' scale ("C MIN") */
        str_cpy(ti, N_NOTE[(uint32_t)t->p[P_ROOT] % 12u], 4);
        str_cpy(ti + str_len(ti), " ", 4);
        str_cpy(ti + str_len(ti), N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)(sizeof N_SCALE / sizeof N_SCALE[0]) - 1)], 8);
    }
}
/* the strip's title: L centred (M when L lacks a glyph or is too wide) */
/* the thermal ramp (GAMMA / WRAITH / JIANT): a value 0..256 as heat:
 * - GAMMA: Cherenkov blue -> violet -> furnace crimson -> Bakelite orange -> amber-gold -> yellow -> core white
 * - WRAITH: Void indigo -> ultraviolet -> specimen crimson -> rose plasma -> peach -> spectral mint -> core white
 * - JIANT: cyan (cold) .. blue .. violet .. red .. orange .. yellow .. white */
static uint16_t heat_col(int32_t v)
{
    /* (v3.4.13) ONE RAMP, THE CAMERA'S, IN EVERY PALETTE: violet, red, orange, gold, white. It used to be two
     * ramps -- the palette's own tokens for thirteen themes and a table for THERMAL -- which meant the same graph
     * read amber in AMBER and thermal in THERMAL, and a theme whose accent was plain had a heat with no range at
     * all. The stops are built once per palette in palette_set (gfx.c, ux.heat): GREY and MONO get one neutral
     * line there, a light page gets the ramp mixed toward its ink, and this function is just the interpolation.
     * It is asked for a colour 1 260 times a frame, so nothing moves here that can be done once. */
    int32_t k;
    v = p256(v);
    k = v * 6 / 257;
    return ux_mix(ux.heat[k], ux.heat[k + 1], (v * 6 - k * 256) * 100 / 256);
}

/* DRUM (DRUM-X): the eight sounds as columns, each as high and as hot as its hit now (a muted one crossed); the MORPH
 * A .. B above. sel: the sound edited (EDIT > SOUND), its name in the theme colour; -1 none */
static __attribute__((noinline)) void graph_title(void)
{
    char ti[20];
    const aafont_t *f = &AF_L;
    int32_t y;
    page_title(ti);
    if (!large_face_has(ti) || text_w(f, ti) > 220)
        f = &AF_M;
    y = f == &AF_L ? CAP_IN(L, LG_H_GRAPH) : CAP_IN(M, LG_H_GRAPH);
    GFX_HOOK_ALIGN(0, 0, 240, LG_H_GRAPH, AL_HV, "large strip title centred");
    cv_text_in(0, y, 240, f, ti, T_THEME, T_SURF);
}

/* (0.6.52) SEQ > FUGUE: the steps (their notes as heat) with the sequencer's playhead, then a lane each for heads 2..4:
 * where it is, its RATE DIR INTERVAL; the head edited lit */
static __attribute__((noinline)) void graph_fugue (const track_t *t, uint16_t gc) {
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i, k, ti = song.sel;
    int32_t w = PANEL_W / (int32_t)len, x0 = PANEL_X0 + (PANEL_W - w * (int32_t)len) / 2;
    if (w < 2) w = 2;
    for (i = 0; i < len; i++) {
        const step_t *st = &seq_steps(t)[i];
        int on = step_on(st);
        cv_rect(x0 + (int32_t)i * w, on ? 4 : 14, w - (w > 3 ? 1 : 0), on ? 14 : 4, on ? step_heat(st, st->flags & SF_ACCENT, ACC) : T_RAISE);
        if (song.playing && i == seq_src(t, t->seq_idx)) cv_rect(x0 + (int32_t)i * w, 20, w, 2, T_TEXT);
    }
    for (k = 0; k < FG_HEADS; k++) {
        const fg_set_t *f = &fg_set[ti][k];
        const fg_head_t *h = &fg_head[ti][k];
        int32_t y = 28 + (int32_t)k * 23;
        uint16_t c = f->rate ? heat_col(70u + k * 60u) : T_DIM;
        char b[24] = {(char)('2' + k), ' ', 0};
        if (k == fg_ui % FG_HEADS) cv_rrect(PANEL_X0, y - 2, PANEL_W, 22, 3, T_RAISE, T_SURF);
        cv_rect(x0, y + 17, w * (int32_t)len, 1, T_MID);
        if (f->rate && song.playing && h->idx < len)
            cv_rect(x0 + (int32_t)h->idx * w, y + 14, w, 6, c);
        str_cpy(b + 2, N_FGRATE[f->rate % FG_NRATE], sizeof b - 2u);
        if (f->rate) {
            uint32_t n = str_len(b);
            b[n] = ' '; b[n + 1u] = 0;
            str_cpy(b + n + 1u, N_FGDIR[f->dir & 3u], sizeof b - n - 1u);
            n = str_len(b);
            b[n] = ' ';
            b[n + 1u] = f->ivl > 0 ? '+' : 0;
            fmt_int(b + n + 1u + (f->ivl > 0), f->ivl);
        }
        cv_text(PANEL_X0 + 4, y, &AF_S, b, f->rate ? T_TEXT : T_DIM);
    }
}

/* (FASE 5/9) THE PAGE FLASH IS GONE. It covered the footer for 900 ms with the page's name and a growing lit
 * rule: the footer already carries that name, the engine and the steps, so the bar only delayed them. ui.c keeps
 * page_flash() as a no-op stamp for the host scenes; nothing draws over the footer. */
/* (0.6.61) the panels' cytoplasm: a few granules drifting behind the graph, as HOME's, so the screen breathes. LOAD
 * FULL and ANIM ON only, not on HOME (its own), the lists and the dense grids (the roll, the steps); (0.6.64) no
 * redraw of their own: they move when the panel redraws anyway (a knob, the LFO, the envelope), so they cost nothing */
#ifndef UI_NO_DRIFT
#define UI_NO_DRIFT 0                                /* (tests/ui_test.c: 1, its frames compared pixel by pixel) */
#endif
static int drift_on(void)
{
    uint32_t g = cur_page()->graph;
    if (UI_NO_DRIFT)
        return 0;
    return !ui.home && !sys_load && !(ui_prefs & PREF_ANIM_OFF) && strip_kind() == SK_NONE && g != GR_ROLL && g != GR_SHAPE &&
           g != GR_STEPS && g != GR_CHANCE && g != GR_BROWSE && g != GR_USER && g != GR_SLOTS && g != GR_EVENTS &&
           g != GR_SONG && g != GR_TOOLS && g != GR_PATS;
}
static __attribute__((noinline)) void graph_drift(void)
{
    uint32_t k, gh = graph_h();
    for (k = 0; k < 14u; k++) {
        uint32_t h = k * 2654435761u + 0x9E37u;
        int32_t gx = 10 + (int32_t)((h >> 8) % 220u + ui.frame * (1u + (h >> 28)) / 8u) % 220;
        int32_t gy = 4 + (int32_t)(((h >> 16) % (gh - 8u)) + (uint32_t)(sine_i((ui.frame * 200u + h) << 16) >> 13)) % (int32_t)(gh - 8u);
        cv_rect(gx, gy, 1 + (int32_t)(h >> 31), 1 + (int32_t)(h >> 31), surf_tint( T_THEME, 18 + (int32_t)(h >> 29) * 3));
    }
}
static uint32_t graph_signature(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint32_t h = 2166136261u, i;
    if (ui.home) {
        /* (3.5) every frame a body answers a touch -- and (7.0) the four knobs' values are part of the
         * signature, so turning KNOB 1 on HOME repaints the bay on the very next frame instead of waiting for
         * something else to change. The bay's cutoff is the card's own parameter (home_param), so the picture
         * and the card can never disagree. */
        uint32_t knobs = 0;
        for (i = 0; i < 4u; i++) {
            int16_t *vp;
            home_param(i, &vp);
            knobs = knobs * 31u + (uint32_t)(uint16_t)*vp;
        }
        return h ^ (ui.frame / 2u) ^ gw_planet_sig() ^ knobs * 2654435761u;
    }
    h ^= (uint32_t)pg->graph * 131u + t->eng_req + song.sel * 7777u + ui.page * 1291u;
    h ^= ux.gen * 40503u;                            /* (this round) a palette / STYLE change repaints the page */
    if (strip_kind() == SK_TITLE)                    /* MENU > LARGE: the page's title (its engine, its number) */
        return h ^ 0x5A17u;
    if (pg->graph == GR_NONE || pg->graph == GR_ARP || pg->graph == GR_MOTION) h ^= ui.frame / 2u;
    if (drift_on())
        h ^= ui.frame * 1299709u;                    /* (v3.4.6) THE GRANULES MOVE ON EVERY PAGE THAT DRAWS THEM.
                                                      * The term lived inside the FX branch, so DLY (and every other
                                                      * page but FX) drew its dust once and left it frozen until a
                                                      * knob moved -- the owner's "las particulas solo se mueven al
                                                      * mover los knobs". drift_on() is the same guard that decides
                                                      * whether graph_drift() draws at all, so a page without dust
                                                      * still repaints only when something happened. */
    if (pg->graph == GR_FILTER && flt_moving)
        h ^= ui.frame * 2654435761u;                 /* (FASE 6) smooth transitions while the response settles */
    if (pg->graph == GR_FX) {                        /* real bus peaks; the ambient granules move every frame */
        h ^= (uint32_t)(t->peak < 0 ? -t->peak : t->peak) * 2654435761u ^ (uint32_t)bg_energy() * 40503u;
        for (i = 0; i < 6u; i++)
            h = (h ^ (uint32_t)fx_vu[i]) * 16777619u;
    }
    if (pg->graph == GR_FX_BUSES) {                  /* (6.1) the console: the buses' real peaks, moving while
                                                      * there is signal and still when there is none */
        for (i = 0; i < 8u; i++)
            h = (h ^ (uint32_t)fx_vu[i]) * 16777619u;
        if (fx_vu[0] | fx_vu[1] | fx_vu[2] | fx_vu[3] | fx_vu[4] | fx_vu[5] | fx_vu[6] | fx_vu[7])
            h ^= ui.frame * 1299709u;
        h ^= (uint32_t)(fxb_sel() + 1) * 40503u;
    }
    if (pg->graph == GR_FX || pg->graph == GR_FX_BUSES) {
        /* (this round) THE GLOBALS THE PAGES DRAW. Both pages paint song.g (MIX, SIZE, DEPTH, RATE..) and the
         * signature only walked the track's own p[]: turning a bus knob on a still page left the old number and
         * the old picture until some other change forced a frame, which is the "frozen 60 / 90 / 60" report. */
        for (i = 0; i < G_COUNT; i++)
            h = (h ^ (uint16_t)song.g[i]) * 16777619u;
    }
    if (pg->graph == GR_LFO)                         /* (JIANT 0.5) the LFO runs: its phase, its level */
        h ^= (t->lfo_ph >> 23) * 2654435761u ^ (uint32_t)(t->lfo_val * t->lfo_fade >> 22);
    if (pg->graph == GR_ADSR)                        /* the envelope's dot: every voice's stage and level */
        for (i = 0; i < NVOICE; i++)
            h = (h ^ ((uint32_t)V(t, i).stage << 24 | (uint32_t)V(t, i).env >> 16)) * 16777619u;
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)t->p[i]) * 16777619u;
    if (pg->scope == SC_ENGINE) {                   /* (FASE 5/9) the two additive engines: EVOLVE walks and the
                                                     * rotors turn while the page is up, and neither is a track
                                                     * parameter -- the phases are the DSP's, so they are hashed */
        uint32_t en = t->eng_req % NENGINES;
        if (en == ENGI_ADDITIVE) {
            h ^= (uint32_t)(ad_t[trk_index(t)].eph >> 14) * 2654435761u;
            h ^= ad_live_sig(t) * 1299709u;          /* (FASE 4/9) the voice's phases and decay, while it sounds */
        }
        if (en == ENGI_WAVETABLE) {                 /* (FASE 8/10) TABLE read head, TONE pulse, CHAR POSMOD walk */
            if (pg->id[0] == P_E0) {
                for (i = 0; i < NVOICE; i++)
                    if (V(t, i).active) {
                        h ^= (uint32_t)(V(t, i).ph[0] >> 16) * 2654435761u;
                        break;
                    }
            } else if (!ANIM_SNAP() && (pg->id[0] == P_E4 || (pg->id[0] == P_X0 && xamt(t->p, 1))))
                h ^= (ui.frame / 2u) * 1299709u;
        }
        /* (FASE 2) WHEEL's pages no longer draw any live phase: page 1's bars are the registration's own gains and
         * page 2's rotors are still, so hashing drw_t[].rph here only forced a full redraw every frame -- the
         * flicker the owner reported. Its knobs are already in the t->p[] loop above. */
    }
    h ^= (uint32_t)t->preset * 7u + (uint32_t)song.g[G_SLOT] * 13u + t->user * 257u + up_gen * 7919u + ui.uslot * 104729u +
         ui.ppick * 1299709u;
    if (pg->graph == GR_MSEQ)                        /* (JIANT) the step picked, the one playing, the level now */
        h ^= (ms_ui_step + 1u) * 40503u + (song.playing ? ui.frame * 2654435761u : 0u);
    if (pg->graph == GR_SONG) {
        for (uint32_t r = 0; r < CHAIN_ROWS; r++)
            h = (h ^ (song_idx.scene[song_cur][r].on * (r + 1u))) * 16777619u;
        h ^= ui.song_row * 40503u + chain_config.count * 7919u;
        for (i = 0; i < CHAIN_ROWS; i++)
            h = (h ^ (chain_config.row[i].slot + 4u * chain_config.row[i].bars)) * 16777619u;
        h ^= chain.running ? (chain.row + 1u) * 104729u + chain.remaining * 1299709u + chain.pass * 15485863u : 0u;
        h ^= SONG_END(&chain_config) * 2246822519u;      /* (0.6.22: the END) */
        for (i = 0; i < 4u; i++) h ^= (uint32_t)graph_project_used(i) << (24u + i);
        h += graph_pname_sig;
    }
    if (pg->graph == GR_SCL_TUNE) {                  /* (FASE EXTRA) THE TWELVE CENTS AND THE HAND ON THEM. Neither
                                                      * the temperament being edited nor the keys being held lives in
                                                      * a track parameter, so nothing above moved when either did: the
                                                      * circle kept the picture it first drew. The table's four numbers
                                                      * are here, and a phase while a key is down, so a held note can
                                                      * pulse (four frames a step: ~15 fps, and no cost when idle). */
        h = (h ^ (uint32_t)(tune_ui_note + 1) * 40503u ^ (uint32_t)(tune_ui_slot + 1) * 7919u ^
             (uint32_t)(tune_ui_ct + 128) * 131u ^ (uint32_t)(tune_ui_all + 128) * 104729u ^
             (uint32_t)tune_dirty * 65537u) * 16777619u;
        for (i = 0; i < (uint32_t)t->nheld && i < 16u; i++)
            h = (h ^ (uint32_t)(uint16_t)t->held[i]) * 16777619u;
        if (t->nheld)
            h ^= (ui.frame / 4u) * 2654435761u;
    }
    if (pg->graph == GR_MOD)
        h ^= (mod_ui_slot + 1u) * 40503u;
    /* (FASE 1 FX, 2026-12-06) THE DELAY PAGES ANSWER THEIR KNOBS. Every value DLY, DLY 2 and DLY 3 draw is a
     * song.g global (TIME, FEEDBK, TONE, MIX, WIDE, PITCH, SPRAY, MOD, TYPE, PING) and the signature hashed only
     * the track's p[] -- so turning a delay knob left the old picture on the glass until something else forced a
     * frame, which is the "the knob does nothing" report. The repeats' measured levels and the playhead's position
     * are the DSP's state, so they are hashed too, and the frame only while a repeat is actually sounding. */
    if (pg->graph == GR_DLY || pg->graph == GR_ECHO) {
        for (i = 0; i < G_COUNT; i++)
            h = (h ^ (uint16_t)song.g[i]) * 16777619u;
        for (i = 0; i < 6u; i++)
            h = (h ^ (uint32_t)fx_dly_rep[i]) * 16777619u;
        h ^= (uint32_t)fx_dly_gen * 40503u + (uint32_t)fx_dly_frac * 131u + (uint32_t)fx_dly_armed * 7919u;
        if (fx_dly_armed)                              /* the hit's own window counts: it is when the page lights */
            h ^= ui.frame * 1299709u;
    }
    if ((pg->graph == GR_SLCR || pg->graph == GR_SLPIT) && song.g[G_SLMODE])   /* the SLICER's step playing */
        h ^= (sl.idx + 1u) * 2654435761u;
    if (pg->graph == GR_SLCR || pg->graph == GR_SLPIT)   /* (its globals: the page's knobs and the bus) */
        for (i = 0; i < G_SL_N; i++)
            h = (h ^ (uint32_t)song.g[G_SLMODE + i]) * 16777619u;
    /* (FASE 3) THE CHORUS PAGE'S OWN STATE, AND ITS SWEEP. graph_chorus reads RATE, DEPTH, STEREO and TYPE and
     * walks its phase with ui.frame, and neither was in this signature: the picture kept the frame it first drew
     * (a still chorus) and turning any of its four knobs left the old picture on the glass -- the "it does not move
     * and nothing moves it" report. The four globals and the phase are the state; DEPTH and STEREO also shape the
     * drawing, so the page repaints the frame either of them changes. */

    if (pg->graph == GR_SLPIT)
        h ^= (sl_ui_step + 1u) * 40503u;
    if (pg->graph == GR_TOOLS)                       /* (0.6.12) the action picked, the song's row */
        h ^= ui.act * 7919u + ui.song_row * 104729u;
    if (pg->graph == GR_SLOTS) {                     /* (a checksum over each slot; the project, the music's section, the song) */
        for (i = 0; i < 4u; i++)
            h ^= (uint32_t)graph_project_used(i) << (20u + i);
        h += graph_pname_sig + song_cur * 2654435761u + (uint32_t)(live.cur + 1) * 40503u + chain_config.count * 7919u;
        for (i = 0; i < CHAIN_ROWS; i++)
            h = (h ^ (chain_config.row[i].slot + 4u * chain_config.row[i].bars)) * 16777619u;
    }
    if (pg->graph == GR_MOTION) {                    /* (FASE 5/9) the counts, the parameter drawn, the grid, the mode,
                                                      * and the records themselves: the movement is what it shows */
        h ^= motion_count(t) * 131u + motion_enabled(t) + ui.mo_id * 4093u + motion_res_steps(trk_index(t)) * 1021u;
        if (!song.playing) h ^= 0x5EEDu;             /* (the step sounding, while it plays) */
        for (i = 0; i < motion.count; i++)
            h = (h ^ ((uint32_t)motion.event[i].place << 24 | (uint32_t)motion.event[i].param << 16 |
                      (uint16_t)motion.event[i].value)) * 16777619u;
    }
    if (pg->graph == GR_EVENTS) {                    /* AUTO LIST: the rows, the one selected, + ADD LOCK's place */
        uint8_t idx[MOTION_MAX];
        uint32_t n = ev_rows(idx);
        for (i = 0; i < n; i++)
            h = (h ^ ((uint32_t)motion.event[idx[i]].place << 24 | (uint32_t)motion.event[idx[i]].param << 16 |
                      (uint16_t)motion.event[idx[i]].value)) * 16777619u;
        h = (h ^ (n + 1u) * 40503u ^ ev_row(n) * 2654435761u ^ ((uint32_t)ui.ev_step << 8 | ui.ev_id) * 104729u) * 16777619u;
    }
    if (pg->graph == GR_CHANCE) h ^= ui.cursor * 40503u + step_chance(&t->step[ui.cursor]);
    if (pg->graph == GR_FUGUE) {                     /* (0.6.52) the heads, their settings, where they are */
        uint32_t ti = song.sel, k;
        h = (h ^ (steps_hash(t) + (song.playing ? seq_src(t, t->seq_idx) : 0xFFFFu) * 31u + fg_ui * 7u)) * 16777619u;
        for (k = 0; k < FG_HEADS; k++)
            h = (h ^ ((uint32_t)fg_set[ti][k].rate | (uint32_t)fg_set[ti][k].dir << 4 | (uint32_t)(uint8_t)fg_set[ti][k].ivl << 8 |
                      (song.playing ? (uint32_t)fg_head[ti][k].idx << 16 : 0u))) * 16777619u;
    }
    if (pg->graph == GR_GLIDE)                       /* (FASE 1/10) VOICE / VOICE 2: its four knobs are the state,
                                                      * and the head walks the road while ANIM allows it */
    {
        for (i = 0; i < 4u; i++)
            h = (h ^ (uint32_t)(uint16_t)(pg->id[i] == 0xFF ? 0 : t->p[pg->id[i]])) * 16777619u;
        if (!ANIM_SNAP())
            h ^= (ui.frame / 2u) * 2654435761u;
    }
    if (pg->graph == GR_DXIMG)                       /* (0.6.48) IMAGE and how wide it plays; (FASE 8) KIT 3's BP/FB */
        h = (h ^ ((uint32_t)t->p[P_DXIMG] << 16 | (uint32_t)dx_img_k(t)) ^ (uint32_t)dx_tone * 2654435761u) * 16777619u;
    if (pg->graph == GR_DRAW)                        /* (FASE 8/10) ADDITIVE DRAW: the live phase/decay rails */
        h ^= ad_live_sig(t) * 1299709u;
    if (pg->graph == GR_MORPH)                       /* (0.6.45) the wave, MORPH */
        h = (h ^ ((uint32_t)t->p[P_MORPH] << 16 | (uint32_t)t->p[P_E0] << 8 | (uint32_t)t->p[P_E1] |
                  (uint32_t)t->p[P_E2] << 24)) * 16777619u;
    if (pg->graph == GR_MUTATE) {                    /* (0.6.43) the bar, the settings, FREEZE */
        h = (h ^ (song.playing ? bar_n : 0u) * 2654435761u ^ mut_freeze * 977u) * 16777619u;
        for (i = 0; i < NTRK; i++)
            h = (h ^ ((uint32_t)trk[i].p[P_MSND] | (uint32_t)trk[i].p[P_MPAT] << 4 | (uint32_t)trk[i].p[P_MMODE] << 8)) * 16777619u;
    }
    if (pg->graph == GR_COMP) {                      /* (0.6.39) the steps, their components, the arpeggio and the loop */
        const step_t *cs = &t->step[ui.cursor];
        uint32_t ph = song.playing ? seq_src(t, t->seq_idx) : 0xFFFFu;
        h = (h ^ (steps_hash(t) + ph * 31u + ui.cursor * 7919u + ui.bank * 613u)) * 16777619u;
        h = (h ^ ((uint32_t)t->p[P_CLEN] << 8 | (song.playing ? t->cpos : 0xFFu))) * 16777619u;   /* (0.6.47) C.LEN */
        for (i = ui.bank * 16u; i < ui.bank * 16u + 16u && i < NSTEP; i++)
            h = (h ^ ((uint32_t)t->step[i].comp << 8 | t->step[i].carg | (uint32_t)t->step[i].probability << 16 |
                      (uint32_t)t->step[i].flags << 24 | (uint32_t)t->step[i].comp2 << 4)) * 16777619u;
        h = (h ^ (comp_view() * 977u + cs->carg + (song.playing ? t->arp_k * 131u + t->loops * 7u + t->arp_from : 0u))) *
            16777619u;
        h = (h ^ ((uint32_t)cs->carg2 | (uint32_t)cs->cwhen << 8 | (uint32_t)cs->ctime << 16 | comp_slot() << 24)) *
            16777619u;                                  /* (0.6.82) COMP 2, WHEN */
    }
    if (pg->scope == SC_ENGINE && (ENGINES[t->eng_req % NENGINES] == &ENG_WHEEL || ENGINES[t->eng_req % NENGINES] == &ENG_ADDITIVE ||
                                   t->eng_req % NENGINES == ENGI_FM6 ||
                                   (FELUCCA_FM4 && t->eng_req % NENGINES == ENGI_DIGITAL)))
        h ^= (ui.hot_t ? ui.hot_col + 1u : 0u) * 65537u;
    if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_DRUM)
        h ^= ui.frame * 2654435761u;                 /* DRUM-X: the specimen moves every frame */
    if (pg->graph == GR_DXSND) h ^= ui.frame * 2654435761u ^ dx_sig();
    if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_FM6)   /* the patch (PAT's algorithm, levels, FB) */
        h ^= (fm6_pgen[trk_index(t)] + 1u) * 2246822519u;
    if (fop_page(pg->graph))                         /* (0.6.77) OPERATOR, OP ENV (track pages): the patch, the operator */
        h = (h ^ ((fm6_pgen[trk_index(t)] + 1u) * 2246822519u ^ (uint32_t)fop_op << 8 ^ fop_stg)) * 16777619u;
    if (pg->graph == GR_STEPS || pg->graph == GR_ROLL || pg->graph == GR_CHANCE || pg->graph == GR_SHAPE) {
        uint32_t ph = song.playing ? seq_src(t, t->seq_idx) : 0xFFFFu;
        if (pg->graph != GR_STEPS && ph / 16u != ui.bank)
            ph = 0xFFFFu;                            /* the roll shows the cursor's bank only */
        h ^= steps_hash(t) + ph * 31u + ui.cursor * 7919u + ui.lane * 104723u + ui.bank * 613u;
        if (pg->graph != GR_STEPS) {                 /* the parameter locks' marks (the roll, the grid) */
            uint64_t lk = motion_lock_steps(trk_index(t));
            h = (h ^ (uint32_t)lk ^ (uint32_t)(lk >> 32) * 2654435761u) * 16777619u;
        }
        if (pg->graph != GR_STEPS && !drum_track(t)) {   /* the roll: its view and the keys held */
            pr_follow(t);
            h = (h ^ (proll.lo + 1u)) * 16777619u;
            h = (h ^ pr_held()) * 16777619u;
            h = (h ^ (ui.pr_focus | (uint32_t)pg->id[0] << 4 | (ui.entry_open ? (uint32_t)ui.ent_len << 8 : 0u) |
                      (uint32_t)ui.ent_nn << 16)) * 16777619u;   /* (0.6.81: NOTE's focus, the length being held) */
        }
    }
    if (pg->graph == GR_DIAG) {                     /* (QG-1) GLO > MONITOR: the live numbers it draws */
        h = (h ^ song.cpu_q8 * 3329u ^ load_diag.peak * 1931u ^ load_diag.late * 2671u ^
             load_diag.shed * 6151u ^ (load_diag.valid ? 1u : 0u) * 7919u) * 16777619u;   /* (3.0) N/A -> % */
        h = (h ^ mc_fx_tk * 40503u ^ fx_trips * 7919u ^ trk_live * 104729u ^
             voice_live * 131u ^ voice_peak * 3571u ^ voice_kills * 65537u ^ voice_denied * 131071u) * 16777619u;
        /* (QG-1 v1.5) the rows added on top of those: the part split, core 1's job and the multicore state.
         * Without these the page kept the figure it first drew: mc_status() and CORE SPLIT never moved, because
         * nothing in the old hash changed when they did (that is the "data that does not update"). */
        h = (h ^ (uint32_t)mc_mask_last * 65537u ^ (uint32_t)mc_live() * 374761393u ^
             (uint32_t)mc_off * 2654435761u) * 16777619u;
#if FELUCCA_DUAL_CORE                              /* the HAL's own state, only there with a second core */
        h = (h ^ fm1_mc_job_us() * 2246822519u ^ (uint32_t)fm1_mc_lost * 668265263u) * 16777619u;
        h = (h ^ (uint32_t)fm1_mc_barred() * 1013904223u) * 16777619u;
#endif
    }
    return h;
}
/* 4-letter engine tags of the preset list */
static const char *eng_abbr(const char *name)
{
    static const char *const A[][2] = {{"ANALOG", "ANLG"},
#if FELUCCA_FM4
                                       {"DIGITAL", "DGTL"},
#endif
                                       {"PHASE", "PHAS"}, {"LOFI", "LOFI"},
                                       {"SAMPLE", "SMPL"}, {"VOICE", "VOCL"}, {"TRIO", "TRIO"}, {"WHEEL", "WHEL"},
                                       {"GRAIN", "GRAN"}, {"PHYS", "PHYS"}, {"DRUM", "DRUM"},
                                       {"NOISE", "NOIS"}, {"FM6", "FM6"}, {"SLICE", "SLCE"}};
    uint32_t i;
    for (i = 0; i < sizeof A / sizeof A[0]; i++)
        if (str_eq(name, A[i][0]))
            return A[i][1];
    return name;
}

/* a list row (17 px): the selected one a THEME bar with INK text; tag at x 14, free text from x 54 to x1 */
#define LIST_Y(k) (3 + 17 * (int32_t)(k))
static void list_row(int32_t y, int sel, const char *tag, uint16_t tc, const char *name, uint16_t nc, int32_t x1)
{
    uint16_t bg = sel ? T_THEME : T_SURF;
    /* (1.7) PRESETS and PROJECT are painted by this one row, so their chrome lands here once: the
     * picked row is a bevel like MENU's -- a light edge on top, a shadow under it -- and the rows
     * below it keep the page's own rule (nothing else about the row changed: same text, same ink). */
    if (sel) {
        cv_rrect(6, y, 228, 16, 4, T_THEME, T_SURF);
        cv_rect(12, y, 216, 1, tint_text(T_THEME, 34));
        cv_rect(12, y + 15, 216, 1, tint_bg(T_THEME, 34));
    }
    GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_text_on(14, y + CAP_IN(S, 16), &AF_S, tag, sel ? T_INK : tc, bg);
    if (name[0])
        GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_free_text(54, y + CAP_IN(S, 16), &AF_S, name, sel ? T_INK : nc, bg, x1 - 54);
}
/* an empty list: a title and a hint, centred */
static void note_line(int32_t y, const char *s, uint16_t fg)   /* centred S; "[K2] ADD PATTERN": a key hint */
{
    uint32_t n;
    int32_t id = kc_tag(s, &n);
    if (id < 0) {
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, y, 240, &AF_S, s, fg, T_SURF);
        return;
    }
    s += n;
    while (*s == ' ')
        s++;
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "panel note hint centred");
    cv_text_on(cv_keycap(HALF_UP(240 - kh_ink((uint32_t)id, s)), y + 1, (uint32_t)id, T_KEY, T_INK, T_SURF) + KH_GAP, y,
               &AF_S, s, fg, T_SURF);
}
static void panel_note(const char *a, const char *b, const char *c)
{
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
    cv_text_in(0, 30, 240, &AF_M, a, T_TEXT, T_SURF);
    if (b) note_line(60, b, T_MID);
    if (c) note_line(82, c, T_DIM);
}
/* the same title led by an icon (16 px, the accent's: the header message's, ui_draw.c draw_head) in the middle of
 * the panel: the title's capitals centred up and down in it, the icon's ink on them; across, the pair centred by
 * its ink */

/* preset browser: the global list (every engine), the current one selected; tag DIM, name TEXT,
 * favourites starred (the accent), the selected row's suggested pattern at its right */
static __attribute__((noinline)) void graph_browse (const track_t *gt, uint16_t gc) {
    uint32_t total, cur = preset_pos(&total), e, k;
    int32_t row;
    if (!total) {                                       /* (FASE 2) which filter emptied the list is said */
        if (pcat && favorites.filter)
            panel_note("NO FAVORITES", "IN THIS CATEGORY", 0);
        else if (pcat)
            panel_note("NO SOUNDS", "IN THIS CATEGORY", 0);
        else
            panel_note("NO FAVORITES", "LIST ALL TO ADD SOUNDS", 0);
        return;
    }
    {   /* (v1.11) the pop-up's five rows are the pop-up's: painted by its band, not here (see graph_preset_pop) */
        int32_t pop = ui.preset_pop_ms && (uint32_t)(fm1_ms - ui.preset_pop_ms) < 1500u;   /* the HUD's own
                                                        * window; at 1 700 the rows stayed skipped after the card
                                                        * had gone (ui_render --regions, case A) */
    for (row = -3; row <= 3; row++) {
        int32_t y = LIST_Y(row + 3), x1 = 212;
        if (pop && row >= -2 && row <= 2) continue;
        char tag[6], nm[13], pt[4], pn[13];
        uint32_t index = preset_visible(cur, total, (uint32_t)(row + 3));
        int sel = index == cur;
        int32_t hint = sel ? preset_pat_hint() : -1;    /* the suggested pattern */
        if (index >= total) continue;
        e = preset_at(index, &k);
        if (e == NENGINES) {                             /* user preset: "U07" and its name */
            up_slot_label(tag, k);
            up_name(k, nm);
        } else {
            str_cpy(tag, eng_abbr(ENGINES[e]->name), sizeof tag);
            str_cpy(nm, PRN_OFS(ENGINES[e], k), sizeof nm);
        }
        if (hint >= 0) {
            pat_label((uint32_t)hint, pt, pn);
            x1 = 206 - text_w(&AF_S, pt) - 6;
        }
        /* (FASE 3) the preset's own level, measured from a render of it (preset_level.c, the same number
         * loading the preset writes into P_LEVEL): a bar, so the browser says how loud a sound is before
         * it is loaded instead of being a list of names. User slots have no measurement: they keep the
         * full width for the name. */
        if (e != NENGINES) {
            int32_t lv = (int32_t)preset_level_of(e, k);
            int32_t bw = 16;
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row level bar centred up/down");
            cv_gauge(170, y + 6, bw, 3, lv, 127, sel ? T_INK : T_RAISE, sel ? T_INK : T_ACCENT);
            GFX_HOOK_ITEM(170, y + 6, 170 + bw, y + 9);
            if (x1 > 164)
                x1 = 164;                       /* (the bar's own column: the selected row keeps its pattern
                                                     * number at 186 and the star at 214 clear of it) */
        }
        /* (FASE 6) PRESETS: the 4-letter engine tag carries its factory category's heat colour (the
         * existing ramp, no extra table); a favourite's star sits on an ACCENT badge. Selected row
         * keeps its INK on THEME bevel in both cases. */
        uint16_t tc = T_DIM;
        if (e != NENGINES) {
            uint32_t cat = pcat_of(e, k);
            tc = heat_col(40 + (int32_t)(cat < PCAT_N ? cat : 0u) * 22);
        }
        list_row(y, sel, tag, tc, nm, T_TEXT, x1);
        if (e != NENGINES && snd_edited(gt) && e == (uint32_t)(gt->eng_req % NENGINES) &&
            k == (uint32_t)(gt->preset % ENGINES[e]->npresets))
            cv_rect(230, y + 6, 4, 4, sel ? T_INK : T_ACCENT);   /* (1.2.6) this one is SOUND EDITED */
        if (hint >= 0) {
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_text_r(206, y + CAP_IN(S, 16), &AF_S, pt, T_INK, T_THEME);
        }
        if (favorite_has(e, k)) {
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row star centred up/down");
            cv_icon_bands(214, y, 0, 16, 12, ICON_X_STAR, sel ? T_INK : T_SURF, sel ? T_THEME : T_ACCENT);
        }
    }
    }
}

/* Compact semi-translucent 1.5s HUD popup centered on screen when changing presets via knob */
static __attribute__((noinline)) void graph_pop_plate(int32_t x0, int32_t oy)
{
    uint32_t total, cur = preset_pos(&total), e = NENGINES, k = 0u;
    int32_t r, y0 = oy, w = 208, h = 86;
    char b[24];
    if (!total)
        return;
    cv_bg = T_SURF;
    /* (v1.8.7) A CARD, NOT FIVE BARE NAMES. The transient said the preset's name and nothing else: not what the
     * sound is, not how loud it comes out, not where it sits in the library -- the three things a player weighing
     * "stay or turn again" actually needs. It is a QUANTUM card now: the gradient body and bevel the FM6 operator
     * boxes and MENU's rows use, an accent rail along its head, a head strip with the picked sound's engine, its
     * category, its measured level (the same number the browser's rows carry as a bar) and its place in the list
     * ("06/291"), then the five rows of the list with the picked one lit and starred if it is a favourite.
     *
     * The box, the place and the send discipline are unchanged: 208 x 86 at (16, Y_GRAPH + 18) on a page of its
     * own, or into the panel's canvas at (16, 18) when the panel is drawn -- the browser blanks exactly those five
     * rows for it, and --regions case A measures that nothing outside the box is touched. */
    if (ux.chamfer && !ux.style) {
        gw_oct_panel(x0, y0, w, h, 6, T_SURF, T_ACCENT, 1, T_ACCENT);
    } else {
        gw_bevel(x0, y0, w, h, T_SURF, surf_tint( T_TEXT, 12), surf_tint( T_BG, 58));
        cv_rect(x0 + 7, y0 + 1, w - 14, 2, T_ACCENT);          /* the rail: the card's own edge, as HOME's panels */
    }
    /* (FASE XIP/PRESETS, v3.3.18) THE CARD FLOATS, AND IT DOES IT INSIDE ITS OWN BOX. The transient is a plate
     * lying on the panel: the head strip, the rows and the frame, all on one flat tone. Three things lift it, and
     * none of them paints outside 208 x 86 -- the region case measures exactly that box:
     *   the body   a breath of the palette's heat over the whole face (T_THEME at 8 of 255: a tint, not a wash),
     *   the light  one bright row under the top edge and one shade above the bottom edge, the bevel's own law read
     *              from the inside, which is what makes a face read as raised rather than drawn,
     *   the well   the five rows sit on a slightly darker floor than the head strip, so the list is set into the
     *              card instead of printed on it.
     * All of it is flat rects and one translucent fill: no clock, no gradient loop, and the frame the card sends is
     * the same 86 rows it always sent. */
    cv_rect_a(x0 + 3, y0 + 3, w - 6, h - 6, T_THEME, 8);
    cv_rect(x0 + 6, y0 + h - 20, w - 12, 19, surf_tint( T_BG, 26));
    cv_rect(x0 + 6, y0 + 2, w - 12, 1, surf_tint( T_TEXT, 24));
    cv_rect(x0 + 6, y0 + h - 2, w - 12, 1, surf_tint( T_BG, 46));
    /* (FASE 5) the preset change sweeps a lit rail across the card's head for 220 ms. */
    if (ui.preset_pop_ms) {
        uint32_t age = fm1_ms - ui.preset_pop_ms;
        int32_t bw = age < 220u ? (int32_t)(age * (uint32_t)(w - 16) / 220u) : w - 16;
        if (bw > 0)
            cv_rect(x0 + 8, y0 + 2, bw, 1, T_ACCENT);
    }
    {   /* the head: what the picked sound is and where it sits in the list. */
        uint32_t index = cur;
        char bq[24];
        e = preset_at(index, &k);
        fmt_int(bq, (int32_t)index + 1);
        str_add_int(bq, sizeof bq, "/", (int32_t)total);
        if (e == NENGINES) {
            cv_text(x0 + 9, y0 + 4, &AF_S, "USER SOUND", T_TEXT);
        } else {
            str_cpy(b, ENGINES[e]->name, sizeof b);
            str_cpy(b + str_len(b), " ", 2);
            uint32_t cat = pcat_of(e, k);
            str_cat(b, sizeof b, PCAT_NAME[cat < PCAT_N ? cat : 0u]);
            cv_text(x0 + 9, y0 + 4, &AF_S, b, T_TEXT);
        }
        cv_text_r(x0 + w - 9, y0 + 4, &AF_S, bq, T_TEXT, T_SURF);
    }
    for (r = -2; r <= 2; r++) {
        int32_t ry = y0 + 19 + (r + 2) * 13;
        char tag[6], nm[16];
        uint32_t index = preset_visible(cur, total, (uint32_t)(r + 3));
        int sel = index == cur;
        if (index >= total)
            continue;
        e = preset_at(index, &k);
        if (e == NENGINES) {
            up_slot_label(tag, k);
            up_name(k, nm);
        } else {
            str_cpy(tag, eng_abbr(ENGINES[e]->name), sizeof tag);
            str_cpy(nm, PRN_OFS(ENGINES[e], k), sizeof nm);
        }
        if (sel)
            cv_rrect(x0 + 4, ry, w - 8, 13, 3, T_THEME, T_SURF);
        cv_text_on(x0 + 9, ry - 1, &AF_S, tag, sel ? T_INK : T_MID, sel ? T_THEME : T_SURF);
        cv_free_text(x0 + 40, ry - 1, &AF_S, nm, sel ? T_INK : T_TEXT, sel ? T_THEME : T_SURF, x0 + w - 9 - (x0 + 40));
    }
}
/* (v1.7.20) THE PLATE RIDES THE PANEL, OR IT IS A SEND OF ITS OWN. It used to blit the 240 x 86 band AFTER
 * draw_graph had already sent the panel that contains those rows: on every step of the PRESETS knob the same rows
 * went to the panel twice, first as the list (its five middle rows blanked) and then as the plate over them -- the
 * by-the-book definition of the preset menu's flicker, and the third attempt at it (v1.11 made the browser leave
 * those rows alone, which stopped the *stale* list but not the second send). The plate is drawn into the panel's
 * canvas before the one blit now; only a frame where the panel was cached still needs its own send. */
static uint32_t graph_pop_frame = 1u << 31;        /* ui.frame of the last frame the plate rode a panel blit */

/* (v1.8.7) WHAT THE CARD SHOWS, AS ONE NUMBER. The card's pixels are a function of the sound picked, the list it is
 * picked from, the filter, the star and the two styles -- nothing else. While the knob rests, the 1.5 s window keeps
 * running and the card was SENT AGAIN every frame of it: 17 888 px, thirty times a second, of pixels identical to
 * the ones already on the glass. That is the "0 changed, everything written" the idle instrument reports, and on a
 * panel that shows every write it is the card flickering on its own. It is sent once now, and once more only when
 * one of these numbers moves. */
static uint32_t graph_pop_sig(void)
{
    uint32_t total, cur = preset_pos(&total), e, k, h;
    if (!total)
        return 0xFFFFFFFFu;
    e = preset_at(cur, &k);
    h = cur * 2654435761u ^ total * 40503u ^ (uint32_t)pcat * 7919u ^ (uint32_t)favorites.filter * 104729u;
    h = (h ^ (uint32_t)e * 2246822519u ^ (uint32_t)k * 668265263u) * 16777619u;
    h = (h ^ (uint32_t)favorite_has(e, k) * 131u ^ (uint32_t)ui.uslot * 1299709u ^ up_gen * 65537u) * 16777619u;
    h ^= (uint32_t)ux.style << 8 | (uint32_t)ux.chamfer << 9 | (uint32_t)(cur_page()->graph == GR_BROWSE) << 10;
    if (ui.preset_pop_ms) {                        /* (FASE 5) the head rail's sweep: six steps, then still */
        uint32_t age = fm1_ms - ui.preset_pop_ms;
        if (age < 220u)
            h ^= (age / 30u + 1u) * 2654435761u;
    }
    return h ^ 0x9E3779B9u;
}
static uint32_t graph_pop_sent;                    /* graph_pop_sig() of the card last put on the glass */

static __attribute__((noinline)) void graph_preset_pop_in_panel(void)
{
    uint32_t total;
    int32_t full = cur_page()->graph == GR_BROWSE;
    if (!preset_pos(&total))
        return;
    if (full)                                       /* the band's margins, as the standalone canvas paints them */
        cv_rect(0, 18, 240, 86, T_BG);
    graph_pop_plate(16, 18);
    graph_pop_frame = ui.frame;
    graph_pop_sent = graph_pop_sig();
}

/* the plate alone, for a frame whose panel was not drawn (its signature did not move): one send, not two */
static __attribute__((noinline)) void graph_preset_pop(void)
{
    uint32_t total, sig = graph_pop_sig();
    int32_t full = cur_page()->graph == GR_BROWSE;
    if (!preset_pos(&total))
        return;
    if (sig == graph_pop_sent)                     /* (v1.8.7) the card on the glass is this card: nothing to send */
        return;
    cv_begin(full ? 240u : 208u, 86u, full ? T_BG : T_SURF);
    cv_oy = 0;
    graph_pop_plate(full ? 16 : 0, 0);
    cv_blit(full ? 0 : 16, Y_GRAPH + 18);
    graph_pop_frame = ui.frame;
    graph_pop_sent = sig;
}

/* the EDIT layer (ui_layer.c): the sound loaded, as the browser's selected row: "03" (its place in KNOB 2's list,
 * the engine's sounds) or "U07", the name, the star of a favourite */
static void engine_sound_row(int32_t y)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t total, cur = eng_list_pos(&total), u = user_of(TSEL);
    char tag[6], nm[13];
    int fav = preset_favorite();
    if (u < UP_SLOTS) {
        up_slot_label(tag, u);
        up_name(u, nm);
    } else {
        tag[0] = (char)('0' + (cur + 1u) / 10u % 10u);
        tag[1] = (char)('0' + (cur + 1u) % 10u);
        tag[2] = 0;
        str_cpy(nm, e->npresets ? PRN_OFS(e, TSEL->preset % e->npresets) : "", sizeof nm);
    }
    list_row(y, 1, tag, T_DIM, nm, T_TEXT, fav ? 212 : 232);
    if (fav) {
        GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row star centred up/down");
        cv_icon_bands(214, y, 0, 16, 12, ICON_X_STAR, T_INK, T_THEME);
    }
    (void)total;
}
/* user preset slots around the selected one: "U07  NAME" / EMPTY */
/* (5.1) SOLAR HEAT ON EVERY SECTION PAGE. HOME's screens open on a warm, dithered ground and the rest of
 * the firmware opened on a flat T_SURF card, which is the inconsistency the brief names: this is that ground,
 * adapted to a page that has to stay readable. Twelve bands over the panel, darkened a shade at the top and
 * warmed towards the bottom, all inside the rounded corners (7 px in, 2 px down) so no band can paint a
 * straight edge over the radius. A function of the theme and the panel's height only, so it costs twelve
 * dithered rects on a full redraw and nothing on a cached frame, uses no animation clock, and leaves MONO
 * and the BW palette flat: a dither there is only noise. */
/* (5.1 / FASE 3) THE SOLAR HEAT GROUND, on every style now, and cheap.
 * It used to run only in the LINE style -- the rounded styles got a plain panel -- and it dithered every
 * pixel of the graph through gw_dither: a 226 x 96 area is 21 000 single-pixel fills, more than the panel it
 * sits in is worth. Twelve solid bands cost twelve fills and read the same at 240 x 240; the seam rows are a
 * step hotter so the joins do not show as bands.
 * It used to ask heat_col() for the tint as well, and that was wrong twice over: in the rounded styles
 * heat_col() is not the ramp at all, it is the theme ACCENT (cyan in QUANTUM), so the first version painted a
 * cold teal floor and the page read as the old one with a border. The ground is built from the two tokens the
 * palette already defines for exactly this: the page it sits on (T_BG, the deep indigo the bezel casts) at the
 * top, and the palette's signature colour (T_THEME, QUANTUM's gold) at the foot. Violet shadow above, solar
 * heat below, in every palette and in every style; GREY and MONO get a neutral bevel because both tokens are
 * neutral there, and MONO is skipped outright: a black-and-white page has no heat, and its contrast belongs
 * to the data. */
/* (v3.4.68) graph_heat() retired. It painted a second, darker shade over the top 12 % of graph_ground_ramp(),
 * which already starts dark at row 0; it hid the theme's gradient and its code sat in the tightest module (graph,
 * 114 B of margin). One ground per page now, and the module has room for the next change. */
/* (3.7) THE SEQUENCER'S GROUND. The shared ramp gives every page the bezel's shade at the top and the
 * Solar Heat glow at its foot; what the panels lacked was the ramp between the two, the one HOME's views
 * (hv_grad) and FX > BUSES' blocks (fxb_grad) are drawn on. It is the shared primitive -- ux_ground_bands,
 * ten bands of the same law, solid rather than dithered -- clipped to the rows between the bezel and the
 * glow so neither is painted over. Solid is the point: the checker the other two screens use, drawn under
 * the sequencer's grid, read as dirt on the panel. Ten bands of two units each is a blend with no seam and
 * no texture, and the accent stays at 0..18 % so a row of steps keeps its contrast in every palette,
 * GREY and MONO included. */
static __attribute__((noinline)) void graph_ground_ramp(void)
{
    int32_t span = graph_h() - 4;
    /* (7.4) from under the bezel's shade to the panel's own floor: one ramp a page, ten bands, and the accent
     * arrives at the bottom edge instead of stopping a quarter of the panel short and starting again below. */
    int32_t y0 = 0, y1 = graph_h();                     /* (v3.4.13) FROM THE CANVAS'S FIRST ROW: the bezel's
                                                         * 10 % inset left thirteen rows of T_BG under it, and with
                                                         * the frame's gaps now on the ramp those rows were the one
                                                         * flat band left. FULL BLEED: to the last row of the body and
                                                            * from x = 0 to 240: with the panel's 3 px inset and
                                                            * its 2 px foot the ramp stopped inside the card, and
                                                            * the owner read the strip the bezel left at the sides
                                                            * and at the bottom as background showing through. The
                                                            * ground now covers the 240 x 240 canvas under the
                                                            * chrome; the frame's ink still reads on top of it. */
    if (y1 - y0 < 12)
        return;
    /* (3.3.40) OXIDE'S FOOT HANDS THE PATINA BACK. On rust, the ground ramp ends on the accent at the panel's last
     * row, and against the footer's black that edge read as a patina band laid over the copper instead of a floor
     * lit from above. The wash now peaks three quarters of the way down and hands the colour back to the panel's
     * own tone at the bottom edge, so nothing ends at full strength against the black; the patina is a fifth of
     * the hand it had there. Every other palette takes the one call below, unchanged. */
    if (settings.palette == UI_OXIDE_INDEX) {
        uint16_t base = surf_tint( T_THEME, 12), peak = ux_mix(base, tint_text(T_ACCENT, 20), 16);
        int32_t h = y1 - y0, pk = h * 74 / 100, k, yb = y0;
        uint16_t last = base;
        for (k = 0; k <= h; k++) {
            int32_t w = k <= pk ? (pk ? k * 100 / pk : 100) : 100 - (k - pk) * 100 / (h - pk > 0 ? h - pk : 1);
            uint16_t c = ux_mix(base, peak, w);
            if (k == h || c != last) {
                cv_rect(0, yb, 240, y0 + k - yb, last);   /* the rows this colour held, in one fill */
                last = c, yb = y0 + k;
            }
        }
        return;
    }
    /* (v3.4.13) THE RAMP DOES NOT START OVER HERE. It used to run from the panel's top to its own last row, so
     * the gradient stopped where the canvas stopped and the strips draw_frame() fills above and below it stayed
     * flat: a dark seam at the top of the panel and, under it, a box smaller than the body it sat in. Each row now
     * takes the colour of that row of the body (gfx.c ground_col), the same one the frame's own fills use, so the
     * two halves are one gradient and the last rows of the canvas hand over to the ramp's foot. */
    {
        int32_t k, yb = y0;
        uint16_t last = ground_col(graph_y() + y0 - Y_LABEL, Y_FOOT - Y_LABEL);
        for (k = y0; k <= y1; k++) {
            uint16_t c = ground_col(graph_y() + k - Y_LABEL, Y_FOOT - Y_LABEL);
            if (k == y1 || c != last) {
                cv_rect(0, yb, 240, k - yb, last);   /* the rows this colour held, in one fill */
                last = c, yb = k;
            }
        }
    }
}

static __attribute__((noinline)) void graph_user (const track_t *gt, uint16_t gc) {
    int32_t row, first = clamp((int32_t)ui.uslot - 3, 0, UP_SLOTS - 7);
    for (row = 0; row < 7; row++) {
        uint32_t k = (uint32_t)(first + row);
        char tag[4], nm[13];
        int used = up_used(k);
        up_slot_label(tag, k);
        if (used)
            up_name(k, nm);
        else
            str_cpy(nm, "--", sizeof nm);
        list_row(LIST_Y(row), k == ui.uslot, tag, T_MID, nm, used ? T_TEXT : T_DIM, 232);
    }
}
/* SEQ > PATTERNS: the pattern list around the one picked ("03  MELODY", "U07  MY BASS") */
static __attribute__((noinline)) void graph_pats (const track_t *gt, uint16_t gc) {
    uint32_t n = pat_count(), cur = pat_pick();
    int32_t row, first = clamp((int32_t)cur - 3, 0, (int32_t)n > 7 ? (int32_t)n - 7 : 0);
    for (row = 0; row < 7 && (uint32_t)(first + row) < n; row++) {
        uint32_t k = (uint32_t)(first + row);
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        list_row(LIST_Y(row), k == cur, tag, T_MID, nm, T_TEXT, 232);
    }
}
/* SEQ > AUTO LIST (ui_events.c): the track's records around the one selected, a row each: the kind (LOCK in the
 * accent, AUTO), the step, the parameter's name, the value at the right; the last row + ADD LOCK */
/* (FASE 5/9) SEQ > AUTOMATION: the movement itself. One parameter (KNOB 3 walks the ones the track records), its
 * automation drawn as it sounds -- the sound's own value until the first record, each record held to the next --
 * with its locks as ticks on the step they belong to, the recorder's grid under it (KNOB 2) and, while the song
 * plays, the step sounding. The counts stay in the columns above, the page's actions in KNOB 4. */
static __attribute__((noinline)) void graph_motion (const track_t *gt, uint16_t gc) {
    const track_t *t = TSEL;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), k = trk_index(t), id = ui.mo_id, i, step;
    uint32_t r = motion_res_steps(k), span;
    int32_t x0 = 10, x1 = 230, y0 = 24, y1 = 112, px = -1, py = -1, lo, hi, v;
    char b[24], nm[12];
    const param_desc_t *d;
    if (id >= P_COUNT || !motion_has_id(t, id))
        for (id = 0; id < P_COUNT && !motion_has_id(t, id); id++)
            ;                                        /* (the first one it does record: the movement is the point) */
    span = len > 1u ? len - 1u : 1u;
    if (id >= P_COUNT) {                             /* (no parameter to draw: the columns' counts say the rest) */
        cv_line(x0, (y0 + y1) / 2, x1, (y0 + y1) / 2, T_SURF);
        /* (FASE 6) the page was a bare line and 100 px of nothing under the columns: say what the page is for and
         * what to press, as the empty browser and the empty song already do */
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, y0 + 16, 240, &AF_S, "NO MOVES YET", T_TEXT, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, y0 + 38, 240, &AF_S, "[K1] RECORDS A KNOB", T_MID, T_BG);
        return;
    }
    d = track_desc(t, id);
    str_cpy(nm, param_label(d), sizeof nm);
    cv_text_on(14, LIST_Y(0) + CAP_IN(S, 16), &AF_S, nm, T_ACCENT, T_BG);
    str_cpy(b, "GRID ", sizeof b);                   /* the grid the recorder takes a move on: 1, 2 or 4 steps */
    b[5] = (char)('0' + r);
    b[6] = 0;
    cv_text_r(226 - (((motion.on >> k) & 1u) ? 0 : 12), LIST_Y(0) + CAP_IN(S, 16), &AF_S, b,
              ui.act ? T_ACCENT : T_DIM, T_BG);
    lo = d->min;
    hi = d->max > d->min ? d->max : d->min + 1;
    v = motion_base_value(t, id);
    for (step = 0; step < len; step++) {             /* the value as it sounds, step by step */
        int32_t x = x0 + (int32_t)((x1 - x0) * (int32_t)step / (int32_t)span), y;
        for (i = 0; i < motion.count; i++) {
            const motion_event_t *e = &motion.event[i];
            if (MOTION_TRK(e) != k || MOTION_ID(e) != id || MOTION_STEP(e) != step) continue;
            if (!(e->param & MOTION_LOCK)) v = MOTION_VAL(e);   /* (a lock holds its step only: not the curve) */
        }
        y = y1 - (int32_t)((y1 - y0) * (v - lo) / (hi - lo));
        y = y < y0 ? y0 : y > y1 ? y1 : y;
        if (py >= 0) cv_line(px, py, x, y, T_THEME);
        cv_rect(x, y - 1, 2, 3, T_ACCENT);
        px = x; py = y;
    }
}
static __attribute__((noinline)) void graph_events (const track_t *gt, uint16_t gc) {
    const track_t *t = TSEL;
    uint8_t idx[MOTION_MAX];
    uint32_t n = ev_rows(idx), cur = ev_row(n), k;
    int32_t row, first = clamp((int32_t)cur - 3, 0, (int32_t)n + 1 > 7 ? (int32_t)n + 1 - 7 : 0);
    for (row = 0; row < 7 && (uint32_t)(first + row) <= n; row++) {
        int32_t y = LIST_Y(row);
        int sel;
        uint16_t bg;
        k = (uint32_t)(first + row);
        sel = k == cur;
        bg = sel ? T_THEME : T_SURF;
        if (sel)
            cv_rrect(6, y, 228, 16, 4, T_THEME, T_SURF);
        if (k == n) {
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_text_on(14, y + CAP_IN(S, 16), &AF_S, "+ ADD LOCK", sel ? T_INK : T_DIM, bg);
            break;
        }
        {
            const motion_event_t *e = &motion.event[idx[k]];
            uint32_t id = MOTION_ID(e), lock = (e->param & MOTION_LOCK) != 0u;
            char b[16], nm[12];
            const char *unit;
            const param_desc_t *d = track_desc(t, id);
            b[0] = (char)('0' + (MOTION_STEP(e) + 1u) / 10u);
            b[1] = (char)('0' + (MOTION_STEP(e) + 1u) % 10u);
            b[2] = 0;
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_text_on(14, y + CAP_IN(S, 16), &AF_S, lock ? "LOCK" : "AUTO", sel ? T_INK : lock ? T_ACCENT : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_text_on(54, y + CAP_IN(S, 16), &AF_S, b, sel ? T_INK : T_MID, bg);
            param_format(d, MOTION_VAL(e), b, &unit);
            if (unit && unit[0] && str_len(b) + str_len(unit) < sizeof b)
                str_cat(b, sizeof b, unit);
            ev_name(t, id, nm);
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_free_text(80, y + CAP_IN(S, 16), &AF_S, nm, sel ? T_INK : T_TEXT, bg, 226 - text_w(&AF_S, b) - 8 - 80);
            GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
            cv_text_r(226, y + CAP_IN(S, 16), &AF_S, b, sel ? T_INK : T_TEXT, bg);
        }
    }
    if (!n) {   /* (FASE 6) an empty list was one row and 100 px of nothing: the page says what it records and how */
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, LIST_Y(2), 240, &AF_S, "TURN A KNOB ON A STEP", T_DIM, T_SURF);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, LIST_Y(3), 240, &AF_S, "TO LOCK ITS VALUE", T_DIM, T_SURF);
    }
}
/* (0.6.12) SAVE > TOOLS: a list of what it can do (on what: the track, the song's row), the one picked (KNOB 1 or
 * PRESETS, 0.6.25: was a knob each) filled; OCT+ does it (a dialog first) */
static __attribute__((noinline)) void graph_tools (const track_t *gt, uint16_t gc) {
    static const char *const WHAT[7] = {"CLEAR SEQ", "INIT SOUND", "DELETE ROW", "CLEAR SONG", "NEW PROJECT", "CPU TEST",
                                        "CLEAR PROJ"};
    static const char *const ON[7] = {"STEPS + AUTO", "ENGINE DEFAULT", "", "ALL ROWS", "EVERYTHING", "HEAVY SONG",
                                      "SECTIONS A-D"};
    uint32_t c;
    char b[24];
    for (c = 0; c < 7u; c++) {                          /* (1.2.1-GW, issue #22: 7, CLEAR PROJECT; the list fills the
                                                         * panel, OCT+'s action in the footer as before) */
        int32_t y = LIST_Y(c);
        int sel = ui.act == c + 1u;
        uint16_t bg = sel ? T_THEME : T_SURF;
        b[0] = (char)('1' + c); b[1] = 0;               /* (0.6.25: a list, KNOB 1 / PRESETS: was a knob each) */
        list_row(y, sel, b, T_MID, WHAT[c], T_TEXT, 150);
        if (c == 2u) {                                   /* (the row SONG has picked) */
            str_kv(b, sizeof b, "ROW ", (int32_t)ui.song_row + 1);
            cv_text_r(226, y + CAP_IN(S, 16), &AF_S, b, sel ? T_INK : T_DIM, bg);
        } else {
            cv_text_r(226, y + CAP_IN(S, 16), &AF_S, ON[c], sel ? T_INK : T_DIM, bg);
        }
    }
}
/* (0.6.12) SAVE > PROJECT: the project (one of NSONG: a song of storage.c) and its four sections. A title line
 * (PROJECT n, the section the music came from or went to), the sections A-D (name, USED or --; the one picked filled;
 * the music's: NOW; the bars each plays in the project's song), then the song (ARRANGE) in a line: A4 > B8 > .. */
static __attribute__((noinline)) void graph_slots (const track_t *gt, uint16_t gc) {
    uint32_t i, r, bars[4] = {0, 0, 0, 0};
    char b[40];
    for (r = 0; r < chain_config.count && r < CHAIN_ROWS; r++)
        bars[chain_config.row[r].slot & 3u] += chain_config.row[r].bars;
    str_kv(b, sizeof b, "PROJECT ", (int32_t)song_cur + 1);
    cv_text_on(14, LIST_Y(0) + CAP_IN(S, 16), &AF_S, b, T_ACCENT, T_SURF);
    cv_num_r(226, LIST_Y(0) + CAP_IN(S, 16), &AF_S, (int32_t)NSONG, "OF ", T_DIM, T_SURF);
    for (i = 0; i < 4u; i++) {
        int32_t y = LIST_Y(i + 1u);
        int sel = (int32_t)i + 1 == song.g[G_SLOT], used = graph_project_used(i), now = live.cur == (int8_t)i;
        const char *n = graph_project_name(i);
        uint16_t bg = sel ? T_THEME : T_SURF;
        b[0] = (char)('A' + i);
        b[1] = 0;
        list_row(y, sel, b, now ? T_ACCENT : T_MID, !used ? "--" : n[0] ? n : "USED", used ? T_TEXT : T_DIM, 150);
        if (bars[i]) {                               /* (its bars in the song) */
            fmt_int(b, (int32_t)bars[i]);
            str_cpy(b + str_len(b), " BAR", 8);
            cv_text_r(now ? 190 : 226, y + CAP_IN(S, 16), &AF_S, b, sel ? T_INK : T_DIM, bg);
        }
        if (now) cv_text_r(226, y + CAP_IN(S, 16), &AF_S, "NOW", sel ? T_INK : T_ACCENT, bg);
    }
    if (!chain_config.count)
        str_cpy(b, "NO SONG YET: SAVE > ARRANGE", sizeof b);
    else {
        uint32_t n = 0;
        for (r = 0; r < chain_config.count && n + 6u < sizeof b; r++) {
            if (r) { b[n++] = '>'; }
            b[n++] = (char)('A' + (chain_config.row[r].slot & 3u));
            fmt_int(b + n, chain_config.row[r].bars);
            n = str_len(b);
        }
        if (r < chain_config.count) { b[n++] = '.'; b[n++] = '.'; }
        b[n] = 0;
    }
    cv_free_text(14, LIST_Y(5) + 2 + CAP_IN(S, 16), &AF_S, b, chain_config.count ? T_THEME : T_DIM, T_SURF, 226 - 14);
}
/* MIXER page: four SURF columns, one under each card: the track number on its cushion (in the accent:
 * the selected track) with a REC / ARM / MUTE badge (P_MUTE, KNOB 1), the sound's short name (a MUTE badge
 * when armed and muted), the LEVEL knob (dB inside) with the output meter beside it, then the PAN and REV
 * knobs with their values. Knobs: a 270 degree ring, the track RAISE, the value arc THEME (the knob just
 * turned: ACCENT; muted: DIM); PAN from 12 o'clock. Each column is its own canvas with its own signature:
 * while the transport runs only the meters move. */
#define TS_MY 39                                     /* meter slot: column rows 39 .. 70 */
#define TS_MH 32
#define KB_X 4                                       /* LEVEL knob: box 4..37 x 37..70, centre (21, 54) */
#define KB_Y 37
#define KS_Y 86                                      /* PAN / REV knobs: boxes 86..105, centres x 15 and 42 */
static struct {
    uint32_t col[NTRK];                              /* (the cards: JIANT's six columns, else the four from trk_base4) */
    uint8_t meter[NTRK];
} ts;

static int32_t meter_px(int32_t a)                   /* |sample| (Q15) -> px: 60 dB over the slot */
{
    int32_t lg = 0, v;
    if (a < 64)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    v = lg * 8 + (((a << 3) >> lg) & 7);             /* 8 log2(a): 48 (-54 dB) .. 128 (+6 dB) */
    return clamp((v - 48) * (TS_MH - 2) / 80, 0, TS_MH - 2);
}

/* a knob's ring: 270 degrees (7:30 .. 4:30 o'clock), 2 px, anti-aliased, from the quadrant mask of its size
 * (tools/gen_aa_keycaps.py: coverage and angle; the other three quadrants mirror it, no trigonometry here).
 * Box top-left (x, y), outer radius r. Angles: 1/1024 turn from 12 o'clock, clockwise, -384 .. 384; the value
 * arc is lo .. hi (in vc), the rest of the ring the track (tr); bg lies under the ring */
#define KA_END 384
static void knob_arc(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t lo, int32_t hi,
                     uint16_t tr, uint16_t vc, uint16_t bg)
{
    const uint16_t *rt = ramp(tr, bg, 0), *rv = ramp(vc, bg, 0);
    int32_t i, j, m;
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t k = (uint32_t)(j * r + i), a = (cov[k >> 1] >> ((k & 1u) ? 0 : 4)) & 15u;
            int32_t q = ang[k];
            if (!a)
                continue;
            for (m = 0; m < 4; m++) {                /* top right, bottom right, bottom left, top left */
                int32_t s = m == 0 ? q : m == 1 ? 512 - q : m == 2 ? q - 512 : -q;
                int32_t px = m < 2 ? x + r + i : x + r - 1 - i, py = (m == 0 || m == 3 ? y + r - 1 - j : y + r + j) + cv_oy;
                if (s < -KA_END || s > KA_END || (uint32_t)px >= cv_w || (uint32_t)py >= cv_h)
                    continue;
                GFX_HOOK_DOT(px, py - cv_oy);            /* (FASE 10d 2026-12-25) an arc is drawn here one pixel
                                                          * at a time: the lint has to see it, or a label under
                                                          * the ring is invisible to it */
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = (s >= lo && s <= hi ? rv : rt)[a];
            }
        }
    /* (FASE 5 visual 2026-12-15) MIN and MAX marks at the two ends of the 270-degree ring (7:30 and 4:30). */
    i = y + r * 17 / 10;                            /* inside the box, two rows above its foot */
    cv_rect(x + r * 3 / 10, i, 2, 2, T_MID);
    cv_rect(x + r * 17 / 10 - 1, i, 2, 2, T_MID);
}
/* value v of lo..hi as an arc: from the start, or (bipolar, lo < 0) from 12 o'clock with a 1 px nub at 0 */
static void knob(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t v, int32_t lo,
                 int32_t hi, uint16_t vc)
{
    int32_t a0, a1;
    if (lo < 0) {
        int32_t s = v * KA_END / (v < 0 ? -lo : hi);
        a0 = (s < 0 ? s : 0) - 8;
        a1 = (s > 0 ? s : 0) + 8;
    } else {
        a0 = -KA_END;
        a1 = v > lo ? -KA_END + (v - lo) * 2 * KA_END / (hi - lo) : -KA_END - 1;
    }
    knob_arc(x, y, r, cov, ang, a0, a1, T_RAISE, vc, T_SURF);
}

static uint32_t trk_level(uint32_t c) { return (uint32_t)trk[c].p[P_LEVEL] & 127u; }   /* LEVEL 0..127 */

static void trk_short_name(uint32_t c, char *b)      /* the track's sound, b holds 13 */
{
    const track_t *t = &trk[c];
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    if (user_of(t) < UP_SLOTS)
        up_name(user_of(t), b);
    else if (e->npresets)
        str_cpy(b, PRN_OFS(e, t->preset % e->npresets), 13);
    else
        str_cpy(b, e->name, 13);
}

/* (v1.7.0) The sound's name cut to px, the way both mixers print it: its first word, as many letters as fit,
 * no "...". The six columns explained the rule; the LARGE strip ellipsised instead, so a 57 px card said
 * "PULSE..." where a 38 px column said four letters -- the wider card showing less of the same name. One rule,
 * one spelling, in either size. */
static void trk_cut_name(const char *b, char *out, int32_t px)
{
    uint32_t n;
    for (n = 0; b[n] && b[n] != ' ' && n < 12u; n++)
        out[n] = b[n];
    out[n] = 0;
    while (n > 1u && text_w(&AF_S, out) > px)
        out[--n] = 0;
}

/* MENU > LARGE: the four tracks in the strip under the tall cards (57 x LG_H_GRAPH each): the cushion (the selected
 * one the accent), REC / ARM / MUTE as on the full mixer, the sound's name, LEVEL as a gauge (THEME: the cards'),
 * the output meter under it (MID); a muted track DIM */
#define TSS_GY 40                                    /* the LEVEL gauge, 3 px */
#define TSS_MY 48                                    /* the meter, 3 px */
/* (FASE 2, 2026-12-20) THE MIXER'S dB TEXT, ONE BODY. `LEVEL_DB_X10` has 128 entries (LEVEL's own 0..127) and both
 * strips indexed it with the track's stored value, which a restored project or an older user preset can carry as
 * any int16: a LEVEL of 130 read two bytes past the end of that table on the XIP. The index is clamped here, and
 * the two copies of the arithmetic become one body (noinline, so every caller shares it). */
static __attribute__((noinline)) void level_db_text(char *b, int32_t lvl)
{
    if (lvl) {
        int32_t d = LEVEL_DB_X10[lvl > 127 ? 127 : lvl];
        fmt_int(b, (d + (d < 0 ? -5 : 5)) / 10);
    } else {
        str_cpy(b, "OFF", 6);
    }
}
static void track_strip(uint32_t c, uint32_t sel, uint32_t st, uint32_t mute, uint32_t arm, uint32_t hot, uint32_t lvl,
                        const char *b)
{
    int32_t gw = CARD_W - 10, m = ts.meter[c] * gw / (TS_MH - 2), fx = (int32_t)lvl * gw / 127;
    uint16_t vc = mute ? T_DIM : T_THEME;
    cv_begin(CARD_W, LG_H_GRAPH, T_BG);
    cv_rrect(0, 0, CARD_W, LG_H_GRAPH, 5, T_SURF, T_BG);
    cv_icon_on(4, 4, 16, trk_icon(c, sel), sel ? T_ACCENT : T_MID, T_SURF);
    if (st)
        GFX_HOOK_ALIGN(0, 4, 0, 20, AL_V, "mixer badge on the cushion's line");
    if (st == 1u || st == 2u)
        cv_keycap(53 - kc_w(st == 1u ? KC_REC : KC_ARM), 5, st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT,
                  T_INK, T_SURF);
    else if (st)
        cv_keycap(53 - kc_w(KC_MUTE), 5, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
    if (mute && arm)                                 /* armed and muted: MUTE in place of the name */
        GFX_HOOK_ALIGN(0, 22 + AF_S_CAP_Y, 0, 22 + AF_S_CAP_Y + AF_S_CAP_H, AL_V, "mixer MUTE badge on the name's line");
    if (mute && arm)
        cv_keycap(5, 22 + AF_S_CAP_Y + HALF_UP(AF_S_CAP_H - KC_H), KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
    else {
        char sn[13];
        trk_cut_name(b, sn, CARD_W - 10);
        cv_text_on(5, 22, &AF_S, sn, mute ? T_DIM : sel ? T_TEXT : T_MID, T_SURF);
    }
    cv_rrect(5, TSS_GY, gw, 3, 1, ux.style ? T_LINE : T_BG, T_SURF);
    cv_rrect(5, TSS_GY, fx < 3 ? 3 : fx, 3, 1, hot == 1u ? T_ACCENT : vc, T_BG);
    cv_rrect(5, TSS_MY, gw, 3, 1, T_RAISE, T_SURF);
    if (m)
        cv_rrect(5, TSS_MY, m < 3 ? 3 : m, 3, 1, T_MID, T_RAISE);
    cv_blit((uint32_t)CARD_X(c - trk_base4()), LG_Y_GRAPH);
}
/* (JIANT 0.6) the JIANT style's mixer: the tracks side by side across the panel, 46 px each (FASE 1: five, the
 * instrument's parts). The track's cushion (armed: a dot, red recording), the sound's name (muted: MUTE), LEVEL as the
 * thermal column with the meter brighter over it, its dB beside it, PAN (from the middle) and the REV send as the two
 * bars under it */
/* (FASE 3/8 2026-12-28) SIX COLUMNS DO NOT FIT AT 46 px, AND THAT WAS THE FIRST THING THE SIX-PART IMAGE SAID.
 * With NPART 6 the assert below refused the build (T6_X(5) + 46 = 284 of 240), which is why six parts had never been
 * an image: the mixer was never drawn for one. The width follows the count now. Six columns at 38 px with the same
 * 1 px gutter end at 236 (3 + 39 * 5 + 38), and everything inside the column is measured from T6_W -- the sound's
 * name, the dB, the LEVEL bar -- so the text cuts shorter instead of running over the next track. The five-part
 * mixer keeps its 46 px: the image that ships does not pay for a column it has not got. */
#if NPART >= 6
#define T6_W 38
#else
#define T6_W 46
#endif
#define T6_X(c) (3 + (T6_W + 1) * (int32_t)(c))
_Static_assert(T6_X(NTRK - 1) + T6_W <= 240, "the mixer's columns fit the panel");
static void track_colj(uint32_t c, uint32_t sel, uint32_t st, uint32_t mute, uint32_t hot, uint32_t lvl, int32_t pan,
                       int32_t rv, const char *b)
{
    char v[8];
    int32_t k, lv = (int32_t)lvl * 14 / 127, mt = ts.meter[c] * 14 / TS_MH, pw = T6_W - 8;
    uint16_t lc = hot == 1u ? T_ACCENT : lvl ? (mute ? T_DIM : T_TEXT) : T_DIM;
    cv_begin(T6_W, H_GRAPH, T_BG);
    cv_rrect(0, 0, T6_W, H_GRAPH, 5, T_SURF, T_BG);
    if (ux.chamfer && !ux.style) {
        cv_rect(4, 0, T6_W - 8, 1, sel ? T_ACCENT : T_RAISE);
        cv_rect(4, H_GRAPH - 1, T6_W - 8, 1, sel ? T_ACCENT : T_RAISE);
    }
    cv_icon_on(4, 5, 16, trk_icon(c, sel), sel ? T_ACCENT : mute ? T_DIM : T_MID, T_SURF);
    if (st == 1u || st == 2u)                        /* armed: a dot (recording: red) */
        cv_rrect(T6_W - 11, 10, 6, 6, 3, st == 1u ? T_REC : T_ACCENT, T_SURF);
    if (mute == 2u)                                  /* asleep (TRACKS 4) */
        cv_text_in(2, 22, T6_W - 4, &AF_S, "OFF", T_DIM, T_SURF);
    else {                                           /* (0.6.24) the sound's name cut to the column; muted: in MUTE's
                                                      * colour, still there (it said MUTE instead: which sound, gone) */
        char sn[13];
        trk_cut_name(b, sn, T6_W - 7);
        cv_text_on(4, 22, &AF_S, sn, mute ? T_ACCENT : sel ? T_TEXT : T_MID, T_SURF);
    }
    for (k = 0; k < 14; k++) {                       /* LEVEL: cold at the bottom, hot at the top */
        int32_t sy = 95 - k * 4;
        uint16_t sc = heat_col(20 + k * 220 / 13);
        sc = mute ? (k < lv ? T_DIM : T_RAISE) : k < mt ? sc : k < lv ? surf_tint( sc, 42) : T_RAISE;
        cv_rect(4, sy, 12, 3, sc);
    }
    level_db_text(v, (int32_t)lvl);
    cv_text_in(17, 44, T6_W - 18, &AF_S, v, lc, T_SURF);
    cv_text_in(17, 58, T6_W - 18, &AF_S, "dB", T_DIM, T_SURF);
    cv_rect(4, 104, pw, 3, T_RAISE);                 /* PAN, from the middle */
    cv_rect(4 + pw / 2, 102, 1, 7, hot == 2u ? T_ACCENT : T_MID);
    if (pan)
        cv_rect(pan > 0 ? 4 + pw / 2 + 1 : 4 + pw / 2 + pan * (pw / 2) / 64, 104, (pan > 0 ? pan : -pan) * (pw / 2) / 64 + 1,
                3, mute ? T_DIM : hot == 2u ? T_ACCENT : heat_col(70 + (pan > 0 ? pan : -pan) * 2));
    cv_rect(4, 113, pw, 3, T_RAISE);                 /* the REV send */
    if (rv)
        cv_rect(4, 113, rv * pw / 127 + 1, 3, mute ? T_DIM : hot == 3u ? T_ACCENT : heat_col(40 + rv * 3 / 2));
    cv_blit((uint32_t)T6_X(c), Y_GRAPH);
}
/* (v1.5.5) THE PANEL A POP-UP COVERED IS NOT A COLUMN'S. graph_preset_pop() paints a 208 x 86 HUD over the panel
 * and ui_draw.c cleared the graph's signature when it closed, so the panel's ground came back -- but every column
 * has its own stamp ("nothing changed in this one") and kept the HUD's ink where it had covered it: the preset's
 * name left in the MIXER's dB zone. This flag says a whole panel was covered, so the ground and every column are
 * painted again (ui_render --regions, case A). */
static uint8_t graph_covered;
static __attribute__((noinline)) void graph_invalidate(void)
{
    graph_covered = 1;
    ui.graph_sig = 0;
    graph_pop_sent = 0;                            /* (v1.8.7) the band is to be painted again: so is the card */
}
static __attribute__((noinline)) void draw_tracks(void)
{
    uint32_t c, sk = strip_kind() == SK_TRK, col = !sk;   /* (0.6.80: a column a part with every COLOR and STYLE;
                                                         * MENU > LARGE: four, bigger) */
    uint32_t b4 = col ? 0u : trk_base4(), n = col ? NTRK : 4u;
    /* (v1.5.5) a full panel: a new page / a knob's page, or one a pop-up covered. A TRACK CHANGE (ui.sel_only) is
     * not one -- only the columns whose stamp moved are painted, which is what the per-column cache is for */
    int all = (ui.force && !ui.sel_only) || graph_covered;
    graph_covered = 0;
    if (all) {
        lcd_fill(0, graph_y(), 240, graph_h(), T_BG);
        if (ux.style && !col)                        /* LINE: the strips divided as the cards above (four) */
            draw_rules(graph_y(), graph_h());
        for (c = 0; c < NTRK; c++)
            ts.meter[c] = 0;
    }
    for (c = b4; c < b4 + n; c++) {                  /* (JIANT 0.6: the six, or four of them) */
        track_t *t = &trk[c];
        uint32_t sel = c == song.sel, lvl = trk_level(c), mute = t->p[P_MUTE] != 0;
        uint32_t arm = (song.rec >> c) & 1u, st = arm ? (song.playing ? 1u : 2u) : mute ? 3u : 0u, sig;
        if (c >= trk_live)                           /* (0.6.22) TRACKS 4: asleep, grey as muted, "OFF" (mute 2) */
            mute = 2u;
        uint32_t hot = sel && ui.hot_t ? ui.hot_col + 1u : 0u;   /* the knob just turned (hot_col + 1): 1 LEVEL, 2 PAN,
                                                                * 3 REV, 4 MUTE (its badge) */
        int32_t pk = t->vu, m, pan = clamp(t->p[P_PAN], -64, 63), rv = p127(t->p[P_REV]);
        uint16_t vc = mute ? T_DIM : T_THEME;
        char b[16];
        trk_short_name(c, b);
        m = mute ? 0 : meter_px(pk);
        if (m < ts.meter[c] - 1)
            m = ts.meter[c] - 1;                     /* falls ~2 dB a frame */
        ts.meter[c] = (uint8_t)(m < 0 ? 0 : m);
        /* (F4, #106) THE SELECTION IS THIS COLUMN'S ALONE. `sel` (the whole panel's) was in every column's stamp,
         * so changing track -- ALGORITHM's knob -- invalidated all six and the panel repainted itself column by
         * column: the "entire mixer box flickers and redraws" in the report. Only the column that lost the
         * selection and the one that took it can look different, and each one's own bit says so. */
        sig = str_hash(1u + (sel ? 1u : 0u) + st * 2u + (mute && arm) * 16u + hot * 32u, b) + lvl * 7919u +
              ts.meter[c] * 131u + (uint32_t)(pan + 128) * 104729u + (uint32_t)rv * 1299709u + mute * 3u + sk * 0x9E37u + c * 0x51u +
              col * 0x3C6Fu;
        if (!all && sig == ts.col[c - b4])
            continue;
        ts.col[c - b4] = sig;
        if (sk) {
            track_strip(c, sel, st, mute, arm, hot, lvl, b);
            continue;
        }
        if (col) {
            track_colj(c, sel, st, mute, hot, lvl, pan, rv, b);
            continue;
        }
        cv_begin(CARD_W, H_GRAPH, T_BG);
        cv_rrect(0, 0, CARD_W, H_GRAPH, 5, T_SURF, T_BG);
        cv_icon_on(4, 5, 16, trk_icon(c, sel), sel ? T_ACCENT : T_MID, T_SURF);
        if (st)
            GFX_HOOK_ALIGN(0, 5, 0, 21, AL_V, "mixer badge on the cushion's line");
        if (st == 1u || st == 2u)                    /* REC (recording) / ARM (armed, stopped) */
            cv_keycap(53 - kc_w(st == 1u ? KC_REC : KC_ARM), 6, st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT,
                      T_INK, T_SURF);
        else if (st)                                 /* muted (K4 just turned: lit) */
            cv_keycap(53 - kc_w(KC_MUTE), 6, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        if (mute && arm)                             /* armed and muted: MUTE in place of the name */
            GFX_HOOK_ALIGN(0, 21 + AF_S_CAP_Y, 0, 21 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                           "mixer MUTE badge on the name's line");
        if (mute && arm)                             /* (on the name's capitals) */
            cv_keycap(5, 21 + AF_S_CAP_Y + HALF_UP(AF_S_CAP_H - KC_H), KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        else
            cv_free_text(5, 21, &AF_S, b, mute ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, CARD_W - 10);
        {   /* (the JIANT style: track_col6) */
        {   /* LEVEL: the knob, its dB inside (OFF at 0), and the meter of the output */
            char v[8];
            knob(KB_X, KB_Y, KNOB_BIG_R, KNOB_BIG_COV, KNOB_BIG_ANG, (int32_t)lvl, 0, 127, hot == 1u ? T_ACCENT : vc);
            level_db_text(v, (int32_t)lvl);
            if (lvl) {
                GFX_HOOK_ALIGN(KB_X, 0, KB_X + 2 * KNOB_BIG_R, 0, AL_H, "mixer level text centred across");
                cv_text_in(KB_X, KB_Y + KNOB_BIG_R + 5, 2 * KNOB_BIG_R, &AF_S, "dB", T_DIM, T_SURF);
            }
            GFX_HOOK_ALIGN(KB_X, KB_Y, KB_X + 2 * KNOB_BIG_R, KB_Y + 2 * KNOB_BIG_R, AL_HV, "mixer level value in its knob");
            cv_text_in(KB_X, KB_Y + CAP_IN(S, 2 * KNOB_BIG_R), 2 * KNOB_BIG_R, &AF_S, v, hot == 1u ? T_ACCENT : lvl ? vc : T_DIM, T_SURF);
            /* (2.2) THE SAME INSTRUMENT AS HOME. This meter drew a solid 4 px bar while HOME drew eight
             * lit segments on the heat ramp, so the two meters of one device read as two instruments --
             * that is the audit's finding, and the reason this is one call now: gw_segbar is the bar
             * HOME draws, at the same 0..256 scale and on the same heat walk. */
            cv_rrect(45, TS_MY, 4, TS_MH, 2, T_RAISE, T_SURF);
            gw_segbar(45, TS_MY, 4, TS_MH, 8, (int32_t)ts.meter[c] * 256 / (TS_MH - 2), 60, 1);
        }
        {   /* PAN (from the centre) and the REV send: captions, knobs, values */
            char v[8];
            uint16_t pc = hot == 2u ? T_ACCENT : vc, rc = hot == 3u ? T_ACCENT : vc;
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(15 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "PAN", T_DIM, T_SURF);   /* (by their ink) */
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(42 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "REV", T_DIM, T_SURF);
            knob(15 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, pan, -64, 63, pc);
            knob(42 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, rv, 0, 127, rc);
            v[0] = '+';                              /* the cards' numbers, without the % */
            fmt_int(pan > 0 ? v + 1 : v, pan * 100 / 64);
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(15 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, pc, T_SURF);
            fmt_int(v, (rv * 100 + 63) / 127);
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(42 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, rc, T_SURF);
        }
        }
        cv_blit((uint32_t)CARD_X(c - b4), Y_GRAPH);
    }
}
/* (QG-1) Full-Screen Integrated Oscilloscope & Realtime Matrix:
 * Rendered in 2 vertically-tiled 240x88 canvas bands to respect CV_MAX buffer limit.
 * - Dual-layer phosphor oscilloscope beam with rising zero-crossing trigger.
 * - 16-band energy spectrum analyzer with decaying peak markers.
 * - 6-track mini VU activity meter across top reticle.
 * - Orbital phase space trajectory x(t) vs x(t - tau).
 * - High-contrast, crystal-clear bottom telemetry & exit hint [HOME] EXIT. */
/* (FASE 4/16 POOL/LOWBUF) THE SCOPE SNAPSHOT IS ONE FRAME'S LOCAL COPY. Both scope draws fill every entry
 * from scope_buf before reading it (graph_home_viz, graph_scope), and neither calls any main_scratch user
 * (GEN/SEQ tools, project drop, editor backup) while it runs. It shares main_scratch (ui.c: 1 368 B pool,
 * main loop only) instead of a 512 B .lowbuf array: 512 B fewer in LOWBUF, no byte added to the pool. */
#define scope_snap ((int16_t *)(void *)main_scratch)
_Static_assert(sizeof main_scratch >= SCOPE_N * sizeof(int16_t), "main_scratch holds the scope snapshot");

/* (FASE EXTRA) HOW DARK THE SCOPE'S WELL IS. The wells used to be opaque plates of T_SURF, which is why the
 * visualizer's field, its dust, its band and its two worlds could not be seen behind the trace. They are a
 * veil now: cv_rect_a() mixes this share of a page tone over whatever the field already drew, so the
 * background reads through the glass and the grid and the trace (drawn after, solid) stay the brightest thing
 * in the well. 60 %: the field is legible and the trace still leads. (A MENU row for it was written and
 * measured; with 1.4.7's panel work there are not 90 B of XIP left for a setting, so the share is fixed.) */
#define VIZ_VEIL 60
#define Y_LABEL_GAP_H (26 - Y_LABEL)   /* (v1.11) rows Y_LABEL..25: the only rows above the panel's 26 that the
                                        * visualizer has to cover -- 26 and up are the two passes' own */
static __attribute__((noinline)) void graph_home_viz(uint16_t c)
{
    static uint8_t peak_decay[16];
    uint32_t w = scope_w, i, trig = 0, pass;
    int32_t peak = 1000, bars[16];
    /* (3.5) a slightly deeper page: the panel and the space around it sit one step under the palette's own
     * tones, so the data (the only bright thing here) leads and the field behind it recedes. bg_darken()
     * can only move a tone down, so MONO stays black and PAPER stays legible. */
    /* page and plate, one step under the palette's own tones: bg_darken() only moves a tone down, so MONO stays
     * black and PAPER stays legible */
    /* (v3.5.18) A LIGHT PALETTE'S PAGE IS NOT A WHITE PAGE ANY MORE. PAPER and the other bright themes gave the
     * visualizer a page tone barely under their paper and a plate barely under that, so the field, its stars and
     * both worlds sat on white and the trace lost the contrast the dark themes have. The same two tones are pushed
     * down further when the palette is light (ux.light, set from the background's luma in gfx.c): no new colour, no
     * new call, and the dark themes keep exactly the numbers they had. */
    uint16_t vbg = tint_bg(bg_darken(T_BG, ux.light ? 46 : 14), ux.light ? 84 : 62),
             vsf = bg_darken(T_SURF, ux.light ? 38 : 10);
    /* (1.4) the two wells are the plate's own tone (T_SURF), not black boxes: opaque, so the field and its worlds
     * stay out of the grid and the trace, but painted in what surrounds them, so they read as part of the page */
    int mono = ux.mono || settings.palette == UI_BW_INDEX;

    for (i = 0; i < SCOPE_N; i++) {
        scope_snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (scope_snap[i] > peak) peak = scope_snap[i];
        else if (-scope_snap[i] > peak) peak = -scope_snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (scope_snap[i - 1] < 0 && scope_snap[i] >= 0) { trig = i; break; }

    /* One measurement per frame: the two band passes draw the same bars and peak caps. */
    for (i = 0; i < 16u; i++) {
        int32_t bsum = 0, j;
        for (j = 0; j < 8; j++) {
            int32_t val = scope_snap[(trig + i * 8u + (uint32_t)j) & (SCOPE_N - 1u)];
            if (val < 0) val = -val;
            bsum += val;
        }
        bsum = (bsum * 44) / (peak ? peak * 8 : 1);
        if (bsum > 34) bsum = 34;
        bars[i] = bsum;
        /* (v1.7.20) `>` made an EQUAL level decay the cap and the next frame raise it back: the peak mark
         * alternated between two rows every frame -- a 30 Hz blink across the spectrum floor, which is the
         * visualizer flicker of the report. Equal holds; only a level below the cap lets it fall. */
        if (bsum >= peak_decay[i]) peak_decay[i] = (uint8_t)bsum;
        else if (peak_decay[i]) peak_decay[i]--;
    }

    /* (1.3.9) THE SIX ROWS ABOVE THE PANEL ARE THE VISUALIZER'S TOO. Its two 88-row passes start at 26, and rows
     * Y_LABEL (20) .. 25 were painted by nobody: draw_frame() only fills the gaps BETWEEN the strips, so the top of
     * the four knob cards HOME had just drawn stayed on screen -- the squares that showed in the visualizer. A cap
     * of the page's own tone, blitted at Y_LABEL, covers them; the passes then draw over 26..202.
     * (v1.11) THE CAP IS THE SIX ROWS IT IS FOR. It was 26 rows tall, so it painted -- and the panel was made to
     * send -- rows 20..45: the panel's own top 20 rows, twice a frame, first as the cap's flat page tone and then
     * as the panel and its title. A band sent twice with different content between the two sends is a flicker on
     * the glass, and it was in the one place the report named: the top of the visualizer. Six rows here; 26..202
     * belong to the two passes alone. */
    cv_oy = 0;
    cv_begin(240, Y_LABEL_GAP_H, vbg);
    cv_blit(0, Y_LABEL);

    for (pass = 0; pass < 2u; pass++) {
        int32_t top_y = pass ? 114 : 26, cy = 100, amp = 34;
        cv_begin(240, 88, vbg);
        cv_oy = -top_y;
        cv_bg = vsf;

        if (ux.chamfer && !ux.style)
            gw_oct_panel(4, 26, 232, 176, 6, vsf, T_LINE, 1, c);
        else
            cv_rrect(4, 26, 232, 176, 6, vsf, vbg);

        /* (3.5) the deep field, before anything is measured: the bodies the scope sits in front of.
         * (FASE 1 2026-12-20) IT IS DECORATION, SO IT YIELDS: the test lives in gw_viz_deep and gw_embers
         * themselves (ui_being.c), so this page costs the same bytes it did and the whole `graph` module
         * keeps its cap. When main.c sees a frame run late ui.deco is 0 and those two functions return at
         * once; the trace, the bars, the peaks, the meters and every label are still drawn. At rest ui.deco
         * is 1 and the frame is the one the goldens hold, pixel for pixel. */
        gw_viz_deep(ui_viz_q, top_y);

        /* A single quiet frame: header, a scope field, then the spectrum floor. */
        if (!pass) {
            home_id(14, 28, 0, vsf);                   /* (v3.4.11) the preset's name, then track, engine, BPM
                                                        * (v3.4.25) on the panel's own tone, not on T_SURF */
            for (i = 0; i < trk_live && i < NTRK; i++) {   /* (1.7) seven blocks a track, the 16-bit meter.
                                                            * (FASE 3 2026-12-20) NTRK, not the 6 the six-track
                                                            * era left here: trk[] holds NTRK=5, and a bound of 6
                                                            * would read past it the day trk_live allows six. */
                int32_t vx = 16 + (int32_t)i * 35, k;
                int32_t nb = trk[i].peak > 0 ? clamp(trk[i].peak * 7 / 32767, 0, 7) : 0;
                /* (v3.4.25) THE METERS CLEAR THE IDENTITY ROW. They sat on row 49, inside home_id's detail line
                 * (ink 48..56): the seven blocks crossed "TRK 1 ANALOG BPM 124". They now sit between that ink
                 * and the scope's top rule (63). */
                for (k = 0; k < 7; k++)
                    cv_rect(vx + k * 3, 59, 2, 3, k < nb ? (i == song.sel ? T_ACCENT : T_THEME) : T_RAISE);
            }
        }

        /* The bay's dust, before anything is measured on it: the ember field is behind the trace, the
         * phase plot, the spectrum bars and every label (2.0: it used to be painted after the bars, so it
         * sat in front of the data). gw_embers() is ui_being.c's one implementation, shared with HOME's
         * own bay; 18 embers at HIGH, 12 at BALANCED, 6 at LOW, deterministic and allocation-free. */
        gw_embers(12, top_y, 216, 88, ui_viz_q >= 2u ? 10u : ui_viz_q == 1u ? 18u : 28u, 0u, 80, vsf);

        /* Scope field: the live trace on the left, its X/Y phase trajectory on the right. */
        /* (1.1.1) THE SCOPE'S OWN FLOOR, NOW SEE-THROUGH (FASE EXTRA). The deep field -- the milky way's band,
         * its dust and the two worlds -- is drawn on this panel. It used to be covered by an opaque well so the
         * trace could be read; the well is a veil of viz_veil() instead: enough of a near-page tone to keep the
         * trace and its grid legible, little enough that the field behind it still reads through the glass. */
        cv_rect_a(12, 63, 144, 72, T_BG, VIZ_VEIL);
        cv_rect(12, cy, 144, 1, T_LINE);
        for (i = 0; i < 4u; i++)
            cv_rect(12 + (int32_t)i * 48, 64, 1, 66, T_GRID);
        for (i = 0; i < 2u; i++)
            cv_rect(12, i ? 130 : 64, 144, 1, T_GRID);
        for (i = 0; i < 18u; i++)                        /* (1.7) the field's scale, every 8 px */
            cv_rect(12 + (int32_t)i * 8, 126, 1, 4, T_GRID);
        {
            int32_t py = cy, x;
            for (x = 0; x <= 144; x += 2) {
                int32_t sv = scope_snap[(trig + (uint32_t)x) & (SCOPE_N - 1u)];
                int32_t y = cy - (sv * amp) / peak;
                y = clamp(y, cy - amp, cy + amp);
                if (x) {                                 /* (1.7) one 2 px pass. The 3 px glow under it was a second
                                                          * line per segment and a ux_mix per pixel of reach: measured
                                                          * at 144 line calls a frame for a blur the panel cannot hold */
                    uint16_t core = mono ? T_TEXT : heat_col(76 + (y > cy ? y - cy : cy - y) * 178 / amp);
                    cv_line_t(12 + x - 2, py, 12 + x, y, core, 2);
                }
                py = y;
            }
        }
        /* (3.9) NO NOTE SPARKS HERE. They were born in the middle of the screen -- the scope field's floor, which
         * is where the notes' height put them -- and the pool's gravity took them down over the spectrum floor, so
         * the page rained particles from its centre. That emitter is off: the field's own embers, the milky way,
         * the stars, the two worlds and every other animation stay exactly as they were. HOME's bay keeps its
         * sparks: they belong to the gesture, not to this screen. */

        /* (FASE 3) THE SECOND SCOPE, THE SAME INSTRUMENT AS THE FIRST. The phase plot had its own recipe: a well
         * in the panel's SURF tone (lighter than the scope's), a frame mixed out of the grid at one weight, one
         * vertical line and one horizontal at different tones, and a trace straight in the accent. Side by side
         * the two read as two screens. Both wells are the page's own dark tone with the same 1 px frame, both
         * carry the same three-division grid and the same foot ticks, and both traces are on the same heat ramp,
         * so the pair reads as one instrument with two probes. */
        cv_rect_a(164, 64, 64, 67, T_BG, VIZ_VEIL);
        {
            uint16_t fr = bg_tint( T_GRID, 62);
            for (i = 0; i < 2u; i++) {
                cv_rect(164, i ? 130 : 64, 64, 1, fr);
                cv_rect(i ? 227 : 164, 64, 1, 67, fr);
            }
            for (i = 1; i < 4u; i++) {                   /* the same three divisions the scope has */
                cv_rect(164 + (int32_t)i * 16, 65, 1, 65, T_GRID);
                cv_rect(165, 64 + (int32_t)i * 22, 62, 1, T_GRID);
            }
            for (i = 0; i < 5u; i++)                     /* and its foot scale */
                cv_rect(165 + (int32_t)i * 12, 126, 1, 4, T_GRID);
        }
        /* (3.5) THE RIGHT SCOPE IS ALWAYS THERE, AND ALWAYS ITS OWN. It was drawn only when the snapshot's
         * peak passed 1400, so anything played quietly left the reticle empty -- the "it does not appear"
         * report -- and just above the threshold the few samples it had were clamped against the frame, which
         * read as a stuck, broken plot. It is scaled to its own peak now (the whole snapshot's, the same one
         * the trace uses), a quiet signal still draws inside the reticle instead of collapsing onto an edge,
         * and silence is the still point at the centre: a scope at rest, never a missing one. */
        {
            int32_t px = 196, py = 98;
            if (peak > 260) {
                for (i = 0; i <= 64u; i += 3) {         /* (1.7) every third sample: the orbit keeps its shape */
                    int32_t ox = 196 + (scope_snap[(trig + i) & (SCOPE_N - 1u)] * 27) / peak;
                    int32_t oy = 98 + (scope_snap[(trig + i + 16u) & (SCOPE_N - 1u)] * 24) / peak;
                    ox = clamp(ox, 169, 223);
                    oy = clamp(oy, 73, 122);
                    if (i) cv_line_t(px, py, ox, oy, mono ? T_TEXT : heat_col(150), 2);   /* (FASE 3) the same body
                                                                                           * the trace above has */
                    px = ox; py = oy;
                }
            } else {
                cv_rect(195, 97, 3, 3, mono ? T_TEXT : heat_col(150));
            }
        }

        /* Spectrum floor: 16 slim bars, with peak marks, below the trace. */
        cv_rect(12, 180, 216, 1, T_LINE);
        for (i = 0; i < 16u; i++) {
            int32_t bx = 14 + (int32_t)i * 13, bh = bars[i] * 26 / 34, ph = (int32_t)peak_decay[i] * 26 / 34;
            /* (1.7) the floor is a 16-bit meter: 2 px blocks with the scale always drawn, and the
             * peak a 1 px cap over it. A solid bar hid how loud the band was, not just that it was. */
            gw_seg_v(bx, 153, 9, 26, bh, 2, mono ? T_TEXT : heat_col(38 + (int32_t)i * 13), T_RAISE);
            if (peak_decay[i] > 1)
                /* (3.1) the cap is a coordinate of THIS meter, not of the page: it used to be
                 * drawn at 152 - ph, up to 27 px above the 153..178 field, so the peak marks
                 * floated over the scope. The field's top row is 153, its bottom 178. */
                cv_rect(bx, clamp(178 - ph, 153, 178), 9, 1, mono ? T_TEXT : T_ACCENT);
            /* an ambient scan tick: a UI marker, never presented as measured level */
            if (!song.playing && (uint32_t)((ui.frame / 6u + i) % 16u) == 0u)
                cv_rect(bx + 4, 181, 1, 2, T_DIM);
        }

        if (pass) {
            cv_rrect(12, 184, 72, 15, 3, T_THEME, vsf);
            cv_text_on(16, 183, &AF_S, "[HOME] EXIT", T_INK, T_THEME);
            cv_text_r(228, 183, &AF_S, "SPECTRUM / WAVEFORM", T_TEXT, vsf);
            hv_knobs(ACC, 94, 188, 68, 8);
        }

        cv_oy = 0;
        cv_blit(0, (uint32_t)top_y);
    }
}

/* oscilloscope of the output, triggered on a rising zero crossing: a RAISE centre line, the trace 2 px (in silence
 * a flat line on it; MENU > SCREEN OFF keeps it from staying on the panel for hours) */
/* (2026-12-23, audit) THE TRACE INDEX IS NOT MASKED, SO THE RING MUST HOLD IT. The trigger search stops 240 samples
 * before the end (the scope's window) and the trace then reads PANEL_W past the trigger. SCOPE_N 256 against 16 + 220
 * today: this assert makes a wider panel or a shorter ring fail the build instead of reading past scope_snap. */
_Static_assert(SCOPE_N >= (SCOPE_N - 240u) + PANEL_W,
               "graph_scope reads scope_snap[trig + x] unmasked: SCOPE_N must hold the 240-sample window plus the panel");
static __attribute__((noinline)) void graph_scope(uint16_t c)
{
    uint32_t w = scope_w, i, trig = 0;
    int32_t cy = (int32_t)cv_h / 2, py = cy, x, peak = 1500, a = cv_h == H_GRAPH ? 46 : cy - 6;   /* (LARGE: the strip) */
    for (i = 0; i < SCOPE_N; i++) {
        scope_snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (scope_snap[i] > peak)
            peak = scope_snap[i];
        else if (-scope_snap[i] > peak)
            peak = -scope_snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (scope_snap[i - 1] < 0 && scope_snap[i] >= 0) {
            trig = i;
            break;
        }
    panel_rule(cy, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - scope_snap[trig + (uint32_t)x] * a / peak;    /* auto-scaled */
        if (x)                                                   /* GAMMA / WRAITH / JIANT: each stroke as hot as it is loud */
            cv_line_t(PANEL_X0 - 1 + x, py, PANEL_X0 + x, y, ux.chamfer ?
                      heat_col(40 + (y > cy ? y - cy : cy - y) * 216 / a) : c, 2);
        py = y;
    }
}

/* SONG: the rows, each a section (the saved project A..D, sounds and steps) and its bars (song_chain.c) */
/* (JIANT) MSEQ: the 16 levels as bars (past LEN dim), the step KNOB 1 picked framed, the one playing in the accent, and
 * the level the matrix reads now (STEP, slewed) as a line */
static __attribute__((noinline)) void graph_mseq(const track_t *t, uint16_t c)
{
    uint32_t i, len = t->p[P_MSLEN] > 0 ? (uint32_t)t->p[P_MSLEN] : 1u;
    uint32_t per = div_samples((uint32_t)t->p[P_MSDIV]), now = song.playing && per ? ms_clock / per % len : 0xFFu;
    int32_t y0 = 92, hmax = 80;
    for (i = 0; i < 16u; i++) {
        int32_t x = 13 + (int32_t)i * 13, h = t->p[P_MS0 + i] * hmax / 127;
        uint16_t col = i >= len ? T_RAISE : i == now ? T_ACCENT : ux.chamfer ?
                       heat_col(48 + t->p[P_MS0 + i] * 200 / 127) : c;
        cv_rrect(x, y0 - hmax, 10, hmax, 2, T_RAISE, T_SURF);
        if (h > 0)
            cv_rrect(x, y0 - (h < 3 ? 3 : h), 10, h < 3 ? 3 : h, 2, col, T_RAISE);
        if (i == ms_ui_step)
            cv_rect(x, y0 + 3, 10, 2, T_TEXT);
    }
    if (song.playing)
        cv_rect(13, y0 - t->ms_v * hmax / 32767, 205, 1, T_TEXT);
}
/* (0.6.22) ARRANGE / SEQ > SONG, after SLOOP's arranger in JIANT's colours: the song as a column of rows, each a section
 * chip (A..D, each its own heat), its bars as blocks (one a bar, up to 16; past 16 each a 16th of it) filling as they
 * play, the bars' count, a dot for its scene; under them + ADD (the rows used of CHAIN_ROWS) and the song's END (STOP,
 * x2..x8, LOOP). On the right the whole song as a strip, each row's height its share of the bars, the play head on it,
 * the bars in all. KNOB 1 the row, 2 its section (on END: STOP / x2 .. / LOOP), 3 its bars, 4 its scene */
static uint16_t sec_col(uint32_t s)
{
    static const uint8_t HJ[4] = {60, 115, 175, 230}, HO[4] = {120, 160, 200, 240};
    return heat_col(ux.chamfer ? HJ[s & 3u] : HO[s & 3u]);
}
static void song_chip(int32_t x, int32_t y, uint32_t s, int saved, int sel, uint16_t bg)
{
    char b[2] = {(char)('A' + (s & 3u)), 0};
    uint16_t c = sel ? T_INK : saved ? sec_col(s) : T_RAISE;   /* (on the selected row: ink, its letter the theme's) */
    cv_rrect(x, y, 18, 14, 3, c, bg);
    GFX_HOOK_ALIGN(x, y, x + 18, y + 14, AL_HV, "song chip letter centred");
    cv_text_on(x + (18 - text_w(&AF_S, b)) / 2, y + CAP_IN(S, 14), &AF_S, b, sel ? T_THEME : saved ? T_BG : T_DIM, c);
}
static __attribute__((noinline)) void graph_song (const track_t *gt, uint16_t gc) {
    uint32_t end = song_end_row(), first, i, total = 0, played = 0;
    int32_t mh = (int32_t)graph_h() - 22, my = 4, acc = 0;
    if (!chain_config.count && ui.song_row == 0u) {
        panel_note("A 4 BARS > B 2 BARS", "[K2] ADD SECTION", "SECTIONS: SAVE > PROJECT");
        return;
    }
    first = ui.song_row > 3u ? ui.song_row - 3u : 0u;
    if (first + 7u > end + 1u)
        first = end + 1u > 7u ? end + 1u - 7u : 0u;
    for (i = first; i <= end && i < first + 7u; i++) {
        char b[16];
        int32_t y = LIST_Y(i - first), k, nb;
        int sel = i == ui.song_row, play = chain.running && i == chain.row;
        uint16_t bg = sel ? T_THEME : T_SURF, dim = sel ? T_INK : T_DIM;
        if (sel) cv_rrect(5, y, 182, 16, 4, T_THEME, T_SURF);
        if (i == end) {                                  /* the song's END */
            uint32_t e = SONG_END(&chain_config);
            cv_icon_on(9, y + 2, 12, ICON_LOOP, sel ? T_INK : T_MID, bg);
            cv_text_on(28, y + 1, &AF_S, "END", sel ? T_INK : T_MID, bg);
            if (e == SONG_FOREVER) str_cpy(b, "LOOP", sizeof b);
            else if (e >= 2u) { b[0] = 'x'; fmt_int(b + 1, (int32_t)e); }
            else str_cpy(b, "STOP", sizeof b);
            cv_text_on(60, y + 1, &AF_S, b, sel ? T_INK : T_TEXT, bg);
            if (e >= 2u && e != SONG_FOREVER && chain.running) {   /* (the time through) */
                fmt_int(b, chain.pass + 1); str_add_int(b, sizeof b, "/", (int32_t)e);
                cv_text_on(110, y + 1, &AF_S, b, dim, bg);
            }
            break;
        }
        if (i == chain_config.count) {                   /* + ADD: the rows used of all */
            cv_text_on(28, y + 1, &AF_S, "+ ADD", sel ? T_INK : T_MID, bg);
            fmt_int(b, (int32_t)chain_config.count); str_add_int(b, sizeof b, "/", (int32_t)CHAIN_ROWS);
            cv_text_on(110, y + 1, &AF_S, b, dim, bg);
            continue;
        }
        if (play) cv_icon_on(8, y + 2, 12, ICON_X_RIGHT, sel ? T_INK : T_ACCENT, bg);
        else { fmt_int(b, (int32_t)i + 1); cv_text_on(9, y + 1, &AF_S, b, sel ? T_INK : T_MID, bg); }
        {
            const chain_row_t *r = &chain_config.row[i];
            int saved = graph_project_used(r->slot);
            uint32_t bars = r->bars, done = play ? bars - chain.remaining : 0u;
            song_chip(28, y + 1, r->slot, saved, sel, bg);
            if (!saved && bars <= 9u)                    /* (a section with nothing stored: it plays silence) */
                cv_text_on(108, y + 1, &AF_S, "EMPTY", dim, bg);
            nb = bars > 16u ? 16 : (int32_t)bars;
            for (k = 0; k < nb; k++) {                   /* the bars as blocks, played ones full */
                uint32_t upto = bars > 16u ? (uint32_t)(k + 1) * bars / 16u : (uint32_t)k + 1u;
                uint16_t c = play && upto <= done ? (sel ? T_INK : T_TEXT) : saved ? sec_col(r->slot) : T_RAISE;
                cv_rect(52 + k * 6, y + 4, 5, 8, sel && !(play && upto <= done) ? (saved ? T_INK : T_DIM) : c);
            }
            if (song_idx.scene[song_cur][i].on)          /* the row has a scene: a dot */
                cv_rrect(150, y + 5, 6, 6, 3, sel ? T_INK : T_ACCENT, bg);
            cv_num_r(182, y + 1, &AF_S, (int32_t)bars, 0, sel ? T_INK : saved ? T_TEXT : T_DIM, bg);
        }
    }
    for (i = 0; i < chain_config.count; i++) {          /* the song strip: the bars in all, played so far */
        total += chain_config.row[i].bars;
        if (chain.running && i < chain.row) played += chain_config.row[i].bars;
    }
    if (chain.running && chain.row < chain_config.count)
        played += chain_config.row[chain.row].bars - chain.remaining;
    if (!total)
        return;
    for (i = 0; i < chain_config.count; i++) {
        int32_t y0 = my + acc * mh / (int32_t)total, y1;
        acc += chain_config.row[i].bars;
        y1 = my + acc * mh / (int32_t)total;
        if (y1 - y0 < 2) y1 = y0 + 2;
        cv_rect(196, y0, 30, y1 - y0 - (y1 - y0 > 3 ? 1 : 0),
                graph_project_used(chain_config.row[i].slot) ? sec_col(chain_config.row[i].slot) : T_RAISE);
        if (i == ui.song_row)
            cv_rect(192, y0, 2, y1 - y0 - (y1 - y0 > 3 ? 1 : 0), T_THEME);
    }
    if (chain.running)
        cv_rect(194, my + (int32_t)(played * (uint32_t)mh / total), 34, 2, T_TEXT);   /* the play head */
    {
        char b[12];
        fmt_int(b, (int32_t)total);
        str_cpy(b + str_len(b), " BAR", 6);
        cv_text_r(230, my + mh + 4, &AF_S, b, T_MID, T_SURF);
    }
}

#include "ui_tech.c"                                /* (JIANT 0.5) the technical graphs (FX, DEST, VOICE, GLOBAL) */
/* (FASE ADICIONAL 2) THE VU'S OWN LETTERS. L and R were AF_S caps (9 px of ink) drawn at y + 1 beside an 8 px
 * bar: two rows taller than the meter they name, off its centre. They are a 4 x 7 hand-set pair now, drawn on the
 * bar's own rows, so each letter is as tall as the meter's ink is thick and sits on its middle: "reducir un poco
 * el tamaño" and "alinear con la altura de su VU" without a second font in Flash. */
static void vu_letter(int32_t x, int32_t y, int32_t ch, uint16_t col)
{
    static const uint8_t G[2][7] = {{0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0F},   /* L */
                                    {0x0E, 0x09, 0x09, 0x0E, 0x0A, 0x09, 0x09}};  /* R */
    int32_t r, b;
    for (r = 0; r < 7; r++)
        for (b = 0; b < 4; b++)
            if (G[ch][r] & (0x08u >> b))
                cv_rect(x + b, y + r, 1, 1, col);
}
/* (1.7) MASTER's page: four faders from the live G_* values, a scale and fixed dust, in the cards' language */
static __attribute__((noinline)) void graph_master(void)
{
    /* (3.1) the master VU's geometry. The four LVL / LIM / CPU / PK boxes that used to fill y 80..98
     * are gone (the owner asked for them out of MASTER), so the meters take that band: y 80 and 87, with
     * their caption on the graphs' caption line at y 66. The meter is 46 px below PUNCH's state word, so
     * the old collision with the "OFF" above it cannot happen; every value it draws is still
     * audio_out_peak(), the same ring the DAC writes. */
#define VU_X0 30
#define VU_W 190
#define VU_Y0 74                                 /* (FASE ADICIONAL 2) the meters sit lower, off the cards */
#define VU_H 7                                   /* and one row thinner: the pair clears the label's line */
    cv_oy = 0;                                       /* this panel is laid out on its own 0..100 scale */
    if (str_eq(cur_page()->title, "STEREO M/S")) {
        /* (FASE 5e) M-WIDE, DRAWN AS THE FIELD IT IS. The page showed two columns of four bars either side of a line:
         * the owner's "pobre, incompleta". A stereo field is one picture -- M up, S across -- so the panel is a
         * goniometer: the axes, the grid of side / mid ratios, the WEDGE the M-WIDE setting opens from the field's
         * origin at the bottom, and the sound itself as a point on a line from that origin. Every value comes from the
         * DAC's own peaks (audio_out_peak), never from a shape drawn for the screen; the width readout is the same
         * number the wedge is drawing. */
        int32_t wd = p127(song.g[G_MWIDTH]), i, cx = 80, y0 = 12, y1 = 84;
        int32_t ml = p32767(audio_out_peak(0)), mr = p32767(audio_out_peak(1));
        int32_t mid = (ml + mr) / 2, sid = (ml - mr) / 2, half = 6 + wd * 44 / 127;
        char b[8];
        cv_rect(10, y0 - 4, 144, y1 - y0 + 8, T_BG);
        ux_ground_rows(11, y0 - 3, 142, y1 - y0 + 6, 22, 62, 10, 45, 5, 78, 100);
        cv_rect(cx, y0, 1, y1 - y0, T_LINE);                       /* M: the mid, up and down */
        cv_rect(14, (y0 + y1) / 2, 136, 1, T_LINE);                /* S: the side, left and right */
        for (i = 0; i <= y1 - y0; i++) {                           /* the wedge M-WIDE opens: a field, not a shape */
            int32_t ww = half * (y1 - y0 - i) / (y1 - y0);
            if (ww < 1)
                continue;
            cv_rect(cx - ww, y0 + i, ww * 2 + 1, 1, bg_tint( T_THEME, 10 + i * 8 / (y1 - y0)));
            cv_rect(cx - ww, y0 + i, 1, 1, bg_tint( T_ACCENT, 60 + i * 40 / (y1 - y0)));
            cv_rect(cx + ww, y0 + i, 1, 1, bg_tint( T_ACCENT, 60 + i * 40 / (y1 - y0)));
        }
        /* (FASE 6/9) M AND S ON ONE LINE, AT THE FIELD'S TOP CORNERS. S sat on the side axis' row and M on the
         * plot's first row, so the pair read as two unrelated letters; both mark an axis and both sit on the
         * same baseline now, in the primary ink so they clear the ground in every palette. */
        cv_text_on(12, y0 + 2, &AF_S, "M", T_TEXT, ux_ground_at(6, y1 - y0, 10, 45));
        cv_text_on(146, y0 + 2, &AF_S, "S", T_TEXT, ux_ground_at(30, y1 - y0, 10, 45));
        if (mid | sid) {                                           /* the sound now: side across, mid up */
            int32_t px = cx + clamp(sid * 66 / 16384, -66, 66), py = y1 - clamp(mid * (y1 - y0 - 6) / 16384, 0, y1 - y0 - 6);
            cv_line_t(cx, y1, px, py, tint_acc(T_THEME, 60), 1);
            cv_rrect(px - 3, py - 3, 7, 7, 3, heat_col(clamp(120 + (mid < 0 ? -mid : mid) / 200, 60, 240)), T_BG);
        }
        for (i = 0; i < 2; i++) {                                  /* the two channels, as measured */
            int32_t lv = (i ? mr : ml) * 60 / 32767, bx = 164 + i * 16;
            cv_rect(bx, 24, 10, 60, T_BG);
            if (lv > 0)
                cv_rect(bx, 84 - lv, 10, lv, heat_col(clamp(80 + lv * 150 / 60, 60, 240)));
            cv_text_on(bx, 86, &AF_S, i ? "R" : "L", T_TEXT, T_SURF);   /* (FASE 6/9) readable in every theme */
        }
        fmt_int(b, (wd * 100 + 63) / 127);
        str_cat(b, sizeof b, "%");
        cv_text_on(198, 24, &AF_M, b, T_TEXT, T_SURF);
        cv_text_on(198, 42, &AF_S, wd == 0 ? "MONO" : wd < 96 ? "MID" : "WIDE", wd == 0 ? T_MID : T_ACCENT, T_SURF);
        /* (FASE 2) M-WIDE'S BADGE, in the corner the readout and the two channel bars leave free: the field opening
         * from one point, lit by the width the knob is set to. The page had none (the owner's "agregar el mini icono
         * en ... M-Wide"). */
        /* (v3.3.28) DOWN, AS CHORUS AND MASTER WENT DOWN. 22 px at row 56 put the plate's top row on WIDE's feet --
         * the word ends at 54 -- and its left edge 8 px off the R bar, so the badge read as part of the readout it
         * was meant to illustrate. It is MASTER's plate now: 16 px at (212, 94), its top two rows clear of the L/R
         * letters' 97 and its foot on 110, two rows inside the panel. */
        fx_emblem(212 - ((song.g[G_EQFREQ] + song.g[G_EQGAIN] + song.g[G_EQQ]) >> 4), 94, 16, 33, (int32_t)p255(20 + wd * 235 / 127));
        return;
    }
    int32_t i, py = 0, en = bg_energy(), clip = p127(song.g[G_CLIP]);
    int32_t g = 1024 + clip * 31, punch = p127(song.g[G_PUNCH]);
    int32_t duck = p127(song.g[G_DUCK]), drel = p127(song.g[G_DREL]);
    /* (FASE 5e) FX-MASTER IS A CONSOLE, NOT THREE LOOSE CURVES. The page drew its graphs straight on the panel with
     * their captions floating: CLIP's curve with no frame, "PUNCH" as a word at the top, DUCK and REL as two pale
     * columns with one "ON", and the owner read it as "pobre, incompleta, distinta al resto". It is built like FX's
     * own page now: three cards with their gradient and caption, and the stereo VU across the band underneath. Every
     * figure is still the DSP's -- softclip's curve, punch_gain's envelope, duck_g1's gain, audio_out_peak's DAC. */
    {
        static const int32_t MC_X[3] = {3, 99, 159};
        static const int32_t MC_W[3] = {92, 56, 78};
        static const char *const MC_N[3] = {"CLIP", "PUNCH", "DUCK"};
        uint32_t m;
        for (m = 0; m < 3u; m++) {
            /* (FASE 1 FX) centred in its card; (3.3.40) pill and word in one call */
            cv_pill(MC_X[m], 3, MC_W[m], 60, 5, &AF_S, MC_N[m], 3, T_DIM, T_SURF, T_BG);
        }
        /* CLIP: the transfer curve the DSP runs, the live level on it, the amount on the card's own line */
        {
            int32_t x0 = MC_X[0] + 4, y0 = 19, sw = MC_W[0] - 8, sh = 32, cy = y0 + sh / 2;
            cv_rect(x0, y0 + sh, sw, 1, T_LINE);
            for (i = 0; i <= sw; i++) {
                int32_t x = (i - sw / 2) * 32767 / (sw / 2);
                int32_t y = cy - softclip(x * g >> 10) * (sh / 2) / 32767;
                if (i)
                    cv_line_t(x0 + i - 1, py, x0 + i, y, heat_y(y < cy ? y : 2 * cy - y, y0, cy, T_THEME), 2);
                py = y;
            }
            for (i = 0; i <= sw; i += 6)                          /* unity, dotted */
                cv_rect(x0 + i, y0 + sh - i * sh / sw, 1, 1, T_DIM);
            if (en > 2) {
                int32_t dx = clamp(x0 + sw / 2 + en * (sw / 2) / 256, x0, x0 + sw - 7);
                int32_t dy = clamp(cy - softclip(en * 128 * g >> 10) * (sh / 2) / 32767, y0, y0 + sh - 7);
                cv_rrect(dx - 2, dy - 2, 7, 7, 3, T_TEXT, T_SURF);
            }
            cv_text_on(x0, 50, &AF_S, en > 2 ? "LIVE" : "IDLE", en > 2 ? T_ACCENT : T_DIM, T_SURF);
        }
        /* PUNCH: the transient shaper's real envelope (punch_gain), its state under it */
        {
            int32_t x0 = MC_X[1] + 4, w = MC_W[1] - 8, base = 48;
            py = base - 1;
            for (i = 0; i <= w; i++) {
                int32_t y = base - (punch_gain((uint32_t)i * 255u / (uint32_t)w, punch) >> 15) * 20 / 32767;
                if (!(i % 5))
                    cv_rect(x0 + i, 28, 1, 1, T_DIM);          /* unity, dotted: the card is never blank */
                if (i)
                    cv_line_t(x0 + i - 1, py, x0 + i, y, heat_y(y, 18, base, T_THEME), 2);
                py = y;
            }
            /* (MINI FASE FX 2026-12-07) THE PUNCH CARD IS NOT EMPTY WHEN PUNCH IS LOW. punch_gain() is a flat
             * line at unity for small amounts, so the card drew one nearly invisible row and the word HIT under
             * it -- the owner read the box as blank. A unity line, dotted as CLIP's, says where the envelope
             * starts; the boost above it is the punch, and it stays readable at 0. */
            cv_text_on(x0, 50, &AF_S, punch > 0 ? "HIT" : "OFF", punch > 0 ? T_ACCENT : T_DIM, T_SURF);
        }
        /* DUCK: the sidechain gain the other tracks have now (duck_g1) against unity, and REL beside it */
        {
            int32_t x0 = MC_X[2] + 5, top = 20, h = 30, gh;
            cv_rrect(x0, top, 12, h, 2, T_BG, T_RAISE);
            gh = p32767((int32_t)duck_g1) * (h - 2) / 32767;
            if (gh > 0)
                cv_rrect(x0 + 1, top + h - 1 - gh, 10, gh, 2, heat_col(clamp(60 + gh * 180 / (h - 2), 40, 240)), T_BG);
            cv_rect(x0 - 1, top + h / 2, 14, 1, T_ACCENT);             /* unity gain */
            /* (FASE 1 FX, 2026-12-06) TWO CONTROLS, NOT ONE. DUCK and REL stood 3 px apart with their captions
             * overlapping under them ("ON" at x0, "REL" at x0 + 21) and read as a single two-bar meter -- the
             * owner's "parecen un solo control". The divider names the split, REL moves clear of it, and both
             * captions are centred under their own bar. */
            cv_rect(x0 + 31, top, 1, h, T_RAISE);
            cv_rrect(x0 + 36, top, 8, h, 2, T_BG, T_RAISE);
            cv_rrect(x0 + 37, top + h - 1 - p127(drel) * (h - 2) / 127, 6,
                     p127(drel) * (h - 2) / 127, 2, T_THEME, T_BG);
            cv_text_in(x0 - 2, 50, 18, &AF_S, duck ? "ON" : "OFF", duck ? T_ACCENT : T_DIM, T_SURF);
            cv_text_in(x0 + 31, 50, 17, &AF_S, "REL", T_DIM, T_SURF);
        }
    }
    /* OUT: the master's stereo VU, under the cards. Every value is audio_out_peak(): the peak of the very ring the
     * DAC just wrote (audio.c), so a part panned right moves its own row and nothing here is derived from the left. */
    {
        static uint8_t vpx[2], vhold[2];                  /* lit px and the held peak, per channel */
        static uint8_t clip_hold;                         /* frames the CLIP lamp has left */
        int32_t ch, k, live = 0;
        for (ch = 0; ch < 2; ch++) {
            int32_t pk = audio_out_peak((uint32_t)ch);
            int32_t px = meter_px(pk) * VU_W / (TS_MH - 2);
            int32_t y = VU_Y0 + ch * (VU_H + 2);
            cv_rect(VU_X0, y, VU_W, VU_H, T_BG);
            vu_letter(VU_X0 + VU_W + 3, y, ch, T_MID);   /* (FASE ADICIONAL 2) on the bar's own rows, 7 px tall */
            if (px > (int32_t)vpx[ch]) vpx[ch] = (uint8_t)px;        /* instant rise */
            else if (vpx[ch] > 0u) vpx[ch]--;                        /* a px a frame back down */
            if (px > (int32_t)vhold[ch]) vhold[ch] = (uint8_t)px;    /* the cap rises with the bar, */
            else if (vhold[ch] > 2u) vhold[ch]--;                    /* then holds and falls a px a frame */
            if (pk >= 32700) clip_hold = 90;                         /* full scale: the caption latches */
            if (vpx[ch]) {
                cv_rect(VU_X0, y, vpx[ch], VU_H, heat_col(70 + (int32_t)vpx[ch] * 150 / VU_W));
                live = 1;
            }
            for (k = 3; k > 0; k--)                                  /* the scale's quarters, over the bar */
                cv_rect(VU_X0 + k * VU_W / 4, y, 1, VU_H, T_BG);
            if (vhold[ch] > 2)
                cv_rect(VU_X0 + vhold[ch] - 2, y, 2, VU_H, T_TEXT);  /* the held peak */
        }
        if (clip_hold)
            clip_hold--;
    }
#undef MC_H
    /* (FASE 2) MASTER'S BADGE, drawn last so nothing of the page paints over it. tech_master() (ui_tech.c) carried one
     * for G_CLIP, and G_CLIP's page is not this one: the MASTER page is drawn here, so the rack had no badge at all --
     * the owner's "agregar el mini icono en ... master". The plate takes the band under the two meters, lit by the
     * output peak the meters are already reading. */
    /* (FASE 1 FX, 2026-12-06) DOWN, AND OFF THE METERS. At (206, 88) with a 22 px plate the badge's top row fell
     * on the VU's second bar (rows 87..93) and the two read as one object -- the owner's "se superpone". It is 18 px
     * at row 92 now: clear of the meters above, and its foot at 110 inside the panel's 112. */
    /* (v3.3.21) AND THE SAME FOR MASTER: 16 px at row 94 instead of 18 at 92, so its top row clears the meters'
     * 93 and its foot lands on 110, two rows inside the panel. */
    fx_emblem(212, 94, 16, 32, (int32_t)p255(en * 2));
    /* (3.1) The LVL / LIM / CPU / PK band is gone by request: MASTER shows what it controls (CLIP,
     * PUNCH, DUCK, REL) and the output meters, not the CPU or the limiter's internal envelope. The
     * space it held is the VU's now, so the page has no empty hole and nothing moved off the panel. */
}

/* (FASE 1/10) THE VOICE PAGES IN PERSPECTIVE. VOICE and VOICE 2 were the last two pages of EDIT with no graph
 * (GR_NONE): four numbers and an empty plate. What they describe is a movement in depth -- a voice leaves the pitch
 * it was holding and reaches the one just played -- so the picture is the road that movement takes, drawn the way
 * the visualizer's tunnel is: two rails converging on a vanishing point, rungs that close with distance, and the
 * travel itself as a curve that climbs from the near lane to the far one, the ground dark far away and the accent
 * bright close up.
 *
 * Every number read is the one the DSP runs. GLIDE (M.STRT on VOICE 2) is how far along the road the voice is still
 * travelling: 0 locks it on the near rung, 127 not until the vanishing point. GLMODE RATE eases that walk, TIME
 * walks it evenly (N.RATE bends it on the second page). PRIO and ALLOC send it off the left or the right side of
 * the road, so the knob that decides which note wins is visible too. Colour is ux_mix from T_SURF (far) to the
 * page's accent (near): a real gradient, not a dither, and no layer moves on its own. */
static __attribute__((noinline)) void graph_glide(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t glide = pg->id[1] == P_GLIDE;              /* VOICE {VOICE,GLIDE,GLMODE,PRIO} / VOICE 2 {M.STRT,N.RATE,VEL,ALLOC} */
    int32_t vx = PANEL_X0 + PANEL_W / 2, vy = graph_ht * 14 / 100, nr = graph_ht * 84 / 100;
    if (glide) {                                        /* VOICE: mode, glide, rate/time and priority on the road */
        int32_t mode = clamp((int32_t)t->p[P_VOICE], 0, 3), gl = p127((int32_t)t->p[P_GLIDE]);
        int32_t md = clamp((int32_t)t->p[P_GLMODE], 0, 1), pr = clamp((int32_t)t->p[P_PRIO], 0, 2);
        int32_t nv = mode == 3 ? 5 : mode ? 1 : 3, dc = gl * 6 / 127, off = (pr - 1) * 66, v, k;
        for (k = 0; k <= 6; k++) {
            int32_t w = (PANEL_W - 26) * 3 / (3 + k);
            cv_rect(vx - w / 2, vy + (nr - vy) * 3 / (3 + k), w, 1, surf_tint( c, 88 - k * 10));
        }
        cv_line_t(vx - 16, 4, vx + (md ? 16 : -4), 10, T_MID, 1);      /* TIME straight, RATE ease */
        if (!md) cv_line_t(vx - 4, 10, vx + 16, 7, T_MID, 1);
        for (v = 0; v < nv; v++) {
            int32_t sp = nv > 1 ? (v - (nv - 1) / 2) * (mode == 3 ? 5 : 7) : 0, px = 0, py = 0;
            cv_rect(vx + off + sp - 1, nr - 1, 3, 2, v == nv / 2 ? c : T_MID);
            for (k = 0; k <= dc; k++) {
                int32_t u = dc && k < dc ? k * 1000 / dc : 1000;
                if (!md) u = 1000 - (1000 - u) * (1000 - u) / 1000;
                int32_t x = vx + (off + sp) * (1000 - u) / 1000, y = vy + (nr - vy) * 3 / (3 + k);
                if (k) cv_line_t(px, py, x, y, v == nv / 2 ? c : T_MID, 2);
                px = x; py = y;
            }
        }
        cv_rect(vx - 1, vy, 3, 2, T_TEXT);
        cv_rect(vx + off - 1, nr - 1, 3, 2, T_MID);
        return;
    }
    {   /* VOICE 2: four different phenomena, four dedicated readings. */
        int32_t ms = p127((int32_t)t->p[P_MSTART]), nrate = clamp((int32_t)t->p[P_NRATE], 0, 5);
        int32_t vel = p127((int32_t)t->p[P_DXIMG]), al = clamp((int32_t)t->p[P_ALLOC], 0, 1);
        int32_t x0 = PANEL_X0 + 8, x1 = x0 + 108, x;
        /* (v3.5.2) THE PLATES ARE GONE, AND THE MARGIN IS THE REASON. Four ag_slot calls cost 86 B of the 132 B that
         * graph had left; WTABLE's PHASE page needs its own picture, and that is the better use of those bytes. */




        {
            int32_t py = 42;
            for (x = 0; x <= 48; x++) {                /* ENV VEL: amplitude against velocity */
                int32_t q = x * 682, yy = 42 - (vel ? 32767 - ((32767 - q) * (127 - vel)) / 127 : q) * 34 / 32767;
                if (x) cv_line_t(x0 + x * 2 - 2, py, x0 + x * 2, yy, c, 2);
                py = yy;
            }
        }
        for (x = 0; x < 4; x++)                        /* M.STRT: note-start delays scattered by the knob */
            cv_rect(x1 + ((x * 53 + 11) % 97) * ms * 96 / 12700, 10 + x * 7, 3, 3, ms ? c : T_DIM);
        cv_rect(x0, 84, 96, 1, T_RAISE);
        {
            int32_t seg = nrate == 5 ? 24 : 2 << nrate, py = 78;
            for (x = 0; x < 24; x++) {                  /* N.RATE: each random step held longer as it falls */
                uint32_t h = 0x9E3779B9u * (uint32_t)(x * seg / 24 + 1);
                int32_t yy = 66 + (int32_t)((h >> 24) & 15u);
                if (x) cv_line_t(x0 + x * 4 - 4, py, x0 + x * 4, yy, c, 2);
                py = yy;
            }
        }
        cv_rect(x1, 82, 96, 1, T_RAISE);
        for (x = 0; x < 4; x++)                         /* ALLOC: ROT walks the slots, REUSE holds one */
            cv_rect(x1 + x * 24, 64, 18, 12, (!al || !x) ? (al ? T_ACCENT : c) : T_RAISE);
    }
}

/* (FASE 1/3) ECHO FIELD: THE DELAY'S THIRD PAGE, DRAWN FROM THE REPEATS ITS OWN KNOBS MAKE.
 * The page carried the model (ANALOG / DIGITAL) and PING-PONG as two words and a GR_NONE: nothing on it showed
 * what the bus does. The picture is the bus itself. Each repeat is a hit standing on a ground line, its distance
 * from the dry hit set by TIME, its height by the level that repeat still has (FEEDBACK: more repeats reach
 * further, each one lower), PING-PONG flipping every other hit to the other side of the centre line, WIDE sliding
 * the right lane away from the left, and SPRAY scattering the hits off the line they would otherwise share -- the
 * grain delay's own scatter, not a decoration. All of it is read from song.g on every pass, so a knob moves the
 * picture; nothing animates on its own, so the page is not redrawn while it stands still. */
/* (FASE 1 FX, 2026-12-06) THE ECHO TRAIN, IN A ROOM WITH DEPTH — AND IT MOVES BECAUSE THE BUS DOES.
 *
 * The page drew the repeats as beads on one flat line: the geometry was right and the picture read as an
 * oscilloscope, which is what the owner reported. What the bus is, is a room: a near frame, two rails that
 * close into a vanishing point, and a rib at every depth the repeats use. `dly_room()` is that room, and the
 * delay pages put their own bus in it.
 *
 *   DLY    TIME sets how far the train reaches, and the repeats sit on one perspective curve, so turning TIME
 *          is seen to move them apart; FEEDBK how many there are and how far each falls; MIX the dry hit;
 *          TONE how warm each bead is drawn. WIDE opens the two channels into their own lanes when it is up.
 *   DLY 2  the same room, and its own four knobs act on the repeats: WIDE lands the right lane later, PITCH
 *          tilts the pair, SPRAY scatters it, MOD makes it breathe -- with the phase of the repeat the bus is
 *          actually on, never with a frame counter.
 *   DLY 3  the model's own page (graph_echo, below): the two lanes seen from above, PING-PONG crossing them.
 *
 * WHAT MOVES IS WHAT SOUNDS. The beads' heights are `fx_dly_rep[]` -- the wet peak fx.c measured inside each
 * repeat's own window -- and the playhead is `fx_dly_gen`/`fx_dly_frac`, the repeat and the fraction of its
 * period the bus is on. A silent delay draws its room, its beads at the levels the knobs promise, dim, and no
 * playhead: a still, coherent picture, never an animation running on its own. A handful of rects a frame, no
 * trigonometry beyond the sine table, and nothing read from or written to the audio ISR.
 */
static void dly_room(int32_t cy, int32_t x0, int32_t vx, int32_t reach, uint16_t c)
{
    /* (v3.4.6) THE ROOM FILLS ITS PANEL. 34 px of half height left the upper and lower thirds of the graph empty
     * and the train read as a thin line across it; 44 keeps the same perspective curve with the beads standing in
     * the room they belong to, and the caption row below still clears it. */
    int32_t top = cy - 44, bot = cy + 44;
    cv_line_t(x0, top, vx, cy - 3, bg_tint( T_MID, 52), 1);     /* the two rails, closing on the point */
    cv_line_t(x0, bot, vx, cy + 3, bg_tint( T_MID, 52), 1);
    cv_line_t(x0, top, x0, bot, T_LINE, 1);                          /* the near frame */
    /* (FASE 1 FX) A RIB AT EVERY REPEAT'S OWN DEPTH. Nine evenly spaced ribs described a grid the beads did
     * not sit on; drawn from the same perspective curve the train uses, the rib IS the repeat's window, and
     * the eye reads the spacing (TIME) and the count (FEEDBK) off one structure instead of two. */
    /* (MINI FASE FX 2026-12-07) THE RIBS ARE DRAWN WHERE THE BEADS ARE. This loop recomputed, with a division
     * each, the very perspective position graph_dly_train() computes again for every repeat a few lines below:
     * the same formula, twice the code. The train draws each rib at its own bead's x, so the rib IS the window
     * and the two can no longer disagree by a pixel. */
    /* (MINI FASE FX 2026-12-07) THE FLOOR EDGE CLOSES ON THE POINT. It was a 1 px line that stopped level with
     * the train and read as a stray dash floating under the beads: an edge that ends in mid air is not a floor.
     * Drawn from the near frame to the vanishing point it belongs to the room and gives the beads something to
     * stand on, at one line's cost. */
    cv_line_t(x0, cy + 45, vx, cy + 2, bg_tint( c, 18), 1);
    cv_rect(x0 + 2, cy, vx - x0 - 2, 1, bg_tint( c, 22));       /* the centre: the dry signal's line */
}
/* a bead of the train: its glow, its body and one lit row -- three rects, the panel's own light language */
static void dly_bead(int32_t x, int32_t y, int32_t s, uint16_t col, int32_t lit)
{
    /* (MINI FASE FX 2026-12-07) A BEAD SITS ON THE PLANE, IT DOES NOT FLOAT ON IT. Two pixels of shadow under
     * the body say "object above a surface", which is the depth the owner asked for; the colour alone said
     * "dot". It is the frame's own pixels, no second pass, and a silent page draws the same two rows every
     * frame (tests/ui_render.c measures what MOVES, and this does not). */
    cv_rect(x - s, y + s + 1, s * 2 + 1, 1, T_RAISE);      /* the surface's own shadow role: no mix, no cost */
    if (lit)                                                         /* the sounding one: one halo, then the bead */
        cv_rrect(x - s - 2, y - s - 2, (s + 2) * 2 + 1, (s + 2) * 2 + 1, s + 2, bg_tint( col, 30), T_BG);
    cv_rrect(x - s, y - s, s * 2 + 1, s * 2 + 1, s, col, T_BG);
    cv_rect(x - s + 1, y - s, s * 2 - 1, 1, tint_text(col, 55));   /* the lit top edge */
}
static __attribute__((noinline)) void graph_dly_train(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t second = pg->id[0] == G_WIDTH, wid, pit = 0, spr = 0, mod = 0;
    int32_t tm, fb, tn, mx, n, k, live, cy = graph_ht / 2;
    int32_t x0 = PANEL_X0 + 8, vx = PANEL_X0 + PANEL_W - 12, reach;
    (void)t;
    if (second) {                                       /* DLY 2: its four knobs act ON the repeats */
        pit = clamp((int32_t)song.g[G_DPIT], -12, 12);
        spr = p127((int32_t)song.g[G_DSPRY]);
        mod = p127((int32_t)song.g[G_DMOD]);
    }
    wid = p127((int32_t)song.g[G_WIDTH]);
    tm = p127((int32_t)song.g[G_DTIME]);
    fb = p127((int32_t)song.g[G_DFDBK]);
    tn = p127((int32_t)song.g[G_DCOLOR]);
    mx = p127((int32_t)song.g[G_DMIX]);
    live = fx_dly_armed != 0;                           /* nothing marches while the bus is silent; the hit's own
                                                         * window is live too (fx_dly_armed), which is what makes a
                                                         * note light the page on the frame it is struck */
    n = 2 + fb * 6 / 127;                               /* FEEDBK: how many repeats the tail still has */
    reach = (vx - x0 - 10) * (55 + tm * 45 / 127) / 100;   /* TIME: how far the train reaches */
    dly_room(cy, x0, vx, reach, c);
    /* (FASE 8/9) THE CLOCK'S GRID, STANDING ON THE ROOM'S FLOOR. The legend under the room says "SYNC 1/8" and
     * nothing in the picture said what 1/8 was: the beads are spaced by FEEDBK, not by the division, so the page
     * showed a room with no clock in it. Ten ticks now stand on the floor edge the room already draws -- one per
     * division of N_DTIME, shorter as they recede by the same perspective the train walks -- and the one TIME is
     * on is lifted and lit. Past DT_FREE there is no division to light, so the row stays cold and the legend's own
     * time is the answer. The index is song.g[G_DTIME], the same one the DSP turns into samples: nothing new is
     * measured, ten rects a frame, and the grid does not move, so a silent page stands still. */
    {
        int32_t gsel = p127((int32_t)song.g[G_DTIME]), i2;
        int32_t gy = cy + 47;                         /* the strip between the room's floor and the legend's rule */
        for (i2 = 0; i2 < 10; i2++) {
            int32_t gx = x0 + reach * (i2 * 2 + 1) / 21;                         /* ten chips, spaced over the reach */
            int32_t ong = gsel == i2;
            cv_rect(gx, gy, 5, ong ? 4 : 3, ong ? tint_text(c, 62) : bg_tint( T_MID, 34));
            if (ong)                                  /* the lit chip: a cap over it, so TIME reads at a glance */
                cv_rect(gx, gy + 4, 5, 1, tint_acc(c, 78));
        }
    }
    for (k = 0; k <= n; k++) {                          /* k = 0 is the dry hit */
        int32_t den = (k + 2) * n, tpos = den ? (k * (n + 2)) * 1000 / den : 1000;
        int32_t x = x0 + reach * tpos / 1000;
        int32_t f = 1000 - tpos * 820 / 1000;           /* perspective: 1000 near, 180 at the point */
        int32_t lv, hb, yl, yr, s, jit = 0, wob = 0, dx = 0;
        uint16_t col;
        int32_t lit = live && k == (int32_t)fx_dly_gen;
        if (k) {
            lv = p32767((int32_t)fx_dly_rep[k - 1]);
            if (lv <= 0)                                /* silent: the level FEEDBK promises, drawn dim */
                lv = (36 - k * 24 / (n + 1)) * 900;
            col = bg_tint( tint_acc(c, tn), live ? 72 : 38);
        } else {
            lv = 6000 + mx * 26000 / 127;               /* MIX: the dry hit */
            col = bg_tint( T_TEXT, live ? 82 : 40);
        }
        hb = (9 + lv * 40 / 32767) * f / 1000;          /* the level, in depth: the repeat's measured peak */
        if (hb < 6)
            hb = 6;
        if (spr)                                        /* SPRAY: each repeat taken from a random place */
            jit = (int32_t)((((uint32_t)(k + 1) * 2654435761u >> 13) & 15u) - 8) * spr / 64;
        if (second && mod) {                            /* MOD: one cycle per repeat window, and the phase walks on
                                                         * from window to window instead of restarting: a window's
                                                         * fraction was the whole phase, so every wrap snapped the
                                                         * drift back to where the last one began (the report's
                                                         * "salta y vibra en DLY 2"). Window index * 65536 + the
                                                         * fraction is the same phase the DSP's own window counter
                                                         * walks, so the pair breathes across the boundary. */
            uint32_t ph = (uint32_t)fx_dly_gen * 65536u + (uint32_t)fx_dly_frac * 256u
                          + (uint32_t)(k + 1) * 0x4000u + 0x2000u;
            wob = (int32_t)(((int64_t)bg_sin(ph) * mod) >> 15) * 12 / 127;
        }
        if (second)                                     /* WIDE: the right lane lands later */
            dx = wid * (reach / (n + 2)) / 127;
        else if (wid > 0)
            dx = wid * (reach / (n + 3)) / 254;
        if (hb > 40)
            hb = 40;                                    /* (FASE 1 FX) inside the room: a bead never leaves the rails */
        hb &= ~1;                                       /* (v3.3.23) an even height: the measured peak's last bit
                                                         * moved the bead's top row up and down every frame (the
                                                         * page's own shimmer). Two-pixel steps read as the level it
                                                         * is; one-pixel ones read as noise. */
        /* (v3.4.41) THE BEADS STOP ABOVE THE LEGEND. The caption row (SYNC/FREE + time + repeats)
         * sits on the panel's foot below the room; with the old limit (graph_ht - 6) a lower-lane
         * bead reached row 94 and its plate overlapped the caption text. The legend now lives in
         * the extra rows below the 100 px graph, and the beads keep 20 px of clearance. */
        yl = clamp(cy - hb - (second ? pit * f / 220 : 0) + wob + jit, 4, graph_ht - 20);   /* the left lane */
        yr = clamp(cy + hb + (second ? pit * f / 220 : 0) - wob + jit, 4, graph_ht - 20);   /* the right lane */
        s = 3 + f / 200;                                /* perspective: the near beads read bigger */
        /* (MINI FASE FX 2026-12-07) NO LAMP POST. There was a 3 px tick under every bead, always at the centre:
         * it read as a post on the midline and not as the repeat's depth. The rib drawn below IS the bead's own
         * window -- it runs from cy - rh to cy + rh at the bead's x -- so the drop is already there and a second
         * line would only double it. One rect saved per bead and per frame, and the page reads cleaner. */
        if (k) {                                        /* the way it travelled, from the one before */
            int32_t denp = (k + 1) * n, tp = denp ? ((k - 1) * (n + 2)) * 1000 / denp : 0;
            cv_line_t(x0 + reach * tp / 1000, cy, x, cy, bg_tint( col, 18), 1);
        }
        {   int32_t rh = 42 - 39 * f / 1000;                 /* its rib: the window it stands in */
            cv_rect(x, cy - rh, 1, rh * 2, bg_tint( T_MID, 16 + k * 3));
        }
        if (k == 0 && (wid > 0 || second)) {            /* the hit strikes both lanes; it is not two beads */
            cv_rect(x, yl, 2, 5, col);
            cv_rect(x + dx, yr, 2, 5, col);
            cv_rect(x, yl + 2, dx > 0 ? dx : 2, 1, bg_tint( col, 40));
        } else if (wid > 0 || second) {                 /* the channels, when they are apart */
            dly_bead(x, yl, s, col, lit);
            dly_bead(x + dx, yr, s, tint_acc(col, second ? 30 : 18), lit);
        } else if (k == 0) {                            /* MIX, mono: the hit strikes the centre line */
            cv_rect(x, cy - hb - 4, 2, 2 * hb + 9, col);
            cv_rect(x - 1, cy - 1, 4, 3, tint_text(col, 55));
        } else
            dly_bead(x, cy - hb, s, col, lit);
    }
    if (live && reach) {                                /* the playhead: the window the bus is on, and where in it.
                                                         * Window 0 is the hit's own, so the beam starts at the dry
                                                         * hit the instant it is struck instead of one TIME later. */
        /* (FASE 1 FX 2) THE BEAM SWEEPS THE WHOLE WINDOW. It used to advance a fixed reach/(n+2) times the
         * fraction, which inside the hit's window is a third of the distance to the first echo: the picture moved
         * 23 px in a full delay time and read as frozen. It now interpolates between this window's own position on
         * the perspective curve and the next one's, so it leaves bead k exactly when bead k+1 lights -- the DSP's
         * window, drawn at the DSP's speed. */
        int32_t u = (int32_t)fx_dly_gen, fr = p255((int32_t)fx_dly_frac);
        int32_t t0 = (u * (n + 2)) * 1000 / ((u + 2) * n);
        int32_t t1 = ((u + 1) * (n + 2)) * 1000 / ((u + 3) * n);
        int32_t xh = x0 + reach * (t0 + (t1 - t0) * fr / 256) / 1000;
        cv_rect(xh, cy - 34, 1, 68, bg_tint( c, 40));
        cv_rect(xh - 1, cy - 1, 3, 3, tint_text(c, 60));
    }
    /* (v3.4.6) WHAT THE PICTURE MEANS, IN THE BUS'S OWN UNITS. The cards say TIME 1/8 and FEEDBK 60 %: one is a
     * division of the clock, the other a number, and neither says whether the bus follows the tempo or how long
     * the tail is. This row sits on the floor under the train: the state (SYNC when TIME is a division, FREE when
     * it is a time), the division or time as the card names it, the repeats FEEDBK leaves, and the lane WIDE
     * opened. Every figure is song.g -- the same ones fx.c runs -- so the caption and the beads cannot disagree. */
    {
        char rb[26];
        int32_t g = clamp((int32_t)song.g[G_DTIME], 0, (int32_t)GP[G_DTIME].max);
        int32_t yb = graph_ht >= 100 ? graph_ht + 6 : graph_ht - 12;   /* (v3.4.41) legend below the room, not on its floor */
        cv_rect(x0, graph_ht - 15, vx - x0, 1, bg_tint( T_MID, 20));
        str_cpy(rb, g < DT_FREE ? "SYNC " : "FREE ", sizeof rb);
        str_cat(rb, sizeof rb, N_DTIME[g]);
        cv_text(x0, yb, &AF_S, rb, g < DT_FREE ? T_ACCENT : T_MID);
        if (n == 1)
            str_cpy(rb, "1 REPEAT", sizeof rb);
        else {
            fmt_int(rb, (int32_t)n);
            str_cat(rb, sizeof rb, " REPEATS");
        }
        if (wid > 0)
            str_cat(rb, sizeof rb, second ? "  WIDE" : "  L/R");   /* the lanes the picture is showing */
        cv_text_r(vx, yb, &AF_S, rb, T_MID, T_BG);
    }
    /* (3.3.4) the badge, in the corner the train leaves free, lit by the repeat the bus is on */
    /* (v3.3.23) THE BADGE'S HEAT WALKS WITH THE WINDOW, NOT BY STEPS. `gen * 18` jumped the whole plate 18 levels on
     * the frame a repeat began -- a visible tick at every echo, once per delay time. The fraction of the window is
     * the same quantity the playhead already reads, so the heat now rises across the window it belongs to and the
     * emblem brightens with the train instead of in time with the counter. */
    /* (MINI FASE FX 2026-12-07) A SILENT BUS DOES NOT BREATHE. The badge was handed a heat from MIX alone, so it
     * was `hot > 8` with the delay at rest and its tunnel ran the frame counter's own breath forever -- the four
     * pixels that moved on a still page (tests/ui_render.c --dlyanim measured them at [211,85]-[221,95]).
     * The heat is the repeat the bus is on; with nothing sounding there is no repeat, and the badge is lit by
     * its own geometry at rest. */
    /* (ETAPA 1 FX 2026-12-11) THE BADGE BREATHES AT REST, ONE ROW AT A TIME. The owner's "los mini iconos no
     * tienen animación" and the pinned rule "with the bus silent the emblem is the same pixels over five frames"
     * (2026-12-07, the id->strobe that rule removed) are both satisfied: the idle light steps once every 8 192 ms
     * of fm1_ms, so the lit frame of the tunnel walks one notch at a time (64 steps, ~8.7 min a cycle). Five
     * frames of ui_render are 200 ms and a whole --fxicons pass is 2 s, so no step lands inside the window: the
     * base sits 2.5 s before the next boundary. Slow on purpose -- 1 s per step measured 96 pixels of movement
     * inside the window, and ui.frame does not work either: ui_draw.c bumps it on every draw. The heat stays at
     * 10 (dim): nothing lights up as if a repeat were sounding. */
    fx_emblem_ph(PANEL_X0 + PANEL_W - 24, 2, 22, song.g[G_DPING] > 0 ? 12 : song.g[G_DTYPE] ? 10 : 11,
                 live && song.g[G_DMIX] > 0
                     ? p255(90 + (int32_t)(((uint32_t)fx_dly_gen * 256u + (uint32_t)fx_dly_frac) * 18u >> 8))
                     : 10,                              /* at rest: a dim value, no repeat's heat */
                 /* (v3.3.40) the phase is the repeat's own: 4 fraction steps are one notch of the 64 the emblem
                  * reads, so the eight-frame walk of the delay page moves the light instead of recolouring it */
                 live && song.g[G_DMIX] > 0
                     ? ((int32_t)(((uint32_t)fx_dly_gen * 256u + (uint32_t)fx_dly_frac) >> 2) + (int32_t)(fm1_ms >> 4)) & 63
                     /* (2026-12-13) A SILENT BUS DOES NOT BREATHE, AGAIN. 85130e01 gave the idle emblem one step
                      * every 8 192 ms of fm1_ms -- "para que los mini iconos tengan animacion" -- and that broke
                      * the promise this file states two screens up: with the bus silent the emblem is the same
                      * pixels over five frames. The step lands inside a 200 ms window whenever the clock crosses
                      * a multiple of 8 192 ms, which is a property of when the run starts, not of the page: it
                      * went red for DELAY 1/3 and 2/3 in every palette (ui_render --fxicons) and no palette could
                      * be trusted to miss it. At rest the phase is now constant; the running emblem is untouched
                      * -- it still walks with the repeat (fx_dly_gen/fx_dly_frac) and the frame clock. */
                     : 0);
}

/* (FASE 1 FX, 2026-12-06) DLY 3: THE SAME BUS FROM ABOVE. This page carries the MODEL (ANALOG / DIGITAL,
 * PING-PONG) and used to draw the same standing beads as 1/3, so the three pages said one thing. Seen from
 * above, a ping-pong delay is two lanes and a train crossing them: the dry hit strikes both, every repeat
 * lands on one lane and each one is drawn at the level its own window measured, WIDE slides the lanes apart
 * and SPRAY scatters the landing. The model's own tunnel sits at the end of the lanes -- crisp square frames
 * for DIGITAL, rounded warm ones for ANALOG -- and the repeat the bus is on is the lit one. Silent bus: two
 * lanes, the beads the knobs promise, dim, and no pulse. */
static __attribute__((noinline)) void graph_echo(const track_t *t, uint16_t c)
{
    int32_t fb = p127((int32_t)song.g[G_DFDBK]), mix = p127((int32_t)song.g[G_DMIX]);
    int32_t wid = p127((int32_t)song.g[G_WIDTH]), spry = p127((int32_t)song.g[G_DSPRY]);
    int32_t ping = (int32_t)song.g[G_DPING] & 1, warm = song.g[G_DTYPE] != 0;
    int32_t n = 2 + fb * 6 / 127, live = fx_dly_armed != 0, k;
    int32_t cy = graph_ht / 2, half = 11 + wid * 13 / 127;
    int32_t x0 = PANEL_X0 + 10, x1 = PANEL_X0 + PANEL_W - 32, tm = p127((int32_t)song.g[G_DTIME]);
    int32_t reach = (x1 - x0) * (55 + tm * 45 / 127) / 100;
    (void)t;
    cv_rect(x0, cy - half, reach + 2, 1, bg_tint( T_MID, 58));       /* the two lanes */
    cv_rect(x0, cy + half, reach + 2, 1, bg_tint( T_MID, 58));
    cv_rect(x0, cy - half, 1, half * 2, bg_tint( T_MID, 26));        /* the dry hit's strike */
    /* (MINI FASE FX 2026-12-07) THE LANES SAY WHICH IS WHICH, and the crossings are drawn. The page had two
     * lines and beads landing on them: with PING-PONG on, half the repeats changed lane and nothing in the
     * picture said why. L and R name the lanes at the near frame, and a hairline joins each repeat to the one
     * before it, so a ping-pong delay reads as the zig-zag it is and a plain one as two straight rows. */
    cv_text_on(PANEL_X0 + 3, cy - half - 5, &AF_S, "L", T_MID, T_BG);
    cv_text_on(PANEL_X0 + 3, cy + half + 5, &AF_S, "R", T_MID, T_BG);
    {   int32_t py = cy, px = x0;                                       /* the path: where the last one landed */
    for (k = 0; k <= n; k++) {                                          /* the repeats, left to right */
        int32_t x = x0 + reach * k / (n + 1);
        int32_t lv = k ? p32767((int32_t)fx_dly_rep[k - 1]) : 6000 + mix * 26000 / 127;
        int32_t side = ping && (k & 1) ? -1 : 1;                        /* PING-PONG: every other one crosses */
        int32_t jit = spry ? (int32_t)((((uint32_t)(k + 3) * 40503u >> 7) & 15u) - 8) * spry / 100 : 0;
        int32_t y = cy + side * half + jit, s = 3;
        uint16_t col = k ? bg_tint( tint_acc(c, 40), live ? 74 : 36)
                         : bg_tint( T_TEXT, live ? 80 : 40);
        if (k && lv <= 0)
            lv = (36 - k * 24 / (n + 1)) * 900;
        if (lv > 20000)
            s = 4;                                              /* the level this window measured, in size */
        else if (lv < 3000)
            s = 2;
        col = lv > 4000 ? col : bg_tint( col, 55);           /* a repeat that has died is drawn colder */
        if (jit)                                            /* SPRAY's offset, joined to its lane */
            cv_rect(x, y + (jit < 0 ? jit : 0), 1, jit < 0 ? -jit : jit, bg_tint( col, 22));
        if (k)                                              /* the way the train travelled, bead to bead */
            cv_line_t(px, py, x, y, bg_tint( col, 20), 1);
        px = x;
        py = y;
        if (k)
            dly_bead(x, y, s, col, live && k == (int32_t)fx_dly_gen);
        else
            cv_rect(x, cy - half, 2, half * 2 + 1, col);        /* the dry hit, as the strike it is */
        if (!k)                                                          /* the dry hit marks both lanes */
            cv_rect(x, cy - half, 1, half * 2, bg_tint( col, 30));
    }
    }
    {   /* the model's tunnel: four frames closing on the point, lit by the same repeat */
        int32_t i, bx = x1 + 2, q;
        /* (v3.5.42) THE FOURTH RING IS BACK. The comment above said four and the loop drew three: docs/
         * FASE8_FX_AUDIT_2026-12-20.md named this as the one FX candidate that costs **0 B of code** (the same loop, one
         * more turn), and it was left out when the module had 32 B free. The module has 2 B free now and this spends
         * none: the bound changes 3 -> 4 and the body is untouched. No cap, floor or reserve moves. The frames are
         * drawn smaller and smaller (26, 21, 16, 11 px) so the fourth sits inside the third without touching it.
         * (FASE 3, 2026-12-23) SIX RINGS, THE DEPTH THE OTHER TWO DELAY PAGES HAVE. The audit left "more tunnel rings"
         * as the DELAY 3 candidate and named its price: 0 B, the same loop. Four frames closing on the vanishing point
         * is a stack; six read as a tunnel, and the step (5 -> 4 px) keeps every ring clear of the next (26, 22, 18,
         * 14, 10, 6 px). Only the bound and one constant change: no cap, floor or reserve moves. */
        /* (FASE 3, 2026-12-23) THE SIX RINGS COST 48 B AS A `26 - i * 4` LOOP: the compiler unrolled it and the
         * module went to 117 000 / 117 000, 0 B free, which is not margin for anything. Carrying `q` instead of
         * recomputing it keeps the loop a loop (the multiply is gone as well), so the same six frames are drawn
         * for less than the four cost. Measured in the target build; no cap or floor moves. */
        for (i = 0, q = 26; i < 6; i++, q -= 4) {
            int32_t heat = clamp(120 + i * 26 + (int32_t)(((uint32_t)fx_dly_gen * 256u + (uint32_t)fx_dly_frac) * 12u >> 8),
                                 40, 240);              /* (v3.3.23) the same ramp as the badge above */
            if (warm)
                cv_rrect(bx + i, cy - q / 2, q, q, q / 3, T_BG, bg_tint( heat_col(heat), 80));
            else
                cv_frame(bx + i, cy - q / 2, q, q, bg_tint( heat_col(heat), 80));
        }
    }
    fx_emblem_ph(PANEL_X0 + PANEL_W - 24, 2, 20, ping ? 12 : warm ? 11 : 10,
                 (live || fx_vu[4] > 0) ? (int32_t)p32767((int32_t)fx_vu[4]) * 255 / 32767
                                        : 10,               /* at rest: the same dim value */
                 (live || fx_vu[4] > 0)
                     ? ((int32_t)(((uint32_t)fx_dly_gen * 256u + (uint32_t)fx_dly_frac) >> 2) + (int32_t)(fm1_ms >> 4)) & 63
                     : 0);                                  /* (2026-12-13) the same: silent, still */
}

/* (FASE 3/3, 2026-12-03) THE DISPATCH THAT HAD ONE SHAPE IS A TABLE. Fourteen of the switch's cases did the
 * same three things -- set cv_oy, call one function with (t, c), break -- and each cost a compare, a branch and a
 * store of its own; thirty-five of them are one lookup now: GR_TAB holds the code, whether the graph sits on the 100 px scale
 * (oy) or on the whole panel, and the fn; `goto gr_done` skips the switch, which keeps only the cases that differ
 * (a page that picks between two draws, one guarded by fop_ok(), the default that reads the title and the scope).
 * Nothing about a graph changed: each function gets the cv_oy it used to get, and the pixel gate compares the
 * frames. The map before/after is in docs/FASE_3_3_XIP_RECLAIM_2026-12-03.md. */
/* (FASE 2, 2026-12-06) LEVELS, LEVELS 2 AND SYNC HAD NO GRAPH AT ALL. They are GR_NONE pages: four knobs, a panel,
 * and nothing drawn on it -- the emptiest screens in EDIT. Both graphs here read only what the page's own knobs hold
 * (t->p[pg->id[k]], hashed by graph_signature with the rest of p[]), so a knob moves its picture on the next frame
 * and nothing is invented: DRUM's eight sound levels, ANALOG's hard sync and sub.
 *
 * LEVELS is a floor with four blocks on it: each stands on the lane's own row, its height is the sound's level, its
 * top face is the block seen from above and its side the shadow the light does not reach -- the same three faces the
 * cards' chamfer and the FX pages' rooms use, so the page reads as the kit standing up, not as four bars. A sound at
 * 0 draws its footprint only: it is in the kit and silent, which is what LEVELS is for. */
static void lv_block(int32_t x, int32_t base, int32_t w, int32_t h, uint16_t col)
{
    if (h < 1)
        h = 1;
    cv_rect(x, base - h, w, h, col);                                  /* the face */
    cv_rect(x + 2, base - h - 3, w, 3, tint_text(col, 48));      /* the top, two to the right: depth */
    cv_rect(x + w, base - h - 3, 2, h + 3, tint_bg(col, 42));    /* the side, away from the light */
}
static __attribute__((noinline)) void graph_levels(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t k, base = graph_ht * 74 / 100, top = graph_ht * 14 / 100, span = base - top;
    /* (FASE 6) Every knob is read through its own descriptor: F_PCTINV (ANALOG's SYNC/SUB) grows with the knob in
     * the picture while the stored byte still falls, the same direction the card and the DSP use. Guides, per-lane
     * labels and the value under each block give the page a readable hierarchy without touching the sound. */
    for (k = 1; k <= 4; k++)
        cv_rect(PANEL_X0, base - k * span / 4, PANEL_W, 1, k == 2 ? T_RAISE : T_GRID);
    cv_rect(PANEL_X0, base + 1, PANEL_W, 1, T_RAISE);                 /* the floor */
    cv_rect(PANEL_X0, base + 4, PANEL_W, 1, bg_tint( c, 10));     /* and its far edge, so it has depth */
    for (k = 0; k < 4; k++) {
        int16_t *vp = 0;
        const param_desc_t *d = page_desc(pg, (uint32_t)k, &vp);
        int32_t raw = vp ? (int32_t)*vp : (int32_t)t->p[pg->id[k]];
        int32_t v = d && d->fmt == F_PCTINV ? d->max + d->min - raw : raw;
        int32_t x = PANEL_X0 + 14 + k * 52, h;
        uint16_t col;
        char b[4];
        v = p127(v);
        h = v * (span - 18) / 127;
        col = v ? heat_col(60 + v * 70 / 127) : bg_tint( T_MID, 30);
        cv_rect(x - 4, base + 5, 38, 1, bg_tint( c, 10));         /* the lane it stands on */
        lv_block(x, base, 26, h, col);
        if (h > 4)                                                    /* the lit quarter: the light comes from the left */
            cv_rect(x + 1, base - h + 1, 5, h - 1, tint_text(col, v > 84 ? 62 : 40));
        if (v)                                                        /* the level, as a lit pip at its height */
            cv_rect(x - 3, base - h, 2, 2, tint_text(col, 70));
        fmt_int(b, pct127(v));
        cv_text(x + 2, base + 7, &AF_S, b, v ? T_MID : T_DIM);
        if (d && param_label(d) && param_label(d)[0] != '-')
            cv_text(x + 2, base + 18, &AF_S, param_label(d), T_DIM);
    }
}

/* (FASE 2/2, 2026-12-06) ANALOG > FLT HAD NO PICTURE OF ITS OWN. The dispatcher answered EDIT 1 (WAVE, DETUNE,
 * MIX, NOISE) with graph_analog and let EDIT 2 -- CUT, RES, DRIVE and INT, the four knobs that decide what the
 * engine's filter does to the note -- fall through every branch to the generic scope. This is that filter at work:
 * a saw at the note's pitch through the engine's one-pole (CUT sets its corner), the resonance's peak added back the
 * way the engine's feedback adds it, the top flattened at DRIVE's ceiling, and INT's second oscillator drawn beside
 * it. All four knobs are read from t->p[] on every frame, so the page moves when any of them does.
 *
 * (FASE 2/2, v3.3.17) THE SECOND CURVE AND THE TWO BADGES ARE GONE. The function was 540 B of .text and the
 * release had 338 B above the XIP floor. The osc-2 curve was a second `cv_line_t` per pixel -- 217 more calls a
 * frame -- for a lane the page does not measure (INT is osc 2's pitch, and the trace is the filter's answer to
 * osc 1), and the OPEN/CLEAN/DRIVEN badges were two `cv_text` calls and five strings for what CUT and DRIVE
 * already show on the cards. Both removed; what is left is the saw through its one-pole, its resonance and its
 * ceiling, which is what the four knobs on this page do. */
/* (FASE 1/3, 2026-12-14) THE SIX EDIT PAGES THAT HAD NO PICTURE. EDIT 1, EDIT 2, CHARACTER, RETRIG, SYNC and OP
 * LEVEL were GR_NONE: four cards, a panel, and nothing drawn on it. One function serves all six out of the page's
 * own four slots: each block stands on its slot's descriptor ratio (0..1000), so a signed DETUNE, an enum WAVE and
 * a 0..127 LEVEL read on the same floor, with no table per engine and no page that knows the others. It reuses the
 * LEVELS page's floor and its lv_block -- the same three faces -- so the two families read as one family. */
/* (FASE 2/3, 2026-12-14) THE RETRIG PAGE IS LOFI'S CLOCK. Its one slot is the formula's clock (NOTE / T.CLK), and
 * ui_tech.c already draws that behaviour: four ramps that restart at every note, the sentence that says it and the
 * badge that names the mode. The page passed to the cards made that drawing unreachable; this is the call that
 * brings it back, with no second picture of the same knob. */
extern void tech_retrig(const track_t *t);   /* ui_tech.c: LOFI's retrigger ramp */
static void graph_retrig(const track_t *t, uint16_t c)
{
    (void)c;
    tech_retrig(t);
}

/* (FASE 2/3, 2026-12-14) THE SYNC PAGE HAS ITS OWN PICTURE AGAIN. graph_sync() reads osc 2's reset (P_LN0), the
 * octave-down sub (P_LN1) and the ratio that P_E1 sets -- ANALOG's DETUNE. The page is shared with engines whose
 * two slots mean other things, and for them the bars are the honest drawing, so the picture stays ANALOG's and the
 * rest keep the cards they have today. */
static __attribute__((noinline)) void graph_sync_page(const track_t *t, uint16_t c)
{
    if (ENGINES[t->eng_req % NENGINES] == &ENG_ANALOG) {
        cv_oy = 0;                                   /* the sync picture is laid out on the panel's own rows */
        graph_sync(t, c);
    } else {
        graph_scope(c);
    }
}

typedef void (*gr_draw_t)(const track_t *t, uint16_t c);
static const struct { int16_t gr; uint8_t oy; gr_draw_t fn; } GR_TAB[] = {
    {GR_ADSR, 1, graph_adsr}, {GR_LFO, 1, graph_lfo}, {GR_TILT, 1, graph_tilt},
    {GR_FILTER, 1, graph_filter}, {GR_STEPS, 1, graph_steps}, {GR_COMP, 1, graph_comp},
    {GR_MSEQ, 1, graph_mseq},
    {GR_MOD, 0, graph_mod}, {GR_CHORUS, 0, graph_chorus}, {GR_ECHO, 0, graph_echo},
    {GR_DLY, 0, graph_dly_train}, {GR_LEVELS, 1, graph_levels}, {GR_RTRG, 1, graph_retrig}, {GR_SYNCW, 1, graph_sync_page},
    {GR_DRAW, 0, ag_page_draw},
    {GR_GLIDE, 0, graph_glide}, {GR_ARP, 0, graph_arp}, {GR_FX, 0, graph_fx},

    {GR_MUTATE, 1, graph_mutate}, {GR_MORPH, 1, graph_morph}, {GR_FUGUE, 1, graph_fugue},
    {GR_SCL_SCALE, 0, graph_scl_scale}, {GR_SCL_CHORD, 0, graph_scl_chord},
    {GR_SCL_TUNE, 0, graph_scl_tune}, {GR_SEQTOOLS, 0, graph_seq_tools},
    {GR_FX_BUSES, 0, graph_fx_buses}, {GR_DIAG, 1, graph_diag}, {GR_SLCR, 1, graph_slicer},
    {GR_SLPIT, 1, graph_slpitch}, {GR_MACROS, 0, graph_macros}, {GR_SCENES, 0, graph_scenes},
    {GR_BROWSE, 0, graph_browse}, {GR_SLOTS, 0, graph_slots}, {GR_USER, 0, graph_user},
    {GR_SONG, 0, graph_song}, {GR_PATS, 0, graph_pats}, {GR_MOTION, 0, graph_motion},
    {GR_EVENTS, 0, graph_events}, {GR_TOOLS, 0, graph_tools},
};

static __attribute__((noinline)) void draw_graph(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    const uint32_t eng = t->eng_req % NENGINES;
    uint16_t c = ACC;
    uint32_t sig;
    if (!ui.home && pg->graph == GR_TRK) {
        draw_tracks();
        return;
    }
    sig = graph_signature();
    /* (FASE 3) THE CHORUS PAGE IS LIVE BY NATURE. graph_chorus draws RATE, DEPTH, STEREO, TYPE and a sweep that is
     * a function of ui.frame, and none of them was in graph_signature(): the page kept the frame it first drew and
     * no knob moved a pixel of it -- the "the chorus does not move and nothing moves it" report. Its signature can
     * be whatever it is (a bus knob's own numbers are in song.g, the phase is not); the page is drawn every frame
     * it is up, exactly as an animated graph, and the DSP's own values are read fresh on each pass. */
    if (!ui.force && sig == ui.graph_sig && pg->graph != GR_CHORUS)
        return;
    {   /* (0.6.57) LOAD LITE / ECO: the panel's animation (the beings, the scope, LFO, the envelope's dot, a turn
         * redrawing a curve) at most every 50 / 70 ms (~20 / 14 frames a second, FULL: as fast as it changes), so the
         * main loop keeps its time for the keys, the knobs and the LCD. A new page, track or engine: at once */
        static uint32_t gr_ms, gr_key;
        uint32_t key = ui.page * 7u + song.sel * 131u + ui.home * 3u + TSEL->eng_req * 1031u;
        if (sys_load && !ui.force && key == gr_key && fm1_ms - gr_ms < (sys_load == LOAD_ECO ? 70u : 50u))
            return;                                  /* (graph_sig stays: drawn on a later frame) */
        gr_key = key;
        gr_ms = fm1_ms;
    }
    ui.graph_sig = sig;
    if (ui.home_viz) {                               /* (1.7) the visualizer owns the whole body: its two bands
                                                      * cover rows 26..201, so the page's panel under them (234 wide,
                                                      * graph_h tall) was painted and then covered whole -- a third
                                                      * of the frame paid for nothing. It starts on its own canvas */
        graph_home_viz(ACC);
        return;
    }
    cv_begin(240, graph_h(), T_BG);
    cv_plate_flat = 1;                               /* (FASE 3) flat: this panel paints its own ground below */
    cv_rrect(3, 0, 234, graph_h(), 5, T_SURF, T_BG);   /* the panel (MENU > LARGE: the strip) */
    cv_plate_flat = 0;
    /* (v3.4.68) ONE GROUND, NOT TWO. graph_heat() drew a second shade over the top 12 % of the ramp; since
     * v3.4.13 graph_ground_ramp() already starts at row 0 and darkens there, so the shade only hid the theme's
     * gradient and cost graph XIP, whose margin was 114 B. The ramp is the page's ground now. */
    /* (FASE 6) THE RAMP, ON EVERY PAGE. graph_heat() gave each panel the bezel's shade at the top and the
     * Solar Heat glow at its foot and left the middle untouched, so only HOME's views and (3.7) the
     * sequencer had a gradient running the whole height: the rest read as a flat plate with two edges lit.
     * The same primitive now paints that middle for every page at once -- one call in the shared chrome
     * instead of a copy per screen -- and SEQ keeps it through the same path rather than its own. */
    graph_ground_ramp();
    cv_bg = T_SURF;                                  /* (text drawn with cv_text lands on it) */
    if (drift_on())
        graph_drift();
    cv_oy = GOY;                                     /* graphs on a 100 px scale */
    uint32_t k = strip_kind();
    if (k != SK_NONE) {                              /* MENU > LARGE: the strip */
        cv_oy = k == SK_ADSR || k == SK_LFO ? 3 : 0;
        graph_ht = LG_H_GRAPH - 6;
        if (k == SK_SCOPE) graph_scope(c);
        else if (k == SK_ADSR) graph_adsr(t, c);
        else if (k == SK_LFO) graph_lfo(t, c);
        else if (k == SK_STEPS) graph_steps(t, c);
        else graph_title();
        graph_ht = 100;
    } else if (ui.home) {
        cv_oy = 0;
        if (ui.home_view >= HV_OVERVIEW)             /* (3.0) HOME's other screens: OVERVIEW, SYSTEM */
            graph_home_view(c);
        else
            graph_ecosys();                          /* (JIANT 0.5: the system's beings, was the scope) */
    } else {
        {   /* the cases that are one shape: the table first, the switch below for the rest */
        uint32_t k;
        for (k = 0; k < sizeof GR_TAB / sizeof GR_TAB[0]; k++)
            if (GR_TAB[k].gr == (int16_t)pg->graph) {
                cv_oy = GR_TAB[k].oy ? GOY : 0;
                /* (v3.5.11) THE DISPATCH, AS ONE WORD FOR THE NEXT CRASH. The record said PAGE 68 and nothing
                 * about which drawing was running: this is the id the table matched, the height it was given
                 * and the strip mode, stored where the branch happens and read by fm1_fault_tail(). */
                fm1_dbg_gx_set(cr_gx_pack((uint32_t)GR_TAB[k].gr, (uint32_t)graph_ht, (uint32_t)large_kind()));
                GR_TAB[k].fn(t, c);
                goto gr_done;
            }
    }
    switch (pg->graph) {
        case GR_DXIMG:                               /* (0.6.58) KIT 3: the colony; STEREO: IMAGE */
            if (DX_KIT3(pg)) {
                cv_oy = 0;
                graph_colony(t, -1);
            } else
                graph_dximg(t);
            break;
        case GR_CHANCE:                              /* (ETAPA 6) the bank's 16 chances, drawn */
            cv_oy = 0;
            if (drum_track(t))
                graph_grid(t, c);
            else
                graph_chance(t, c);
            break;
        case GR_ROLL:
        case GR_SHAPE:                               /* (0.6.85) STRETCH: the whole sequence, as the roll shows it */
            cv_oy = 0;
            if (drum_track(t))
                graph_grid(t, c);
            else
                graph_roll(t, c);
            break;
        case GR_FMOP:                                /* (0.6.10) FM6's operators: the chart, the operator picked */
        case GR_FMOP2:
            if (fop_ok()) graph_fm6(t, c, fop_op % 6u);
            break;
        case GR_FMENV:                               /* .. its envelope */
            if (fop_ok()) graph_fm6env(t, c);
            break;
        case GR_DXSND:                               /* EDIT > SOUND: the kit's lanes, the sound edited singled out */
            cv_oy = 0;
            graph_colony(t, dx_ui_lane);
            break;
        default:
            if (str_eq(pg->title, "MASTER") || str_eq(pg->title, "STEREO M/S")) {
                graph_master();
                break;
            }
            cv_oy = 0;
            if (pg->scope == SC_ENGINE) {
                switch (eng) {
                    case ENGI_WHEEL:
                        graph_page3(t, c, wh_page_char, wh_page_tone, wh_page_bars);
                        break;
                    case ENGI_NOISE:                        /* (FASE 2/3) one page, one picture */
                        if (pg->id[0] == P_E4 || pg->id[0] == P_X0)
                            graph_noise_tail(t, c, pg->id[0] == P_X0);   /* MOVE: TRK DENSE DRIFT CRUSH, CHAR: BAND EVOL HPF */
                        else
                            graph_noise(t, c);                           /* SRC: MODE COLOR FREQ PEAK */
                        break;
                    case ENGI_ADDITIVE:
                        graph_page3(t, c, ag_page_char, ag_page_tone, ag_page_partial);
                        break;
                    case ENGI_LOFI:
                        if (pg->id[0] == P_E4)
                            graph_lofi_tone(t, c);       /* (3.3.40) TONE: MOTN VIB BEND MASK, its own four */
                        else if (pg->id[0] == P_X0)
                            graph_lofi_chr(t, c);        /* (3.3.40) CHAR: BITS+ and RATE+ */
                        else
                            graph_lofi(t, c);            /* CHIP: the chip panel and T.CLK */
                        break;
                    case ENGI_FM6:
                        cv_oy = GOY;
                        graph_fm6(t, c, 6u);             /* EDIT 1 and 2 */
                        break;
                    case ENGI_DRUM:
                        graph_colony(t, -1);
                        break;
                    case ENGI_WAVETABLE:
                        graph_wtable(t, c);              /* (ETAPA 7/10) the table, not the creature */
                        break;
                    case ENGI_PHASE:
                        graph_phase(t, c);               /* (3.6) PHASE's EDIT 1 and EDIT 2 */
                        break;
                    case ENGI_ANALOG:
                    case ENGI_FORMANT:
                        /* (FASE 2/2) THE WHOLE EDIT LAYER OF THESE TWO ENGINES, NOT ONLY ITS FIRST PAGE. The
                         * condition used to be `pg->id[0] == P_E0`: EDIT 2 (ANALOG's CUT/RES/DRIVE/INT, VOICE's
                         * BUZZ/BREATH/Q/MIX) and CHARACTER matched nothing and fell to the generic scope, two of
                         * the six pages these engines have showing a drawing that named neither. */
                        if (eng == ENGI_ANALOG) {
                            if (pg->id[0] == P_E4) {
                                cv_oy = GOY;         /* (FASE 6) EDIT 2 uses the shared EQ response */
                                graph_filter(t, c);
                            } else if (pg->id[0] == P_X0)
                                graph_analog_chr(t, c);      /* (3.3.40) CHARACTER: KTR+ and TONE, its own two */
                            else
                                graph_analog(t, c);          /* EDIT 1: the oscillator pair */
                        } else
                            graph_voice(t, c);               /* (FASE 8) VOICE: VOWL, TONE (BUZZ included) and CHAR */
                        break;
#if FELUCCA_FM4
                    case ENGI_DIGITAL:
                        graph_fm(t, c);                  /* (OP LEVEL too: the levels on the chart) */
                        break;
#endif
                    default:
                        if (!graph_tech(t, pg))
                            graph_scope(c);              /* the scope is the safety floor */
                        break;
                }
            } else if (pg->scope == SC_TRACK && pg->id[0] == P_LN0 && pg->graph == GR_NONE && eng == ENGI_ANALOG) {
                graph_sync(t, c);                        /* (FASE 6/7 bis) ANALOG > SYNC */
#if FELUCCA_FM4
            } else if (pg->id[0] == P_FM1_LEVEL && eng == ENGI_DIGITAL) {
                graph_fm(t, c);                          /* (OP LEVEL too: the levels on the chart) */
#endif
            } else {
                if (!graph_tech(t, pg))
                    graph_scope(c);
            }
            break;
        }
gr_done:;
    }
    cv_oy = 0;
    if (ui.preset_pop_ms && (uint32_t)(fm1_ms - ui.preset_pop_ms) < 1500u)
        graph_preset_pop_in_panel();                /* (v1.7.20) into the panel: one send per row */
    cv_blit(0, graph_y());
}
