/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) THE RED SCREEN'S WORDS, CHECKED ON THE HOST.
 *
 * src/crash_info.h turns a crash record into the name a person reads: which class of violation, which
 * vector, which reset. The red screen, `crash` in the console and this test use the same functions, so a
 * wrong table here would be a wrong diagnosis on the unit -- and the unit is where it cannot be checked
 * cheaply. The priority order matters more than any single name: a record that carries both the stack bit
 * and a write-limit bit is a stack overflow (the write into the band is its consequence), and reporting it
 * as BAD WRITE would send the search to the wrong place.
 *
 * Also here: the boot stack paint (hal/fm1_stack.h fm1_stk_intact) and the four-entry log ring, the two
 * pieces of state the report reads.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o /tmp/qgt/crash_report tests/crash_report_test.c -lm
 *   /tmp/qgt/crash_report
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define FM1_STACK_NO_HW            /* no linker script here: the scanning function only */
/* (FASE 1/3 P0 2026-12-27) WHERE THIS HOST'S "CODE" ENDS. On the unit the bound is `_ecode`, the linker's own
 * boundary between .text and the .rodata that follows it (src/ui_dxb_trace.c); a host binary has no such symbol, so
 * the scan takes the boundary as an argument (`cr_trace_scan_hi`) and the cases below prove the rule against
 * 0x02080000: a word at it or above it is data, one instruction below it is code. The real capture of 2026-12-27
 * has a string at 0x02086CDA (above any .text that image has) and code at 0x02059196, and both are in the cases. */
#define CR_TEST_CODE_HI 0x02080000u
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/src/crash_info.h"
#include "../firmware/hal/fm1_stack.h"

static int fails;

static void eq_u(const char *what, uint32_t got, uint32_t want)
{
    if (got != want) {
        printf("FAIL %-34s got %u want %u\n", what, got, want);
        fails++;
    }
}
static void eq_s(const char *what, const char *got, const char *want)
{
    if (strcmp(got, want)) {
        printf("FAIL %-34s got \"%s\" want \"%s\"\n", what, got, want);
        fails++;
    }
}

static fm1_crash_t rec(uint32_t vec, uint32_t emu, uint32_t dbg, uint32_t core)
{
    fm1_crash_t c;
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.vec = vec;
    c.emu = emu;
    c.dbg = dbg;
    c.core = core;
    return c;
}

