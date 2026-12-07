#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/8) THE BYTE BUDGETS OF THE THINGS THAT GROW: fonts, icons, graphics, preset data.

The app slot is 584 306 B and the region ends 32 B before the vendor VM at 0x93000 (tools/fm1pkg_make.py), so
"we will find room later" is not a plan: every family that draws on screen needs a ceiling of its own, measured
from the image the linker produced, and a test that says so when one of them grows.

The ceilings below are this tree's measured numbers (v2.42.0, AC791N build) plus the headroom the phase granted
to each family. They are not guesses: `resource_map.py` sums the same symbols. A family that needs more than its
headroom is a decision to be taken in a commit that raises the ceiling, with what it costs written next to it --
which is the whole point of the file.

  asset_budget.py [--elf build/felucca.elf] [--show]
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# measured in v2.42.0, and the room each family gets before this test fails
BUDGETS = [
    # name             ceiling   what it is
    ("fonts",             15 * 1024, "the three faces: AF_S_DATA/AF_S_G (12 px), AF_M (15 px), AF_L (26 px), KC (24 px)"),
    ("icons",              8 * 1024, "AI12/AI16/AI24: the bitmap sets the glyphs and the pages draw"),
    ("icon-tables",        2 * 1024, "ICON_MAP and the engine order: the name -> icon lookup"),
    ("graphics-anim",     24 * 1024, "GW_* and gw_*: the visualizer, the wraith ribbon, the forge bay, the system page"),
    # (2026-12-04) 20 KiB -> 28 KiB, and the cost is written here as this file asks. The 3.0 bank added 42
    # presets (ADDTV 14-16, DRUM 18-20, WHEEL 22-24 among them), and the packed data that serves them grew
    # 18 567 B -> 26 970 B (+8 403 B) in PRESET_BLOB, PRESET_NAMES and LZ4_TAB_BLOB together. The ceiling was
    # still the one measured at v2.42.0, so it had been red since the bank landed; the app slot was never the
    # problem: the same image links at 581 536 B of 584 306 B. 28 KiB leaves 1 274 B of headroom for the next
    # preset that has to fit, which is what a ceiling is for.
    # (2026-12-07) 28 KiB -> 40 KiB, and the cost is written here as this file asks. v3.3.25 stopped shipping
    # AF_S_DATA as plain bytes and packed it into the shared LZ4 store (gen_lz4_tables.py's "AF_S_DATA" entry,
    # 8 488 B of packed payload inside LZ4_TAB_BLOB). The family is summed by symbol prefix, so that payload is
    # now counted here even though it is a *font*: the image itself did not grow -- 581 744 B of 584 306 B, 2 562
    # free, 432 B smaller than before the pack -- and the font family kept its own AF_S_DATA_B of the same size.
    # The number is therefore a property of the shared store, not of the bank: 36 079 B measured on the AC791N
    # image of v3.3.26 (LZ4_TAB_BLOB 28 658 + PRESET_BLOB 7 245 + PRESET_PACK 132 + PRESET_NAMES_DST 44). 40 KiB
    # leaves 4 881 B for the next preset or table, which is what a ceiling is for. A proper split (the generator
    # naming its AF_S share so this file can put it back under "fonts") is the next clean step.
    ("preset-data",       40 * 1024, "PRESET_BLOB, PRESET_NAMES (six bits a character) and LZ4_TAB_BLOB (which since v3.3.25 also carries the packed AF_S_DATA)"),
]
MEASURED = {"fonts": 14575, "icons": 7747, "icon-tables": 1170, "graphics-anim": 22686, "preset-data": 18567}


def family(name):
    """the family a symbol belongs to, by the same prefixes resource_map.py groups with"""
    n = name
    if n.startswith(("AF_S", "AF_M", "AF_L", "KC_DATA", "KC_HC")):
        return "fonts"
    if n.startswith(("AI24_", "AI16_", "AI12_", "AI_")):
        return "icons"
    if n.startswith(("GW_", "gw_")):
        return "graphics-anim"
    if n.startswith(("PRESET_", "LZ4_")):
        return "preset-data"
    if n.startswith(("ICON_MAP", "ENGINE_ORDER")):
        return "icon-tables"
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--show", action="store_true")
    a = ap.parse_args()
    elf = Path(a.elf)
    if not elf.exists():
        print("asset budget: no %s: build the firmware first (./build.sh)" % elf)
        return 1
    out = subprocess.run(["readelf", "-sW", str(elf)], capture_output=True, text=True)
    if out.returncode:
        print("asset budget: readelf failed: " + out.stderr.strip())
        return 1
    total = {k: 0 for k, _, _ in BUDGETS}
    syms = {k: 0 for k, _, _ in BUDGETS}
    for ln in out.stdout.splitlines():
        p = ln.split()
        if len(p) < 8 or not p[6].isdigit() or p[3] not in ("OBJECT", "FUNC"):
            continue
        if int(p[6]) != 1:                      # .text only: the load image that costs the app slot
            continue
        f = family(p[7])
        if f:
            total[f] += int(p[2])
            syms[f] += 1
    fails = 0
    for name, ceiling, what in BUDGETS:
        used = total[name]
        headroom = ceiling - used
        ok = used <= ceiling
        print("%-13s %6d B of %6d (%5d to spare, %2d symbols) %s  -- %s"
              % (name, used, ceiling, headroom, syms[name], "ok" if ok else "FAIL", what))
        if not ok:
            fails += 1
        if a.show and used != MEASURED.get(name):
            print("               note: the tree measured %d B in v2.42.0, this image says %d" % (MEASURED[name], used))
    if fails:
        print("asset budget: FAILED (%d famil%s over)" % (fails, "y" if fails == 1 else "ies"))
        return 1
    print("asset budget: every family inside its ceiling")
    return 0


if __name__ == "__main__":
    sys.exit(main())
