/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (3.0) HOME's own screens beyond the ecosystem and the visualizer.
 *
 * HOME is the instrument's front door: the first tap from a section comes back here, and every tap after that walks
 * the same list of screens, the last one returning to the first (ui.c go_home). Two of them are here:
 *
 *   OVERVIEW  what is loaded and what it is doing: the track's engine and sound, the tempo, the transport, and the
 *             five tracks' patterns as 64 cells each, so a project's shape is read at a glance.
 *   MIXER     the five tracks' levels, pan, mute and voices at once, so a desk's last look is the same on HOME.
 *   SYSTEM    how the instrument itself is: the version, the audio ISR's measured load, the voices in use, the
 *             battery's step, the clock source and the uptime -- every row a number the firmware already keeps,
 *             none of them invented.
 *
 * Both are read-only: no parameter, no page, no store changes, so a project saved before them loads and sounds
 * exactly as it did. They paint the whole body (rows 26..201) in two 240 x 88 passes, the visualizer's own way, so
 * each frame stays inside CV_MAX (240 x 124).
 *
 * Geometry: x 4..236 is the panel; pass 0 covers rows 26..113, pass 1 rows 114..201. Text is AF_S except the sound
 * name, which is AF_M: it is the one thing a player looks for on this screen. */
/* (v3.4.16) THE BODY IS ONE WINDOW. The three screens are 124 rows tall -- the whole compositor canvas (CV_MAX,
 * gfx.c) -- so one cv_begin / cv_blit paints them, instead of the 6-row cap and the two 88-row passes that the
 * 182-row panel needed. No row of information left: the field pitches are set out per screen below (OVERVIEW's step
 * rows at 8 px, MIXER's desk at 13, PERFORMANCE's arpeggio at 10, its four knobs on one row). */
#define HV_BODY_H 184
#define HV_BODY_Y0 20
#define HV_BODY_Y1 (HV_BODY_Y0 + HV_BODY_H)     /* 204: the panel's foot sits on the footer, no free band below */
#define HV_PASS0_H 124                          /* the compositor's whole canvas (CV_MAX) */
/* HV_HOME .. HV_COUNT live in ui.c, above the field that holds one (ui_homeviews.c is included after it) */

/* (FASE 5 UI) IS THIS BAND ON THE PASS THAT IS BEING PAINTED? The body is 184 rows on a compositor canvas of 124
 * (CV_MAX), so it is painted twice: pass 0 is screen rows 20..143, pass 1 is 144..203. Each pass called the whole
 * view, and the compositor clipped what fell outside -- correct pixels, but every title, every label, every meter
 * and every row of the plate ABOVE 144 was still laid out, formatted and walked (str_cpy, fmt_int, the AA path)
 * for nothing on pass 1, and the knobs' rows were walked for nothing on pass 0. A draw wholly outside the window
 * paints no pixel, so skipping it cannot change the screen: the golden hashes of tests/ui_baseline are the guard,
 * and this is only a question of work per forced repaint. */
/* (FASE 5/8) THE WINDOW AS A MACRO AND ONE BYTE, NOT A CALL: the first attempt was a function and it cost 156 B
 * over `graph`'s cap (120 220 / 120 064) -- ten call sites, each setting up two args and a frame. The body is only
 * ever painted in two passes with a fixed split (HV_PASS0_H), so which pass is being drawn is one byte set by
 * graph_home_view, and the test is a load and a compare on constants. */
static uint8_t hv_pass;
#define hv_vis(y, h) (hv_pass ? ((y) + (h) > HV_PASS0_H + HV_BODY_Y0) : ((y) < HV_PASS0_H + HV_BODY_Y0))

/* append to a line that is being built (libc.c has str_cpy, not a cat) */
static void hv_cat(char *b, const char *s, uint32_t sz)
{
    uint32_t n = str_len(b);
    if (n < sz)
        str_cpy(b + n, s, sz - n);
}
/* a bar: w px wide, filled by v/max (a meter, a level, the load) */
static void hv_bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, int32_t max, uint16_t fg, uint16_t bg)
{
    int32_t f = (max > 0 && v > 0) ? (v * w) / max : 0;
    cv_rect(x, y, w, h, bg);
    cv_rect(x, y, f > w ? w : f, h, fg);
    /* (v3.4.15) THE INDICATOR SITS IN A GROOVE, the same two rows hv_seg gives the desk's meters: one shadowed
     * under the bar and one lit over its top, so a bar on the ground reads as an instrument and not as a line. */
    cv_rect(x, y + h, w, 1, ux_mix(bg, T_BG, 55));
    cv_rect(x, y - 1, w, 1, ux_mix(bg, T_SURF, 45));
}

/* (FASE 3 visual, v3.4.15) THE PLATE, IN ONE PLACE. MIXER drew the plate of the row the encoders are turning
 * inline: a body, a lit top face, a shadowed foot and a two-part rail on the left. OVERVIEW and PERFORMANCE now draw
 * the same thing, so it is one function and the three screens cannot drift apart. Plain rects and not a rounded
 * plate, for the reason hv_mix already records: the render lint reads a rounded rect as a cell and calls the numbers
 * sitting on it a spill. */
/* (v3.4.25) the plate's face, at row r of h: the same ramp hv_plate paints, so a text on the plate anti-aliases
 * against the tone it really sits on (the flat face left the labels on a colour of their own) */
