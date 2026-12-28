#!/usr/bin/env python3
"""FASE 3/4 2026-12-28: the mask's witness, delivered the cheap way.

The direct form (raise FM1_CR_IROFF inside fm1_irq_off/save) put an inline read-modify-write at every site and the
target build refused it on the per-module caps and on the window margins. This is the form that does not touch the
mask path: the depth counter itself lives in .noinit (crt0 does not clear it), and fm1_irq_init() -- the first thing
the interrupt setup does, before .bss is cleared -- reads it, folds it into the marks the record copies, and clears it.
"""
import re
import sys

irq = open("firmware/hal/fm1_irq.h", encoding="utf-8").read()
main = open("firmware/src/main.c", encoding="utf-8").read()
ok = True

def check(cond, what):
    global ok
    if not cond:
        ok = False
        print("FAIL ", what)

# 1. the counter lives in .noinit so it survives the reset
check(re.search(r"static volatile uint8_t fm1_irq_depth\s+__attribute__\(\(section\(\"\.noinit\"\)\)\);", irq) is not None,
      "the counter is in .noinit")

# 2. fm1_irq_init reads it, folds it into the marks and clears it -- in that order
i = irq.find("static void fm1_irq_init(void)")
j = irq.find("\n}", i)
body = irq[i:j]
r = body.find("if (fm1_irq_depth)")
m = body.find("fm1_cr_marks |= FM1_CR_IROFF")
c = body.find("fm1_irq_depth = 0")
check(0 <= r < m < c, "init reads the depth, raises the mark, then clears the counter")

# 3. the mask path pays nothing: off/save never write the marks
for fn in ("fm1_irq_off", "fm1_irq_save"):
    k = [m.start() for m in re.finditer(r"static inline \w+ %s\(" % fn, irq)]
    check(len(k) == 1, fn + " is there, once")
    k = k[0] if k else -1
    if k > 0:
        e = irq.find("\n}", k)
        check("fm1_cr_marks" not in irq[k:e], fn + " does not touch the marks (the cheap path)")

# 4. the read runs before .bss is cleared -- the depth is an .noinit byte and the marks live in .bss
a = main.find("fm1_irq_init();")
b = main.find("zero_range(_bss_start, _bss_end);")
check(0 < a < b, "fm1_irq_init() runs before the .bss clear in the boot")
check(re.search(r"if \(fm1_irq_depth\)\s*\n?\s*fm1_cr_marks \|= FM1_CR_IROFF;", irq) is not None,
      "the mark is raised only when the dead run left depth != 0")

if not ok:
    sys.exit(1)
print("irq depth witness: ok (the counter survives in .noinit, the boot reads it before the .bss clear, "
      "folds it into the marks and clears it, and the mask path does not pay)")
