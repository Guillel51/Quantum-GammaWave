/* SPDX-License-Identifier: GPL-3.0-only */
/* (JIANT 0.6.71) The AC79's second core, for the audio render (fx.c mix_block: some synth tracks on it).
 * What starts it and what keeps it safe comes from Melodee (github.com/keremimo/melodee, GPL-3.0) and fm1-x0x
 * (github.com/charlesvestal/fm1-x0x, GPL-3.0), who worked it out on the device from the AC79 SDK (its EnableOtherCpu
 * and startup): this is JIANT's own version of it.
 *
 *   fm1_mc_start()   at boot, before fm1_guard_lock_top: core 1 out of hold into fm1_c1_entry (crt0.S); 1 = it answered
 *   fm1_mc_run(f,a)  core 0 (the audio ISR): hand it f(a); 1 = taken, fm1_mc_wait before touching what f works on
 *   fm1_mc_wait()    0 = done; -1 = it read a wrong job, faulted or did not finish: held for good, core 0 does the work
 *   fm1_mc_hold()    stop it for good (MENU > CORES 1, a fault)
 *
 * Start: its interrupt bank all off, its entry address in the word the chip starts it from (0x01C7FFF8, in the
 * protected top of RAM: before fm1_guard_lock_top), bit 3 of 0x10008 held while it starts, C1_CON (0x1EEE004) bit 3
 * set and bit 1 cleared. It boots through the chip's ROM, which the PC limits refuse: open until it reports in.
 *
 * Units that cannot run it (Melodee #17 / #21, fm1-x0x #10): on some FM-1s core 1 now and then reads a word of RAM
 * wrong (0x00200000 where it holds 0), more often under load. So it runs a job only when the job's check word (the
 * function, the argument and the job's number) matches what it read, and keeps the count of the jobs it finished in a
 * register; anything else it counts (mb.bad) and core 0 holds it at the first one. A fault of core 1 is caught in
 * fm1_irq.h (fm1_core1_fault). Once it was given up, or core 0 crashed while it worked (fm1_mc_bar), every boot plays
 * on one core until the unit is switched off.
 *
 * Its waiting loop is in RAM (.c1_text, app.ld): idle it never fetches from the flash; it works only for the audio ISR, which
 * waits for it before it returns, and core 0 turns the flash off only with interrupts off. Both cores share the
 * caches: csync orders what each publishes. */
#pragma once
#define FM1_MC_HDR 1         /* (v3.5.12) hal/fm1_flash.h knows the mailbox exists (fl_enter refuses while a job runs) */
#include <stdint.h>
#include "fm1_mc_selftest.h"
#ifdef FM1_MC_HOST
/* (FASE 2/3 2026-12-27) THE MAILBOX'S WORDS AND ITS ONE PREDICATE, ON A HOST. hal/fm1_irq.h is pi32v2 assembly
 * (`cnum`) and this header writes registers, so neither compiles on x86 and the protocol had no executable test:
 * the checks were source-text (tests/mc_busy_test.py, mc_wait_bound_test.py). With FM1_MC_HOST the test supplies
 * the clock and the sync and gets the struct, `fm1_mc_on` and fm1_mc_job_busy() -- the exact predicate the audio
 * path (felucca.c FELUCCA_MC_BUSY) and the flash window (fm1_flash.h fl_enter) ask. No byte of the image: the
 * branch is a build of the test, not of the firmware. */
extern uint32_t fm1_mc_ticks_host;
#define FM1_C1_SYNC() __asm__ volatile("" ::: "memory")
#define FM1_C1_T4() (fm1_mc_ticks_host)
#else
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_cc.h"
#include "fm1_stack.h"                          /* (FASE 3/4 2026-12-28) the paint and the report of core 1's stack */

#define FM1_C1_CON (*(volatile uint32_t *)0x1EEE004u)
#define FM1_C1_SYNC() FM1_CSYNC()
#define FM1_C1_T4() (*(volatile uint32_t *)0x10804u)            /* TIMER4, 24 MHz */
#endif
#define FM1_C1_CHECK(fn, arg, job) ((uint32_t)(uintptr_t)(fn) ^ (arg) ^ (job) * 0x9E3779B1u)

