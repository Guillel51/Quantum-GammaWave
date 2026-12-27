/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM-1 SPI NOR at runtime: erase / program / read. Used only when
 * FELUCCA_FLASH is 1.
 *
 * Everything that executes while the SFC (XIP) is switched off lives in
 * .ram_text and touches only SFRs, the stack and RAM buffers: no .rodata, no
 * libcalls, no XIP-resident helpers. Call the fl_*_ram() entry points with
 * interrupts disabled. Same sequence as the AC79 SDK flash driver
 * (cpu.a/vm_sfc.c.o: enter_spi_code, norflash_erase, norflash_wait_ok, exit_spi_code).
 */
#pragma once
#include <stdint.h>
#include "fm1_xip.h"

/* the cache line that stops being valid when the flash changes under it; the host replaces it with nothing */
#ifndef FL_INV
#define FL_INV(a) __asm__ volatile("flushinv [%0]" :: "r"(a) : "memory")
#endif
#define RAMFN  __attribute__((section(".ram_text"), noinline, used))
#define RAMINL static inline __attribute__((always_inline))

/* XIP (0x02xxxxxx) -> RAM (0x01C0xxxx) is beyond the 23-bit call range:
 * call RAM code through a pointer the compiler cannot fold back. */
static inline void *fl_far(void *p) { void *volatile q = p; return q; }
#define FL_FAR(fn) ((__typeof__(&fn))fl_far((void *)&fn))

/* (FASE CRASH 3/3 2026-12-24) A HOST CAN POINT THESE AT RAM. tests/flash_window_test.c compiles this header on x86
 * with its own REG32 that answers with a struct in memory, so the real waits, the real mask pair and the real marks
 * run there: that is the reproducible case for "a flash call that does not return leaves XIP off". The target build
 * defines nothing and gets the SFRs. */
#ifndef REG32
#define REG32(a) (*(volatile uint32_t *)(a))
#endif
#define SFC_CON         REG32(0x40200u)            /* bit31 busy; [11:8] read mode */
#define SFCENC_CON      (*(volatile uint8_t *)0x40300u)  /* b0 decrypt, b1 plain window */
#define SFCENC_UNENC_H  REG32(0x40308u)            /* WO, XIP (CPU) address */
#define SFCENC_UNENC_L  REG32(0x4030Cu)            /* WO, XIP (CPU) address */
#define SPI0_CON        REG32(0x11C00u)            /* b15 PND, b14 PCLR, b12 DIR=rx */
#define SPI0_BUF        REG32(0x11C08u)
#define IOMAP_CON0      REG32(0x5101Cu)            /* b5: 1 = SFC owns the flash pins */
#define PORTD_OUT       REG32(0x500C0u)            /* PD0 = flash CS# */
#define PORTD_DIR       REG32(0x500C8u)
#define CACHE_CON       REG32(0x1EEE008u)          /* b14 = cache idle */
#define T4_CNT          REG32(0x10804u)            /* TIMER4, 24 MHz free-running */

#define FL_XIP(off)     FM1_XIP(off)              /* fm1_xip.h */
#include "fm1_flash_id.h"                 /* documented 1 MiB JEDEC allowlist */
#define FL_DATA_LO      0x00097000u                /* Felucca main store */
#define FL_DATA_HI      0x000E0000u
#define FL_GLOB_LO      0x000FC000u                /* Felucca superblock / globals */
#define FL_GLOB_HI      0x000FF000u
#define FL_OTA_LO       0x000E0000u                /* M-UPGRADE loader staging, ota.c */
#define FL_OTA_HI       0x000E5000u
#define FL_AUTO_LO      0x000E5000u                /* 1.2: the autosave (storage.c OBJ_AUTOSAVE), A/B, just above */
#define FL_AUTO_HI      0x000E7000u                /* the OTA staging */
#define FL_VBANK_LO     0x000E7000u                /* (JIANT 0.6.11, Felucca 1.4.1) the FM6 voice bank (fm6_vbank.c), */
#define FL_VBANK_HI     0x000E8000u                /* the sector above (below the stock OTA's VM backup, 0xE8000) */
/* [off, off + n) inside [lo, hi), without wrapping: off + n can overflow, and
 * the 1 MiB part ignores the high address bits, so a wrapped range lands low. */
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && \
                               (uint32_t)(n) <= (hi) - (uint32_t)(off))
