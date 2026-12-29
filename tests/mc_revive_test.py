#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Losing core 1 has to be recoverable, and the recovery has to stay in main context.

`fm1_mc_wait()` gives core 1 up after 8 ms (or a bad read, or a fault) and nothing in the tree used to start it
again: one slow block -- an autosave, a flash window, a preset that reloads a bank -- moved every part, the buses
and the UI onto core 0 for the rest of the session, and the watchdog could not see it because the main loop kept
feeding it (docs/CRASH_90MIN_ROOT_CAUSE.md, section 2).

The way back is `fm1_mc_revive()` (fx.c), called every pass from `fx_rev_service()`, which the main loop calls.
It must keep these properties, and this test is what keeps them:

  1. it is only tried while the core is held AND a loss was recorded (`fm1_mc_on == 0 && fm1_mc_lost`);
  2. it is paced on TIMER4 with a 3 s unsigned difference, so a dead second core costs one attempt every 3 s;
  3. it clears the loss flag only when `fm1_mc_start()` answered 1;
  4. it never runs in the audio ISR: fm1_mc_start waits up to 20 ms, which no block can afford;
  5. a one-core build and a host get a stub that touches no register;
  6. it is paced on a counter this file reads itself (`fm1_ticks()`), not on main.c's `static fm1_ms` copy: core.h
     declares that one `static`, so every translation unit has its own and fx.c would read 0 for ever.

  python3 tests/mc_revive_test.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BAD = 0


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

    m = re.search(r"void fm1_mc_revive\(void\)\s*\{(.*?)\n\}", fx, re.S)
    say(m is not None, "fx.c defines fm1_mc_revive(void)")
    if not m:
        print("mc revive: FAILED")
        return 1
    body = m.group(1)

    say("fm1_mc_on" in body and "fm1_mc_lost" in body,
        "it only runs while the core is held and a loss was recorded")
    say(re.search(r"t\s*-\s*mc_retry_t\s*<", body) is not None and "24u" in body and "3000u" in body,
        "it is paced by a 3 s unsigned difference on TIMER4 (no spin, no wrap trap)")
    say("fm1_ticks()" in body and "fm1_ms" not in body,
        "it reads TIMER4 itself, not core.h's static fm1_ms (a copy per unit that never moves)")
    say(re.search(r"if\s*\(\s*fm1_mc_start\(\)\s*\)\s*\n?\s*fm1_mc_lost\s*=\s*0", body) is not None,
        "it clears the loss flag only when the start answered 1")
    say("#if FELUCCA_DUAL_CORE" in fx and "void fm1_mc_revive(void) { }" in fx,
        "a one-core build and a host get a stub, and no register is touched there")

    calls = [ln for ln in fx.split("\n") if "fm1_mc_revive();" in ln]
    say(len(calls) == 1, "it is called exactly once, from fx_rev_service", str(len(calls)))
    say("fx_rev_service()" in main_c, "and the main loop calls fx_rev_service() every pass")
    say("fm1_mc_revive" not in main_c, "main.c does not call it (core + unattributed has 26 B)")

    others = []
    for p in sorted((ROOT / "firmware/src").glob("*.c")):
        if p.name == "fx.c":
            continue
        if "fm1_mc_revive" in code(p.relative_to(ROOT).as_posix()):
            others.append(p.name)
    say(not others, "no other translation unit calls it (never from the audio ISR)", str(others))
    say("fm1_mc_start(" not in code("firmware/src/audio.c"),
        "audio.c never starts core 1 itself (20 ms wait inside a block)")

    print("mc revive: %s" % ("FAILED" if BAD else "all passed"))
    return 1 if BAD else 0


if __name__ == "__main__":
    sys.exit(main())
