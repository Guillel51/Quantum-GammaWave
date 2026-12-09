#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 3.5) THE XIP DOOR: nothing commits more image than the snapshot says it may.

`tools/xip_audit.py` writes the snapshot (every symbol's size, every section's size); this script compares the image
the build just produced against `tests/xip_snapshot.json` and fails when

  * `.text` grew by more than ALLOW_BYTES (the noise of a rebuild is zero: the toolchain is fixed), or
  * any section that must not grow (`.data`, `.bss`, `.pool`, `.lowbuf`, `.noinit`, `.ram_text`) grew by one byte,
  * or the XIP margin below the image floor (2 048 B free, docs/RELEASE_POLICY.md) is gone.

A change that wins XIP is welcome: it passes, prints the win, and the snapshot is updated by hand with
`tools/xip_audit.py --save tests/xip_snapshot.json` in the same commit, so the next release is measured against it.

  xip_gate.py [--snapshot tests/xip_snapshot.json] [--elf build/felucca.elf] [--update]

Exit status: 0 pass, 1 a budget broke, 2 the snapshot is missing.
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import memmap                   # (owner 2026-12-09) the one place the floors are stated
GROW_ONLY_DOWN = (".data", ".bss", ".pool", ".lowbuf", ".noinit", ".ram_text", ".c1_stacks")
ALLOW_BYTES = 0                          # .text may not grow at all without a new snapshot
RESERVE = memmap.XIP_FLOOR               # (owner 2026-12-09) the EXCEPTIONAL publication floor, read from
                                         # tools/memmap.py: a package under 3 072 B ships only as an exceptional
                                         # release, and the note says so. This is a relaxed gate, not memory gained.
EMERGENCY = memmap.XIP_FLOOR             # .. the same number: no package may ship under it, ever
IDEAL = memmap.XIP_IDEAL                             # .. and the ideal when the budget allows it (reported, not enforced)


def snapshot(elf):
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "xip_audit.py"), "--elf", str(elf), "--json"],
                         capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("xip_gate: xip_audit failed:\n" + out.stderr)
    line = out.stdout.strip().splitlines()[-1]
    return json.loads(line)


def xip_window():
    """the app window's free/used bytes, from the map the build just wrote (resource_map.py -> resources.json)"""
    path = ROOT / "build" / "resources.json"
    if not path.exists():
        return None
    try:
        return json.loads(path.read_text()).get("regions", {}).get("XIP")
    except (ValueError, OSError):
        return None


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--snapshot", default=str(ROOT / "tests" / "xip_snapshot.json"))
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--update", action="store_true", help="write the snapshot from this build")
    a = ap.parse_args(argv)
    # (v3.3.24) A STALE IMAGE IS A WRONG MEASUREMENT, NOT A SMALL ONE. tools/resource_map.py takes the XIP line
    # from build/felucca.bin, and copying only the ELF out of a CI artefact leaves the bin of an older build
    # behind: that is how v3.3.23 passed this gate at 3 122 B free while its own image left 1 822. Refuse to
    # print a number that cannot belong to this ELF.
    elf_p, bin_p = Path(a.elf), ROOT / "build" / "felucca.bin"
    if elf_p.exists() and bin_p.exists() and bin_p.stat().st_mtime < elf_p.stat().st_mtime:
        print(f"xip_gate: build/felucca.bin is older than {elf_p.name}: the XIP line would describe another image. "
              f"Copy the bin that came with the ELF (same artefact) and run again.")
        return 1
    snap = snapshot(a.elf)
    if a.update:
        Path(a.snapshot).write_text(json.dumps(snap, indent=1, sort_keys=True) + "\n")
        print(f"xip_gate: snapshot written to {a.snapshot}")
        return 0
    path = Path(a.snapshot)
    if not path.exists():
        print(f"xip_gate: no snapshot at {path}: write it with --update")
        return 2
    old = json.loads(path.read_text())
    bad = []
    for name, size in snap["sections"].items():
        was = old["sections"].get(name, size)
        if name in GROW_ONLY_DOWN and size > was:
            bad.append(f"{name} grew {size - was:+d} B ({was} -> {size})")
    was = old["sections"].get(".text", 0)
    now = snap["sections"].get(".text", 0)
    print(f"xip_gate: .text {was} -> {now} ({now - was:+d} B)")
    if now - was > ALLOW_BYTES:
        bad.append(f".text grew {now - was:+d} B (allowed {ALLOW_BYTES})")
    for name, size in snap["sections"].items():
        w = old["sections"].get(name)
        if w is not None and w != size and name not in GROW_ONLY_DOWN and name != ".text":
            print(f"  {name}: {w} -> {size} ({size - w:+d} B)")
    # (FASE 1/7) THE XIP BUDGET IS PART OF THIS DOOR, and its numbers are reported apart: how much the window
    # holds, how much is free, the reserve it must keep, the margin left above that reserve, and the emergency
    # floor. A build at 3 100 B free is "protected", one at 2 700 B is "emergency": the same test says which.
    win = xip_window()
    if win is None:
        print(f"xip_gate: no build/resources.json: the XIP window cannot be checked (build first)")
        bad.append("the XIP window was not measured")
    else:
        free, used, size = win.get("free"), win.get("used"), win.get("window")
        was = (old.get("sections", {}) or {}).get(".text")
        growth = (now - was) if was else 0
        print(f"xip_gate: XIP {used} of {size} B, free {free} B; floor {EMERGENCY}, reserve {RESERVE} "
              f"(+{free - RESERVE} B), ideal {IDEAL} ({(free - IDEAL):+d} B); .text growth this build {growth:+d} B")
        if not isinstance(free, int):
            bad.append("the XIP window has no free figure")
        elif free < EMERGENCY:
            bad.append(f"XIP free {free} B is under the emergency floor ({EMERGENCY} B)")
        elif free < RESERVE:
            bad.append(f"XIP free {free} B is under the reserve ({RESERVE} B): recover bytes, do not lower the floor")
    if bad:
        for b in bad:
            print("  FAIL " + b)
        return 1
    print("  ok -- no section grew, .text did not grow and the XIP reserve holds")
    return 0


if __name__ == "__main__":
    sys.exit(main())
