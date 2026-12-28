/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) HOW MUCH STACK IS LEFT, PANTED ONCE AT BOOT.
 *
 * A red screen with EMU_MSG bit 3 says the stack went out of its window. It does not say by how much,
 * and a crash report written *before* the overflow had no way to show how close normal use came. The
 * hardware raises the exception when sp leaves the window; it cannot tell 200 bytes of headroom from
 * 2 KiB.
 *
 * At boot the two stacks are filled with a pattern up to the current sp (leaving a margin for the boot
 * call chain). Every word of the paint that is still intact marks stack never used; the first changed
 * word is the deepest the stack ever went. `stack` (console) prints it, and fm1_fault_c stores it in
 * the crash record, so the red screen shows the real use of the run that died.
 *
 * Cost: one pass over ~22 KiB at boot, nothing per block, no state of its own. The pattern is a
 * separate value from anything the firmware writes on purpose (0xA5A5A5A5), and the scan only reads.
 */
#pragma once
#include <stdint.h>

#define FM1_STK_PATTERN 0xA5A5A5A5u
#define FM1_STK_MARGIN 512u        /* bytes below the boot sp left alone (the call chain already there) */

/* intact words from the start of a painted range; exposed for the host test */
static uint32_t fm1_stk_intact(const uint32_t *p, uint32_t words)
{
    uint32_t i = 0;
    while (i < words && p[i] == FM1_STK_PATTERN)
        i++;
    return i;
}

/* (FASE 9/10) THE USER STACK IS PAINTED WHOLE. fm1_cstart runs in supervisor mode on the supervisor stack,
 * so its `sp` never falls inside [_ustack_lo, _ustack_top]: the old bound check left the user stack unpainted
 * and `stack`/the crash record reported it 100 % used from a random first word. Both stacks get a pure plan
 * helper so the host test proves the range without touching hardware. */
static uint32_t fm1_stk_paint_hi(uint32_t sp, uint32_t lo, uint32_t hi)
{
    if (sp > lo && sp <= hi && hi > lo + FM1_STK_MARGIN)
        return sp > lo + FM1_STK_MARGIN ? sp - FM1_STK_MARGIN : lo;
    return hi;
}
static void fm1_stk_plan(uint32_t sp, uint32_t ulo, uint32_t uhi, uint32_t slo, uint32_t shi,
                         uint32_t *ub, uint32_t *sb)
{
    (void)sp;
    *ub = uhi;                                       /* user stack: unused while the boot is in supervisor mode */
    *sb = fm1_stk_paint_hi(sp, slo, shi);
}
/* The emulator (web/emu/felucca_web.c) has no linker script and no stacks of the unit's: it defines
 * FM1_STACK_NO_HW and gets the two functions below as no-ops, so the crash screen there prints zeros
 * instead of reading host memory that is not a stack. */
#ifdef FM1_STACK_NO_HW
static void fm1_c1_stk_report(uint32_t *u, uint32_t *s) { *u = *s = 0u; }
static void fm1_stk_paint(uint32_t sp) { (void)sp; }
static void fm1_stk_report(uint32_t *u, uint32_t *us, uint32_t *s, uint32_t *ss)
{ *u = *us = *s = *ss = 0u; }
#else
extern char _ustack_lo[], _ustack_top[], _sstack_lo[], _sstack_top[];   /* app.ld (hal/fm1_guard.h) */

static void fm1_stk_fill(uint32_t lo, uint32_t hi)
{
    uint32_t a;
    lo = (lo + 3u) & ~3u;
    hi &= ~3u;
    for (a = lo; a < hi; a += 4u)
        *(volatile uint32_t *)(uintptr_t)a = FM1_STK_PATTERN;
}

static void fm1_stk_paint(uint32_t sp)
{
    uint32_t ulo = (uint32_t)(uintptr_t)_ustack_lo, uhi = (uint32_t)(uintptr_t)_ustack_top;
    uint32_t slo = (uint32_t)(uintptr_t)_sstack_lo, shi = (uint32_t)(uintptr_t)_sstack_top, ub, sb;
    fm1_stk_plan(sp, ulo, uhi, slo, shi, &ub, &sb);
    fm1_stk_fill(ulo, ub);
    fm1_stk_fill(slo, sb);
}

/* used bytes of a painted stack: its size minus what is still the pattern */
static uint32_t fm1_stk_used(uint32_t lo, uint32_t hi)
{
    uint32_t words = (hi - lo) / 4u;
    uint32_t free_w = fm1_stk_intact((const uint32_t *)(uintptr_t)lo, words);
    return (hi - lo) - free_w * 4u;
}

/* (FASE 3/4 2026-12-27) THE SECOND CORE'S STACK, WHICH HAD NO MEASUREMENT AT ALL. The historical figure for core 1
 * (7 608 B of 14 080) was a STATIC estimate of the call chain, and the phase that wrote it said so: it did not include
 * indirect calls and it is not a reading of the chip. Core 0 paints it in fm1_mc_start (core 1 held) and this scans
 * it, so `stack` on the console prints the real use of the run. The paint
 * stops 256 B above `_c1_stack_lo`, which is the limit core 1 already sets in its own EMU bank, so the region a guard
 * protects is never written. `stack` on the console prints it; it is NOT on the red screen yet (the record's `stk_used`
 * is core 0's, and NOINIT has 44 B), and that limit is named in docs/FASE3_INTEGRAL_STABILITY_AND_PENDING_WORK.md. */
extern uint8_t _c1_stack_lo[], _c1_stack_hi[];         /* app.ld, and the type hal/fm1_multicore.h already gives them:
                                                        * `char []` here and `uint8_t []` there was a redeclaration with a
                                                        * different type, and pi32v2 clang refused the whole build of any TU
                                                        * that saw both (build.sh: "redeclaration of '_c1_stack_lo'"). */
#define FM1_C1_STK_GUARD 256u
static void fm1_c1_stk_report(uint32_t *used, uint32_t *size)
{
    uint32_t lo = (uint32_t)(uintptr_t)_c1_stack_lo + FM1_C1_STK_GUARD, hi = (uint32_t)(uintptr_t)_c1_stack_hi;
    if (hi <= lo) { *used = *size = 0u; return; }
    *size = hi - (uint32_t)(uintptr_t)_c1_stack_lo;
    *used = fm1_stk_used(lo, hi);                 /* same arithmetic as core 0's, one copy (FASE 3/3) */
}

/* the deepest use of both stacks since the paint (used, size) */
static void fm1_stk_report(uint32_t *u_used, uint32_t *u_size, uint32_t *s_used, uint32_t *s_size)
{
    /* (FASE 3/3) the four bounds were a helper with one caller; it cost a call and a frame in `core + unattributed`,
     * which has no room. The loads are the same, here, and no other code called it. */
    uint32_t ulo = (uint32_t)(uintptr_t)_ustack_lo, uhi = (uint32_t)(uintptr_t)_ustack_top;
    uint32_t slo = (uint32_t)(uintptr_t)_sstack_lo, shi = (uint32_t)(uintptr_t)_sstack_top;
    *u_size = uhi - ulo;
    *s_size = shi - slo;
    *u_used = fm1_stk_used(ulo, uhi);
    *s_used = fm1_stk_used(slo, shi);
}
#endif /* FM1_STACK_NO_HW */