/* Felucca's own store (projects, songs; settings; the autosave) */
#define FL_STORE_OK(off, n) (FL_IN(off, n, FL_DATA_LO, FL_DATA_HI) || FL_IN(off, n, FL_GLOB_LO, FL_GLOB_HI) || \
                             FL_IN(off, n, FL_AUTO_LO, FL_VBANK_HI))   /* (the autosave and the FM6 voice bank) */
/* Where the RAM driver may erase / program. The app build allows only its own
 * data regions; the update loader (firmware/loader) defines its own window. */
#ifndef FL_RANGE_OK
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI))
#endif

typedef struct { uint32_t sfc_con, spi_con; } fl_saved_t;

/* A transfer that timed out must not look like a successful erase / program / read. The
 * flag is per operation (reset in fl_enter) and checked before every entry point reports 0. */
static volatile uint8_t fl_io_err;
RAMINL void fl_csync(void) { FM1_CSYNC(); }
/* Bounded waits: a stuck cache or SFC must fail the operation instead of hanging the device
 * (the loader runs with interrupts off, so an infinite wait would also stop its watchdog feed). */
RAMINL int fl_cache_idle_to(uint32_t n) { while (!(CACHE_CON & 0x4000u)) if (!n--) return -1; return 0; }
RAMINL int fl_sfc_idle_to(uint32_t n) { while ((int32_t)SFC_CON < 0) if (!n--) return -1; return 0; }
RAMINL void fl_delay(uint32_t n) { volatile uint32_t i = n; while (i--) ; }

RAMINL void fl_cs(int high)
{
    PORTD_DIR &= ~1u;
    if (high) PORTD_OUT |= 1u; else PORTD_OUT &= ~1u;
    fl_delay(10);
}
/* (v3.5.7) A DEAD SPI IS PAID ONCE, NOT ONCE PER BYTE. The bound was 50 000 000 iterations: on a stuck bus that is
 * about 4 s at 24 MHz with SFC_CON at zero and interrupts off, and `fl_tx` calls this for every byte of a page, so a
 * 256-byte program could spend 17 minutes there. The watchdog (1 s at its shortest) then resets the unit in the middle
 * of an erase, and no crash screen can run: its code is in XIP, which is off. 50 000 iterations is about 6 ms, a
 * thousand times the ~5 us a byte takes at the driver's clock, and far under the watchdog. `fl_io_err` short-circuits
 * the rest: the first byte that times out fails the operation, and every byte after it returns at once. */
RAMINL int fl_spi_wait(void)
{
    uint32_t n = 50000u;
    if (fl_io_err)
        return -1;
    fl_csync();
    while (!(SPI0_CON & 0x8000u))
        if (--n == 0) break;
    SPI0_CON |= 0x4000u;
    return n ? 0 : -1;
}
RAMINL void fl_tx(uint8_t b)
{
    SPI0_CON |= 8u; SPI0_CON &= ~0x1000u;
    SPI0_BUF = b; if (fl_spi_wait()) fl_io_err = 1;
    SPI0_CON &= ~8u;
}
RAMINL uint8_t fl_rx(void)
{
    uint8_t v;
    SPI0_CON |= 8u; SPI0_CON |= 0x1000u;
    SPI0_BUF = 0xFFu; if (fl_spi_wait()) fl_io_err = 1;
    v = (uint8_t)SPI0_BUF;
    SPI0_CON &= ~8u;
    return fl_io_err ? 0xFFu : v;
}
RAMINL void fl_addr(uint32_t a) { fl_tx((uint8_t)(a >> 16)); fl_tx((uint8_t)(a >> 8)); fl_tx((uint8_t)a); }
RAMINL uint8_t fl_rdsr(uint8_t cmd) { uint8_t v; fl_cs(0); fl_tx(cmd); v = fl_rx(); fl_cs(1); return v; }
RAMINL void fl_wren(void) { fl_cs(0); fl_tx(0x06); fl_cs(1); }

/* (v3.5.6) ONE COPY IN RAM, NOT FIVE. fl_enter and fl_exit were RAMINL, so each of the five entry points
 * (jedec, status, read, erase, prog) carried its own always_inline copy of the cache drain, the SFC idle wait and
 * the pin switch: about 450 B of .ram_text repeated at every call site. RAMFN gives the flash window one shared
 * body -- the cost is a call in a path that waits on SPI either way, and the saving is .ram_text the window can
 * give back as reach (`RAMTEXT` origin up, app.ld), which is the budget that has blocked this release. Both
 * still run from RAM: the SFC is off inside them, so no byte of either may live in XIP. */
