#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The UI knob handlers stay noinline, because their frames were one frame (FASE 3/7 2026-12-27).

`tools/stack_worst.py` read the AC791N disassembly of v3.5.100 and measured `edit_param`'s frame at 3 608 B:
26 % of core 0's 14 080 B user stack. Nothing in that function has a buffer; the frame was the compiler merging
the locals of every `static` handler it inlines -- `tracks_edit`, `step_edit`, `dx_knob`, `fop_knob`,
`preset_step` -- into the caller's own frame. Marking them `noinline` splits the sum into a maximum.

This test keeps the split. It cannot measure the frame (that needs the target build and its disassembly), so it
holds the one fact the source owns: those five are noinline, and the reason is written next to them. If someone
removes the attribute for code size, this fails and says what it costs: the stack figure in
docs/FASE2_P0_BLOQUEOS_2026-12-27.md and the measurement in docs/FASE3_RESOURCE_RECLAIM_AND_P0_FIXES.md.
"""
import re
import sys

# (FASE 3/7 2026-12-27) THREE, NOT FIVE. `dx_knob` and `fop_knob` live in ui_dx.c / ui_fm6op.c, which budget.py
# charges to `graph (the pages)`: outlined they put that module 868 B over its cap (117 888 of 117 020, measured
# on run 52136376311) while `ui (the rest)` gave back 600. The cap is a ceiling, so those two are back inlined and
# the split stays where it is free: ui_input.c's two handlers and preset_step in ui.c.
WANT = [
    ("firmware/src/ui_input.c", "tracks_edit"),
    ("firmware/src/ui_input.c", "step_edit"),
    ("firmware/src/ui.c", "preset_step"),
]

bad, ok = [], 0
for path, name in WANT:
    src = open(path, encoding="utf-8", errors="replace").read()
    m = re.search(r"^static\s+(?:__attribute__\(\(noinline\)\)\s+|void\s+__attribute__\(\(noinline\)\)\s+)?[\w \*]*\b%s\s*\(" % re.escape(name),
                  src, re.M)
    if not m:
        bad.append("%s: %s is not a definition this test can read" % (path, name))
        continue
    line = m.group(0)
    if "noinline" not in line:
        bad.append("%s: %s lost its noinline (the frame of edit_param grows again)" % (path, name))
    else:
        ok += 1
    if "noinline" in line and not ("FASE 3/7" in src and "stack" in src):
        bad.append("%s: %s is noinline with no note saying why" % (path, name))

for b in bad:
    print("FAIL " + b)
print("stack frames: %d/%d handlers noinline%s" % (ok, len(WANT), "" if not bad else ", %d FAIL" % len(bad)))
sys.exit(1 if bad else 0)
