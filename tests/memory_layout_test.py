#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 6/12 2026-12-29) THE MEMORY LAYOUT'S FACTS, LOCKED.

`docs/MEMORY_LAYOUT_REBALANCE.md` says which buffer lives in which window, how big each one is, and which pairs may
never share bytes because their lifetimes overlap. Those are the facts every later phase reasons about, and every
one of them has been broken at least once: a `project_store_t` that changed size, a staging buffer that became a
union without the exclusivity proof, a window that grew in `app.ld` while `tools/memmap.py` still said the old
number.

This checks them from what the tree already carries, without an ELF:

  1. `tests/xip_snapshot.json` (sizes from the last target build) still has `upf` at 3 728, `qg_scratch` at 9 680 in the shipped six-part
     build (8 144 in the five-part profile) and `dly_buf` at 128 KiB.
  2. `project.c` still asserts the image size, so it cannot move without a compile error, and the four project images
     are still the two hot ones in `.noinit` plus one cold image in `.bss` and one in `.pool`, reached only through
     `proj_slot_at()` (FASE 6/12).
  3. `app.ld` still has the ASSERTs that make a full window fail at link time instead of at run time (LOWBUF,
     NOINIT), and its LENGTHs still match `tools/memmap.py`.
  4. the document still names every window.

HOST check of the tree's own numbers: it says nothing about the unit.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
bad = []


def check(name, ok, why=""):
    if not ok:
        bad.append("%s%s" % (name, (": " + str(why)) if why else ""))
    return ok


def main():
    snap = json.loads((ROOT / "tests" / "xip_snapshot.json").read_text(encoding="utf-8"))["symbols"]
    size = lambda n: (snap.get(n) or {}).get("size")

    check("upf is one 3 728 B FM6 preset store", size("upf") == 3728, size("upf"))
    check("qg_scratch is the 9 680 B LOWBUF scratch of the six-part project", size("qg_scratch") == 9680, size("qg_scratch"))
    check("dly_buf is the 128 KiB delay line", size("dly_buf") == 131072, size("dly_buf"))

    proj = (ROOT / "firmware" / "src" / "project.c").read_text(encoding="utf-8", errors="replace")
    check("project.c freezes project_store_t at 3 840 B",
          re.search(r"_Static_assert\(sizeof\(project_store_t\) == 3840u", proj) is not None)
    check("the two hot project images live in .noinit",
          'proj_slot_hot[2] __attribute__((section(".noinit")))' in proj)
    check("the second cold project image lives in .noinit (FASE 11/13: .bss was the tightest window)",
          'proj_slot_cold2 __attribute__((aligned(4), section(".noinit")))' in proj)
    check("one cold project image lives in .pool", 'proj_slot_cold3 __attribute__((aligned(4), section(".pool")))' in proj)
    check("the four images are reached only through proj_slot_at()",
          '#define proj_slot_at(k) (proj_slot_base[(k) & 3u])' in proj)
    check("no bare proj_slot[ indexing is left", 'proj_slot[' not in proj)
    check("project.c freezes the decoded project at sizeof(project_t)",
          "sizeof(proj_scratch) == sizeof(project_t)" in proj)

    appld = (ROOT / "firmware" / "app.ld").read_text(encoding="utf-8", errors="replace")
    check("LOWBUF fails at link time, not at run time", "LOWBUF is full" in appld)
    check("NOINIT fails at link time, not at run time", "NOINIT is full" in appld)

    sys.path.insert(0, str(ROOT / "tools"))
    import memmap  # noqa: E402

    def ld_len(win):
        m = re.search(r"\b%s\s*\(rw?x?\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+),\s*LENGTH = (0x[0-9A-Fa-f]+)" % win, appld)
        return (int(m.group(1), 16), int(m.group(2), 16)) if m else (None, None)

    for win, want_len in (("XIP", memmap.APP_SLOT),
                          ("NOINIT", memmap.NOINIT_LEN),
                          ("LOWBUF", memmap.LOWBUF_HI - memmap.LOWBUF_LO)):
        _, got = ld_len(win)
        check("app.ld and memmap agree on the %s window" % win, got == want_len, "%s vs %s" % (got, want_len))

    doc = ROOT / "docs" / "MEMORY_LAYOUT_REBALANCE.md"
    text = doc.read_text(encoding="utf-8", errors="replace") if doc.is_file() else ""
    check("docs/MEMORY_LAYOUT_REBALANCE.md exists", bool(text))
    for win in ("XIP", "RAM", "POOL", "LOWBUF", "NOINIT", "RAMTEXT"):
        check("the document names the %s window" % win, win in text)

    for b in bad:
        print("FAIL  %s" % b)
    print("memory layout: %s" % ("FAIL (%d)" % len(bad) if bad else
                                 "ok (the four project images and their windows, the frozen sizes, the two window ASSERTs and the windows)"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