/* (FASE 2/3 2026-12-25) A STOPPED TIMER4 MUST NOT HANG THE AUDIO ISR.
 * This wait was bounded by TIMER4 alone -- 8 ms against a clock that can stop. With T4 frozen the difference stays 0
 * forever, so the loop never ends inside fm1_alnk0_irq: the audio ISR does not return, the main loop does not run
 * again, and the watchdog resets the unit with both stopped together. That is exactly the family the capture of
 * 2026-12-24 could not tell apart from the flash window (HANG (WDT), LOOP 139924 ms, AUD+3), and it is the same
 * defect the flash driver had and fixed with a count (fm1_flash.h fl_wait_ready). Now this wait has both bounds: with
 * a healthy clock the 8 ms deadline ends it first; with a stopped clock the count ends it (~10 ms of passes at
 * 320 MHz) and core 1 is held instead of the whole unit. */
#define FM1_MC_WAIT_TICKS (24000u * 8u)          /* 8 ms: far past a block */
#define FM1_MC_WAIT_SPINS 200000u                /* the same order of time with no clock at all */

extern void fm1_c1_entry(void);
extern uint8_t _c1_stack_lo[], _c1_stack_hi[];
typedef struct {
    volatile uint32_t job, arg;                 /* core 0's: job + 1 hands fn(arg) over */
    void (*volatile fn)(uint32_t);
    volatile uint32_t check;
    uint32_t pad0[12];                          /* (each core's words on cache lines of their own) */
    volatile uint32_t alive, done, bad;         /* core 1's: started; the last job finished; jobs refused */
    volatile uint32_t job_us;                   /* (QG-1 v1.5) its last job, microseconds: it stamps it with the
                                                * shared TIMER4 around fn(arg) and publishes it before `done`, so
                                                * core 0 reads a finished job's figure, never one in flight (GLO >
                                                * MONITOR; console cpu2_job_us). Stays on core 1's cache line: the
                                                * struct is still 128 bytes, two lines, as it was */
    uint32_t pad1[12];
} fm1_mc_box_t;
static fm1_mc_box_t fm1_mc_box __attribute__((aligned(64)));
/* (0.6.73) TIMER4 from either core: fx.c times the parts.
 * (FASE 5/6 2026-12-26) ONE BODY, NOT TWO. FM1_C1_T4() and fm1_ticks() read the same register (0x10804); two copies of the
 * same 20-byte function were in the image because each file spelled the load itself. This one calls the other, and
 * fx.c keeps its MC_TICKS() call site. Measured: the duplicate vanished from the ELF (tests/target_budget and the
 * XIP delta of the phase). */
#ifdef FM1_T4_CNT                                    /* hal/fm1_time.h read first: its body is the same register */
static inline uint32_t fm1_mc_ticks(void) { return fm1_ticks(); }
#else
static inline uint32_t fm1_mc_ticks(void) { return FM1_C1_T4(); }
#endif
/* (QG-1 v1.5) core 1's last job in microseconds, or 0 if it has not run one yet (GLO > MONITOR, console). Written
 * before `done`, so a value read while `done == job` is that job's own figure */
static inline uint32_t fm1_mc_job_us(void) { return fm1_mc_box.job_us; }
static uint8_t fm1_mc_on;                       /* answering: core 0 may hand it work */
/* (FASE 1) IS CORE 1 RENDERING RIGHT NOW? The key scan (TIMER5) nests inside the audio ISR, and the pool it
 * would allocate from is exactly what core 1 may be reading through its parts' windows: seen from a nested
 * interrupt, `job != done` is a job in flight. voice.c asks this before it touches a window or a voice and
 * keeps the note for the next block start instead (voice_defer_flush, events_block), when core 1 is idle. */