static uint16_t hv_plate_at(int32_t r, int32_t h, uint16_t c)
{
    if (r < 0) r = 0;
    if (r >= h) r = h - 1;
    return ux_mix(T_RAISE, c, 6 + r * 14 / (h > 1 ? h : 1));
}
/* the plate's four edges: lit top, shadowed foot and the two-part rail on the left */
static __attribute__((noinline)) void hv_edges(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (!hv_vis(y, h))
        return;                                     /* (FASE 5 UI) no row of it is on this pass */
    cv_rect(x, y, w, 1, ux_mix(c, T_TEXT, 30));
    cv_rect(x, y + h - 1, w, 1, ux_mix(T_BG, T_LINE, 65));
    cv_rect(x, y, 3, h, c);
    cv_rect(x, y, 1, h, ux_mix(c, T_TEXT, 55));
}
static void hv_plate(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t i;
    /* (v3.4.25) A GRADIENT FACE, NOT A FLAT SLAB: one row at a time from the raised tone towards the row's colour,
     * so the plate reads as a lit surface and its ink keeps a background that matches the letters. */
    for (i = 0; i < h; i++)
        if (hv_vis(y + i, 1))                       /* (FASE 5 UI) a plate cut by the canvas draws only its rows */
            cv_rect(x, y + i, w, 1, hv_plate_at(i, h, c));
    hv_edges(x, y, w, h, c);
}

/* (FASE 2) the ambience (defined below, after the views that now start with it) */
static void hv_air(int32_t y0, int32_t h, uint16_t c, uint32_t seed, int floor);

/* (4.1) the ground every HOME screen sits on: four bands dithered from the panel's ceiling down to its foot, the
 * accent rising as the rows come down (gw_dither is what a 16-bit panel has instead of a blend). Drawn first, under
 * the embers and the text, and built only from palette tokens mixed by ux_mix, so GREY / MONO / FLAT still work. */
static void hv_grad(void)
{
    int32_t top = -cv_oy, bot = top + cv_h;         /* (the body is drawn in two passes: only this pass's rows) */
    /* (FASE 3) row by row, solid: the twelve dithered bands were 14 px of checker (the "pixels"), and 40 solid
     * bands were 4 px stripes. ux_ground_rows walks the same two ramps one row at a time and fills one run per
     * colour the palette has, so the steps are 1-4 px and there is no pattern. Same endpoints: 22..55 % of the
     * panel ramp, 2..24 % of the accent. */
    /* (v3.4.16) THE SAME TONE OVER 124 ROWS. The ramp was 22..55 % of the panel tone and 2..24 % of the accent
     * across the 182 rows the old panel had. Spread over the 124 the body has now, the same endpoints bottom out
     * far brighter than the screen the owner knows; the ends are scaled by 124/182 so the foot keeps the tone it
     * had and the change is the height, not the colour. */
    /* (v3.4.25) the body is 184 rows, the height the ramp's own endpoints were measured on (182): the tone of the
     * foot is the one the owner knows, and the extra 60 rows are the panel, not a band of another colour. */
    ux_ground_rows(6, HV_BODY_Y0, 228, HV_BODY_Y1 - 1 - HV_BODY_Y0, 22, 55, 2, 24, top, bot, 100);
}

/* (4.1) which of HOME's screens is on, as icons: three cells in the title's right corner (the three pages drawn here) -- where a caption used to
 * say the same thing in words -- the one on screen lit in the accent with a bar under it that breathes, the others
 * dim. The order is the order a tap walks them (HV_OVERVIEW .. HV_ROUT), so the strip is the walk itself. */
static void hv_strip(int32_t y, uint16_t c)
{
    static const uint8_t IC[3] = {ICON_X_HGRID, ICON_X_MIXER, ICON_X_PERF};
    int32_t i, x0 = 190, on = (int32_t)ui.home_view - HV_OVERVIEW;   /* (5.0) the three pages that draw it: 190..227 */
    gw_dither(x0, y + 12, 3 * 13 - 1, 2, T_SURF, ux_mix(T_SURF, T_ACCENT, 34), 50);   /* its own track */
    for (i = 0; i < 3; i++) {
        int32_t x = x0 + i * 13;
        if (i == on) {
            /* (FASE 4) ANIM OFF MEANS STILL. The breathing bar under the lit icon kept stepping from ui.frame
             * with ANIM OFF (and in LOAD LITE / ECO), so these three screens re-blitted their whole body every
             * eighth frame for a pulse the setting says should not be there -- the flicker the report names on
             * OVERVIEW, MIXER and PERFORMANCE "regardless of FLAT/LINE or ANIM ON/OFF". Still is the setting. */
            int32_t ph = ANIM_SNAP() ? 0 : (int32_t)((ui.frame / 8u) % 12u), pulse = ph < 6 ? ph : 12 - ph;
            cv_rrect(x - 1, y - 1, 13, 13, 2, c, ux_mix(c, T_TEXT, 35 + pulse * 8));   /* a 12 px icon needs a 13 px cell */
            cv_icon_on(x, y, 12, IC[i], ux_mix(c, T_BG, 88), c);                       /* dark on the accent: it reads */
            cv_rect(x + 1, y + 12, 9, 1, ux_mix(c, T_BG, 100 - pulse * 14));
        } else
            cv_icon_on(x, y, 12, IC[i], T_MID, T_SURF);
    }
}

/* (2.38.1) sound_name, ui_draw.c's: this file is included BEFORE it, so the declaration; the copy that lived
 * here (hv_sound_name) was the same ten lines, byte for byte */
static void sound_name(const track_t *t, char *b);

/* the voices a part holds now (its window into the pool, the ones still sounding) */
static uint32_t hv_voices(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active)
            n++;
    return n;
}

/* (1.3.2) THE SCREEN'S NAME, drawn where it fits: the cap pass owns 20..45, so the title is drawn there and not
 * in the 26..114 pass, whose canvas cut the row the glyphs reach above their baseline (that was the "name cut" on
 * OVERVIEW, MIXER and PERFORMANCE). */
/* (1.4) THE BODY IS DRAWN ONLY WHEN WHAT IT SHOWS CHANGES. These four screens redrew their whole 240 x 176 body on
 * every frame -- three canvases and three blits over SPI, ~60 times a second -- whether anything had moved or not:
 * on the unit that is the flicker and the lag the owner reported, and it also spends the frame time the audio needs.
 * The signature below is a hash of the values the screens actually put on the panel, quantized the way they are drawn
 * (a meter advances by a whole segment, the embers by 1/8 of a frame), so a steady screen costs nothing and a moving
 * one repaints exactly when a pixel would differ. `ui.force` still wins: a page change, a theme change or a pop-up
 * repaints regardless. */
