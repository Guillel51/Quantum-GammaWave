#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""PROTOTYPE: the S face's bitmaps packed per glyph, measured before any firmware changes.

(2026-12-08) The idea was LZ4 per glyph with a table of offsets and a last-glyph cache, on the reading that
AF_S_G's 1 708 B was the packed glyph data. It is not: AF_S_G is the 427 four-byte glyph descriptors
(`aag_t { uint32_t w }`, gfx.c), and the bitmaps are already one LZ4 block inside LZ4_TAB_BLOB
(LZ4_AFS_CLEN bytes, gen_lz4_tables.py). This tool measures what per-glyph packing would really cost, so the
number exists before the firmware is touched: the compressed bytes, a two-byte offset per glyph, and a few bytes
for the last-glyph cache.

  tools/font_glyph_lz4.py [--header build/gen/ui_fonts.h]

It reads the generated header (no target build needed) and prints, for the whole block and for groups of
1/4/8/16/32/64/128 glyphs, the compressed bytes plus the offsets the reader would need. Nothing is written.
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lz4blk                                                        # noqa: E402

CACHE_BYTES = 8            # a pointer and a small buffer index for the last glyph (measured: two words)
DECODER_EXTRA = 24         # a slice of the block for one glyph: the same lz4_expand, plus its start and length


def array_bytes(text, name):
    m = re.search(name + r"\[\d+\] = \{(.*?)\n\};", text, re.S)
    if not m:
        raise SystemExit("font_glyph_lz4: %s not in the header" % name)
    return bytes(int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]{2}|\b\d+\b", m.group(1)))


def glyph_starts(text):
    """the byte offset of every glyph slot, unpacked from AF_S_G the way gfx.c does:
    AG_OFF(g) = w & 0x3FFF (aag_t's low fourteen bits, gfx.c)"""
    m = re.search(r"AF_S_G\[\d+\] = \{(.*?)\n\};", text, re.S)
    if not m:
        raise SystemExit("font_glyph_lz4: AF_S_G not in the header")
    words = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", m.group(1))]
    if not words:
        raise SystemExit("font_glyph_lz4: AF_S_G is empty")
    return sorted({w & 0x3FFF for w in words})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--header", default=str(ROOT / "build/gen/ui_fonts.h"))
    a = ap.parse_args()
    text = Path(a.header).read_text(encoding="utf-8")
    data = array_bytes(text, "AF_S_DATA")
    starts = glyph_starts(text)
    ends = starts[1:] + [len(data)]
    glyphs = [data[s:e] for s, e in zip(starts, ends)]
    if sum(len(g) for g in glyphs) != len(data):
        raise SystemExit("font_glyph_lz4: the glyphs do not cover the table")

    whole = lz4blk.compress_opt(data)
    print("the face: %d B of bitmaps, %d glyph slots" % (len(data), len(glyphs)))
    print("one block (what the firmware ships): %d B" % len(whole))
    print()
    print("groups    packed B   offsets B   cache+decoder   net B   vs one block")
    for group in (1, 4, 8, 16, 32, 64, 128):
        packed = 0
        groups = 0
        together = bytearray()
        for i, g in enumerate(glyphs):
            together += g
            if (i + 1) % group == 0 or i == len(glyphs) - 1:
                packed += len(lz4blk.compress_opt(bytes(together)))
                together = bytearray()
                groups += 1
        offsets = 2 * groups if group > 1 else 2 * len(glyphs)
        extra = DECODER_EXTRA + CACHE_BYTES
        net = packed + offsets + extra
        print("%5d %11d %11d %15d %7d %+12d" % (group, packed, offsets, extra, net, net - len(whole)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
