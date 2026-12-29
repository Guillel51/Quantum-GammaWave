/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA boot and main loop. Boot order: WDT first, boot-loop guard, fatal vectors,
 * guards; then LCD, input (TIMER5 IRQ, 10 kHz), audio (ALNK0 IRQ). */
#include "crash_info.h"       /* (FASE 3/9) the record, named: cause, vector, core, reset (host-safe) */
#include "crash_hold.h"       /* (FASE 3 2026-12-23) the hold before the reset, with a ceiling */
#include "../hal/fm1_stack.h"        /* (FASE 3/9) the boot stack paint and the run's water mark */
#include "../hal/fm1_audio_sup.h"    /* (FASE 1/6) the audio stall detector's decision, driven on the host */
#include "bootguard.h"               /* (P0 2026-12-26) the boot-loop guard's decision, driven on the host */

#ifdef FM1_STACK_NO_HW
/* (FASE 6/6 2026-12-28) THE EMULATOR HAS NO INTERRUPT SETUP, SO IT HAS NO `.ram_text` AND NO MASK DEPTH: the marks come
 * as the dead run left them and there is nothing to fold in. Same signature as hal/fm1_irq.h's, so main.c is one file
 * in every build. */
static uint32_t fm1_cr_marks_boot(void)
{
    uint32_t m = (uint32_t)(fm1_cr_marks & FM1_CR_MARKS);
    fm1_cr_marks = 0;
    return m;
}
#else
uint32_t fm1_cr_marks_boot(void);        /* hal/fm1_irq.h: .ram_text, the marks plus /IRQ */
#endif

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
extern uint32_t _low_start[], _low_end[];                /* (0.6.78) main-loop buffers below the RAM code (app.ld) */
extern uint32_t _rd_start[], _rd_end[];                  /* (2.5.0) cold main-loop data in the RAMTEXT tail (app.ld) */
#if FELUCCA_DUAL_CORE
extern uint32_t _c1t_start[], _c1t_end[], _c1t_load[];   /* (0.6.71) the second core's loop (app.ld .c1_text) */
extern uint32_t _hot_start[], _hot_end[], _hot_load[];   /* (0.6.78) core 0's hottest audio code (app.ld .hot_text) */
#endif


/* TIMER5 outranks ALNK0, so the scan keeps its 100 us pace while a half buffer renders: before,
 * the ticks stopped for the whole render (0.7 ms idle, several ms loaded), the column lit when it
 * began stayed lit that long (a ~16 Hz flicker over all LEDs, beating with the scan) and the
 * encoders lost frames. Nested in ALNK0 it only scans (GPIO + fm1_in, nothing the audio ISR touches)
 * and counts ms; USB and UART polls wait for the first tick after the render, as they always did,
 * and the time spent nested is handed to the audio ISR so its load figures stay render-only.
 * The USB audio stream cannot wait for the render (one packet per 1 ms frame, a render takes up to
 * ~5 ms): uac_service also runs nested. It touches only EP4 (INDEX is set on every access) and the
 * consumer side of the audio ring, and usb_poll never runs nested, so the two never interleave. */
/* (mini 3/7) THE 10 kHz TICK, SPLIT INTO THE TWO JOBS IT DOES, EACH MEASURED ON ITS OWN LINE. `target_budget.py`
 * counted 1 295 against the audio path's 500 for fm1_timer5_irq because the tick carries the millisecond clock and
 * the key/LED matrix scan in the same function as the sequencer's handoff: one number, two jobs, and no way to say
 * which one was over. The two are their own functions now -- noinline, so the compiler cannot fold them back and the
 * count stays attributable -- and each has the budget its own work justifies (tests/target_budget.txt). */
/* (FASE 3/3 2026-12-25) THE AUDIO'S SUPERVISOR, AND IT DOES NOT ASK ALNK0. "DMA active but not advancing"
 * was the one family with no detector of its own: every number that could have shown it came from the very ISR
 * that had stopped. This runs in the 10 kHz TIMER5 tick, which is a second clock and a second interrupt, and it
 * looks at the PERIPHERAL (ALNK0's enable bit) and at the render count the audio ISR increments. Half a second
 * of milliseconds with the stream enabled and no half rendered is not a slow block (a block is 725 us): the
 * core is reset, and the boot writes the hang record with AUD in it -- who stopped, and where the loop was.
 * A stream stopped on purpose (the crash page, UBOOT) leaves ALNK0 disabled, and then this looks at nothing.
 * It needs no new .noinit word and no allocation.
 *
 * It is its own function, like t5_key_scan: the tick's line (`t5_ms_account`) counts the milliseconds and
 * nothing else, so the supervisor's work is measured on its own line instead of inside that loop. The web
 * build has no ALNK0 and no DMA: there the stream cannot stall and the register does not exist. */
/* (P0 2026-12-26) THE SUPERVISOR TAKES THE INSTRUMENT ONLY WHEN THE BOOT HANDS IT OVER, AND THAT IS THE LOOP'S OWN
 * COUNTER. It used to run from the first TIMER5 tick, which is inside the bring-up: ALNK0 is enabled by audio_init and
 * TIMER5 is armed a few stages later, so the first half second of every boot was judged by a detector that had no half
 * to look at. If the first block did not arrive inside the window -- a slow flash read holding the ISR, a DAC settling --
 * it asked for a core reset, the next boot did the same and the guard took the unit to USB update mode with a dark
 * screen: the shape of the v3.5.79 report. `ui_frames` is written by the idle loop only, so it is 0 for the whole
 * bring-up and non-zero from the moment the instrument is running. No new word, no arming store: a stalled stream after
 * the loop starts is still a stall, and still resets. */

#ifndef __EMSCRIPTEN__
static fm1_audio_sup_t audio_sup;                 /* hal/fm1_audio_sup.h: no register in the decision */
static __attribute__((noinline)) void t5_audio_sup(void)
{
    /* The decision is the header's, so tests/audio_sup_test.c drives every transition on the host; this
     * function only supplies the two facts it needs, each from outside the ISR it watches. (FASE 6/6) THE THIRD
     * ANSWER, `2`, is the stream the peripheral itself says is OFF while the halves stay frozen -- a frozen DMA, a
     * dead ALNK0 clock, a register that reads 0 after a glitch. It resets like `1`, with one exception: when a
     * complete fault record is already there, that record is the incident and a hang record would bury the PC that
     * explains it, so the unit keeps it and the next boot shows it. IT IS NOT THE ANSWER THAT PROTECTS THE RECORD,
     * THOUGH: the boot takes the old record's count and PC into `fm1_cr_prev` before it writes over it, so the PC of a
     * fault is still readable after a hang replaces its record -- and a second condition here was measured at 20 B that
     * `core + unattributed` did not have. The two answers share one path for that reason, not for tidiness. */
    if (fm1_audio_sup_step(&audio_sup, fm1_audio_running(), felucca_dbg.halves, felucca_dbg.ui_frames != 0u)) {
        /* (FASE 1/6) THE RESET LEAVES THE RECORD IT DESERVES. fm1_reset_now() is a core reset, so the next boot
         * reads SOFT and CR_RST_AMBIENT does not fire on purpose (a menu reboot is not a crash). This bit, in the
         * marks byte the boot already copies, is what makes the boot write the hang record for this one. */
        fm1_cr_marks |= FM1_CR_STALL;
        fm1_reset_now();                      /* hal/fm1_sys.h: the reset request, does not return */
    }
}
#else
static void t5_audio_sup(void) { }                /* the web build has no ALNK0 to watch */
#endif

static __attribute__((noinline)) void t5_ms_account(uint32_t t0)
{   /* milliseconds from the 24 MHz TIMER4 (robust to a late tick) */
    static uint32_t last, acc;
    acc += t0 - last;
    last = t0;
    while (acc >= 1000u * FM1_TICKS_PER_US) {
        acc -= 1000u * FM1_TICKS_PER_US;
        fm1_ms++;
        t5_audio_sup();                           /* once a millisecond, outside the audio ISR */
    }
    fm1_in.subms6 = (uint8_t)(((acc >> 6) * 173u) >> 10);   /* 0..23999 ticks -> 0..63 */
}
/* one row of the switch matrix and one LED line per tick (fm1_input_tick, hal/) */
static __attribute__((noinline)) void t5_key_scan(void)
{
    fm1_input_tick();
}

