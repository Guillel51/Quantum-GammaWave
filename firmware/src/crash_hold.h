/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 2026-12-23) THE HOLD BEFORE THE RESET CANNOT OUTLIVE ITS CEILING.
 *
 * crash_hold() waited on fm1_ticks() alone: `while (now - t0 < ms)`. That is a wait on a clock that, in the
 * one place the function is called, is not certain to move. fm1_fault() runs after a fault of any kind: a
 * timer that stopped, a TIMER4 the flash operation holds, a wrap the comparison misreads. Any of those and
 * the hold never ends, the red screen stays on screen forever, the watchdog resets the unit and the reset
 * report says nothing -- because a hang writes no fault. The wait now counts its spins and gives up on the
 * ceiling, so the page is shown, the reset happens, and the next boot has a record.
 *
 * Class: host x86-64 for the test (tests/crash_hold_test.c, a frozen clock and a moving one); the unit is not
 * covered by that test. CRASH_HOLD_SPINS is a count, not a time: the unit's 4 M spins are tens of ms, far
 * past the hold the caller asks for. */
#ifndef CRASH_HOLD_H
#define CRASH_HOLD_H
#include <stdint.h>

#define CRASH_HOLD_SPINS 4000000u

/* 1 = the clock did not move and the hold was cut by the ceiling; 0 = the requested time was measured. */
#define CRASH_HOLD_WAIT(now, t0, ms, ticks_per_us)                                                          \
    __extension__({                                                                                          \
        uint32_t _s = 0u;                                                                                    \
        while ((uint32_t)((now) - (t0)) < (uint32_t)(ms) * 1000u * (ticks_per_us) && ++_s < CRASH_HOLD_SPINS) \
            ;                                                                                                \
        _s >= CRASH_HOLD_SPINS;                                                                              \
    })

#endif
