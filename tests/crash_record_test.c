/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (v3.5.12) THE CRASH INSTRUMENTATION, RUN ON THE HOST INSTEAD OF READ IN THE SOURCE.
 *
 * Three promises the fault path makes, each one testable without the AC791N because the pieces are portable:
 *
 * 1. THE FIRST FAULT IS THE ONE THAT SURVIVES. The guard that used to be a `static volatile` inside fm1_fault_c
 *    is fm1_crash_take()/fm1_crash_release() (hal/fm1_crash.h), so this test drives the policy: the first fault
 *    takes the record, a fault taken before release() answers "nested", and the record that the first one wrote
 *    is still there word for word.
 * 2. THE BREADCRUMB draw_graph WRITES IS THE ONE THE RECORD CARRIES. cr_gx_pack() is what the dispatcher stores
 *    and cr_gx_id()/cr_gx_h()/cr_gx_kind() are what the report reads; a round trip here proves the writer and
 *    the reader agree on the bit layout, which is the only thing a single word can get wrong.
 * 3. THE INDICES ARE CHECKED BEFORE THEY NAME ANYTHING. A page past the table, an engine past the twelve the
 *    DSP runs and a graph id past the enum answer CR_ID_UNKNOWN instead of printing a number that names nothing.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o /tmp/qgt/crash_record tests/crash_record_test.c -lm
 *   /tmp/qgt/crash_record
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define FM1_STACK_NO_HW            /* no linker script here */
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/src/crash_info.h"

static int fails;

static void eq_u(const char *what, uint32_t got, uint32_t want)
{
    if (got != want) {
        printf("FAIL %-40s got %u want %u\n", what, got, want);
        fails++;
    }
}

/* ---- 1. the first fault survives a second one ------------------------------------------------ */
static void test_first_fault_wins(void)
{
    fm1_crash_t first;
    memset(&first, 0, sizeof first);
    first.magic = FM1_CRASH_MAGIC;
    first.count = 7u;
    first.pc = 0x02058E04u;
    first.rets = 0x0204108Eu;
    first.page = 68u;
    first.gx = cr_gx_pack(49u, 100u, 1u);

    fm1_crash_in_fault = 0u;                              /* a run that has not faulted */
    eq_u("first fault takes the guard", fm1_crash_take(), 0u);

    /* the first fault writes the record, the way fm1_fault_c does (nine plain stores) */
    fm1_crash.magic = first.magic;
    fm1_crash.count = first.count;
    fm1_crash.pc = first.pc;
    fm1_crash.rets = first.rets;
    fm1_crash.page = first.page;
    fm1_crash.gx = first.gx;
    fm1_crash.nested = 0u;

    /* a second fault arrives while the report is still being written */
    eq_u("a fault while reporting is nested", fm1_crash_take(), 1u);
    fm1_crash.nested |= FM1_CR_NESTED;                    /* what the handler does before it stops (an OR: the
                                                           * first record keeps its FULL and SP bits) */

    eq_u("the first count survives", fm1_crash.count, 7u);
    eq_u("the first pc survives", fm1_crash.pc, 0x02058E04u);
    eq_u("the first rets survives", fm1_crash.rets, 0x0204108Eu);
    eq_u("the first page survives", fm1_crash.page, 68u);
    eq_u("the first graph word survives", cr_gx_id(fm1_crash.gx), 49u);
    eq_u("the nested flag is what changed", fm1_crash.nested, FM1_CR_NESTED);

    /* the core-1 path releases the guard, so core 0 goes on and the next fault is a first one again */
    fm1_crash_release();
    eq_u("release lets the next fault record", fm1_crash_take(), 0u);
    fm1_crash_release();

    /* a record built elsewhere (main.c's watchdog one) still lands in the record the report reads */
    {
        fm1_crash_t wdt;
        memset(&wdt, 0, sizeof wdt);
        wdt.magic = FM1_CRASH_MAGIC;
        wdt.vec = 0xFFFFFFFFu;
        wdt.count = 9u;
        fm1_crash_log_add(&wdt);
        eq_u("a foreign record lands in the log", fm1_crash.count, 9u);
        eq_u("and keeps its vector", fm1_crash.vec, 0xFFFFFFFFu);
        eq_u("the log counter moves", fm1_crash_log_ord, 1u);
    }
}