/* (FASE 2/3 2026-12-27) A MACRO, BECAUSE TWO CALLERS HAVE OPPOSITE CONSTRAINTS. The audio path (felucca.c) and the
 * flash window (fm1_flash.h fl_enter, which lives in .ram_text, where the build refuses a call out of RAM) both ask
 * this question. As a `static inline` the compiler outlined it at -Oz -- `call fm1_mc_job_busy` into XIP failed the
 * RAM rule -- and as `always_inline` it grew `ui (the rest)` by 298 B (the callers that reach flash through
 * favorites.c). Expanded where it is written it is the same two loads and a compare the window wrote by hand, plus
 * the `fm1_mc_on` test it was missing, and no module gains code it did not already have. */
#define fm1_mc_job_busy() (fm1_mc_on && fm1_mc_box.job != fm1_mc_box.done)
static uint8_t fm1_mc_lost;                     /* why it stopped: 1 a wrong job, 2 a job not back, 3 a fault */
static uint32_t fm1_mc_max_ticks;               /* the longest wait for a job (TIMER4 ticks): MENU > ABOUT */

#ifdef FM1_MC_HOST
/* (P1 FASE 2/12 2026-12-29) THE LOSS, EXERCISED. `fm1_mc_wait` gives core 1 up when a job does not come back, and
 * until this phase nothing started it again: the unit ran the rest of the session on one core. The target path can
 * not be run here (registers, the second core), so the host gets the same three pieces the recovery asks of it --
 * hold, the bounded wait, and a start whose answer the test sets -- and tests/mc_revive_test.c runs the state
 * machine the image runs: a job that never returns, then the revive. */
static int fm1_mc_start_answer;              /* the test: what the next start answers (0: core 1 does not) */
static int fm1_mc_start_calls;               /* the test: how many starts were tried */
static int fm1_mc_barred_host;               /* the test: the barred latch (a fault beside core 1) */
static int fm1_mc_barred(void) { return fm1_mc_barred_host; }
static inline void fm1_mc_hold(void) { fm1_mc_on = 0; }
static int fm1_mc_start(void)
{
    fm1_mc_start_calls++;
    if (!fm1_mc_start_answer) {
        fm1_mc_on = 0;
        return 0;
    }
    fm1_mc_on = 1;
    return 1;
}
/* the same loop fm1_mc_wait runs below, on the simulated box and the test's clock */
static int fm1_mc_wait(void)
{
    uint32_t t0 = FM1_C1_T4(), w, n = FM1_MC_WAIT_SPINS;
    for (;;) {
        FM1_C1_SYNC();
        if (fm1_mc_box.done == fm1_mc_box.job)
            break;
        if (fm1_mc_box.bad || FM1_C1_T4() - t0 > FM1_MC_WAIT_TICKS || !--n) {
            fm1_mc_lost = fm1_mc_box.bad ? 1u : 2u;
            w = FM1_C1_T4() - t0;
            if (w > fm1_mc_max_ticks)
                fm1_mc_max_ticks = w;
            fm1_mc_hold();
            return -1;
        }
    }
    w = FM1_C1_T4() - t0;
    if (w > fm1_mc_max_ticks)
        fm1_mc_max_ticks = w;
    return 0;
}
/* (P1 FASE 2/12 2026-12-29) THE WAY BACK. fm1_mc_wait gives core 1 up after 8 ms -- or a bad read, or a fault -- and
 * fm1_mc_hold stops it and clears fm1_mc_on. Nothing else in the tree called fm1_mc_start again, so one slow block
 * (an autosave, a flash window, a preset that reloads a bank) cost the session half its CPU: every part and the
 * buses on core 0, and the watchdog blind because the loop kept feeding it. This is the bounded retry, called from
 * main context (fx_rev_service, once per pass), never from the audio ISR: a start waits up to 20 ms. It tries only
 * while the core is held after a recorded loss, once every 3 s of TIMER4 (unsigned, far under its 179 s wrap), and
 * clears the loss flag only when the start answers 1. */