void fm1_timer5_irq(void)
{
    static uint32_t sub, owed;
    /* (ETAPA 3/10) NO HARDWARE DIVIDE IN THE 10 kHz TICK. `sub % 5u` was a divide (pi32v2's div unit, ~9 cycles
     * by the budget model's weight) run 10 000 times a second for a phase that only counts 0..9: with sub in
     * 0..9 the phase is sub - 5 * (sub >= 5), a compare and a select, and it means exactly the same ticks (0/5
     * USB, 2/7 UART). Same behaviour, no divide. */
    uint32_t t0 = fm1_ticks(), ph = sub >= 5u ? sub - 5u : sub, usb_due = sub == 0u || sub == 5u;
    fm1_timer5_ack();
    felucca_dbg.timer_irqs++;
    t5_key_scan();
    t5_ms_account(t0);
    if (usb_due)
        owed |= 1u;                             /* 2 kHz: all USB SIE traffic lives here */
#if FELUCCA_UART
    if (ph == 2u)
        owed |= 2u;                             /* 2 kHz: <= ~7 bytes per call at 31250 baud */
#endif
    if (++sub == 10u)
        sub = 0;
    if (felucca_dbg.in_audio) {
        felucca_dbg.nested++;
#if FELUCCA_UAC
        if (usb_due)
            uac_service();
#endif
        t5_nested_ticks += fm1_ticks() - t0;
        return;
    }
    if (owed & 1u)
        usb_poll();
#if FELUCCA_UART
    if (owed & 2u)
        uart_midi_poll();
#endif
    owed = 0;
}
extern void isr_timer5(void);

static void timer5_start(void)                 /* OSC /4 = 6 MHz, PRD 600 -> 10 kHz */
{
    fm1_timer5_start(isr_timer5, 4);   /* above ALNK0 (3): the scan nests into the render (see fm1_timer5_irq) */
}

/* (FASE 3/9) THE RECORD'S BREADCRUMBS, READ FROM WHERE THEY LIVE. felucca_dbg is defined in audio.c,
 * before this file; the crash record (hal/fm1_irq.h) is filled from these so a fault carries the same
 * stage a watchdog reset leaves. */
/* (FASE 1/3 P0 2026-12-27) THE RESET CAUSE IS READ WHERE IT LIVES. It was a global written once here and read by the
 * fault handler (hal/fm1_irq.h), which cost a store in this boot path and a symbol for a value that never changes
 * after the boot: fm1_boot.p3_rst is the same word, in RAM, and reading it in the handler needs no flash. The two
 * stores this frees are what the hang record's new capture spends (main.c, the ambient block). */
/* (FASE 2/2 2026-12-24) THE FIVE BREADCRUMB ACCESSORS LIVE IN ui_dxb_crash.c, next to the screen that prints
 * them. They sat here and were charged to `core + unattributed`, the one module over its cap (60 410 / 60 400 B):
 * the bodies are the same figure, the unity build keeps them seeing felucca_dbg, and the move hands ~50 B of that
 * caboose back. Nothing else moves with them: the record stays here. */
uint32_t fm1_dbg_pack(void)                  /* (FASE 9) the extra diagnostics in the icfg slot */
{
#ifdef FM1_HAS_CORE1_FAULT
    uint32_t c1 = fm1_core1_fault.count;
#else
    uint32_t c1 = 0u;                        /* web emulator: no core 1 fault vector linked */
#endif
    return ((uint32_t)(TSEL->eng_req % NENGINES) & 15u) | ((c1 & 15u) << 4) |
           ((uint32_t)(fm1_boot.wdt_con & 255u) << 8) | ((audio_lost & 255u) << 16) |
           (((uint32_t)load_diag.peak & 127u) << 24) | ((felucca_dbg.in_audio & 1u) << 31);
}
uint32_t fm1_top_stack_used(void)
{   /* (FASE 4/4) MEASURED AND REVERTED. It was rewritten to scan the supervisor stack only, without the four-output
     * fm1_stk_report() frame, on the reasoning that three answers were computed and thrown away. The AC791N ELF of
     * 6db20a5a says the opposite: `core + unattributed` went 60 778 -> 60 780 (+2). The helper the linker could
     * share was cheaper than the in-place arithmetic, so the original call stays. Do not repeat this without the
     * ELF. */
    uint32_t u, us, s, ss;
    fm1_stk_report(&u, &us, &s, &ss);
    return s;
}

/* (FASE 3/9, FASE 10) THE RED SCREEN LIVES IN ui_dxb_crash.c (pages budget); this file keeps its hold and reset. */
/* (FASE 4/4 2026-12-28) ONE CALLER, SO NO CALL. It is called once, from fm1_fault, and the ELF charged it 42 B of
 * its own: a prologue, the CRASH_HOLD_WAIT argument and the return, around a body the caller then has to save
 * registers for anyway. Inlined, those 42 B go away and the fault path pays only the loop it always ran. The frame
 * stays small (two words) and this is a cold path: nothing here is per-sample. */
static __attribute__((always_inline)) inline void crash_hold(uint32_t ms)
{
    uint32_t t0 = fm1_ticks();
    /* (FASE 3 2026-12-23) THE HOLD HAS A CEILING. It waited on fm1_ticks() and nothing else, in the one path
     * that runs after a fault: a timer that stopped, or one the flash operation holds, and the red screen stays
     * up until the watchdog resets with no record. crash_hold.h counts the spins and cuts the hold instead. */
    (void)CRASH_HOLD_WAIT(fm1_ticks(), t0, ms, FM1_TICKS_PER_US);   /* (the answer is not reported anywhere:
                                                                     * the stage write that showed it cost 12 B in
                                                                     * a module with 6 B free, and the hold's own
                                                                     * cut is what the measurement is for) */
}
static void fm1_fault(const fm1_crash_t *c)
{
#if FELUCCA_DUAL_CORE
    if (fm1_mc_on)
        fm1_mc_bar_set();                             /* (0.6.71) a crash beside the second core: one core until power-off */
    fm1_mc_hold();
#endif
    fm1_audio_stop();
    scr_wake_now();                                   /* (MENU > SCREEN OFF: the panel on first) */
    crash_show(c);                                      /* (v3.5.47) page 1, then page 2 (the trace),
                                                         * inside the same 3.5 s the reset waits */
    crash_hold(1300u);
    /* (2026-12-26) A FAULT IS A FAILED BOOT AT ANY TIME, NOT ONLY IN THE FIRST 30 s. `pending` is cleared by the
     * loop when the run reaches 30 s, so a fault at minute five left it at 0 and the next boot restored the very
     * session that had just crashed -- the state the guard's SAFE boot exists to leave behind. Armed here, the boot
     * that follows a fault always starts on its defaults, and two faults in a row reach UBOOT. Not bg_intentional:
     * this reset is the one the firmware asks for BECAUSE something failed. */
    bootguard.pending = 1;
    fm1_reboot();
}

/* power-on: the parts with their engines' defaults and first sounds (TRK_DEF's engines; JIANT 0.6.40: as INIT SYSTEM,
 * was TRK_DEF's presets); the sequencers empty. RESTORE LAST ON brings the last session back after (autosave_boot) */
