/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca quick layers: while a page button is held, the keys and KNOB 1..4
 * are its shortcuts and its map shows over the page. One table (LAYERS) drives the gesture, the keys, the knobs,
 * the LEDs and the overlay:
 *   FX   HOLD  the performance effects (perform.c) and the track mutes while held; KNOB 1..4 its macros
 *   GLO  SET   black keys 1..4 (F#3 G#3 A#3 C#4) T1..T4 MUTE (latched; lit = sounding), F3..B3 SOLO T1..T4 while
 *              held (HOLD cells, a corner triangle), C4 UNMUTE ALL, F4 TAP tempo; KNOB 1..4 T1..T4 LEVEL;
 *              black keys 7..10 (D#4 F#4 G#4 A#4) the DRUM group mutes KICK SNARE HAT PERC (eng_drum.c dx_mute; the
 *              row shows while a track plays DRUM; C4 unmutes them too);
 *              GLO + PLAY: from the top without stopping
 *   SCL  SET   any key: its note name is ROOT; KNOB 1..4 ROOT SCL CHRD VOIC (LY_SCL: the SCL page's first two,
 *              the CHORD page's two; QNT TRN stay on SCL); the LEDs show the root lit and the scale's notes breathing
 *   EDIT SET   (JIANT: Felucca's engine keys are gone, PRESETS picks engines and sounds) F3 INIT: the track's sound
 *              to its engine's first preset, a DRUM track's DRUM-X kit to the factory one; G3 RECALL: the track's
 *              sound (and a DRUM track's kit) as the section playing stored it, the safe state (project.c
 *              project_recall_sound). Each asks first (the dialog closes the layer); the steps stay. KNOB 1..4 the
 *              EDIT page's four (the engine's first); on a DRUM track black keys 1..8 mute each DRUM-X sound
 *              (eng_drum.c DXM_LANE, saved with the section; lit = sounding). (FASE 4/9) A3 A/B: the sound as the
 *              preset left it against the edit, one key each way (ui.c pc_compare; the footer says which sounds)
 *   SEQ  SET   (1.2, on the SEQ pages that show the pattern: STEP / the DRUM grid, PATTERN, CHANCE, AUTOMATION; elsewhere
 *              SEQ held opens SONG as before) TOOLS: the white keys from F3 the sequence tools (ui_tools.c: CLEAR,
 *              REVERSE, SHIFT < >, RANDOM, COOK, CLR AUTO (0.6.8: the track's automation); on a DRUM track BEAT and the lane's CLEAR REVERSE FILL RANDOM), black
 *              keys 1..8 the lane (DRUM); KNOB 1..4 the PATTERN page's LEN DIV SWING GATE. No undo (TONIC: the song
 *              layer's RECALL)
 *   REC  SET   (1.1.5, on every page; REC's tap still arms / disarms) the white keys from F3: CLEAR (the selected
 *              track's steps and automation, no dialog), CLICK (OFF REC ON, each press the next value); KNOB 1 the
 *              same (TONIC: COUNT-IN and CLICK LEVEL only in MENU > AUDIO). The settings
 *              are MENU > AUDIO's (ui.c rp_get / rp_put: one store), saved when the layer closes.
 *              Replaces the old REC held on SEQ (Discussion #91:
 *              the CLEAR Tn SEQUENCE? dialog and its "HOLD: CLEAR" hint)
 * The gesture: let go before HOLD (the menu: 0.3 .. 0.6 s) with nothing else touched: a tap, the button's page.
 * Held past HOLD alone: the map (a peek), letting go does nothing. A key, a knob or a button meanwhile: a combo,
 * the map at once, no tap. Keys pressed with the button down are the layer's (seq.c keyboard_block): silent, no
 * MIDI, never recorded; keys held before stay notes. Only one layer at a time: a second layer button is ignored.
 * PLAY and REC work in every layer (GLO + PLAY: RESTART); SAVE, HOME, SEQ and the other page buttons are swallowed. In SET
 * layers OCT± do not shift the octave (TONIC: OCT- no longer puts back what the layer changed: no undo). A HOLD key's effect lasts until the key is let go, the map with it. No layer in the menu, a dialog,
 * NAME or the UPDATE MODE countdown. After a tap, until the layer has been opened once: "HOLD [GLO] QUICK"
 * (the seen bits are kept with the settings, favorites.c spare byte).
 * TONIC: no lock (Felucca's double tap, Discussion #83, is gone): a layer is open while its button is held. */
#include "ui_tools.c"                                   /* SEQ TOOLS' actions */
/* the song layer's actions (project.c: song_main.c) */
static int section_jump(uint32_t s);
static void section_store(uint32_t s);
static void section_recall(void);
static void quick_chain(const uint8_t *s, uint32_t n);
static void song_rec_toggle(void);
static int song_select(uint32_t n);
enum { LK_HOLD, LK_SET };
typedef struct {
    uint8_t btn, kind, fam;            /* the button, HOLD / SET, the family whose first page KNOB 1..4 edit */
    const char *head;                  /* (FAM_HOME: the layer's own knobs) the header over the map */
    khint_t foot[3];                   /* the footer's key hints (a third with no word: none) */
} layer_t;
static const layer_t LAYERS[LAYER_N] = {
    {0, 0, 0, "", {{0, 0}, {0, 0}, {0, 0}}},
    {B_FX, LK_HOLD, FAM_HOME, "[FX] HOLD", {{KC_KEYS, "FX"}, {KC_K14, "MACRO"}, {KC_OCTUP, "LATCH"}}},   /* (LET GO: the header's HOLD) */
    {B_GLO, LK_SET, FAM_HOME, "[GLO] SET", {{KC_PLAY, "RESTART"}, {KC_GLO, "DONE"}, {0, 0}}},
    {B_SCL, LK_SET, FAM_SCL, "[SCL] SET", {{KC_KEYS, "ROOT"}, {KC_SCL, "DONE"}, {0, 0}}},
    {B_EDIT, LK_SET, FAM_EDIT, "[EDIT] SET", {{KC_KEYS, "INIT / RECALL / A/B"}, {KC_EDIT, "DONE"}, {0, 0}}},
    {B_SEQ, LK_SET, FAM_SEQ, "[SEQ] TOOLS", {{KC_REC, "CLEAR ALL"}, {KC_SEQ, "DONE"}, {0, 0}}},   /* (0.6.14: REC, all six
                                                                     * tracks cleared, shown: it was nowhere) */
    /* (3.3.40) the card says what the map does: CLEAR takes the steps, AUTO the automation the knobs wrote while
     * REC was armed (rec_clear_motion), which is the option the owner asked for and the header did not name. */
    {B_REC, LK_SET, FAM_HOME, "[REC] SET", {{KC_KEYS, "CLEAR / AUTO"}, {KC_REC, "DONE"}, {0, 0}}},
    {B_SAVE, LK_SET, FAM_HOME, "[SAVE] SONG", {{KC_KEYS, "PLAY"}, {KC_OCTUP, "STORE"}, {KC_OCTDN, "RECALL"}}},
    {B_LFO, LK_SET, FAM_HOME, "[LFO] MACRO", {{KC_K14, "M1-M4"}, {KC_SELECT, "DICE"}, {KC_KEYS, "DICE / CLEAR"}}},   /* JIANT (mod.c macro_v; SELECT, F3: macro_dice, G3 clears) */
};
static const uint8_t LY_KC[LAYER_N] = {0, KC_FX, KC_GLO, KC_SCL, KC_EDIT, KC_SEQ, KC_REC, KC_SAVE, KC_LFO};
/* SCL's knobs: the key and the sequence offset (cur_page() while the layer edits or draws them: page_over) */
static const page_t LY_SCL = {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_SOFS, P_POFS}};
/* SEQ TOOLS' knobs: the PATTERN page's (the length the tools work in) */
static const page_t LY_SEQ = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}};
static const page_t *ly_page(uint32_t l) { return l == LAYER_SCL ? &LY_SCL : l == LAYER_SEQ ? &LY_SEQ : 0; }
#define LY_OPEN 2u                     /* ui.ly_t0: the map opened (no tap any more) */
#define LY_COMBO 4u                    /* .. by a combo */
#define LY_DEAD 8u                     /* .. pressed where there is no layer: does nothing */
enum { LY_INIT, LY_RECALL, LY_AB };    /* EDIT: the white keys F3 G3 A3 (FASE 4/9: A/B PRESET) */
#define layer_seen (favorites.factory[15][31])   /* bit l: layer l opened once (a byte no engine uses) */
static const khint_t FX_LATCH_FOOT[3] = {{KC_KEYS, "FX"}, {KC_OCTUP, "LATCH"}, {KC_OCTDN, "ALL OFF"}};
static const khint_t MAC_LATCH_FOOT[3] = {{KC_K14, "M1-M4"}, {KC_SELECT, "DICE"}, {KC_LFO, "DONE"}};   /* (MACRO latched) */

static struct {
    uint8_t l, oct;                    /* the layer open; OCT- / OCT+ pressed in a SET layer (bits) */
    uint8_t cook;                      /* SEQ: COOK pressed since it opened */
    uint8_t qc[8], nqc;                /* SAVE: the sections tapped in this hold (two or more: a quick chain) */
    uint8_t song;                      /* SAVE: the song KNOB 1 picked (+ 1; 0 none): in when SAVE lets go */
    uint8_t rp_dirty;                  /* REC: a setting changed (settings_save when the layer lets go) */
    uint32_t solo;                     /* GLO: the keys held that solo */
    uint32_t tap[4];                   /* GLO TAP: the last taps (fm1_ms) */
    uint8_t ntap;
    uint8_t quiet;                     /* #39: a layer closed after it opened: KNOB 1..4 do nothing until quiet_t + */
    uint32_t quiet_t;                  /* LY_QUIET_MS (fm1_ms) */
    uint8_t used;                      /* (0.6.44) a key, a knob or OCT used in the layer since it was armed */
    uint8_t pin;                       /* (2.0) FX held past FX_PIN_MS: this press pins the screen on let go */
} lys;
#define LY_QUIET_MS 250u
#define FX_PIN_MS 4000u                    /* (2.0) a Punch-in screen pins on a four-second hold, not a tap */

/* (0.6.44) FX LATCH: FX held open and let go locks its layer open, as the macros latch: its keys, knobs and map stay
 * until FX is pressed again (or another layer is held over it, for as long as it is) */
static uint8_t fx_lock;
static int layer_allowed(void) { return !ui.menu && !ui.confirm && !ui.uboot && !name_on(); }
static uint32_t ly_bit(uint32_t l) { return 1u << panel.btn[LAYERS[l].btn]; }
/* SEQ's layer is there on the SEQ pages that show the pattern only (elsewhere SEQ held opens SONG: ui_input) */
static int tools_page(void)
{
    const page_t *pg = &PAGES[ui.page];
    return !ui.home && pg->fam == FAM_SEQ &&
           (pg->graph == GR_ROLL || pg->graph == GR_STEPS || pg->graph == GR_CHANCE || pg->graph == GR_COMP ||
            pg->graph == GR_MOTION);
}
static int ly_avail(uint32_t l) { return l != LAYER_SEQ || tools_page(); }   /* (REC: on every page) */
static uint32_t ly_down(uint32_t l) { return l && (fm1_in.buttons & ly_bit(l)) != 0u; }
static uint32_t layer_bits(void)
{
    uint32_t l, m = 0;
    for (l = LAYER_FX; l < LAYER_N; l++)
        m |= ly_avail(l) ? ly_bit(l) : 0u;
    return m;
}
static uint32_t layer_btn(void) { return LAYERS[ui.layer % LAYER_N].btn; }
static uint32_t layer_open(void);
static const char *layer_head(void)                     /* FX: LATCH, and the MIDI effects' tracks (A#4) */
{
    static const char *const H[3][3] = {{"[FX] LATCH:NO", "[FX] LATCH:NO SYN", "[FX] LATCH:NO DRM"},
                                        {"[FX] LATCH:YES", "[FX] LATCH:YES SYN", "[FX] LATCH:YES DRM"},
                                        {"[FX] LOCK:YES", "[FX] LOCK:YES SYN", "[FX] LOCK:YES DRM"}};
    if (ui.layer == LAYER_MACRO && !layer_open())       /* (JIANT 0.4) the MACRO layer latched */
        return "[LFO] LATCH";
    return ui.layer == LAYER_FX ? H[fx_lock && !ui.ly ? 2 : perf_latch_on ? 1 : 0][pfx_tgt % 3u] : LAYERS[ui.layer % LAYER_N].head;
}
static uint32_t layer_open(void)
{
    if (ui.ly && (ui.ly_t0 & LY_OPEN) && ly_down(ui.ly) && layer_allowed())
        return ui.ly;
    return fx_lock && !ui.ly && layer_allowed() ? LAYER_FX : 0u;
}
static int layer_set_open(void)                 /* (FX LATCH: FX is one too, OCT- turns all off) */
{
    return layer_open() && (LAYERS[layer_open()].kind == LK_SET || (layer_open() == LAYER_FX && perf_latch_on));
}
static uint32_t layer_held(void) { return ui.ly && ly_down(ui.ly) && layer_allowed(); }

/* each pass, before the keys: what the ISR (seq.c keyboard_block) gives to a layer. Armed: its button; none
 * armed: any layer button not already down (one pressed meanwhile is armed below; one held over from before
 * is ignored, its keys stay notes); armed but dead (pressed under a dialog, a menu or NAME that has closed
 * since): nothing, its keys stay notes and FX starts no effect with no map shown; FX's effects only with FX */
static void layer_masks(void)
{
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? ly_bit(ui.ly) : layer_bits() & ~fm1_in.buttons;
    if (ui.confirm == CF_DICE_ALL && !ui.menu)          /* (TAKES v2) the GEN screen, every page: OCT+ held, the keys are
                                                         * the take layer's (gen_layer); GLO held, G4 its UNDO; silent */
        m |= 1u << panel.btn[B_OCTUP] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_GLO];   /* (NOW: OCT- held, the
                                                         * takes' keys) */
    kb_mask = m;
    perf_mask = m & ly_bit(LAYER_FX);
    fx_lock_on = (uint8_t)(fx_lock && !ui.ly && layer_allowed());
}

/* a layer button pressed (its edge) while none is armed: it is now, a dead one where no layer opens */
static void layer_arm(uint32_t pressed, uint32_t now)
{
    uint32_t l;
    if (ui.ly)
        return;
    /* (v3.3.40) A FRAME WITH NOTHING PRESSED ARMS NOTHING. This is called every frame, and the checks below ask
     * whether THIS frame's press is LFO's: on the frame after the release there is no press at all, so
     * `!(pressed & LFO)` was true and the latch that layer_let_go() had just set died one frame after it was
     * made. The cards never stayed, M1..M4 went to the page, and "one click, not two" could not work: the click
     * that should close them opened nothing. `pressed &&` in each check is the whole fix, with no new branch. */
    if (pressed && mac_latch && !(pressed & ly_bit(LAYER_MACRO))) {   /* (3.3.39) any other press: the MACRO cards go and the
                                                          * button's own page tap does the rest (see below) */
        mac_latch = 0;
        ui.force = 1;
    }
    if (fx_lock && (pressed & ly_bit(LAYER_FX))) {      /* (0.6.44) FX pressed again: the lock off, nothing else */
        fx_lock = 0;
        ui.force = 1;
        ui.ly = LAYER_FX;
        ui.ly_t0 = (now & ~15u) | 1u | LY_DEAD;
        ui_message("FX UNLOCKED");
        return;
    }
    /* (3.3.39) THE LATCH IS A PEEK, NOT A MODE. Holding LFO latches the MACRO cards (JIANT 0.4), and ui_draw draws
     * those INSTEAD of the page while the flag is up, so every other button felt dead: its press could not arm a
     * page tap (`lay` was set) and the screen kept the cards. The owner's report: holding LFO trapped the UI on that
     * screen, and only a quick LFO press -- which turned the latch off and did nothing else -- brought it back.
     * Now a press of any button drops the latch, and LFO's own press drops it and stays a plain page tap, so the
     * section opens on the release of that same click (one click, not two) and the page is drawn again at once. */
    if (pressed && mac_latch && (pressed & ly_bit(LAYER_MACRO))) {
        mac_latch = 0;
        ui.force = 1;
        return;                                         /* no arm: the release is the page tap, not a swallow */
    }
    for (l = LAYER_FX; l < LAYER_N; l++)
        if ((pressed & ly_bit(l)) && ly_avail(l)) {
            lys.used = 0;
            lys.pin = 0;
            ui.ly = (uint8_t)l;
            ui.ly_t0 = (now & ~15u) | 1u | (layer_allowed() ? 0u : LY_DEAD);
            return;
        }
}

/* the armed layer lets go (its button up): FX's macros snap back (FX LATCH: they stay); one that
 * opened, or a combo: KNOB 1..4 quiet for a while (#39: the knob still turning is not the page's) */
static void layer_let_go(uint32_t quiet)
{
    if (ui.ly == LAYER_SAVE && lys.nqc >= 2u)           /* SAVE: two or more sections tapped: a quick chain */
        quick_chain(lys.qc, lys.nqc);
    if (ui.ly == LAYER_SAVE && lys.song && lys.song - 1u != song_cur)   /* SAVE: KNOB 1 picked another song */
        (void)song_select(lys.song - 1u);
    lys.nqc = 0;
    lys.song = 0;
    if (ui.ly == LAYER_FX && !perf_latch_on)
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    if (ui.ly == LAYER_FX && (ui.ly_t0 & LY_OPEN) && !(ui.ly_t0 & (LY_DEAD | LY_COMBO)) &&
        !lys.used && lys.pin && !kb_layer && layer_allowed()) {
        fx_lock = 1;                                    /* (2.0) held FOUR SECONDS, nothing used, let go: the map
                                                         * stays (a short hold only peeks: it closes on release);
                                                         * (0.6.64) whatever FX LATCH (the effects' own: momentary by
                                                         * default) */
        ui_message("FX LOCKED: [FX] TO UNLOCK");
        quiet = 0;
        ui.force = 1;
    }
    if (ui.ly == LAYER_MACRO && (ui.ly_t0 & LY_OPEN) && !(ui.ly_t0 & LY_DEAD)) {   /* (JIANT 0.4) MACRO opened, let go: */
        mac_latch = 1;                                  /* latched (its knobs at once: no quiet time) */
        quiet = 0;
        ui.force = 1;
    }
    if (lys.rp_dirty) {                                 /* REC: its settings kept, as MENU does when it closes */
        lys.rp_dirty = 0;
        settings_save();                                /* (deferred while playing) */
    }
    if (quiet) {
        lys.quiet = 1;
        lys.quiet_t = fm1_ms;
    }
    ui.ly_t0 = 0;
    ui.ly = 0;
}

/* the layer opened: once seen, no more hint */
static void layer_opened(uint32_t l)
{
    if (!((layer_seen >> l) & 1u)) {
        layer_seen |= (uint8_t)(1u << l);
        settings_save();                                /* (deferred while playing) */
    }
    lys.l = (uint8_t)l;
    lys.cook = 0;
    lys.nqc = 0;
    lys.song = 0;
}

/* the armed button: 0, or the layer whose button was tapped (let go) */
/* (v3.5.17) FOUR LAYER ROUTINES THE FRAME NO LONGER COPIES. ui_input_frame calls each of these twice and at -Oz
 * the toolchain pasted both bodies in: the same code twice inside a 21 KB function. noinline keeps one body and
 * two calls. The module is 10 B under its cap, so this is measured on the runner's ELF, not assumed. */
static __attribute__((noinline)) uint32_t layer_gesture(uint32_t now, uint32_t combo)
{
    uint32_t *t0 = &ui.ly_t0, l = ui.ly;
    if (!l)
        return 0;
    if (!layer_allowed())
        *t0 |= LY_DEAD;
    if (ly_down(l)) {
        if (!(*t0 & (LY_OPEN | LY_DEAD)) &&
            (combo || now - (*t0 & ~15u) >= (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= LY_OPEN | (combo ? LY_COMBO : 0u);
            layer_opened(l);
        }
        if (l == LAYER_FX && !(*t0 & (LY_DEAD | LY_COMBO)) &&
            now - (*t0 & ~15u) >= (uint32_t)FX_PIN_MS * 1000u * FM1_TICKS_PER_US)
            lys.pin = 1;                                /* (2.0) four seconds: this press pins the map */
        return 0;
    }
    l = *t0 & (LY_OPEN | LY_DEAD) || combo ? 0u : l;   /* (a knob turned as it was let go: a combo, no tap) */
    layer_let_go(*t0 & LY_OPEN || combo);
    return l;
}

/* #39: KNOB 1..4 belong to no page while a layer lets go: the frame its button is let go (the turns read then
 * were made with it held), while its map still shows (its keys held after it), and LY_QUIET_MS after it closed.
 * Their turns are dropped there (ui_input); before, they edited the page under the layer (an ARP page: ARP on) */
static int layer_knobs_quiet(void)
{
    if (lys.quiet && fm1_ms - lys.quiet_t >= LY_QUIET_MS)
        lys.quiet = 0;
    return layer_allowed() && (ui.ly || ui.layer || lys.quiet);
}

/* the map shows while the button is held open, and after it while its keys are still held */
static void layer_show(void)
{
    uint32_t show = layer_allowed() ? (layer_open() ? layer_open() : kb_layer ? ui.layer : 0u) : 0u;
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
    }
}

/* a tap: the button's page; the hint until its layer has been opened once (unless the tap said something, or
 * opened NAME: EDIT on USER / PROJECT renames; never over a dialog or the menu) */
static __attribute__((noinline)) void layer_tap(uint32_t l)
{
    uint8_t m = ui.msg_t;
    if (l == LAYER_REC)                                 /* REC: arms / disarms (no page) */
        (void)rec_tap();
    else if (l == LAYER_SAVE)                           /* SAVE: its pages (presets, user sounds, projects) */
        open_family(FAM_SAVE);
    else
        (void)page_tap(LAYERS[l].btn);
    if (!((layer_seen >> l) & 1u) && ui.msg_t == m && !name_on() && !ui.confirm && !ui.menu) {
        ui_say("HOLD [", KC[LY_KC[l]].label);
        str_cat(ui.msg, sizeof ui.msg, "] QUICK");
        ui.msg_t = 90;                                  /* ~1.5 s */
    }
}

static uint32_t snd_id(void) { return TSEL->eng_req | (uint32_t)TSEL->preset << 8 | (uint32_t)TSEL->user << 16; }
/* EDIT RECALL: the section playing has a stored sound to come back to */
static int edit_recallable(void) { return project_recall_slot() >= 0; }
static int edit_recallable_cached(void)              /* (FASE 2/5) drawing reads the bank's cache, never proj_scratch */
{
    int s = project_recall_slot_cand();
    return s >= 0 && graph_project_used((uint32_t)s);
}

/* GLO TAP: from the third tap the tempo of the taps (the last 4); 2 s without one starts over. INT clock only */
static void glo_tap(void)
{
    uint32_t n = lys.ntap, i;
    if (song.g[G_CLOCK]) {
        ui_message("TAP: CLK IS EXT");
        return;
    }
    if (n && fm1_ms - lys.tap[n - 1u] > 2000u)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            lys.tap[i] = lys.tap[i + 1u];
        n = 3;
    }
    lys.tap[n++] = fm1_ms;
    lys.ntap = (uint8_t)n;
    if (n >= 3u && lys.tap[n - 1u] != lys.tap[0]) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)(60000u * (n - 1u) / (lys.tap[n - 1u] - lys.tap[0])),
                                       GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}

