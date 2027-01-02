/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Space Grotesk, three sizes, flat), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
/* (3.0) HOME's screens, walked by each tap on HOME (go_home): the ecosystem first, the visualizer second, then the
 * three ui_homeviews.c draws, and the tap after the last comes back to the first. (5.0) HOME is five screens:
 * MAIN, VISUALS, OVERVIEW, MIX and PERFORM. The engine, the matrix, the envelope, the system and the routing
 * pages that used to live here are where their controls are -- EDIT, MOD, SYSTEM and FX > BUSES -- so nothing
 * a player could do is gone, and the walk is short enough to reach any of the five in two taps. */
enum { HV_HOME, HV_VIZ, HV_OVERVIEW, HV_MIX, HV_PERF, HV_COUNT };   /* (5.0) five: MAIN, VISUALS, OVERVIEW, MIX, PERFORM */
/* (v3.4.41) ONE BODY FOR "LABEL " + NUMBER. The UI built the same pair (str_cpy then fmt_int, often
 * with a third str_len and a matching offset) at 40 sites; each call sequence cost its argument setup
 * and its return. The two helpers keep the exact bytes and the exact clamp, and the callers pass one
 * cap and the value. str_kv starts the buffer; str_add_int appends to its current end. */
static void str_kv(char *b, unsigned cap, const char *pre, int32_t v)
{
    str_cpy(b, pre, cap);
    fmt_int(b + str_len(b), v);
}
static void str_add_int(char *b, unsigned cap, const char *pre, int32_t v)
{
    unsigned o = str_len(b);
    str_cpy(b + o, pre, cap > o ? cap - o : 0u);
    fmt_int(b + str_len(b), v);
}
/* (FASE 2/10) ONE TRANSIENT MAIN-LOOP SCRATCH. GEN's section drum pattern, the SEQ tools' copy of the steps and the
 * parse of a legacy six-track record all run in the main loop, one at a time, and never read each other's data:
 * they share this buffer instead of gen_keep[2] (.bss) plus separate tl_src and proj_drop_trk (pool). */
#define MAIN_SCRATCH_DEFINED 1
static uint8_t main_scratch[1368] __attribute__((section(".pool"), aligned(4)));
#define QG_MAIN_SCRATCH_BYTES 1368u   /* (FASE 4/16) ota.c stages its 1 024 B in this main-loop scratch */
#define tl_src ((step_t *)(void *)main_scratch)
static int project_save(uint32_t slot);
static void panel_setup(void);
static void project_load(uint32_t slot);
static int section_jump(uint32_t s);    /* (song_main.c: 0.6.80, channel 16's PROGRAM CHANGE) */
static int song_select(uint32_t n);
static void undo_mark(void);                    /* (0.6.21) project.c: the music before a change, */
static void system_init(void);                  /* (0.6.40) project.c: INIT SYSTEM */
static uint32_t mut_progress(uint32_t k);       /* (0.6.43) project.c: MUTATE's next, 0..256 (0xFFFF: off) */
static void mut_keep(void);                     /* .. the music now the anchor */
static uint8_t mut_flash[NTRK];                 /* .. a mutation just now: frames left of its flash (HOME) */
static uint8_t mut_freeze;                      /* .. GLO + A4: no mutation until again */
static const uint8_t MUT_BARS[7] = {0, 1, 2, 4, 8, 16, 32};   /* .. SOUND / PATTERN every (OFF, bars) */
static int undo_do(void);                       /* .. back (and again: forward) */
static uint8_t undo_ok;
static int project_used(uint32_t slot);
static int graph_project_used(uint32_t slot);   /* (FASE 3/6) the bank's cached mask, not a slot read: see act_ready */
static int project_recall_sound(uint32_t slot, uint32_t k);
static int undo_sound(uint32_t k);                 /* (0.6.65) project.c: the sound dice's CANCEL */
static int project_recall_slot(void);
static int project_recall_slot_cand(void);   /* (FASE 2/5) slot candidate without proj_import(): the cached mask decides */
static uint32_t chain_prepare(void);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static int up_has_pat(uint32_t k);               /* user presets that hold a pattern */
static uint32_t up_pat_count(void);
static uint32_t up_pat_nth(uint32_t n);
static uint32_t up_pat_rank(uint32_t slot);
static void up_pat_load(track_t *t, uint32_t k);
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name);
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_rename(uint32_t slot, const char *name);
static void project_cur_name(char *b);
static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
#include "favorites.c"
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in a byte no engine uses (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.factory[15][30])
#define PREF_LATCH 1u                          /* MENU > FX LATCH ON (#40); JIANT 0.6.44: ON once for everyone (prefs_rev);
                                                * 0.6.64: OFF again (the FX screen locks open by itself) */
#define prefs_rev (favorites.factory[15][25])  /* (JIANT 0.6.44) the settings' revision (a byte no engine uses: engine 15):
                                                * 0 before; 1: FX LATCH turned ON once (main.c prefs_update); 2: OFF once (0.6.64) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
/* (0.6.57) values snap: MENU > ANIM OFF, or LOAD LITE / ECO (the rolling digits, the roll's and the tabs' glides are
 * frames drawn again for a look: the time goes to the keys and knobs instead; the beings still move) */
#define ANIM_SNAP() ((ui_prefs & PREF_ANIM_OFF) || sys_load != LOAD_FULL)   /* MENU > ANIM OFF, or LOAD LITE / ECO */
#define PREF_ACCEL_OFF 4u                      /* MENU > KNOB ACCEL OFF (#52; JIANT: ON by default, the bit now means OFF):
                                                * fast turns of wide values x2..x16 */
#define PREF_USB_FIXED 8u                      /* MENU > USB LEVEL FIXED: USB audio at the full level, MASTER after */
#define PREF_BPM_LOCK 16u                      /* MENU > BPM LOCK ON (#58): DICE ALL keeps the tempo; (0.6.67) SELECT
                                                * alone never sets it (GLO + SELECT does) */
#define PREF_LARGE 32u                         /* MENU > LARGE ON (#15, Discussion #80): big knob labels and values
                                                * (ui_draw.c large_kind); clear in every older setting = OFF */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_ON 128u                   /* MENU > RESTORE LAST ON (1.2, Discussion #130: the autosave written and
                                                * restored at power-on, project.c). JIANT 0.6.40: OFF by default (clear =
                                                * OFF, power-on as INIT SYSTEM leaves it); the bit was RESTORE LAST OFF */
#define fx_latch ui_prefs
/* (JIANT 0.6.44) the settings brought up to date at power-on (main.c; 0.6.58 the browser emulator too, web/emu, where
 * the punch-in FX had no LATCH): FX LATCH ON by default, once; (0.6.64) OFF again, once, so who turns it ON after
 * keeps it so */
static void prefs_update(void)
{
    if (prefs_rev < 3u) {                              /* (3.2) FX LATCH ON once, for everyone: the punch-in
                                                        * effects hold after the key and FX are let go, which is
                                                        * what the map promises. 0.6.64 had turned it OFF again by
                                                        * default and the only switch left was MENU > CONTROL; a
                                                        * unit that never found it played the map momentary for
                                                        * ever and read the latch as broken. Turning it OFF
                                                        * (MENU, or FX + OCT+ in the map) still sticks: this runs
                                                        * once, on the settings' revision. */
        ui_prefs |= (uint8_t)PREF_LATCH;
        prefs_rev = 3u;
        settings_save();
    }
}
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (1.1, Discussion #131; click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6 (1.2): MENU > SCALE LEDS ON (Discussion #127,
 * ui_input.c scale_leds; 0 in older settings = OFF). Bit 7 free (append-only) */
#define ui_rec_prefs (favorites.factory[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS (0x40u << 8)
#define ui_load (favorites.factory[15][26])    /* (JIANT 0.6.30) LOAD (voice.c sys_load): 0 FULL, 1 LITE, 2 ECO; a byte no
                                                * engine uses, 0 in older settings (0.6.29's 6 LITE: 1, LITE) */
#define ui_sel_home (favorites.factory[15][22])     /* (QG-1) MENU > SYSTEM > KNOB SELECT: 0 BPM, 1 TRK VOL, 2 TRK PAN, 3 MASTER VOL, 4 OFF */
/* (QG-1 v1.5) MENU > EXTRA's three settings: a byte each in engine 15's block (NENGINES is 14, so 0..21 are free),
 * each 0 in every older settings record = its default, so importing one changes nothing and nothing has to migrate
 * (settings_persist.c puts back whatever it does not recognise). The menu, the editor and the apply path are the
 * same as every other row's (menu_items.c). */
#define ui_cpu_mode (favorites.factory[15][21])     /* 0 AUTO (default), 1 DUAL CORE, 2 SAFE SINGLE (main.c boot) */
#define ui_viz_q (favorites.factory[15][20])        /* 0 HIGH (default), 1 BALANCED, 2 LOW (ui_graph, ui_being) */
#define ui_splash (favorites.factory[15][19])       /* 0 FULL (default), 1 SHORT, 2 OFF (main.c boot) */
#define midi_out_mode (favorites.factory[15][24])   /* (JIANT 0.6.72) MENU > MIDI OUT (seq.c MO_*): 0 KEYS (older settings,
                                                * as ever), 1 CLOCK, 2 ALL, 3 OFF; a byte no engine uses */
#define ui_voices (favorites.factory[15][17])  /* (FASE 3) MENU > AUDIO > VOICES (voice.c voice_ucap): 0 twelve
                                                * (default, what every older record holds), 1 ten, 2 eight */
#define ui_trks (favorites.factory[15][18])    /* (3.4) MENU > TRACKS: 0 four (ECO), 1 five (BALANCED), 2 six (FULL);
                                                * a byte of engine 15's block (a bitmap of favourites for an engine that
                                                * does not exist), 0 in every older setting = the four tracks it had */
#define PREF_TRK6 (0x80u << 8)                 /* (JIANT 0.6.18) the bit older firmware reads for MENU > TRACKS 6:
                                                * written whenever six is chosen, so a unit that goes back to an
                                                * older build keeps six tracks instead of silently losing two */
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;   /* (LEVEL: LOW MID HIGH, MID stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)rp_get(RP_COUNTIN);
    /* (3.4) TRACKS 4 / 5 / 6. Older settings carry only the bit (6 or 4), so a bit with no byte means six. */
    if (!ui_trks && (ui_rec_prefs & (PREF_TRK6 >> 8)))
        ui_trks = 2u;
    trk_live = 4u + (ui_trks < 3u ? ui_trks : 0u);
    sys_load = (uint8_t)(ui_load <= LOAD_ECO ? ui_load : LOAD_FULL);   /* (0.6.30) LOAD (voice.c) */
    voice_ucap = ui_voices < VOICE_UCAP_N ? (uint8_t)ui_voices : 0u;    /* (FASE 3) MENU > VOICES (voice.c) */
    trks_ui = (int16_t)(trk_live - 4u);                 /* (GLO > SYSTEM's TRACKS and LOAD show them) */
    load_ui = (int16_t)(LOAD_ECO - sys_load);
}
static void voices_put(uint32_t v)                     /* (FASE 3) VOICES: 0 eight, 1 ten, 2 twelve */
{
    ui_voices = (uint8_t)(2u - (v < VOICE_UCAP_N ? v : 2u));
    rp_apply();
}
static void trks_put(uint32_t v)                       /* TRACKS: 0 four, 1 five, 2 six */
{
    ui_trks = (uint8_t)(v < 3u ? v : 0u);
    /* the six-track choice also writes the bit older firmware reads (MENU > TRACKS 6), so a unit that goes
     * back to an older build keeps six tracks instead of silently losing two */
    ui_rec_prefs = (uint8_t)(v == 2u ? ui_rec_prefs | PREF_TRK6 >> 8 : ui_rec_prefs & ~(PREF_TRK6 >> 8));
    rp_apply();
}
/* (0.6.30) LOAD as MENU and GLO > SYSTEM step it, the lightest first: 0 ECO, 1 LITE, 2 FULL */
static uint32_t load_get(void) { return LOAD_ECO - (ui_load <= LOAD_ECO ? ui_load : LOAD_FULL); }
static void load_put(uint32_t v)
{
    ui_load = (uint8_t)(LOAD_ECO - (v <= LOAD_ECO ? v : LOAD_ECO));
    rp_apply();
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_LEVEL ? (v == 1u ? 0u : v == 0u ? 1u : 2u) : v % 3u;
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* MENU > STYLE (ui_menu.c): ST_FLAT ST_LINE (gfx.c) in another byte no engine uses, saved with the settings;
 * 0 in older ones = FLAT; 2, the retired PIXEL (1.0.1), reads as LINE; anything else unknown as FLAT (settings_persist.c). gfx.c draws from its copy, ux.style
 * (ui_draw.c style_apply) */
#define ui_style (favorites.factory[15][29])
static void draw_rules(uint32_t y, uint32_t h);       /* (ui_draw.c) */

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) val_col(c)          /* the knob just turned: accent (one copy, below the state it reads) */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..16, four cards 20..76 (57 px wide, 56 tall, at x 3 + 59 c),
 * the panel 78..200 (a SURF area; the graphs live in it), footer 204..240; BG between them.
 * (1.0) The two status strips gave four rows back to the cards: the header is a 16 px bar with its 16 px
 * icons exactly in it, the footer keeps its two lines in 36, and the four cards -- the surface the hand
 * works on -- grew by six. */
#define Y_HEAD 0
#define H_HEAD 16                     /* (v3.4.58) a status strip: 16 px, the top elements one row up */
#define Y_LABEL 20                    /* the cards */
#define Y_SEP_END 76
#define CARD_W 57
#define CARD_H 56                     /* (1.0) six rows taller: the cards are the instrument's main surface */
#define CARD_X(c) (3 + 59 * (int32_t)(c))
#define Y_GRAPH 78                    /* the panel */
#define H_GRAPH 122                    /* (3.5) the panel keeps its height: the graph code's own rows are
                                        * measured against it, and growing it moved the piano roll's labels */
#define Y_FOOT 204
#define H_FOOT 34                     /* (1.0) two rows less: its two lines already end at row 30 */
/* MENU > LARGE (large_kind below): on the value pages the cards are tall (20..124) and the panel a strip
 * (128..200); elsewhere (lists, rolls, layers) the layout above, its card labels in M */
#define LG_CARD_H 104
#define LG_Y_GRAPH 128
#define LG_H_GRAPH 72