static void felucca_init(void)
{
    uint32_t i;
    if (song_idx.magic == SONG_MAGIC && song_cur < NSONG && chain_valid(&song_idx.rows[song_cur]))
        chain_config = song_idx.rows[song_cur];       /* (JIANT 0.6.81) the song's rows as persist_boot read them (it
                                                       * runs first): reset here, the main loop then saved the empty
                                                       * rows over them, the ARRANGE lost at every power-on */
    else
        chain_defaults(&chain_config);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    voices_boot();                            /* (3.5) the voice pool: every part's window, the inert slot */
    load_depth++;                             /* (the power-on loads: one outer load) */
    fm6_init();                               /* every track's FM6 patch: the init voice */
    wt_gen_init();                            /* (FASE 1, FASE 6) WAVETABLE's band limits: built here, not stored */
    /* (FASE 1/8, 2026-11-21) The two curves are already decoded by voices_boot() -- it calls sine_init() and
     * fm6_exp2_init() because every host harness enters through it -- and nothing between that call and this
     * point writes either table (fm6_init reads the exp2 curve, wt_gen_init builds band limits elsewhere).
     * The second pair of calls rebuilt 1 025 sine differences and 2 054 exp2 points for nothing at every
     * power-on; they are gone. */
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        init_sound_of(t, TRK_DEF[i][0]);      /* (0.6.49: as INIT SOUND: the engine's defaults, dry, FM6 the init
                                               * voice; was its first preset with its sends) */
        /* (v3.5.18) THE ONE PLACE t->engine IS TAKEN WITHOUT A BOUND. Every other write goes through
         * eng_idx() (voice.c) or is validated where the value came from (a project's engines, a preset's
         * up_valid, the UI's % NENGINES, a staged section's eng_live). The eight ENGINES[t->engine] reads
         * in voice.c are only in the table while this invariant holds, and this was the write that skipped
         * it: the same one-line check costs a compare and closes the class. */
        t->engine = (uint8_t)(t->eng_req < NENGINES ? t->eng_req : 0u);
        track_defaults_steps(t);              /* (a sound load never touches them) */
        if (TRK_DEF[i][2])
            load_pat16(t, PATTERNS[TRK_DEF[i][2] - 1u].note, PATTERNS[TRK_DEF[i][2] - 1u].flags);
        pat_sig[i] = steps_sig(t);            /* a default pattern, not the user's */
        pat_last[i] = TRK_DEF[i][2];
    }
    load_depth--;
    song.sel = 0;
    song.master_q12 = 2048;                   /* (the pot's level replaces it before the audio starts: master_boot) */
    ui.home = 1;
    ui.force = 1;
}

/* The power-on LED sweep (1.1, hal/fm1_led_anim.h: a soft light over the keys left to right, then the buttons swell
 * and settle on the glow; ~0.70 s), started before the scan and run by it: nothing waits for it, the splash's ~2 s (JIANT 0.5: the signature written, then held)
 * and the first ~0.27 s of the UI go by under it (the UI's LEDs from its end, or at once on a key or a button down).
 * Every LEDS setting: it is no idle glow; with DIM HI / DIM LO it ends on that glow (and is drawn over that glow
 * level), with OFF / INV dark. Not with MENU > ANIM OFF (no motion: the LEDs as the UI has them at once), not after a crash (a crash record newer than the last boot saw: the crash screen's
 * reset), a hang (a WDT reset) or a failed boot (bootguard: the last one died within its first 30 s): straight to the
 * UI. The UBOOT paths never get here. */
static uint32_t crash_seen __attribute__((section(".noinit")));   /* fm1_crash.count at the last boot */
/* (FASE 1 2026-12-23) HOW MANY PAGES THIS BOOT LOOP HAS ALREADY SPENT. It is the boot-loop guard, and unlike the
 * record's `early` it does not need the XIP tail: a capture that never finished still leaves a record, a page and a
 * reset, and this counter sees the round that follows. Cleared once the UI is up (`felucca_init` below), so a unit
 * that recovers boots normally next time and keeps its evidence. Two rounds, then the boot goes straight up with the
 * record still in .noinit: `crash` on the console prints it, and no loop of screens can hold the unit hostage. */
static uint32_t crash_rounds __attribute__((section(".noinit")));
static uint8_t boot_clean;                    /* no crash, hang (WDT) or failed boot before this one (boot_leds):
                                               * the sweep runs and the autosave is restored (project.c autosave_boot) */
/* (P0 2026-12-26) SET BY fm1_cstart WHEN THE PREVIOUS RUN DIED IN ITS FIRST 30 s. The unit then comes up on its
 * defaults -- no restored session, no second core, no autosave -- which is the state that broke out of the loop the
 * owner hit on v3.5.79: the boot re-read the session that had just crashed it and failed the same way, twice, until
 * the guard took the unit to USB update mode with a dark screen. .bss on purpose: fm1_cstart writes it AFTER the
 * clear, and no boot needs the flag of the boot before. */
static uint8_t boot_safe;

static void boot_leds(void)
{
    /* (FASE 2/3 2026-12-25) A FAULT'S GUARD MUST NOT SURVIVE THE RESET IT CAUSED.
     * `fm1_crash_in_fault` lives in .noinit and is set by the vector before it writes anything; it is cleared when
     * the handler returns, but the one path that does not return is a fault INSIDE the report (it stops in place and
     * lets the watchdog reset). That leaves it at 1 with the RAM intact, so on the next run the FIRST real fault
     * takes the "fault while reporting" branch: the new record is never written and the page shows the old one. It is
     * cleared here, once per boot, before anything can fault into it -- one store, and the evidence of the next
     * crash is the next crash's. */
    fm1_crash_release();
    uint32_t crashed = fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != crash_seen;
    crash_seen = fm1_crash.count;
    /* (P0 2026-12-26) A SAFE BOOT IS NOT A CLEAN ONE. It carries the flag itself instead of every reader testing
     * `boot_safe` beside `boot_clean`: the autosave and the sweep read `boot_clean`, so one term here is what keeps
     * the session that failed out of RAM, and `core + unattributed` keeps the bytes the extra tests cost. */
    boot_clean = !crashed && !bootguard.failed && !(fm1_boot.p3_rst & 4u) && !boot_safe;
    fm1_led_dim_level(settings_leds == LEDS_DIM_LO);
    if (boot_clean && !(ui_prefs & PREF_ANIM_OFF))
        fm1_led_anim_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
}
/* (FASE 2/5) THE SPLASH'S OWN CLOCK, from TIMER4 and from the frame's first pixel.
 * It was the millisecond counter, and that one only starts with TIMER5 (timer5_start, half way down
 * this function). So everything between draw_splash() and timer5_start -- the input and ADC setup, the
 * panel, the engines' boot, AUDIO, USB, the LED sweep, the guard, the second core -- ran while the
 * counter stood at 0: the picture was already on screen, and it sat on its first frame for all of it.
 * That dead second or two before the animation moved is what the report was about; the timer itself was
 * never the problem. The stages below now paint the splash as they finish, and the deadline is measured
 * from the first pixel, so the same seconds are not then spent again in the timed loop. */
/* (v3.4.13) ONE WAY INTO UBOOT FROM THE MAIN LOOP. The two paths that leave the loop for the bootloader (OCT- and
 * OCT+ held five seconds, and the host's own SysEx) painted the same box in the same place, detached the same USB
 * and waited the same 30 ms before the reset; they were written out twice, in the module with the least room
 * (`core + unattributed`). Nothing drawn changes: the same label in the same box, the same delays. Only the 20 ms
 * the host's command waits for its own frame stays a parameter, as it was. */
static void uboot_from_loop(const char *label, uint32_t wait_ms)
{
    fm1_audio_stop();
    scr_wake_now();
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 110, 240, &AF_M, label, T_THEME, 1);
    if (wait_ms)
        fm1_delay_ms(wait_ms);
    usb_detach();
    fm1_delay_ms(30);
    bg_intentional(&bootguard.pending);           /* an intentional reset: not a failed boot (bootguard.h) */
    fm1_enter_uboot();
}

static uint32_t spl_t0_us;
static __attribute__((noinline)) void splash_step(void)
{
    if (ui_splash != 2u)
        splash_write((fm1_micros() - spl_t0_us) / 1000u);
}

