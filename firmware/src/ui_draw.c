/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI drawing: the header, the four knob cards, the footer (steps + engine / preset / page)
 * and the frame; the panel between the cards and the footer is ui_graph.c. The layout:
 * flat SURF cards and panels on BG,
 * rounded corners, no rules (MENU > STYLE LINE: no SURF, 1 px rules between the areas instead: draw_rules), colours from the theme tokens only (gfx.c T_*). Type: S (12 px) labels,
 * M (15 px) values and the header, L (18 px) big numerals, all Space Grotesk (OFL) with no 3D relief;
 * the JIANT palette's boxes square with HUD corners, gfx.c cv_rrect). A card value too wide for M is set in S;
 * free text (names, messages) is ellipsised at its size. */
/* (FASE 3) The card's ramp is not drawn here any more: cv_rrect paints it on every T_SURF plate (gfx.c
 * cv_plate_ground / cv_plate_cut_ground), row by row and inside the plate's own corner, so a card, a module and
 * a list row share one ramp instead of three. The three broad bands that used to live here would now sit on top
 * of it and put back the steps this replaced. */
static __attribute__((noinline)) void draw_menu(void);
static int name_on(void);                              /* NAME (ui_name.c) */
static uint64_t lock_held(void);                       /* parameter locks: the steps held on STEP (ui_input.c) */
static void name_draw(void);

/* --------------------------------------------------------- drawing --- */
#define COL_W CARD_W                                  /* a card: 57 x 44 at x 3 + 59 c, y 28 */
#define COL_H CARD_H
#define HEAD_CY ((H_HEAD + 1) / 2)                 /* the strip's centre row; H_HEAD 17 -> 9 */

static int32_t batt_level(void)                         /* thresholds 531 / 561 / 591 on ADC ch3 */
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
/* (v3.4.14) THE BATTERY'S FOUR STATES, AND ONE ICON FOR ALL OF THEM. It used to answer 0..3 for the level and 4
 * for external power, so "charging" was a value the drawing had to special-case and "full" was just the third
 * cell lit: a unit on a USB host and a unit with a charged cell differed only by a bolt, and a unit at three
 * cells looked like one at two cells plus a gap. The states are named now, the level stays its own question
 * (batt_level, the three ADC thresholds 531 / 561 / 591 untouched), and the drawing below gives each one a
 * different shape so that they are still four icons in GREY and MONO, where colour says nothing.
 * (FASE 3) BATT_USB, NOT "CHARGING": the firmware only knows that a USB host is configured and not suspended
 * (usb.config && !usb.suspended). There is no charge-current or charge-status signal in the hardware data this
 * tree reads, so the bolt means "USB host connected" and does not claim that the cell is charging. */
#define BATT_LOW 0                                    /* empty: the frame is the warning */
#define BATT_NORMAL 1                                  /* one or two cells, from the ramp's cold end */
#define BATT_FULL 2                                    /* three cells and the tip filled with the ramp's hot end */
#define BATT_USB 3                                     /* a USB host: the frame is the accent, the bolt is drawn */
static int32_t batt_state(void)
{
    int32_t lvl;
    if (usb.config && !usb.suspended)
        return BATT_USB;
    lvl = batt_level();
    return lvl == 0 ? BATT_LOW : lvl == 3 ? BATT_FULL : BATT_NORMAL;
}

/* REC: filled, the selected track armed; outlined, another track armed */
/* REC: filled, the selected track armed; outlined, another track armed. (FASE 5) Arming flashes the mark in
 * the accent for ten frames: the state change is visible at the moment it happens, without a timer. */
static uint32_t rec_anim_age = 99u;
static uint32_t anim_age(uint32_t *was, uint32_t *t0, uint32_t now)
{
    if (*was == 0xFFFFFFFFu || ui.frame < 2u || ui.frame < *t0) { *was = now; *t0 = ui.frame - 10u; }   /* first draw or power-on: no sweep */
    else if (now != *was) { *was = now; *t0 = ui.frame; }
    return ui.frame - *t0;
}
static void draw_rec_mark(int32_t x, uint16_t bg)   /* (v3.4.25) no noinline: two callers, one branch */
{
    if (song.rec) {
        uint16_t c = rec_anim_age < 10u && (rec_anim_age & 2u) ? T_ACCENT : T_REC;
        cv_icon_mid(x, HEAD_CY, 16, (song.rec >> song.sel) & 1u ? ICON_X_REC : ICON_X_REC_O, c, bg);
    }
}

/* (v1.12.2) batt_icon() LIVES HERE NO MORE. It mapped the level to the Fukiai battery glyph; the drawn battery
 * (draw_battery) replaced it in v1.10.0 and the mapper stayed behind with no caller: dead code, and the only place
 * left that still named the glyphs the header no longer draws. */
/* (JIANT 0.5) the load: how much of the audio's time the sound takes now (audio.c song.cpu_q8, averaged), as five
 * segments stacked left of the battery, lit from the bottom, cold to hot (JIANT; other palettes MID); 0..5 */
static uint32_t head_load(void)
{
    uint32_t l = (song.cpu_q8 * 5u + 128u) >> 8;
    return song.cpu_q8 && !l ? 1u : l > 5u ? 5u : l;
}
static __attribute__((noinline)) void draw_load(int32_t x)
{
    uint32_t k, n = head_load();
    for (k = 0; k < 5u; k++) {
        /* (FASE 4) the load's five cells carry Solar Heat as a ramp in every palette, not only in the ones with
         * the chamfer: a flat T_MID row read as five identical dots and hid how much of the block was used. */
        uint16_t c = k < n ? heat_col(30 + (int32_t)k * 50) : T_RAISE;
        /* (1.0) the five cells are 14 rows and sit centred in the bar: hung off its foot they lost their top
         * cells as soon as the header shrank to 16 (ui_test: every element's ink centred on the bar's middle) */
        cv_rect(x, HEAD_CY - 7 + (4 - (int32_t)k) * 3, 3, 2, c);
    }
}
static void draw_battery(int32_t bx)
{
    int32_t st = batt_state(), y = (H_HEAD - 13) / 2, k;
    /* BAJA and CARGANDO wear the accent: the strip's way of saying that something is not as it should be (the
     * REC mark does the same). NORMAL and COMPLETA keep the theme's ink, so a healthy cell reads as part of the
     * bar and only the cells say how much is in it. */
    uint16_t ink = st == BATT_LOW || st == BATT_USB ? T_ACCENT : T_THEME;
    int32_t lit = st == BATT_NORMAL ? batt_level() : st == BATT_FULL ? 3 : 0;
    /* (2.0) DRAWN, NOT A GLYPH; (v3.4.14) FOUR SHAPES. The body is 20 x 13 with the corner pixels cut (the cards'
     * chamfer, one pixel instead of six) and a 2 px tip, centred on HEAD_CY like every other element of the bar.
     * Inside it, each state has its own mark:
     *   BAJA      no cell lit: an empty frame in the accent
     *   NORMAL    one or two cells, the ramp asked for at 50 and 70
     *   COMPLETA  three cells, and the tip itself filled with the ramp's hot end -- a full cell reads as full
     *             even in MONO, where the three cells are white on black and only the tip can carry the news
     *   USB       the bolt: a 9-row zigzag from the top right to the bottom left, 3 px wide with the kink
     *             reaching right, in the ramp's gold: the diagonal and the zigzag are what the eye reads
     * The bolt is a shape and not a punched notch: the cells are simply not drawn under it, so nothing is cut. */
    /* (v3.4.26) THE BODY AND ITS INSIDE, TWO CALLS. The frame was drawn edge by edge, five calls, to leave the four
     * corner pixels unpainted. A filled 20 x 13 body and its 18 x 11 inside give the same frame in two, and the
     * only pixels that differ are those four corners, which now carry the ink instead of the bar's background --
     * a 1 px bezel. In `ui (the rest)` three call setups are the cheaper side of that trade. */
    cv_rect(bx, y, 20, 13, ink);                        /* the body, its corners included */
    cv_rect(bx + 1, y + 1, 18, 11, T_BG);               /* its inside, so the body reads as a frame */
    /* (FASE 5) THE CELL IS AN OBJECT: a lit top edge and a shaded foot on the frame. The four states keep
     * their shapes (empty, cells, full tip, bolt); LOW adds a bar that reads in GREY and MONO too. */
    cv_bevel(bx + 1, y, 18, 13, ux_mix(ink, T_TEXT, 42), ux_mix(ink, T_BG, 55));
    if (st == BATT_USB) {
        uint16_t b = heat_col(170);                     /* a real zigzag bolt, one run per row: it reads as a
                                                         * lightning mark, not as three square blocks */
        cv_rect(bx + 11, y + 2, 3, 1, b);
        cv_rect(bx + 10, y + 3, 3, 1, b);
        cv_rect(bx + 9,  y + 4, 3, 1, b);
        cv_rect(bx + 8,  y + 5, 6, 1, b);               /* the kink reaches right */
        cv_rect(bx + 9,  y + 6, 4, 1, b);
        cv_rect(bx + 8,  y + 7, 3, 1, b);
        cv_rect(bx + 7,  y + 8, 3, 1, b);
        cv_rect(bx + 6,  y + 9, 3, 1, b);
        cv_rect(bx + 6,  y + 10, 2, 1, b);              /* the lower point */
    } else if (st == BATT_LOW) {
        cv_rect(bx + 9, y + 3, 2, 8, T_ACCENT);         /* empty frame and a warning bar */
    } else {
        /* (a neutral ramp runs from the page to the ink, so its cold end is nearly the page: on GREY and MONO the
         * cells are asked for in its upper half, where they read, and the count of cells says the level either
         * way -- the ramp is the same one, only this call's place on it differs) */
        for (k = 0; k < lit; k++)
            cv_rect(bx + 2 + k * 6, y + 3, 5, 7, heat_col(50 + (int32_t)k * 20));
    }
    cv_rect(bx + 20, y + 4, 2, 5, st == BATT_FULL ? heat_col(230) : ink);   /* the tip */
}

/* ---------------------------------------------------- rolling digits --- */
/* A number that changes rolls its changed digits like a slot machine; only the drawing: the value, the gauge,
 * the hot colour and the sound change at once. Up: the old digit leaves upward and the new one comes from below;
 * down: the reverse. ROLL_FRAMES UI frames (ui.frame, ~135 ms) on an integer ease-out (ROLL_EASE: cubic, over
 * half-way in a quarter of the time, no overshoot); the ones digit first, each place one frame later, all ending
 * together on a frame equal to the static render. Clipped to the value strip, which alone is redrawn while it
 * rolls (a card: rows ROLL_Y.., the header: the BPM's columns). Characters other than digits never roll.
 * A change during a roll retargets it: it restarts from the value it was going to. Shown at once (no roll):
 * a change within ROLL_SNAP frames of the last one (a fast turn reads better as plain numbers), another
 * shape (length, sign, a non-digit, a name or an enum, a value set in S), another label or unit, a track /
 * engine / palette change (ui.roll[].sig), ui.force (a page change), a card's first draw; MENU > ANIM OFF (#46). */
#define ROLL_FRAMES 9u
#define ROLL_SNAP 3u                                    /* frames (~45 ms) */
#define ROLL_BPM 4u                                     /* ui.roll[]: the four cards, then the header BPM */
#define ROLL_Y 20                                       /* a card's value strip: rows 20..36, its figures (23..33) in the middle, */
#define ROLL_H 17                                       /* the label (MONO's chip: to row 17) above it, the gauge (42) below */
#define UNIT_GAP 2                                      /* (QG-1 stage 3) the value and its unit in a card: 2 px between them
                                                         * (3 made "111" + "/133" one pixel too wide for the 57 px card, and the
                                                         * value was ellipsised: a lint finding, not a layout) */
static const uint8_t ROLL_EASE[17] = {0, 45, 84, 118, 147, 172, 193, 210, 223, 234, 242, 247, 251, 253, 254, 255, 255};

static int roll_digit(char c) { return c >= '0' && c <= '9'; }
/* +1 / -1: b rolls in from a (same length, digits where a has digits, the rest equal and one of + - .),
 * the sign of b - a; 0: b is shown at once */
static int roll_dir(const char *a, const char *b)
{
    uint32_t i;
    int d = 0, neg = 0;
    for (i = 0; a[i] || b[i]; i++) {
        if (i + 1u >= sizeof ui.roll[0].from || roll_digit(a[i]) != roll_digit(b[i]))
            return 0;
        if (!roll_digit(a[i]) && (a[i] != b[i] || (a[i] != '-' && a[i] != '+' && a[i] != '.')))
            return 0;
        neg |= a[i] == '-';
        if (!d && a[i] != b[i])
            d = b[i] > a[i] ? 1 : -1;
    }
    return neg ? -d : d;
}
/* field k now shows b instead of a: roll (a retarget mid-roll), or snap */
static void roll_note(uint32_t k, const char *a, const char *b, int snap)
{
    uint32_t el = (uint8_t)(ui.frame - ui.roll[k].t0);
    int d = roll_dir(a, b);
    ui.roll[k].t0 = (uint8_t)ui.frame;
    ui.roll[k].from[0] = 0;
    if (snap || !d || el < ROLL_SNAP || ANIM_SNAP())
        return;
    str_cpy(ui.roll[k].from, a, sizeof ui.roll[k].from);
    ui.roll[k].dir = (int8_t)d;
}
/* s (M) at x, y with field k's roll: each character at its pen in s (the digits are tabular and never kerned,
 * so the old value has the same pens); a rolling digit has moved o of the strip's h rows (ROLL_EASE, one frame
 * later per place from the right), clipped to the strip. The roll's last frame clears it: the static text. */
static int32_t roll_text(uint32_t k, int32_t x, int32_t y, const char *s, uint16_t fg)
{
    const aafont_t *f = &AF_M;
    uint32_t e = (uint8_t)(ui.frame - ui.roll[k].t0) + 1u, i, p = 0;
    const char *a = ui.roll[k].from;
    int32_t cy = k < ROLL_BPM ? ROLL_Y : 0, h = k < ROLL_BPM ? ROLL_H : H_HEAD;
    uint16_t bg = k < ROLL_BPM ? T_SURF : T_BG;
    char t[8], ch[2] = {0, 0};
    if (e >= ROLL_FRAMES)
        ui.roll[k].from[0] = 0;
    if (!a[0])
        return cv_text_on(x, y, f, s, fg, bg);
    str_cpy(t, s, sizeof t);
    for (i = 0; s[i]; i++)
        p += (uint32_t)roll_digit(s[i]);
    cv_cy0 = (int16_t)(cy + cv_oy);                     /* the strip (the static characters lie inside it) */
    cv_cy1 = (int16_t)(cy + cv_oy + h);
    cv_scroll = 1;                                      /* (the lint: rolling digits are cut on purpose) */
    for (i = 0; s[i]; i++) {
        int32_t px, ny = y;
        t[i] = 0;
        px = x + text_w(f, t);                          /* (its pen: no digit kerns) */
        t[i] = s[i];
        p -= (uint32_t)roll_digit(s[i]);
        if (s[i] != a[i]) {                             /* p: the places right of it */
            int32_t o = 0, dir = ui.roll[k].dir;
            if (e > p)                                  /* (e < ROLL_FRAMES: the LUT index stays in 1..16) */
                o = (int32_t)((ROLL_EASE[((e - p) * 32u / (ROLL_FRAMES - p) + 1u) >> 1] * (uint32_t)h + 128u) >> 8);
            ch[0] = a[i];
            cv_text_on(px, y - dir * o, f, ch, fg, bg);
            ny = y + dir * (h - o);
        }
        ch[0] = s[i];
        cv_text_on(px, ny, f, ch, fg, bg);
    }
    cv_cy0 = 0;
    cv_cy1 = (int16_t)cv_h;
    cv_scroll = 0;
    return x + text_w(f, s);
}

/* the header (y 0..24), three calm slots (1.2):
 *   left    the selected track's cushion (ink 4..20), the REC mark attached (filled: it is armed; outlined: another)
 *   centre  the play state (stop, play, the song's disc), the metronome and the BPM, its ink centred on x 120 (BPM
 *           LOCK ON: a lock right of it). The metronome swings on the click's beats (seq.c click_beat_now): mirrored
 *           on the bar's 2nd and 4th, the accent's on its 1st; stopped, still and MID
 *   right   the octave, or the song row while a song plays (ending at 208), and the battery (ink 216..236; its bolt
 *           says USB power: no separate USB icon)
 * (3.9) A MESSAGE NO LONGER MOVES THE BAR. It used to replace the centre (play state, metronome, BPM) and the
 * octave, so every preset load -- and any note that raised a hint -- shifted the whole top row for a second or
 * two while the player watched it: the header is a fixed instrument panel now. The centre is always drawn where
 * it is, and a message or a layer's label goes to its right, over the right slot (up to 236), ellipsised. Every element's ink centred on the strip's middle (HEAD_CY; ui_test.c
 * test_head_centres): icons by cv_icon_mid, text by its capitals' band (CAP_IN; the odd row left over above it, as
 * everywhere): M (BPM, the song row, the octave: capitals rows 6..16) from y 2, S (a message, OCT: rows 7..15) from y 4 */
#define HEAD_SY CAP_IN(S, H_HEAD)
#define HEAD_MY CAP_IN(M, H_HEAD)
#define HEAD_TRK_X 4                                   /* the track cushion's cell */
#define HEAD_REC_X 20                                  /* the REC mark's cell (ink 23..33) */
#define HEAD_BAT_X 214                                 /* the battery's cell */
/* (3.9) the audio's load, five 3 x 2 blocks: it used to sit between the octave and the battery, in the one strip
 * a message now needs, so the two could not both be drawn. It lives with the REC mark in the left slot instead,
 * where it is a status ornament like it, and the right slot is the message's or the octave's. */
#define HEAD_LOAD_X 37
#define HEAD_GRP_R 208                                 /* the octave / song row ends here */
#define HEAD_MSG_W 158                                 /* a message centred on x 120: 41..199 */
#define HEAD_GAP 4                                     /* ink to ink: the metronome -> the BPM -> the lock */
#define HEAD_PLAY_GAP 6                                /* the play state -> the metronome */
/* the header's centre: the pen of the BPM, its ink, the metronome's ink (x0 .. x1), the BPM's rolling strip (sx0 ..
 * sx1: between the metronome's cell, either way round, and the lock's). Placed by as many 0s as the BPM has digits
 * (tabular figures: the same advance), so nothing moves while the tempo changes, only with a digit more or less; the
 * BPM's ink then sits within a pixel or so of x 120 */
typedef struct { int32_t bx, b[4], mx0, mx1, sx0, sx1; } head_geo_t;
static void head_geo(head_geo_t *g, const char *bpm)
{
    int32_t ib[4], lb[4], c = 16;
    uint32_t sz = 16;
    char z[8] = "0000000";
    z[str_len(bpm) < 7u ? str_len(bpm) : 7u] = 0;
    g->bx = ink_in(&AF_M, z, 240);
    text_ink(&AF_M, z, g->b);
    icon_ink(16, ICON_TEMPO, ib);
    if (icon_cell(&sz, ICON_TEMPO) >= 0)
        c = (int32_t)sz;
    g->mx1 = g->bx + g->b[0] - HEAD_GAP;
    g->mx0 = g->mx1 - (ib[2] - ib[0]);
    g->sx0 = g->mx1 + (ib[0] > c - ib[2] ? ib[0] : c - ib[2]);
    icon_ink(16, ICON_X_LOCK, lb);
    g->sx1 = g->bx + g->b[2] + HEAD_GAP - lb[0];
}
/* the metronome with its ink at x0 (beat: click_beat_now; the 2nd and 4th mirrored, the same ink box; the 1st the
 * accent's). Mirrored by cv_flip: the cell's alpha drawn right to left, no second glyph */
static void head_metro(int32_t x0, int32_t beat)
{
    int32_t ib[4], c = 16;
    uint32_t sz = 16;
    icon_ink(16, ICON_TEMPO, ib);
    if (icon_cell(&sz, ICON_TEMPO) >= 0)
        c = (int32_t)sz;
    cv_flip = (uint8_t)(beat > 0 && (beat & 1));
    cv_icon_mid(x0 - (cv_flip ? c - ib[2] : ib[0]), HEAD_CY, 16, ICON_TEMPO, beat == 0 ? T_ACCENT : T_MID, T_BG);
    cv_flip = 0;
}
/* the width cv_free_hint(x, .., s, .., maxw) draws (its word, keycap and the ellipsised rest) */
static int32_t head_hint_w(const char *s, int32_t maxw)
{
    uint32_t n, i;
    int32_t id = hint_tag(s, &i, &n), w = 0;      /* (v3.4.26) the read cv_free_hint also makes */
    char b[48];
    if (id >= 0 && i) {
        char wd[8] = {0};
        uint32_t j;
        for (j = 0; j < i; j++)
            wd[j] = s[j];
        w = text_w(&AF_S, wd) + KH_GAP;
        s += i + 1u;
    }
    if (id >= 0 && kc_w((uint32_t)id) + KH_GAP < maxw - w) {
        w += kc_w((uint32_t)id) + KH_GAP;
        s += n;
        while (*s == ' ')
            s++;
        if (!*s)
            return w - KH_GAP;
    }
    text_fit(b, sizeof b, s, &AF_S, maxw - w);
    return w + text_w(&AF_S, b);
}
/* a message / a layer's label at x, or centred on x 120 (x < 0), at most maxw px with its
 * icon (ui.c MSG_NOFILE: the accent's) */
