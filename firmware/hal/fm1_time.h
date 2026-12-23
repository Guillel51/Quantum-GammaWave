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

/* (FASE 3 2026-12-23) THE DELAY SAYS WHAT HAPPENED, AND COSTS WHAT IT MUST. It waited on TIMER4 alone: a
 * counter that stops (held by a flash operation, stopped, misread across a wrap) made the loop endless and the
 * watchdog reset with no record. fm1_wait.h gives it a ceiling and the return says which way it went: The first target build of the
 * bounded form put `core + unattributed` 30 B over its cap (60 430 / 60 400) with the inline loop at every
 * call site, and 44 B over with the two functions out of line. This form is the cheap one: one span for the
 * whole delay (a millisecond is a thousand microseconds of the same counter, so one wait of ms*1000 is the same
 * time in one loop), no counter to bump, and the return is the report: 1 = the time was measured, 0 = the
 * counter did not move and the ceiling cut it. Callers that ignore it are unchanged. */
static inline int fm1_delay_us(uint32_t us)
{
    return FM1_WAIT_TICKS(FM1_T4_CNT, us * FM1_TICKS_PER_US, ((void)0));
}

static inline int fm1_delay_ms(uint32_t ms)
{
    return fm1_delay_us(ms * 1000u);
}