static void fm1_main(void)
{
    persist_boot();
#if FELUCCA_OTA
    if (flash_ok)
        ota_boot_cleanup();                             /* staging area left by an update */
#endif
    settings_init();
    prefs_update();                                     /* (JIANT 0.6.44) FX LATCH ON by default, once */
    usb_serial_apply();                                 /* (#67: the saved USB SERIAL before usb_start) */
    lcd_init(T_BG);                                /* (QG-1 v1.5) the whole 240x320 in the theme's background */
    spl_anim = ui_splash == 0u;                        /* (JIANT 0.5) the signature written: splash_write. (v1.5)
                                                        * FULL writes it on; SHORT and OFF have it whole */
    if (ui_splash != 2u) {                            /* (v1.5) STARTUP SPLASH OFF: no splash at all -- lcd_init has
                                                        * already brought the panel up, so the hardware init is the
                                                        * same in all three; the UI below redraws from a clean frame */
        draw_splash();                                /* ui_draw.c (1.1.5) */
        spl_t0_us = fm1_micros();                     /* (FASE 2/5) the clock starts at this pixel */
    }
    if (felucca_dbg.magic != DBG_MAGIC) {
        memset(&felucca_dbg, 0, sizeof felucca_dbg);
        felucca_dbg.magic = DBG_MAGIC;
    }
    felucca_dbg.boots++;
    felucca_dbg.max_us = 0;
    /* (v3.5.18) WHAT THE RESET LEFT, BEFORE IT IS CLEARED. in_audio and the two heartbeats are the only fields
     * that say whether a hang happened inside the ISR and whether the audio outlived the loop; they are read here
     * and the live copies are cleared below. */
    felucca_dbg.prev_in_audio = felucca_dbg.in_audio;
    felucca_dbg.in_audio = 0;                       /* .noinit: a reset inside the audio ISR left it set, and
                                                       TIMER5 would treat every tick as nested (no USB poll) */
    felucca_dbg.prev_stage = felucca_dbg.stage;     /* a WDT reset leaves the last breadcrumb here */
    felucca_dbg.prev_page = felucca_dbg.page;
    felucca_dbg.prev_home = felucca_dbg.home;
    felucca_dbg.prev_rst = fm1_boot.p3_rst;
    /* (FASE 1/6 P0 2026-12-26) THE FRAME COUNT STARTS AT ZERO IN EVERY BOOT, BECAUSE IT IS THE ARMING LINE. The audio
     * supervisor takes the instrument only once `ui_frames` is not zero (the idle loop is the only writer), and that
     * test read a .noinit word that was NEVER CLEARED: on a cold power-on it was 0 and the rule worked, and on every
     * boot after a run whose RAM survived -- the watchdog reset, a supply dip that keeps RAM, the soft reset -- it
     * already held the last run's count, so the supervisor was armed from the FIRST TIMER5 tick of the bring-up, which
     * is the exact window it was written to stay out of. The boot that follows a crash could therefore reset itself
     * again while the audio was still starting, and the guard then took the unit to USB update mode with a dark
     * screen. `prev_frames` is the record's own word for "frames the last run drew" (audio.c already had the field and
     * the console already prints it); the hang record below reads that, and the live counter -- the supervisor's
     * input -- is 0 until this boot reaches its loop. */
    felucca_dbg.prev_frames = felucca_dbg.ui_frames;
    felucca_dbg.ui_frames = 0;
    /* (FASE CRASH 3/3 2026-12-24) WHICH FAMILY STOPPED THE LAST RUN, IN TWO BITS. The marks are raised by a flash
     * entry point and lowered when it returns, in .noinit, so a run that died inside one left them up. This boot takes
     * them before anything else can run a flash call, and clears the byte: a clean reset has cleared them itself, so a
     * bit here means the last run ended inside a flash window (XIP off) and/or with interrupts masked. */
    const uint32_t cr_marks = fm1_cr_marks_boot();   /* (FASE 6/6) the marks plus /IRQ when the dead run left the
                                                      * mask up: one call into .ram_text, no byte of this module */
    /* (FASE 3/9) A WATCHDOG RESET IS EVIDENCE TOO. It was only a bit in P3_RST and the UI quietly skipped
     * its sweep; the breadcrumbs that say where the main loop died (stage/page/home) were kept but never
     * written down with it. It now goes into the same log a fault does, marked vec = 0xFFFFFFFF (a hang,
     * no vector was taken), so `crash` after the reboot still says where the unit stopped. */
    /* (FASE 10b 2026-12-25) NOT ONLY THE WATCHDOG. The supply bits (VDDIO, VCM) and the core's 1.2 V one are the same
     * kind of evidence and had none: a rail that dipped for a millisecond reset the chip, the page never came, and the
     * owner was left with a unit that restarted by itself and said nothing. The block below asks P3_RST for four bits
     * now, writes the same ambient record, and the page names the one that happened -- one mask constant, no new code
     * path. `boots > 1` still keeps the very first boot after a power-on from stamping a record of nothing. */
    if (((fm1_boot.p3_rst & CR_RST_AMBIENT) || (cr_marks & FM1_CR_STALL)) && felucca_dbg.boots > 1u) {
        /* (FASE 6/6 2026-12-26) THE RECORD IS FILLED WHERE IT LIVES. It used to be built in a local 96-byte `h` and
         * then copied onto fm1_crash by fm1_crash_log_add: a whole-struct copy that this boot pays for once and that
         * `core + unattributed` could not afford next to the audio detector's new window (the module was at 60 770 of
         * 60 700 B). fm1_crash_log_add already skips the copy when the record is its own (`c != &fm1_crash`), and the
         * two words this branch reads from the OLD record -- its count and its PC, for fm1_cr_prev -- are taken before
         * the first store, which is the only ordering this block ever needed. The local copy also held 96 B of the
         * user stack for the whole boot; that is gone too. */
        {
            uint32_t ok = fm1_crash.magic == FM1_CRASH_MAGIC;
            fm1_crash_t *const h = &fm1_crash;
            fm1_cr_prev[0] = ok ? fm1_crash.count : 0u;
            fm1_cr_prev[1] = ok ? fm1_crash.pc : 0u;
            fm1_cr_prev[2] = ok ? fm1_crash.rets : 0u;    /* (FASE 1/10) where that earlier stop would have returned */
            /* (FASE 1/3 P0 2026-12-27) THE RECORD THIS ONE REPLACES, IN WORDS THE HANG LEAVES EMPTY. `fm1_cr_prev`
             * keeps its count and its pc and nothing else, and the two questions that decide an incident -- did the
             * run before this reset die with a vector taken, and what did the debug unit say about it -- were
             * answered by the record that gets zeroed here. A hang writes none of `early`, `gx` or the byte at
             * icfg[16..23] (the fault tail writes all three, so a fault record's own meaning is untouched), so the
             * three go there: the previous VEC, the previous DBG and the previous EMU's low byte. A boot whose
             * predecessor left a fault now shows vec 1, the debug unit's bits and the stack-limit bit next to its
             * WATCHDOG record, which is what separates "the fault's tail could not run with the interrupts off"
             * from "the exception was never recovered" (docs/INCIDENTE_V3595_2026-12-27.md, punto 6). Read before
             * the memset, like the pair above: the only ordering this block needs. */
            uint32_t pv = 0u, pd = 0u, pe = 0u;
            if (ok) {
                pv = fm1_crash.vec;
                pd = fm1_crash.dbg;
                pe = fm1_crash.emu & 255u;
            }
            memset(h, 0, sizeof *h);
            h->magic = FM1_CRASH_MAGIC;
            h->vec = 0xFFFFFFFFu;
            /* (FASE 1/3 2026-12-24) THE HANG IS ITS OWN INCIDENT: one add gives every reset its own number, which is
             * what the page's ID, the console and the boot announcement all read. It is computed from the pair taken
             * above, so the read of the record it replaces still happens before the record is zeroed. */
            h->count = fm1_cr_prev[0] + 1u;
            h->stage = felucca_dbg.prev_stage;
            h->page = felucca_dbg.prev_page;
            h->reset = fm1_boot.p3_rst;
            h->uptime_ms = felucca_dbg.prev_frames;         /* (FASE 1/6) frames the LAST run drew: ui_frames is this
                                                             * boot's own counter and starts at 0 so the audio
                                                             * supervisor stays out of the bring-up */
            h->stk_used = fm1_top_stack_used();             /* (FASE 9) the hang's recorded stack high-water */
            h->icfg = ((uint32_t)(fm1_boot.wdt_con & 255u) << 8) | (pe << 16);   /* (FASE 1/3 P0) plus the replaced
                                                               * record's EMU, below the wdt byte's neighbours */
            h->early = pv;                          /* (FASE 1/3 P0) what the WATCHDOG does not spend, with what the
                                                     * record it replaces left there: its VEC, its DBG and its EMU */
            h->gx = pd;
            /* (v3.5.18) WHO STOPPED, IN THE RECORD'S OWN FOUR WORDS. A hang writes no branch trace, so etm[0..3]
             * carried nothing: the loop's last uptime, the audio halves it had then, the halves found at the reset and
             * whether the reset came from inside the audio ISR go there instead. */
            h->etm[0] = felucca_dbg.loop_ms;                /* the heartbeat is still the last iteration's value */
            h->etm[1] = felucca_dbg.loop_halves;
            h->etm[2] = felucca_dbg.halves;                 /* nothing has rendered since the reset: audio at the reset */
            h->etm[3] = felucca_dbg.prev_in_audio;
            /* (FASE 7/7 2026-12-27) THE TWO WITNESSES A HANG LEAVES, IN THE TWO WORDS IT NEVER USED. A hang takes no
             * CPU exception, so `emu` and `dbg` reached the record as zero and the nine photos of 2026-12-24 through
             * 26 could not say whether the millisecond clock and core 1 had outlived the loop. They say it now: `emu`
             * is how many TIMER5 ticks ran after the loop's last heartbeat (zero: the clock stopped with the loop),
             * and `dbg` is core 1's mailbox pass count, which does not move when core 1 is parked or faulted. This is
             * the pair tools/fm1_crash.py stop_class() and crash_info.h cr_stop_class() already decode. */
            h->emu = felucca_dbg.timer_irqs - felucca_dbg.loop_t5;   /* TIMER5 ticks after the loop's last iteration */
            h->dbg = fm1_c1_beat;                                    /* core 1's mailbox passes: 2 means it is not running */
            /* FULL IS THE LAST STORE, the same rule the RAM block follows: a reset that lands in the middle of this
             * block then reads as a partial capture instead of a complete record of words nothing wrote. It used to
             * be set with the other flags because the copy that followed wrote it whole; filling the record in place
             * makes that ordering this branch's own to keep. */
            h->nested = FM1_CR_FULL | cr_marks;             /* (FASE CRASH 3/3) plus the family the marks name */
            fm1_crash_log_add(h);                           /* its own record: no copy, just the ordinal */
        }
    }
    /* (FASE 2/4 2026-12-27) CORE 1'S BEAT IS CLEARED BY CORE 1, NOT HERE, AND THE REASON IS BYTES: this module is
     * `core + unattributed`, which has single-digit bytes free and a hard cap; the store belongs in the second core's
     * own entry (.c1_text, RAM code) where it costs nothing of the image. The record block above has already read the
     * value the dead run left, and audio.c moved the counter to .noinit for exactly that. */
    fm1_input_init();
    /* (v3.5.43) THE RECORD'S FLAGS AS ONE TEXT, BUILT WHERE THERE IS ROOM. The red page composed this with a nested
     * ternary and five constants of its own; adding the interrupted SP's class (SP^ and SP!) put `graph (the pages)`
     * 10 B over its cap on the target build (117 010 of 117 000, measured). The texts live in `core + unattributed`
     * (140 B free) -- where this file's crash writers lived before FASE 10 moved the page -- and the page pays one call.
     * Every combination keeps its own words: a second fault reads 2ND, a capture that did not finish reads PART, and
     * the two SP classes read SP^ (the fault arrived on the supervisor stack: an ISR, or a fault inside the handler) and
     * SP! (the pointer was in neither stack: a real loss). noinline: inlined back into the page it would defeat the move. */
    fm1_adc_init();
    panel_init();
    /* (v3.4.13) THE REPORT IS NOT LOST WHEN THE UNIT REBOOTS. The crash page was the only place the record was
     * ever shown, and it lives for seven seconds before the reset that ends it: a photo taken late, or a fault
     * that reset again while the page was up, left the owner with screens that said nothing. The record stays in
     * .noinit across the reset, so the boot that FOLLOWS a fault or a watchdog hang shows it again -- same two
     * pages, same incident id -- before anything else touches the panel. Not shown after a plain power-on or a
     * long-press reset: those did not follow a fault, and a record from days ago is not news. The page is drawn
     * once per incident (count vs crash_seen) and at most twice per boot loop (crash_rounds), so a boot loop cannot
     * spend nine seconds a round on it -- and, unlike the old `early` test, a FIRST silent reboot keeps its page. */
    /* ONLY THE HANG IS UNAMBIGUOUS. A watchdog reset means the last run stopped without taking a vector, and
     * the log the block above just wrote (slot 0) says where: stage, page, home, frames drawn. A reset that
     * follows a fault is SOFT, and so is the one an update asks for, so SOFT is not evidence of anything: the
     * fault's own two pages are its report, and this screen does not repeat an old one at every power-on. */
    /* (FASE CRASH 3/3) A FAULT'S RECORD KEEPS THE FAMILY TOO, and only when this boot follows a fault: SOFT is the
     * reset a fault ends in (the comments above), while a power-on would stamp a record that is not from this run. */
    /* (FASE 1/3 2026-12-24) THE MARKS GO INTO EVERY RECORD THAT SURVIVED, NOT ONLY A SOFT ONE. They were stamped only
     * when this boot followed a SOFT reset (the one a fault ends in), so a run that died with the flash window open and
     * came back with any OTHER cause -- a supply glitch that left RAM intact is exactly that -- had its two bits read,
     * cleared and thrown away in the same line: the evidence of the most expensive window was lost by the boot that
     * found it. `magic` is the only condition that matters: if it is valid, the record IS the previous run's, and the
     * marks describe how that run ended. */
    if (fm1_crash.magic == FM1_CRASH_MAGIC)
        fm1_crash.nested |= cr_marks;
    /* (FASE 5/10 2026-12-25) ONE RULE, AND THE WATCHDOG BRANCH IS GONE. It tested the reset and the record's vector and
     * asked nothing else, so a cold `.noinit` drew a hang page with no incident and a boot loop redrew the same one. The
     * hang record is in `fm1_crash` by now -- the block above wrote it, with its own number -- so `cr_boot_show` answers
     * for both kinds with the two facts that do not overlap, and one call site draws whatever it is. That is 30-odd bytes
     * given back in the module that had none, spent on the watchdog below. */
    if (cr_boot_show(&fm1_crash, crash_seen, crash_rounds)) {
        /* (FASE 1 2026-12-22) A FAULT'S OWN PAGE IS SHOWN AGAIN BY THE BOOT THAT FOLLOWS IT. The page lives 3.5 s and
         * ends in a reset, and it was the only place a fault record was ever shown: a page drawn with the panel off
         * (MENU > SCREEN OFF: the wake is one register write, but the backlight is not up in the first frame), a photo
         * taken late, a second fault during the hold, or a unit that lost power had no second chance at it -- the owner
         * saw a reboot and nothing else. The record is in .noinit and this boot has not seen its count yet
         * (boot_leds, below, consumes it), so the same page, once, with the same incident id. `early` still skips it:
         * a boot loop cannot spend five seconds a round here. */
        crash_rounds++;                           /* the guard cr_boot_show() reads: two pages per boot loop */
        crash_show(&fm1_crash);
        crash_hold(2800u);
    }
    splash_step();
    felucca_init();
    crash_rounds = 0u;                        /* (FASE 1) the UI is up: this boot loop is over */
    master_boot();
    kb_boot_hold = 1;                         /* #137: no notes from the keys before the UI (seq.c keyboard_block) */
    audio_boot_hold();                        /* (1.4.12) silence through the interrupts-off stages: armed by default
                                               * for every other caller, held here until audio_fade_in() below. (FASE 2)
                                               * BEFORE audio_init, not after it: fm1_audio_init starts the engine and
                                               * unmutes the output stage (pc6) 25 ms later, and it renders those 25 ms
                                               * through audio_block -- with the gate armed it advanced the 27 ms fade to
                                               * 92 % on the very block before the unmute, so the open amp met a DAC
                                               * already 92 % in and the fade it exists for was spent behind a mute. Held
                                               * first, every block of the bring-up is exact digital silence and the
                                               * unmute lands on zeros whatever the codec's own offset does. */
    audio_init();
    splash_step();
    usb_start();
    splash_step();
#if FELUCCA_UART
    uart_midi_init();
#endif
    boot_leds();
    timer5_start();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u) {
        panel_setup();                        /* OCT- + OCT+ held at power-on */
        settings_save();
    }