static struct {
    uint8_t home;
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t pr_focus;            /* (0.6.81) SEQ > NOTE: the chord (0) or its note 1..4 (ui_input.c note_edit) */
    uint8_t ent_len, ent_arp, ent_res, ent_ord, ent_oct, ent_nn;   /* (0.6.37) that entry while held (ui_input.c
                                  * seq_entry): KNOB 1 its LEN in steps; ARP pressed: arpeggiated, KNOB 1 the steps a
                                  * note (RES), 2 the ORDER, 3 the octaves; the keys' notes in order of pitch */
    uint8_t ent_notes[8];
    uint8_t comp_sel;            /* (0.6.39) SEQ > COMP: the TYPE shown (COMP_*); comp_at: the step + 1 (+ the track x 64) */
    uint16_t comp_at;
    uint8_t lane;                /* SEQ > STEP on a DRUM track (the grid): the lane the keys and KNOB 3 / 4 edit */
    uint8_t plk_src;             /* parameter locks (ui_input.c lock_*): the sound page whose KNOB 1..4 a step held
                                  * locks, PAGES index + 1; 0 = HOME's four */
    uint8_t plk_lane, plk_trk;   /* .. the grid: the lane and the track of the hits plk_rm takes away */
    uint64_t plk_rm, plk_acc;    /* .. the grid's step keys pressed on a hit (bit = step): it goes when the key is let
                                  * go, unless the key was held for a lock (its accent: plk_acc) */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    /* (FASE 4/8) the end a knob has reached: which column, which end, and the frames its marker lives. The
     * sentence goes through the bar (fb_limit), the place is the card itself (ui_draw.c draw_column). */
    uint8_t limit_col, limit_up, limit_t;
    uint8_t menu;                /* 0 off, 1 list, 2 about + credits (HOME held) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[5];         /* MENU: the row last picked in each tab, from its first (ALGORITHM comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    /* (FASE 2 2026-12-22) `late` WAS HERE AND IS GONE. The loop measured each frame and set it, and the visualizer
     * skipped its band, its dust and the corner giant while it was set: the Milky Way blinked with the frame timing.
     * The scene is drawn on every frame now (ui_being.c), so the field had no writer and no reader left. Removed
     * rather than left as state the next change could mistake for something alive. */
    uint8_t sel_only;            /* (v1.5.5) that redraw is a track change: the bands repaint by their own
                                  * signatures and the frame is NOT cleared (ui_draw.c, ui_graph.c draw_tracks) */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t seq_t0;             /* SEQ held: direct SONG entry */
    uint32_t save_t0;            /* SAVE press time (btn_hold: held = UNDO) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    uint8_t ppick;               /* SEQ > PATTERNS: the pattern picked (pat_count list index) */
    uint8_t song_row;            /* SONG: row selected, count selects the next empty row */
    uint8_t ev_row;              /* SEQ > AUTO LIST (ui_input.c ev_*): the row selected (the track's count: + ADD LOCK) */
    uint8_t ev_step, ev_id;      /* .. + ADD LOCK: the step and the parameter a lock is added on */
    uint8_t mo_id;               /* (FASE 5/9) SEQ > AUTOMATION: the parameter whose movement the page draws (KNOB 3
                                  * walks the ones the track records; a stale one falls back to the first) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t preset_pop_ms;      /* non-blocking 1.5s popup timer for PRESET knob browser */
    uint8_t home_viz;            /* 1 = full-screen integrated music visualizer on HOME -> HOME */
    uint8_t home_view;           /* (5.0) which of HOME's five screens: HV_HOME, HV_VIZ, HV_OVERVIEW, HV_MIX, HV_PERF. The
                                  * visualizer keeps home_viz, so everything that asks "is the visualizer up?"
                                  * still reads one flag; the two screens added in 3.0 are read by ui_draw.c and
                                  * ui_graph.c from this one */
    uint32_t home_pulse;         /* (v1.11) the frame of the last HOME gesture: HOME's system answers with a ring and a burst */
    uint32_t bay_wave;           /* (FASE 2/8) the frame of the last TAP on HOME: the bay's own wave. A knob turn
                                  * pulses the system (home_pulse) and must never send this one -- it used to share
                                  * home_pulse, so turning CUT, RES, ATK or REL swept a second trace across the
                                  * graph, which the player read as an oscilloscope moving with the hand */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[24];
    char msg2[24];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][56];   /* (0.6.10: was 32, a key up to 51 lost its colour / gauge / icon tail) */
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    int16_t roll_bpm;            /* the BPM last drawn */
} ui;

/* (2026-12-14) ONE COPY OF THE CARD'S COLOUR, NOT ONE PER CARD. VAL was a macro, so its five instructions -- the two
 * loads, the compare and the select -- were inlined at every card of every screen (115 sites, 93 of them in the EDIT
 * cards of ui_draw.c and ui_layer.c). The knob just turned: accent, else the theme. Same two colours, one call. */
static uint16_t val_col(uint32_t c)
{
    return c == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME;
}

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_PROJ, CF_OVR_USER, CF_LOAD_PAT,
       CF_DEL_ROW, CF_CLEAR_SONG, CF_INIT_SOUND, CF_CLEAR_MOTION, CF_ERASE_USER,
       CF_RECALL_SOUND, CF_CLEAR_ALL, CF_DICE_ALL, CF_INIT_SYS, CF_DICE_SOUND, CF_DICE_SEQ, CF_DICE_LFO,
       CF_DICE_FX, CF_CPU_TEST, CF_CLEAR_PROJ };   /* ui.confirm: TOOLS' clears (1.2.1-GW: CLEAR PROJECT); (0.6.21) HOME + SELECT:
                                   * everything diced; (0.6.65) EDIT + SELECT: keep the diced sound?; (0.6.67) SEQ / LFO / FX + SELECT:
                                   * keep the diced sequence / LFO / effects?;
                                   * SAVE over a used slot; a pattern over the user's steps;
                                   * USER ERASE */

/* MENU > DISPLAY > SCREEN OFF (1.1.5): after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default since 1.1.5.1), 5, 15, 30, 60 minutes, kept in a byte no engine uses, saved
 * with the settings (SCR_CODE). 1.1.5 stored value ^ 3, 0 (its default and every older setting) being 30 MIN; 1.1.5.1
 * reads that 0 as NEVER (the new default: the panel went dark for good on 1.1.5, see lcd.c lcd_power) and keeps the
 * other codes, 30 MIN now 4. Unknown codes read as NEVER.
 * Input is the panel's only: a button or key held or pressed, a knob turned (not MIDI, the editor or MASTER, an
 * analogue pot). The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no
 * value, until everything is let go and the knobs rest for SCR_EAT_MS. A dialog, the count-in and the UPDATE MODE
 * countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.factory[15][27])
#define SCR_DEF 0u                                     /* NEVER (1.1.5.1; 1.1.5: 30 MIN) */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (1.1.5: 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: 1.1.5's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui.force = 1;
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
/* (v3.5.18) A PAGE INDEX IS NEVER TRUSTED. `ui.page` and `ui.fam_last[]` index a 92-entry table that no check
 * guarded: a value left over from an older build with more pages -- or one written by something that is not the
 * pager -- read past the table into whatever follows it. That is a fault with no red screen to explain it: the
 * address is neither in XIP nor in the recorded stacks. Both reads go through this bound now. */
static uint32_t page_ok(uint32_t i) { return i < NPAGES ? i : 0u; }
static const page_t *cur_page(void) { return page_over ? page_over : &PAGES[page_ok(ui.page)]; }

/* MENU > LARGE (#15, Discussion #80: what KNOB 1..4 do, in bigger type). Per page type:
 *   LK_TALL  HOME and the value pages (EDIT ENV LFO MOD FX SLICER SCL SHIFT ARP VOICE PATTERN STEP's knobs, MIXER,
 *            GLOBAL, SYSTEM, TOOLS, MOTION): tall cards (a K1..K4 keycap, the icon, the label in M, the value in L,
 *            in M or S when L is too wide or lacks a glyph, the unit under it, the gauge), the panel a strip: HOME's
 *            scope, ENV's ADSR, LFO's wave, PATTERN's 64 steps, MIXER's four tracks (name, state, meter) small; the
 *            page's title and number in L on the others (their charts cannot be read that small);
 *   LK_LABEL the list and graph pages (PRESETS, USER, PROJECT, PATTERNS, SONG, the piano roll and the drum grid,
 *            CHANCE) and the quick layers' maps: the layout as it is, the card labels in M;
 *   LK_OFF   LARGE off; the menu (its own LARGE: ui_menu.c), the dialogs and NAME keep their own layout in every case. */
enum { LK_OFF, LK_LABEL, LK_TALL };
static uint32_t large_kind(void)
{
    uint32_t g;
    if (!(ui_prefs & PREF_LARGE))
        return LK_OFF;
    if (ui.layer)
        return LK_LABEL;
    if (ui.home)
        return LK_TALL;
    g = cur_page()->graph;
    return g == GR_BROWSE || g == GR_SLOTS || g == GR_USER || g == GR_PATS || g == GR_SONG || g == GR_ROLL ||
           g == GR_CHANCE || g == GR_COMP || g == GR_EVENTS ? LK_LABEL : LK_TALL;
}
/* the geometry of the page shown: the cards' height, the panel's top and height */
static uint32_t card_h(void) { return large_kind() == LK_TALL ? LG_CARD_H : CARD_H; }
static uint32_t graph_y(void) { return large_kind() == LK_TALL ? LG_Y_GRAPH : Y_GRAPH; }
static uint32_t graph_h(void) { return large_kind() == LK_TALL ? LG_H_GRAPH : H_GRAPH; }
static int large_face_has(const char *s)                /* every glyph of s in the sparse L face */
{
    for (; *s; s++)
        if (glyph_at(&AF_L, fold(&AF_L, (uint8_t)*s)) < 0)
            return 0;
    return 1;
}
static int32_t ink_w(const aafont_t *f, const char *s)
{
    int32_t b[4];
    text_ink(f, s, b);
    return b[2] > b[0] ? b[2] - b[0] : 0;
}

/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_FX, LAYER_GLO, LAYER_SCL, LAYER_EDIT, LAYER_SEQ, LAYER_REC, LAYER_SAVE, LAYER_MACRO, LAYER_N };
static void draw_layer(void);
static const char *layer_head(void);
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

/* FM operator pages belong to DIGITAL; they never appear on other instruments (without FELUCCA_FM4: never). LANES /
 * LANES 2 a DRUM track's (its lane levels); SOUND / SOUND 2 a DRUM track's (DRUM-X: ui_dx.c) */
static int page_visible(uint32_t i)
{
    if (PAGES[i].graph == GR_SONG && PAGES[i].fam == FAM_SEQ)
        return 0;                                       /* (0.6.24) the song in one place: SAVE > ARRANGE (SEQ > SONG
                                                         * was the same page twice; kept in the table: its index) */
    if (sys_load == LOAD_ECO && ((PAGES[i].graph == GR_SLCR || PAGES[i].graph == GR_SLPIT) ||
                                 (PAGES[i].fam == FAM_FX && PAGES[i].id[0] == G_CRATE)))
        return 0;                                       /* (0.6.30) LOAD ECO: no SLICER, no chorus: their pages gone */
    if (PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] == P_X0)   /* (FASE 2) CHARACTER: the engines with slots */
        return ENGINES[TSEL->eng_req % NENGINES]->ch_n >= 2u;
    /* (this phase) the LFO SHAPE page is gone: SLEW and INVERT ride on CURVE's page, which every engine has, so
     * there is no page left to hide on DIGITAL (voice.c applies both to the track's LFO whatever the engine is). */
    if (PAGES[i].graph == GR_MORPH) {                   /* (0.6.45) MORPH: ANALOG's plain waves, PHASE, LOFI's (not BYTE FLOAT) */
        uint32_t e = TSEL->eng_req % NENGINES;
        return e == ENGI_ANALOG || ENGINES[e] == &ENG_PHASE ||   /* (0.6.81: every ANALOG WAVE) */
               (ENGINES[e] == &ENG_LOFI && TSEL->p[P_E1] < RW_BYTE);
    }
    if (PAGES[i].graph == GR_PATS || PAGES[i].graph == GR_CHANCE)   /* (0.6.37) PHRASES, a step's CHANCE: out of the */
        return !ui.home && ui.page == i;               /* SEQ pages' cycle (only where code put the screen) */
    if (PAGES[i].graph == GR_DXSND || PAGES[i].graph == GR_DXIMG)   /* (0.6.48: IMAGE) */
        return TSEL->eng_req % NENGINES == ENGI_DRUM;
    if (PAGES[i].graph == GR_DRAW)                     /* (FASE 3) ADDITIVE > DRAW */
        return TSEL->eng_req % NENGINES == ENGI_ADDITIVE;
    if (PAGES[i].graph == GR_WTPHASE)                  /* (FASE 3) WAVETABLE > PHASE */
        return TSEL->eng_req % NENGINES == ENGI_WAVETABLE;
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] >= P_LN0 && PAGES[i].id[0] <= P_LN7)
        return PAGES[i].id[2] == 0xFFu                     /* (FASE 5e) SYNC: the ANALOG osc 2's sync and sub,
                                                            * in DRUM's LEVELS slots (params.c). A kit has no
                                                            * oscillator to sync, so the page is ANALOG's only */
                   ? TSEL->eng_req % NENGINES == ENGI_ANALOG
                   : TSEL->eng_req % NENGINES == ENGI_DRUM ||
                     (TSEL->eng_req % NENGINES == ENGI_ANALOG && PAGES[i].id[1] == P_LN1);
    if (PAGES[i].graph >= GR_FMOP && PAGES[i].graph <= GR_FMENV)   /* (0.6.10) OPERATOR, OP ENV, OPERATOR 2: FM6's */
        return TSEL->eng_req % NENGINES == ENGI_FM6;
    if (PAGES[i].id[0] == P_LRTRG && PAGES[i].id[1] == 0xFFu)   /* (0.6.12) RETRIG: LOFI BYTE / FLOAT's */
        return ENGINES[TSEL->eng_req % NENGINES] == &ENG_LOFI && TSEL->p[P_E1] >= RW_BYTE;
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_FTYPE)   /* (JIANT 0.5) FILTER: ANALOG's, or the part's */
        return (TSEL->eng_req % NENGINES == ENGI_ANALOG) == (PAGES[i].id[1] == P_E4);
    return !(PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK &&
             PAGES[i].id[0] <= P_FM4_LEVEL) || (FELUCCA_FM4 && TSEL->eng_req % NENGINES == ENGI_DIGITAL);
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar, right of the transport and the BPM: a + b */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui.msg2[0] = 0;
#if FELUCCA_ANNOUNCE
    /* (FASE 3, #105) the reader hears what the top bar says; the no-file icon leads a message about a
     * missing file (a warning), which the protocol asks to be heard whole (KEEP) rather than cut off. */
    ann_say(ui.msg, 0, a[0] == '\x01' ? ANN_KEEP : ANN_NOW);
