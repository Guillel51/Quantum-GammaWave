#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The fault report names the build that drew it.

(2026-12-10) A unit showed the second page of the crash report and the addresses could not be resolved: they fell
between instructions of the ELF that CI had built from 6a78363c, so the firmware on the unit was not that one, and
the photo carried nothing that said which one it was. The first page now titles itself `CRASH <version>`, built
from FELUCCA_VERSION -- the string the splash already prints, so no new text enters the image.

This test holds the contract: the title is composed from FELUCCA_VERSION and the old fixed title is gone. It reads
the source, so it runs anywhere; it does not draw.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def main():
    main_c = (ROOT / "firmware" / "src" / "main.c").read_text(errors="ignore")
    crash_c = (ROOT / "firmware" / "src" / "ui_dxb_crash.c").read_text(errors="ignore")
    felucca_c = (ROOT / "firmware" / "src" / "felucca.c").read_text(errors="ignore")
    version = re.search(r'#define\s+FELUCCA_VERSION\s+"(v[0-9][^"]*)"', felucca_c)
    if not version:
        print("crash title: FELUCCA_VERSION not found in firmware/src/felucca.c")
        return 1
    if '"CRASH " FELUCCA_VERSION' not in main_c and '"CRASH " FELUCCA_VERSION' not in crash_c:
        print('crash title: neither main.c nor ui_dxb_crash.c builds the title as "CRASH " FELUCCA_VERSION')
        return 1
    if "GAMMAWAVE CRASH" in main_c or "GAMMAWAVE CRASH" in crash_c:
        print("crash title: the fixed GAMMAWAVE CRASH title is still present")
        return 1
    print("crash title: the report's title carries %s" % version.group(1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