static uint32_t hv_sig_was;
static uint32_t hv_view_sig(void)
{
    uint32_t h = 2166136261u, i, v = 0;
    h = (h ^ (uint32_t)ui.home_view) * 16777619u;
    h = (h ^ (uint32_t)settings.palette) * 16777619u;
    /* (FASE 4) AND WITH ANIM OFF THE PHASE IS NOT PART OF THE STATE: hashing it repainted the body (and its top
     * line) every eighth frame over a picture that had not changed -- the header's band flickered with nothing
     * new to show. Meters, names and the selection still move the hash as they should. */
    if (!ANIM_SNAP())
        h = (h ^ (ui.frame / 8u)) * 16777619u;      /* the embers' phase, as hv_air steps it */
    /* (FASE 2, issue #106) THE LOAD IS NOT ON THESE SCREENS. Only the SYSTEM screen of older builds printed
 * song.cpu_q8 (it is gone: nothing reached it), and the three
     * screens that draw this body do not: hashing it repainted the whole 240 x 176 body -- three SPI blits, the
     * top line first -- on every frame the load moved, which is what flickered at the top of OVERVIEW, MIXER and
     * PERFORMANCE while the rest of the screen had nothing new to show. */
    h = (h ^ (uint32_t)song.batt_raw) * 16777619u;
    h = (h ^ (uint32_t)(song.sel + (song.rec << 4))) * 16777619u;
    h = (h ^ (uint32_t)snd_edited(TSEL)) * 16777619u;   /* (1.4.2) TSEL's engine and preset are already in the
                                                         * loop below: it is one of the tracks */
    for (i = 0; i < NTRK; i++) {
        const track_t *q = &trk[i];
        v += hv_voices(q);
        /* (FASE 2, issue #106) QUANTIZED TO THE PIXELS THAT ARE DRAWN. `>> 9` was a step of 512 units: a meter
         * whose fill had not moved a single pixel still forced the whole body (and its top line) to be blitted
         * again, up to sixty times a second. MIXER's bar has nine segments, OVERVIEW's cap twelve pixels. */
        h = (h ^ (uint32_t)((uint32_t)q->vu * 9u / 32768u)) * 16777619u;
        h = (h ^ (uint32_t)((uint32_t)q->peak * 12u / 32768u)) * 16777619u;
        h = (h ^ (uint32_t)(q->eng_req * 8u + q->preset)) * 16777619u;
        h = (h ^ (uint32_t)(q->engine * 4u + q->user)) * 16777619u;
    }
    h = (h ^ v) * 16777619u;
    for (i = 0; i < 4u; i++) {
        int16_t *vp = 0;
        home_param(i, &vp);
        v = v * 31u + (uint16_t)*vp;
    }
    return (h ^ v) * 16777619u;
}
/* the four HOME knobs as bars: the engine's real values, never a projection of them */
static void hv_knobs(uint16_t c, int32_t x, int32_t y, int32_t w, int32_t h)
{
    uint32_t k;
    int32_t sum = 0;
    for (k = 0; k < 4u; k++) {
        int16_t *vp = 0;
        home_param(k, &vp);
        sum += (uint16_t)*vp & 127;
    }
    cv_rect(x, y, sum >> 3, h, c);
}
static void hv_overview(const track_t *t, uint16_t c)
{
    char b[28], pn[20];
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    sound_name(t, pn);
    hv_grad();                                         /* (4.1) the ground */
    /* (FASE 7) THE VU IS A ROW OF THE INSTRUMENT, NOT A SKIRT. The six bars hv_air's floor draws -- one a track,
     * fed by trk[].vu, the level fx.c publishes -- used to land on the panel's last 18 rows, under everything else:
     * a meter at the very foot of HOME's third screen that measured nothing the eye could tie to a track. They are
     * the track's own meter now, one 2 px line inside that track's row, right under its steps, with the peak cap
     * the block measured (trk[].peak): the same numbers, where the row they belong to already is. The ambience
     * stays (embers only), so the screen still breathes. */
    hv_air(HV_BODY_Y0, HV_BODY_H - 2, c, 6u, 0);

    /* pass 0: what is loaded and what it is doing */
    if (hv_vis(26, 68)) {                              /* (FASE 5 UI) rows 26..93: the second pass does not paint them */
    hv_strip(28, c);                                   /* (4.1) which screen this is, as an icon; (FASE 7/7) one row up, clear of the first row's plate */
    cv_text(14, 28, &AF_S, "OVERVIEW", T_THEME);       /* (1.3.9) y = 28, not 34: AF_S's capitals are rows 3..11
                                                        * own row, clear of the panel's border and of the rule */      /* (3.5) the screen's own name, in the row the knob
                                                        * strip used to take (K1..K4 showed values nothing
                                                        * acted on: they are gone, not moved) */
    cv_rect(14, 41, 212, 1, T_LINE);                   /* (1.3.9) under the name's ink (31..39), not through it */
    hv_knobs(c, 160, 30, 66, 8);

    cv_text(14, 44, &AF_S, "ENGINE", T_DIM);
    cv_text(62, 41, &AF_M, e->name, T_TEXT);
    {   char q[20];
        fmt_int(q, (int32_t)preset_rank(e, t->preset) + 1);   /* (FASE 2) the sound's place in the list, as
                                                              * PRESETS counts it: the legacy aliases do not */
        hv_cat(q, "/", sizeof q);
        fmt_int(q + str_len(q), (int32_t)engine_library(e));
        cv_text_r(226, 44, &AF_S, q, T_MID, T_SURF);
    }

    cv_text(14, 58, &AF_S, "SOUND", T_DIM);
    if (pn[0] && pc_side(t) == 1u) {                   /* (FASE 4/9) PRESET COMPARE: the preset side is sounding */
        uint32_t n = str_len(pn);
        if (n < sizeof pn - 2u) { pn[n] = ' '; pn[n + 1] = 'A'; pn[n + 2] = 0; }
    } else if (pn[0] && snd_edited(t)) {                /* (1.2.6) SOUND EDITED: the star the footer writes */
        uint32_t n = str_len(pn);
        if (n < sizeof pn - 1u) { pn[n] = '*'; pn[n + 1] = 0; }
    }
    cv_text(62, 58, &AF_S, pn[0] ? pn : "--", c);

    cv_text(14, 72, &AF_S, "TEMPO", T_DIM);
    {   char q[24];
        fmt_int(q, (int32_t)song.g[G_BPM]);
        hv_cat(q, " BPM", sizeof q);
        cv_text(62, 72, &AF_S, q, T_TEXT);
        str_kv(q, sizeof q, "SWING ", (int32_t)song.g[G_SWING]);
        hv_cat(q, "%", sizeof q);
        cv_text(130, 72, &AF_S, q, T_DIM);
    }

    cv_text(14, 84, &AF_S, "STATE", T_DIM);
    {   char q[24];
        uint32_t rec = (uint32_t)((song.rec >> song.sel) & 1u);
        str_cpy(q, song.playing ? "PLAY" : "STOP", sizeof q);
        if (rec)
            hv_cat(q, " REC", sizeof q);
        cv_text(62, 84, &AF_S, q, song.playing ? c : T_MID);
        cv_text(130, 84, &AF_S, song.g[G_CLOCK] ? "CLOCK EXT" : "CLOCK INT", T_DIM);
    }
    }

    /* (v3.4.23) THE MASTER BAR LEAVES THIS SCREEN. It sat at row 84 with its percentage at 82: both fell on the
     * STATE row (ink 83..91) and on the first track's cells, and MIXER already draws the same two numbers as its
     * own band. The row it took is the row the five tracks needed. */

    /* pass 1: the five parts' patterns, 64 steps each (a cell every 3 px, 2 wide) */
    {   uint32_t k, i;
        for (k = 0; k < NTRK; k++) {
            const track_t *q = &trk[k];
            int32_t y = 100 + (int32_t)k * 22;
            int32_t used = 0;
            if (!hv_vis(y - 3, 13))                    /* (FASE 5 UI) this row is not on this pass */
                continue;
            b[0] = 'T';
            fmt_int(b + 1, (int32_t)k + 1);
            /* (v3.4.15) THE ROW THE ENCODERS ARE TURNING, MARKED WITH THE PLATE'S EDGES. The face of MIXER's plate
             * cannot go here: the row is 64 cells with 1 px gaps of RAISE, and a raised face under them fills
             * exactly those gaps, so the pattern disappears into the plate. The row keeps its own cells and takes
             * the rest of the language -- a lit top edge, a foot in shadow and the two-tone rail on the left --
             * drawn inside its 12-row slot (y-2 .. y+9) and before the row's own ink. */
            if (k == song.sel)
                hv_edges(12, y - 2, 216, 11, c);
            for (i = 0; i < NSTEP; i++) {
                int32_t on = q->step[i].n || q->step[i].hit;
                if (on)
                    used = 1;
                cv_rect(36 + (int32_t)i * 3, y + 1, 2, 5, on ? (k == song.sel ? c : T_THEME) : T_RAISE);
            }
            /* the level it is making now, along the row: the block's peak (trk[].vu, what fx.c publishes) as the
             * bar and the block's own peak (trk[].peak) as its cap -- the two numbers the mixer's meters show */
            hv_bar(36, y + 7, 192, 1, q->vu, 32767, k == song.sel ? c : T_THEME, T_RAISE);
            if (q->peak > 0)
                cv_rect(36 + (q->peak >> 8) * 191 / 128, y + 7, 1, 1, c);
            if (used)
                hv_cat(b, " -", sizeof b);
            cv_text(14, y - 3, &AF_S, b, k == song.sel ? c : T_MID);
        }
    }
}


