#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(v3.5.15) CASE B: NO INTERRUPT HANDLER REACHES THE FLASH.

The second crash record named `isr_timer5+2`: a fault inside TIMER5's handler. A handler that touches the flash takes
an XIP-off window *inside an interrupt*, where only RAM code can run: the audio ISR comes back in the middle of a
buffer, the SFC window is shared, and a fault there has no report. The rule lived in comments and in one review of
the OTA path; nothing ran it.

Why the linked image and not the sources: a handler's reachability crosses calls and tables, and a name is not a
rule. A first cut of this test did it by prefix and cried wolf three times -- `seq.c` has its own `fl_*` (the flam
counter, `fl_reset`) and its own `st_*` (step state), and neither is the flash. The forbidden set is therefore built
from WHERE the code lives, not from how it is spelled:

  * every function defined in the flash driver (`hal/fm1_flash.h`) and in `src/storage.c`, `src/project.c`,
    `src/ota_hw.c`, `src/upreset.c`, `src/fm6_vbank.c`;
  * every function whose body writes `SFC_CON`;
  * the two names the driver exports as entry points (`fl_enter`, `fl_exit`).

The walk: from every handler the tree attaches (`hal/fm1_isr.S` wrappers and every `fm1_*_start(fn, prio)` in
`src/`), over the call graph of `build/felucca.dis`, transitively.

What it fails on: a reachable name in that set; an attached handler with no body in the image; a call the listing
does not name (its target is computed from the branch offset and looked up in the symbol table, and an unresolved one
is reported, never skipped); no handler found; no image or no symbols (blocked, never green); and its own self-check,
which feeds a handler that calls `fl_read` and requires the walk to reject it.

  python3 tests/isr_flash_test.py [build/felucca.dis]
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIS = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "felucca.dis"
ELF = ROOT / "build" / "felucca.elf"
FW = ROOT / "firmware"

ISR_ASM = re.compile(r"(?m)^[ \t]*FM1_ISR[ \t]+([A-Za-z_]\w*)[ \t]*,[ \t]*([A-Za-z_]\w*)")
ATTACH = re.compile(r"\bfm1_(?:audio|timer5)_start[ \t]*\([ \t]*([A-Za-z_]\w*)")
LABEL = re.compile(r"^([A-Za-z_.][\w.]*):\s*$")
CALL = re.compile(r"\bcall\b[^<]*<([A-Za-z_.][\w.]*)\s*:")
CALL_REL = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s)+)\s*\bcall\s+(-?\d+)\s*$")
DEF = re.compile(r"(?m)^[ \t]*(?:static[ \t]+)?(?:[A-Za-z_][\w \t\*]*?)\b([A-Za-z_]\w*)[ \t]*\([^;{]*\)[ \t]*"
                 r"(?:/\*[^*]*\*/[ \t]*)?(?:\r?\n[ \t]*)?(?:/\*[^*]*\*/[ \t]*(?:\r?\n[ \t]*)?)?\{")
SFC = re.compile(r"\bSFC_CON\b")
STORAGE = ("storage.c", "project.c", "ota_hw.c", "upreset.c", "fm6_vbank.c")


def bodies(text):
    out = {}
    for m in DEF.finditer(text):
        i = m.end() - 1
        depth = 0
        for j in range(i, len(text)):
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    out.setdefault(m.group(1), text[i:j + 1])
                    break
    return out


def forbidden():
    """The names no handler may reach, from where the code lives."""
    names = {"fl_enter", "fl_exit"}
    flash_h = FW / "hal" / "fm1_flash.h"
    if flash_h.exists():
        names |= set(bodies(flash_h.read_text(errors="ignore")))
    for p in (FW / "src").glob("*.c"):
        if p.name in STORAGE:
            names |= set(bodies(p.read_text(errors="ignore")))
    for p in list((FW / "src").glob("*.c")) + list((FW / "hal").glob("*.h")):
        for fn, body in bodies(p.read_text(errors="ignore")).items():
            if SFC.search(body):
                names.add(fn)
    return names


