/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM-1 interrupt / exception HAL.
 *
 *   fm1_irq_init()        first thing in cstart: all ICFG off, pendings and
 *                         exception causes cleared, all 128 vectors -> fatal
 *                         stubs (fm1_vec.S), vector 1 (CPU
 *                         exception) enabled at prio 7, ETM on, div0 trap
 *                         off (see below).
 *   fm1_irq_attach(n, h, prio)   h = asm wrapper (fm1_isr.S), prio 0..7
 *   fm1_irq_enable_all()  icfg bit 8 + sti, after every source is set up
 *
 * The application supplies fm1_fault(const fm1_crash_t *) which reports the
 * crash (LCD) and resets; the record survives in .noinit for the next boot.
 */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"
#include "fm1_xip.h"                   /* (FASE 2, BUG 113) fm1_addr_in_xip: the branch trace's filter */
/* (ETAPA 2 2026-12-22) the flash's own control register, declared here instead of including fm1_flash.h (that header
 * includes this one): the fault record reads it to know whether an SPI operation holds XIP off. Same address as
 * SFC_CON there, one load, no dependency. */
#define FM1_SFC_CON_R (*(volatile uint32_t *)0x40200u)
/* (FASE 3 2026-12-22) THE TWO STACK WINDOWS AS NUMBERS, NOT AS FOUR LINK-TIME LOADS. app.ld places them and the fault
 * tail used to read `_ustack_lo`, `_ustack_top`, `_sstack_lo`, `_sstack_top` through extern char arrays: on pi32v2
 * each is a six-byte immediate, 24 B of code that the RAM code's reach is short of. The numbers are the same four the
 * linker script assigns, and tools/margin_gate.py's run reads them from app.ld here (tests/crash_stability_test.py
 * fails if the two ever disagree), so no value is invented and no report can drift. */
#define FM1_USTACK_LO  0x01C76900u
#define FM1_USTACK_TOP 0x01C7A000u
#define FM1_SSTACK_LO  0x01C7A100u
/* (v3.5.99) THE TOP IS 128 B UNDER NOINIT, NOT ITS FIRST BYTE. app.ld places `_sstack_top` at 0x01C7BF80 and
 * asserts the gap; this constant is the same number for the tail's supervisor-window test and the crash_stability
 * check watches that the two stay equal. A frame that overshoots now stops in the stack's gap instead of in
 * `fm1_crash`. */
#define FM1_SSTACK_TOP 0x01C7BF80u
#define FM1_IRQ_TARGET 1

#define FM1_VEC ((volatile uint32_t *)0x01C7FE00u)
#define FM1_ICFG(n) (*(volatile uint32_t *)(0x1EEF100u + 4u * ((n) >> 3)))
#define FM1_IPND(i) (*(volatile uint32_t *)(0x1EEF180u + 4u * (i)))
#define FM1_ILAT_SET (*(volatile uint32_t *)0x1EEF1A0u)
#define FM1_ILAT_CLR (*(volatile uint32_t *)0x1EEF1A4u)
#define FM1_EMU_CON (*(volatile uint32_t *)0x1EEF0D0u)
#define FM1_EMU_MSG (*(volatile uint32_t *)0x1EEF0D4u)
#define FM1_ETM_CON (*(volatile uint32_t *)0x1EEF1C0u)
#define FM1_ETM_PC(i) (*(volatile uint32_t *)(0x1EEF1C4u + 4u * (i)))
#define FM1_DBG_WR_EN (*(volatile uint32_t *)0x1EEE240u)
#define FM1_DBG_MSG (*(volatile uint32_t *)0x1EEE244u)
#define FM1_DBG_MSG_CLR (*(volatile uint32_t *)0x1EEE248u)
#define FM1_DBG_EN (*(volatile uint32_t *)0x1EEE340u)
/* PC_LIMIT0/1 bounds, read by the fault tail for the forensic copy (same addresses as hal/fm1_guard.h). */
#define FM1_PC_LIMIT0_H_R (*(volatile uint32_t *)0x1EEE380u)
#define FM1_PC_LIMIT0_L_R (*(volatile uint32_t *)0x1EEE384u)
#define FM1_PC_LIMIT1_H_R (*(volatile uint32_t *)0x1EEE388u)
#define FM1_PC_LIMIT1_L_R (*(volatile uint32_t *)0x1EEE38Cu)
/* (JIANT 0.6.71) DBG_MSG's error bits by core (SDK cpu/wl82/debug.c, as Melodee found them): MMU, PC / write limits,
 * bus-invalid fetch / read / write */
#define FM1_DBG_C1 ((1u << 6) | (1u << 8) | (1u << 10) | (1u << 11) | (7u << 16))
#define FM1_DBG_C0 ((1u << 7) | (1u << 9) | (1u << 12) | (1u << 13) | (7u << 19))
/* (v3.5.14) always_inline is not a style choice here: at -Oz the compiler emitted this one-line helper out of
 * line in .text (0x0200017a) and the fault block called it -- the same hazard fm1_crash_take documents. */