#endif
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* ------------------------------------------------------- feedback --- */
/* (FASE 4/8) WHAT A KNOB THAT HAS REACHED ITS END SAYS, AND WHERE. Two questions the panel answered with
 * silence until now: a knob at MIN/MAX looked exactly like a knob whose value nobody can see moving, and the
 * card it belongs to said nothing at all. One call decides both, so every knob that turns a parameter through
 * hardware_edit()/edit_param -- on HOME, on a page, in the editor -- answers the same way:
 *   - the value did not move because it was already at that end: the bar says MAX or MIN, and the card of that
 *     knob is marked at the end it reached (ui_draw.c). The marker expires on frames (ui.limit_t), and a page
 *     change clears it with the rest of the page's emphasis;
 *   - the value moved: the column lights (ui.hot_col/hot_t) and any marker is dropped -- a knob that is moving
 *     is not at an end.
 * Deliberately NOT a rewrite of ui_say: that path is inlined at some hundred and fifty call sites, and a
 * measured attempt at a class/priority kernel there cost 1 332 B of XIP with no call site changed at all (the
 * image had 1 764 B free). This is the part of that design that fits, and it is the part the panel was
 * missing: the answer arrives where the hand is.
 * ui_say() sets ui.bar_t itself; nothing here re-arms the bar for a value that did not move twice in a row. */
static void fb_limit(uint32_t col, int32_t dir)
{
    ui.limit_col = (uint8_t)clamp((int32_t)col, 0, 3);
    ui.limit_up = (uint8_t)(dir > 0);
    ui.limit_t = 24;
    ui_say(dir > 0 ? "MAX" : "MIN", "");
}
static void fb_turn(int32_t was, int32_t now, uint32_t col, int32_t steps)
{
    if (now != was) {
        ui.hot_col = (uint8_t)clamp((int32_t)col, 0, 3);
        ui.hot_t = 40;
        ui.limit_t = 0;
    } else if (steps) {
        fb_limit(col, steps);
    }
}
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */

static int chain_busy(void) { return chain.running || chain.armed; }
static __attribute__((noinline)) int busy_stop(void)
{
    if (!chain_busy())
        return 0;
    ui_message("STOP TO EDIT");
    return 1;
}
/* (0.6.22) ARRANGE: the rows 0..count-1, + ADD (while there is room), then the song's END row */
static uint32_t song_end_row(void) { return chain_config.count < CHAIN_ROWS ? chain_config.count + 1u : CHAIN_ROWS; }
/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation or song preparation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || chain_busy() || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}
static __attribute__((noinline)) int busy_save(void)
{
    if (!transport_busy())
        return 0;
    ui_message("STOP TO SAVE");
    return 1;
}
static __attribute__((noinline)) int busy_song(void)
{
    if (!(chain.running && !chain.loop))
        return 0;
    ui_message("STOP THE SONG FIRST");
    return 1;
}
static void chain_play_ui(void)
{
    uint32_t rc = chain_prepare();
    if (!rc) {
        ui.force = 1;
    } else if (rc >= 3u) {
        char b[8] = "A EMPTY";
        b[0] = (char)('A' + rc - 3u);
        ui_say("PATTERN ", b);
    } else {
        ui_message(rc == 1u ? "ADD A SONG ROW" : "STOP FIRST");
    }
}


/* parameter locks: a page whose KNOB 1..4 can lock (a track's sound: one of its parameters can be motion; not MOD's
 * slots), the parameter KNOB k locks (ui.plk_src's page, HOME's four), 0xFF = none */
static int lock_page_ok(uint32_t i)
{
    uint32_t k;
    if (i >= NPAGES || (PAGES[i].scope != SC_TRACK && PAGES[i].scope != SC_ENGINE) || PAGES[i].graph == GR_MOD ||
        PAGES[i].graph == GR_MSEQ)
        return 0;
    for (k = 0; k < 4u; k++)
        if (PAGES[i].id[k] != 0xFFu && motion_param(PAGES[i].id[k]))
            return 1;
    return 0;
}
static uint32_t lock_id(uint32_t k)
{
    uint32_t id = ui.plk_src && lock_page_ok(ui.plk_src - 1u) ? PAGES[ui.plk_src - 1u].id[k & 3u]
                                                               : ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    return id < P_COUNT && motion_param(id) ? id : 0xFFu;
}

static void ev_enter(void);
static void page_entered(void)
{
    const page_t *pg = cur_page();
    if (!ui.home && pg->graph == GR_EVENTS)      /* AUTO LIST: + ADD LOCK on the SEQ cursor's step */
        ev_enter();
    if (!ui.home && lock_page_ok(ui.page))
        ui.plk_src = (uint8_t)(ui.page + 1u);
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.limit_t = 0;                              /* (FASE 4/8) and the end marker of a knob that is not here */
    ui.act = pg->graph == GR_USER ? 4u : 0u;     /* the save screen is ready for OCT+ */
    ui.force = 1;
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && (st->n || st->hit); }

enum { COMP_OFF, COMP_CHANCE, COMP_RATCH, COMP_ARPN, COMP_ARPQ, COMP_ARPS, COMP_TRIG, COMP_RAND, COMP_OCT, COMP_TONAL,
       COMP_BEND, COMP_ECHO, COMP_PULSE, COMP_JUMP, COMP_REV, COMP_FILL, COMP_KILL, COMP_N };   /* (CP_* in order) */
static const char *const COMP_NAMES[COMP_N] = {"OFF", "CHANCE", "RATCH", "NOTES", "SEQ", "SCALE", "TRIG", "RAND", "OCT",
                                               "TONAL", "BEND", "ECHO", "PULSE", "JUMP", "REV", "FILL", "KILL"};
/* (0.6.82) the COMP pages one after another: COMP (the step's first component), COMP 2 (its second), WHEN (theirs, and
 * the step's LEN): which this is (0..2) */
static uint32_t comp_slot(void)
{
    uint32_t i = ui.page, k = 0;
    while (i > 0u && k < 2u && PAGES[i - 1u].graph == GR_COMP)
        i--, k++;
    return k;
}
static uint32_t comp_type(const step_t *s) { return comp_slot() == 1u ? s->comp2 : s->comp; }   /* (the page's) */
static uint32_t comp_arg(const step_t *s) { return comp_slot() == 1u ? s->carg2 : s->carg; }
static uint32_t comp_view1(void);
static uint32_t comp_view(void)                         /* the TYPE shown for the cursor step: COMP 2's its second */
{
    const step_t *s = &TSEL->step[ui.cursor];
    if (comp_slot() == 1u)
        return s->comp2 ? COMP_ARPN + s->comp2 - CP_ARPN : COMP_OFF;
    return comp_view1();
}
static uint32_t comp_view1(void)                        /* the first's, CHANCE and RATCH (read once a step) */
{
    const step_t *s = &TSEL->step[ui.cursor];
    uint32_t at = (uint32_t)ui.cursor + 1u + (uint32_t)song.sel * 64u;
    if (ui.comp_at != at || ui.comp_sel >= COMP_N) {
        ui.comp_at = (uint16_t)at;
        ui.comp_sel = (uint8_t)(s->comp ? COMP_ARPN + s->comp - CP_ARPN : step_chance(s) < 100u ? COMP_CHANCE :
                                step_ratchet(s) > 1u ? COMP_RATCH : COMP_OFF);
    }
    if (s->comp && ui.comp_sel != COMP_ARPN + s->comp - CP_ARPN)   /* (changed elsewhere: the editor, a dice) */
        ui.comp_sel = (uint8_t)(COMP_ARPN + s->comp - CP_ARPN);
    return ui.comp_sel;
}
static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->hit = st->acc = 0;
    st->comp = st->carg = 0;
    st->comp2 = st->carg2 = st->cwhen = st->ctime = 0;
    st->probability = 0;
}

/* ------------------------------------------------------- the DRUM grid --- */
/* SEQ > STEP on a DRUM track is the grid: 8 lanes x the 16 steps of a page. The white keys are the
 * steps of the page shown (a tap toggles the selected lane there), black keys 1..8 select the lane (and play
 * it), black key 9 held is ACC (white keys toggle accents, their LEDs show them), black keys 10 / 11 the page
 * down / up. KNOB 1 STEP, 2 LANE, 3 HIT, 4 ACC edit the cursor step. A sound load never converts the
 * steps: the grid shows a step's notes on their lanes (eng_drum.c step_lanes) and an edit makes the lane its
 * own (grid_own). Live recording on a DRUM track writes hits (seq.c rec_note) */
static int grid_on(void) { return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_ROLL && drum_track(TSEL); }   /* (STEP only: CHANCE is SC_STEP too) */

/* black key place p (seq.c key_place) held, 0 = not */
static int black_held(uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) && key_place(k) == p)
            return (int)(((fm1_in.notes & ~kb_layer) >> k) & 1u);
    return 0;
}

/* lane l of step s from now on is its hit alone: the step's lane notes become hits (nothing sounds different),
 * a note of another pitch on the lane (a low tom 41) becomes the lane's own */
static void grid_own(step_t *s, uint32_t l)
{
    uint32_t k, j = 0;
    step_to_grid(s);
    for (k = 0; k < s->n; k++)
        if (drum_lane(s->note[k]) == l)
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[j++] = s->note[k];
    for (k = j; k < 4u; k++)
        s->note[k] = 0;
    s->n = (uint8_t)j;
}

/* lane l of step i: on 1, off 0, toggled 2 */
static void grid_hit(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_lanes(s) & b);
    if (s->time != ST_NOTE) {                    /* a REST or a TIE: an empty step (nothing to turn off) */
        if (!on)
            return;
        step_clear(s);
        s->time = ST_NOTE;
    }
    grid_own(s, l % NLANE);
    if (on) {
        s->hit |= (uint8_t)b;
    } else {
        s->hit &= (uint8_t)~b;
        s->acc &= (uint8_t)~b;
        if (!s->n && !s->hit)
            step_clear(s);
    }
}

/* the accent of lane l at step i (on 1, off 0, toggled 2); an accent on an empty lane adds the hit */
static void grid_acc(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_accents(s) & b);
    if (on)
        grid_hit(t, i, l, 1);
    if (!(step_lanes(s) & b))
        return;
    grid_own(s, l % NLANE);
    if (s->flags & SF_ACCENT) {                  /* a step accent: each hit's own from now on */
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
    s->acc = (uint8_t)(on ? s->acc | b : s->acc & ~b);
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
    ui.pr_focus = 0;                                    /* (0.6.81: another step, the whole chord) */
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_kv(b, 4, N_NOTE[n % 12u], (int32_t)(n / 12u) - 1);
}

/* (0.6.24) FX's pages in sections: TRACK (FX, DIST, AUTOPAN), SLICER (SLICER, SL BUS, SL BUS 2, SL PITCH), DELAY (DLY,
 * DLY 2), REVERB (REVERB, REVERB 2), CHORUS, MASTER. A tap the next page, as before; two taps quickly the next section's
 * first page; the footer counts the page within its section ("DLY 2/2") */
static int fx_head(uint32_t i)
{
    const char *t = PAGES[i].title;
    return PAGES[i].fam == FAM_FX && (str_eq(t, "FX") || str_eq(t, "BUSES") || str_eq(t, "SLICER") || str_eq(t, "DLY") ||
                                      str_eq(t, "REVERB") || str_eq(t, "CHORUS") || str_eq(t, "MASTER") || str_eq(t, "MASTER EQ"));
}
/* (FASE 5/9) THE PAGE FLASH NO LONGER HOLDS THE FOOTER BACK. It covered the steps and the page's own name for
 * 900 ms, so a screen change looked like a loading bar: the footer is the page's name and the steps already. The
 * calls stay (the host scenes and the track change reach them), but they only stamp the clock and nothing draws
 * over the footer; the frame shows its title and steps on the very first pass. */
static uint8_t fg_ui;                                /* (0.6.52) SEQ > FUGUE: the head edited (0..2: heads 2..4) */
static uint32_t pf_ms;
static uint8_t pf_on;                                /* (host scenes still clear it; nothing draws from it) */
static void page_flash(void)
{
    pf_ms = fm1_ms;
    pf_on = 0;
}
static void open_family(uint32_t fam)
{
    static uint32_t fx_ms, fx_from = 0xFFu;
    if (fam == FAM_FX && !ui.home && cur_page()->fam == FAM_FX && fx_from < NPAGES && fm1_ms - fx_ms < 350u) {
        uint32_t n, i = fx_from;                        /* the second of two quick taps: the section after the one the
                                                         * first tap left */
        for (n = 0; n < NPAGES; n++) {
            i = (i + 1u) % NPAGES;
            if (fx_head(i) && page_visible(i)) break;
        }
        fx_from = 0xFFu;
        ui.page = (uint8_t)i;
        ui.fam_last[fam] = ui.page;
        page_entered();
        page_flash();
        return;
    }
    if (fam == FAM_FX) {
        fx_from = !ui.home && cur_page()->fam == FAM_FX ? ui.page : 0xFFu;
        fx_ms = fm1_ms;
    }
    if (!ui.home && cur_page()->fam == fam) {          /* same button again: next page */
        uint32_t n, i = ui.page;
        for (n = 0; n < NPAGES; n++) {
            i = (i + 1u) % NPAGES;
            if (PAGES[i].fam == fam && page_visible(i)) break;
        }
        ui.page = (uint8_t)i;
    } else if (fam == FAM_SAVE) {
        uint32_t i;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].graph == GR_USER) break;
        ui.page = (uint8_t)i;                         /* SAVE enters the sound save screen directly */
    } else {
        uint32_t last = page_ok(ui.fam_last[fam]);
        ui.page = last && PAGES[last].fam == fam && page_visible(last) ? (uint8_t)last : (uint8_t)page_first(fam);
    }
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
    ui.home_viz = 0;
    ui.home_view = HV_HOME;
    page_entered();
    page_flash();
}

