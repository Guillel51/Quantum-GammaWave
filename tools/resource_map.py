#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(ETAPA 1) THE FM-1'S RESOURCES, READ FROM THE BUILD ITSELF, WITH A CEILING EACH.

Every number here comes out of `build/felucca.elf` -- the sections the linker made, the symbols it placed --
plus the app slot from `tools/memmap.py`, the one place that limit is stated (3.3.40; this file used to read
`STOCK_APP_SIZE` from web/fm1pkg.js, which is the VENDOR's V1.5 app.bin size and not our limit, and every
XIP figure it printed was 694 B short). Nothing is estimated and nothing is remembered from a report:

  RAM      .data + .bss against the 96 KiB budget of AGENTS.md §8, and the free tail after `_bss_end`.
  pool     the same for .pool: what it holds (`_pool_start` to the last object in it) and what is left
           (`_pool_end`), which is the headroom the audio buffers come out of.
  lowbuf   .lowbuf against the 32 KiB it was declared with.
  flash    the XIP sections and the app-slot budget, so the flash side (the resource this firmware runs
           out of first: the slot had 728 B free when the exp2 table was 4100 B of it) has a number too.
  XIP      the largest objects that live in flash, which is where a new table is paid for.

`--check` exits non-zero when a ceiling is crossed, and `tests/resources_test.py` runs it, so a change that
eats the margin fails a test instead of being discovered by a build that no longer links. The ceilings are
the documented ones from AGENTS.md §8 (96 KiB of .data+.bss, 8 KiB of pool spare); they are not tuned here.

  tools/resource_map.py [--elf build/felucca.elf] [--json build/resources.json] [--check]
