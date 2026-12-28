#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/10 2026-12-28) ONE PARSER FOR THE THREE STACK TOOLS, BECAUSE THEY DISAGREED BY 45 %.

`tools/stack_worst.py`, `tools/stack_depth.py` and `tools/stack_scan.py` answered the same question -- how deep can
the stack go on this image -- and on the AC791N listing of v3.6.10 two of them said 4 288 B and the third 7 632 B.
The difference was not a threshold: it was how each one decided where a function ends.

    stack_worst   split a body at every `name:` line, including the `.GJTIE…` / `.GJTIL…` labels the compiler
                  emits for a jump table. `edit_param` is 7 040 B of code with a table in the middle: the walk saw
                  20 lines of it, missed the calls after the table, and the deepest chain in the image vanished.
    stack_depth   ignored labels that start with a dot, which merged the table into its function (right answer) but
                  resolved calls by name only and kept a memo computed under a recursion cut (an understated number
                  remembered for every other root).
    stack_scan    used the ELF's symbol table (start + size), which is the only boundary that is a fact: it was the
                  one giving 7 632 B.

This module is the one model all three use now:

  * FUNCTION BOUNDARIES come from the symbol table: `<elf>.syms` (what the build writes and what CI has), else
    llvm-nm, else the listing's own labels with a dot-prefixed name rejected (a jump table is not a function).
  * A FRAME is the prologue up to the first call: `[--sp] = {rets, r15-r4}` costs 4 B a register, `sp += -N`
    costs N. Anything after the first call is work, not the frame.
  * AN EDGE is a `call` with a static target, resolved by the target's ADDRESS to its symbol; a target with no
    symbol and no address (`call rN`) is counted as indirect and makes the chain a lower bound.
  * The DEPTH of a root is the longest path from it, cutting a cycle at the node that repeats. A value computed
    under a cut is never remembered, so one root cannot understate another.
  * TIES go to the alphabetically first child, so the three tools print the same chain, not only the same number.

It is a static analysis of the target's own listing: not a cycle count, not a measurement on the unit, and a lower
bound wherever a `call rN` appears.
"""
import re
import subprocess
from bisect import bisect_right
from pathlib import Path

LINE = re.compile(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+\s*(.*)$")
CALL = re.compile(r"call\s+(-?\d+)\s+<([^>]+?)(?:\s*:\s*([0-9a-f]+)\s*)?>")
INDIRECT = re.compile(r"\bcall\s+(r\d+|\[r\d+\])")
PUSH = re.compile(r"\[--sp\]\s*=\s*\{([^}]*)\}")
SPADD = re.compile(r"sp\s*\+=\s*(-?\d+)")


def read_dis(path):
    """address -> list of instruction texts, in the listing's order"""
    ins = {}
    for line in open(path, errors="ignore"):
        m = LINE.match(line.rstrip("\n"))
        if not m:
            continue
        ins.setdefault(int(m.group(1), 16), []).append(m.group(2))
    return ins


def _from_syms_file(path):
    syms = []
    for line in Path(path).read_text(errors="ignore").splitlines():
        f = line.split()
        if len(f) == 4:                      # nm -S: addr size type name
            a, n, kind, name = f
        elif len(f) == 3:                    # nm: addr type name
            a, kind, name, n = f[0], f[1], f[2], "0"
        elif len(f) >= 6:                    # objdump -t: addr flags type section size name
            a, n, kind, name = f[0], f[4], f[2], f[-1]
        else:
            continue
        if kind not in ("t", "T", "w", "W"):
            continue
        try:
            a, n = int(a, 16), int(n, 16)
        except ValueError:
            continue
        if n:
            syms.append((a, n, name))
    return syms


def _from_nm(elf):
    for cand in ("llvm-nm", "nm"):
        try:
            if "GNU" in subprocess.run([cand, "--version"], capture_output=True, text=True).stdout:
                continue                       # a GNU nm reads the pi32v2 image as unreadable
            out = subprocess.run([cand, "--print-size", "--defined-only", str(elf)],
                                 capture_output=True, text=True).stdout
        except OSError:
            continue
        syms = []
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
        if syms:
            return syms
    return []


def _from_labels(dis):
    """the listing's own labels, for a checkout with no symbol listing at all. A name that starts with a dot is a
    jump table or a local label, never a function, and it does not split a body."""
    found, pending = [], None
    for line in open(dis, errors="ignore"):
        s = line.rstrip("\n")
        if s and not s[0].isspace() and s.endswith(":") and ":" not in s[:-1]:
            name = s[:-1]
            pending = name if re.match(r"^[A-Za-z_$][\w.$]*$", name) else None
            continue
        m = LINE.match(s)
        if m and pending:
            found.append((int(m.group(1), 16), pending))
            pending = None
    found.sort()
    return [(a, found[i + 1][0] - a, n) for i, (a, n) in enumerate(found) if i + 1 < len(found)]


