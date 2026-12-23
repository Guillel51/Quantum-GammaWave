/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * JIANT 0.5: the technical graphs of the pages that had none (they showed the scope): what the four knobs do, drawn
 * as an engineer would, live where the sound is (thermal colours: heat_col / heat_y).
 *   DIST       the transfer curve of the drive's TYPE (in -> out), the level now as a dot on it; the
 *              tone as a low-pass response at the right
 *   DLY        the echoes as an impulse train: the first at MIX, each FDBK lower, TIME apart; a playhead at tempo
 *   DLY 2      the echoes left (top) and right (bottom): WIDTH sets the right ones later, PITCH steps them up / down,
 *              SPRAY scatters them
 *   REVERB     the impulse response: PRE's gap (CLOUD: a swarm of dots that AIR lifts / sinks), then a dense tail as long as SIZE, cooling as fast as DAMP (SPRING: a
 *              chirp)
 *   REVERB 2   the tail left (up) and right (down), WIDE apart, MOD wobbling it (at RATE, while it sounds), FILT tilting
 *   CHORUS     the taps' delay lines: three sines a third apart, as deep as DEPTH, running at RATE while it sounds,
 *              fanned apart by STER (mono: one line)
 *   MASTER     CLIP's curve with the level now; PUNCH's transient shape; DUCK's gain now as a meter
 *   ENV / LFO DEST  the source in depth (its cycle, or the track's ADSR: three layers, the playhead), then a plate
 *              a destination with its rail, the reach its knob allows, the part the source is using now and its
 *              value; ENV DEST's LOOP draws its chip and the envelopes it repeats instead of a depth
 *   VOICE      the track's voices: one slot each, as full as its envelope now; the glide as a curve between two notes
 *   GLOBAL     a bar of 16 steps with SWING moving the off-beats, the playhead, the beat */
#define TK_X0 PANEL_X0
#define TK_X1 (PANEL_X0 + PANEL_W)
#define TK_Y0 8
#define TK_Y1 112
#define TK_EMB 22                                /* (FASE ADICIONAL 2) the type badge: 26 px covered the graph it
                                                   * names, 22 fits the corner with a 3 px margin all round */
/* the current page's knob c as 0..1000 (no knob: 500) */
static int32_t tk(uint32_t c)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(cur_page(), c, &vp);
    int32_t r = d && d->label && d->label[0] != '-' ? RATIO(d, enum_rank(d, *vp)) : -1;
    return r < 0 ? 500 : r;
}
/* .. as an amount -500..500: a bipolar knob about its middle, a unipolar one from 0 up */
static int32_t tk_amt(uint32_t c)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(cur_page(), c, &vp);
    return d && d->min >= 0 ? tk(c) / 2 : tk(c) - 500;
}
/* (FASE 5e) EVERY MODEL'S OWN EMBLEM. The four cards above these panels carry the bus's icon (a small reverb or
 * delay glyph, the same one on every model), so nothing on the page said WHICH reverb was playing: ROOM, SPRING,
 * SHIMMER, RESO and CLOUD drew the same badge, and so did DIGITAL, ANALOG and PING-PONG. This is that badge. It is
 * 26 px (the card's is 12), each model has its own geometry and its own motion, it is lit by the bus's real return
 * (rev_act / the delay's generator) and it is drawn with the thermal palette (heat_col), a shaded body and a
 * highlight, so it sits in the same 16-bit gradient language as the rest of the instrument.
 *   kind 0 ROOM: a room in perspective, ripples leaving it   1 SPRING: a coil with the pulse running along it
 *   kind 2 SHIMMER: chevrons lifting, sparks above            3 RESO: strings with running resolution dots
 *   kind 4 CLOUD: soft blobs breathing around a core          10 DIGITAL: the crisp echo tunnel
 *   kind 11 ANALOG: the rounded, warming tunnel                12 PING-PONG: two lanes, the echo bouncing between
 * Pure vector, no allocation, no trigonometry beyond the sine table, a few dozen pixels a frame. */
/* (FASE 2/3 ter, 2026-11-30) THE EMBLEM'S DEPTH IS ONE FUNCTION. The badge had a flat plate around a flat drawing:
 * at 26 px on a 16-bit screen that reads as a sticker. The plate now carries its own light -- a lit row along the
 * top and a shaded one along the foot, both mixed from the palette's own roles, so every theme gets the same
 * relief -- and the two tunnels light their top edge, which is what makes a frame read as a box and not as a
 * wire. Six pixels of paint per emblem, no extra state. */
static void tk_plate(int32_t x, int32_t y, int32_t s)
{
    cv_rrect(x - 1, y - 1, s + 2, s + 2, 3, T_LINE, T_LINE);
    /* (FASE 2/3 ter) THE TWO RELIEF ROWS WERE MEASURED AND TAKEN OUT. A lit row inside the plate's top edge and a
     * shaded one in its foot looked like depth on paper; at 26 px on this palette they read as two horizontal
     * bars crossing the badge, and the badge's own drawing (the CLOUD's blobs, the SPRING's coil) sat between
     * them like a sandwich. Rendered, compared against the old one, rejected: the plate keeps its single line. */
}
/* (v3.3.40) THE BADGE'S PHASE CAN COME FROM THE MUSIC. `ph` was `ui.frame & 63`, the frame counter, and a page that
 * redraws without the counter moving drew the same badge twice: the DELAY page's eight-frame walk changed only the
 * heat, and one pair of frames landed on the same colour, so tests/ui_render.c --fxicons reported "the badge
 * changes 0..68 px". The delay badge is now handed the phase of the repeat it is drawing (fx_dly_gen/fx_dly_frac),
 * which is the quantity the plate is about; every other caller keeps the frame counter through fx_emblem(). */