/* ---- the marks: raised where XIP goes off, lowered where it comes back ----
 * (FASE CRASH 4/1 2026-12-24) THE MARK WAS IN THE CALLERS, AND THE CALLERS ARE NOT THE WINDOW. v3.5.56 raised
 * `FM1_CR_INFLASH` in fl_erase4k/fl_read/fl_write before the RAM call and lowered it after: four stores per entry
 * point, three copies, and a bug -- `FL_MARK_OFF` cleared the bit whether or not this call raised it, so a flash call
 * that ran inside another one erased the outer call's evidence. XIP is off between two instructions, `SFC_CON = 0` in
 * fl_enter and `SFC_CON = s->sfc_con` in fl_exit, so the mark lives there, once, and the nesting rule is the window's
 * own: only the call that found XIP on clears it. */
#ifndef FM1_CR_INFLASH
/* The update loader compiles this header without the crash record (it keeps none): the marks are still counted, and
 * nothing reads them there. static so the two never collide in one translation unit. */
#define FM1_CR_INFLASH 0x10u
#define FM1_CR_IROFF   0x20u
static uint8_t fm1_cr_marks;
#endif
#define FL_MARK_ON(m)  (fm1_cr_marks |= (uint8_t)(m))
#define FL_MARK_OFF(m) (fm1_cr_marks &= (uint8_t)~(uint8_t)(m))

RAMFN int fl_enter(fl_saved_t *s)
{
    uint32_t mode;
    fl_io_err = 0;
    /* (v3.5.12) NOT WHILE CORE 1 IS MID-JOB. Its work (the parts it renders for the audio ISR) runs from the image,
     * and from the next line on there is no image to fetch: a job in flight would take its fetch fault on the first
     * instruction and the unit would lose the second core for the session (fm1_core1_fault -> held). The claim that
     * this cannot happen rested on "core 1 only works for the audio ISR, and the ISR waits": true of the block path,
     * not of a flash call made from a timer ISR nested inside that block, and not of a future caller. So the window
     * refuses instead of trusting the caller: -6, XIP untouched, the operation fails and the caller retries later.
     * The read is the mailbox's own (hal/fm1_multicore.h, RAM, inline): no call out of this RAM function. */
#ifdef FM1_MC_HDR
    /* (FASE 2/3 2026-12-27) THE PREDICATE, NOT THE TWO WORDS. This compared `job` against `done` and never asked
     * `fm1_mc_on`, so it read core 1's state without knowing whether a core was listening at all. Once a job was
     * given up (fm1_mc_wait's timeout, a refusal, a fault), core 0 holds the core and renders every part itself,
     * and the box keeps `job != done` for the rest of the session: the window closed for good and every save, load
     * or erase returned -6, which the caller reads as "retry later". Silent, permanent loss of flash until
     * power-off, with no job in flight at any point. fm1_mc_job_busy() is the same question the audio path asks
     * (felucca.c FELUCCA_MC_BUSY) and it starts with `fm1_mc_on`. */
    if (fm1_mc_job_busy())
        return -6;
#endif
    if (fl_cache_idle_to(1000000u)) return -3;   /* cache never drained: do not touch the SFC */
    s->sfc_con = SFC_CON;
    s->spi_con = SPI0_CON;
    mode = (s->sfc_con >> 8) & 0xFu;
    if (mode == 6u || mode == 7u)                 /* continuous-read XIP: not handled here */
        return -1;
    fl_csync();
    if (fl_sfc_idle_to(1000000u)) return -4;      /* SFC busy: leave XIP alone */
    SFC_CON = 0;                                  /* XIP OFF from here on */
    fm1_cr_marks |= (uint8_t)FM1_CR_INFLASH;      /* (FASE CRASH 4/1) the window is open, and now it says so;
                                                   * the caller lowers it when the call returns (see fl_exit) */
    IOMAP_CON0 &= ~0x20u;                         /* pins -> SPI0 / GPIO */
    SPI0_CON = 0;
    SPI0_CON = 0x1029u;                           /* SDK default */
    fl_csync();
    return 0;
}
RAMFN void fl_exit(const fl_saved_t *s)
{
    SPI0_CON = s->spi_con;
    IOMAP_CON0 |= 0x20u;
    fl_csync();
    if (fl_sfc_idle_to(1000000u)) fl_io_err = 1;  /* still restore XIP: leave the CPU runnable */
    SFC_CON = s->sfc_con;                         /* XIP back on */
    /* (FASE CRASH 4/1) AND THE MARK IS LOWERED BY THE CALLER, NOT HERE. This is RAM code and RAMTEXT has 1 024 B of
     * floor with 1 032 free: the clear in fl_exit cost more than the window can pay, and the caller already restores
     * the byte it found (`fm1_cr_marks = m0`, in XIP). Raising costs one store and lives where XIP goes off; lowering
     * is the caller's, in the image, where a store is free. */
    fl_csync();
}
RAMINL void fl_inval(uint32_t off, uint32_t len)
{
    uint32_t a = FL_XIP(off) & ~31u, e = FL_XIP(off) + len;
    if (fl_cache_idle_to(1000000u)) { fl_io_err = 1; return; }
    for (; a < e; a += 32u) {
        fl_csync();
        FL_INV(a);
        fl_csync();
        if (fl_cache_idle_to(1000000u)) { fl_io_err = 1; return; }
    }
}
/* (FASE CRASH 1/2 2026-12-24) A WAIT ON A CLOCK IS NOT A BOUND. This loop used to stop only when TIMER4 passed
 * `max_us`. A byte at the driver's clock takes ~5 us, so the number of iterations is that time divided by five -- and
 * the timer is a *second* thing that can fail. A frozen T4_CNT left `dt` at zero for ever, inside the flash window,
 * with XIP off: the main loop cannot fetch its next instruction there, and neither can the audio ISR, so the unit
 * stops drawing and sounding at once and the watchdog resets it 8 s later with no vector and no PC to read. That is
 * the shape of the capture of 2026-12-24 (CAUSE HANG (WDT), VEC 000000FF, LOOP 139924 ms, AUD+3: the sound stopped
 * three halves -- two milliseconds -- after the loop's last heartbeat, which is a chip-wide stop and not a slow
 * chip). The time is still what the caller is told, and the count is now the hard stop: one iteration per status
 * read and `max_us / 2` of them is twice the bytes the clock could ever report, so a working timer always ends this
 * on its own timeout first and no path here can outlive the watchdog.
 *
 * (FASE CRASH 2/2 2026-12-24) AND NOTHING HERE RETURNS THE TIME ANY MORE. `took_us` had two writers and no
 * readers: both call sites kept a local nobody asked about, and the counter it fed cost bytes in a window with
 * 1 024 B of reserve. Removing it is what pays for the counted limit above: the wait is now smaller in .ram_text
 * than before it was safe. */
