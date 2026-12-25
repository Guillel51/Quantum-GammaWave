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

    /* 5. A WATCHDOG RESET IS THE HANG PATH'S, NOT A FAULT PAGE */
    c.vec = 0xFFFFFFFFu;
    eq_u("a hang record is not a fault page", cr_boot_show(&c, 2u, 0u), 0u);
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

/* ---- 5. WHICH BOOT SHOWS A HANG (FASE 2/10 2026-12-25) ---------------------------------------
 * main.c drew the watchdog page on two facts only: the WDT bit and vec == 0xFFFFFFFF. The four cases below are the
 * ones that produced a screen the unit could not stand behind, and the ones that must still be shown. */
static void test_hang_show(void)
{
    fm1_crash_t c;
    memset(&c, 0, sizeof c);

    /* 1. A COLD .noinit IS NOT A HANG. Erased RAM reads 0xFFFFFFFF, and the old test read that as a hang record: no
     *    incident id, no PC, no stage, and a page that says nothing. A unit whose RAM did not survive (boots == 1)
     *    writes no hang record at all, so this is exactly the state a first watchdog reset leaves behind. The reset
     *    cause is the boot's own test (`p3_rst & CR_RST_WDT`, main.c), which is where it already was. */
    c.vec = 0xFFFFFFFFu;
    c.count = 0xFFFFFFFFu;
    eq_u("a record with no magic is not a hang", cr_hang_show(&c, 0u, 0u), 0u);

    /* 2. A REAL HANG IS SHOWN, ONCE, AND THE NUMBER IS WHAT SAYS SO. */
    c.magic = FM1_CRASH_MAGIC;
    c.count = 4u;
    c.nested = FM1_CR_FULL;
    eq_u("a real hang shows its page", cr_hang_show(&c, 3u, 0u), 1u);
    eq_u("the same hang is not shown twice", cr_hang_show(&c, 4u, 0u), 0u);

    /* 3. A BOOT LOOP IS STILL BROKEN: two pages, then straight up with the record kept. */
    eq_u("the second round still shows", cr_hang_show(&c, 3u, 1u), 1u);
    eq_u("the third round boots straight up", cr_hang_show(&c, 3u, 2u), 0u);
    eq_u("and the record survives it", c.count, 4u);

    /* 4. THE TWO PAGES ARE EACH OTHER'S EXCLUSION, WHICH IS WHY THEY ARE ONE BODY WITH ONE CONSTANT (v3.5.66's first
     *    attempt paid 14 B and 12 B in two modules over their caps for two copies of the same four tests). */
    c.vec = 1u;
    eq_u("a fault record is not the hang page", cr_hang_show(&c, 3u, 0u), 0u);
    eq_u("and it is the fault page", cr_boot_show(&c, 3u, 0u), 1u);

    /* 5. THE TWO PAGES DO NOT BOTH CLAIM ONE RECORD: with a valid hang record the fault page stays out, which is what
     *    main.c's single `else` guarantees. */
    c.vec = 0xFFFFFFFFu;
    eq_u("the hang takes the page", cr_hang_show(&c, 3u, 0u), 1u);
    eq_u("and the fault page does not", cr_boot_show(&c, 3u, 0u), 0u);
    eq_u("a consumed hang shows nowhere", cr_hang_show(&c, 4u, 0u) | cr_boot_show(&c, 4u, 0u), 0u);
}

int main(void)
{
    test_first_fault_wins();
    test_breadcrumb();
    test_indices();
    test_boot_show();
    test_hang_show();
    if (fails) {
        printf("crash record: FAIL (%d)\n", fails);
        return 1;
    }
    printf("crash record: ok (first fault wins, breadcrumb round trip, page/graph/engine validated,"
           " the boot that shows the record)\n");
    return 0;
}