def handlers():
    wrap, attached = {}, set()
    for p in sorted(FW.rglob("*")):
        if p.suffix not in (".S", ".c"):
            continue
        t = p.read_text(errors="ignore")
        if p.suffix == ".S":
            wrap.update({a: b for a, b in ISR_ASM.findall(t)})
        elif p.parent.name == "src":
            attached.update(ATTACH.findall(t))
    return set(wrap) | {wrap.get(h, h) for h in attached}, wrap


def symbols():
    """{name: (addr, size)} for the functions in the linked image."""
    out = {}
    r = subprocess.run(["readelf", "-sW", str(ELF)], capture_output=True, text=True)
    if r.returncode:
        return out
    for line in r.stdout.splitlines():
        f = line.split()
        if len(f) >= 8 and f[3] in ("FUNC", "IFUNC"):
            try:
                out.setdefault(f[7], (int(f[1], 16), int(f[2])))
            except ValueError:
                pass
    return out


def graph(path, syms):
    edges, unnamed, cur = {}, [], None
    for line in path.read_text(errors="ignore").splitlines():
        m = LABEL.match(line.strip())
        if m:
            cur = m.group(1)
            edges.setdefault(cur, set())
            continue
        if cur is None:
            continue
        m = CALL.search(line)
        if m:
            edges[cur].add(m.group(1).split("+")[0])
            continue
        m = CALL_REL.match(line)
        if m:
            addr, raw, off = int(m.group(1), 16), len(m.group(2).split()), int(m.group(3))
            target = addr + raw + off
            hit = [n for n, (a, s) in syms.items() if a <= target < a + max(s, 1)]
            if hit:
                edges[cur].add(hit[0])
            else:
                unnamed.append((cur, hex(target)))
    return edges, unnamed


def reach(start, edges, bad):
    seen, stack, hits = {start}, [start], []
    while stack:
        fn = stack.pop()
        for c in edges.get(fn, ()):
            if c in bad:
                hits.append("%s -> %s" % (fn, c))
            if c not in seen:
                seen.add(c)
                stack.append(c)
    return hits


def main():
    names, wrap = handlers()
    bad = forbidden()
    fails = []
    print("isr flash: asm wrappers: %s" % (", ".join("%s->%s" % kv for kv in sorted(wrap.items())) or "none"))
    print("isr flash: handlers attached by the tree: %s" % (", ".join(sorted(names)) or "none"))
    print("isr flash: %d names are the flash or the stored state (from where they are defined)" % len(bad))
    if not names:
        fails.append("no handler was found: the attach sites changed, so this test proves nothing")

    # the self-check: the walk has to reject a handler that calls the flash, on the same graph code path
    if not reach("isr_sample", {"isr_sample": {"fl_read"}, "fl_read": set()}, {"fl_read"}):
        fails.append("self-check: a handler that calls fl_read was not reported")

    if not DIS.exists() or not ELF.exists():
        for f in fails:
            print("FAIL  " + f)
        print("isr_flash: blocked -- %s and %s are needed (run tools/build.py); the reachability was NOT proven"
              % (DIS.name, ELF.name))
        return 2

    syms = symbols()
    if not syms:
        print("isr_flash: blocked -- readelf gave no function symbols for %s" % ELF.name)
        return 2
    edges, unnamed = graph(DIS, syms)
    print("isr flash: %d functions in %s" % (len(edges), DIS.name))

    reachable = set()
    for h in sorted(names):
        if h not in edges:
            fails.append("%s: attached but not in the image, so its reachability cannot be read" % h)
            continue
        for hit in reach(h, edges, bad):
            fails.append("%s reaches the flash: %s" % (h, hit))
        for fn, addr in unnamed:
            if fn == h:
                fails.append("%s: a call at %s could not be resolved to a name" % (h, addr))
        reachable |= {c for c in edges.get(h, ())}

    for f in fails:
        print("FAIL  " + f)
    print("isr_flash: %s" % ("ok (no handler reaches the flash, the stored state or SFC_CON)" if not fails
                             else "%d failure(s)" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