static int32_t head_msg(int32_t x, int32_t maxw)     /* (3.9) the right end of its ink */
{
    const char *m = ui.msg_t ? ui.msg : layer_head();
    int icon = m[0] == MSG_NOFILE[0];
    int32_t lw = 0, iw = icon ? 16 + KH_GAP : 0;
    if (x < 0)
        x = 120 - HALF_UP(iw + head_hint_w(m + icon, maxw - lw - iw) + lw);
    if (icon)
        x += cv_icon_mid(x, HEAD_CY, 16, ICON_X_NOFILE, T_ACCENT, T_BG) + KH_GAP;
    return cv_free_hint(x, HEAD_SY, m + icon, T_TEXT, T_BG, maxw - lw - iw);   /* (may start with a keycap) */
}
/* the octave, or the song row while a song plays, its right end at HEAD_GRP_R */
static void head_group(void)
{
    char b[8];
    int32_t x;
    if (chain.running) {
        fmt_int(b, (int32_t)chain.row + 1);
        x = HEAD_GRP_R - (16 + 4 + text_w(&AF_M, b));
        x += cv_icon_mid(x, HEAD_CY, 16, ICON_X_SONG, T_MID, T_BG);   /* SONG: the disc */
    } else {
        str_kv(b, sizeof b, song.octave > 0 ? "+" : "", song.octave);
        x = HEAD_GRP_R - (text_w(&AF_S, "OCT") + 4 + text_w(&AF_M, b));
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_SY, &AF_S, "OCT", T_MID);
    }
    GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
    cv_text(x + 4, HEAD_MY, &AF_M, b, T_THEME);
}
/* (FASE 5/9) THE ENGINE'S HEADER MARK IS GONE. It sat at x 44..59, left of the play state: a second engine glyph
 * five pixels from the footer's own mark and its name, so on EDIT it repeated what the bottom strip already says.
 * The play/stop state, the metronome, the BPM and the load cells stay exactly where they were. */
static __attribute__((noinline)) void draw_head(void)
{
    static int16_t metro_x = -1;                       /* the metronome's ink as drawn (-1: hidden), its beat */
    static int8_t metro_beat;
    static uint8_t load_drawn = 0xFFu;                 /* (F4, #106) the five load cells as painted */
    char b[16];
    head_geo_t g;
    int32_t beat = -1;                                 /* the metronome stands still (its swing removed in 1.1.5) */
    uint32_t rec = (song.rec >> song.sel) & 1u ? 2u : song.rec != 0u;   /* 2 the selected track armed, 1 another */
    static uint32_t rec_bits_was = 0xFFFFFFFFu, rec_t0;
    rec_anim_age = anim_age(&rec_bits_was, &rec_t0, song.rec);

    uint32_t sig = (uint32_t)song.playing * 3u + rec * 5u + (uint32_t)(song.octave + 8) * 11u + song.sel * 13131u +
                   (ui.msg_t ? str_hash(7u, ui.msg) : ui.layer * 7919u) + (uint32_t)song.g[G_BPM] * 101u + (ui.bpm_t != 0) * 31u +
                   (uint32_t)seq_counting() * 7u + (ui_prefs & PREF_BPM_LOCK) * 4099u +
                   (uint32_t)batt_state() * 7777u + (chain.running ? (chain.row + 1u) * 104729u : 0u) +
                   (rec_anim_age < 10u ? (rec_anim_age + 1u) * 2000003u : 0u);
    /* (F4, #106) THE LOAD IS NOT IN THIS STAMP. song.cpu_q8 is an average that jitters around a value, and each
     * step of its five cells re-blitted the whole 240 x 16 header -- a band of the screen rewritten while
     * nothing on it had changed, which is the flicker the report names at the top of HOME's screens. The five
     * cells are 5 x 16 px and are redrawn on their own, as the metronome's cell already is. */
    int msg = ui.msg_t || ui.layer;
    int32_t mend = 0;          /* (3.9) where a message's ink ends: the battery keeps its cell while it fits */
    int centre = 1;             /* (3.9) always: nothing a preset load does may move the header's elements */
    if (song.g[G_BPM] != ui.roll_bpm) {
        char a[8];
        fmt_int(a, ui.roll_bpm);
        fmt_int(b, song.g[G_BPM]);
        roll_note(ROLL_BPM, a, b, ui.force);
        ui.roll_bpm = song.g[G_BPM];
    } else if (ui.force) {
        ui.roll[ROLL_BPM].from[0] = 0;
    }
    if (!centre)
        ui.roll[ROLL_BPM].from[0] = 0;                  /* (0.6.29) a message over it: no roll left to finish later */
    fmt_int(b, song.g[G_BPM]);
    head_geo(&g, b);
    if (!ui.force && sig == ui.head_sig) {
        if (ui.roll[ROLL_BPM].from[0] && centre) {     /* rolling: the BPM's strip only */
            cv_begin((uint32_t)(g.sx1 - g.sx0), H_HEAD, T_BG);
            /* (v3.5.7) the band's top is the background here too, as in the painted-from-zero path below */
            cv_rect(0, H_HEAD - 1, g.sx1 - g.sx0, 1, ux_mix(T_BG, T_SURF, 72));
            roll_text(ROLL_BPM, g.bx - g.sx0, HEAD_MY, b, ui.bpm_t ? T_ACCENT : T_THEME);
            cv_blit((uint32_t)g.sx0, Y_HEAD);
        }
        if ((uint8_t)head_load() != load_drawn) {      /* (F4, #106) the load's five cells, nothing else */
            load_drawn = (uint8_t)head_load();
            cv_begin(3, 14, T_BG);                     /* exactly the cells: rows 2..15, x 37..39 */
            cv_oy = -2;
            draw_load(0);
            cv_oy = 0;
            cv_blit(HEAD_LOAD_X, Y_HEAD + 2);
        }
        if (metro_x >= 0 && beat != metro_beat) {      /* a beat: the metronome's cell only (either way round) */
            int32_t cx = g.mx0 - (g.sx0 - g.mx1);
            metro_beat = (int8_t)beat;
            cv_begin((uint32_t)(g.sx0 - cx), H_HEAD, T_BG);
            cv_rect(0, H_HEAD - 1, g.sx0 - cx, 1, ux_mix(T_BG, T_SURF, 72));
            head_metro(g.mx0 - cx, beat);
            cv_blit((uint32_t)cx, Y_HEAD);
        }
        return;
    }
    ui.head_sig = sig;
    metro_x = -1;
    load_drawn = (uint8_t)head_load();                 /* (F4, #106) the whole band is about to be painted */
    cv_begin(240, H_HEAD, T_BG);
    /* (v3.5.7) NO LIP ON ROW 0, IN ANY PATH. Row 0 carried a 240 px line in the theme colour (rgb 0,60,65 on
     * QUANTUM against a 0,4,8 background) and the owner reads it as a rule hanging above the BPM, the REC mark
     * and the track number. The band's own background is its first row now; the shaded foot at row H_HEAD-1
     * stays. v3.4.67 tried this and failed `roll: header BPM 120 -> 121...` because it changed only this path:
     * the rolling strip and the metronome are repainted in their own cells, so those cells still carried the
     * lip and the incremental frame disagreed with the static render at row 0. Every path paints the same
     * rows now, which is the whole of the fix. */
    cv_rect(0, H_HEAD - 1, 240, 1, ux_mix(T_BG, T_SURF, 72));   /* the shaded foot */
    cv_icon_mid(HEAD_TRK_X, HEAD_CY, 16, trk_icon(song.sel, 1), T_ACCENT, T_BG);
    draw_rec_mark(HEAD_REC_X, T_BG);
    if (centre) {
        int32_t ib[4], lx = g.bx + g.b[2];             /* lx: the right end of the BPM (and its lock) */
        uint32_t id = song.playing ? (chain.running ? ICON_X_SONG : ICON_X_PLAY) : seq_counting() ? ICON_X_PLAY : ICON_X_STOP;
        icon_ink(16, id, ib);                          /* the play state: the song's disc, play (counting in: the
                                                        * accent's, about to play), stop */
        cv_icon_mid(g.mx0 - HEAD_PLAY_GAP - ib[2], HEAD_CY, 16, id,
                    song.playing ? T_THEME : seq_counting() ? T_ACCENT : T_MID, T_BG);
        head_metro(g.mx0, beat);
        metro_x = (int16_t)g.mx0;
        metro_beat = (int8_t)beat;
        if (!ui.roll[ROLL_BPM].from[0])
            GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        roll_text(ROLL_BPM, g.bx, HEAD_MY, b, ui.bpm_t ? T_ACCENT : T_THEME);
        if (ui_prefs & PREF_BPM_LOCK) {                /* BPM LOCK ON (#58): the lock right of the BPM */
            icon_ink(16, ICON_X_LOCK, ib);
            /* the lock's 12 px cell already starts at its left ink edge here (the shared ink
             * table's x0 is not its cell margin): keeping the cell at lx + HEAD_GAP leaves
             * two clear columns after the BPM's last ink and shadow, so the header reader
             * sees the BPM and the lock as separate elements */
            cv_icon_mid(lx + HEAD_GAP, HEAD_CY, 16, ICON_X_LOCK, T_MID, T_BG);
            lx += HEAD_GAP + ib[2] - ib[0];
        }
        if (msg) {                                     /* (3.9) right of the BPM: the centre -- play state,
                                                        * metronome, BPM and lock -- stays exactly where it is, and
                                                        * the message takes the right slot it used to take (the
                                                        * battery and the load meter step aside for it, as before) */
            int32_t x = lx + 9 > 142 ? lx + 9 : 142;
            mend = head_msg(x, 236 - x);
        }
    } else {
        (void)head_msg(-1, HEAD_MSG_W);
    }
    if (!msg && (chain.running || song.octave))
        head_group();
    draw_load(HEAD_LOAD_X);                            /* (3.9) its own cell, out of the message's way */
    if (!msg || mend < HEAD_BAT_X - 8)                 /* a message owns the right slot as far as its ink reaches;
                                                        * the centre -- play state, metronome, BPM -- never moves */
        draw_battery(HEAD_BAT_X);
    cv_blit(0, Y_HEAD);
}
/* LINE: 1 px dividers in the BG gaps between the strips, not around them: under the header, above and
 * below the panel, and between the four columns over rows y .. y + h (the cards; the mixer's strips too) */
#define RULE_X0 CARD_X(0)
#define RULE_W (CARD_X(3) + CARD_W - CARD_X(0))
static void lcd_rule(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    lcd_fill(x, y, w, h, T_RULE);
    GFX_HOOK_RULE(x, y, w, h);
}
static __attribute__((noinline)) void draw_rules(uint32_t y, uint32_t h)
{
    uint32_t i;
    if (y == Y_LABEL) {                                 /* (LARGE: the geometry of the page, ui.c card_h) */
        lcd_rule(RULE_X0, (H_HEAD + Y_LABEL) / 2, RULE_W, 1);
        lcd_rule(RULE_X0, (Y_LABEL + card_h() + graph_y()) / 2, RULE_W, 1);
        lcd_rule(RULE_X0, (graph_y() + graph_h() + Y_FOOT) / 2, RULE_W, 1);
    }
    for (i = 0; i < 3u; i++)
        lcd_rule((uint32_t)(CARD_X(i) + CARD_W), y, 1, h);
}
/* full redraw: the strips (header, cards, panel, footer) cover the rest; only the BG between them is filled */
/* (v3.4.13) THE BODY'S GROUND AROUND THE STRIPS: the same rows of the same ramp the panel's canvas continues
 * (gfx.c ground_col), so the gaps draw_frame() fills are the gradient and not a flat colour that cuts it. One fill
 * per run of equal colour, so the SPI pays for the rows, not for the function. */
static void ground_rows(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint32_t k;
    for (k = 0; k < h; k++)                          /* a row at a time: one colour each, from the one place */
        lcd_fill(x, y + k, w, 1u, ground_col((int32_t)(y + k) - (int32_t)Y_LABEL,
                                             (int32_t)Y_FOOT - (int32_t)Y_LABEL));
}
static __attribute__((noinline)) void draw_frame(void)
{
    uint32_t i, ch = card_h(), gy = graph_y(), gh = graph_h();   /* (MENU > LARGE: tall cards, a strip) */
    lcd_fill(0, H_HEAD, 240, Y_LABEL - H_HEAD, T_BG);            /* the gap under the header is not body */
    ground_rows(0, Y_LABEL + ch, 240, gy - Y_LABEL - ch);
    ground_rows(0, gy + gh, 240, Y_FOOT - gy - gh);
    /* (2026-12-13) THE CARD ROW'S GAPS, NOT THE CARDS. v3.4.13 made this one 240-wide fill of the whole card
     * band -- the left margin and the four gaps were three fills before -- and draw_frame() runs on every forced
     * frame: the four cards were painted, erased to the ground and painted again in the same frame. On the panel
     * that is a flash of the whole row (tests/ui_flicker_test.c: 12 675 px written twice at every detent on the
     * preset browser, 240 x 56). The cards are opaque plates and cover their own rectangle; only the margin and
     * the gaps around them take the ground, which is what the ramp was added for. */
    {   /* (2026-12-13) five fills, not one 240-wide: the left margin, the three gaps and the right margin.
         * A table, not arithmetic: the modules' caps are counted in bytes and this must cost no more than the
         * single fill it replaces (the ui module was 6 B over its cap with the closed form). */
        static const uint8_t gx[5] = {0, CARD_X(0) + CARD_W, CARD_X(1) + CARD_W, CARD_X(2) + CARD_W, CARD_X(3) + CARD_W};
        static const uint8_t gw[5] = {CARD_X(0), 2, 2, 2, 3};
        for (i = 0; i < 5u; i++)
            ground_rows(gx[i], Y_LABEL, gw[i], ch);
    }
    if (ux.style && !ui.home_viz && !(ui.home && ui.home_view >= HV_OVERVIEW))   /* LINE: the dividers in the
                                                         * gaps. None while the full-screen visualizer is up, nor on
                                                         * HOME's OVERVIEW and SYSTEM (3.0): the card row a rule
                                                         * would cut is not drawn there, so it would stand alone
                                                         * across the graph -- and, in LARGE, it runs past the two
                                                         * bands those screens blit, so nothing would cover it. */
        draw_rules(Y_LABEL, ch);
}

/* MOTION on the cards (#63: values that move on their own): the selected track's motion-driven parameters
 * (motion.c motion_mask: PLAY ON and an event for the id), once per draw_columns; card_mot_next is set just
 * before a draw_column of a track parameter (card_mot_of) and taken by it; card_mot: the cards drawn with it. */
static uint32_t card_mot_mask[(P_COUNT + 31u) / 32u];
static uint8_t card_mot_next, card_mot;
static void card_mot_of(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;   /* (not the track's: huge) */
    card_mot_next = (uint8_t)(id < P_COUNT && ((card_mot_mask[id / 32u] >> (id % 32u)) & 1u));
}

/* MENU > LARGE, a tall card (ui.c LK_TALL; 57 x LG_CARD_H): which knob it is (a "K1" pill in M, the keycap's colours,
 * the accent while it turns, DIM when the knob does nothing here) and the icon at the right of it; the label in M
 * centred (S when M is too wide); the value centred in L, its figures twice the height of M (M, then S, when L is too
 * wide or the sparse L face lacks a glyph: gen_aa_font.py L_CHARS); the unit (S) centred under it; the gauge. The
 * value snaps (no rolling digits). MONO, the knob just turned: the label inverted as on the small cards. */
#ifndef LARGE_HOOK
#define LARGE_HOOK(s, why) ((void)0)                    /* host: a tall card's value and its face (0 L, 1 M: a glyph not
                                                         * in L, 2 M: L too wide, 3 S) */
#endif
#define LG_MY 4                                         /* the K pill: rows 4..21 */
#define LG_MH 18
#define LG_LY 24                                        /* the label's line: M capitals rows 28..38 */
#define LG_VB 49                                        /* the value's band: L capitals rows 49..69 */
#define LG_UY 73                                        /* the unit's line (S capitals rows 76..84) */
#define LG_GY 92                                        /* the gauge, 3 px */
/* a card's gauge: GAMMA / WRAITH / JIANT (thermal) its value as heat; another palette its theme colour */
/* the gauge's groove: the card's own surface carried most of the way to the UI's rule colour, so an empty or a
 * just-started knob still reads as a track on the card instead of a black bar cut through it. LINE themes have no
 * card to cut it from, so the rule's own colour is the groove there (as before). */
static uint16_t gauge_track(void)
{
    return ux.style ? T_LINE : ux_mix(T_SURF, T_LINE, 70);
}
/* (v3.4.25) THE 3 PX GAUGE, ONCE. The large card and the small one drew the same two rounded rects at their own
 * row; this is the pair, with the row, the widths and the fill's colour as arguments. */
static void card_gauge(int32_t y, int32_t gw, int32_t fillw, uint16_t col)
{
    uint16_t trk = gauge_track();
    cv_rrect(5, y, gw, 3, 1, trk, T_SURF);
    cv_rrect(5, y, fillw, 3, 1, col, trk);
    ux_gauge_marks(y, gw);                         /* (FASE 5 visual) MIN and MAX marks on the knob's gauge */
}
/* (v3.4.13) THE GAUGE IS THE KNOB'S FACE, AND IT CARRIES THE HEAT IN EVERY PALETTE. It was T_THEME for every
 * theme that is not chamfered: a flat colour that said nothing about how far the knob had travelled. The ramp is
 * the same one the graphs use, so the bar, the arc and the needle read as one instrument; on GREY and MONO the
 * ramp is neutral (gfx.c palette_set) and the bar stays a grey line there. */
static uint16_t gauge_col(int32_t ratio)
{
    return heat_col(clamp(ratio, 0, 1000) * 256 / 1000);
}
/* a card's value colour: GAMMA / WRAITH / JIANT its heat (lifted a fifth toward the text, so the cold end reads on the card); else vc */
static uint16_t value_col(uint16_t vc, int32_t ratio)
{
    return ux.chamfer && vc == T_THEME && ratio >= 0 ? ux_mix(gauge_col(ratio), T_TEXT, 20) : vc;
}
/* (QG-1 1.7) A card's 16-bit edge: one lighter line along its top and left (inside the rounded
 * corner), one darker along its bottom and right. Every knob card on every page is drawn by
 * draw_column / draw_column_tall, so the chamfer reaches all 173 screens from here instead of
 * from a per-page copy -- and it is two colours, not a shadow: no extra state, no cost. */
/* (v1.7.20) THE HOT KNOB'S EDGES ARE THE EDGE'S BUSINESS, BOTH TIMES IT IS DRAWN. A card whose knob just turned
 * gets two accent edges, and they were painted only by the FULL redraw: the frame after it repaints the strip -- the
 * card's own rows, the left edge with them -- in the plain edge colour and the accent vanished, so the highlight
 * lived exactly one frame and read as a flash. Same function now, strip and full, so the two frames agree. */