#if FELUCCA_DUAL_CORE
    /* (0.6.71) the second core, unless REC is held at power-on (one core this session: mc_off), a boot failed (a second
     * would enter UBOOT), or it was given up / beside a crash since power-on (hal/fm1_multicore.h fm1_mc_bar). Its entry
     * word is in the protected top of RAM: opened for it, interrupts off (up to 20 ms: under the splash)
     * (QG-1 v1.5) MENU > CPU MODE decides the request: AUTO keeps the power-on key as the session's opt-out (what it
     * has always done), DUAL CORE asks for the second core whatever that key does, SAFE SINGLE never starts it. In
     * every mode a core that has failed still wins: fm1_mc_barred() (given up or beside a crash since power-on) and a
     * failed boot are never overridden, so no setting can force a core that did not come up. */
    mc_off = (uint8_t)(ui_cpu_mode == 2u ||
                       (ui_cpu_mode != 1u && (fm1_in.buttons >> panel.btn[B_REC]) & 1u));
    if (!mc_off && !bootguard.failed && !boot_safe && !fm1_mc_barred()) {
        fm1_irq_off();
        fm1_guard_unlock_top();
        fm1_mc_start();
        fm1_guard_lock_top();
        fm1_irq_on();
    }
#endif
    /* (FASE 3) THE OUTPUT OPENS HERE, ON ZEROS. Everything above ran with the DAC silent: the unmute inside
     * fm1_audio_init happened on zeros, and the second core's start (interrupts off) dropped its halves on
     * zeros too. From this line the master ramps 0 -> full in ~27 ms, which lands inside the splash's hold. */
    /* (FASE 4 2026-12-11) AND THE STAGE GETS ITS OWN WINDOW. audio_fade_in_settled holds the digits at exact
     * zero for BOOT_SETTLE samples (~46 ms) with the output stage ALREADY open, then runs the same 27 ms ramp: a
     * codec or an amplifier whose bias is still walking to its operating point thumps on its own, and a ramp over
     * the signal cannot hide a step that is in the hardware. The splash lasts seconds, so this costs no boot time
     * and no key press waits for it -- the first note after the boot finds the stage open and the gain at unity. */
    audio_fade_in_settled();
    /* (v2.9.7) THE BOOT RUNS UNDER THE PICTURE, one stage a frame. The splash already painted itself as
     * the earlier stages finished, but the three that reach the flash -- the autosave's read, the TAKES
     * reel and the session's dice -- all ran before the animation took a single step, so the picture sat
     * on its first frame for the whole SPI read. They are now the loop's own work: a frame is written,
     * then one stage runs, then the next frame. The order of the stages is untouched (autosave, reel,
     * dice: the dice still mixes the ticks of a boot that has read the session), and the clock is still
     * the one that starts at the first pixel, so nothing is added to the boot's length -- the work moves
     * into the frames that were already being waited for. A stalled clock still runs every stage once,
     * after the loop: no path leaves the music unread. */
    {
        uint32_t n, stage = 0u, now;
        uint32_t span = ui_splash == 2u ? 0u : ui_splash == 1u ? SPL_SHORT : SPL_WRITE + SPL_HOLD;
        uint32_t el = (fm1_micros() - spl_t0_us) / 1000u;
        if (ui_splash == 0u && el + SPL_FADE > span)
            span = el + SPL_FADE;
        /* (1.4) The bound follows the span. It was a flat 600 steps of 4 ms (2.4 s) while STARTUP SPLASH FULL
         * runs SPL_WRITE + SPL_HOLD (4.5 s): the loop stopped 2.1 s before the art was written, so the boot
         * handed over to HOME with the signature half drawn -- a short splash whatever the menu said. */
        for (n = 0; n < span / 4u + 400u; n++) {
            /* (v3.5.44, FASE 2) THE BOOT WAS NEVER FED TO THE WATCHDOG, AND IT IS THE ONE PATH THAT RUNS FOR SECONDS.
             * fm1_cstart arms the reset-mode watchdog (32 s during the boot, 8 s from the loop's first line) and the only
             * feed before the main loop starts was at the TOP of that loop: from the arm to that first iteration nothing
             * kicked it. This loop alone runs span / 4 + 400 frames of 4 ms (up to 6.1 s with STARTUP SPLASH FULL), each
             * one a full-screen write, and a frame also runs one of the three flash stages -- the autosave's read, the
             * TAKES reel and the session's dice. A slow NOR read on a worn part adds to that, and a boot that passes 8 s
             * resets itself, twice, and then goes to UBOOT: a unit that restarts with nothing touched and nothing on the
             * screen, which is the report this phase exists for. One kick per frame turns an unbounded total into a bound
             * of one frame plus one flash stage, and costs one call in the module that has 38 B free. */
            fm1_wdt_feed();
            if (stage == 0u) {
                autosave_boot(boot_clean);              /* (1.2) the last session's music; (P0) a safe boot leaves it 0 */
                stage = 1u;
            } else if (stage == 1u) {
#if FELUCCA_FLASH
                reel_boot();                            /* (1.0-GW TAKES v2) the TAKES reel and its SET */
#endif
                stage = 2u;
            } else if (stage == 2u) {
                session_dice(fm1_ticks() ^ (uint32_t)fm1_adc_read(FM1_ADC_BATT) << 16);  /* (JIANT 0.4) */
                stage = 3u;
            }
            now = (fm1_micros() - spl_t0_us) / 1000u;
            splash_write(now);
            if (stage >= 3u && now >= span)
                break;
            fm1_delay_ms(4);
            master_poll();                              /* (MIDI IN plays under it) */
        }
        if (stage < 1u) {                               /* a stalled clock: the frames are over, the boot is not */
            autosave_boot(boot_clean);                  /* (P0) the same flag as the frame's own stage */
            stage = 1u;
        }
        if (stage < 2u) {
#if FELUCCA_FLASH
            reel_boot();
#endif
            stage = 2u;
        }
        if (stage < 3u)
            session_dice(fm1_ticks() ^ (uint32_t)fm1_adc_read(FM1_ADC_BATT) << 16);
    }
    kb_boot_hold = 0;
    lcd_fill(0, 0, 240, 240, T_BG);
    scrn.idle = fm1_ms;                        /* (MENU > SCREEN OFF: from here) */
    /* (FASE 3/10 2026-12-28) THE MESSAGE FOR A SAFE BOOT IS BACK. It was removed on 2026-12-26 because the text and
     * its call pushed `voice + mod` 8 B over a cap that has no `--allow-growth`; the module is re-baselined since the
     * budget fix of v3.6.9 and has 202 B free, so those 28 B fit with room. A unit that comes up on its defaults after
     * a failure now says why, instead of only being up. */
    if (boot_safe)                             /* (P0) after the picture is the UI's: the unit says why it is on its
                                                * defaults instead of the session it had (the boot after a failure) */
        ui_message("SAFE BOOT");

    /* (FASE INDEPENDIENTE 1 2026-12-26) THE BOOT IS OVER: THE WATCHDOG GOES BACK TO ITS 8 s CONTRACT, the one every
     * stage of this loop feeds. The long period above exists so that no bring-up can reset the unit; from here a hang
     * is a hang and the record the next boot writes says where it stopped. Two calls, one constant each: no new state. */
    fm1_wdt_arm(0x0D);
    for (;;) {
        uint32_t m = fm1_ms;
        /* (v3.5.18) THE LOOP'S HEARTBEAT. Two stores per frame, and after a watchdog reset they answer the one
         * question a hang leaves open: the loop stopped at this uptime, with this many audio halves rendered. */
        felucca_dbg.loop_ms = m;
        felucca_dbg.loop_halves = felucca_dbg.halves;
        felucca_dbg.loop_t5 = felucca_dbg.timer_irqs;   /* (FASE 7/7) the clock as the loop saw it: the hang record
                                                         * compares it with the clock found at the reset */
        fx_rev_service();                      /* (this round) a reverb model change's clear: here, off the ISR */
        /* (FASE 5/10 2026-12-25) A FROZEN MILLISECOND CLOCK MUST NOT BE FED FOREVER.
         * The wait at the bottom of this loop breaks at its ceiling and writes stage 10 (STALL) when `fm1_ms` did not
         * move. Until this line, the loop then fed the watchdog and went on: a timer that stopped left a live unit with
         * a fed watchdog, a frozen picture and no reset -- the one class of the owner's report that leaves NO evidence,
         * because the boot that would write the record never happens.
         * One feed is skipped per stalled frame, never more: a single late frame (a flash operation holding the timer)
         * skips one of ~60 feeds a second and nothing else, while a clock that stopped skips every one and the watchdog
         * does its job in 8 s. The record the next boot writes carries `stage = 10`, so the page says STALL instead of
         * nothing. No new variable and no counter: the stage the loop already writes is the test. */
        if (felucca_dbg.stage != 10u)
            fm1_wdt_feed();
        usb_retry(fm1_ms);
        /* (P1 FASE 2/12) THE SECOND CORE COMES BACK. Nothing else ever called fm1_mc_start() again: a single
         * 8 ms job (fm1_mc_wait) cost the session half its CPU, silently, and the watchdog could not see it.
         * The body is in fx.c (this module has 26 B); here it is one call, paced there at 3 s. */
        fm1_mc_revive(m);
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {
            int32_t b = fm1_adc_read(FM1_ADC_BATT);     /* battery: slow IIR */
            if (b > 0)
                song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
        }
        master_poll();
        cpu_mode_step();                           /* (FASE 3) MENU > CPU MODE asked for a start / a stop */
        {   /* OCT- + OCT+ held 5 s: enter UBOOT with RAM intact (debug / update); a countdown
             * shows from 2 s over the whole screen (the menu and the dialogs too: ui_draw), letting
             * go cancels it */
            static uint32_t t0;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (ui.uboot) {
                    ui.uboot = 0;
                    ui.force = 1;                       /* what the countdown covered */
                    ui_message("UPDATE CANCELLED");
                }
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != ui.uboot) {
                    ui.uboot = (uint8_t)left;
                    ui.force = 1;
                }
            } else if (fm1_ms - t0 > 5000u) {
                uboot_from_loop("UBOOT", 0u);
            }
        }
