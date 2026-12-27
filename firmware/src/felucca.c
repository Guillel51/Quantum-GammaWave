/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

/* ---------------------------------------------------- build options --- */
/* build.py: FELUCCA_<NAME>=0 / 1 in the environment overrides these. Elsewhere: FELUCCA_FM4
 * (core.h: the DIGITAL engine), FELUCCA_ICONS (icons.c, the parameter icons; on by default),
 * FELUCCA_OTA_RAMONLY (ota.c). */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_OTA_CRASH
/* (FASE 1/6 2026-12-26) THE CRASH RECORD OVER SysEx (0x14) IS ON, AND ITS DEFAULT HAS TO LIVE HERE.
 * ota.c carries the same default, but ota.c is included BELOW this file's `#if FELUCCA_OTA_CRASH` block, so for the
 * copy of the record that block defines, the macro was never defined when it was read: the firmware shipped the 0x14
 * handler with `ota_crash_copy` falling back to its stub, and every real unit answered status 1 ("no record") even
 * with a record in .noinit -- measured on the CI ELF of 61debdad, where the 0x14 branch sends 8 bytes and never
 * touches fm1_crash. Reading the default here, before anything asks, is the whole fix: one macro, no flag on the
 * command line, and the same value ota.c already documents. */
#define FELUCCA_OTA_CRASH 1
#endif
#ifndef FELUCCA_CDC
/* (FASE 6) 0: the read-only serial console is a developer tool (menu_items.c), and the flash it costs is what
 * morph.c needs. Measured on the AC791N link: with it 561 500 B and the morph page 2 096 B over the slot; without
 * it 557 252 B with the morph page in, 5 732 B free. A diagnosis build sets FELUCCA_CDC=1 (build.sh) and gets
 * the console back, USB SERIAL included. */
#define FELUCCA_CDC 0
#endif
#ifndef FELUCCA_UAC
/* (FASE 1/3 bis, 2026-11-30) 0: THE PRODUCT DECISION. The USB audio input (the master output streamed as 16-bit
 * stereo 44.1 kHz over the USB cable, usb.c) is off in the shipped build. It was the last feature that could
 * give the image room: measured on the AC791N link, with it 584 152 B of a 584 306 B slot (154 free) and 32 B
 * before the vendor VM; without it 579 930 B (4 376 free). A diagnosis build sets FELUCCA_UAC=1 (build.sh) and
 * gets it back, exactly as FELUCCA_CDC above. USB still enumerates for MIDI IN/OUT, the drive and the serial
 * side when that one is on: this flag removes the audio class only. */
#define FELUCCA_UAC 0
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#ifndef FELUCCA_DUAL_CORE
#define FELUCCA_DUAL_CORE 1      /* (JIANT 0.6.71) the second core renders some synth tracks (hal/fm1_multicore.h) */
#endif
#ifndef FELUCCA_HOTRAM
#define FELUCCA_HOTRAM 1         /* (JIANT 0.6.78, experimental) core 0's hottest audio code in RAM (core.h) */
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_965"    /* package identity (build.py: the .fwsc marker string; docs/IDENTITY.md) */
#endif
/* RELEASE RULE (AGENTS.md 10, docs/RELEASE_POLICY.md): NOTHING ARRIVES WITHOUT A RELEASE. When this file
 * gains a feature, a palette, a page or a fix that changes what the instrument does, the same change bumps
 * FELUCCA_VERSION below, builds with --release, runs tools/make_release.py --sync and pushes the tag. The
 * long plan ran phases 1 to 7 with no release and then could not be shipped: the app area (572 KiB) was
 * full. `python3 tests/release_due.py` says whether there is work on the line that has not shipped, and
 * every release must leave margin in that area for the next one. */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.5.98" /* QUANTUM GAMMAWAVE FM-1 (lineage: Pocket GammaWave, JIANT, Felucca): splash, menu,
                                    * console, editor, site, installer and emulator. This define is the single source
                                    * of the version: the package name, its manifest, the site, the installer and the
                                    * tag all derive from it (docs/VERSIONING.md). v2.5.0 opens the line that closes the
                                    * pendings: the portal, the banner and the docs say what the firmware does, the
                                    * numbers on them are read from the tree, and no sound path moved. */