/* (P1 FASE 3/12 2026-12-29) ONE BYTE, AND NO CLOCK READ. The first form kept a `static uint32_t` for the last attempt
 * and read TIMER4 -- a new 4-byte symbol the .bss snapshot could not account for, and instructions in the loop. The
 * second tried to pace on the audio halves count, which is not visible in every unit this file is compiled into (the
 * FELUCCA_FLASH=0 build said so: use of undeclared identifier 'felucca_dbg'). This one counts its own CALLS, and its
 * caller -- fx_rev_service -- runs once per pass of the main loop: 240 passes is about 4 s at the loop's rate. One
 * byte of RAM, no clock, and a lost core still comes back inside a few seconds. */
static uint8_t fm1_mc_revive_n;
/* (FASE 7/13 2026-12-29) HOW MANY TIMES IT CAME BACK. One byte, no new clock, no new counter to feed: it is the
 * count of successful starts after a recorded loss, so MENU > ABOUT can say "R n" beside CORES 2 and an operator can
 * tell a healthy session from one that loses and recovers core 1 over and over. Written only where a start was just
 * answered 1 (once per recovery), never per pass and never in the audio ISR. */
static uint8_t fm1_mc_revs;
static int fm1_mc_revive(void)
{
    if (fm1_mc_on || !fm1_mc_lost || fm1_mc_barred()) {   /* up, nothing lost, or barred by a fault */
        fm1_mc_revive_n = 0;
        return 0;
    }
    if (++fm1_mc_revive_n < 240u)               /* one attempt every ~240 passes (~4 s) */
        return 0;
    fm1_mc_revive_n = 0;
    if (!fm1_mc_start())
        return 0;
    fm1_mc_lost = 0;                            /* MENU > ABOUT says CORES 2 again; the next block hands the parts back */
    if (fm1_mc_revs != 0xFFu)
        fm1_mc_revs++;
    return 1;
}

#endif                                  /* FM1_MC_HOST */



#ifndef FM1_MC_HOST                    /* the test stops at the predicate: no registers, no entry, no waits */
/* carried across soft resets (a crash, the watchdog, an update), gone at power-off */
#define FM1_MC_BAR_MAGIC 0x3152414Au            /* "JAR1" */
typedef struct { uint32_t magic, barred; } fm1_mc_bar_t;
fm1_mc_bar_t fm1_mc_bar __attribute__((section(".noinit")));   /* (not static: no assumed zero start) */
static inline int fm1_mc_barred(void) { return fm1_mc_bar.magic == FM1_MC_BAR_MAGIC && fm1_mc_bar.barred; }
static inline void fm1_mc_bar_set(void) { fm1_mc_bar.magic = FM1_MC_BAR_MAGIC; fm1_mc_bar.barred = 1; }

void fm1_c1_main(void);
/* (FASE 7/7 2026-12-27) core 1's mailbox pass count, defined in audio.c: the hang record carries it in `rets`, so a
 * record can say whether the second core had stopped too. One increment per pass, no other reader in the loop. */