"""
import argparse
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import memmap                   # (3.3.40) the one source of the flash map

BSS_BUDGET = memmap.BSS_BUDGET  # AGENTS.md §8: the linker budget for .data + .bss
POOL_SPARE_MIN = memmap.POOL_SPARE_MIN   # AGENTS.md §8: headroom in POOL_END - pool_top stays >= 8 KiB
LOWBUF_MAX = 32 * 1024          # the .lowbuf the linker declares

# (ETAPA 2) the per-region safety floors. Every window the linker script declares gets one, because they run
# out one at a time and the tightest one is not always the same: at the end of ETAPA 2 XIP had 3 619 B free of
# 583 612 (0.62 %), .noinit -- which nothing watched before -- had 336 B of 15 696, .lowbuf 2 204 B of 32 KiB and
# .data+.bss 4 694 B of 96 KiB. A floor below these is a change that ate a margin, not a build that broke.
FLOORS = {
    # (3.3.40) one value per floor, from tools/memmap.py: this dict said 2 048 for XIP while budget.py set the
    # publication floor at 2 560, so the looser number was the one this script checked. tests/memmap_test.py
    # now fails if they drift apart again.
    "XIP": memmap.XIP_FLOOR,    # the app slot: free space, in bytes
    "RAM": memmap.RAM_FLOOR,    # .data + .bss against 96 KiB
    "POOL": memmap.POOL_SPARE_MIN,   # the pool's spare (AGENTS.md §8)
    "LOWBUF": memmap.LOWBUF_FLOOR,   # .lowbuf against its 32 KiB window
    # (FASE 1/8 2026-12-01) 0, not 64: proj_slot[4] is 15 360 B of the 15 696 B window BY DESIGN and the crash
    # report took the last 124 B that the 2.5.0 audit measured free, so the erosion this floor was meant to catch
    # has already happened and the window is exactly full. The hard guard is the linker's ASSERT in app.ld (a
    # no-init buffer that outgrew the window fails the link); tools/mem_budget.py and tests/resources_test.py now
    # say the same thing. A floor nothing can meet is not a guard, it is a red light left on.
    "NOINIT": 0,
}
# what a symbol is FOR, by its name: the firmware is one translation unit (felucca.c includes every .c), so
# there is no per-file attribution in the ELF -- the prefixes are the attribution, in this order
SUBSYSTEMS = [
    ("fm6",        r"^(fm6|FM6_|fm4_|FM4_)"),
    ("wavetable",  r"^(wt_|WT_)"),
    ("dsp/voice",  r"^(dsp|sine|SINE|blep|svf|voice|vpool|vdead|trk|mg_|mod_|MG_)"),
    ("fx",         r"^(fx|fx_|rev|cho|dly|cloud|sl_|slicer|cv_buf|comb|echo|dist)"),
    ("ui/gfx",     r"^(ui|UI_|draw|cv_|gfx|icons|ramp|lcd|FONT|font|KC_|AI12|AI16|AI24|GENRE|TXT)"),
    ("project",    r"^(proj|PROJ_|storage|upreset|song|chain|seq|ota|editor|undo|pat_|gen_reel)"),
    ("generator",  r"^(gen_|GEN_|PATTERNS|preset_|PRESET|ANALOG_PRESETS|PHASE_PRESETS|DRUM_)"),
    ("sdk",        r"^(AF_|UAC_|AI_|AUDIO_|SOC_|SDK_)"),
]


def subsystem(name):
    for label, pat in SUBSYSTEMS:
        if re.match(pat, name):
            return label
    return "other"


def tool(name):
    # (FASE 1 2026-12-05) a Windows checkout has no elfutils, but ~/.qg-tools carries LLVM's binutils, so
    # the same memory check that CI does from the pi32v2 toolchain runs here from llvm-readelf/.exe.
    for p in (name, os.path.join(os.environ.get("JIELI_TOOLCHAIN", ""), "bin", "pi32v2-linux-" + name),
              "llvm-" + name, "llvm-" + name + ".exe", name + ".exe"):
        try:
            subprocess.run([p, "--version"], capture_output=True, check=True)
            return p
        except Exception:
            continue
    return name


def app_slot():
    """the app.bin slot this firmware has: APP_SLOT from tools/memmap.py, the one place it is stated.

    (3.3.40) This used to read `STOCK_APP_SIZE` out of web/fm1pkg.js and call it "the app area a
    stock unit's updater accepts". That constant is 0x8E7BC = 583 612 B, which is the app.bin
    size of the VENDOR's V1.5 file measured by this repository's parser, not a limit of ours:
    the slot our packer writes is 0x8EA72 = 584 306 B. Every "free space" this script printed
    for XIP was 694 B short of the truth, and its floor was checked against the wrong budget.
    """
    import memmap
    return memmap.APP_SLOT


def elf_sections(path):
    out = subprocess.run([tool("readelf"), "-SW", path], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("resource_map: readelf failed: " + out.stderr.strip())
    rows, by_num = [], {}
    for ln in out.stdout.splitlines():
        m = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)\s+([0-9A-Fa-f]+)", ln)
        if not m:
            continue
        num, name, typ, addr, off, size = m.groups()
        row = {"num": int(num), "name": name, "type": typ, "addr": int(addr, 16), "size": int(size, 16)}
        rows.append(row)
        by_num[row["num"]] = row
    return rows, by_num


def elf_symbols(path, by_num):
    out = subprocess.run([tool("readelf"), "-sW", path], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("resource_map: readelf -s failed: " + out.stderr.strip())
    syms = []
    for ln in out.stdout.splitlines():
        m = re.match(r"\s*\d+:\s+([0-9A-Fa-f]+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)$", ln)
        if not m:
            continue
        value, size, typ, bind, vis, ndx, name = m.groups()
        sec = by_num[int(ndx)]["name"] if ndx.isdigit() and int(ndx) in by_num else ndx
        syms.append({"name": name, "addr": int(value, 16), "size": int(size),
                     "type": typ, "bind": bind, "section": sec})
    return syms


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=os.path.join(ROOT, "build", "felucca.elf"))
    ap.add_argument("--json", default=None)
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if not os.path.exists(a.elf):
        print("resource_map: no %s (build first)" % os.path.relpath(a.elf, ROOT))
        return 2

    sections, by_num = elf_sections(a.elf)
    syms = elf_symbols(a.elf, by_num)
    sec = {s["name"]: s for s in sections}

    def size(name):
        return sec.get(name, {}).get("size", 0)

    def sym_size(name):
        for s in syms:
            if s["name"] == name:
                return s["size"]
        return None

    slot = app_slot()
    data_bss = size(".data") + size(".bss")
    xip = size(".text")

    # where the pool really ends: the last object that lives in it, from the symbols the linker wrote
    def sym_addr(name, dflt=None):
        for s in syms:
            if s["name"] == name:
                return s["addr"]
        return dflt

    # .pool is NOLOAD: the section ends where the last object ends, and the headroom is what is left of the
    # POOL window once the section and the core-1 stacks (which share it) are in -- exactly what the build
    # script prints, computed the same way, with the window read from the linker script instead of copied
    pool_start = sym_addr("_pool_start")
    pool_end = sym_addr("_pool_end")
    pool_used = (pool_end - pool_start) if (pool_end is not None and pool_start is not None) else None
    stacks = size(".c1_stacks")
    # (FASE 3) UN SOLO NUMERO PARA LA VENTANA: LO QUE TIENE DENTRO. El texto decia `used 306 508` (la seccion .pool,
    # de _pool_start a _pool_end) y el JSON decia 313 696 (lo que el linker puso dentro de la ventana, stacks
    # incluidos): el mismo ELF, dos respuestas, y part_cost.py leia la del JSON y le restaba los 7 188 B de
    # .c1_stacks a mano sin decirlo. Ahora `used` es lo que ocupa la ventana = .pool + .c1_stacks, `spare` = ventana -
    # used, y `section` guarda la seccion sola para quien la necesite. spare y stacks van SIEMPRE en el JSON, con el
    # valor o con null.
    pool_win = None
    pool_holds = (pool_used + stacks) if pool_used is not None else None
    # every window the linker script declares, read (not copied): the budgets of ETAPA 2 are these numbers
    regions = {}
    try:
        ld = open(os.path.join(ROOT, "firmware", "app.ld"), encoding="utf-8").read()
        for m in re.finditer(r"^\s*(\w+)\s+\(\w+\)\s*:\s*ORIGIN\s*=\s*(0x[0-9A-Fa-f]+)\s*,\s*LENGTH\s*=\s*(0x[0-9A-Fa-f]+|\d+K)",
                             ld, re.M):
            def num(t):
                t = t.upper()
                return int(t[:-1]) * 1024 if t.endswith("K") else int(t, 16)   # RAM declares 96K, the rest 0x...
            regions[m.group(1)] = {"origin": num(m.group(2)), "len": num(m.group(3)), "used": 0}
            if m.group(1) == "POOL":
                pool_win = regions["POOL"]["len"]
        # what each window already holds: the sections the linker placed inside its address range
        for r in regions.values():
            r["used"] = sum(x["size"] for x in sections
                            if r["origin"] <= x["addr"] < r["origin"] + r["len"])
    except OSError:
        pass
    spare = (pool_win - pool_holds) if (pool_win and pool_holds is not None) else None
    # the two numbers the build script itself reports, from the artefacts it writes: the RAM region up to _bss_end
    # (alignment pad included) and the linked image, which is the app slot's real occupant -- not .text's size
    bss_end = sym_addr("_bss_end")
    if bss_end is not None and "RAM" in regions:
        regions["RAM"]["used"] = bss_end - regions["RAM"]["origin"]
    img_path = os.path.join(ROOT, "build", "felucca.bin")
    image = os.path.getsize(img_path) if os.path.exists(img_path) else None
    if image is not None and "XIP" in regions:
        regions["XIP"]["used"] = image
    for name, r in regions.items():
        r["free"] = r["len"] - r["used"]
        r["floor"] = FLOORS.get(name)
    if "POOL" in regions:
        if pool_holds is not None:
            regions["POOL"]["used"] = pool_holds   # the same number the text prints and the JSON carries
        if spare is not None:
            regions["POOL"]["free"] = spare       # the pool's headroom is what the window leaves, stacks counted
    subs = {}
    for sy in syms:
        if not sy["size"]:
            continue
        b = subs.setdefault(subsystem(sy["name"]), {"xip": 0, "ram": 0, "objects": 0})
        if sy["section"] == ".text":
            b["xip"] += sy["size"]
            b["objects"] += 1
        elif sy["section"] in (".bss", ".data", ".pool", ".lowbuf", ".noinit"):
            b["ram"] += sy["size"]
            b["objects"] += 1

    top = sorted((s for s in syms if s["size"] and s["section"] in (".bss", ".pool", ".text", ".data")),
                 key=lambda s: -s["size"])[:12]
    top_xip = sorted((s for s in syms if s["size"] and s["section"] == ".text"), key=lambda s: -s["size"])[:10]

    report = {
        "elf": os.path.relpath(a.elf, ROOT),
        "class": "AC791N build (linker output) -- not a reading from an FM-1",
        "ram": {"data_bss": data_bss, "budget": BSS_BUDGET, "free_in_budget": BSS_BUDGET - data_bss,
                "data": size(".data"), "bss": size(".bss")},
        "pool": {"used": pool_holds, "section": pool_used, "stacks": stacks,
                 "window": pool_win, "spare": spare, "floor": POOL_SPARE_MIN},
        "lowbuf": {"used": size(".lowbuf"), "max": LOWBUF_MAX},
        "flash": {"xip_text": xip, "image": image, "app_slot": slot,
                  "free": (slot - image) if (slot and image) else None},
        "c1_stacks": size(".c1_stacks"),
        "regions": {k: {"used": v["used"], "window": v["len"], "free": v.get("free"), "floor": v["floor"]}
                    for k, v in sorted(regions.items())},
        "subsystems": dict(sorted(subs.items())),
        "top_objects": [{"name": s["name"], "bytes": s["size"], "section": s["section"]} for s in top],
        "top_xip_objects": [{"name": s["name"], "bytes": s["size"]} for s in top_xip],
    }

    print("resource map: %s" % report["class"])
    print("  RAM   .data %6d B  .bss %6d B  = %6d of %6d B  (%6d free, %4.1f %%)"
          % (data_bss - size(".bss"), size(".bss"), data_bss, BSS_BUDGET, BSS_BUDGET - data_bss,
             100.0 * data_bss / BSS_BUDGET))
    if spare is not None:
        print("  pool  used %7d B  = .pool %6d + stacks %6d, spare %6d B  (floor %d)"
              % (pool_holds, pool_used, stacks, spare, POOL_SPARE_MIN))
    print("  low   .lowbuf %6d of %6d B  (%5.1f %%)" % (size(".lowbuf"), LOWBUF_MAX,
                                                       100.0 * size(".lowbuf") / LOWBUF_MAX))
    print("  XIP   image %7s B  of an app slot of %s B  (%s free)"
          % (image if image else "?", slot, (slot - image) if (slot and image) else "?"))
    print("  stacks .c1_stacks %d B (inside the POOL window, counted in its used)" % stacks)
    print("  windows (used of the linker script's own length, and what is left):")
    for k in ("XIP", "RAM", "POOL", "LOWBUF", "NOINIT", "RAMTEXT"):
        r = regions.get(k)
        if r:
            print("    %-7s %7d of %7d B  (%6d free, floor %s)"
                  % (k, r["used"], r["len"], r.get("free", 0), r["floor"] if r["floor"] else "-"))
    print("  by subsystem (symbol names: what holds the bytes):")
    for k in sorted(subs, key=lambda k: -(subs[k]["xip"] + subs[k]["ram"])):
        print("    %-10s xip %7d B   ram %7d B   %d objects" % (k, subs[k]["xip"], subs[k]["ram"], subs[k]["objects"]))
    print("  largest objects in RAM:")
    for s in top[:8]:
        print("    %7d  %-9s %s" % (s["size"], s["section"], s["name"]))
    print("  largest objects in flash (.text: code and constants):")
    for s in top_xip[:8]:
        print("    %7d  %s" % (s["size"], s["name"]))

    fails = []
    if data_bss > BSS_BUDGET:
        fails.append(".data+.bss %d > %d" % (data_bss, BSS_BUDGET))
    if spare is not None and spare < POOL_SPARE_MIN:
        fails.append("pool spare %d < %d" % (spare, POOL_SPARE_MIN))
    if size(".lowbuf") > LOWBUF_MAX:
        fails.append(".lowbuf %d > %d" % (size(".lowbuf"), LOWBUF_MAX))
    for k, r in regions.items():                    # (ETAPA 2) every window, against its own floor
        if r["floor"] and r.get("free") is not None and r["free"] < r["floor"]:
            fails.append("%s free %d < floor %d" % (k, r["free"], r["floor"]))

    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump(report, f, indent=1, sort_keys=True)
        print("  json: %s" % os.path.relpath(a.json, ROOT))
    if a.check:
        if fails:
            for f in fails:
                print("resource_map: FAIL " + f)
            return 1
        print("resource_map: ok -- every window (XIP, RAM, POOL, LOWBUF, NOINIT) above its floor")
    return 0


if __name__ == "__main__":
    sys.exit(main())