static void card_edge(int32_t w, int32_t h, int hot)
{
    /* (FASE 3 2026-12-11) THE FACE HAS THICKNESS. One lit line on the top and the left read as a sticker: the card
     * sat flat on the panel. Four more rects give every knob card on all 173 screens a top face two rows deep (a
     * bright lip, then a dimmer one), a foot row in shadow inside the card's own bottom, and a right face one step
     * down from the surface. No buffer, no per-pixel path, no new state: five rects per card, and the card lifts off
     * the panel the way the instrument's own keys do. LINE themes keep the plain edge (no card to give thickness to). */
    uint16_t hi = ux_mix(T_SURF, T_TEXT, 22);
    uint16_t lo = ux_mix(T_SURF, T_TEXT, 9);
    uint16_t sh = ux_mix(T_SURF, T_BG, 55);
    int acc = hot && ux.chamfer && !ux.style;
    uint16_t ec = acc ? T_ACCENT : hi;
    int32_t x0 = acc ? 4 : 3, ww = acc ? w - 8 : w - 6, hh = acc ? h - 8 : h - 6;
    cv_rect(x0, 0, ww, 1, ec);
    if (!acc)
        cv_rect(3, 1, w - 6, 1, lo);
    cv_rect(0, acc ? 4 : 3, 1, hh, ec);
    cv_rect(x0, h - 2, ww, 1, sh);
    cv_rect(3, h - 1, w - 6, 1, T_BG);
    cv_rect(w - 2, 3, 1, h - 6, lo);
    cv_rect(w - 1, 3, 1, h - 6, T_BG);
    /* (FASE 2 TIPOGRAFÍA) THE KNOB'S ANSWER IS THE ONE ABOVE, NOT A SECOND ONE. A lit crest was tried here and
     * taken out with the measurement: a turned knob already lights the card's own edge (T_ACCENT) and its label,
     * value and gauge, and the extra row made the badge jump 68 px between consecutive frames -- 'fxicons: the
     * badge breathes, none of eight frames strobes it' failed at 68 against a limit of 0. One accent per state is
     * the relief; two was a strobe. */
}
static __attribute__((noinline)) void draw_column_tall(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio,
                             uint32_t icon, int hot, int mot, int32_t kid)
{
    uint16_t lc = hot ? T_ACCENT : mot ? T_THEME : T_MID;
    const aafont_t *lf = &AF_M, *vf = &AF_L;
    int32_t ly = LG_LY, vy, lw = 0, mw;
    char k[3] = {'K', (char)('1' + c), 0};
    uint32_t ic = mot ? ICON_X_MOTION : icon, isz = 16u;
    cv_begin(COL_W, LG_CARD_H, T_BG);
    cv_rrect(0, 0, COL_W, LG_CARD_H, 4, T_SURF, T_BG);
    card_edge(COL_W, LG_CARD_H, hot);
    if (!label[0] && !val[0]) {                         /* a knob that does nothing on this page: the empty
                                                         * card, and no "K1" pill either -- a label for a
                                                         * control that is not there (FASE 4, §13) */
        cv_blit((uint32_t)CARD_X(c), Y_LABEL);
        return;
    }
    {   /* the knob: "K1" .. "K4" on a pill */
        uint16_t fill = hot ? T_ACCENT : T_KEY;      /* an empty card has already returned above */
        mw = ink_w(&AF_M, k) + 10;
        GFX_HOOK_ALIGN(5, LG_MY, 5 + mw, LG_MY + LG_MH, AL_HV, "large card knob pill");
        cv_pill(5, LG_MY, mw, LG_MH, 5, &AF_M, k, CAP_IN(M, LG_MH), T_INK, fill, T_SURF);
    }
    if (FELUCCA_ICONS && ic != ICON_NONE && label[0] && (ic - ICON_TRK < NTRK || icon_cell(&isz, ic) >= 0)) {
        GFX_HOOK_ALIGN(0, LG_MY, 0, LG_MY + LG_MH, AL_V, "large card icon on its pill's line");
        cv_icon_bands(COL_W - 5 - 16, LG_MY, 16, LG_MH, 16, ic, mot ? (hot ? T_ACCENT : T_THEME) : lc, T_SURF);
    }
    if (label[0]) {
        if ((lw = ink_w(lf, label)) > COL_W - 6) {      /* M too wide: S, on the same capitals' middle */
            lf = &AF_S;
            ly = LG_LY + AF_M_CAP_Y + HALF_UP(AF_M_CAP_H - AF_S_CAP_H) - AF_S_CAP_Y;
            lw = ink_w(lf, label);
        }
        if (hot && T_ACCENT == T_MID) {                 /* MONO: the label inverted, the chip 2 px round its ink */
            int32_t cy = ly + (lf == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), chh = lf == &AF_M ? AF_M_CAP_H : AF_S_CAP_H;
            int32_t x0 = HALF_UP(COL_W - lw) - 2;
            cv_rrect(x0, cy - 3, lw + 4, chh + 6, 3, T_ACCENT, T_SURF);
            GFX_HOOK_ALIGN(x0, cy - 3, x0 + lw + 4, cy + chh + 3, AL_HV, "large card label chip (MONO hot)");
            cv_text_in(0, ly, COL_W, lf, label, T_INK, T_ACCENT);
        } else {
            GFX_HOOK_ALIGN(0, 0, COL_W, 0, AL_H, "large card label centred");
            cv_text_in(0, ly, COL_W, lf, label, lc, T_SURF);
        }
    }
    if (kid >= 0) {                                     /* "[OCT+]": the keycap, centred */
        GFX_HOOK_ALIGN(0, LG_VB, COL_W, LG_VB + AF_L_CAP_H, AL_HV, "large card keycap centred");
        cv_keycap(HALF_UP(COL_W - kc_w((uint32_t)kid)), LG_VB + HALF_UP(AF_L_CAP_H - KC_H), (uint32_t)kid,
                  vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_INK, T_SURF);
    } else if (val[0]) {
        int why = !large_face_has(val) ? 1 : ink_w(vf, val) > COL_W - 6 ? 2 : 0;
        if (why)
            vf = &AF_M;
        if (vf == &AF_M && ink_w(vf, val) > COL_W - 6)
            vf = &AF_S, why = 3;
        LARGE_HOOK(val, why);
        vy = vf == &AF_L ? LG_VB - AF_L_CAP_Y : vf == &AF_M ? LG_VB + HALF_UP(AF_L_CAP_H - AF_M_CAP_H) - AF_M_CAP_Y
                                                          : LG_VB + HALF_UP(AF_L_CAP_H - AF_S_CAP_H) - AF_S_CAP_Y;
        if (vf == &AF_S && ink_w(vf, val) > COL_W - 4) {   /* (a value always fits: the lint reports one cut) */
            cv_text_fit(2, vy, vf, val, vc, T_SURF, COL_W - 4);
        } else {
            GFX_HOOK_ALIGN(0, LG_VB, COL_W, LG_VB + AF_L_CAP_H, AL_HV, "large card value centred");
            cv_text_in(0, vy, COL_W, vf, val, vc, T_SURF);
        }
    }
    if (unit[0]) {
        GFX_HOOK_ALIGN(0, 0, COL_W, 0, AL_H, "large card unit centred");
        cv_text_in(0, LG_UY, COL_W, &AF_S, unit, T_MID, T_SURF);
    }
    if (ratio >= 0) {
        int32_t gw = COL_W - 10, fx = ratio * gw / 1000;
        card_gauge(LG_GY, gw, fx < 3 ? 3 : fx, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gauge_col(ratio));
    }
    cv_blit((uint32_t)CARD_X(c), Y_LABEL);
}

/* one card = one knob: [icon] LABEL / value unit / gauge on a SURF card, redrawn only when it changed.
 * The value is M, or S when M is too wide (engine names, long ENUMs); the unit S after it. The gauge is
 * a 3 px rounded bar: BG track, THEME fill. The knob just turned (hot): icon, label, value and gauge in
 * the accent. ratio: 0..1000 for the gauge, -1 = no gauge. icon: ICON_* (icons.c), ICON_AUTO = by label;
 * a label too long to share the card with its icon goes without it. A parameter MOTION drives (card_mot_next):
 * the motion icon in place of its own, in the theme colour; a long label moves it left, up to the card's edge;
 * a label with no room for it at all (or FELUCCA_ICONS=0): the label in the theme colour.
 * vc: the value's colour (T_THEME, T_DIM inactive, T_ACCENT the knob just turned) */
static __attribute__((noinline)) void draw_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
    char key[56];
    int hot = c == ui.hot_col && ui.hot_t, named = fmt_named, mot = card_mot_next && label[0], strip, snap;
    /* (FASE 4/8) THIS CARD'S KNOB IS AT AN END: a 3 x 7 bar on the end of the card's own gauge (the far end
     * for MIN, the near one for MAX), and on a value with no gauge a 2 px tick beside it. It expires on
     * ui.limit_t, so a knob turned away leaves nothing behind. */
    int lim = ui.limit_t && c == ui.limit_col ? (ui.limit_up ? 1 : -1) : 0;
    uint32_t kind = large_kind();                       /* MENU > LARGE: tall (draw_column_tall), or the label in M */
    uint8_t sig;
    uint16_t lc = hot ? T_ACCENT : T_MID;
    int32_t x, lx = 5, uw, room = COL_W - 8;
    const aafont_t *vf = &AF_M;
    uint32_t n, kn, iph = 0;
    int32_t ibus = -1;
    int32_t kid = kc_tag(val, &kn);
    vc = value_col(vc, ratio);
    fmt_named = 0;                                      /* (params.c: a name, for this card only) */
    card_mot_next = 0;                                  /* (the same: MOTION, this card only) */
    card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
    if (str_eq(unit, label))
        unit = "";                                      /* "BPM 124 BPM", "USB OFF USB": the label says it */
    if (icon == ICON_AUTO)
        icon = icon_for_label(label);
    /* (FASE 8) THE CARD'S GLYPH ANSWERS ITS PAGE'S BUS. On the effect pages param_icon()'s 12 px glyph is painted
     * with depth and a lit top (icons.c, cv_icon_card) and carries one spark that walks along its foot while the
     * page's bus is carrying signal -- and only then: on a silent page the step is 0, the card's key does not
     * change and the frame is the one the cache already holds (tests/ui_render.c's fxicons check). */
    iph = (!mot && icon != ICON_NONE) ? param_icon_spark(icon, ratio) : 0u;
    ibus = (!mot && icon != ICON_NONE) ? param_icon_bus() : -1;
    str_cpy(key, label, 12);                            /* cache key: texts + colour + gauge */
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), val, 14);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), unit, 8);
    n = str_len(key);
    /* every RGB565 bit: status colours can change with identical text */
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + clamp(ratio, 0, 1000) * (COL_W - 10) / 1000));   /* (the gauge's px) */
    /* (FASE ADICIONAL 4) THE ICON IN THE KEY IS THE WHOLE ID. It was folded into 90 values ('!' + id % 90) and
     * the atlas has had more than 90 icons for a long time, so two different icons could share a key: the card
     * then compared equal to the frame before and kept the other glyph (a stale picture, never a redraw). Two
     * characters hold every id the atlas can reach. */
    key[n + 5] = (char)(icon == ICON_NONE ? '~' : '!' + icon / 90u);
    key[n + 6] = (char)(icon == ICON_NONE ? '~' : '!' + icon % 90u);
    key[n + 7] = (char)('0' + hot + 2 * mot + 4 * (int)kind + 8 * (lim != 0));
    {   /* (0.6.10) the gauge's colour too: JIANT's heat runs over 256 steps, the width over its pixels */
        uint16_t gc = ratio < 0 ? 0u : gauge_col(ratio);
        key[n + 8] = (char)('A' + (gc & 15u));
        key[n + 9] = (char)('A' + ((gc >> 4) & 15u));
        key[n + 10] = (char)('A' + ((gc >> 8) & 15u));
        key[n + 11] = (char)('A' + (gc >> 12));
    }
    key[n + 12] = (char)('0' + iph);                    /* (FASE 8) the spark's step: a moving glyph is a new card */
    key[n + 13] = 0;
    uw = unit[0] ? text_w(&AF_S, unit) + UNIT_GAP : 0;
    /* (v1.9) what has to fit is the ink, not the advance: the advance of "CHORUS" is under the card's
     * width while its ink ran into the border, so the card kept the M face and the S never came. */
    /* (this phase) BOTH THE INK AND THE PEN. The face was chosen on the ink alone, and a name whose ink just
     * fitted but whose advance did not -- CHORUS, SPRING -- kept the M face and was then CLIPPED by the card's
     * edge as it was drawn ("CHORU", "SPRIN"): the roll path advances glyph by glyph and never cuts with an
     * ellipsis. Asking the advance as well sends those names to the small face, where they fit whole. */
    if (ink_w(vf, val) + uw > room - 2 || text_w(vf, val) + uw > room - 2)
        vf = &AF_S;
    /* (QG-1 stage 3) the value matters more than its unit: when even the small font cannot hold both,
     * the unit goes and the value is drawn whole. Before, cv_text_fit cut the value instead ("1…"). */
    if (uw && ink_w(vf, val) + uw > room - 2) {
        uw = 0;
        unit = "";
    }
    sig = (uint8_t)str_hash(str_hash(song.sel + TSEL->eng_req * 4u + ux.gen * 64u, label), unit);
    /* (FASE 7/7) THE PRESET POSITION NEVER ROLLS. The rolling digit left the card's value strip empty for the
     * frames between the old and the new number, which read as the No. indicator disappearing and coming back
     * on every preset change. A place in the list is a label, not a counter that turns; it repaints whole. */
    snap = ui.force || sig != ui.roll[c].sig || str_eq(label, "No.");
    if (kind == LK_TALL)
        ui.roll[c].from[0] = 0;                         /* (a tall card: no rolling digits) */
    strip = !snap && str_eq(key, ui.col[c]);
    if (strip && !ui.roll[c].from[0])
        return;
    if (strip) {                                        /* rolling: the value strip only */
        cv_begin(COL_W, ROLL_H, T_SURF);
        cv_oy = -ROLL_Y;
        /* (1.0) the strip repaints the card's own rows, not a flat SURF: a card's surface is cv_plate_ground's
         * ramp (gfx.c), so a flat strip sat a shade lighter than the rows around it once a digit rolled. The edge
         * it crosses is drawn again and what lies outside is clipped, so a rolled frame is the forced redraw's
         * pixels (ui_test: the roll and the 150 000-frame soak). */
        cv_plate_rows(0, ROLL_Y, ROLL_Y + ROLL_H, COL_W, COL_H, T_SURF);
        card_edge(COL_W, COL_H, hot);
    } else {
        char ov[16];                                    /* the value drawn before (in the cache key) */
        const char *k = ui.col[c];
        uint32_t i = 0;
        while (*k && *k != '|')
            k++;
        while (*k && k[1] && k[1] != '|' && i + 1u < sizeof ov)
            ov[i++] = *++k;
        ov[i] = 0;
        ui.roll[c].sig = sig;
        if (!str_eq(ov, val))
            roll_note(c, ov, val, snap || named || vf != &AF_M || kid >= 0 || kind == LK_TALL);
        else if (snap)
            ui.roll[c].from[0] = 0;
        str_cpy(ui.col[c], key, sizeof ui.col[c]);
        if (kind == LK_TALL) {
            draw_column_tall(c, label, val, unit, vc, ratio, icon, hot, mot, kid);
            return;
        }
        cv_begin(COL_W, COL_H, T_BG);
        cv_rrect(0, 0, COL_W, COL_H, 4, T_SURF, T_BG);
        card_edge(COL_W, COL_H, hot);
    }
    if (label[0] || val[0]) {
        /* (3.5) FOUR PIXELS CLEAR OF THE DIAL. The row reserved for the round knob was COL_W - 22, which is
         * exactly the dial's left edge: a label whose advance just fitted there (FX > DELAY page 2's "PITCH")
         * set its last glyph against the knob's body and read as a collision. The room the label has is now the
         * knob's cell minus a 4 px channel, and the fit test and the fit itself use the same number. */
        int32_t kn_max = COL_W - 2 * KNOB_SMALL_R - 4;
        int gw_rotary = (ux.chamfer && !ux.style && kind == LK_OFF && ratio >= 0 && !strip &&
                         5 + text_w(&AF_S, label) <= kn_max);
        if (gw_rotary) {
            /* (QG-1 1.6) a real round knob: a filled body, a 270-degree ring, the value arc and a needle, in the
             * cards' own SURF / LINE / THEME language. The old bakelite disc, its orbit ring one pixel inside the
             * ring and the chamfer read as a gear from the side and left the knob looking square. */
            int32_t kr = KNOB_SMALL_R, kx = COL_W - 2 * kr - 2, ky = 2;
            int32_t kcx = kx + kr, kcy = ky + kr, r_cl = clamp(ratio, 0, 1000);
            uint32_t th = (uint32_t)((-384 + r_cl * 768 / 1000) * 64);
            int32_t px1 = kcx + ((kr - 4) * bg_sin(th) >> 15), py1 = kcy - ((kr - 4) * bg_sin(th + 0x4000u) >> 15);
            uint16_t kc_arc = hot ? T_ACCENT : vc == T_DIM ? T_DIM : gauge_col(r_cl);
            uint16_t body = ux.mono ? T_BG : ux_mix(T_SURF, T_RAISE, 62);
            gw_disc(kcx, kcy + 1, kr + 1, ux_mix(T_SURF, T_BG, 62));   /* the well's shadow, under the dial */
            gw_disc(kcx, kcy, kr, body);                /* the body, under the ring: no gap, no square corners */
            if (!ux.mono)                               /* the face: a soft top-left light */
                gw_disc(kcx - 1, kcy - 1, kr - 3, ux_mix(body, T_TEXT, 12));
            knob(kx, ky, kr, KNOB_SMALL_COV, KNOB_SMALL_ANG, r_cl, 0, 1000, kc_arc);
            cv_line_t(kcx, kcy, px1, py1, hot ? T_ACCENT : T_TEXT, 2);
            gw_disc(kcx, kcy, 2, ux.mono ? T_TEXT : T_MID);
            if (mot)                                    /* automated: an accent dot on the rim, the knob stays round */
                gw_disc(kcx + kr - 3, kcy + kr - 3, 4, T_ACCENT);
        }
        if (!strip && label[0]) {
            /* MENU > LARGE on a list / graph page or a layer (LK_LABEL): the label in M where it fits the card (its
             * capitals rows 5..15, the icon on them when it fits too), else in S as without LARGE */
            /* (1.0) THE LABEL IN THE 15 PX FACE, not the 12 px one: at 12 the labels of the four cards read as
             * thin lines next to their own values, which are M. M where it fits the card (as MENU > LARGE's
             * labels already did), S only where it does not. */
            /* (FASE 3) ONE FACE, EVERY CARD. The label picked M when it fitted and S when it did not, so on the
             * same row of four boxes "DIST" was 15 px and "CHORUS" 12 px, and the same word changed size from
             * one page to the next (MODE in M, FEEDBK in S). Every label is in the 12 px face now, on one
             * baseline, icon or not: the four boxes of a screen, and the same box on every screen, read
             * alike, and the M value under it keeps the hierarchy. */
            const aafont_t *lf = &AF_S;
            int32_t max_lx = gw_rotary ? kn_max : (COL_W - 2);
            int32_t lw = text_w(lf, label), ix = 5, ly = 3;
            int32_t cy = ly + AF_S_CAP_Y, chh = AF_S_CAP_H;
            uint32_t ic = mot ? ICON_X_MOTION : icon;
            if (mot && ix + ICON_CELL + ICON_GAP + lw > max_lx)
                ix = max_lx - lw - ICON_GAP - ICON_CELL;   /* a long label: MOTION's icon moves left */
            if (!gw_rotary && FELUCCA_ICONS && ic != ICON_NONE && ix >= 1 && ix + ICON_CELL + ICON_GAP + lw <= max_lx) {
                GFX_HOOK_ALIGN(ix, cy, ix, cy + chh, AL_V, "card icon on its label's line");
                /* (FASE 2/3, 2026-11-30) THE LABEL CLEARS THE ICON'S CELL, NOT ITS INK. The advance used to be
                 * whatever cv_icon_in() returned, and a glyph whose ink is narrower than the 12 px cell (the
                 * DELAY page 2/3 cards: WIDE, PITCH, SPRAY) left the label starting inside the cell, so the
                 * icon was painted over the word's second letter -- "W DE", "P TCH", "S RAY". The icon's box
                 * is ICON_CELL wide by construction; advancing by it is what the fit test above already
                 * assumed, and the two now agree. */
                cv_icon_card(ix, cy, 0, chh, ICON_CELL, ic,   /* its ink on the label's line */
                             mot ? (hot ? T_ACCENT : T_THEME) : lc, T_SURF, iph, ibus);
                lx = ix + ICON_CELL + ICON_GAP;
            }
            if (mot && !hot)                            /* (1.1.1-GW, issue #2: values that moved by themselves went
                                                         * unnoticed) the label in the theme colour too */
                lc = T_THEME;
            if (hot && T_ACCENT == T_MID) {             /* MONO: no colour tells the hot knob: its label inverted, */
                int32_t b[4], w;                        /* the chip 2 px round its ink (M: 3 above, 2 below) */
                text_ink(lf, label, b);
                w = b[2] - b[0] + 4;
                if (w > max_lx + 3 - lx - b[0]) w = max_lx + 3 - lx - b[0];
                cv_rrect(lx + b[0] - 2, cy - 3, w, lf == &AF_M ? chh + 5 : 15, 3, T_ACCENT, T_SURF);
                GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, lf == &AF_M ? cy + chh + 2 : 18, AL_HV,
                               "card label chip (MONO hot)");
                cv_text_fit_bold(lx, ly, lf, label, T_INK, T_ACCENT, max_lx - lx);
            } else
                /* (1.2.6) the label of every knob card is the BOLD pass of the 12 px face: the owner asked for the
                 * letters of the four boxes to be heavier, and this is the card every page draws (draw_column). */
                cv_text_fit_bold(lx, ly, lf, label, lc, T_SURF, max_lx - lx);
            if (mot && !gw_rotary) {                    /* (1.1.1-GW) and an "A" chip after it, in the accent: this
                                                         * value is automated (it moves on its own while it plays;
                                                         * a card with its knob: the "A" in the knob) */
                int32_t ax = lx + lw + 3, aw = text_w(&AF_S, "A") + 5;
                if (ax + aw <= max_lx + 1) {
                    cv_rrect(ax, cy - 2, aw, chh + 4, 2, T_ACCENT, T_SURF);
                    GFX_HOOK_ALIGN(ax, cy - 2, ax + aw, cy + chh + 2, AL_HV, "card AUTOMATION chip");
                    /* (1.0) centred on its own capitals inside the chip: with the label in M the chip grew and the
                     * A stayed on the label's row, two rows high in it (ui_render's alignment audit) */
                    cv_text_on(ax + (aw - text_w(&AF_S, "A")) / 2,
                               cy + HALF_UP(chh - AF_S_CAP_H) - AF_S_CAP_Y, &AF_S, "A", T_INK, T_ACCENT);   /* (QG-1 stage 3)
                        * centred in its chip: 3 px from the left edge left the letter 1 px right of the chip's middle */
                }
            }
        }
        if (kid >= 0)                                   /* "[OCT+]": the keycap (accent: it would act; DIM: it would not) */
            x = cv_keycap(5, 22, (uint32_t)kid, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_INK, T_SURF);
        else if (vf == &AF_M) {
            if (!ui.roll[c].from[0] && val[0])
                GFX_HOOK_ALIGN(0, ROLL_Y, COL_W, ROLL_Y + ROLL_H, AL_V, "card value in its roll window");
            x = roll_text(c, 5, 19, val, vc);
        } else {   /* (this phase) A LONG NAME FITS. The small face starts at x = 5 like every other value, and a
                  * name wider than the card's inner row -- the CHORUS page's "CHORUS", REVERB's "SPRING" -- was
                  * cut to what the row left ("CHORU", "SPRIN"), which reads as a broken glyph and not as a name.
                  * Such a value is centred on the card and given all of its width but the 3 px edge: the same
                  * letters, inside the same card; every value that already fitted stays exactly where it was. */
            int32_t iw = ink_w(vf, val) + uw;
            int32_t vx = iw > room ? HALF_UP(COL_W - iw) : 5;
            if (vx < 3)
                vx = 3;
            x = cv_text_fit(vx, 22, vf, val, vc, T_SURF, COL_W - 3 - vx - uw);
        }
        if (unit[0]) {
            GFX_HOOK_ALIGN(0, 0, 0, vf == &AF_M ? 19 + AF_M.asc : 22 + AF_S.asc, AL_B, "card unit on its value's baseline");
            cv_text_on(x + UNIT_GAP, 22, &AF_S, unit, T_MID, T_SURF);     /* on the value's baseline (S) */
        }
        if (!strip && ratio >= 0) {
            int32_t gw = COL_W - 10, fx = ratio * gw / 1000, fillw = fx < 3 ? 3 : fx;
            if (fx_ctl_page())                          /* (FASE 3 VISUAL) THE SHARED FX CONTROL, on DELAY, CHORUS, M-WIDE
                                                         * and MASTER: the plate, the label and the value are the card's
                                                         * own; this adds the gradient and the position indicator, drawn
                                                         * in `graph (the pages)` */
                fx_ctl_meter(gw, ratio, hot);
            else {
            card_gauge(48, gw, fillw, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gauge_col(ratio));
            if (ux.chamfer && !ux.style) {
                int32_t s;
                for (s = 6; s < gw; s += 6)
                    cv_rect(5 + s, 48, 1, 3, T_SURF);
                cv_rect(5 + fillw - 2, 47, 2, 4, hot ? T_TEXT : T_ACCENT);
            }
            }
        }
        if (!strip && lim) {                            /* (FASE 4/8) the end this knob has reached */
            if (ratio >= 0)
                cv_rect(lim > 0 ? COL_W - 8 : 5, 46, 3, 7, T_ACCENT);
            else
                cv_rect(lim > 0 ? COL_W - 4 : 2, 18, 2, 9, T_ACCENT);
        }
    }
    cv_oy = 0;
    cv_blit((uint32_t)CARD_X(c), Y_LABEL + (strip ? ROLL_Y : 0));
}
/* the plain card: no unit, no gauge, the parameter's icon, so a page that draws nothing special sets up three
 * arguments fewer at each of its cards; value colour VAL(c) unless it says otherwise */