/* GLO always enters the mixer from another family. Subsequent taps walk the
 * family's pages -- GLOBAL, SYSTEM and, since QG-1, MONITOR -- and the one past
 * the last returns to the mixer; recording has no navigation role. */
static void open_global(void)
{
    uint32_t i;
    if (!ui.home && cur_page()->fam == FAM_TRK) {
        ui.page = (uint8_t)page_first(FAM_GLO);
    } else if (!ui.home && cur_page()->fam == FAM_GLO) {
        for (i = ui.page + 1u; i < NPAGES && PAGES[i].fam != FAM_GLO; i++) {}
        ui.page = (uint8_t)(i < NPAGES ? i : page_first(FAM_TRK));
    } else {
        ui.page = (uint8_t)page_first(FAM_TRK);
    }
    ui.home = 0;
    /* (QG-1 v1.5) open_family() already clears this; open_global() did not, so GLO from the full-screen
     * visualizer left home_viz set with ui.home == 0. ui_draw() then kept rendering graph_home_viz() and never
     * called draw_columns() / draw_graph() at all: the section did not appear to change and every live value on
     * it (the CPU LOAD row of GLO > MONITOR among them) stayed frozen until HOME was pressed twice. */
    if (ui.home_viz) {
        ui.home_viz = 0;
        ui.force = 1;                               /* the page under the visualizer, whole */
    }
    page_entered();
    page_flash();
}

/* (3.0) HOME's screens, in the order a tap walks them: the ecosystem, the visualizer, then OVERVIEW and SYSTEM,
 * and the tap after the last comes back to the first. A tap is a tap: ui_input.c's btn_hold hands out BT_TAP once
 * on release and BT_HOLD once at 0.7 s (the menu), and a repeat never sends two taps for one press, so a screen is
 * never skipped. Coming from another section the first tap only lands on HOME (ui.home was 0), as it always did. */
static void go_home(void)
{
    if (ui.home) {
        ui.home_pulse = ui.frame;                /* (v1.11) HOME tapped on HOME: the system pulses */
        ui.bay_wave = ui.frame | 1u;             /* (FASE 2/8) and the bay's wave answers the TAP, nothing else */
        ui.home_view = (uint8_t)((ui.home_view + 1u) % HV_COUNT);
        ui.home_viz = ui.home_view == HV_VIZ;
    } else {
        ui.home = 1;
        ui.home_view = HV_HOME;
        ui.home_viz = 0;
        ui.bay_wave = ui.frame | 1u;             /* (FASE 2/8) arriving on HOME: the bay shows itself once, the
                                                  * same gesture a tap makes -- never a knob's */
    }
    ui.plk_src = 0;                              /* (parameter locks: HOME's four) */
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n || t->step[i].hit)
            return 0;
    return 1;
}

/* Loads. A sound load (a factory or user preset, an engine jump, TOOLS INIT, the editor's PRESET / G_ENGSEL /
 * UP_LOAD) changes the sound only; a pattern load (SEQ > PATTERNS, a clear) changes the steps and the pattern
 * parameters only. A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c
 * motion_sound_loaded); a pattern load drops it all (the steps it was on are gone).
 * TONIC: no undo. Felucca's one-step undo (SAVE held) and the layers' OCT- put back are gone; the song layer's
 * RECALL (docs/TONIC-SONG-PLAN.md) brings a section back as it was stored instead. */
enum { LOAD_SOUND = 1, LOAD_PAT = 2 };
static uint8_t load_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts */
static uint32_t pat_sig[NTRK];   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last[NTRK];   /* that pattern's list index + 1, 0 = none */
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }

/* load_begin: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY OFF while the
 * sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & LOAD_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

static void load_begin(track_t *t, uint32_t what)
{
    if (load_depth++)
        return;
    /* (2.38.0) no copy of the sound here any more: voice.c keeps it by track (track_t.pc_old, track_render) and the
     * fade of what sounds renders with it, wherever the change came from (0.6.13's xf_snap held one track's, and
     * read it here with the IRQ on) */
    motion_restore(t);
    load_motion_hold(t, what);
}

/* (FASE 4) A/B OF THE SOUND, the one slot both sides of a swap pass through. (FASE 6/9) The manual park --
 * EDIT held on HOME to park the sound and tapped to swap it -- is gone: EDIT is a SET layer (ui_layer.c), so
 * pressing it on any page, HOME included, opens its map in that same frame and ui.layer is already set when
 * the block that parked looked at it; the guard made the block unreachable, and the park was never a way in
 * (measured by test_home_edit_is_the_layer, ui_test.c). What is left is one primitive, ab_swap: the two sides
 * change places, only the sound (its values, the matrix and an FM6 patch) travels, and the audio ISR sees one
 * sound or the other, never half of each (motion_guard). PRESET COMPARE (pc_compare) is its only caller, and
 * EDIT's A3 is the key: both sides always exist, so nothing can be lost. One slot: P_COUNT int16 + the matrix. */
typedef struct { int16_t p[P_COUNT]; int16_t mx[4][3]; uint8_t patch[sizeof fm6_patch[0]];
                 uint8_t engine, preset; } ab_snd_t;
static ab_snd_t ab_snd;

/* (1.3.2) THE FX SCENE, one per track: the four sends of the FX page and DIST's type, saved and called with that page's
 * two free keys -- OCT+ stores the strip, OCT- calls it back (ui_input.c: the knobs are the sends, PRESETS the sound,
 * SELECT the pages, the buttons their sections and layers). Four slots a track are kept and the page uses the
 * first: the picker for the other three does not exist yet, so no key claims one. Every value is kept + 1 and a slot's first byte reads 0 until something is stored: the
 * array starts zeroed, so a call back never writes values it was never given */
#define FX_SCN_N 4u
#define FX_SCN_V 5u
static int8_t fx_scn[NTRK][FX_SCN_N][FX_SCN_V];
static int fx_scn_used(uint32_t tr, uint32_t sl)
{
    return fx_scn[tr][sl][0] > 0;
}
static void fx_scn_store(const track_t *t, uint32_t tr, uint32_t sl)
{
    int8_t *v = fx_scn[tr][sl];
    v[0] = (int8_t)(clamp(t->p[P_DIST], 0, 127) + 1);      /* (+ 1: 0 is the slot nothing was stored into) */
    v[1] = (int8_t)clamp(t->p[P_CHOR], 0, 127);
    v[2] = (int8_t)clamp(t->p[P_DLY], 0, 127);
    v[3] = (int8_t)clamp(t->p[P_REV], 0, 127);
    v[4] = (int8_t)clamp(t->p[P_DTYPE], TP[P_DTYPE].min, TP[P_DTYPE].max);   /* (N_DTYPE is the names, not a count) */
}
static void fx_scn_recall(track_t *t, uint32_t tr, uint32_t sl)      /* the music before it: undo_mark (the caller) */
{
    const int8_t *v = fx_scn[tr][sl];
    if (v[0] <= 0)
        return;
    t->p[P_DIST] = (int16_t)(v[0] - 1);
    t->p[P_CHOR] = v[1];
    t->p[P_DLY] = v[2];
    t->p[P_REV] = v[3];
    t->p[P_DTYPE] = v[4];
}

static void ab_swap(track_t *t)                      /* the two sides change places */
{
    ab_snd_t s;
    uint32_t f = motion_guard();
    memcpy(s.p, t->p, sizeof s.p);
    memcpy(s.mx, t->mx, sizeof s.mx);
    memcpy(s.patch, fm6_patch[snd_trk(t)], sizeof s.patch);
    s.engine = t->eng_req;
    s.preset = t->preset;
    memcpy(t->p, ab_snd.p, sizeof t->p);
    memcpy(t->mx, ab_snd.mx, sizeof t->mx);
    fm6_set_patch(snd_trk(t), ab_snd.patch);         /* (FASE 4/9) the patch travels with the sound */
    fm6_adopt(snd_trk(t));
    t->eng_req = ab_snd.engine;                      /* (as it was stored: the engine the UI asked for) */
    t->preset = ab_snd.preset;
    t->user = 0;                                     /* (the sound is not anyone's slot any more: A/B made it) */
    ab_snd = s;
    motion_unguard(f);
    motion_rebase(t);
    ui.force = 1;
}

/* (FASE 4/9) PRESET COMPARE. The other half of A/B, and the one that needs no preparing: the reference is
 * taken by itself every time a sound becomes the track's own -- a preset loaded, a user preset saved, a
 * project or a section recalled, an UNDO (snd_clean, core.h) -- so from the first knob turn there is a
 * real "as the preset says" to hear against the edit. One tap puts the preset in the track and the edit in
 * the A/B slot, the next puts the edit back: both sides always exist (one in the track, one in the slot),
 * so nothing can be lost, and the swap is ab_swap's -- the audio ISR never sees half a sound. The patch
 * travels with it (an FM6 sound is its patch as much as its values), the engine and its preset number too.
 * Nothing is written anywhere: no preset is duplicated, no format changes, and the steps, the motion and
 * everything else of the track stay put. While the preset side is on show it can be edited like any sound
 * (it is the sound); the indicator says which side is sounding and the tap always swaps the two. */
static ab_snd_t pc_orig __attribute__((section(".lowbuf")));   /* (0.6.78: app.ld LOWBUF) the sound the last
                                                      * load / save left: ~600 B no ISR ever reads */
static uint8_t pc_ok;                                /* there is a reference */
static uint8_t pc_trk;                               /* the track it belongs to */
static uint8_t pc_on;                                /* the track is holding the preset side */

/* (core.h, snd_clean) the sound as the load or the save left it: the side the first tap comes back to */
static __attribute__((noinline)) void pc_arm(track_t *t)
{
    memcpy(pc_orig.p, t->p, sizeof pc_orig.p);
    memcpy(pc_orig.mx, t->mx, sizeof pc_orig.mx);
    memcpy(pc_orig.patch, fm6_patch[snd_trk(t)], sizeof pc_orig.patch);
    pc_orig.engine = t->eng_req;
    pc_orig.preset = t->preset;
    pc_trk = (uint8_t)snd_trk(t);
    pc_ok = 1;
    pc_on = 0;
}
/* which side of the preset the track is holding: 0 none (no reference, or nothing edited yet), 1 the preset
 * as it was loaded, 2 the edit */
static __attribute__((noinline)) uint32_t pc_side(const track_t *t)
{
    if (!pc_ok || pc_trk != snd_trk(t))
        return 0;
    if (pc_on)
        return 1;
    return snd_edited(t) ? 2u : 0u;
}
/* the tap: preset <-> edit. 0 done (ui.force set), 1 nothing to compare */
static __attribute__((noinline)) int pc_compare(track_t *t)
{
    if (!pc_ok || pc_trk != snd_trk(t))
        return 1;
    if (!pc_on && !snd_edited(t))                    /* it already is the preset: nothing to hear */
        return 1;
    if (!pc_on)
        ab_snd = pc_orig;                            /* the other side is the preset; ab_swap parks the edit */
    ab_swap(t);
    pc_on = (uint8_t)!pc_on;
    ui_message(pc_on ? "PRESET (A)" : "EDIT (B)");
    return 0;
}

static void load_end(track_t *t)
{
    if (--load_depth)
        return;
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        uint8_t sound = load_mo;
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        if ((sound & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
        motion_rebase(t);
        snd_clean(t);                             /* (1.2.6) a loaded sound is the starting point again */
        return;
    }
    motion_rebase(t);
}

static int param_kept(uint32_t i);

/* a 16-step pattern (PATTERNS[] format, user presets too) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &t->step[i];
        uint8_t n = i < 16u ? note[i] : 0, fl = i < 16u ? flags[i] : 0;
        s->note[0] = n;
        s->n = n ? 1 : 0;
        s->time = (fl & 4u) ? ST_TIE : n ? ST_NOTE : ST_REST;
        s->flags = (uint8_t)((n ? (fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0u) |
                             (s->flags & SF_DUR));   /* (FASE 4: a recorded length survives a pattern load) */
        s->vel = n ? 96 : 0;
        s->hit = s->acc = 0;
        s->probability = 0;
        if (drum_track(t))                           /* a DRUM track: the lanes' notes as its grid */
            step_to_grid(s);
    }
    t->p[P_SLEN] = 16;
}

/* a 16-step drum grid (user presets of version 3: lane hits, their accents) into steps 1..16, the rest empty,
 * LEN 16 */
static void load_grid16(track_t *t, const uint8_t *hit, const uint8_t *acc)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &t->step[i];
        step_clear(s);
        if (i < 16u && hit[i]) {
            s->time = ST_NOTE;
            s->hit = hit[i];
            s->acc = acc[i] & hit[i];
        }
    }
    t->p[P_SLEN] = 16;
}

static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    latch_drop_req |= (uint8_t)(1u << trk_index(t));    /* (0.6.28) its held / latched / repeated notes end too */
    if (!chain_busy() && (live.req >= 0 || chain.armed_bar)) {   /* (a section jump or quick chain waiting for the bar */
        live.req = -1;                                  /* would bring the steps back: called off) */
        chain.armed_bar = 0;
    }
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* SEQ > PATTERNS: the factory patterns (PATTERNS[], "01".."13"), then the used user presets that hold
 * one ("U07"): list index n. Loading one replaces the track's steps 1..16 (the rest cleared) and LEN;
 * a user preset's pattern brings its stored LEN (at most 16), DIV, SWING and GATE too. The notes are
 * loaded as they are: the patterns are written for the register of their kind of sound, DRUM and
 * SLICE patterns are drum and slice numbers, and SCL TRANS / OCT transpose what plays */
static uint32_t pat_count(void) { return NPATTERNS + up_pat_count(); }

static void pat_label(uint32_t n, char *tag, char *name)   /* tag: 4 bytes ("01", "U07"), name: 13 */
{
    if (n < NPATTERNS) {
        tag[0] = (char)('0' + (n + 1u) / 10u);
        tag[1] = (char)('0' + (n + 1u) % 10u);
        tag[2] = 0;
        str_cpy(name, PATTERNS[n].name, 13);
    } else {
        uint32_t k = up_pat_nth(n - NPATTERNS);
        up_slot_label(tag, k);
        up_name(k, name);
    }
}

