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
     * was 24 words (96 B) and is 24 words (96 B) again: `early` and `gx` joined it, and the width is asserted below
     * in a .noinit that ends at 0x01C7FD50 with no padding anywhere:
     * every byte here is a byte no other diagnostic can use. Nothing that names the fault (#113) touches the field. */
    uint32_t core, nested, stk_used, stage, page, reset;
    /* (v3.5.11) THE GRAPH THE PAGE ASKED FOR, packed: bits 0-7 the graph id the dispatcher matched, 8-16 graph_ht,
     * 17-18 large_kind, 19 page_over, 20 the restore pass. The page number alone could not say which drawing ran
     * when a fault landed in draw_graph; this is one word, written where the dispatch happens. */
    uint32_t gx;
} fm1_crash_t;
/* (FASE 2/3 2026-12-26) THE WIDTH IS THE PROTOCOL. 0x14 sends sizeof(fm1_crash_t) bytes and tools/fm1_crash.py
 * reads 96; a document said 92 for a while because `home` left before `early` and `gx` arrived. This assert makes
 * the compiler refuse a struct that 0x14 would send with another width than the PC decodes. */
_Static_assert(sizeof(fm1_crash_t) == 96, "0x14 sends 96 bytes: tools/fm1_crash.py RECORD_SIZE must match");

/* (FASE 3/3 2026-12-25) THE INCIDENT BEFORE THIS ONE, TWO WORDS BESIDE THE RECORD. `.noinit` cannot hold the four
 * records `FM1_CRASH_LOG` used to print (276 B it does not have), and `proj_slot` owns 15 360 of its 15 696 B. What
 * fits is the part that NAMES the run: its count and its PC. main.c writes the pair in the watchdog branch, reusing
 * the compare it already makes; the red page's second page prints it as `PV <n> <dir>`. The reader has to be in the
 * target build: the console is compiled out there, and an array whose only reader is console.c is dropped by the
 * compiler with its stores (measured on the v3.5.59 ELF: no symbol, no string).
 * A fault capture writes the record IN PLACE (fm1_irq.h passes `&fm1_crash`), so fault over fault still leaves one
 * record; the pair covers the hang path, which is the reset the owner sees. */
/* (FASE 1/10 2026-12-27) [2] IS THE PREDECESSOR'S RET. The pair said WHICH incident and WHERE it stopped, and the
 * question a fault before a hang leaves open is where that fault would have returned to; that is `rets`, the word the
 * CPU exception pushes beside the PC. Four bytes of .noinit that were free, one store at boot. */
static uint32_t fm1_cr_prev[3] __attribute__((section(".noinit"), unused));   /* [0] count, [1] pc, [2] rets */
/* (P0 2026-12-31) WHAT A FULL CAPTURE USED TO OVERWRITE. The RAM block puts the raw SFC_CON in `icfg`
 * and rete/retx in `etm[1..2]`, but the XIP tail replaces both with the packed diagnostics and the branch
 * trace, so the v3.6.30/v3.6.31 FULL captures lost the one word that tells "XIP off / part busy / idle"
 * from "PC outside the guard". This compact copy lives in .noinit beside the record (28 B, NOINIT has
 * 3 884 B free at v3.6.31) and is written by the tail BEFORE those overwrites. Only PC_LIMIT0 (the XIP
 * window that rejected `PC`) is copied: PC_LIMIT1 would add code to `core + unattributed` with no room
 * under its cap in the v3.6.32 ELF (measured 47 366 of 47 360 B, run 53057566875). `magic` is written
 * last and paired with `count`, so a tail that dies halfway cannot present a previous incident as this one. */
