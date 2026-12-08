#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE PARAMETER NAMES AS ONE POOL OF CHARACTERS AND 16-BIT OFFSETS.

(2026-12-08) Every `param_desc_t` names its values through `const char *const *names`: 4 B of XIP a pointer, on
top of the text itself. This reads every such literal table out of the sources, joins their strings into one
pool (identical text stored once) and writes `build/gen/pd_pool.h`:

    static const char PD_POOL[] = "..."          the characters, once
    static const uint16_t N_CLEN_OFF[] = {...}   one 16-bit offset a name
    #define N_CLEN N_CLEN_OFF                    so every descriptor initializer and every identity
                                                 comparison (`d->names == N_FM6_PATCH`, params.c) reads the same

The literal list is removed from its source and replaced by a marker. Each table is round-tripped string by
string before the header is written: a mismatch is a bug, not a warning.

MEASURED AND REJECTED (3.3.39, commit bd8d75fb, reverted in the next one): the conversion was carried all
the way through -- 72 tables, 730 names, the field's type changed, every reader wrapped in PDN() -- and the
AC791N image went 581 592 -> 581 692 B (+100). The data was 1 428 B lighter exactly as this tool says, and
the code grew ~1 528 B doing it: a reader used to load from a constant address and now adds a 16-bit offset
to the pool's base. It is kept as the measurement, not as a change: --report still gives the data-side
number for any future layout that removes the per-read add (a byte pool per engine, or a [table][index]
form the compiler can fold).

  tools/gen_pd_pool.py            rewrite the header and the sources
  tools/gen_pd_pool.py --check    verify the header matches the sources, write nothing
  tools/gen_pd_pool.py --report   the bytes: pointers + text before, pool + offsets after
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware/src"
OUT = ROOT / "build/gen/pd_pool.h"

DEF = re.compile(r'(?m)^[ \t]*static const char \*const (\w+)\s*(?:\[[^\]]*\])?[ \t]*=[ \t]*\{(.*?)\};', re.S)
# a table is a name list when a descriptor takes it: {..., N_X} or PE("...", N_X, ...)
USE = re.compile(r'(?:\{[^{}\n]*,\s*(N_\w+)\s*\}|PE\(\s*"[^"]*"\s*,\s*(N_\w+)\s*,)')
LIT = re.compile(r'"(?:[^"\\]|\\.)*"')
MARK = "@@%d@@"


def unesc(raw):
    return bytes(raw[1:-1], "latin-1").decode("unicode_escape")


def elements(body):
    """the list's items: ("s", text) a literal, ("e", (template, [texts])) a build-time choice,
    ("end", None) the old 0 terminator"""
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    out = []
    for raw in body.split(","):
        raw = raw.strip()
        if not raw:
            continue
        if raw == "0":
            out.append(("end", None))
        elif raw.startswith('"') and raw.endswith('"'):
            out.append(("s", unesc(raw)))
        else:
            lits = LIT.findall(raw)
            if not lits:
                raise SystemExit("gen_pd_pool: cannot read an item: %r" % raw)
            pieces, k = LIT.split(raw), 0
            tpl = ""
            for p in pieces:
                tpl += p
                if k < len(lits):
                    tpl += MARK % k
                    k += 1
            out.append(("e", (tpl, [unesc(v) for v in lits])))
    return out