/* (3.3) the air behind HOME's screens: slow embers that drift upward and a floor of bars fed by each track's own
 * level. Everything is 1 px rects in the panel's own steps (SURF/RAISE/LINE), drawn first so the text sits on top,
 * so no palette can make it unreadable and it costs nothing but rects -- no allocation, no per-pixel path. */
static uint32_t hv_fr;
/* (FASE 1/10) `floor` IS THE SCREEN'S, NOT THE SCREEN'S DECORATION. PERFORMANCE draws its four knobs down to
 * row 192, and the floor of level bars this field ends in (one a track, as tall as the track's own vu) landed
 * under them: the "vumetro" the owner reported at the very foot of HOME's third screen. OVERVIEW and MIXER
 * still want their floor -- it is their footer -- so the field takes the flag and PERFORMANCE asks for embers
 * only: the ambience stays, the meter is gone. */
static void hv_air(int32_t y0, int32_t h, uint16_t c, uint32_t seed, int floor)
{
    uint32_t i;
    /* (3.1.2) THE PHASE IS THE FRAME, NOT A PRIVATE COUNTER. This used to be hv_fr++, so the embers stepped
     * once per call: a redraw of the same frame moved the whole field, a page drawn in two passes ran at
     * double speed, and the same state never came back to the same pixels. Drawn from ui.frame the field
     * advances with time like every other animation in the UI, and drawing a frame twice is idempotent. */
    /* (1.4) 1/8 of a frame: the field drifts slowly instead of repainting the whole body on every frame, which is
     * what keeps the signature of a quiet HOME screen still (hv_view_sig) and the SPI bus free for the audio. */
    hv_fr = ui.frame / 8u;
    for (i = 0; i < 16u; i++) {                        /* the embers: hashed, one to three px a frame */
        uint32_t s = 0x9E3779B9u * (i + seed * 7u + 1u);
        int32_t x = 8 + (int32_t)((s >> 8) % 224u);
        int32_t y = y0 + (int32_t)((uint32_t)(h - 2) - (((s >> 3) & 63u) + hv_fr * (1u + (i % 3u))) % (uint32_t)(h - 2));
        cv_rect(x, y, (i & 7u) == 0 ? 2 : 1, 1, (i & 3u) == 0 ? T_LINE : T_RAISE);
    }
    for (i = 0; floor && i < NTRK; i++) {              /* the floor: six bars, each the level it makes now */
        const track_t *q = &trk[i];
        int32_t v = q->vu > 0 ? (int32_t)((uint32_t)q->vu * 18u / 32767u) : 0;
        if (v > 0)
            cv_rect(20 + (int32_t)i * 34, y0 + h - v, 26, v, i == song.sel ? c : T_RAISE);
    }
}