static uint16_t emb_heat(int32_t v) { return heat_col(clamp(v, 40, 245)); }
static uint16_t emb_mix(int32_t v, int32_t pct) { return bg_tint( emb_heat(v), pct); }
static __attribute__((noinline)) void fx_emblem_ph(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl,
                                                  int32_t ph)
{
    int32_t i, k, c = s / 2, hot = clamp(lvl, 0, 255);
    tk_plate(x, y, s);                                                          /* its plate, lit and shaded */
    switch (kind) {
    case 1:                                                      /* SPRING: the coil, the pulse on it */
        for (k = 2; k < s - 3; k += 2) {
            int32_t w = ((bg_sin((uint32_t)k * 6000u) * 4) >> 15);
            cv_pset(x + k, y + 8 + w, emb_mix(120 + hot / 2, 85));
            cv_pset(x + k, y + s - 9 - w, emb_mix(110 + hot / 2, 85));
        }
        i = 3 + (ph * (s - 9)) / 64;
        cv_rrect(x + i - 1, y + 6, 3, s - 12, 1, emb_heat(200 + hot / 2), T_BG);
        break;
    case 2:                                                      /* SHIMMER: the lifts, sparks above */
        for (i = 0; i < 3; i++) {
            int32_t yy = y + s - 7 - i * 6, ww = 6 + i * 2 + hot / 40;
            cv_line_t(x + c - ww, yy, x + c, yy - 4, emb_heat(120 + i * 34 + hot / 3), 2);
            cv_line_t(x + c, yy - 4, x + c + ww, yy, emb_heat(90 + i * 34 + hot / 3), 2);
        }
        break;
    case 3:                                                      /* RESO: strings, resolution running */
        for (i = 0; i < 3; i++) {
            int32_t xx = x + 6 + i * 7, dy = 4 + (int32_t)(((uint32_t)ph + (uint32_t)i * 21u) % (uint32_t)(s - 10));
            cv_rect(xx, y + 4, 1, s - 8, bg_tint( T_MID, 70));
            cv_rect(xx + 1, y + 5, 3 + i, 1, emb_heat(140 + hot / 3));
            cv_rrect(xx - 1, y + dy, 4, 3, 1, emb_heat(190 + hot / 2), T_BG);
        }
        break;
    case 4:                                                      /* CLOUD: blobs breathing round a core */
        for (i = 0; i < 3; i++)
            for (k = 0; k < 8; k++) {
                uint32_t h = (uint32_t)(i * 8 + k) * 2654435761u, ang = ((h >> 12) + (uint32_t)ph * 700u) & 0xFFFFu;
                int32_t rr = 5 + i * 3 + hot / 60 + (int32_t)((h >> 20) % 2u);
                int32_t px = x + c + ((bg_sin(ang) * rr) >> 15), py = y + c + ((bg_sin(ang + 16384u) * rr) >> 15);
                cv_rect(px, py, i ? 1 : 2, i ? 1 : 2, emb_mix(140 + i * 30 + hot / 2, 80 + i * 10));
            }
        cv_rrect(x + c - 2, y + c - 2, 5, 5, 2, emb_heat(190 + hot / 2), T_BG);
        break;
    /* (FASE 7) THE TWO TUNNELS DO NOT WALK. Both took their size or their row from `ph & 3`, a sawtooth that
     * repeated every four frames: DIGITAL's frames shrank and grew by 3 px and ANALOG's three rings stepped up
     * and down 1 px, 25 times a second. On a still page that is not depth, it is a shake -- the report of the
     * DLY emblems vibrating. The geometry is fixed now and what moves is the heat along the tunnel, which only
     * moves when the bus does: `hot` is the delay's live repeat (fx_dly_gen), so a silent bus gives two frames
     * that are the same pixels and a running one changes as its train passes. */
    case 10: {                                                   /* DIGITAL: the crisp tunnel, square frames */
        /* THE REPEATS RUN OUT ALONG THE TUNNEL, NOT THE TUNNEL ITSELF. The geometry stays where it is (the shake
         * that was here is gone for good); what moves is a lit step travelling from the outer frame to the inner
         * one, one notch every four frames, and only while the bus is producing a repeat (hot > 8). A silent
         * delay draws two frames that are the same pixels: no idle vibration. */
        /* (FASE ADICIONAL 2) THE REPEATS SCALE WITH THE PLATE. The frames were spaced for a 26 px badge (q = s - 8 - i 4):
         * at the 22 px badge the two inner ones collapsed to 3 x 3 and 2 x 2 and the lit step had nowhere to show,
         * so the page could no longer be read as "which repeat is sounding". The spacing is proportional now -- four
         * frames at 16, 13, 10 and 7 px inside the same plate -- and the lit one is drawn in the accent as well as
         * in its own heat, so the step is visible at 22 px from arm's length instead of being a one-pixel flicker. */
        /* (v3.3.23) THE TRAIN BREATHES, IT NO LONGER BLINKS. `< 4` of 16 turned the step on for four frames and
         * off for twelve: at 25 fps that is a strobe on a 22 px square, not a repeat travelling down the tunnel
         * (the owner's "parpadeo"). Each frame now carries its own graded brightness -- a triangle over the same
         * sixteen-frame period, so the light rises for eight frames and falls for eight, one pass per frame and no
         * on/off edge. The foot's accent is graded with it, so the step is read as movement and not as a flash. */
        for (i = 0; i < 4; i++) {
            int32_t q = s - 6 - i * 3, x0 = x + (s - q) / 2, y0 = y + (s - q) / 2;
            uint32_t t4 = ((uint32_t)ph + (uint32_t)i * 16u) & 15u;
            int32_t ramp = t4 < 8u ? (int32_t)t4 : 15 - (int32_t)t4;   /* 0..7, a breath */
            int32_t g = clamp(110 + i * 30 + hot / 3, 40, 245);
            if (hot > 8)
                g = clamp(g + ramp * 4, 60, 250);
            cv_frame(x0, y0, q, q, heat_col(g));
            if (hot > 8)
                cv_rect(x0 + 1, y0 + q - 2, q - 2, 1, bg_tint( T_ACCENT, 18 + ramp * 6));   /* its foot, graded */
        }
        break;
    }
    case 11:                                                     /* ANALOG: the same tunnel, rounded and warm */
        for (i = 0; i < 3; i++) {
            int32_t q = s - 7 - i * 4, x0 = x + (s - q) / 2, y0 = y + (s - q) / 2, g;
            uint32_t t6 = ((uint32_t)ph + (uint32_t)i * 21u) & 31u;
            int32_t ramp = t6 < 16u ? (int32_t)t6 : 31 - (int32_t)t6;   /* 0..15 over twice the period */
            g = clamp(150 + i * 26 + hot / 3, 60, 245);
            if (hot > 8)                                                /* (v3.3.23) the same breath, not a gate */
                g = clamp(g + ramp * 2, 60, 250);
            cv_rrect(x0, y0, q, q, q / 3, T_BG, heat_col(g));
        }
        break;
    /* (FASE 6) THE REST OF THE FX PAGES GET THEIR BADGE. FX > DIST and FX > CHORUS had none: the two pages said what
     * the effect does but not WHICH model is running, which is the thing the reverb and delay badges were added for.
     * Same plate, same heat, same rule -- the geometry is the model's, the light is the bus's live return, and
     * nothing moves on its own. */
    case 20: {                                                   /* CHORUS: three sweeps, one cycle apart */
        /* (v2.42.11) SMALLER, SAME PICTURE. The first cut sampled bg_sin per pixel for three traces and drew a
         * rounded head: bytes the slot could not spare. Eight samples of a cycle, read with a shift, cost a
         * twelfth of that, and the phase still walks with the bus's return. */
        static const int8_t cyc[8] = {0, 71, 100, 71, 0, -71, -100, -71};
        int32_t x1 = x + s - 4, yc = y + s / 2, u = ((int32_t)ph / 6 + hot / 20) & 7;
        for (i = 0; i < 3; i++) {
            uint16_t ink = emb_mix(120 + i * 35 + hot / 3, 70);
            int32_t px = x + 4, py = yc, xx;
            for (xx = x + 4; xx <= x1; xx++) {
                int32_t v = cyc[(u + i * 2 + (xx - x) / 2) & 7], yy = yc - v * (s / 5) / 100;
                if (xx > x + 4)
                    cv_line_t(px, py, xx, yy, ink, 1);
                px = xx;
                py = yy;
            }
        }
        break;
    }
    case 21:                                                     /* PHASER: the notches walking the band */
    case 22: {                                                   /* FLANGER: a tight comb */
        /* (v2.42.11) ONE BODY: the phaser's notches and the flanger's comb are the same tick, counted differently. */
        int32_t n = kind == 21 ? 4 : 6;
        for (i = 0; i < n; i++) {
            int32_t tx = x + 4 + i * (s - 8) / n;
            int32_t hh = s / 3 - (i & 1) * (kind == 21 ? 0 : 3);      /* the comb's teeth alternate in height */
            cv_rect(tx, y + s / 2 - hh, 1, hh * 2, emb_mix(120 + i * 22 + hot / 3, 80));
        }
        break;
    }
    case 23:                                                     /* DIST: the folded transfer curve */
        /* (v2.42.11) THREE STROKES, NOT A SAMPLED LOOP: the same fold, a third of the code. */
        cv_rect(x + 4, y + s / 2, s - 8, 1, T_RAISE);
        cv_rect(x + s / 2, y + 4, 1, s - 8, T_RAISE);
        cv_line(x + 4, y + s - 6, x + s / 2, y + s / 2, emb_heat(140 + hot / 3));
        cv_line(x + s / 2, y + s / 2, x + s - 4, y + 6, emb_heat(140 + hot / 3));
        break;
    case 12: {                                                   /* PING-PONG: two lanes, the echo crossing */
        /* (v3.3.23) TWO BEADS, ONE PER LANE, MOVING OPPOSITE WAYS. One bead sliding along the top lane and jumping
         * back was the picture of a delay that pings between two places; a repeat is one echo in one lane at a time,
         * so the pair now travels in antiphase and the lane the echo is on is the lit one. The dotted diagonal is
         * the crossing itself, so the model reads even on the frames where both beads sit at the ends. */
        uint32_t half = 32u, ph32 = (uint32_t)ph & 63u;
        int32_t t = (int32_t)(ph32 < half ? ph32 : 63u - ph32), span = s - 14;
        int32_t d = t * span / 31, dr = (int32_t)(half - t) * span / 31;
        cv_rect(x + 5, y + 8, s - 10, 1, T_MID);
        cv_rect(x + 5, y + s - 9, s - 10, 1, T_MID);
        /* (v3.3.25) THE DOTTED CROSSING IS GONE. It was ten 1 px rects and their blend, drawn to say what PING-PONG
         * means when both beads are at the ends -- but the two lanes and the two beads in antiphase already say it,
         * and the diagonal is what made the badge read as a scratched plate at 22 px. Twelve bytes of constants and
         * the loop's code come back to the app area, which is what the XIP floor needed; the geometry it left is
         * the model: two lanes, one echo in one lane at a time. */
        cv_rrect(x + 5 + d, y + 6, 4, 5, 2, emb_heat(200 + hot / 2), T_BG);        /* top lane */
        cv_rrect(x + 5 + dr, y + s - 10, 4, 5, 2, emb_heat(120 + hot / 3), T_BG);   /* bottom lane */
        break;
    }
    case 0:                                                      /* ROOM: the room, and its ripples */
        /* (FASE 6) THE ROOM IS A SQUARE. The two frames were s-12 wide and s-14 tall, started at y+5 and y+9: the
         * owner's "el cuadrado del mini icono no es un cuadrado perfecto". Both frames are square now and centred in
         * the plate -- one size, one centre, 2 px between them -- and the ripples still grow from the middle. */
        cv_frame(x + (s - (s - 10)) / 2, y + (s - (s - 10)) / 2, s - 10, s - 10, bg_tint( T_MID, 70));
        cv_frame(x + (s - (s - 14)) / 2, y + (s - (s - 14)) / 2, s - 14, s - 14, bg_tint( T_THEME, 80));
        i = 3 + (ph & 31) / 4 + hot / 60;
        cv_frame(x + c - i, y + c - i, i * 2, i * 2, bg_mix(200,  70));
        cv_rrect(x + c - 2, y + c - 2, 4, 4, 2, emb_heat(160 + hot / 2), T_BG);
        break;
    /* (FASE 9) THE REST OF THE FX SECTION GETS ITS BADGE TOO. AUTOPAN, SLICER and MASTER said what their knobs do
     * and not which thing is running, the same gap DIST, CHORUS and the two buses had before. Same plate, same
     * thermal light, same rule: the geometry is the effect's and the light is its own live signal -- the part's
     * level for the pan, the slicer's gate activity for the chop, the master peak for the rack. Nothing moves on
     * its own; what moves is when the effect does. */
    case 30: {                                                   /* AUTOPAN: the pan dot orbiting its centre */
        uint32_t a = (uint32_t)((ph * 512) + hot * 3) & 0xFFFFu;
        int32_t rr = s / 3, ox = x + c, oy = y + c;
        int32_t px = ox + ((bg_sin(a) * rr) >> 15), py = oy + ((bg_sin(a + 16384u) * rr) >> 15);
        cv_rect(ox - rr - 2, oy, 1, 1, T_DIM);                   /* L */
        cv_rect(ox + rr + 1, oy, 1, 1, T_DIM);                   /* R */
        cv_rrect(px - 2, py - 2, 5, 5, 2, emb_heat(150 + hot / 3), T_BG);
        cv_rect(ox - 1, oy - 1, 2, 2, bg_tint( T_MID, 70));
        break;
    }
    case 31: {                                                   /* SLICER: the steps of the gate */
        /* (FASE 2) THE EMPTY PLATE. This badge divided its 22 px into eight bars and then took one pixel off every
         * one of them: (s - 8) / 8 - 1 is 0 at the badge's size, so cv_rect() drew eight rects of zero width and the
         * page showed a plate with nothing inside it -- the owner's "cuadrado gris que no muestra nada". Eight bars
         * one pixel wide on a two pixel pitch now, and the step the gate is on is the one in the front colour:
         * a chop pattern, not eight columns filling the cell, and no per-bar blend in the image. */
        int32_t j, k = (int32_t)((ph >> 3) & 7u);
        /* (FASE 1 FX, 2026-12-06) THE BARS WERE T_DIM ON A DARK PLATE, WHICH IS WHY THE PAGE LOOKED LIKE IT HAD NO
         * BADGE. The owner read SLICER as "missing its mini icon" while the glyph was there at one third of the
         * panel's contrast; the bars are the palette's mid now, the step the gate is on is the accent, and the
         * plate's floor is lit, so the badge reads at 240 x 240 like the other FX badges do. */
        for (j = 0; j < 8; j++)
            cv_rect(x + 4 + j * 2, y + 6 + j, 1, s - 12 - j, j == k ? tint_text(T_ACCENT, 50) : T_MID);
        cv_rect(x + 4, y + s - 5, s - 8, 1, bg_tint( T_ACCENT, 45));
        break;
    }
    case 33: {                                                   /* M-WIDE: the stereo field, opening */
        /* (FASE 1 FX, 2026-12-06) THE TRIANGLE WAS THE COMPLAINT. "El triángulo actual se ve extraño": two open
         * strokes from one point read as an arrow, not as a field. A stereo field is a LENS between the two
         * channels -- closed at both ends, widest at the MID line, filled in the palette's accent, lit by the
         * width the knob is set to -- with the mid axis through it and L / R marked where the field reaches.
         * The geometry is symmetric about the plate's own centre, which is what the badge was missing. */
        int32_t d = 3 + hot / 40, yy, ww;                        /* 3..9: how far the field has opened */
        cv_rect(x + c, y + 5, 1, s - 10, bg_tint( T_MID, 45));          /* M: the mid axis */
        for (yy = 5; yy <= s - 6; yy++) {
            int32_t q = (yy - 5) * (s - 5 - yy);
            ww = 1 + q * d * 4 / ((s - 5) * (s - 5));
            cv_rect(x + c - ww, y + yy, ww * 2 + 1, 1, bg_tint( T_ACCENT, 28 + hot / 5));
        }
        cv_rect(x + c - d - 1, y + s - 5, d * 2 + 3, 1, bg_tint( T_MID, 55));   /* the field's floor */
        cv_rrect(x + 4, y + c - 1, 3, 3, 1, bg_tint( T_TEXT, 60), T_BG);        /* L */
        cv_rrect(x + s - 7, y + c - 1, 3, 3, 1, bg_tint( T_TEXT, 60), T_BG);    /* R */
        break;
    }
    case 32: {                                                   /* MASTER: the fader pair and the ceiling */
        int32_t j, yy = y + 6 + (s - 13) - ((s - 13) * hot) / 255;
        for (j = 0; j < 2; j++)
            cv_rect(x + 7 + j * 8, y + 6, 1, s - 12, T_DIM);
        cv_rect(x + 5, yy, 5, 3, T_TEXT);
        cv_rect(x + 13, yy, 5, 3, T_ACCENT);
        cv_rect(x + 4, y + s - 6, s - 8, 1, T_ACCENT);           /* the limiter's ceiling */
        break;
    }

    }
}

