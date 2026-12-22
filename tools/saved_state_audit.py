#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The two crash classes that leave no trace, on the paths that read SAVED state.

Saved state is data this firmware did not compute: a project, a song, a preset, the settings block, a stored pattern.
Each field of it is used as an index somewhere and as a divisor somewhere. When the limit is missing, the fault is a
read past the end of a table or a divide by zero, and neither has a red screen to explain it: the address belongs to
whatever followed the table.

This tool has two halves:

  python3 tools/saved_state_audit.py            report: every division or remainder in a loader whose divisor is a
                                               VALUE (a literal is safe, a macro is checked by hand)
  python3 tools/saved_state_audit.py --check    the contract: every guard this tree depends on is present, with the
                                               line that says what it protects. Removing one is red.

The report is a discovery aid and it is expected to be short and reviewed by hand: a division whose divisor was
proven non-zero two lines above is not a finding. What CI enforces is the contract, because a guard that disappears
in a refactor is the way this class comes back.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"

# the files that take a saved value and use it
LOADERS = ("project.c", "storage.c", "settings_persist.c", "upreset.c", "song_load.c", "song_main.c",
           "song_play.c", "song_chain.c", "ota.c", "ota_hw.c", "editor_backup.c", "gen_reel.c", "panel.c")

# a divisor that is a value, not a literal: lower case identifiers only (the frame counts and sample rates are
# macros in upper case and are reviewed once, by hand)
DIV = re.compile(r"[^/*]\s*[/%]\s*([a-z_][a-z0-9_]*)")
COMMENT = re.compile(r"/\*.*?\*/", re.S)

# (file, the line that must be there, what it protects). One guard per saved field that reaches a table or a
# division. Added with the change that found it, never without the measurement.
CONTRACTS = (
    ("ui.c", "i < NPAGES ? i : 0u", "a page index (ui.page, ui.fam_last[]) indexes the 92-page table"),
    ("song_play.c", "sec_stage.row < chain.config.count ?", "the staged song row indexes chain.config.row[]"),
    ("project.c", "q->t[t].engine >= NENGINES", "a saved track engine indexes the engine table"),
    ("project.c", "if (!e || k >= trk_live)", "the mutation divisor e comes from two saved step counts"),
    ("song_main.c", "if (!bar || !proj_import(", "the bar divisor of a section's length"),
    ("panel.c", "settings.palette >= NPALETTES", "the saved palette index indexes the palette table"),
    ("panel.c", "settings.magic != SETTINGS_MAGIC", "a settings block that is not one is not used"),
    ("gfx.c", "i %= NPALETTES;", "palette_set takes any number and keeps it inside the table"),
    ("upreset.c", "if (k >= UP_SLOTS)", "a saved preset slot indexes the preset banks"),
)


def strip_comments(text):
    return COMMENT.sub(" ", text)


def scan(path):
    """(line, divisor, line text) for every division whose divisor is a value."""
    out = []
    for i, line in enumerate(strip_comments(path.read_text(errors="ignore")).splitlines(), 1):
        code = line.split("//")[0]
        for m in DIV.finditer(code):
            if m.group(1) not in ("sizeof", "u", "U"):
                out.append((i, m.group(1), line.strip()[:110]))
    return out


def main():
    if "--check" in sys.argv:
        bad = 0
        for name, needle, why in CONTRACTS:
            p = SRC / name
            if not p.exists() or needle not in p.read_text(errors="ignore"):
                print("saved state: %s: lost %r -- %s" % (name, needle, why))
                bad += 1
        print("saved state: %s" % ("ok (%d guard(s))" % len(CONTRACTS) if not bad else "FAIL (%d)" % bad))
        return 1 if bad else 0

    n = 0
    for name in LOADERS:
        p = SRC / name
        if not p.exists():
            continue
        hits = scan(p)
        if hits:
            print("== %s" % name)
            for i, d, line in hits:
                print("  %d  by '%s'  %s" % (i, d, line))
                n += 1
    print("saved state: %d division(s) by a value in the loaders, each one reviewed by hand" % n)
    return 0


if __name__ == "__main__":
    sys.exit(main())
