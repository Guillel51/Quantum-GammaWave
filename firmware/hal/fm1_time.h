/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM-1 time base: TIMER4 free-running from the 24 MHz crystal.
 * Measured on hardware: under mask-ROM UBOOT the crystal runs and TIMER4 counts
 * 24 MHz, matching the host's measurement of the same interval to 0.3 %.
 * TIMER4 is not used by the ROM or the SPL. No interrupts, no ROM calls.
 *
 * JL_TIMER4 = 0x10800: CON [1:0]=1 run, [3:2]=2 OSC source, [7:4]=0 /1,
 * bit14 = clear pending; CNT +4; PRD +8 (32-bit, set to 0xFFFFFFFF).
 * The counter wraps every 178.9 s; use differences (unsigned arithmetic).
 */
#pragma once
#include <stdint.h>
#include "fm1_wait.h"          /* (FASE 3 2026-12-23) every wait on TIMER4 gets a ceiling */

#define FM1_T4_CON (*(volatile uint32_t *)0x10800u)
#define FM1_T4_CNT (*(volatile uint32_t *)0x10804u)
#define FM1_T4_PRD (*(volatile uint32_t *)0x10808u)
#define FM1_TICKS_PER_US 24u

/* Start TIMER4 unless it already runs, so time stays continuous across
 * RAM-run jumps. */
static inline void fm1_time_init(void)
{
    if ((FM1_T4_CON & 0xFu) == ((2u << 2) | 1u))
        return;
    FM1_T4_CON = 0;
    FM1_T4_PRD = 0xFFFFFFFFu;
    FM1_T4_CNT = 0;
    FM1_T4_CON = (2u << 2) | 1u | (1u << 14);
}

static inline uint32_t fm1_ticks(void) { return FM1_T4_CNT; }

/* Microseconds, wrapping every ~178.9 s. */
static inline uint32_t fm1_micros(void) { return FM1_T4_CNT / FM1_TICKS_PER_US; }

/* (FASE 3 2026-12-23) THE DELAY SAYS WHAT HAPPENED. It waited on TIMER4 alone: a counter that stops (held by a
 * flash operation, stopped, misread across a wrap) made `while (cnt - start < span)` an endless loop and the
 * watchdog reset with no record. fm1_wait.h gives it a ceiling, and the return says which way it went:
 * 1 = the time was measured, 0 = the counter did not move and the ceiling cut it. Ignoring the answer is legal
 * and most callers do; a caller that needs the time (fm1_audio.h's DAC settle, a UART drain) can check it
 * instead of trusting a number nobody read. fm1_wait_cuts counts the cuts so the crash page can show them. */
/* (FASE 3) NOINLINE, AND MEASURED: the ceiling made this body big enough that inlining it at every delay
 * call site cost `core + unattributed` 36 B and put that module 30 B over its cap on the first target build.
 * One copy and a call per delay is cheaper, and a delay is never on the per-sample path. The counter of cuts
 * is one word; it is read by the console and the crash page, not by the wait. */
static uint32_t fm1_wait_cuts;

static __attribute__((noinline)) int fm1_delay_us(uint32_t us)
{
    if (!FM1_WAIT_TICKS(FM1_T4_CNT, us * FM1_TICKS_PER_US, ((void)0))) {
        fm1_wait_cuts++;
        return 0;
    }
    return 1;
}

static __attribute__((noinline)) int fm1_delay_ms(uint32_t ms)
{
    int ok = 1;
    while (ms--)
        ok &= fm1_delay_us(1000u);
    return ok;
}
