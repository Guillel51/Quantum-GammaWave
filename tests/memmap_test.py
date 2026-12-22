#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""One truth for the flash map: prove that every file states the same limits.

(3.3.40) The same window lived in six files and two numbers were being used as if they
meant the same thing. `resource_map.py` read `STOCK_APP_SIZE` (0x8E7BC, the app.bin of the
VENDOR's V1.5 file, a reading of a stock package) and printed it as "an app slot of
583 612 B", while the packer writes a slot of 0x8EA72 = 584 306 B. Every XIP figure that
script produced was 694 B short, and its 2 048 B floor was checked against the wrong budget.

This test fails if any of them drifts again. It needs no build: it reads the sources.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import memmap          # noqa: E402
import budget          # noqa: E402
import fm1pkg_make     # noqa: E402
import resource_map    # noqa: E402

bad = []
CHECKS = 0


def ck(name, ok, detail=""):
    global CHECKS
    CHECKS += 1
    print("%-58s %s %s" % (name, "ok" if ok else "FAIL", detail))
    if not ok:
        bad.append(name)


def main():
    # The area and the slot, derived once and used everywhere.
    ck("area is the window between 0x4000 and 0x93000", memmap.AREA == 585728, "%d B" % memmap.AREA)
    ck("app slot is the area minus what the package wraps", memmap.APP_SLOT == 584306,
       "%d B" % memmap.APP_SLOT)
    ck("the region written ends inside the vendor VM", memmap.APP_REGION <= memmap.AREA,
       "%d <= %d" % (memmap.APP_REGION, memmap.AREA))
    ck("app.ld XIP LENGTH is the app slot", memmap.ld_length("XIP") == memmap.APP_SLOT,
       "%d" % memmap.ld_length("XIP"))
    ck("fm1pkg_make writes the app slot", fm1pkg_make.APP_SLOT == memmap.APP_SLOT,
       "%d" % fm1pkg_make.APP_SLOT)
    ck("fm1pkg_make's image is the area's top", fm1pkg_make.FLASH_SIZE == memmap.APP_AREA_HI)
    ck("fm1pkg_make's loader window is the area", (fm1pkg_make.LDR_APP_LO, fm1pkg_make.LDR_APP_HI)
       == (memmap.APP_AREA_LO, memmap.APP_AREA_HI))
    src = (ROOT / "tools" / "build.py").read_text(encoding="utf-8")
    ck("build.py imports APP_SLOT instead of keeping one", "APP_SLOT = fm1pkg_make.APP_SLOT" in src)
    # (2026-12-22) THE NUMBER TO COMPARE IS THE PACKER'S SLOT, NOT THE REGION. budget.py:48 states it: the packer
    # writes an app.bin of APP_SLOT (584 306 B) inside a 585 728 B region, and the XIP budget is what the image may
    # occupy, so the row was failing against the right constant with the wrong name. Neither limit moved.
    ck("budget.py counts the packer's app slot", budget.APP_AREA == memmap.APP_SLOT, "%d" % budget.APP_AREA)
    ck("budget.py's RAM budget is memmap's", budget.memmap.BSS_BUDGET == memmap.BSS_BUDGET, "%d" % budget.memmap.BSS_BUDGET)
    ck("budget.py's LOWBUF window is the linker's", budget.LOW_CAP == memmap.LOWBUF_HI - memmap.LOWBUF_LO,
       "%d" % budget.LOW_CAP)
    ck("budget.py's POOL budget keeps the c1 stacks out of it",
       budget.POOL_CAP == memmap.POOL_HI - memmap.POOL_LO - memmap.C1_STACKS, "%d" % budget.POOL_CAP)
    ck("budget.py reads NOINIT's window from memmap", "memmap.NOINIT_LEN" in
       (ROOT / "tools" / "budget.py").read_text(encoding="utf-8"))
    ck("resource_map uses the slot, not a stock reading", resource_map.app_slot() == memmap.APP_SLOT,
       "%s" % resource_map.app_slot())

    # The floors: one value, three files that must agree.
    r = budget.RESERVE
    ck("floor XIP", r["xip"] == memmap.XIP_FLOOR, "%d" % r["xip"])
    ck("floor reach", r["reach"] == memmap.REACH_FLOOR, "%d" % r["reach"])
    ck("floor RAM", r["ram"] == memmap.RAM_FLOOR, "%d" % r["ram"])
    ck("floor LOWBUF", r["lowbuf"] == memmap.LOWBUF_FLOOR, "%d" % r["lowbuf"])
    ck("floor POOL", r["pool"] == memmap.POOL_SPARE_MIN, "%d" % r["pool"])
    ck("resource_map's XIP floor", resource_map.FLOORS["XIP"] == memmap.XIP_FLOOR)
    ck("resource_map's POOL floor", resource_map.FLOORS["POOL"] == memmap.POOL_SPARE_MIN)
    ck("resource_map's LOWBUF floor", resource_map.FLOORS["LOWBUF"] == memmap.LOWBUF_FLOOR)
    ck("resource_map's RAM floor", resource_map.FLOORS["RAM"] == memmap.RAM_FLOOR)

    # The stock pin belongs to the vendor's file and is named as such.
    js = memmap.js_const("web/fm1pkg.js", "STOCK_APP_SIZE")
    ck("web pins the vendor's V1.5 app size", js == memmap.STOCK_APP_SIZE, "%d" % js)
    ck("the stock pin is not our slot", js != memmap.APP_SLOT)
    ck("memmap says the pin is a reading, not a limit", "reading" in memmap.__doc__.lower())

    # SRAM windows the linker declares.
    ck("app.ld RAM window", memmap.ld_length("RAM") == memmap.RAM_HI - memmap.RAM_LO)
    ck("app.ld POOL window", memmap.ld_length("POOL") == memmap.POOL_HI - memmap.POOL_LO)
    ck("app.ld LOWBUF window", memmap.ld_length("LOWBUF") == memmap.LOWBUF_HI - memmap.LOWBUF_LO)
    ck("app.ld NOINIT window", memmap.ld_length("NOINIT") == memmap.NOINIT_LEN)
    ck("NOINIT leaves the reserved tail alone",
       memmap.NOINIT_LO + memmap.NOINIT_LEN <= memmap.RESERVED_LO,
       "%#x <= %#x" % (memmap.NOINIT_LO + memmap.NOINIT_LEN, memmap.RESERVED_LO))

    # The policy document quotes these numbers; it must not quote others.
    pol = (ROOT / "docs" / "RELEASE_POLICY.md").read_text(encoding="utf-8")
    ck("release policy states 584 306", "584 306" in pol)
    ck("release policy states the 2 304 exceptional floor", "2 304" in pol)
    ck("release policy states the recommended 3 072", "3 072" in pol)
    ck("the policy bands are ordered", memmap.XIP_FLOOR < memmap.XIP_RECOMMENDED
       < memmap.XIP_IDEAL < memmap.XIP_TARGET,
       "%d < %d < %d < %d" % (memmap.XIP_FLOOR, memmap.XIP_RECOMMENDED, memmap.XIP_IDEAL, memmap.XIP_TARGET))
    ck("budget.py reads the floor from memmap", "memmap.XIP_FLOOR" in
       (ROOT / "tools" / "budget.py").read_text(encoding="utf-8"))
    ck("tests/xip_gate.py reads the floor from memmap", "memmap.XIP_FLOOR" in
       (ROOT / "tests" / "xip_gate.py").read_text(encoding="utf-8"))
    ck("tests/resources_test.py reads the floor from memmap", "memmap.XIP_FLOOR" in
       (ROOT / "tests" / "resources_test.py").read_text(encoding="utf-8"))
    print("memmap: %d checks, %d failed" % (CHECKS, len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