static inline __attribute__((always_inline)) uint32_t fm1_cnum(void) { uint32_t v; __asm__ volatile("%0 = cnum" : "=r"(v)); return v; }   /* this core: 0 or 1 */

enum { FM1_IRQ_EXCEPTION = 1, FM1_IRQ_ALNK0 = 11, FM1_IRQ_SPI1 = 16, FM1_IRQ_UART1 = 20,
       FM1_IRQ_SARADC = 24, FM1_IRQ_SPI2 = 37, FM1_IRQ_TIMER5 = 63, FM1_IRQ_SOFT0 = 120 };

static inline uint32_t fm1_icfg(void) { uint32_t v; __asm__ volatile("%0 = icfg" : "=r"(v)); return v; }
static inline void fm1_icfg_set(uint32_t v) { __asm__ volatile("icfg = %0" ::"r"(v) : "memory"); }
/* (v3.5.12) ONE MASK, COUNTED, AND IT NESTS AGAINST ITSELF. There were three ways to hold interrupts off: this
 * pair (`cli`/`sti`, uncounted), `irq_save`/`irq_restore` in hal/fm1_flash.h (a depth counter of its own) and
 * motion/morph's `fm1_icfg_set(f)` (which puts the whole register back). Two of them nested inside a third and the
 * inner one re-enabled what the outer one had masked: a flash read inside a project load's guard, or a save inside
 * a `fm1_irq_off()` section, brought interrupts back in the middle of a half-published sound. One depth counter for
 * all three now: only the outermost off runs `cli`, only the outermost on runs `sti`, and a mismatched `on` (boot's
 * fm1_irq_enable_all calls it with nothing held) still enables. `fm1_irq_save`/`fm1_irq_restore` are the pair a
 * caller that must put back what it found uses; hal/fm1_flash.h's irq_save/irq_restore are those two. */
/* (FASE 2 2026-12-23) THE DEPTH COUNTER, MADE SAFE FOR THE WAY THIS TREE USES IT. Three defects, all real:
 *  1. it was not volatile, so across a call that masks and unmasks the compiler could keep the value in a register and
 *     a later "is the counter zero" asked a stale copy;
 *  2. on() and restore() changed the counter OUTSIDE the mask, so an interrupt that nests its own save between the read
 *     and the write lost one update. The counter then never reached zero: interrupts stayed off, the audio ISR stopped
 *     and the main loop went on blind -- a silent unit with a live loop, or a watchdog reset with nothing on screen;
 *  3. the increment could wrap at 255 and turn "deep" into "nothing held", which re-enables interrupts inside the
 *     outermost section it was protecting.
 * The fixes: volatile, every update behind cli, and a saturating increment. One counter, as the three callers share,
 * and no value moved to another window. */
/* (FASE 2/4 2026-12-27) WHY THE MASK IS NOT MARKED HERE, WITH THE NUMBERS. The obvious witness -- raise
 * FM1_CR_IROFF where the mask is raised -- was written, measured and reverted: the read-modify-write inlined at every
 * fm1_irq_off/save site grew the XIP image past two gates of the target build (the per-module caps and the margin of
 * each window), and this firmware does not buy a diagnostic byte with a module cap. The depth counter is the witness
 * instead: it is already the number of the outermost section, so the boot can read it where it is (see .noinit in
 * fm1_crash.h's neighbours) without one instruction in the mask path. Named as the next step in
 * docs/FASE2_WATCHDOG_ROOT_CAUSE.md. */
/* (FASE 3/4 2026-12-28) THE MASK'S WITNESS LIVES WHERE THE DEAD RUN LEFT IT, AND THE MASK PATH DOES NOT PAY FOR IT.
 * The direct form -- raise FM1_CR_IROFF inside fm1_irq_off/save -- was written, measured and reverted: the
 * read-modify-write inlined at every site grew the image past the per-module caps and the window margins of the target
 * build. The counter is already the number of the outermost section, so it only has to SURVIVE the reset: in .noinit
 * crt0 does not clear it, and fm1_irq_init() -- which runs before .bss and before any other off/on -- reads it, folds
 * it into the marks the next boot copies into the record, and clears it. A run that died with interrupts masked
 * anywhere (not only inside the flash window, which was the only writer before) now reads `/IRQ` on the red page.
 * Cost: the counter moves from .bss to .noinit (1 byte of a window with 44 free, and 1 byte back in .bss), and
 * fm1_irq_init() pays one compare and two stores in `core + unattributed`. */
/* (FASE 1/3 2026-12-29) ONE BYTE FOR THE WHOLE IMAGE, DECLARED HERE AND DEFINED ONCE IN audio.c. A `static` in a header
 * has internal linkage: one copy per translation unit that includes it, and a section opened in one object and closed in
 * another would count in two places, so the nest never reaches zero and the mask stays up. The firmware is one unity
 * build today and the ELF carries one symbol, but that is a property of the build, not of the design; with the
 * definition in a .c the linker enforces it (a second definition is a link error). `.noinit`: crt0 does not clear it,
 * so the boot after a reset reads what the dead run left and folds it into the marks (fm1_cr_marks_boot). */