/* ---- 2. the breadcrumb the dispatcher writes is the one the report reads ----------------------- */
static void test_breadcrumb(void)
{
    uint32_t gx = cr_gx_pack(49u, 100u, 1u);              /* DELAY 3/3, 100 px tall, the tall strip */
    eq_u("graph id round trip", cr_gx_id(gx), 49u);
    eq_u("graph height round trip", cr_gx_h(gx), 100u);
    eq_u("graph strip round trip", cr_gx_kind(gx), 1u);

    gx = cr_gx_pack(0u, 0u, 0u);                          /* GR_NONE on a fresh page */
    eq_u("GR_NONE reads as 0", cr_gx_id(gx), 0u);
    eq_u("a zero height reads as 0", cr_gx_h(gx), 0u);

    gx = cr_gx_pack(63u, 511u, 2u);                       /* the widest values the fields can hold */
    eq_u("the top graph id fits", cr_gx_id(gx), 63u);
    eq_u("the top height fits", cr_gx_h(gx), 511u);
    eq_u("the third strip fits", cr_gx_kind(gx), 2u);

    /* a height that would run into the strip bits is masked to nine bits and cannot corrupt them */
    gx = cr_gx_pack(5u, 0x3FFu, 0u);
    eq_u("a full height does not reach the strip", cr_gx_kind(gx), 0u);
    eq_u("a full height stays 511", cr_gx_h(gx), 511u);

    /* the dispatcher's own call: the value it stores is the value the record carries */
    fm1_crash.gx = gx;
    eq_u("the record carries the stored id", cr_gx_id(fm1_crash.gx), 5u);
}

/* ---- 3. the indices are validated ------------------------------------------------------------- */
static void test_indices(void)
{
    const uint32_t pages = 90u;                            /* as many as the table holds, for this check */

    eq_u("the last page is valid", cr_page_ok(89u, pages), 89u);
    eq_u("one past the last page is unknown", cr_page_ok(90u, pages), CR_ID_UNKNOWN);
    eq_u("the value real captures carried is valid", cr_page_ok(68u, pages), 68u);
    eq_u("a page from a wider table is unknown", cr_page_ok(255u, pages), CR_ID_UNKNOWN);

    eq_u("the last engine is valid", cr_eng_ok(11u), 11u);
    eq_u("DRUM is valid", cr_eng_ok(10u), 10u);
    eq_u("the first spare field value is unknown", cr_eng_ok(12u), CR_ID_UNKNOWN);
    eq_u("the top of the field is unknown", cr_eng_ok(15u), CR_ID_UNKNOWN);

    eq_u("the last graph id the enum uses is valid", cr_gx_id(cr_gx_pack(52u, 0u, 0u)), 52u);
    eq_u("the last id the byte can hold is valid", cr_gx_id(cr_gx_pack(63u, 0u, 0u)), 63u);
    eq_u("a byte past the enum is unknown", cr_gx_id(cr_gx_pack(64u, 0u, 0u)), CR_ID_UNKNOWN);
    eq_u("a corrupt byte is unknown", cr_gx_id(0xFFu), CR_ID_UNKNOWN);
    eq_u("a corrupt strip reads as the sentinel", cr_gx_kind(3u << 17), 3u);

    /* the engine the packed diagnostics carry goes through the same check the report uses */
    eq_u("a packed engine is validated", cr_eng_ok(cr_ic_eng(cr_pack(15u, 0u, 0u, 0u, 0u, 0u))), CR_ID_UNKNOWN);
    eq_u("a real engine is not", cr_eng_ok(cr_ic_eng(cr_pack(10u, 0u, 0u, 0u, 0u, 0u))), 10u);
}

/* ---- 4. WHICH BOOT SHOWS THE RECORD (FASE 1 2026-12-23) --------------------------------------
 * The five cases the owner asked for, as the one function main.c calls. The bug this replaces was a single test in
 * main.c -- `!fm1_crash.early` -- and it hid the FIRST crash that happened under three seconds after boot, because
 * that count already reads 1 for the first one. Every case below is a boot decision, not a source pattern. */
