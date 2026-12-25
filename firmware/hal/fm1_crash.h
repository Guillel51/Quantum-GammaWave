/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) THE CRASH RECORD'S TYPE, SEPARATE FROM THE INTERRUPT CONTROLLER.
 *
 * fm1_irq.h needs the record, and so do the decoder (src/crash_info.h) and the tests, which build on the
 * host where fm1_irq.h's pi32v2 inline asm cannot. The type and its log therefore live here, with no
 * register access and no dependencies beyond stdint.h; fm1_irq.h includes this and only adds the code
 * that fills it.
 */
#pragma once
#include <stdint.h>

#define FM1_CRASH_MAGIC 0x43525348u          /* "CRSH" */
/* (FASE 1 2026-12-23) WHAT `nested` HOLDS, NAMED, BECAUSE THE FIRST FLAG WAS NOT ENOUGH.
 * 1  NESTED  a fault arrived while the report was being written; the record is the FIRST fault's.
 * 2  FULL    every word below was written by THIS incident. Absent = the capture did not finish: a reset took the
 *            unit between the RAM stores and the tail, so the words the tail writes (icfg, uptime, etm, stage,
 *            page, core, stk_used) are the previous incident's or zero and must not be read as this one's.
 * 8  SP      the frame's sp was outside the supervisor stack (fine unless the record says otherwise).
 * The RAM block clears this word as its FIRST store and the tail sets FULL as its LAST one, so a torn capture reads
 * as partial by construction: there is no window where a half-written record claims to be complete, and the record
 * of the run before it is never overwritten by a capture that did not happen. */
#define FM1_CR_NESTED 1u
#define FM1_CR_FULL   2u
/* (FASE 1b) 8 was "the frame's sp was outside the supervisor stack", which every CPU exception satisfies by design:
 * the handler runs from _sstack_top. It now says what is evidence of something real: `usp` (the interrupted code's
 * stack pointer) is outside the user stack window, so the frame the fault took was not on its own stack. */
#define FM1_CR_USP    8u
/* (v3.5.43, FASE 2) BIT 4 WAS RESERVED FOR AN IRQ MARKER THAT WAS NEVER WRITTEN; IT CARRIES THE SP'S CLASS NOW.
 * The two open captures (draw_graph, isr_timer5) both read a `sp` at the supervisor top, and `sp` cannot tell the two
 * things that produce it: the exception's own reload (fm1_vec.S, every capture) or code that really ran on the supervisor
 * stack. `usp` can. Three classes, three answers:
 *   usp inside [_ustack_lo, _ustack_top]   the fault interrupted TASK code, on its own stack. Healthy.
 *   usp inside [_sstack_lo, _sstack_top]   the fault interrupted code that was ALREADY on the supervisor stack -- an ISR,
 *                                         or a fault inside the fault handler. Set together with FM1_CR_USP, because that
 *                                         pointer is outside the user window too; this bit is what says WHY.
 *   usp anywhere else                     neither stack: a real loss (a corrupt usp, an overflow past a stack's end).
 * So a `draw_graph` capture with bit 4 set is not a graph that lost its stack: draw_graph was not even running when the
 * fault arrived. That is the question the next photo answers, and it costs one compare in the XIP tail. */