extern volatile uint8_t fm1_irq_depth;
static inline void fm1_irq_off(void)
{
    __asm__ volatile("cli" ::: "memory");      /* mask FIRST: the counter is read and written with IRQs off */
    if (fm1_irq_depth < 255u)                  /* saturate: wrapping would re-enable IRQs inside a critical section */
        fm1_irq_depth++;
}
static inline void fm1_irq_on(void)
{
    __asm__ volatile("cli" ::: "memory");      /* the decrement is a read-modify-write: keep an ISR out of it */
    if (fm1_irq_depth)
        fm1_irq_depth--;
    if (!fm1_irq_depth)
        __asm__ volatile("csync\n\tsti" ::: "memory");
}
static inline uint32_t fm1_irq_save(void)
{
    uint32_t d;
    __asm__ volatile("cli" ::: "memory");      /* read and increment in one masked block: one save cannot race another */
    d = fm1_irq_depth;
    if (fm1_irq_depth < 255u)
        fm1_irq_depth++;
    return d;
}
/* (FASE 2/3 2026-12-29) A RESTORE RELEASES ITS OWN LEVEL, IT DOES NOT PUT BACK A NUMBER. It used to assign the saved
 * handle, clamped at 255. That is right when the pair matches and wrong in the one case that matters: a handle kept
 * across other sections is STALE, and assigning a smaller one re-enables interrupts inside a section that is still
 * open -- the "restore of an obsolete value" the owner listed. Two sections nest, the inner keeps d = 0, the outer
 * restores d = 0 and interrupts come back with the outer window still half done. Releasing exactly one level cannot
 * do that: with matched pairs the depth after it is the saved one (the old behaviour, unchanged), with a stale
 * handle it is one less than now and never less than the innermost open section, and with a handle that claims more
 * than it holds it does not raise the count either, so nothing can stay masked for ever. It is also smaller: the
 * clamp and its 255 constant are gone. tests/irq_priority_test.py checks that a restore releases one level and never puts the handle back against this rule. */
/* (FASE 4/4 2026-12-28) ONE BODY, NOT TWO. fm1_irq_restore() ignored its handle since Fase 2 (the rule releases a
 * level; a stale handle cannot enable early), so its body was the same instructions as fm1_irq_on(), and the ELF
 * carried both: `tools/dup_code.py` found the two 28 B copies byte-identical in `core + unattributed`, the module over
 * its cap. The macro is the same release, the same cli, the same csync/sti at zero depth, and it keeps every caller's
 * source unchanged -- including the source test that reads this rule. The argument is not evaluated: it never was. */
#define fm1_irq_restore(d) fm1_irq_on()

#include "fm1_crash.h"       /* (FASE 3/9) the record, its log and their .noinit storage */
/* main.c: the breadcrumbs (audio.c felucca_dbg.stage/page/home), read here so the record carries them
 * even though the debug struct is defined later in the translation unit */
uint32_t fm1_dbg_stage(void);
uint32_t fm1_dbg_page(void);
uint32_t fm1_dbg_home(void);
uint32_t fm1_dbg_gx(void);          /* (v3.5.11) packed graph dispatch: id, graph_ht, large_kind, over, restore */
void fm1_dbg_gx_set(uint32_t v);
uint32_t fm1_dbg_pack(void);        /* (FASE 9) packed engine/core1/wdt/audio diagnostics */
/* hal/fm1_stack.h: the run's stack high-water mark (painted at boot) */
uint32_t fm1_top_stack_used(void);                           /* supervisor stack, bytes */
/* (FASE 1/3 P0 2026-12-27) P3_RST IS READ FROM THE BOOT BLOCK, not from a copy of it: fm1_boot.p3_rst is RAM and
 * does not change after the boot, so the handler needs no global of its own (main.c keeps the reason). */

/* (FASE CRITICA 2026-12-21) `.ram_text.fault` IS THE BLOCK THAT MAY CALL. The stubs and fm1_fault_c live in it
 * (fm1_vec.S, this file) so an exception taken with SFC_CON at zero can still be recorded: the vector table is in
 * RAM and now so is everything it runs. The build's rule -- RAM code makes no calls, because it runs while the
 * image cannot be fetched -- has exactly one exception, bounded by _rf_start/_rf_end in app.ld, and it is this
 * block: the record is written first (magic, count, vector, pc, rets, sp, psr, the debug word, all with plain
 * stores) and only then does it call out to fm1_dbg_pack() and the screen. A second fault during those calls lands
 * back here, sees in_fault set and keeps the first record. */
#define FM1_RAMFAULT __attribute__((section(".ram_text.fault"), noinline, used))
extern const char fm1_fatal_stubs[];    /* (v3.5.8) vector 1: the CPU exception, the one the record is about */
extern const char fm1_fatal_other[];    /* the other 127: attached ISRs overwrite their entry, so an index is not
                                         * there to be had; the record says 0x7F (unknown vector) */
static void fm1_fault(const fm1_crash_t *c);   /* application: report, then reset */
static void fm1_fault_tail(uint32_t *f);      /* (v3.5.11) the report's work, in flash, after the record is stored */

