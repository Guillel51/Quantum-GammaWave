#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""WORST-CASE STACK DEPTH, READ FROM THE ELF THE UNIT RUNS.

(FASE 2/6 2026-12-26) The crash captures we have (Issue #113, v3.5.5) say where the CPU stopped, not how deep it was.
Stack overflow is the one family that no detector can report from inside: the record is written on the stack that just
ran out. This tool answers the question with the artefact CI already builds: for each root (a vector, the audio ISR,
the timer that nests in it, the boot, the second core) it walks the call graph of the disassembly and sums each
function's frame, so the number can be put against `_sstack_top - _sstack_lo`.

What it reads, and what it does not:
    frames   every `[--sp] = {...}` (4 bytes per register) and `sp += -N` in a function's prologue, before its first
             call. A function that releases and re-acquires inside a loop is out of scope for a static bound.
    edges    `call` targets with a symbolic name and an address; a tail call (`goto` to a function start) is not
             counted as a frame, which can only understate.
    roots    given on the command line: a vector, the boot, the loop.

Class of evidence: static analysis of the ELF, on the host. It is NOT a measurement on the AC791N, and it does not
replace the paint (`hal/fm1_stack.h`) that the console's `stack` prints after a run. It is the number that says whether
a chain CAN fit, before a unit ever runs it.

Usage:
    tools/stack_scan.py build/a1/felucca.dis build/a1/felucca.elf [--root NAME ...] [--top N]
Without --root it reports the roots the firmware's own interrupts and cores enter through.
"""
import os
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOTS = ["fm1_alnk0_irq", "fm1_timer5_irq", "fm1_main", "fm1_cstart", "fm1_c1_main"]
ROOT = Path(__file__).resolve().parent.parent


def read_windows(ld):
    """the four stack addresses, from the linker script the image is built with"""
    text = ld.read_text(errors="ignore")
    def val(name):
        m = re.search(r"\b%s\s*=\s*(0x[0-9A-Fa-f]+)" % name, text)
        if not m:
            raise SystemExit("app.ld does not assign %s" % name)
        return int(m.group(1), 16)
    return val("_ustack_lo"), val("_ustack_top"), val("_sstack_lo"), val("_sstack_top")

LINE = re.compile(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+\s*(.*)$")
CALL = re.compile(r"call\s+(-?\d+)\s+<([^>]+?)(?:\s*:\s*([0-9a-f]+)\s*)?>")
PUSH = re.compile(r"\[--sp\]\s*=\s*\{([^}]*)\}")
SPADD = re.compile(r"sp\s*\+=\s*(-?\d+)")


def nm(elf):
    """(addr, size, name) of every defined function.

    The build already writes `<elf>.syms` (objdump -t), which is what tools/budget.py reads and the only listing
    that exists inside CI, where no llvm-nm is on PATH; llvm-nm is the fallback for a bare checkout."""
    syms = []
    listing = elf.with_suffix(".syms")
    if listing.exists():
        for line in listing.read_text(errors="ignore").splitlines():
            f = line.split()
            # nm -S (addr size type name), nm (addr type name), objdump -t (addr flags type section size name)
            if len(f) == 4:
                a, n, kind, name = f[0], f[1], f[2], f[3]
            elif len(f) == 3:
                a, n, kind, name = f[0], "0", f[1], f[2]
            elif len(f) >= 6:
                a, n, kind, name = f[0], f[4], f[2], f[-1]
            else:
                continue
            if kind not in ("t", "T", "w", "W"):
                continue
            try:
                syms.append((int(a, 16), int(n, 16), name))
            except ValueError:
                continue
        syms.sort()
        # a vector stub has size 0: its body runs to the next symbol, which is what the walk needs
        fixed = []
        for i, (a, n, name) in enumerate(syms):
            if not n and i + 1 < len(syms):
                n = syms[i + 1][0] - a
            if n:
                fixed.append((a, n, name))
        if fixed:
            return fixed
        return []
    nm_bin = None
    tried = []
    cands = []
    if os.environ.get("JIELI_TOOLCHAIN"):
        tc = Path(os.environ["JIELI_TOOLCHAIN"]) / "bin"
        cands += [str(tc / "llvm-nm"), str(tc / "nm")]
    cands += ["llvm-nm", "nm"]
    for cand in cands:
        try:
            # (v3.5.83) A GNU nm reads a pi32v2 ELF as unreadable and says so on stderr with an empty stdout, so a
            # binary that runs is not a binary that works: the first listing that comes back is the one that counts.
            out = subprocess.run([cand, "--version"], capture_output=True, text=True).stdout
            if "LLVM" not in out and "GNU" in out:
                tried.append(cand + " (GNU nm cannot read the pi32v2 image)")
                continue
            nm_bin = cand
            break
        except OSError:
            tried.append(cand + " (not found)")
            continue
    if nm_bin is None:
        raise SystemExit("no symbol listing: %s is unusable and no llvm-nm ran (%s)" % (listing, "; ".join(tried)))
    out = subprocess.run([nm_bin, "--print-size", "--defined-only", str(elf)],
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        f = line.split()
        if len(f) != 4:
            continue
        try:
            a, n = int(f[0], 16), int(f[1], 16)
        except ValueError:
            continue
        if n and f[2].lower() in ("t", "w"):
            syms.append((a, n, f[3]))
    syms.sort()
    return syms


def owner(syms, addr):
    for a, n, name in syms:
        if a <= addr < a + n:
            return name
    return None


def scan(dis):
    """address -> list of (kind, payload) in order"""
    ins = defaultdict(list)
    for line in open(dis, errors="ignore"):
        m = LINE.match(line.rstrip("\n"))
        if not m:
            continue
        ins[int(m.group(1), 16)].append(m.group(2))
    return ins


def frames_and_calls(ins, syms, addr, size):
    """the frame this function establishes before its first call, and the functions it calls"""
    frame = 0
    calls = []
    for a in sorted(k for k in ins if addr <= k < addr + size):
        for text in ins[a]:
            m = PUSH.search(text)
            if m and not calls:
                regs = [r.strip() for r in m.group(1).split(",") if r.strip()]
                frame += 4 * len(regs)
                continue
            m = SPADD.search(text)
            if m and not calls:
                v = int(m.group(1))
                if v < 0:
                    frame += -v
                continue
            m = CALL.search(text)
            if m:
                tgt = m.group(3)
                if tgt:
                    calls.append(int(tgt, 16))
                else:
                    calls.append(m.group(2))
    return frame, calls


def labels(dis):
    """(addr, size, name) from the listing's own `name:` lines: the one symbol source every checkout has,
    whatever nm printed or did not print. A label's body runs to the next label."""
    found = []
    pending = None
    for line in open(dis, errors="ignore"):
        s = line.rstrip("\n")
        if s and not s[0].isspace() and s.endswith(":") and ":" not in s[:-1]:
            name = s[:-1]
            pending = name if re.match(r"^[A-Za-z_$][\w.$]*$", name) else None   # not a .L label: those split a body
            continue
        m = LINE.match(s)
        if m and pending:
            found.append((int(m.group(1), 16), pending))
            pending = None
    found.sort()
    out = []
    for i, (a, name) in enumerate(found):
        if i + 1 < len(found) and found[i + 1][0] > a:
            out.append((a, found[i + 1][0] - a, name))
    return out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    dis, elf = Path(argv[0]), Path(argv[1])
    roots = []
    top = 8
    i = 2
    while i < len(argv):
        if argv[i] == "--root":
            roots.append(argv[i + 1])
            i += 2
        elif argv[i] == "--top":
            top = int(argv[i + 1])
            i += 2
        else:
            i += 1
    if not roots:
        roots = ROOTS

    try:
        syms = nm(elf)
    except SystemExit as why:                    # no listing and no nm: the disassembly's own labels are enough
        print("stack scan: %s" % why)
        syms = []
    known = {n for _, _, n in syms}
    extra = [s for s in labels(dis) if s[2] not in known]     # (a label the syms file left out, or a size-0 stub)
    syms = sorted(syms + extra)
    ins = scan(dis)
    sizes = {}
    for a, n, name in syms:
        sizes.setdefault(name, (a, n))

    cache = {}

    def walk(name, seen):
        if name in cache:
            return cache[name]
        if name not in sizes or name in seen:
            return (0, [])
        seen = seen | {name}
        a, n = sizes[name]
        frame, calls = frames_and_calls(ins, syms, a, n)
        best, chain = 0, []
        for c in calls:
            tgt = c if isinstance(c, str) else owner(syms, c)
            if not tgt:
                continue
            d, ch = walk(tgt, seen)
            if d > best:
                best, chain = d, ch
        depth = frame + best
        cache[name] = (depth, [name] + chain)
        return cache[name]

    windows = read_windows(ROOT / "firmware" / "app.ld")
    print("stack scan: %s (%s)" % (elf.name, dis.name))
    print("%-22s %8s  chain" % ("root", "depth"))
    rows = []
    for r in roots:
        if r not in sizes:
            continue
        syms2 = dict(cache)
        cache.clear()
        d, ch = walk(r, frozenset())
        rows.append((d, r, ch))
        cache.clear()
    rows.sort(reverse=True)
    for d, r, ch in rows:
        print("%-22s %6d B  %s" % (r, d, " -> ".join(ch[:6])))
    ulo, utop, slo, stop = windows
    usz, ssz = utop - ulo, stop - slo
    print()
    print("the two stacks (firmware/app.ld): user %d B [_ustack_lo.._ustack_top], supervisor %d B" % (usz, ssz))
    # the deepest supervisor chain that nests: the audio ISR with TIMER5 inside it
    audio = next((d for d, r, _ in rows if r == "fm1_alnk0_irq"), 0)
    timer = next((d for d, r, _ in rows if r == "fm1_timer5_irq"), 0)
    user = next((d for d, r, _ in rows if r == "fm1_main"), 0)
    print("worst user chain: %d B of %d (%.0f %%)" % (user, usz, 100.0 * user / usz))
    if audio and timer:
        print("nested supervisor chain (ALNK0 with TIMER5 inside it): %d B of %d (%.0f %%)"
              % (audio + timer, ssz, 100.0 * (audio + timer) / ssz))
    if "--gate" in argv:
        bad = 0
        if not user:
            print("FAIL  no root resolved: the listing and this ELF do not describe the same image")
            bad = 1
        if not audio or not timer:
            print("FAIL  the interrupt roots did not resolve (ALNK0 %d, TIMER5 %d): the walk saw no vector"
                  % (audio, timer))
            bad = 1
        if user > usz * 70 // 100:
            print("FAIL  the user stack's worst chain passes 70 %% of its window (%d of %d)" % (user, usz))
            bad = 1
        if audio + timer > ssz * 60 // 100:
            print("FAIL  the nested supervisor chain passes 60 %% of its window (%d of %d)"
                  % (audio + timer, ssz))
            bad = 1
        return bad
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