/* MIXER (3.2): the desk, drawn like the rest of the instrument -- a frame per track, the engine it is running, a
 * segmented meter with a peak cap, the pan on a centred scale, and a MUTE pill instead of a word. Every value is one
 * the firmware already keeps (fx.c writes vu; trk[].peak is the block's peak): the screen stores nothing. */
static void hv_seg(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, int32_t max, int32_t nseg,
                   uint16_t on, uint16_t off)
{
    int32_t i, lit = (max > 0 && v > 0) ? (v * nseg) / max : 0;
    uint16_t tip = ux_mix(on, T_TEXT, 35);                   /* (2.36.0) the last lit cells: the tip of the meter */
    if (lit > nseg) lit = nseg;
    for (i = 0; i < nseg; i++) {
        int32_t sx = x + (i * (w + 1)) / nseg;
        int32_t ex = x + ((i + 1) * (w + 1)) / nseg - 1;
        cv_rect(sx, y, ex - sx > 1 ? ex - sx : 1, h,
                i < lit ? (i + 2 >= lit && lit > 2 ? tip : on) : off);
    }
    /* (v3.4.25) ONE GROOVE, OVER THE METER. The lower one (y + h) sat on row y + 7, which is inside AF_S's ink
     * band (y + 3 .. y + 11): every desk label and every count had a line through its foot. The lit top edge is
     * kept; the dark one is the row the meter's own cells already give. */
    cv_rect(x, y - 1, w, 1, ux_mix(off, T_SURF, 45));
}
/* (v3.4.25) THE DESK'S ROWS, AS NUMBERS THE TESTS CAN READ. They were literals inside the loop, and
 * tests/mix_peak_test.c kept a copy of the pitch (12) from an older release: the row it measured was no longer
 * the row T4 is drawn on, so the tick read empty and the check failed. One definition, used by both. */
