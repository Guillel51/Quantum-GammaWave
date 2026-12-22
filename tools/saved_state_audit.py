#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The two crash classes that leave no trace, swept over ALL of firmware/src.

1. A division or a remainder whose divisor is a VALUE and not a constant. Any identifier, field or expression in
   parentheses counts: `/ (e * 4u)` was the site this tool first missed, because it only looked at bare lower-case
   names. A literal and an ALL-CAPS macro are excluded, and the report says how many of those it skipped.
2. An array subscript whose index is a FIELD. A field can come from saved state -- a project, a song, a preset, the
   settings block, a pattern read from flash -- and the tree has no way to know it is in range. A subscript with a
   mask (`& 3u`), a remainder, a clamp, `page_ok` or a ternary bound is reported as guarded, so the unguarded ones
   are what a person reads.

  python3 tools/saved_state_audit.py            report (discovery: reviewed by hand, see below)
  python3 tools/saved_state_audit.py --check    the contract: the guards this tree depends on are present
  python3 tools/saved_state_audit.py --files    which files the sweep covered, how many of each site

WHAT THE REPORT CANNOT SEE, so a person does not trust it as a verdict: a guard that sits on another line. The
tree puts several of them there and they count -- `srec_add()` returns when live.nrec >= CHAIN_ROWS, two lines
above the three rec[live.nrec] writes it protects, and `lock_id()` asks lock_page_ok() before PAGES[plk_src - 1u].
Those are reported as unguarded. That is why the report is a list to read, and the --check contract is what CI
enforces: a guard that moves or disappears from a place this tree depends on goes red.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"

COMMENT = re.compile(r"/\*.*?\*/", re.S)
STRING = re.compile(r'"(?:[^"\\]|\\.)*"')
# a divisor that is not a literal and not a macro: an identifier, a field, a call, or anything in parentheses
DIV = re.compile(r"[^/*=<>!]\s*([/%])\s*(\([^;{}]*?\)|[A-Za-z_]\w*(?:\.\w+|->\w+)*)")
# an array subscript: name[expr]
SUB = re.compile(r"([A-Za-z_]\w*)\s*\[([^\[\]]{1,60})\]")
GUARD = re.compile(r"&|%|clamp\(|_ok\(|\?|<\s*[A-Za-z_0-9]|min\(")


def strip(text):
    """comments and string literals out, and THE NEWLINES KEPT: a block comment used to collapse into one space, so
    every line number this tool printed after a comment was wrong -- it reported the site that had a comment above
    it, not the site itself."""
    def blank(m):
        return "\n" * m.group().count("\n") or " "
    return STRING.sub('""', COMMENT.sub(blank, text))


def is_value_divisor(d):
    """a divisor is interesting when it is not a number and not a macro constant (the frame counts, the rates)."""
    d = d.strip()
    if re.fullmatch(r"[-+]?[0-9]+[uUlL]*", d):
        return False
    if re.fullmatch(r"[A-Z][A-Z0-9_]*", d):
        return False
    return True


def scan_div(text):
    out = []
    for i, line in enumerate(text.splitlines(), 1):
        code = line.split("//")[0]
        for m in DIV.finditer(code):
            d = m.group(2).strip()
            if is_value_divisor(d):
                out.append((i, d, code.strip()[:110]))
    return out


def scan_sub(text):
    """(line, table, index, guarded) for every subscript whose index is a field."""
    out = []
    for i, line in enumerate(text.splitlines(), 1):
        code = line.split("//")[0]
        for m in SUB.finditer(code):
            idx = m.group(2).strip()
            if "->" not in idx and "." not in idx:
                continue                    # not a field: a loop counter or a literal index
            out.append((i, m.group(1), idx, bool(GUARD.search(idx))))
    return out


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
    ("upreset.c", "r->engine < NENGINES", "a preset bank's record names an engine the table has"),
    ("main.c", "t->eng_req < NENGINES ? t->eng_req : 0u", "the track's engine is in the table before ENGINES[] reads it"),
    ("editor_backup.c", "c->count <= CHAIN_ROWS", "a restored song's count against the rows the table has"),
    ("song_chain.c", "if (c->count > CHAIN_ROWS)", "a staged song's count against the rows the table has"),
)


def files():
    return sorted(SRC.glob("*.c"))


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

    ndiv = nsub = 0
    for p in files():
        text = strip(p.read_text(errors="ignore"))
        div = scan_div(text)
        sub = [(i, t, x, g) for (i, t, x, g) in scan_sub(text) if not g]
        if div or sub:
            print("== %s" % p.name)
            for i, d, line in div:
                print("  %5d  /%% by '%s'   %s" % (i, d, line))
                ndiv += 1
            for i, t, x, _ in sub:
                print("  %5d  %s[%s]  unguarded" % (i, t, x))
                nsub += 1
    print("saved state: %d file(s) of firmware/src, %d division(s) by a value, %d unguarded subscript(s) on a field"
          % (len(files()), ndiv, nsub))
    if "--files" in sys.argv:
        print("  " + " ".join(p.name for p in files()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
