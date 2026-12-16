/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MENU's rows and their settings: what ui_menu.c draws and steps, and what the editor reads and sets (editor_menu.c
 * MENU_DESC / MENU_SET). One apply path for both: menu_put. Grouped: the screen (COLOR, STYLE, LARGE, ANIM, LEDS; 1.1.5:
 * SCREEN OFF), the
 * controls (HOLD: the layer threshold, KNOB ACCEL, FX LATCH, BPM LOCK; 1.2: SCALE LEDS, the keys), the sound (SPEAKER EQ: FLAT LOWCUT BASS+,
 * USB LEVEL; 1.1: CLICK, CLICK LEVEL, COUNT-IN), USB SERIAL, RESTORE LAST (1.2), then CALIBRATION (the setup screen: HARDWARE CALIBRATION) and ABOUT, the two rows with no
 * value (MI_VALUES: the rows before them hold one). 1.0.5: in four tabs (MI_TAB). */
enum { MI_COLOR, MI_STYLE, MI_LARGE, MI_ANIM, MI_LEDS, MI_SCROFF, MI_HOLD, MI_ACCEL, MI_LATCH, MI_BPMLOCK, MI_SCLLED, MI_MIDIOUT,
       MI_LOWCUT, MI_USB,
       MI_CLICK, MI_CLKLVL, MI_COUNTIN, MI_TRACKS, MI_SELHOME, MI_CPU, MI_VIZQ, MI_SPLASH, MI_VOICES, MI_SERIAL, MI_RESTORE,
       MI_LOAD, MI_PANEL, MI_INIT, MI_ABOUT,
       MI_COUNT };   /* (1.1.1-GW: SELECT ON HOME, the GEN tab's) */   /* (1.1: the metronome's rows in
                                                                                             * AUDIO; 1.2: RESTORE LAST in SYSTEM, SCALE LEDS
                                                                                             * in CONTROL) */
#define MI_VALUES MI_PANEL
/* QG_STR_POOL: MI_NAME is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const MI_NAME[MI_COUNT] = {"COLOR", "STYLE", "LARGE", "ANIM", "LEDS", "SCREEN OFF", "HOLD", "KNOB ACCEL", "FX LATCH", "BPM LOCK",
                                              "SCALE LEDS", "MIDI OUT",
                                              "SPEAKER EQ", "USB LEVEL", "CLICK", "CLICK LEVEL", "COUNT-IN", "TRACKS",
                                              "KNOB SELECT", "CPU MODE", "VIS QUALITY", "SPLASH", "VOICES",
                                              "USB SERIAL",
                                              "RESTORE LAST", "LOAD", "CALIBRATION", "INIT SYSTEM", "ABOUT"};
#endif

/* 1.0.5: the MENU's tabs (ui_menu.c: ALGORITHM steps between them, PRESETS among one tab's rows; the editor gets a
 * row's tab after its MENU_DESC reply). A tab's rows follow each other in MI order (tests/ui_test.c checks it); at
 * most MTAB_ROWS each (the page does not scroll: ui_menu.c fits them). A new row joins a tab here, a new tab is
 * appended (its index is what the editor is told) */
