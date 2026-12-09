#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The UI palettes (run by tools/build.py generate()).

  gen_ui_palettes.py OUT.h [--report]

A palette is five colours: BG (background), SURF (surface: dialogs, menu rows, mixer strips),
TEXT, THEME (identity colour: values, curves, gauges, selection) and ACCENT (the one active
thing: hot knob, cursor, playhead, a sounding step). The firmware derives the rest with fixed
blends at palette_set() time (src/gfx.c, the same integer maths as mix() here):
  MID  = mix(BG, TEXT, 70 %)    labels, units, secondary text
  DIM  = mix(BG, TEXT, 42 %)    inactive, empty steps, disabled
  LINE = mix(BG, TEXT, 18 %)    1 px dividers, the faint gauge track
  SEL  = mix(BG, THEME, 80 %)   selection fill and gauge fill (the "mid" of the theme)
  TINT = mix(BG, THEME, 12 %)   a faint area (the selected drum lane)
  RAISE = mix(SURF, TEXT, 12 %) a raised area on a surface: empty step stubs, guides, the selected drum
                                lane, fader slots, button wells, chips
  KEY  = mix(BG, TEXT, 78 %)    a keycap's fill (a mid-light cushion; its label INK, unavailable: a DIM fill)
  INK  = BG: text on a selection or THEME fill (GREY, MONO: a light fill, dark ink)
