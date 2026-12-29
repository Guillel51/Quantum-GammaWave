#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Losing core 1 has to be recoverable, and the recovery has to stay in the main loop.

`fm1_mc_wait()` gives core 1 up after 8 ms (or a bad read, or a fault) and nothing in the tree used to start it
again: one slow block -- an autosave, a flash window, a preset that reloads a bank -- moved every part, the buses
and the UI onto core 0 for the rest of the session, and the watchdog could not see it because the main loop kept
feeding it (docs/CRASH_90MIN_ROOT_CAUSE.md, section 2).

The way back is `fm1_mc_revive()` (fx.c), called once per pass from the main loop (main.c). It must keep four
properties, and this test is what keeps them:

  1. it is only tried while the core is held AND a loss was recorded (`fm1_mc_on == 0 && fm1_mc_lost`);
  2. it is paced (a 3 s unsigned difference), so a dead second core costs one attempt every 3 s, not a spin;
  3. it clears the loss flag only when `fm1_mc_start()` answered 1;
  4. it is not in the audio path: main.c calls it, the ISR does not (fm1_mc_start waits up to 20 ms).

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

    m = re.search(r"void fm1_mc_revive\(uint32_t ms\)\s*\{(.*?)\n\}", fx, re.S)
    say(m is not None, "fx.c defines fm1_mc_revive(uint32_t ms)")
    if not m:
        print("mc revive: FAILED")
        return 1
    body = m.group(1)

    say("fm1_mc_on" in body and "fm1_mc_lost" in body,
        "it only runs while the core is held and a loss was recorded")
    say(re.search(r"ms\s*-\s*mc_retry_ms\s*<\s*3000u", body) is not None,
        "it is paced by a 3 s unsigned difference (no spin, no wrap trap)")
    say(re.search(r"if\s*\(\s*fm1_mc_start\(\)\s*\)\s*\n?\s*fm1_mc_lost\s*=\s*0", body) is not None,
        "it clears the loss flag only when the start answered 1")
    say("#if FELUCCA_DUAL_CORE" in fx and "void fm1_mc_revive(uint32_t ms) { (void)ms; }" in fx,
        "a one-core build and a host get a stub, and no register is touched there")

    calls = [i for i, line in enumerate(main_c.split("\n")) if "fm1_mc_revive(" in line]
    say(len(calls) == 1, "the main loop calls it exactly once", str(len(calls)))

    # 4. it must not be reachable from the audio ISR: the only callers are main.c's loop line
    others = []
    for p in sorted((ROOT / "firmware/src").glob("*.c")):
        if p.name in ("main.c", "fx.c"):
            continue
        if "fm1_mc_revive" in code(p.relative_to(ROOT).as_posix()):
            others.append(p.name)
    say(not others, "no other translation unit calls it (never from the audio ISR)", str(others))

    # and the ISR path itself does not start the second core
    isr = code("firmware/src/audio.c")
    say("fm1_mc_start(" not in isr, "audio.c never starts core 1 itself (20 ms wait inside a block)")

    print("mc revive: %s" % ("FAILED" if BAD else "all passed"))
    return 1 if BAD else 0


if __name__ == "__main__":
    sys.exit(main())