#define FM1_CR_USP_SUP 4u
typedef struct {
    uint32_t magic, count, vec, pc, rets, emu, dbg, sp, psr, icfg, uptime_ms;
    /* (FASE 1b 2026-12-23) THE SP THE FAULT INTERRUPTED, WHICH IS NOT THE ONE `sp` CARRIES. The two captures of bug
     * #113 read sp = 0x01C7BFFC and 0x01C7BFF0, four and sixteen bytes under _sstack_top, and the report printed them
     * as if a running frame had them. fm1_vec.S says what they are: the CPU exception reloads the supervisor stack
     * pointer to the value boot set (the top) and the stub pushes rets on it, so `[--sp] = {sp, ...}` stores
     * _sstack_top - 4 -- the HANDLER's frame base, always. The frame the fault interrupted lives on the user stack, and
     * its pointer is f[22], which the stub already pushes as f[22] usp. Four bytes of .noinit (68 free) buy the word
     * the photo needs: the real sp of the interrupted code. `sp` keeps the raw handler value, so nothing is lost. */
    uint32_t usp;
    uint32_t etm[4];                          /* the branch trace: where it came from, four PCs back */
    uint32_t early;                          /* consecutive crashes < 3 s after boot */
    /* (FASE 3/9) what the report was missing to name a cause: which core, what the main loop was doing
     * (the same breadcrumbs a WDT reset leaves), how much stack the run had used, whether the report
     * itself faulted, and the reset that started the run */
    /* (2026-12-22) `home` WAS HERE AND IS GONE: 4 B of the tightest window spent on state nothing wrote and nothing
     * read. The main loop's HOME flag has its own live copy in felucca_dbg.home (main.c writes it every frame and the
     * console prints it), so the record's field was a second name for the same fact with no writer at all. The record
     * is now 23 words (92 B) instead of 24 (96 B) in a .noinit that ends at 0x01C7FD50 with no padding anywhere:
     * every byte here is a byte no other diagnostic can use. Nothing that names the fault (#113) touches the field. */
    uint32_t core, nested, stk_used, stage, page, reset;
    /* (v3.5.11) THE GRAPH THE PAGE ASKED FOR, packed: bits 0-7 the graph id the dispatcher matched, 8-16 graph_ht,
     * 17-18 large_kind, 19 page_over, 20 the restore pass. The page number alone could not say which drawing ran
     * when a fault landed in draw_graph; this is one word, written where the dispatch happens. */
    uint32_t gx;
} fm1_crash_t;

#define FM1_CRASH_LOG 1u                     /* how many records the console can still print (FASE 8/9: was 4;
                                              * the extra three cost 276 B of .noinit, and the window cannot
                                              * grow: it ends at 0x01C7FD50 where boot_info/mailboxes start.
                                              * fm1_crash, the record the crash page reads, is untouched) */
/* Not static: .noinit holds whatever the last run (or power-on) left, and a
 * file-local object would let the compiler assume its zero initial value and
 * fold the magic check away. */
fm1_crash_t fm1_crash __attribute__((section(".noinit")));
/* (v3.5.11) THE LOG WAS A COPY OF THE RECORD. With FM1_CRASH_LOG at 1 it held fm1_crash itself, once: 88 B of
 * .noinit that the window cannot grow to hold, spent on a duplicate. The name stays an alias, so the console's
 * loop and the WDT boot path read the same bytes and nothing else changes; the freed 88 B pay for the graph
 * breadcrumb below. */
#define fm1_crash_log (&fm1_crash)
uint32_t fm1_crash_log_ord __attribute__((section(".noinit")));

/* (v3.5.12) THE GUARD THAT KEEPS THE FIRST FAULT, AS A VALUE AND NOT AS A LOCAL.
 * It was a `static volatile` inside fm1_fault_c, so the policy -- first fault records, a fault while reporting
 * keeps that record and stops -- could only be read in the source, never run. Here it is two stores, portable,
 * and tests/crash_record_test.c drives it on the host: take() answers 0 for the first fault (the caller writes
 * the record) and 1 for any fault taken before release() (the caller keeps the record and stops). It lives in
 * .noinit like the record, so a reset that loses RAM does not leave a stale 1 behind. */
uint32_t fm1_crash_in_fault __attribute__((section(".noinit")));
/* (FASE CRASH 3/3 2026-12-24) THE TWO MARKS THE NEXT CAPTURE NEEDS, AND NOBODY WROTE THEM BEFORE.
 * The unit's capture of 2026-12-24 (HANG (WDT), LOOP 139924 ms, AUD+3, PAGE 71 ARP) left three families that all look
 * the same on the page: the flash window open (XIP off, so no instruction of the image can be fetched), interrupts
 * masked with a wait inside, or a clock or supply that stopped the whole chip. One byte answers the first two, and it
 * costs one store per flash call, in XIP, and nothing at all until a flash call happens:
 *   FM1_CR_INFLASH  set for the length of a flash entry point, cleared when it returns. XIP is off exactly inside it.
 *   FM1_CR_IROFF    set while the same call has interrupts masked.
 * A call that never returns leaves its bit set -- that is the whole point -- and the boot copies the bits into the
 * record's flags before it clears the byte, so the page and `crash` on the console can say which family it was.
 * It lives in .noinit with the record and for the same reason: it has to outlive the reset it describes. */