/* (FASE 2/2 2026-12-24) THE DEADLINE IS IN TICKS, NOT IN MICROSECONDS, AND THE DIVISION IS GONE. The loop compared
 * `(T4_CNT - t0) / 24 > max_us` on every status read, which is a magic-number multiply and a shift in the one window
 * that has no room left: `RAM code headroom 1020 B < 1024 B` was failing host tests, the emulator, the target build and
 * the release package on this 4 B. `max_us * 24` is one shot before the loop and a compare inside it, and the bound is
 * the same clock with the same divisor: the only difference is that a value inside the last 23 ticks (under 1 us)
 * now ends the wait one pass earlier, which is stricter than before, never longer. */
/* (FASE 2/10 2026-12-26) THE FROZEN-CLOCK BACKSTOP IS SIZED AGAINST THE WATCHDOG, NOT AGAINST max_us.
 * With TIMER4 alive the deadline above ends this wait and the count never runs: 500 ms for an erase, 10 ms for a page.
 * With TIMER4 frozen the count is the ONLY thing that ends it, and it used to be `n = max_us` -- 500 000 status reads
 * for an erase. At the driver's own ~5 us a byte a status read (CS, command, data, CS) is about 15 us, so that is
 * ~7.5 s: inside the 8 s contract by a margin no one had measured, and past it on a part or a bus at its limit. The
 * count is capped at 250 000 reads now, which is ~3.8 s under the same figure -- half the window, so even a read twice
 * as slow as the driver documents still ends before the watchdog. Below the cap the passed budget is what governs
 * (a page's 10 000 stays 10 000). It costs a compare: the count only matters when the clock that would end the wait
 * is the one that died, and then a failure is the correct answer, not a longer wait. */
