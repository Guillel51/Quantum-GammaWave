# MENU > EXTRA: the rows, audited — and PANEL Y, removed

The tab is `MTAB_GEN` in `firmware/src/menu_items.c` (`MTAB_NAME[4] = "EXTRA"`), now **five** rows in MI
order, each with a storage byte, a get, an apply and a value string. Every row was followed from the
menu down to what it changes; the class of this audit is source reading plus the host tests named below,
not a measurement of a unit.

| Row | Storage | Range | Applies | Used by | Verified by |
|---|---|---|---|---|---|
| KNOB SELECT | `ui_sel_home` (`favorites.factory[15][22]`) | 0..4: BPM, TRK VOL, TRK PAN, MASTER VOL, OFF | at once | `ui_input.c` KNOB 1 on HOME | `ui_test` (MENU rows), `ui_render` |
| CPU MODE | `ui_cpu_mode` (`[15][21]`) | AUTO, DUAL CORE, SAFE SINGLE | at once (`fx.c cpu_mode_apply` starts/stops core 1 from the main loop) | `main.c` boot, `fx.c` | `ui_test`, `tests/multicore_*` |
| VIS QUALITY | `ui_viz_q` (`[15][20]`) | HIGH, BALANCED, LOW | at once (`ui.force = 1`) | `ui_graph.c`, `ui_being.c` (particle counts) | `ui_render` (three qualities over the visualizer) |
| SPLASH | `ui_splash` (`[15][19]`) | FULL, SHORT, OFF | next boot | `main.c` | `ui_render` (splash timeline) |
| VOICES | `ui_voices` (`[15][17]`) | stored 0..2 → 8, 10, 12 (the value is inverted on purpose so an older record reads 12) | at once (`voice_ucap`) | `voice.c` | `ui_test`, `tests/poly_*` |

## PANEL Y: removed in v2.24.0, and what replaced it (nothing)

The sixth row of this tab (`1.4.11`..`v2.23.0`) chose which 240-row slice of the controller's 240x320
frame memory the panel was bonded to: `0 TOP` = rows 0..239, `80 LOW` = rows 80..319, stored in
`favorites.factory[15][16]` as one bit and applied through `lcd_yoff` by `lcd_window` and the
full-screen clear. It was a bring-up switch from the days when the panel's bonding was still unknown; the
published ST7789 table (`firmware/src/lcd.c` `LCD_SEQ`) and every build before 1.4.11 assume the top
slice, and that is what the unit shows.

**It is gone, not hidden.** Removed together, so nothing can bring it back:

- the row (`MI_YOFF`), its two value names (`YOFF_N`, `0 TOP` / `80 LOW`) and its slot in the tab;
- `settings_yoff` (`panel.c`) and `lcd_yoff` (`gfx.c`, `hal/fm1_lcd_hw.h`), with the offsets they added in
  `lcd.c`'s `lcd_fill` / `lcd_blit` and the branch in the full-screen clear: the UI's coordinates are the
  frame-memory coordinates again;
- the console setter (`off N`, which also saved it) — `off` now only **reports** `off=0`, so the
  low-level LCD diagnostic that maintenance uses is still there without a way to move the panel;
- the storage: `settings_persist.c` writes byte `[15][16]` as **0** on export and forces it to **0** on
  import, so a settings file or a favourites bank that carries the old `1` is migrated to `0 TOP` on the
  next boot and cannot turn the other slice back on;
- the editor: Web Studio reads the rows from `MENU_DESC`, so the shorter tab is what it draws (no name,
  no value and no index of its own is left in `web/editor.html`).

**`0 TOP` is the default and the only behaviour**: a clean start, an imported record, a reboot after
2.x and a project from a build that had 80 all end with the panel's row 0 at frame-memory row 0.
`tests/settings_test.c` asserts the migration (old `1` and a bogus `7` both import as `0`; a save writes
`0` even with a stale live byte), `tests/lcd_st7789_test.c` asserts the mapping (UI row 0 → frame row 0,
UI row 239 → frame row 239, a whole-screen fill still clearing rows 240..319) and `tests/ui_test.c`
asserts the tab is five rows now.

## What was found and what was left alone

- Every remaining row is wired end to end (get → apply → persist) and none was dead, inverted or
  unreachable with the wrong range. `VOICES` looks inverted only because its stored byte is; the row
  shows 8/10/12 and applies the budget at once.
- A hint line under the rows was prototyped and **removed**: with six rows the panel ended at row 214
  and the key hints start at 224, nine rows of band where a small-font line needs eleven. With five rows
  there is room again, and it is still not drawn: the content (cores, CPU load) is on ABOUT, and a hint
  that repeats a key legend is not a feature.
