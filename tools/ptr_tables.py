#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""WHAT THE POINTER TABLES COST IN XIP, MEASURED ON THE LINKED ELF.

The image has no relocations left: every `const char *const` entry is a resolved 32-bit absolute address
in `.text`. That makes them countable without a map: scan `.text` four bytes at a time for a word that
lands inside the image window, attribute it to the symbol `nm -S` says owns that address, and report the
tables that are mostly pointers. A table whose bytes are (nearly) all pointers is a candidate for the
conversion this tool exists to size: a pool of characters plus 16-bit (or 8-bit) offsets into it, which
halves or quarters the table with no decoder and no RAM.

  ptr_tables.py [elf] [--nm PATH] [--readelf PATH] [--min 70]

The number it prints is the table's pointer bytes, not a promise: the saving is `pointer bytes` minus
`entries x the offset width` (2 B for a 16-bit index), minus the pool header if the pool does not already
exist. See docs/XIP_DATOS_2026-12-08.md for the ranked list and the plan.
"""
import argparse
import collections
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IMAGE_LO, IMAGE_HI = 0x02000000, 0x02090000          # the XIP window: .text and everything linked into it


def run(tool, *args):
    out = subprocess.run([tool, *args], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit(f"ptr_tables: {tool} failed: {out.stderr.strip()}")
    return out.stdout


def symbols(nm, elf):
    syms = []
    for ln in run(nm, "-S", "--defined-only", str(elf)).splitlines():
        p = ln.split()
        if len(p) == 4:
            try:
                syms.append((int(p[0], 16), int(p[1], 16), p[3]))
            except ValueError:
                pass
    syms.sort()
    return syms


def text_section(readelf, elf):
    for ln in run(readelf, "-SW", str(elf)).splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+\.text\s+\S+\s+([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)", ln)
        if m:
            return int(m.group(1), 16), int(m.group(2), 16), int(m.group(3), 16)
    raise SystemExit("ptr_tables: no .text section in the ELF")


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("elf", nargs="?", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--nm", default="llvm-nm")
    ap.add_argument("--readelf", default="llvm-readelf")
    ap.add_argument("--min", type=int, default=70, help="report a symbol when this %% of it is pointers")
    ap.add_argument("--top", type=int, default=40)
    a = ap.parse_args(argv)
    elf, syms = Path(a.elf), symbols(a.nm, a.elf)
    taddr, toff, tsize = text_section(a.readelf, a.elf)
    data = elf.read_bytes()

    def owner(addr):
        lo, hi, best = 0, len(syms) - 1, None
        while lo <= hi:
            mid = (lo + hi) // 2
            if syms[mid][0] <= addr:
                best, lo = mid, mid + 1
            else:
                hi = mid - 1
        if best is None:
            return None
        at, size, name = syms[best]
        return (name, size) if at <= addr < at + size else None

    per = collections.Counter()
    total = 0
    for i in range(0, tsize - 3, 4):
        v = int.from_bytes(data[toff + i:toff + i + 4], "little")
        if IMAGE_LO <= v < IMAGE_HI:
            who = owner(taddr + i)
            if who:
                per[who] += 1
                total += 4
    rows = sorted(((n * 4, size, n, name) for (name, size), n in per.items()), reverse=True)
    print(f"ptr_tables: {elf}")
    print(f"  pointer-like words in .text: {total // 4} = {total} B, in {len(rows)} named symbols")
    cand = 0
    shown = 0
    for pb, size, n, name in rows:
        if not size or pb * 100 < a.min * size:
            continue
        cand += pb
        if shown < a.top:
            shown += 1
            print(f"  {pb:5d} B of {size:6d}  {n:3d} pointers  {name}")
    print(f"  tables >= {a.min} % pointers: {cand} B of pointers")
    print(f"  a 16-bit index would give back about {cand // 2} B, minus one pool header a table")
    return 0


if __name__ == "__main__":
    sys.exit(main())
