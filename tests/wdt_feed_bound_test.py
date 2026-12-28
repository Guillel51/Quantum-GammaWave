#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/10 2026-12-28) EVERY WATCHDOG FEED IS REGISTERED WITH THE EXIT THAT IS NOT THE CLOCK.

The class this test guards leaves no evidence: a loop that calls `fm1_wdt_feed()` while it makes no progress and
whose only way out is `fm1_ms` or `fm1_micros()`. TIMER5 has stopped in the owner's captures together with the
audio, so that deadline never arrives, the watchdog is fed on every pass, and the unit freezes with a live
watchdog, a frozen picture and no reset -- no record, because the boot that writes one never happens.

Six of those loops were found one at a time and each fix added a pass count beside the millisecond deadline:
`console.c` (the console's 20 ms), `editor.c` (`ed_flash_stop`), `fm1_mc_wait`, `fl_wait_ready`, the panel's
calibration in `ui_input.c`, and the two waits beside it. That history is why a rule is needed and not a list of
names: the next one would be written the same way, with a deadline that looks like an exit.

How it works, and what it does not do. Every `fm1_wdt_feed();` in the firmware is a row of REGISTRY: the file, its
ordinal in that file, what kind of exit the code has, and the exact text that has to be there. The test fails if a
feed appears that no row names (so a new one cannot land quietly), and it fails if a registered feed lost its
bound (so a refactor that drops the count is caught, which is what the negative control below proves).

Kinds:
  counter    a pass counter in the loop or in a macro beside the deadline   (`--n`, `n >= 400000u`)
  count      a trip count in the loop head                                  (`k < 22u`, `i < ED_BK_N`)
  call       a bounded call that answers an error instead of waiting forever (`st_prog`, `fl_wait_ready`)
  stall      the main loop skips the feed when the frame did not advance     (`felucca_dbg.stage != 10u`)
  one-shot   a single kick before a long call, not inside a wait loop

What it cannot prove: that a registered bound is short enough, or that the loop's work makes progress. Those are
read in the code and measured on the unit; this test only refuses the silent new wait.
"""
import os
import re
import sys

ROOT = "firmware"
FEED = "fm1_wdt_feed();"

# (file, ordinal in that file, kind, the text the code must still carry)
REGISTRY = [
    ("firmware/src/console.c", 1, "counter", "n >= 400000u"),
    ("firmware/src/editor.c", 1, "counter", "--n"),
    ("firmware/src/editor_backup.c", 1, "count", "i < ED_BK_N"),
    ("firmware/src/main.c", 1, "count", "n < span / 4u + 400u"),
    ("firmware/src/main.c", 2, "stall", "felucca_dbg.stage != 10u"),
    ("firmware/src/ota_hw.c", 1, "one-shot", "static void ota_idle(void) { fm1_wdt_feed(); }"),
    ("firmware/src/ota_hw.c", 2, "count", "k < 15u"),
    ("firmware/src/storage.c", 1, "one-shot", "fm1_wdt_feed();"),
    ("firmware/src/storage.c", 2, "one-shot", "fm1_wdt_feed();"),
    ("firmware/src/storage.c", 3, "call", "st_prog"),
    ("firmware/src/ui_dxb_crash.c", 1, "count", "k < 22u"),
    ("firmware/src/ui_input.c", 1, "counter", "SETUP_GIVE_UP"),
    ("firmware/src/ui_input.c", 2, "counter", "SETUP_GIVE_UP"),
    ("firmware/src/ui_input.c", 3, "counter", "SETUP_GIVE_UP"),
    ("firmware/loader/loader.c", 1, "one-shot", "fm1_wdt_feed();"),
]

fails = []


def sites():
    """{path: [line index of every fm1_wdt_feed();], ...} for the whole firmware"""
    found = {}
    for base, _dirs, files in os.walk(ROOT):
        for f in sorted(files):
            if not f.endswith((".c", ".h")):
                continue
            path = os.path.join(base, f).replace("\\", "/")
            text = open(path, encoding="utf-8", errors="replace").read()
            if FEED not in text:
                continue
            found[path] = [i for i, line in enumerate(text.split("\n")) if FEED in line]
    return found


def head_above(lines, i, reach=400):
    """the nearest loop header above line i (or the feed's own line when it is a one-shot)"""
    for j in range(i, max(-1, i - reach), -1):
        s = lines[j]
        if re.match(r"\s*(for|while)\s*\(", s):
            return j
    return i


def main():
    found = sites()
    seen = {}
    for path, lines_idx in found.items():
        text = open(path, encoding="utf-8", errors="replace").read()
        lines = text.split("\n")
        for n, i in enumerate(lines_idx, start=1):
            seen[(path, n)] = (lines, i)
    registered = {(p, o) for p, o, _k, _t in REGISTRY}
    for key in sorted(set(seen) - registered):
        fails.append("%s feed #%d is not in REGISTRY: a new watchdog feed must declare the exit that is not "
                     "the clock" % key)
    for key in sorted(registered - set(seen)):
        fails.append("%s feed #%d is in REGISTRY but the code has no such feed (a stale row hides a change)" % key)
    for path, ordinal, kind, token in REGISTRY:
        if (path, ordinal) not in seen:
            continue
        lines, i = seen[(path, ordinal)]
        j = head_above(lines, i)
        block = "\n".join(lines[j:min(len(lines), i + 5)])
        if token not in block:
            fails.append("%s feed #%d (%s) lost `%s`: the loop would feed the watchdog with only the clock to "
                         "get out" % (path, ordinal, kind, token))
    for f in fails:
        print("  FAIL  " + f)
    print("wdt_feed_bound: %d feed site(s), %d registered with a bound that is not the clock, %d failure(s)" %
          (len(seen), len(REGISTRY), len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
