#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1 2026-12-23) THE SECOND PAGE OF THE FAULT REPORT CANNOT LOSE A ROW AGAIN.

Page 2 was cut on 2026-12-13 because `graph (the pages)` had 80 B, and it came back on 2026-12-22 with the branch
trace only: the breadcrumbs and the uptime were left out for 158 B. Nothing failed while they were missing --
the page drew fine, it just could not answer "what was the unit doing" or "how long had it been running", which
are the two questions a photo is taken for.

This test reads the source, so it runs anywhere, and it holds three things:

  1. page 2 draws the four branch-trace words, the four breadcrumbs and the uptime with PSR;
  2. the breadcrumbs are read from the SAME ring the console prints (`dbg_evt_ring` / `dbg_evt_past` through
     `core.h`'s reader), not from a second copy that could disagree with the log;
  3. a hold follows page 2 before the reset, so the page is on the panel long enough to photograph -- a page
     drawn and reset in the same instant is invisible.

  4. the page is DRAWN and measured, not only read: `ui_render --crash2` draws it with a whole record, an empty
     one and a partial one and runs the layout lint over each (every row inside the panel, none on top of another),
     and tests/run_tests.sh runs it. This file checks that the step is still wired.

The drawing half is host x86-64 against the stubbed panel: it proves the geometry this source draws, not what an
FM-1's panel shows.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CRASH = ROOT / "firmware" / "src" / "ui_dxb_crash.c"
MAIN = ROOT / "firmware" / "src" / "main.c"
SUITE = ROOT / "tests" / "run_tests.sh"
RENDER = ROOT / "tests" / "ui_render.c"


def body(text, name):
    """the text of one C function, from its signature to the closing brace at column 0"""
    m = re.search(rf"\n(?:static |__attribute__\(\(noinline\)\) )[^\n]*\b{name}\([^\n]*\)\n\{{", text)
    if not m:
        return ""
    start = m.start()
    end = text.find("\n}\n", m.end())
    return text[start:end + 3] if end > 0 else ""


def main():
    src = CRASH.read_text(errors="ignore")
    p2 = body(src, "crash_page2")
    show = body(src, "crash_show")
    if not p2 or not show:
        print("crash page2: crash_page2()/crash_show() not found in ui_dxb_crash.c")
        return 1
    bad = []
    if "c->etm[i]" not in p2:
        bad.append("page 2 no longer draws the branch trace (c->etm[i])")
    # the row is built out of line (cr_evt_line) so its reader is not charged to another module's window
    if "cr_evt_line(" not in p2:
        bad.append("page 2 no longer draws the breadcrumb row (cr_evt_line)")
    evt = body(src, "cr_evt_line")
    if not evt:
        bad.append("ui_dxb_crash.c no longer builds the breadcrumb row (cr_evt_line)")
    elif "cr_evt_short" not in evt:
        bad.append("the breadcrumb row no longer names the codes through cr_evt_short")
    # the ring is chosen at the call: it must be the console's own (live, else .noinit's copy)
    if "dbg_evt_ring" not in p2 or "dbg_evt_past" not in p2:
        bad.append("page 2 no longer reads the console's own ring (dbg_evt_ring/dbg_evt_past)")
    if "c->uptime_ms" not in p2:
        bad.append("page 2 no longer prints the uptime")
    if "crash_page2(c)" not in show:
        bad.append("crash_show() no longer draws page 2")
    # the reset follows crash_show() in main.c: there must be a hold between the page and it
    m = MAIN.read_text(errors="ignore")
    after = m[m.find("crash_show(c);"):] if "crash_show(c);" in m else ""
    # a comment sits between the two calls in main.c: the hold is the next statement, not the next line
    if not after or not re.search(r"crash_hold\(\s*\d", after[:400]):
        bad.append("no crash_hold() after crash_show(): page 2 would be reset before it can be photographed")
    # 4. the page is drawn by the harness, with the three records, and the suite runs that step
    r = RENDER.read_text(errors="ignore")
    if "crash2_main" not in r or "--crash2" not in r:
        bad.append("ui_render.c no longer draws page 2 (crash2_main / --crash2)")
    elif "crash_page2(&rec)" not in r:
        bad.append("the crash2 mode no longer calls crash_page2()")
    elif not all(n in r for n in ("crash2/full", "crash2/empty", "crash2/partial")):
        bad.append("the crash2 mode no longer draws the whole, the empty and the partial record")
    if "--crash2" not in SUITE.read_text(errors="ignore"):
        bad.append("run_tests.sh no longer runs `ui_render --crash2`: the page would go undrawn again")
    for b in bad:
        print("crash page2: FAIL " + b)
    if bad:
        return 1
    print("crash page2: trace, breadcrumbs (the console's own ring) and uptime in one row, a hold, and a drawn "
          "pass over a whole, an empty and a partial record")
    return 0


if __name__ == "__main__":
    sys.exit(main())