def symbols(elf=None, syms=None, dis=None):
    """(addr, size, name) of every function, best source first. A size of 0 owns no range and is dropped."""
    if syms:
        got = _from_syms_file(syms)
        if got:
            return sorted(got)
    if elf:
        for cand in (Path(str(elf) + ".syms"), Path(str(elf)).with_suffix(".syms")):
            if cand.exists():
                got = _from_syms_file(cand)
                if got:
                    return sorted(got)
        got = _from_nm(elf)
        if got:
            return sorted(got)
    if dis:
        return sorted(_from_labels(dis))
    return []


class Image:
    """frames, edges and the longest chain, from one listing and one symbol list."""

    def __init__(self, dis, syms):
        self.ins = read_dis(dis) if not isinstance(dis, dict) else dis
        self.syms = sorted(syms)
        self.size = {}
        for a, n, name in self.syms:
            self.size.setdefault(name, (a, n))
        self._start = [a for a, _, _ in self.syms]
        self._name = [nm for _, _, nm in self.syms]
        self.frames, self.calls, self.indirect = {}, {}, {}
        # ONE PASS OVER THE LISTING, NOT ONE PER FUNCTION: assigning every address to its owner by scanning the whole
        # listing inside each function's walk is O(functions x instructions) and took minutes on the 2 292 symbols of
        # the v3.6.10 image. Here each address is resolved once (a bisect) and appended to its owner.
        by_fn = {}
        for a in sorted(self.ins):
            o = self.owner(a)
            if o:
                by_fn.setdefault(o, []).extend(self.ins[a])
        for name in self.size:
            f, c, ind = self._one(by_fn.get(name, ()))
            self.frames[name], self.calls[name], self.indirect[name] = f, c, ind
        self._memo = {}

    def _one(self, texts):
        frame, calls, indirect = 0, [], 0
        for text in texts:
                if INDIRECT.search(text):
                    indirect += 1
                    continue
                m = PUSH.search(text)
                if m and not calls:                       # the frame is what is reserved BEFORE the first call
                    frame += 4 * len([r for r in m.group(1).split(",") if r.strip()])
                    continue
                m = SPADD.search(text)
                if m and not calls:
                    v = int(m.group(1))
                    if v < 0:
                        frame += -v
                    continue
                m = CALL.search(text)
                if m:
                    calls.append(int(m.group(3), 16) if m.group(3) else m.group(2))
        return frame, calls, indirect

    def owner(self, addr):
        """the symbol whose [start, start+size) holds this address, or None"""
        i = bisect_right(self._start, addr) - 1
        for k in range(i, max(-1, i - 4), -1):            # (symbols can share a start: a stub and its body)
            a, n, _ = self.syms[k]
            if a <= addr < a + n:
                return self._name[k]
        return None

    def _walk(self, name, seen):
        if name in self._memo:
            return self._memo[name]
        if name not in self.size or name in seen:
            return 0, (), False, name in seen
        here = seen | {name}
        best, chain, lower, cut = 0, (), False, False
        for tgt in sorted(set(t for t in (self.owner(c) if not isinstance(c, str) else c
                                          for c in self.calls.get(name, ())) if t and t in self.size)):
            d, ch, lo, c = self._walk(tgt, here)
            cut = cut or c
            if d > best or (d == best and chain and tgt < chain[0]):
                best, chain, lower = d, ch, lo          # (ch already starts with tgt: no name is repeated)
        out = (self.frames.get(name, 0) + best, (name,) + chain, lower or self.indirect.get(name, 0) > 0, cut)
        if not cut:
            self._memo[name] = out                         # a cut-free chain is the same for every root
        return out

    def depth(self, root):
        """(bytes, chain, lower) of the longest chain from `root`"""
        d, ch, lo, _ = self._walk(root, frozenset())
        return d, ch, lo

    def worst(self, roots=None):
        """(bytes, root, chain, lower) for the deepest root; ties go to the alphabetically first root"""
        best = (0, "", (), False)
        self._memo = {}
        for name in sorted(roots if roots is not None else self.size):
            if name not in self.size:
                continue
            d, ch, lo = self.depth(name)
            if d > best[0] or (d == best[0] and name < best[1]):
                best = (d, name, ch, lo)
        return best

    def biggest(self, n=12):
        return sorted(((v, k) for k, v in self.frames.items() if v), reverse=True)[:n]


def load(dis, elf=None, syms=None):
    """an Image from a listing plus the best symbol source available"""
    return Image(dis, symbols(elf=elf, syms=syms, dis=dis))