static void draw_col(uint32_t c, const char *label, const char *val, uint16_t vc)
{
    draw_column(c, label, val, "", vc, -1, ICON_AUTO);
}


/* an action's column (act_cols): picked, the OCT+ keycap (accent while it would do something); else "--" */
static __attribute__((noinline)) void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)   /* icon: ICON_AUTO = by label */
{
    int picked = act_col() == c + 1u;
    draw_column(c, label, picked ? "[OCT+]" : "--", "", picked ? (act_ready() ? T_ACCENT : T_DIM) : vc, -1, icon);
}

/* action pages: the footer's first row says what OCT+ and OCT- do ("OCT+ LOAD   OCT- BACK") */
static void foot_hint(char *a, char *b)
{
    uint32_t c = act_col();
    str_cpy(a, "OCT+ ", 8);
    str_cpy(a + 5, c ? act_name(c - 1u) : "--", 8);
    str_cpy(b, ui.act && cur_page()->graph != GR_PATS ? "OCT- CANCEL" : "OCT- BACK", 16);
}

/* SAVE > USER / PROJECT: EDIT renames the selected slot (ui_name.c); SEQ > AUTO LIST: EDIT deletes the row's
 * record (ui_events.c); 0 = not such a page, 1 an empty slot (+ ADD LOCK), 2 used */
static uint32_t foot_rename(void)
{
    uint32_t g = ui.home ? GR_NONE : cur_page()->graph;
    if (g == GR_EVENTS) {
        uint8_t idx[MOTION_MAX];
        uint32_t n = ev_rows(idx);
        return 1u + (ev_row(n) < n);
    }
    if (g == GR_USER)
        return 1u + (uint32_t)up_used(ui.uslot);
    if (g == GR_SLOTS)
        return 1u + (uint32_t)graph_project_used((uint32_t)song.g[G_SLOT] - 1u);
    return 0;
}

/* the sound's name on the track: a user preset or the engine's preset (b holds 16) */
static void sound_name(const track_t *t, char *b)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    b[0] = 0;
    if (user_of(t) < UP_SLOTS)
        up_name(user_of(t), b);
    else if (e->npresets)
        str_cpy(b, PRN_OFS(e, t->preset % e->npresets), 16);
}

/* (FASE 3, 2026-12-07) THE STRIP'S PAGE. It was ui.bank, and ui.bank is the SEQ cursor's page, a value that only
 * moves when the cursor does. A pattern longer than sixteen steps therefore kept drawing 0..15 on the footer: while a
 * 32- or 64-step pattern played, the steps the song had moved on to never appeared at the bottom of the screen. The
 * strip follows the page that is SOUNDING while the song runs, and the cursor's page when it is not. */
static uint32_t foot_bank(const track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), src = seq_src(t, t->seq_idx);
    return song.playing && src < len ? src / 16u : ui.bank;
}

static __attribute__((noinline)) void draw_foot(void)
{
    char s[48], pn[16], ti[20];
    const track_t *t = TSEL;
    static uint32_t eng_was = 0xFFFFFFFFu, eng_t0;
    uint32_t eng_age = anim_age(&eng_was, &eng_t0, t->eng_req % NENGINES);
    uint32_t sig, fb = foot_bank(t);
    const page_t *pg = cur_page();
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    const char *ename = e->name;
    int32_t x;
    int glob = !ui.home && (pg->graph == GR_SLOTS || pg->graph == GR_SONG || pg->graph == GR_TOOLS || pg->fam == FAM_GLO);
    char pj[12];
    sound_name(t, pn);
    if (pn[0] && pc_side(t) == 1u) {                   /* (FASE 4/9) the preset as it was loaded is sounding */
        uint32_t n = str_len(pn);
        if (n < 14u) { pn[n] = ' '; pn[n + 1] = 'A'; pn[n + 2] = 0; }
    } else if (pn[0] && snd_edited(t)) {                /* (1.2.6) SOUND EDITED: a star after the name */
        uint32_t n = str_len(pn);
        if (n < 15u) { pn[n] = '*'; pn[n + 1] = 0; }
    }
    if (glob) {                                        /* (0.6.25) a page of the song / the instrument: the project and
                                                        * its name, not the track's engine and sound */
        str_kv(pj, sizeof pj, "PROJECT ", (int32_t)song_cur + 1);
        ename = pj;
        project_cur_name(pn);
        if (!pn[0]) str_cpy(pn, "NO NAME", 16);
    }
    if (ui.home) {                                     /* (FASE 2/5) HOME is a list of pages, walked by each tap on
                                                        * HOME, and the footer called all of them "HOME": the one
                                                        * place in the instrument with no page indicator at all. It
                                                        * counts them like every other family ("DLY 2/2"), so where a
                                                        * tap will land is always visible. */
        str_kv(ti, sizeof ti, "HOME ", (int32_t)ui.home_view + 1);
        str_cat(ti, sizeof ti, "/");
        fmt_int(ti + str_len(ti), (int32_t)HV_COUNT);    /* (5.0) counted, not written: five screens */
    }
    else                                               /* page title + number in its family: "ENV DEST 2/2" */
        page_title(ti);
    str_cpy(s, ename, sizeof s);
    s[str_len(s) + 1u] = 0;
    s[str_len(s)] = (char)('1' + song.sel);
    str_cpy(s + str_len(s), pn, 16);
    str_cpy(s + str_len(s), ti, sizeof ti);
    {   /* step markers: the playhead only when it is in the shown bank, the cursor only in SEQ */
        uint32_t ph = song.playing && seq_src(t, t->seq_idx) / 16u == fb ? seq_src(t, t->seq_idx) : 0xFFu;
        sig = str_hash(0x9E3779B9u, s) + ph * 97u + (song.seq_mode ? ui.cursor : 0xFFu) * 3001u + steps_hash(t) +
              (ui.home ? 0u : page_icon(pg)) * 7121u +
              fb * 7u + (uint32_t)t->p[P_SLEN] * 13u;
    }
    if (act_cols()) {                                  /* the hint, and whether OCT+ would act */
        char ha[16], hb[16];
        foot_hint(ha, hb);
        sig += str_hash(str_hash(act_ready() ? 7u : 3u, ha), hb) + foot_rename() * 7717u;
    }
    if (grid_on())
        sig += 0x51EDu + (uint32_t)black_held(GK_ACC) * 977u;
    if (eng_age < 10u)
        sig += (eng_age + 1u) * 2000003u;              /* (FASE 5) engine-change sweep */
    if (!ui.force && sig == ui.foot_sig)
        return;
    ui.foot_sig = sig;
    /* (7.4) ONE GRADIENT A SCREEN. The footer had its own ramp and the panel had another, one above the other: two
     * ramps that each began, ended and began again, which read as a stripe instead of a floor. The panel's ramp
     * (graph_ground_ramp) runs its whole height now, the footer is plain, and there is one gradient per page. */
    cv_begin(240, H_FOOT, T_BG);
    if (act_cols()) {                                 /* row 1: the OCT+ / OCT- hint in place of the steps */
        char ha[16], hb[16];
        khint_t kh[3];
        uint32_t rn = foot_rename();
        foot_hint(ha, hb);                            /* "OCT+ LOAD", "OCT- BACK": keycaps and their words */
        kh[0] = (khint_t){KC_OCTUP, ha + 5};
        kh[1] = (khint_t){KC_OCTDN, hb + 5};
        if (rn) {                                     /* USER / PROJECT: "EDIT NAME" between them */
            kh[2] = kh[1];
            kh[1] = (khint_t){KC_EDIT, cur_page()->graph == GR_EVENTS ? "DELETE" : "NAME"};
            cv_key_row(8, 232, 2, kh, 3, (act_ready() ? 1u : 0u) | (rn == 2u ? 2u : 0u) | 4u, T_BG);
        } else {
            cv_key_row(8, 232, 2, kh, 2, act_ready() ? 3u : 2u, T_BG);
        }
    } else if (grid_on()) {                           /* row 1: the page, and what the keys do */
        char b[16];
        uint32_t len = (uint32_t)t->p[P_SLEN];
        str_kv(b, sizeof b, "PAGE ", (int32_t)ui.bank + 1);
        str_add_int(b, sizeof b, "/", (int32_t)((len + 15u) / 16u));
        cv_text(8, 2, &AF_S, b, T_THEME);
        if (black_held(GK_ACC))
            cv_text_r(232, 2, &AF_S, "ACCENT", T_ACCENT, T_BG);
        else
            cv_key_hint(232 - kh_w(KC_KEYS, "STEPS"), 2, KC_KEYS, "STEPS", 1, T_BG);   /* the keys are the steps */
    } else {
        uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), pages = (len + 15u) / 16u;
        if (len <= 16u && (fb + 1u) * 16u <= len)     /* one row of 16: the hook measures that grid (the two-row
                                                       * layout of a longer pattern has its own, below) */
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS | AL_N(16), "footer step bars centred");
        /* (FASE 3) THE PAGE PIPS: with more than one page, the strip says how many there are and which one is on
         * screen -- the count the footer had nowhere else to put, in the 12 px the bars leave at the left. */
        if (pages > 1u) {
            uint32_t q;
            for (q = 0; q < pages; q++) {
                int32_t py = 2 + (int32_t)q * 3;
                cv_rect(3, py, 4, 2, q == fb ? T_ACCENT : T_RAISE);
                if (q == fb)
                    cv_rect(3, py, 4, 1, ux_mix(T_ACCENT, T_TEXT, 55));   /* the page's lit edge */
            }
        }
        /* (FASE 2 TIMING 2026-12-24) THE WHOLE PATTERN, NOT ONE PAGE OF SIXTEEN. Up to sixteen steps the strip is
         * exactly what it was. A longer pattern used to keep that geometry and show only the page on screen, so
         * steps 17..64 sat behind the page pips: the pattern could hold them and the strip could not show them.
         * From seventeen steps on it lays the pattern out in two rows of equal width, so every step of the pattern
         * is on screen at once; the bars narrow to fit (9 px down to 4) and the two rows share the same 16 px, so
         * nothing else of the footer moves. The cursor's page still owns the pips and the sounding step still
         * carries its mark, so the strip reads the same in both layouts and the touch targets stay 9 px wide where
         * the pattern is short. The step grid of the PATTERN page already shows all of them in four rows; this is
         * the strip at the bottom of every other page, which is where the player looks while playing. */
        if (len > 16u) {
            uint32_t si, col, cols = (len + 1u) / 2u;
            int32_t pitch = (int32_t)((224u - cols / 4u) / cols), bw = pitch - 2, x, y;
            if (bw > 9) bw = 9;                        /* short two-row patterns keep the 9 px bar */
            if (bw < 4) bw = 4;                        /* 64 steps: 4 px bars, still one per step */
            /* no AL_CELLS hook here: the two rows are one grid of `cols` cells, not the 16 of the single row, and
             * the sweep measured the hook against 16 (align.txt: "footer step bars centred" off -2.5 px on the
             * 32-step screens). The single row keeps its hook, unchanged, below. */
            for (si = 0; si < len; si++) {
                const step_t *st = &seq_steps(t)[si];
                uint16_t bc;
                col = si % cols;
                x = 12 + (int32_t)col * pitch + (int32_t)(col / 4u) + (pitch - bw) / 2;
                y = (int32_t)(si / cols) * 8;           /* two rows of 8: the bars 5 px, their mark 2 px */
                if (step_on(st)) {                     /* a note: the same three bands, five pixels deep */
                    bc = (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME;
                    cv_rrect(x, y + 1, bw, 5, 2, bc, T_BG);
                    cv_rect(x + 1, y + 2, bw - 2, 1, ux_mix(bc, T_TEXT, 70));
                    cv_rect(x + 1, y + 3, bw - 2, 2, ux_mix(T_BG, bc, 55));
                } else if (ux.chamfer && !ux.style) {   /* GAMMAWAVE: the boxed well, in the smaller cell */
                    cv_rrect(x, y + 1, bw, 5, 1, st->time == ST_TIE ? T_MID : T_SURF, T_BG);
                    cv_frame(x, y + 1, bw, 5, (si & 3u) == 0u ? T_RAISE : T_LINE);
                } else                                 /* empty: a stub at the foot of the cell, well below a
                                                        * note's bar, so the two never read alike (a tie: brighter) */
                    cv_rrect(x, y + 5, bw, 2, 1, st->time == ST_TIE ? T_MID : T_RAISE, T_BG);
                if (song.seq_mode && si == ui.cursor)
                    cv_rect(x, y + 6, bw, 2, T_ACCENT);      /* the step edited */
                else if (song.playing && si == seq_src(t, t->seq_idx))
                    cv_rect(x, y + 6, bw, 2, T_TEXT);        /* the step sounding */
            }
        } else
        for (i = 0; i < 16u; i++) {                   /* row 1: the sounding (or edited) page, 16 bars in 4 groups */
            uint32_t si = fb * 16u + i;
            int32_t sx = bar_x(i);                    /* (as the PATTERN page's, centred: x 12 .. 228) */
            const step_t *st = &seq_steps(t)[si];
            if (si >= len)
                continue;
            if (step_on(st)) {                        /* a note: a bar three bands deep, accented: the accent */
                uint16_t bc = (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME;
                cv_rrect(sx, 1, 9, 11, 2, bc, T_BG);
                cv_rect(sx + 1, 2, 7, 1, ux_mix(bc, T_TEXT, 70));     /* the crest, under the light */
                cv_rect(sx + 1, 3, 7, 2, ux_mix(bc, T_TEXT, 34));     /* its first fall */
                cv_rect(sx + 1, 8, 7, 3, ux_mix(T_BG, bc, 55));       /* and the foot, in its own shadow */
            } else if (ux.chamfer && !ux.style) {     /* GAMMAWAVE: boxed step matrix well */
                cv_rrect(sx, 2, 9, 10, 1, st->time == ST_TIE ? T_MID : T_SURF, T_BG);
                cv_frame(sx, 2, 9, 10, (i & 3u) == 0u ? T_RAISE : T_LINE);
                cv_rect(sx + 4, 6, 1, 2, (i & 3u) == 0u ? T_MID : T_RAISE);
            } else                                    /* empty: a stub (a tie: brighter) */
                cv_rrect(sx, 9, 9, 3, 1, st->time == ST_TIE ? T_MID : T_RAISE, T_BG);
            if (song.seq_mode && si == ui.cursor)
                cv_rect(sx, 14, 9, 2, T_ACCENT);        /* the step edited */
            else if (song.playing && si == seq_src(t, t->seq_idx))
                cv_rect(sx, 14, 9, 2, T_TEXT);          /* the step sounding */
        }
    }
    {   /* row 2: engine icon + name, sound, page title at the right with its icon before it (every page now:
         * graph's glyph, else family's, else generic); icons: their ink on the names' capitals */
        uint32_t pi = page_icon(pg), ei = FELUCCA_ICONS ? (glob ? ICON_X_SONG : engine_icon(ename)) : ICON_NONE;
        int32_t r = 232, tx, ex, need = text_w(&AF_S, pn), ew = text_w(&AF_S, ename);
        ex = 8 + (FELUCCA_ICONS ? 12 + 5 : 0) + (ew < 80 ? ew : 80);   /* (where the engine's name ends) */
        tx = r - text_w(&AF_S, ti) - (pi != ICON_NONE ? 16 : 0);
        if (!ui.home && pg->graph == GR_MOTION && tx - 12 - (ex + 10) < need) {
            str_cpy(ti + 4, ti + 10, sizeof ti - 4);    /* #93: "AUTOMATION 6/6" -> "AUTO 6/6" where the sound's name */
            tx = r - text_w(&AF_S, ti) - (pi != ICON_NONE ? 16 : 0);   /* would be cut (MENU > LARGE) */
        }
        /* (FASE 4) The sound's name had a few glyphs left on MENU > LARGE: SEQ's tools (PLAYHEADS,
         * PHRASES, STRETCH, MIXER, AUTO LIST, CHANCE) truncate "SAW LEAD" to "SAW..." and a project
         * called "NO NAME" to "NO NA...", because the page's title and its "n/m" index take the line.
         * The title gives up the INDEX first: "PLAYHEADS" still says where you are, the position is in
         * the keys and the strip, and the name the player came to read stays whole. The test is the name's
         * own width, not a fixed margin: where the name fits with the index in place, the index stays -- it
         * is how the page was counted in the first place. */
        {
            int32_t nx = 8 + (FELUCCA_ICONS && ei != ICON_NONE ? 17 : 0) + (ew < 80 ? ew : 80) + 10;
            if (tx - 12 - nx < need + 2 && str_len(ti) > 3) {
                int32_t q = (int32_t)str_len(ti) - 1, d;
                while (q > 0 && ti[q] != ' ')
                    q--;
                d = q + 1;
                while (ti[d] >= '0' && ti[d] <= '9')
                    d++;
                if (q > 0 && d > q + 1 && ti[d] == '/') {
                    ti[q] = 0;
                    tx = r - text_w(&AF_S, ti) - (pi != ICON_NONE ? 16 : 0);
                }
            }
        }
        x = 8;
        if (FELUCCA_ICONS) {
            if (ei != ICON_NONE)
                GFX_HOOK_ALIGN(0, 19 + AF_S_CAP_Y, 0, 19 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                               "footer icons on the names' line");
            x += cv_icon_eng(x, 19 + AF_S_CAP_Y, 0, AF_S_CAP_H, 12, ei, T_MID, T_BG) + 5;
        }
        x = title_3d(x, 19, &AF_S, ename, T_THEME, T_BG, 80);   /* (FASE 1/2) the engine's name, in relief */
        if (eng_age < 10u)                             /* (FASE 5) the engine change sweeps a lit rule */
            cv_rect(8, 31, (int32_t)(80u * (10u - eng_age) / 10u), 1, T_ACCENT);
        cv_free_text(x + 10, 19, &AF_S, pn, T_TEXT, T_BG, tx - 12 - (x + 10));
        if (pi != ICON_NONE) {
            GFX_HOOK_ALIGN(0, 19 + AF_S_CAP_Y, 0, 19 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                           "footer icons on the names' line");
            cv_icon_bands(tx, 19 + AF_S_CAP_Y, 0, AF_S_CAP_H, 12, pi, T_THEME, T_BG);
        }
        /* (FASE 2 TIPOGRAFÍA) THE PAGE'S NAME IS THE FOOTER'S TITLE. It keeps the 12 px face of the engine and
         * the sound beside it -- a taller face would re-do every width this row measures -- so its rank comes
         * from the light: the 3D face gives it its crest, and a lit rule under its own width says "this is the
         * page" without moving a glyph. */
        tx = r - text_w(&AF_S, ti);                    /* (FASE 1 2026-12-20) the title's LEFT edge: title_3d
                                                         * returns its pen after the text, so the rule below must
                                                         * not be anchored on its return value */
        title_3d(tx, 19, &AF_S, ti, T_TEXT, T_BG, 0);  /* (FASE 1/2) the page's name */
        /* (MINI FASE FX 2026-12-11) ONE ROW LOWER. At 30 the rule sat on the title's own ink -- the owner's
         * "hay una linea abajo de esa informacion, pero se superpone". At 31 it still touched the glyphs on the
         * 240 x 240 panel; at 33 the gap is two rows of the footer's own grid, and the rule stays inside it
         * (rows 0..33, H_FOOT 34).
         * (FASE 1 2026-12-20) THE RULE STARTED AT THE WRONG EDGE. title_3d() returns the pen AFTER the text, so
         * `tx` was the title's right end: the rule began at x=232 and only its first 8 px were on screen -- the
         * "almost completely cut" line the owner reported. It is anchored at the title's left edge now, keeps its
         * right end on 232, and runs the palette's own ramp from the page tone to the theme across four
         * segments (four ux_mix calls a frame, on one row: no per-pixel blend). */
        {
            int32_t lw = text_w(&AF_S, ti), k, seg = lw / 4;
            uint16_t c0 = ux_mix(T_BG, T_THEME, 42), c1 = T_THEME;
            for (k = 0; lw > 0 && k < 4; k++)          /* a title with no ink draws no rule */
                cv_rect(tx + k * seg, 33, k == 3 ? lw - 3 * seg : seg, 1, ux_mix(c0, c1, k * 100 / 3));
        }
    }
    cv_blit(0, Y_FOOT);
}
/* the EDIT layer's cards (ui_layer.c): ENG (the engine), No. (its sounds: KNOB 2's list), FAV, an empty card */
/* (FASE 1/3 ter, 2026-11-30) THE SCREEN'S OWN CARDS, OUT OF THE DISPATCHER. draw_columns was 13 956 B, and most
 * of it was one branch per screen: the four cards of AUTO LIST, of STEP CHANCE, of the MOTION page. They share
 * nothing but the buffer, so each one moves here as its own function with its own `val`. `cold` is the honest
 * attribute -- these run once a frame at most, and it lets the compiler spend size, not speed, on them. */