Outside the palette: REC, a fixed red (GREY, MONO: ACCENT); the QR code's fixed black and white; the crash
screen's fixed red. GREY is pure grayscale (R = G = B) in every colour and every derived tint.
MONO is black and white: its tokens are not blended but set (src/gfx.c palette_set, bw() here): BG SURF
TINT GRID black; TEXT THEME ACCENT MID SEL KEY white (a selection, a THEME or ACCENT fill, a keycap: white
with black INK, an inversion); and one mid grey, BW_GREY, for DIM LINE RAISE LANE. That grey is the one
exception: RAISE is the fill under white text on chips, idle cells and button wells and the track of
empty steps, slots and gauges, and DIM marks the inactive and the unavailable; black would hide them,
white would hide the text on them or make the inactive read as active. Only antialiased edges add greys.
Saved settings name palettes by a tagged id (PAL_TAG + index); older firmware saved the index into
its 20 palettes, mapped by UI_PALETTE_MIGRATE.
--report prints the WCAG contrast of every pairing. The tool fails (exit 1) on any miss.
"""
import argparse
import sys
from pathlib import Path

# name, bg, surf, text, theme, accent (8-bit RGB; stored as RGB565)
PALETTES = [
    ("GREY",   (14, 14, 14),    (36, 36, 36),    (204, 204, 204), (232, 232, 232), (255, 255, 255)),
    ("GREEN",  (6, 18, 10),     (16, 40, 26),    (226, 244, 230), (84, 214, 120),  (255, 214, 92)),
    ("AMBER",  (18, 14, 8),     (42, 32, 18),    (246, 236, 216), (255, 168, 40),  (96, 214, 230)),
    ("ICE",    (8, 16, 24),     (20, 36, 52),    (228, 240, 248), (80, 184, 236),  (255, 140, 100)),
    ("VIOLET", (16, 12, 28),    (36, 28, 60),    (240, 232, 252), (178, 136, 246), (110, 228, 168)),
    ("ROSE",   (24, 10, 18),    (52, 22, 40),    (252, 232, 242), (244, 114, 182), (255, 214, 110)),
    ("PAPER",  (244, 239, 228), (232, 224, 208), (18, 16, 12),    (6, 64, 54),     (128,36,0)),
    # (3.3.39) COBALT: the slot HI-CON had (a saved record that named it reads this one, which is what "give the
    # place to a new theme" means). Deep navy ground, cobalt values, a warm amber for the one active thing.
    ("COBALT", (4, 8, 26),     (14, 22, 54),    (228, 238, 255), (72, 148, 255),  (255, 186, 72)),
    # appended (saved ids are indices: append only). #50, the 0.9 look: true black, green-tinted text and lines
    # (the derived MID / DIM / LINE are tints of TEXT), phosphor-green values, white for the one active thing
    ("NIGHT",  (0, 0, 0),       (0, 24, 10),     (150, 230, 170), (56, 220, 100),  (255, 255, 255)),
    # 1.0.2: black and white (the derived tokens are set, not blended: bw()); the old MONO is GREY (id 0)
    ("MONO",   (0, 0, 0),       (0, 0, 0),       (255, 255, 255), (255, 255, 255), (255, 255, 255)),
    # THERMAL: a thermal camera. Black, white details, violet for what is selected, orange for the
    # one active thing; every value, curve and hit as heat (ui_graph.c heat_col: cyan blue violet red orange yellow
    # white).
    ("THERMAL", (0, 0, 0),      (0, 0, 0),       (244, 241, 234), (184, 112, 255), (255, 122, 0)),   # (0.6.60: SURF black, no boxes)
    # GAMMAWAVE FM-1 (by ShadowTune): Bakelite Amber (#f27121) + Cyan mod highlight on dark charcoal octagonal modules
    ("GAMMA",  (10, 10, 12),    (28, 26, 24),    (248, 242, 230), (255, 136, 36),  (96, 228, 255)),
    # (3.3.39) SAKURA takes WRAITH's slot: a plum brown ground, blossom pink for what is selected, pale gold for
    # the one active thing (a warm pair no other palette uses).
    ("SAKURA", (24, 10, 20),    (52, 22, 40),    (255, 240, 246), (255, 168, 200), (255, 214, 120)),
    # QUANTUM (Quantum GammaWave, v1.3-QG): deep quantum indigo, Cherenkov cyan values, the Hearth amber for the one
    # active thing (GAMMA's colours swapped onto a cold vacuum)
    ("QUANTUM", (6, 6, 18),     (20, 20, 44),    (236, 240, 255), (56, 220, 255),  (255, 168, 32)),
    # SOLARIS: Solar golden brilliance, stellar corona amber and deep forge embers
    ("SOLARIS", (16, 10, 4),    (36, 24, 12),    (255, 244, 220), (255, 190, 40),  (255, 90, 20)),
    # CYBERPUNK: Synthwave high-contrast neon grid, intense cyan core with electric magenta highlights
    ("CYBERPUNK", (8, 6, 16),   (24, 16, 40),    (245, 240, 255), (0, 240, 255),   (255, 40, 130)),
    # NORDIC: Polar obsidian black with emerald aurora borealis and warm arctic beacon accent
    ("NORDIC",  (6, 12, 14),    (16, 28, 32),    (230, 248, 246), (64, 224, 160),  (255, 180, 80)),
    # (FASE 2/5) THE SIX SKINS. A skin is a whole look, not a tint: these five (with THERMAL above, the sixth)
    # are appended, never inserted, because a saved settings record names a palette by its index. Each one
    # carries its own heat ramp in ui_graph.c heat_col, so the curves, the meters, HOME's star and its
    # planets all take the skin's colours and not only the chrome's.
    # NEBULA: deep space indigo, violet nebulae, Cherenkov cyan for the one active thing
    ("NEBULA",  (4, 4, 14),     (18, 14, 38),    (238, 236, 255), (190, 170, 255), (90, 230, 255)),
    # PLASMA: near-black, hot magenta arc, gold for what is sounding
    ("PLASMA",  (10, 2, 10),    (32, 8, 26),     (255, 238, 246), (255, 140, 214), (255, 206, 84)),
    # ORGANIC: moss and living green on dark earth, honey for the active control
    ("ORGANIC", (8, 14, 8),     (22, 34, 18),    (238, 246, 226), (150, 214, 96),  (255, 186, 92)),
    # (3.3.39) TUNDRA takes MINIMAL's slot: cold slate water, ice cyan values, a hot coral for the one active thing.
    ("TUNDRA", (8, 14, 18),     (20, 32, 40),    (232, 244, 246), (120, 214, 232), (255, 150, 110)),
    # RETRO: amber phosphor on warm brown, a green cursor
    ("RETRO",   (12, 10, 6),    (32, 26, 14),    (255, 242, 206), (255, 160, 40),  (140, 255, 120)),
    # (FASE 8/8, QG 3.0) TWO NEW IDENTITIES. Neither is a variation of an existing one: ABYSSAL is the cold,
    # translucent end (deep water under glass: near-black blue ground, a teal-cyan material colour and a pale
    # aqua accent that reads as a reflection), ION BLOOM the warm, organic one (a plum ground with a magenta
    # bloom and an acid-green accent -- a pairing no other palette in the table uses).
    ("ABYSSAL", (3, 10, 18),    (8, 24, 36),     (222, 240, 252), (0, 190, 210),   (170, 246, 255)),
    ("IONBLOOM",(14, 4, 18),    (34, 10, 38),    (255, 236, 248), (255, 86, 164),  (176, 255, 120)),
    # (3.3.39) TWO THEMES ON TRUE BLACK, different subject: GRAPHITE is the industrial one (steel grey values,
    # an acid-green active thing: a machine readout), OXIDE the wet one (rust values, patina teal: a weathered
    # panel). Both ground at 0,0,0, so their darkening is a no-op and they stay black on the panel.
    ("GRAPHITE",(0, 0, 0),      (14, 14, 16),    (236, 236, 240), (178, 180, 190), (204, 255, 120)),
    ("OXIDE",  (0, 0, 0),       (16, 8, 6),      (246, 236, 226), (255, 132, 64),  (110, 224, 208)),
    # (ETAPA XIP/TEMAS) ECLIPSE: the third true-black palette, and its own subject -- an occulted sun, not an
    # industrial panel (GRAPHITE) or a weathered one (OXIDE). The ground is 0,0,0 and the surfaces a near-black
    # indigo, so every panel is a step of depth rather than a box: violet values (the corona) with an acid-lime
    # accent (the rim of light), a pairing no other palette in the table uses.
    ("ECLIPSE",(0, 0, 0),       (12, 10, 22),    (240, 242, 255), (188, 164, 255), (188, 255, 84)),
]
BW = "MONO"
BW_GREY = (82, 82, 82)             # MONO's one mid grey (RGB565 10/20/10): DIM LINE RAISE LANE
# the 20 palettes of the earlier firmware (index order) -> the new palette
OLD = ["GREEN", "AMBER", "CYAN", "RED", "MONO", "VIOLET", "PINK", "ICE", "WARM", "OCEAN", "DUSK", "HI-CON",
       "LIGHT", "PAPER", "SKY", "MINT", "LILAC", "ROSE", "SAND", "L-HICON"]
OLD_TO_NEW = {"GREEN": "GREEN", "AMBER": "AMBER", "CYAN": "ICE", "RED": "ROSE", "MONO": "GREY", "VIOLET": "VIOLET",
              "PINK": "ROSE", "ICE": "ICE", "WARM": "AMBER", "OCEAN": "ICE", "DUSK": "VIOLET", "HI-CON": "NIGHT",
              "LIGHT": "PAPER", "PAPER": "PAPER", "SKY": "PAPER", "MINT": "PAPER", "LILAC": "PAPER", "ROSE": "PAPER",
              "SAND": "PAPER", "L-HICON": "NIGHT"}
PAL_TAG = 64                       # stored id = PAL_TAG + index; below 20: an old id
REC_DARK, REC_LIGHT = (255, 72, 72), (190, 24, 40)
QR_LIGHT, QR_DARK, CRASH_BG, CRASH_INK = (255, 255, 255), (0, 0, 0), (160, 0, 0), (255, 255, 255)
PCT = {"MID": 70, "DIM": 42, "LINE": 18, "SEL": 80, "TINT": 12, "KEY": 78}
RAISE_PCT = 16                     # SURF -> TEXT (FASE 2/6: 12 -> 16, controls read as raised)


def to565(c, exact=False):
    r, g, b = c
    if r == g == b and not exact:                     # a gray stays on the RGB565 gray axis (G = 2 R)
        return ((r >> 3) << 11) | ((r >> 3) << 6) | (r >> 3)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def from565(v):
    return ((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


def cdiv(a, b):
    return a // b if a >= 0 else -((-a) // b)


def mix(a, b, pct, mono=False):
    """src/gfx.c ux_mix: a + (b - a) * pct / 100 per channel, rounded; GREY, MONO on the 5-bit red channel"""
    if mono:
        x, y = a >> 11, b >> 11
        d = (y - x) * pct
        v = x + cdiv(d + (50 if d >= 0 else -50), 100)
        return (v << 11) | (v << 6) | v
    out = 0
    for sh, mask in ((11, 31), (5, 63), (0, 31)):
        x, y = (a >> sh) & mask, (b >> sh) & mask
        d = (y - x) * pct
        out |= (x + cdiv(d + (50 if d >= 0 else -50), 100)) << sh
    return out


def luma(c):
    """src/gfx.c ux_luma: 0..255, integer"""
    r, g, b = c >> 11, (c >> 5) & 63, c & 31
    return (r * 255 // 31 * 54 + g * 255 // 63 * 183 + b * 255 // 31 * 19) >> 8


def lum(c565):
    def lin(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    r, g, b = from565(c565)
    return 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(b)


def contrast(a, b):
    la, lb = lum(a), lum(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


# (1.4) DARKER ON THE UNIT. The owner reads most themes as too bright on the FM-1's own panel: an ST7789 with its
# default gamma lifts the low end, so a background stored as 8/8/8 emits like a mid grey and every dark theme washes
# out -- the whole screen looks greyer than it was designed to. The two ground colours are therefore stored darker
# (72 % of each channel, on dark themes only: PAPER is a light theme and must stay light), which is the same as
# compensating the panel's gamma where the panel is, in the data. Everything derived from them -- MID, DIM, LINE, SEL,
# TINT -- follows, and the CHECKS table below still has to pass: darkening the ground can only raise the contrast of a
# light text on it, never lower it.
# (1.4.2) NO DARKENING IN THE DATA. 1.4 stored the two ground colours of every dark theme at 72 % of each channel
# to compensate for the panel's gamma, while the same release started writing that gamma in the driver -- the two
# corrections stacked and every dark theme lost its background, its LINE dividers and its DIM text. The
# compensation belongs where the panel is (lcd.c, and MENU > EXTRA > BRIGHT for what only a unit can judge), so the
# palettes are stored as designed and here they are only converted. There is no knob left to darken them: the
# correction is the driver's and MENU > EXTRA > BRIGHT's.


# (3.3.39) EVERY GROUND A STEP DARKER. The owner reads the whole table as too bright on the FM-1's panel; the
# background and the surface are stored a little deeper (12 % and 8 % of each channel), and PAPER -- the one light
# theme, whose ink was deepened with it -- a little less, so it is still paper and still 12:1. Nothing else moves:
# the text, the values and the accents are the same colours on a darker ground, which can only raise contrast.
DARK_BG, DARK_SURF, DARK_LIGHT_BG, DARK_LIGHT_SURF = 24, 6, 8, 6


def darken(c, pct):
    return tuple(max(0, (v * (100 - pct) + 50) // 100) for v in c)


def derive(p):
    name, *cols = p
    light = luma(to565(cols[0])) > 128
    cols = list(cols)
    cols[0] = darken(cols[0], DARK_LIGHT_BG if light else DARK_BG)
    cols[1] = darken(cols[1], DARK_LIGHT_SURF if light else DARK_SURF)
    bg, surf, text, theme, accent = (to565(c, name == BW) for c in cols)
    mono = name == "GREY"
    d = dict(bg=bg, surf=surf, text=text, theme=theme, accent=accent,
             mid=mix(bg, text, PCT["MID"], mono), dim=mix(bg, text, PCT["DIM"], mono),
             line=mix(bg, text, PCT["LINE"], mono), sel=mix(bg, theme, PCT["SEL"], mono),
             tint=mix(bg, theme, PCT["TINT"], mono), raise_=mix(surf, text, RAISE_PCT, mono),
             key=mix(bg, text, PCT["KEY"], mono))
    d["ink"] = bg
    d["light"] = luma(bg) > 128
    d["rec"] = accent if mono or name == BW else to565(REC_LIGHT if d["light"] else REC_DARK)
    if name == BW:                     # src/gfx.c palette_set: set, not blended
        grey = to565(BW_GREY)
        d.update(mid=text, sel=theme, key=text, dim=grey, line=grey, raise_=grey, lane=grey, tint=bg, grid=bg)
    return name, d


# (foreground, background, minimum contrast, why)
CHECKS = [("text", "bg", 12.0, "body text"), ("text", "surf", 9.0, "body text on a surface"),
          ("mid", "bg", 5.0, "labels"), ("mid", "surf", 4.0, "labels on a surface"),
          ("dim", "bg", 2.2, "inactive (not read)"), ("line", "bg", 1.25, "1 px dividers"),
          ("theme", "bg", 4.5, "values, curves"), ("theme", "surf", 4.5, "values on a surface"),
          ("accent", "bg", 4.5, "hot value, cursor, playhead"), ("accent", "surf", 4.5, "hot on a surface"),
          ("ink", "sel", 4.5, "text on a selection"), ("ink", "theme", 4.5, "text on a THEME fill"),
          ("sel", "bg", 1.8, "gauge fill vs track"), ("rec", "bg", 3.0, "REC (graphic)"),
          ("text", "raise_", 7.0, "text on a RAISE chip or button"), ("ink", "rec", 4.5, "text on the REC chip"),
          ("ink", "key", 4.5, "a keycap's label"), ("key", "bg", 3.0, "a keycap on the background"),
          ("key", "surf", 2.5, "a keycap on a surface"), ("ink", "dim", 1.8, "an unavailable keycap's label"),
          ("ink", "accent", 4.5, "text on the ARM badge")]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?")
    ap.add_argument("--report", action="store_true")
    a = ap.parse_args()
    fails = []
    assert PALETTES[0][0] == "GREY" and len(OLD) == 20 and len(PALETTES) <= 63
    rows = [derive(p) for p in PALETTES]
    for name, d in rows:
        if name == "GREY":
            for k, v in d.items():
                if k == "light":
                    continue
                if not (v >> 11 == v & 31 and ((v >> 5) & 63) == (v >> 11) << 1):
                    fails.append(f"{name} is not grayscale: {k} = {v:#06x}")
        if name == BW:                 # every token pure black or white, or the one grey (DIM LINE RAISE LANE)
            for k, v in d.items():
                if k != "light" and v not in (0x0000, 0xFFFF) and not (v == to565(BW_GREY) and k in ("dim", "line", "raise_", "lane")):
                    fails.append(f"{name} is not black and white: {k} = {v:#06x}")
        for f, b, lim, why in CHECKS:
            c = contrast(d[f], d[b])
            if c < lim:
                fails.append(f"{name}: {f}/{b} {c:.2f} < {lim} ({why})")
    if a.report:
        print(f"{'palette':8s} " + " ".join(f"{f}/{b}".ljust(12) for f, b, _, _ in CHECKS))
        for name, d in rows:
            print(f"{name:8s} " + " ".join(f"{contrast(d[f], d[b]):5.1f}".ljust(12) for f, b, _, _ in CHECKS))
        print("minimum  " + " ".join(f"{lim:<12.2f}" for _, _, lim, _ in CHECKS))
    if a.out:
        names = [p[0] for p in PALETTES]
        out = ["/* generated by tools/gen_ui_palettes.py: the UI palettes (5 colours each, the rest derived) */",
               "#pragma once", "#include <stdint.h>", "",
               "/* ui_pal_t {name, bg, surf, text, theme, accent} (src/gfx.c) */",
               "static const ui_pal_t UI_PALETTES[] = {"]
        for p in PALETTES:
            v = [to565(c, p[0] == BW) for c in p[1:]]
            out.append(f'    {{"{p[0]}", ' + ", ".join(f"0x{x:04x}" for x in v) + "},")
        out += ["};", f"#define UI_NPALETTES {len(PALETTES)}u", "#define UI_GREY_INDEX 0u",
                f"#define UI_BW_INDEX {names.index(BW)}u          /* MONO: black and white (src/gfx.c palette_set) */",
                f"#define UI_JIANT_INDEX {names.index('THERMAL')}u          /* THERMAL: thermal camera */",
                f"#define UI_GAMMA_INDEX {names.index('GAMMA')}u          /* GAMMAWAVE FM: default Bakelite Amber + Cherenkov */",
                f"#define UI_QUANTUM_INDEX {names.index('QUANTUM')}u        /* QUANTUM: the default (Quantum GammaWave) */",
                f"#define UI_SOLARIS_INDEX {names.index('SOLARIS')}u        /* SOLARIS: Solar gold & amber */",
                f"#define UI_CYBER_INDEX {names.index('CYBERPUNK')}u        /* CYBERPUNK: Neon cyan & magenta */",
                f"#define UI_NORDIC_INDEX {names.index('NORDIC')}u         /* NORDIC: Emerald aurora on obsidian */",
                f"#define UI_NEBULA_INDEX {names.index('NEBULA')}u         /* (FASE 2/5) skin: NEBULA */",
                f"#define UI_PLASMA_INDEX {names.index('PLASMA')}u         /* skin: PLASMA */",
                f"#define UI_ORGANIC_INDEX {names.index('ORGANIC')}u        /* skin: ORGANIC */",
                f"#define UI_RETRO_INDEX {names.index('RETRO')}u          /* skin: RETRO */",
                f"#define UI_ABYSSAL_INDEX {names.index('ABYSSAL')}u       /* ABYSSAL */",
                f"#define UI_IONBLOOM_INDEX {names.index('IONBLOOM')}u     /* ION BLOOM */",
                f"#define UI_COBALT_INDEX {names.index('COBALT')}u         /* (3.3.39) COBALT (HI-CON's slot) */",
                f"#define UI_SAKURA_INDEX {names.index('SAKURA')}u         /* (3.3.39) SAKURA (WRAITH's slot) */",
                f"#define UI_TUNDRA_INDEX {names.index('TUNDRA')}u         /* (3.3.39) TUNDRA (MINIMAL's slot) */",
                f"#define UI_GRAPHITE_INDEX {names.index('GRAPHITE')}u     /* (3.3.39) true black: steel + acid */",
                f"#define UI_OXIDE_INDEX {names.index('OXIDE')}u           /* (3.3.39) true black: rust + patina */",
                f"#define UI_ECLIPSE_INDEX {names.index('ECLIPSE')}u       /* (ETAPA XIP/TEMAS) true black: corona + lime */",
                f"#define UI_BW_GREY 0x{to565(BW_GREY):04x}u          /* MONO's one grey: DIM LINE RAISE LANE */",
                f"#define UI_PAL_TAG {PAL_TAG}u          /* stored id = UI_PAL_TAG + index; below 20: an old id */"]
        # (3.5) AMBER, ICE and VIOLET ARE GONE. They are retired in place rather than deleted from the table:
        # a saved settings record names a palette by its tagged index, so removing three rows would silently
        # turn every later theme into its neighbour (PAPER for a player who had VIOLET). The rows stay, they are
        # no longer selectable, and the menu walks UI_PAL_LIVE; a record saved as a retired one is read as the
        # live palette nearest to it in spirit and stored as that.
        # (ETAPA XIP/TEMAS) SAKURA AND PLASMA JOIN THEM, measured, not guessed: in CIELAB their five colours sit
        # a mean dE of 7.1 and 7.2 from ROSE (and at most 10.9 in any one colour for PLASMA), which is the same
        # look under two names. ROSE keeps the family -- it is the one the old ids RED and PINK migrate to -- and
        # each retired row maps to it, so a settings record that names them reads a theme, not its neighbour.
        RETIRED = {"AMBER": "ROSE", "ICE": "NORDIC", "VIOLET": "NEBULA",
                   "SAKURA": "ROSE", "PLASMA": "ROSE"}
        live = [i for i, p in enumerate(PALETTES) if p[0] not in RETIRED]
        slot = []
        for i, p in enumerate(PALETTES):
            j = names.index(RETIRED[p[0]]) if p[0] in RETIRED else i
            slot.append(live.index(j))
        out += [f"#define UI_NPAL_LIVE {len(live)}u   /* (ETAPA XIP/TEMAS) the palettes the menu offers: AMBER, ICE, VIOLET, SAKURA and PLASMA retired */",
                "static const uint8_t UI_PAL_LIVE[UI_NPAL_LIVE] = {" + ", ".join(map(str, live)) + "};",
                "static const uint8_t UI_PAL_SLOT[UI_NPALETTES] = {" + ", ".join(map(str, slot)) + "};   /* index -> live position */"]
        out += [f"#define UI_{k}_PCT {v}" for k, v in PCT.items()] + [f"#define UI_RAISE_PCT {RAISE_PCT}   /* SURF -> TEXT */"]
        out += [f"#define UI_REC_DARK 0x{to565(REC_DARK):04x}u", f"#define UI_REC_LIGHT 0x{to565(REC_LIGHT):04x}u",
                f"#define UI_QR_LIGHT 0x{to565(QR_LIGHT):04x}u", f"#define UI_QR_DARK 0x{to565(QR_DARK):04x}u",
                f"#define UI_CRASH_BG 0x{to565(CRASH_BG):04x}u", f"#define UI_CRASH_INK 0x{to565(CRASH_INK):04x}u", "",
                "/* the 20 palettes of earlier firmware: " + " ".join(OLD) + " */",
                "static const uint8_t UI_PALETTE_MIGRATE[20] = {" +
                ", ".join(str(names.index(OLD_TO_NEW[n])) for n in OLD) + "};", ""]
        Path(a.out).write_text("\n".join(out), newline="\n")   # LF: a tracked file is never CRLF (AGENTS.md 13)
    for f in fails:
        print("FAIL", f)
    if fails:
        sys.exit(1)


if __name__ == "__main__":
    main()