def esc(b):
    """octal, not hex: \\x001 has no fixed length in C and runs on into the next digit"""
    r = []
    for c in b:
        if 32 <= c < 127 and c not in (34, 92):
            r.append(chr(c))
        else:
            r.append("\\%03o" % c)
    return "".join(r)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--report", action="store_true")
    a = ap.parse_args()

    files = sorted(SRC.glob("*.c"))
    used = set()
    for f in files:
        for m in USE.finditer(f.read_text(encoding="utf-8")):
            used.add(m.group(1) or m.group(2))

    found = {}                      # name -> (file, matched text, items, had a 0 terminator)
    for f in files:
        text = f.read_text(encoding="utf-8")
        for m in DEF.finditer(text):
            name = m.group(1)
            if name not in used:
                continue
            items = elements(m.group(2))
            has_end = any(k == "end" for k, _ in items)
            items = [it for it in items if it[0] != "end"]
            texts = [v for k, v in items if k == "s"] + [x for k, v in items if k == "e" for x in v[1]]
            if not items or any(not x for x in texts):
                raise SystemExit("gen_pd_pool: %s has an empty name" % name)
            found[name] = (f, m.group(0), items, has_end)

    missing = sorted(used - set(found))
    if missing:
        raise SystemExit("gen_pd_pool: a descriptor takes a table that is not a literal list: %s"
                         % ", ".join(missing))

    seen, pool, offs = {}, bytearray(), {}
    for name in sorted(found):
        rows = []
        for kind, v in found[name][2]:
            if kind == "s":
                if v not in seen:
                    seen[v] = len(pool)
                    pool += v.encode("latin-1") + b"\0"
                rows.append(seen[v])
                continue
            tpl, lits = v
            for x in lits:
                if x not in seen:
                    seen[x] = len(pool)
                    pool += x.encode("latin-1") + b"\0"
            row = tpl
            for i, x in enumerate(lits):
                row = row.replace(MARK % i, "%du" % seen[x])
            rows.append(row)
        offs[name] = rows
    if len(pool) > 0xFFFE:
        raise SystemExit("gen_pd_pool: the pool needs %d B of offsets, over 16 bits" % len(pool))

    for name in sorted(found):                      # the round trip, before anything is written
        back = [None if isinstance(r, str) else pool[r:pool.index(b"\0", r)].decode("latin-1")
                for r in offs[name]]
        want = [v if k == "s" else None for k, v in found[name][2]]
        if back != want:
            raise SystemExit("gen_pd_pool: %s does not round-trip" % name)

    names = sum(len(v[2]) for v in found.values())
    before = sum(4 * len(v[2]) for v in found.values()) + sum(len(s) + 1 for s in seen)
    after = len(pool) + 2 * sum(len(v[2]) + v[3] for v in found.values())
    if a.report:
        print("gen_pd_pool: %d tables, %d names (%d distinct), pool %d B" % (len(found), names, len(seen), len(pool)))
        print("gen_pd_pool: pointers + text %d B, pool + offsets %d B, data %+d B" % (before, after, after - before))
        return 0

    lines = ["/* generated by tools/gen_pd_pool.py: the parameter names as one pool and a 16-bit offset each.",
             " * Do not edit: the strings live in the sources the generator reads. PD_POOL is one copy of the text",
             " * and each table keeps its own name as a macro, so no reader had to learn a new identifier. */",
             "#ifndef PD_POOL_H",
             "#define PD_POOL_H",
             "",
             '#define PD_POOL_LEN %du' % (len(pool) - 1),
             'static const char PD_POOL[%d] = "%s";' % (len(pool), esc(pool)),
             "",
             "/* the end of a name list that had a 0 terminator: 0 is a valid offset, so the end is 0xFFFF */",
             "#define PD_END 0xFFFFu",
             ""]
    for name in sorted(found):
        rows = offs[name] + ([0xFFFF] if found[name][3] else [])
        lines.append("static const uint16_t %s_OFF[%d] = {" % (name, len(rows)))
        for i in range(0, len(rows), 12):
            lines.append("    " + " ".join(("%du," % v if isinstance(v, int) else "(%s)," % v)
                                           for v in rows[i:i + 12]))
        lines.append("};")
        lines.append("#define %s %s_OFF" % (name, name))
    lines += ["", "#endif"]
    generated = "\n".join(lines) + "\n"

    if a.check:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != generated:
            print("gen_pd_pool: build/gen/pd_pool.h is stale, run tools/gen_pd_pool.py")
            return 1
        print("gen_pd_pool: header current (%d tables, %d names, %d B of pool)" % (len(found), names, len(pool)))
        return 0

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(generated, encoding="utf-8", newline="\n")
    for name, (f, matched, _items, _end) in found.items():
        text = f.read_text(encoding="utf-8")
        marker = ("/* (3.3.39) %s lives in build/gen/pd_pool.h: one pool and a 16-bit offset a name\n"
                  " * (tools/gen_pd_pool.py, round-tripped string by string). */\n" % name)
        f.write_text(text.replace(matched, marker, 1), encoding="utf-8", newline="\n")
    print("gen_pd_pool: wrote %s; %d tables, %d names, pool %d B, data %+d B"
          % (OUT.relative_to(ROOT), len(found), names, len(pool), after - before))
    return 0


if __name__ == "__main__":
    sys.exit(main())