static __attribute__((noinline, cold)) void dc_events(void)
{
    const track_t *t = TSEL;
    char val[12];
    const char *unit;
    uint8_t idx[MOTION_MAX];
    uint32_t n = ev_rows(idx), r = ev_row(n), step, id;
    int16_t v;
    char nm[12];
    const param_desc_t *d;
    if (r < n) {
        const motion_event_t *e = &motion.event[idx[r]];
        fmt_int(val, (int32_t)r + 1);
        str_add_int(val, sizeof val, "/", (int32_t)n);
        step = MOTION_STEP(e);
        id = MOTION_ID(e);
        v = MOTION_VAL(e);
    } else {
        ev_fix();
        str_cpy(val, "ADD", sizeof val);
        step = ui.ev_step;
        id = ui.ev_id;
        v = id < P_COUNT ? motion_base_value(t, id) : 0;
    }
    draw_col(0, "ROW", val, VAL(0u));
    fmt_int(val, (int32_t)step + 1);
    draw_col(1, "STEP", val, r < n || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM);
    if (id >= P_COUNT || !ev_id_ok(t, id)) {
        draw_col(2, "PARAM", "--", T_DIM);
        draw_col(3, "VALUE", "--", T_DIM);
        return;
    }
    ev_name(t, id, nm);
    draw_col(2, "PARAM", nm, VAL(2u));
    d = track_desc(t, id);
    param_format(d, v, val, &unit);
    draw_column(3, r == n ? "VALUE" : (motion.event[idx[r]].param & MOTION_LOCK) ? "LOCK" : "AUTO", val, unit,
                r < n ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
}
/* (v3.4.27) THE STEP CARD, ONCE. The grid and the STEP page draw the same first card (the cursor over the
 * pattern's length), letter for letter: two copies of five calls were two copies of code in `ui (the rest)`. */
static void draw_step_card(void)
{
    char sn[8], sl[8];
    fmt_int(sn, (int32_t)ui.cursor + 1);
    str_kv(sl, 8, "/", TSEL->p[P_SLEN]);
    draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
}
static __attribute__((noinline)) void draw_columns(void)
{
    const page_t *pg = cur_page();     /* the page the cards are for: read once, the draw never moves it */
    const track_t *t = TSEL;           /* the selected track, once: a draw cannot move song.sel */
    uint32_t c;
    char val[12];
    const char *unit;
    (void)motion_mask(song.sel, card_mot_mask);       /* (PLAY OFF: no scan) */
    /* (1.3.2) THE SCREENS THAT OWN THE WHOLE BODY DO NOT DRAW THE CARD ROW. OVERVIEW, MIX and PERFORMANCE open
     * their own panel at Y_LABEL (13, the cards' own top) and paint it to 202; the four cards used to be drawn
     * under it, so their top band showed above the panel on every one of them and the render lint saw four
     * icons hidden in part by the panel below. Nothing sets a parameter on those screens (the graph says so
     * too), so the row is suppressed here, in the one place it is drawn, instead of covered up later. */
    if (ui.home && ui.home_view >= HV_OVERVIEW)
        return;
    if (ui.home) {
        for (c = 0; c < 4u; c++) {
            int16_t *vp;
            const param_desc_t *d = home_param(c, &vp);
            param_format(d, *vp, val, &unit);
            card_mot_of(vp);
            draw_column(c, d->label, val, unit, VAL(c), RATIO(d, enum_rank(d, *vp)), param_icon(d, *vp));
        }
        return;
    }
    if (pg->graph == GR_DXSND) {               /* EDIT > SOUND (ui_dx.c) */
        dx_cards(pg);
        return;
    }
    if (DX_KIT3(pg)) {                         /* (0.6.54) EDIT > KIT 3 */
        dx_kit3_cards();
        return;
    }
    if (pg->graph == GR_SONG) {
        uint32_t row = ui.song_row < CHAIN_ROWS ? ui.song_row : CHAIN_ROWS - 1u;
        int used = row < chain_config.count;
        if (ui.song_row >= song_end_row()) {            /* (0.6.22) the song's END: STOP / x2 .. x8 / LOOP */
            uint32_t e = SONG_END(&chain_config);
            draw_column(0, "ROW", "END", "", VAL(0u), -1, ICON_X_SONG);
            if (e == SONG_FOREVER) str_cpy(val, "LOOP", sizeof val);
            else if (e >= 2u) { val[0] = 'x'; fmt_int(val + 1, (int32_t)e); }
            else str_cpy(val, "STOP", sizeof val);
            draw_column(1, "END", val, "", VAL(1u), -1, ICON_LOOP);
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
            return;
        }
        if (row == chain_config.count) str_cpy(val, "ADD", sizeof val);
        else fmt_int(val, (int32_t)row + 1);
        draw_column(0, "ROW", val, "", VAL(0u), -1, ICON_X_SONG);
        if (used) { val[0] = (char)('A' + chain_config.row[row].slot); val[1] = 0; }
        else str_cpy(val, "--", sizeof val);
        draw_column(1, "SECT", val, "", used ? VAL(1u) : T_DIM, -1, ICON_X_PATTERN);
        if (used) fmt_int(val, chain_config.row[row].bars);
        else str_cpy(val, "--", sizeof val);
        draw_col(2, "BARS", val, used ? VAL(2u) : T_DIM);
        draw_column(3, "SCENE", used && song_idx.scene[song_cur][row].on ? "ON" : "--", "",
                    used && song_idx.scene[song_cur][row].on ? VAL(3u) : T_DIM, -1, ICON_MIX);   /* (JIANT) */
        return;
    }
    if (pg->graph == GR_SHAPE) {               /* (0.6.85) STRETCH REPEAT NUDGE, the LEN after */
        int32_t k = shp_k();
        uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
        val[0] = k > 0 ? 'x' : '/';
        fmt_int(val + 1, k > 0 ? k : -k);
        draw_column(0, "STRETCH", val, "", ui.act == 1u ? VAL(0u) : T_DIM, (int32_t)shp_i * 1000 / 13, ICON_X_REPEAT);
        if (shp_r < 7u) { val[0] = 'x'; fmt_int(val + 1, (int32_t)shp_r + 2); }
        else str_cpy(val, "TO 64", sizeof val);
        draw_column(1, "REPEAT", val, "", ui.act == 2u ? VAL(1u) : T_DIM, (int32_t)shp_r * 1000 / 7, ICON_X_PATTERN);
        draw_column(2, "NUDGE", "< >", "", VAL(2u), -1, ICON_ORDER);
        fmt_int(val, (int32_t)len);
        if (ui.act == 1u || ui.act == 2u) str_add_int(val, sizeof val, ">", (int32_t)shp_len());
        draw_col(3, "LEN", val, VAL(3u));
        return;
    }
    if (pg->graph == GR_FUGUE) {               /* (0.6.52) HEAD RATE DIR INTERVAL */
        const fg_set_t *f = &fg_set[song.sel % NTRK][fg_ui % FG_HEADS];
        fmt_int(val, (int32_t)(fg_ui % FG_HEADS) + 2);
        draw_column(0, "HEAD", val, "", VAL(0u), (int32_t)(fg_ui % FG_HEADS) * 500, ICON_X_PATTERN);
        draw_column(1, "RATE", N_FGRATE[f->rate % FG_NRATE], "", f->rate ? VAL(1u) : T_DIM, (int32_t)f->rate * 1000 / 9,
                    ICON_RATE);
        draw_column(2, "DIR", N_FGDIR[f->dir & 3u], "", f->rate ? VAL(2u) : T_DIM, (int32_t)(f->dir & 3u) * 333, ICON_ORDER);
        val[0] = f->ivl > 0 ? '+' : 0;
        fmt_int(val + (f->ivl > 0), f->ivl);
        draw_column(3, "INTVL", val, "DEG", f->rate ? VAL(3u) : T_DIM, (int32_t)(f->ivl + 14) * 1000 / 28, ICON_PITCH);
        return;
    }
    if (pg->graph == GR_COMP) {                /* (0.6.39) STEP TYPE and the TYPE's two values */
        const step_t *cs = &t->step[ui.cursor];
        uint32_t v = comp_view(), ca = comp_arg(cs), ct = comp_type(cs);
        static const char *const ORD[4] = {"UP", "DOWN", "UP-DN", "RND"};
        static const char *const DIVN[CT_NDIV] = {"STEP", "1/2", "1/3", "1/4", "1/6", "1/8"};
        fmt_int(val, (int32_t)ui.cursor + 1);
        draw_col(0, "STEP", val, VAL(0u));
        if (comp_slot() == 2u) {                       /* (0.6.82) WHEN: each component's loops, the step's LEN */
            static const char *const WN[4] = {"ALWAYS", "1:2", "2:2", "SKIP"};
            uint32_t k;
            for (k = 0; k < 2u; k++) {
                uint32_t c = k ? cs->comp2 : cs->comp, w = CW_OF(cs, k);
                draw_column(1u + k, k ? "B" : "A", c ? WN[w] : "-", "", c && w ? VAL(1u + k) : T_DIM, -1, ICON_PROB);
            }
            if (CT_LEN(cs)) { fmt_int(val, (int32_t)CT_LEN(cs)); str_cpy(val + str_len(val), "/16", 4); }
            else str_cpy(val, "GATE", sizeof val);
            draw_column(3, "LEN", val, "", CT_LEN(cs) ? VAL(3u) : T_DIM, -1, ICON_X_REPEAT);
            return;
        }
        draw_column(1, v >= COMP_ARPN && v <= COMP_ARPS ? "ARP" : "TYPE", COMP_NAMES[v], "", v ? VAL(1u) : T_DIM, -1,
                    v == COMP_CHANCE ? ICON_PROB : v == COMP_RATCH ? ICON_X_REPEAT : ICON_ARP);
        if (v == COMP_CHANCE) {
            fmt_int(val, (int32_t)step_chance(cs));
            draw_column(2, "CHANCE", val, "%", VAL(2u), -1, ICON_PROB);
        } else if (v == COMP_RATCH) {
            val[0] = 'x'; val[1] = (char)('0' + step_ratchet(cs)); val[2] = 0;
            draw_column(2, "RATCH", val, "", VAL(2u), -1, ICON_X_REPEAT);
        } else if (v == COMP_TRIG) {
            const uint8_t *c = CP_TRIGS[ca % CP_NTRIG];
            if (!c[0]) str_cpy(val, c[1] == 1u ? "FIRST" : "!1ST", sizeof val);
            else { val[0] = (char)('0' + c[0]); val[1] = ':'; val[2] = (char)('0' + c[1]); val[3] = 0; }
            draw_column(2, "COND", val, "", VAL(2u), -1, ICON_PROB);
        } else if (v > COMP_TRIG) {                    /* (0.6.42) the others' one value */
            static const char *const OCTN[6] = {"+1", "-1", "+1/2", "-1/2", "ALT", "RND"};
            int32_t a = (int32_t)ca;
            const char *lb = "", *un = "";
            val[0] = 0;
            switch (v) {
            case COMP_RAND: lb = "RANGE"; fmt_int(val, a); un = "DEG"; break;
            case COMP_OCT: lb = "MODE"; str_cpy(val, OCTN[a % 6], sizeof val); un = "OCT"; break;
            case COMP_TONAL: lb = "SHIFT"; a -= 7; val[0] = a < 0 ? '-' : '+'; fmt_int(val + 1, a < 0 ? -a : a); un = "DEG"; break;
            case COMP_BEND: lb = "BEND"; a -= 12; val[0] = a < 0 ? '-' : '+'; fmt_int(val + 1, a < 0 ? -a : a); un = "ST"; break;
            case COMP_ECHO: lb = "REPEAT"; val[0] = 'x'; fmt_int(val + 1, 2 + a % 7); break;
            case COMP_PULSE: lb = "EVERY"; fmt_int(val, 1 + a % 4); un = a ? "STEPS" : "STEP"; break;
            case COMP_JUMP: lb = "TO STEP"; fmt_int(val, (int32_t)CP_JTO(a) + 1); break;
            default: break;
            }
            if (lb[0]) draw_column(2, lb, val, un, VAL(2u), -1, ICON_X_REPEAT);
            else draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
        } else if (v != COMP_OFF) {
            draw_column(2, "ORDER", ORD[CP_ORD(ca)], "", VAL(2u), -1, ICON_ORDER);
        } else
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
        if (v >= COMP_ARPN && v <= COMP_ARPS) {
            uint32_t g = CP_RNG(ca);
            char un[8];
            val[0] = 'x'; fmt_int(val + 1, CP_RATES[CP_RATE(ca) % CP_NRATE]);
            fmt_int(un, v == COMP_ARPS ? CP_DEGS[g] : (int32_t)g + 1);
            str_cpy(un + str_len(un), v == COMP_ARPS ? " DEG" : " OCT", 5);
            draw_column(3, "RATE", val, un, VAL(3u), -1, ICON_X_REPEAT);
        } else if (v == COMP_JUMP || v == COMP_REV) {  /* (0.6.62) how often it turns the track */
            static const char *const TIMES[4] = {"ALWAYS", "x1", "x2", "1:2"};
            draw_column(3, "TIMES", TIMES[CP_TIMES(ct, ca)], "", CP_TIMES(ct, ca) ? VAL(3u) : T_DIM, -1, ICON_X_REPEAT);
        } else if (v == COMP_RATCH || v == COMP_ECHO) {   /* (0.6.82) the parts' spacing */
            draw_column(3, "DIV", DIVN[CT_DIV(cs) % CT_NDIV], "", CT_DIV(cs) ? VAL(3u) : T_DIM, -1, ICON_RATE);
        } else
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
        return;
    }
    if (pg->graph == GR_CHANCE) {              /* STEP CHANCE RATCH: the cursor step's, of all of it */
        const step_t *cs = &t->step[ui.cursor];
        int rplays = cs->time == ST_NOTE && (cs->n || cs->hit);   /* RATCH does nothing on a REST, a TIE, empty: DIM */
        fmt_int(val, (int32_t)ui.cursor + 1);
        draw_col(0, "STEP", val, VAL(0u));
        fmt_int(val, (int32_t)step_chance(&t->step[ui.cursor]));
        draw_column(1, "CHANCE", val, "%", VAL(1u), -1, ICON_PROB);   /* the die */
        val[0] = 'x';                                  /* x1 .. x4 */
        val[1] = (char)('0' + step_ratchet(&t->step[ui.cursor]));
        val[2] = 0;
        draw_column(2, "RATCH", val, "", rplays ? VAL(2u) : T_DIM, -1, ICON_X_REPEAT);
        draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
        return;
    }
    if (pg->graph == GR_EVENTS) {              /* AUTO LIST (ui_events.c): ROW STEP PARAM VALUE */
        dc_events();
        return;
    }
    if (pg->graph == GR_MOTION) {
        draw_column(0, "PLAY", motion_enabled(t) ? "ON" : "OFF", "", VAL(0u), -1, motion_icon());
        fmt_int(val, (int32_t)(motion_count(t) - motion_lock_count(t)));
        draw_column(1, "EVENT", val, "", T_MID, -1, ICON_NONE);
        fmt_int(val, (int32_t)motion_lock_count(t));   /* parameter locks (SEQ > STEP: a step held, a knob) */
        draw_column(2, "LOCK", val, "", T_MID, -1, ICON_NONE);
        draw_act_column(3, "CLEAR", T_MID, ICON_X_MOTION_DEL);
        return;
    }
    if (pg->graph == GR_TOOLS) {
        static const char *const labels[] = {"PAT", "SOUND", "ROW", "SONG"};
        static const uint8_t icons[] = {ICON_AUTO, ICON_AUTO, ICON_X_SONG, ICON_X_SONG};   /* ROW, SONG: the song's */
        for (c = 0; c < 4u; c++) draw_act_column(c, labels[c], VAL(c), icons[c]);
        return;
    }
    if (pg->scope == SC_TRK) {                 /* LEVEL PAN REV MUTE of the selected track */
        uint32_t lvl = trk_level(song.sel);
        param_format(&TP[P_LEVEL], (int32_t)lvl, val, &unit);   /* (0: OFF) */
        card_mot_of(&t->p[P_LEVEL]);
        draw_column(0, "LEVEL", val, unit, lvl && !t->p[P_MUTE] ? VAL(0u) : T_DIM, (int32_t)lvl * 1000 / 127, ICON_AUTO);
        param_format(&TP[P_PAN], t->p[P_PAN], val, &unit);
        card_mot_of(&t->p[P_PAN]);
        draw_column(1, "PAN", val, unit, VAL(1u), RATIO(&TP[P_PAN], t->p[P_PAN]), param_icon(&TP[P_PAN], t->p[P_PAN]));
        param_format(&TP[P_REV], t->p[P_REV], val, &unit);
        card_mot_of(&t->p[P_REV]);
        draw_column(2, "REV", val, unit, VAL(2u), RATIO(&TP[P_REV], t->p[P_REV]), ICON_AUTO);
        draw_col(3, "MUTE", t->p[P_MUTE] ? "ON" : "OFF", t->p[P_MUTE] ? T_ACCENT : VAL(3u));
        return;
    }
    if (pg->graph == GR_BROWSE) {
        /* (2026-12-11) THE COUNT IS THE LIBRARY'S, NOT THE VIEW'S. The card read preset_pos(), the filtered list:
         * a category (SELECT) or the favourites filter shrank "No." to that list's length, so the total moved as the
         * category was turned (1 / 309 became 1 / 19 on DRUM) and the card never said the 309 sounds the machine
         * holds. preset_all_pos() is the whole browsing list -- every shown engine's presets in ENGINE_ORDER, then
         * the used user presets -- and it does not look at either filter: the number runs 1 .. 309 and the limit
         * stays there whatever SELECT says. The list under it (preset_visible) keeps the filter: what is shown and
         * the count of what exists are two different questions. */
        uint32_t total, cur = preset_all_pos(&total);
        char u[8];
        if (cur < total) fmt_int(val, (int32_t)cur + 1);
        else str_cpy(val, total ? "--" : "NONE", 8);   /* (0.6.25: an empty list said "--/0") */
        str_kv(u, 8, "/", (int32_t)total);
        if (!total) u[0] = 0;
        draw_column(0, "No.", val, u, VAL(0u), -1, ICON_NONE);
        /* (FASE 2, 2026-12-20) eng_idx, as every other reader of the table: a track whose eng_req came from a
         * record the editors accept (a backup's own unpack writes the byte as it finds it) could hold up to 255,
         * and ENGINES[255] is a pointer read past the table -- `->name` then reads an address nothing maps. */
        draw_column(1, "ENG", ENGINES[eng_idx(t->eng_req)]->name, "", VAL(1u), -1,
                    engine_icon(ENGINES[eng_idx(t->eng_req)]->name));
        draw_column(2, "FAV", preset_favorite() ? "ON" : "OFF", "", VAL(2u), -1, ICON_X_STAR);
        /* (FASE 2) LIST says both filters: the category as the value (ALL when there is none) and FAV as the
         * unit while KNOB 4's favourites filter is on. KNOB 4 keeps toggling it, SELECT walks the categories */
        draw_column(3, "LIST", PCAT_NAME[pcat < PCAT_N ? pcat : 0u], favorites.filter ? "FAV" : "", VAL(3u), -1,
                    ICON_X_FOLDER);
        return;
    }
    if (pg->graph == GR_PATS) {                  /* PAT, then LOAD (a GO button) */
        uint32_t n = pat_count(), k = pat_pick();
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        draw_column(0, "PAT", tag, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
        draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
        draw_col(2, "", "", T_THEME);
        draw_col(3, "", "", T_THEME);
        return;
    }
    if (pg->graph == GR_SLOTS) {                 /* (0.6.12) PROJECT, SECT A-D, then LOAD and SAVE */
        uint32_t k = (uint32_t)song.g[G_SLOT] - 1u;
        int used = graph_project_used(k);
        fmt_int(val, (int32_t)song_cur + 1);
        draw_column(0, "PRJ", val, "", VAL(0u), (int32_t)song_cur * 1000 / (int32_t)(NSONG - 1u), ICON_X_SONG);
        val[0] = (char)('A' + (k & 3u)); val[1] = 0;
        draw_column(1, "SECT", val, "", VAL(1u), (int32_t)(k & 3u) * 1000 / 3, ICON_AUTO);
        draw_act_column(2, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", T_THEME, ICON_AUTO);
        return;
    }
    if (pg->graph == GR_USER) {                  /* SLOT, then three GO buttons */
        int used = up_used(ui.uslot);
        up_slot_label(val, ui.uslot);
        draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)ui.uslot * 1000 / (int32_t)(UP_SLOTS - 1u), ICON_AUTO);
        draw_act_column(1, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(2, "ERASE", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", T_THEME, ICON_AUTO);
        return;
    }
    if (pg->graph == GR_SLPIT) {                 /* (JIANT 0.6.3) STEP, its PIT, LEN, QNT */
        uint32_t id = G_SLP0 + (sl_ui_step & 15u);
        fmt_int(val, (int32_t)sl_ui_step + 1);
        draw_column(0, "STEP", val, "/16", sl_ui_step < (uint32_t)song.g[G_SLPLEN] ? VAL(0u) : T_DIM,
                    (int32_t)sl_ui_step * 1000 / 15, ICON_AUTO);
        param_format(&GP[id], song.g[id], val, &unit);
        draw_column(1, "PITCH", val, unit, song.g[id] ? VAL(1u) : T_DIM, RATIO(&GP[id], song.g[id]), ICON_AUTO);
        param_format(&GP[G_SLPLEN], song.g[G_SLPLEN], val, &unit);
        draw_column(2, "LEN", val, unit, VAL(2u), RATIO(&GP[G_SLPLEN], song.g[G_SLPLEN]), ICON_AUTO);
        param_format(&GP[G_SLPQ], song.g[G_SLPQ], val, &unit);
        draw_column(3, "QUANT", val, unit, VAL(3u), -1, ICON_AUTO);
        return;
    }
    if (pg->graph == GR_MSEQ) {                  /* (JIANT) STEP, its LVL, LEN, SLEW */
        uint32_t id = P_MS0 + (ms_ui_step & 15u);
        fmt_int(val, (int32_t)ms_ui_step + 1);
        draw_column(0, "STEP", val, "/16", ms_ui_step < (uint32_t)t->p[P_MSLEN] ? VAL(0u) : T_DIM,
                    (int32_t)ms_ui_step * 1000 / 15, ICON_AUTO);
        param_format(&TP[id], t->p[id], val, &unit);
        draw_column(1, "LEVEL", val, unit, VAL(1u), RATIO(&TP[id], t->p[id]), ICON_LEVEL);
        param_format(&TP[P_MSLEN], t->p[P_MSLEN], val, &unit);
        draw_column(2, "LEN", val, unit, VAL(2u), RATIO(&TP[P_MSLEN], t->p[P_MSLEN]), ICON_AUTO);
        param_format(&TP[P_MSSLW], t->p[P_MSSLW], val, &unit);
        draw_column(3, "SLEW", val, unit, t->p[P_MSSLW] ? VAL(3u) : T_DIM, RATIO(&TP[P_MSSLW], t->p[P_MSSLW]), ICON_GLIDE);
        return;
    }
    if (fop_page(pg->graph)) {                   /* (0.6.10) FM6: OP, then three of its bytes (ui_fm6op.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            uint32_t ic;
            int on;
            if (!fop_ok()) {                             /* (the engine changed before ui_draw left the page) */
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
                continue;
            }
            on = fop_card(c, &lb, val, &u, &r, &ic);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ic);
        }
        return;
    }
    if (pg->graph == GR_MOD) {                   /* SLOT, then that slot's SRC DST AMT */
        uint32_t id = P_M1SRC + 3u * mod_ui_slot;
        int32_t s = t->p[id], d = t->p[id + 1u], a = t->p[id + 2u];
        fmt_int(val, (int32_t)mod_ui_slot + 1);
        draw_column(0, "SLOT", val, "/8", VAL(0u), (int32_t)mod_ui_slot * 1000 / (NMSLOT - 1), mod_src_icon(MS_OFF));   /* (the mod icon) */
        draw_column(1, "SRC", N_MSRC[clamp(s, 0, MS_N - 1)], "", s ? VAL(1u) : T_DIM, -1, mod_src_icon(s));
        draw_column(2, "DEST", mod_dst_name(t, d), "", d ? VAL(2u) : T_DIM, -1, mod_dst_icon(t, d));
        param_format(&TP[id + 2u], a, val, &unit);
        draw_column(3, "AMT", val, unit, a ? VAL(3u) : T_DIM, RATIO(&TP[id + 2u], a), mod_src_icon(MS_OFF));
        return;
    }
    if (pg->graph == GR_ROLL && lock_held()) {   /* a step held: what KNOB 1..4 lock (ui_input.c lock_turn) */
        uint64_t held = lock_held();
        uint32_t st = 0;
        while (!((held >> st) & 1u))
            st++;                                       /* (the first step held: its values) */
        for (c = 0; c < 4u; c++) {
            uint32_t id = lock_id(c);
            const param_desc_t *d;
            int16_t v;
            int on;
            if (id == 0xFFu) {
                draw_col(c, "", "", T_THEME);
                continue;
            }
            d = track_desc(t, id);
            on = motion_lock_get(t, st, id, &v);
            if (!on)
                v = motion_base_value(t, id);      /* not locked: the sound's own, DIM */
            param_format(d, v, val, &unit);
            draw_column(c, d->label, val, unit, on ? VAL(c) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        }
        return;
    }
    if (pg->scope == SC_STEP && drum_track(t)) {   /* the grid: STEP LANE HIT ACC */
        const step_t *st = &seq_steps(t)[ui.cursor];
        uint32_t b = 1u << ui.lane, on = (step_lanes(st) & b) != 0u, ac = (step_accents(st) & b) != 0u;
        draw_step_card();
        draw_col(1, "LANE", drum_lane_txt(t, ui.lane, 0), VAL(1u));
        draw_col(2, "HIT", on ? "ON" : "--", on ? VAL(2u) : T_DIM);
        draw_col(3, "ACC", ac ? "ON" : "--", ac ? VAL(3u) : T_DIM);
        return;
    }
    if (pg->scope == SC_STEP && pg->id[0] == 8u) {   /* (0.6.88) SEQ > TIMING: STEP OFFSET REC Q HOLD */
        const step_t *st = &seq_steps(t)[ui.cursor];
        int32_t m = ST_MICRO(st), on = st->time == ST_NOTE && (st->n || st->hit), q = t->p[P_HRQ];
        uint32_t du = step_dur(st);
        char sn[8], mo[10], rq[8], ho[8];
        fmt_int(sn, (int32_t)ui.cursor + 1);
        if (!m) str_cpy(mo, on ? "GRID" : "--", sizeof mo);
        else { mo[0] = m < 0 ? '-' : '+'; fmt_int(mo + 1, m < 0 ? -m : m); str_cpy(mo + str_len(mo), "/32", 4); }
        fmt_int(rq, (q * 100 + 63) / 127);
        if (!du) str_cpy(ho, on ? "GATE" : "--", sizeof ho);      /* (FASE 4) the recorded length */
        else { fmt_int(ho, (int32_t)du); str_cpy(ho + str_len(ho), "/16", 4); }
        draw_col(0, "STEP", sn, VAL(0u));
        draw_column(1, "OFFSET", mo, "", on && m ? VAL(1u) : T_DIM, on ? (m + 16) * 1000 / 31 : -1, ICON_ORDER);
        draw_column(2, "REC Q", rq, "%", q < 127 ? VAL(2u) : T_DIM, q * 1000 / 127, ICON_X_PATTERN);
        draw_column(3, "HOLD", ho, "", on && du ? VAL(3u) : T_DIM, (int32_t)du * 1000 / 16, ICON_ORDER);
        return;
    }
    if (pg->scope == SC_STEP && pg->id[0] == 4u) {   /* (0.6.81) SEQ > NOTE: FOCUS PITCH MOVE LEN */
        const step_t *st = &seq_steps(t)[ui.cursor];
        uint32_t on = st->time == ST_NOTE && st->n, f = on && ui.pr_focus <= st->n ? ui.pr_focus : 0u, l = 1, len, full;
        char fo[8], pn[8], sn[8], ln[8];
        len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        while (on && l < len && seq_steps(t)[(ui.cursor + l) % len].time == ST_TIE) l++;
        if (!f) str_cpy(fo, on && st->n > 1u ? "CHORD" : "ALL", 8);
        else str_kv(fo, 8, "NOTE ", (int32_t)f);
        if (on) note_name(pn, st->note[f ? f - 1u : 0u]); else str_cpy(pn, "--", 8);
        fmt_int(sn, (int32_t)ui.cursor + 1);
        fmt_int(ln, (int32_t)l);
        draw_col(0, "FOCUS", fo, on ? VAL(0u) : T_DIM);
        draw_col(1, "PITCH", pn, on ? VAL(1u) : T_DIM);
        draw_column(2, "MOVE", sn, "<>", on ? VAL(2u) : T_DIM, -1, ICON_AUTO);
        full = on && l >= len;                         /* (FASE 2) the chain reaches the pattern's LEN: the note
                                                        * fills the loop. The column says so instead of leaving the
                                                        * player to guess whether the number is the note or the
                                                        * pattern: the note's length is in ST, and =LEN marks it */
        draw_column(3, "LEN", on ? ln : "--", on ? (full ? "=LEN" : "ST") : "", on ? VAL(3u) : T_DIM, -1, ICON_AUTO);
        return;
    }
    if (pg->scope == SC_STEP) {
        static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
        const step_t *st = &seq_steps(t)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0], l;
        for (l = NLANE; l-- > 0;)                         /* (lane hits count as their notes) */
            if ((st->hit >> l) & 1u) {
                cnt++;
                if (!st->n)
                    first = DRUM_LANE_NOTE[l];
            }
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_kv(u, 8, "+", (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char *const FLAG_N[4] = {"-", "ACC", "SLD", "A+S"};
            draw_step_card();
            draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
            draw_col(2, "TIME", TIME_N[st->time % 3u], VAL(2u));
            draw_col(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], VAL(3u));
        }
        return;
    }
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, c, &vp);
        if (!d || !d->label || d->label[0] == '-') {
            /* (FASE 7) A SLOT WITH NO PARAMETER SAYS SO. These cards were drawn with an empty label and value,
             * which a 240 px panel reads as an icon that failed to arrive -- the owner's "iconos faltantes" on
             * DLY 3/3 (two slots) and on M-WIDE (three). A dim em dash with no glyph and no gauge is what the
             * page means: no knob here. */
            draw_column(c, "--", "", "", T_DIM, -1, ICON_NONE);
            continue;
        }
        if (pg->id[c] == G_MIDI && pg->scope == SC_GLOBAL) {
            str_cpy(val, !usb.up ? "OFF" : usb.config ? "MIDI" : usb.setups ? "ENUM" : usb.sof_seen ? "BUS" : "WAIT", 12);
            unit = "USB";
            draw_column(c, "USB", val, unit, T_THEME, -1, ICON_AUTO);
            continue;
        }
        if ((act_cols() >> c) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        if (pg->id[c] == G_INFO && pg->scope == SC_GLOBAL) {
            fmt_int(val, (int32_t)(song.cpu_q8 * 100u / 256u));
            unit = "%";
        } else {
            param_format(d, *vp, val, &unit);
            if (sys_load && pg->scope == SC_GLOBAL &&   /* (0.6.29) LOAD LITE / ECO swaps it while it sounds */
                ((pg->id[c] == G_RTYPE && REV_LITE[sys_load % 3u][*vp <= 4 ? *vp : 0] != *vp) ||
                 ((pg->id[c] == G_DPIT || pg->id[c] == G_DSPRY) && *vp)))
                unit = N_LOAD[LOAD_ECO - sys_load % 3u];
            if (sys_load == LOAD_ECO && pg->scope == SC_TRACK && pg->id[c] == P_CHOR && *vp)
                unit = "ECO";                           /* (0.6.30) no chorus: the send goes nowhere */
        }
        card_mot_of(vp);                                /* (a global: never) */
        draw_column(c, d->label, val, unit, VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, enum_rank(d, *vp)),
                    param_icon(d, *vp));
    }
}


