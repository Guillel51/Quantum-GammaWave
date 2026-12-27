#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The MIDI backend is `MidoBackend`, and every tool that builds one uses that name (FASE 6/7 2026-12-27).

What it catches: `tools/fm1_backup.py` (the read-only two-pass backup) and `tools/fm1_restore.py` (the recovery
path) called `fm1_install.MidiBackend()`, a name the module never had. Both raised AttributeError before touching
the port, so on this tree the unit could not be backed up nor restored -- the two steps Phase 6 needs before any
physical test. The class stayed `MidoBackend` all along; the callers were wrong.

This test holds the fact the source owns: the class exists under one name, no tool spells the other, and the two
paths that open a backend during a physical procedure are on the right one.
"""
import re
import sys

BAD = []
tools = ["tools/fm1_backup.py", "tools/fm1_restore.py", "tools/fm1_archive.py", "tools/fm1_install.py",
         "tools/fm1_preflight.py"]
for path in tools:
    src = open(path, encoding="utf-8", errors="replace").read()
    for m in re.finditer(r"\bI?\.?(MidiBackend)\b", src):
        BAD.append("%s: still names MidiBackend (the class is MidoBackend)" % path)

sys.path.insert(0, "tools")
import fm1_install as I    # noqa: E402

if not hasattr(I, "MidoBackend"):
    BAD.append("fm1_install has no MidoBackend")
for path in ("tools/fm1_backup.py", "tools/fm1_restore.py"):
    if "MidoBackend()" not in open(path, encoding="utf-8").read():
        BAD.append("%s: does not build a MidoBackend" % path)

for b in BAD:
    print("FAIL " + b)
print("backend name: %d tool(s) checked, %d problem(s)" % (len(tools), len(BAD)))
sys.exit(1 if BAD else 0)
