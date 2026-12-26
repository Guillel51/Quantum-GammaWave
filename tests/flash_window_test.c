/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE CRASH 3/3 2026-12-24) THE REPRODUCIBLE CASE FOR "A FLASH CALL THAT DOES NOT RETURN LEAVES XIP OFF".

 * The unit's capture of 2026-12-24 (HANG (WDT), LOOP 139924 ms, AUD+3) cannot say which of three families stopped it:
 * the flash window open with XIP off, interrupts masked with a wait inside, or a clock that stopped the chip. The
 * first two have one shape in common, and this file makes it run on a host instead of arguing about it:

 *   - the real `firmware/hal/fm1_flash.h` is compiled here, with REG32 pointed at a struct in RAM and FL_INV turned
 *     into nothing (no `flushinv` on x86). Every wait, the real mask pair, the real marks and the real fl_enter /
 *     fl_exit are the shipped ones.
 *   - the fake NOR never raises SPI0_CON's PND bit and TIMER4 never moves, which is the "frozen clock, chip busy"
 *     state. The old `fl_wait_ready` waited on that timer alone and never returned.
 *   - a `longjmp` out of the middle of an erase stands for the reset: the process leaves the flash call the way a
 *     watchdog reset leaves it, and the test then reads what the next boot would read -- the marks, SFC_CON and the
 *     interrupt mask.

 * What it proves, and what it does not: it proves the mechanism (XIP off with a mark nobody clears), the bound (a
 * frozen clock ends the wait), and the restore (a call that returns puts XIP back and lowers its marks). It does not
 * prove that this is what happened on the unit: the next capture's `AT XIP OFF` line does.
 *
 *   cc ... tests/flash_window_test.c -o build/flash_window_test && ./build/flash_window_test
 */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- the fake chip: one struct, one pointer per SFR address ---- */
static struct {
    uint32_t sfc_con, spi_con, spi_buf, iomap, pd_out, pd_dir, cache, t4;
} R;
static unsigned spi_reads;                     /* every SPI0_CON access, to bound a stuck wait */
static unsigned spi_bytes;                     /* every SPI0_BUF access: one byte clocked (FASE 2/10) */
static unsigned ready_at;                      /* host_csync sets PND from this call on (0 = never) */
static unsigned csync_n;
static unsigned escape_at;              /* the cache sync that stands for the reset, 0 = none */
static int xip_off_seen_without_mark, irq_off_seen_without_mark;
static int xip_on_with_mark;
static jmp_buf escape;                         /* "the watchdog reset us here" */

static uint8_t fm1_cr_marks;                   /* the record's byte, .noinit on the unit */
static int irq_depth;

static uint32_t *host_reg(uint32_t a)
{
    switch (a) {
    case 0x40200u: return &R.sfc_con;
    case 0x11C00u: spi_reads++; return &R.spi_con;
    case 0x11C08u: spi_bytes++; return &R.spi_buf;
    case 0x5101Cu: return &R.iomap;
    case 0x500C0u: return &R.pd_out;
    case 0x500C8u: return &R.pd_dir;
    case 0x1EEE008u: return &R.cache;
    case 0x10804u: return &R.t4;
    default: return &R.t4;
    }
}
#define REG32(a) (*host_reg((a)))
#define FL_INV(a) ((void)(a))
#define FM1_CR_INFLASH 0x10u
#define FM1_CR_IROFF   0x20u
#define FM1_IRQ_TARGET                         /* the tree's mask pair: fm1_irq_save/restore below */
static inline uint32_t fm1_irq_save(void) { return (uint32_t)irq_depth++; }
static inline void fm1_irq_restore(uint32_t f) { irq_depth = (int)f; }

static void host_csync(void);
#include "fm1_cc.h"
#undef FM1_CSYNC
#define FM1_CSYNC() host_csync()
#include "fm1_flash.h"

/* Every cache sync in a flash call is a point where the CPU cannot fetch the image (XIP off) and where interrupts are
 * masked. The invariant, checked at every one of them: XIP off => the INFLASH mark is up, and masked => the IROFF mark
 * is up. The other direction is not asserted on purpose: the wrapper raises the mark before fl_enter and lowers it
 * after fl_exit, so at the two edges the mark is up while XIP is still on -- by design. */
static void host_csync(void)
{
    csync_n++;
    if (!R.sfc_con && !(fm1_cr_marks & FM1_CR_INFLASH)) xip_off_seen_without_mark++;
    if (R.sfc_con && (fm1_cr_marks & FM1_CR_INFLASH)) xip_on_with_mark++;
    if (irq_depth && !(fm1_cr_marks & FM1_CR_IROFF)) irq_off_seen_without_mark++;
    if (ready_at && csync_n >= ready_at) R.spi_con |= 0x8000u;
    if (csync_n == escape_at) longjmp(escape, 1);   /* the reset, in the middle of the call */
}

static int fails;
static void ok(const char *what, int pass)
{
    printf("window: %-66s %s\n", what, pass ? "ok" : "FAIL");
    if (!pass) fails++;
}