/* (v1.7.20) THE TWO FLICKERS OF THE REPORT -- HOME's visualizer and the preset menu -- and the third one the test
 * found on the way (a card's knob highlight living a single frame). v1.7.19 shipped them; this release is the fix,
 * measured by tests/ui_flicker_test.c, which compares consecutive frames and the writes inside one frame instead of
 * trusting the pixels a still frame ends with. No sound, no preset and no screen changed its content.
 *
 * (v1.7.19, FASE 8) THE 1.7.x SERIES RESUMED, AND WHAT THE NUMBER MEANS. The owner asked for the public
 * numbering to return to 1.7.x without losing anything: this tree is the accumulated 1.12.18 one -- ten engines,
 * three FX buses, five reverb models, CRUSH, the twelve LFO shapes, the 293-sound bank -- with every feature and
 * every optimisation kept, and only the number changed. The patch continues where the last release stopped
 * (1.12.18 -> 1.7.19) so the two lines share one count: 1.7.19 is newer than 1.12.18 by content and by
 * publication, not by string comparison, and docs/VERSIONING.md says so with the whole mapping. History is not
 * rewritten: the tags v1.7.0 .. v1.12.18 and their releases stay exactly as they were published.
 *
 * (v1.9.0: the integrated tree. v1.8.8 was the AC791N-build line, v1.8.9 the EQ/restore line; this
 * tree contains both, so it is neither -- the number states which code it is, and
 * tools/build_manifest.py ties it to the commit that produced the artefact. */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif

/* ------------------------------------------- the firmware's own libc --- */
/* (FASE 1/6 2026-12-26) THE LIBC COMES FIRST. hal/fm1_crash.h is included by fm1_irq.h below, and its
 * fm1_crash_copy_out() calls memcpy: with libc.c down in the "base, display" block, that call was parsed before the
 * definition, the compiler made an implicit `int memcpy()` and libc.c's own definition then conflicted with it
 * (AC791N build, `libc.c:13: error: conflicting types for 'memcpy'`). memcpy and memset depend on nothing, so they move
 * to the top of the unit and every header below sees the real signature. */
#include <stdint.h>
#include "libc.c"

/* ------------------------------------------------------------- HAL --- */
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "../hal/fm1_stack.h"        /* (FASE 3/9) the boot stack paint and its high-water mark */
#include "crash_info.h"       /* (FASE 3/9) the crash record, named: red screen, console, tests */
#include "ui_dxb_trace.c"     /* (FASE 1/3 P0 2026-12-27) the fault tail's stack scan, bounded by _ecode: it lives in
                              * the pages' window (tools/budget.py files a `ui_dxb` source there) because
                              * `core + unattributed` had no room for its 56 B */
#if FELUCCA_DUAL_CORE
#include "fm1_multicore.h"
#endif
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "felucca_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "lcd.c"
#include "gfx.c"

/* ----------------------------------------------------------- sound --- */
#include "core.h"
#if FELUCCA_DUAL_CORE
#define FELUCCA_MC_BUSY() fm1_mc_job_busy()      /* (FASE 1) core 1 mid-job: voice.c postpones the note */
#endif
/* (FASE 1/4) THE SOUND BLOCK'S TWO PRIMITIVES, INLINE THERE AND A CALL EVERYWHERE ELSE.
 * tools/build.py compiles the one TU with -inline-threshold=1 because the inliner's copies of the screens cost
 * 4 688 B, and that also dropped the inlining the drum/voice loops are budgeted on
 * (tests/target_budget.py DRUM_PATH 1 155 -> 1 980). clamp and mulq15 have an always_inline form (dsp.c) that
 * these files use; the UI below the audio includes falls back to the single out-of-line copy. */