/* the frame counter's phase, for the pages that have no other clock to hand */
/* (FASE 7, 2026-12-20) both bodies moved to deco.c, the file with no module of its own: 126 B of the graph
 * window for the phase that needs 200. deco.c is included before this file, so the definitions are visible
 * here and to ui_graph.c; the calls and the pixels are the same. */
static void fx_emblem(int32_t x, int32_t y, int32_t s, int32_t kind, int32_t lvl);
static void tk_axes(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
static void tk_dot(int32_t x, int32_t y) { cv_rrect(x - 3, y - 3, 7, 7, 3, T_TEXT, T_SURF); }

/* DIST: in -> out of dist_shape's maths (the input's full scale +-131072 as the track's mix sees it) */
static int32_t tk_dist_y(uint32_t type, int32_t x, int32_t g, int32_t d)
{
    int32_t v = ((x >> 2) * g) >> 10;
    switch (type) {
    case DT_HEARTH: {
        int32_t h = softclip(v + 4800) - softclip(4800);
        int32_t sp = sine_i((uint32_t)v * 28000u) >> 3;             /* (v1.5.16) as above: the phase wraps */
        return clamp(h + sp, -32767, 32767);
    }
    case DT_FLUX: {
        int32_t jit = (sine_i((uint32_t)x * 9000u) * d) >> 9;      /* (v1.5.16) unsigned: a phase warp, defined */
        int32_t q = (v + jit) & ~(int32_t)((1u << (3u + (uint32_t)d / 20u)) - 1u);
        return softclip(q + (jit >> 1));
    }
    case DT_TAPE: {
        /* (v1.5.16) the TAPE cubic in 64 bits, as fx.c's dist_shape does: v passes 46 000 at full scale
         * and v * v * v overflows int32 there, so the curve drew a fold the audio never had. */
        int32_t x3 = (int32_t)(((int64_t)v * (((int64_t)v * v) >> 15)) >> 15);
        return softclip(v - (x3 / 3));
    }
    case DT_FOLD: {                                     /* (FASE 5) FOLD's own curve, as fx.c folds it: until now the
                                                         * graph drew SOFT's while the engine played this one */
        int32_t T = 8192 >> ((uint32_t)d >> 5), a = v < 0 ? -v : v;
        a &= 2 * T - 1;
        a = a > T ? 2 * T - a : a;
        a <<= 2 + ((uint32_t)d >> 5);
        return clamp(v < 0 ? -a : a, -32767, 32767);
    }
    case DT_CRUSH:                                      /* (FASE 5) CRUSH is a stair, not a curve: the levels the
                                                         * bit depth leaves, drawn as the DSP quantises them */
        return clamp(v & -(1 << (15 - (d >> 4))), -32767, 32767);
    case DT_SOFT:
    default: {
        int32_t b0 = softclip(2400);
        return softclip(v + 2400) - b0;
    }
    }
}
static void tech_dist(const track_t *t)
{
    int32_t d = t->p[P_DIST], g = 4096 + d * d * 2, i, py = 0, x0 = 22, y0 = TK_Y0, s = 100, cx = x0 + s / 2;
    int32_t cy = y0 + s / 2, en = bg_energy(), tone = t->p[P_DTONE];
    uint32_t type = (uint32_t)t->p[P_DTYPE] > DT_CRUSH ? DT_SOFT : (uint32_t)t->p[P_DTYPE];
    tk_axes(x0, y0, x0 + s, y0 + s);
    cv_rect(x0, cy, s, 1, T_LINE);
    cv_rect(cx, y0, 1, s, T_LINE);
    /* (FASE 3, 2026-12-23) THE DOTTED UNITY DIAGONAL IS GONE. It was 26 one-pixel dots at the curve's own 45 degrees,
     * drawn to say "in equals out" over a plot that already has both axes, the 0 dB crosshair and the curve itself:
     * the third way of saying the same thing, and the only one that was decoration. Removing it frees the bytes the
     * six tunnel rings of DELAY 3 and the CHORUS ridge spend, so neither has to come out of another page. The curve,
     * the axes, the crosshair, the level dot, the tone response and the badge are untouched. */
    for (i = 0; i <= s; i++) {
        int32_t x = (i - s / 2) * 131072 / (s / 2), y = cy - tk_dist_y(type, x, d ? g : 4096, d) * (s / 2) / 32767;
        y = clamp(y, y0, y0 + s);
        if (i)
            cv_line_t(x0 + i - 1, py, x0 + i, y, heat_y(y < cy ? y : 2 * cy - y, y0, cy, T_THEME), 2);
        py = y;
    }
    if (en > 2) {                                       /* the level now, on the curve */
        int32_t xi = s / 2 + en * (s / 2) / 256;
        tk_dot(x0 + xi, clamp(cy - tk_dist_y(type, en * 512, d ? g : 4096, d) * (s / 2) / 32767, y0, y0 + s));
    }
    fx_emblem(TK_X1 - TK_EMB - 3, TK_Y0 + 2, TK_EMB, 23, (int32_t)clamp(en * 3, 0, 255));   /* (FASE 6) the model */
    {   /* the tone: a low-pass's response, its corner from TONE and DRIVE (fx.c track_dist k) */
        int32_t k = clamp(32000 - d * 95 + tone * 300, 2500, 32767), fx = 140, fw = 82, fc = fx + 8 + (k - 2500) * (fw - 34) / 30267, f;
        {   /* (v3.5.7) IT STOPS AT THE PANEL AND IT HAS A GRADIENT. With TONE at +100 % and LEVEL high the bar
             * started at 222 and ran 82 px more, past the panel's edge; it is clamped to its own track now. */
            int32_t bx = fx + ((tone + 64) * fw >> 8), bw = ((int32_t)t->p[P_LEVEL] * fw >> 8), bwid = fx + fw - bx;
            if (bw > bwid)
                bw = bwid > 0 ? bwid : 0;
            ux_gradbar(bx, y0 + 6, bw, 4, T_THEME, 0);
        }
        tk_axes(fx, y0 + 30, fx + fw, y0 + s);
        py = y0 + 34;
        for (f = 0; f <= fw; f++) {
            int32_t r = fx + f <= fc ? 0 : (fx + f - fc) * (fx + f - fc) / 6, y = clamp(y0 + 34 + r, y0 + 34, y0 + s);
            if (f)
                cv_line_t(fx + f - 1, py, fx + f, y, heat_y(y, y0 + 34, y0 + s, T_THEME), 2);
            py = y;
        }
    }
}


/* (3.1) THE REVERB ANSWERS THE NOTES. fx_vu[5] is the peak the reverb bus actually returned this
 * frame (fx.c publishes it), so the picture follows the effect, not a timer: a note starts a tail,
 * the envelope rises at once and falls slowly, and the expansion phase only advances while there is
 * something to show. One compare and one shift a frame; no per-sample work, no allocation, and no
 * lock between the DSP and the UI (the UI reads the published peak, as every other meter does). */
static uint8_t rev_act;
static int32_t rev_ph;
static uint32_t rev_fr = 0xFFFFFFFFu;
static void rev_tick(void)
{
    int32_t lvl;
    if (rev_fr == ui.frame)
        return;
    rev_fr = ui.frame;
    lvl = clamp((int32_t)fx_vu[5], 0, 32767) * 255 / 32767;
    if (lvl >= (int32_t)rev_act)
        rev_act = (uint8_t)lvl;                         /* (3.1) the note: lit at once */
    else                                                /* the tail: fall towards the level it has now (7/8 a
                                                         * drawn frame): no oscillation under a steady return, one
                                                         * multiply and a shift, and it reaches 0 -- the graph rests */
        rev_act = (uint8_t)(lvl + (((int32_t)rev_act - lvl) * 7 >> 3));
    if (rev_act > 4)
        rev_ph = (rev_ph + 4) & 255;
    else
        rev_ph = 0;
}

/* REVERB: the impulse response */
static void tech_rev(void)
{
    int32_t size = song.g[G_RSIZE], damp = song.g[G_RDAMP], pre = song.g[G_RPRE], spring = song.g[G_RTYPE] == 1;
    int32_t x0 = TK_X0 + 6, w = PANEL_W - 12, base = TK_Y1 - 4, h = 92, len = 40 + size * (w - 50) / 127;
    int32_t gap = song.g[G_RTYPE] <= 1 ? clamp(pre, 0, 100) * 40 / 100 : 0;   /* (PRE: ROOM, SPRING; else AIR) */
    int32_t i, ty = song.g[G_RTYPE], mod = song.g[G_RMOD];
    rev_tick();
    tk_axes(x0, TK_Y0, x0 + w, base);
    /* (FASE 5e) the model's own badge, 26 px in the panel's bottom-right corner (the tail is shortest there), lit by
     * what the bus returns: the page says WHICH reverb it is showing, not only that it is a reverb. */
    /* (FASE ADICIONAL 2) the badge moved to the top-right corner: the impulse response is tallest at its left and
     * decays to the right, so the foot of the panel is where its last (shortest) bars are -- and where the 26 px
     * plate used to cover them. The tail's own ends are the emptiest ink on the page. */
    fx_emblem(TK_X1 - TK_EMB - 3, TK_Y0 + 2, TK_EMB, ty, rev_act);
    if (ty == 3) {                                      /* RESO: the room's four strings resolved into combs, each
                                                         * ringing as long as SIZE lets it and as bright as DAMP leaves
                                                         * it, with the energy travelling along it */
        /* (3.2) RESO and CLOUD were the same picture twice (the owner: "los que tienen la nueva animacion
         * tienen todos la misma"). RESO is now a RESOLVER: fixed strings, a comb whose teeth get finer as
         * SIZE rises, and DOTS RUNNING ALONG each string (the resolution's energy), brighter with what the
         * bus returns. CLOUD below is a swarm that breathes and puffs. Different geometry, different motion,
         * both from tables and ui.frame: no per-pixel trigonometry, no allocation. */
        int32_t nd = 3 + song.g[G_RRATE] / 32, fr = (int32_t)((ui.frame * (1u + (uint32_t)rev_act / 32u)) & 63u);
        for (i = 0; i < 4; i++) {
            int32_t x = x0 + 30 + i * 44 + (mod > 64 && i >= 2 ? 10 : 0), k, hh = 30 + size * 55 / 127;
            int32_t len = clamp(hh * 3 / 2, 20, w - (x - x0) - 8);
            uint16_t sc = heat_col(clamp(200 - i * 22 - damp / 2 + (int32_t)rev_act / 6, 20, 236));
            for (k = 0; k < 6; k++) {                       /* the comb: six teeth, finer as SIZE rises */
                int32_t th = hh - k * hh / (3 + (127 - size) / 20 + 1), yy;
                if (th <= 0)
                    break;
                yy = base - th;
                cv_rect(x + k * (6 + i), yy, 2, th, heat_col(clamp(220 - k * 30 - damp, 20, 236)));
            }
            cv_rect(x - 2, base - hh - 6, 1, hh + 6, T_MID);
            cv_rect(x - 2, base - hh - 6, len, 1, bg_tint( sc, 55));    /* the string itself */
            for (k = 0; k < nd; k++) {                      /* the energy running out along it: the resolution */
                int32_t ph = (fr * (2 + i) + k * (len / nd) + i * 7) % len;
                int32_t y = base - hh - 6 + (ph * (hh + 6) / len);
                uint16_t dc = bg_mix(clamp(150 + (int32_t)rev_act / 2 + ph * 90 / len, 40, 250), 
                                     70 + (int32_t)rev_act / 4);
                cv_rect(x - 2 + ph, y, 2, 1, dc);
                if ((k & 1) == 0)
                    cv_pset(x - 2 + ph - 1, y, bg_tint( dc, 45));      /* a soft head on every other one */
            }
            if (rev_act > 10) {                             /* a note: each string answers with a travelling pulse */
                int32_t pass;
                for (pass = 0; pass < 2; pass++) {
                    int32_t pulse = ((rev_ph + pass * 80) * (3 + i + pass)) % (len > 0 ? len : 1);
                    int32_t yy = base - hh - 6 + pulse * (hh + 6) / (len > 0 ? len : 1);
                    if (yy > TK_Y0 && yy < base - 2 && x - 2 + pulse > x0 && x - 2 + pulse < x0 + w)
                        cv_rrect(x - 3 + pulse, yy - 2, pass == 0 ? 5 : 3, pass == 0 ? 4 : 3, 2,
                                 bg_mix(220 + (int32_t)rev_act / 6 + pass * 15, 
                                        (pass == 0 ? 70 : 45) + (int32_t)rev_act / 4), T_SURF);
                }
            }
            if (rev_act > 24)                               /* a strong note: a bright resonance flash on each string */
                cv_rect(x - 1, base - hh - 8, 3, 2, bg_mix(245,  60 + (int32_t)rev_act / 5));
        }
        return;
    }
    if (ty == 4) {                                      /* CLOUD (0.6.12): a swarm of dots, as many as RATE, drifting back
                                                         * over SIZE while it sounds; AIR lifts or sinks the whole cloud
                                                         * (and warms / cools it), MOD splits it into octave layers;
                                                         * the grains playing now bigger; FREEZE: a line over them */
        int32_t air = clamp(pre, -24, 24), cy = (TK_Y0 + base) / 2 - air * 30 / 24, nd = 24 + song.g[G_RRATE] / 3;
        int32_t breath = 1000 + (bg_sin((uint32_t)ui.frame * 900u) >> 7) * 40 / 256,   /* the cloud fills and empties */
                grow = 1000 + (int32_t)rev_act * 8 / 5;                                 /* .. and a note pushes it out */
        int32_t spread = (40 + size * (w - 40) / 127) * clamp(breath * grow / 1000, 700, 1600) / 1000;
        int32_t live = bg_energy() > 2 || rev_act > 6, k;
        uint32_t fr = live ? ui.frame : 0u;
        /* (3.2) CLOUD: a swarm, not strings. Three depths of grain (far small and dim, near large and
         * bright), the whole cloud breathing, MOD splitting it into octave layers, and on a note a puff
         * that leaves the middle -- a shape RESO does not have. Same table field as before. */
        for (i = 0; i < nd; i++) {
            uint32_t hsh = (uint32_t)(i + 1) * 2654435761u, sp = 1u + (hsh >> 28);
            int32_t depth = (int32_t)((hsh >> 26) % 3u), sz = depth == 0 ? 1 : depth == 1 ? 2 : 3;
            int32_t lane = (int32_t)((hsh >> 20) % 100u) < mod * 3 / 4 ? (int32_t)((hsh >> 24) % 3u) + 1 : 0;
            int32_t dx = (int32_t)(((hsh >> 8) + fr * sp) % (uint32_t)spread);
            int32_t gx = x0 + w - 6 - dx, wob = (bg_sin((hsh >> 6) + fr * 900u) * (3 + depth * 2)) >> 15;
            int32_t gy = cy - (lane == 1 ? 24 : lane == 2 ? -24 : lane == 3 ? 12 : 0) + (int32_t)((hsh >> 4) % 13u) - 6 + wob;
            int32_t fade = 1000 - dx * 1000 / (spread ? spread : 1);    /* (older, further back: cooler) */
            uint16_t c = heat_col(clamp(fade * (140 + depth * 30) / 1000 + air * 2 - damp / 3 + 20, 8, 240));
            if (gy > TK_Y0 + 1 && gy < base - 2 && gx > x0 && gx < x0 + w - 2)
                cv_rect(gx, gy, sz, sz, c);
        }
        if (rev_act > 8) {                              /* the puff: the note's front leaving the cloud */
            int32_t pr = 4 + (rev_ph & 63), ph2 = 26 + (rev_ph & 31);
            gw_orbit_ring(x0 + w / 2, cy, pr + ph2, (pr + ph2) * 2 / 3,
                          bg_mix(200,  clamp(120 + (int32_t)rev_act / 2 - pr * 2, 20, 220)), 1);
        }
        for (k = 0; k < (int32_t)CL_N; k++) {            /* the grains now: their place in their life, their pitch */
            int32_t gx, gy, up;
            if (!cl_g[k].len || !live) continue;
            gx = x0 + w - 6 - (int32_t)cl_g[k].age * spread / (int32_t)cl_g[k].len;
            up = cl_g[k].inc > 50000u ? 24 : cl_g[k].inc < 24000u ? -24 : 0;
            gy = cy - up + (int32_t)(k % 5u) * 3 - 6;
            if (gy > TK_Y0 + 2 && gy < base - 3)
                cv_rrect(gx - 2, gy - 2, 5, 5, 2, heat_col(clamp(200 + air * 2, 60, 250)), T_SURF);
        }
        cv_rect(x0 + 2, cy, 3, 1, T_MID);                /* (where AIR has it) */
        if (size >= 127)
            cv_rect(x0 + 4, TK_Y0 + 4, w - 8, 1, T_ACCENT);
        return;
    }
    if (rev_act > 10) {                                 /* the tail's answer: three wavefronts leaving the hit,
                                                         * drawn before the data so they never hide it */
        int32_t cxr = x0 + 6 + gap + len / 2, cyr = base - 40, k, rad = 5 + (rev_ph & 63);
        for (k = 0; k < 3; k++) {
            int32_t rr = rad + k * 13;
            if (rr > 54)
                continue;
            gw_orbit_ring(cxr, cyr, rr, rr * 2 / 3,
                          bg_mix(150 + rev_act / 3,  40 + k * 22), 1);
        }
    }
    cv_rect(x0, base - h, 3, h, T_TEXT);                /* the dry hit */
    /* (v2.1) THE TAIL AS A STAIRCASE. The decay was a cloud of 1 px columns: a texture, not a shape, and at 240 px
     * the eye cannot follow it. The same envelope is now a row of 3 px bars with a 1 px gap -- the bars of the
     * reference -- so the slope of the decay, its length with SIZE and its brightness with DAMP read straight off
     * the picture. Nothing about the maths changed: same envelope, same breathing with the bus, same SPRING ripple. */
    for (i = 0; i < len && x0 + 6 + gap + i < x0 + w - 3; i += 4) {
        int32_t env = 1000 - i * 1000 / len, r = (int32_t)(((uint32_t)(i + 7) * 2654435761u) >> 22) % 1000;
        int32_t bh = env * (400 + r * 6 / 10) / 1000 * h / 1000;
        int32_t heat = clamp(env * 230 / 1000 - i * damp / (len + 1) + (int32_t)rev_act / 8, 6, 246);
        if (rev_act > 4)                                /* the tail breathes with what the bus returns */
            bh += bh * (int32_t)rev_act / 900;
        if (spring)
            bh = bh * (600 + (bg_sin((uint32_t)(i * i * 9)) >> 6) * 400 / 512) / 1000;
        if (bh > 0) {
            cv_rect(x0 + 6 + gap + i, base - bh, 3, bh, heat_col(heat));
            cv_rect(x0 + 6 + gap + i, base - bh, 3, 1, tint_text(heat_col(heat), 55));   /* the bar's head */
        }
        if (ty == 2 && mod && i % 4 == 0 && bh > 4) {   /* SHIMMER: sparks an octave (+ AIR) over the tail, denser
                                                         * and animated; a second layer lifts them further on a note */

            int32_t air = clamp(pre, -24, 24), sy = base - bh - 6 - (i * 7 % 23) * mod / 127 - air * 18 / 24
                       + (int32_t)((bg_sin((uint32_t)(ui.frame * 1200u + i * 31u)) >> 12) * (2 + (int32_t)rev_act / 50));
            if (sy > TK_Y0 && sy < base - 2) {
                cv_rect(x0 + 6 + gap + i, sy, 2, 2, heat_col(clamp(heat + 40 + air * 3, 0, 250)));
                if (rev_act > 10)
                    cv_rect(x0 + 6 + gap + i + 1, sy - 3 - (int32_t)rev_act / 40, 1, 1,
                            heat_col(clamp(heat + 70 + air * 3, 0, 250)));
            }
        }
    }
    if (ty == 0) {                                     /* ROOM: a small hall's comb teeth, breathing with the
                                                         * return: the front four, their ghosts behind, and a second
                                                         * row that wobbles as the tail does -- a room, not a string */
        int32_t k;
        for (k = 1; k <= 4; k++) {
            int32_t cx = x0 + 6 + gap + k * len / 5;
            int32_t wob = (int32_t)((bg_sin((uint32_t)(ui.frame * 150u + k * 90u)) >> 11) * (2 + (int32_t)rev_act / 40));
            int32_t ch = 4 + k * 3 + (int32_t)rev_act / 24 + wob;
            if (cx > x0 + w - 2) break;
            cv_rect(cx - 1, base - ch / 2, 3, ch / 2, bg_mix(95 + k * 14,  14 + (int32_t)rev_act / 8));   /* ghost */
            cv_rect(cx, base - ch, 1, ch, bg_mix(120 + k * 20,  35 + (int32_t)rev_act / 5));
            cv_rect(cx + 2, base - (2 + k) - wob / 2, 1, 2 + k, bg_mix(150 + k * 12,  28 + (int32_t)rev_act / 6));
        }
    }
    if (ty == 1) {                                               /* SPRING: a coil that wobbles while it sounds, and a
                                                         * chirp that travels the tail -- distinct from ROOM's teeth */
        int32_t i;
        int32_t amp = 2 + song.g[G_RMOD] / 40 + (int32_t)rev_act / 45;
        for (i = 0; i + 5 < len; i += 6) {
            int32_t xx = x0 + 6 + gap + i;
            int32_t yy = base - 3 + (((i / 6) & 1) ? -amp : amp)
                       + (int32_t)((bg_sin((uint32_t)(ui.frame * 900u + i * 17u)) >> 13) * amp / 4);
            if (xx > x0 + w - 3) break;
            cv_rect(xx, yy, 2, 2, bg_mix(150 + i * 2,  30 + (int32_t)rev_act / 6));
            cv_rect(xx + 2, yy - (((i / 6) & 1) ? 2 : -2), 2, 2, bg_mix(175 + i * 2,  22 + (int32_t)rev_act / 8));
        }
    }
    if (ty == 1 && rev_act > 3) {                      /* SPRING: one or two chirp markers travelling the tail */
        int32_t cp = x0 + 6 + gap + ((int32_t)rev_ph * len / 256) % (len > 1 ? len : 1);
        if (cp > x0 + 5 && cp < x0 + w - 2)
            cv_rrect(cp - 2, base - 9, 5, 9, 2, bg_mix(210,  60 + (int32_t)rev_act / 4), T_SURF);
        if (rev_act > 18) {
            int32_t cp2 = x0 + 6 + gap + (((int32_t)rev_ph * 3 / 2) * len / 256) % (len > 1 ? len : 1);
            if (cp2 > x0 + 5 && cp2 < x0 + w - 2)
                cv_rrect(cp2 - 1, base - 5, 3, 5, 1, bg_mix(235,  45 + (int32_t)rev_act / 5), T_SURF);
        }
    }
}

/* (v2.1) REVERB 2: THE SAME TAIL, ONE PER SIDE. The bar row of the REVERB page, split over the centre line: the
 * left channel's decay up, the right channel's down, WIDE deciding how far apart the two rows start and FILT how
 * warm they are. The wobble is one offset a bar, not a sine a column, so the page costs less than the columns did. */
static void tech_rev2(void)
{
    int32_t mod = tk(0), wide = tk(3) * 8 / 1000, filt = song.g[G_RFILT];
    int32_t x0 = TK_X0 + 6, w = PANEL_W - 12, mid = (TK_Y0 + TK_Y1) / 2, i, fade;
    int32_t wob = (int32_t)((bg_sin((uint32_t)(ui.frame * (120u + ((uint32_t)song.g[G_RRATE] & 127u) * 8u))) * mod) >> 12) * 12 / 1000;
    rev_tick();
    cv_rect(x0, mid, w, 1, T_RAISE);
    for (i = 0; i + 3 < w; i += 4) {
        int32_t env = 1000 - i * 1000 / w;
        int32_t bh = env * (44 + (int32_t)rev_act * 26 / 255) / 1000;
        int32_t heat = clamp(env * 200 / 1000 + filt + (int32_t)rev_act / 8, 6, 246);
        if (bh <= 0)
            continue;
        /* (FASE 7) THE TAIL COOLS INTO THE GROUND, IT DOES NOT PUNCH HOLES IN IT. heat_col at the far end of the
         * tail is darker than the page's gradient, so the last bars read as loose dark rectangles sitting on the
         * symmetry line, on a page where nothing else is dark. Mixed towards T_BG, the same tail fades away. */
        fade = 42 + env * 58 / 1000;
        cv_rect(x0 + i, mid - 2 - wide - bh - wob / 4, 3, bh, bg_tint( heat_col(heat), fade));
        cv_rect(x0 + i, mid + 2 + wide + wob / 4, 3, bh, bg_tint( heat_col(heat - 12), fade));
    }
    /* (FASE 7) AND ITS BADGE, where REVERB puts its own: the model this page is running, lit by the return. */
    fx_emblem(TK_X1 - TK_EMB - 3, TK_Y0 + 2, TK_EMB, (int32_t)song.g[G_RTYPE], rev_act);
}



/* (v2.42.11) THE SECOND CHORUS PICTURE IS GONE. tech_chorus drew the same bus as graph_chorus in ui_graph.c --
 * two implementations, two rate ramps, two grounds -- and only one of them ever got a fix at a time: the owner saw the
 * dark band and the rate that only answered RATE on whichever one the page dispatched. The CHORUS page keeps
 * graph_chorus (three taps, the heads, the DSP's period, its badge); graph_tech hands G_CRATE back. The resource
 * gate also wanted the bytes: the duplicate was ~1.3 KB of XIP. */


/* MASTER EQ: the response of the same Q24 biquad the audio path runs, on a logarithmic
 * 20 Hz .. 20 kHz X axis. (1.8.6) The old graph plotted the parameter index as if it were
 * a frequency, put 125 / 2k / 20k at the wrong columns and let -12 overlap the bottom
 * labels; it also clamped a bad Y in a way that could fold the line. This maps X once,
 * maps dB symmetrically around 0 dB, and clamps both ends before drawing. */
static const uint16_t EQ_AXIS_HZ[33] = {
    20, 25, 31, 38, 47, 59, 73, 91, 112, 140, 173, 215, 267, 331, 411, 510,
    632, 785, 974, 1209, 1500, 1861, 2310, 2866, 3557, 4413, 5477, 6796, 8434, 10466,
    12988, 16117, 20000
};
static int32_t eq_hz_at(int32_t i)                   /* x 0..212 -> Hz, log spaced */
{
    int32_t q = i * 32 / 212, r = i * 32 % 212;
    if (q >= 32)
        return EQ_AXIS_HZ[32];
    return EQ_AXIS_HZ[q] + (EQ_AXIS_HZ[q + 1] - EQ_AXIS_HZ[q]) * r / 212;
}
static int32_t eq_hz_x(int32_t hz)                  /* Hz -> x 14..226 */
{
    int32_t i = 0;
    while (i < 31 && hz > EQ_AXIS_HZ[i + 1])
        i++;
    /* The table's intervals are 212 / 32 px each; divide once, not once per term,
     * so 20 kHz lands on the graph's right edge (x 226), not short of it. */
    return 14 + (i * 212 + (hz - EQ_AXIS_HZ[i]) * 212 / (EQ_AXIS_HZ[i + 1] - EQ_AXIS_HZ[i])) / 32;
}
static int32_t eq_param_hz(void)                    /* the cutoff the audio filter uses */
{
    return (int32_t)EQ_HZ[clamp(song.g[G_EQFREQ], 0, 127)];
}
/* "30" / "1.2k": the frequency the control point sits on, as the page reads it */
static void eq_hz_txt(char *b, int32_t hz, int32_t n)
{
    char t[8];
    if (hz < 1000) {
        fmt_int(b, hz);
        return;
    }
    fmt_int(t, hz / 1000);
    str_cpy(b, t, (uint32_t)n);
    str_cat(b, (uint32_t)n, ".");
    fmt_int(t, (hz % 1000) / 100);
    str_cat(b, (uint32_t)n, t);
    str_cat(b, (uint32_t)n, "k");
}
/* Q24.8 dB -> "+9.6 dB" */
static void eq_db_txt(char *b, int32_t q8, int32_t n)
{
    char t[8];
    int32_t a = q8 < 0 ? -q8 : q8;
    b[0] = 0;
    str_cpy(b, q8 < 0 ? "-" : "+", (uint32_t)n);
    fmt_int(t, a / 256);
    str_cat(b, (uint32_t)n, t);
    str_cat(b, (uint32_t)n, ".");
    fmt_int(t, (a % 256) * 10 / 256);
    str_cat(b, (uint32_t)n, t);
    str_cat(b, (uint32_t)n, " dB");
}
/* the EQ response at plot column i as a y inside the plot: shared by the ground fill and the curve, so the
 * biquad curve is computed with the same expression in both loops */
static __attribute__((noinline)) int32_t eq_y_at(int32_t i, int32_t gw, int32_t mid_y, int32_t gtop, int32_t gbot)
{
    int32_t db = fx_master_eq_hz_db(eq_hz_at(i * 212 / gw));
    return clamp(mid_y - db * 44 / (24 * 256), gtop, gbot);
}
static void tech_master_eq(void)
{
    int32_t mode = clamp(song.g[G_EQMODE], 0, 4);
    /* (MINI FASE FX 2026-12-11) THE dB SCALE HAS ITS OWN GUTTER. The plot opened at x 32 and the three labels
     * were drawn at x 8..14, over the panel's border and the plot's first column: "+12" lost its sign against the
     * rim and "-12" sat on the grid. The plot starts at 40 and the labels are right-aligned at 37, which is a
     * gutter inside the box, clear of the border and of the grid. The plot is 8 px narrower; every column, mark
     * and label is placed through EQ_X, so nothing else moves. */
    int32_t y0 = TK_Y0, gx0 = 40, gw = 184, gtop = y0 + 20, gbot = y0 + 84, i;
    int32_t mid_y = y0 + 53, px = gx0, py = mid_y;
    static const char *const MODES[] = {"BYPASS", "PEAK/BELL", "NOTCH", "LOW SHELF", "HIGH SHELF"};

    gw_oct_panel(8, y0 - 2, 224, 104, 4, T_BG, T_LINE, mode > 0, T_ACCENT);
    cv_rect(12, y0 + 2, 216, 14, T_RAISE);
    /* (MINI FASE FX 2026-12-11 bis) THE TITLE CLEARS THE PANEL'S CORNER. At x 16 the M sat on the 4 px arc of the
     * box and was cut by it; at 20 it starts inside the strip's own 4 px margin, like the mode on the right. */
    cv_text_on(20, y0 + 2 + CAP_IN(S, 14), &AF_S, "MASTER BIQUAD EQ", T_THEME, T_RAISE);
    cv_text_on(140, y0 + 2 + CAP_IN(S, 14), &AF_S, MODES[mode], mode ? T_ACCENT : T_DIM, T_RAISE);

    /* (3.4) EDIT > FILTER's bay is the reference and this is its language: a named logarithmic grid, a dB scale in
     * a gutter the curve never crosses, the band's own energy behind it as a backdrop, the area between the curve
     * and 0 dB filled so a boost and a cut read at a glance, the shelf's plateau and the bell's width drawn from the
     * parameters, and the control point with its frequency and gain written on it. Every number comes from
     * fx_master_eq_hz_db(), the Q24 biquad the audio path runs: a drawing of the filter, not of the knobs. */
    cv_rect(gx0, mid_y, gw, 1, T_LINE);
    cv_rect(gx0, mid_y - 22, gw, 1, T_RAISE);
    cv_rect(gx0, mid_y + 22, gw, 1, T_RAISE);
    {
        int32_t mark_hz = eq_param_hz(), mark_x, mark_y, mark_db;
        int32_t gain_db = clamp(song.g[G_EQGAIN], -24, 24), q = clamp(song.g[G_EQQ], 0, 127);
        char b[32];
        /* Hz -> x on the plot: the axis table spans 212 px and the plot 192, in its own frame */
        #define EQ_X(hz) (gx0 + (clamp(eq_hz_x(hz), 14, 226) - 14) * gw / 212)
        for (i = 0; i < 3; i++) {
            static const int32_t GL[3] = {100, 1000, 10000};
            static const char *const GN[3] = {"100", "1k", "10k"};
            int32_t gx = EQ_X(GL[i]);
            cv_rect(gx, gtop, 1, gbot - gtop, T_GRID);
            if (i < 2)                                 /* (10k's line has no room for a name before 20k's) */
                cv_text_on(gx - 7, y0 + 87, &AF_S, GN[i], T_DIM, T_BG);
        }
        cv_rect(gx0, gtop, 1, gbot - gtop, T_GRID);
        /* (bis) the two end labels move one row right of the box's own edge: at 10 the "2" was cut by the 1 px
         * border of the panel, and at 230 the "k" sat on the other one */
        cv_text_on(12, y0 + 87, &AF_S, "20", T_LINE, T_BG);
        cv_text_r(228, y0 + 87, &AF_S, "20k", T_LINE, T_BG);
        /* the gain scale, in the gutter: the plot runs +-24 dB, so +12 and -12 sit halfway to each end */
        cv_text_r(gx0 - 3, mid_y - 28, &AF_S, "+12", T_DIM, T_BG);
        cv_text_r(gx0 - 3, mid_y - 6, &AF_S, "0", T_DIM, T_BG);
        cv_text_r(gx0 - 3, mid_y + 16, &AF_S, "-12", T_DIM, T_BG);
        /* (7.3) THE FLOOR UNDER THE CURVE: the console's four-band ramp (ui_fxb.c fxb_grad) between the response and
         * the plot's floor, so a boost has a body and a cut reads as a depth. Drawn before the energy bars and the
         * curve, so both keep their contrast; two columns a step, mixed once per band. */
        {   /* (1.2.6) THE MAIN SCREEN'S GRADIENT, UNDER THE CURVE. The fill used to be six staggered slabs mixed
             * from T_BG towards the theme and the accent: a local blend that restarted under every column, so the
             * body read as texture instead of as light -- the same defect the owner reported on FX's first page.
             * It is the ground the console's graphs are drawn on now (HOME's views, hv_grad; FX > BUSES' blocks,
             * fxb_grad: ux_ground_rows, solid, panel 22..62 % and accent 10..45 % from the top of the plot to its
             * floor), resolved by ABSOLUTE row through the clip, so one height is one colour in every column and
             * the fill is the page's own gradient showing through. Solid rows: one fill per colour the palette has,
             * not one per pixel. */
            for (i = 0; i <= gw; i += 2) {
                int32_t y2 = eq_y_at(i, gw, mid_y, gtop, gbot);
                if (y2 + 1 >= gbot)
                    continue;
                ux_ground_rows(gx0 + i, gtop, 2, gbot - gtop, 22, 62, 10, 45, y2 + 1, gbot, 100);
            }
        }
        /* (FASE 3, 2026-12-23) THE 28-BAND ENERGY BACKDROP IS GONE. It was the scope's spectrum, 28 bars painted
         * under the response with the comment's own admission that it is "not a measurement of the EQ": a second
         * signal drawn behind a filter curve, and the one part of the page nothing on the page is about. Its bytes
         * are what pays for the FX figures restored in this change. The grid, the dB gutter, the ground fill (the
         * console's gradient resolved by absolute row), the curve, the band's own plateau/width, the control point
         * with its frequency and gain, and the mode line all stay. */
        mark_x = EQ_X(mark_hz);
        mark_db = fx_master_eq_hz_db(mark_hz);
        mark_y = clamp(mid_y - mark_db * 44 / (24 * 256), gtop, gbot);
        for (i = 0; i <= gw; i++) {
            int32_t y = eq_y_at(i, gw, mid_y, gtop, gbot);
            /* (1.2.6) THE LIFT AND THE CUT ARE A GRADIENT, not one flat 40 % slab: each column is filled in three
             * steps whose strength follows the row's own place in the plot, so the body brightens towards the
             * 0 dB line the way the console's grounds brighten towards their floor (HOME's views, hv_grad). The
             * colours stay the ones that say what the shape does -- theme for a lift, accent for a cut. */
            {
                int up = y < mid_y, dn = y > mid_y;   /* clamped y keeps the sign of db on this plot */
                if (up || dn) {
                    int32_t k3, span3 = up ? mid_y - y : y - mid_y, ya = up ? y : mid_y;
                    uint16_t col = up ? T_THEME : T_ACCENT;
                    for (k3 = 0; k3 < 3; k3++) {
                        int32_t a3 = ya + span3 * k3 / 3, b3 = ya + span3 * (k3 + 1) / 3;
                        int32_t fr = (b3 - gtop) * 100 / (gbot - gtop);
                        if (b3 > a3)
                            cv_rect(gx0 + i, a3, 1, b3 - a3, bg_tint( col, 18 + fr * 27 / 100));
                    }
                }
            }
            if (i) {
                int32_t pct = clamp(45 + (mid_y - y) * 4, 0, 100);
                cv_line_t(px, py, gx0 + i, y, tint_acc(T_THEME, pct), 2);
            }
            px = gx0 + i;
            py = y;
        }
        /* (3.2) What the shape means, which the knob's own number cannot say: a shelf settles on a plateau (dashed,
         * on its side of the corner), a bell and a notch have a width the Q gives them (a bracket at the band's
         * level, end ticks included). A corner at the axis edge would leave no plateau to dash, so the line is held
         * to a readable length on its own side. */
        if (mode == 3 || mode == 4) {
            int32_t py2 = clamp(mid_y - gain_db * 44 / 24, gtop, gbot);
            int32_t xa = mode == 3 ? gx0 : mark_x + 1, xb = mode == 3 ? mark_x : gx0 + gw;
            if (mode == 3 && xb < gx0 + 30)
                xb = gx0 + 30;
            if (mode == 4 && xa > gx0 + gw - 30)
                xa = gx0 + gw - 30;
            for (i = xa; i + 2 < xb; i += 6)
                cv_rect(i, py2, 3, 1, T_MID);
        } else if (mode == 1 || mode == 2) {
            int32_t qx = 8 + q;                            /* Q ~ qx / 16: 0,5 .. 8,4 */
            int32_t half = mark_hz * 8 / qx;               /* half the band's width, Hz */
            int32_t xa = EQ_X(mark_hz - half < 20 ? 20 : mark_hz - half);
            int32_t xb = EQ_X(mark_hz + half > 20000 ? 20000 : mark_hz + half);
            if (xb - xa > 2) {
                cv_rect(xa, mark_y, xb - xa, 1, T_DIM);
                cv_rect(xa, mark_y - 2, 1, 5, T_DIM);
                cv_rect(xb - 1, mark_y - 2, 1, 5, T_DIM);
            }
        }
        if (mode > 0) {
            cv_rect(mark_x, gtop, 1, gbot - gtop, T_LINE);          /* the point's frequency */
            cv_rect(mark_x - 3, mark_y - 3, 7, 7, T_ACCENT);        /* and where the curve is on it */
            cv_rect(mark_x - 1, mark_y - 1, 3, 3, T_TEXT);
        }
        /* its reading, in a chip at the plot's top right: "30 Hz +9.6 dB" */
        b[0] = 0;
        eq_hz_txt(b, mark_hz, (int32_t)sizeof b);
        str_cat(b, (uint32_t)sizeof b, " Hz ");
        eq_db_txt(b + str_len(b), mark_db, (int32_t)sizeof b - str_len(b));
        {
            int32_t tw = (int32_t)str_len(b) * 7 + 6;
            /* the chip goes to the side of the plot the band is not on, so it never sits on the curve or on the
             * shelf's plateau: a lift reads at the bottom, a cut at the top */
            /* (MINI FASE FX 2026-12-11) THE CHIP STAYS INSIDE THE PLOT. On a cut it was drawn at gtop - 1, one
             * row above the graph's top edge, on the header band where the title and the mode sit: the owner's
             * "las letras deben permanecer dentro del cuadro de la gráfica". At gtop + 1 it is inside the box on
             * both sides and still clear of the curve, which never reaches the top row of a cut. */
            /* (bis) AND IT CLEARS THE SCALE BELOW. At gbot - 11 the bottom chip covered the "20k" label's row
             * and the tops of the energy bars; at gbot - 26 it has two rows of air over the bars and sits three
             * rows above the axis labels. */
            int32_t chip_y = mark_y < mid_y ? gbot - 26 : gtop + 1;
            cv_rect(gx0 + gw - tw, chip_y, tw, 11, T_RAISE);
            cv_text_on(gx0 + gw - tw + 3, chip_y + CAP_IN(S, 11), &AF_S, b, mode > 0 ? T_TEXT : T_DIM, T_RAISE);
        }
        #undef EQ_X
    }
}

/* MASTER: Modular 4-Slot Master FX Rack + Globals Meters (QUANTUM GAMMAWAVE // QG-1) */
/* (FASE 2, 2026-12-06) `tech_master` IS GONE, AND IT COULD NOT BE DRAWN. It was reachable only from
 * `case G_CLIP`, and G_CLIP is the first knob of the MASTER page -- which draw_graph() answers with
 * graph_master() BEFORE this switch (title "MASTER"). No other page carries G_CLIP, so the function was
 * linked and unreachable: the same finding as tech_dly in v3.3.6, deleted for the same reason. */
/* (FASE EXTRA) ENV DEST / LFO DEST: THE SOURCE IN DEPTH, AND THE FOUR ROUTES IT DRIVES.
 * The page was four bare columns: no name, no value, no scale, and nothing saying which way a route moved. Two
 * bands now, one question each:
 *   1. WHAT THE SOURCE IS DOING. The LFO's cycle (or this track's ADSR) drawn as the same curve three times, the
 *      front one 2 px and lit, the ones behind smaller, lifted and darker -- qz_curve, the stack ENV's own page
 *      draws, so the two screens look like one instrument. On top of it the playhead of the moment and the level
 *      the source has now; the envelope gets that level as a lit rule across its shape. Every pixel of it comes
 *      from lfo_ph / lfo_val / the voices, never from a timer.
 *   2. WHAT EACH ROUTE DOES WITH IT, one plate a destination: its name, a bipolar rail with the zero and the
 *      quarters, the reach the knob allows (a quiet bar), the part of that reach the source is using at this
 *      instant (the accent one way, the mid ink the other, a pip at its head) and the value the card formats.
 *      A mode -- ENV DEST's LOOP -- draws its chip and the envelopes it repeats instead of a depth: it is a
 *      choice, not an amount, and it must not read as a route at zero. */
static int32_t dest_cycle(void *ctx, int32_t k, int32_t u)
{
    const track_t *t = (const track_t *)ctx;
    uint32_t span = 0xFFFFFFFFu / 1000u;
    (void)k;
    if (t->p[P_LWAVE] == 4)                          /* S&H: one value per cycle, so one cycle is a flat rule.
                                                      * Eight of them are the staircase the wave is, drawn from
                                                      * the same hash graph_lfo uses, and they move as the phase
                                                      * crosses a cycle: the LFO page's rule, kept here. */
        return 500 + ((int32_t)(((t->lfo_ph >> 29) + (uint32_t)u * 8u / 1000u + 1u) * 2654435761u >> 16) - 32768) *
                     500 / 32768;
    return 500 + lfo_wave((track_t *)t, (uint32_t)u * span) * 500 / 32768;   /* one cycle, 0..1000 */
}
/* (v3.5.19) THE LOOP ROW DRAWS A TRIANGLE, NOT AN ENVELOPE. It was the attack's arm, a decay bent by SUSTAIN and
 * the release: three joined lines whose knee depends on a knob of another page, so at the bottom of the screen the
 * figure read as a lump and not as what LOOP repeats. The owner's words: it should be a triangle. Two lines, the
 * peak in the middle, no knob in the shape. */
static void dest_glyph(int32_t x, int32_t yb, int32_t w, int32_t h, uint16_t c)
{
    cv_line(x, yb, x + w / 2, yb - h, c);
    cv_line(x + w / 2, yb - h, x + w, yb, c);
}

static void tech_dest(const track_t *t, int lfo)
{
    const page_t *pg = cur_page();
    int32_t src = 0, c, k, bx = 16, bw = 208, by = 4, bh = 24, rx0 = 58, rx1 = 178, zx = (58 + 178) / 2;
    uint32_t i;
    char vb[12];
    const char *unit;
    if (lfo)
        src = mulq15(t->lfo_val, t->lfo_fade);
    else
        for (i = 0; i < NVOICE; i++)
            if (V(t, i).stage && V(t, i).stage < 4u && (V(t, i).env >> 9) > src)
                src = V(t, i).env >> 9;                 /* Q15, 0..32767 */
    {   /* 1. the source, standing in space */
        qz_t q;
        qz_set(&q, bx, by, bw, bh, 3, heat_y(by + bh / 2, by, by + bh, T_THEME), T_BG);
        if (lfo) {
            int32_t px;
            qz_curve(&q, dest_cycle, (void *)t);
            px = bx + (int32_t)(t->lfo_ph >> 22) * bw / 1024;   /* where the cycle stands now */
            cv_rect(px, by - 1, 1, bh + 2, T_MID);
            cv_rrect(px - 2, by + bh / 2 - src * (bh / 2) / 32767 - 2, 5, 5, 2, T_TEXT, T_BG);
        } else {
            static env_ctx_t ec;                     /* 20 B of .bss, filled every draw: no allocation */
            int32_t ly;
            ec.a = 4 + t->p[P_ATK] * 50 / 127;
            ec.d = 6 + t->p[P_DEC] * 50 / 127;
            ec.r = 6 + t->p[P_REL] * 60 / 127;
            ec.s = t->p[P_SUS] * 1000 / 127;
            ec.t = 44;
            qz_curve(&q, env_lvl, &ec);
            ly = by + bh - (src > 0 ? src * bh / 32767 : 0);   /* the level the voices have now */
            cv_rect(bx, ly, bw, 1, surf_tint( T_TEXT, 40));
            cv_rect(bx + bw - 1, ly - 1, 2, 3, T_TEXT);
        }
    }
    /* 2. the four routes */
    for (c = 0; c < 4; c++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, (uint32_t)c, &vp);
        int32_t y = 35 + c * 18, yc = y + 8, uw;
        if (!d || !d->label || d->label[0] == '-')
            continue;
        cv_rrect(12, y, 216, 16, 3, T_SURF, T_BG);
        cv_text_on(17, y + CAP_IN(S, 16), &AF_S, d->label, T_MID, T_SURF);
        param_format(d, *vp, vb, &unit);
        if (d->fmt == F_ENUM) {                          /* a choice, not an amount (ENV DEST's LOOP): its chip and
                                                          * the envelopes it repeats, and no rail -- a mode is not a
                                                          * route at zero and must never read as one */
            uint32_t n = *vp == 0 ? 1u : *vp == 1 ? 3u : 2u;
            cv_rrect(rx0, y + 2, 40, 12, 2, *vp ? T_KEY : T_RAISE, T_SURF);
            cv_text_on(rx0 + 5, y + CAP_IN(S, 16), &AF_S, vb, *vp ? T_INK : T_DIM, *vp ? T_KEY : T_RAISE);
            for (k = 0; k < (int32_t)n; k++)
                dest_glyph(110 + k * 26, y + 14, 18, 11, k ? T_DIM : T_ACCENT);
        } else {
            uw = unit[0] ? text_w(&AF_S, unit) : 0;      /* the value, the unit beside it, at the plate's edge */
            if (uw)
                cv_text_r(226, y + CAP_IN(S, 16), &AF_S, unit, T_DIM, T_SURF);
            cv_text_r(226 - uw - (uw ? 1 : 0), y + CAP_IN(S, 16), &AF_S, vb, T_TEXT, T_SURF);
            cv_rect(rx0, yc, rx1 - rx0, 1, T_RAISE);
            for (k = 0; k < 5; k++)
                cv_rect(rx0 + (rx1 - rx0) * k / 4, yc - 2, 1, 5, k == 2 ? T_MID : T_LINE);
            int32_t amt = clamp(tk_amt((uint32_t)c), -500, 500), px = amt * (rx1 - rx0) / 1000;
            int32_t live = clamp(amt * src / 32767, -500, 500), lx = live * (rx1 - rx0) / 1000;
            if (px)                                      /* the reach: what the knob allows */
                cv_rect(px > 0 ? zx : zx + px, yc - 1, px > 0 ? px : -px, 3, surf_tint( T_THEME, 42));
            if (lx) {                                    /* and the part of it the source is using now */
                cv_rect(lx > 0 ? zx : zx + lx, yc - 2, lx > 0 ? lx : -lx, 5, live > 0 ? T_ACCENT : T_MID);
                cv_rect(zx + lx - 1, yc - 3, 2, 7, T_TEXT);    /* the pip: where the route stands */
            }
        }
    }
}

