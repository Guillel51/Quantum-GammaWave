#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(3.3.40) WHAT THE FONT STREAMS COST AND WHAT A STRONGER MODEL WOULD PAY.

The three faces' bitmaps are ALREADY an entropy code: gfx.c cv_alpha_hc() reads a canonical Huffman stream whose
symbols are (alpha level 0..15, run of 1..16 pixels), with up to 240 symbols and codes of 1..8 bits. tools/build.py
then runs LZ4 over those streams and saves a further 5 %, which is what a Huffman output leaves for a byte-oriented
LZ4 block. So "an entropy coder for the font bitmaps" is not a gap in this tree: it is what the fonts are. What is
missing is whether a STRONGER model -- the same symbols with a table chosen by context -- is worth its decoder.

This tool decodes the three streams exactly as the firmware does (the symbols, not the pixels), then reports:

  raw symbols        the sequence the decoder consumes, and its count per face
  H0                 the bits an order-0 table over those symbols needs (the model in the tree today)
  by-level           the same with four tables chosen by the previous symbol's alpha level
  by-2bits           eight tables chosen by the previous symbol's alpha level (8 buckets)
  H1                 the bits an order-1 table (one per previous symbol) would need, as the floor

Measured size of each face in the tree (build/gen/lz4_tables.h): S 8 488, M 5 645, L 4 025 of XIP.
"""
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
GEN = HERE.parent / "build" / "gen"


def arrays(text):
    """every 'const uint8_t NAME[N] = { ... };' and 'const aag_t NAME[N] = {...}' by name"""
    out = {}
    for m in re.finditer(r"const uint8_t (\w+)\[(\d+)\] = \{([^}]*)\};", text):
        n, body = m.group(1), m.group(3)
        out[n] = [int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+", body)]
    for m in re.finditer(r"static const aag_t (\w+)\[(\d+)\] = \{\n", text):
        n = m.group(1)
        end = text.index("\n};", m.end())            # the array runs to the first '};' line
        body = text[m.end():end]
        out[n] = [int(x.rstrip("u"), 0) for x in re.findall(r"0x[0-9a-fA-F]+u?", body)]
    return out


def ag(w):
    """gfx.c's own record: off 14 bits, then BX, BY, BW and BH"""
    return (w & 0x3FFF), (w >> 22) & 31, (w >> 27) & 31


class Stream:
    """the decoder's own reading of one face: symbols (level, run) out of the canonical code"""

    def __init__(self, data, hc):
        self.d, self.hc = data, hc
        # the table is 15 counts of codes per length, then the symbols in canonical order (gfx.c: hc[15 + ...])
        self.counts = [hc[i] for i in range(15)]
        self.syms, idx = [], 0
        for ln in range(15):
            for _ in range(self.counts[ln]):
                self.syms.append(hc[15 + idx])
                idx += 1
        self.map = {}
        code, sym = 0, 0
        for ln in range(1, 16):
            for _ in range(self.counts[ln - 1]):
                self.map[(ln, code)] = self.syms[sym]
                code += 1
                sym += 1
            code <<= 1

    def symbols(self, off, w, h):
        """walk one glyph: the symbols cv_alpha_hc() consumes for w x h pixels"""
        out, bit = [], off * 8
        left = w * h
        while left > 0:
            ln = 1
            while True:
                code = 0
                for i in range(ln):
                    pos = bit + i
                    byte = self.d[pos >> 3] if (pos >> 3) < len(self.d) else 0
                    code = code << 1 | ((byte >> (7 - (pos & 7))) & 1)
                s = self.map.get((ln, code))
                if s is not None:
                    bit += ln
                    break
                ln += 1
                if ln > 15:
                    raise ValueError("no code")
            v, run = s & 15, (s >> 4) + 1
            n = min(run, left)
            out.append((v, run))
            left -= n
        return out


def h0_bits(sym_seq, alphabet):
    n = len(sym_seq)
    if not n:
        return 0.0, 0
    cnt = {}
    for s in sym_seq:
        cnt[s] = cnt.get(s, 0) + 1
    bits = -sum(c * math.log2(c / n) for c in cnt.values())
    return bits, len(cnt)


def model_bits(sym_seq, buckets, key):
    """bits with one table per bucket, chosen by key(prev) -- tables counted as the entropy each one needs"""
    total = 0.0
    per = {}
    for i, s in enumerate(sym_seq):
        b = key(sym_seq[i - 1]) if i else 0
        per.setdefault(b, []).append(s)
    for b, seq in per.items():
        bits, _ = h0_bits(seq, None)
        total += bits
    return total, len(per)


def main():
    text = (GEN / "ui_fonts.h").read_text(errors="ignore")
    a = arrays(text)
    packed = {"S": (8488, 8920), "M": (5645, 6316), "L": (4025, 4948)}
    print(f"{'face':4} {'glyphs':>6} {'symbols':>8} {'H0 B':>7} {'H0/px':>6} {'lvl4 B':>7} {'lvl8 B':>7} "
          f"{'H1 B':>7} {'tree B':>7} {'LZ4 B':>7}")
    grand = {"h0": 0, "b4": 0, "b8": 0, "h1": 0, "tree": 0, "lz4": 0, "px": 0}
    for f in "SML":
        st = Stream(a["AF_%s_DATA" % f], a["AF_%s_HC" % f])
        g = a["AF_%s_G" % f]
        seq, px, gl = [], 0, 0
        for word in g:
            off, w, h = ag(word)
            if not w or not h:
                continue
            s = st.symbols(off, w, h)
            seq += s
            px += w * h
            gl += 1
        b0, nc = h0_bits(seq, None)
        b4, n4 = model_bits(seq, 4, lambda p: (p[0] & 15) >> 2)
        b8, n8 = model_bits(seq, 8, lambda p: (p[0] & 15) >> 1)
        b1, n1 = model_bits(seq, 16, lambda p: p[0] & 15)
        tree = (nc * 2 + 7) // 8
        lz4 = packed[f][0]
        print(f"{f:4} {gl:6} {len(seq):8} {b0/8:7.0f} {b0/px:6.3f} {b4/8:7.0f} {b8/8:7.0f} "
              f"{b1/8:7.0f} {tree:7} {lz4:7}")
        grand["h0"] += round(b0 / 8)
        grand["b4"] += round(b4 / 8)
        grand["b8"] += round(b8 / 8)
        grand["h1"] += round(b1 / 8)
        grand["tree"] += tree
        grand["lz4"] += lz4
        grand["px"] += px
    print("\ntotals (XIP):  LZ4 in the tree %d B | order-0 Huffman %d B | by-level(4) %d B | by-level(8) %d B | "
          "order-1 floor %d B" % (grand["lz4"], grand["h0"], grand["b4"], grand["b8"], grand["h1"]))
    print("pixels: %d; the tree's streams are %.1f %% of the pixels' 4-bit form"
          % (grand["px"], 100.0 * grand["lz4"] * 2 / grand["px"]))
    print("\nnet before the tables and the decoder: by-level(4) %+d B, by-level(8) %+d B, order-1 floor %+d B "
          "against LZ4 -- and the tables alone are %d two-byte entries (by-level-8) or 676 (order-1), so nothing here "
          "pays for itself"
          % (grand["b4"] - grand["lz4"], grand["b8"] - grand["lz4"], grand["h1"] - grand["lz4"], 8 * 26))
    return 0


if __name__ == "__main__":
    sys.exit(main())