#define HV_MIX_ROW_Y0 45
#define HV_MIX_ROW_PITCH 22
static void hv_mix(const track_t *t, uint16_t c)
{
    char b[28], q[16];
    uint32_t k;
    (void)t;
    hv_grad();
    hv_air(HV_BODY_Y0, HV_BODY_H - 2, c, 1u, 1);
    if (hv_vis(26, 18)) {                              /* (FASE 5 UI) the title row: the second pass does not paint it */
    hv_strip(28, c);
    cv_text(14, 28, &AF_S, "MIXER", T_THEME);          /* (1.3.9) y = 28, not 34: AF_S's capitals are rows 3..11
                                                        * own row, clear of the panel's border and of the rule */         /* (3.5) its own title, where the knob strip was */
    cv_rect(14, 41, 212, 1, T_LINE);
    hv_knobs(c, 160, 30, 66, 8);
    }
    (void)q;
    for (k = 0; k < NTRK; k++) {
        const track_t *q2 = &trk[k];
        const engine_t *e = ENGINES[q2->eng_req % NENGINES];
        int32_t y = HV_MIX_ROW_Y0 + (int32_t)k * HV_MIX_ROW_PITCH;
        int32_t pan = q2->p[P_PAN];
        if (!hv_vis(y - 3, 15))                        /* (FASE 5 UI) this desk row is not on this pass */
            continue;
        uint16_t lc = k == song.sel ? c : T_THEME;
        int32_t lvl = q2->vu > 0 ? (int32_t)((uint32_t)q2->vu * 100u / 32767u) : 0;
        int32_t pk = q2->peak > 0 ? (int32_t)((uint32_t)q2->peak * 100u / 32767u) : 0;
        /* (FASE 3) THE ROW THE ENCODERS ARE TURNING IS A RAISED PLATE, not just an orange "T1". A lit top face, a
         * shadowed foot and a three-pixel rail on the left, all with plain rects: the render lint reads a rounded
         * rect as a cell and would call the numbers sitting on it a spill, which is why the first plate attempt was
         * taken out. It is drawn before the row's own text, inside the 17-row slot (y-2 .. y+10), so nothing moves. */
        if (k == song.sel)
            hv_plate(12, y - 3, 208, 14, c);
        str_kv(b, sizeof b, "T", (int32_t)k + 1);      /* one string, so no "T" sits on its own digit */
        cv_text(16, y, &AF_S, b, lc);
        /* the engine it is running: three letters of its own name */
        str_cpy(b, e->name, 4);
        cv_text(34, y, &AF_S, b, k == song.sel ? T_TEXT : T_DIM);
        /* (2026-11-29) the level: nine cells, hot ones lit in the accent, and the block's peak as a tick ON the meter, at
         * the level it reached (trk[].peak, the same number OVERVIEW's cap draws), in the accent when it
         * touched the top. The tick used to sit at one fixed x past the meter (127), so the screen could say
         * "something peaked" but never how far, and the one reading a desk's meters exist for was on the other
         * HOME screen only. Same data, same meaning, one place. */
        hv_seg(62, y + 1, 62, 6, lvl, 100, 9, lvl > 84 ? T_ACCENT : lc, T_RAISE);
        if (pk > 0)                                 /* nothing peaked: no tick at all (OVERVIEW's rule) */
            cv_rect(62 + pk * 61 / 100, y + 2, 2, 4, pk >= 97 ? T_ACCENT : T_MID);
        /* the pan: a ruler, C in the middle, the tick on it (P_PAN is -64..63) */
        cv_rect(126, y + 4, 18, 1, T_RAISE);
        cv_rect(135, y + 5, 1, 2, T_LINE);
        cv_rect(134 + pan * 8 / 64, y + 2, 2, 6, lc);     /* 2 px: it stays visible when it is at C */
        /* muted (a pill, as the keys draw their state) or the voices it holds now */
        if (q2->p[P_MUTE]) {
            cv_rrect(148, y - 1, 28, 12, 3, T_RAISE, T_SURF);
            cv_text(151, y, &AF_S, "MUTE", T_ACCENT);
        } else {
            fmt_int(b, (int32_t)hv_voices(q2));
            hv_cat(b, "V", sizeof b);
            cv_text(148, y, &AF_S, b, T_MID);
        }
        /* where the track's fader is, in the same cells */
        hv_seg(180, y + 1, 44, 6, q2->p[P_LEVEL], 127, 6, k == song.sel ? c : T_MID, T_RAISE);
        /* (v3.4.23) NO HAIRLINE BETWEEN THE DESK'S ROWS. It sat on row y+11, which is the last row of the glyphs
         * above it (AF_S's ink is y+3..y+11): every engine name and every "0V" lost its foot to a line meant to
         * separate them. The plate marks the row the encoders turn and the pitch is the separation. */
    }
    /* the mix itself: its own two peaks, with a scale, as a desk's last look */
    /* (v1.8.3) THE METERS STOP WHERE THE NUMBERS BEGIN. Each bar ran 132 px from x 82 to 214 while its
     * percentage is right-aligned at 226 and, at three digits plus the sign, starts around x 202: twelve
     * pixels of meter sat under the number on every row of the master band, and the LEVEL bar (from 72) came
     * within two. The bars now share one column -- x 82, 112 px wide: 194 at most -- and the numbers keep the
     * 32 px strip from 196 to 228, so a hundred-per-cent row ends a pixel before its text begins. The bar and
     * the number are the same height and the same baseline, so the row still reads as one line. */
    /* (2.36.0) the master band gets a rule of its own: the desk's five parts above, the mix below, and the two read
     * as one column when nothing separates them. A plate was tried first and taken out -- it covered the LEVEL row
     * and the render lint calls a rounded rect a cell, so text sitting on it spills by definition. */
    if (hv_vis(148, 40)) {                             /* (FASE 5 UI) the master band, rows 148..187 */
    cv_rect(14, 149, 212, 1, ux_mix(T_SURF, T_LINE, 40));
    cv_text(16, 151, &AF_S, "MASTER", T_THEME);
    for (k = 0; k < 2u; k++) {
        int32_t y = 168 + (int32_t)k * 12, v = fx_vu[6u + k] > 0 ? (int32_t)((uint32_t)fx_vu[6u + k] * 100u / 32767u) : 0;
        cv_text(72, y, &AF_S, k ? "R" : "L", T_DIM);
        hv_seg(82, y + 1, 112, 7, v, 100, 16, k ? T_THEME : c, T_RAISE);
        fmt_int(b, v);
        hv_cat(b, "%", sizeof b);
        cv_text_r(226, y, &AF_S, b, T_MID, T_SURF);
    }
    {   int32_t mv = (int32_t)(song.master_q12 >> 4);
        hv_seg(82, 156, 112, 6, mv, 100, 16, c, T_RAISE);
        fmt_int(b, mv);
        hv_cat(b, "%", sizeof b);
        cv_text_r(226, 155, &AF_S, b, T_MID, T_SURF);
    }
    }
}

/* the four knobs HOME shows are parameter ids (eng_analog.c .knob = {P_E4, P_E5, P_ATK, P_REL}), not edit slots:
 * the engine's own eight have a descriptor with a label and a unit, a common one is named here. */
static const engine_t *e_knob_eng(const track_t *t) { return ENGINES[t->eng_req % NENGINES]; }
static uint32_t e_knob(const track_t *t, uint32_t i) { return e_knob_eng(t)->knob[i & 3u]; }
static const char *p_short(uint32_t id, char *b)
{
    switch (id) {
    case P_ATK: str_cpy(b, "ATK", 10); break;
    case P_DEC: str_cpy(b, "DEC", 10); break;
    case P_SUS: str_cpy(b, "SUS", 10); break;
    case P_REL: str_cpy(b, "REL", 10); break;
    case P_LEVEL: str_cpy(b, "LEVEL", 10); break;
    case P_PAN: str_cpy(b, "PAN", 10); break;
    case P_LRATE: str_cpy(b, "LFO RATE", 10); break;
    case P_MORPH: str_cpy(b, "MORPH", 10); break;
    default: str_cpy(b, "PARAM", 10);
    }
    return b;
}

/* PERFORMANCE (3.2): the settings a player changes between songs, on one screen -- octave, transpose, the scale the
 * keys snap to, the tempo, and the selected track's arpeggiator, which is what the four knobs on HOME turn. All of
 * them are live parameters: nothing here is a display of something that does not exist. */