#define FL_WAIT_MAX_READS 250000u
RAMINL int fl_wait_ready(uint32_t max_us)
{
    uint32_t t0 = T4_CNT, n = max_us > FL_WAIT_MAX_READS ? FL_WAIT_MAX_READS : max_us, lim = max_us * 24u;
    for (;;) {
        if (!(fl_rdsr(0x05) & 1u)) return 0;
        if ((uint32_t)(T4_CNT - t0) > lim || !--n) return -4;   /* the clock's deadline, and the count that does not depend on it */
    }
}
/* (FASE 2/2 2026-12-24) ONE WEL CHECK FOR THE TWO WRITERS. Erase and program each spelled out `fl_wren();
 * fl_rdsr(0x05) & 2u` -- the same two calls and the same compare twice, in RAM. One shared body costs a call at each
 * site and hands back the duplicate, which is the bytes the RAM window was short of. */
RAMFN int fl_wel(void) { fl_wren(); return (fl_rdsr(0x05) & 2u) ? 0 : -3; }

/* ---- entry points: IRQs OFF, args/buffers in RAM ---- */

static RAMFN uint32_t fl_jedec_ram(void)                 /* expect 0x856014 */
{
    fl_saved_t s; uint32_t id;
    if (fl_enter(&s)) return 0;
    fl_cs(0); fl_tx(0x9F);
    id = (uint32_t)fl_rx() << 16; id |= (uint32_t)fl_rx() << 8; id |= fl_rx();
    fl_cs(1);
    fl_exit(&s);
    return fl_io_err ? 0u : id;
}

static RAMFN uint32_t fl_status_ram(void)                /* SR1 | SR2 << 8 */
{
    fl_saved_t s; uint32_t v;
    if (fl_enter(&s)) return 0xFFFFFFFFu;
    v = fl_rdsr(0x05) | ((uint32_t)fl_rdsr(0x35) << 8);
    fl_exit(&s);
    return fl_io_err ? 0xFFFFFFFFu : v;
}

static RAMFN int fl_erase4k_ram(uint32_t off)
{
    fl_saved_t s; int rc;
    if (!FL_RANGE_OK(off, 0x1000u) || (off & 0xFFFu))
        return -1;
    if (fl_enter(&s)) return -2;
    rc = fl_wel();                                /* WEL did not set -> -3 */
    if (!rc) {
        fl_cs(0); fl_tx(0x20); fl_addr(off); fl_cs(1);
        fl_inval(off, 4096u);
        rc = fl_wait_ready(500000u);              /* generic NOR max 400 ms */
    }
    fl_exit(&s);
    return fl_io_err ? -5 : rc;
}

static RAMFN int fl_prog_ram(uint32_t off, const uint8_t *src, uint32_t n)
{
    fl_saved_t s; int rc; uint32_t i;
    if (!FL_RANGE_OK(off, n) ||
        n == 0 || n > 256u || ((off & 0xFFu) + n) > 256u) return -1;    /* one page, no wrap */
    if (fl_enter(&s)) return -2;
    rc = fl_wel();
    if (!rc) {
        fl_cs(0); fl_tx(0x02); fl_addr(off);
        for (i = 0; i < n; i++) fl_tx(src[i]);
        fl_cs(1);
        fl_inval(off, n);
        rc = fl_wait_ready(10000u);               /* generic NOR max 3 ms */
    }
    fl_exit(&s);
    return fl_io_err ? -5 : rc;
}

static RAMFN int fl_read_ram(uint32_t off, uint8_t *dst, uint32_t n)   /* 0x0B fast read */
{
    fl_saved_t s; uint32_t i;
    if (!FL_IN(off, n, 0u, 0x100000u)) return -1;   /* one 1 MiB part, no wrap */
    if (fl_enter(&s)) return -2;
    fl_cs(0); fl_tx(0x0B); fl_addr(off); fl_tx(0xFF);
    for (i = 0; i < n; i++) dst[i] = fl_rx();
    fl_cs(1);
    fl_exit(&s);
    return fl_io_err ? -5 : 0;
}

/* ---- XIP side (normal .text) ---- */