/* (FASE 6/6 2026-12-28) THE /IRQ WITNESS FOR ZERO BYTES OF EVERY MODULE AND ZERO BYTES OF THE MASK PATH.
 *
 * What it has to do is small: take the marks the dead run left, add /IRQ when the interrupt depth it left in .noinit
 * was not zero, clear both, and hand the result to the boot that builds the record. Done inline where the boot reads
 * the marks, that was 24 B more in `core + unattributed`, and that module sits exactly at its cap (60 700 / 60 700
 * before this phase): any byte there fails `margin_gate.py` on the per-module caps.
 *
 * Where it runs matters more than how. `.ram_text` is code copied to RAM at boot: it is not part of any module's XIP
 * code (no cap reads it) and it is live before fm1_cstart because crt0 copies it first. The body only loads and
 * stores .noinit bytes and makes no call, which is the rule the build enforces on RAM code (fl_enter and friends).
 * The call replaces the inlined `fm1_cr_marks & FM1_CR_MARKS` + `fm1_cr_marks = 0` the boot already had, so the
 * module that starts the unit does not grow. The mask path is not touched at all: off/save/restore are the same
 * instructions they were. */
uint32_t __attribute__((section(".ram_text"), noinline, used)) fm1_cr_marks_boot(void)
{
    uint32_t m = (uint32_t)(fm1_cr_marks & FM1_CR_MARKS) | (fm1_irq_depth ? FM1_CR_IROFF : 0u);  /* it did not bring its mask back down */
    fm1_cr_marks = 0;
    fm1_irq_depth = 0;                        /* this run's mask arithmetic starts from zero */
    return m;
}

static void fm1_irq_init(void)
{
    uint32_t i;
    for (i = 0; i < 32u; i++)
        *(volatile uint32_t *)(0x1EEF100u + 4u * i) = 0;   /* every source off (CPU0 bank) */
    FM1_ILAT_CLR = 0xFFu;
    FM1_EMU_MSG = 0xFFFFFFFFu;
    if (!(FM1_DBG_WR_EN & 1u))
        FM1_DBG_WR_EN = 0xE7u;                              /* unlock */
    FM1_DBG_MSG_CLR = 0xFFFFFFFFu;
    for (i = 0; i < 128u; i++)
        FM1_VEC[i] = (uint32_t)(uintptr_t)(i == 1u ? fm1_fatal_stubs : fm1_fatal_other);
    FM1_ICFG(1) = (FM1_ICFG(1) & ~0xF0u) | 0xF0u;           /* exception: enable, prio 7 */
    /* div0 trap off (cleared, in case a reset kept it from a build that armed it): this compiler treats a
     * divide as harmless and runs a loop-invariant one ahead of the test that guards it (#61: fm4_convert at boot, after PR #111 by spinkham),
     * and the build has some 300 divides by a register. Off, such a divide gives a value nobody uses; the cost:
     * a real divide by 0 gives a wrong value instead of a crash report (the host tests trap on one) */
    FM1_EMU_CON &= ~(1u << 2);
    FM1_ETM_CON |= 1u;                                      /* branch trace for the report */
}

static void fm1_irq_attach(uint32_t n, void (*h)(void), uint32_t prio)   /* IRQs off */
{
    uint32_t sh = (n & 7u) * 4u;
    FM1_VEC[n] = (uint32_t)(uintptr_t)h;
    FM1_ICFG(n) = (FM1_ICFG(n) & ~(0xFu << sh)) | ((((prio & 7u) << 1) | 1u) << sh);
}
/* (FASE 1/8) fm1_irq_mask() was removed: every source in the firmware is masked through fm1_irq_set() with
 * prio 0, which writes the same bit field, and nothing called the one-line form. */

static void fm1_irq_enable_all(void)
{
    fm1_icfg_set(fm1_icfg() | 0x100u);
    fm1_irq_on();
}

/* (JIANT 0.6.71) the second core's faults (hal/fm1_multicore.h). They are not a crash of the unit: core 1 is held, the
 * fault counted, and core 0 plays every track again. Core 1 enables no interrupt, so the debug unit's errors about it
 * (a fetch outside the PC limits, a bad bus access) raise the exception on core 0, whose own state is intact: core 0
 * holds core 1, clears those bits and resumes (fm1_vec.S). Core 1 may also take an exception itself: it records it and
 * stops there, never drawing the crash screen or resetting the unit under core 0, which gives the job up when it does
 * not come back. (Melodee found both: keremimo/melodee#17) */
static struct { volatile uint32_t count; uint32_t cpu, dbg, pc; } fm1_core1_fault;
#define FM1_HAS_CORE1_FAULT 1
/* (v3.5.14) IT LIVES IN RAM WITH THE VECTOR, NOT IN THE IMAGE. fm1_fault_c runs in `.ram_text.fault`, and its
 * only out-of-block call before the record was this one: a fault taken inside an XIP-off window (a project save,
 * a flash erase) jumped here with the flash dark, the fetch failed, the guard saw the flag already armed and the
 * run ended in the watchdog reset with no record -- the one case this whole block exists for. Its body touches
 * only registers, the debug unit and `.bss` (fm1_cnum, fm1_core1_stop, FM1_DBG_*), so it fits the rule the build
 * enforces: nothing in the block calls the image. */