static void pat_load(track_t *t, uint32_t n)
{
    load_begin(t, LOAD_PAT);
    if (n < NPATTERNS)
        load_pat16(t, PATTERNS[n].note, PATTERNS[n].flags);
    else
        up_pat_load(t, up_pat_nth(n - NPATTERNS));
    pat_sig[trk_index(t)] = steps_sig(t);
    pat_last[trk_index(t)] = (uint8_t)(n + 1u);
    load_end(t);
    ui.force = 1;
}

/* a pattern load would throw away steps of the user's (recorded, edited, from a project): ask first */
static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig[trk_index(t)];
}

static uint32_t pat_pick(void)                   /* ui.ppick inside the list (user presets may be gone) */
{
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
}

/* SEQ > PATTERNS LOAD: pattern n into track t, "LOADED 03 MELODY" */
static void pat_load_ui(track_t *t, uint32_t n)
{
    char tag[4], nm[13], b[20];
    pat_label(n, tag, nm);
    pat_load(t, n);
    str_cpy(b, tag, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cat(b, sizeof b, nm);
    ui_say("LOADED ", b);
}

/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the TRACKS faders), the arpeggiator (ARP, ARP 2),
 * the scale and key map (SCL), the pattern parameters (LEN, DIV, SWING, GATE) and the SLICER insert,
 * which chops whatever the track plays in time with its sequencer */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_SOFS || i == P_POFS ||
           (!FELUCCA_FM4 && (i == P_HVEL || i == P_HTIM || i == P_HGAT || i == P_HRQ));   /* (0.6.87) HUMAN: the sequencer's, a sound
                                                         * keeps it (FELUCCA_FM4: DIGITAL's OP SUS / LEVEL there) */
}

/* a retired preset kept as an alias (SAMPLE's, gone with it in JIANT): none now. -> the preset k stands for */
static uint32_t preset_orig(const engine_t *e, uint32_t k) { (void)e; return k; }
/* the presets of engine e that browsing shows before preset k (k = npresets: all of them) */
/* (0.5.1) browsing order: LOFI's BYTE presets, then FLOAT's (appended in 0.5.1: the stored numbers stay), then the
 * rest; every other engine in its own order. preset_nth: the preset shown n-th */
static const uint8_t LOFI_ORDER[29] = {0, 1, 2, 8, 9, 10, 11, 12, 13, 28, 3, 4, 27, 5, 26, 6, 25, 7, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24};   /* (6.0) the remaster: POCKET CONSOLE, CASIO DREAM, BRASS BUG and CIUDAD DE PLAYA beside their family */
_Static_assert(sizeof LOFI_ORDER == NELEM(LOFI_PRESETS), "LOFI's browsing order: every preset once");
/* (FASE 2) the browsing position of table index k: the legacy aliases are not in the list, so they are not
 * counted before it (DRUM's ids 10/11 sat in the middle and pushed every kit after them one row down) */
static uint32_t preset_rank(const engine_t *e, uint32_t k)
{
    uint32_t i;
    if (e == &ENG_LOFI)
        for (i = 0; i < sizeof LOFI_ORDER; i++)
            if (LOFI_ORDER[i] == k)
                return i;                            /* (LOFI has no legacy entry: its order IS the list) */
    return eng_preset_rank(e, k);                    /* (and the legacy aliases are not in the list) */
}
static uint32_t preset_nth(const engine_t *e, uint32_t n)
{
    if (e == &ENG_LOFI && n < sizeof LOFI_ORDER)
        return LOFI_ORDER[n];
    return eng_preset_nth(e, n);                      /* (the n-th sound the list shows, in the table's order) */
}
#define preset_shown(e) (engine_library(ENGINES[e]))

#if !FELUCCA_FM4
/* DIGITAL (engine 1, retired): t's sound = p, values as DIGITAL has them, converted to FM6 with a patch of its own
 * (fm4_convert.c). Every path that brings a DIGITAL sound into a track ends here: a track never keeps engine 1 */
static void fm4_apply(track_t *t, int16_t *p)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t pr = fm4_convert(p, v), tr = trk_index(t), f;
    fm6_set_patch(tr, v);
    f = motion_guard();                               /* the audio ISR sees the old sound or the new one */
    memcpy(t->p, p, sizeof t->p);
    t->eng_req = ENGI_FM6;
    t->preset = (uint8_t)pr;
    motion_unguard(f);
    fm6_adopt(tr);                                    /* SLOT OWN: the converted patch is the track's own */
}
static void fm4_track(track_t *t)                     /* t holds a DIGITAL sound (engine 1): convert it */
{
    int16_t p[P_COUNT];
    memcpy(p, t->p, sizeof p);
    fm4_apply(t, p);
}
/* DIGITAL preset k (a stored preset number of engine 1: the editor's PRESET, SET G_ENGSEL, an old project's
 * power-on sound): its sound as a preset load sets it, converted. The sound only (not the steps, not param_kept) */
static void fm4_load_preset(track_t *t, uint32_t k)
{
    int16_t p[P_COUNT];
    uint32_t i;
    load_begin(t, LOAD_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    memcpy(p, t->p, sizeof p);
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            p[i] = TP[i].def;
    fm4_preset_values(p, k);
    fm4_apply(t, p);
    load_end(t);
}
#endif

static void set_engine_of(track_t *t, uint32_t ei);
/* preset pi of the engine the track asked for: the sound only (not the steps, not param_kept) */
/* (1.2-GW) the presets the generator picks from (gen.c, gen_trap.c): each engine's of before 1.2 (the later ones appended after them; a
 * piece's code makes the same piece whatever came after: it never picks them). npresets where it has fewer */
static const uint8_t GEN_NPRESETS[NENGINES] = {27, 0, 12, 14, 0, 8, 0, 7, 0, 0, 1, 7, 8, 0};
static uint32_t gen_npresets(uint32_t e)
{
    uint32_t n = ENGINES[e % NENGINES]->npresets;
    return GEN_NPRESETS[e % NENGINES] && GEN_NPRESETS[e % NENGINES] < n ? GEN_NPRESETS[e % NENGINES] : n;
}
static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    preset_t rec;                                     /* (3.3.3) this sound's record, decoded below */
    const preset_t *pr = &rec;
    dbg_evt(DBG_EV_PRESET);                          /* (FASE ADICIONAL 3) a breadcrumb for a fault: what was asked */
    uint32_t i;
#if !FELUCCA_FM4
    if (t->eng_req % NENGINES == ENGI_DIGITAL) {
        fm4_load_preset(t, pi);
        return;
    }
#endif
    if (t->eng_req % NENGINES == ENGI_SAMPLE && pi == SMP_SET_PERC) {   /* SAMPLE preset 4 was PERC (retired, a stored */
        set_engine_of(t, ENGI_DRUM);                  /* number: the editor's PRESET, a favourite): DRUM's kit */
        return;                                       /* (core.h drum_from_perc) */
    }
    if (eng_gone(t->eng_req % NENGINES)) {            /* PHYS SAMPLE GRAIN SLICE (retired, core.h): ANALOG's first */
        set_engine_of(t, ENGI_PHYS_TO);
        return;
    }
    load_begin(t, LOAD_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    /* (v1.12) a new sound starts clean: the punch-in latches and macros, the buses' short state and the
     * reverb/chorus lines are the old preset's, not this one's (delay: see fx_preset_flush) */
    /* (3.3.3) THE SOUND'S RECORD, DECODED BEFORE THE INTERRUPT CLOSES. It used to be a pointer into a .bss
     * library; now preset_take() walks the engine's pack entry, which is flash reads and bit shifts -- work that
     * has no business inside the IRQ-off block below. Everything that reads the record reads `pr`. */
    preset_take(&rec, e, (uint32_t)pi);
    pr = &rec;
    {   fm1_irq_off();
    /* (FASE 2, issue #106) THE BUSES ARE EVERY TRACK'S. Flushing them for a track with nothing sounding cut
         * whatever another part still had ringing in the delay and the reverb -- the report's "the audio cuts when I
         * change preset, even when that preset is not making any sound". A silent track has nothing of its own in
         * the lines, so their tails are left alone. */
        uint32_t i, any = 0;
        for (i = 0; i < NVOICE; i++)
            any |= V(t, i).active;
        /* (FASE 2) AND NEITHER IS THE PERFORMANCE LAYER THIS TRACK'S. perf_reset() is global by construction:
         * it latches perf_kill (the ISR plays the FX map as empty for a block), clears the four performance
         * knobs, the MACRO layer's latch and every track's punch-in buffer. Called for a preset change on a
         * track that is not making a sound, it cut whatever the player was performing on the OTHER tracks --
         * the same report the flush above answers, one subsystem further in, and the reason a preset change
         * from GLO MIXER interrupted the music even with that preset silent. A silent track has no punch-in
         * or macro state of its own to clear, so the layer is left alone; a sounding one still gets the clean
         * start the comment on apply_preset_to promises. */
        if (any) {
            perf_reset();
            fx_preset_flush();
        }
        /* (FASE ADICIONAL 3) AND THE ONE TAIL THAT IS NOT A PERFORMANCE. The delay's 128 KB line is not cleared by
         * fx_preset_flush (it would cost more than a block), so a loop that had run away -- the FEEDBK region that
         * used to come back louder than it left -- kept its tone through every preset change, on every track, until
         * power-off. Out here, outside the `any` test, a change on a silent track clears that line too, but only when
         * the loop is actually ringing: an ordinary echo tail still belongs to whoever is playing (issue #106). */
        fx_dly_flush_if_ringing();
    }
    fm1_irq_on();
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets) {
        load_end(t);
        return;
    }
    /* (FASE 2, issue #106) ONE SOUND, ONE BLOCK. The parameters below are read by the audio ISR every control
     * block; written with the IRQ open, the ISR could see the new envelope with the old filter, or a new
     * P_VOICE, for one block -- a click on the very edge of the sound change. The section is assignments only:
     * no flash read, no allocation, nothing that waits. */
    fm1_irq_off();
    /* (QG-1 1.5) THE MATRIX'S SLOTS 5..8 ARE THE SOUND'S TOO. They live in t->mx and not in p[] (core.h, mod.c:
     * the parameter ids ran out at 125), so the p[] loop below never reached them: a factory preset inherited the
     * previous sound's modulation on four of the eight slots and kept playing it. A project and a user preset
     * already store the twelve words (project.c's 'M''X', up_mx_get); a factory preset has none, and zero is
     * MS_OFF for every slot. Reset here, inside the same block, so the ISR sees the whole sound at once. */
    memset(t->mx, 0, sizeof t->mx);
    pi = preset_orig(e, pi % e->npresets);
    t->preset = (uint8_t)pi;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i))                           /* sounds the same after any edit */
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
    {   /* the sends */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        for (i = 0; i < 4u; i++)
            t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
        for (i = 0; i < NELEM(pr->x); i++)             /* (1.2-GW) its extra values: the LFO, the matrix, VOICE .. */
            if (pr->x[i].id && pr->x[i].id - 1u < P_E0 && !param_kept(pr->x[i].id - 1u))
                t->p[pr->x[i].id - 1u] = (int16_t)clamp(pr->x[i].v, TP[pr->x[i].id - 1u].min, TP[pr->x[i].id - 1u].max);
    }
    /* (QG-1 1.5) the edit values are in; the PATCH is published after the IRQ comes back. fm6_track_loaded reads
     * a bank slot through the SPI flash (fm6_vbank.c fvb_read -> st_read), and this used to run inside the
     * block above: a preset whose SLOT is a sent bank voice asked the flash for 8 bytes with the audio interrupt
     * off, which is the one thing app.ld's .ram_text exists to avoid. fm6_set_patch publishes through the ring
     * (RING_PUBLISH), so the ISR keeps the old patch for a block instead of a half-written one. */
    /* (v1.12) THE SOUND'S OWN LEVEL. Until now a preset left P_LEVEL as the track had it, so the same
     * fader gave -11 dBFS on SCREAM LEAD and -38.6 on STATIC HAZE: changing sound jumped by up to
     * 27.6 dB, which is what "the presets are not levelled" meant. The value comes from a measured
     * render of the preset itself (tools/gen_preset_levels.py writes preset_level.c), so it is a
     * property of the sound and not a taste. The user's fader still moves the track from there. */
    t->p[P_LEVEL] = (int16_t)preset_level_of(t->eng_req % NENGINES, pi);
    fm1_irq_on();                                     /* (FASE 2) the whole sound, at once */
    fm6_track_loaded(t);                              /* FM6: the preset's patch (its SLOT), the flash read here */
#if FELUCCA_ANNOUNCE
    {   /* (FASE 3, #105) the sound that was loaded, in words: "ANALOG BRASS" */
        char nb[40];
        str_cpy(nb, e->name, sizeof nb);
        str_cat(nb, sizeof nb, " ");
        str_cat(nb, sizeof nb, PRN_OFS(e, pi));
        ann_say(nb, 0, ANN_NOW);
    }
#endif
    load_end(t);
}

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e;
    uint32_t i;
    dbg_evt(DBG_EV_ENGINE);
    if (eng_gone(ei % NENGINES))                     /* PHYS SAMPLE GRAIN SLICE (retired, core.h): ANALOG */
        ei = ENGI_PHYS_TO;
    e = ENGINES[ei % NENGINES];
#if !FELUCCA_FM4
    if (ei % NENGINES == ENGI_DIGITAL) {             /* DIGITAL (retired): its first preset, as FM6 */
        fm4_load_preset(t, 0);
        return;
    }
#endif
    load_begin(t, LOAD_SOUND);
    fm1_irq_off();
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0);
    fm1_irq_on();
    load_end(t);
}

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }
/* (0.6.46) INIT SOUND, NEW PROJECT, (0.6.49) the power-on: the engine's own defaults (its EDIT values as the engine
 * declares them, not its first preset's colour; the envelope, VOICE and the filter envelope as a new track has them),
 * dry (no DIST CHOR DLY REV send: the effects are the player's to add), on FM6 the init voice */
static void init_sound_of(track_t *t, uint32_t ei)
{
    static const uint8_t ENVP[6] = {P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT, P_VOICE};
    const engine_t *e;
    uint32_t i;
    load_begin(t, LOAD_SOUND);
    set_engine_of(t, ei);
    e = ENGINES[t->eng_req % NENGINES];
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    for (i = 0; i < 6u; i++)
        t->p[ENVP[i]] = TP[ENVP[i]].def;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = 0;
    fm6_init_voice(t);
    load_end(t);
}

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
static void select_engine(uint32_t e)
{
    set_engine(e);
    ui_say("ENGINE ", ENGINES[eng_idx(TSEL->eng_req)]->name);   /* (FASE 2, 2026-12-20) as the rest of the tree */
    ui.force = 1;                                      /* (v1.11) the cards' labels are the engine's: those, whole */
}