static void hv_perf(const track_t *t, uint16_t c)
{
    char b[28], q[20];
    uint32_t i;
    hv_grad();
    hv_air(HV_BODY_Y0, HV_BODY_H - 2, c, 2u, 0);          /* (FASE 1/10) no floor: the knobs own rows 164..192 */
    if (hv_vis(26, 62)) {                              /* (FASE 5 UI) rows 26..87: not on the body's second pass */
    hv_strip(28, c);
    cv_text(14, 28, &AF_S, "PERFORMANCE", T_THEME);    /* (1.3.9) y = 28, not 34: AF_S's capitals are rows 3..11
                                                        * own row, clear of the panel's border and of the rule */   /* (3.5) its own title, where the knob strip was */
    {   /* (FASE 1 2026-12-05) THE DIAGNOSTIC ON THE TITLE'S OWN ROW: voices in use of the shared pool, the peak
         * load of the audio half since the last reset, and the halves that missed their deadline. Not one of these
         * numbers is produced here: voice_stats() is the pool's own count and load_diag is what audio_diag() already
         * writes every half -- the same ones the console's `status` prints and MENU > ABOUT shows. The audio path
         * does no work for this screen; the UI only reads what the DSP left behind, the way it reads cpu_q8. */
        uint32_t snd = 0, rel = 0, fad = 0, pk = 0, st = 0, dn = 0, used;
        char d[12];
        voice_stats(&snd, &rel, &fad, &pk, &st, &dn);
        used = snd + rel;                              /* sounding + releasing: what the pool has out */
        fmt_int(d, (int32_t)used);
        hv_cat(d, "/12", sizeof d);                    /* NVOICE: the budget every part shares */
        cv_text(122, 28, &AF_S, d, used >= NVOICE ? T_ACCENT : T_MID);   /* past the title (ends ~113) and clear of
                                                                          * the header's own glyph at 198..215 */
        if (load_diag.valid) {                         /* (3.0) no measurement yet, no number: not a zero that lies */
            fmt_int(d, (int32_t)load_diag.peak);
            hv_cat(d, "%", sizeof d);
            cv_text(158, 28, &AF_S, d, load_diag.peak >= 85u ? T_ACCENT : T_MID);
        }
        if (load_diag.late)                            /* a late half is not a number to read at a glance: a mark */                                                                    
            cv_rect(222, 34, 3, 3, T_ACCENT);
    }
    cv_rect(14, 41, 212, 1, T_LINE);
    /* (2.36.0) A RULE WHERE THE SECTION CHANGES, NOT A PLATE. The globals a player sets between songs and the four
     * knobs HOME turns were eleven rows of text at one weight on a gradient; the plate that was tried to group them
     * covered the TEMPO row and the lint treats a rounded rect as a cell, so every glyph on it "spilled". Two
     * hairlines say where one idea ends without touching the ground the text sits on. */
    cv_rect(14, 76, 212, 1, ux_mix(T_SURF, T_LINE, 40));   /* one, under TEMPO: a second at 44 sat on the title's own
                                                           * rule at 41 and read as a double line */
    cv_text(14, 43, &AF_S, "OCTAVE", T_DIM);
    fmt_int(b, (int32_t)song.octave);
    cv_text(96, 43, &AF_S, b, T_TEXT);
    cv_text(112, 43, &AF_S, "TRANSPOSE", T_DIM);
    fmt_int(b, (int32_t)t->p[P_TRANS]);
    cv_text(186, 43, &AF_S, b, T_TEXT);
    cv_text(14, 53, &AF_S, "ROOT", T_DIM);
    str_cpy(b, N_NOTE[(uint32_t)t->p[P_ROOT] % 12u], 8);
    cv_text(96, 53, &AF_S, b, T_TEXT);
    cv_text(118, 53, &AF_S, "SCALE", T_DIM);
    str_cpy(b, N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)(sizeof N_SCALE / sizeof N_SCALE[0]) - 1)], 10);
    cv_text(164, 53, &AF_S, b, T_TEXT);
    cv_text(14, 64, &AF_S, "TEMPO", T_DIM);
    fmt_int(b, (int32_t)song.g[G_BPM]);
    hv_cat(b, " BPM", sizeof b);
    cv_text(96, 64, &AF_S, b, T_TEXT);
    {   char n[8];
        fmt_int(n, (int32_t)song.g[G_SWING]);
        str_cpy(q, "SWING ", sizeof q);
        hv_cat(q, n, sizeof q);
        hv_cat(q, "%", sizeof q);
    }
    cv_text(150, 64, &AF_S, q, T_MID);
    /* the arpeggiator: the four knobs HOME turns, and what they are set to */
    cv_text(14, 77, &AF_S, "ARPEGGIO", T_THEME);
    cv_text_r(226, 77, &AF_S, N_AMODE[clamp(t->p[P_AMODE], 0, (int32_t)(sizeof N_AMODE / sizeof N_AMODE[0]) - 1)],
              T_MID, T_SURF);
    }
    /* (v3.4.15) THE FOUR ROWS THE KNOBS TURN ARE ONE PLATE. HOME's four encoders turn exactly these four values
     * (P_ARATE, P_AOCT, P_AGATE, P_ASWING), so the block they act on is marked the way MIXER marks its selected
     * row: a raised face with a lit top and a rail. The four bars inside take hv_seg's groove, so the indicators
     * and the row come from the same language. */
    hv_plate(12, 90, 216, 68, c);
    {   static const char *const L[4] = {"RATE", "OCT", "GATE", "SWING"};
        uint32_t id[4];
        id[0] = P_ARATE; id[1] = P_AOCT; id[2] = P_AGATE; id[3] = P_ASWING;
        for (i = 0; i < 4u; i++) {
            int32_t y = 90 + (int32_t)i * 17, face = hv_plate_at(y + 6 - 90, 68, c);
            if (!hv_vis(y, 18))                        /* (FASE 5 UI) the plate is cut by the canvas */
                continue;
            /* (v3.4.25) THE INK AND THE PLATE ARE ONE PICTURE. T_MID on the plate's light face read as a smudge;
             * the labels and the values take the text ink and the AA lands on the row of the gradient they sit on. */
            cv_text_on(16, y, &AF_S, L[i], T_TEXT, face);
            hv_seg(72, y + 1, 128, 6, t->p[id[i]], 127, 14, c, T_RAISE);
            /* (v3.4.23) NO HAIRLINE BETWEEN THESE FOUR ROWS EITHER: row y+9 is inside the glyphs above (AF_S's ink
             * runs y+3..y+11), so the line cut every label in half -- the "RATE"/"OCT" jumble on the unit. */
            fmt_int(b, (int32_t)t->p[id[i]]);
            cv_text_r(226, y, &AF_S, b, T_TEXT, face);
        }
    }
    /* the four knobs HOME shows: their names, so the hand knows what it will turn */
    /* (v3.4.16) ONE ROW FOR THE FOUR KNOBS */          /* no rule here: with one, the SWING row's bar, the rule and
                                                        * the title fell in 11 px and read as a pile. The ARP block
                                                        * keeps its hairlines; the gap does the separating. */
    for (i = 0; i < 4u; i++) {
        uint32_t id = e_knob(t, i);                    /* knob[] holds parameter ids, not edit slots */
        if (!hv_vis(173, 20))                          /* (FASE 5 UI) rows 175..192: the body's second pass only */
            break;
        const param_desc_t *d = id >= P_E0 && id < P_E0 + 8u ? &e_knob_eng(t)->edit[id - (uint32_t)P_E0] : 0;
        int32_t x = 16 + (int32_t)i * 54;
        char n[10];
        const char *lab = (d && d->label) ? d->label : p_short(id, n);   /* a descriptor may carry no label */
        cv_text(x, 175, &AF_S, lab, i == 0 ? c : T_MID);   /* (FASE 7/7) label and value on separate rows: a long label and a 3-digit value shared one row and overlapped */
        if (d) {
            if (d->fmt == F_ENUM && d->names && t->p[id] >= 0)
                str_cpy(n, d->names[t->p[id]], sizeof n);
            else {
                fmt_int(n, (int32_t)t->p[id]);
                if (param_unit(d)[0]) hv_cat(n, param_unit(d), sizeof n);   /* the one descriptor unit */
            }
        } else
            fmt_int(n, (int32_t)t->p[id]);
        cv_text_r(x + 50, 187, &AF_S, n, T_TEXT, T_SURF);
    }
}