/* VOICE: the track's voices now; the glide between two notes */
/* (FASE 2, 2026-12-06) `tech_voice` IS GONE FOR THE SAME REASON. It was reachable only from `case P_VOICE`,
 * and P_VOICE is the first knob of the VOICE page, whose graph is GR_GLIDE -- answered by the table in
 * ui_graph.c before graph_tech() is called. The page keeps graph_glide(); the tunnel it never showed does
 * not need bytes. */
/* GLOBAL (JIANT 0.5): the bar as 16 columns, one a sixteenth, in four beats; each as hot as the tempo (40 BPM cold ..
 * 240 white), the downbeats taller, the off-beats late by SWING, the one playing now white; under them CLK's three
 * sources (the one followed lit, its name over it) and TUNE as a bar from the middle (flat left, sharp right) */
static void tech_global(void)
{
    int32_t sw = song.g[G_SWING], bpm = song.g[G_BPM], tune = song.g[G_TUNE], i, x0 = TK_X0 + 6, w = PANEL_W - 12;
    int32_t step = w / 16, base = 60, hot = 40 + (bpm - 40) * 190 / 200, now = -1, cx, k;
    static const char *const CK[3] = {"INT", "USB", "TRS"};
    if (song.playing) {
        /* (FASE 1) one div_samples(2) for both the bar and the step: it was called twice per frame, and it
         * is a divide (fx.c beat_samples() / DIV_DEN) on a value that cannot change inside the expression */
        uint32_t step16 = div_samples(2), bar = step16 * 16u;
        now = bar ? (int32_t)((ms_clock % bar) / step16) : -1;
    }
    cv_rect(x0, base + 1, w, 1, T_RAISE);
    { int32_t swn = sw * step / 200, sw2 = sw / 2;
    for (i = 0; i < 16; i++) {
        int32_t x = x0 + i * step + ((i & 1) ? swn : 0), hh = i % 4 == 0 ? 46 : i % 2 == 0 ? 30 : 20;
        uint16_t c = i == now ? T_TEXT : heat_col(hot - (i % 4 ? 30 : 0) + ((i & 1) ? sw2 : 0));
        cv_rect(x + 2, base - hh, step - 5, hh, c);
    } }
    for (k = 0; k < 3; k++) {                           /* CLK: the sources */
        int32_t x = x0 + k * 40, on = song.g[G_CLOCK] == k;
        cv_rrect(x, 74, 34, 6, 3, on ? heat_col(200) : T_RAISE, T_SURF);
        /* not cv_pill: this word sits on the page, not on the pill (its background is T_SURF, not the fill) */
        cv_text_in(x, 82, 34, &AF_S, CK[k], on ? T_TEXT : T_DIM, T_SURF);
    }
    cx = x0 + 120 + (w - 120) / 2;                      /* TUNE: from the middle */
    cv_rect(x0 + 124, 76, w - 124, 2, T_RAISE);
    cv_rect(cx, 70, 1, 14, T_MID);
    if (tune)
        cv_rect(tune > 0 ? cx + 1 : cx + tune * ((w - 124) / 2) / 50, 74, (tune > 0 ? tune : -tune) * ((w - 124) / 2) / 50, 6,
                heat_col(60 + (tune > 0 ? tune : -tune) * 180 / 50));
}