#if FELUCCA_OTA
        ed_service();                                   /* web editor SysEx */
        ota_service();                                  /* M-UPGRADE handshake */
        if (usb.ota_req) {                              /* M-UPGRADE upgrade command */
            usb.ota_req = 0;
            panic_req = (1u << NTRK) - 1u;               /* every track (bit per track) */
            scr_wake_now();                             /* (its progress on the screen) */
            if (flash_ok)
                ota_session();                          /* returns only if nothing was committed */
            lcd_fill(0, 0, 240, 240, T_BG);
            ui.force = 1;
        }
#endif
        if (usb.uboot_req) {                            /* SysEx F0 22 24 35 7D F7 from the host */
            uboot_from_loop("UBOOT (USB)", 20u);
        }
#if FELUCCA_CDC
        cdc_task();
#endif
        felucca_dbg.ui_frames++;
        dbg_evt_page(ui.page, &felucca_dbg.page);      /* (FASE ADICIONAL 3/4) the page changed: a breadcrumb */
        felucca_dbg.home = ui.home;
        /* (v3.5.18) THE STAGE THE FAULT LANDED IN, ONE PER STEP OF THE IDLE LOOP. The owner's report is a reset at
         * random moments with no note playing, and the record only said stage 1, 2 or 9 for the whole frame: a fault
         * inside the flash read of the bank refresh and one inside ui_draw were the same number. These are stores to
         * a .bss word the fault tail already copies, so the red screen and `crash` now name the step. */
        felucca_dbg.stage = 1;                        /* 1 INPUT */
        ui_input();
        felucca_dbg.stage = 2;                        /* 2 SAVE: the queued saves, RAM or flash */
        settings_poll();                              /* queued settings save: only while stopped */
        autosave_poll();                              /* (1.2) the music, stopped and idle: project.c */
