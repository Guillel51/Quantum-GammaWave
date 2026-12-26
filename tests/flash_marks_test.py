#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/10 2026-12-26) A FLASH ENTRY POINT THAT IS CALLED DIRECTLY MUST STILL CLOSE ITS MARK.

hal/fm1_flash.h raises FM1_CR_INFLASH inside fl_enter() and lowers it in the CALLER (`fm1_cr_marks = m0`), because
fl_exit() is RAM code and RAMTEXT has no room for the store. So every caller of a `fl_*_ram()` entry point owes the
mark a save and a restore. The four entry points in the header keep it; ota_hw.c's JEDEC read did not, and one 0x12
left INFLASH up for the rest of the run -- the boot ORs that byte into the record (`nested`) and the crash page
prints /XIP from it, so every later record claimed a flash window. That is the stale mark the owner asked about and
it makes the /XIP of a capture unreadable.

This checker reads the sources (the firmware targets pi32v2 and cannot be built on the host) and requires, for every
direct call to a flash RAM entry point:

  - a `fm1_cr_marks` read into a local before the call,
  - a `fm1_cr_marks = <that local>` after it.

Defective samples at the bottom prove the checker is not vacuous: the old ota_jedec, and a call that saves but never
restores.

    python3 tests/flash_marks_test.py
"""
import re
import sys

ROOT = __file__.rsplit("/tests/", 1)[0].replace("\\tests\\", "\\")
if ROOT.endswith(".py"):
    import os
    ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

RAM_CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\(\)\s*;")   # a no-argument call: the flash entry points take none


def check_source(src, name):
    """-> list of complaints; a call to a *_ram() entry point must bracket the marks byte"""
    bad = []
    lines = src.splitlines()
    for i, line in enumerate(lines):
        m = re.search(r"\b(fl_\w+_ram)\)*\s*\(", line)
        if not m:
            continue
        # the three lines before and after are the window the bracket lives in
        before = "\n".join(lines[max(0, i - 3):i + 1])
        after = "\n".join(lines[i:i + 4])
        saved = re.search(r"\b(\w+)\s*=\s*fm1_cr_marks\s*;", before)
        if not saved:
            bad.append("%s:%d: %s is called without a save of fm1_cr_marks" % (name, i + 1, m.group(1)))
            continue
        if not re.search(r"fm1_cr_marks\s*=\s*%s\b" % re.escape(saved.group(1)), after):
            bad.append("%s:%d: %s saves fm1_cr_marks into %s and never restores it"
                       % (name, i + 1, m.group(1), saved.group(1)))
    return bad


FILES = ["firmware/src/ota_hw.c", "firmware/src/storage_hw.c", "firmware/src/project.c"]


def main():
    fails = 0
    for f in FILES:
        src = open(f, encoding="utf-8").read()
        if f.endswith("fm1_flash.h"):
            # the header's own entry points end in _ram too; they are the definitions, not the calls
            src = "\n".join(l for l in src.splitlines() if not l.lstrip().startswith("static RAMFN"))
        bad = check_source(src, f)
        print("%-34s %s" % (f, "ok" if not bad else "FAIL"))
        for b in bad:
            print("   " + b)
            fails += 1

    # the checker must reject the defect it was written for
    old = ("static uint32_t ota_jedec(void)\n{\n    uint32_t f = irq_save();\n"
           "    uint32_t id = FL_FAR(fl_jedec_ram)();\n    irq_restore(f);\n    return id;\n}")
    print("%-34s %s" % ("defective sample: no save", "ok" if check_source(old, "old") else "FAIL"))
    if not check_source(old, "old"):
        fails += 1
    half = ("static uint32_t ota_jedec(void)\n{\n    uint8_t m0 = fm1_cr_marks;\n"
            "    uint32_t id = FL_FAR(fl_jedec_ram)();\n    return id;\n}")
    print("%-34s %s" % ("defective sample: save, no restore", "ok" if check_source(half, "half") else "FAIL"))
    if not check_source(half, "half"):
        fails += 1

    print("flash marks: %s" % ("all passed" if not fails else "%d FAILED" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
