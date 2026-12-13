/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Icons: 4-bit alpha cells of the Fukiai icon font (MIT), Huffman-coded (cv_alpha_hc), 12 px (parameters, lists) and 16 px
 * (header, dialogs, menu): web/fukiai.ttf -> build/gen/ui_icons.h
 * (tools/gen_aa_icons.py; names from assets/icons.json). Which icon a parameter gets is decided
 * here, by its label. FELUCCA_ICONS=0 turns the parameter icons off (labels get their full width back). */
#include "ui_icons.h"
#ifndef FELUCCA_ICONS
#define FELUCCA_ICONS 1
#endif
#define ICON_CELL 12

/* track k's indicator (1.0.2): not an icon of the font (its numerals alias at 12 to 16 px) but the digit 1..4 in
 * Inter Tight on a cushion, a rounded square in the keycap's language, drawn by cv_icon_on: the cushion in the
 * icon's ink (the selected track's: the accent), the digit in what lies under it; rounded in every STYLE, as the
 * keycaps are. (filled: kept for the callers; every cushion is filled) */
#define ICON_TRK 0xF0u                                /* + k (above ICON_COUNT, below ICON_AUTO) */
static uint32_t trk_icon(uint32_t k, int filled) { (void)filled; return ICON_TRK + k % NTRK; }
/* (JIANT 0.6) four tracks on screen of the six (MIXER, GLO's knobs): T1..T4, or T3..T6 with T5 / T6 selected */
static uint32_t trk_base4(void) { return song.sel < 4u ? 0u : NTRK - 4u; }
static int32_t cv_trk(int32_t x, int32_t y, uint32_t size, uint32_t k, uint16_t fill, uint16_t under)
{
    const aafont_t *f = size > 16u ? &AF_M : &AF_S;
    char s[2] = {(char)('1' + k), 0};
    const aag_t *g = &f->g[glyph(f, (uint8_t)s[0])];
    int32_t in = size > 16u ? 2 : 0, w = (int32_t)size - 2 * in;
    int32_t nud = k == 0u ? 1 : 0;   /* the 1's ink centred looks right of centre (its flag): nudged left 1 px (2 looked left) */
    cv_rrect(x + in, y + in, w, w, -(w / 4), fill, under);
    GFX_HOOK_ALIGN(x + in - nud, y + in, x + in + w - nud, y + in + w, AL_HV, "track cushion digit");   /* (the 1: measured against its nudge) */
    cv_text_on(x + in + (w - AG_BW(g)) / 2 - AG_BX(g) - nud, y + in + (w - AG_BH(g)) / 2 - AG_BY(g), f, s, under, fill);
    GFX_HOOK_ITEM(x + in, y + in, x + in + w, y + in + w);
    return (int32_t)size;
}

/* icon id's cell number at *size 12, 16 or 24 px (missing at 16 or 24: its 12 px cell, *size 12), -1: none */
static int32_t icon_cell(uint32_t *size, uint32_t id)
{
    const uint8_t *idx = *size == 24u ? AI24_IDX : *size == 16u ? AI16_IDX : AI12_IDX;
    if (id >= ICON_COUNT)
        return -1;
    if (idx[id] == 0xFFu) {
        if (*size == 12u || AI12_IDX[id] == 0xFFu)
            return -1;
        *size = 12u;
        idx = AI12_IDX;
    }
    return idx[id];
}
/* the ink box of icon id drawn at (0, 0) in a size px cell: b = x0 y0 x1 y1 (past the ink), from the generator's
 * table (tools/gen_aa_icons.py AI*_INK); a cushion: the cushion; nothing: the cell */
static void icon_ink(uint32_t size, uint32_t id, int32_t *b)
{
    uint32_t sz = size, v, i;
    int32_t k = id - ICON_TRK < NTRK ? -1 : icon_cell(&sz, id), in = id - ICON_TRK < NTRK && size > 16u ? 2 : 0;
    if (k < 0) {
        b[0] = b[1] = in;
        b[2] = b[3] = (int32_t)size - in;
        return;
    }
    if (sz == 24u) {
        v = AI24_INK[k];                            /* x0 y0 x1 y1: a byte each */
    } else {                                        /* 12 16: a nibble each, x1-1 y1-1: as the 24's */
        v = sz == 16u ? AI16_INK[k] : AI12_INK[k];
        v = ((v & 15u) | (v & 0xF0u) << 4 | (v & 0xF00u) << 8 | (v & 0xF000u) << 12) + 0x01010000u;
    }
    for (i = 0; i < 4u; i++)
        b[i] = (int32_t)(v >> (8u * i) & 255u);
}

/* icon id at size 12, 16 or 24 px (24: the header battery and USB, the FX map; one missing: its 12 px cell),
 * fg on bg; returns its width */