/* SEQ TOOLS: white key place p's action on the selected track (ui_tools.c), "STOP TO EDIT" while a song plays */
static void tools_key(uint32_t p)
{
    const char *m;
    char n[4];
    if (!tl_cell(TSEL, p))
        return;
    if (busy_stop())
        return;
    if (!(m = tl_do(TSEL, p, ui.lane)))
        return;
    if (p == TL_COOK && lys.cook < 99u) {               /* "COOKED 3": the third since the layer opened */
        lys.cook++;
        fmt_int(n, lys.cook);
        ui_say("COOKED ", n);
    } else {
        ui_message(m);
    }
    ui.force = 1;
}

/* REC: CLEAR, the selected track's steps and automation (and ARP's latched chord), no dialog, as SEQ TOOLS' CLEAR
 * (up to 1.1.4 REC held on SEQ asked first, CF_CLEAR_SEQ) */
static void rec_clear(void)
{
    track_t *t = TSEL;
    if (busy_stop())
        return;
    if (seq_is_empty(t) && !motion_count(t)) {
        ui_message("NOTHING TO CLEAR");
        return;
    }
    undo_mark();                                        /* (0.6.21) UNDO: GLO + G4 */
    load_begin(t, LOAD_PAT);
    track_defaults_steps(t);
    load_end(t);
    latch_drop_req |= (uint8_t)(1u << (t - trk));       /* (0.6.19) the latched chord too (events_block) */
    {   /* (0.6.28) which track: the others play on */
        char cb[16] = "T1 CLEARED";
        cb[1] = (char)('1' + (t - trk));
        ui_say(cb, "");
        str_cpy(ui.msg2, "SEQ+REC: ALL TRACKS", sizeof ui.msg2);
    }
    ui.force = 1;
}
/* (3.3.39) REC + F#3: THE AUTOMATION GOES, THE STEPS STAY. The knobs turned while REC is armed write automation into
 * the take (motion_capture); until now the only way back was SEQ's CLR AUTO or REC + the page button that wrote it,
 * both of which ask the user to know which page wrote what. This is the one-place undo for "what I recorded by
 * moving knobs": the selected track's automation, every page of it, its values back to the stored ones. */
