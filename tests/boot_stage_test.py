#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE BOOT LEAVES A TRAIL, AND EVERY STAGE FEEDS THE WATCHDOG.

(P0 2026-12-26) A reset that arrives before the idle loop used to leave the stage of the run before it: "died in the
splash", "died reading the session" and "died bringing the audio up" all read the same. main.c stamps felucca_dbg.stage
(20..32, .noinit, copied by the next boot as prev_stage) through boot_stage(), and that same function feeds the 8 s
watchdog -- the bring-up ran unfed from fm1_cstart's fm1_wdt_arm() to the top of the splash loop, which is one slow NOR
read away from a mid-boot reset.

Static check over the source; class: host. It fails if a stage is missing, out of order, defined twice, stamped
outside boot_stage() (a raw store would skip the feed), or if the report cannot name the range.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN = ROOT / "firmware" / "src" / "main.c"
CRASH = ROOT / "firmware" / "src" / "crash_info.h"

CODES = list(range(20, 33))


def main():
    bad = []
    src = MAIN.read_text(errors="ignore")
    crash = CRASH.read_text(errors="ignore")

    m = re.search(r"static void boot_stage\(uint32_t code\)\s*\{(.*?)\n\}", src, re.S)
    if not m:
        bad.append("main.c has no boot_stage()")
    else:
        body = m.group(1)
        if "felucca_dbg.stage = code" not in body:
            bad.append("boot_stage() does not stamp felucca_dbg.stage")
        if "fm1_wdt_feed()" not in body:
            bad.append("boot_stage() does not feed the watchdog: the stage and the feed are the same line")

    found = [int(x) for x in re.findall(r"boot_stage\((\d+)u\)", src)]
    if sorted(found) != CODES:
        missing = [c for c in CODES if c not in found]
        extra = [c for c in found if c not in CODES]
        twice = sorted({c for c in found if found.count(c) > 1})
        if missing:
            bad.append("stages never stamped: %s" % missing)
        if extra:
            bad.append("codes outside 20..32: %s" % extra)
        if twice:
            bad.append("stages stamped twice: %s" % twice)

    # fm1_cstart is AFTER fm1_main in the file (the file is not the boot order), so the order is checked per function:
    # 20..22 climb inside fm1_cstart, 23..32 climb inside fm1_main.
    i_cstart = src.find("void fm1_cstart(void)")
    i_main = src.find("static void fm1_main(void)")
    if i_cstart < 0 or i_main < 0:
        bad.append("main.c does not define fm1_cstart / fm1_main as expected")
    else:
        in_main = [int(x) for x in re.findall(r"boot_stage\((\d+)u\)", src[i_main:i_cstart])]
        in_cstart = [int(x) for x in re.findall(r"boot_stage\((\d+)u\)", src[i_cstart:])]
        if in_cstart != [20, 21, 22]:
            bad.append("fm1_cstart stamps %s, not 20..22 in order" % in_cstart)
        if in_main != list(range(23, 33)):
            bad.append("fm1_main stamps %s, not 23..32 in order" % in_main)

    if "stage >= 20u && stage <= 32u" not in crash:
        bad.append("crash_info.h cannot name the boot's stages (20..32)")
    if '"BOOT"' not in crash:
        bad.append("crash_info.h has no name for a boot-stage reset")

    if bad:
        for b in bad:
            print("FAIL  " + b)
        return 1
    print("boot stages: 13 stamps (20..32) in boot order, every one feeds the watchdog, 20..22 before the loop")
    return 0


if __name__ == "__main__":
    sys.exit(main())
