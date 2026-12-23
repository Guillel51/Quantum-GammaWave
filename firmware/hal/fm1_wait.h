/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 2026-12-23) A WAIT ON A COUNTER THAT MAY STOP.
 *
 * Two waits in the HAL spin on TIMER4 and nothing else: fm1__wait() in fm1_input.h and fm1_delay_us() /
 * fm1_delay_ms() in fm1_time.h. If the counter stops -- a timer a flash operation holds, one that stopped, a
 * comparison a wrap misreads -- those loops have no end, the watchdog resets the unit and the reset leaves no
 * record, because a hang writes no fault. Each one counts its spins now and gives up on a ceiling instead.
 *
 * The macro reports what happened, so a caller that needs the time (the DAC's settle, a UART drain) can say it
 * did not arrive instead of trusting a number nobody measured:
 *   1 = the condition or the span was reached, the wait did its job;
 *   0 = the ceiling cut it, the counter did not move.
 *
 * FM1_WAIT_SPINS is a count, not a time: on the unit it is tens of milliseconds of spinning, far past every
 * span these callers ask for (5 us to 2 200 ms of *time*, which is reached by the counter, not by the spins).
 *
 * Class: host x86-64 for tests/hal_wait_test.c, which drives the same macros with a clock the test owns. This
 * host cannot read the unit's TIMER4, and the ceiling of a dead clock on the unit is not measured here.
 */
#ifndef FM1_WAIT_H
#define FM1_WAIT_H
#include <stdint.h>

#define FM1_WAIT_SPINS 4000000u

/* Wait until `cond` is true, or until the ceiling says the world stopped. 1 = met, 0 = cut. */
#define FM1_WAIT_UNTIL(cond)                                                                                 \
    __extension__({                                                                                          \
        uint32_t _s = 0u;                                                                                    \
        while (!(cond) && ++_s < FM1_WAIT_SPINS)                                                             \
            ;                                                                                                \
        (cond) != 0;                     /* met at the end: cut and still false answers 0 */                  \
    })

/* Wait `span` ticks of `now`, running `body` (a statement, no trailing ';' from the caller) while it waits.
 * 1 = the span was measured, 0 = the ceiling cut it. `now` is read once per pass, so a counter that does not
 * move is the same as one that will not reach the span. */
#define FM1_WAIT_TICKS(now, span, body)                                                                      \
    __extension__({                                                                                          \
        uint32_t _t0 = (uint32_t)(now), _d = (uint32_t)(span), _s = 0u;                                       \
        while ((uint32_t)((uint32_t)(now) - _t0) < _d && ++_s < FM1_WAIT_SPINS)                               \
            body;                                                                                            \
        (uint32_t)((uint32_t)(now) - _t0) >= _d;                                                              \
    })

#endif
