#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Six parts stay an experiment: the image that ships has five.

    python3 tests/six_parts_quarantine_test.py

(FASE 1/6 2026-12-28) THE SIX-PART WORK IS KEPT AND IT IS KEPT OUT OF THE SHIPPED IMAGE. The experiment reached the
linker and stopped on `region 'XIP' overflowed by 1574 bytes` (docs/FASE3_8_MULTICORE_SEIS_PISTAS.md), so six parts
are not a configuration anybody distributes. That is a decision held by code and by a number, and this test holds the
code half of it so a later edit cannot make six the default by accident:

  1. firmware/src/core.h still lets `-DNPART` override the count and still defaults to 5;
  2. tools/build.py passes no part count unless FELUCCA_NPART says so, and refuses anything but 5 or 6;
  3. the build scripts that ship (build.sh) pass no part count of their own;
  4. every six-part-only branch in the firmware is behind `NPART > 5` / `NPART >= 6`, so the five-part image does
     not pay for it.

A source test, not a render: it says what the tree promises, and the target build says what it costs.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OK = 0


def check(what, cond, note=""):
    global OK
    print(f"{'ok  ' if cond else 'FAIL'}  {what}{'' if cond else '  <- ' + note}")
    if not cond:
        OK = 1


def main():
    core = (ROOT / "firmware/src/core.h").read_text()
    build = (ROOT / "tools/build.py").read_text()
    buildsh = (ROOT / "build.sh").read_text()

    # 1. the default is five, and an override is possible
    m = re.search(r"#ifndef NPART\s*\n#define NPART (\d+)", core)
    check("core.h: NPART is overridable and defaults to 5", bool(m) and m.group(1) == "5",
          f"found {m.group(0)!r}" if m else "no '#ifndef NPART / #define NPART' pair")

    # 2. the build passes it only when asked, and only 5 or 6
    check("build.py: FELUCCA_NPART drives -DNPART", "FELUCCA_NPART" in build and "-DNPART={v}" in build)
    check("build.py: only 5 and 6 are accepted", re.search(r'v in \("5", "6"\)', build) is not None)
    check("build.py: no unconditional -DNPART", not re.search(r'flags\.append\("-DNPART=\d+"\)', build),
          "an unconditional count would make six (or five) impossible to change")

    # 3. the shipping script says nothing about parts
    check("build.sh: passes no part count", "NPART" not in buildsh)

    # 4. the six-part-only code is behind a preprocessor guard
    for rel, pat in (("firmware/src/storage.c", r"#if NPART > 5"),
                     ("firmware/src/ui_graph.c", r"#if NPART >= 6")):
        src = (ROOT / rel).read_text()
        check(f"{rel}: its six-part branch is guarded", pat in src, f"no {pat!r}")
    # the scratch size is the one the five-part image must not pay for
    st = (ROOT / "firmware/src/storage.c").read_text()
    check("storage.c: five parts keep QG_SCRATCH_BYTES 8144 (+2 B of G_COLOR, FASE 10/12)",
          re.search(r"#else\s*\n#define QG_SCRATCH_BYTES 8144u", st) is not None)

    print("six parts: quarantined" if not OK else "six parts: THE SHIPPED CONFIGURATION MOVED")
    return OK


if __name__ == "__main__":
    sys.exit(main())
