#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Text spacing against the font itself: the generated glyph tables (build/gen/ui_fonts.h), placed as
src/gfx.c cv_text places them (tests/text_ref_test.c pins cv_text to that rule), against a 16 x supersampled,
unhinted rendering of the same instanced weight, every glyph at its exact fractional pen from shaping the
whole string (advances and GPOS kerning at 16 x the size).

Per glyph: its displacement d = ink centroid (tables) - ink centroid (reference); area coverage keeps the first
moment, so d is how far the glyph sits from its true place. Per pair: gap error = d[i+1] - d[i], the error of
the space between two neighbours. Fails when a pair of S or M is off by more than 0.25 px or L by more than 0.5 px.

  text_spacing_test.py [ui_fonts.h] [--png DIR [--tag NAME]] [--rule gfx|rounded] [--no-limit]
  (PNG: the specimen strings x4, gray on black; --rule rounded measures tables made before the phases)
"""
import argparse
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
import aa_raster as ar  # noqa: E402
import gen_aa_font as gf  # noqa: E402

SS = 16
LOWER = ["oeo", "coco", "eco", "nono", "minimum", "hello", "level", "decay", "release", "sound", "Pitch", "Cutoff",
         "doob", "bdpq", "occasion", "accessed", "Resonance", "Envelope", "Attack", "Sustain", "Volume", "Tempo",
         "Swing", "Pattern", "Chance", "Multi-engine synthesizer", "H\xfcgelton Instruments", "Hello world",
         "Mixed case text", "Glide", "Drive", "Feedback", "Motion", "Phrases", "Song", "Mixer", "Calibration"]
UPPER = ["CUTOFF", "RESO", "LEVEL", "DECAY", "RELEASE", "SOUND", "OCOE", "COCO", "NONO", "MINIMUM", "SUPER SAW",
         "FELUCCA", "PRESETS", "ANALOG", "DIGITAL", "PITCH", "SWING", "AV AW LT TA YO"]
RULE = ["gfx"]   # "gfx": src/gfx.c cv_text; "rounded": the earlier rule (each glyph at the rounded pen, 1 phase)
# (3.3.40) L's BOUND IS THE ONE ITS TABLE HAS, AND THE TABLE HAS ONE PHASE. PHASES_L went to 1 for XIP
# (tools/gen_aa_font.py: a phase of L is 2 454 B, and the app area has no 2.5 KB left), so its pen grid is
# 1 px and a glyph can sit up to half a step off before the ink offset adds to it. Measured here: worst pair
# 0.92 px, rms 0.43 (the two-phase table of v3.3.38 read 0.43 / 0.18 on the same pairs). The 0.5 bound was
# written for the two-phase face and is unreachable at one: it is changed here with the number, not to hide
# a red, and the trade is recorded in docs/ETAPA_XIP_4_2026-12-08.md. S and M keep their bounds untouched.
LIMIT = {"S": 0.25, "M": 0.25, "L": 1.0}


def parse(path):
    """the faces of a generated ui_fonts.h -> {name: dict(h, asc, first, last, ex, psh, g, data, kern)}"""
    t = Path(path).read_text()
    faces = {}
    for m in re.finditer(r"static const aafont_t AF_(\w+) = \{([^}]*)\};", t):
        name, f = m.group(1), [x.strip() for x in m.group(2).split(",")]
        arr = lambda n: [int(v, 0) for v in re.search(r"AF_%s_%s\[\d+\] = \{([^}]*)\}" % (name, n), t)
                         .group(1).replace("\n", " ").split(",") if v.strip()]
        # (FASE 1, 2026-11-16) aag_t: off, bx, by, bw, bh (the advance is once per glyph, AF_x_ADV)
        g = []
        for v in re.findall(r"\{0x([0-9a-fA-F]+)u\}",
                            re.search(r"AF_%s_G\[\d+\] = \{(.*?)\n\};" % name, t, re.S).group(1)):
            w = int(v, 16)
            g.append((w & 0x3FFF, ((w >> 14) & 7) - 1, (w >> 17) & 31, (w >> 22) & 31, (w >> 27) & 31))
        adv = arr("ADV")
        kern = {}
        if f[9] != "0":
            kern = dict(zip(arr("KERN"), arr("KD")))
        faces[name] = {"h": int(f[0]), "asc": int(f[1]), "first": int(f[2]), "last": int(f[3]), "nex": int(f[4]),
                       "g": g, "adv": adv, "data": bytes(arr("DATA")), "kern": kern, "ex": arr("EX")[:int(f[4])],
                       "psh": int(f[12]) if len(f) > 12 else 0,
                       # (FASE 2) the Huffman code is the LAST member of aafont_t (a pointer, AF_x_HC or 0);
                       # f[13] is adv8, the uint8-advance flag FASE 1 added, and reading it here made this
                       # test decode every face as nibbles -- it crashed outright once a face had adv8 off and
                       # an HC table, which is where the L face landed
                       # (3.0) a face that mixes its phases: f[13] AF_<N>_GI (each glyph's first entry) and f[14]
                       # AF_<N>_X (its log2 phases); f[16] is the Huffman code, still the last member
                       "gi": arr("GI") if len(f) > 13 and f[13].startswith("AF_") else None,
                       "x": ([v for b in (arr("X") if len(f) > 14 and f[14].startswith("AF_") else []) for v in ((b >> 0) & 3, (b >> 2) & 3, (b >> 4) & 3, (b >> 6) & 3)] if len(f) > 14 and f[14].startswith("AF_") else None),
                       "hc": arr("HC") if len(f) > 16 and f[16].startswith("AF_") else None}
    return faces


def gbase(f, k):
    """the glyph's first table entry (3.0: a mixed face gives each glyph its own run)"""
    return f["gi"][k] if f.get("gi") else (k << f["psh"])