enum { MTAB_DISPLAY, MTAB_CONTROL, MTAB_AUDIO, MTAB_SYSTEM, MTAB_GEN, MTAB_COUNT };   /* (QG-1: EXTRA, the leftovers of the other four) */
#define MTAB_ROWS 6u
/* QG_STR_POOL: MTAB_NAME is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const MTAB_NAME[MTAB_COUNT] = {"DISPLAY", "CONTROL", "AUDIO", "SYSTEM", "EXTRA"};
#endif

static const uint8_t MI_TAB[MI_COUNT] = {
    MTAB_DISPLAY, MTAB_DISPLAY, MTAB_DISPLAY, MTAB_DISPLAY, MTAB_DISPLAY,   /* COLOR STYLE LARGE ANIM LEDS */
    MTAB_DISPLAY,                                                           /* SCREEN OFF (1.1.5) */
    MTAB_CONTROL, MTAB_CONTROL, MTAB_CONTROL, MTAB_CONTROL,                 /* HOLD KNOB ACCEL FX LATCH BPM LOCK */
    MTAB_CONTROL,                                                           /* SCALE LEDS (1.2) */
    MTAB_CONTROL,                                                           /* MIDI OUT (JIANT 0.6.72) */
    MTAB_AUDIO, MTAB_AUDIO, MTAB_AUDIO, MTAB_AUDIO, MTAB_AUDIO,             /* SPEAKER EQ, USB LEVEL, CLICK, CLICK LEVEL,
                                                                             * COUNT-IN */
    MTAB_AUDIO,                                                             /* TRACKS (JIANT 0.6.18) */
    MTAB_GEN, MTAB_GEN, MTAB_GEN, MTAB_GEN, MTAB_GEN,                       /* SELECT ON HOME (1.1.1-GW), then the
                                                                             * v1.5 EXTRA rows: CPU MODE, VIS QUALITY,
                                                                             * SPLASH; (FASE 3) VOICES. (v2.24.0) PANEL Y
                                                                             * retired: the panel is the top slice, always */
    MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM,        /* USB SERIAL, RESTORE LAST, LOAD (JIANT
                                                                             * 0.6.30), CALIBRATION, INIT SYSTEM (0.6.58) */
    MTAB_SYSTEM,                                                            /* ABOUT */
};
typedef char mtab_fits_ui[sizeof ui.menu_row >= MTAB_COUNT ? 1 : -1];   /* (ui.c: the row last picked per tab) */
static uint32_t mtab_first(uint32_t t)                 /* a tab's first row */
{
    uint32_t i = 0;
    while (i < MI_COUNT && MI_TAB[i] != t)
        i++;
    return i;
}
static uint32_t mtab_rows(uint32_t t)                  /* .. and how many it has */
{
    uint32_t i, n = 0;
    for (i = 0; i < MI_COUNT; i++)
        n += MI_TAB[i] == t;
    return n;
}
/* STYLE (ui_style, gfx.c ST_*): FLAT the filled cards; LINE black areas divided by 1 px rules (#50, #57: the 0.9 look)
 * (1.0.2: PIXEL retired, a saved PIXEL reads as LINE) */
/* QG_STR_POOL: STYLE_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const STYLE_N[2] = {"FLAT", "LINE"};
#endif

/* the two-valued rows: a bit of ui_prefs (PREF_REC: of ui_rec_prefs, ui.c PREF_SCALE_LEDS) and its names (bit clear =
 * the default, bit set). A step up (a knob right,
 * OCT+) = ON on the ON / OFF rows (the switch's knob to the right; ANIM, USB SERIAL: their bit clears), else the
 * second name (STYLE LINE, USB LEVEL FIXED); a step down the other (menu_step) */