extern volatile uint32_t fm1_c1_beat;
void __attribute__((section(".c1_text"), noinline, noreturn, used)) fm1_c1_main(void)
{
    /* its stack limit in its own EMU bank (core 0's is at 0x1EEF0D0), the lowest 256 bytes left out, as Melodee sets it */
    uint32_t lo = (uint32_t)(uintptr_t)_c1_stack_lo + 256u, hi = (uint32_t)(uintptr_t)_c1_stack_hi - 1u, done;
    *(volatile uint32_t *)0x1EEF2D8u = hi;
    *(volatile uint32_t *)0x1EEF2DCu = lo;
    *(volatile uint32_t *)0x1EEF2E0u = hi;
    *(volatile uint32_t *)0x1EEF2E4u = lo;
    *(volatile uint32_t *)0x1EEF2D0u = (*(volatile uint32_t *)0x1EEF2D0u & ~((1u << 2) | (0x1Fu << 16))) | (1u << 3);
    done = fm1_mc_box.done;
    /* (FASE 2/4 2026-12-27) THE BEAT STARTS AT ZERO FOR THIS RUN, AND CORE 1 CLEARS ITS OWN COUNTER. It lives in
     * .noinit now so the boot that writes a hang record can read the dead run's last value; clearing it here is the
     * only place that costs no image byte (this function is .c1_text, RAM code). A unit where core 1 never starts
     * keeps the previous run's figure, and that is the one case the record's own `C1` field and fm1_mc_lost name. */
    fm1_c1_beat = 0;
    /* (FASE 6/6 2026-12-28) THE STACK IS PAINTED HERE, BY THE CORE THAT OWNS IT, AND THE REASON IS A CAP.
     * It was moved to core 0 (fm1_mc_start) to keep `.c1_text` untouched, and that cost 64 B in `core + unattributed`,
     * a module that sits exactly at its cap (60 700 / 60 700): it went +74 B over and the per-module gate refused the
     * build. `.c1_text` is RAM code, it is NOT part of any module's XIP code (budget.py counts no cap for it), and it
     * is placed in XIP right AFTER the packed boot block -- measured: `_c1t_load == _bb_end` and `.boot_blob` reads
     * 2 582 B packed in both builds. So the loop lives here, from the 256 B guard this function already sets in its
     * EMU bank up to the top, once per start of this core, and the boot block stays byte for byte as it was. */
    fm1_stk_fill((uint32_t)(uintptr_t)(_c1_stack_lo + FM1_C1_STK_GUARD), (uint32_t)(uintptr_t)_c1_stack_hi);
    fm1_mc_box.alive = 1;
    FM1_C1_SYNC();
    for (;;) {
        fm1_c1_beat++;                          /* (FASE 7/7) the liveness counter main.c writes into a hang record */
        uint32_t j = fm1_mc_box.job;
        FM1_C1_SYNC();
        if (j == done)
            continue;
        if (j == done + 1u) {
            void (*fn)(uint32_t) = fm1_mc_box.fn;
            uint32_t arg = fm1_mc_box.arg;
            if (fn && fm1_mc_box.check == FM1_C1_CHECK(fn, arg, j)) {
                uint32_t t0 = FM1_C1_T4();        /* (QG-1 v1.5) how long this job takes core 1 */
                fn(arg);                        /* (the work itself runs from the flash) */
                FM1_C1_SYNC();
                fm1_mc_box.job_us = (FM1_C1_T4() - t0) / 24u;   /* 24 MHz: microseconds */
                FM1_C1_SYNC();
                done = j;
                FM1_C1_SYNC();
                fm1_mc_box.done = j;
                FM1_C1_SYNC();
                continue;
            }
        }
        fm1_mc_box.bad++;                       /* a wrong read: refused, core 0 holds it */
        FM1_C1_SYNC();
        for (;;)
            ;
    }
}

static void fm1_mc_hold(void)
{
    fm1_core1_stop();
    fm1_mc_on = 0;
}

static inline int fm1_mc_run(void (*fn)(uint32_t), uint32_t arg);
static inline int fm1_mc_wait(void);

/* (QG-1 v1.8.7) Before core 0 hands it any audio, core 1 must show that it reads and writes
 * the shared mailbox correctly. `alive` only proves that it reached the loop; the known
 * failure of these units is a wrong 32-bit load under load. Eight fixed jobs with answers
 * computed on core 0 run here (boot, not in the ISR, a few hundred microseconds); one wrong
 * word and the core is held for good and the firmware plays on one core. */
static int fm1_mc_selftest(void)
{
    uint32_t j;
    for (j = 0; j < FM1_MC_SELFTEST_JOBS; j++) {
        uint32_t n = j + 1u;
        fm1_mc_selftest_prepare(fm1_mc_box.pad0, n);
        FM1_C1_SYNC();
        if (!fm1_mc_run(fm1_mc_selftest_run, (uint32_t)(uintptr_t)fm1_mc_box.pad0))
            return -1;
        if (fm1_mc_wait())
            return -1;                          /* held there already */
        FM1_C1_SYNC();
        if (fm1_mc_selftest_check(fm1_mc_box.pad0, n))
            return -1;
    }
    return 0;
}