#define FM1_CR_INFLASH 0x10u
#define FM1_CR_IROFF   0x20u
#define FM1_CR_MARKS   (FM1_CR_INFLASH | FM1_CR_IROFF)
uint8_t fm1_cr_marks __attribute__((section(".noinit")));
/* always_inline AND NOT A PLAIN static: at -Oz the compiler emitted fm1_irq_off() -- also a one-line helper --
 * out of line in .text, and the call from the RAM block into XIP is the one dependency that block cannot survive.
 * The build's rule saw this one too (call <fm1_crash_take : 200017a>), so the two stores stay in the caller. */
static inline __attribute__((always_inline)) uint32_t fm1_crash_take(void)
{
    if (fm1_crash_in_fault)
        return 1u;
    fm1_crash_in_fault = 1u;
    return 0u;
}
static inline __attribute__((always_inline)) void fm1_crash_release(void) { fm1_crash_in_fault = 0u; }

/* (FASE 3/9) ONE ENTRY PER CRASH OR HANG, so the red screen is not the only evidence: after a reboot the
 * console's `crash` still prints the last four (vec, pc, cause, the stage of the main loop, the stack). */
/* (2026-12-25) THE INCIDENT BEFORE THIS ONE IS NO LONGER ERASED BY THE NEXT ONE. `.noinit` cannot hold the four
 * records `FM1_CRASH_LOG` used to (276 B it does not have), so what comes back is the part that names the run: the
 * count and the PC of the incident this one replaces. A unit that hangs twice used to show only the second; the
 * console now prints the first beside it, which is what tells one hang apart from a loop of them.
 *
 * WHERE IT HOLDS, AND WHERE IT CANNOT. `fm1_crash_log_add` is the funnel main.c's hang record goes through, so a
 * hang keeps the record it replaces. A fault capture writes the record IN PLACE (fm1_irq.h passes `&fm1_crash`, and
 * the stub fills the same bytes), so a fault over a fault still has one record; that is a limit of `.noinit`, not a
 * claim. Two words, and the window's free 60 B pay for them without touching `proj_slot`. */
/* It lives in the header, static, because two host tests (crash_record_test, crash_report_test) include this file
 * and call fm1_crash_log_add on their own: an external definition in ui_dxb_crash.c would leave them without a
 * symbol, and a stub in each of them is the same code written twice. The firmware is one unity build, so this is
 * one array there, in .noinit, next to the record it belongs to. */
static uint32_t fm1_cr_prev[2] __attribute__((section(".noinit"), unused));   /* [0] count, [1] pc */
/* NOINLINE, MEASURED: inlined at its one call site it put `core + unattributed` at 60 410 B against a 60 400 cap.
 * One out-of-line body and a call is smaller than the two conditional stores the inliner produced, and a crash path
 * has no reason to trade bytes for a call. */
static void fm1_cr_prev_keep(void) __attribute__((noinline));
static void fm1_cr_prev_keep(void)
{
    uint32_t ok = fm1_crash.magic == FM1_CRASH_MAGIC;   /* nothing readable: no predecessor, not the old words */
    fm1_cr_prev[0] = ok ? fm1_crash.count : 0u;
    fm1_cr_prev[1] = ok ? fm1_crash.pc : 0u;
}

static void fm1_crash_log_add(const fm1_crash_t *c)
{
    /* (v3.5.11) the log is the record itself now, so a caller that builds its own record (main.c's WDT/hang one)
     * still has to land in it -- skipping the copy would lose that record. Copying the record onto itself would
     * only spend the loop. (2026-12-25) before that copy, the record being replaced leaves its count and PC in
     * fm1_cr_prev: the only place a second hang's predecessor can still be read. */
    if (c != &fm1_crash) {
        fm1_cr_prev_keep();
        *(fm1_crash_t *)(void *)&fm1_crash = *c;
    }
    fm1_crash_log_ord++;
}