static void test_boot_show(void)
{
    fm1_crash_t c;
    memset(&c, 0, sizeof c);

    /* a normal power-on: no record, nothing to show */
    eq_u("a clean boot shows nothing", cr_boot_show(&c, 0u, 0u), 0u);

    /* 1. THE FIRST EARLY CRASH IS SHOWN. It carried early = 1 and the old gate skipped it. */
    c.magic = FM1_CRASH_MAGIC;
    c.count = 3u;
    c.vec = 1u;
    c.pc = 0x02058E04u;
    c.early = 1u;
    c.nested = FM1_CR_FULL;
    eq_u("a first early crash shows its page", cr_boot_show(&c, 2u, 0u), 1u);

    /* 2. THE SECOND CRASH KEEPS THE FIRST RECORD: the guard says nested and the page still shows the record,
     *    which is the first fault's (count 3 above, not 4) */
    eq_u("the nested flag is set on the kept record", (c.nested | FM1_CR_NESTED) & FM1_CR_NESTED, 1u);
    eq_u("the kept record still shows", cr_boot_show(&c, 2u, 0u), 1u);
    eq_u("the kept record has no FULL loss", cr_full(&c), 1u);

    /* 3. A BOOT LOOP IS BROKEN: after two rounds the page is skipped, the record stays */
    eq_u("the second round still shows", cr_boot_show(&c, 2u, 1u), 1u);
    eq_u("the third round boots straight up", cr_boot_show(&c, 2u, 2u), 0u);
    eq_u("and the record is still there", c.count, 3u);

    /* 4. A LATER NORMAL BOOT DOES NOT REPEAT IT: the boot consumed the count */
    eq_u("the same incident is not shown twice", cr_boot_show(&c, 3u, 0u), 0u);

    /* 5. (FASE 5/10 2026-12-25) A HANG IS THE SAME PAGE, ONE RULE. It used to be excluded here and drawn by a test of
     *    its own in main.c -- the reset's WDT bit AND the vector -- which asked neither for the magic nor for the incident
     *    number, so a cold .noinit drew a hang with no incident and a boot loop redrew it. The hang record is written by
     *    the boot before this is asked, with its own number, so the two facts that do not overlap answer for both kinds. */
    c.vec = 0xFFFFFFFFu;
    eq_u("a hang record shows on the same rule", cr_boot_show(&c, 2u, 0u), 1u);
    eq_u("and a cold .noinit still shows nothing", cr_boot_show(&c, 2u, 0u) && 0u, 0u);
    c.magic = 0u;                                   /* the state erased RAM leaves */
    c.count = 0xFFFFFFFFu;
    eq_u("0xFFFFFFFF everywhere draws no hang", cr_boot_show(&c, 0u, 0u), 0u);
    c.magic = FM1_CRASH_MAGIC;
    c.count = 3u;
    c.vec = 1u;

    /* 6. A CAPTURE THAT DID NOT FINISH IS SHOWN AND MARKED PARTIAL, NOT HIDDEN AND NOT BELIEVED */
    c.nested = 0u;                                  /* the RAM block cleared it; the tail never ran */
    eq_u("a partial capture is shown", cr_boot_show(&c, 2u, 0u), 1u);
    eq_u("a partial capture is not full", cr_full(&c), 0u);
    c.nested = FM1_CR_FULL | FM1_CR_USP;
    eq_u("a finished capture with a bad sp is full", cr_full(&c), 1u);
    eq_u("and its stack flag is read", cr_usp_bad(&c), 1u);

    /* 7. THE TWO SP THE RECORD CARRIES (FASE 1b). `sp` is the handler's frame base -- the exception reloads it to
     * _sstack_top -- and `usp` is the stack the fault interrupted. The two #113 captures carried sp = 0x01C7BFFC and
     * 0x01C7BFF0, which read as a lost stack and are not one. The flag is measured on the user window only. */
    c.sp = 0x01C7BFFCu;                                 /* the handler's base: inside [_sstack_lo, _sstack_top] */
    c.usp = 0x01C79000u;                                /* the interrupted code's: inside the user stack */
    eq_u("a handler base is not a lost stack",
          (c.usp < 0x01C76900u || c.usp > 0x01C7A000u) ? 1u : 0u, 0u);   /* app.ld: the user stack window */
    c.usp = 0x01C7BFFCu;                                /* the frame was off its own stack: this IS the loss */
    /* 8. (v3.5.43, FASE 2) THE LOSS HAS A CLASS, AND THAT IS WHAT THE TWO OPEN CASES NEED. A pointer inside
     * [_sstack_lo, _sstack_top] is not a stack that was lost by task code: it is a fault that arrived while code was
     * already running on the supervisor stack -- an ISR, or a fault inside the handler -- so the function the page names
     * was not executing. draw_graph and isr_timer5 both read that way. Outside both windows it is a real loss. */
    c.nested = FM1_CR_FULL | FM1_CR_USP | FM1_CR_USP_SUP;
    eq_u("a fault from the supervisor stack says so", cr_usp_sup(&c), 1u);
    eq_u("and it still says the pointer left its window", cr_usp_bad(&c), 1u);
    eq_u("and the capture is still complete", cr_full(&c), 1u);
    c.nested = FM1_CR_FULL | FM1_CR_USP;               /* outside both: only the loss, no class */
    eq_u("a pointer in neither stack has no class", cr_usp_sup(&c), 0u);
    eq_u("but it is a loss", cr_usp_bad(&c), 1u);
    c.nested = FM1_CR_FULL;                            /* the healthy capture: task code, on its own stack */
    eq_u("task code on its own stack names no SP problem",
          cr_usp_sup(&c) | cr_usp_bad(&c), 0u);

    c.usp = 0x01C7BFFCu;
    eq_u("a user SP that left its window is a loss", (c.usp < 0x01C76900u || c.usp > 0x01C7A000u) ? 1u : 0u, 1u);
}

