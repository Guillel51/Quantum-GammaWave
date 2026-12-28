#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/10 2026-12-28) NO MASKED SECTION WAITS ON A CLOCK THAT WILL NOT RUN.

Why this test exists: three of the owner's captures show TIMER5 and the audio stopping *together* (`emu` and
`halves` frozen in the same record). One of the three things that produce that is a wait with interrupts masked:
the tick cannot run, no audio half is rendered, the loop cannot leave, and the only evidence the next capture can
carry is the mark that says so (`FM1_CR_IROFF`, `/IRQ`, `fm1_irq_depth`).

A masked section is a pair -- `fm1_irq_off()`/`fm1_irq_save()` around `fm1_irq_on()`/`fm1_irq_restore()`. Their
bodies publish a parameter batch or a project, and a bounded `for (i = 0; i < P_COUNT; i++)` inside one is normal
and safe: it ends in a known number of passes. What is not safe, and is the family this test names, is a loop inside
one that cannot end without something the mask just stopped:

  * `for (;;)` or `while (1)` inside a masked section;
  * a loop whose head or first lines ask `fm1_ms`, `fm1_micros` or `fm1_ticks` for the way out.

Both are the same defect: interrupts off, a clock that does not advance, a loop that never leaves, TIMER5 and audio
stopped together, and a watchdog fed only if the loop happens to call it -- which is why the marks exist.

The negative control that proves this file tests something: add `while (fm1_ms - t0 < 100u) { }` inside one of the
masked sections of `song_main.c` in a copy of the tree, and this test names the file and the line.
"""
import os
import re
import sys

ROOT = "firmware"
OFF = re.compile(r"\bfm1_irq_(?:off|save)\s*\(")
ON = re.compile(r"\bfm1_irq_(?:on|restore)\s*\(")
LOOP = re.compile(r"\b(?:for|while)\s*\(")
UNBOUNDED = re.compile(r"\b(?:for\s*\(\s*;\s*;\s*\)|while\s*\(\s*1\s*\))")
CLOCK = re.compile(r"\bfm1_(?:ms|micros|ticks)\b")

fails = []


def sources():
    for base, _dirs, files in os.walk(ROOT):
        for f in sorted(files):
            if f.endswith((".c", ".h")):
                yield os.path.join(base, f).replace("\\", "/")


def main():
    sections = 0
    for path in sources():
        lines = open(path, encoding="utf-8", errors="replace").read().split("\n")
        start = None
        for i, line in enumerate(lines):
            if line.lstrip().startswith(("*", "/*", "//")):
                continue                                  # a comment that names the pair is not a section
            if start is None:
                if OFF.search(line):
                    start = i
                continue
            if not ON.search(line):
                continue
            sections += 1
            for j in range(start + 1, i):
                head = lines[j]
                if not LOOP.search(head):
                    continue
                body = "\n".join(lines[j:min(i, j + 4)])
                if UNBOUNDED.search(head):
                    fails.append("%s:%d: `%s` inside the masked section of line %d has no trip count: with the "
                                 "interrupts off the tick and the audio stop together"
                                 % (path, j + 1, head.strip(), start + 1))
                elif CLOCK.search(body):
                    fails.append("%s:%d: `%s` inside the masked section of line %d waits on the clock the mask "
                                 "just stopped (fm1_ms/fm1_micros/fm1_ticks)"
                                 % (path, j + 1, head.strip(), start + 1))
            start = None
    for f in fails:
        print("  FAIL  " + f)
    print("irq_masked_spin: %d masked section(s), %d loop(s) that cannot end, %d failure(s)" %
          (sections, len(fails), len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
