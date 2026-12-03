#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE BUDGET: one reproducible table of every window the firmware lives in, and the reserves it must keep.

(ETAPA 5/10) Until now the numbers were spread over five tools and a dozen documents: `mem_map.py` read the RAM
windows, `engine_size.py` the engines, `target_budget.py` the block's static cost, `xip_audit.py` the symbols,
`resources_test.py` the ceilings, and the CPU only lived in a baseline file. This tool answers the question a new
engine actually asks -- *how much is left, and where* -- from one build, in one table, with the reserves stated:

    window            used / budget       free   reserve   state
    XIP (app area)    581128 / 585728     4600      4096   ok
    RAMTEXT             3940 /  10416     6476   reach 8940 (>= 8192)   ok
    .data+.bss         94048 /  98304     4256      4096   ok
    LOWBUF             31412 /  32768     1356      1024   ok
    POOL              310496 / 327680    10016      8192   ok
    NOINIT             15696 /  15696        0         0   ok

plus the cost of one voice, the cost of each engine and of each group of modules, and the host CPU baseline.

Every number is static (the AC791N build's own ELF and symbol table) except the CPU block, which is the host's
measured instruction counts from `tests/cpu_baseline.txt` and is labelled as such. Nothing here is a reading of an
FM-1: these are the bytes the linker and the compiler produced.

    tools/budget.py                 the table
    tools/budget.py --gate          exit 1 if any reserve is below its floor (tests/run_tests.sh)
    tools/budget.py --json          the same, machine readable
"""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ELF = ROOT / "build" / "felucca.elf"
SYMS = ROOT / "build" / "felucca.syms"
APP_AREA = 0x93000 - 0x4000          # docs/RELEASE_POLICY.md: the 572 KiB the image must fit in
RESERVE = {                          # the floors this phase sets for expansion, in bytes
    "xip": 4096,                     # free room in the app area for the next feature (RELEASE_POLICY)
    "reach": 8192,                   # app.ld: RAM code's call reach past the code's end
    "ram": 4096,                     # .data+.bss free
    "lowbuf": 1024,                  # the streaming window
    "pool": 8192,                    # AGENTS.md: POOL_END - pool_top >= 8 KiB
    "noinit": 0,                     # projects: full by design, named so it is not a surprise
}
SEC = re.compile(r"\s*\[\s*\d+\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)")
SYM = re.compile(r"^([0-9a-f]+)(?:\s+\w+){0,2}\s+(\S+)\s+([0-9a-f]+)\s+(\S+)$")
DEF = re.compile(r"^(?:static|void|int|uint\w*|int\w*|const|inline|__attribute__)[^;=(]*?\b([A-Za-z_]\w*)\s*\(", re.M)
MODULES = [("engines", ("eng_",)), ("voice + mod", ("voice.c", "mod.c", "drumx_voice.c")),
           ("fx + slicer", ("fx.c", "slicer.c", "click.c", "pfx.c")),
           ("graph sequencer", ("seq.c", "song_chain.c", "song_play.c", "motion.c", "fugue.c", "gen")),
           ("ui", ("ui", "editor", "icons.c", "gfx.c", "lcd.c", "announce.c", "favorites.c", "menu_items.c")),
           ("storage + ota", ("storage", "ota", "upreset", "up_fm6.c", "fm1_", "fm6_vbank.c", "project.c")),
           ("usb + midi", ("usb.c", "midi_", "console.c")), ("libc", ("libc.c",))]


def sections(elf):
    out = subprocess.run(["readelf", "-SW", str(elf)], capture_output=True, text=True).stdout
    found = {}
    for line in out.splitlines():
        m = SEC.match(line)
        if m:
            found[m.group(1)] = (int(m.group(4), 16), int(m.group(5), 16))
    return found


def symbols():
    """{name: (size, section)} from the syms file the build already writes"""
    found = {}
    if not SYMS.exists():
        return found
    for line in SYMS.read_text(errors="ignore").splitlines():
        m = SYM.match(line.strip())
        if m and int(m.group(3), 16):
            found.setdefault(m.group(4), (int(m.group(3), 16), m.group(2)))
    return found


def sym_value(name):
    for line in SYMS.read_text(errors="ignore").splitlines():
        m = SYM.match(line.strip())
        if m and m.group(4) == name:
            return int(m.group(1), 16)
    return 0


def module_costs(syms):
    """attribute every named symbol to the source file that defines it (the same reading size_fns.py makes)"""
    owner = {}
    for src in sorted((ROOT / "firmware" / "src").glob("*.c")):
        text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", src.read_text(errors="ignore"), flags=re.S)
        for m in DEF.finditer(text):
            owner.setdefault(m.group(1), src.name)
    groups = {name: {"xip": 0, "ram": 0} for name, _ in MODULES}
    groups["other"] = {"xip": 0, "ram": 0}
    for name, (size, sec) in syms.items():
        f = owner.get(name)
        if not f:
            continue
        for gname, keys in MODULES:
            if f.startswith(keys) or any(k in f for k in keys):
                groups[gname]["xip" if sec == ".text" else "ram"] += size
                break
        else:
            groups["other"]["xip" if sec == ".text" else "ram"] += size
    return groups


def cpu():
    p = ROOT / "tests" / "cpu_baseline.txt"
    vals = []
    if p.exists():
        for line in p.read_text().splitlines():
            f = line.split()
            if len(f) == 2 and f[0].startswith("cpu/"):
                try:
                    vals.append(int(f[1]))
                except ValueError:
                    pass
    if not vals:
        return None
    return {"n": len(vals), "min": min(vals), "mean": sum(vals) // len(vals), "max": max(vals)}


def table():
    secs, syms = sections(ELF), symbols()
    code_end = sym_value("_ecode") or (0x02000120 + secs[".text"][1])
    text = secs[".text"][1]
    image = text + secs[".data"][1] + secs[".ram_text"][1] + secs[".c1_text"][1]   # what the package carries
    rt_used = secs[".ram_text"][1] + secs[".c1_text"][1]
    ram = (sym_value("_bss_end") - sym_value("_data_start")) if sym_value("_data_start") else \
        secs[".data"][1] + secs[".bss"][1]
    reach = (sym_value("_rt_start") + 0x400000 - code_end) if sym_value("_rt_start") else 0
    vpool = syms.get("vpool", (0, ""))[0]
    vown = syms.get("vown", (0, ""))[0]
    voice = (vpool // vown) if vown else 0
    rows = [
        {"window": "XIP (app area)", "used": image, "budget": APP_AREA,
         "free": APP_AREA - image, "reserve": RESERVE["xip"], "ok": APP_AREA - image >= RESERVE["xip"]},
        {"window": "RAMTEXT (+ reach)", "used": rt_used, "budget": 10416, "free": 10416 - rt_used,
         "reserve": RESERVE["reach"], "ok": reach >= RESERVE["reach"], "reach": reach},
        {"window": ".data+.bss", "used": ram, "budget": 98304, "free": 98304 - ram,
         "reserve": RESERVE["ram"], "ok": 98304 - ram >= RESERVE["ram"]},
        {"window": "LOWBUF", "used": secs[".lowbuf"][1], "budget": 32768,
         "free": 32768 - secs[".lowbuf"][1], "reserve": RESERVE["lowbuf"],
         "ok": 32768 - secs[".lowbuf"][1] >= RESERVE["lowbuf"]},
        {"window": "POOL", "used": secs[".pool"][1], "budget": 320512,
         "free": 320512 - secs[".pool"][1], "reserve": RESERVE["pool"],
         "ok": 320512 - secs[".pool"][1] >= RESERVE["pool"]},
        {"window": "NOINIT", "used": secs[".noinit"][1], "budget": 15696,
         "free": 15696 - secs[".noinit"][1], "reserve": RESERVE["noinit"],
         "ok": 15696 - secs[".noinit"][1] >= RESERVE["noinit"]},
    ]
    return {"image": image, "code": code_end - 0x02000120, "rest": image - (code_end - 0x02000120),
            "reach": reach, "voice": voice, "rows": rows, "modules": module_costs(syms), "cpu": cpu(),
            "stacks": {"user": 14080, "exception": 7936}}


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if not ELF.exists():
        raise SystemExit("budget: no build/felucca.elf (build first)")
    b = table()
    if "--json" in argv:
        print(json.dumps(b, indent=1, sort_keys=True))
        return 0
    print(f"budget: {ELF.name} -- AC791N build (static), the CPU block is the host's")
    print(f"  image {b['image']} B = code {b['code']} + constants {b['image'] - b['code'] - 4792} "
          f"+ .data and the RAM code (4792)")
    print("  window                 used   budget     free  reserve   state")
    bad = 0
    for r in b["rows"]:
        extra = f"  reach {r['reach']}" if "reach" in r else ""
        print(f"  {r['window']:<20} {r['used']:7d} {r['budget']:7d} {r['free']:7d} {r['reserve']:8d}   "
              f"{'ok' if r['ok'] else 'FAIL'}{extra}")
        bad += 0 if r["ok"] else 1
    print(f"  stacks: user {b['stacks']['user']} B, exception {b['stacks']['exception']} B (guarded, app.ld)")
    print(f"  one voice: {b['voice']} B (vpool / VDEAD); the pool is shared by every part")
    print("  per group of modules (XIP / RAM):")
    for name, v in sorted(b["modules"].items(), key=lambda kv: -kv[1]["xip"]):
        if v["xip"] or v["ram"]:
            print(f"    {name:<18} {v['xip']:7d} / {v['ram']:6d}")
    if b["cpu"]:
        c = b["cpu"]
        print(f"  CPU (host x86, instructions/sample over {c['n']} presets): min {c['min']}, mean {c['mean']}, "
              f"max {c['max']} -- a host figure, not the AC791N's")
    if "--gate" in argv:
        if bad:
            print(f"  FAIL: {bad} window(s) below their expansion reserve")
            return 1
        print("  ok -- every window keeps its expansion reserve")
    return 0


if __name__ == "__main__":
    sys.exit(main())