static void rec_clear_motion(void)
{
    track_t *t = TSEL;
    if (busy_stop())
        return;
    if (!motion_count(t)) {
        ui_message("NOTHING RECORDED");
        return;
    }
    undo_mark();                                        /* (0.6.21, as CLEAR: GLO + G4 brings it back) */
    (void)motion_clear_auto(t);
    {
        char cb[20] = "T1 AUTOMATION GONE";
        cb[1] = (char)('1' + (t - trk));
        ui_say(cb, "");
        str_cpy(ui.msg2, "SEQ+REC: ALL TRACKS", sizeof ui.msg2);
    }
    ui.force = 1;
}
/* REC's settings, row r (G3, KNOB 1): CLICK as MENU > AUDIO steps it (ui.c rp_*). TONIC: COUNT-IN and CLICK LEVEL
 * left the layer (MENU > AUDIO still has them) */
#define RL_N 1u
static const uint8_t RL_F[RL_N] = {RP_CLICK};
/* (3.3.39) CLICK's three values, one row (rl_name was a call that threw its first argument away) */
#define rl_name(r, v) CLICK_N[(v) % 3u]
/* (3.3.39) the map's left column, row by row: the two actions and then the setting */
#define RL_ROWS (2u + RL_N)                          /* CLEAR, CLEAR AUTOMATION, then the settings */
/* the row's icon and caption, in row order: the actions first, the setting after them (RL_F[0] is row 2)
 * (3.3.39) one table per column instead of two indexed by a ternary: the loop reads REC_ROW_*[r] */
static const uint8_t REC_ROW_ICON[RL_ROWS] = {ICON_CLEAR, ICON_X_MOTION_REC, ICON_TEMPO};
static const char *const REC_ROW_CAP[RL_ROWS] = {"CLEAR", "AUTO", "CLICK"};
static void rec_set(uint32_t r, uint32_t v)
{
    if (v == rp_get(RL_F[r]))
        return;
    rp_put(RL_F[r], v);
    lys.rp_dirty = 1;
}
static void rec_key(uint32_t p)
{
    uint32_t r = p - 2u, v;
    if (p == 0u) {
        rec_clear();
        return;
    }
    if (p == 1u) {
        rec_clear_motion();
        return;
    }
    v = (rp_get(RL_F[r]) + 1u) % 3u;                    /* the next value, round */
    rec_set(r, v);
    ui_say("CLICK ", rl_name(r, v));
}

/* SAVE, the song layer (song_chain.c): white key p. 1..4 (F3..B3) play section A..D (on the next bar; tapped in a row
 * in one hold: a quick chain, layer_let_go), 5..8 (C4..F4) store the music into A..D, 13 (D5) LOOP / SONG (what PLAY
 * plays), 14 (E5) SONG REC, 16 (G5) the SONG page */
#define SK_PLAY 0u                                       /* the song layer's keys (white key places) */
#define SK_STORE 4u
#define SK_MODE 12u
#define SK_REC 13u
#define SK_PAGE 15u
static void song_key(uint32_t p)
{
    uint32_t k;
    if (p < SK_STORE) {
        if (lys.nqc < sizeof lys.qc)
            lys.qc[lys.nqc++] = (uint8_t)p;
        if (lys.nqc == 1u)
            (void)section_jump(p);                       /* (the first: at once, as a single tap) */
        else {
            char b[24] = "CHAIN";
            for (k = 0; k < lys.nqc && k < 8u; k++) {
                char c[3] = {' ', (char)('A' + lys.qc[k]), 0};
                str_cat(b, sizeof b, c);
            }
            ui_message(b);
        }
    } else if (p < SK_STORE + 4u) {
        section_store(p - SK_STORE);
    } else if (p == SK_MODE) {
        live.mode ^= 1u;
        ui_message(live.mode ? "PLAY: THE SONG" : "PLAY: THE LOOP");
    } else if (p == SK_REC) {
        song_rec_toggle();
    } else if (p == SK_PAGE) {
        for (k = 0; k < NPAGES && PAGES[k].graph != GR_SONG; k++)
            ;
        if (k < NPAGES) {
            ui.home = 0;
            ui.page = (uint8_t)k;
            page_entered();
        }
    }
}

/* a key pressed in layer l (k: 0 = F3 .. 26 = G5) */
/* (JIANT 0.4) MACRO DICE: random routes from M1..M4 to what each track's sound has (its engine's parameters, CUT,
 * SHP, the sends, a little PITCH), two a track into its free MOD slots, the macros spread so each moves two tracks:
 * the instrument invites a turn from the start, the routes there to tune (MOD) or keep (saved with the project).
 * mode 0 (each power-on, project.c autosave_boot then main.c): only a track with no macro route yet, so a session
 * restored keeps its own; 1 (MACRO layer F3): the macros' routes rolled again; 2 (G3): the macros' routes cleared */
/* (JIANT 0.5) a track that sounds now: not muted, and a voice of it ringing, or (playing) a step of its pattern on */
static int track_sounding(const track_t *t)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN];
    if (t->p[P_MUTE])
        return 0;
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).stage && V(t, i).stage < 4u)
            return 1;
    if (song.playing)
        for (i = 0; i < len && i < NSTEP; i++)
            if (step_on(&seq_steps(t)[i]))
                return 1;
    return 0;
}
static void macro_dice(uint32_t mode)
{
    static const uint8_t DST[] = {MD_CUT, MD_SHP, MD_E1, MD_E1 + 1, MD_E1 + 2, MD_E1 + 3, MD_E1 + 4, MD_E1 + 5, MD_E1 + 6,
                                  MD_E1 + 7, MD_E1, MD_E1 + 1, MD_E1 + 2, MD_E1 + 3, MD_DLY, MD_REV, MD_PITCH, MD_DIST};   /* (the
                                                         * engine's, its first four twice as likely) */
    uint32_t k, j, n;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t has = 0, used = 0;
        for (j = 0; j < 4u; j++) {
            int16_t *m = &t->p[P_M1SRC + 3u * j];
            if (m[0] >= MS_M1 && m[0] < MS_M1 + 4) {
                if (mode) m[0] = m[1] = m[2] = 0;
                else has = 1;
            }
            if (m[0]) used |= 1u << m[1];
        }
        if (has || mode == 2u)
            continue;
        if (mode == 1u && !track_sounding(t))           /* (JIANT 0.5) a reroll: only the tracks that sound now */
            continue;
        if (mode == 3u && t->p[P_MUTE])                 /* (0.6.21) DICE ALL: every track not muted */
            continue;
        for (j = 0, n = 0; j < 4u && n < 2u; j++) {
            int16_t *m = &t->p[P_M1SRC + 3u * j];
            uint32_t d, tries;
            if (m[0])
                continue;
            for (tries = 0; tries < 16u; tries++) {     /* a destination the sound has, not used on this track */
                const param_desc_t *pd;
                d = DST[rng() % sizeof DST];
                if ((used >> d) & 1u)
                    continue;
                if (d >= MD_E1 && d < MD_E1 + 8u &&
                    ((pd = track_desc(t, P_E0 + (d - MD_E1))) == 0 || pd->max <= pd->min || param_label(pd)[0] == '-' ||
                     pd->fmt == F_SEMI))                /* (V10.38) never an interval, INT: out of tune */
                    continue;
                break;
            }
            if (tries == 16u)
                continue;
            used |= 1u << d;
            m[0] = (int16_t)(MS_M1 + (k + 2u * n) % 4u);
            m[1] = (int16_t)d;
            m[2] = (int16_t)((d == MD_PITCH ? 4 + (int32_t)(rng() % 9u) : 24 + (int32_t)(rng() % 40u)) * (rng() & 1u ? 1 : -1));
            n++;
        }
    }
}

/* (JIANT 0.4) the session's macros (main.c after autosave_boot; the emulator too): the random numbers seeded by
 * something of this power-on, then the routes the tracks have none of */
static void session_dice(uint32_t seed)
{
    rng_state ^= seed * 2654435761u;
    if (!rng_state)
        rng_state = 0x1234567u;
    macro_dice(0);
}

/* GLO's white keys after the SOLOs (F3 ..): unmute all, tap tempo; KNOB 1..4: the levels from track trk_base4() */
#define GLO_ALL 6u                                      /* (FASE 1) E4: UNMUTE ALL keeps its key (it was NTRK when
                                                         * six parts filled 1..6; five leaves a spare key, not a move) */
#define GLO_TAP 7u
#define GLO_UNDO 8u                                     /* (0.6.21) G4: UNDO the last big change (project.c undo_do) */
#define GLO_FRZ 9u                                      /* (0.6.43) A4: MUTATE frozen / free (project.c mutate_poll) */
static void layer_key(uint32_t l, uint32_t k)
{
    uint32_t p = key_place(k), i;
    if (l == LAYER_FX && key_black(k) && p < NTRK) {    /* (1.8) the track mutes: latch, not hold */
        trk[p].p[P_MUTE] = (int16_t)!trk[p].p[P_MUTE];
        ui.force = 1;
    } else if (l == LAYER_GLO) {
        if (key_black(k)) {
            if (p < NTRK)
                trk[p].p[P_MUTE] = (int16_t)!trk[p].p[P_MUTE];
            else if (p >= FX_KEY0 && p < FX_KEY0 + 4u)     /* (FASE 1) the DRUM group keys keep their places */
                dx_mute_set(dx_mute ^ (1u << (p - FX_KEY0)));
        } else if (p < NTRK) {
            lys.solo |= 1u << k;                        /* (layer_masks: perf_solo while held) */
        } else if (p == GLO_ALL) {
            for (i = 0; i < NTRK; i++)
                trk[i].p[P_MUTE] = 0;
            dx_mute_set(0);
        } else if (p == GLO_TAP) {
            glo_tap();
        } else if (p == GLO_FRZ) {
            mut_freeze = (uint8_t)!mut_freeze;
            ui_message(mut_freeze ? "MUTATE FROZEN" : "MUTATE FREE");
        } else if (p == GLO_UNDO) {
            if (busy_stop())
                return;
            if (undo_do())
                ui_message("NOTHING TO UNDO");
            else
                ui_message("UNDONE (AGAIN: REDO)");
        }
    } else if (l == LAYER_SCL) {
        TSEL->p[P_ROOT] = (int16_t)((k + 5u) % 12u);    /* the key's note name (F3 = F) */
    } else if (l == LAYER_MACRO && !key_black(k) && p < 2u) {   /* (JIANT 0.4) F3 DICE, G3 CLEAR */
        if (!busy_stop()) {
            macro_dice(p ? 2u : 1u);
            ui_message(p ? "MACROS CLEARED" : "MACROS DICED");
        }
    } else if (l == LAYER_EDIT && key_black(k) && p < NLANE && drum_track(TSEL)) {
        dx_mute_set(dx_mute ^ DXM_LANE(p));             /* DRUM: black keys 1..8 mute each sound (lit = sounding) */
    } else if (l == LAYER_EDIT && !key_black(k) && p == LY_AB) {
        if (pc_compare(TSEL))                        /* (FASE 4/9) the preset against the edit, one key each way */
            ui_message("NOTHING TO COMPARE");        /* (or nothing edited yet) */
    } else if (l == LAYER_EDIT && !key_black(k) && p <= LY_RECALL) {
        if (busy_stop())
            return;
        if (p == LY_RECALL && !edit_recallable())
            ui_message("NOTHING SAVED");
        else
            confirm_open(p == LY_INIT ? CF_INIT_SOUND : CF_RECALL_SOUND, song.sel);   /* (the dialog closes the layer) */
    } else if (l == LAYER_REC) {
        if (!key_black(k) && p < RL_ROWS)
            rec_key(p);
    } else if (l == LAYER_SEQ) {
        if (!key_black(k))
            tools_key(p);
        else if (p < NLANE && drum_track(TSEL))
            ui.lane = (uint8_t)p;                       /* (black keys 1..8: the lane, as on the grid) */
    } else if (l == LAYER_SAVE && !key_black(k)) {
        song_key(p);
    }
}
/* each pass: the keys the layer got now; then GLO's solo: the tracks of its keys still held (perform.c) */
static void layer_keys(uint32_t keys)
{
    uint32_t k, l = layer_open() ? layer_open() : ui.layer, s = 0;
    if (keys) lys.used = 1;
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u)
            layer_key(l, k);
    lys.solo &= kb_layer;
    for (k = 0; k < 27u; k++)
        if ((lys.solo >> k) & 1u)
            s |= 1u << key_place(k);
    perf_solo = (uint8_t)s;
}