/* The power-on screen (main.c fm1_main; QG-1 v1.5, redesigned): the chamfered quantum frame with its accent
 * bracket, the wordmark in the block letters the QG logo is built from, and a spectrum rail that lights from
 * the left while the boot runs with the playhead on its leading edge. Under the frame, two lines: the
 * installed version, then the project's name. Nothing else is drawn, and nothing in it is a stored picture:
 * it is all rects and lines in the saved palette (settings_init runs before this), so it costs no frame
 * buffer and follows the theme. Written over SPL_WRITE ms by splash_write (MENU > ANIM OFF: whole at once);
 * SHORT draws it whole and holds it SPL_SHORT; OFF has no splash at all (main.c skips this entirely). */
#define SPL_WRITE 2500u                             /* (3.2) ms: the screen written (1100 -> 1500: the new sky needs
                                                     * a moment more, and the owner asked for about a second) */
#define SPL_HOLD 2000u                             /* (FASE 2/5) 2800 -> 2000: another 0.8 s off the boot, asked
                                                    * for again, and the write itself (SPL_WRITE) is untouched: the
                                                    * signature is still drawn over the same 2.5 s, the hold after it
                                                    * is what shrinks, and the hand-over (SPL_FADE) is unchanged. The
                                                    * clock now starts at the first pixel (main.c splash_step), so this
                                                    * 4.5 s is the whole splash and not the tail of init + 5.3 s. */                              /* (3.2) .. then shown whole (1200 -> 1600): 3.1 s from the
                                                     * switch to HOME, against 2.3 s. AUDIO, MIDI and the keys are
                                                     * already up before the first pixel: this is presentation only,
                                                     * SPL_FADE of the hold is the hand-over. */
#define SPL_FADE 380u                                /* (3.2) the last ms of the hold: the sky hands over to HOME */
#define SPL_SHORT 300u                              /* (QG-1 v1.5) MENU > STARTUP SPLASH SHORT: drawn whole and held
                                                     * this long, with no writing animation (OFF: main.c skips the
                                                     * splash entirely; the hardware init is the same in all three) */
#define SPL_SY 40                                   /* the art's canvas on the screen (240 x SPL_ART_H) */
#define SPL_ART_H 124                               /* .. 40 .. 163, the band ui_render measures for ink */
#define SPL_BARS 16                                 /* the rail's bars */
#define SPL_TY 182                                  /* the version's plate and the tagline under it */
static const char *const SPLASH_LINES[] = {FELUCCA_VERSION, "QUANTUM GAMMAWAVE // QG-1"};
static uint8_t spl_anim;                            /* main.c: 1 = the signature to be written (splash_write) */
static uint32_t spl_shown;                          /* (QG-1 v1.5) the art's signature actually on screen: splash_sig is
                                                     * a no-op while it matches, so the splash's hold does not rewrite a
                                                     * still 240x124 art every 4 ms. 0 = nothing trusted yet */
/* The QG block alphabet (no font hook side effects: it is a shape, not text). t is the stroke: 3 px on
 * the big word, 2 px on the small one, so both keep the same weight on a 240 px panel. (3.2) G and V
 * were missing, which is why GAMMAWAVE could only ever show "AMMAWE". */
static __attribute__((noinline)) void gw_logo_letter(char ch, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t t)
{
    int32_t mw = w / 2;
    if (t < 1) t = 1;
    if (t > w / 3) t = w / 3;
    if (ch == 'Q') {
        cv_rect(x, y, w, t, c);
        cv_rect(x, y, t, h - 2, c);
        cv_rect(x + w - t, y, t, h - 2, c);
        cv_rect(x, y + h - 2 - t, w, t, c);
        cv_line_t(x + mw, y + h / 2, x + w, y + h, c, 2);
    } else if (ch == 'U') {
        cv_rect(x, y, t, h, c);
        cv_rect(x + w - t, y, t, h, c);
        cv_rect(x, y + h - t, w, t, c);
    } else if (ch == 'A') {
        cv_rect(x, y + t, t, h - t, c);
        cv_rect(x + w - t, y + t, t, h - t, c);
        cv_rect(x + t, y, w - 2 * t, t, c);
        cv_rect(x + t, y + h / 2, w - 2 * t, t, c);
    } else if (ch == 'N') {
        cv_rect(x, y, t, h, c);
        cv_rect(x + w - t, y, t, h, c);
        cv_line_t(x + t, y, x + w - t, y + h, c, 2);
    } else if (ch == 'T') {
        cv_rect(x, y, w, t, c);
        cv_rect(x + mw - t / 2, y, t, h, c);
    } else if (ch == 'M') {
        cv_rect(x, y, t, h, c);
        cv_rect(x + w - t, y, t, h, c);
        cv_line_t(x + t, y + 1, x + mw, y + h / 2, c, 2);
        cv_line_t(x + w - t - 1, y + 1, x + mw, y + h / 2, c, 2);
    } else if (ch == 'G') {                             /* (3.2) C with the bar: the GAMMAWAVE's own */
        cv_rect(x, y, w, t, c);
        cv_rect(x, y, t, h, c);
        cv_rect(x, y + h - t, w, t, c);
        cv_rect(x + w - t, y + h / 2, t, h / 2, c);
        cv_rect(x + w / 2, y + h / 2, w / 2, t, c);
    } else if (ch == 'V') {
        cv_line_t(x, y, x + mw, y + h, c, t);
        cv_line_t(x + w - 1, y, x + mw, y + h, c, t);
    } else if (ch == 'W') {
        cv_rect(x, y, t, h, c);
        cv_rect(x + w - t, y, t, h, c);
        cv_line_t(x + t, y + h, x + mw, y + h / 3, c, 2);
        cv_line_t(x + w - t - 1, y + h, x + mw, y + h / 3, c, 2);
    } else if (ch == 'E') {
        cv_rect(x, y, t, h, c);
        cv_rect(x, y, w, t, c);
        cv_rect(x, y + h / 2 - t / 2, w - 2, t, c);
        cv_rect(x, y + h - t, w, t, c);
    }
}

