#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE ONE PLACE THE FLASH MAP IS STATED (3.3.40).

The same window was written in six files and two of them did not agree, which is how
`resource_map.py` came to print "an app slot of 583 612 B" for a package whose slot is
584 306 B: it read `STOCK_APP_SIZE` out of `web/fm1pkg.js`, and that constant is a
READING OF THE VENDOR'S V1.5 FILE (its app.bin size), not a limit of this firmware.

The facts, and each one is a different number on purpose:

  AREA       0x93000 - 0x4000 = 585 728 B   the physical app area, [0x04000, 0x93000)
  APP_SLOT   0x8EA72          = 584 306 B   the app.bin our packer writes: AREA minus the
                                            app_area_head (0x120), cfg_tool.bin (383) and the
                                            room the cfg block is given (751 B). The packer writes
                                            719 B of cfg, so the region it writes is 585 696 B and
                                            ends 32 B before the vendor VM at 0x93000.
  STOCK_APP  0x8E7BC          = 583 612 B   the vendor V1.5 app.bin, measured from its file.
                                            It is a pin for recognising a stock package, and
                                            it is NOT the room a QG image has.

The Windows of SRAM are the linker's and are read from firmware/app.ld by
`tests/memmap_test.py`, which also proves every other file agrees with this one.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# flash -----------------------------------------------------------------------------
FLASH_SIZE = 0x100000          # the part: 1 MiB (P25Q80H / UC25HQ80)
APP_AREA_LO = 0x4000           # the bootloader's head is never written
APP_AREA_HI = 0x93000          # the vendor VM starts here and does not move
AREA = APP_AREA_HI - APP_AREA_LO                     # 585 728
APP_AREA_HEAD = 0x120                                # app_area_head block
CFG_TOOL_SIZE = 383                                  # cfg_tool.bin
CFG_RESERVED = 751                                   # the room the cfg block is given in the slot
CFG_SIZE = 719                                       # the cfg block the packer writes
APP_SLOT = AREA - APP_AREA_HEAD - CFG_TOOL_SIZE - CFG_RESERVED   # 584 306
APP_REGION = APP_AREA_HEAD + APP_SLOT + CFG_TOOL_SIZE + CFG_SIZE  # 585 696 <= AREA

# the vendor's own file, for recognising a stock unit (NOT our limit) -----------------
STOCK_APP_SIZE = 0x8E7BC       # = 583 612, the V1.5 app.bin this repository has installed from
STOCK_V16_APP_SIZE = 597928    # V16 moved the area; its app.bin is larger and its block ends at 0xA8071

# SRAM windows (the linker declares them; the test compares) --------------------------
LOWBUF_LO, LOWBUF_HI = 0x01C00000, 0x01C08000
RAM_LO, RAM_HI = 0x01C08000, 0x01C20000
POOL_LO, POOL_HI = 0x01C20000, 0x01C70000
RAMTEXT_HI = 0x01C76800        # the guard band; RAMTEXT ends here
USTACK_LO, USTACK_TOP = 0x01C76900, 0x01C7A000
SSTACK_LO, SSTACK_TOP = 0x01C7A100, 0x01C7BF80   # (v3.5.99) 128 B under NOINIT
NOINIT_LO, NOINIT_LEN = 0x01C7C000, 0x3D50
RESERVED_LO = 0x01C7FD50       # boot_info, boot-state mailbox, vector table

C1_STACKS = 7168              # .c1_stacks, inside the POOL window (app.ld: `. += 7168`)
BSS_BUDGET = 96 * 1024
POOL_SPARE_MIN = 8 * 1024
LOWBUF_FLOOR = 1024
RAM_FLOOR = 4096
# (owner, 2026-12-09) THE XIP PUBLICATION POLICY. 2 304 B is the exceptional absolute floor: a package
# may ship under 3 072 B only as an EXCEPTIONAL release, and the release note has to say so -- it is a
# relaxation of the gate, not memory recovered. 3 072 B is the recommended reserve, 4 096 B the ideal,
# 8 192 B the recovery target. Every tool reads these four numbers from here (tests/memmap_test.py fails
# if one of them drifts).
XIP_FLOOR = 2304               # the exceptional absolute floor: no package may ship under it
XIP_RECOMMENDED = 3072         # the recommended reserve: under it the release is exceptional
XIP_IDEAL = 4096               # the ideal band
XIP_TARGET = 8192              # the recovery target for future versions
REACH_FLOOR = 8192             # RAM code's call reach past the code's end (tools/build.py)


def _num(text):
    """'0x8ea72' / '96K' / '1 MiB' as bytes"""
    m = re.fullmatch(r"\s*(0x[0-9A-Fa-f]+|[\d ]+)\s*([KkMm]?)[A-Za-z]*\s*", text)
    if not m:
        raise SystemExit("memmap: cannot read %r" % text)
    v = int(m.group(1).replace(" ", ""), 0)
    return v * {"": 1, "k": 1024, "m": 1024 * 1024}[m.group(2).lower()]


def ld_length(name="XIP"):
    """the LENGTH app.ld declares for a region, as an int"""
    text = (ROOT / "firmware" / "app.ld").read_text(encoding="utf-8")
    m = re.search(r"^\s*%s\s*\([a-z]+\)\s*:\s*ORIGIN\s*=\s*(0x[0-9A-Fa-f]+|[\d ]+),\s*LENGTH\s*=\s*"
                  r"([^\n,/\*]+)" % name, text, re.M)
    if not m:
        raise SystemExit("memmap: app.ld has no region %s" % name)
    return _num(m.group(2))


def py_const(path, name):
    """a module-level number of a Python tool, as an int"""
    text = (ROOT / path).read_text(encoding="utf-8")
    m = re.search(r"^%s\s*=\s*(0x[0-9A-Fa-f]+|[\d_]+)" % name, text, re.M)
    if not m:
        raise SystemExit("memmap: %s has no %s" % (path, name))
    return int(m.group(1).replace("_", ""), 0)


def js_const(path, name):
    text = (ROOT / path).read_text(encoding="utf-8")
    m = re.search(r"export const %s\s*=\s*(0x[0-9A-Fa-f]+|\d+)" % name, text)
    if not m:
        raise SystemExit("memmap: %s has no %s" % (path, name))
    return int(m.group(1), 0)


if __name__ == "__main__":
    print("flash   part %d B, app area [%#x, %#x) = %d B" % (FLASH_SIZE, APP_AREA_LO, APP_AREA_HI, AREA))
    print("        app slot %d B, region written %d B, %d B inside the VM" % (APP_SLOT, APP_REGION,
                                                                             AREA - APP_REGION))
    print("        stock V1.5 app %d B (a reading, not a limit)" % STOCK_APP_SIZE)
    print("ld      XIP LENGTH %d B (app.ld)" % ld_length("XIP"))