int main(void)
{
    fm1_crash_t c;
    uint32_t i;
    uint32_t buf[16];
    const uint32_t pat = FM1_STK_PATTERN;

    /* --- cause: the stack bit beats every write/PC bit, on either core --- */
    c = rec(1u, 1u << 3, (1u << 13) | (1u << 12), 0u);
    eq_u("stack+write+pc c0 -> STACK", cr_kind(&c), CR_K_STACK);
    c = rec(1u, 1u << 3, (1u << 11) | (1u << 10), 1u);
    eq_u("stack+write+pc c1 -> STACK", cr_kind(&c), CR_K_STACK);

    /* --- the per-core bits are not shared: core 1's write bit is core 0's PC bit --- */
    c = rec(1u, 0u, 1u << 13, 0u);
    eq_u("dbg 13 core0 -> BAD WRITE", cr_kind(&c), CR_K_WRITE);
    c = rec(1u, 0u, 1u << 13, 1u);
    eq_u("dbg 13 core1 -> not WRITE", cr_kind(&c) == CR_K_WRITE, 0u);
    c = rec(1u, 0u, 1u << 11, 1u);
    eq_u("dbg 11 core1 -> BAD WRITE", cr_kind(&c), CR_K_WRITE);
    c = rec(1u, 0u, 1u << 12, 0u);
    eq_u("dbg 12 core0 -> PC LIMIT", cr_kind(&c), CR_K_PC);
    c = rec(1u, 0u, 1u << 10, 1u);
    eq_u("dbg 10 core1 -> PC LIMIT", cr_kind(&c), CR_K_PC);
    c = rec(1u, 0u, 1u << 20, 0u);
    eq_u("dbg 20 core0 -> INVALID BUS", cr_kind(&c), CR_K_BUS);
    c = rec(1u, 0u, 1u << 18, 1u);
    eq_u("dbg 18 core1 -> INVALID BUS", cr_kind(&c), CR_K_BUS);
    c = rec(1u, 0u, 1u << 7, 0u);
    eq_u("dbg 7 core0 -> MMU", cr_kind(&c), CR_K_MMU);
    c = rec(24u, 0u, 0u, 0u);
    eq_u("a plain IRQ -> INTERRUPT", cr_kind(&c), CR_K_IRQ);
    c = rec(0u, 0u, 0u, 0u);
    eq_u("nothing at all -> NO CAUSE", cr_kind(&c), CR_K_NONE);

    /* --- names --- */
    eq_s("vec 1", cr_vec_name(1u), "CPU EXCEPTION");
    eq_s("vec 11", cr_vec_name(11u), "ALNK0 (AUDIO)");
    eq_s("vec 63", cr_vec_name(63u), "TIMER5 (SCAN)");
    eq_s("vec 5 (unnamed)", cr_vec_name(5u), "IRQ");
    /* (FASE CRASH 2/2 2026-12-24) a watchdog took no vector, and the page used to call it IRQ */
    eq_s("vec -1 (a hang)", cr_vec_name(0xFFFFFFFFu), "NO VECTOR");
    eq_u("the audio stopped with the loop: 3 halves", cr_hang_audio_kept(171921u, 171924u), 0u);
    eq_u("nothing rendered since the loop", cr_hang_audio_kept(500u, 500u), 0u);
    eq_u("the audio outlived the loop: thousands of halves", cr_hang_audio_kept(500u, 6000u), 1u);
    eq_u("the threshold itself counts as kept", cr_hang_audio_kept(0u, CR_HANG_AUDIO_TOGETHER), 1u);
    eq_u("one under the threshold does not", cr_hang_audio_kept(0u, CR_HANG_AUDIO_TOGETHER - 1u), 0u);
    eq_u("halves wrap cleanly", cr_hang_audio_after(0xFFFFFFF0u, 0x10u), 32u);
    eq_s("kind stack", cr_kind_name(CR_K_STACK), "STACK LIMIT");
    eq_s("kind bus", cr_kind_name(CR_K_BUS), "INVALID BUS ACCESS");
    eq_s("kind none", cr_kind_name(CR_K_NONE), "NO CAUSE BITS");
    eq_s("reset wdt", cr_reset_name(CR_RST_WDT | CR_RST_POWER), "WATCHDOG");
    eq_s("reset soft", cr_reset_name(CR_RST_SOFT), "SOFT");
    eq_s("reset power", cr_reset_name(CR_RST_POWER), "POWER-ON");
    eq_s("reset none", cr_reset_name(0u), "?");

    /* --- the six words, in the order they are printed --- */
    c = rec(0x11u, 0x33u, 0x44u, 0u);
    c.pc = 0x22u;
    c.rets = 0x55u;
    c.sp = 0x66u;
    eq_u("field VEC", cr_field(&c, 0u), 0x11u);
    eq_u("field PC", cr_field(&c, 1u), 0x22u);
    eq_u("field RETS", cr_field(&c, 2u), 0x55u);
    eq_u("field EMU", cr_field(&c, 3u), 0x33u);
    eq_u("field DBG", cr_field(&c, 4u), 0x44u);
    eq_u("field SP", cr_field(&c, 5u), 0x66u);
    eq_s("field name 3", cr_field_name(3u), "EMU");

    /* --- the stack paint: intact words from the bottom, first changed word = deepest use --- */
    for (i = 0; i < 16u; i++)
        buf[i] = pat;
    eq_u("all painted, nothing used", fm1_stk_intact(buf, 16u), 16u);
    buf[4] = 0x12345678u;
    eq_u("one word written at 4", fm1_stk_intact(buf, 16u), 4u);
    buf[0] = 0u;
    eq_u("the first word touched", fm1_stk_intact(buf, 16u), 0u);
    for (i = 0; i < 16u; i++)
        buf[i] = 0xFFFFFFFFu;
    eq_u("nothing painted", fm1_stk_intact(buf, 16u), 0u);
    eq_u("zero words", fm1_stk_intact(buf, 0u), 0u);

    /* --- the log ring keeps the last FM1_CRASH_LOG records, the ordinal keeps counting --- */
    memset(fm1_crash_log, 0, sizeof fm1_crash_log);
    fm1_crash_log_ord = 0u;
    for (i = 0; i < 6u; i++) {
        c = rec(1u, 0u, 0u, 0u);
        c.count = i;
        c.pc = 0x1000u + i;
        fm1_crash_log_add(&c);
    }
    eq_u("log ordinal after six", fm1_crash_log_ord, 6u);
    /* (FASE 8/9) THE RING'S CAPACITY IS FM1_CRASH_LOG, not a number copied here: it went from four records
     * to one when the .noinit window filled up, and the property that matters (newest first, the ordinal
     * still counting, the record's own fields intact) holds at any capacity. A ring of zero records has no
     * slot to check, and this says so instead of passing on an empty loop. */
#if FM1_CRASH_LOG >= 1
    eq_u("the newest record is the last one added", fm1_crash_log[0].count, 5u);
    eq_u("its pc follows its record", fm1_crash_log[0].pc, 0x1005u);
#else
    printf("slot: the log ring holds no records (FM1_CRASH_LOG 0): nothing to check, fm1_crash is the report\n");
#endif
#if FM1_CRASH_LOG >= 2
    eq_u("the one before it comes next", fm1_crash_log[1].count, 4u);
    eq_u("and its pc follows its record", fm1_crash_log[1].pc, 0x1004u);
#endif

    /* (v3.4.13) THE TWO THINGS THE REPORT GAINED: where the PC was, and one id per incident. Both are what
     * makes a photo of the red screen comparable to a log; neither may invent a value. */
    eq_s("a fault in XIP names XIP", cr_pc_region(0x02001234u), "XIP");
    eq_s("a fault in the RAM code names RAM", cr_pc_region(0x01C12345u), "RAM");
    eq_s("a PC outside both windows says ?", cr_pc_region(0x08000000u), "?");
    eq_s("no PC says N/A, never a zero address", cr_pc_region(0u), "N/A");
    /* (v3.5.6) THE TWO REAL CAPTURES: an XIP address with bit 23 set. Cleared, each lands on real code
     * (draw_graph+0xd8 in v3.4.64, isr_timer5+2 in v3.5.5); kept, the screen said "?" for both. */
    eq_u("a flagged PC reads back to its XIP address", cr_pc_norm(0x02872F24u), 0x02072F24u);
    eq_u("the other capture, same flag", cr_pc_norm(0x02858E04u), 0x02058E04u);
    eq_u("a plain XIP PC is left alone", cr_pc_norm(0x020015E0u), 0x020015E0u);
    eq_u("a RAM PC is left alone", cr_pc_norm(0x01C12345u), 0x01C12345u);
    eq_u("the flag is not invented for 0x08000000", cr_pc_norm(0x08000000u), 0x08000000u);
    eq_s("a flagged PC names XIP, marked", cr_pc_region(0x02872F24u), "XIP*");
    {
        fm1_crash_t hang = rec(1u, 0u, 0u, 0u);
        hang.vec = 0xFFFFFFFFu;                      /* what the boot log writes for a watchdog reset */
        eq_s("a watchdog record is a hang, not 'no cause bits'", cr_kind_name(cr_kind(&hang)), "HANG (WDT)");
    }
    /* (v3.5.18) WHO STOPPED: the audio's halves after the loop's last iteration. Zero is "the audio stopped too";
     * a positive count is "the audio outlived the loop"; the ring is 32-bit and wraps, so the subtraction must not
     * produce a huge positive number from a wrap. */
    eq_u("a hang with the audio stopped too reads zero halves after the loop", cr_hang_audio_after(5u, 5u), 0u);
    eq_u("the audio outlived the loop by its own count", cr_hang_audio_after(5u, 9u), 4u);
    eq_u("the halves wrap 32 bits and still count forward", cr_hang_audio_after(0xFFFFFFFEu, 2u), 4u);
    {
        fm1_crash_t a = rec(1u, 0x02001234u, 0u, 0u), b2 = a;
        eq_u("the same record has one id", cr_incident(&a), cr_incident(&b2));
        b2.pc = 0x02001238u;                          /* four bytes on: a different fault site */
        if (cr_incident(&a) == cr_incident(&b2)) {
            printf("FAIL %-34s two PCs share one id\n", "the id follows the PC");
            fails++;
        }
        b2 = a;
        b2.uptime_ms = a.uptime_ms + 1u;
        if (cr_incident(&a) == cr_incident(&b2)) {
            printf("FAIL %-34s two runtimes share one id\n", "the id follows the uptime");
            fails++;
        }
    }

    /* (FASE 9/10) repeated faults (1000 controlled resets of the log) keep the ordinal and newest record */
    {
        uint32_t base = fm1_crash_log_ord;
        for (i = 0; i < 1000u; i++) {
            c = rec(1u, 0u, 0u, 0u);
            c.count = i;
            c.pc = 0x2000u + i;
            fm1_crash_log_add(&c);
        }
        eq_u("1000 records advance the ordinal", fm1_crash_log_ord - base, 1000u);
        eq_u("1000 records leave the newest", fm1_crash_log[0].count, 999u);
    }
    /* (FASE 9/10) the packed diagnostics keep the record width (NOINIT is exact) and decode cleanly */
    {
        uint32_t p = cr_pack(14u, 3u, 0x5Au, 0xFEu, 97u, 1u);
        eq_u("pack engine", cr_ic_eng(p), 14u);
        eq_u("pack core1 faults", cr_ic_c1(p), 3u);
        eq_u("pack watchdog", cr_ic_wdt(p), 0x5Au);
        eq_u("pack lost halves", cr_ic_lost(p), 0xFEu);
        eq_u("pack audio peak", cr_ic_peak(p), 97u);
        eq_u("pack in audio", cr_ic_in(p), 1u);
        eq_u("pack saturates engine", cr_ic_eng(cr_pack(0xFFu, 0xFFu, 0x1FFu, 0x1FFu, 0xFFu, 3u)), 15u);
        /* (2026-12-22) 23 words: the record lost `home`, a word nothing wrote and nothing read (felucca_dbg.home is
         * the live copy), so .noinit gives 4 B back in a window with no padding. The guard stays: a field added without
         * saying so still fails here.
         * 23 words: the 11 header words, the 4-entry branch trace, early, the six FASE 3/9 words and the graph
         * breadcrumb the v3.5.11 record added (gx). It was stated as 92 B here and never moved with the field, so
         * the host suite was red on a number, not on the layout; both the word count and the bytes are checked. */
        /* (FASE 1b 2026-12-23) 24, NOT 23: `usp` (the interrupted user SP) joined the record. It is the word that
         * turns "sp = 0x01C7BFFC" from a puzzle into evidence -- the handler's frame base, reloaded to _sstack_top by
         * the exception -- next to the pointer the fault actually interrupted. NOINIT had 68 B free and this spends
         * 4 of them; no window moved. */
        eq_u("record width, 24 words", (uint32_t)(sizeof(fm1_crash_t) / sizeof(uint32_t)), 24u);
        eq_u("record width, 96 bytes", (uint32_t)sizeof(fm1_crash_t), 96u);
    }
    /* (FASE 9/10) the stack paint covers the user stack whole (boot runs on the supervisor stack) */
    {
        uint32_t ub = 0, sb = 0;
        fm1_stk_plan(0x01C7B000u, 0x01C76900u, 0x01C7A000u, 0x01C7A100u, 0x01C7C000u, &ub, &sb);
        eq_u("user stack painted to its top", ub, 0x01C7A000u);
        eq_u("supervisor stack keeps the 512 B margin", sb, 0x01C7B000u - 512u);
        fm1_stk_plan(0x00000000u, 0x01C76900u, 0x01C7A000u, 0x01C7A100u, 0x01C7C000u, &ub, &sb);
        eq_u("a sp outside sstack paints it whole", sb, 0x01C7C000u);
    }

    {   /* (FASE 2, BUG 113) the branch trace the debug unit did not keep: the crash record had pc outside the
         * image, rets inside graph_h and nothing else, so the four etm words now come from the interrupted stack
         * when the unit's trace has no code address. The stack of that report, as far as the words it held:
         * graph_h's return into draw_graph (0x0204108E is the call site, 0x02058DFE the frame above it), a
         * non-code word, an ODD word (not an instruction boundary in pi32v2), the pc of the report -- outside
         * the image -- and one more frame. */
        static const uint32_t st[8] = {0x00000000u, 0x00000001u, 0x0204108Eu, 0x12345678u, 0x02058DFEu,
                                       0x02000003u, 0x02858E04u, 0x02012344u};
        uint32_t out[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        eq_u("trace from the stack: the three code words it holds, nearest frame first", cr_trace_scan(out, 4, st, 8), 3);
        eq_u("trace: etm0 is graph_h's call site", out[0], 0x0204108Eu);
        eq_u("trace: etm1 is the frame above it", out[1], 0x02058DFEu);
        eq_u("trace: the odd word and the pc outside the image are skipped", out[2], 0x02012344u);
        eq_u("trace: nothing invented when the stack runs out", out[3], 0xFFFFFFFFu);
        eq_u("trace: an empty stack yields none", cr_trace_scan(out, 4, (const uint32_t[4]){0u, 0u, 0u, 0u}, 4), 0);
        eq_u("trace: never past the caller's count", cr_trace_scan(out, 1, st, 8), 1);
        eq_u("trace: a null stack is refused, not read", cr_trace_scan(out, 4, 0, 4), 0);

        /* (FASE 1/3 P0 2026-12-27) THE CAPTURE THAT ASKED FOR THIS FILTER. The 0x14 read of the unit on
         * 2026-12-27 (tests/data/fm1_crash_unit_2026-12-27.json) came back with etm1 = 0x02086CDA, which is the
         * string ".TR.PING. M-WIDE. USB..." in the image's .rodata: it is inside the XIP window, so the old filter
         * kept it as a return address of a frame that never existed. The words below are that record's own:
         * a data pointer, code, code, the same data pointer, and a word that is not even aligned. */
        static const uint32_t cap[5] = {0x02086CDAu, 0x02059196u, 0x020152D6u, 0x02086CDAu, 0x02000003u};
        uint32_t cout[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        eq_u("trace of 2026-12-27: only the code words survive", cr_trace_scan_hi(cout, 4, cap, 5, CR_TEST_CODE_HI), 2);
        eq_u("trace of 2026-12-27: etm0 is draw_graph's call site", cout[0], 0x02059196u);
        eq_u("trace of 2026-12-27: etm1 is cv_text_in's", cout[1], 0x020152D6u);
        eq_u("trace of 2026-12-27: the string is not a frame", cout[2], 0xFFFFFFFFu);
        /* the boundary itself: at _ecode is .rodata, one instruction below it is the last .text byte pair */
        static const uint32_t edge[3] = {CR_TEST_CODE_HI, CR_TEST_CODE_HI - 2u, CR_TEST_CODE_HI + 0x1000u};
        uint32_t eout[2] = {0u, 0u};
        eq_u("trace: the boundary is the code's, not the window's", cr_trace_scan_hi(eout, 2, edge, 3, CR_TEST_CODE_HI), 1);
        eq_u("trace: the last instruction below _ecode is code", eout[0], CR_TEST_CODE_HI - 2u);
        /* the same words through the firmware's own entry point: on a host its bound is the window, so the string
         * is kept there -- which is exactly the behaviour the target no longer has, and why the rule takes the
         * boundary as an argument instead of a constant a host cannot know. */
        eq_u("trace: the host entry keeps the window's bound (and the target does not)", cr_trace_scan(cout, 4, cap, 5), 4);
    }

    if (fails) {
        printf("crash_report: %d FAIL\n", fails);
        return 1;
    }
    printf("crash_report: ok (decoding, priority, names, log ring, stack scan, region, incident id, diag pack, stack plan)\n");
    return 0;
}