static int fm1_mc_start(void)
{
    uint32_t saved, t0, i, n;
    fm1_mc_hold();
    fm1_mc_box.alive = fm1_mc_box.bad = 0;
    fm1_mc_box.done = fm1_mc_box.job;
    fm1_mc_box.fn = 0;
    FM1_C1_SYNC();
    for (i = 0; i < 32u; i++)                   /* its interrupt bank: all off */
        *(volatile uint32_t *)(0x1EEF300u + 4u * i) = 0;
    fm1_guard_pc_open();
    *(volatile uint32_t *)0x01C7FFF8u = (uint32_t)(uintptr_t)&fm1_c1_entry;
    saved = *(volatile uint32_t *)0x10008u;
    *(volatile uint32_t *)0x10008u = saved | 8u;
    FM1_C1_SYNC();
    FM1_C1_CON |= 8u;
    FM1_C1_CON &= ~2u;
    t0 = FM1_C1_T4();
    /* (FASE 4/6 2026-12-26) THE COUNT TOO, AS fm1_mc_wait HAS. The deadline is TIMER4's, and the comment said a stopped
     * clock "resets instead of hanging" because nothing feeds the watchdog here -- true, and it is an 8 s boot with no
     * screen for a 20 ms handshake. The count ends the wait in the same tens of microseconds when the clock is dead,
     * and the caller below already treats `!alive` as "core 1 held, play on one core". */
    n = FM1_MC_WAIT_SPINS;
    while (!fm1_mc_box.alive && FM1_C1_T4() - t0 < 24000u * 20u && !!--n)   /* 20 ms, and a count that does not */
        FM1_C1_SYNC();                                                     /* depend on the clock */
    *(volatile uint32_t *)0x10008u = saved;
    fm1_guard_enable(FM1_GUARD_PC);
    if (!fm1_mc_box.alive) {
        fm1_mc_hold();
        return 0;
    }
    fm1_mc_on = 1;                              /* fm1_mc_run refuses work while it is 0 */
    if (fm1_mc_selftest()) {
        fm1_mc_hold();
        fm1_mc_lost = 1u;                       /* BAD READ: the shared mailbox did not check out */
        return 0;
    }
    return 1;
}

static inline int fm1_mc_run(void (*fn)(uint32_t), uint32_t arg)
{
    uint32_t job;
    if (!fm1_mc_on)
        return 0;
    if (fm1_core1_fault.count) {                /* (faulted between blocks) */
        fm1_mc_hold();
        fm1_mc_lost = 3;
        return 0;
    }
    /* (FASE 2/3 2026-12-26) A SECOND JOB WHILE THE FIRST IS IN FLIGHT LOSES CORE 1 FOR GOOD. Core 1 accepts exactly
     * `done + 1`; what it reads while it still works on the last one is `done + 2`, which its loop counts as a wrong
     * read (`bad++`) and then it spins for ever -- one overlapping hand-off and every later block renders on core 0
     * until the unit is switched off. Nothing in the audio path does that today (fx.c runs one job and waits for it
     * before the next block), so this is the guard the mailbox never had: refuse, and the caller renders the work
     * itself, which is the same sound and keeps the second core alive. The sync first: `done` is core 1's word. */
    FM1_C1_SYNC();
    if (fm1_mc_box.job != fm1_mc_box.done)
        return 0;
    job = fm1_mc_box.job + 1u;
    fm1_mc_box.fn = fn;
    fm1_mc_box.arg = arg;
    fm1_mc_box.check = FM1_C1_CHECK(fn, arg, job);
    FM1_C1_SYNC();
    fm1_mc_box.job = job;
    FM1_C1_SYNC();
    return 1;
}

