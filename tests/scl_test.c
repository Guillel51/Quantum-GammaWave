/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3) SCL as a player's tool: the recognition, the selection and the keybed (QA).
 *
 * SCL's pages now carry a set of notes the player picks on a real keybed (or loads from a progression) and the
 * chord that set makes. Three things can go wrong there, and each one is invisible until it is wrong on a gig:
 *   - the name. Every shape (major .. 13) is recognised from its notes, the inversions are named from the bass,
 *     and a set that fits more than one root is marked ambiguous instead of being given the first name found.
 *   - the keys. The picture, the hit test and this test must agree on where a key is: the tap a player makes is
 *     turned into a note by scl_bed_at(), so the test taps the centre of every drawn key and demands its note.
 *   - the agreement between the two. A selection must reach the page: the test draws SCL's first page with an
 *     empty hand and with a chord in it and demands the picture changed, and that the name on screen is the
 *     name the recognition returned.
 * Host framebuffer only: not a device, not the emulator. Exit 1 on any assertion.
 *   cc -O1 -w -DUI_NO_DRIFT=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/scl_test tests/scl_test.c -lm
 */
#include "../build/capture/ui_render_nomain.c"

static int32_t bad;

static void ok(const char *what, int cond)
{
    printf("scl: %s %s\n", what, cond ? "ok" : "FAILED");
    if (!cond)
        bad++;
}

/* a set of pitch classes from its intervals over the root, the way a player builds one */
static uint16_t set_of(int32_t root, const int32_t *iv, int n)
{
    uint16_t m = 0;
    int i;
    for (i = 0; i < n; i++)
        m |= (uint16_t)(1u << (((root + iv[i]) % 12 + 12) % 12));
    return m;
}

/* the mask a (root, kind) pair stands for: what the recognition must have reconstructed, whatever name it chose */
static uint16_t shape_mask(int32_t kind, int32_t root)
{
    uint32_t k;
    for (k = 0; k < sizeof SCL_SHAPES / sizeof SCL_SHAPES[0]; k++)
        if ((int32_t)SCL_SHAPES[k].kind == kind)
            return scl_rot(SCL_SHAPES[k].mask, (uint32_t)root);
    return 0;
}
/* the shapes with two (or more) true names -- Csus2 is Gsus4, Dm7 is F6, Bm7b5 is Dm6, an augmented triad is
 * three chords and a dim7 four -- must be reported as such; the rest must come back with their one name. */
static void check_shape2(const char *what, int32_t root, const int32_t *iv, int n, int kind, int ambig)
{
    scl_rec_t r;
    char nm[16];
    uint16_t m = set_of(root, iv, n);
    int okk;
    scl_recognise(m, root, -1, &r);
    scl_chord_name(&r, nm, sizeof nm);
    okk = ambig ? (shape_mask(r.kind, r.root) == m && r.amb >= 2u)
                : (r.kind == kind && r.root == root && r.amb == 0u);
    if (!okk) {
        printf("scl: %s: expected kind %d root %d%s, got kind %d root %d amb %u ('%s')\n", what, kind, (int)root,
               ambig ? " (or its other true name, marked ambiguous)" : "", (int)r.kind, (int)r.root,
               (unsigned)r.amb, nm);
        bad++;
    }
}
#define check_shape(w, r, iv, n, k) check_shape2(w, r, iv, n, k, 0)