FM1_RAMFAULT int fm1_core1_fault_c(const uint32_t *f)   /* 1: core 1's, core 0 resumes */
{
#if FELUCCA_DUAL_CORE
    uint32_t cpu = fm1_cnum(), dbg = FM1_DBG_MSG;
    if (!cpu && ((dbg & FM1_DBG_C0) || !(dbg & FM1_DBG_C1) || fm1_core1_fault.count >= 16u))
        return 0;                                   /* core 0's own (or a hold that did not take): the crash report */
    fm1_core1_stop();
    fm1_core1_fault.cpu = cpu;
    fm1_core1_fault.dbg = dbg;
    fm1_core1_fault.pc = f[16];
    fm1_core1_fault.count++;
    if (!(FM1_DBG_WR_EN & 1u))
        FM1_DBG_WR_EN = 0xE7u;                      /* (unlock) */
    FM1_DBG_MSG_CLR = dbg & FM1_DBG_C1;
    FM1_CSYNC();
    if (cpu)
        for (;;)
            ;                                       /* (held: it goes no further) */
    return 1;
#else
    (void)f;
    return 0;
#endif
}

/* (FASE 2, BUG 113) src/crash_info.h: the same filter the report uses, and the scan that fills etm0..3 from the
 * interrupted stack when the debug unit's branch trace is empty. Declared rather than included: the HAL does not
 * pull src/ headers, and the host tests build crash_info.h on its own. */
uint32_t cr_trace_scan(uint32_t *out, uint32_t n, const uint32_t *sp, uint32_t words);

/* called from fm1_fatal_common (fm1_vec.S) with the saved frame:
 * f[0..15] r0..r15, f[16] reti, f[17] rete, f[18] retx, f[19] stub+6,
 * f[20] psr, f[21] icfg, f[22] usp, f[23] ssp, f[24] sp, f[25] interrupted rets.
 * Returns only after a fault of the second core, to resume core 0 (0.6.71) */