/* SOUND ENGINE (3.2): the engine's own eight parameters, the preset it is playing, and the state of the voices --
 * a quick way to see what the sound is made of without walking the EDIT pages. */
/* MODULATION (3.2): the four matrix slots the engine renders (src -> dst, with depth) and the LFO that feeds them.
 * The rows are the parameters the DSP reads; a slot whose source or destination is off is drawn as it is: off. */
/* DYNAMICS (4.3): the part's amplitude envelope, drawn from the four times the engine actually plays (P_ATK,
 * P_DEC, P_SUS, P_REL), with a playhead walking it while the part holds a voice, and under it every part's peak as
 * a ladder. Nothing here is invented: the shape is the sum of those four parameters, the playhead only exists while
 * hv_voices() says the part is sounding, and the ladders are trk[].peak, the same number MIXER and OVERVIEW draw. */
/* ROUTING (4.0): the path the audio of the selected part really takes, drawn from the numbers the DSP reads.
 *
 *   PART (the engine's voices) -> DIST (the insert, track_dist) -> the three sends (P_CHOR, P_DLY, P_REV)
 *        -> CHORUS / DELAY / REVERB buses (fx_buses) -> MASTER (EQ, WIDTH, clip, limiter) -> L / R
 *
 * Every figure on it is a live one, not a diagram's decoration: the insert and the sends are the part's own
 * parameters, and each bus row carries two bars -- what the bus received this block (fx_vu[0..2], the peaks
 * fx_buses measures from the sends) and what it returned (fx_vu[3..5]) -- so a send turned down shows its
 * input collapsing and a bus that is not in the path reads zero because no audio reached it. The two bars at
 * the foot are the same master peaks the MIXER and the WAVES page draw (fx_vu[6..7]).
 *
 * The rail on the left is the flow: one stage a row, the chain read top to bottom across both passes. */
/* the screen HOME is showing (HV_OVERVIEW, HV_MIX, HV_SYSTEM): one 240 x 176 body in two 88-row passes */
static __attribute__((noinline)) void graph_home_view(uint16_t c)
{
    uint32_t sig = hv_view_sig();
    if (!ui.force && sig == hv_sig_was)
        return;                                     /* (1.4) nothing on this screen would differ: no blits at all */
    hv_sig_was = sig;
    /* (v3.4.16) ONE WINDOW, ONE WRITE. The three screens used to be a 182-row panel painted as a 6-row cap and two
     * 88-row passes: three cv_begin/cv_blit pairs, three SPI writes and three windows' worth of bookkeeping for a
     * body the compositor can hold whole. CV_MAX is 240 x 124 (gfx.c), so the body is exactly that: rows 20..143, one
     * begin, one blit. Every field and every row of the three screens is still drawn; the pitches are the ones set
     * out at the top of this file. Below 144 the page keeps its own ground. */
    /* (v3.4.25) THE BODY REACHES THE FOOTER. It used to be one 124-row window (the compositor's canvas), so the
     * panel ended at 143 and rows 144..203 were a plain band of page ground -- a screen that looked cut in half.
     * The panel now runs 20..203 in two windows: the first is the full canvas, the second the 60 rows under it. */
    for (uint32_t pass = 0; pass < 2u; pass++) {
        int32_t top = HV_BODY_Y0 + (pass ? HV_PASS0_H : 0);
        hv_pass = (uint8_t)pass;                        /* (FASE 5/8) which rows this pass can paint: hv_vis */
        cv_begin(240, pass ? HV_BODY_H - HV_PASS0_H : HV_PASS0_H, T_BG);
        cv_oy = -top;
        cv_bg = T_SURF;
        cv_rrect(4, HV_BODY_Y0, 232, HV_BODY_H, 6, T_SURF, T_BG);
        if (ui.home_view == HV_OVERVIEW)
            hv_overview(TSEL, c);
        else if (ui.home_view == HV_MIX)
            hv_mix(TSEL, c);
        else
            hv_perf(TSEL, c);
        cv_blit(0, top);
    }
    cv_oy = 0;
}