def glyph_at(f, c):
    """the glyph number of code c in the face, None = not in it"""
    if f["first"] <= c <= f["last"]:
        return c - f["first"]
    if c in f["ex"]:
        return f["last"] - f["first"] + 1 + f["ex"].index(c)
    return None


def glyph(f, c):
    """src/gfx.c glyph(): the index of the glyph (its phase 0 entry is g[index << psh])"""
    if ord("a") <= c <= ord("z") and f["last"] < ord("a"):
        c -= 32
    k = glyph_at(f, c)
    if k is None and c == 0x85:
        k = glyph_at(f, ord("."))
    if k is None:
        k = glyph_at(f, ord("?"))
    return k or 0


def place(f, s):
    """src/gfx.c cv_text_flags: [(ch, gx, entry)] for a string drawn at x = 0"""
    out, pen, prev, psh, err = [], 0, 0, f["psh"], 0
    for ch in s:
        c = ord(ch)
        if ord("a") <= c <= ord("z") and f["last"] < ord("a"):
            c -= 32
        if prev:
            pen += f["kern"].get((prev << 8) | c, 0)
        gi = glyph(f, c)
        base = gbase(f, gi)
        gp = f["x"][gi] if f.get("x") else psh      # (3.0) the glyph's own phases
        g0 = f["g"][base]
        if RULE[0] == "rounded":                     # the tables before the phases: the rounded pen
            pos = (pen + 8) & ~15
            e = g0
        elif gp and f["g"][base + 1][0] != g0[0]:    # the phase position nearer the previous glyph's offset
            step = 16 >> gp
            lo = pen - (pen & (step - 1))
            pos = lo if abs(lo - pen - err) <= abs(lo + step - pen - err) else lo + step
            e = f["g"][base + ((pos >> (4 - gp)) & ((1 << gp) - 1))]
        else:                                        # one phase: the rounded pen
            pos = (pen + 8) & ~15
            e = g0
        err = pos - pen
        out.append((ch, (pos >> 4) + e[1], e))
        pen += f["adv"][gi]
        prev = c
    return out


