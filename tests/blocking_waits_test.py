#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Huelgton Instruments
"""THE CALIBRATION WAITS HAVE A BOUND THAT IS NOT THE CLOCK.

(FASE 2/2 2026-12-26) `panel_setup` (ui_input.c) waits for a button or a knob with the watchdog being fed. Its exit
was `fm1_ms` (TIMER5) and a piano key, which TIMER5 scans: with the timer stopped, neither moves and the wait feeds
the watchdog forever -- a frozen unit with no reset. That is the shape fixed in fm1_mc_wait (§19.1) and fl_wait_ready
(§19). The wait now carries a counted bound too (`spins`), armed where its deadline is armed.

Static check over the source, class: host. The checker is proved against three defective samples: no counted bound,
a bound that is not armed again for the knob loop, and the timer-only form this replaces.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src" / "ui_input.c"


def body(text):
    i = text.find("static void panel_setup(void)")
    j = text.find("\n}\n", i)
    return text[i:j if j > 0 else i + 6000]


def check(text):
    bad = []
    b = body(text)
    macro_i = text.find("#define SETUP_GIVE_UP()")
    macro = text[macro_i:text.find("\n", macro_i)] if macro_i >= 0 else ""
    if "--spins" not in macro:
        bad.append("SETUP_GIVE_UP has no counted bound: a stopped TIMER5 freezes the unit and it keeps feeding the watchdog")
    if "fm1_ms - t0 > SETUP_IDLE_MS" not in macro:
        bad.append("SETUP_GIVE_UP lost the 30 s deadline a healthy clock ends")
    if "fm1_in.notes" not in macro:
        bad.append("SETUP_GIVE_UP lost the piano key that cancels at any time")
    if "spins = SETUP_SPINS" not in b:
        bad.append("the count is not armed in panel_setup")
    if b.count("SETUP_ARM();") != 2:
        bad.append("SETUP_ARM() must re-arm once for the button loop and once for the knob loop (found %d)" % b.count("SETUP_ARM();"))
    if "t0 = fm1_ms;" in b:
        bad.append("a wait still arms only the clock")
    if b.count("SETUP_GIVE_UP()") != 3:
        bad.append("expected the three waits to ask SETUP_GIVE_UP() (found %d)" % b.count("SETUP_GIVE_UP()"))
    return bad


def main():
    text = SRC.read_text(errors="ignore")
    bad = check(text)
    if bad:
        for m in bad:
            print("FAIL  " + m)
        print("calibration waits: %d problems" % len(bad))
        return 1
    # negative samples: the checker must see each defect
    samples = {
        "the timer-only wait this replaced": text.replace(
            "#define SETUP_GIVE_UP() (fm1_ms - t0 > SETUP_IDLE_MS || fm1_in.notes != 0u || !--spins)",
            "#define SETUP_GIVE_UP() (fm1_ms - t0 > SETUP_IDLE_MS || fm1_in.notes != 0u)"),
        "a count that is never re-armed": text.replace("        SETUP_ARM();\n", "", 1),
        "a wait that arms only the clock": text.replace("SETUP_ARM();", "t0 = fm1_ms;", 1),
    }
    for name, sample in samples.items():
        if sample == text:
            print("FAIL  the sample \"%s\" did not change the text" % name)
            return 1
        if not check(sample):
            print("FAIL  the checker accepts the defective sample \"%s\"" % name)
            return 1
    print("calibration waits: both bounds in place, and three defective samples are rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