static void reset_chip(int ready)
{
    memset(&R, 0, sizeof R);
    R.sfc_con = 0x100u;                 /* continuous-read XIP: what fl_enter saves and fl_exit restores */
    R.cache = 0x4000u;                  /* cache idle */
    R.t4 = 0;                           /* TIMER4 frozen: the case the old wait never left */
    ready_at = (unsigned)ready;
    csync_n = 0; spi_reads = 0; spi_bytes = 0; escape_at = 0;
    fm1_cr_marks = 0; irq_depth = 0;
    xip_off_seen_without_mark = irq_off_seen_without_mark = xip_on_with_mark = 0;
}

int main(void)
{
    uint8_t buf[8];

    /* 1. A stuck chip with a frozen timer: the call must RETURN, and it must leave XIP on and the marks down. Before
     *    the counted limit this same state was an infinite wait with XIP off -- the family the capture cannot name. */
    reset_chip(0);
    {
        int rc = fl_read(0x1000u, buf, 1u);
        ok("a read on a chip that never answers returns instead of spinning", rc != 0);
        ok("...with XIP restored", R.sfc_con == 0x100u);
        ok("...with the interrupt mask restored", irq_depth == 0);
        ok("...and with both marks lowered", (fm1_cr_marks & (FM1_CR_INFLASH | FM1_CR_IROFF)) == 0u);
        ok("...after a bounded number of status reads", spi_reads > 0u && spi_reads < 1000000u);
    }

    /* 2. An erase on the same stuck chip: the deadline is 500 ms of a frozen clock, so only the count can end it. */
    reset_chip(0);
    {
        int rc = fl_erase4k(0x97000u);
        ok("an erase on a frozen clock and a stuck chip returns", rc != 0);
        /* (FASE 2/10 2026-12-26) THE MEASUREMENT THE BOUND IS JUDGED BY, not the argument: the erase path's backstop
         * is `n = max_us` status reads, and this is how many SPI0_CON accesses one of them really costs on this host.
         * The unit's clock and its SPI divide are not these, so the figure is ORDER, not time on the FM-1. */
        printf("window: erase on a frozen clock -> %u SPI0_CON accesses, %u bytes clocked\n",
               spi_reads, spi_bytes);
        /* (FASE 2/10 2026-12-26) THE BACKSTOP IS SIZED AGAINST THE WATCHDOG. A status read clocks two bytes (the
         * command and the answer), so the count that ended this wait is spi_bytes / 2 and it must not pass
         * FL_WAIT_MAX_READS: at the driver's own ~5 us a byte (fl_tx) that is ~3.8 s of the 8 s contract, and this
         * check fails if the cap is raised back above the window. */
        /* three bytes per status read in this driver (the command, the answer and the erase's own byte), so the
         * measured traffic divided by three is the iteration count the cap governs. It was 500 000 reads before
         * this phase (3 050 026 SPI0_CON accesses) and it is 250 000 now. */
        ok("the frozen-clock erase ends inside FL_WAIT_MAX_READS status reads",
           spi_bytes <= 3u * FL_WAIT_MAX_READS + 16u);
        ok("FL_WAIT_MAX_READS stays under the 8 s watchdog at the driver's 5 us a byte",
           (unsigned long long)FL_WAIT_MAX_READS * 2u * 5u < 8000000ull);
        ok("...with XIP restored after it", R.sfc_con == 0x100u);
        ok("...with the mask restored", irq_depth == 0);
    }

    /* 3. The reset in the middle: leave the call where a watchdog leaves it and read what the next boot reads. */
    reset_chip(0);
    escape_at = 6;                      /* inside the erase, after fl_enter has switched XIP off */
    if (setjmp(escape) == 0) {
        (void)fl_erase4k(0x97000u);
        ok("the escape fired inside the flash call", 0);
    } else {
        ok("the escape fired inside the flash call", 1);
        ok("the reset left XIP off", R.sfc_con == 0u);
        ok("the reset left the interrupts masked", irq_depth == 1);
        ok("the reset left FM1_CR_INFLASH up: the next boot can say the window was open",
           (fm1_cr_marks & FM1_CR_INFLASH) != 0u);
        ok("the reset left FM1_CR_IROFF up", (fm1_cr_marks & FM1_CR_IROFF) != 0u);
    }

    /* 4. The invariant over a call that completes: never XIP off without the mark, never masked without it. */
    reset_chip(1);
    {
        int rc = fl_read(0x1000u, buf, 4u);
        ok("a read on a healthy chip succeeds", rc == 0);
        ok("no cache sync ran with XIP off and the mark down", xip_off_seen_without_mark == 0);
        ok("no cache sync ran masked and the mark down", irq_off_seen_without_mark == 0);
    }

    printf("flash window: %s (%d failed)\n", fails ? "FAILED" : "the window is marked, bounded and restored", fails);
    return fails ? 1 : 0;
}
