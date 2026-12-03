#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""WHAT A NEW THING COSTS, BEFORE IT IS WRITTEN.

(FASE 1/3, 2026-12-03) Every size phase so far answered the same question after the fact: build, read the map,
and discover that a page was 616 B and did not fit. This tool answers it first, from the image this tree has
today, and says which of the three walls it hits:

    tools/cost_estimate.py page                 a flat parameter page (a PAGES[] row)
    tools/cost_estimate.py page --graph         .. with its own drawing function
    tools/cost_estimate.py icon --px 16         one mini icon cell of 12, 16 or 24 px
    tools/cost_estimate.py table FILE [--ram]   a constant table, raw or LZ4-packed, optionally decoded to .bss
    tools/cost_estimate.py engine NAME          a new engine, from the engine_size.py table
    tools/cost_estimate.py effect NAME          one FX group (the functions of fx.c whose name contains NAME)

Every figure is one of two classes, and it says which:

  * MEASURED from this build: the PAGES row (its symbol / its entries), a graph page (the median of the
    graph_* functions in the ELF), an icon cell (the AI*_DATA symbol / its cell count), a table (the bytes of
    the file through tools/lz4blk.compress_opt), an engine (engine_size.py --json), an effect (fx.c's symbols).
  * DERIVED from those: the image, reach and module projections, by adding the estimate to the measured
    budget. No figure here is a reading of an FM-1.

Exit status: 0 the estimate fits, 1 it breaks a wall or a module cap, 2 the build or the input is missing.
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))


def run_json(script, *args):
    out = subprocess.run([sys.executable, str(ROOT / "tools" / script), *args], capture_output=True, text=True)
    if out.returncode or not out.stdout.strip():
        raise SystemExit(f"cost_estimate: {script} failed:\n{out.stderr[-1500:]}")
    return json.loads(out.stdout)


def all_symbols():
    """[(name, size, kind)] of every sized symbol in the linked image (F function, B/D object)."""
    p = ROOT / "build" / "felucca.syms"
    if not p.exists():
        raise SystemExit("cost_estimate: no build/felucca.syms (build first)")
    out = []
    for line in p.read_text(errors="ignore").splitlines():
        f = line.split()
        # addr [scope [kind]] section size name -- the kind column only exists for functions, so the
        # 'F' token is what separates a function from a constant or a .bss object (the syms file lists
        # 1 484 of them, exactly the FUNC symbols of the ELF)
        if len(f) < 5:
            continue
        try:
            size = int(f[-2], 16)
        except ValueError:
            continue
        if size:
            out.append((f[-1], size, "F" if "F" in f[1:-3] else "O"))
    return out


def symbols():
    """[(name, size)] of the functions in the linked image."""
    return [(n, s) for n, s, k in all_symbols() if k == "F"]


def pages_row_bytes():
    """PAGES[] symbol size / its entries: what one more row costs in the image."""
    syms = {n: s for n, s in symbols()}
    size = syms.get("PAGES")
    src = (ROOT / "firmware" / "src" / "params.c").read_text(errors="ignore")
    i = src.find("PAGES[]")
    if size is None or i < 0:
        return 12
    i = src.find("{", i)
    depth, entries, j = 0, 0, i
    while j < len(src):
        if src[j] == "{":
            depth += 1
            if depth == 2:
                entries += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                break
        j += 1
    return round(size / max(1, entries))


