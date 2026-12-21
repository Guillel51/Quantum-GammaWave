#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FASE 9/10 stability contracts that cannot run on the host without the AC791N.

Reads the source and checks the fixes that prevent lost crash evidence:
- a fault while drawing the report keeps the first record, marks nested and stops (no fall-through);
- the report records the packed diagnostics without growing fm1_crash_t / NOINIT;
- the user stack is painted whole, because boot runs on the supervisor stack;
- the watchdog boot record carries stack high-water and watchdog diagnostics;
- the crash line drawer is not self-recursive and the page has a bounded number of rows.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(errors="ignore")


def main():
    bad = 0
    irq = read("firmware/hal/fm1_irq.h")
    stack = read("firmware/hal/fm1_stack.h")
    main_c = read("firmware/src/main.c")
    crash_c = read("firmware/src/ui_dxb_crash.c")
    info = read("firmware/src/crash_info.h")
    crash_h = read("firmware/hal/fm1_crash.h")

    # Nested fault must not fall through to overwrite the first record. (v3.5.12) the guard is
    # fm1_crash_take(), portable, so tests/crash_record_test.c runs the policy; here the block is still checked
    # to stay before the record and to stop with a reset.
    m = re.search(r"if\s*\(fm1_crash_take\(\)\)\s*\{(.*?)\n    \}", irq, re.S)
    if not m:
        print("crash stability: nested-fault block not found (is the guard still fm1_crash_take()?)")
        return 1
    block = m.group(1)
    if not re.search(r"fm1_crash_take\(void\)\s*\{\s*if \(fm1_crash_in_fault\)", crash_h):
        print("crash stability: fm1_crash_take() no longer reads the flag first")
        bad += 1
    if "fm1_crash_release()" not in irq:
        print("crash stability: the core-1 path does not release the guard")
        bad += 1
    if "static volatile uint32_t in_fault" in irq:
        print("crash stability: the guard is a local again, so the host cannot run it")
        bad += 1
    if "fm1_crash.magic" in block:
        print("crash stability: nested block still rewrites the record magic")
        bad += 1
    if "for (;;)" not in block or "0x10000u" not in block:
        print("crash stability: nested block does not request reset and stop")
        bad += 1
    if "fm1_crash.icfg = fm1_dbg_pack()" not in irq:
        print("crash stability: fault record does not pack the diagnostics")
        bad += 1

    # Record is 24 words / 96 B (NOINIT is exact; the graph breadcrumb added the last word); the packed
    # fields decode in crash_info.h.
    if "uint32_t magic, count, vec, pc, rets, emu, dbg, sp, psr, icfg, uptime_ms;" not in crash_h:
        print("crash stability: crash record fields changed shape; check NOINIT")
        bad += 1
    for name in ("cr_pack", "cr_ic_eng", "cr_ic_c1", "cr_ic_wdt", "cr_ic_lost", "cr_ic_peak", "cr_ic_in"):
        if name not in info:
            print("crash stability: missing %s" % name)
            bad += 1

    # User stack painted whole; supervisor keeps the margin.
    if "*ub = uhi;" not in stack or "fm1_stk_plan" not in stack:
        print("crash stability: user stack is not painted whole")
        bad += 1

    # Watchdog record carries stack high-water and watchdog control.
    if "h.stk_used = fm1_top_stack_used();" not in main_c:
        print("crash stability: watchdog record lacks stk_used")
        bad += 1
    if "h.icfg = (uint32_t)(fm1_boot.wdt_con & 255u) << 8;" not in main_c:
        print("crash stability: watchdog record lacks wdt diagnostics")
        bad += 1

    # The report stays one page with a bounded set of crl rows and no self-call.
    if re.search(r"static void crl\([^)]*\)\s*\{\s*crl\(", crash_c, re.S):
        print("crash stability: crl recurses")
        bad += 1
    body = re.search(r"static void crash_page\(.*?\n\}", crash_c, re.S)
    rows = len(re.findall(r"crl\(b, y\)", body.group(0))) if body else 0
    if rows < 7 or rows > 12:
        print("crash stability: crash_page row count %d outside 7..12" % rows)
        bad += 1

    if bad:
        print("crash stability: FAIL (%d)" % bad)
        return 1
    print("crash stability: ok (nested fault, diag pack, stack paint, wdt record, report bounds)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