#define FM1_FC_MAGIC 0x31434646u                  /* "FFC1" */
typedef struct {
    uint32_t sfc;                             /* raw SFC_CON at the fault (RAM block's icfg) */
    uint32_t rete, retx;                      /* f[17], f[18] */
    uint32_t lim0l, lim0h;                    /* PC_LIMIT0 at the tail (XIP guard bounds) */
    uint32_t count;                           /* pairs with fm1_crash.count */
    uint32_t magic;                           /* written last: FM1_FC_MAGIC */
} fm1_fc_t;
_Static_assert(sizeof(fm1_fc_t) == 28, "forensic copy stays compact in NOINIT");
static fm1_fc_t fm1_fc __attribute__((section(".noinit"), used));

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
/* (FASE 1/6 2026-12-25) THE SUPERVISOR'S OWN RESET LEAVES A MARK, OR IT LEAVES NOTHING.
 * fm1_reset_now() asks for a core reset (PWR_CON bit 4); the next boot sees a SOFT reset, and CR_RST_AMBIENT does
 * not include it -- correctly, because a reboot from the menu or an update's own reset is not a crash. Without a
 * mark the stall the supervisor just detected would reset the unit and leave no record at all, which is the
 * opposite of why it exists. So the supervisor raises FM1_CR_STALL in the same .noinit byte as the flash marks
 * (bit 6, the one that was free), and the boot's record condition takes that bit as it takes a WDT reset: the
 * record is written with vec = 0xFFFFFFFF, the audio halves and the stage of the run that stalled. */
#define FM1_CR_STALL   0x40u
/* (FASE 2/3 P0 2026-12-30) BIT 7, THE ONE THAT WAS FREE: THE EXCEPTION INTERRUPTED CODE THAT WAS ALREADY ON THE
 * SUPERVISOR STACK (an ISR). The RAM block computes it from f[23] (ssp) before its first call: every IRQ wrapper
 * pops its frame back to _sstack_top, so ssp == _sstack_top when the interrupted code was a task, and ssp is BELOW
 * the top while an ISR frame is live. It answers the question the v3.6.17 capture could only guess (the page said
 * CORE 0 and the RETS pointed inside the audio ISR) in a PART capture too, where the tail's USP/USP_SUP class never
 * runs -- and usp cannot answer it there, because an ISR leaves usp at the interrupted task's stack. */
#define FM1_CR_INISR   0x80u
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
static void fm1_crash_log_add(const fm1_crash_t *c)
{
    /* (v3.5.11) the log is the record itself now, so a caller that builds its own record (main.c's WDT/hang one)
     * still has to land in it -- skipping the copy would lose that record. Copying the record onto itself would
     * only spend the loop. */
    if (c != &fm1_crash)
        *(fm1_crash_t *)(void *)&fm1_crash = *c;
    fm1_crash_log_ord++;
}

/* (FASE 1/6 2026-12-26) THE RECORD, COPIED OUT FOR A READER, IN ONE PLACE AND TESTED.
 * It lived inline in felucca.c behind `#if FELUCCA_OTA_CRASH`, where no host test could reach it -- and that
 * arrangement also hid the defect this phase fixed: felucca.c includes ota.c BELOW the block, so the macro was
 * undefined when the block was read and the copy was silently left out of the image (measured on the AC791N ELF of
 * 61debdad: 0x14 replied 8 bytes, status 1, and never touched fm1_crash). Here the header is included by both the
 * firmware and tests/crash_copy_test.c, so the bytes 0x14 sends are the bytes this function writes, and the check
 * runs on the host.
 *
 * Copies `sizeof(fm1_crash_t)` = 96 bytes, four at a time, and only when the magic matches: 0 means "no record", so
 * an empty .noinit can never be read as a record of zeroes. `dst` must be four-byte aligned (ota.c declares ota_rbuf
 * aligned(4) for exactly this). */
static inline __attribute__((always_inline)) int fm1_crash_copy_out(uint8_t *dst)
{
    if (fm1_crash.magic != FM1_CRASH_MAGIC)
        return 0;
    /* (FASE 1/6 2026-12-26) A memcpy CALL, NOT A LOOP. libc.c already carries memcpy for the struct copies the compiler
     * emits, so the 24-iteration word loop only added code: the measured cost of the loop on the AC791N was 54 B of
     * `core + unattributed`, the module at 60 688 of 60 700 B, and the call is a fraction of that. The contract is the
     * same: 96 bytes out, 0 and nothing written without the magic. felucca.c now includes libc.c before this header, so
     * the call has the real prototype; before that it was an implicit `int memcpy()` that conflicted with libc.c's
     * definition on the AC791N build. */
    memcpy(dst, &fm1_crash, sizeof(fm1_crash_t));
    return (int)sizeof(fm1_crash_t);
}