typedef struct { uint8_t row; uint16_t bit; const char *name[2]; } menu_flag_t;
static const menu_flag_t MENU_FLAGS[] = {
    {MI_LARGE, PREF_LARGE, {"OFF", "ON"}},            /* #15 / Discussion #80: ON, big knob labels and values (ui.c large_kind) */
    {MI_ANIM, PREF_ANIM_OFF, {"ON", "OFF"}},          /* #46: OFF, values snap (ui_draw.c roll_note, ui_graph.c pr_follow) */
    {MI_ACCEL, PREF_ACCEL_OFF, {"ON", "OFF"}},        /* #52: ui_input.c accel (JIANT: ON by default) */
    {MI_LATCH, PREF_LATCH, {"OFF", "ON"}},
    {MI_USB, PREF_USB_FIXED, {"MASTER", "FIXED"}},     /* fx.c fx_usb_fixed: FIXED, USB at the full level */
    {MI_BPMLOCK, PREF_BPM_LOCK, {"OFF", "ON"}},        /* #58: ON, DICE ALL keeps the tempo (0.6.67: SELECT alone never sets it) */
#if FELUCCA_CDC
    {MI_SERIAL, PREF_SERIAL_OFF, {"ON", "OFF"}},       /* #67: OFF, no serial console (usb_serial_apply) */
#else
    {MI_SERIAL, PREF_SERIAL_OFF, {"--", "--"}},        /* (FASE 6) a build without the console: nothing to switch,
                                                        * and the row says so instead of pretending */
#endif
    {MI_RESTORE, PREF_RESTORE_ON, {"OFF", "ON"}},      /* 1.2, #130; JIANT 0.6.40: OFF (the default), no autosave, power-on as
                                                        * INIT SYSTEM; ON, the last session back (project.c) */
    {MI_SCLLED, PREF_SCALE_LEDS, {"OFF", "ON"}},      /* 1.2, Discussion #127: ON, the keys show the scale (ui_input.c) */
};
/* SPEAKER EQ (settings.lowcut, fx.c fx_lowcut): an EQ on the master for the small speaker, not a speaker switch
 * (#42: "OFF" read as the speaker off). FLAT is the old OFF (0, stored as before). The built-in speaker cannot be
 * turned off from the firmware (no amp enable or mute line is known); the EQ reaches
 * the headphone / line out and USB audio too (one DAC, uac_tap reads the master) */
/* QG_STR_POOL: SPK_EQ is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const SPK_EQ[3] = {"FLAT", "LOWCUT", "BASS+"};
#endif

/* QG_STR_POOL: HOLD_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const HOLD_N[4] = {"0.3 s", "0.4 s", "0.5 s", "0.6 s"};
#endif
   /* (the editor's names; the menu draws its own) */
/* 1.1 (Discussion #131): the metronome (click.c) and the count-in (seq.c); ui.c ui_rec_prefs holds them */
static const char *const CLICK_N[3] = {"OFF", "REC", "ON"};          /* REC: while a track is armed and playing */
static const char *const CLKLVL_N[3] = {"LOW", "MID", "HIGH"};
static const char *const COUNTIN_N[3] = {"OFF", "1 BAR", "2 BARS"};
/* 1.1.5: SCREEN OFF (ui.c scr_*: the screen dark after this long without panel input; NEVER the default since 1.1.5.1) */
/* QG_STR_POOL: SCROFF_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const SCROFF_N[5] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"};
#endif

/* (JIANT 0.6.72) MIDI OUT over USB (ui.c midi_out_mode, seq.c MO_*): the keys; and the clock + START / STOP; and every
 * note the FM-1 plays; nothing */
static const char *const MIDIOUT_N[4] = {"KEYS", "CLOCK", "ALL", "OFF"};
/* (QG-1) KNOB SELECT MODE on HOME: BPM, TRACK VOL, TRACK PAN, MASTER VOL, or OFF */
/* QG_STR_POOL: SELHOME_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const SELHOME_N[5] = {"BPM", "TRACK VOL", "TRACK PAN", "MASTER VOL", "OFF"};
#endif

/* (QG-1 v1.5) MENU > EXTRA's three. None duplicates an existing row: nothing else in the menu starts a core (REC held
 * at power-on is a boot key, not a setting), changes what the visualizer spends, or skips the splash -- ANIM only
 * stops motion inside what is already drawn, it never shortens or removes the splash itself. All three read 0 in an
 * older settings record, which is each one's default (ui.c ui_cpu_mode / ui_viz_q / ui_splash). */
static const char *const CPU_N[3] = {"AUTO", "DUAL CORE", "SAFE SINGLE"};
static const char *const VIZQ_N[3] = {"HIGH", "BALANCED", "LOW"};
static const char *const SPLASH_N[3] = {"FULL", "SHORT", "OFF"};
/* QG_STR_POOL: TRACKS_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const TRACKS_N[2] = {"4 ECO", "5 BAL"};
#endif
   /* (3.4) MENU > TRACKS: trk_live 4 / 5 (FASE 1: five is the ceiling) */