/* KNOB 1..4 in the open layer: its own (FX macros, GLO levels, EDIT's sound), else the four of its page */
static __attribute__((noinline)) void layer_knob(uint32_t k, int32_t s)
{
    uint32_t l = layer_open();
    lys.used = 1;
    if (l == LAYER_FX) {                                /* perform.c perf_k, not recorded */
        /* (3.2) DEPTH lives on KNOB 2, under its own card in the map's left/right pair, and CRUSH
         * moves to KNOB 4: the owner reached for the second knob for the effect's level every time.
         * The engine keeps its slots (perf_k[1] CRUSH, perf_k[3] DEPTH); only the knob that writes
         * them changed, so the DSP, the saved presets and the metering are untouched. */
        uint32_t m = k == 1u ? 3u : k == 3u ? 1u : k;
        if (m == 3u)
            s = -s;                                     /* DEPTH (100 - perf_k[3]) rises to the right (#40: it fell) */
        perf_k[m] = (int8_t)clamp(perf_k[m] + accel(EN_K1 + k, s, m ? 100 : 200), m ? 0 : -100, 100);   /* (#126) */
    } else if (l == LAYER_GLO) {                        /* T1..T4 LEVEL (T5, T6 selected: T3..T6), recorded as on MIXER */
        track_t *t = &trk[k + trk_base4()];
        int16_t *vp = &t->p[P_LEVEL];
        *vp = (int16_t)clamp(*vp + accel(EN_K1 + k, s, TP[P_LEVEL].max - TP[P_LEVEL].min), TP[P_LEVEL].min,
                             TP[P_LEVEL].max);
        motion_capture(t, P_LEVEL, *vp);
    } else if (l == LAYER_SAVE) {                       /* KNOB 1: the song (in when SAVE lets go); 2..4: none */
        if (k == 0u)
            lys.song = (uint8_t)(clamp((int32_t)(lys.song ? lys.song - 1u : song_cur) + (s > 0 ? 1 : -1), 0,
                                       NSONG - 1) + 1);
    } else if (l == LAYER_MACRO) {                      /* M1..M4 (the project's; the MOD slots that name them) */
        macro_v[k] = (uint8_t)clamp(macro_v[k] + accel(EN_K1 + k, s, 127), 0, 127);
    } else if (l == LAYER_REC) {                        /* CLICK (KNOB 2..4: none) */
        if (k < RL_N)
            rec_set(k, (uint32_t)clamp((int32_t)rp_get(RL_F[k]) + s, 0, 2));
    } else if (l) {                                     /* the page's knobs, wherever the page is */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        edit_param(k, s);
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    }
}

/* PLAY with GLO held open: RESTART (from the top, playing on); stopped: PLAY. 1 = done here */
static int layer_play(void)
{
    if (layer_open() != LAYER_GLO || chain_busy())
        return 0;
    if (song.g[G_CLOCK] && song.playing) {
        ui_message("RESTART: CLK IS EXT");
        return 1;
    }
    transport_req = song.playing ? 3u : 1u;
    return 1;
}

/* OCT- / OCT+ pressed with a SET layer's button down (FX LATCH: FX's) before it opened: a combo, so it opens now,
 * before oct_taps and layer_oct read it (else the press was nobody's: no put back / ALL OFF, no octave) */
static void layer_oct_open(uint32_t pressed)
{
    uint32_t l = ui.ly, oct = 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if ((pressed & oct) && l && !(ui.ly_t0 & (LY_OPEN | LY_DEAD)) && layer_held() &&
        (LAYERS[l].kind == LK_SET || (l == LAYER_FX && perf_latch_on))) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(l);
    }
}

/* OCT- / OCT+ in a SET layer: no octave (TONIC: no put back; FX LATCH: OCT- all off). Returns the taps left */
static __attribute__((noinline)) uint32_t layer_oct(uint32_t pressed, uint32_t oct)
{
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], mine, set = (uint32_t)layer_set_open();
    if (set || ui.ly == LAYER_FX)                       /* FX: OCT- all off, OCT+ LATCH (3.1) */
        lys.oct |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    if (ui.ly && (pressed & (1u << dn | 1u << up)))
        lys.used = 1;                                   /* (0.6.44: an OCT with it: no FX lock) */
    mine = oct & lys.oct;
    if (!set && (ui.ly == LAYER_FX || lys.oct))
        mine &= 2u;                                     /* LATCH off: only OCT+ is the map's; OCT- is the octave
                                                         * (lys.oct: the press began on the open map) */
    if ((mine & 1u) && set && lys.l == LAYER_FX) {      /* OCT- (FX LATCH): every effect and macro off */
        perf_latched = 0;
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
        ui_message("FX ALL OFF");
    }
    if ((mine & 2u) && lys.l == LAYER_FX) {             /* (3.1) OCT+: FX LATCH on / off, saved. This is the
                                                         * path the map's card has always advertised and the one
                                                         * that was missing: without it the setting could only be
                                                         * changed in MENU > CONTROL, so the card stayed OFF. */
        ui_prefs ^= PREF_LATCH;
        perf_latched = 0;                               /* no effect survives the change of mode */
        perf_latch_on = (uint8_t)((ui_prefs & PREF_LATCH) != 0u);
        settings_save();
        ui.force = 1;
        ui_message(perf_latch_on ? "FX LATCH ON" : "FX LATCH OFF");
    }
    if (lys.l == LAYER_SAVE && (mine & 2u)) {           /* SAVE + OCT+: STORE the music into the section playing */
        if (live.cur < 0)
            ui_message("PLAY A SECTION FIRST");
        else
            section_store((uint32_t)live.cur);
    }
    if (lys.l == LAYER_SAVE && (mine & 1u))             /* SAVE + OCT-: RECALL it as it was stored */
        section_recall();
    lys.oct &= (uint8_t)(((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1);
    return oct & ~mine;
}

/* --------------------------------------------------------- the LEDs --- */
/* lit = in effect now (held, the value, a track sounding), breathing = can be pressed (*br: dark .. ~60 % and
 * back, ~1.1 s, hal/fm1_input.h fm1_led_breath; was a hard 250 ms blink, #119), dark = nothing there */
static int glo_sounding(uint32_t t) { return !trk[t].p[P_MUTE] && (!perf_solo || ((perf_solo >> t) & 1u)); }
static int glo_drums(void)                              /* a track plays DRUM: GLO shows its group mutes */
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        if (drum_track(&trk[i]))
            return 1;
    return 0;
}
static int rec_clearable(void) { return !seq_is_empty(TSEL) || motion_count(TSEL) != 0u; }
static uint32_t layer_leds(uint32_t *br)
{
    uint32_t k, m = 0, n = 0, l = ui.layer, held = perf_held | perf_latched, ok = perf_avail();
    uint32_t mask = scale_mask(TSEL), root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), b = (uint32_t)key_black(k), on = 0, can = 0, e;
        if (l == LAYER_FX) {                            /* (1.8) mutes latch; effects breathe, held lit */
            if (b && p < NTRK) {
                on = trk[p].p[P_MUTE] != 0;
                can = 1;
            } else {
                e = perf_key(k);
                can = PF_IS(e) && ((ok >> e) & 1u);
                on = can && ((held >> e) & 1u);
            }
        } else if (l == LAYER_GLO) {                    /* sounding lit; SOLO held lit, the others, C4, F4 breathe */
            on = b ? (p < NTRK && glo_sounding(p)) ||
                      (p >= FX_KEY0 && p < FX_KEY0 + 4u && !((dx_mute >> (p - FX_KEY0)) & 1u))
                   : p < NTRK && ((lys.solo >> k) & 1u);      /* (a group sounding: lit) */
            can = !b && ((p < NTRK && p < trk_live) || p == GLO_ALL || (p == GLO_TAP && !song.g[G_CLOCK]) ||
                         (p == GLO_UNDO && undo_ok) || p == GLO_FRZ);   /* (the keys that do something breathe: not an
                                                         * asleep track's) */
            on |= !b && p == GLO_FRZ && mut_freeze;      /* (0.6.43: FREEZE on: lit) */
        } else if (l == LAYER_SCL) {                    /* the root lit, the scale's notes breathe */
            e = (k + 5u + 12u - root) % 12u;
            on = e == 0u;
            can = (mask >> e) & 1u;
        } else if (l == LAYER_EDIT && !b) {             /* INIT and RECALL breathe (RECALL: a stored section) */
            can = !chain_busy() && (p == LY_INIT || (p == LY_RECALL && edit_recallable_cached()) ||
                                    (p == LY_AB && pc_side(TSEL) != 0));
        } else if (l == LAYER_EDIT && p < NLANE && drum_track(TSEL)) {   /* DRUM: a sound sounding lit, muted dark */
            on = !dx_lane_muted(p);
        } else if (l == LAYER_SEQ) {                    /* the tools breathe (not while a song plays); DRUM: the lane */
            on = b && p < NLANE && drum_track(TSEL) && p == ui.lane;   /* lit, the other lanes breathe */
            can = b ? p < NLANE && drum_track(TSEL) : tl_cell(TSEL, p) && !chain_busy() &&
                  (p != TL_CAUTO || motion_count(TSEL));   /* (CLR AUTO: automation to clear) */
        } else if (l == LAYER_SAVE && !b) {             /* the section playing lit, the saved ones and the */
            on = (p < SK_STORE && live.cur == (int8_t)p) || (p == SK_REC && live.srec) ||   /* actions breathe */
                 (p == SK_MODE && live.mode);
            can = p < SK_STORE ? graph_project_used(p) : p < SK_STORE + 4u || p == SK_MODE || p == SK_REC || p == SK_PAGE;
        } else if (l == LAYER_REC && !b && p < RL_ROWS) {   /* the click on: lit, else it breathes; the two CLEARs:
                                                             * something to clear, and not while a song plays */
            on = p == 2u && rp_get(RP_CLICK) != 0u;
            can = p == 0u ? !chain_busy() && rec_clearable()
                : p == 1u ? !chain_busy() && motion_count(TSEL) != 0u : 1u;
        }
        m |= on << k;
        n |= (can & !on) << k;
    }
    if (br)
        *br = n;
    return m;
}

/* ------------------------------------------------------ the overlay --- */
/* One template: the header names the button and the kind ("[GLO] SET"); the cards are KNOB 1..4; the panel the
 * map of the keys as cells (the key's note name, a Fukiai icon, a name; FX's effects: the icon alone, 24 px, the
 * REPEATs' division in the other corner); the footer the keycaps. A cell: RAISE
 * (can be pressed), the selection's fill (the value now, SET), the accent (held, HOLD), DIM (cannot now: pressing
 * it says why), KEY (a muted track, as the MUTE badge); HOLD cells in a SET layer: a corner triangle */
static const char *const PF_NAME[PF_M1] = {"1/8", "1/16", "1/32", "LPF", "HPF",          /* the audio ones (perform.c) */
    "OCT-", "OCT+", "1/2", "DEC-", "DEC+", "ST8", "ST16", "ATK+", "ARP", "RND"};            /* the MIDI ones (pfx.c) */
static const char *const PF_BANK2[5] = {"REV", "FRZ", "TAPE", "GLCH", "RTRG"};
static const char W_NOTE[16] = {'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G'};
static const char B_NOTE[11] = {'F', 'G', 'A', 'C', 'D', 'F', 'G', 'A', 'C', 'D', 'F'};   /* black keys 1..11: F# G# A# C# D# F# .. F# */
#define G6_X(c) (7 + 38 * (int32_t)(c))                 /* (JIANT 0.6) a cell per track: 36 px wide, 2 px apart */
#define G6_W 36
#define LC_X(c) (6 + 58 * (int32_t)(c))                 /* cell column c: 54 px wide, 4 px apart */
#define LC_W 54
#define LC_H 42                                          /* the big cells: rows at y 4 and 50 */
#define LF_X(c) (7 + 46 * (int32_t)(c))                 /* FX: the 10 effects, 5 a row (F3 .. C4, D4 .. A4), 42 px: x 7 .. 233 */
#define LF_W 42
#define LM_Y 96                                          /* the black keys' row (22 px) */
#define LFR_P 20                                         /* (QG-1) FX: the 15 white-key effects, 5 x 3, 18 high */
#define LFR_H 18
#define LF_Y 4                                            /* the effects occupy the map's first three rows */
#define LFM_Y 78                                         /* .. the mutes' row, the black effects' row under it */
#define LFX_Y 98
#define LFB_H 16
#define LM_H 22
enum { LS_OFF, LS_SEL, LS_HELD, LS_WAIT, LS_DIM, LS_MUTE };

static int32_t lc_w = LC_W;                              /* the cells' width (FX's effects: LF_W) */
static uint8_t lc_soft;                                  /* (QG-1) FX: a rounded performance pad, not a key cell */
static uint16_t lc_fill(uint32_t st, uint16_t *ink)
{
    *ink = st == LS_DIM ? T_DIM : T_THEME;
    if (st == LS_MUTE) {
        *ink = T_INK;
        return T_KEY;
    }
    if (st == LS_HELD) {
        *ink = T_BG;
        return T_ACCENT;
    }
    if (st == LS_SEL || st == LS_WAIT) {
        *ink = T_INK;
        return T_THEME;
    }
    return T_RAISE;
}
/* a cell at x, y, h px high: big (h > 30) the icon over the name (FX's effects, LF_W wide: the icon alone, 24 px,
 * under the note; a name: in the top right corner); a name: compact, the icon at the right (none: no icon); else a
 * black key's: two icons at the right. tri: a HOLD cell in a SET layer */
/* a cell's box: its fill on the panel. LINE: a RAISE (idle) cell is not filled, and 1 px rules divide the
 * cells: one in the gap left of a cell (not the first column) and one in the gap above it (not the first row), each
 * across the gap's corner, so they meet in a grid. Cells are 4 px apart from x 6, y 4. Returns the fill */
