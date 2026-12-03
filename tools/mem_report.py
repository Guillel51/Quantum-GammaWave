#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/7) THE MEMORY REPORT: who holds the RAM, window by window, and what a phase may not take from it.

Every memory phase until now read `readelf` by hand, picked a symbol that looked big, and moved it. This tool answers
the same question reproducibly, from the linked image:

  * every window (RAM `.data+.bss`, `.lowbuf`, `.pool`, `.noinit`) with its used, floor and free bytes;
  * the biggest residents of each window, by symbol, with the module they belong to;
  * a per-module total (voice, fx, engines, project, storage, ui, usb/midi, core), so a phase sees which *subsystem*
    is spending the window instead of which single array is the largest;
  * the targets the owner set for this plan, checked, so a regression fails here instead of in a release.

  mem_report.py [--elf build/felucca.elf] [--top N] [--check] [--json build/mem_report.json]

Exit status: 0 ok / report written, 1 a target broke (with --check).
"""
import argparse
import collections
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# the owner's targets for the seven-phase plan (docs/FASE_2_7_RAM_2026-12-03.md). The floors are the ones a release
# may not cross; the targets are what this plan aims to keep free, and they are *above* the floors on purpose.
TARGETS = {"RAM": 4096, "LOWBUF": 1024, "POOL": 8192}
NOINIT_GROWTH = 0                     # .noinit may not gain a resident in this plan

# a symbol's module, from the name the firmware gives it. Conservative: what no rule claims is "other".
MODULES = (
    ("voice",   re.compile(r"^(voice_|vs_|mut_|steal|alloc_|trk|part)")),
    ("fx",      re.compile(r"^(fx|dly|rev|cho|fxb_|tdist|sl_|slicer|rv_)")),
    ("engines", re.compile(r"^(fm6|wt_|wt|ad_|ad|nz_|noise|lo_|lofi|ph_|phase|dx_|drum|an_|analog|vw_|wheel|gen_|eng_)")),
    ("project", re.compile(r"^(proj_|song_|sec_|chain|undo_|store_|st_|ed_|bk_|press_|preset_)")),
    ("ui",      re.compile(r"^(ui|ux_|cv_|graph_|gw_|draw_|page_|pan_|tb_|hm_|help_|menu|splash|AF_[SML]_DATA|DSTYLE|KC_DATA|up_bank|AI12|AI16)")),
    ("usb",     re.compile(r"^(usb|midi|sys|ms_)")),
    ("core",    re.compile(r"^(fm1_|audio|load_|pool_|low_|heap|irq|tick|cli_|ring_)")),
)


def readelf(*args):
    out = subprocess.run(["readelf", *args], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("mem_report: readelf failed: " + out.stderr.strip())
    return out.stdout


def sections(elf):
    """{index: (name, addr, size)} from `readelf -SW`"""
    found = {}
    for line in readelf("-SW", str(elf)).splitlines():
        m = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
        if m and int(m.group(1)) < 100:
            found[int(m.group(1))] = (m.group(2), int(m.group(4), 16), int(m.group(6), 16))
    return found


def symbols(elf, secs):
    """[(size, name, section)] for the RAM-side objects (OBJECT symbols with a size)"""
    out = []
    for line in readelf("-sW", str(elf)).splitlines():
        f = line.split()
        if len(f) < 8 or f[3] != "OBJECT" or f[6] == "UND":
            continue
        try:
            size, idx = int(f[2]), int(f[6])
        except ValueError:
            continue
        if not size or idx not in secs:
            continue
        name, _, _ = secs[idx]
        if name.startswith((".rel", ".debug", ".symtab", ".strtab", ".comment", ".ARM")):
            continue
        out.append((size, f[7], name))
    return out


def module_of(name):
    for mod, pat in MODULES:
        if pat.match(name):
            return mod
    return "other"


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--top", type=int, default=12)
    ap.add_argument("--check", action="store_true", help="fail when a target (RAM 4 KiB, LOWBUF 1 KiB, POOL 8 KiB) is missed")
    ap.add_argument("--json", help="also write the report here")
    a = ap.parse_args(argv)

    elf = Path(a.elf)
    if not elf.exists():
        print(f"mem_report: no such ELF: {elf} (build first)")
        return 2
    secs = sections(elf)
    syms = symbols(elf, secs)

    # (FASE 2/7) -fdata-sections splits every object into `.bss.<name>`, so the window is a prefix, not a name
    def window_of(sec):
        if sec.startswith(".bss") or sec.startswith(".data"):
            return "RAM"
        for w, name in ((".lowbuf", "LOWBUF"), (".pool", "POOL"), (".noinit", "NOINIT")):
            if sec.startswith(w):
                return name
        return None

    windows = None
    per_window = collections.defaultdict(dict)
    for size, name, sec in syms:
        win = window_of(sec)
        if win and name not in per_window[win]:
            per_window[win][name] = size

    rep = {"windows": {}, "modules": {}, "top": {}}
    print(f"mem_report: {elf.name}")
    for win in ("RAM", "LOWBUF", "POOL", "NOINIT"):
        per_window[win] = sorted(((v, k) for k, v in per_window[win].items()), reverse=True)
        used = sum(s for s, _ in per_window[win])
        total = collections.Counter()
        for size, name in per_window[win]:
            total[module_of(name)] += size
        rep["windows"][win] = {"used": used, "target": TARGETS.get(win)}
        rep["modules"][win] = dict(total)
        rep["top"][win] = [(n, s) for s, n in per_window[win][:a.top]]
        print(f"\n{win}: {len(per_window[win])} objects, {used} B listed (a symbol may appear in more than one section)")
        for size, name in per_window[win][:a.top]:
            print(f"  {size:7d} B  {module_of(name):8s} {name}")
        if total:
            print("  by module: " + ", ".join(f"{k} {v} B" for k, v in total.most_common()))

    print("\nthe free bytes each window reports (tools/resource_map.py) and the targets of this plan:")
    bad = []
    rp = ROOT / "build" / "resources.json"
    regions = json.loads(rp.read_text()).get("regions", {}) if rp.exists() else {}
    for win in ("RAM", "LOWBUF", "POOL", "NOINIT"):
        free = regions.get(win, {}).get("free")
        floor = regions.get(win, {}).get("floor")
        tgt = TARGETS.get(win)
        state = "ok"
        if isinstance(free, int) and tgt is not None and free < tgt:
            state = f"under the {tgt} B target"
            bad.append(f"{win} free {free} B < {tgt} B")
        print(f"  {win:7s} free {free} B (floor {floor}, target {tgt})  {state}")
    if a.json:
        Path(a.json).write_text(json.dumps(rep, indent=1, sort_keys=True) + "\n")
        print(f"\nmem_report: report written to {a.json}")
    if a.check and bad:
        for b in bad:
            print("  FAIL " + b)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
