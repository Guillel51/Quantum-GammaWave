#!/usr/bin/env python3
"""(FASE 3/4 2026-12-27) CORE 1 PAINTS ITS OWN STACK, AND THE PAINT COSTS NO IMAGE BYTE.

The rule is not cosmetic: fm1_c1_main runs from .c1_text (RAM code, where a call out is refused), so the paint has to
be an inline loop there, and it has to start at the same 256 B guard the function already sets in core 1's own EMU
bank -- a paint that wrote below it would erase the bytes the stack limit is meant to protect. Core 0 cannot do it
from the boot path without a call, and `core + unattributed` has single-digit bytes free (measured in the v3.6.5
phase: the same store in main.c put the image over its cap and the target build refused it).
"""
import re
import sys

fails = []


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


mc = read("firmware/hal/fm1_multicore.h")
stack = read("firmware/hal/fm1_stack.h")
console = read("firmware/src/console.c")

body = mc[mc.find("void __attribute__((section(\".c1_text\"), noinline, noreturn, used)) fm1_c1_main(void)"):]
if "0xA5A5A5A5u" not in body:
    fails.append("fm1_c1_main does not paint its stack")
elif "_c1_stack_lo + 256u" not in body:
    fails.append("the paint does not start at the 256 B guard core 1 already sets in its EMU bank")
elif body.find("0xA5A5A5A5u") > body.find("for (;;)"):
    fails.append("the paint runs inside the job loop instead of once before it")
if "FM1_C1_STK_GUARD 256u" not in stack:
    fails.append("fm1_stack.h does not name the guard the paint uses")
if "0xA5A5A5A5u" not in stack and "FM1_STK_PATTERN" not in stack:
    fails.append("the report has no pattern to read")
if "fm1_c1_stk_report" not in console:
    fails.append("the console does not print the second core's stack")
if not re.search(r"cu \* 10u >= cs \* 9u", console):
    fails.append("the console has no 90%% warning for core 1's stack")

if fails:
    for f in fails:
        print("FAIL ", f)
    print("c1 stack paint: FAIL (%d)" % len(fails))
    sys.exit(1)
print("c1 stack paint: ok (core 1 paints from its own guard, in RAM code, and the console reads it)")
