#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE CRASH 1/2 2026-12-24) EVERY WAIT IN THE FLASH WINDOW HAS A COUNT, NOT ONLY A CLOCK.

The flash driver runs with XIP off: from `fl_enter` to `fl_exit` the CPU cannot fetch a byte of the image, so a loop
in there that does not end does not "hang a task" -- it stops the main loop and the audio ISR at once, and the
watchdog resets the unit with no vector, no PC and nothing to read. That is the shape of the capture of
2026-12-24 (HANG (WDT), LOOP 139924 ms, AUD+3). A wait bounded only by TIMER4 (or by any clock) is bounded by a
second thing that can fail, so this check requires a counted limit in every loop of `fm1_flash.h`:

  - `fl_wait_ready` must test the caller's deadline AND a count that it decrements;
  - every other `while` / `for (;;)` in the file must decrement or increment a counter;
  - the two idle waits keep their counted argument.

It reads the source, so it is also a check that the source stays readable. Two defective samples are fed to the same
checker at the end: a wait that only looks at a clock, and a loop whose body is empty.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "hal" / "fm1_flash.h"

# a counted bound: a decrement, an increment against a ceiling, or a counted loop header
COUNTED = [
    r"--\s*n\b", r"n--", r"--\s*i\b", r"i--", r"\+\+spins", r"\bspins\s*<", r"while\s*\(\s*n\s*--",
    r"for\s*\([^;]*;[^;]*<[^;]*;[^)]*(?:\+\+|--)", r"if\s*\([^)]*--\w+",
    r"\w+\s*-=\s*\w+",              # while (n) { ... n -= chunk; } -- every pass takes bytes off the count
]


def loops(text):
    """(start, kind) for every while / for (;;) in the text."""
    out = []
    for m in re.finditer(r"\b(while\s*\(|for\s*\(\s*;;\s*\))", text):
        out.append((m.start(), m.group(1)))
    return out


def body_after(text, at, span=500):
    return text[at:at + span]


def counted(chunk):
    return any(re.search(p, chunk) for p in COUNTED)


def check(text):
    """Return a list of problems: waits in the flash window with no counted limit."""
    problems = []
    for at, kind in loops(text):
        chunk = body_after(text, at)
        # the loop's own header counts too ("while (n--)")
        if counted(chunk):
            continue
        line = text[:at].count("\n") + 1
        problems.append("line %d: `%s` has no counted limit; a frozen clock leaves it running with XIP off"
                        % (line, kind.strip()))
    return problems


def must_have(text, problems):
    i = text.find("int fl_wait_ready(")
    if i < 0:
        problems.append("fl_wait_ready is gone: the flash window has no timed wait left to check")
        return
    j = text.find("\n}", i)
    body = text[i:j]
    if "max_us" not in body:
        problems.append("fl_wait_ready lost the caller's deadline")
    if not re.search(r"--\s*n|n--", body):
        problems.append("fl_wait_ready does not count its iterations: a frozen T4_CNT would never end it")
    if "T4_CNT" not in body:
        problems.append("fl_wait_ready lost the timer check")
    for name in ("fl_cache_idle_to", "fl_sfc_idle_to", "fl_spi_wait"):
        i = text.find(name)
        if i < 0:
            problems.append("%s is missing" % name)
            continue
        body = text[i:i + 400]
        if not re.search(r"--\s*n|n--|n\s*=\s*\d", body):
            problems.append("%s lost its counted limit" % name)


def main():
    text = SRC.read_text(encoding="utf-8")
    problems = check(text)
    must_have(text, problems)

    # SELF-CHECK: two defective samples this same checker must reject
    bad = [
        ("a wait that only looks at the clock",
         # (FASE 1/3 2026-12-24) the wait compares in ticks now (`max_us * 24`, one multiply): the sample takes the
         # count out of the same line the source has, so a clock-only deadline is still refused.
         text.replace("if ((uint32_t)(T4_CNT - t0) > lim || !--n) return -4;",
                      "if ((uint32_t)(T4_CNT - t0) > lim) return -4;")),
        ("a loop with an empty body", text.replace("fl_delay(10);", "fl_delay(10); for (;;) ;")),
    ]
    for name, sample in bad:
        if not check(sample):
            problems.append("the checker accepted a defective sample: %s" % name)

    for p in problems:
        print("FAIL  " + p)
    print("flash waits: %s" % ("all counted" if not problems else "%d not counted" % len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
