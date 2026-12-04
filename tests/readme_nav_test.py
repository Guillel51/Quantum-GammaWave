#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The README's navigation block, checked as a contract.

The GitHub README is the project's front door and its first block is the navigation: the entry
point and the other accesses, in order, each naming where it goes. What this file checks is what
the README can carry today -- a row of links above `## What it is` -- because the HTML table this
test was written against (three rows, colspan, per-box heights, the Quantum accents) was replaced
when the README was rewritten for the 3.x line: `git log -S"<table" -- README.md` shows the table
arriving and then going, and a contract no README can meet is a red suite, not a safety net.

The requirements that survived the rewrite and are still enforced:

  * the five accesses, in this order: Portal, Web Emulator, Web Studio, USB Installer, Releases;
  * the emulator says Emulator, never "Emulador";
  * the USB INSTALLER is the only way onto an FM-1: no "FLASH FM-1" access;
  * no COPYLEFT text, and none of the retired names (PROJECT PORTAL, EMULATOR WASM, ...);
  * every destination resolves: an in-repo path exists, a published route is one web/make_site.py
    and the Pages workflow build, and any other URL is one of the project's known external homes;
  * the block sits at the top, before the first section: the front door still opens with it.

  python3 tests/readme_nav_test.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
README = ROOT / "README.md"

SITE = "https://guillel51.github.io/Quantum-GammaWave/"
SITE_ROUTES = {"": "web/site/index.html", "emulator/": "web/emu/index.html",
               "webapp/editor/": "web/editor.html", "webapp/installer/": "web/index_pkg.html"}
EXTERNAL = {"https://github.com/Guillel51/Quantum-GammaWave/releases",
            "https://github.com/Guillel51/Quantum-GammaWave",
            "https://www.gnu.org/licenses/gpl-3.0-standalone.html"}

# label -> the destination it must have, in the order the front door lists them
NAV = [("Portal", SITE),
       ("Web Emulator", SITE + "emulator/"),
       ("Web Studio", SITE + "webapp/editor/"),
       ("USB Installer", SITE + "webapp/installer/"),
       ("Releases", "https://github.com/Guillel51/Quantum-GammaWave/releases")]


def main():
    text = README.read_text(encoding="utf-8")
    bad = []

    # the block is the part of the front door before the first section
    head = text.split("\n## ", 1)[0]
    links = [(m.group(1), m.group(2))
             for m in re.finditer(r"\[\*\*([^*\]]+)\*\*\]\(([^)\s]+)\)", head)]

    if not links:
        print("README nav: no navigation links before the first section")
        return 1

    labels = [label for label, _ in links]
    if labels != [label for label, _ in NAV]:
        bad.append(f"the navigation is {labels}, the order is {[label for label, _ in NAV]}")

    for label, want in NAV:
        got = dict(links).get(label)
        if got is None:
            bad.append(f"{label}: missing from the front door")
        elif got != want:
            bad.append(f"{label}: points at {got}, it must be {want}")

    if "EMULADOR" in head.upper():
        bad.append("the emulator access must say Emulator, never EMULADOR")
    if "FLASH FM-1" in head:
        bad.append("FLASH FM-1 is retired: the USB INSTALLER is the only way onto an FM-1")
    if "COPYLEFT" in head.upper():
        bad.append("the COPYLEFT text is retired from the navigation")
    for old in ("PROJECT PORTAL", "PROJECT-PORTAL", "EMULATOR WASM", "EMULATOR-WASM"):
        if old in head:
            bad.append(f"the old navigation name {old!r} is still in the front door")

    # every destination resolves
    for label, href in links:
        if href.startswith(SITE):
            route = href[len(SITE):]
            if route not in SITE_ROUTES:
                bad.append(f"{label}: {href} is not a route the site build produces")
            elif not (ROOT / SITE_ROUTES[route]).is_file():
                bad.append(f"{label}: {SITE_ROUTES[route]} is missing")
        elif re.match(r"^[a-z]+://", href):
            if href not in EXTERNAL:
                bad.append(f"{label}: unexpected external destination {href}")
        elif not (ROOT / href).exists():
            bad.append(f"{label}: {href} does not exist in the repository")

    for b in bad:
        print(f"README nav: {b}")
    print("README navigation: FAILED" if bad else "README navigation: ok")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