static uint16_t lc_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill)
{
    if (lc_soft) {                                      /* (QG-1) rounded pad: soft corners, a quiet inner edge */
        uint16_t in = fill == T_RAISE ? ux_mix(T_SURF, T_THEME, 7) : fill;
        cv_rrect(x, y, w, h, 6, in, T_SURF);
        if (fill == T_ACCENT)
            cv_rect(x + 6, y + 1, w - 12, 1, ux_mix(fill, T_INK, 55));
        return in;
    }
    if (ux.style) {
        if (fill == T_RAISE)
            fill = T_SURF;
        if (x > 7)                                       /* (not the first column: x 6, FX's 7) */
            cv_rule(x - 2, y > 4 ? y - 4 : y, 1, h + (y > 4 ? 4 : 0));
        if (y > 4)
            cv_rule(x > 7 ? x - 4 : x, y - 2, w + (x > 7 ? 4 : 0), 1);
    }
    if (ux.chamfer && !ux.style) {                       /* (JIANT 0.5) a pad: an idle cell its outline (violet, cut corners)
                                                         * on a faint tint; a held one hot (orange .. yellow) */
        if (fill == T_RAISE) {
            uint16_t ol = ux_mix(T_SURF, T_THEME, 48), in = ux_mix(T_SURF, T_THEME, 9);
            int32_t k;
            cv_rrect(x, y, w, h, 4, in, T_SURF);         /* (one box: the lint's cell) and its outline in lines */
            cv_bevel(x + 3, y, w - 6, h, ol, ol);
            cv_rect(x, y + 3, 1, h - 6, ol);
            cv_rect(x + w - 1, y + 3, 1, h - 6, ol);
            for (k = 0; k < 3; k++) {
                cv_pset(x + k, y + 3 - k, ol);
                cv_pset(x + w - 1 - k, y + 3 - k, ol);
                cv_pset(x + k, y + h - 4 + k, ol);
                cv_pset(x + w - 1 - k, y + h - 4 + k, ol);
            }
            return in;
        }
        if (fill == T_ACCENT)
            fill = heat_col(200);
    }
    cv_rrect(x, y, w, h, 4, fill, T_SURF);
    return fill;
}
static void lcell(int32_t x, int32_t y, int32_t h, const char *note, uint32_t icon, uint32_t icon2, const char *name,
                  uint32_t st, int tri)
{
    uint16_t ink, fill = lc_fill(st, &ink), idle = fill == T_RAISE;
    fill = lc_box(x, y, lc_w, h, fill);
    if (lc_soft)                                        /* the label contrasts with the pad on every palette */
        ink = fill == T_ACCENT || fill == T_SEL || fill == T_THEME ? T_INK : T_TEXT;
    if (lc_soft) {                                      /* a quiet hardware LED and a top highlight: the pad's state
                                                         * reads before the label does, without a second border */
        uint16_t led = st == LS_HELD ? T_ACCENT : st == LS_WAIT ? T_THEME : st == LS_DIM ? T_DIM : T_LINE;
        cv_rect(x + 4, y + 3, 2, 2, led);
        cv_rect(x + 4, y + 2, lc_w - 8, 1, ux_mix(fill, T_INK, 34));
        if (st == LS_HELD)
            cv_rect(x + 3, y + 7, 1, h - 11, ux_mix(fill, T_INK, 55));
    }
    if (note)
        cv_text_on(x + 5, y + 3, &AF_S, note, idle ? T_MID : ink, fill);
    if (h > 30 && lc_w == LF_W) {
        GFX_HOOK_ALIGN(x, 0, x + lc_w, 0, AL_H, "FX cell icon centred across");
        cv_icon_on(x + (lc_w - 24) / 2, y + h - 25, 24, icon, ink, fill);   /* (its ink: rows 3 .. 20 of 24) */
        if (name)
            cv_text_r(x + lc_w - 5, y + 3, &AF_S, name, ink, fill);
    } else if (h > 30) {                                   /* the icon's cell over the name, 6 px between, centred */
        int32_t t = y + HALF_UP(h - (16 + 6 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        GFX_HOOK_ALIGN(x, 0, x + lc_w, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_icon_in(x, t, lc_w, 0, 16, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + lc_w, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + 22 - AF_S_CAP_Y, lc_w, &AF_S, name, ink, fill);
    } else if (name && h > 24) {                           /* the same, 12 px, 2 px between (the icon at a side) */
        int32_t t = y + HALF_UP(h - (12 + 2 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        cv_icon_on(note ? x + lc_w - 17 : x + 5, t, 12, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + lc_w, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + 14 - AF_S_CAP_Y, lc_w, &AF_S, name, ink, fill);
    } else if (name) {                                     /* a key's row: the icon and the name on its middle */
        if (!note && icon < ICON_COUNT) {                  /* (the EDIT layer: the engine's icon instead of the key) */
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_icon_in(x + 3, y, 0, h, 12, icon, ink, fill);
        }
        /* The 18 px PUNCH-IN pads use direct drawing: cv_text_r's measured width was not reliable in the
         * WebAssembly build (the labels vanished there while the same code was correct on the host). */
        cv_text_on(note ? x + 22 : x + (lc_w - text_w(&AF_S, name)) / 2, y + 3, &AF_S, name, ink, fill);
    } else {
        /* (QG-1 stage 3) a hook declares the box for the item drawn next: one declared for an icon that is not
         * there was paired with whatever came after (a cell 23 px below), a false finding */
        if (icon != ICON_NONE) {                            /* (JIANT 0.6: a narrow cell, G6_W, the track's alone) */
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_icon_in(x + lc_w - 31, y, 0, h, 12, icon, ink, fill);
        }
        if (icon2 != ICON_NONE) {
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_icon_in(x + lc_w - (lc_w < LC_W ? 14 : 17), y, 0, h, 12, icon2, ink, fill);
        }
    }
    if (tri) {
        int32_t j;
        for (j = 0; j < 4; j++)
            cv_rect(x + lc_w - 7 + j, y + 2 + j, 4 - j, 1, ink);
    }
}
static void bnote(char *n, uint32_t t) { n[0] = B_NOTE[t]; n[1] = '#'; n[2] = 0; }

/* (1.8) PUNCH-IN FX: the keys ARE the map. No effect cards: the ten white
 * assignments and the black keys' functions are written inside the physical
 * keys, vertically, so the keyboard can use the whole panel. The assignments
 * come from perf_key() (seq.c), the same function the ISR uses: a label can
 * never drift from the DSP. Bank 1 is the original map; bank 2 replaces
 * F3..C4 with the five buffer effects. The black keys 1..6 are the six
 * latched track mutes; G#4 VIB, A#4 TGT, C#5 GATE, D#5 RTRG, F#5 DIVE.
 * A#4 short press steps TGT (ALL / SYN / DRM), long press switches bank.
 *
 * (1.8.1) The old top row of FILTER / CRUSH / THROW / DEPTH cards is gone. The
 * three hidden macros still work on KNOB 1..3; the fourth, DEPTH, is shown in
 * the map's header. (2.0) Two cards, DEPTH and LATCH: BANK, TARGET and TRACK
 * were readouts the map already shows, and OCT+ now flips LATCH from here. The
 * map itself now starts where the cards were: the keyboard is 170 px high,
 * not 122, and the white keys are 118 px tall below the cards' band. */
static const char *const FX_BANK2[5] = {"REV", "FRZ", "TAPE", "GLCH", "RTRG"};
static const char *const FX_BLACK[5] = {"VIB", "TGT", "GATE", "RTRG", "DIVE"};
#define FX_H H_GRAPH                             /* (FASE FX LATCH) the map is the graph band: 122 rows, and
                                                  * the state it used to carry in its own cards is the standard
                                                  * card row above (layer_cards), like every other layer */
#define FX_KEY_Y 10                             /* (FASE FX LATCH) the row behind is 6 px above the keys: on
                                                  * the map's first row it was clipped away */
#define FX_KEY_H (FX_H - FX_KEY_Y - 4)           /* 108 px white keys, 50 px black keys */
#define FX_KEY_X0 9                              /* 16 x 12 px keys, 2 px apart: 222 px, x 9..230 */
#define FX_WHITE_W 12
#define FX_WHITE_GAP 2
#define FX_BLACK_W 10                              /* (3.1) 10, not 8: the M of M1..M6 is 9 px wide in AF_S;
                                                    * the pitch is unchanged (14 px a white key) */
#define FX_BLACK_H 50
#define FX_WHITE_LABEL_Y (FX_KEY_Y + FX_BLACK_H + 3)   /* below the black keys: no overlap */
#define FX_WHITE_LABEL_H (FX_KEY_H - FX_BLACK_H - 3)
#define FX_BLACK_LABEL_Y FX_KEY_Y                       /* one glyph band inside the black key */
#define FX_BLACK_LABEL_H FX_BLACK_H
static void fx_vtext(int32_t x, int32_t w, int32_t y, int32_t h, const char *s, uint16_t ink, uint16_t fill)
{
    int32_t n = (int32_t)str_len(s), top = y + (h - n * 12) / 2;
    uint32_t i;
    for (i = 0; i < (uint32_t)n; i++) {
        int32_t ly = top + (int32_t)i * 12;
        char c[2] = {s[i], 0};
        cv_text_on(x + (w - text_w(&AF_S, c)) / 2, ly, &AF_S, c, ink, fill);
    }
}
static const char *fx_white_name(uint32_t p)
{
    if (p < 5u && pfx_bank)
        return FX_BANK2[p];
    if (p < PF_M1)
        return PF_NAME[p];
    return p == PF_M1 ? "CLR" : "";
}
/* (FASE FX LATCH) THE MAP'S SURFACE: 240 x 180 px, from the top row to the panel's last, fed to the two bands
 * as one picture. It used to be a 234 px rounded card on T_BG with cards and keys floating on it; now the surface
 * itself carries the depth: a dithered vertical gradient (the 4 x 4 ordered dither gives 16-bit steps out of two
 * palette tones, so there is no banding on a 240 px run), a lit top edge and a shadowed foot, and the sides
 * reach x 0 and x 239. Nothing here is an image: two colours per row and a dither, no table, no allocation. */
static void fx_surface(void)
{
    /* (FASE 6/3) the same primitive HOME and FX > BUSES stand on: the ramp walks by row, so its steps are as
     * fine as 16-bit allows, the panel's tone (T_SURF) lifts the top and the accent hints the foot. */
    ux_ground_rows(0, 0, 240, FX_H, 34, 96, 4, 30, 0, FX_H, 50);
    cv_rect(0, 0, 240, 1, ux_mix(T_SURF, T_TEXT, 30));     /* the lit top edge */
    cv_rect(0, FX_H - 1, 240, 1, ux_mix(T_BG, T_INK, 70)); /* its foot */
    cv_rect(0, 1, 1, FX_H - 2, ux_mix(T_SURF, T_BG, 70));  /* the sides: one px each, to the edges */
    cv_rect(239, 1, 1, FX_H - 2, ux_mix(T_SURF, T_BG, 70));
}
/* (FASE FX LATCH) ONE KEY, ONE DRAWING CODE PATH. The map's twenty-seven keys were two inlined bodies (white and
 * black), so a bevel added to one had to be added to the other and the layer paid for both; with the keys as
 * objects (fill, a lit top, a foot, a cap and a vertical label) the shading is one function and each key is a
 * colour decision. `r` rounds the accidentals. */
/* (v3.3.29) THE KEYS GET LIGHT AND DEPTH, AND THEIR STATE IS THE SHADING. The map was flat: one fill, one lit row
 * and one dark row, so a key that was down and a key that was merely there differed only in hue, and a key the
 * engine cannot offer read exactly like one that can. The four states the FX layer really has are now four
 * drawings of the same object, and none of them is a new colour: released is a raised key (a cast shadow to its
 * right and under it, a four-band ramp from a lit top to a shadowed foot, and a bevel); pressed is the same key
 * pushed in (no cast shadow, the top in its own shade, the foot catching the light); latched keeps the cast
 * shadow and adds the accent ring and cap it already had, so it reads as raised AND locked; muted (an engaged
 * track mute) keeps the black body and takes an accent foot bar and accent label instead of the accent body a
 * pressed effect key has; and a key with nothing behind it is recessed -- one tone, no bevel, no shadow. Nothing
 * here moves a key, changes its binding or touches perf_*: the geometry, the 27 keys and seq.c's map are the
 * same numbers they were. */
enum { FXK_IDLE, FXK_PRESS, FXK_LATCH, FXK_MUTE, FXK_OFF };
/* the five bodies as two mixes each: toward T_TEXT at the top, toward T_INK or the page at the foot. A table and not
 * a switch because the XIP window is the build's tightest budget (the five states cost 10 bytes of constants here
 * instead of a chain of compares and five pairs of ux_mix arguments). */
static const uint8_t FXK_TONE[5][3] = {   /* {top %TEXT, foot %INK, foot %BG (INK wins when both are set)} */
    {14, 14, 0},                         /* IDLE: released and available */
    {0, 32, 0},                          /* PRESS: pushed in, its own shade above */
    {28, 18, 0},                         /* LATCH: lit and locked */
    {10, 34, 0},                         /* MUTE: a mute that is on */
    {0, 0, 52},                          /* OFF: nothing behind it, one recessed tone */
};
static void fx_key(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t fill, int32_t st,
                   int32_t ly, int32_t lh, const char *s, uint16_t ink)
{
    uint16_t hi = ux_mix(fill, T_TEXT, FXK_TONE[st][0]), lo, body, mid;
    int32_t raised = st != FXK_PRESS && st != FXK_OFF, half = h / 2;
    if (st == FXK_OFF)
        hi = lo = ux_mix(fill, T_BG, FXK_TONE[st][2]);
    else
        lo = ux_mix(fill, T_INK, FXK_TONE[st][1]);
    mid = ux_mix(hi, lo, 50);
    /* the vertical label's own background: the ramp's tone on the row the glyphs sit on, so the capitals never
     * carry a halo of a colour that is not under them (the same rule the grounds follow) */
    body = lh > 0 && ly + lh / 2 - y >= half ? lo : mid;
    if (raised)                                          /* the key sits on the surface, so it casts: its foot */
        cv_rect_a(x + 1, y + h, w + 1, 2, T_INK, 42);    /* row under it, and the slab in the gap beside it */
    if (raised)
        cv_rect_a(x + w, y + 2, 2, h - 1, T_INK, 28);
    if (r)                                               /* the accidentals: rounded, ramp inside the rim */
        cv_rrect(x, y, w, h, r, hi, ux_mix(hi, T_INK, 30));
    if (half > 0) {
        int32_t x0 = r ? x + 1 : x, w0 = r ? w - 2 : w, y0 = r ? y + 1 : y, h0 = r ? h - 2 : h;
        cv_rect(x0, y0, w0, h0 / 2, hi);                 /* the ramp: lit above, in shade below, one row between */
        cv_rect(x0, y0 + h0 / 2, w0, h0 - h0 / 2, lo);
        cv_rect(x0, y0 + h0 / 2 - 1, w0, 1, mid);
    }
    if (st == FXK_PRESS) {                               /* no bevel: the top edge is the shade of the finger, */
        cv_rect(x, y, w, 2, ux_mix(fill, T_INK, 40));    /* and the foot catches the light it lost above */
        cv_rect(x, y + h - 1, w, 1, ux_mix(fill, T_TEXT, 38));
    } else if (st != FXK_OFF) {                          /* raised: a lit top and a foot in its shadow */
        cv_bevel(x, y, w, h, ux_mix(hi, T_TEXT, 48), ux_mix(lo, T_INK, 58));
    } else {                                             /* recessed: the lip above it shades its first row */
        cv_rect(x, y, w, 1, ux_mix(lo, T_BG, 62));
    }
    if (st == FXK_LATCH) {                               /* ring and cap read against the accent body: in PAPER an
                                                          * accent ring on an accent key was the same hue twice */
        cv_frame(x, y, w, h, ux_mix(fill, T_TEXT, 65));
        cv_rect(x + 2, y + 2, w - 4, 2, ux_mix(fill, T_TEXT, 80));
    }
    if (st == FXK_MUTE)                                  /* the mute's own bar: the accent at its foot */
        cv_rect(x + 1, y + h - 4, w - 2, 2, ux_mix(T_ACCENT, T_TEXT, 60));
    fx_vtext(x, w, ly, lh, s, ink, body);
}
/* (FASE FX LATCH) THE ROW BEHIND: the keyboard's own silhouette, 6 px up and 4 px right, at 12 % of the text ink,
 * before the keys are drawn. What it buys is the one thing a flat map cannot say: the keys sit on something. */
static void fx_ghost(void)
{
    cv_rect_a(FX_KEY_X0 + 4, FX_KEY_Y - 6, 16 * (FX_WHITE_W + FX_WHITE_GAP), FX_KEY_H + 3, T_TEXT, 12);
}
static void layer_fx(void)
{
    uint32_t held = perf_kill ? 0u : perf_held | perf_latched, lat = perf_kill ? 0u : perf_latched, ok = perf_avail();
    uint32_t i, k, f, on, can, pass, mutes = 0;
    for (i = 0; i < NTRK; i++)
        mutes |= (uint32_t)(trk[i].p[P_MUTE] != 0) << i;
    fx_surface();                                          /* first: everything else sits on it */
    fx_ghost();                                            /* the row behind, then the keys on top of it */
    /* THE KEYS, ONE PASS EACH: the white row first, the accidentals over it. Each key used to search the
     * twenty-seven for its own index, in a body of its own per colour; now the index is the loop and the body
     * is one, so a key is what it is -- a label, a fill, and the states the engine really has. */
    for (pass = 0; pass < 2u; pass++)
        for (k = 0; k < 27u; k++) {
            int32_t blk = key_black(k), p = key_place(k), x;
            uint16_t fill, ink;
            const char *s;
            char n[3];
            int32_t cap = 0, st = FXK_IDLE;              /* (v3.3.29) the shading states of fx_key() */
            if (blk != (int32_t)pass)
                continue;
            if (!blk) {
                /* (3.0) the body is the palette's LIGHT grey (T_KEYW): on the panel the old T_KEY read as paper
                 * white and the map looked printed, not played. Held takes the accent; latched adds the cap and
                 * the ring, the state the key keeps on its own; a key the engine cannot offer now keeps the body
                 * with a muted label, so the keyboard stays one instrument. */
                x = FX_KEY_X0 + (FX_WHITE_W + FX_WHITE_GAP) * p;
                f = perf_key(k);
                can = PF_IS(f) && ((ok >> f) & 1u);
                on = can && ((held >> f) & 1u);
                fill = on ? ((ux.mono || ux.bw) ? T_KEYB : T_ACCENT) : T_KEYW;
                ink = on ? ((ux.mono || ux.bw) ? T_TEXT : T_INK) : can ? T_INK : ux_mix(T_INK, T_KEYW, 45);
                cap = on && ((lat >> f) & 1u);
                st = on ? (cap ? FXK_LATCH : FXK_PRESS) : can ? FXK_IDLE : FXK_OFF;
                s = fx_white_name(p);
            } else if (p < NTRK) {
                /* (2.1)(3.1) keys 1..NTRK are the latched track mutes, the real seq.c bit, labelled M1..M5:
                 * BKPOS and key_place are untouched, so the binding did not move. */
                char *t = n;
                x = FX_KEY_X0 + (FX_WHITE_W + FX_WHITE_GAP) * (p + 1) - FX_BLACK_W / 2;
                *t++ = 'M';
                *t++ = (char)('1' + p);
                *t = 0;
                s = n;
                on = (mutes >> p) & 1u;
                fill = T_KEYB;
                ink = on ? T_ACCENT : T_TEXT;            /* a muted track: the accent says which */
                st = on ? FXK_MUTE : FXK_IDLE;
            } else if (p >= FX_KEY0 && p < FX_KEY0 + (uint32_t)NELEM(FX_BLACK)) {
                x = FX_KEY_X0 + (FX_WHITE_W + FX_WHITE_GAP) * (p + 1) - FX_BLACK_W / 2;
                f = perf_key(k);
                can = f == PF_TGT || (PF_IS(f) && ((ok >> f) & 1u));
                on = can && ((held >> f) & 1u);
                s = FX_BLACK[p - FX_KEY0];
                fill = T_KEYB;
                ink = can ? T_TEXT : ux_mix(T_TEXT, T_KEYB, 55);
                st = on ? (cap ? FXK_LATCH : FXK_PRESS) : can ? FXK_IDLE : FXK_OFF;
            } else {
                /* (FASE 1) the eleventh accidental: five mutes and five effects no longer fill the row, and a
                 * key past them is drawn as what it is -- a key with no function -- not read past the table. */
                x = FX_KEY_X0 + (FX_WHITE_W + FX_WHITE_GAP) * (p + 1) - FX_BLACK_W / 2;
                can = on = 0u;
                s = "";
                fill = T_KEYB;
                ink = ux_mix(T_TEXT, T_KEYB, 55);
                st = FXK_OFF;
            }
            if (on && blk && st != FXK_MUTE) {            /* (v3.3.29) an engaged mute keeps its dark body:
                                                           * what it says is "silenced", and the accent bar and
                                                           * label say it louder than a lit key would */
                fill = T_ACCENT;
                ink = T_INK;
            } else if (on && st != FXK_MUTE) {                               /* (FASE 6) a white key that is IN lifts its body toward
                                                            * the accent: the map says which of the nine effects the
                                                            * DSP is running for this part, in colour, not just in
                                                            * the vertical capitals. Reuses the palette mix, no code
                                                            * path of its own. */
                fill = ux_mix(fill, T_ACCENT, 48);
            }
            fx_key(x, FX_KEY_Y, blk ? FX_BLACK_W : FX_WHITE_W, blk ? FX_BLACK_H : FX_KEY_H, blk ? 2 : 0, fill,
                   st, blk ? FX_BLACK_LABEL_Y : FX_WHITE_LABEL_Y, blk ? FX_BLACK_LABEL_H : FX_WHITE_LABEL_H,
                   s, ink);
            /* THE CAPTURE HEADS' OWN BAR: bank 2's five buffer effects (REV FRZ TAPE GLCH RTRG) show where the
             * read head is in its loop -- perform.c perf_buf_ui(), the real position of the shared recording's
             * reader -- so the map says what the DSP is doing, not only that a key is lit. */
        }
}
/* a track playing DRUM: the rows shrink (28, 28, 24 px) and the group mutes take the third */
static const char *const GLO_GROUP[4] = {"KICK", "SNR", "HAT", "PERC"};
static void layer_glo(void)
{
    uint32_t e, dr = (uint32_t)glo_drums();
    int32_t h = dr ? 28 : LC_H, y2 = dr ? 36 : 50;
    char n[3] = {0, 0, 0};
    lc_w = G6_W;
    for (e = 0; e < NTRK; e++) {                        /* F3 .. D4: SOLO while held */
        n[0] = W_NOTE[e];
        lcell(G6_X(e), 4, h, n, trk_icon(e, 0), 0, "SOLO", (perf_solo >> e) & 1u ? LS_HELD : e >= trk_live ? LS_DIM : LS_OFF, 1);
    }
    lc_w = LC_W;
    n[0] = W_NOTE[GLO_ALL];
    lcell(LC_X(0), y2, h, n, ICON_MUTE, 0, "ALL", LS_OFF, 0);   /* (unmute all) */
    n[0] = W_NOTE[GLO_TAP];
    lcell(LC_X(3), y2, h, n, ICON_TEMPO, 0, "TAP", song.g[G_CLOCK] ? LS_DIM : LS_OFF, 0);
    n[0] = W_NOTE[GLO_UNDO];
    lcell(LC_X(2), y2, h, n, ICON_LOOP, 0, "UNDO", undo_ok ? LS_OFF : LS_DIM, 0);   /* (0.6.21) */
    n[0] = W_NOTE[GLO_FRZ];
    lcell(LC_X(1), y2, h, n, ICON_HOLD, 0, "FREEZE", mut_freeze ? LS_HELD : LS_OFF, 0);   /* (0.6.43) MUTATE */
    for (e = 0; dr && e < 4u; e++) {                    /* black keys 7..10: the DRUM groups, latched */
        bnote(n, FX_KEY0 + e);
        lcell(LC_X(e), 68, 24, n, 0, 0, GLO_GROUP[e], (dx_mute >> e) & 1u ? LS_MUTE : LS_OFF, 0);
    }
    lc_w = G6_W;
    for (e = 0; e < NTRK; e++) {                        /* the black keys 1..NTRK: MUTE, latched */
        bnote(n, e);
        lcell(G6_X(e), LM_Y, LM_H, n, ICON_NONE, trk_icon(e, 0), 0, trk[e].p[P_MUTE] ? LS_MUTE : e >= trk_live ? LS_DIM : LS_OFF,
              0);                                       /* (0.6.25: a track asleep, TRACKS 4: dim) */
    }
    lc_w = LC_W;
}
static void layer_scl(void)                             /* KNOB 2's scales, 4 x 4, the one now selected */
{
    uint32_t i, sc = (uint32_t)TSEL->p[P_SCALE];
    for (i = 0; i < 18u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t x = LC_X(i % 4u), y = 4 + 29 * (int32_t)(i / 4u);
        uint16_t ink, fill = lc_fill(i == sc ? LS_SEL : LS_OFF, &ink);
        fill = lc_box(x, y, LC_W, 25, fill);
        GFX_HOOK_ALIGN(x, y, x + LC_W, y + 25, AL_HV, "scale cell name centred");
        cv_text_in(x, y + CAP_IN(S, 25), LC_W, &AF_S, param_names(&TP[P_SCALE])[i], ink, fill);
    }
}
static void layer_edit(void)                            /* F3 INIT, G3 RECALL (a DRUM track: with the kit), the sound */
{
    uint32_t dr = (uint32_t)drum_track(TSEL), st = chain_busy() ? LS_DIM : LS_OFF;
    lcell(LC_X(0), 4, LC_H, "F", ICON_X_WARN, 0, dr ? "INIT+KIT" : "INIT", st, 0);
    lcell(LC_X(1), 4, LC_H, "G", ICON_LOOP, 0, dr ? "RCL+KIT" : "RECALL", edit_recallable_cached() ? st : LS_DIM, 0);
    lcell(LC_X(2), 4, LC_H, "A", ICON_LOOP, 0, pc_side(TSEL) == 1u ? "PRESET" : "A/B",
          pc_side(TSEL) ? st : LS_DIM, 0);              /* (FASE 4/9) the preset against the edit */
    if (dr) {                                           /* DRUM: the 8 sounds of black keys 1..8, muted: the mute's fill */
        uint32_t l;
        lc_w = 26;
        for (l = 0; l < NLANE; l++)
            lcell(6 + 29 * (int32_t)l, 54, 24, 0, ICON_COUNT, 0, drum_lane_txt(TSEL, l, 1), dx_lane_muted(l) ? LS_MUTE : LS_OFF, 0);
        lc_w = LC_W;
    }
    engine_sound_row(104);
}

/* SEQ TOOLS: the white keys' tools, 4 a row from F3 (the whole sequence; RANDOM COOK BEAT; the lane's), on a DRUM
 * track the lanes of black keys 1..8 under them (the selected one: the selection's fill). A melodic track: the two
 * rows of the sequence's tools only */
static const uint8_t TL_ICON[TL_N] = {ICON_CLEAR, ICON_X_REVERSE, ICON_X_LEFT, ICON_X_RIGHT, ICON_PROB, ICON_W_SH,
    ICON_DRUM, ICON_X_MOTION_DEL, ICON_CLEAR, ICON_X_REVERSE, ICON_STEPS, ICON_PROB};
static const char *const TL_NAME[TL_N] = {"CLEAR", "REVERSE", "SHIFT", "SHIFT", "RANDOM", "COOK", "BEAT", "CLR AUTO",
    "CLR", "REV", "FILL", "RND"};
static void layer_seq(void)
{
    uint32_t p, st = chain_busy() ? LS_DIM : LS_OFF, drum = (uint32_t)drum_track(TSEL);
    char n[3] = {0, 0, 0}, nm[10];
    for (p = 0; p < TL_N; p++) {
        if (!tl_cell(TSEL, p))
            continue;
        n[0] = W_NOTE[p];                               /* (0.6.14) with its octave: F3 CLEAR and F4 CLR AUTO were */
        n[1] = (char)(p < 4u ? '3' : p < 11u ? '4' : '5');   /* both "F" (the white keys from F3: F G A B, C .. B, C) */
        str_cpy(nm, TL_NAME[p], sizeof nm);
        if (p >= TL_LCLR) {                             /* the lane's: "CLR BD" */
            str_cpy(nm + str_len(nm), " ", 2);
            str_cat(nm, sizeof nm, drum_lane_txt(TSEL, ui.lane, 1));
        }
        lcell(LC_X(p % 4u), 4 + 32 * (int32_t)(p / 4u), 28, n, TL_ICON[p], 0, nm, st, 0);
    }
    for (p = 0; drum && p < NLANE; p++) {               /* the lanes (black keys 1..8): 8 cells of 25 px, 4 px apart */
        int32_t x = 6 + 29 * (int32_t)p;
        uint16_t ink, fill = lc_box(x, 100, 25, 18, lc_fill(p == ui.lane % NLANE ? LS_SEL : LS_OFF, &ink));
        GFX_HOOK_ALIGN(x, 100, x + 25, 118, AL_HV, "tools lane cell name centred");
        cv_text_in(x, 100 + CAP_IN(S, 18), 25, &AF_S, drum_lane_txt(TSEL, p, 1), ink, fill);
    }
}

/* REC: a row a key (26 px, 4 apart): the key's cell (its note, icon and name), then CLEAR's track and what it holds,
 * or the setting's three values, the one now with the selection's fill (as MENU > AUDIO steps them) */
#define LR_KW 78                                         /* the key's cell; the values 46 px each: x 6 .. 234 */
#define LR_VW 46
#define LR_H 26
/* MACRO: the MOD slots (any track's) whose SRC is macro m: their number; b (n bytes): "T1 CUT+40 T4 MRPH-20 .." */
#define LMC_TW 140                                       /* MACRO's routes: their width (x 92 .. 232) */
static uint32_t macro_routes(uint32_t m, char *b, uint32_t n)
{
    uint32_t i, k, c = 0;
    if (b)
        b[0] = 0;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 4u; k++) {
            const int16_t *p = &trk[i].p[P_M1SRC + 3u * k];
            if (p[0] != (int16_t)(MS_M1 + m) || !p[1] || !p[2])
                continue;
            c++;
            if (b && str_len(b) + 12u < n) {           /* (as many as fit in LMC_TW; "+" when more) */
                char e[16] = {'T', (char)('1' + i), ' ', 0};
                uint32_t l0 = str_len(b);
                str_cpy(e + 3, mod_dst_name(&trk[i], p[1]), sizeof e - 3);
                str_cat(e, sizeof e, p[2] > 0 ? "+" : "");
                fmt_int(e + str_len(e), p[2] * 100 / 64);
                if (l0)
                    str_cpy(b + l0, " ", n - l0);
                str_cat(b, n, e);
                if (text_w(&AF_S, b) > LMC_TW) {
                    b[l0] = 0;
                    str_cpy(b + l0, " +", n - l0);
                    n = l0 + 3u;                        /* (nothing more goes in) */
                }
            }
        }
    return c;
}
static uint32_t macro_sig(void)
{
    uint32_t i, k, h = (uint32_t)macro_v[0] | (uint32_t)macro_v[1] << 8 | (uint32_t)macro_v[2] << 16 | (uint32_t)macro_v[3] << 24;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 12u; k++)
            h = (h ^ (uint32_t)trk[i].p[P_M1SRC + k]) * 16777619u;
    return h + snd_id() * 31u;
}
/* MACRO's map: a row per macro, its value as a heat bar and where its MOD slots send it ("NO ROUTE": how to make one) */
#define LMC_H 26
static void layer_macro(void)
{
    uint32_t m;
    char n[4] = {'M', 0, 0, 0}, b[48];
    for (m = 0; m < 4u; m++) {
        int32_t y = 4 + (LMC_H + 3) * (int32_t)m, w = macro_v[m] * 44 / 127;
        uint32_t c = macro_routes(m, b, sizeof b);
        uint16_t ink, fill = lc_box(6, y, 30, LMC_H, lc_fill(c ? LS_OFF : LS_DIM, &ink));
        n[1] = (char)('1' + m);
        GFX_HOOK_ALIGN(6, y, 36, y + LMC_H, AL_HV, "macro row name centred");
        cv_text_in(6, y + CAP_IN(S, LMC_H), 30, &AF_S, n, ink, fill);
        cv_rrect(42, y + LMC_H / 2 - 2, 44, 5, 2, T_RAISE, T_SURF);
        if (w > 0)
            cv_rrect(42, y + LMC_H / 2 - 2, w < 4 ? 4 : w, 5, 2, heat_col(48 + macro_v[m] * 200 / 127), T_SURF);
        GFX_HOOK_ALIGN(0, y, 0, y + LMC_H, AL_V, "macro row routes on its middle");
        cv_text_on(92, y + CAP_IN(S, LMC_H), &AF_S, c ? b : "NO ROUTE: MOD SRC", c ? T_TEXT : T_DIM, T_SURF);
    }
}

static void layer_rec(void)
{
    uint32_t r, v, busy, clearable = 0, auto_n = 0;
    char n[3] = {0, 0, 0}, b[16];
    /* (3.3.39) THE ROW'S STATE, ASKED ONCE. chain_busy() opened four times in this one loop (twice per action row),
     * rec_clearable() twice and motion_count() twice, and each is a call that walks the track: the loop asks the
     * same three questions per frame, so it asks them once. Fewer calls and fewer bytes, same decisions. */
    b[0] = 'T';
    b[1] = (char)('1' + song.sel);
    busy = (uint32_t)(chain_busy() != 0);
    if (!busy) {
        clearable = (uint32_t)(rec_clearable() != 0);
        auto_n = motion_count(TSEL);
    }
    for (r = 0; r < RL_ROWS; r++) {
        int32_t y = 4 + (LR_H + 4) * (int32_t)r, x = 6, vx = 6 + LR_KW + 4;
        uint32_t dim = r < 2u && (busy || (r == 0u ? !clearable : !auto_n));
        uint16_t ink, fill = lc_box(x, y, LR_KW, LR_H, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
        n[0] = W_NOTE[r];
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_text_on(x + 5, y + CAP_IN(S, LR_H), &AF_S, n, fill == T_RAISE || fill == T_SURF ? T_MID : ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_icon_in(x + 15, y, 0, LR_H, 12, REC_ROW_ICON[r], ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_text_r(x + LR_KW - 5, y + CAP_IN(S, LR_H), &AF_S, REC_ROW_CAP[r], ink, fill);
        if (r < 2u) {                                    /* the two actions: one body, as their boxes and their
                                                          * "T2 ..." line are the same eleven lines */
            int32_t w = 234 - vx;
            if (busy)
                str_cpy(b, "STOP TO EDIT", sizeof b);
            else
                str_cpy(b + 2, r == 0u ? (clearable ? " SEQUENCE" : " EMPTY")
                                       : (auto_n ? " AUTOMATION" : " NO AUTO"), sizeof b - 2);
            fill = lc_box(vx, y, w, LR_H, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
            GFX_HOOK_ALIGN(vx, y, vx + w, y + LR_H, AL_HV, "rec layer action cell centred");
            cv_text_in(vx, y + CAP_IN(S, LR_H), w, &AF_S, b, ink, fill);
            if (r == 1u && auto_n) {                     /* how much of it there is, at the cell's right */
                char cb[8];
                fmt_int(cb, (int32_t)auto_n);
                GFX_HOOK_ALIGN(vx, y, vx + w, y + LR_H, AL_V, "rec layer automation count on its middle");
                cv_text_r(vx + w - 6, y + CAP_IN(S, LR_H), &AF_S, cb, T_THEME, fill);
            }
            continue;
        }
        for (v = 0; v < 3u; v++, vx += LR_VW + 4) {
            fill = lc_box(vx, y, LR_VW, LR_H, lc_fill(v == rp_get(RL_F[r - 2u]) ? LS_SEL : LS_OFF, &ink));
            GFX_HOOK_ALIGN(vx, y, vx + LR_VW, y + LR_H, AL_HV, "rec layer value cell centred");
            cv_text_in(vx, y + CAP_IN(S, LR_H), LR_VW, &AF_S, rl_name(r - 2u, v), ink, fill);
        }
    }
}

/* SAVE: the song layer. Row 1 the sections A..D (F3..B3: the one playing selected, the one asked for waiting, an
 * empty one dim), row 2 STORE A..D (C4..F4), row 3 D5 LOOP / SONG, E5 SONG REC, G5 SONG; at the bottom what goes on
 * (a quick chain being tapped, the song's row and its bars to go) */
static void layer_song(void)
{
    uint32_t s;
    char n[3] = {0, 0, 0}, nm[12], b[32];
    for (s = 0; s < 4u; s++) {
        uint32_t st = !graph_project_used(s) ? LS_DIM : live.req == (int8_t)s ? LS_WAIT : live.cur == (int8_t)s ? LS_SEL
                    : LS_OFF;
        n[0] = W_NOTE[SK_PLAY + s];
        nm[0] = (char)('A' + s); nm[1] = 0;
        lcell(LC_X(s), 4, 28, n, ICON_X_PATTERN, 0, nm, st, 0);
        n[0] = W_NOTE[SK_STORE + s];
        str_cpy(nm, "STORE ", sizeof nm);
        nm[6] = (char)('A' + s); nm[7] = 0;
        lcell(LC_X(s), 36, 28, n, ICON_SAVE, 0, nm, (live.dirty >> s) & 1u ? LS_WAIT : LS_OFF, 0);
    }
    n[0] = W_NOTE[SK_MODE];
    lcell(LC_X(0), 68, 28, n, ICON_LOOP, 0, live.mode ? "SONG" : "LOOP", live.mode ? LS_SEL : LS_OFF, 0);
    n[0] = W_NOTE[SK_REC];
    lcell(LC_X(1), 68, 28, n, ICON_X_MOTION_REC, 0, "REC", live.srec == 2u ? LS_HELD : live.srec ? LS_WAIT : LS_OFF, 0);
    n[0] = W_NOTE[SK_PAGE];
    lcell(LC_X(3), 68, 28, n, ICON_X_SONG, 0, "SONG", LS_OFF, 0);
    b[0] = 0;
    if (lys.nqc >= 2u) {
        str_cpy(b, "CHAIN", sizeof b);
        for (s = 0; s < lys.nqc; s++) {
            char c[3] = {' ', (char)('A' + lys.qc[s]), 0};
            str_cat(b, sizeof b, c);
        }
    } else if (chain.running) {
        str_kv(b, sizeof b, chain.loop ? "QUICK CHAIN " : "SONG ROW ", (int32_t)chain.row + 1);
        str_cat(b, sizeof b, " - ");
        fmt_int(b + str_len(b), chain.remaining);
        str_cat(b, sizeof b, " BARS");
    } else if (live.cur >= 0) {
        str_cpy(b, "SECTION A", sizeof b);
        b[8] = (char)('A' + live.cur);
    }
    if (b[0]) {
        GFX_HOOK_ALIGN(6, 100, 234, 118, AL_HV, "song layer status centred");
        cv_text_in(6, 100 + CAP_IN(S, 18), 228, &AF_S, b, T_THEME, T_SURF);
    }
}

static void layer_cards(uint32_t l)
{
    char val[12];
    const char *unit;
    uint32_t c;
    if (l == LAYER_FX) {                                /* (FASE FX LATCH) the state and the two values the map
                                                         * owns, on the standard card row: the same chamfer, the
                                                         * same icon and the same bar as every other page, and
                                                         * the bar is the real value (perf_latch_on, perf_k[3],
                                                         * pf.lc / pf.hc), not a decoration. */
        static const char *const TGT[3] = {"ALL", "SYN", "DRM"};
        int32_t lat_on = perf_latch_on != 0, dp = clamp(100 - perf_k[3], 0, 100), lit = pf.lt || pf.ht;
        int32_t fc = pf.ht ? 63 - (pf.hc >> 8) : 63 - (pf.lc >> 8);
        fmt_int(val, dp);
        draw_column(0, "LATCH", lat_on ? "ON" : "OFF", lat_on ? "OCT+" : "HOLD", lat_on ? VAL(0u) : T_DIM,
                    lat_on ? 1000 : 0, ICON_X_LATCH);   /* (FASE ADICIONAL 4) the latch's own open lock */
        draw_column(1, "DEPTH", val, "%", VAL(1u), dp * 10, ICON_MIX);
        draw_column(2, "FILTER", pf.ht ? "HPF" : pf.lt ? "LPF" : "K1", "", lit ? VAL(2u) : T_DIM,
                    clamp(fc, 0, 63) * 15, ICON_TONE);
        draw_column(3, "BANK", pfx_bank ? "2" : "1", TGT[pfx_tgt % 3u], VAL(3u), pfx_bank ? 1000 : 0, ICON_TAPE);
        return;
    }
    if (l == LAYER_GLO) {                        /* T1..T4 LEVEL (T5, T6 selected: T3..T6; the icon; muted: dim) */
        for (c = 0; c < 4u; c++) {
            uint32_t t = c + trk_base4();
            param_format(&TP[P_LEVEL], trk[t].p[P_LEVEL], val, &unit);
            draw_column(c, "LEVEL", val, unit, glo_sounding(t) ? VAL(c) : T_DIM, RATIO(&TP[P_LEVEL], trk[t].p[P_LEVEL]),
                        trk_icon(t, 1));
        }
    } else if (l == LAYER_SAVE) {                       /* the section, LOOP / SONG, SONG REC, the song row */
        uint32_t n = lys.song ? lys.song - 1u : song_cur;
        fmt_int(val, (int32_t)n + 1);
        draw_column(0, "SONG", val, n != song_cur ? "NEXT" : "", VAL(0u), (int32_t)(n * 1000u / (NSONG - 1u)),
                    ICON_X_SONG);
        val[0] = live.cur >= 0 ? (char)('A' + live.cur) : '-'; val[1] = 0;
        draw_column(1, "SECT", val, "", live.cur >= 0 ? VAL(1u) : T_DIM, -1, ICON_X_PATTERN);
        draw_column(2, "PLAY", live.mode ? "SONG" : "LOOP", "", VAL(2u), -1, ICON_LOOP);
        draw_column(3, "REC", live.srec == 2u ? "ON" : live.srec ? "ARM" : "OFF", "", live.srec ? VAL(3u) : T_DIM, -1,
                    ICON_X_REC);
    } else if (l == LAYER_MACRO) {                      /* M1..M4, 0..100 % */
        for (c = 0; c < 4u; c++) {
            fmt_int(val, macro_v[c] * 100 / 127);
            draw_column(c, N_MSRC[9u + c], val, "%", macro_routes(c, 0, 0) ? VAL(c) : T_DIM, macro_v[c] * 1000 / 127, ICON_MIX);
        }
    } else if (l == LAYER_REC) {                        /* (3.3.39) CLICK, the take's AUTOMATION and the pattern's
                                                         * LEN as real cards (the row had three empty ones).
                                                         * (3.3.39b) the count is the stored length, not a walk
                                                         * over NSTEP: the loop cost code in the card row and said
                                                         * nothing the length does not, and the label stays. */
        uint32_t v = rp_get(RL_F[0]), m = motion_count(TSEL), ln = (uint32_t)TSEL->p[P_SLEN];
        draw_column(0, REC_ROW_CAP[2], rl_name(0, v), "", !v ? T_DIM : VAL(0u), (int32_t)v * 500, REC_ROW_ICON[2]);
        fmt_int(val, (int32_t)m);
        draw_column(1, "AUTO", val, "", m ? VAL(1u) : T_DIM, m >= MOTION_MAX ? 1000 : (int32_t)m * 1000 / MOTION_MAX,
                    ICON_X_MOTION_REC);
        fmt_int(val, (int32_t)ln);
        draw_column(2, "STEPS", val, "", VAL(2u), (int32_t)ln * 1000 / NSTEP, ICON_X_PATTERN);
    } else {                                            /* the page's four (SCL: LY_SCL) */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        draw_columns();
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    }
}

/* (FASE 1) THE PARTS' MUTES AS ONE SIGNATURE: one bit a part, NTRK of them. It was six hard-coded indexes, and
 * the sixth read past the parts the day five became the ceiling (bounds-checked, a real out-of-bounds read). */
static uint32_t layer_mute_sig(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < NTRK; i++)
        m |= (uint32_t)trk[i].p[P_MUTE] << i;
    return m;
}
static __attribute__((noinline)) void draw_layer(void)
{
    uint32_t l = ui.layer % LAYER_N, sig = l * 7919u + ux.gen * 977u;
    layer_cards(l);
    if (l == LAYER_FX)
        sig += (perf_kill ? 0u : perf_held | perf_latched) * 31u + perf_latch_on * 10u + perf_act * 131u + perf_avail() * 7u +
               (uint32_t)pfx_bank * 65537u + (uint32_t)(perf_k[1] > 0) * 7919u +
               (uint32_t)(perf_k[3] & 0xFF) * 4099u + perf_buf_heads() * 65537u +
               perf_buf_playing() * 4099u + (uint32_t)pb_recording * 131u +
               layer_mute_sig() * 104729u;
    else if (l == LAYER_GLO)
        sig += perf_solo * 31u + (uint32_t)song.g[G_CLOCK] * 5u +
               layer_mute_sig() * 131u +
               ((uint32_t)dx_mute * 2u + (uint32_t)glo_drums()) * 4099u;
    else if (l == LAYER_SCL)
        sig += (uint32_t)TSEL->p[P_SCALE] * 31u;
    else if (l == LAYER_REC)
        sig += (uint32_t)ui_rec_prefs * 31u + (uint32_t)chain_busy() * 3u + (uint32_t)rec_clearable() * 5u + song.sel * 977u;
    else if (l == LAYER_SAVE)
        sig += (uint32_t)(live.cur + 1) * 31u + (uint32_t)(live.req + 1) * 131u + live.srec * 7u + live.mode * 11u +
               live.dirty * 977u + lys.nqc * 4099u + (chain.running ? chain.row * 13u + chain.remaining * 17u : 0u) +
               (lys.song * 8u + song_cur) * 65537u;
    else if (l == LAYER_MACRO)
        sig += macro_sig();
    else if (l == LAYER_SEQ)
        sig += (uint32_t)drum_track(TSEL) * 31u + ui.lane * 5u + (uint32_t)chain_busy() * 3u + (uint32_t)TSEL->p[P_E0] * 131u + song.sel * 977u;
    else {
        int rs = project_recall_slot_cand();          /* (FASE 2/5) cached mask: no proj_import()/proj_scratch in the render */
        if (rs >= 0 && !graph_project_used((uint32_t)rs))
            rs = -1;
        sig += snd_id() * 31u + (uint32_t)chain_busy() * 3u + (uint32_t)(rs + 1) * 5u + dx_mute * 7919u +
               (uint32_t)drum_track(TSEL) * 11u + up_gen * 101u;
    }
    /* (FASE 3) THE AMBIENT CLOCK: the room behind the body drifts one step every 15 frames (~2 Hz at the main
     * loop's rate), so a screen nobody is touching still breathes without repainting at the frame rate: the band
     * is redrawn twice a second, not thirty times. Zero when the ambient is off (MONO, where a field of specks is
     * noise, and the FX map, which has its own rank). */
    /* (3.3.39, ETAPA 2) THE ROOM BREATHES FASTER WHILE ITS BUTTON IS DOWN. 15 frames was the idle cadence -- a layer
     * map nobody is touching, redrawn twice a second so a still screen still lives -- but a HELD button is the moment
     * the owner looked at: the dust under the plate moved at 2 Hz and read as a frozen screen ("particles at very low
     * FPS while holding GLO / EDIT / LFO / SCL / SAVE / REC"). The phase now steps every 4 frames (~7.5 Hz) while a
     * layer is armed and every 15 when it is only latched or nothing is held, so the band is repainted three times
     * as often for as long as a finger is on the button and never more: same field, same dust, same plate, only the
     * clock of the ambient is finer. Nothing here touches the audio path. */
    uint32_t astep = ui.ly ? 4u : 15u;
    if (l != LAYER_FX && !(ux.mono || ux.bw))
        sig += (ui.frame / astep) & 3u;
    if (ui.force || sig != ui.layer_sig) {
        ui.layer_sig = sig;
        if (l == LAYER_FX) {                           /* (FASE FX LATCH) one band: the map is the graph's 122 px */
            cv_begin(240, H_GRAPH, T_BG);
            cv_bg = T_BG;                              /* the map paints its own surface */
            cv_scroll = 1;
            layer_fx();
            cv_scroll = 0;
            cv_blit(0, Y_GRAPH);
        } else {
            cv_begin(240, H_GRAPH, T_BG);
            cv_rrect(3, 0, 234, H_GRAPH, 5, T_SURF, T_BG);
            cv_bg = T_SURF;
            /* (FASE 3) THE PLATE'S OWN EDGES: a lit top, an accent-tinted foot and a shadowed side, so the body
             * sits in front of the room instead of being a flat cut-out of it. Three fills, no gradient pass. */
            cv_rect(6, 1, 228, 1, ux_mix(T_SURF, T_TEXT, 22));
            cv_rect(6, H_GRAPH - 2, 228, 1, ux_mix(T_SURF, T_ACCENT, 26));
            cv_rect(4, 5, 1, H_GRAPH - 10, ux_mix(T_SURF, T_INK, 45));
            cv_rect(235, 5, 1, H_GRAPH - 10, ux_mix(T_SURF, T_INK, 45));
            /* (FASE 3) THE ROOM: every layer's body gets the same back rank and the same dust, seeded by the
             * layer so no two layers open on the same picture, and stepped by the ambient clock (ui.frame / 15,
             * ~2 Hz). Inside the plate: x 8..232, and the rank's foot stops 10 px above the plate's own. */
            /* (FASE ADICIONAL 4) THE ROOM IS SEEDED BY THE THEME, NOT BY HOW MANY TIMES IT WAS APPLIED.
             * The seed was l * K + ux.gen, and ux.gen is a counter (gfx.c palette_set bumps it): the same
             * layer, in the same palette, opened on a different back rank depending on how many palettes
             * had been applied before it -- which is how a screen drawn after another one moved pixels that
             * were its own. ux.bg is the palette's (and the STYLE's) own colour, so the field still changes
             * with the theme, and two layers still open on different pictures. */
            ux_ambient(8, 2, 224, H_GRAPH - 12, (uint32_t)l * 2654435761u + ux.bg, ui.frame / astep);
            if (l == LAYER_GLO)
                layer_glo();
            else if (l == LAYER_SCL)
                layer_scl();
            else if (l == LAYER_SEQ)
                layer_seq();
            else if (l == LAYER_REC)
                layer_rec();
            else if (l == LAYER_SAVE)
                layer_song();
            else if (l == LAYER_MACRO)
                layer_macro();
            else
                layer_edit();
            cv_blit(0, Y_GRAPH);
        }
    }
    if (ui.force) {                                     /* the footer: what the keys, knobs and buttons do */
        cv_begin(240, H_FOOT, T_BG);
        /* (FASE FX LATCH) the map's ground runs on into the footer, so the surface of the layer reaches the
         * panel's last row instead of stopping at a T_BG band under it. The other layers keep the plain footer. */
        if (l == LAYER_FX)
            ux_ground_rows(0, 0, 240, H_FOOT, 88, 96, 26, 30, 0, H_FOOT, 50);
        const khint_t *ft = l == LAYER_FX && perf_latch_on ? FX_LATCH_FOOT :
                            l == LAYER_MACRO && !layer_open() ? MAC_LATCH_FOOT : LAYERS[l].foot;
        cv_key_row(8, 232, 9, ft, ft[2].act ? 3u : 2u, 7u, T_BG);
        cv_blit(0, Y_FOOT);
        ui.foot_sig = 0;
    }
}
