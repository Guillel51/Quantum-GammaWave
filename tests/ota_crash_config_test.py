#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/6 2026-12-26) THE FLAG THAT WAS ON AND STILL GAVE NOTHING.

The defect this test exists for, measured on the AC791N ELF of commit 61debdad: the 0x14 branch was in the image
(ota.c's `#if FELUCCA_OTA_CRASH` sees its own default of 1) and every reply carried status 1 and 8 bytes. The record
was never copied, because the copy lives in felucca.c behind `#if FELUCCA_OTA_CRASH`, felucca.c includes ota.c BELOW
that block, and at that point the macro did not exist yet. `#if UNDEFINED_MACRO` is 0, silently. So a unit with the
feature "on" would answer "no record" forever while .noinit held one.

What this test holds, over the source (class: host, static):

  1. felucca.c defines the FELUCCA_OTA_CRASH default ABOVE its `#if FELUCCA_OTA_CRASH` use -- the ordering is the
     whole bug, so it is checked by offset, not by presence;
  2. the value is 1 (the record over SysEx is in the shipped build);
  3. that block defines OTA_CRASH_COPY, copies only when the magic matches, and returns sizeof(fm1_crash_t), the
     width 0x14 sends;
  4. ota.c keeps its own default, so the portable host build (tests/ota_crash_test.c) still compiles alone;
  5. ota_rbuf is declared aligned(4), because the copy moves words into it.

Proved able to fail: five samples (the default moved below its use, the value at 0, the copy without its magic check,
ota.c without its own default, ota_rbuf without the alignment) must each be rejected.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FELUCCA = ROOT / "firmware" / "src" / "felucca.c"
OTA = ROOT / "firmware" / "src" / "ota.c"
HEADER = ROOT / "firmware" / "hal" / "fm1_crash.h"

DEFAULT_BLOCK = re.compile(r"#ifndef FELUCCA_OTA_CRASH\s*\n(?:[^\n]*\n)*?#define FELUCCA_OTA_CRASH (\d)\s*\n#endif\s*\n")


def check(fel, ota, header):
    bad = []
    # a LINE, not a mention: the comments in these files quote both directives, and a `find` on the substring read a
    # comment as the block (the first version of this test accepted exactly the defect it was written for)
    default = re.search(r"^#ifndef FELUCCA_OTA_CRASH$", fel, re.M)
    use = re.search(r"^#if FELUCCA_OTA_CRASH$", fel, re.M)
    default = default.start() if default else -1
    use = use.start() if use else -1
    if default < 0:
        bad.append("felucca.c does not define the FELUCCA_OTA_CRASH default")
    if use < 0:
        bad.append("felucca.c has no `#if FELUCCA_OTA_CRASH` block for the copy")
    if default >= 0 and use >= 0 and default > use:
        bad.append("the default is BELOW the block that needs it: `#if <undefined>` is 0 and the copy is dropped")
    m = DEFAULT_BLOCK.search(fel)
    if not m:
        bad.append("felucca.c does not define FELUCCA_OTA_CRASH to a number")
    elif m.group(1) != "1":
        bad.append("the shipped value is %s, not 1: 0x14 answers no-record by construction" % m.group(1))
    if use < 0 or "OTA_CRASH_COPY" not in fel[use:]:
        bad.append("the block does not define OTA_CRASH_COPY, so ota.c builds its stub")
    # (FASE 1/6, second half) the copy itself lives in hal/fm1_crash.h now: tests/crash_copy_test.c drives it there,
    # and felucca.c only names it. Both halves are checked, because a delegation to a function nobody wrote compiles
    # into a link error at best and a stub at worst.
    if "#define ota_crash_copy(dst) fm1_crash_copy_out(dst)" not in fel:
        bad.append("felucca.c's ota_crash_copy does not call fm1_crash_copy_out")
    if "fm1_crash_copy_out" not in header:
        bad.append("hal/fm1_crash.h has no fm1_crash_copy_out: the firmware's copy has nowhere to come from")
    if "return (int)sizeof(fm1_crash_t);" not in header:
        bad.append("the copy does not return sizeof(fm1_crash_t): 0x14 would send the wrong width")
    if "fm1_crash.magic != FM1_CRASH_MAGIC" not in header:
        bad.append("the copy does not check the magic: an empty .noinit would be sent as a record")
    if "#ifndef FELUCCA_OTA_CRASH" not in ota:
        bad.append("ota.c lost its own default: the portable host build (tests/ota_crash_test.c) stops compiling")
    i = ota.find("static uint8_t ota_rbuf[")
    if i < 0 or "aligned(4)" not in ota[i:ota.find(";", i) + 1]:
        bad.append("ota_rbuf is not declared aligned(4) and the copy writes words into it")
    return bad


def samples(fel, ota, header):
    """the six defects, each one a real way to break the same feature"""
    m = DEFAULT_BLOCK.search(fel)
    out = {}
    if m:
        cut = fel.replace(m.group(0), "", 1)
        # below the copy's own #endif: the block that builds the record is read before the macro exists, which is the
        # defect, and inserting it right before the block would be the CORRECT order and a useless sample
        i = cut.index("OTA_CRASH_COPY")
        j = cut.index("\n#endif", i) + len("\n#endif\n")
        out["the default moved below its use"] = (cut[:j] + m.group(0) + cut[j:], ota, header)
    out["the value set to 0"] = (fel.replace("#define FELUCCA_OTA_CRASH 1", "#define FELUCCA_OTA_CRASH 0", 1),
                                 ota, header)
    out["the copy without its magic check"] = (
        fel, ota, header.replace("if (fm1_crash.magic != FM1_CRASH_MAGIC)\n        return 0;", "", 1))
    out["ota.c without its own default"] = (fel, ota.replace("#ifndef FELUCCA_OTA_CRASH", "#if 1", 1), header)
    out["ota_rbuf not aligned"] = (fel, ota.replace(" __attribute__((aligned(4)))", "", 1), header)
    out["felucca.c without the delegation"] = (fel.replace("#define ota_crash_copy(dst) fm1_crash_copy_out(dst)", "#define ota_crash_copy(dst) 0", 1),
                                               ota, header)
    return out


def main():
    fel, ota = FELUCCA.read_text(errors="ignore"), OTA.read_text(errors="ignore")
    header = HEADER.read_text(errors="ignore")
    bad = check(fel, ota, header)
    if bad:
        for b in bad:
            print("FAIL  " + b)
        return 1
    for name, (f, o, h) in samples(fel, ota, header).items():
        if f == fel and o == ota and h == header:
            print("FAIL  the sample %r did not change the source: the test is stale" % name)
            return 1
        if not check(f, o, h):
            print("FAIL  the checker accepts the sample %r" % name)
            return 1
    print("ota crash config: the default is read before the block that needs it, the copy is there with the right "
          "width and magic, and six samples are rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