#if FELUCCA_FLASH
        reel_save_poll();                             /* (1.0-GW TAKES v2) the TAKES reel, the same way */
#endif
        felucca_dbg.stage = 3;                        /* 3 SONG: the pollers that touch the song and the reel */
        mutate_poll();                                /* (JIANT 0.6.43) MUTATE on the bar: project.c */
        song_poll();                                  /* the song: the next section staged, the music back after it */
        msc_tick();                                   /* (FASE 6) the morph between two scenes, walked */
        /* (v3.5.18) THE BANK REFRESH RIDES ON THE SONG STEP. It had a code of its own (4 FLASH) for the one flash
         * read the loop makes, and that store was the last bytes the core module did not have. A fault in it is
         * still named -- 3 SONG -- and the step is the one that touches the song, the reel and the bank. */
        graph_bank_refresh();                         /* (v3.5.13) the project bank's names, read here: the
                                                       * drawing functions never touch the flash (case A) */
        ui_leds();
        felucca_dbg.stage = 5;                        /* 5 DRAW: the page, its graph and the blit */
        ui_draw();
        /* (FASE 2 2026-12-22) NO MORE "DECORATION YIELDS TO A LATE FRAME". This block measured the frame and set
         * ui.late, and ui_being.c dropped the visualizer's band, its dust and the corner giant while it was set:
         * the Milky Way blinked on and off with the frame timing (about a second visible, then gone, then back),
         * which is the report. The scene is drawn on every frame now and the pacing below is what protects the
         * loop; the measurement it took bought a flicker and 30 B in the tightest module. The `late` field was
         * removed from `ui` in the same phase: it had no reader left, and dead state is a trap for the next change. */
        felucca_dbg.stage = 9;                        /* 9 WAIT: the idle spin to the next frame */
        {   /* ~60 UI frames/s at most */
            uint32_t wms = fm1_ms, spins = 0u;
            /* (v3.5.18) THE WAIT HAS A CEILING, AND THAT IS THE ONE HANG THIS LOOP CAN CAUSE BY ITSELF. The owner's
             * reset comes at random moments with no note playing, which is what a watchdog reset from right here
             * looks like: the spin leaves only when fm1_ms moves, and fm1_ms is a counter the millisecond timer
             * advances. A lost timer interrupt, a timer that a flash operation holds, or a wrap the comparison
             * misreads and the loop waits for a clock that will not come -- the watchdog then resets the unit and
             * the red screen never appears, because a hang writes no fault. One million spins is tens of
             * milliseconds: past it the frame is drawn anyway, the step is named STALL, and the instrument keeps
             * running instead of rebooting. */
            while (fm1_ms - m < 15u && ++spins < 1000000u) {
                /* (FASE 4/9) ONE SERVICE PER MILLISECOND, NOT PER SPIN. The wait below spins thousands of times
                 * between two frames; fx_rev_service() and ed_service() were called on every one of them. Both
                 * are polled work with no deadline under a millisecond, and the loop already wakes for input at
                 * once and for timers here: the same calls now run with the input pass, so an idle wait only reads
                 * the two flags. The audio ISR is untouched and still preempts this loop. */
                if (fm1_input_pending() || fm1_ms != wms) {
                    fx_rev_service();          /* (this round) between blocks: the clear is ready before the next */
                    ui_input();
                    wms = fm1_ms;
#if FELUCCA_OTA
                    ed_service();               /* editor replies without waiting for the next frame */
#endif
                }
            }
            if (fm1_ms - m < 15u)
                felucca_dbg.stage = 10;               /* 10 STALL: the wait hit its ceiling, the clock did not move */
        }
    }
}

/* (v3.4.13) ONE CLEARING LOOP, NOT FOUR. .bss, the pool, the low buffers and the cold RAMTEXT tail were walked by
 * the same four lines written out four times in the boot. noinline on purpose: a copy per call site is exactly what
 * this removes, and this runs once, before the first frame, where a call costs nothing. */
static __attribute__((noinline)) void zero_range(uint32_t *a, uint32_t *b)
{
    while (a < b)
        *a++ = 0;
}
/* (v3.4.13) AND ONE COPY LOOP, NOT FOUR. .data, the RAM code and the two RAM-resident blocks below (the second
 * core's loop and core 0's hot audio) were copied by the same four lines written out four times. Same reason for
 * noinline: it runs once, at boot, before the first frame, and the copies are what this removes. */
static __attribute__((noinline)) void copy_ram(const uint32_t *load, uint32_t *dst, const uint32_t *end)
{
    while (dst < end)
        *dst++ = *load++;
}

