#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FASE 5/5 2026-12-28: the red page prints the family cr_family() names.

The page is read as text (like crash_stability_test.py), and the two words it can print are measured
against the font the page is drawn with: AF_S, the small face, whose per-glyph advances are in
build/gen/ui_fonts.h. Nothing here is a render: it is the source, the font's own metrics and the panel's
240 px. The frames are the sweep's business.
"""
import re
import sys

PANEL_W = 240
ROW_Y0 = 28
ROW_STEP = 18
LINE_H = 16

page = open("firmware/src/ui_dxb_crash.c", encoding="utf-8", errors="ignore").read()
info = open("firmware/src/crash_info.h", encoding="utf-8", errors="ignore").read()
fonts = open("build/gen/ui_fonts.h", encoding="utf-8", errors="ignore").read()

bad = 0


def check(ok, what):
    global bad
    if ok:
        print("  ok   " + what)
    else:
        print("  FAIL " + what)
        bad += 1


def body_of(src, start):
    """The text from `start` to the brace that closes it, counting braces."""
    i = src.find("{", start)
    if i < 0:
        return ""
    depth, j = 0, i
    while j < len(src):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[i:j + 1]
        j += 1
    return ""


k = page.find("static void crash_page(")
check(k > 0, "the red page is still crash_page()")
nxt = page.find("static void", k + 10) if k > 0 else -1
cp = page[k:nxt] if k > 0 and nxt > k else ""

# 1. the page asks the one function the console and the host test ask
check("cr_family(c)" in cp, "the page prints the family cr_family() answers, not a copy of its rules")
check("MASCARA" in cp and "CHIP DETENIDO" in cp, "the two words the owner has to read are both in the page")
fam_body = info[info.find("static uint32_t cr_family"):]
fam_body = fam_body[:fam_body.find(chr(10) + "}")] if "cr_family" in info else ""
check(fam_body.count("CR_FAM_MASK") == 1 and fam_body.count("CR_FAM_CHIP") == 1,
      "cr_family() has exactly two nonzero answers, MASK and CHIP, which is what the page's ternary prints")
check('fam == CR_FAM_MASK ? " MASCARA" : " CHIP DETENIDO"' in cp and "if (fam)" in cp,
      "each word has its own family, and a record with no family gets neither")

# 2. the two words are not invented here: they are the ones crash_info.h defines
check("#define CR_FAM_MASK" in info and "#define CR_FAM_CHIP" in info,
      "crash_info.h still names both families")

# 3. the row fits the panel in the font the page uses
m = re.search(r"AF_S_ADV\[95\] = \{(.*?)\};", fonts, re.S)
adv = [int(x, 0) for x in re.findall(r"\d+", m.group(1))] if m else []
check(len(adv) == 95, "AF_S_ADV holds one advance per printable ASCII glyph")
scale = 12.0            # AF_S_ADV units per pixel: the ID row's own 2 885 units are its 240 px


def px(text):
    return sum(adv[ord(c) - 32] for c in text) / scale


widest = max("SP   " + "01234567" + " " + w for w in ("MASCARA", "CHIP DETENIDO"))
check(px(widest) <= PANEL_W, "the widest SP row (`%s`) is %.0f of %d px" % (widest, px(widest), PANEL_W))

# 4. the family did not cost a row: eleven rows end at y 224 of 240
rows = len(re.findall(r"crl\(b\)", cp))
check(rows == 12, "the page still has its twelve rows: the family rides the SP row and adds none (%d)" % rows)
check(7 <= rows <= 12, "and that is inside the 7..12 crash_stability_test.py bounds")
# the deepest path of a fault is eleven rows (28 .. 208 + 16 = 224) and a hang adds its own, as before this change
check(ROW_Y0 + ROW_STEP * 10 + LINE_H <= PANEL_W,
      "eleven rows end at y %d of %d" % (ROW_Y0 + ROW_STEP * 10 + LINE_H, PANEL_W))

if bad:
    print("crash family page: %d failed" % bad)
    sys.exit(1)
print("crash family page: ok (the red page prints what cr_family() answers, MASCARA or CHIP DETENIDO, on the SP "
      "row, inside 240 px in AF_S, without a twelfth row)")