def graph_page_bytes():
    """The median graph_* drawing function: a page with a picture costs one of these."""
    sizes = sorted(s for n, s in symbols() if n.startswith("graph_") and s >= 96)
    if not sizes:
        return 0, 0, 0
    return sizes[len(sizes) // 2], sizes[0], sizes[-1]


def icon_bytes(px):
    """(data bytes per cell, table entry bytes) for one more mini icon of this size."""
    gen = ROOT / "build" / "gen" / "ui_icons.h"
    if not gen.exists():
        raise SystemExit("cost_estimate: no build/gen/ui_icons.h (build first)")
    g = gen.read_text(errors="ignore")
    n = re.search(rf"#define AI{px}_N (\d+)", g)
    if not n:
        raise SystemExit(f"cost_estimate: AI{px} is not a size this build generates")
    cells = int(n.group(1))
    syms = {s: z for s, z, _k in all_symbols()}
    size = syms.get(f"AI{px}_DATA_B") or syms.get(f"AI{px}_DATA")
    if not size:
        raise SystemExit(f"cost_estimate: AI{px}_DATA is not in the image")
    return round(size / cells), 4          # 4 B: its ICON_MAP row, a pointer


def table_bytes(path, as_ram):
    sys.path.insert(0, str(ROOT / "tools"))
    import lz4blk
    raw = Path(path).read_bytes()
    packed = lz4blk.compress_opt(raw)
    return len(raw), len(packed), (len(raw) if as_ram else 0)


def effect_bytes(name):
    """sum and count of fx.c's own functions whose name contains NAME (a group, not a promise)."""
    sys.path.insert(0, str(ROOT / "tools"))
    import budget
    funcs = {n: s for n, s in symbols()}
    owner = budget._owner_map(set(funcs))
    fx = [(n, s) for n, s in funcs.items() if owner.get(n) == "fx.c" and name.lower() in n.lower()]
    return sum(s for _, s in fx), len(fx)


def report(kind, code, const, ram, note, module):
    b = run_json("budget.py", "--json")
    rows = {r["window"]: r for r in b["rows"]}
    xip, reach = rows["XIP (app area)"], rows["RAMTEXT (+ reach)"]
    print(f"cost_estimate: {kind} -- class: current AC791N build (static), projections are derived")
    print(f"  XIP code       {code:+7d} B   (reach margin {reach['reach']} -> {reach['reach'] - code})")
    print(f"  XIP constants  {const:+7d} B")
    print(f"  RAM            {ram:+7d} B   (free {rows['.data+.bss']['free']} -> {rows['.data+.bss']['free'] - ram})")
    print(f"  {note}")
    bad = 0
    print(f"  image free      {xip['free']:6d} -> {xip['free'] - code - const:6d} B  "
          f"(floor {xip['reserve']})", end="")
    if xip["free"] - code - const < xip["reserve"]:
        print("   FAIL")
        bad = 1
    else:
        print("   ok")
    if reach["reach"] - code < reach["reserve"]:
        print(f"  FAIL: reach would be {reach['reach'] - code} B, below the {reach['reserve']} B floor")
        bad = 1
    if rows[".data+.bss"]["free"] - ram < rows[".data+.bss"]["reserve"]:
        print(f"  FAIL: .data+.bss would keep {rows['.data+.bss']['free'] - ram} B, below its floor")
        bad = 1
    m = b["modules"].get(module)
    if m and m.get("cap") is not None and code:
        after = m["xip"] + code
        state = "ok" if after <= m["cap"] else "FAIL -- raise the cap deliberately, in tests/module_budget.json"
        print(f"  module {module}: {m['xip']} + {code} = {after} / cap {m['cap']}   {state}")
        bad = bad or after > m["cap"]
    return 1 if bad else 0


def main(argv=None):
    ap = argparse.ArgumentParser(add_help=True)
    sub = ap.add_subparsers(dest="kind", required=True)
    p = sub.add_parser("page")
    p.add_argument("--graph", action="store_true", help="the page also gets its own drawing function")
    i = sub.add_parser("icon")
    i.add_argument("--px", type=int, choices=(12, 16, 24), default=16)
    t = sub.add_parser("table")
    t.add_argument("file")
    t.add_argument("--ram", action="store_true", help="it has to be decoded into .bss to be read")
    e = sub.add_parser("engine")
    e.add_argument("name")
    f = sub.add_parser("effect")
    f.add_argument("name")
    a = ap.parse_args(argv)

    if a.kind == "page":
        row = pages_row_bytes()
        code = graph_page_bytes()[0] if a.graph else 0
        med, lo, hi = graph_page_bytes()
        note = (f"a PAGES[] row is {row} B (measured); the drawing function is the median graph_* "
                f"({med} B, range {lo}..{hi})" if a.graph else
                f"a PAGES[] row is {row} B (measured); a flat page needs no code")
        return report("a new page" + (" with a graph" if a.graph else ""), code, row, 0, note,
                      "graph (the pages)" if a.graph else "ui (the rest)")
    if a.kind == "icon":
        cell, entry = icon_bytes(a.px)
        return report(f"one {a.px} px mini icon", 0, cell + entry, 0,
                      f"{cell} B of cells + {entry} B of ICON_MAP, measured in the image", "ui (the rest)")
    if a.kind == "table":
        raw, packed, ram = table_bytes(a.file, a.ram)
        return report(f"the table {Path(a.file).name}", 0, packed, ram,
                      f"{raw} B raw -> {packed} B LZ4 (packed by tools/lz4blk.compress_opt; the decoder is already "
                      f"in the image)" + (", and it needs that buffer in .bss" if ram else ""), "ui (the rest)")
    if a.kind == "engine":
        b = run_json("budget.py", "--json")
        rows = {r["window"]: r for r in b["rows"]}
        es = run_json("engine_size.py", "--json")
        row = es["engines"].get(a.name.upper())
        if row is None:
            raise SystemExit("cost_estimate: no engine named %s (engine_size.py knows: %s)"
                             % (a.name, ", ".join(sorted(es["engines"]))))
        code, data, bss = row["xip"], row["data"], row["bss"]
        print(f"cost_estimate: a new engine like {a.name.upper()} -- class: engine_size.py, AC791N build")
        print(f"  XIP {code} B, .data {data} B, .bss {bss} B (its own code and tables)")
        return report(f"engine {a.name.upper()}", code, 0, data + bss,
                      "the engine's own code and its state, measured from the existing one", "engines")
    if a.kind == "effect":
        total, n = effect_bytes(a.name)
        return report(f"the FX group '{a.name}'", total, 0, 0,
                      f"{n} function(s) of fx.c whose name contains it, {total} B in this image", "fx + slicer")
    return 2


if __name__ == "__main__":
    sys.exit(main())