/* (ETAPA 2) THE WORDMARK HAS VOLUME. A flat 3 px stroke on a 240 px panel reads as a stencil; the letters now
 * carry their own extrusion -- two steps down and to the right in the page's shadow -- and a lit top edge, so the
 * two words sit above the sky instead of on it. Four passes of the same glyph routine, no table, no texture, and
 * only while the splash is up: hv is the sheen the boot's own clock moves along the word (0 = none). */
static void gw_logo_3d(char ch, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t t, int32_t hv)
{
    /* (v3.3.40 splash) THREE STEPS OF EXTRUSION, NOT TWO. The word stood two pixels out of the sky and read as
     * a coloured print; the third step (and its own darker tone) makes the block's side a surface, so the letter
     * is a body with a lit face on top of it rather than a glyph with a shadow. The order is far face first, so
     * every nearer step paints over the one behind it. */
    uint16_t sh = ux_mix(c, T_BG, 80), mid = ux_mix(c, T_BG, 58), near = ux_mix(c, T_BG, 34);
    gw_logo_letter(ch, x + 3, y + 3, w, h, sh, t);      /* the extrusion, far face */
    gw_logo_letter(ch, x + 2, y + 2, w, h, mid, t);
    gw_logo_letter(ch, x + 1, y + 1, w, h, near, t);    /* .. and its near face */
    /* the bevel: the same strokes one row up in a lighter tone, with the face drawn one row down over them, so
     * each stroke keeps a lit top edge. The sheen (hv) is what makes that edge brighter as the boot's clock passes
     * over the word -- a glint that travels, not a keyframe of its own. */
    gw_logo_letter(ch, x, y, w, h, ux_mix(c, T_TEXT, 30 + (hv > 0 ? hv : 0)), t);
    gw_logo_letter(ch, x, y + 1, w, h - 1, c, t);
    /* (v3.3.40 splash) THE FOOT IS ONE ROW OF SHADE, NOT THREE. A first cut painted the face's last two rows in
     * its own shade and the stroke lost its bottom: QUANTUM read thinner than GAMMAWAVE. One row closes the
     * letter against its extrusion and leaves the face whole. */
    gw_logo_letter(ch, x, y + h - 1, w, 1, ux_mix(c, T_BG, 26), t);
}

/* Authentic QUANTUM GAMMAWAVE // QG-1 Wave-Surfing Boot Splash:
 *   - Chamfered Octagonal Quantum Frame with Top-Left Cyan Bracket
 *   - Upper Bay: Quantum Core Blazing Cyan/Amber + Orbiting Electron Rings
 *   - Lower Bay: Full 7-letter "QUANTUM" typography physically surfing along the glowing sine wave */
/* (QG-1 1.6) The splash, redrawn in the UI's own language: one SURF card with the theme's rule, the QG monogram
 * on the left, three waves writing themselves across it, and the rail of 16 segments along the bottom with the
 * playhead on its edge. No chamfer, no letters surfing, no stray bars: the old octagon and its dark bands read as
 * a different program and left black lines between the elements. It is still all rects, lines and discs in the
 * saved palette, and still nothing but a function of prog (and mono), so the hold does not redraw it. */
static const uint8_t SPL_BAR[SPL_BARS] = {10, 18, 26, 34, 28, 22, 30, 38, 30, 24, 18, 26, 32, 22, 16, 12};
static uint32_t spl_hash(uint32_t x)                 /* a cheap deterministic field: no RNG state */
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16);
}
/* the sky's own colour at canvas row ys (0..123) for a boot at prog: one expression, so a nebula or a
 * planet's halo is mixed ON the wash instead of over it (the rectangles the first cut left) */
static uint16_t spl_wash(uint32_t prog, int32_t ys)
{
    int32_t i = clamp(ys / 2, 0, 61), f = (int32_t)(prog * (uint32_t)(6 + i * 26 / 62) / 256u);
    if (ux.mono || settings.palette == UI_BW_INDEX)
        return T_BG;
    return ux_mix(T_BG, heat_col(10 + i * 26 / 62), 6 + f);
}
/* a nebula: an ellipse of dithered cloud whose density falls off to the sky at its rim, each row
 * mixed ON that row's wash. A rectangular dither (the first cut) leaves four straight edges. */
static void spl_cloud(uint32_t prog, int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t heat,
                      int32_t a, int32_t pct, int32_t seed)
{
    static const uint8_t BAY[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int32_t x, y, nx, ny, q, k;
    for (y = cy - ry; y <= cy + ry; y++) {
        uint16_t bg = spl_wash(prog, y), c = ux_mix(bg, heat, a);
        ny = (y - cy) * 256 / ry;
        for (x = cx - rx; x <= cx + rx; x++) {
            nx = (x - cx) * 256 / rx;
            q = nx * nx + ny * ny;
            if (q >= 65536)
                continue;
            k = (int32_t)BAY[((y + seed) & 3) * 4 + ((x + seed) & 3)];
            if (k * 100 / 16 < pct * (65536 - q) / 65536)
                cv_pset(x, y, c);
        }
    }
}
static uint32_t spl_ms = SPL_WRITE;                  /* (FASE 5) the last ms the art was written at, so a whole
                                                     * draw (draw_splash) and the boot's own frame agree */
static void splash_sig(uint32_t prog, uint32_t ms)
{
    int mono = ux.mono || settings.palette == UI_BW_INDEX;
    uint16_t card = mono ? T_BG : T_SURF, rule = mono ? T_TEXT : T_THEME;
    int32_t i, lit = (int32_t)(prog * SPL_BARS / 256u);
    /* the hand-over: its own step count once the boot reaches SPL_WRITE + SPL_HOLD - SPL_FADE, else 0 */
    uint32_t hand = SPL_WRITE + SPL_HOLD - SPL_FADE;
    uint32_t sig, tail = ms > hand ? ms - hand : 0u;
    /* (FASE 5) THE SKY KEEPS MOVING AFTER IT IS WRITTEN. prog is the boot's progress and it reaches 256 at
     * SPL_WRITE, so from there to the hand-over -- SPL_HOLD - SPL_FADE, 1.6 s -- the signature never moved
     * and the screen held the identical frame: the seconds the splash stood still. drv keeps counting once
     * the write is done, and it is what the stars, the ring, the moons, the rail and the dust read. */
    uint32_t live = ms > SPL_WRITE ? ms - SPL_WRITE : 0u;
    uint32_t drv = prog >= 256u ? 256u + live / 10u : prog;
    spl_ms = ms;
    /* (3.2) THE SPLASH IS HOME'S UNIVERSE, OPENING. The old frame was a plate with a wordmark, a core
     * and three waves -- a screen about a program. This one is the instrument's own sky: a deep field
     * that fades up, nebulae, forty stars in three depths, the name set in the QG block letters (both
     * words, not one), a power rail, a ringed planet that grows out of the name and then settles where
     * HOME's star sits, and a last 300 ms that hands the sky over to the panel. Every mark is a
     * function of the boot's progress (and, for those 300 ms, of the clock): no stored picture, no
     * allocation, no per-pixel trigonometry, and nothing in it is drawn twice while it holds.
     * sig: prog while the screen writes itself; the hand-over's own step while it hands over. */
    sig = 0x51470100u | (mono ? 1u : 0u) | (tail ? 0x80000000u | (tail & 0x1FFu) << 16 : prog << 8);
    if (!tail && live)                              /* (FASE 5) the hold is animated: 24 ms a step */
        sig ^= 0x8000u | ((live / 24u) & 0x7FFFu) << 16;
    if (sig == spl_shown)
        return;
    spl_shown = sig;
    cv_begin(240, SPL_ART_H, T_BG);

    /* 1. THE DEEP FIELD: a wash from near-black to a dark theme, two rows a step (62 rects, not 124
     * rows and not seven bands), lifted as the boot comes up. */
    /* Progress indicator removed for cleaner startup */
    /* (progress bars removed, nebula effects continue below) */
    /* 2. NEBULAE: three soft elliptical clouds, wider and brighter as the sky comes up, each row
     * mixed on its own wash so they never show an edge */
    if (!mono) {
        spl_cloud(prog, 52, 26, 46, 13, heat_col(60), 22 + (int32_t)prog / 22, 34, 3);
        spl_cloud(prog, 150, 18, 52, 11, heat_col(180), 20 + (int32_t)prog / 26, 30, 9);
        spl_cloud(prog, 118, 74, 74, 15, heat_col(20), 18 + (int32_t)prog / 30, 26, 6);
    }
    /* 3. FORTY STARS, three depths: the near ones bigger and brighter, each layer drifting at its own
     * speed; one in five wears a cross of light. */
    for (i = 0; i < 40; i++) {
        uint32_t h = spl_hash((uint32_t)i * 7u + 3u);
        int32_t depth = 1 + (int32_t)(h >> 29);
        int32_t sx = 6 + (int32_t)(((h >> 8) % 228u + (uint32_t)(drv * (uint32_t)depth / 7u)) % 228u);
        int32_t sy = 6 + (int32_t)(((h >> 16) % 112u + (uint32_t)(drv * (uint32_t)(depth + 1) / 40u)) % 112u);
        int32_t tw = (int32_t)((bg_sin(drv * 2600u + h * 700u) + 32768) >> 14);   /* 0..4, its own phase */
        uint16_t sc = mono ? (depth > 4 ? T_TEXT : T_DIM)
                           : ux_mix(T_BG, heat_col(70 + depth * 26 + (int32_t)((h >> 4) & 23) + tw), 40 + depth * 6);
        int32_t sz = depth >= 7 ? 2 : 1;
        cv_pset(sx, sy, sc);
        if (sz > 1)
            cv_pset(sx + 1, sy, ux_mix(T_BG, sc, 70));
        if ((h & 7u) == 1u) {                          /* the cross */
            cv_pset(sx - 1, sy, ux_mix(T_BG, sc, 60));
            cv_pset(sx + 1, sy, ux_mix(T_BG, sc, 60));
            cv_pset(sx, sy - 1, ux_mix(T_BG, sc, 60));
            cv_pset(sx, sy + 1, ux_mix(T_BG, sc, 60));
        }
    }
    /* (FASE 5) THE ART'S DUST: twelve motes drifting across the field at three speeds, so the sky has
     * something between the stars that the eye can follow. A pure function of drv: no pool, no state. */
    for (i = 0; i < 12; i++) {
        uint32_t h = spl_hash((uint32_t)i * 131u + 11u);
        int32_t span = 228;
        int32_t dx = 6 + (int32_t)(((h % (uint32_t)span) + drv * (1u + (h >> 9) % 3u) / 9u) % (uint32_t)span);
        int32_t dy = 8 + (int32_t)((h >> 14) % 100u);
        cv_pset(dx, dy, ux_mix(T_BG, mono ? T_DIM : bg_col(90 + (int32_t)((h >> 20) & 60)),
                               40 + (int32_t)((h >> 26) & 30)));
        if (h & 1u)
            cv_pset(dx, dy + 1, ux_mix(T_BG, mono ? T_DIM : bg_col(70), 28));
    }
    {   /* (FASE 5) AND A SHOOTING STAR: one every 1900 ms of the art's clock, 700 ms of flight, its head
         * brighter than its tail. It is the one mark on the screen that reads as time passing. */
        uint32_t cc = live % 1900u;
        if (prog >= 200u && cc < 700u) {
            int32_t t = (int32_t)cc, k;
            int32_t hx = 30 + t * 186 / 700, hy = 14 + t * 42 / 700;
            for (k = 0; k < 10; k++)
                cv_pset(hx - k * 2, hy - k / 2,
                        ux_mix(T_BG, mono ? T_TEXT : bg_col(235), 210 - k * 21));
        }
    }
    /* 4. THE NAME, in the QG block letters: QUANTUM large, GAMMAWAVE under it a size down, both rising
     * into place letter by letter. This is the splash's typography: 3 px strokes on a 240 px panel. */
    for (i = 0; i < 7; i++) {
        int32_t at = 6 + i * 5;
        if ((int32_t)prog >= at) {
            int32_t slide = (int32_t)prog - at, ly = 22 + (slide < 18 ? (18 - slide) / 3 : 0);
            /* (v3.3.40 splash) A GRADIENT ACROSS THE WORD, not one colour per word: each letter is lighter than
             * the one to its left, from the palette's theme to its text white, so QUANTUM reads as one lit object
             * with a direction instead of seven copies of the same colour. It keeps to the theme's hue: a first cut
             * ran the palette's whole heat ramp through the word and its yellow-green-cyan sweep made the letters
             * harder to read, not easier. MONO keeps its white. */
            gw_logo_3d("QUANTUM"[i], 58 + i * 17, ly, 13, 15,
                       mono ? T_TEXT : ux_mix(T_THEME, T_TEXT, 10 + i * 9), 3,
                       mono ? 0 : (int32_t)((drv / 9u + (uint32_t)i * 3u) % 40u < 9u ? 34 : 0));
        }
    }
    for (i = 0; i < 9; i++) {
        int32_t at = 42 + i * 4;
        if ((int32_t)prog >= at) {
            int32_t slide = (int32_t)prog - at, ly = 42 + (slide < 14 ? (14 - slide) / 4 : 0);
            gw_logo_3d("GAMMAWAVE"[i], 48 + i * 16, ly, 13, 13,
                       mono ? (i == 0 ? T_TEXT : T_DIM) : ux_mix(T_THEME, T_ACCENT, i * 127 / 8), 2,
                       mono ? 0 : (int32_t)((drv / 9u + (uint32_t)i * 2u) % 44u < 9u ? 30 : 0));
        }
    }
    /* 5. THE POWER RAIL under the name: it fills with the boot, and at the end an energy pulse runs the
     * whole width once (the name "switches on"). */
    cv_rect(60, 56, 120, 1, ux_mix(card, T_LINE, 90));
    if (prog > 60u) {
        int32_t w = (int32_t)(120u * (prog - 60u) / 196u);
        if (w > 120) w = 120;
        cv_rect(60, 56, w, 1, rule);
        if (prog < 256u)
            cv_rect(60 + w - 1, 55, 2, 3, mono ? T_TEXT : T_ACCENT);
    }
    {   /* the pulse: a bright bar sweeping the rail, once the name is whole */
        int32_t ph = (int32_t)prog - 210;
        if (ph > 0) {
            int32_t px = 60 + (ph * 120 / 46);
            if (px < 180)
                for (i = 0; i < 5; i++)
                    cv_rect(px - i * 2, 56, 1, 1, ux_mix(card, mono ? T_TEXT : bg_col(230), 200 - i * 34));
        }
    }
    /* 6. THE PLANET: HOME's own world, opening. A shaded disc with a ring and two moons, it grows from
     * 3 px to 18 as the boot completes -- the protagonist of the screen, the same body HOME draws --
     * and its ring turns. Behind it, the light of the star it will be. */
{
    int32_t pr = 3 + (int32_t)(prog * 15u / 256u), px = 120, py = 84;
    int32_t an = (int32_t)(drv * 6u) & 0xFFFF, k, j;
    /* (FASE 3) Two rings were drawn here before the body and then hidden behind it -- a 32-segment ring at pr+5..9
     * and an eight-point glow orbit, both with C99 // comments, the only ones in this file. The body's own glow
     * discs and the ring drawn after it already carry that depth, so they are gone: the planet looks the same and
     * the splash stops paying for a layer nobody sees. */
    // Planet body with enhanced shading - 3 layers for depth
    gw_disc(px, py, pr + 7, ux_mix(spl_wash(prog, py), mono ? T_RAISE : heat_col(70), 22 + (int32_t)prog / 10));
    gw_disc(px, py, pr + 4, ux_mix(spl_wash(prog, py), mono ? T_MID : heat_col(110), 36 + (int32_t)prog / 8));
    gw_disc(px, py, pr, mono ? T_MID : bg_col(150 + (int32_t)prog / 3));
    if (!mono) {
        // Lit side with gradient
        gw_disc(px - pr / 3, py - pr / 3, pr / 2, bg_col(170 + (int32_t)prog / 6));
        // Terminator line
        cv_rect(px - pr / 2, py + pr / 3, pr, 1, bg_col(90));
        // Subtle surface details - small pits/craters
        for (k = 0; k < 6; k++) {
            int32_t cx = px + (pr / 4 * bg_sin((uint32_t)(k * 10000 + drv * 37) & 0xFFFF) >> 15);
            int32_t cy = py + (pr / 4 * bg_sin((uint32_t)(k * 13000 + drv * 23) & 0xFFFF) >> 15);
            cv_pset(cx - 1, cy, bg_col(80));
            cv_pset(cx, cy, bg_col(90));
            cv_pset(cx + 1, cy, bg_col(80));
        }
    }
    // Ring: thicker, with gaps and variation
    for (k = 0; k < 32; k++) {
        int32_t a1 = (k * 65536 / 32 + an + k * 5000) & 0xFFFF;
        int32_t rx2 = pr + 11, ry2 = (pr + 11) * 35 / 100;
        int32_t qx = px + (rx2 * bg_sin((uint32_t)a1 + (k & 7) * 0x1000u) >> 15);
        int32_t qy = py + (ry2 * bg_sin((uint32_t)a1) >> 15);
        if (k & 1)
            cv_pset(qx, qy, mono ? T_TEXT : ux_mix(card, bg_col(210), 180));
    }
    // Two moons with independent orbits and enhanced paths
    for (k = 0; k < 2; k++) {
        int32_t a2 = (int32_t)(drv * (uint32_t)(15 + k * 8) + k * 30000) & 0xFFFF;
        int32_t km = pr + 25 + k * 10;
        int32_t mx = px + (km * bg_sin((uint32_t)a2 + 0x4000u) >> 15);
        int32_t my = py + (km * 40 / 100 * bg_sin((uint32_t)a2) >> 15);
        // Moon with terminator
        gw_disc(mx, my, 1 + k, mono ? T_TEXT : (k ? T_THEME : T_ACCENT));
        // Moon trail
        cv_line(px, py, mx, my, bg_col(60));
    }
}
    /* 7. THE HAND-OVER: the last SPL_FADE ms before HOME. The sky closes in, the rings of the world
     * open out, and the picture contracts toward the bay HOME draws the system in (x 52, y 92) so the
     * panel takes over from the same place. */
    if (tail) {
        int32_t f = (int32_t)(tail * 256u / SPL_FADE);
        if (f < 0) f = 0;
        if (f > 256) f = 256;
        int32_t rx = 14 + f * 90 / 256, ry = (14 + f * 90 / 256) * 2 / 3;
        for (i = 0; i < 3; i++)
            gw_orbit_ring(52, 84, rx + i * 12, ry + i * 8, ux_mix(card, mono ? T_TEXT : bg_col(160 + i * 30),
                                                                  60 + f / 4 + i * 20), 1);
        if (f > 60) {                                  /* the last frame: the star where HOME puts it */
            int32_t k = (f - 60) * 8 / 196;
            gw_disc(120 - (120 - 52) * (f - 60) / 196, 92 - 8 * (f - 60) / 196, 12 + k,
                    mono ? T_TEXT : bg_col(240));
        }
    }
    /* 8. THE READOUT: what is starting and how far it has got, in the smallest ink the panel has and
     * clear of the art (the two lines under the band carry the version and the project). */
    // splash readout removed;
    /* 9. THE RAIL: sixteen beveled blocks along the bottom, each filled as far as the boot has written,
     * and the playhead on its leading edge. It is the one thing that says how far the start has got. */
    cv_rect(12, 112, 216, 1, ux_mix(card, T_LINE, 90));
    for (i = 0; i < (int32_t)SPL_BARS; i++) {
        int32_t grow = 8 + (int32_t)(prog * 9u / 256u);
        int32_t h = 2 + SPL_BAR[i] * grow / 70;
        int32_t bx = 13 + i * 13;
        uint16_t bc = mono ? (i < lit ? T_TEXT : T_DIM)
                           : (i < lit ? ((uint32_t)i + 1u == (uint32_t)lit ? T_ACCENT : T_THEME) : T_LINE);
        gw_bevel(bx, 111 - h, 9, h, bc, ux_mix(bc, T_TEXT, 40), ux_mix(bc, T_BG, 45));
    }
    if (prog < 256u)
        gw_disc(13 + (int32_t)(prog * 196u / 256u), 116, 2, mono ? T_TEXT : T_ACCENT);
    else {   /* (FASE 5) the rail's light keeps running once the panel has finished writing */
        int32_t rp = (int32_t)(live % 780u);
        if (rp < 320) {
            int32_t rx = 60 + rp * 120 / 320;
            for (i = 0; i < 6; i++)
                cv_rect(rx - i * 2, 56, 1, 1, ux_mix(card, mono ? T_TEXT : bg_col(230), 200 - i * 30));
        }
    }
    cv_blit(0, SPL_SY);
}
static __attribute__((noinline)) void draw_splash(void)
{
    uint32_t k;
    /* Clear full 240x240 frame with authentic theme background to eliminate any black line artifacts */
    lcd_fill(0, 0, 240, 240, T_BG);
    cv_begin(240, 40, T_BG);
    cv_rect(0, 0, 240, 40, T_BG);
    /* (FASE 3) THE TWO LINES WERE GREY ON BLACK, the version the dimmer of the two. Here the version is the one
     * line that is lit (it is what the panel is telling you it just booted), the tagline sits under it, and a rule
     * between them runs from the theme to the accent -- the same two inks the wordmark above is made of. */
    /* (v3.3.40) THE VERSION IS A SIZE DOWN. At AF_M (15 px) the number sat as tall as the wordmark and the
     * owner asked for it smaller: AF_S (12 px), still the lit line of the two, two pixels lower so the rule
     * keeps its air above it. The tagline stays AF_S and the band is unchanged. */
    cv_text_in(0, 3, 240, &AF_S, SPLASH_LINES[0], T_TEXT, T_BG);
    for (k = 0; k < 12u; k++)
        cv_rect(88 + (int32_t)k * 5, 21, 5, 1, ux_mix(T_LINE, T_ACCENT, (int32_t)k * 127 / 11));
    cv_text_in(0, 24, 240, &AF_S, SPLASH_LINES[1], T_MID, T_BG);
    cv_blit(0, SPL_TY);
    spl_shown = 0;                                  /* the frame was just cleared under it: write the art again */
    /* (1.4) THE SPLASH ANIMATION IS NOT MENU > ANIM. That bit is about values (rolling digits, glides: ui.c
     * ANIM_SNAP); it was also gating the boot art, so a unit with ANIM OFF -- which is how the owner's unit was
     * set -- drew the whole splash at once and STARTUP SPLASH FULL looked exactly like SHORT, a still picture.
     * The mode alone decides now: FULL writes the art on, SHORT draws it whole. */
    splash_sig(spl_anim ? 0u : 256u, spl_ms);
    lcd_sync();
}
/* main.c's splash loop: the screen as written ms after the start */
static void splash_write(uint32_t ms)
{
    /* (1.4) only the mode: MENU > ANIM OFF no longer freezes the boot art (see draw_splash) */
    if (!spl_anim)
        return;
    splash_sig(ms >= SPL_WRITE ? 256u : ms * 256u / SPL_WRITE, ms);
    lcd_sync();
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything, the menu and the dialogs too */
static __attribute__((noinline)) void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "UPDATE MODE IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    {   /* the two keycaps held, and what letting go does */
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
        x = cv_keycap(x, 1, KC_OCTDN, T_KEY, T_INK, T_BG) + 3;
        cv_key_hint(x, 1, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
        cv_blit(0, 149);
        lcd_sync();
    }
    ui.force = 0;
}

/* the count-in (seq.c, MENU > COUNT-IN; 1.1, Discussion #131): over the page until the sequencer starts. Its bar's four
 * beats counted down, 4 3 2 1, in four cells (the beat now filled THEME, those gone dim), with 2 BARS which bar it is;
 * PLAY stops it. Drawn again on each beat (seq.c's state; the header stays live) */
#define CI_Y 88                                       /* the cells: 4 x 48 px, 8 px apart, 72 tall */
#define CI_H 72
static __attribute__((noinline)) void draw_countin(void)
{
    static uint32_t shown;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 44, 240, &AF_M, "COUNT-IN", T_TEXT, 1);
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    draw_text_box(0, 66, 240, &AF_S, sub, T_MID, 1);
    cv_begin(216, CI_H, T_BG);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)j * 56;
        char d[2] = {(char)('4' - j), 0};
        int now = j == e % 4u, gone = j < e % 4u;
        uint16_t fill = now ? T_THEME : T_SURF;
        if (ux.style && !now) {                       /* LINE: no SURF card, a 1 px rule round it */
            cv_rrect(x, 0, 48, CI_H, 8, T_RULE, T_BG);
            cv_rrect(x + 1, 1, 46, CI_H - 2, 7, T_BG, T_RULE);
        } else
            cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG);
        GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
        cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);   /* its own fill, not cv_pill: y is the cell's, not the pill's */
    }
    cv_blit(12, CI_Y);
    draw_text_box(0, CI_Y + CI_H + 14, 240, &AF_S, "RECORDING STARTS AFTER 1", T_MID, 1);
    {   /* PLAY stops it */
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
        cv_key_hint(x, 1, KC_PLAY, "STOP", 1, T_BG);
        cv_blit(0, 206);
        lcd_sync();
    }
    ui.force = 0;
}

