#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Losing core 1 has to be recoverable, and the recovery has to stay in main context.

`fm1_mc_wait()` gives core 1 up after 8 ms (or a bad read, or a fault) and nothing in the tree used to start it
again: one slow block -- an autosave, a flash window, a preset that reloads a bank -- moved every part, the buses
and the UI onto core 0 for the rest of the session, and the watchdog could not see it because the main loop kept
feeding it (docs/CRASH_90MIN_ROOT_CAUSE.md, section 2).

The way back is inside `fx_rev_service()`, which the main loop calls on every pass. This test keeps its properties:

  1. it only runs while the core is held AND a loss was recorded (`fm1_mc_on == 0 && fm1_mc_lost`);
  2. 3 s of TIMER4 between attempts (72 000 000 ticks, far under the 179 s wrap), unsigned;
  3. the loss flag is cleared only when `fm1_mc_start()` answered 1;
  4. it reads `fm1_ticks()`, not core.h's `static fm1_ms` (one copy per translation unit, never moved by main.c);
  5. it is inside the dual-core guard: a one-core build and a host touch no register;
  6. it never runs from the audio ISR: audio.c does not start core 1, and no other unit calls into the revive.

  python3 tests/mc_revive_test.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BAD = 0
GUARD = "#if FELUCCA_DUAL_CORE && !defined(FM1_MC_HOST)"


def say(ok, what, extra=""):
    global BAD
    print("%-76s %s %s" % (what, "ok" if ok else "FAIL", extra))
    if not ok:
        BAD += 1


def code(path):
    text = (ROOT / path).read_text(errors="ignore")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def main():
    fx = code("firmware/src/fx.c")
    main_c = code("firmware/src/main.c")

    i = fx.find("void fx_rev_service(void)")
    say(i >= 0, "fx.c defines fx_rev_service(void), where the revive runs")
    if i < 0:
        print("mc revive: FAILED")
        return 1
    body = fx[i:i + 1400]

    say("fm1_mc_on" in body and "fm1_mc_lost" in body,
        "it only runs while the core is held and a loss was recorded")
    say("mc_retry_t" in body and "24000000u * 3u" in body,
        "3 s of TIMER4 between attempts (72 000 000 ticks, far under the 179 s wrap)")
    say("fm1_ticks()" in body and "fm1_ms" not in body,
        "it reads TIMER4 itself, not core.h's static fm1_ms (a copy per unit that never moves)")
    say(re.search(r"if\s*\(\s*fm1_mc_start\(\)\s*\)\s*\n?\s*fm1_mc_lost\s*=\s*0", body) is not None,
        "it clears the loss flag only when the start answered 1")
    say(GUARD in body and "fm1_mc_start()" in body.split(GUARD)[1],
        "the whole revive is inside the dual-core guard (one core or a host: nothing to revive)")
    say(len([ln for ln in fx.split("\n") if "fm1_mc_start()" in ln]) == 2,
        "the start is tried in one place (the revive) plus fx's own service")
    say("fx_rev_service()" in main_c, "the main loop calls fx_rev_service() every pass")
    # main.c starts it once, on the boot path (line ~580); the revive is not a second one there
    say(main_c.count("fm1_mc_start(") == 1,
        "main.c starts it once, at boot: the revive adds no call in core + unattributed", str(main_c.count("fm1_mc_start(")))
    say("fm1_mc_start(" not in code("firmware/src/audio.c"),
        "audio.c never starts core 1 (a 20 ms wait inside a block)")

    print("mc revive: %s" % ("FAILED" if BAD else "all passed"))
    return 1 if BAD else 0


if __name__ == "__main__":
    sys.exit(main())