/* QG_STR_POOL: VOICES_N is in build/gen/str_pool.h (tools/gen_str_pool.py) */
#ifndef QG_STR_POOL
static const char *const VOICES_N[3] = {"8", "10", "12"};
#endif
   /* (FASE 3) MENU > AUDIO > VOICES: the shared budget */
/* (v2.24.0) MENU > EXTRA > PANEL Y IS GONE, with its byte and its two values. The panel is the top slice -- frame
 * memory rows 0..239 -- which is what every build before 1.4.11 assumed, what the published ST7789 table drives and
 * what `off` in the console now reports instead of setting. Nothing in the UI can move it any more (the row, its
 * names, the persistence byte and the console setter were removed together), and settings_import takes the byte of
 * an older record to zero, so a unit that had 80 comes back at 0 on its next boot. */

/* MENU > USB SERIAL (#67). The serial console is a developer tool (README: FELUCCA_CDC). ON (the default) presents it,
 * the descriptors byte for byte as before; OFF re-enumerates as audio + MIDI only, device class 0 (the bytes of a
 * FELUCCA_CDC=0 build): macOS 13-15 then attach their USB audio driver (with the console Apple's CDC composite driver
 * takes the device and the audio input never appears). USB-MIDI stays, and with it the editor, the update installer
 * and the soft key (SysEx on EP1). Applied at boot before USB starts (main.c: enumerated with it from the start, never
 * on then off) and while the menu is closed (ui_input: one re-enumeration when it closes, not one per KNOB 1 step).
 * A change from the editor (MENU_SET) waits 200 ms (menu_serial_at) so its reply leaves before the device drops off
 * the bus: the whole device re-enumerates, USB-MIDI and audio too */
static uint32_t menu_serial_at;                        /* fm1_ms | 1 of the editor's change; 0 none */
static void usb_serial_apply(void)
{
#if FELUCCA_CDC
    if (menu_serial_at && fm1_ms - menu_serial_at < 200u)
        return;
    menu_serial_at = 0;
    usb_cdc_switch(FELUCCA_CDC_DEFAULT && !(ui_prefs & PREF_SERIAL_OFF));   /* (a FELUCCA_CDC_DEFAULT=0 build: off) */
#endif
}
static const menu_flag_t *menu_flag(uint32_t row)
{
    uint32_t i;
    for (i = 0; i < NELEM(MENU_FLAGS); i++)
        if (MENU_FLAGS[i].row == row)
            return &MENU_FLAGS[i];
    return 0;
}

