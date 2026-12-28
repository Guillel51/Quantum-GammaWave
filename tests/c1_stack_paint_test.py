#!/usr/bin/env python3
"""FASE 3/4 2026-12-28: core 1's stack is painted, and the paint does not touch the boot block.

The first attempt put the loop inside fm1_c1_main, which is `.c1_text`. Measured from the v3.6.5 ELF:
`.boot_blob` ends exactly where `.c1_text` is placed (`_c1t_load == _bb_end`), and tools/bootpack.py packs only
`.ram_text` and `.data` (`PACKED`), so `.c1_text` is copied as it is right after the blob. The paint is now core
0's, in `.text`, and runs before core 1 is released: the boot block and `.c1_text` do not change at all.

This test keeps that shape. It fails if the loop moves back into `.c1_text`, if it stops respecting the 256 B
guard, if it runs on every restart, or if the console stops printing the figure.
"""
import re
import sys

stack = open("firmware/hal/fm1_stack.h", encoding="utf-8").read()
mc = open("firmware/hal/fm1_multicore.h", encoding="utf-8").read()
con = open("firmware/src/console.c", encoding="utf-8").read()
bootpack = open("tools/bootpack.py", encoding="utf-8").read()
ok = True

def check(cond, what):
    global ok
    if not cond:
        ok = False
        print("FAIL ", what)

# 1. the packed boot block carries .ram_text and .data, not .c1_text and not .text
m = re.search(r'^PACKED\s*=\s*\(([^)]*)\)', bootpack, re.M)
check(m is not None, "bootpack.py states what it packs")
if m:
    check('".c1_text"' not in m.group(1) and '".text"' not in m.group(1),
          "the packed blob does not carry .c1_text or .text")

# 2. the paint lives in fm1_stack.h, from the guard to the top, once per run
# the header carries a no-op for the emulator (FM1_STACK_NO_HW) and the real loop below it: take the real one
body = ""
for m in re.finditer(r"static void fm1_c1_stk_paint\(void\)", stack):
    cand = stack[m.start():stack.find("\n}", m.start())]
    if "FM1_C1_STK_GUARD" in cand:
        body = cand
        break
check(body != "", "fm1_c1_stk_paint with the real loop is in fm1_stack.h")
check("_c1_stack_lo + FM1_C1_STK_GUARD" in body, "the paint starts at the 256 B guard, never below it")
check("_c1_stack_hi" in body, "the paint covers the whole stack")
check("FM1_STK_PATTERN" in body, "the paint writes the pattern the report scans for")
check("if (fm1_c1_painted)" in body and "fm1_c1_painted = 1" in body,
      "the paint runs once per run, so a restart does not erase the deepest figure")
check(re.search(r"static uint8_t fm1_c1_painted;", stack) is not None,
      "the once-per-run flag is a byte of .bss")

# 3. it is called by core 0, in fm1_mc_start, with core 1 held and before it is released
s = mc.find("static int fm1_mc_start(void)")
check(s > 0, "fm1_mc_start is there")
start = mc[s:mc.find("\n}", s)]
h = start.find("fm1_mc_hold();")
p = start.find("fm1_c1_stk_paint();")
r = start.find("0x01C7FFF8u")
check(0 <= h < p < r, "fm1_mc_start holds core 1, paints, then releases it")

# 4. no paint in .c1_text: fm1_c1_main writes the pattern nowhere
c1 = mc.find("void __attribute__((section(\".c1_text\"), noinline, noreturn, used)) fm1_c1_main(void)")
check(c1 > 0, "fm1_c1_main still owns .c1_text")
main_body = mc[c1:mc.find("\n}\n", c1)]
check("FM1_STK_PATTERN" not in main_body and "fm1_c1_stk_paint" not in main_body,
      ".c1_text carries no paint (the boot block's neighbour stays as it was)")

# 5. the console shows it, with the same 90 % warning as the other two
check('con_pair("c1stack ", cs, css);' in con, "the console prints c1stack used/size")
check("fm1_c1_stk_report(&cs, &css);" in con, "and the figure is the report's, not a copy")
check("core 1 stack 90% used or more" in con, "the 90 % warning is there")

if not ok:
    sys.exit(1)
print("c1 stack paint: ok (core 0 paints it in .text before core 1 starts, from the 256 B guard, once per run; "
      ".c1_text and the packed boot block carry no paint; the console prints c1stack)")