/* (JIANT 0.6.9) AUTOPAN: the stereo field across (L left, R right, the track's PAN the centre line), the swing down
 * the panel as time (two cycles, the newest at the top), a dot where the pan is now (fx.c ap_ph) */
static int32_t tk_apwave(uint32_t w, uint32_t ph, uint32_t cyc)
{
    switch (w) {
    case 1: return ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 98303 - (int32_t)(ph >> 15);
    case 2: return (int32_t)(ph >> 16) - 32768;
    case 3: return ph < 0x80000000u ? 32767 : -32767;
    case 4: return (int32_t)((cyc * 2654435761u) >> 16) - 32768;   /* (S&H: a place a cycle) */
    default: return bg_sin(ph >> 16);                   /* (0.6.12: bg_sin takes 16 bits of the turn) */
    }
}
/* (0.6.12) as LFO's chart: two cycles of the pan's wave across the panel, L up, R down, centred on PAN, DEPTH its
 * swing; the playhead a quarter in (the past to its left, dimmed), a dot on where the pan is now */
static void tech_autopan(const track_t *t)
{
    int32_t x0 = TK_X0, w = PANEL_W, dep = clamp(t->p[P_APDEP], 0, 127), xp = w / 4, x, py = 0;
    int32_t a = (TK_Y1 - TK_Y0) / 2 - 6, cy = (TK_Y0 + TK_Y1) / 2 + clamp(t->p[P_PAN], -64, 63) * a / 128;
    uint32_t ti = (uint32_t)(t - trk) % NTRK, wv = (uint32_t)clamp(t->p[P_APWAVE], 0, 4);
    uint64_t now = ap_ph[ti] + 0x400000000ull, span = 0x200000000ull / (uint64_t)w;
    cv_rect(x0, (TK_Y0 + TK_Y1) / 2, w, 1, T_RAISE);     /* the centre */
    cv_rect(TK_X0 + 12, TK_Y0 + 1, ((int32_t)t->p[P_APRATE] >> 3) + (t->p[P_APSYNC] ? 28 : 4), 3, T_ACCENT);
    cv_text(x0 + 4, TK_Y0, &AF_S, "L", T_DIM);
    cv_text(x0 + 4, TK_Y1 - 14, &AF_S, "R", T_DIM);
    int32_t phy = 0;
    for (x = 0; x < w; x++) {
        uint64_t q = now + (uint64_t)(int64_t)(x - xp) * span;
        int32_t y = clamp(cy - (tk_apwave(wv, (uint32_t)q, (uint32_t)(q >> 32)) * dep / 127) * a / 32768, TK_Y0, TK_Y1);
        if (x)
            cv_line_t(x0 + x - 1, py, x0 + x, y,
                      x < xp ? surf_tint( heat_y(y, cy - a, cy + a, T_THEME), 45) : heat_y(y, cy - a, cy + a, T_THEME), 2);
        py = y;
        if (x == xp)
            phy = y;
    }
    cv_rect(x0 + xp, TK_Y0, 1, TK_Y1 - TK_Y0, T_MID);    /* the playhead */
    cv_rrect(x0 + xp - 3, phy - 3, 7, 7, 3, T_TEXT, T_SURF);
    fx_emblem(TK_X1 - TK_EMB - 2, TK_Y1 - TK_EMB - 1, TK_EMB, 30,
              (int32_t)clamp((int32_t)(t->vu >> 7), 0, 255));   /* (FASE 9) the model, lit by the part */
}