/* (FASE 1/8) fl_plain_window_init() and fl_verify_xip() were removed. They were the only way to read the flash's
 * data region back through the CPU's XIP window, and nothing called either: the package is verified on the host
 * (SHA-256 + size before INSTALL) and the firmware's own reads go through the flash driver's plain read. The
 * registers they used are frozen here so a future self-verify finds the values it needs without a search:
 * SFCENC_CON (0x40300) b1 = plain window, SFCENC_UNENC_L (0x4030C) = FL_XIP(0x93000), SFCENC_UNENC_H (0x40308) =
 * 0x07FFFFFF, then fl_inval(0x93000, 0x100000 - 0x93000) before the window is readable. */

/* (v3.5.12) THE SAME COUNTER AS EVERY OTHER MASK. This pair used to keep `fl_irq_depth` of its own, which nested
 * against itself but not against `fm1_irq_off()`: a storage read inside a project load's IRQ-off section restored
 * its own depth 0 with `sti` and turned the audio interrupt back on in the middle of the load. hal/fm1_irq.h owns
 * the counter now (fm1_irq_save/fm1_irq_restore) and these two are that pair, so every mechanism in the tree nests
 * with every other one. The counter lives in RAM and the outermost `sti` runs after fl_exit: nothing here writes it
 * with XIP off. */
#ifdef FM1_IRQ_TARGET      /* the firmware's unity: hal/fm1_irq.h is in, and the counter is the tree's */
static inline uint32_t irq_save(void) { return fm1_irq_save(); }
static inline void irq_restore(uint32_t f) { fm1_irq_restore(f); }
#else                      /* the update loader: no HAL, no second user of the mask, one save per operation */
static uint8_t fl_loader_depth;
static inline uint32_t irq_save(void)
{
    uint32_t d = fl_loader_depth++;
    if (!d)
        __asm__ volatile("cli" ::: "memory");
    return d;
}
static inline void irq_restore(uint32_t f)
{
    fl_loader_depth = (uint8_t)f;
    if (!f)
        __asm__ volatile("csync\n\tsti" ::: "memory");
}
#endif

/* (FASE CRASH 4/1 2026-12-24) THE MASK'S MARK, AND ONLY THE MASK'S. The window raises `FM1_CR_INFLASH` inside
 * fl_enter/fl_exit now; what these three entry points add is the second fact the record needs -- interrupts masked --
 * and they put back the byte they found instead of clearing it, so a call that runs inside another one cannot erase
 * the outer call's evidence. Two stores per operation, in XIP, and nothing runs them until a flash call happens. */
static int fl_erase4k(uint32_t off)
{
    uint32_t f;
    uint8_t m0 = fm1_cr_marks;
    int rc;
    f = irq_save();
    FL_MARK_ON(FM1_CR_IROFF);
    rc = FL_FAR(fl_erase4k_ram)(off);
    irq_restore(f);
    fm1_cr_marks = m0;
    return rc;
}
/* A read, marked the same way, so the class of bug #113 (a flash read inside a draw frame) can be told from a hang in
 * the sound the next time it happens. The four call sites asked the RAM function directly before. */
/* (FASE CRASH 4/1 2026-12-24) INLINED AT ITS TWO CALLERS. This wrapper is 76 B in `core + unattributed`, the module
 * the gate reports over its cap, and it has two callers in the firmware (storage_hw.c, ota_hw.c), both in
 * `storage + ota`, which has 92 B free. The body is the same bracket; where it is written changes nothing about the
 * window, and the loader still compiles this header for its own copy. */
static inline __attribute__((always_inline)) int fl_read(uint32_t off, void *p, uint32_t n)
{
    uint32_t f;
    uint8_t m0 = fm1_cr_marks;
    int rc;
    f = irq_save();
    FL_MARK_ON(FM1_CR_IROFF);
    rc = FL_FAR(fl_read_ram)(off, (uint8_t *)p, n);
    irq_restore(f);
    fm1_cr_marks = m0;
    return rc;
}

static int fl_write(uint32_t off, const uint8_t *src_ram, uint32_t n)
{
    uint8_t m0 = fm1_cr_marks;               /* the byte the first call found: one copy for the whole write */
    while (n) {
        uint32_t chunk = 256u - (off & 0xFFu);
        int rc;
        uint32_t f;
        if (chunk > n) chunk = n;
        f = irq_save();
        FL_MARK_ON(FM1_CR_IROFF);
        rc = FL_FAR(fl_prog_ram)(off, src_ram, chunk);
        irq_restore(f);
        fm1_cr_marks = m0;
        if (rc) return rc;
        off += chunk; src_ram += chunk; n -= chunk;
    }
    return 0;
}