#include "preset_level.c"        /* (2.1) the measured level of every factory preset */
#include "tune.c"              /* (FASE 7) QUANTUM TUNING: the twelve cents, read by engines.c's pitch maths */
#include "engines.c"             /* dsp.c, the eng_*.c files, the factory patterns; sets the inline clamp/mulq15 */
#define clamp clamp_i
#define mulq15 mulq15_i
#include "morph.c"            /* (FASE 6) MORPH SCENES: the page's engine, used by params.c and ui_input.c */
#include "params.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "voice.c"
#include "slicer.c"              /* the SLICER, one on a bus (JIANT 0.6.3), used by fx.c */
#include "fx.c"

/* ------------------------------------------------- MIDI, sequencer --- */
#include "announce.c"           /* (FASE 3, #105) the screen reader's protocol (usb.c sends it, ui.c speaks it) */
#include "usb.c"
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "song_chain.c"
#include "seq.c"
#include "audio.c"
#undef clamp
#undef mulq15

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* parameter icons (FELUCCA_ICONS), used by ui_draw.c */
#include "ui_scl.c"            /* (6.1) SCL: SCALE (note circle + keyboard), CHORD, PROG (ui_graph.c calls them) */
#include "ui_fxb.c"            /* (6.1) FX > BUSES: the routing console */
#include "ui_seqtools.c"       /* (6.2) SEQ > TOOLS: DUP HALF ROT REV CLEAR, with undo */
#include "ui_homeviews.c"      /* (3.0) HOME's OVERVIEW and SYSTEM (ui_draw.c and ui_graph.c call them) */
#include "deco.c"             /* (FASE 5 visual) engine icon bevel, page header and gauge marks, shared */
#include "ui_graph.c"
#include "seq_grid.c"          /* (v3.5.11) PATTERN's step grid: the sequencer's own bytes */
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */

/* --------------------------------------------- storage, update, editor --- */
#if FELUCCA_FLASH
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif
#include "upreset.c"             /* user presets (RAM mirror; flash with FELUCCA_FLASH) */
#include "project.c"
#include "gen_reel_flash.c"     /* (1.0-GW TAKES v2) the reel kept over power-off */
#if FELUCCA_OTA
/* (FASE 1/3 2026-12-25) THE CRASH RECORD, READ OVER THE UPDATE CHANNEL (ota.c's 0x14). The record's type and the
 * .noinit window it lives in are this file's business, and ota.c is the portable core (the Mac test and the loader
 * include it too), so the copy is defined here and ota.c only asks for it. A read of RAM: no flash call, no erase.
 * Answers 0 when magic does not match, which is what tells the host "no record" instead of 96 bytes of nothing.
 *
 * (FASE 1/6 2026-12-26) THE COPY ITSELF IS hal/fm1_crash.h's (fm1_crash_copy_out: magic, then memcpy of the 96 bytes,
 * 0 and nothing written without it), so a host test can drive the same function the image links. See
 * docs/FASE1_6_OTA_CRASH_2026-12-26.md for the measured cost and the failed attempts that led here. */
#if FELUCCA_OTA_CRASH
#define OTA_CRASH_COPY 1
/* (FASE 1/6 2026-12-26) A MACRO, NOT A WRAPPER: a one-line static here would add a call frame to `core + unattributed`
 * for nothing, so ota.c's `ota_crash_copy(dst)` is this macro and goes straight to the header's function. */
#define ota_crash_copy(dst) fm1_crash_copy_out(dst)
/* (FASE 4/10 2026-12-27) the width 0x15 reports with the version: the record this same build hands out in 0x14. It is
 * stated here, beside the copy and for the same reason, so ota.c never names fm1_crash_t. */
#define OTA_CRASH_WIDTH ((uint32_t)sizeof(fm1_crash_t))
/* (FASE 4/10) and the version string it reports: this file owns FELUCCA_VERSION. A host build that includes ota.c
 * directly defines neither and 0x15 answers an empty string and width 0 -- the truth for a build with no image. */
#define OTA_VERSION_STR FELUCCA_VERSION
#endif
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if FELUCCA_CDC
#include "console.c"
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#include "ui_dxb_crash.c"     /* (FASE 10) red screen writers/page: charged to the pages budget */
#include "main.c"