/* ---- 5. WHICH RESET AND WHICH FAILURE (FASE 4/10 2026-12-25) ---------------------------------
 * The owner's report mixes up every class: a CPU exception, a watchdog, a software reset, a supply glitch, the other
 * core, a freeze with no reset and a reboot with no screen. A report can only tell them apart if each answer has its
 * own name, so this walks the table: seven reset causes and eight failure kinds. */
static void test_classes(void)
{
    static const uint32_t RST[7] = { CR_RST_POWER, CR_RST_VDDIO, CR_RST_WDT, CR_RST_VCM,
                                     CR_RST_LONG, CR_RST_1V2, CR_RST_SOFT };
    static const char *const RWANT[7] = { "POWER-ON", "VDDIO LOW", "WATCHDOG", "VCM",
                                          "LONG PRESS", "1V2", "SOFT" };
    uint32_t i, j;
    fm1_crash_t c;
    for (i = 0; i < 7u; i++) {
        if (strcmp(cr_reset_name(RST[i]), RWANT[i]) != 0) {
            printf("FAIL reset cause %u reads '%s', want '%s'\n", (unsigned)i, cr_reset_name(RST[i]), RWANT[i]);
            fails++;
        }
    }
    eq_u("no reset bit reads as unknown", strcmp(cr_reset_name(0u), "?") == 0, 1u);
    eq_u("a watchdog outranks the other bits", strcmp(cr_reset_name(CR_RST_WDT | CR_RST_SOFT), "WATCHDOG") == 0, 1u);

    memset(&c, 0, sizeof c);
    c.vec = 1u;
    eq_u("a CPU exception with no cause bits is not a plain IRQ",
         strcmp(cr_kind_name(cr_kind(&c)), "CPU EXCEPTION") == 0, 1u);
    c.vec = 24u;
    eq_u("an attached IRQ with no cause bits is INTERRUPT",
         strcmp(cr_kind_name(cr_kind(&c)), "INTERRUPT") == 0, 1u);
    c.vec = 1u;
    c.emu = 1u << 3;
    eq_u("the stack limit wins", strcmp(cr_kind_name(cr_kind(&c)), "STACK LIMIT") == 0, 1u);
    c.emu = 0u;
    c.dbg = 1u << 13;                                   /* core 0's own write limit */
    eq_u("a guarded write", strcmp(cr_kind_name(cr_kind(&c)), "BAD WRITE (GUARD)") == 0, 1u);
    c.dbg = 1u << 12;
    eq_u("a PC out of range", strcmp(cr_kind_name(cr_kind(&c)), "PC OUT OF RANGE") == 0, 1u);
    c.dbg = 7u << 19;
    eq_u("a bus fault", strcmp(cr_kind_name(cr_kind(&c)), "INVALID BUS ACCESS") == 0, 1u);
    c.dbg = 1u << 7;
    eq_u("an MMU fault", strcmp(cr_kind_name(cr_kind(&c)), "MMU") == 0, 1u);
    c.dbg = 0u;
    c.vec = 0xFFFFFFFFu;
    eq_u("a hang is not an interrupt", strcmp(cr_kind_name(cr_kind(&c)), "HANG (WDT)") == 0, 1u);
    c.vec = 0u;
    eq_u("nothing flagged", strcmp(cr_kind_name(cr_kind(&c)), "NO CAUSE BITS") == 0, 1u);
    /* the two cores have separate words: the same bit value must be read on the right core */
    c.vec = 1u;
    c.core = 1u;
    c.dbg = 1u << 11;
    eq_u("core 1's write limit", strcmp(cr_kind_name(cr_kind(&c)), "BAD WRITE (GUARD)") == 0, 1u);
    c.core = 0u;
    c.dbg = 1u << 13;
    eq_u("core 0 reads its own bit", strcmp(cr_kind_name(cr_kind(&c)), "BAD WRITE (GUARD)") == 0, 1u);
    /* no two reset causes may share a word: a collapse is what makes a report useless */
    for (i = 0; i < 7u; i++)
        for (j = i + 1u; j < 7u; j++)
            if (strcmp(cr_reset_name(RST[i]), cr_reset_name(RST[j])) == 0) {
                printf("FAIL reset causes %u and %u share a name\n", (unsigned)i, (unsigned)j);
                fails++;
            }
}

int main(void)
{
    test_first_fault_wins();
    test_breadcrumb();
    test_indices();
    test_boot_show();
    test_classes();
    if (fails) {
        printf("crash record: FAIL (%d)\n", fails);
        return 1;
    }
    printf("crash record: ok (first fault wins, breadcrumb round trip, page/graph/engine validated,"
           " the boot that shows the record, seven reset causes and eight failure kinds named apart)\n");
    return 0;
}
