#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(ETAPA 1) The resource map has a ceiling, and the one optimization this stage made is pinned down.

Two things are checked here, both from `build/felucca.elf` (a build artefact, so the test skips cleanly
wherever the target has not been built):

  1. `tools/resource_map.py --check` passes: .data+.bss inside 96 KiB, the pool's headroom at or above
     8 KiB, .lowbuf inside its window. That is the regression detector for memory, and it runs on the
     numbers the linker wrote, not on an estimate.
  2. The FM6 exp2 curve is stored the way ETAPA 1 left it: 2046 B of second differences in .text and the
     1025 decoded points in .bss. A change that puts the 4100-byte table back in flash costs the app slot
     2 KiB and would silently undo the widest margin this firmware has had -- so it fails here instead.

  python3 tests/resources_test.py            (skips without build/felucca.elf)
"""
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import memmap as _memmap  # noqa: E402  (3.3.40: the one place the flash map is stated)
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import memmap                   # (owner 2026-12-09) XIP_FLOOR, XIP_RECOMMENDED, XIP_IDEAL, XIP_TARGET: one place
XIP_FLOOR, XIP_RECOMMENDED, XIP_IDEAL = memmap.XIP_FLOOR, memmap.XIP_RECOMMENDED, memmap.XIP_IDEAL
ELF = os.path.join(ROOT, "build", "felucca.elf")
fails = []


def check(what, ok, detail=""):
    print(("%s  %s" % ("ok  " if ok else "FAIL", what)) + (("  " + detail) if detail else ""))
    if not ok:
        fails.append(what)


def main():
    if not os.path.exists(ELF):
        print("resources: no build/felucca.elf here, skipped (a host-only checkout)")
        return 0

    out = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "resource_map.py"),
                          "--check", "--json", os.path.join(ROOT, "build", "resources.json")],
                         capture_output=True, text=True)
    check("the resource map passes its ceilings (96 KiB RAM, 8 KiB pool spare, .lowbuf window)",
          out.returncode == 0, out.stdout.strip().splitlines()[-1] if out.stdout.strip() else out.stderr.strip())

    rp = os.path.join(ROOT, "build", "resources.json")
    rep = json.load(open(rp, encoding="utf-8")) if os.path.exists(rp) else {}
    ram = rep.get("ram", {})
    pool = rep.get("pool", {})
    flash = rep.get("flash", {})
    check("the map reports the RAM inside its budget (%s of %s B)" % (ram.get("data_bss"), ram.get("budget")),
          isinstance(ram.get("data_bss"), int) and ram["data_bss"] <= 96 * 1024)
    check("the map reports the pool headroom (%s B, floor %s)" % (pool.get("spare"), pool.get("floor")),
          isinstance(pool.get("spare"), int) and pool["spare"] >= 8 * 1024)
    # (2026-12-09) THIS CHECK DEMANDED THE BUG. It wanted 0x8E7BC, the app.bin of the vendor's V1.5 firmware, which
    # is what tools/resource_map.py used to read out of web/fm1pkg.js and print as "an app slot of 583 612 B": every
    # free-XIP figure it published was 694 B short and its floor was checked against the wrong budget
    # (docs/RELEASE_POLICY.md, "Una sola verdad"). 3.3.40 moved the slot to tools/memmap.py; this test kept asking for
    # the old constant, so it failed the moment the map was correct. It asks memmap now, and it refuses the vendor's
    # number, so the two cannot drift back together.
    check("the map reads the app slot from tools/memmap.py (%s B)" % flash.get("app_slot"),
          flash.get("app_slot") == _memmap.APP_SLOT and flash.get("app_slot") != 0x8E7BC)

    # the exp2 storage, by symbol: 2046 B of int16 differences in .text, 4100 B of points in .bss
    readelf = None
    for cand in ("readelf", os.path.join(os.environ.get("JIELI_TOOLCHAIN", ""), "bin", "pi32v2-linux-readelf"),
                 "llvm-readelf", "llvm-readelf.exe"):   # (FASE 1) a Windows host has LLVM's, not elfutils'
        try:
            subprocess.run([cand, "--version"], capture_output=True, check=True)
            readelf = cand
            break
        except Exception:
            continue
    syms = subprocess.run([readelf or "readelf", "-sW", ELF], capture_output=True, text=True).stdout
    secs = subprocess.run([readelf or "readelf", "-SW", ELF], capture_output=True, text=True).stdout
    by_num = {}
    for ln in secs.splitlines():
        m = ln.split()
        if len(m) >= 7 and m[0] == "[":
            pass
    # readelf -SW prints "[ 6] .bss  NOBITS ..."; the index carries the brackets only when < 10
    for ln in secs.splitlines():
        parts = ln.replace("[", " ").replace("]", " ").split()
        if len(parts) >= 3 and parts[0].isdigit() and parts[1].startswith("."):
            by_num[int(parts[0])] = parts[1]

    def sym(name):
        for ln in syms.splitlines():
            p = ln.split()
            if len(p) >= 8 and p[-1] == name:
                try:
                    return int(p[2]), by_num.get(int(p[6]), p[6])
                except ValueError:
                    return None, None
        return None, None

    size, sec = sym("FM6_EXP2_D2")
    # (FASE 2/5) the curves are three bits a change now: 1 023 points pack into 384 B, not 1 023 int8,
    # and the second differences went with them (that is what made room in the app slot in the first place)
    check("the exp2 differences are 384 B of .text (1 023 points, three bits a change)",
          size == 384 and sec == ".text", "%s B in %s" % (size, sec))
    size, sec = sym("fm6_exp2_tab")
    check("the decoded curve is 4100 B in .bss (1025 points, freed from the app slot)",
          size == 4100 and sec == ".bss", "%s B in %s" % (size, sec))
    size, sec = sym("FM6_EXP2")
    check("the old 4100-byte table is gone from flash", size is None,
          "FM6_EXP2 is back in %s (%s B)" % (sec, size) if size else "")
    size, sec = sym("SINE_D2")
    check("the sine is 384 B of differences in .text (1 025 points, three bits a change)",
          size == 384 and sec == ".text", "%s B in %s" % (size, sec))
    size, sec = sym("SINE")
    check("the decoded sine is 2050 B in .bss, where every caller reads it",
          size == 2050 and sec == ".bss", "%s B in %s" % (size, sec))

    # (FASE 3/7, floor relaxed by the owner 2026-12-09) THE XIP POLICY: 2 304 B is the EXCEPTIONAL absolute floor
    # (under 3 072 B a release is exceptional and its note must say so -- the floor is a relaxed gate, not memory
    # gained), 3 072 B the recommended reserve, 4 096 B the ideal, 8 192 B the target. The floor is enforced; the
    # bands are printed so the release says which one it is in instead of hiding it behind one "ok".
    windows = rep.get("regions", {})
    # (FASE 1/8 2026-12-01) NOINIT's floor is 0, and that is the design's own promise, not a lowered bar: the window
    # ends at 0x01C7FD50, where the boot info, the boot-state mailbox and the vector table live (firmware/app.ld), and
    # the linker ASSERTS that the no-init buffers end at or before it. docs/PERF_SECURITY_AUDIT.md measured 124 B free
    # in 2.5.0; the crash report and the four project slots have since taken them, so the margin this test asked for
    # (64 B) is one the project never promised and cannot have without dropping state that must survive a reset.
    # tools/mem_budget.py already carried the same window with floor 0; this is the two tools agreeing.
    for name, floor in (("XIP", XIP_FLOOR), ("RAM", 4096), ("POOL", 8192), ("LOWBUF", 1024), ("NOINIT", 0)):
        w = windows.get(name, {})
        check("window %s is above its floor (%s B free, floor %s)" % (name, w.get("free"), floor),
              isinstance(w.get("free"), int) and w["free"] >= floor)

    xip = windows.get("XIP", {}).get("free")
    check("window XIP keeps the %d B exceptional publication floor" % XIP_FLOOR,
          isinstance(xip, int) and xip >= XIP_FLOOR, "%s B free" % xip)
    if isinstance(xip, int):
        band = ("ideal (>= %d)" % XIP_IDEAL if xip >= XIP_IDEAL else
                "recommended (>= %d)" % XIP_RECOMMENDED if xip >= XIP_RECOMMENDED else
                "EXCEPTIONAL (>= %d, under the recommended %d)" % (XIP_FLOOR, XIP_RECOMMENDED))
        print("xip policy: %d B free -- %s" % (xip, band))

    print(fails and ("RESOURCES TEST FAILED (%d)" % len(fails)) or "resources: %d checks, 0 FAILED" % 14)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