FM1_RAMFAULT void fm1_fault_c(uint32_t *f)
{
    uint32_t count;
    /* (v3.5.11) THE GUARD IS THE FIRST THING THE VECTOR DOES, BEFORE ANY CALL. It used to sit after the core-1
     * helper and after fm1_irq_off(): if that helper faulted (XIP off, and it is the one call out that runs
     * before the record), the vector re-entered with the flag still clear and ran it again. Now the flag is
     * set in RAM before the first call, so a fault inside it stops at the guard instead of looping. */
    /* (v3.5.12) the policy is fm1_crash_take()/fm1_crash_release() (hal/fm1_crash.h), so the host can run it: */
    if (fm1_crash_take()) {                   /* fault while reporting: KEEP the first record (already
                                               * written and logged), mark it nested, request the core reset
                                               * and stop here: falling through overwrote the first fault. */
        fm1_crash.nested |= FM1_CR_NESTED;         /* OR: the first record keeps its FULL bit and its SP bit */
        *(volatile uint32_t *)0x10000u |= 1u << 4;
        for (;;)
            ;
    }
    if (fm1_core1_fault_c(f)) {               /* the other core's fault: handled there, core 0 resumes */
        fm1_crash_release();
        return;
    }
    count = fm1_crash.magic == FM1_CRASH_MAGIC ? fm1_crash.count : 0u;
    /* (v3.5.11) THE INSTRUCTION, NOT THE HELPER. fm1_irq_off() is a static inline, and at -Oz the compiler emitted
     * an out-of-line copy in .text (0x02000200); the call from the RAM block to XIP is the one dependency the
     * block cannot survive with the flash off, and the build's rule now catches it. cli is one instruction. */
    __asm__ volatile("cli" ::: "memory");
    /* (FASE 3/10 2026-12-25) THE HANDLER PINS THE MASK COUNTER, BECAUSE `cli` ALONE DOES NOT HOLD.
     * `cli` masks the CPU for as long as this function keeps running, but every reader of the tree's mask is
     * `fm1_irq_save`/`fm1_irq_restore`, and those decide by the COUNTER, not by the CPU. A fault taken from normal code
     * finds the counter at 0; a flash read or any other `irq_save()...irq_restore(0)` inside the capture then ran
     * `csync` + `sti` with the record half written, so the audio ISR and TIMER5 could run inside the crash handler and a
     * fault there is exactly the nested case the guard exists for -- with the page not yet drawn.
     * 255 is the counter's top, and the pair saturates there: `fm1_irq_save` returns 255 and `irq_restore(255)` keeps
     * it, `fm1_irq_on` decrements to 254 and never reaches the `sti`. The handler ends in a reset, so nothing has to
     * give this back. One store in RAM (.ram_text, which has 1 024 B of floor headroom): no call out of the RAM block
     * and no XIP instruction is fetched for it. */
    fm1_irq_depth = 255u;
    fm1_crash.nested = (uint8_t)(fm1_cr_marks & (uint8_t)~FM1_CR_FULL);   /* the family, and no FULL: this is
                                               * the first store, before the magic, so a capture that stops
                                               * early can never be read as complete and still says whether
                                               * the fault came from a flash window or a masked section */
    if (f[23] >= FM1_SSTACK_LO && f[23] < FM1_SSTACK_TOP)
        fm1_crash.nested |= FM1_CR_INISR;      /* (FASE 2/3 P0) f[23] is ssp: below its top means an ISR frame was
                                                * live. One compare in RAM, before the magic, so a PART capture
                                                * names the context the v3.6.17 photo could only infer from RETS */
    {   uint32_t cn; __asm__ volatile("%0 = cnum" : "=r"(cn)); fm1_crash.core = cn & 1u; }   /* one
                                               * instruction, no call: the core is a fact of the fault, and
                                               * the tail is XIP and never ran in the unit's PART capture */
    fm1_crash.magic = FM1_CRASH_MAGIC;
    fm1_crash.count = count + 1u;
    fm1_crash.vec = f[19] == (uint32_t)(uintptr_t)fm1_fatal_stubs + 6u ? 1u : 0x7Fu;   /* (v3.5.8) two stubs */
    fm1_crash.pc = f[16];
    fm1_crash.rets = f[25];
    fm1_crash.emu = FM1_EMU_MSG;
    fm1_crash.dbg = FM1_DBG_MSG;
    fm1_crash.sp = f[24];                   /* the HANDLER's frame base: the exception reloads sp to _sstack_top */
    fm1_crash.usp = f[22];                  /* (FASE 1b) the interrupted code's stack pointer: the one a photo reads */
    fm1_crash.psr = f[20];
    /* (FASE 2/3 P0 2026-12-30) THE TWO REGISTERS THE FRAME ALREADY SAVES AND THE RECORD THREW AWAY. The v3.6.17
     * capture could not say which PC the debug unit refused: f[16] (reti) held a valid XIP address while RETS was
     * live inside the audio ISR, and whether the faulting address was f[17] (rete) or f[18] (retx) was decided
     * nowhere -- fm1_fault_c kept only f[16]/f[20]/f[22]/f[23]/f[24]/f[25]. etm[1] and etm[2] are free in a PART
     * capture (the RAM block never wrote them and the tail was not reached) and the tail overwrites all four etm
     * words when it runs, so FULL keeps its meaning: FULL => etm is the trace; PART => etm[1]=rete, etm[2]=retx. */
    fm1_crash.etm[1] = f[17];
    fm1_crash.etm[2] = f[18];
    /* (FASE 1/4 2026-12-27) THE TWO WORDS AT THAT POINTER, BECAUSE THE NEXT CAPTURE HAS TO SAY WHETHER THE RETURN WAS
     * CORRUPT. The unit's capture (v3.6.0) carried a valid `pc` (draw_graph+0x208) and a valid `rets` (graph_h+0x6)
     * with the debug unit's PC-limit bit set -- three facts no normal execution at that address produces. The one that
     * decides between a corrupted link and a rejected fetch is the word the returning `pc = [sp++]` would have read,
     * and it is on the interrupted stack the exception already saved in f[22]. Four bytes and two loads, in RAM,
     * inside the window test the tail does, and nothing new is stored: `etm[0..1]` are written by the tail only, so a
     * capture that reaches the tail overwrites them as before, and a PART capture -- the one that cannot be explained
     * today -- keeps the two words. `etm[3]` gets a sentinel ("STKT", 0x53544B54) so a reader can tell a PART record
     * whose etm words are the interrupted stack from one whose etm words are the run before's; the tail clears it when
     * it writes the real trace. No field is added, no width changes, and 0x14 keeps its 96 bytes.
     * (FASE 2/3 P0 2026-12-30) THE SENTINEL IS UNCONDITIONAL. It sat inside the user-stack test, so a capture whose
     * usp was outside the window had no STKT in etm[3] and a reader could not tell its rete/retx from the previous
     * run's trace. Written on every RAM-block capture (the tail replaces it with the real trace), it says "these etm
     * words and this icfg are the RAM block's" for every PART of this build; an older PART has no STKT. Only the
     * etm[0] load stays inside the test: it reads memory through usp. */
    fm1_crash.etm[3] = 0x53544B54u;
    {   uint32_t u = f[22];
        /* ONE LOAD, ONE STORE: the word the interrupted code's own `pc = [sp++]` would have read is the one that
         * decides between a corrupted link and a rejected fetch. A second word cost 8 B in the tightest window and
         * answered nothing the first one does not. */
        if (u >= FM1_USTACK_LO && u + 4u <= FM1_USTACK_TOP)
            fm1_crash.etm[0] = *(const volatile uint32_t *)(uintptr_t)u;
    }
    /* (FASE 1 2026-12-23) THE RESET THAT STARTED THIS RUN, IN THE MINIMAL SET. It used to be written by the tail,
     * which is XIP: a capture whose tail never ran (flash off, a second fault) left the previous run's reset cause
     * in the word, and the page printed it as this incident's. It is one load and one store of RAM, captured here,
     * so the evidence of how the unit came up exists before anything else can change it. */
    fm1_crash.reset = fm1_boot.p3_rst;
    /* (FASE 2/3 P0 2026-12-30) THE RAW SFC WORD, BEFORE THE TEST THAT DECIDES WHETHER THE TAIL MAY RUN. In a PART
     * capture `icfg` then holds what the handler saw: 0 = XIP off (a flash window), bit 31 = the part still busy
     * (0 with XIP on is the normal cache refill), positive = XIP on and idle. The tail's first store overwrites
     * `icfg` with fm1_dbg_pack(), so a FULL capture means exactly what it meant before. Without this word the
     * v3.6.17 capture could not tell "tail skipped because XIP was off" from "tail skipped because SFC was busy". */
    fm1_crash.icfg = FM1_SFC_CON_R;
    /* (v3.5.11) THE RECORD IS COMPLETE HERE, AND THE REST IS ONE CALL OUT. What follows needs the flash: the
     * packed diagnostic, TIMER4's clock, the branch trace, the stack scan, the stage/page words, the log and the
     * report. In a fault the flash driver took with it, that call never returns -- and it does not have to: the
     * nine words above are the record, they are already stored, and the nested guard in `in_fault` keeps them.
     * Keeping only these stores in RAM frees the RAM code window the 2 KiB headroom floor asks for. */
    /* (ETAPA 2 2026-12-22) THE ONE CASE THAT COMMENT LEFT OPEN: A FAULT THE FLASH TOOK WITH IT. If SFC_CON is zero the
     * image cannot be fetched (an SPI operation is holding XIP off, hal/fm1_flash.h) and if it is negative the part is
     * still busy; the call below is a jump into that same image. It would not return, and nothing would ask for the
     * core reset -- the unit would wait for the watchdog with the record already written and nothing to draw it. The
     * store below is the same request the nested path makes, and SFC_CON is a plain load of an I/O register: RAM only. */
    /* (FASE 2/3 P0 2026-12-30) A BUSY PART IS NOT AN OFF PART. The old test skipped the tail whenever bit 31 was
     * set, and the v3.6.17 capture shows what that costs: XIP ON (no /XIP mark), SFC busy for a moment (a cache
     * line being refilled), tail not called, FULL never written, the record PART with the fields the tail owns
     * left from the run before. The busy flag clears by itself in microseconds; wait for it, bounded so a stuck
     * part cannot hold the handler, and only then ask the same question as before. */
    {   uint32_t n = 20000u;
        while ((int32_t)FM1_SFC_CON_R < 0 && --n)
            ;
    }
    if ((int32_t)FM1_SFC_CON_R > 0)                 /* bit 31 set = busy (still), 0 = XIP off */
        fm1_fault_tail(f);
    /* (v3.5.24) ONE WAY OUT, SHARED WITH THE CASE THAT CANNOT REPORT. If SFC_CON is zero (an SPI operation holds XIP
     * off) or negative (the part is busy) the call above is a jump into the image that cannot be fetched, and it was
     * taken: the record is written, nothing drew it and nothing asked for the reset, so the unit waited for the
     * watchdog. The same two instructions the nested path uses are here, once: the reset request the RAM block can
     * afford (the window's 2 048 B headroom floor is not moved for it; this form costs 12 B, the separate one 24). */
    *(volatile uint32_t *)0x10000u |= 1u << 4;
    for (;;)
        ;
}

