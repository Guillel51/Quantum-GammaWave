#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-25) THE SECOND CORE'S WAIT HAS TWO BOUNDS, NOT ONE.

`fm1_mc_wait` runs inside the audio ISR (fx.c mix_block hands core 1 its parts and waits). It was bounded by TIMER4
alone: 8 ms against a clock that can stop. With T4 frozen the difference never grows, the ISR never returns, the main
loop never runs again, and the watchdog resets the unit with the audio and the loop stopped together -- the same
family the flash driver had (fm1_flash.h fl_wait_ready, fixed with a count).

This check reads the header and requires, for both waits:
  - the clock, `FM1_MC_WAIT_TICKS` (the ISR's) and `24000u * 20u` (the boot one);
  - a counted limit compared against `FM1_MC_WAIT_SPINS` / `FM1_MC_START_SPINS`;
  - that the wait for `done == job` really leaves the loop and reports the loss instead of looping.

Two defective samples are fed to the same checker at the end: one with the count removed, one with the clock removed.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "hal" / "fm1_multicore.h"


def body_of(text, name):
    """the body of the DEFINITION (a forward declaration has no `{` on its own line)"""
    i = text.find(name)
    if name.endswith("{"):
        j = text.find(name[:-1] + chr(10) + "{")     # the definition, not the forward declaration
        if j >= 0:
            i = j
        name = name[:-1]
    if i < 0:
        return ""
    j = text.find("\n}", i)
    return text[i:j if j > 0 else i + 2000]


def target_arm(text):
    """(P1 FASE 2/12 2026-12-29) THE HOST ARM IS NOT THE BODY THIS CHECK IS ABOUT. `#ifdef FM1_MC_HOST` now holds a
    hold, a bounded wait and a start whose answer the test sets (tests/mc_revive_test.c); the first `fm1_mc_start`
    in the file is that stub, which has no deadline and no watchdog to name, and the check read it instead of the
    real one. Cut it out first."""
    i = text.find("#ifdef FM1_MC_HOST")
    j = text.find("#endif                                  /* FM1_MC_HOST */", i)
    return text[:i] + text[j:] if 0 <= i < j else text


def check(text):
    text = target_arm(text)
    problems = []
    wait = body_of(text, "static inline int fm1_mc_wait(void){")
    start = body_of(text, "static int fm1_mc_start(void){")
    if not wait:
        problems.append("fm1_mc_wait is gone")
    else:
        if "FM1_MC_WAIT_TICKS" not in wait:
            problems.append("fm1_mc_wait lost the clock bound")
        if "--n" not in wait and not re.search(r"<\s*FM1_MC_WAIT_SPINS", wait):
            problems.append("fm1_mc_wait has no counted bound: a frozen TIMER4 hangs the audio ISR")
        if "fm1_mc_hold()" not in wait or "-1" not in wait:
            problems.append("fm1_mc_wait does not give up: it must hold core 1 and return -1")
        if "n = FM1_MC_WAIT_SPINS" not in wait:
            problems.append("fm1_mc_wait does not start its count")
    if not start:
        problems.append("fm1_mc_start is gone")
    else:
        if not re.search(r"24000u\s*\*\s*20u", start):
            problems.append("fm1_mc_start lost its 20 ms deadline")
        if "watchdog" not in start:
            problems.append("fm1_mc_start does not say what bounds it when the clock stops (the watchdog is armed "
                            "before it)")
    return problems


def main():
    text = SRC.read_text(encoding="utf-8")
    problems = check(text)

    # SELF-CHECK: these two defective samples must be rejected by the same checker
    no_count = text.replace("|| !--n)", ")")
    no_clock = text.replace("FM1_C1_T4() - t0 > FM1_MC_WAIT_TICKS", "0")
    for name, sample in (("a wait with no counted bound", no_count), ("a wait with no clock bound", no_clock)):
        if not check(sample):
            problems.append("the checker accepted a defective sample: %s" % name)

    # (FASE 2/3 2026-12-29) THE FAILED WAIT IS RECORDED TOO. Only the success path updated fm1_mc_max_ticks, so
    # MENU > ABOUT showed the longest job that came back and hid the longest one that never did.
    src = SRC.read_text(encoding="utf-8", errors="replace")
    fb = src[src.find("FM1_C1_T4() - t0 > FM1_MC_WAIT_TICKS || !--n"):]
    fb = fb[:fb.find("fm1_mc_hold();")]
    if "fm1_mc_max_ticks = w;" not in fb:
        problems.append("the failed wait is not recorded in fm1_mc_max_ticks")

    for p in problems:
        print("FAIL  " + p)
    print("multicore waits: %s" % ("both bounds in place" if not problems else "%d problems" % len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