void fm1_cstart(void)
{
    uint32_t p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    /* (FASE INDEPENDIENTE 1 2026-12-26) 32 s DURING THE BOOT, NOT 8. This is the second statement of the boot, and the
     * first kick is inside the splash loop: everything in between runs on the watchdog's own clock with no feed -- the
     * .bss and pool clears, the panel's init sequence, the flash reads, the crash page that survives a reset (its 2.2 s
     * hold is fed), the splash paint, the engines' boot and the audio start. Eight seconds is the contract of the MAIN
     * LOOP, not of a bring-up that a worn NOR part or a slow DAC can stretch, and a boot that passes the window resets
     * itself before it ever draws HOME: the splash comes back, and the run after it starts from the same place. That is
     * the shape of the report this phase is about. 0x0F is the chip's longest period (32 s), so the boot cannot be the
     * thing that trips it; the loop arms the 8 s contract below, once the unit is up and feeding every frame. */
    fm1_wdt_arm(0x0F);
    fm1_core1_stop();                           /* (0.6.71) a second core a reset left running would read the RAM
                                                 * cleared below */
    fm1_irq_init();
    zero_range(_bss_start, _bss_end);
    zero_range(_pool_start, _pool_end);
    zero_range(_low_start, _low_end);
    /* (2.5.0) the cold buffers in the RAMTEXT tail: SRAM comes up undefined, so they are cleared here like .bss.
     * 8 976 B, once, on the same path that already clears 312 KiB of pool and 31 KiB of lowbuf. */
    zero_range(_rd_start, _rd_end);
    /* (P0 2026-12-26) THE GUARD'S DECISION MOVED HERE, AFTER THE CLEAR, FOR ONE REASON: ITS ANSWER IS KEPT IN .bss
     * (`boot_safe`), and the clear above would have wiped it. The decision itself is bootguard.h (bg_step), where
     * tests/bootguard_test.c drives every transition on the host. Not a threshold moved: the count and the UBOOT
     * entry are the ones that were here -- what changed is that the FIRST failed boot now lands on the defaults
     * instead of on the restored session that failed, and that reaching UBOOT clears the counter. */
    /* (2026-12-26) AND A HANG COUNTS EVEN WHEN THE RUN HAD ALREADY LIVED ITS 30 s. A watchdog reset means the last
     * run stopped without taking a vector; the loop had cleared `pending` long before (that is what reaching 30 s
     * means), so a unit that hangs at minute five was treated as a clean boot and restored the session that hung.
     * The reset cause is the evidence: a WDT reset arms the guard exactly as a fault before the mark does, and the
     * second hang in a row goes to UBOOT, the only path out of a state that keeps hanging. Only the cause is read,
     * never refused, and an intentional reset never has this bit: that one is a core reset, SOFT. The whole
     * ambient set (watchdog, VDDIO low, VCM, 1V2) arms it, because a supply glitch leaves the RAM that holds a
     * page or a session half written just as a hang leaves the loop stopped -- and a reset nobody asked for is,
     * by the guard's own definition, a boot that failed. */
    /* (2026-12-26, RIESGO ABIERTO Y CERRADO) LA CAIDA DE UN RIEL NO ES UN FALLO DEL FIRMWARE, Y NO CUENTA. La regla
     * anterior armaba el guardian con CR_RST_AMBIENT entero -- watchdog, VDDIO bajo, VCM, 1V2 -- y eso tenia un precio
     * que el propio enunciado del guardian prohibe: dos caidas de alimentacion seguidas llevaban la unidad a UBOOT, que
     * es una pantalla negra en un equipo sano. El guardian existe para salir de un fallo que se REPITE porque el codigo
     * lo repite: un cuelgue (watchdog) o una falla (el camino de abajo). El riel esta afuera de esa definicion: la
     * bajada queda en el registro -- las cuatro bits de P3_RST, el log del cuelgue y la pagina -- como evidencia, pero
     * no suma un fallo. La consecuencia queda escrita y probada: un equipo que se reinicia por alimentacion arranca
     * normal, no en defaults y no en UBOOT; el que se cuelga dos veces seguidas si llega a UBOOT, que es lo que el
     * guardian promete. Un solo bit decide (WDT), y el riel limpia lo que el arranque anterior dejo armado. */
    if (fm1_boot.p3_rst & CR_RST_WDT)
        bootguard.pending = 1;                       /* a hang: the firmware's own, counted */
    else if (fm1_boot.p3_rst & (CR_RST_VDDIO | CR_RST_VCM | CR_RST_1V2))
        bootguard.pending = 0;                       /* a rail: recorded, never counted */
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    {
        int bg = bg_step(&bootguard.pending, &bootguard.failed);
        if (bg == BG_UBOOT)
            fm1_enter_uboot();                  /* M-Flasher's path: no panel, no backlight, no firmware on screen */
        boot_safe = (uint8_t)(bg == BG_SAFE);
    }
    /* (FASE 1/6 P0 2026-12-26) AND THE RUN IS ARMED AS PENDING, WHICH NOTHING DID. bootguard.h states that fm1_cstart
     * leaves `pending` up and that only a run which reaches its first 30 s clears it (the loop's own line, below). The
     * store that RAISED it did not exist anywhere in the firmware: the only three writes were the clear at 30 s, the
     * clear for an intentional reset and the header's own bookkeeping. So the flag read 0 on every boot, `bg_step`
     * answered BG_GO every time, and the whole guard was dead code: a unit resetting every two seconds counted no
     * failure, never took the safe boot (no session restore, no second core) and never reached USB update mode -- it
     * simply retried the same broken session forever, which is what the owner has been describing. One store here
     * connects the rule the header already states. A run that reaches 30 s clears it; a run that dies before that
     * leaves it up, and the next boot is the safe one. */
    bootguard.pending = 1;
#ifdef FELUCCA_BOOT_LZ4                     /* (3.3.40) the boot block packed: tools/bootpack.py measures and writes it */
    {   /* BOOT_LZ4 is [rt_len][data_len][rt_clen][data_clen], four u32, then the two streams; each expands into
         * the RAM it belongs to. The lengths are what the block must come out as, the stream lengths are how the
         * blob is split (tools/bootpack.py --write and --verify read them the same way). */
#include "boot_blob.h"
        extern void lz4_boot_expand(uint8_t *, const uint8_t *, uint32_t);      /* lz4_tab.c: void, not a status */
        lz4_boot_expand((uint8_t *)_rt_start, BOOT_LZ4 + 16, BOOT_LZ4_RT_CLEN);
        lz4_boot_expand((uint8_t *)_data_start, BOOT_LZ4 + 16 + BOOT_LZ4_RT_CLEN, BOOT_LZ4_DATA_CLEN);
    }
#else
    copy_ram(_data_load, _data_start, _data_end);
    copy_ram(_rt_load, _rt_start, _rt_end);       /* flash driver code that must run from RAM */
#endif
#if FELUCCA_DUAL_CORE
    copy_ram(_c1t_load, _c1t_start, _c1t_end);    /* (0.6.71) the second core's waiting loop (hal/fm1_multicore.h) */
#endif
    copy_ram(_hot_load, _hot_start, _hot_end);    /* (0.6.78) core 0's hottest audio code (core.h HOTRAM) */
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    {   /* (FASE 3/9) paint the stacks from the bottom up to here, once: the untouched pattern is the headroom
         * the run has left, which `stack` prints and a crash record carries. After .bss is zeroed and the
         * guards are on, before anything deep runs, so the paint starts at the virgin stack. */
        uint32_t here = (uint32_t)(uintptr_t)&here;
        fm1_stk_paint(here);
    }
    fm1_main();
    for (;;)
        ;
}

/* (v3.5.43) THE RECORD'S FLAGS AS ONE TEXT. The page used a nested ternary over four flags with five constants of its
 * own; the interrupted SP's class made that chain 10 B larger and the target build put `graph (the pages)` 10 B over its
 * cap. The text moved out of the page then, and it lives in the page's own file now (ui_dxb_crash.c, FASE CRASH 4/1):
 * that file is its only reader, and main.c was paying 76 B of `core + unattributed` for a call made from elsewhere. */
