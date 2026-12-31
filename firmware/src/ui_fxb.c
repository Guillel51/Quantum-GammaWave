/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (6.1, 6.4, FASE 4) FX > BUSES: the routing console. One page that shows the chain the audio actually takes --
 * the track's sends, the three global buses (delay, reverb, chorus), the slicer on its bus, the drum bus's punch
 * and the master -- and lets the four knobs edit whichever link is selected: KNOB 1 walks TRACK / BUSES / DLY /
 * REV / CHO / SLI / PCH / MST, and KNOB 2..4 are that link's own parameters, the same ids the other FX pages
 * edit (params.c, page_desc). Nothing here is a new DSP stage: every figure is read from the parameter the
 * engine plays and every meter from the peak fx.c measured for that bus (fx_vu), so a block that is off draws
 * no activity and a busy one draws its own signal.
 *
 * (FASE 4) THE PAGE WAS REBUILT AGAIN, and this time the width was the point. The 6.4 cut put six 76 x 40
 * blocks in three columns and left the bottom third of the canvas empty, with a caption line ("1 CHAIN
 * 2-4 PARAMS") under them doing the work of a legend nobody reads twice. Now:
 *   - the chain is a single row of eight 27 px cells, each with the bus's own icon and a three-letter name, and
 *     a dot that travels that row while signal is moving through it: the path is read, not guessed;
 *   - the six blocks are two columns of 116 x 34, so a drawing is three times wider than before (an echo
 *     train, a tail and a chorus sweep all read better sideways) and the canvas' height is used to the foot;
 *   - every block carries its effect's icon, its lamp, the send and the return of its bus as two real meters
 *     (fx_vu, the same peaks the engine publishes) and a floor that warms up (gw_dither, the 16-bit ramp);
 *   - the footer caption is gone: the four knob cards above already say what the knobs do.
 * Each drawing keeps its own kind:
 *   DELAY    the repeats, TIME apart, each one FEEDBK softer, the wet peak as their height;
 *   REVERB   the tail's decay: SIZE sets how long it rings, the wet peak how tall it starts;
 *   CHORUS   three taps as waves, their phase running while the bus carries signal, DEPTH their sweep;
 *   SLICER   the eight gates of PAT, the step the sequencer is on lit;
 *   PUNCH    the drum bus's transient against the master peak, and the dip DUCK takes out of it;
 *   MASTER   the gain stage and the output peak, the clip lamp latched while the DAC sits at full scale.
 * Animation only runs on real signal: a silent engine leaves the page still. */
#define FXB_N 8u
/* the block's header: 15 rows, so a 12 px icon and a 12 px title sit inside it with a row of air over the
 * separator (13 rows cut the top of the capitals and put the glyph's ink on the block's own edge) */
#define FXB_IN 15u
/* (FASE 4) the chain is read by its icons: eight 27 px cells cannot hold a 12 px glyph and three letters
 * without the letters spilling out of their cell, and the four cards above already name the selected link */
/* (the same call as p127 in ui.c, one argument, for the other bounds the pages clamp to: each saved the two
 * constant arguments `clamp` loaded before every call, and each has its body here once, in the pages module) */
static int32_t p15(int32_t v) { return v < 0 ? 0 : v > 15 ? 15 : v; }
static int32_t p100(int32_t v) { return v < 0 ? 0 : v > 100 ? 100 : v; }
static int32_t p255(int32_t v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static int32_t p256(int32_t v) { return v < 0 ? 0 : v > 256 ? 256 : v; }
static int32_t p1000(int32_t v) { return v < 0 ? 0 : v > 1000 ? 1000 : v; }
static int32_t p32767(int32_t v) { return v < 0 ? 0 : v > 32767 ? 32767 : v; }
/* the six blocks, left to right and top to bottom: which bus each reads */
enum { FXB_DLY, FXB_REV, FXB_CHO, FXB_SLI, FXB_PCH, FXB_MST, FXB_NB };
static const char *const FXB_BLOCKN[FXB_NB] = {"DELAY", "REVERB", "CHORUS", "SLICER", "PUNCH", "MASTER"};
/* (FASE 4) the icon of each block, and of each link of the chain: the effect's own glyph, the same the pages of
 * that effect put beside its title (icons.c) */
static const uint8_t FXB_BLOCKI[FXB_NB] = {ICON_DELAY, ICON_REVERB, ICON_CHORUS, ICON_SLICE, ICON_X_PUNCH,
                                            ICON_X_MASTER};   /* (4.1) the two drawn glyphs: the drum bus's
                                                                * transient and the master's fader */
/* the block's own header: its icon, its title, and the lamp that lights with the bus */
static void fxb_head(int32_t x, int32_t y, int32_t w, uint32_t ic, const char *name, uint16_t ink, int32_t lvl)
{
    /* (this round) THE ICON AND THE TITLE SHARE A LINE, BY INK. cv_icon_on() draws the glyph where the font left
     * it: the chain's ink starts two rows above the rest and climbed into the block's top edge, and the title sat
     * at y + 2 with its capitals touching the separator. cv_icon_in() centres each glyph's own ink box on the
     * title's 12 px line and the label starts one pixel right of the 12 px cell, so no glyph can cover a letter. */
    cv_icon_in(x + 3, y + 1, 12, FXB_IN - 2, 12, ic, ink, T_BG);
    cv_text_on(x + 18, y + 2, &AF_S, name, ink, T_BG);
    /* (Solar Heat) the activity lamp: 3 px at rest, 4 px with the bus carrying signal, and the colour walks
     * from the block's own ink to the palette's heat as the level climbs -- the page's only motion a silent
     * engine cannot produce. Inside the 15-row header, never on its edge. */
    if (lvl > 0)
        cv_rect(x + w - 8, y + 3, 4, 4, ux_mix(ink, T_ACCENT, p100(lvl * 100 / 4000)));
    else
        cv_rect(x + w - 7, y + 4, 3, 3, ink);       /* the activity lamp */
}
/* A level in fx_vu's units (the Q15 peak every other FX bar already reads through fx_meter_target) as a
 * 0..56 px bar height. (2.16.1) THE CONSOLE KEPT THE PRE-v1.8.4 CEILING: it divided by 7000, the scale the four
 * bars had before they were fixed, so a send bus under ~80 % of that imaginary range drew an empty bar and the
 * page's meters only woke up when the mix was already loud. And it is a square root, which is the cheap dB a
 * 56 px bar needs: 10 % of full scale reads 17 px, a quarter 28, full scale 56, and the first chunk lights as
 * soon as the DSP measures anything. */
static int32_t fxb_px(int32_t v)
{
    uint32_t t = (uint32_t)fx_meter_target(v) << 8, r = 0, b = 1u << 15;
    while (b) {                                     /* integer sqrt of t << 8: fx_meter_target*16, 0..255 */
        uint32_t c = r + b;
        if (c * c <= t)
            r = c;
        b >>= 1;
    }
    return (int32_t)((r * 56u + 128u) >> 8);
}
/* the block's readout: its value and a per-cent sign (DELAY, REVERB, CHORUS, PUNCH all print one) */
static void fxb_pct(char *b, int32_t v)
{
    /* the parameter is MIDI 0..127; the panel says %, as every card above it does (it printed the raw value
     * with a % sign: DELAY at 90 read "90 %" while the card's own MIX read 71 %) */
    fmt_int(b, (p127(v) * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", 3);
}
/* (Solar Heat) the drawing area of a block as a dithered ramp, cold overhead and warm at the floor: two bands of
 * gw_dither's 4 x 4 pattern, which is what a 16-bit panel had instead of a gradient. The pattern never moves and
 * the colours are the palette's own tokens mixed by ux_mix, so GREY / MONO / FLAT keep working and a still page
 * draws a still frame. */
static void fxb_grad(int32_t x, int32_t y, int32_t w, int32_t h)
{
    /* (4.1) the box's own floor, accent rising towards the bottom. (3.9) SIX steps over the whole body, from
     * under the header to the bottom rim, not four steps inside the drawing area: the boxes wore a flat T_SURF
     * panel around a small ramp, which is why they still read as grey next to a page that is a gradient. The
     * loop is gfx.c's ux_ground_bands, the same primitive HOME's views use. */
    ux_ground_rows(x, y, w, h, 22, 62, 10, 45, y, y + h, 100);   /* (FASE 3) row by row, solid, no checker */
}
static void fxb_col(int32_t x, int32_t y, int32_t h, int32_t lvl, int32_t lo, int32_t hi)
{
    int32_t seg = 3, q = h / (seg + 1), k, n;
    if (q <= 0)
        return;
    n = (fxb_px(lvl) * q + 55) / 56;                 /* round up: the first chunk lights with the first sample */
    for (k = 0; k < q; k++) {
        int32_t cy = y + h - (k + 1) * seg - k;      /* k = 0 is the foot */
        uint16_t c = k < n ? ux_mix(T_THEME, T_ACCENT, lo + (hi - lo) * k / (q > 1 ? q - 1 : 1)) : T_RAISE;
        cv_rect(x, cy, 3, seg, c);
    }
}

static void fxb_meters(int32_t x, int32_t y, int32_t h, int32_t snd, int32_t wet)
{
    int32_t hh = (h - 1) / 2;
    fxb_col(x, y, hh, snd, 24, 70);                  /* SEND: what goes in, cooler */
    fxb_col(x, y + hh + 1, hh, wet, 45, 100);        /* RET: what comes back, at the accent */
    cv_rect(x, y + hh, 3, 1, T_LINE);               /* (a tick between the two, so they never read as one bar) */
}

/* (v2.1) THE CONSOLE. The page was a 2 x 3 list of wide, short blocks: a graphic 16 px tall inside a 116 px card
 * is a thumbnail, and the six effects read as one page of text with little pictures between the words. This is the
 * console: three columns by two rows, each block 76 x 53, with its own header, a drawing half the block's height and
 * the value that matters underneath -- the composition the reference uses, and the room to make each effect's
 * picture its own thing rather than a variation of the cell it lives in. Nothing new is measured: every drawing is
 * still fed by the same fx_vu peaks, the same song.g values and the same seq_src step the DSP publishes. */
/* (v2.28.0) WHETHER A BUS BLOCK IS ON, WITH HYSTERESIS. A bus used to be on while its measured return was
 * above 64 and off below it, and a return that follows a note crosses that line on almost every frame near the
 * decay, so the block's head, its gradient and its drawing flipped on and off around the level: the flicker a
 * touched key produced on FX > BUSES. The state now holds: it turns on above 64 and off below 20, so nothing
 * between those two can make it blink. Not static so the animation test can pin the rule itself. */
uint8_t fxb_on_hys(int32_t lvl, uint8_t prev)
{
    return (uint8_t)(lvl > (prev ? 20 : 64));
}

static __attribute__((noinline)) void graph_fx_buses (const track_t *t, uint16_t gc) {
    static const int32_t BX[3] = {3, 82, 161}, BY[2] = {17, 69};
    static const int32_t BW = 76, BH = 52, FT = 13;            /* FT: the value's row; FXB_IN: the header */
    static uint8_t blk_on[FXB_N];                 /* (v2.28.0) each block's on/off, latched with hysteresis */
    uint32_t i;
    int32_t sel = fxb_sel();
    int32_t snd[FXB_NB], wet[FXB_NB];
    for (i = 0; i < FXB_N; i++) {
        int32_t x = 2 + (int32_t)i * 29, on = (int32_t)i == sel;
        uint16_t bg = on ? T_ACCENT : T_SURF, ink = on ? T_INK : (i < 2 ? T_MID : T_DIM);
        cv_rrect(x, 1, 27, 14, 3, bg, T_SURF);
        cv_icon_on(x + 7, 2, 12, i < 2 ? (i ? ICON_X_BUS : ICON_X_CHAIN) : FXB_BLOCKI[i - 2u], ink, bg);
        if (i)
            cv_rect(x - 2, 7, 1, 3, T_LINE);
    }
    snd[FXB_DLY] = fx_vu[1]; wet[FXB_DLY] = fx_vu[4];
    snd[FXB_REV] = fx_vu[2]; wet[FXB_REV] = fx_vu[5];
    snd[FXB_CHO] = fx_vu[0]; wet[FXB_CHO] = fx_vu[3];
    snd[FXB_SLI] = 0;        wet[FXB_SLI] = fx_vu[0];
    snd[FXB_PCH] = fx_vu[6]; wet[FXB_PCH] = fx_vu[7];
    snd[FXB_MST] = fx_vu[6]; wet[FXB_MST] = fx_vu[7];
    for (i = 0; i < 6u; i++) {
        int32_t x = BX[i % 3u], y = BY[i / 3u], on, dx = x + 4, dy = y + FXB_IN, dw = BW - 16,
                dh = BH - FXB_IN - FT - 1;                 /* 1 px of air over the value's row */
        char b[12];
        uint16_t head;
        cv_rrect(x, y, BW, BH, 3, ux_mix(T_SURF, T_THEME, 26), T_BG);        /* the block's bezel */
        cv_rect(x + 2, y + 2, BW - 4, FXB_IN - 2, T_BG);                     /* the header's own ground */
        fxb_grad(x + 2, y + FXB_IN, BW - 4, BH - FXB_IN - 2);
        cv_rect(x + 2, y + FXB_IN - 1, BW - 4, 1, ux_mix(T_BG, T_ACCENT, 30));
        switch (i) {
        /* (this round) the three buses are GLOBAL: the page drew them off the selected track's send, so selecting
         * a track with DLY / REV / CHO at 0 froze the delay's ring and dimmed the block while the bus itself was
         * carrying sound. The return fx.c measured for the bus is the only thing that can animate it. */
        /* (v2.28.0) NO BLINKING AT THE THRESHOLD. A bus was "on" while its return was above 64 and off below,
         * and a return that follows a note crosses 64 on almost every frame near its decay: the block's head,
         * its gradient and its drawing flipped on and off around the level, which is the flicker the owner saw
         * when a key was touched. The state is now a latch with hysteresis (on above 64, off below 20) and it
         * does not depend on where in the decay the frame happens to land. Same signal, same drawings, one state
         * that holds. */
        case FXB_DLY: on = fxb_on_hys(wet[FXB_DLY], blk_on[i]) && sys_load != LOAD_ECO; break;
        case FXB_REV: on = fxb_on_hys(wet[FXB_REV], blk_on[i]); break;
        case FXB_CHO: on = fxb_on_hys(wet[FXB_CHO], blk_on[i]) && sys_load != LOAD_ECO; break;
        case FXB_SLI: on = song.g[G_SLMODE] != 0 && sys_load != LOAD_ECO; break;
        case FXB_PCH: on = song.g[G_PUNCH] > 0 || song.g[G_DUCK] > 0; break;
        default: on = 1; break;
        }
        blk_on[i] = (uint8_t)on;                      /* (v2.28.0) the latch the next frame reads */
        head = on ? T_THEME : T_DIM;
        fxb_head(x, y, BW, FXB_BLOCKI[i], FXB_BLOCKN[i], head, on ? wet[i] : 0);
        b[0] = 0;
        switch (i) {
        case FXB_DLY: {
            /* (2.16.3) THE ECHO TRAIN, DRAWN AS ECHOES. The block showed four concentric rectangles and one dot
             * walking the outer one: it read as a frame with a fly, not as a delay, and the icon in its header was
             * the same frame. Five echoes now, the head at the value MIX sets, each quieter and shorter by FEEDBK
             * -- the parameter the bus actually applies -- with a bright head that walks one echo a tick so the
             * repeat is seen to repeat. Nothing new is measured: FEEDBK and MIX are song.g, the tick is fm1_ms. */
            int32_t fb = p127(song.g[G_DFDBK]), mx = p127(song.g[G_DMIX]), k, n = 5;
            /* (ETAPA 7/10) THE LIT ECHO IS THE ONE SOUNDING, NOT THE CLOCK. The head walked `fm1_ms / 42`
             * whenever the block was on, so with a delay half up and no audio the train still marched: the page
             * animated on its own, and the owner's rule -- nothing moves unless the bus does -- was broken on
             * exactly the pages that have a bus to show. fx.c already publishes which repeat is sounding
             * (fx_dly_gen, the same value the emblem reads); the head follows it, so a silent delay is a still
             * picture and a ringing one shows its repeat passing. 0 = nothing sounding: no head at all. */
            int32_t step = (dw - 2) / n, rep = on ? (int32_t)fx_dly_gen : 0,
                    ph = rep > 0 ? (rep - 1) % n : -1;
            int32_t hmax = 40 + fb * 87 / 127;                     /* 31 % .. full: FEEDBK is the tail */
            for (k = 0; k < n; k++) {
                int32_t h = (dh - 4) * (n - k) * hmax / (n * 127), bx = dx + 1 + k * step;
                uint16_t col;
                if (h < 2) h = 2;
                col = !on ? T_RAISE : k == ph ? T_ACCENT : ux_mix(T_THEME, T_SURF, 22 + k * 16);
                cv_rect(bx, dy + dh - h, step - 2, h, col);
                if (on && k == ph)                                 /* the head of the train */
                    cv_rect(bx, dy + dh - h - 2, step - 2, 2, T_TEXT);
            }
            cv_rect(dx + 1, dy + dh - 1, dw - 2, 1, on ? ux_mix(T_BG, ux_mix(T_THEME, T_ACCENT, 30), 70) : T_RAISE);
            if (mx == 0)                                           /* MIX 0: the line is there, nothing is sent */
                cv_rect(dx + 1, dy + dh - 1, dw - 2, 1, T_LINE);
            fxb_pct(b, mx);
            break;
        }
        case FXB_REV: {
            /* the tail as a decay, and CONTINUOUS in SIZE. It used to be 4 + size * 5 / 127 bars, so the drawing
             * re-quantised itself five times over the knob's whole travel: turning SIZE made the tail jump from
             * four bars to five with their widths and heights all changing at once, which is what read as the
             * line leaping when it was touched. Nine bars now, always, and SIZE sets the slope between them, so
             * the tail slides a bar at a time and never multiplies. */
            int32_t size = p127(song.g[G_RSIZE]), k, h;
            int32_t amp = clamp(wet[FXB_REV] + snd[FXB_REV] / 2, 0, 7000);
            int32_t top = (dh - 2) * (300 + amp * 970 / 7000) / 1000;      /* the tail's head, from the return */
            int32_t fall = 300 - size * 250 / 127;                         /* per-mille per bar: SIZE 0 gone at the end, 127 still ringing */
            h = top;
            /* (2.16.3) THE TAIL SHIMMERS. Nine bars that only got dimmer read as a still picture once the return
             * settled; a highlight now walks the decay with the clock, so the tail is seen to ring while it rings.
             * One bar per tick, the same rule the delay's head follows. */
            int32_t shim = on ? (int32_t)((fm1_ms / 34u) % 9u) : -1;
            for (k = 0; k < 9; k++) {
                if (h > 0) {
                    uint16_t col = ux_mix(T_ACCENT, T_THEME, p100(k * 26));
                    if (!on)
                        col = T_RAISE;
                    else if (k == shim)
                        col = ux_mix(col, T_TEXT, 42);             /* the shimmer, and it is not a new colour */
                    cv_rect(dx + k * dw / 9, dy + dh - h, dw / 9 - 1, h, col);
                }
                h = h * (1000 - fall) / 1000;
            }
            fxb_pct(b, song.g[G_RSIZE]);
            break;
        }
        case FXB_CHO: {
            /* TWO LANES THAT READ. The sweep ran at frame * 4 -- a full cycle in a sixteenth of a second, which
             * is a flicker, and was reported as one. It is frame * 1 now: three quarters of a second a wave, the
             * rate of the modulation it draws. Each lane is two pixels thick over a centre line, so the picture
             * has a horizon to read against and its crests are not a dotted line, and DEPTH still sets how far
             * they swing: the same knobs, a legible picture. */
            /* (this round) THE RATE THE KNOB ASKS FOR, AND A FLOOR UNDER THE WAVES. RATE is exponential in the
             * engine (0.05 .. 40 Hz), so one pixel a frame is right at slow and a strobe at fast: the display's
             * phase walks 1 .. 4 units a frame with the knob, a smooth 4:1 over its travel. The lane under the
             * accents is filled every other column so the two sweeps read as a body with depth, not two wires. */
            /* (FASE FX 2026-11-27) THE THREE TAPS, THE RATE AND THE STEREO, AS THE BUS RUNS THEM. This
             * block drew two triangle lanes whose only knob was DEPTH (their speed was a frame counter and
             * TYPE and STEREO did nothing), so on the console RATE, STEREO and TYPE appeared to be dead.
             * It draws one tap per voice now -- the ensemble's three, a third of a cycle apart (fx.c
             * cho_ens) -- over the centre line: RATE sets how fast the LFO walks (fm1_ms, not a frame
             * count, so the picture is the same at any frame rate), DEPTH the sweep, TYPE the shape
             * (sine / the phaser's notches / the flanger's comb) and STEREO the offset between the left
             * and right lanes, which collapse into one at 0. A bright head per tap travels the trace, so a
             * live bus is seen to be live even while its wave is momentarily still. */
            int32_t k, cy = dy + dh / 2, t3;
            int32_t dep = p127(song.g[G_CDEPTH]), rst = p127(song.g[G_CRATE]);
            uint32_t ty = (uint32_t)clamp(song.g[G_CTYPE], 0, 2), per = chorus_per_ms(rst);   /* (FASE 6) the DSP's rate */
            uint32_t ph = (uint32_t)fm1_ms * (0xFFFFFFFFu / (per ? per : 1u)), third = 0xFFFFFFFFu / 3u;
            int32_t amp = 2 + dep * (dh / 2 - 3) / 127;
            int32_t stx = (clamp(song.g[G_CSTER], -64, 63) + 64) * 7 / 128;      /* 0 .. 7 px of lane offset */
            int32_t py3[3];
            for (t3 = 0; t3 < 3; t3++)
                py3[t3] = cy;
            for (k = 0; k <= dw - 4; k++) {
                for (t3 = 0; t3 < 3; t3++) {
                    uint32_t px = ph + (uint32_t)(k * 900 / (dw > 1 ? dw : 1)) * (0xFFFFFFFFu / 256u)
                                  + (uint32_t)t3 * third;
                    int32_t w = osc_sine(px), y;
                    if (ty == 1)
                        w = w / 2 + osc_sine(px * 3u) / 3;                 /* PHASER: the notches */
                    else if (ty == 2)
                        w = w * 3 / 4 + osc_sine(px * 5u) / 5;             /* FLANGER: the comb */
                    y = cy - w * amp / 32768 - (t3 ? t3 - 1 : 0);
                    if (on && !(k & 1) && y > cy)                          /* the body under the sweep */
                        cv_rect(dx + 2 + k, cy + 1, 1, y - cy, ux_mix(T_BG, T_ACCENT, 20));
                    cv_rect(dx + 2 + k, y, 1, 2, on ? (t3 ? T_THEME : T_TEXT) : T_RAISE);
                    if (on && stx)                                         /* the right lane, offset by STEREO */
                        cv_rect(dx + 2 + k, y + stx, 1, 1, ux_mix(T_BG, T_ACCENT, 70));
                    py3[t3] = y;
                }
                (void)py3;
            }
            if (on) {                                                      /* the heads, one per tap */
                int32_t hx = (int32_t)((ph >> 24) * (uint32_t)(dw - 4) / 256u) + dx + 2;
                cv_rect(hx, cy - amp - 1, 2, 3, T_TEXT);
            }
            fxb_pct(b, song.g[G_CDEPTH]);
            break;
        }
        case FXB_SLI: {
            /* the pattern's eight gates, the one playing lit */
            int32_t pat = p127(song.g[G_SLPAT]), dep = p127(song.g[G_SLDEP]);
            int32_t step = song.playing ? (int32_t)(seq_src(t, t->seq_idx) & 7u) : -1, k;
            for (k = 0; k < 8; k++) {
                int32_t gate = (pat >> (k & 7)) & 1, h = gate ? 3 + dep * (dh - 4) / 127 : 2;
                cv_rect(dx + 1 + k * (dw - 1) / 8, dy + dh - h, (dw - 1) / 8 - 1, h,
                        !on ? T_RAISE : gate ? (k == step ? T_ACCENT : T_THEME) : T_LINE);
            }
            str_cpy(b, !on ? "OFF" : song.g[G_SLMODE] == 2 ? "STUT" : "GATE", sizeof b);
            break;
        }
        case FXB_PCH: {
            /* the transient and the dip it ducks */
            int32_t punch = p127(song.g[G_PUNCH]), duck = p127(song.g[G_DUCK]), k;
            int32_t amp = clamp(punch * dh / 127 + fxb_px(wet[FXB_PCH]) / 4, 0, dh);
            for (k = 0; k < dw - 8; k++) {
                int32_t h = amp * ((dw - 8) - k) / (dw - 8);
                if (h <= 0)
                    break;
                cv_rect(dx + k, dy + dh - h, 1, h, on ? ux_mix(T_ACCENT, T_THEME, p100(h * 5)) : T_RAISE);
            }
            cv_rect(dx + dw - 4, dy + duck * (dh - 2) / 127, 2, dh - duck * (dh - 2) / 127, on ? T_THEME : T_RAISE);
            fxb_pct(b, punch);
            break;
        }
        default: {
            /* the master: its meter, the output peak and the clip lamp */
            /* (FASE 1) one read per channel: the ternary called audio_out_peak() twice for the winner and
             * twice for the loser, and each call walks the 256-sample ring of the DAC (audio.c). The page
             * redraws per frame, so the peak is now two scans instead of up to four, with the same value. */
            int32_t pk0 = audio_out_peak(0), pk1 = audio_out_peak(1);
            int32_t pk = pk0 > pk1 ? pk0 : pk1;
            int32_t g = p32767(fx_master_g()) * (dw - 2) / 32767;
            cv_rect(dx, dy + dh / 2 - 2, dw - 2, 5, T_RAISE);                              /* the meter's well */
            cv_rect(dx, dy + dh / 2 - 2, g, 5, ux_mix(T_THEME, T_SURF, 40));
            cv_rect(dx, dy + dh - 3 - fxb_px(pk) * (dh - 6) / 56, dw - 2, 1, T_TEXT);        /* the output peak */
            cv_rect(dx, dy + 1, dw - 2, 1, pk >= 32700 ? T_ACCENT : T_LINE);
            str_cpy(b, pk >= 32700 ? "CLIP 1" : "CLIP 0", sizeof b);
            break;
        }
        }
        if (b[0])
            cv_text_on(dx, y + BH - FT, &AF_S, b, on ? T_TEXT : T_DIM, T_BG);
        fxb_meters(x + BW - 7, dy, dh, on ? snd[i] : 0, on ? wet[i] : 0);
        if (sel >= 2 && sel - 2 == (int32_t)i)
            cv_frame(x, y, BW, BH, T_ACCENT);
        else if (i == FXB_MST && sel >= 1 && sel <= 7)
            cv_frame(x, y, BW, BH, T_LINE);
    }
}