/* RETRIG (LOFI BYTE / FLOAT): T.CLK, the formula's clock, over four notes (their ticks under it).
 * NOTE: the formula restarts at every note, so each note is a ramp from 0 and the sound repeats.
 * FREE: the track's clock carries the formula on and the notes join it where it stands -- the ramp never goes
 * back, and each tick sits on the point of it that note starts from. That is what the DSP does (eng_lofi.c
 * lofi_note_on: t = fm1_ms * 8 in FREE, 0 in NOTE), so the drawing is a reading of it, not an illustration. */
void tech_retrig(const track_t *t)
{
    int32_t x0 = TK_X0 + 10, w = PANEL_W - 20, base = TK_Y1 - 12, top = TK_Y0 + 10;
    int32_t freerun = t->p[P_LRTRG] != 0, i, seg = w / 4;
    lofi_rq_t rq;
    qz_t q;

    for (i = 0; i < 4; i++)                              /* the notes */
        cv_rect(x0 + i * seg, base + 3, 3, 6, T_ACCENT);
    rq.fr = freerun;
    qz_set(&q, x0, top, w, base - top, 4, T_ACCENT, T_BG);
    qz_curve(&q, lofi_ramp_lvl, &rq);
    for (i = 1; i < 4; i++) {                            /* where the 2nd..4th notes start on that ramp */
        int32_t x = x0 + i * seg;
        int32_t ph = freerun ? i * 1000 / 4 : 0;
        int32_t y = base - ph * (base - top) / 1000;
        cv_rrect(x - 2, (freerun ? y : base) - 2, 5, 5, 2, freerun ? T_TEXT : T_DIM, T_BG);
    }
    {   /* the playhead: four note windows in NOTE, one long clock in FREE */
        uint32_t u = freerun ? fm1_ms % 2000u : fm1_ms % 500u;
        int32_t px = freerun ? x0 + (int32_t)(u * (uint32_t)w / 2000u)
                             : x0 + (int32_t)((fm1_ms / 500u) & 3u) * seg + (int32_t)(u * (uint32_t)seg / 500u);
        int32_t py = base - (int32_t)(u * (uint32_t)(base - top) / (freerun ? 2000u : 500u));
        cv_rect(px, top, 1, base - top + 1, bg_tint( T_ACCENT, 55));
        cv_rrect(px - 2, py - 2, 5, 5, 2, T_ACCENT, T_BG);
    }
    /* (3.3.40) THE BEHAVIOUR, SAID TWICE: the corner's badge is which of the two the clock is, and the strip of four
     * cells under the notes is how many times it starts inside the window the panel draws -- four restarts in NOTE,
     * one clock the notes climb into in FREE. Both read P_LRTRG, the byte lofi_note_on() reads. */
    /* (3.3.40) THE WORD SAT ON THE BADGE, NOT IN IT: drawn at the line top TK_Y0, its capitals ran 89..98 while
     * the pill was 83..94, so four rows fell out of it -- the lint's finding, in every palette (110 of them).
     * The pill keeps its place; the word is centred in it (CAP_IN), and drawn on the pill's colour and not on
     * the page's, which is how MONO and THERMAL had it black on black. */
    {
        uint16_t chip = freerun ? T_ACCENT : T_MID;
        int32_t top = TK_Y0 - 3;
        /* (3.3.40) the word centred in the 40 px chip: x+2 and w-4 centre on the same pixel as the chip's own x and w */
        cv_pill(TK_X1 - 40, top, 40, 11, 5, &AF_S, freerun ? "FREE" : "NOTE", CAP_IN(S, 11),
                freerun ? T_BG : T_TEXT, chip, T_SURF);
    }
    for (i = 0; i < 4; i++)
        cv_rect(TK_X1 - 40 + i * 10, TK_Y0 + 12, 8, 5, (!freerun || i == 0) ? T_ACCENT : T_RAISE);
    cv_text(x0, TK_Y0, &AF_S, freerun ? "RUNS ON: THE NOTE JOINS IT" : "RESTARTS AT EVERY NOTE", T_DIM);
}