/* everything the report needs that is not the record itself: flash, called by fm1_fault_c after the stores */
static void fm1_fault_tail(uint32_t *f)
{
    uint32_t i, early = fm1_crash.magic == FM1_CRASH_MAGIC ? fm1_crash.early : 0u;
    /* (P0 2026-12-31) KEEP THE RAW WORDS BEFORE THE PACKED DIAGNOSTICS AND THE TRACE REPLACE THEM. */
    fm1_fc.sfc = fm1_crash.icfg;           /* raw SFC_CON the RAM block stored (0 = XIP off, bit31 = busy) */
    fm1_fc.rete = fm1_crash.etm[1];        /* f[17] */
    fm1_fc.retx = fm1_crash.etm[2];        /* f[18] */
    fm1_fc.lim0l = FM1_PC_LIMIT0_L_R; fm1_fc.lim0h = FM1_PC_LIMIT0_H_R;
    fm1_fc.lim1l = FM1_PC_LIMIT1_L_R; fm1_fc.lim1h = FM1_PC_LIMIT1_H_R;
    fm1_fc.count = fm1_crash.count;
    fm1_fc.magic = FM1_FC_MAGIC;           /* last: a tail that stops earlier leaves no new record */
    fm1_crash.icfg = fm1_dbg_pack();       /* (FASE 9) packed diag: engine, core1, wdt, audio */
    fm1_crash.uptime_ms = *(volatile uint32_t *)0x10804u / 24000u;   /* TIMER4 since boot */
    for (i = 0; i < 4u; i++)
        fm1_crash.etm[i] = FM1_ETM_PC(i);   /* the real trace replaces the RAM block's stack words and its sentinel */
    /* (FASE 2, BUG 113, 2026-12-20) THE TRACE WHEN THE UNIT KEEPS NONE. The four etm words come from the debug
     * unit's branch trace; the record of the crash being chased had pc outside the image and rets inside graph_h,
     * and nothing to say which frame came next, so the chain could not be rebuilt. The interrupted stack still
     * holds the return address of every live frame: when the unit's trace is not a code address, the same four
     * words are read from the user stack, nearest frame first, with not one byte of RAM and no state. The report
     * already prints them (`etm0..3`), so the next crash names its own chain. */
    if (!fm1_addr_in_xip(fm1_crash.etm[0])) {
        uint32_t a = f[22];                        /* the user stack pointer the fault interrupted */
        uint32_t ulo = FM1_USTACK_LO, uhi = FM1_USTACK_TOP;
        if (a >= ulo && a + 512u <= uhi) {
            cr_trace_scan(fm1_crash.etm, 4u, (const uint32_t *)(uintptr_t)a, 128u);
            /* (v3.5.6) WHEN THE SCAN FINDS NOTHING, KEEP WHAT IS THERE ANYWAY. The scan only keeps words that look
             * like code addresses, so a frame whose return address was already corrupt before the fault left no
             * trace at all -- the one case that has to be told apart from a good address the filter rejected. In
             * that case the four words nearest the interrupted sp are copied as they are: the report prints them
             * as hex, so the next capture says whether the stack held a plausible return address (a jump through a
             * bad pointer) or had stopped looking like a stack at all (a write past a buffer). No new storage: the
             * same four slots, and nothing here runs unless the debug unit's trace was empty too. */
            if (!fm1_crash.etm[0]) {
                uint32_t k, w = 0;
                for (k = 0; k < 4u; k++) {
                    if (a + 4u * (k + 1u) > uhi)
                        break;
                    fm1_crash.etm[w++] = ((const volatile uint32_t *)(uintptr_t)a)[k];
                }
            }
        }
    }
    fm1_crash.early = fm1_crash.uptime_ms < 3000u ? early + 1u : 0u;
    fm1_crash.core = fm1_cnum();                       /* (FASE 3/9) the exception's own core (already in RAM now) */
    fm1_crash.stage = fm1_dbg_stage();                 /* where the main loop was, as a WDT reset leaves it */
    fm1_crash.page = fm1_dbg_page();
    fm1_crash.gx = fm1_dbg_gx();
    fm1_crash.stk_used = fm1_top_stack_used();         /* what the run had really used, from the boot paint */
    fm1_crash.nested = (uint8_t)(fm1_cr_marks | (fm1_crash.nested & FM1_CR_INISR));
                                                       /* (FASE 1/4) the marks survive: the RAM block set them, and
                                                        * clearing them here threw away the only family a PART
                                                        * capture has. FULL and the SP class are ORed below.
                                                        * (FASE 2/3 P0) and the ISR context the RAM block read
                                                        * from ssp survives too: the marks do not carry it, and a
                                                        * FULL capture of a fault inside timer5 (in_audio=0) had
                                                        * no word for it. */
    /* (FASE 1b 2026-12-23) THE CHECK MOVED TO THE STACK THE FAULT ACTUALLY INTERRUPTED. The old one asked whether
     * f[24] (the handler's frame base) was inside [_sstack_lo, _sstack_top] and answered yes for every capture by
     * construction, because the CPU exception reloads sp to _sstack_top before the stub pushes anything (fm1_vec.S).
     * That is why the two real captures read 0x01C7BFFC and 0x01C7BFF0 and nothing was learned from them. The question
     * with an answer is the other pointer: f[22], the user stack the interrupted code was running on. Outside
     * [_ustack_lo, _ustack_top] means the frame was not on its own stack -- a real loss, not a reload. The page prints
     * usp, so the next photo shows both numbers and this flag says which one is wrong. Same compare, same store. */
    if (fm1_crash.usp < FM1_USTACK_LO || fm1_crash.usp > FM1_USTACK_TOP)
        fm1_crash.nested |= FM1_CR_USP;
    /* (v3.5.43, FASE 2) AND WHERE THAT POINTER WAS INSTEAD. The two open captures (draw_graph, isr_timer5) carried a `sp`
     * at the supervisor top, which is what the exception's reload produces on EVERY capture, so it decided nothing. The
     * interrupted pointer decides: inside [_sstack_lo, _sstack_top] means the fault arrived while code was already
     * running on the supervisor stack -- an ISR, or a fault inside the handler -- and the named function was not the one
     * executing. Two compares against numbers this header already holds (no link-time load, no window moved), in the
     * XIP tail where the module has 140 B of cap free; the RAM block is untouched. */
    if (fm1_crash.usp >= FM1_SSTACK_LO && fm1_crash.usp <= FM1_SSTACK_TOP)
        fm1_crash.nested |= FM1_CR_USP_SUP;
    /* (FASE 1) THE CAPTURE IS COMPLETE HERE, AND THIS IS THE LAST STORE BEFORE THE RECORD IS USED. Everything above
     * is written; from this store on the record may be read as this incident's. It is the only commit mark the
     * record needs, and it costs one OR into a word the fault path already writes. */
    fm1_crash.nested |= FM1_CR_FULL;
    fm1_crash_log_add(&fm1_crash);
    fm1_fault(&fm1_crash);
}