/* the presets of every engine (in ENGINE_ORDER), then the used user presets, as one list (the PRESETS knob and the
 * PRESETS page browse it) */
static uint32_t preset_all_pos(uint32_t *total)          /* list index of the selected track's preset */
{
    uint32_t n = 0, cur = 0, e, r;
    for (r = 0; r < NENG_SHOWN; r++) {                  /* (engines.c ENGINE_ORDER) */
        const engine_t *en = ENGINES[e = eng_vis(r)];
        if (e == TSEL->eng_req)
            cur = n + preset_rank(en, preset_orig(en, TSEL->preset % (en->npresets ? en->npresets : 1u)));
        n += preset_shown(e);
    }
    if (user_of(TSEL) < UP_SLOTS)
        cur = n + up_rank(user_of(TSEL));
    *total = n + up_count();
    return cur;
}

/* list index n (< total) -> engine, *k its preset; NENGINES = user preset, *k its slot */
static uint32_t preset_all_at(uint32_t n, uint32_t *k)
{
    uint32_t e = 0, i, r;
    for (r = 0; r < NENG_SHOWN && n >= preset_shown(eng_vis(r)); r++)
        n -= preset_shown(eng_vis(r));
    if (r == NENG_SHOWN) {
        *k = up_nth(n);
        return NENGINES;
    }
    e = eng_vis(r);
    (void)i;
    *k = preset_nth(ENGINES[e], n);                     /* the n-th shown preset */
    return e;
}

/* (FASE 2) the browser's category: SELECT on the PRESETS page steps it (0 = ALL, then PCAT_NAME), PRESETS walks
 * the sounds inside it. Session state, like the favourites filter: it is not saved in a project */
static uint32_t pcat;
static uint32_t preset_pos(uint32_t *total);
static void preset_go(uint32_t n);
static void preset_cat_turn(int32_t d)
{
    uint32_t total, cur;
    pcat = (uint32_t)(((int32_t)pcat + (d > 0 ? 1 : -1) + (int32_t)PCAT_N) % (int32_t)PCAT_N);
    ui_say("CATEGORY ", PCAT_NAME[pcat]);
    ui.force = 1;
    /* (MINI FASE FX 2026-12-11) THE CARD NO LONGER FALLS TO "--". The owner's "al mover con select desaparece el
     * preset seleccionado y queda el cuadro del knob 1 en '--'". preset_pos answers the list's length when the
     * loaded sound is not in the new category, and the card draws that as "--". The list is not empty, so the
     * first sound of the category is loaded: the card, the sound and the list stay in step, and the count the
     * card shows is the count of what PRESETS will walk. */
    cur = preset_pos(&total);
    if (total && cur >= total)
        preset_go(0);
}
/* the browser's filters, composed: the favourites (KNOB 4) and the category (SELECT). A user preset has no
 * factory category -- the rules read a factory name -- so it is listed under ALL */
static int preset_pass(uint32_t e, uint32_t k)
{
    if (favorites.filter && !favorite_has(e, k))
        return 0;
    if (!pcat)
        return 1;
    return e != NENGINES && pcat_of(e, k) == pcat;
}
#define PRESET_FILTERED (favorites.filter || pcat)
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t all, current = preset_all_pos(&all), n = 0, pos = 0xFFFFFFFFu;
    if (!PRESET_FILTERED) { *total = all; return current; }
    for (uint32_t i = 0; i < all; i++) {
        uint32_t k, e = preset_all_at(i, &k);
        if (!preset_pass(e, k)) continue;
        if (i == current) pos = n;
        n++;
    }
    *total = n;
    return pos == 0xFFFFFFFFu ? n : pos; /* current sound need not be a favorite */
}
static uint32_t preset_at(uint32_t n, uint32_t *k)
{
    uint32_t all;
    if (!PRESET_FILTERED) return preset_all_at(n, k);
    preset_all_pos(&all);
    for (uint32_t i = 0; i < all; i++) {
        uint32_t e = preset_all_at(i, k);
        if (preset_pass(e, *k) && !n--) return e;
    }
    *k = UP_SLOTS;
    return NENGINES;
}
static int preset_favorite(void)
{
    uint32_t k = user_of(TSEL);
    return favorite_has(k < UP_SLOTS ? NENGINES : TSEL->eng_req,
                                        k < UP_SLOTS ? k : TSEL->preset);
}
static void preset_mark(int on)
{
    uint32_t k = user_of(TSEL);
    if (favorite_set(k < UP_SLOTS ? NENGINES : TSEL->eng_req, k < UP_SLOTS ? k : TSEL->preset, on)) {
        ui.force = 1;
        settings_save();
    }
}

/* the pattern the selected track's sound suggests: its index in the SEQ > PATTERNS list, or -1. A factory
 * preset's PAT(n); a user preset that holds a pattern: that one ("U07") */
static int32_t preset_pat_hint(void)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t u = user_of(TSEL);
    preset_t take;
    if (u < UP_SLOTS)
        return up_has_pat(u) ? (int32_t)(NPATTERNS + up_pat_rank(u)) : -1;
    if (!e->npresets)
        return -1;
    take.pat = 0;                                       /* (3.3.3) the record is decoded into a local now */
    preset_take(&take, e, (uint32_t)(TSEL->preset % e->npresets));
    u = take.pat;
    return u && u <= NPATTERNS ? (int32_t)u - 1 : -1;
}

static void preset_hinted(void)                     /* after a sound load: SEQ > PATTERNS starts at the suggested pattern */
{
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    /* (v1.11) A SOUND IS TWO BANDS, NOT THE WHOLE FRAME. ui.force = 1 here repainted the header, the cards, the graph
     * and the footer on EVERY step of the preset knob: one step wrote 62 096 px to change 14 161, and the header and
     * the footer did not change at all. What a load can leave stale is the header (the engine's name) and the graph
     * (the sound: its name, its parameters, the list, the pop-up over it). Those two are invalidated by signature;
     * the frame is not forced, so the cards and the footer keep their own stamps. select_engine() still forces the
     * whole frame when the load crosses into another engine, which is the one case the cards' labels change. */
    ui.head_sig = 0;
    ui.graph_sig = 0;
    ui.force = 1;          /* (v1.11) measured: without it the cards and the footer keep 103 rows stale on PRESETS */
}

static void preset_go(uint32_t n)                    /* load list index n into the selected track (the sound only) */
{
    uint32_t k, e = preset_at(n, &k);
    if (e == NENGINES) {
        up_load(k);
    } else {
        if (e != TSEL->eng_req)
            select_engine(e);
        apply_preset(k);
    }
    preset_hinted();
}

/* (JIANT 0.6.72) PROGRAM CHANGE (midi_control.c midi_pc_req): the list's n-th sound into the track whose channel it
 * came on, the selection kept; out of the list's range, nothing. Every frame (ui_input) */
static void midi_pc_poll(void)
{
    uint32_t i, sel = song.sel;
    if (midi_song_req) {                               /* (0.6.80) channel 16: 0..3 a section, 16..23 a project */
        uint32_t n = midi_song_req - 1u;
        midi_song_req = 0;
        if (n < 4u)
            (void)section_jump(n);
        else if (n >= 16u && n < 16u + NSONG)
            (void)song_select(n - 16u);
    }
    for (i = 0; i < NTRK; i++)
        if (midi_pc_req[i]) {
            uint32_t n = midi_pc_req[i] - 1u, all, k, e;
            midi_pc_req[i] = 0;
            song.sel = (uint8_t)i;
            preset_all_pos(&all);
            if (n < all) {
                e = preset_all_at(n, &k);
                if (e == NENGINES) {
                    up_load(k);
                } else {
                    if (e != TSEL->eng_req)
                        set_engine(e);
                    apply_preset(k);
                }
                ui.force = 1;
            }
            song.sel = (uint8_t)sel;
        }
}

/* the EDIT layer's KNOB 2 (ui_layer.c): the selected track's engine only: its factory presets, then the used user presets
 * made with it (slot order). List index of the current sound; *total the length */
static uint32_t eng_list_pos(uint32_t *total)
{
    const engine_t *en = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t e = TSEL->eng_req % NENGINES, np = preset_shown(e), u = user_of(TSEL), k, n = 0;
    uint32_t cur = np ? preset_rank(en, preset_orig(en, TSEL->preset % en->npresets)) : 0u;   /* (#124: the aliases
                                        * skipped, as on PRESETS: SAMPLE 1 loads as 0, so counting it stuck KNOB 2) */
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && up_engine(k) == e) {
            if (k == u)
                cur = np + n;
            n++;
        }
    *total = np + n;
    return cur;
}

static void preset_step(int32_t direction)
{
    uint32_t total, cur = preset_pos(&total);
    if (!total) { ui_message(pcat && favorites.filter ? "NO FAVORITES HERE" : pcat ? "NO SOUNDS IN IT" : "NO FAVORITES"); return; }
    preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
              (cur + (direction > 0 ? 1u : total - 1u)) % total);
}

/* Seven display rows. Favorites use a bounded window, not a repeating carousel.
 * Return total for an empty row; a non-favorite current sound shows the start. */
static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    uint32_t first, last;
    if (!total || row >= 7u) return total;
    if (!favorites.filter)
        return (cur + total * 4u + row - 3u) % total;
    first = cur < total && cur > 3u ? cur - 3u : 0u;
    last = total > 7u ? total - 7u : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

/* (JIANT 0.4) the MACRO layer latched: LFO held opens it, let go it stays (M1..M4 on KNOB 1..4, SELECT the dice, its
 * cards drawn by ui_draw over any page, no layer open: the keys stay notes) until LFO is pressed again (ui_layer.c) */
static uint8_t mac_latch;
/* HOME: what KNOB k edits: the engine's four main parameters -- except KNOB 1, which is the track's filter
 * CUTOFF. (7.2) HOME's bay is that filter's response, and it was drawn from a cutoff no knob of HOME could
 * reach (the engine's first parameter is WAVE, CHIP, ALG...), so the curve was moved only by the track's
 * free-running LFO. KNOB 1 is the cutoff now: the card, the curve, the node and the cyan depth span are one
 * parameter, and nothing else moves them. The engine's own first parameter keeps its EDIT page. */
static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    uint32_t id;
    if (!k) {
        id = (TSEL->eng_req % NENGINES) == ENGI_ANALOG ? P_E4 : P_FCUT;
    } else {
        id = ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    }
    *vp = &TSEL->p[id];
    return track_desc(TSEL, id);
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    song.sel = (uint8_t)i;
    ui.entry_open = 0;
    ui.hot_t = 0;
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
    ui.sel_only = 1;                                 /* (v1.5.5) only the selection moved: the header's cushion, the
                                                      * two columns whose accent swaps and the cards' own values
                                                      * carry their signatures. The frame fill and the strip's
                                                      * lcd_fill were paid for nothing (measured: ui_render
                                                      * --regions, case C) */
    page_flash();                                    /* (0.6.51) the track's number and engine shown big */
}

/* Predictable hardware response (#23): each decoded detent is one value step; a fast turn keeps its full signed
 * detent count. KNOB ACCEL (#52; JIANT: ON by default, MENU > KNOB ACCEL OFF turns it off) multiplies a fast turn of a
 * wide value (range > 16, not a list of names; the FX and GLO layers' knobs too, #126): the faster the turn the
 * wider the sweep, a slow turn is fine tuning, one step per detent. The main loop reads the knobs many times a frame
 * (main.c), so a read holds one detent as a rule: the speed is the time per detent, ACC_RATE / ms -> 40 ms x2,
 * 27 ms x3, 20 ms x4, 10 ms x8, 5 ms x16; capped by the range: x2 up to 32, x4 up to 64, x8 up to 100, x16 above (a
 * flick across 0..127 in a dozen detents). Only the longer of this read's and the previous read's time counts, and
 * only while the turn goes on (both under ACC_GAP ms) in one direction: a slow turn, the first two detents of a turn,
 * a single quick detent (a bounce) and a reversal are one step per detent, and the sign is always the detents'.
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 its ms per detent (127 slow) */
#define ACC_GAP 60u
#define ACC_RATE 80u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if ((ui_prefs & PREF_ACCEL_OFF) || range <= 16 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP)
        i = 127u;                                       /* a new turn, or reversed */
    else if (pi < ACC_GAP) {
        m = ACC_RATE / (i > pi ? i : pi ? pi : 1u);
        a = range > 100 ? 16u : range > 64 ? 8u : range > 32 ? 4u : 2u;   /* (the cap) */
        m = m < 1u ? 1u : m > a ? a : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}

#if FELUCCA_ANNOUNCE
/* (FASE 3, issue #105) WHAT THE SCREEN SAYS, SAID. Four things: the screen when it changes (HOME's five, MENU, a
 * confirm, or the page's own title), the row of MENU as the selection moves and its value when it settles
 * (v1.5.20: menu_items.c's menu_ann_row), the value of the card a knob is turning (once it has settled, ~120 ms,
 * as the protocol wants for a knob), and every message the top bar shows (ui_say). Nothing is built while no
 * reader is listening: ann_on() is the first test in each path. What is not announced yet (the knobs of a page
 * other than HOME, a list selection, the editor's rows) is written down in docs/ACCESSIBILITY.md. */
static void menu_ann_row(char *out, uint32_t n, uint32_t row);   /* menu_items.c, included after this file */
static char ann_page_was[16];
static char ann_row_was[48];
static uint8_t ann_row_i = 0xFFu;              /* the row last said; 0xFF: none (the menu is not open) */
static uint16_t ann_pick_key = 0xFFFFu;        /* (FASE 8) the row or step a page had selected, last said */
/* (FASE 8) append s at k in b (n bytes): the length after it, always 0-terminated */
static uint32_t ann_add(char *b, uint32_t k, const char *s)
{
    for (; s && *s && k + 2u < 96u; s++)
        b[k++] = *s;
    b[k] = 0;
    return k;
}
/* (FASE 8) THE ROW A PAGE HAS SELECTED, IN WORDS, with its place in the list ("PATTERN 5 OF 40", "STEP 7 OF 16"):
 * 1 when the page keeps one. The pages that do not are simply not spoken here -- their knobs still are, by
 * ann_ui's value line, which now covers every page and not HOME alone. The row says where it is, not what it is
 * called: the pattern's own name is already said, in full, when it is LOADED ("LOADED 03 NIGHT BASS"), and a
 * second copy of pat_label here cost 96 B of a slot that had 40. */