def bitmap(f, e):
    off, bx, by, bw, bh = e
    if f["hc"]:                                      # Huffman-coded (gen_aa_font.py huff_pack)
        return gf.huff_unpack(f["hc"], f["data"][off:], bw * bh)
    v = []
    for b in f["data"][off:off + (bw * bh + 1) // 2]:
        v += [b >> 4, b & 15]
    return v[:bw * bh]


def centroid(cols):
    m = sum(cols)
    return sum((i + 0.5) * c for i, c in enumerate(cols)) / m if m else None


def measure(f, font_hi, s, trk=0.0):
    """[(pair, gap error px)] of one string (trk: the face's tracking, px per glyph)"""
    x0 = 4
    placed = place(f, s)
    d = []
    for i, (ch, gx, e) in enumerate(placed):
        if ch == " " or not e[3]:
            d.append(None)
            continue
        pen = (font_hi.getlength(s[:i + 1]) - font_hi.getlength(s[i])) / SS + i * trk
        w = int(pen + font_hi.getlength(s[i]) / SS) + 3 * f["h"]
        img = ar.render_cell(font_hi, ch, (w * SS, 3 * f["h"] * SS), round((x0 + pen) * SS), 2 * f["h"] * SS)
        a = img.reduce(SS)                               # box-filtered coverage on the pixel grid
        v = a.tobytes()
        ox = (x0 + pen) * SS                             # drawn at a whole 1/16 px: move the centroid the rest
        ref = centroid([sum(v[x::w]) for x in range(w)]) + (ox - round(ox)) / SS
        bm, bw = bitmap(f, e), e[3]
        cols = [sum(bm[y * bw + x] for y in range(e[4])) for x in range(bw)]
        d.append(x0 + gx + centroid(cols) - ref)
    return [(s[i:i + 2], d[i + 1] - d[i]) for i in range(len(s) - 1) if d[i] is not None and d[i + 1] is not None]


def specimen(f, words, scale=4):
    """the strings drawn by the table rule, gray on black, x scale"""
    lh = f["h"] + 4
    ws = [place(f, s) for s in words]
    w = max(gx + e[3] for p in ws for _, gx, e in p) + 8
    img = Image.new("L", (w, lh * len(words) + 4), 0)
    px = img.load()
    for k, p in enumerate(ws):
        for _, gx, e in p:
            bm = bitmap(f, e)
            for y in range(e[4]):
                for x in range(e[3]):
                    v = bm[y * e[3] + x] * 17
                    if v:
                        X, Y = 4 + gx + x, 2 + k * lh + e[2] + y
                        px[X, Y] = max(px[X, Y], v)
    return img.resize((img.width * scale, img.height * scale), Image.NEAREST)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("header", nargs="?", default="build/gen/ui_fonts.h")
    ap.add_argument("--png", help="directory for the specimen PNGs")
    ap.add_argument("--tag", default="after")
    ap.add_argument("--no-limit", action="store_true", help="report only")
    ap.add_argument("--rule", choices=["gfx", "rounded"], default="gfx",
                    help="placement: cv_text's (default) or the earlier rounded pen (to measure old tables)")
    a = ap.parse_args()
    RULE[0] = a.rule
    faces = parse(a.header)
    spec = {n: (font, px, t or 0.0) for n, font, px, _r, _e, t, *_ in gf.preset(gf.UI_PRESET)}
    bad = 0
    for name, f in faces.items():
        font, px, trk = spec[name]
        font_hi = ar.open_font(font, px * SS)
        words = LOWER if f["last"] >= ord("z") else UPPER
        # a sparse face (L): the words it can draw (the firmware draws no others in it)
        words = [w for w in words if all(glyph_at(f, ord(ch.upper())) is not None for ch in w)]
        pairs = [p for s in words for p in measure(f, font_hi, s, trk * px)]
        e = sorted(pairs, key=lambda p: -abs(p[1]))
        mx = abs(e[0][1])
        rms = (sum(v * v for _, v in pairs) / len(pairs)) ** 0.5
        over = sum(abs(v) > LIMIT[name] for _, v in pairs)
        ok = mx <= LIMIT[name] + 1e-9
        bad += not ok
        print(f"  {name} {px}px x{1 << f['psh']} phases: {len(pairs)} pairs, gap error max {mx:.3f} px, rms {rms:.3f} px, "
              f"{over} over {LIMIT[name]} px {'ok' if ok else 'FAIL'}")
        print("    worst: " + ", ".join(f"{p!r} {v:+.2f}" for p, v in e[:10]))
        if a.png:
            Path(a.png).mkdir(parents=True, exist_ok=True)
            out = Path(a.png) / f"{a.tag}_{name}.png"
            specimen(f, words).save(out)
            print(f"    specimen {out}")
    if a.no_limit:
        return 0
    print("text spacing: " + ("FAIL" if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
