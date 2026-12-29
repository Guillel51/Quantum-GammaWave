#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/10 2026-12-28) NO SECTION IS LEFT OPEN BY AN EARLY RETURN.

hal/fm1_irq.h counts the mask in one place and releases one level per restore, so a *balanced* pair nests
correctly (tests/irq_restore_test.c proves the arithmetic). What no test checked is the shape of the code
around it: a `return` between `fm1_irq_off()` and its `fm1_irq_on()` -- on its own line or inside an
`if (...) return 0;` -- closes the function with interrupts still masked. TIMER5 and ALNK0 then never run
again, the loop and the audio stop together, and 8 s later the watchdog resets a unit whose last instruction
was fine: the shape the owner reports. A pair balanced when tested once is not the same as a pair closed on
every path.

The check is textual and it knows its own shape. It looks at every call site of fm1_irq_off() /
fm1_irq_save(), walks forward to the first closer and fails if a `return` sits in between. Sites that are not
sections are named with their reason, so the list is honest instead of the rule being weakened:

  * a guard helper (msc_guard, motion_guard, ...) IS the save; its partner is the next function;
  * the crash path never returns (the policy, the vector, a `for(;;)` spin);
  * a section longer than the window is named with its closer, not skipped silently.

Class of this test: host (source). It says nothing about the hardware; it says the firmware has no section it
cannot close. tests/irq_pairs_test.py --probe proves the guard bites: it appends a section with an early
return to a COPY of a file in a temporary tree and requires the check to fail.
"""
import os
import re
import shutil
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WINDOW = 45

# file:line of the opening call -> why a return before the closer is not a defect there
KNOWN = {
    ("firmware/src/morph.c", 36): "msc_guard: it IS fm1_irq_save(); msc_unguard restores it",
    ("firmware/src/motion.c", 20): "motion_guard: it IS fm1_irq_save(); motion_unguard restores it",
    ("firmware/src/motion.c", 25): "motion_unguard: the restore half of the pair",
    ("firmware/hal/fm1_crash.h", 130): "the crash policy: never returns",
    ("firmware/hal/fm1_irq.h", 69): "fm1_irq_save itself: it returns the level on purpose",
    ("firmware/hal/fm1_irq.h", 285): "the vector: never returns",
    ("firmware/src/project.c", 1734): "a section longer than the window: 1786 closes it (named, not skipped); re-anchored 1712 -> 1734 by the EQ / M-WIDTH block of fase 12/12",
}

OPEN = re.compile(r"\bfm1_irq_off\(\)|\bfm1_irq_save\(\)")
CLOSE = re.compile(r"\bfm1_irq_on\(\)|\bfm1_irq_restore\(|\bmsc_unguard\(|\bmotion_unguard\(")
RETURN = re.compile(r"\breturn\b")

PROBE = """

static int qg_probe(void)
{
    fm1_irq_off();
    if (1) return 0;
    fm1_irq_on();
    return 1;
}
"""


def code_of(line):
    """the line without its comment, so a `return` in prose is not a return"""
    out = line.split("//")[0]
    if out.lstrip().startswith(("*", "/*")):
        return ""
    return out


def sites(root):
    for base, _dirs, files in os.walk(os.path.join(root, "firmware")):
        for name in sorted(files):
            if not name.endswith((".c", ".h")):
                continue
            path = os.path.join(base, name)
            rel = os.path.relpath(path, root).replace(os.sep, "/")
            lines = open(path, encoding="utf-8", errors="ignore").read().splitlines()
            for i, line in enumerate(lines):
                if OPEN.search(code_of(line)) and "static inline" not in line and "#define" not in line:
                    yield rel, i + 1, lines


def check(root, quiet=False):
    bad = []
    total = 0
    for rel, ln, lines in sites(root):
        total += 1
        if (rel, ln) in KNOWN:
            continue
        early = None
        closed = False
        for j in range(ln, min(ln + WINDOW, len(lines))):
            code = code_of(lines[j])
            if CLOSE.search(code):
                closed = True
                break
            if RETURN.search(code) and early is None:
                early = j + 1
        if early:
            bad.append("%s:%d opens the mask, the return at line %d leaves it open" % (rel, ln, early))
        elif not closed:
            bad.append("%s:%d opens the mask and no closer is within %d lines" % (rel, ln, WINDOW))
    if not quiet:
        for b in bad:
            print("  FAIL " + b)
        if bad:
            print("irq pairs: %d site(s), %d FAILED" % (total, len(bad)))
        else:
            print("irq pairs: %d site(s), every one closes the mask before it returns (%d named)"
                  % (total, len(KNOWN)))
    return bad


def probe():
    """the guard must catch a section with an early return: prove it on a copy, never on the tree"""
    tmp = tempfile.mkdtemp(prefix="qg-irq-pairs-")
    try:
        src = os.path.join(ROOT, "firmware")
        shutil.copytree(src, os.path.join(tmp, "firmware"))
        target = os.path.join(tmp, "firmware", "src", "morph.c")
        with open(target, "a", encoding="utf-8", newline="\n") as f:
            f.write(PROBE)
        bad = check(tmp, quiet=True)
        if not bad:
            print("irq pairs: the guard did NOT catch a section with an early return")
            return 1
        print("irq pairs: the guard catches it (%s)" % bad[0].split(" /")[0])
        return 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main(argv):
    if "--probe" in argv:
        return probe()
    if os.environ.get("QG_IRQ_PAIRS_PROBE"):
        return probe()
    return 1 if check(ROOT) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