static int ann_pick(char *b, uint16_t *key)
{
    uint32_t g = cur_page()->graph, i = 0, cnt = 0, k;
    const char *word = 0;
    char t[8];
    if (g == GR_PATS) {                         /* SEQ > PHRASES: the pattern loader's list */
        i = pat_pick();
        cnt = pat_count();
        word = "PATTERN";
    } else if (g == GR_ROLL) {                  /* SEQ > STEP: the step the cursor is on */
        i = ui.bank * 16u + ui.cursor;
        cnt = 16u;
        word = "STEP";
    }
    if (!word)
        return 0;
    *key = (uint16_t)(g * 256u + (i & 255u));
    k = ann_add(b, 0, word);
    k = ann_add(b, k, " ");
    fmt_int(t, (int32_t)(i + 1u));
    k = ann_add(b, k, t);
    k = ann_add(b, k, " OF ");
    fmt_int(t, (int32_t)cnt);
    ann_add(b, k, t);
    return 1;
}
/* (FASE 8) ONE CARD, IN WORDS: its label, its value and its unit, appended at k (sep goes before it, if
 * anything is there already). The knob line and WHERE's four-value line are the same sentence said one and four
 * times, so they are one function: the page's own numbers through page_desc, the format through param_format. */
static uint32_t ann_card(char *b, uint32_t k, const param_desc_t *d, int16_t *vp)
{
    char val[12];
    const char *unit;
    if (!d || !vp || !param_label(d) || !param_label(d)[0] || param_label(d)[0] == '-')
        return k;
    param_format(d, *vp, val, &unit);
    k = ann_add(b, k, param_label(d));
    k = ann_add(b, k, " ");
    k = ann_add(b, k, val);
    if (unit && unit[0]) {
        k = ann_add(b, k, " ");
        k = ann_add(b, k, unit);
    }
    return k;
}
static void ann_ui(void)
{
    char b[96];
    const char *nm;
    int where;
    if (!ann_on())
        return;
    ann_tick(fm1_ms);
    where = ann_where();                        /* the reader's WHERE is answered once, by both lines below */
    nm = ui.menu ? "MENU" : ui.confirm ? "CONFIRM" : !ui.home ? cur_page()->title :
         ui.home_viz ? "VISUALS" :
         ui.home_view == HV_OVERVIEW ? "OVERVIEW" : ui.home_view == HV_MIX ? "MIXER" :
         ui.home_view == HV_PERF ? "PERFORMANCE" : "HOME MAIN";
    if (where || !str_eq(ann_page_was, nm)) {
        str_cpy(ann_page_was, nm, sizeof ann_page_was);
        ann_say(nm, 0, ANN_NOW);
    }
    if (ui.menu && !ui.confirm) {               /* (v1.5.20) the row: said at once when the selection moves, its
                                                 * value once a turn has settled (the protocol's rule for a knob) */
        menu_ann_row(b, sizeof b, ui.menu_sel);
        if (where || ui.menu_sel != ann_row_i) {
            ann_row_i = (uint8_t)ui.menu_sel;
            str_cpy(ann_row_was, b, sizeof ann_row_was);
            ann_say(b, 0, ANN_NOW);
        } else if (!str_eq(ann_row_was, b)) {   /* the value moved under the same row */
            str_cpy(ann_row_was, b, sizeof ann_row_was);
            ann_later(b, ANN_NOW, 250u, fm1_ms);
        }
    } else {
        ann_row_i = 0xFFu;
        ann_row_was[0] = 0;
    }
    if (!ui.home && !ui.menu && !ui.confirm) {  /* (FASE 8) a list's row, a sequencer step: said when it moves */
        uint16_t key = 0xFFFFu;
        if (ann_pick(b, &key) && (where || key != ann_pick_key)) {
            ann_pick_key = key;
            ann_say(b, 0, ANN_NOW);
        }
    }
    /* (FASE 8) the value of the knob just turned: any page's, not HOME's alone (a page hands its own four
     * numbers through page_desc, the same call the cards and the encoders use) */
    if (ui.hot_t && !ui.menu && !ui.confirm && !(ui.home && (ui.home_viz || ui.home_view != HV_HOME))) {
        int16_t *vp = 0;
        const param_desc_t *d = ui.home ? home_param(ui.hot_col, &vp) : page_desc(cur_page(), ui.hot_col, &vp);
        if (ann_card(b, 0, d, vp))
            ann_later(b, ANN_NOW, 120u, fm1_ms);
    }
}
#else
static void ann_ui(void) {}
#endif

#include "ui_events.c"                            /* SEQ > AUTO LIST: the locks and events as a list (an action page) */
/* EDIT > SOUND / SOUND 2 (ui_dx.c, included by ui_input.c): the DRUM-X sound edited and its patch (0 A, 1 B) */
static uint8_t dx_ui_lane, dx_ui_side;
static uint32_t dx_pagen(const page_t *pg)            /* SOUND 1..3; (0.5.1) X-MOD 4; (0.6.54) SOUND 4: 8 */
{
    if (pg->title[0] == 'X')
        return 4u;
    return pg->title[5] == ' ' ? (pg->title[6] == '4' ? 8u : (uint32_t)(pg->title[6] - '0')) : 1u;
}
static void dx_knob(const page_t *pg, uint32_t k, int32_t s);
static void dx_cards(const page_t *pg);
static void dx_kit3_knob(uint32_t k, int32_t s);      /* (0.6.54) KIT 3: TONE's BP, FEEDBK */
#define DX_KIT3(pg) ((pg)->graph == GR_DXIMG && pg->title[0] == 'K')   /* (0.6.58) GR_DXIMG: KIT 3, or STEREO (IMAGE) */
static void dx_kit3_cards(void);
static uint32_t dx_sig(void);

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SEQ > PATTERNS, SAVE > USER, PROJECT, TOOLS): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */
static int go_id(uint32_t id) { return id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND; }

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (ui.home)
        return 0;
    if (pg->graph == GR_MOTION) return 8u;
    if (pg->graph == GR_SHAPE) return 16u;      /* (0.6.85) STRETCH: KNOB 1 / 2 pick (ui.act), OCT+ does it (act_do) */
    if (pg->graph == GR_EVENTS) return 16u;     /* AUTO LIST: no knob is an action; OCT+ adds / toggles (ev_oct) */
    if (pg->graph == GR_TOOLS) return 15u;
    if (pg->graph == GR_SONG)
        return 1u;                               /* PLAY / STOP (also the PLAY button) */
    if (pg->graph == GR_PATS)
        return 2u;                               /* LOAD */
    if (pg->graph == GR_USER)
        return 14u;                              /* LOAD ERASE SAVE */
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (PATTERNS has LOAD only) */
/* (0.6.85) SEQ > STRETCH's picks (ui_input.c shape_knob, act_do) */
static uint8_t shp_i = 7u, shp_r = 0u;                  /* STRETCH: /8 .. /2 (0..6), x2 .. x8 (7..13); REPEAT: x2 .. x8, TO 64 */
static int32_t shp_k(void) { return shp_i < 7u ? -(int32_t)(8u - shp_i) : (int32_t)shp_i - 5; }
static uint32_t shp_len(void)                           /* the LEN the picked action would give */
{
    uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP), k;
    if (ui.act == 1u) {
        int32_t m = shp_k();
        return m > 0 ? (len * (uint32_t)m > NSTEP ? NSTEP : len * (uint32_t)m) : (len + (uint32_t)-m - 1u) / (uint32_t)-m;
    }
    if (ui.act == 2u) {
        k = shp_r < 7u ? shp_r + 2u : 0u;
        len = k ? len * k : (NSTEP / len) * len;
        return len > NSTEP ? NSTEP : len;
    }
    return len;
}

static uint32_t act_col(void)
{
    if (!ui.home && cur_page()->graph == GR_SONG) return 1u;
    if (!ui.home && cur_page()->graph == GR_EVENTS) return 5u;
    return !ui.home && cur_page()->graph == GR_PATS ? 2u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    static const char *const UP_GO[3] = {"LOAD", "ERASE", "SAVE"};
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_MOTION) return "CLEAR";
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_SHAPE) return c ? "REPEAT" : "STRETCH";
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const actions[] = {"CLEAR", "INIT", "DELETE", "CLEAR", "INIT", "INIT", "CLEAR"};   /* (1.2.1-GW:
                                                         * 7 CLEAR PROJECT) */
        return actions[c < 7u ? c : 4u];
    }
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() ? "STOP" : "PLAY";
    if (cur_page()->graph == GR_PATS)
        return "LOAD";
    if (cur_page()->graph == GR_USER)
        return UP_GO[(c + 2u) % 3u];
    return id == G_CLRSEQ ? "CLEAR" : id == G_INITSND ? "INIT" : id == G_LOAD ? "LOAD" : "SAVE";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a used slot, stopped for
 * a flash write, steps to clear */
static int act_ready(void)
{
    uint32_t c = act_col(), s = song.sel, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_MOTION) return !chain_busy() && motion_count(TSEL);
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_SHAPE) return !chain_busy() && c < 2u;
    if (cur_page()->graph == GR_TOOLS)                  /* one case per column: CLEAR PAT, INIT, DELETE ROW, CLEAR SONG,
                                                         * (1.2.1-GW) CLEAR PROJECT: a section stored or a song */
        return !chain_busy() && (c == 0u ? !seq_is_empty(TSEL) || motion_count(TSEL) :
                                 c == 6u ? graph_project_used(0) || graph_project_used(1) ||
                                           graph_project_used(2) || graph_project_used(3) ||
                                           chain_config.count != 0u :
                                 c == 1u || c >= 4u ? 1 : c == 2u ? ui.song_row < chain_config.count : chain_config.count != 0u);
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() || chain_config.count;
    if (cur_page()->graph == GR_PATS)
        return pat_last[s] != pat_pick() + 1u || steps_sig(TSEL) != pat_sig[s];
    if (cur_page()->graph == GR_USER)
        return c == 3u ? !song.playing : up_used(ui.uslot) && (c == 1u || !song.playing);
    id = cur_page()->id[c & 3u];
    if (id == G_LOAD)                                   /* (FASE 3/6) the cached bit, not project_used(): this
                                                         * function runs inside the frame (ui_draw's signature,
                                                         * draw_act_column) and every LED update (oct_leds), and
                                                         * project_used() is proj_import() on the slot -- a read of
                                                         * the SPI NOR with XIP off, writing the shared
                                                         * proj_scratch. That is the route of #113 case A
                                                         * (draw_graph+0x200, PAGE 68 = PROJECT); the chain is
                                                         * measured by tests/render_flash_test.py. The hint may be
                                                         * up to 500 ms stale, which is all it is for. */
        return graph_project_used((uint32_t)song.g[G_SLOT] - 1u);
    if (id == G_SAVE)
        return !song.playing;
    if (id == G_CLRSEQ)
        return !seq_is_empty(TSEL);
    return 1;
}

/* (FASE 3/3) EDIT drawings shared through the UI block: p127, VOICE's spectrum and WTABLE's three pages.
 * They live here (ui.c, "ui (the rest)") so the graph module keeps its cap; the DSP laws are unchanged. */
/* (2026-12-14) ONE PLACE CLAMPS A UI VALUE TO 0..127. `clamp()` is the out-of-line copy in dsp.c (the UI is included
 * after felucca.c's `#undef clamp`), so every page that reads one of its four knobs set three arguments and made a
 * call for a two-compare range check: 44 of those sites are EDIT's pages. This is the same bound, one argument, and
 * the same number a page read before. */
static int32_t p127(int32_t v)
{
    return v < 0 ? 0 : v > 127 ? 127 : v;
}
#define PANEL_X0 10
#define PANEL_W 220
/* (FASE 3/3) WAVETABLE'S THREE PAGES. TABLE is the table itself: wt_preview() at MORPH with the frame strip.
 * TONE is what CUT, RES, HARM and DRIVE do to it: the two-pole low-pass response (the engine's own SVF
 * setting), the resonant bump of RES, HARM's tilt shelf and DRIVE's soft clipping as the brighter ghost
 * against the filter alone. CHAR is the cycle under WARP's phase transform (mode from P_LRTRG, as the DSP
 * does), POSMOD's walk (the ghost at the walked position) and FOLD's wavefolder. No state is kept. */
typedef struct { int32_t cut, res, tilt, drv; } wtone_t;
static int32_t wt_tone_samp(const wtone_t *q, int32_t i)
{
    int32_t c = q->cut, d = i - c, ad = d < 0 ? -d : d, c2 = c * c;
    int32_t v = 32767 * c2 / (c2 + i * i);                 /* 2-pole magnitude: 1 at DC, 1/2 at CUT */
    v += (q->res * 14000 / 127) * (c / 4 + 2) / (c / 4 + 2 + ad);   /* RES's bump at CUT */
    v += q->tilt * i * 80 / 127;                         /* HARM's high shelf */
    v = clamp(v, 0, 32767);
    if (q->drv)                                           /* DRIVE: the engine's own softclip with its gain */
        v = softclip((v * (128 + q->drv * 2)) >> 7);
    return v;
}
/* TABLE: the cycle at MORPH, the next frame as the interpolation ghost, UNI's detuned second voice (dim when UNI is
 * off, lit when on) and SUB's half-rate sine; its live voice phases put the read head on the cycle. */
