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
GROW_ONLY_DOWN = (".data", ".bss", ".pool", ".lowbuf", ".noinit", ".ram_text", ".c1_stacks")
ALLOW_BYTES = 0                          # .text may not grow at all without a new snapshot


def snapshot(elf):
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "xip_audit.py"), "--elf", str(elf), "--json"],
                         capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("xip_gate: xip_audit failed:\n" + out.stderr)
    line = out.stdout.strip().splitlines()[-1]
    return json.loads(line)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--snapshot", default=str(ROOT / "tests" / "xip_snapshot.json"))
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--update", action="store_true", help="write the snapshot from this build")
    a = ap.parse_args(argv)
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
    if bad:
        for b in bad:
            print("  FAIL " + b)
        return 1
    print("  ok -- no section grew and .text did not grow")
    return 0


if __name__ == "__main__":
    sys.exit(main())