/* (v3.5.2) WAVETABLE > PHASE HAD NO PICTURE OF ITS OWN. The page is GR_WTPHASE and no graph table entry draws it;
 * until now the generic NOTE/FREE pill was the only thing that changed, and it also covered the mode word. This is
 * the mode's own cycle: four laws, nine points each, on the page's floor. SINE keeps the engine's plain warp; KNEE
 * bends early, HOLD steps, X2 reads two cycles. One text and nine lines: the page answers MODE and nothing is hidden. */
/* (FASE 7, 2026-12-20) the body moved to deco.c, the file with no module of its own. It was one call site in
 * graph_tech and the compiler copied it in there, so those bytes were charged to the graph window that had 12 B
 * of margin. deco.c is included before ui_graph.c and ui_tech.c, so the definition is visible here; noinline keeps
 * the call site from putting the body back. The pixels are the same: same nine points, same two rules, same text. */
static void tech_wtphase(const track_t *t, uint16_t c);

/* the page's technical graph, if it has one (1) */
static int graph_tech(const track_t *t, const page_t *pg)
{
    /* (2026-12-06) THE ECHO TUNNEL IS GONE, AND THIS SWITCH HAS NO DELAY CASE ANY MORE. `tech_dly`/`tech_dly2`
     * were reachable only from the two cases that used to sit here, and since FASE 7 both DLY pages carry
     * `GR_DLY` in the graph table (ui_graph.c), which the dispatcher consults BEFORE this switch and answers
     * with `goto gr_done`. The tunnel could not be drawn by any page: 1 096 B of .text no player could reach.
     * The pages keep their echo train and their type badge (graph_dly_train), so the frames are the same bytes
     * and the pixel gate proves it. */
    if (pg->scope != SC_GLOBAL)
        switch (pg->id[0]) {
        case P_FTYPE:
            if (ux.chamfer && !ux.style) {
                gw_draw_forge_bay(t, 8, 2, 224, 82, bg_energy());
                gw_draw_wraith_ribbon(t, 8, 86, 224, 32);
                return 1;
            }
            return 0;
        case P_DIST: tech_dist(t); return 1;
        case P_APDEP: tech_autopan(t); return 1;
        case P_LRTRG: if (pg->id[1] != 0xFFu) return 0;   /* (v3.5.1) not DIGITAL's OP1 ENV */
            if (pg->graph == GR_WTPHASE) { tech_wtphase(t, T_ACCENT); return 1; }   /* (v3.5.2) the mode's own cycle */
            tech_retrig(t); return 1;
        case P_ED_FLT: tech_dest(t, 0); return 1;
        case P_LD_PIT: tech_dest(t, 1); return 1;
        case P_MSDIV: cv_oy = GOY; graph_mseq(t, T_THEME); return 1;   /* (MSEQ's, on the 100 px scale) */
        default: return 0;
        }
    switch (pg->id[0]) {
    case G_RTYPE: tech_rev(); return 1;
    case G_RMOD: tech_rev2(); return 1;
    case G_EQMODE: tech_master_eq(); return 1;
    case G_BPM: tech_global(); return 1;
    default: return 0;
    }
}
