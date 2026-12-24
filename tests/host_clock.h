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
 *
 * (ETAPA 1 2026-12-22) A CPU-TIME CLOCK WAS TRIED HERE AND TAKEN OUT. QueryThreadCycleTime counts the TSC's cycles,
 * which do not scale with the performance counter: a 25 us block read 2.8 ms, so the figure was ~100x wrong and
 * uncalibratable from user space. The suites that need a robust worst block (tests/load_max_test.c, tests/regress.c)
 * use the monotonic clock and the smallest of several runs instead, which is a rule about the measurement, not about
 * this header.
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

/* (FASE 1/10 2026-12-24) mkdir WITH ONE ARGUMENT, FOR THE TWO TESTS THAT WRITE FRAMES. tests/ui_flicker_test.c
 * and tests/click_test.c call mkdir(path, 0777) to make their output folder; glibc takes a mode, the UCRT's
 * declaration takes only the path, so on this host both failed to compile with "too many arguments to function
 * call" and the frames they draw were never checked here. On POSIX this is the same call it always was. */
#ifndef QG_HOST_MKDIR_DEFINED            /* a test that includes this header and is also built with -include
                                         * sees it twice: one definition (ui_flicker_test.c did) */
#define QG_HOST_MKDIR_DEFINED
#if defined(_WIN32)
#include <direct.h>
static inline int qg_host_mkdir(const char *p) { return _mkdir(p); }
#else
#include <sys/stat.h>
static inline int qg_host_mkdir(const char *p) { return mkdir(p, 0777); }
#endif
#endif