/* a row's value as 0..menu_n(row) - 1 in the order the menu steps it (LEDS: OFF DIM LO DIM HI INV, LEDS_MENU) */
static uint32_t menu_n(uint32_t row)
{
    return row == MI_COLOR ? UI_NPAL_LIVE : row == MI_LOWCUT || (row >= MI_CLICK && row <= MI_COUNTIN) || row == MI_LOAD ||
           row == MI_CPU || row == MI_VIZQ || row == MI_SPLASH || row == MI_VOICES ? 3u : row == MI_TRACKS ? 2u :
           row == MI_HOLD || row == MI_MIDIOUT ? 4u : row == MI_SELHOME ? 5u : row == MI_LEDS ? LEDS_COUNT : row == MI_SCROFF ? NELEM(SCROFF_N_OFF) : 2u;
}
static uint32_t menu_get(uint32_t row)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t i = 0;
    if (f)
        return ((ui_prefs | (uint32_t)ui_rec_prefs << 8) & f->bit) != 0;
    switch (row) {
    case MI_COLOR: return UI_PAL_SLOT[settings.palette % NPALETTES];   /* (3.5) the selectable list */
    case MI_STYLE: return ui_style == ST_LINE;
    case MI_LOWCUT: return settings.lowcut % 3u;
    case MI_HOLD: return settings_hold % 4u;
    case MI_SCROFF: return scr_get();
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: return rp_get(row - MI_CLICK);
    case MI_LOAD: return load_get();
    case MI_MIDIOUT: return midi_out_mode & 3u;
    case MI_SELHOME: return ui_sel_home < 5u ? ui_sel_home : 0u;
    case MI_CPU: return ui_cpu_mode < 3u ? ui_cpu_mode : 0u;
    case MI_VIZQ: return ui_viz_q < 3u ? ui_viz_q : 0u;
    case MI_SPLASH: return ui_splash < 3u ? ui_splash : 0u;
    case MI_TRACKS: return trks_ui ? 1u : 0u;           /* (3.4) 4 / 5 tracks (FASE 1) */
    case MI_VOICES: return 2u - (ui_voices < VOICE_UCAP_N ? ui_voices : 0u);   /* (FASE 3) 8 / 10 / 12 */
    case MI_LEDS:
        while (i + 1u < LEDS_COUNT && LEDS_MENU[i] != settings_leds)
            i++;
        return i;
    }
    return 0;
}
static const char *menu_vname(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    if (f)
        return f->name[v & 1u];
    /* (v3.4.41) v IS ALREADY IN RANGE: menu_get(), menu_put() and the editor's own loop clamp it to
     * menu_n(row). The old `v % N` on every row was a second guard that cost a multiply-shift per case
     * in XIP; the direct index gives the same name and returns the row's table to a single load. */
    switch (row) {
    case MI_COLOR: return UI_PALETTES[UI_PAL_LIVE[v]].name;
    case MI_STYLE: return QG_STR_GET(STYLE_N_OFF, v & 1u);
    case MI_LOWCUT: return QG_STR_GET(SPK_EQ_OFF, v);
    case MI_HOLD: return QG_STR_GET(HOLD_N_OFF, v & 3u);
    case MI_CLICK: return CLICK_N[v];
    case MI_CLKLVL: return CLKLVL_N[v];
    case MI_COUNTIN: return COUNTIN_N[v];
    case MI_LOAD: return N_LOAD[v];
    case MI_MIDIOUT: return MIDIOUT_N[v & 3u];
    case MI_SELHOME: return QG_STR_GET(SELHOME_N_OFF, v);
    case MI_CPU: return CPU_N[v];
    case MI_VIZQ: return VIZQ_N[v];
    case MI_SPLASH: return SPLASH_N[v];
    case MI_TRACKS: return QG_STR_GET(TRACKS_N_OFF, v);
    case MI_VOICES: return QG_STR_GET(VOICES_N_OFF, v);
    case MI_SCROFF: return QG_STR_GET(SCROFF_N_OFF, v);
    case MI_LEDS: return LEDS_NAME[LEDS_MENU[v]];
    }
    return "";
}
/* (v1.5.20, issue #105) THE ROW OF MENU, IN WORDS, for the screen reader: the tab, the row's name and the value it
 * holds now -- "DISPLAY COLOR QUANTUM", "CONTROL ANIM OFF", "AUDIO TRACKS 6 FULL". A row whose value has no name
 * (an action, ABOUT) is just its tab and name. This is the accessor docs/ACCESSIBILITY.md said was missing: both
 * tables (MTAB_NAME, MI_NAME) and the current value (menu_get + menu_vname) in one place, so the announcer does not
 * reach into the menu's internals. Text only; nothing here draws or changes anything. */
static void menu_ann_row(char *out, uint32_t n, uint32_t row)
{
    const char *v;
    if (!out || !n)
        return;
    out[0] = 0;
    if (row >= MI_COUNT)
        return;
    str_cpy(out, QG_STR_GET(MTAB_NAME_OFF, MI_TAB[row]), n);
    str_cat(out, n, " ");
    str_cat(out, n, QG_STR_GET(MI_NAME_OFF, row));
    v = menu_vname(row, menu_get(row));
    if (v && *v) {
        str_cat(out, n, " ");
        str_cat(out, n, v);
    }
}