/* the OCT- / OCT+ dialog: what it does (ui.confirm, ui.confirm_trk) on two lines, on a surface */
#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR TRACK 1?", 24);
        a[12] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_PROJ:
        str_cpy(a, "OVERWRITE PROJECT A?", 24);
        a[18] = (char)('A' + (k & 3u));
        if (!project_name(k & 3u, b) || !b[0])          /* the project's name, else what SONG plays from it */
            str_cpy(b, "SONG PATTERN CHANGES", 24);
        break;
    case CF_DEL_ROW:
        str_cpy(a, "DELETE SONG ROW?", 24);
        break;
    case CF_CLEAR_SONG:
        str_cpy(a, "CLEAR SONG ORDER?", 24);
        break;
    case CF_CLEAR_PROJ:                              /* (1.2.1-GW, issue #22) SAVE > TOOLS 7 */
        str_cpy(a, "CLEAR PROJECT 1?", 24);
        a[14] = (char)('1' + song_cur % 9u);
        str_cpy(b, "A-D + SONG. NO UNDO", 24);
        break;
    case CF_INIT_SOUND:
        str_cpy(a, drum_track(TSEL) ? "INIT SOUND + KIT?" : "INITIALIZE SOUND?", 24);
        break;
    case CF_CLEAR_ALL:
        str_cpy(a, "CLEAR ALL SEQUENCES?", 24);
        break;
    case CF_CPU_TEST:                                /* (0.6.83) SAVE > TOOLS 6 */
        str_cpy(a, "BUILD CPU TEST SONG?", 24);
        str_cpy(b, "UNDO AFTER: GLO + G4", 24);
        break;
    case CF_INIT_SYS:                                /* (0.6.40) SAVE > TOOLS 5 */
        str_cpy(a, "NEW PROJECT?", 24);
        str_cpy(b, "UNDO AFTER: GLO + G4", 24);
        break;
    case CF_DICE_SOUND:                              /* (0.6.65) EDIT + SELECT: heard already */
    case CF_DICE_SEQ:                                /* (0.6.67) SEQ / LFO / FX + SELECT */
    case CF_DICE_LFO:
    case CF_DICE_FX:
        str_cpy(a, ui.confirm == CF_DICE_SEQ ? "KEEP DICED SEQ?" : ui.confirm == CF_DICE_LFO ? "KEEP DICED LFO?" :
                   ui.confirm == CF_DICE_FX ? "KEEP DICED FX?" : drum_track(TSEL) ? "KEEP DICED KIT?" : "KEEP DICED SOUND?", 24);
        str_cpy(b, "SELECT: DICE AGAIN", 24);
        break;
    case CF_DICE_ALL:                                /* (0.6.21) HOME + SELECT */
        str_cpy(a, "DICE EVERYTHING?", 24);
        str_cpy(b, "UNDO AFTER: GLO + G4", 24);
        break;
    case CF_RECALL_SOUND:
        str_cpy(a, drum_track(TSEL) ? "RECALL SOUND + KIT?" : "RECALL SAVED SOUND?", 24);
        break;
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR T1 AUTOMATION?", 24); a[7] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_USER:
        str_cpy(a, "OVERWRITE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        up_name(k, b);                               /* the sound stored there */
        break;
    case CF_ERASE_USER:
        str_cpy(a, "ERASE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        up_name(k, b);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE T1 SEQUENCE?", 24);
        a[9] = (char)('1' + k % NTRK);
        pat_label(pat_pick(), tag, b);               /* with the pattern picked */
        break;
    }
    default:
        str_cpy(a, "CLEAR T1 SEQUENCE?", 24);     /* the header (T1..T4) is hidden */
        a[7] = (char)('1' + k % NTRK);
        break;
    }
}
static __attribute__((noinline)) void draw_gen(void);                             /* (0.6.91) gen.c: the GEN screen */
static __attribute__((noinline)) void draw_confirm(void)
{
    char a[24], b[24];
    const aafont_t *tf = &AF_M;
    int dk = ui.confirm >= CF_DICE_SOUND && ui.confirm <= CF_DICE_FX;
    const char *no = dk ? "CANCEL" : "NO", *yes = dk ? "OK" : "YES";
    if (ui.confirm == CF_DICE_ALL) { draw_gen(); return; }
    confirm_text(a, b);
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    cv_begin(DLG_W, DLG_H, T_BG);                     /* a SURF card: warning, the question, the detail, two buttons */
    if (ux.style)                                     /* LINE: no card, a 1 px rule round it */
        cv_rrect(0, 0, DLG_W, DLG_H, 8, T_RULE, T_BG);
    cv_rrect(!!ux.style, !!ux.style, DLG_W - 2 * !!ux.style, DLG_H - 2 * !!ux.style, 8 - !!ux.style, T_SURF,
             ux.style ? T_RULE : T_BG);
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog icon centred");
    cv_icon_in(0, 12, DLG_W, 0, 16, ui.confirm == CF_CLEAR_MOTION ? ICON_X_MOTION_DEL : ICON_X_WARN, T_ACCENT, T_SURF);
    if (text_w(tf, a) > DLG_W - 16)
        tf = &AF_S;
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog question centred");
    cv_text_in(0, 34, DLG_W, tf, a, T_TEXT, T_SURF);
    if (b[0]) {
        char f[32];
        text_fit(f, sizeof f, b, &AF_S, DLG_W - 16);    /* a name: free text */
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog detail centred");
        cv_text_flags(ink_in(&AF_S, f, DLG_W), 56, &AF_S, f, T_MID, T_SURF, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
    }
    cv_rrect(10, 80, 90, 26, 6, T_RAISE, T_SURF);     /* OCT-: NO */
    GFX_HOOK_ALIGN(10, 80, 100, 106, AL_HV | AL_N(2), "dialog button NO");
    cv_key_hint(10 + HALF_UP(90 - kh_ink(KC_OCTDN, no)), 80 + HALF_UP(26 - KC_H), KC_OCTDN, no, 1, T_RAISE);   /* (ink centred) */
    cv_rrect(108, 80, 90, 26, 6, T_THEME, T_SURF);    /* OCT+: YES (on the THEME fill: an INK keycap, THEME label) */
    {
        int32_t x = 108 + HALF_UP(90 - kh_ink(KC_OCTUP, yes));
        GFX_HOOK_ALIGN(108, 80, 198, 106, AL_HV | AL_N(2), "dialog button YES");
        x = cv_keycap(x, 80 + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
        cv_text_on(x + KH_GAP, 80 + HALF_UP(26 - KC_H) - 1, &AF_S, yes, T_INK, T_THEME);
    }
    cv_blit(DLG_X, DLG_Y);
}

/* the stored STYLE (ui_style: the menu, a settings import, a restore) into gfx.c's copy: the tokens again, all redrawn */
static void style_apply(void)
{
    if (ui_style > ST_LINE)                             /* 2, the retired PIXEL: LINE; unknown: FLAT */
        ui_style = ui_style == 2u ? ST_LINE : ST_FLAT;
    if (ux.style != ui_style) {
        ux.style = ui_style;
        palette_set(settings.palette);
        ui.force = 1;
    }
}

static void ui_draw_page(uint32_t counting);
static void ui_draw(void)
{
    static uint8_t counting;
    style_apply();
    {   /* (this round) A SKIN CHANGE REPAINTS EVERY BAND, NOT ONLY THE PANEL'S ROWS. palette_set() already
         * forgets the rows the panel holds, but a band whose own signature did not include the palette could
         * still decide "nothing changed" and leave its old-coloured rule on the glass -- the line across the
         * middle of the settings screen. The change is detected here, once, whatever path made it (MENU > COLOR,
         * STYLE, a restored setting), and every cache that can skip a band is invalidated before the frame. */
        static uint32_t skin_was = 0xFFFFFFFFu;
        uint32_t skin_now = (uint32_t)settings.palette * 4u + (uint32_t)(ui_style & 3u);
        if (skin_now != skin_was) {
            skin_was = skin_now;
            ui.force = 1;
            ui.head_sig = ui.foot_sig = ui.graph_sig = ~0u;
            ui.menu_sig = 0;
            /* (v3.4.13) THE BODY IS CLEARED IN THE NEW BACKGROUND BEFORE ANY BAND REPAINTS IT. HOME's three
             * views draw their 240 x 176 body in three panel windows -- a 6-row cap and two 88-row passes,
             * because the canvas holds 240 x 124 -- and each one goes out on SPI as soon as it is drawn. On a
             * skin change all three are repainted, so between the first write and the last the panel showed a
             * new-palette strip beside an old-palette one: coming from a pale skin (ICE, STEEL) to THERMAL's
             * black, that is a celeste band that crosses the screen -- the flicker the owner reported. One fill
             * of the whole body in the new T_BG first makes every intermediate state the new background instead
             * of the previous palette, and the bands then paint on top of it. It costs one write per skin change
             * (never per frame), it changes no drawing, and it turns no animation off. */
            lcd_fill(0, Y_LABEL, 240, Y_FOOT - Y_LABEL, T_BG);
            gfx_forget();                    /* the fill covered rows the row table still vouched for */
        }
    }
    ann_ui();                                       /* (FASE 3, #105) the screen reader: silent unless one listens */
    /* (QG-1 v1.5) the full-screen visualizer belongs to HOME alone. open_global() used to leave ui.home_viz
     * set with ui.home == 0, and every consumer of the flag then drew the visualizer over a page: draw_frame
     * dropped the rules, and ui_draw_page skipped draw_columns() / draw_graph() altogether, so the section did
     * not change and nothing on it (the CPU LOAD row of GLO > MONITOR included) could ever update. Fixed at
     * open_global(); this makes the state unreachable for any other setter, before anything reads it. */
    if ((ui.home_viz || ui.home_view) && !ui.home) {   /* (3.0) home_view too: leaving HOME puts its screens away */
        ui.home_viz = 0;
        ui.home_view = HV_HOME;
    }
    ui.frame++;
    /* (FASE 2/8) THE BAY'S WAVE EXPIRES ON THE CLOCK, not on a redraw: with ANIM OFF (or any static screen)
     * the bay is not redrawn every frame, and a stamp cleared only inside gw_draw_forge_bay would wait for the
     * next redraw. Nothing would be drawn (the age is past the half second), but the flag would linger. */
    if (ui.bay_wave && ui.frame - ui.bay_wave >= 30u)
        ui.bay_wave = 0;
    if (counting != (uint8_t)seq_counting()) {          /* a count-in began or ended: the page drawn again after it */
        counting = (uint8_t)seq_counting();
        ui.force = 1;
    }
    if (!scr_frame())                                   /* MENU > SCREEN OFF: dark (or waking), nothing drawn */
        return;
    ui_draw_page(counting);
    ui.sel_only = 0;                                    /* (v1.5.5) the flag is about this redraw only */
    scr_shown();
}
static uint16_t master_drawn_q12 = 0xFFFFu;   /* (v3.4.10) the level the last drawn frame saw */
static void ui_draw_page(uint32_t counting)
{
    static uint8_t menu_was;                           /* (closing the menu: the page under it was not drawn) */
    /* (3.1.5) A PAGE CHANGE REPAINTS THE BANDS. The header, the cards and the footer are caches: they draw only
     * when their signature changes, and when another page had cleared those rows -- or when a pop-up consumed
     * ui.force before them -- the strip stayed blank until the BPM, the battery or a knob happened to move.
     * The page the panel is showing is part of that state now, so arriving anywhere (HOME included) redraws
     * the three bands. */
    {
        static uint32_t page_was = 0xFFFFFFFFu;
        uint32_t page_now = (uint32_t)ui.page * 64u + (uint32_t)ui.home * 32u + (uint32_t)ui.home_view * 8u +
                            (uint32_t)(ui.home_viz ? 4u : 0u) + (uint32_t)(ui.menu ? 2u : 0u) + (uint32_t)ui.layer;
        if (page_now != page_was) {
            page_was = page_now;
            ui.force = 1;
            ui.head_sig = ui.foot_sig = ui.graph_sig = ~0u;
        }
    }
    if (menu_was && !ui.menu)
        ui.force = 1;
    menu_was = (uint8_t)ui.menu;
    /* (v1.5.5) THE PRESET POP-UP'S END, BEFORE THE PANEL IS DRAWN. The 1.5 s HUD paints over the graph, and its box
     * is the graph's, not a band's: when it goes, the panel AND every column must be painted again in this very frame.
     * It used to clear the graph's signature only -- and after the graph, so the columns' own stamps ("nothing changed
     * in this one") kept the preset's name over the MIXER's dB zone for good (ui_render --regions, case A). */
    /* (v3.3.41) ONE WINDOW, NOT TWO. The HUD is drawn while its age is under 1 500 ms (ui_graph's
     * graph_preset_pop_in_panel), and the close here waited for 1 700 -- so for 200 ms the card was no longer
     * painted while this function still believed it was up: the columns' stamps skipped their rows and the
     * preset's name stayed over the MIXER's dB zone (ui_render --regions, case A: 17 850 px). The window is the
     * 1.5 s it always said it was. */
    if (ui.preset_pop_ms && (uint32_t)(fm1_ms - ui.preset_pop_ms) >= 1500u) {
        ui.preset_pop_ms = 0;
        graph_invalidate();
    }
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (ui.menu) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (counting && !ui.confirm && !name_on()) {        /* the count-in: over the page (and a layer) */
        draw_countin();
        draw_head();
        return;
    }
    if (ui.confirm) {                                   /* the OCT- / OCT+ dialog */
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();                                    /* recording remains visible over confirmations */
        return;
    }
    if (name_on()) {                                    /* NAME: a user preset's or a project's (ui_name.c) */
        name_draw();
        return;
    }
    if (ui.layer || mac_latch) {                        /* a layer's map over the page (ui_layer.c); (JIANT 0.4) the MACRO
                                                         * layer latched: its cards (no layer open) */
        uint8_t hm = !ui.layer;
        static uint8_t hm_was;
        if (hm != hm_was)
            ui.force = 1, hm_was = hm;
        if (hm)
            ui.layer = LAYER_MACRO;
        if (ui.force)
            draw_frame();
        draw_head();
        draw_layer();
        if (hm)
            ui.layer = 0;
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    if (!ui.home && !page_visible(ui.page)) {          /* an OP page of a track that is not DIGITAL (without
                                                         * FELUCCA_FM4: any track): EDIT 1 */
        ui.page = (uint8_t)page_first(FAM_EDIT);
        page_entered();
    }
    cursor_fix();
    if (ui.force && !ui.sel_only)                       /* (v1.5.5) a track change repaints each band by its own
                                                         * signature; clearing the frame under them wrote 240 x 240
                                                         * px that the bands then painted again (ui_render
                                                         * --regions, case C) */
        draw_frame();
    /* (v3.5.18) NO STAGE STORES HERE. main.c brackets this call as 5 DRAW, and its own numbers are 3 SONG and
     * 4 FLASH: the 3/4/5/6 this function wrote meant head, body, graph, foot and made the record name the wrong
     * step (6 had no name at all) -- a diagnostic that lies is worse than none. The fault tail copies the word,
     * so 5 DRAW is what the red screen shows for a fault anywhere in this function. */
    draw_head();
    if (ui.home_viz) {
        /* Full screen visualizer replaces cards and standard graph */
        cv_oy = 0;
        graph_home_viz(ACC);
    } else if (ui.home && ui.home_view >= HV_OVERVIEW) {
        /* (3.0) OVERVIEW / SYSTEM: the same whole body, its own panel, no cards (they set a parameter, and
         * neither screen has one) */
        cv_oy = 0;
        graph_home_view(ACC);
    } else {
        draw_columns();
        draw_graph();
        if (ui.preset_pop_ms && (uint32_t)(fm1_ms - ui.preset_pop_ms) < 1500u) {
            /* Transient 1.5s compact translucent HUD preset popup over current page. It rode the panel's canvas
             * when draw_graph drew it this frame (v1.7.20: one send per row); a cached panel needs its own. */
            if (graph_pop_frame != ui.frame)
                graph_preset_pop();
        } else if (ui.preset_pop_ms) {                 /* (v1.5.5) the end is handled at the top of this function */
            ui.preset_pop_ms = 0;
            graph_invalidate();
        }
    }
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {     /* the second message (ui_notices) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    draw_foot();                                       /* (FASE 5/9) at once: its title and steps are the page's
                                                        * own name, so no flash over them delays the screen */
    ui.force = 0;
}
