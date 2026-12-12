#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Which source file defines the functions `budget.py` cannot place, and how many bytes each holds.

`tools/budget.py` charges XIP to the file that defines each function by scanning the sources for a definition whose
name starts a line. That scan is deliberately strict -- it exists because a loose one charged gfx.c's helpers to
fx.c -- so some definitions slip through and their bytes land in `core + unattributed`, the module with the smallest
cap. (2026-12-10: 271 functions and 60 382 B there, of which `budget.py` left 118 functions and 17 226 B with no
owner at all.)

This tool answers one question: for each function the budget leaves unowned, which file really defines it? It reads
the same symbols and the same owner map, then searches the sources with a looser pattern (a definition may wrap, may
carry `__attribute__`, may return a struct). A function no source defines is reported as `(header)` -- the HAL's
inline code (fm1_irq.h, fm1_multicast.h...) is compiled into this translation unit and has no .c of its own.

It changes nothing: no cap, no attribution the build uses, no file on disk except the report it prints.

    python3 tools/attr_core.py                 # needs build/felucca.syms (the build writes it)
    python3 tools/attr_core.py --elf build/x.elf --md docs/x.md

The elf argument regenerates the symbols from that ELF with llvm-objdump when the .syms is missing or older.
"""
import argparse
import collections
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import budget  # noqa: E402  (the tool's own symbol reader and module map)
import memmap  # noqa: E402

# (v3.4.10) THE HEADERS COME FIRST, AND `src/*.h` IS ONE OF THEM. The list held only `src/*.c` and `hal/*.h`, so a
# `static` helper defined in `src/core.h` had no definition to find and the loose scan matched its first CALL site
# instead -- `if (!drum_from_perc(...)) {` in upreset.c reads as a definition -- and the report blamed two source
# files for 56 B they do not define (`drum_from_perc` 38 B, `trk_index` 18 B). A header is where a static helper
# lives; scanning it before the units that include it is what makes the answer true.
SRC = (sorted((ROOT / "firmware" / "src").glob("*.h")) + sorted((ROOT / "firmware" / "src").glob("*.c")) +
       sorted((ROOT / "firmware" / "hal").glob("*.h")))


def definitions(sources, names):
    """{function name: file that defines it} for the names given, one lookup at a time.

    `name(...)` followed by a body with no `;` between them is a definition: a call never carries a body and a
    declaration ends in `;`. One name at a time, because a whole-file scan can consume a definition's opening brace
    as the tail of an earlier match and then step over the function (that is how seq_step went missing).
    """
    want = set(names)
    out = {}
    call = re.compile(r"(?<![A-Za-z0-9_])([A-Za-z_]\w*)\s*\(")
    for path, text in sources:
        for m in call.finditer(text):
            name = m.group(1)
            if name not in want or name in out:
                continue
            # from the parenthesis, the first of `{` and `;` decides: a body follows a definition, a statement
            # end follows a declaration or a call. The parameter list may wrap, so the window is generous.
            depth, i = 0, m.end() - 1
            while i < len(text) and i - m.end() < 600:
                c = text[i]
                if c == "(":
                    depth += 1
                elif c == ")":
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            tail = text[i + 1:i + 120]
            if "{" in tail and (";" not in tail or tail.index("{") < tail.index(";")):
                out[name] = path.name
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default="")
    ap.add_argument("--md", default="")
    ap.add_argument("--top", type=int, default=0, help="print only the N largest (0 = every one)")
    a = ap.parse_args()

    syms = ROOT / "build" / "felucca.syms"
    elf = pathlib.Path(a.elf) if a.elf else (ROOT / "build" / "felucca.elf")
    if a.elf:
        subprocess.run(["llvm-objdump", "-t", str(elf)], stdout=open(syms, "w"), check=True)
    if not syms.exists():
        print("attr_core: %s is missing -- run the AC791N build once" % syms)
        return 2

    symbols = budget.symbols()
    funcs = {n: v[0] for n, v in symbols.items() if v[2] == "F" and v[1] == ".text"}
    owner = budget._owner_map(set(funcs))
    unowned = [n for n in funcs if n not in owner]
    defined = definitions([(p, p.read_text(errors="ignore")) for p in SRC], list(funcs))

    rows = []
    for name, size in funcs.items():
        f = owner.get(name)
        group = "core + unattributed" if not f else (budget._module_of(f) or "core + unattributed")
        if group != "core + unattributed":
            continue
        rows.append((size, name, defined.get(name, "(header)")))
    rows.sort(reverse=True)

    total = sum(r[0] for r in rows)
    unowned = sum(r[0] for r in rows if r[1] not in owner)
    print("core + unattributed: %d functions, %d B (budget.py leaves %d of them unowned, %d B)"
          % (len(rows), total, sum(1 for r in rows if r[1] not in owner), unowned))

    per_file = collections.Counter()
    for s, _n, f in rows:
        per_file[f] += s
    lines = ["| B | function | defined in |", "|---:|---|---|"]
    show = rows[:a.top] if a.top else rows
    for s, n, f in show:
        lines.append("| %d | `%s` | %s |" % (s, n, f))
    print("\n".join(lines[2:]))
    print("--- per file:")
    for f, s in per_file.most_common():
        print("  %6d B  %s" % (s, f))

    if a.md:
        out = ["# core + unattributed: the functions and their files", "",
               "Generated by `tools/attr_core.py` from the ELF of the build in `build/`. %d functions, %d B;"
               % (len(rows), total),
               "`tools/budget.py` leaves %d of them (%d B) with no owner." % (
                   sum(1 for r in rows if r[1] not in owner), unowned), "",
               "`(header)` means the symbol is defined by a HAL header this translation unit includes (fm1_irq.h,",
               "fm1_stack.h, fm1_multicast.h...): it has no .c of its own and cannot be charged to another file.", "",
               "\n".join(lines), "", "## Bytes per file", ""]
        out += ["- %s: %d B" % (f, s) for f, s in per_file.most_common()]
        pathlib.Path(a.md).write_text("\n".join(out) + "\n", newline="\n")
        print("attr_core: wrote %s" % a.md)
    return 0


if __name__ == "__main__":
    sys.exit(main())
