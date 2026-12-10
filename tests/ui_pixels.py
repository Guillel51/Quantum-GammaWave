#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 5) The screens as a baseline, not as a lint.

tests/ui_render already draws every screen in every palette from the real drawing code and fails on the layout
lint and the alignment of the ink. What it never did was compare the PIXELS: a change to a glyph table, a
palette, a shade or a 1 px offset could pass the whole suite and only be seen by eye. This hashes every frame
the sweep writes and compares the list with the tracked one, so a pixel that moves fails the run.

  ui_pixels.py [PPM_DIR] [--update] [--check-set]

PPM_DIR defaults to build/ui_new/ppm; the list lives in tests/ui_pixels.txt (name + the first 16 hex of the
SHA-256, one per line, sorted). --update rewrites it -- do that only when the pixels were MEANT to change, and
say why in the commit.
"""
import hashlib
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIST = HERE / "ui_pixels.txt"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()[:16]


# (2026-12-10) THE SWEEP'S VERSION IS NOT THE TREE'S. tests/run_tests.sh compiles ui_render with this token instead
# of FELUCCA_VERSION, so a bump no longer rewrites the about and splash frames and the baseline does not need a
# re-record before every release. It keeps the shape and the length of a real version so the layout does not move.
SWEEP_VERSION = "v9.9.99"


def tree_version():
    """the version the firmware carries, from the one place that defines it (felucca.c FELUCCA_VERSION)."""
    src = (HERE.parent / "firmware" / "src" / "felucca.c").read_text(errors="ignore")
    m = re.search(r'#define\s+FELUCCA_VERSION\s+"(v[0-9][^"]*)"', src)
    return m.group(1) if m else None


def read_list():
    """{frame: hash}, and the version the baseline was recorded with (its first line '# vX.Y.Z')."""
    if not LIST.exists():
        return {}, None
    out, stamp = {}, None
    for line in LIST.read_text().splitlines():
        if not line.strip():
            continue
        if line.startswith("#"):
            stamp = line[1:].strip()
            continue
        name, h = line.split()
        out[name] = h
    return out, stamp


def check_set(ppm):
    """Is every listed frame still drawn? (2026-12-06) The CI re-base guard asked this in shell and could only
    answer NO: the list stores `NAME.ppm` and the guard stripped `.ppm` from `ls`, so it compared two different
    strings -- 6126 frames against 6127 listed (the `# vX.Y.Z` line counted as a frame) and 6127 missing, on a
    sweep that had drawn every frame. The same parser that reads the list answers here, by name, comment lines
    ignored. New frames are the sweep doing more, not less; a MISSING frame is a sweep that stopped."""
    old, _stamp = read_list()
    now = {f.name for f in ppm.glob("*.ppm")}
    gone = sorted(n for n in old if n not in now)
    new = sorted(n for n in now if n not in old)
    print("ui pixels: %d frames drawn, %d listed, %d listed frame(s) missing, %d new"
          % (len(now), len(old), len(gone), len(new)))
    for n in gone[:10]:
        print("ui pixels: %s is listed and not drawn" % n)
    if gone:
        print("ui pixels: the sweep did not finish; the list is left alone (dispatch with pixels=reset only "
              "if the frame set itself changed)")
        return 1
    return 0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    update = "--update" in sys.argv
    ppm = Path(args[0] if args else "build/ui_new/ppm")
    files = sorted(ppm.glob("*.ppm"))
    if not files:
        print("ui pixels: no frames in %s -- run tests/ui_render first" % ppm)
        return 2
    if "--check-set" in sys.argv:
        return check_set(ppm)
    now = {f.name: digest(f) for f in files}
    if update:
        # (2026-12-04) newline="\n": Python's text mode rewrites \n to CRLF on Windows, and a
        # golden written that way is a different file from the one git stores (text=auto eol=lf).
        # (2026-12-06) THE BASELINE CARRIES THE VERSION IT WAS RECORDED WITH. The about and splash frames PRINT
        # the version, so every bump moves them: v3.3.6 bumped and the baseline stayed at v3.3.5, and the host
        # suite failed listing 63 frames whose pixels nobody had touched. The stamp names the version instead, and
        # the comparison below refuses a baseline recorded for another one.
        ver = SWEEP_VERSION
        LIST.write_text("# %s\n" % (ver or "unknown")
                        + "".join("%s %s\n" % (n, now[n]) for n in sorted(now)), newline="\n")
        print("ui pixels: %d frames recorded in %s" % (len(now), LIST.name))
        return 0
    old, stamp = read_list()
    if not old:
        print("ui pixels: %s is missing -- run this with --update once" % LIST.name)
        return 2
    changed = sorted(n for n in now if n in old and old[n] != now[n])
    gone = sorted(n for n in old if n not in now)
    new = sorted(n for n in now if n not in old)
    ver = SWEEP_VERSION
    if ver and stamp and stamp != ver:
        print("ui pixels: the baseline was recorded with %s and the sweep compiles %s -- the about and splash "
              "frames print the version, so they move with the sweep's token; run 'ui_pixels.py --update' in the "
              "same commit as the change to it" % (stamp, ver))
        return 1
    if not (changed or gone or new):
        print("ui pixels: %d frames identical to the baseline" % len(now))
        return 0
    for n in changed[:20]:
        print("ui pixels: %s changed" % n)
    for n in gone[:10]:
        print("ui pixels: %s is gone" % n)
    for n in new[:10]:
        print("ui pixels: %s is new" % n)
    print("ui pixels: %d changed, %d gone, %d new -- if the pixels were meant to change, "
          "run 'ui_pixels.py --update' and say why in the commit" % (len(changed), len(gone), len(new)))
    return 1


if __name__ == "__main__":
    sys.exit(main())