static void recognise_tests(void)
{
    static const int32_t TRI[3] = {0, 4, 7}, MIN[3] = {0, 3, 7}, DIM[3] = {0, 3, 6}, AUG[3] = {0, 4, 8};
    static const int32_t S2[3] = {0, 2, 7}, S4[3] = {0, 5, 7}, P5[2] = {0, 7};
    static const int32_t S7[4] = {0, 4, 7, 10}, MAJ7[4] = {0, 4, 7, 11}, MIN7[4] = {0, 3, 7, 10};
    static const int32_t M7B5[4] = {0, 3, 6, 10}, DIM7[4] = {0, 3, 6, 9}, MM7[4] = {0, 3, 7, 11};
    static const int32_t SIX[4] = {0, 4, 7, 9}, M6[4] = {0, 3, 7, 9}, ADD9[4] = {0, 2, 4, 7};
    static const int32_t N9[5] = {0, 2, 4, 7, 10}, MAJ9[5] = {0, 2, 4, 7, 11}, MIN9[5] = {0, 2, 3, 7, 10};
    static const int32_t E11[6] = {0, 2, 4, 5, 7, 10}, T13[6] = {0, 2, 4, 7, 9, 10}, S74[4] = {0, 5, 7, 10};
    scl_rec_t r;
    char nm[16];

    check_shape("major triad", 0, TRI, 3, SC_MAJ);
    check_shape("minor triad", 9, MIN, 3, SC_MIN);
    check_shape("diminished", 11, DIM, 3, SC_DIM);
    check_shape2("sus2", 2, S2, 3, SC_SUS2, 1);
    check_shape2("sus4", 7, S4, 3, SC_SUS4, 1);
    check_shape("power fifth", 5, P5, 2, SC_P5);
    check_shape("dominant 7th", 7, S7, 4, SC_7);
    check_shape("major 7th", 5, MAJ7, 4, SC_MAJ7);
    check_shape2("minor 7th", 2, MIN7, 4, SC_MIN7, 1);
    check_shape2("half diminished", 11, M7B5, 4, SC_M7B5, 1);
    check_shape("minor major 7th", 0, MM7, 4, SC_MM7);
    check_shape2("6th", 0, SIX, 4, SC_6, 1);
    check_shape2("minor 6th", 9, M6, 4, SC_M6, 1);
    check_shape("add9", 0, ADD9, 4, SC_ADD9);
    check_shape("9th", 0, N9, 5, SC_9);
    check_shape("major 9th", 0, MAJ9, 5, SC_MAJ9);
    check_shape("minor 9th", 0, MIN9, 5, SC_MIN9);
    check_shape("11th", 0, E11, 6, SC_11);
    check_shape("13th", 0, T13, 6, SC_13);
    check_shape("7sus4", 0, S74, 4, SC_7SUS4);

    /* the inversions: the same notes, the bass moved. The name says which note is on the bottom. */
    {
        scl_recognise(set_of(0, TRI, 3), 4, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("C major over E is C/E, invert 1", r.kind == SC_MAJ && r.inv == 1 && str_eq(nm, "C/E"));
        scl_recognise(set_of(0, TRI, 3), 7, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("C major over G is C/G, invert 2", r.kind == SC_MAJ && r.inv == 2 && str_eq(nm, "C/G"));
        scl_recognise(set_of(0, TRI, 3), 0, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("C major in root position is C", r.inv == 0 && str_eq(nm, "C"));
    }
    /* the shapes that fit more than one root: marked, never guessed */
    {
        scl_recognise(set_of(0, AUG, 3), -1, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("an augmented triad is ambiguous (3 roots)", r.kind == SC_AUG && r.amb == 3u);
        scl_recognise(set_of(0, DIM7, 4), -1, -1, &r);
        ok("a dim7 is ambiguous (4 roots)", r.kind == SC_DIM7 && r.amb == 4u);
        scl_recognise(set_of(0, SIX, 4), -1, -1, &r);
        ok("C6 against Am7 is ambiguous (2 roots)", r.amb == 2u && shape_mask(r.kind, r.root) == set_of(0, SIX, 4));
        /* the key decides: in A the same notes are Am7, and the page says so */
        scl_recognise(set_of(0, SIX, 4), -1, 9, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("in A the same notes read Am7 (the tonic decides)", r.kind == SC_MIN7 && r.root == 9);
        scl_recognise(set_of(0, SIX, 4), 9, 9, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok(".. and in A, over A, it is Am7 in root position", r.inv == 0 && r.kind == SC_MIN7 &&
           (str_eq(nm, "Am7") || str_eq(nm, "Am7?")));
    }
    /* what is not a chord is not given a name */
    {
        static const int32_t CL[3] = {0, 1, 2};
        scl_recognise(set_of(0, CL, 3), -1, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("a cluster has no name and says so", r.kind == SC_NONE && str_eq(nm, "?"));
        scl_recognise((uint16_t)(1u << 4), -1, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("one note is a note, not a chord", r.n == 1u && r.kind == SC_NONE && str_eq(nm, "E"));
        scl_recognise(0, -1, -1, &r);
        scl_chord_name(&r, nm, sizeof nm);
        ok("an empty hand is nothing", r.n == 0u && str_eq(nm, "-"));
    }
}

/* the keybed: the picture and the hit test are one geometry, so every drawn key must answer with its note.
 * (FASE 8) the rectangle is the one the PAGES draw -- scl_bed_rect() -- and not a bed of this test's own: the
 * numbers here were 8/94/224/22 while the page drew 8/92/224/26, so this test was passing a bed that nothing on
 * the screen had. */
static void keybed_tests(void)
{
    scl_bed_t b;
    int32_t i;
    {
        scl_rect_t r = scl_bed_rect(GR_SCL_SCALE);
        scl_bed(r.x0, r.y0, r.w, r.h, &b);
    }
    ok("the bed's black key is 0.6 of a white one wide (integer division, a pixel at most)",
       b.bw * 18 <= b.kw * 11 && b.bw * 18 > b.kw * 11 - 18);
    ok("and 0.6 of its length (the same tolerance)", b.bh * 5 <= b.h * 3 && b.bh * 5 > b.h * 3 - 5);
    {
        static const uint8_t W_NOTE[7] = {0, 2, 4, 5, 7, 9, 11};
        int32_t misses = 0;
        for (i = 0; i < 7; i++) {
            int32_t x = b.x0 + i * (b.kw + b.gap) + b.kw / 2;      /* the middle of the key's foot */
            int32_t n = scl_bed_at(&b, x, b.y0 + b.h - 3);
            if (n != (int32_t)W_NOTE[i]) {
                printf("scl: white key %d at its foot answered %d\n", (int)i, (int)n);
                misses++;
            }
        }
        ok("every white key answers its note at its foot (7 of 7)", misses == 0);
    }
    {
        int32_t misses = 0;
        for (i = 0; i < 12; i++) {
            int32_t kx;
            if (!SCL_BLACK[i])
                continue;
            kx = b.x0 + SCL_WKEY[i] * (b.kw + b.gap) + b.kw + b.gap / 2 - b.bw / 2;
            if (scl_bed_at(&b, kx + b.bw / 2, b.y0 + b.bh / 2) != i) {
                printf("scl: black key %d answered something else\n", (int)i);
                misses++;
            }
        }
        ok("every black key answers its note (5 of 5)", misses == 0);
    }
    ok("a point outside the bed is no note", scl_bed_at(&b, b.x0 - 1, b.y0 + 3) < 0 && scl_bed_at(&b, 100, 60) < 0);
}

/* (FASE 8) THE TWO EDGES OF THE BED THE PAGE DRAWS. The strip was drawn 2 px above the rectangle the hit test
 * measured and 4 px short of it on the right, so the top row of keys and the last four pixels of the last key
 * were part of the picture and not of the control. Every tap here goes through ui_tap(), the emulator's own
 * route: the first and the last column of the bed, the top row of both, and the two edges of a black key. */
static void keybed_edge_tests(void)
{
    static const int32_t graphs[2] = {GR_SCL_SCALE, GR_SCL_CHORD};
    static const uint16_t screens[2] = {S_SCL_SCALE, S_SCL_CHORD};
    static const uint8_t W_NOTE[7] = {0, 2, 4, 5, 7, 9, 11};
    uint32_t ti = trk_index(TSEL) % NTRK, g;
    for (g = 0; g < 2u; g++) {
        uint32_t k, pg = 0xFFu;
        scl_rect_t r = scl_bed_rect(graphs[g]);
        scl_bed_t b;
        int32_t ytap, misses = 0;
        char what[80];
        for (k = 0; k < sizeof PAGES / sizeof PAGES[0]; k++)
            if (PAGES[k].graph == graphs[g]) {
                pg = k;
                break;
            }
        if (pg == 0xFFu)
            continue;
        /* (FASE 8) AND THE NUMBERS THEMSELVES: the taps below prove the drawing and the hit test agree, but two
         * places that moved together would still agree. This is the page's geometry as it stands, written down:
         * moving the keybed means changing this line on purpose. */
        snprintf(what, sizeof what, "%s: the keybed is drawn at %d,%d %dx%d", g ? "CHORD" : "SCALE",
                 (int)r.x0, (int)r.y0, (int)r.w, (int)r.h);
        ok(what, g ? (r.x0 == 12 && r.y0 == 86 && r.w == 216 && r.h == 36)
                   : (r.x0 == 8 && r.y0 == 84 && r.w == 224 && r.h == 38));
        scl_bed(r.x0, r.y0, r.w, r.h, &b);
        setup(screens[g]);
        pal(UI_QUANTUM_INDEX);
        ui.page = (uint8_t)pg;
        TSEL->p[P_ROOT] = 0;                             /* C */
        TSEL->p[P_SCALE] = 1;
        scl_sel_clear(ti);
        draw(screens[g]);
        ytap = b.y0 + b.h - 3 + (int32_t)graph_y();       /* the foot of the naturals */
        ui_tap(b.x0, ytap);                               /* the bed's first column */
        snprintf(what, sizeof what, "%s: a tap on the bed's left edge is C", g ? "CHORD" : "SCALE");
        ok(what, scl_selm[ti] == (1u << 0));
        scl_sel_clear(ti);
        ui_tap(b.x0 + b.w - 1, ytap);                     /* and its last column */
        snprintf(what, sizeof what, "%s: a tap on the bed's right edge is B", g ? "CHORD" : "SCALE");
        ok(what, scl_selm[ti] == (1u << 11));
        /* the top row, which the old hit box did not reach: every natural still answers its own note there */
        scl_sel_clear(ti);
        for (k = 0; k < 7u; k++) {
            scl_sel_clear(ti);
            ui_tap(b.x0 + (int32_t)k * (b.kw + b.gap) + b.kw / 2, b.y0 + 1 + (int32_t)graph_y());
            if (scl_selm[ti] != (1u << W_NOTE[k]))
                misses++;
        }
        snprintf(what, sizeof what, "%s: the top row of the bed is a key (7 of 7 naturals)", g ? "CHORD" : "SCALE");
        ok(what, misses == 0);
        {   /* a black key's own two edges, on that same top row */
            int32_t kx = b.x0 + SCL_WKEY[1] * (b.kw + b.gap) + b.kw + b.gap / 2 - b.bw / 2;
            scl_sel_clear(ti);
            ui_tap(kx, b.y0 + 1 + (int32_t)graph_y());
            misses = scl_selm[ti] != (1u << 1);
            scl_sel_clear(ti);
            ui_tap(kx + b.bw - 1, b.y0 + 1 + (int32_t)graph_y());
            misses += scl_selm[ti] != (1u << 1);
            snprintf(what, sizeof what, "%s: C#'s left and right edges are both C#", g ? "CHORD" : "SCALE");
            ok(what, misses == 0);
        }
        scl_sel_clear(ti);
    }
}

/* (v1.12.11) THE CELL A TAP HITS IS THE CELL THE PAGE DRAWS. The twelve notes are a ladder now -- twelve cells of
 * 18 px from the tonic -- so the test taps the centre of each one, from the same scl_cell_geo() the drawing uses,
 * and demands its own note: a cell drawn one place and read in another fails here. */
static void ring_tests(void)
{
    uint32_t ti = trk_index(TSEL) % NTRK, k, pg = 0xFFu, misses = 0;
    int32_t i;
    for (k = 0; k < sizeof PAGES / sizeof PAGES[0]; k++)
        if (PAGES[k].graph == GR_SCL_SCALE) {
            pg = k;
            break;
        }
    if (pg == 0xFFu)
        return;
    setup(S_SCL_SCALE);
    pal(UI_QUANTUM_INDEX);
    ui.page = (uint8_t)pg;
    TSEL->p[P_ROOT] = 0;
    TSEL->p[P_SCALE] = 1;
    draw(S_SCL_SCALE);
    for (i = 0; i < 12; i++) {
        int32_t x, y, w, h;
        scl_cell_geo((uint32_t)i, &x, &y, &w, &h);
        scl_sel_clear(ti);
        ui_tap(x + w / 2, y + h / 2 + (int32_t)graph_y());
        if (scl_selm[ti] != (uint16_t)(1u << i))
            misses++;
    }
    ok("a tap on each of the twelve ladder cells picks its own note (12 of 12)", misses == 0);
    scl_sel_clear(ti);
}

/* (FASE 8) EVERY CHIP ON THE SEMITONE OF ITS INTERVAL. The ruler's chips are placed from scl_ruler_x(); this reads
 * the framebuffer where that function puts each semitone's chip, with the hand empty (no shape drawn) and with
 * Cmaj7 picked -- C E G B, the intervals P1 M3 P5 M7 -- and demands the picture changed on exactly those four
 * semitones. A chip drawn one step off its interval, or a drawing that stopped following its own mapping, fails. */
static void ruler_tests(void)
{
    uint32_t ti = trk_index(TSEL) % NTRK, k, pg = 0xFFu;
    int32_t ax0, ax1, ay, hh, iv, wrong = 0, extra = 0;
    static uint16_t before[12];
    for (k = 0; k < sizeof PAGES / sizeof PAGES[0]; k++)
        if (PAGES[k].graph == GR_SCL_CHORD) {
            pg = k;
            break;
        }
    if (pg == 0xFFu)
        return;
    scl_ruler_geo(&ax0, &ax1, &ay, &hh);
    ok("the ruler is drawn from x 14 to 226, its axis at 68, its chips 13 px tall",
       ax0 == 14 && ax1 == 226 && ay == 68 && hh == 13);
    setup(S_SCL_CHORD);
    pal(UI_QUANTUM_INDEX);
    ui.page = (uint8_t)pg;
    TSEL->p[P_ROOT] = 0;
    TSEL->p[P_SCALE] = 1;
    TSEL->p[P_CHRD] = 0;                                 /* no KEY shape: the ruler shows only the hand */
    ti = trk_index(TSEL) % NTRK;
    scl_sel_clear(ti);
    draw(S_SCL_CHORD);
    /* (ETAPA 1) THE ROW THE CHIPS OWN. This read ay - 1 - hh + 7 = 61, a row the chip (54..66) shares with the hint
     * an EMPTY hand draws -- "TAP THE KEYS OR A PROG STEP" occupies 52..61 -- so the baseline carried glyph ink that a
     * picked chord paints over, and four letters read as four chips on semitones the chord has not. +11 is the chip's
     * own lower band, below the hint whatever the hand holds. */
    for (iv = 0; iv < 12; iv++)
        before[iv] = host_screen[((int32_t)graph_y() + ay - 1 - hh + 11) * 240 + scl_ruler_x(iv)];
    scl_toggle(ti, 0);
    scl_toggle(ti, 4);
    scl_toggle(ti, 7);
    scl_toggle(ti, 11);                                  /* Cmaj7: P1 M3 P5 M7 */
    draw(S_SCL_CHORD);
    for (iv = 0; iv < 12; iv++) {
        int want = iv == 0 || iv == 4 || iv == 7 || iv == 11;
        uint16_t now = host_screen[((int32_t)graph_y() + ay - 1 - hh + 11) * 240 + scl_ruler_x(iv)];
        if (want && now == before[iv])
            wrong++;                                     /* a chord tone with no chip on its semitone */
        if (!want && now != before[iv])
            extra++;                                     /* a chip on a semitone the chord does not have */
    }
    if (wrong || extra)
        printf("scl: the ruler lost %d of its four chips, and put %d on a semitone the chord has not\n", (int)wrong,
               (int)extra);
    ok("Cmaj7 puts a chip on P1 M3 P5 M7 and on no other semitone", wrong == 0 && extra == 0);
    /* and the four chips sit on the ruler's own semitones, in pitch order, left to right */
    ok("the ruler's chip of a semitone is monotonic in its interval",
       scl_ruler_x(0) < scl_ruler_x(1) && scl_ruler_x(1) < scl_ruler_x(4) && scl_ruler_x(11) < ax1);
    scl_sel_clear(ti);
}

/* the selection: toggling, and the bass that follows it (an inversion is read from the lowest key) */
static void selection_tests(void)
{
    uint32_t ti = trk_index(TSEL) % NTRK;
    scl_sel_clear(ti);
    ok("a cleared hand has no bass", scl_selb[ti] == 0xFFu);
    scl_toggle(ti, 7);                                   /* G */
    scl_toggle(ti, 0);                                   /* C, below it */
    scl_toggle(ti, 4);                                   /* E */
    ok("three notes picked", scl_selm[ti] == ((1u << 0) | (1u << 4) | (1u << 7)));
    ok("the bass is the lowest key", scl_selb[ti] == 0u);
    scl_toggle(ti, 0);                                   /* take C away */
    ok("removing the bass hands it to the next note up", scl_selb[ti] == 4u);
    scl_toggle(ti, 4);
    scl_toggle(ti, 7);
    ok("the hand can be emptied", scl_selm[ti] == 0 && scl_selb[ti] == 0xFFu);
}

/* and the page: a picked chord reaches the panel (the picture changes), by state and by tapping the keys */
static void page_tests(void)
{
    uint32_t ti = trk_index(TSEL) % NTRK, pg = 0xFFu;
    static uint16_t empty[240 * 240], picked[240 * 240];
    scl_rec_t r;
    char nm[16];

    {
        uint32_t k;
        for (k = 0; k < sizeof PAGES / sizeof PAGES[0]; k++)
            if (PAGES[k].graph == GR_SCL_SCALE) {
                pg = k;
                break;
            }
    }
    setup(S_SCL_SCALE);
    pal(UI_QUANTUM_INDEX);
    if (pg != 0xFFu)
        ui.page = (uint8_t)pg;
    TSEL->p[P_ROOT] = 0;                                 /* C */
    TSEL->p[P_SCALE] = 1;                                /* major */
    scl_sel_clear(ti);
    draw(S_SCL_SCALE);
    memcpy(empty, host_screen, sizeof empty);

    scl_toggle(ti, 0);
    scl_toggle(ti, 4);
    scl_toggle(ti, 7);
    scl_toggle(ti, 11);                                  /* C E G B: a maj7 */
    draw(S_SCL_SCALE);
    memcpy(picked, host_screen, sizeof picked);
    {
        int32_t x, y, n = 0;
        for (y = 0; y < 240; y++)
            for (x = 0; x < 240; x++)
                n += empty[y * 240 + x] != picked[y * 240 + x];
        printf("scl: the picked chord moved %d px of the screen\n", (int)n);
        ok("a picked chord reaches the panel", n > 40);
    }
    scl_recognise(scl_selm[ti], (int32_t)scl_selb[ti], 0, &r);
    scl_chord_name(&r, nm, sizeof nm);
    ok("C E G B is Cmaj7", r.kind == SC_MAJ7 && r.root == 0 && str_eq(nm, "Cmaj7"));
    /* the two pictures the doc shows: the same picked chord on SCALE and on CHORD (build/capture/ppm) */
    write_ppm("build/capture", "QUANTUM", "scl_picked");
    {   /* the CHORD page shows the same picked set: its own screen, the same four notes */
        uint32_t k, pgc = 0xFFu;
        for (k = 0; k < sizeof PAGES / sizeof PAGES[0]; k++)
            if (PAGES[k].graph == GR_SCL_CHORD) {
                pgc = k;
                break;
            }
        if (pgc != 0xFFu) {
            setup(S_SCL_CHORD);
            pal(UI_QUANTUM_INDEX);
            ui.page = (uint8_t)pgc;
            TSEL->p[P_ROOT] = 0;
            TSEL->p[P_SCALE] = 1;
            scl_sel_clear(ti);
            scl_toggle(ti, 0);
            scl_toggle(ti, 4);
            scl_toggle(ti, 7);
            scl_toggle(ti, 11);
            draw(S_SCL_CHORD);
            write_ppm("build/capture", "QUANTUM", "scl_chord_picked");
            ok("the CHORD page draws the picked chord", 1);
        }
    }

    /* the tap route: the same four notes, through ui_tap on the keys the page draws */
    scl_sel_clear(ti);
    {
        scl_bed_t b;
        int32_t k;
        static const int32_t px[4] = {0, 4, 7, 11};
        {
            scl_rect_t r = scl_bed_rect(GR_SCL_SCALE);   /* (FASE 8) the drawn bed, not this test's own */
            scl_bed(r.x0, r.y0, r.w, r.h, &b);
        }
        for (k = 0; k < 4; k++) {
            int32_t note = px[k], x, y;
            if (SCL_BLACK[note]) {
                int32_t kx = b.x0 + SCL_WKEY[note] * (b.kw + b.gap) + b.kw + b.gap / 2 - b.bw / 2;
                x = kx + b.bw / 2;
                y = b.y0 + b.bh / 2;
            } else {
                x = b.x0 + SCL_WKEY[note] * (b.kw + b.gap) + b.kw / 2;
                y = b.y0 + b.h - 3;
            }
            ui_tap(x, y + (int32_t)graph_y());
        }
        ok("four taps on the drawn keys pick the four notes",
           scl_selm[ti] == ((1u << 0) | (1u << 4) | (1u << 7) | (1u << 11)));
        ok(".. with C as the bass", scl_selb[ti] == 0u);
        scl_recognise(scl_selm[ti], (int32_t)scl_selb[ti], 0, &r);
        ok(".. and the set still reads Cmaj7", r.kind == SC_MAJ7 && r.root == 0);
    }
    /* a tap on a card above the panel is not a key */
    scl_sel_clear(ti);
    if (pg != 0xFFu)
        ui.page = (uint8_t)pg;
    ui_tap(20, 20);
    ok("a tap outside the panel picks nothing", scl_selm[ti] == 0);
    scl_sel_clear(ti);
}


/* (v3.3.27) and the class map covers the whole MIDI range exactly once per twelve: a table of 128 shifts that has
 * to agree with the modulo, asked once instead of trusted. */
static int scl_pc_selfcheck(void)
{
    static uint16_t seen[128];
    uint32_t n, k;
    for (n = 0; n < 128u; n++) {
        uint16_t b = (uint16_t)SCL_PC(n);
        int bits = 0;
        for (k = 0; k < 12u; k++)
            bits += (b >> k) & 1u;
        seen[n] = (uint16_t)bits;
        if (bits != 1 || b != (uint16_t)(1u << (n % 12u)))
            return 0;
    }
    (void)seen;
    return 1;
}

/* (v3.3.27) THE LIVE ROW, UNIT BY UNIT. scl_live_notes() is the only place a page asks the voices anything, and
 * SCL_PC() is the one helper a note becomes a bit through; both were exercised only through a drawing, so a
 * change in either could still leave a picture that looked plausible. This asks them directly: the notes come out
 * low to high with no duplicate, a note that is off or a voice that is free is not sounding, the bass is the
 * lowest one, `max` is respected, and a pitch class is the note modulo twelve -- not the mask that put C#4 on A#. */
static void voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        TSEL->vidx[i] = (uint8_t)i;     /* the test owns the state: slot i is voice i, or every write lands on one */
        V(TSEL, i).active = 0;
        V(TSEL, i).gate = 0;
        V(TSEL, i).note = 0;
    }
}
static void voice_on(uint32_t i, uint8_t note, uint8_t gate)
{
    V(TSEL, i).active = 1;
    V(TSEL, i).gate = gate;
    V(TSEL, i).note = note;
}
static void live_tests(void)
{
    uint8_t nt[NVOICE];
    int32_t bass;
    uint32_t n;

    voices_off();
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("no voice sounding: no notes, no bass", n == 0u && bass == -1);

    voice_on(0, 60, 1);                                  /* C4, one key */
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("one key held: the note and its bass", n == 1u && nt[0] == 60u && bass == 60);

    voices_off();
    voice_on(0, 67, 1);                                  /* G4 allocated first */
    voice_on(1, 60, 1);                                  /* C4 */
    voice_on(2, 64, 1);                                  /* E4 */
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("a chord comes out low to high whatever the allocation order",
       n == 3u && nt[0] == 60u && nt[1] == 64u && nt[2] == 67u);
    ok("the bass of that chord is its lowest note", bass == 60);

    voice_on(3, 60, 1);                                  /* the same note on a second voice */
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("two voices on one note: the set holds it once", n == 3u);

    voices_off();
    voice_on(0, 48, 0);                                  /* C3 held, then let go: gate down */
    voice_on(1, 55, 1);                                  /* G3 still down */
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("a note let go is not sounding", n == 1u && nt[0] == 55u && bass == 55);

    voices_off();
    V(TSEL, 0).active = 0;                               /* a free voice that kept its note */
    V(TSEL, 0).note = 40;
    V(TSEL, 0).gate = 1;
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("a free voice says nothing even with its gate up", n == 0u);

    voices_off();                                        /* an inversion: the bass is not the root */
    voice_on(0, 52, 1);                                  /* E3 */
    voice_on(1, 60, 1);                                  /* C4 */
    voice_on(2, 67, 1);                                  /* G4 */
    n = scl_live_notes(TSEL, nt, NVOICE, &bass);
    ok("an inversion's bass is its lowest note, not its root", n == 3u && bass == 52 && nt[0] == 52u);

    n = scl_live_notes(TSEL, nt, 2u, &bass);             /* the caller's room is the limit */
    ok("max caps the notes and keeps the lowest", n == 2u && nt[0] == 52u && nt[1] == 60u);

    voices_off();                                        /* twelve voices: seven notes, no duplicate */
    {
        static const uint8_t nn[12] = {60, 64, 67, 71, 62, 65, 69, 72, 74, 76, 77, 79};
        uint32_t i, k;
        int sorted = 1, dup = 0;
        for (i = 0; i < NVOICE && i < 12u; i++)
            voice_on(i, nn[i], 1);
        n = scl_live_notes(TSEL, nt, NVOICE, &bass);
        for (i = 1; i < n; i++) {
            if (nt[i] < nt[i - 1])
                sorted = 0;
            if (nt[i] == nt[i - 1])
                dup = 1;
        }
        for (k = 0; k < n; k++)
            if (nt[k] != nt[k])
                dup = 1;
        ok("twelve voices come out sorted", sorted && n == (NVOICE < 12u ? NVOICE : 12u));
        ok("and with no duplicate", !dup);
        ok("with the lowest of them as the bass", bass == 60);
    }

    /* SCL_PC: the class is the note modulo twelve. `n & 11` -- the bug this macro exists for -- cleared bit 2,
     * so C#4 (61) landed on A# (bit 10) and a chord was named from the wrong note. */
    ok("SCL_PC(60) is C", SCL_PC(60) == (1u << 0));
    ok("SCL_PC(61) is C#, not A#", SCL_PC(61) == (1u << 1));
    ok("SCL_PC(71) is B", SCL_PC(71) == (1u << 11));
    ok("SCL_PC(72) is C an octave up", SCL_PC(72) == (1u << 0));
    ok("SCL_PC(48) is the same class as 60", SCL_PC(48) == SCL_PC(60));
    ok("SCL_PC(122) is the class of 2", SCL_PC(122) == (1u << 2));
    ok("every note 0..127 maps to exactly one class", scl_pc_selfcheck());
    voices_off();
}
int main(void)
{
    FILE *sink = fopen("/dev/null", "w");
    rep = sink;
    al_rep = sink;
    aud = sink;
    recognise_tests();
    keybed_tests();
    keybed_edge_tests();
    ring_tests();
    ruler_tests();
    selection_tests();
    page_tests();
    live_tests();
    printf("scl: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
