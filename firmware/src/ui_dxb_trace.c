/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/3 P0 2026-12-27) THE STACK SCAN, IN ITS OWN FILE, WITH THE CODE'S BOUND AND NOT THE WINDOW'S.
 *
 * Two things were wrong with the scan where it lived (crash_info.h, which the unity build charges to
 * `core + unattributed`):
 *
 *  1. THE BOUND. The filter asked whether a stack word fell inside the XIP window (hal/fm1_xip.h), and the image's
 *     strings live in that same window. The capture of 2026-12-27 came back with etm1 = 0x02086CDA, which is the
 *     byte ".TR.PING. M-WIDE..." of eng_analog's wave names: `.text` ends at `_ecode` (app.ld: 0x020732D0 in that
 *     build) and the string sits 0x1400A past it, so the old filter kept data and printed it as the return address
 *     of a frame that never existed. A word is code here only if it is at or above FM1_XIP_LO, BELOW `_ecode`, and
 *     even (pi32v2 has 16-bit instructions).
 *  2. THE WINDOW IT WAS CHARGED TO. `core + unattributed` is the one module that cannot grow: it was at 60 694 of
 *     60 700 B with the capture that goes with this change still unpaid. This file is named so the module map
 *     (tools/budget.py) files it with the pages, next to ui_dxb_crash.c, which is where the record's readers
 *     already live; the fault tail pays one call and nothing else. The scan is pure (no registers, no state), so it
 *     moves without touching behaviour, and tests/crash_report_test.c compiles this file directly.
 *
 * The host has no image and no `_ecode`: there the bound is the window, and the test proves the rule through
 * `cr_trace_scan_hi`, which takes the boundary as an argument (the same function `cr_trace_scan` calls with the
 * target's).
 */
#include <stdint.h>
#include "../hal/fm1_xip.h"                  /* FM1_XIP_LO, the bottom of the window the image is mapped in */

#ifndef CR_CODE_HI
#if defined(__x86_64__) || defined(__i386__) || defined(__aarch64__) || defined(__arm__) || defined(__EMSCRIPTEN__)
#define CR_CODE_HI FM1_XIP_HI                /* no app.ld on a host or emulator build: the window is all there is */
#else
extern char _ecode[];                        /* app.ld: the last byte of .text; .rodata follows it */
#define CR_CODE_HI ((uint32_t)(uintptr_t)_ecode)
#endif
#endif

/* one word: code or data. 2-byte aligned, inside the window, below the end of .text */
static int cr_trace_addr_hi(uint32_t v, uint32_t hi)
{
    return v >= FM1_XIP_LO && v < hi && !(v & 1u);
}

/* up to n code addresses out of `words` words of stack, nearest first; returns how many. The boundary is the
 * caller's, so the rule can be proven on a host that has no linker script. */
uint32_t cr_trace_scan_hi(uint32_t *out, uint32_t n, const uint32_t *sp, uint32_t words, uint32_t hi)
{
    uint32_t i, k = 0;
    if (!out || !sp)
        return 0;
    for (i = 0; i < words && k < n; i++)
        if (cr_trace_addr_hi(sp[i], hi))
            out[k++] = sp[i];
    return k;
}

/* the firmware's own call: the image's code, from the linker's boundary */
uint32_t cr_trace_scan(uint32_t *out, uint32_t n, const uint32_t *sp, uint32_t words)
{
    return cr_trace_scan_hi(out, n, sp, words, CR_CODE_HI);
}
