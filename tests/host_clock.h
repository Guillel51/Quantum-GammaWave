/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * (FASE 1 2026-12-05) clock_gettime(CLOCK_MONOTONIC) ON A HOST WITHOUT IT.
 *
 * The host suites time themselves with clock_gettime: tests/hostsim.c, uac_test.c, additive_test.c and the
 * benches. glibc has it; the llvm-mingw UCRT this Windows checkout uses does not export it at all (measured:
 * `clang cg.c` with and without -lmingwex/-lucrt, and with _WIN32_WINNT=0x0601, fails to link every time), so
 * `tests/run_tests.sh` stopped at the first timing binary and the other ~200 checks never ran. A blocked
 * requirement reported as blocked is right; a suite that cannot start because of a missing libc symbol is
 * just a host that was never set up.
 *
 * run_tests.sh passes this header with -include, so every test translation unit sees the same fallback and
 * none of them changes. On a POSIX host the whole file compiles to nothing.
 *
 * The Win32 calls are declared here instead of including <windows.h>: that header defines min/max and a few
 * hundred other macros, and it would be included before the firmware code in every test -- macros named like
 * the firmware's own identifiers are exactly the kind of collision a test harness must not introduce.
 */
#ifndef QG_HOST_CLOCK_H
#define QG_HOST_CLOCK_H
#include <time.h>

#if defined(_WIN32)
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#endif

__declspec(dllimport) int __stdcall QueryPerformanceCounter(long long *out);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long *out);

static inline int qg_host_clock_gettime(int clk, struct timespec *ts)
{
    static long long freq;
    long long now;
    (void)clk;                                  /* the performance counter is monotonic: CLOCK_MONOTONIC */
    if (!freq)
        QueryPerformanceFrequency(&freq);
    if (!freq)
        return -1;
    QueryPerformanceCounter(&now);
    ts->tv_sec = (long)(now / freq);
    ts->tv_nsec = (long)((now % freq) * 1000000000LL / freq);
    return 0;
}

#define clock_gettime qg_host_clock_gettime
#endif

#endif