static inline int fm1_mc_wait(void)
{
    uint32_t t0 = FM1_C1_T4(), w, n = FM1_MC_WAIT_SPINS;   /* n is the count: the clock can stop */
    for (;;) {
        FM1_C1_SYNC();
        if (fm1_mc_box.done == fm1_mc_box.job)
            break;
        if (fm1_mc_box.bad || fm1_core1_fault.count || FM1_C1_T4() - t0 > FM1_MC_WAIT_TICKS || !--n) {
            fm1_mc_lost = fm1_mc_box.bad ? 1u : fm1_core1_fault.count ? 3u : 2u;
            /* (FASE 2/3 2026-12-29) THE WAIT THAT FAILED IS THE ONE WORTH RECORDING. Only the success path updated
             * `fm1_mc_max_ticks`, so MENU > ABOUT showed the longest job that came back and hid the longest one that
             * never did -- the only figure that decides whether core 1 is worth keeping. Two loads and a compare, on
             * the path that already gives core 1 up; the audio path pays nothing. */
            w = FM1_C1_T4() - t0;
            if (w > fm1_mc_max_ticks)
                fm1_mc_max_ticks = w;
            fm1_mc_hold();
            return -1;
        }
    }
    w = FM1_C1_T4() - t0;
    if (w > fm1_mc_max_ticks)
        fm1_mc_max_ticks = w;
    return 0;
}

/* (P1 FASE 2/12 2026-12-29) THE WAY BACK. fm1_mc_wait gives core 1 up after 8 ms -- or a bad read, or a fault -- and
 * fm1_mc_hold stops it and clears fm1_mc_on. Nothing else in the tree called fm1_mc_start again, so one slow block
 * (an autosave, a flash window, a preset that reloads a bank) cost the session half its CPU: every part and the
 * buses on core 0, and the watchdog blind because the loop kept feeding it. This is the bounded retry, called from
 * main context (fx_rev_service, once per pass), never from the audio ISR: a start waits up to 20 ms. It tries only
 * while the core is held after a recorded loss, once every 3 s of TIMER4 (unsigned, far under its 179 s wrap), and
 * clears the loss flag only when the start answers 1. */
/* (P1 FASE 3/12 2026-12-29) ONE BYTE, AND NO CLOCK READ. The first form kept a `static uint32_t` for the last attempt
 * and read TIMER4 -- a new 4-byte symbol the .bss snapshot could not account for, and instructions in the loop. The
 * second tried to pace on the audio halves count, which is not visible in every unit this file is compiled into (the
 * FELUCCA_FLASH=0 build said so: use of undeclared identifier 'felucca_dbg'). This one counts its own CALLS, and its
 * caller -- fx_rev_service -- runs once per pass of the main loop: 240 passes is about 4 s at the loop's rate. One
 * byte of RAM, no clock, and a lost core still comes back inside a few seconds. */
static uint8_t fm1_mc_revive_n;
/* (FASE 7/13 2026-12-29) HOW MANY TIMES IT CAME BACK. One byte, no new clock, no new counter to feed: it is the
 * count of successful starts after a recorded loss, so MENU > ABOUT can say "R n" beside CORES 2 and an operator can
 * tell a healthy session from one that loses and recovers core 1 over and over. Written only where a start was just
 * answered 1 (once per recovery), never per pass and never in the audio ISR. */
static uint8_t fm1_mc_revs;
static int fm1_mc_revive(void)
{
    if (fm1_mc_on || !fm1_mc_lost || fm1_mc_barred()) {   /* up, nothing lost, or barred by a fault */
        fm1_mc_revive_n = 0;
        return 0;
    }
    if (++fm1_mc_revive_n < 240u)               /* one attempt every ~240 passes (~4 s) */
        return 0;
    fm1_mc_revive_n = 0;
    if (!fm1_mc_start())
        return 0;
    fm1_mc_lost = 0;                            /* MENU > ABOUT says CORES 2 again; the next block hands the parts back */
    if (fm1_mc_revs != 0xFFu)
        fm1_mc_revs++;
    return 1;
}

#endif                                  /* FM1_MC_HOST */
