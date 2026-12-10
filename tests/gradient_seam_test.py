#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE SEAM BETWEEN A RAMP AND THE PAGE'S GROUND, MEASURED IN PIXELS.

The owner reported it: "se ve un salto desde el degradado hasta el fondo oscuro". A ramp that arrives at full
strength on its last row and a frame whose ground is a different colour produce one hard step, and a whole-frame
comparison cannot see it -- the frame is right, the transition is not.

This test renders a page in every palette, reads the column down the middle of the panel and reports the largest
row-to-row change of luminance that is NOT part of the ramp itself: a step is a delta much bigger than the ones
around it. It fails when that step is wider than SEAM_MAX of the full range, so a gradient that stops short of the
ground is caught before it ships, and the fix (gfx.c ux_ground_ramp: the last fifth eases into T_BG) is proved.

    tests/gradient_seam_test.py [--render build/ui_render] [--screens home,mixer,...]

Needs the host renderer (tests/ui_render.c, --shot <dir> <PALETTE> <SCREEN>). The class is HOST x86: it measures
the drawing code's own pixels, not the panel's.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PALETTES = ["QUANTUM", "THERMAL", "NIGHT", "GRAPHITE", "OXIDE", "PAPER", "GREY", "MONO"]
SCREENS = ["home", "mixer", "step", "presets"]
SEAM_MAX = 14          # percent of the full luminance range, in one row


def read_ppm(path):
    data = Path(path).read_bytes()
    # P6\n240 240\n65535 or 255\n
    parts = data.split(b"\n", 3)
    if not parts[0].startswith(b"P6"):
        raise SystemExit("not a P6 ppm: " + str(path))
    w, h = (int(v) for v in parts[1].split())
    maxv = int(parts[2])
    px = parts[3]
    per = 2 if maxv > 255 else 1
    out = []
    for i in range(w * h):
        a = px[i * per * 3:(i + 1) * per * 3]
        if per == 2:
            r, g, b = a[0] << 8 | a[1], a[2] << 8 | a[3], a[4] << 8 | a[5]
            out.append((r, g, b))
        else:
            out.append((a[0], a[1], a[2]))
    return w, h, out


def luma(c):
    return (c[0] * 299 + c[1] * 587 + c[2] * 114) // 1000


def seam_of(rows):
    """THE SEAM, not the biggest delta. A seam is a row where a ramp STOPS: the row-to-row change is wide and
    the four rows under it are flat (the ground). A hard edge of a filled box has flat rows on BOTH sides and is
    not a seam -- every page has those, and counting them drowned the signal. Returns
    (delta at the seam, its row, the ramp's own mean step over the 16 rows above it)."""
    steps = [abs(rows[i] - rows[i - 1]) for i in range(1, len(rows))]
    best = (0, 0, 0)
    for i in range(2, len(steps) - 5):
        above = steps[max(0, i - 3):i]                       # the ramp the seam closes
        below = steps[i:i + 4]                                # the ground under it
        if not above or max(above) < 3:
            continue                                          # nothing was ramping: not a seam
        if max(below) > 2:
            continue                                          # not flat under it: an edge, not a seam
        delta = steps[i]
        mean = sum(above) // len(above)
        if delta > best[0]:
            best = (delta, i + 1, mean)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--render", default=str(ROOT / "build" / "ui_render_win.exe"))
    ap.add_argument("--screens", default=",".join(SCREENS))
    ap.add_argument("--palettes", default=",".join(PALETTES))
    a = ap.parse_args()
    if not os.path.exists(a.render):
        print("gradient seam: %s is missing: build the host renderer first" % a.render)
        return 1

    bad = 0
    worst = []
    with tempfile.TemporaryDirectory() as tmp:
        for pal in a.palettes.split(","):
            for scr in a.screens.split(","):
                rc = subprocess.run([a.render, "--shot", tmp, pal, scr], capture_output=True).returncode
                if rc != 0:
                    print("gradient seam: no frame for %s %s (exit %d)" % (pal, scr, rc))
                    bad += 1
                    continue
                f = Path(tmp) / ("%s_%s.ppm" % (pal, scr))
                w, h, px = read_ppm(f)
                col = [luma(px[y * w + w // 2]) for y in range(h)]
                step, row, typical = seam_of(col)
                span = max(col) - min(col) or 1
                pct = step * 100 // span
                worst.append((pct, pal, scr, row, step, typical))
                if pct > SEAM_MAX:
                    print("FAIL gradient seam: %s %s has a %d%% step at row %d (%d levels, the ramp's own step is %d)"
                          % (pal, scr, pct, row, step, typical))
                    bad += 1
    worst.sort(reverse=True)
    print("gradient seam: worst %d%% (%s %s, row %d); limit %d%% over %d frames"
          % (worst[0][0], worst[0][1], worst[0][2], worst[0][3], SEAM_MAX, len(worst)) if worst else "no frames")
    for pct, pal, scr, row, step, typical in worst[:5]:
        print("  %3d%%  %-9s %-10s row %3d  step %2d  (ramp step %d)" % (pct, pal, scr, row, step, typical))
    print("gradient seam: %d frame(s) over the limit" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