/* set a row (v below menu_n(row)) and do what the menu does on a change: the palette, the EQ and USB LEVEL at once;
 * STYLE (ui_draw.c style_apply), LARGE, ANIM, LEDS, HOLD, the flags are read where they are used, every frame;
 * USB SERIAL when the menu has closed (usb_serial_apply). Saved by the caller (menu_close, the editor) */
static void menu_put(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    /* (1.4.2.1) THE ROW REDRAWS BECAUSE IT CHANGED. draw_menu() skips its work while a hand-written signature of
     * a few settings matches, and that signature never grew the rows 1.4 added (SPLASH, CPU MODE, VOICES, TRACKS,
     * VIS QUALITY): stepping them changed the value and left the old text on screen, so every one of them read as
     * stuck. Invalidating the menu here fixes the whole class, including rows added later. */
    ui.menu_sig = 0;
    if (f) {
        if (f->bit & PREF_REC)
            ui_rec_prefs = (uint8_t)(v ? ui_rec_prefs | f->bit >> 8 : ui_rec_prefs & ~(f->bit >> 8));
        else
            ui_prefs = (uint8_t)(v ? ui_prefs | f->bit : ui_prefs & ~f->bit);
        fx_usb_fixed = (ui_prefs & PREF_USB_FIXED) != 0u;   /* (at once; every frame too: ui_input) */
        return;
    }
    switch (row) {
    case MI_COLOR: {                               /* (3.5) the menu steps the live list; the setting keeps the
                                                    * palette's own index, so a stored id never moves */
        uint32_t pi = UI_PAL_LIVE[v];
        settings.palette = pi;
        palette_set(pi);                               /* (the menu signature redraws) */
        ui.force = 1;
        break;
    }
    case MI_STYLE: ui_style = (uint8_t)(v ? ST_LINE : ST_FLAT); break;   /* (drawn so from the next frame) */
    case MI_LOWCUT: settings.lowcut = v; fx_lowcut = (uint8_t)v; qg_fx_update_eq(fx_lowcut); break;
    case MI_HOLD: settings_hold = (uint8_t)v; break;
    case MI_SCROFF: scr_put(v); break;                 /* (read every frame: ui.c scr_frame) */
    case MI_LEDS: settings_leds = LEDS_MENU[v]; break;
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: rp_put(row - MI_CLICK, v); break;   /* (at once: click.c, seq.c) */
    case MI_LOAD: load_put(v); break;
    case MI_SELHOME: ui_sel_home = (uint8_t)v; break;   /* (ui_input reads it at SELECT) */
    case MI_CPU:
        ui_cpu_mode = (uint8_t)v;
        cpu_mode_apply(ui_cpu_mode);                   /* (FASE 3) at once: fx.c cpu_mode_apply/cpu_mode_step */
        break;
    case MI_VIZQ: ui_viz_q = (uint8_t)v; ui.force = 1; break;  /* (the visualizer redraws at once) */
    case MI_SPLASH: ui_splash = (uint8_t)v; break;
    case MI_TRACKS: trks_put(v); break;
    case MI_VOICES: voices_put(v); break;

    case MI_MIDIOUT: midi_out_mode = (uint8_t)(v & 3u); break;   /* (seq.c reads it every frame: ui_input) */         /* (at once: voice.c sys_load) */
    }
}
/* the menu's step, any of KNOB 1..4 or OCT+ (s > 0) / OCT- (s < 0): the next / previous value, stopping at the ends;
 * COLOR wraps round its palettes. On an ON / OFF row up is ON (MENU_FLAGS) */
static uint32_t menu_step(uint32_t row, int32_t s)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t v = menu_get(row), n = menu_n(row);
    if (f && str_eq(f->name[0], "ON"))                 /* (ANIM, USB SERIAL, RESTORE LAST: ON is their value 0) */
        s = -s;
    if (s > 0)
        return v + 1u < n ? v + 1u : row == MI_COLOR ? 0u : v;
    if (s < 0)
        return v ? v - 1u : row == MI_COLOR ? n - 1u : 0u;
    return v;
}