static int32_t cv_icon_on(int32_t x, int32_t y, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t k;
    if (id - ICON_TRK < NTRK)
        return cv_trk(x, y, size, id - ICON_TRK, fg, bg);
    if ((k = icon_cell(&size, id)) < 0)
        return 0;
    cv_alpha_hc(x, y, size, size, size == 24u ? AI24_DATA + AI24_OFF[k] : size == 16u ? AI16_DATA + AI16_OFF[k] :
                AI12_DATA + AI12_OFF[k], AI_HC, ramp(fg, bg, ux_mix(T_ACCENT, T_THEME, 45)));  /* (the sun's fringe) */
    GFX_HOOK_ICON(x, y, size, id);
    GFX_HOOK_TEXT(x, y + cv_oy, x + (int32_t)size, y + cv_oy + (int32_t)size, "icon", 4u);
    return (int32_t)size;
}
/* the same, its ink centred across x .. x + w (w 0: the cell at x) and up and down in y .. y + h (h 0: the cell at y);
 * a pixel left over goes left / up */
static int32_t cv_icon_in(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t b[4];
    icon_ink(size, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    return cv_icon_on(x, y, size, id, fg, bg);
}
/* (FASE 8, 2026-12-01) THE CARD'S GLYPH IS PAINTED, NOT STAMPED.
 * The emblem of a tech page (ui_tech.c, fx_emblem) was renovated with depth, a gradient and a motion that only
 * runs while its bus carries signal. The four cards above that panel were left out: their 12 px glyph was one
 * flat pass of one flat ink, `fg` on the card, the same pixels every theme and every level. This is the same
 * renovation, at the size a card has.
 *   depth     the glyph's foot, the last two fifths of its rows, in an ink pulled towards the card: the cell keeps
 *             its 12 px box and its place (nothing moves, nothing is re-centred) and the glyph reads as lit from
 *             above instead of being printed flat into the card. Measured first as a drop shadow at +1, +1 -- the
 *             usual 16-bit trick -- and REJECTED: at 12 px a one-pixel offset fills the counters of a thin glyph
 *             (TYPE's three loops, SIZE's strokes) and the icon turned into a blob. The bands cost no pixel that
 *             the glyph did not already have and no table at all.
 *   gradient  the top two fifths of the cell's rows in an ink pulled towards the text, the body in fg, the foot
 *             deep: light comes from above on every palette, dark or light, because the top is the higher-contrast
 *             band in both -- and the icons keep the warm fringe they always had (ramp()'s `hot`). cv_alpha_hc
 *             decodes row after row from the start of the stream, so a shorter h IS the top of the glyph: no second
 *             table, no clipping window, three decodes of the same 144 nibbles.
 *   the spark ONE 2 x 1 lit step on the glyph's foot, in the palette's heat (heat_col) as bright as the bus is
 *             loud, at a step the caller passes in (1..8; 0: none). The caller only passes one while the page's
 *             bus is actually sounding, so a silent page draws the same bytes frame after frame -- the promise
 *             tests/ui_render.c's fxicons check holds -- and the step walks along the same row the glyph always
 *             had its foot on: colour may move, the geometry may not.
 * FELUCCA_ICONS=0 still turns all of it off with the icons. */
#if FELUCCA_ICONS
static uint16_t heat_col(int32_t v);              /* (ui_graph.c, after this file) the palette's heat */
/* the peak of the bus this page's cards answer (fx_vu, the peaks fx.c publishes), -1: the page edits no bus. The
 * idents are the ones ui_tech.c's graph_tech() dispatches on, so the page that draws an effect's panel is the page
 * whose cards answer it -- and HOME's four cards (home_param) are not a bus's, whatever the last page was. */
int fxb_sel(void);                               /* (params.c) FX > BUSES' selected link */
static int32_t icon_bus_pk(void)
{
    const page_t *pg = cur_page();
    if (!pg || ui.home)
        return -1;
    if (pg->graph == GR_FX_BUSES) {                  /* (2.39.1) THE CONSOLE'S CARDS ANSWER THE LINK THEY EDIT.
                                                      * Its four cards (VIEW / TIME / FEEDBK / MIX) edit one link
                                                      * of the chain, so the spark follows THAT link's bus and
                                                      * not a page-wide one: the pairs are the ones ui_fxb.c
                                                      * reads for its own meters (send then return, fx_vu's
                                                      * order in fx.c). A link with no return (TRACK, SLI)
                                                      * answers its send. */
        int32_t s = fxb_sel(), snd, ret = 0;
        switch (s) {
        case 0:                                      /* TRACK: the three sends the console edits */
            snd = fx_vu[0] > fx_vu[1] ? (int32_t)fx_vu[0] : (int32_t)fx_vu[1];
            if (fx_vu[2] > snd) snd = fx_vu[2];
            break;
        case 1:                                      /* BUSES: all three, sends and returns */
            snd = fx_vu[0] > fx_vu[1] ? (int32_t)fx_vu[0] : (int32_t)fx_vu[1];
            if (fx_vu[2] > snd) snd = fx_vu[2];
            ret = fx_vu[3] > fx_vu[4] ? (int32_t)fx_vu[3] : (int32_t)fx_vu[4];
            if (fx_vu[5] > ret) ret = fx_vu[5];
            break;
        case 2: snd = fx_vu[1]; ret = fx_vu[4]; break;      /* DLY: its send, its wet return */
        case 3: snd = fx_vu[2]; ret = fx_vu[5]; break;      /* REV */
        case 4: snd = fx_vu[0]; ret = fx_vu[3]; break;      /* CHO */
        case 5: snd = fx_vu[0]; break;                      /* SLI: it rides the delay's send */
        default: snd = fx_vu[6]; ret = fx_vu[7]; break;     /* PUNCH, MASTER: the drum bus and the out */
        }
        return snd > ret ? snd : ret;
    }
    if (pg->scope != SC_GLOBAL)
        return pg->id[0] == P_DIST ? (int32_t)fx_vu[0] : -1;          /* the track's drive */
    switch (pg->id[0]) {
    case G_DTIME: case G_WIDTH: case G_DTYPE: return (int32_t)fx_vu[4];   /* DELAY: its wet return */
    case G_RTYPE: case G_RMOD: return (int32_t)fx_vu[5];                 /* REVERB: its wet return */
    case G_CRATE: return (int32_t)fx_vu[3];                              /* CHORUS */
    default: return -1;
    }
}
/* the step of the spark: 0 while the bus is under the floor a repeat would be heard at, else 1 .. 8, one step every
 * eight frames (about three a second on the panel) -- slow enough to read as a signal, not as a flicker */
static uint32_t icon_spark(int32_t pk)
{
    return fx_meter_curve(pk) > 20 ? ((uint32_t)(ui.frame >> 3) & 7u) + 1u : 0u;
}
/* icon id at size 12, 16 or 24 px, its ink centred across x .. x + w and up and down in y .. y + h (w 0: the cell at
 * x; h 0: the cell at y), painted in the three bands above and in the same place cv_icon_in() would have put it;
 * fg on bg; returns its width. THE BANDS AT EVERY SIZE AND EVERY PLACE (2026-12-01): the card was the first place
 * they were measured, and the tall card of MENU > LARGE, the footer's icons and the lists' stars kept the flat pass,
 * which is the same glyph in two different paints on one screen. The bands are the glyph's own rows of its 12, 16 or
 * 24 px cell -- cv_alpha_hc decodes from the start of the stream, so a shorter h IS the top -- so they cost no table,
 * no second decode of the ink and, above all, no pixel outside the cell: nothing moves, nothing is re-centred. */
static int32_t cv_dist_mini(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fg, uint16_t bg, uint32_t ph, int32_t lvl);
static int32_t cv_icon_bands(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg,
                             uint16_t bg)
{
    int32_t b[4], k, sz = (int32_t)size;
    uint32_t zs = size;
    const uint8_t *d;
    uint16_t hot = ux_mix(T_ACCENT, T_THEME, 45);            /* the icons' fringe, as it always was */
    if (id - ICON_TRK < NTRK)                       /* a track's number on its cushion: cv_trk's drawing */
        return cv_icon_in(x, y, w, h, size, id, fg, bg);
    if (id == ICON_DIST)                            /* (v3.4.25) the drawn glyph, wherever the card is tall */
        return cv_dist_mini(x, y, w, h, fg, bg, 0, 0);
    if ((k = icon_cell(&zs, id)) < 0)
        return 0;
    sz = (int32_t)zs;
    icon_ink(zs, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    d = sz == 24u ? AI24_DATA + AI24_OFF[k] : sz == 16u ? AI16_DATA + AI16_OFF[k] : AI12_DATA + AI12_OFF[k];
    cv_alpha_hc(x, y, sz, sz, d, AI_HC, ramp(ux_mix(fg, bg, 22), bg, hot));                /* its foot, a shade deep */
    cv_alpha_hc(x, y, sz, sz * 3u / 5u, d, AI_HC, ramp(fg, bg, hot));                     /* the body */
    cv_alpha_hc(x, y, sz, sz * 2u / 5u, d, AI_HC, ramp(ux_mix(fg, T_TEXT, 35), bg, hot));  /* and its lit top */
    GFX_HOOK_ICON(x, y, sz, id);
    GFX_HOOK_TEXT(x, y + cv_oy, x + (int32_t)sz, y + cv_oy + (int32_t)sz, "icon", 4u);
    return (int32_t)sz;
}
/* (v3.4.25) DIST'S OWN MINI GLYPH. The font's 12 px cell is a thin curve that reads as a stray squiggle in the
 * card (the owner reported it more than once). This is a clipped wave drawn with rects: quiet, rise, a flat lit
 * crest, fall, quiet -- 10 x 9 px, the same cell and the same ink, and the spark still walks on its foot. */
static int32_t cv_dist_mini(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fg, uint16_t bg, uint32_t ph, int32_t lvl)
{
    uint16_t lit = ux_mix(fg, T_TEXT, 45);
    if (w)                                              /* the ink is 10 x 7: centred on its own, not on a cell */
        x += HALF_UP(w - 10) - 1;
    if (h)
        y += HALF_UP(h - 7) - 1;
    cv_rect(x + 1, y + 6, 2, 2, fg);                    /* the quiet, before the drive */
    cv_rect(x + 3, y + 4, 1, 2, fg);
    cv_rect(x + 4, y + 2, 1, 2, fg);
    cv_rect(x + 5, y + 1, 3, 1, lit);                   /* the crest, clipped flat: the distortion */
    cv_rect(x + 5, y + 2, 3, 1, fg);
    cv_rect(x + 8, y + 2, 1, 3, fg);
    cv_rect(x + 9, y + 5, 1, 2, fg);
    cv_rect(x + 10, y + 7, 1, 1, fg);
    if (ph) {                                           /* the spark on the foot, as cv_icon_card's */
        uint16_t hot = T_ACCENT == T_MID ? fg : heat_col(80 + fx_meter_curve(lvl) * 3 / 5);
        cv_rect(x + (int32_t)ph, y + 7, 2, 1, ux_mix(fg, hot, 80));
    }
    (void)bg;
    /* (v3.4.25) the ink box, not the 12 px cell: the alignment lint measures the icon against the label's
     * capitals (9 px), and a 12 px box there reads as 1.5 px off its line. */
    GFX_HOOK_ICON(x, y, 12, ICON_DIST);                /* its ink: 1..10 across, 1..7 down */
    GFX_HOOK_TEXT(x, y + 1 + cv_oy, x + 12, y + 8 + cv_oy, "icon", 4u);
    return 12;
}
/* the same, with the spark on its foot; fg on bg, spark step ph (0: none) as bright as lvl; returns its width */
static int32_t cv_icon_card(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg,
                            uint16_t bg, uint32_t ph, int32_t lvl)
{
    if (id == ICON_DIST && size >= 12u)
        return cv_dist_mini(x, y, w, h, fg, bg, ph, lvl);
    int32_t b[4], sz = (int32_t)size;
    uint32_t zs = size;
    if (id - ICON_TRK < NTRK)                       /* a track's number on its cushion: cv_trk's drawing */
        return cv_icon_in(x, y, w, h, size, id, fg, bg);
    if (icon_cell(&zs, id) < 0)
        return 0;
    sz = (int32_t)zs;
    icon_ink(zs, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    sz = cv_icon_bands(x, y, 0, 0, sz, id, fg, bg);   /* (already centred: no w, no h) */
    if (ph) {                                  /* the spark: on the glyph's own foot row, inside its ink box */
        int32_t cw = b[2] - b[0], xx = b[0], sw = cw > 5 ? 3 : 2;
        if (cw < 1)
            cw = (int32_t)sz;
        if (cw > sw)
            xx += (int32_t)((ph - 1u) * (uint32_t)(cw - sw) / 7u);
        /* (FASE ADICIONAL 2) THE SPARK FOLLOWS THE PALETTE. The FX page's four cards carry this spark now that they
         * are painted by this primitive (icons.c), and on the day they did, MONO's pixel gate caught it: heat_col
         * is a saturated ramp, so a bus at 27 % left a green dot on a neutral screen. Where the palette has no
         * accent to heat towards (MONO's T_ACCENT is T_MID, the same test ui_draw's hot knob uses) the spark is the
         * glyph's own ink, lifted: the dot still walks, it just stops inventing a colour the screen does not have. */
        uint16_t hot = T_ACCENT == T_MID ? fg : heat_col(80 + fx_meter_curve(lvl) * 3 / 5);
        cv_rect(x + xx, y + b[3] - 1, sw, 1, ux_mix(fg, hot, 80));
    }
    return sz;
}
#endif
/* the same, its ink centred on the line cy (between rows cy - 1 and cy: the middle of rows 0 .. 2 cy - 1, the odd row
 * left over going up; header icons: each glyph sits differently in its cell) */
static int32_t cv_icon_mid(int32_t x, int32_t cy, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    GFX_HOOK_ALIGN(0, 0, 0, 2 * cy, AL_V | AL_PASS, "header icon on its middle");
    return cv_icon_in(x, 0, 0, 2 * cy, size, id, fg, bg);
}
#define ICON_NONE 0xFFu                   /* no icon (empty column) */
#define ICON_AUTO 0xFEu                   /* draw_column: look the label up */
#define ICON_GAP 2                        /* px between the icon and the label */

#if FELUCCA_ICONS
typedef struct {
    const char *label;
    uint8_t icon;
} icon_map_t;

/* label -> icon. Labels shared by several parameters (RATE, WAVE, SET) are
 * told apart by descriptor in param_icon(). Unknown labels get ICON_GENERIC. */
/* (FASE 2/6, 2026-12-06) THE LABEL TABLE WAS 1 088 B OF POINTERS. `icon_map_t` is {const char *, uint8_t}:
 * eight bytes an entry for a pointer into the pool and a glyph number, 136 entries. Here the labels are one
 * NUL-separated blob with a `uint16_t` of offsets beside a `uint8_t` of glyphs: 408 B of tables, and the text
 * was already in the pool once per label. The scan is the same linear pass, one add per compare; the strings
 * are one literal per label so an escape cannot run into the next character. */
static const char ICON_LABEL_BLOB[] =
    "LEVEL\0" "ATK\0" "DEC\0" "SUS\0" "REL\0" "FILTER\0"
    "PITCH\0" "SHAPE\0" "FX\0" "RATE\0" "WAVE\0" "PHASE\0"
    "FADE\0" "AMP\0" "MODE\0" "OCT\0" "GATE\0" "SWING\0"
    "PROB\0" "HOLD\0" "ORDER\0" "ROOT\0" "SCALE\0" "QUANT\0"
    "TRANS\0" "LEN\0" "DIV\0" "DIST\0" "CHORUS\0" "DLY\0"
    "REV\0" "VOICE\0" "GLIDE\0" "PRIO\0" "ALLOC\0" "PAN\0"
    "MUTE\0" "BPM\0" "CLOCK\0" "TUNE\0" "TIME\0" "FEEDBK\0"
    "COLOR\0" "MIX\0" "SIZE\0" "DAMP\0" "TYPE\0" "DEPTH\0"
    "MIDI\0" "WIDE\0" "STEREO\0" "FILT\0" "PRE\0" "PING\0"
    "SPRAY\0" "CLIP\0" "PUNCH\0" "DUCK\0" "SYNC\0" "ROUTE\0"
    "CPU\0" "SLOT\0" "LOAD\0" "SAVE\0" "ENG\0" "CLRSQ\0"
    "INIT\0" "ERASE\0" "CH\0" "DETUNE\0" "NOISE\0" "CUT\0"
    "RES\0" "DRIVE\0" "ALG\0" "R2\0" "R3\0" "R4\0"
    "IDX\0" "MDEC\0" "FB\0" "CHIP\0" "DUTY\0" "CRUSH\0"
    "VIB\0" "ARP\0" "TONE\0" "SET\0" "LOOP\0" "WAVE2\0"
    "DCW\0" "ENV\0" "LINE\0" "SUB\0" "FOLD\0" "WAV#\0"
    "DECAY\0" "REG\0" "BODY\0" "TOP\0" "PERC\0" "CLICK\0"
    "ROTOR\0" "SRC\0" "DENSE\0" "HARM\0" "BEND\0" "CHRD\0"
    "SNAP\0" "KIT\0" "KICK\0" "VOWEL\0" "VOWEL2\0" "TALK\0"
    "SHIFT\0" "BUZZ\0" "BREATH\0" "Q\0" "RAND\0" "FREQ\0"
    "TRK\0" "DRIFT\0" "MOD\0" "RATIO\0" "MEG\0" "VMOD\0"
    "NOTE\0" "STEP\0" "FLAG\0" "ACC\0" "LANE\0" "HIT\0"
    "SLD\0" "USB\0" "TRACK\0" "PAT\0";
static const uint16_t ICON_LABEL_OFF[] = {
    0, 6, 10, 14, 18, 22, 29, 35, 41, 44,
    49, 54, 60, 65, 69, 74, 78, 83, 89, 94,
    99, 105, 110, 116, 122, 128, 132, 136, 141, 148,
    152, 156, 162, 168, 173, 179, 183, 188, 192, 198,
    203, 208, 215, 221, 225, 230, 235, 240, 246, 251,
    256, 263, 268, 272, 277, 283, 288, 294, 299, 304,
    310, 314, 319, 324, 329, 333, 339, 344, 350, 353,
    360, 366, 370, 374, 380, 384, 387, 390, 393, 397,
    402, 405, 410, 415, 421, 425, 429, 434, 438, 443,
    449, 453, 457, 462, 466, 471, 476, 482, 486, 491,
    495, 500, 506, 512, 516, 522, 527, 532, 537, 542,
    546, 551, 557, 564, 569, 575, 580, 587, 589, 594,
    599, 603, 609, 613, 619, 623, 628, 633, 638, 643,
    647, 652, 656, 660, 664, 670,
};
static const uint8_t ICON_GLYPH[] = {
    ICON_LEVEL, ICON_ATTACK, ICON_DECAY, ICON_SUSTAIN, ICON_RELEASE, ICON_CUTOFF, ICON_PITCH, ICON_SHAPE, ICON_MOD, ICON_RATE, ICON_WAVE, ICON_PHASE,
    ICON_FADE, ICON_LEVEL, ICON_ARP, ICON_OCTAVE, ICON_GATE, ICON_SWING, ICON_PROB, ICON_HOLD, ICON_ORDER, ICON_PITCH, ICON_SCALE, ICON_QUANTIZE,
    ICON_TRANSPOSE, ICON_LENGTH, ICON_DIVISION, ICON_DIST, ICON_CHORUS, ICON_DELAY, ICON_REVERB, ICON_VOICE, ICON_GLIDE, ICON_ORDER, ICON_VOICE, ICON_PAN,
    ICON_MUTE, ICON_TEMPO, ICON_TEMPO, ICON_TUNE, ICON_TIME, ICON_FEEDBACK, ICON_TONE, ICON_MIX, ICON_SIZE, ICON_DAMP, ICON_REVERB, ICON_MOD,
    ICON_MIDI, ICON_X_MWIDE, ICON_X_MWIDE, ICON_CUTOFF, ICON_TIME, ICON_PAN, ICON_GRAIN, ICON_DIST, ICON_ATTACK, ICON_LEVEL, ICON_TEMPO, ICON_MIX,
    ICON_CHIP, ICON_SAVE, ICON_LOAD, ICON_SAVE, ICON_WAVE, ICON_CLEAR, ICON_CLEAR, ICON_CLEAR, ICON_MIDI, ICON_DETUNE, ICON_NOISE, ICON_CUTOFF,
    ICON_RESO, ICON_DRIVE, ICON_ALGORITHM, ICON_RATIO, ICON_RATIO, ICON_RATIO, ICON_MOD, ICON_DECAY, ICON_FEEDBACK, ICON_CHIP, ICON_PULSE, ICON_BITS,
    ICON_VIBRATO, ICON_ARP, ICON_TONE, ICON_SAMPLE, ICON_LOOP, ICON_WAVE, ICON_SHAPE, ICON_ENV, ICON_MIX, ICON_SUB, ICON_FOLD, ICON_WAVE,
    ICON_DECAY, ICON_DRAWBAR, ICON_LEVEL, ICON_TONE, ICON_DECAY, ICON_ATTACK, ICON_VIBRATO, ICON_SAMPLE, ICON_GRAIN, ICON_RATIO, ICON_SWEEP, ICON_SCALE,
    ICON_NOISE, ICON_SAMPLE, ICON_ATTACK, ICON_VOICE, ICON_VOICE, ICON_SWEEP, ICON_TRANSPOSE, ICON_PULSE, ICON_NOISE, ICON_RESO, ICON_PROB, ICON_CUTOFF,
    ICON_KEYTRACK, ICON_SWEEP, ICON_MOD, ICON_RATIO, ICON_DECAY, ICON_ACCENT, ICON_PITCH, ICON_STEPS, ICON_ACCENT, ICON_ACCENT, ICON_DRUM, ICON_GATE,
    ICON_SLIDE, ICON_MIDI, ICON_MIX, ICON_STEPS,
};
#define ICON_MAP_N 136u
_Static_assert(sizeof(ICON_LABEL_OFF) / sizeof(ICON_LABEL_OFF[0]) == ICON_MAP_N,
               "one label offset per glyph");
_Static_assert(sizeof(ICON_GLYPH) / sizeof(ICON_GLYPH[0]) == ICON_MAP_N,
               "one glyph per label offset");


static uint32_t icon_for_label(const char *l)
{
    uint32_t i;
    if (!l || !l[0] || l[0] == '-')
        return ICON_NONE;
    for (i = 0; i < ICON_MAP_N; i++)
        if (str_eq(l, ICON_LABEL_BLOB + ICON_LABEL_OFF[i]))
            return ICON_GLYPH[i];
    return ICON_GENERIC;
}

/* WAVE / WAVE2 set to a shape: that shape's icon (value names of the engines and the LFO) */
static const icon_map_t WAVE_ICON[] = {
    {"SIN", ICON_W_SIN}, {"TRI", ICON_W_TRI}, {"SAW", ICON_W_SAW}, {"SQR", ICON_W_SQR},
    {"PLS", ICON_W_PLS}, {"PWM", ICON_W_PWM}, {"S&H", ICON_W_SH}, {"NOIS", ICON_NOISE},
    {"DSIN", ICON_W_DSIN}, {"SPLS", ICON_W_SPLS}, {"RSAW", ICON_W_RSAW}, {"RTRI", ICON_W_RTRI},
    {"RTRP", ICON_W_RTRP},
};

static uint32_t param_icon(const param_desc_t *d, int32_t v)
{
    uint32_t i;
    if (!d)
        return ICON_NONE;
    if (d->fmt == F_ENUM && d->names && v >= d->min && v <= d->max &&
        (str_eq(d->label, "WAVE") || str_eq(d->label, "WAVE2")))
        for (i = 0; i < sizeof(WAVE_ICON) / sizeof(WAVE_ICON[0]); i++)
            if (str_eq(d->names[v], WAVE_ICON[i].label))
                return WAVE_ICON[i].icon;
    if (d == &TP[P_LWAVE])
        return ICON_LFO_WAVE;                 /* "WAVE" is also the oscillator wave */
    if (d >= &GP[G_SLMODE] && d <= &GP[G_SLDEP])
        return ICON_X_SLICER;                   /* (FASE ADICIONAL 4) the SLICER's MODE, PAT, RATE and DEPTH: one
                                               * effect, one drawing -- before the division rule below, which used to
                                               * own its RATE and gave the page an arp's glyph */
    if (d == &TP[P_ARATE] || d == &GP[G_SLRATE] || d == &AP_BEAT)
        return ICON_DIVISION;                 /* arp / SLICER / AUTO PAN on the tempo: a note division, not Hz */
    if (d->names == N_NOISE_MODE)
        return ICON_NOISE;                    /* NOISE's MODE is the source; its CLK the register clock */
    if (d == &NOISE_CLK)
        return ICON_RATE;
    if (d == &GP[G_SLMODE])
        return ICON_SLICE;                    /* (0.6.24: "MODE" also the arp's and the glide's) */
    if (d == &TP[P_GLMODE])
        return ICON_GLIDE;
    /* (FASE ADICIONAL 4) THE SEVEN EFFECTS' OWN GLYPHS. AUTO PAN, the SLICER, M-WIDE and the LATCH had cards whose
     * icon was whatever their label happened to mean (DEPTH was the MOD glyph, MODE the ARP's, M-WIDE had none):
     * each one answers its own effect now, and the two the FX cards replace by TYPE (PHASER / FLANGER / SHIMMER)
     * are chosen in ui_graph.c's graph_fx, where the type is drawn. */
    if (d == &TP[P_APDEP] || d == &TP[P_APRATE])
        return ICON_X_AUTOPAN;

    if (d == &GP[G_MWIDTH])
        return ICON_X_MWIDE;
    return icon_for_label(d->label);
}

/* the spark steps a card's glyph is allowed this frame (FASE 8): 0 on a page that edits no bus, or while the bus
 * is silent -- draw_column folds it into the card's cache key, so a still page is still cached */
/* (FASE ADICIONAL 4) THE SEVEN EFFECT GLYPHS ARE ANIMATED BY THEIR PARAMETER. On the pages that edit AUTO PAN,
 * the SLICER, M-WIDE or the LATCH there is no bus of their own to read (icon_bus_pk answers -1), so the spark
 * walked nowhere and the glyph was flat. For these seven the step is the card's own gauge (0..1000, the value the
 * bar under it already shows): still when the knob is still -- the promise fxicons pins -- and one step further
 * along the glyph's foot for every seventh of it. */
static int32_t fx_own_icon(uint32_t id)
{
    return id == ICON_X_PHASER || id == ICON_X_FLANGER || id == ICON_X_SHIMMER || id == ICON_X_AUTOPAN ||
           id == ICON_X_SLICER || id == ICON_X_MWIDE || id == ICON_X_LATCH;
}
static uint32_t param_icon_spark(uint32_t id, int32_t ratio)
{
    if (fx_own_icon(id))
        return ratio > 0 ? 1u + (uint32_t)(clamp(ratio, 0, 1000) * 7 / 1000) : 0u;
    return icon_spark(icon_bus_pk());
}
static int32_t param_icon_bus(void) { return icon_bus_pk(); }

/* the MOD page: the icon of a source, of a destination (an engine parameter: its own) */
static uint32_t mod_src_icon(int32_t s)
{
    static const uint8_t I[MS_N] = {ICON_MOD, ICON_LFO_WAVE, ICON_ENV, ICON_ACCENT, ICON_KEYTRACK, ICON_PROB,
                                    ICON_MOD, ICON_MIDI, ICON_LEVEL, ICON_MIX, ICON_MIX, ICON_MIX, ICON_MIX, ICON_AUTO,
                                    ICON_PROB};   /* (M1..M4, STEP; 1.2.1-GW NOISE: RAND's) */
    return I[clamp(s, 0, MS_N - 1)];
}
static uint32_t mod_dst_icon(const track_t *t, int32_t d)
{
    static const uint8_t I[MD_E1] = {ICON_MOD, ICON_PITCH, ICON_CUTOFF, ICON_SHAPE, ICON_LEVEL, ICON_PAN, ICON_DIST,
                                     ICON_CHORUS, ICON_DELAY, ICON_REVERB, ICON_RATE, ICON_VIBRATO};
    uint32_t id;
    d = clamp(d, 0, MD_N - 1);
    if (d < MD_E1)
        return I[d];
    if (d == MD_RES)                                    /* (FASE 3) the part filter's resonance */
        return ICON_SHAPE;
    if (d >= MD_CLIP && d <= MD_PNCH)                   /* (the master's CLIP / PNCH) */
        return d == MD_CLIP ? ICON_DIST : ICON_LEVEL;
    /* (FASE 7) A DESTINATION PAST THE ENGINE'S EIGHT SLOTS IS NOT ONE. From MD_CLIP up to MD_ECRV sit the four
     * CHARACTER slots, RES, the envelope's three times, HARM, LSHP, GLIDE, STRUM and the attack's curve -- none of
     * them a P_E0..P_E7 edit parameter. Mapping them anyway as P_E0 + (d - MD_E1) asked track_desc for ids up to
     * P_E0 + 22, past the eight it answers, and its fallback returns &TP[id] out of bounds: a garbage descriptor
     * whose label is (const char *)-1, which icon_for_label then dereferenced. That is the render sweep's 139. */
    if ((uint32_t)(d - MD_E1) >= 8u)
        return ICON_GENERIC;
    id = P_E0 + (uint32_t)(d - MD_E1);
    return param_icon(track_desc(t, id), t->p[id]);
}

/* engine name (ENGINES[]->name) -> icon */
static uint32_t engine_icon(const char *name)
{
    static const icon_map_t M[] = {
        {"ANALOG", ICON_WAVE},
#if FELUCCA_FM4
        {"DIGITAL", ICON_ALGORITHM},
#endif
        {"PHASE", ICON_PHASE}, {"LOFI", ICON_BITS},
        {"SAMPLE", ICON_SAMPLE}, {"VOICE", ICON_MOUTH}, {"TRIO", ICON_TRIO}, {"WHEEL", ICON_DRAWBAR},
        {"SLICE", ICON_SLICE},
        {"GRAIN", ICON_GRAIN},
        {"PHYS", ICON_PHYS},
        {"DRUM", ICON_DRUM},
        {"NOISE", ICON_NOISE},
        {"FM6", ICON_MOD},                    /* (symbol_modular: six operators patched; a glyph of its own wanted) */
    };
    uint32_t i;
    for (i = 0; i < sizeof M / sizeof M[0]; i++)
        if (str_eq(name, M[i].label))
            return M[i].icon;
    return ICON_GENERIC;
}

/* MOTION: the knob and its trace; recording into it (REC armed on the selected track, playing): its REC form */
static uint32_t motion_icon(void) { return rec_on(TSEL) ? ICON_X_MOTION_REC : ICON_X_MOTION; }

/* the icon beside a page's title in the footer (the pages that have one of their own; else ICON_NONE) */
static uint32_t page_icon(const page_t *pg)
{
    switch (pg->graph) {
    case GR_TRK: return ICON_X_MIXER;         /* MIXER (GLO): vertical faders */
    case GR_PATS: return ICON_X_PATTERN;      /* SEQ > PHRASES: the pattern loader */
    case GR_SONG: return ICON_X_SONG;         /* SONG: the disc */
    case GR_CHANCE: return ICON_PROB;         /* CHANCE: the die */
    case GR_COMP: return ICON_ARP;            /* (0.6.39) COMP: the step components */
    case GR_MUTATE: return ICON_PROB;         /* (0.6.43) MUTATE */
    case GR_FUGUE: return ICON_X_PATTERN;     /* (0.6.52) FUGUE */
    case GR_SHAPE: return ICON_X_REPEAT;      /* (0.6.85) STRETCH */
    case GR_MORPH: return ICON_LFO_WAVE;
    case GR_DXIMG: return ICON_MIX;      /* (0.6.45) MORPH */
    case GR_MOTION: return motion_icon();
    case GR_EVENTS: return ICON_X_MOTION;     /* AUTO LIST */
    default: return ICON_NONE;
    }
}

#else
static uint32_t icon_for_label(const char *l) { (void)l; return ICON_NONE; }
static uint32_t param_icon(const param_desc_t *d, int32_t v) { (void)d; (void)v; return ICON_NONE; }
static uint32_t param_icon_spark(uint32_t id, int32_t ratio) { (void)id; (void)ratio; return 0; }
static int32_t param_icon_bus(void) { return -1; }
static uint32_t engine_icon(const char *name) { (void)name; return ICON_NONE; }
static uint32_t mod_src_icon(int32_t s) { (void)s; return ICON_NONE; }
static uint32_t mod_dst_icon(const track_t *t, int32_t d) { (void)t; (void)d; return ICON_NONE; }
static uint32_t motion_icon(void) { return ICON_NONE; }
static uint32_t page_icon(const page_t *pg) { (void)pg; return ICON_NONE; }
#endif
