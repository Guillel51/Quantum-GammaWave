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
    fm1_crash.nested = 1u;                                /* what the handler does before it stops */

    eq_u("the first count survives", fm1_crash.count, 7u);
    eq_u("the first pc survives", fm1_crash.pc, 0x02058E04u);
    eq_u("the first rets survives", fm1_crash.rets, 0x0204108Eu);
    eq_u("the first page survives", fm1_crash.page, 68u);
    eq_u("the first graph word survives", cr_gx_id(fm1_crash.gx), 49u);
    eq_u("the nested flag is what changed", fm1_crash.nested, 1u);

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

int main(void)
{
    test_first_fault_wins();
    test_breadcrumb();
    test_indices();
    if (fails) {
        printf("crash record: FAIL (%d)\n", fails);
        return 1;
    }
    printf("crash record: ok (first fault wins, breadcrumb round trip, page/graph/engine validated)\n");
    return 0;
}
