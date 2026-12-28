#!/usr/bin/env python3
"""FASE 6/6 2026-12-28: core 1's stack painted where no module cap can see it.

Measured, from the AC791N ELF and tools/bootpack.py:
  * `.boot_blob` packs only `.ram_text` and `.data` (`PACKED`), and `.c1_text` is placed in XIP right AFTER it
    (`_c1t_load == _bb_end`), so a byte in `.c1_text` is not a byte of the boot block;
  * `.c1_text` is RAM code and belongs to no module's XIP code, so no per-module cap reads it;
  * painting from core 0 (fm1_mc_start) cost 64 B in `core + unattributed`, a module that sits exactly at its cap
    (60 700 / 60 700) and went +74 B over it.

So the paint is core 1's own, in fm1_c1_main, and this test keeps it there: fails if it moves back to core 0, if it
stops respecting the 256 B guard, if it runs after the core is announced alive, or if the console stops printing it.
"""
import re
import sys

mc = open("firmware/hal/fm1_multicore.h", encoding="utf-8").read()
con = open("firmware/src/console.c", encoding="utf-8").read()
bootpack = open("tools/bootpack.py", encoding="utf-8").read()
NL = chr(10)
ok = True

def check(cond, what):
    global ok
    if not cond:
        ok = False
        print("FAIL ", what)

def body_of(src, start):
    end = src.find(NL + "}", start)
    return src[start:end if end > 0 else len(src)]

# 1. the packed boot block carries .ram_text and .data, not .c1_text and not .text
m = re.search(r'^PACKED\s*=\s*\(([^)]*)\)', bootpack, re.M)
check(m is not None, "bootpack.py states what it packs")
if m:
    check('".c1_text"' not in m.group(1) and '".text"' not in m.group(1),
          "the packed blob does not carry .c1_text or .text")

# 2. the paint is core 1's, inside .c1_text, from the guard to the top, before the core says it is alive
k = mc.find('void __attribute__((section(".c1_text"), noinline, noreturn, used)) fm1_c1_main(void)')
check(k > 0, "fm1_c1_main still owns .c1_text")
body = body_of(mc, k) if k > 0 else ""
p = body.find("fm1_stk_fill((uint32_t)(uintptr_t)(_c1_stack_lo + FM1_C1_STK_GUARD)")
blk = body[p:] if p > 0 else ""
blk = blk[:blk.find("fm1_mc_box.alive")] if "fm1_mc_box.alive" in blk else blk
w = blk.find("FM1_STK_PATTERN")                       # the one filler, in fm1_stack.h
stk = open("firmware/hal/fm1_stack.h", encoding="utf-8", errors="ignore").read()
wf = body_of(stk, stk.find("static void fm1_stk_fill(")) if "static void fm1_stk_fill(" in stk else ""
a = body.find("fm1_mc_box.alive = 1")
check(p > 0 and "_c1_stack_hi" in blk, "the paint starts at the 256 B guard and reaches the top of the stack")
check(w >= 0 or "FM1_STK_PATTERN" in wf, "it writes the pattern the report scans for, through the one filler")
check(0 <= p < a, "the stack is painted before the core is announced alive")

# 3. core 0 does not paint: that is where the 64 B of a capped module went
s = mc.find("static int fm1_mc_start(void)")
check(s > 0, "fm1_mc_start is there")
check("fm1_c1_stk_paint" not in mc, "no core-0 paint call is left (it cost 64 B in a module at its cap)")

# 4. the console shows the figure, with the same 90 % warning as the other two stacks
check('con_pair("c1stack ", cs, css);' in con, "the console prints c1stack used/size")
check("fm1_c1_stk_report(&cs, &css);" in con, "and the figure is the report's, not a copy")
check("core 1 stack 90% used or more" in con, "the 90 % warning is there")

if not ok:
    sys.exit(1)
print("c1 stack paint: ok (painted by core 1 in .c1_text, from the 256 B guard to the top, before it is announced "
      "alive; .c1_text is not in the packed boot block and no module cap reads it; the console prints c1stack)")