typedef struct { int32_t morph, ofs; } wttab_t;
static int32_t wt_tab_samp(const void *cc, int32_t i)
{
    const wttab_t *q = cc;
    return wt_preview(q->morph, 0, (uint32_t)i * 39768236u + (uint32_t)q->ofs);
}
/* CHAR: the fractional-morph ghost, interpolated between two whole frames so POSMOD moves from its first step. */
typedef struct { wchr_t a, b; int32_t fx; } wchq_t;
static int32_t wt_chrq_samp(const void *cc, int32_t i)
{
    const wchq_t *q = cc;
    int32_t va = wt_chr_samp(&q->a, i), vb = wt_chr_samp(&q->b, i);
    return va + (((vb - va) * q->fx) >> 8);
}
static __attribute__((noinline)) void graph_wtable(const track_t *t, uint16_t c)
{
    int32_t mode = cur_page()->id[0] == P_X0 ? 2 : cur_page()->id[0] == P_E4 ? 1 : 0;
    int32_t x0 = PANEL_X0 + 4, x1 = 228, i, k;
    char b[24];
    b[0] = 0;
    if (!mode) {
        int32_t morph = p127(t->p[P_E0]), q = morph * 7, cur = q / 127, fx = q % 127;
        int32_t bw = (x1 - x0) / 8, nx = cur + 1 < 8 ? cur + 1 : cur, xw = x1 - x0 - 1;
        int32_t det = p127(t->p[P_E1]), uni = p127(t->p[P_E2]) != 0, sub = p127(t->p[P_E3]);
        wttab_t a = { morph, 0 }, g = { nx == cur ? morph : nx * 127 / 7, 0 };
        gw_plot(wt_tab_samp, &a, wt_tab_samp, &g, x0, xw, 58, 30, 58, c,
                ux_mix(T_BG, c, 46), ux_mix(T_SURF, T_ACCENT, 48));
        if (det || sub) {                               /* DETUNE second voice and SUB's half-rate sine */
            wttab_t u = a;
            uint16_t uc = uni ? T_ACCENT : ux_mix(T_BG, T_TEXT, 34), sc = ux_mix(T_SURF, T_TEXT, 80);
            int32_t px = x0, py1 = 58, py2 = 58;
            u.ofs = det * 0x00800000;
            for (k = 2; k <= xw; k += 2) {
                int32_t y1 = 58 - wt_tab_samp(&u, k) * 30 / 32768;
                int32_t y2 = 58 - ((sine_i(((uint32_t)k * 39768236u) >> 1) * sub) >> 7) * 30 / 32768;
                if (det)
                    cv_line_t(px, py1, x0 + k, y1, uc, 1);
                if (sub)
                    cv_line_t(px, py2, x0 + k, y2, sc, 1);
                px = x0 + k;
                py1 = y1;
                py2 = y2;
            }
        }
        cv_rect(x0 + q * (x1 - x0) / 889, 91, 2, 10, T_ACCENT);
        for (i = 0; i < 8; i++)
            cv_rect(x0 + i * bw + 1, 94, bw - 3, 6, i == cur ? c : i == cur + 1 && fx ? ux_mix(c, T_ACCENT, 60) : T_LINE);
        cv_text(110, 104, &AF_S, uni ? "UNI 2V" : "UNI 1V", uni ? T_THEME : T_DIM);
        return;
    }
    cv_text_r(228, 3, &AF_S, mode == 1 ? "TONE" : "CHAR", T_MID, T_SURF);
    if (mode == 1) {
        wtone_t a;
        int32_t cut = 10 + p127(t->p[P_E4]) * 174 / 127, res = p127(t->p[P_E5]);
        int32_t harm = p127(t->p[P_E7]), drv = p127(t->p[P_E6]);
        int32_t w = 184, base = 76, top = 24, raw = 52, x, py = base;
        uint16_t body = ux_mix(T_BG, c, 46), body2 = ux_mix(T_SURF, c, 18);
        a.cut = cut;
        a.res = res;
        a.tilt = harm - 64;
        a.drv = drv;
        cv_rect(x0, base + 1, w, 1, T_RAISE);
        for (x = 0; x < w; x++) {                       /* the response: a lit crest with a 4-row depth ribbon */
            int32_t y = base - wt_tone_samp(&a, x) * raw / 32767;
            cv_rect(x0 + x, y + 1, 1, 2, body);
            cv_rect(x0 + x, y + 3, 1, 2, body2);
            if (x)
                cv_line_t(x0 + x - 1, py, x0 + x, y, c, 2);
            else
                cv_rect(x0 + x, y, 1, 2, c);
            py = y;
        }
        cv_rect(x0 + cut, top, 1, base - top + 2, ux_mix(T_SURF, T_ACCENT, 55));
        if (!ANIM_SNAP()) {                            /* an economical pulse riding the response */
            int32_t px = (int32_t)((fm1_ms / 3u) % 1000u) * (w - 1) / 1000;
            cv_rect(x0 + px - 1, base - wt_tone_samp(&a, px) * raw / 32767 - 1, 3, 3, T_ACCENT);
        }
    } else {
        wchr_t a;
        wchq_t gp;
        int32_t morph = p127(t->p[P_E0]), fold = p127(t->p[P_MORPH]), warp = xamt(t->p, 0), pos = xamt(t->p, 1);
        int32_t wmode = (int32_t)clamp(t->p[P_LRTRG], 0, 3);
        int32_t walk = ANIM_SNAP() ? 0 : sine_i((uint32_t)fm1_ms * 5780000u + 0x40000000u);
        int32_t mq = clamp((morph << 8) + pos * walk / 512, 0, 127 << 8), m0 = mq >> 8;
        int32_t xw = x1 - x0 - 1, gc = x0 + (x1 - x0) / 2;
        a.morph = morph;
        a.fold = fold;
        a.warp = warp;
        a.mode = wmode;
        gp.a = a;
        gp.b = a;
        gp.a.morph = m0;
        gp.b.morph = m0 < 127 ? m0 + 1 : m0;
        gp.fx = m0 < 127 ? (mq & 255) : 0;
        cv_text(62, 3, &AF_S, N_WTMODE[wmode], T_MID);
        /* (v3.5.1) SINE KEEPS ITS PAGE; KNEE, HOLD AND X2 GET A BODY. The three shared one flat strip and one
         * generic trace. Each now stands on ADDITIVE's recessed well (ag_slot) and adds the mark of its own law:
         * a knee at the bend, the held steps of the clock, or the second rail of X2. SINE takes no new pixel. */
        cv_rect(x0, 16, xw, 1, T_GRID);          /* POSMOD's depth and its walking cursor, from the first step */
        if (pos) {
            int32_t dp = pos * xw / 254;
            if (dp < 1) dp = 1;
            cv_rect(gc - dp, 15, dp * 2 + 1, 3, ux_mix(T_SURF, T_ACCENT, 45));
            cv_rect(gc + walk * dp / 32768, 14, 2, 5, T_ACCENT);
        }
        cv_rect(x0, 60, x1 - x0, 1, ux_mix(T_BG, T_TEXT, 24));
        gw_plot(wt_chr_samp, &a, wt_chrq_samp, &gp, x0, xw, 60, 34, 60, c, ux_mix(T_BG, c, 40),
                ux_mix(T_SURF, T_ACCENT, 55));
        cv_text(82, 104, &AF_S, "POSMOD", pos ? T_THEME : T_DIM);
    }
}

/* (FASE 3/3) VOICE (FORMANT): the four resonators the DSP tunes (F1, F2, F3, F4), as a spectrum
 * the voice actually filters: sum of four resonance peaks whose centre and width are formant_show()
 * (eng_formant.c) with SHIFT, F3+, NASAL, Q, BUZZ, BREATH, TALK, RAND and ARTIC applied with the
 * engine's own laws. VOWEL is the solid surface, VOWEL2 the ghost that TALK brings in; RAND walks it
 * towards the note's random vowel; ARTIC and BREATH scatter the consonant/aspiration grains. */
typedef struct { int32_t f[4], w[4], amp; } vctx_t;
static int32_t voice_env(const void *ctx, int32_t i)
{
    const vctx_t *v = ctx;
    int32_t hz = 20 + i * 30, s = 0, k;
    for (k = 0; k < 4; k++) {
        int32_t d = hz - v->f[k], w = v->w[k];
        if (d < 0)
            d = -d;
        s += v->amp * w / (w + d);
    }
    return s > 32767 ? 32767 : s;
}
static __attribute__((noinline)) void graph_voice(const track_t *t, uint16_t c)
{
    int32_t buzz = p127(t->p[P_E4]), breath = p127(t->p[P_E5]), q = p127(t->p[P_E6]);
    int32_t talk = p127(t->p[P_E2]), shift = clamp(t->p[P_E3], -12, 12);
    int32_t f3a = xamt(t->p, 0), art = xamt(t->p, 1), nas = p127(t->p[P_MORPH]);
    int32_t ra = p127(t->p[P_E7]), i, k, ratio, amp, x0 = PANEL_X0 + 6, w = 150, base = 112;
    vctx_t v[2];
    int32_t fa[3], ba[3], fb[3], bb[3], pos1;
    uint32_t h;

    formant_show((int32_t)t->p[P_E0] << 8, fa, ba);
    /* RAND: the second voice moves towards this track's random vowel (deterministic here, no time) */
    h = (uint32_t)(t - trk) * 2654435761u + (uint32_t)ra * 2246822519u;
    pos1 = (int32_t)t->p[P_E1] + (((int32_t)((h >> 24) % 5u) * 127 / 4 - (int32_t)t->p[P_E1]) * ra) / 127;
    formant_show(pos1 << 8, fb, bb);
    ratio = shift >= 0 ? 256 + shift * 21 : 25600 / (256 - shift * 21);
    amp = (2500 + 12000 * (127 - breath) / 127 + 6000 * buzz / 127) * (64 + q) / 128;
    for (k = 0; k < 4; k++) {
        for (i = 0; i < 2; i++) {
            int32_t f = i ? (k < 3 ? fb[k] >> 4 : 3300) : (k < 3 ? fa[k] >> 4 : 3300);
            int32_t bw = i ? (k < 3 ? bb[k] >> 4 : 250) : (k < 3 ? ba[k] >> 4 : 250);
            if (k == 2)
                f = f * (256 + f3a * 256 / 127) >> 8;
            if (k == 1)
                f = f * (256 + nas * 128 / 127) >> 8;
            f = clamp(f * ratio >> 8, 60, 6500);
            bw = clamp(bw * (160 - q) / 96, 20, 1500);
            v[i].f[k] = f;
            v[i].w[k] = bw / 4 + 2;
        }
        v[0].amp = v[1].amp = amp;
    }
    /* (v3.5.1) THE VOICE'S FLOOR IS THE WHOLE PANEL. The bed started 6 px in from the panel and stopped at row
     * 114, so QUANTUM showed a strip of page under it on the left and below; it now covers the canvas edge to edge. */
    ux_ground_ramp(0, 0, 240, (int32_t)graph_h(), 7, T_SURF, ux_mix(c, T_BG, 84), 100);
    cv_rect(x0 - 6, base + 1, 232, 1, ux_mix(T_BG, T_TEXT, 34));
    /* (v3.5.7) THE SPECTRUM STANDS OFF ITS FLOOR. A dim copy of the same curve, three rows up and two columns
     * right, is drawn first: the peaks then read as a surface with thickness instead of a flat fill, the same
     * relief the filter wall and the towers use. It is the same voice_env() the DSP's formants feed, so the back
     * copy moves with SHIFT, Q, NASAL and F3+ exactly as the front one does. */
    gw_plot(voice_env, &v[0], voice_env, &v[1], x0 + 2, w, base - 3, 128, base - 3, ux_mix(T_BG, c, 26),
            ux_mix(T_BG, c, 12), 0);
    gw_plot(voice_env, &v[0], voice_env, &v[1], x0, w, base, 128, base, c,
            ux_mix(T_SURF, c, 55), ux_mix(T_SURF, T_ACCENT, 28 + talk / 2));
    {   /* (FASE 6/7) THE VOWEL PLANE: F2 across, F1 up. formant_show() places the five vowels the knob walks;
         * the solid point is VOWEL, the accent point VOWEL2, and the dots between them are the transition TALK
         * mixes. SHIFT and NASAL move the live points with the engine's own factors. */
        int32_t mx = 176, my = 26, mw = 52, mh = 76, i2;
        /* (v3.5.7) THE PLANE IS A BOX, NOT TWO FAINT LINES. Its axes were T_GRID on a dark bed and the five
         * vowels were 2 px dots in T_MID: on the panel the plane was almost invisible, so the page read as a
         * spectrum with an empty right half. The frame is now the text colour at 55 % on the two axes that
         * carry the reading (F2 across, F1 up) and 30 % on the two that close it, and the vowels are brighter. */
        /* (v3.5.7) THE FRAME IS ONE CALL IN THE THEME'S OWN INK. Four cv_rect() calls and three ux_mix() tints put
         * the ui module 74 B over its XIP cap (132 874 / 132 800, target build of cecd77b9) and the image is the
         * same with cv_frame() and T_LINE: the plane reads as a box because it is closed, not because two of its
         * sides are a different colour. */
        cv_frame(mx, my, mw + 1, mh + 1, T_LINE);
        for (i2 = 0; i2 < 5; i2++) {
            int32_t qa[3], qb[3], px, py;
            formant_show(i2 * 32 << 8, qa, qb);
            px = mx + clamp((qa[1] / 16 - 600) * mw / 2000, 0, mw);
            py = my + mh - clamp((qa[0] / 16 - 200) * mh / 800, 0, mh);
            cv_rect(px, py, 2, 2, T_LINE);
        }
        {
            int32_t p1x = mx + clamp((v[0].f[1] - 600) * mw / 2000, 0, mw);
            int32_t p1y = my + mh - clamp((v[0].f[0] - 200) * mh / 800, 0, mh);
            int32_t p2x = mx + clamp((v[1].f[1] - 600) * mw / 2000, 0, mw);
            int32_t p2y = my + mh - clamp((v[1].f[0] - 200) * mh / 800, 0, mh);
            cv_line_t(p1x, p1y, p2x, p2y, ux_mix(T_SURF, T_ACCENT, 34 + talk / 3), 1);
            cv_rect(p1x + (p2x - p1x) / 2, p1y + (p2y - p1y) / 2, 1, 1, ux_mix(c, T_ACCENT, 64));
            cv_rect(p2x - 1, p2y - 1, 4, 4, T_ACCENT);
            cv_rect(p2x, p2y, 2, 2, T_TEXT);
            cv_rect(p1x - 1, p1y - 1, 4, 4, c);
            cv_rect(p1x, p1y, 2, 2, ux_mix(c, T_TEXT, 75));
        }
    }
    for (i = 0; i < (breath + art) / 8; i++) {       /* the breath and the consonant's grains */
        h = h * 1664525u + 1013904223u;
        cv_rect(x0 + (int32_t)((h >> 20) % 208u), 28 + (int32_t)((h >> 9) & 63u), 1, 1, ux_mix(T_SURF, T_TEXT, 60));
    }
}

