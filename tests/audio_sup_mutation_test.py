#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE STALL DETECTOR'S OWN MUTATION TEST (FASE 6/6 2026-12-26).

tests/audio_sup_test.c drives firmware/hal/fm1_audio_sup.h through every state and says the state machine answers
right. A test that passes says nothing until someone shows it can fail: this program breaks the header on purpose,
four ways, and requires tests/audio_sup_test.c to FAIL on each one. If a mutant survives, the test does not pin the
behaviour that mutant removes -- a green audio supervisor that would still be green with the detector disabled.

The mutants, each a defect a person could write:

  M1  the boot guard removed        (`if (!armed)` -> `if (0)`): the disarmed bring-up would reset the unit, the
                                    boot loop of v3.5.79.
  M2  the off window off by one     (`> OFF_TICKS` -> `>= OFF_TICKS`): a frozen stream reported one tick early.
  M3  the off stream never reported (`return ++s->off > ...` -> `return 0`): the family this phase adds.
  M4  a moved count ignored         (`halves != s->seen` -> `0`): every live stream would read as frozen.

Class: HOST (this machine's compiler). It proves the test is not vacuous; it does not prove anything about the unit.
Usage: tests/audio_sup_mutation_test.py [--compiler CC]
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "firmware" / "hal" / "fm1_audio_sup.h"
TEST = ROOT / "tests" / "audio_sup_test.c"

MUTANTS = [
    ("M1 the boot guard removed", "if (!armed) {", "if (0) {"),
    ("M2 the off window off by one", "return ++s->off > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;",
     "return ++s->off >= FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;"),
    ("M3 the off stream never reported",
     "return ++s->off > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;", "return 0;"),
    ("M4 a moved count ignored", "if (halves != s->seen) {", "if (0) {"),
]


def compiler():
    for arg in sys.argv[1:]:
        if arg.startswith("--compiler="):
            return arg.split("=", 1)[1]
    for cand in (os.environ.get("CC"), "cc", "clang", "gcc"):
        if not cand:
            continue
        try:
            subprocess.run([cand, "--version"], capture_output=True, check=True)
            return cand
        except (OSError, subprocess.CalledProcessError):
            continue
    return None


def build_and_run(cc, header_text, work):
    """compile the supervisor test against `header_text` and return its exit code"""
    inc = work / "inc"
    inc.mkdir(parents=True, exist_ok=True)
    (inc / HEADER.name).write_text(header_text, encoding="utf-8")
    exe = work / ("sup" + (".exe" if os.name == "nt" else ""))
    r = subprocess.run([cc, "-O1", "-w", "-I", str(inc), "-o", str(exe), str(TEST)],
                       capture_output=True, text=True)
    if r.returncode:
        return 1, "does not compile: " + (r.stderr.strip().splitlines() or [""])[-1]
    r = subprocess.run([str(exe)], capture_output=True, text=True)
    return r.returncode, (r.stdout.strip().splitlines() or [""])[-1]


def main():
    cc = compiler()
    if cc is None:
        print("audio supervisor mutation: BLOCKED -- no C compiler (set CC)")
        return 0
    src = HEADER.read_text(encoding="utf-8")
    bad = 0
    work = Path(tempfile.mkdtemp(prefix="supmut-"))
    try:
        # the control: the header as it is must pass, or every mutant "fails" for the wrong reason
        rc, last = build_and_run(cc, src, work)
        print("audio supervisor mutation: control (%s) rc=%d %s" % (cc, rc, last))
        if rc != 0:
            print("FAIL  the unmutated header does not pass its own test")
            return 1
        for name, old, new in MUTANTS:
            if old not in src:
                print("FAIL  %s: the text this mutant replaces is not in the header (the test is stale)" % name)
                bad += 1
                continue
            rc, last = build_and_run(cc, src.replace(old, new, 1), work)
            ok = rc != 0
            print("%s  %s -> rc=%d %s" % ("killed " if ok else "SURVIVED", name, rc, last))
            bad += not ok
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("audio supervisor mutation: %d mutant(s), %d survived" % (len(MUTANTS), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
