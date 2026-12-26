#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/10 2026-12-26) WHO OWES THE MARKS BYTE, AND WHO CANNOT POISON IT.

hal/fm1_flash.h raises FM1_CR_INFLASH inside fl_enter() and leaves the clear to the caller (`fm1_cr_marks = m0`),
because fl_exit() is RAM code with no room for the store. Three callers in the firmware did not restore it and one of
them runs at boot (project.c flash_identify), so /XIP was stamped on every later record. This checker holds that
closed and names the one place the rule does not apply:

  FIRMWARE CALLERS  ota_hw.c, storage_hw.c, project.c: every direct fl_*_ram() call must bracket the byte with a
                    save before it and a restore after it.
  THE WRAPPERS      fl_erase4k, fl_read and fl_write (hal/fm1_flash.h) must do the same -- they are the only reason
                    the callers above are not the only guarded path.
  THE UNITY         felucca.c must include fm1_irq.h (the record, which defines FM1_CR_INFLASH) BEFORE fm1_flash.h.
                    If the order flips, fm1_flash.h takes its `#ifndef` fallback, gives its own static byte, and every
                    mark in the firmware lands on a copy nobody reads.
  THE LOADER        firmware/loader/loader.c calls the RAM entry points directly and restores nothing. That is correct
                    and not luck: it includes neither fm1_irq.h nor fm1_crash.h, so it keeps no record; the header's
                    fallback gives it a private byte. This check fails if the loader ever gains the record's header,
                    because then its calls would be leaving the SHARED byte up.

Defective samples at the end prove the checker is not vacuous.

    python3 tests/flash_marks_test.py
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    return open(os.path.join(ROOT, rel), encoding="utf-8").read()


def calls_without_pair(src, name):
    """every direct fl_*_ram() call whose enclosing window lacks a save or a restore"""
    bad = []
    lines = src.splitlines()
    for i, line in enumerate(lines):
        m = re.search(r"\b(fl_\w+_ram)\)*\s*\(", line)
        if not m:
            continue
        before = "\n".join(lines[max(0, i - 8):i + 1])
        after = "\n".join(lines[i:i + 8])
        saved = re.search(r"\b(\w+)\s*=\s*fm1_cr_marks\s*;", before)
        if not saved:
            bad.append("%s:%d: %s is called without a save of fm1_cr_marks" % (name, i + 1, m.group(1)))
        elif not re.search(r"fm1_cr_marks\s*=\s*%s\b" % re.escape(saved.group(1)), after):
            bad.append("%s:%d: %s saves fm1_cr_marks into %s and never restores it"
                       % (name, i + 1, m.group(1), saved.group(1)))
    return bad


def wrapper_without_pair(src, name, head):
    """the body of one XIP wrapper must save the byte it found and put it back"""
    i = src.find(head)
    if i < 0:
        return ["%s: %s not found" % (name, head.strip())]
    body = src[i:src.find("\n}", i)]
    if not re.search(r"\b\w+\s*=\s*fm1_cr_marks\s*;", body):
        return ["%s: %s does not save fm1_cr_marks" % (name, head.strip())]
    if not re.search(r"fm1_cr_marks\s*=\s*\w+\s*;", body):
        return ["%s: %s never restores fm1_cr_marks" % (name, head.strip())]
    return []


def record_guard(src, name):
    """project.c is compiled by host TUs that replace the whole flash layer and keep no record: its pair must be
    guarded, or nothing compiles there (measured twice: `fm1_cr_marks undeclared`, then a duplicate with the harness)"""
    if src.count("#ifdef FM1_CR_MARKS") < 2:
        return ["%s: flash_identify's save/restore is not inside #ifdef FM1_CR_MARKS" % name]
    return []


def unity_order(src, name):
    """the record's header must come first, or the flash driver makes its own byte"""
    a = src.find('#include "fm1_irq.h"')
    b = src.find('#include "fm1_flash.h"')
    if a < 0 or b < 0:
        return ["%s: fm1_irq.h or fm1_flash.h is not included" % name]
    if a > b:
        return ["%s: fm1_flash.h is included BEFORE fm1_irq.h: the marks would land on a private byte" % name]
    return []


def loader_private(src, name):
    """the loader must keep no crash record, which is why its unpaired calls are harmless"""
    bad = []
    for h in ("fm1_irq.h", "fm1_crash.h", "crash_info.h"):
        if h in src:
            bad.append("%s includes %s: its direct fl_*_ram() calls would now leave the SHARED marks byte up" % (name, h))
    if "FM1_CR_INFLASH" in src:
        bad.append("%s defines FM1_CR_INFLASH: the header's private byte is no longer private" % name)
    return bad


def main():
    fails = 0
    groups = [
        ("firmware/src/ota_hw.c", calls_without_pair),
        ("firmware/src/storage_hw.c", calls_without_pair),
        ("firmware/src/project.c", lambda s, n: calls_without_pair(s, n) + record_guard(s, n)),
        ("firmware/src/felucca.c", unity_order),
        ("firmware/loader/loader.c", loader_private),
    ]
    for rel, fn in groups:
        bad = fn(read(rel), rel)
        print("%-32s %s" % (rel, "ok" if not bad else "FAIL"))
        for b in bad:
            print("   " + b)
            fails += 1

    hdr = read("firmware/hal/fm1_flash.h")
    for head in ("static int fl_erase4k(uint32_t off)", "int fl_read(uint32_t off, void *p, uint32_t n)",
                 "static int fl_write(uint32_t off, const uint8_t *src_ram, uint32_t n)"):
        bad = wrapper_without_pair(hdr, "hal/fm1_flash.h", head)
        print("%-32s %s" % ("wrapper: " + head.split("(")[0].strip(), "ok" if not bad else "FAIL"))
        for b in bad:
            print("   " + b)
            fails += 1

    # the checker must reject the defect it was written for
    old = ("static uint32_t ota_jedec(void)\n{\n    uint32_t f = irq_save();\n"
           "    uint32_t id = FL_FAR(fl_jedec_ram)();\n    irq_restore(f);\n    return id;\n}")
    print("%-32s %s" % ("defective sample: no save", "ok" if calls_without_pair(old, "old") else "FAIL"))
    if not calls_without_pair(old, "old"):
        fails += 1
    half = ("static uint32_t ota_jedec(void)\n{\n    uint8_t m0 = fm1_cr_marks;\n"
            "    uint32_t id = FL_FAR(fl_jedec_ram)();\n    return id;\n}")
    print("%-32s %s" % ("defective sample: save, no restore", "ok" if calls_without_pair(half, "half") else "FAIL"))
    if not calls_without_pair(half, "half"):
        fails += 1
    nohdr = ("#include \"fm1_flash.h\"\n#include \"fm1_irq.h\"\n")
    print("%-32s %s" % ("defective sample: header order", "ok" if unity_order(nohdr, "x") else "FAIL"))
    if not unity_order(nohdr, "x"):
        fails += 1
    leaky_loader = ("#include \"fm1_irq.h\"\nstatic int ldr_erase(uint32_t o) { return fl_erase4k_ram(o); }\n")
    print("%-32s %s" % ("defective sample: loader with the record",
                        "ok" if loader_private(leaky_loader, "x") else "FAIL"))
    if not loader_private(leaky_loader, "x"):
        fails += 1

    print("flash marks: %s" % ("all passed" if not fails else "%d FAILED" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
