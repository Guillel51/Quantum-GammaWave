#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""WHAT A CHANGE COSTS IN RAM, LOWBUF, POOL AND XIP, BEFORE CI BUILDS THE PACKAGE.

Why this exists
---------------
There is no pi32v2 compiler on this host: the toolchain is a Linux ELF and the target build only happens in CI.
So every memory decision ("does the sixth part fit?", "what did this union free?") waited for a push, a build and
a downloaded artefact. This tool answers the same question from the tree in about a minute, with the class of each
number written next to it.

How it works
------------
1. It compiles the host harness (`tests/load_bench.c`, which includes the whole firmware) for a 32-BIT ABI with
   the real clang and the build's own flags, twice: the reference side (`--ref`, default HEAD, taken in a
   temporary `git worktree`, the working tree is never touched) and the working tree.
2. A 32-bit object has the same pointer width, the same int32/int16 layout and the same alignment rules as
   pi32v2, so the bytes a static object occupies come out equal. That is checked on every run against the
   target map: if a symbol's size disagrees between the map and the reference object, the tool prints the worst
   disagreements and says so, because then the whole estimate is suspect.
3. Code is measured too, and it needs its own unit. The firmware's .c files are FRAGMENTS: they compile inside
   main.c's inclusion chain, not on their own (ui_draw.c does not even know `usb`). The one translation unit that
   includes the whole firmware and does compile for -m32 here is `tests/ui_render.c`, so that is what code is
   measured on, with the same flags. Its functions are keyed `code::<name>` (the harness's own copies of the same
   functions are dropped, so nothing is listed twice). A change that only ADDS code -- a new function -- is a
   symbol one side does not have, and it is attributed by its own section: that is why such a change no longer
   reads as +0. Cost: about a minute and a half per side, on top of the harness.
4. The window each symbol belongs to (RAM .data+.bss, LOWBUF, POOL, XIP) comes from the TARGET map -- the COFF
   object merges `.lowbuf` and `.pool` into `.bss`, so the section name in the object cannot be trusted for that.
   Code is the exception and it is why it can be measured at all: `.text.<sym>` is XIP by definition, map or not.
5. It prints the delta per window, the new usage against the window size and its floor (from
   `build/resources.json`, written by `tools/resource_map.py`, XIP included under `regions.XIP`), and PASS/FAIL
   for each.

Classes of evidence (AGENTS.md §4)
----------------------------------
  RAM / LOWBUF / POOL   bytes: exact for the 32-bit ABI, as long as the ABI check is clean.
  XIP                   ESTIMATE. Host codegen is not pi32v2 codegen: use it for the direction and the order of
                        magnitude, and confirm with `tools/resource_map.py` on the CI ELF before a release.
Nothing here is a reading from a unit.

Usage
-----
    python tests/mem_delta.py                 # working tree against HEAD
    python tests/mem_delta.py --ref v3.3.2    # against a tag or commit
    python tests/mem_delta.py --keep          # leave the reference worktree in /tmp for inspection
    python tests/mem_delta.py --top 25        # list more of the symbols that moved
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HARNESS = "tests/load_bench.c"
# The firmware's .c files are fragments: they compile inside main.c's inclusion chain, not on their own (ui_draw.c
# does not even know `usb`). tests/ui_render.c is the one TU that pulls in the WHOLE firmware and does compile for
# -m32 here, so it is the unit code is measured on -- that is what makes a change to ui_graph.c or icons.c visible.
# It costs about 1 min 40 s per side, and it is skipped (and said so) when it does not compile.
CODE_UNIT = "tests/ui_render.c"
MAP = "build/felucca.map"
RESOURCES = "build/resources.json"
CFLAGS = ["-m32", "-Oz", "-w", "-mllvm", "-inline-threshold=1", "-ffunction-sections", "-fdata-sections",
          "-fno-builtin", "-Ibuild/gen", "-Ifirmware/src", "-Itests", "-include", "tests/host_clock.h"]

# the map's section -> the window it is budgeted in (firmware/app.ld, tools/resource_map.py)
WINDOW = {"bss": "ram", "data": "ram", "lowbuf": "lowbuf", "pool": "pool",
          "text": "xip", "rodata": "xip", "ramtext": "ramtext", "noinit": "noinit"}

MAP_LINE = re.compile(r"^\s+\.(\w+)\.(\S+)\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+\S+")
SIZE_LINE = re.compile(r"^\.(\w+)\$(\S+)\s+(\d+)")


def tool(name):
    """clang/llvm-size/llvm-nm from PATH, or the ones `tools/local_session.sh` found in ~/.qg-tools."""
    p = shutil.which(name)
    if p:
        return p
    base = os.path.expanduser("~/.qg-tools")
    if os.path.isdir(base):
        for d in sorted(os.listdir(base), reverse=True):
            cand = os.path.join(base, d, "bin", name + (".exe" if os.name == "nt" else ""))
            if os.path.exists(cand):
                return cand
    raise SystemExit("mem_delta: %s not found (tools/local_session.sh prints the PATH this host needs)" % name)


def parse_map(path):
    """{symbol: (size, window)} from the linker map of the last target build."""
    out = {}
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            m = MAP_LINE.match(line)
            if not m:
                continue
            sec, sym, size = m.group(1), m.group(2), int(m.group(3), 16)
            w = WINDOW.get(sec.split(".")[0] if "." in sec else sec)
            if w:
                out[sym] = (size, w)
    return out


def compile_object(tree, unit=None):
    """compile a unit for a 32-bit ABI inside `tree` and return the object path (or raise)"""
    obj = os.path.join(tempfile.mkdtemp(prefix="mem_delta_obj_"), "harness.o")   # never inside the tree
    # build/gen is generated, git-ignored and not part of a worktree of another commit: it is an input, the same
    # for both sides, so it is taken from the working tree by absolute path (regenerate it first if a generator
    # changed: python -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()")
    flags = [f if f != "-Ibuild/gen" else "-I" + os.path.join(ROOT, "build", "gen") for f in CFLAGS]
    cmd = [tool("clang")] + flags + ["-c", "-o", obj, unit or HARNESS]
    r = subprocess.run(cmd, cwd=tree, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("mem_delta: %s does not compile for -m32 in %s:\n%s"
                         % (unit or HARNESS, tree, r.stderr[:2000]))
    return obj


def compile_whole_firmware(tree):
    """the object of tests/ui_render.c (the whole firmware in one TU) for -m32, or None if it will not compile"""
    ver = "v0.0.0"
    try:
        with open(os.path.join(ROOT, "firmware", "src", "felucca.c"), encoding="utf-8", errors="ignore") as f:
            m = re.search(r'#define FELUCCA_VERSION\s+"([^"]*)"', f.read())
            if m:
                ver = m.group(1)
    except OSError:
        pass
    obj = os.path.join(tempfile.mkdtemp(prefix="mem_delta_code_"), "whole.o")
    flags = [f if f != "-Ibuild/gen" else "-I" + os.path.join(ROOT, "build", "gen") for f in CFLAGS]
    flags.append('-DFELUCCA_VERSION="%s"' % ver)
    r = subprocess.run([tool("clang")] + flags + ["-c", "-o", obj, CODE_UNIT],
                       cwd=tree, capture_output=True, text=True)
    return obj if r.returncode == 0 else None


def symbol_sizes(obj):
    """{symbol: (size, kind)} from the per-symbol COFF sections clang emits with -ffunction/-fdata-sections.

    The kind matters for every symbol the target map does not carry: it is what lets a .text symbol be attributed
    to XIP without guessing, which is the whole point of measuring code and not only data."""
    r = subprocess.run([tool("llvm-size"), "-A", obj], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("mem_delta: llvm-size failed on %s" % obj)
    out = {}
    for line in r.stdout.splitlines():
        m = SIZE_LINE.match(line.strip())
        if not m:
            continue
        kind, sym, size = m.group(1), m.group(2), int(m.group(3))
        if kind not in ("bss", "data", "text", "rdata", "rodata"):
            continue
        sym = sym.lstrip("_")                       # the 32-bit target here is mingw: C names carry one
        old = out.get(sym)
        k = "code" if kind in ("text",) else "data"
        out[sym] = ((old[0] if old else 0) + size, "code" if (old and old[1] == "code") or k == "code" else "data")
    return out


def resources():
    try:
        with open(os.path.join(ROOT, RESOURCES), encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return {}


def limits():
    """{window: (window_bytes, floor_bytes)} from build/resources.json (resource_map.py writes it)"""
    rep = resources()
    lim = {}
    try:
        lim["ram"] = (rep["ram"]["budget"], rep["ram"]["floor"])
    except Exception:
        pass
    for w, key in (("lowbuf", "low"), ("pool", "pool")):
        try:
            lim[w] = (rep[key]["window"], rep[key]["floor"] or 0)
        except Exception:
            pass
    try:                                               # resource_map.py writes the image windows under regions[]
        x = rep["regions"]["XIP"]
        lim["xip"] = (x["window"], x["floor"] or 0)
    except Exception:
        pass
    return lim


def plain(key):
    """the symbol name without the `file::` prefix a separately compiled source gets"""
    return key.split("::")[-1]


def window_of(sym, map_syms, kind):
    """the window a symbol is budgeted in: the target map when it knows it, otherwise the object section's own
    meaning. Code has no ambiguity -- .text.<sym> is XIP -- so a brand-new function lands in XIP; a data symbol the
    map does not carry stays unknown, because COFF merges .lowbuf and .pool into .bss (None, reported as such)"""
    if sym in map_syms and map_syms[sym][1]:
        return map_syms[sym][1]
    return "xip" if kind == "code" else None


def used(windows, syms):
    """{window: bytes} for a {symbol: (size, kind)} map, using the window each symbol has"""
    out = {}
    for sym, (size, kind) in syms.items():
        w = window_of(plain(sym), windows, kind)
        if w:
            out[w] = out.get(w, 0) + size
    return out


def main():
    ap = argparse.ArgumentParser(description="estimate a change's RAM/LOWBUF/POOL (exact) and XIP (estimate)")
    ap.add_argument("--ref", default="HEAD", help="commit or tag to compare against (default HEAD)")
    ap.add_argument("--map", default=MAP, help="linker map of the last target build (default %s)" % MAP)
    ap.add_argument("--top", type=int, default=12, help="how many moved symbols to list")
    ap.add_argument("--keep", action="store_true", help="keep the reference worktree")
    a = ap.parse_args()

    map_path = os.path.join(ROOT, a.map)
    if not os.path.exists(map_path):
        raise SystemExit("mem_delta: %s is missing: the windows and their floors come from the last target build"
                         % a.map)

    work = tempfile.mkdtemp(prefix="mem_delta_")
    ref_tree = os.path.join(work, "ref")
    subprocess.run(["git", "worktree", "add", "--detach", "-q", ref_tree, a.ref], cwd=ROOT, check=True)
    try:
        base_map = parse_map(map_path)
        if not base_map:
            raise SystemExit("mem_delta: the map has no symbols this tool understands")

        obj_ref = compile_object(ref_tree)
        obj_new = compile_object(ROOT)
        ref = symbol_sizes(obj_ref)
        new = symbol_sizes(obj_new)

        # ---- code. The firmware's .c files are fragments, so the only faithful unit here is the one that includes
        # all of them: tests/ui_render.c, compiled for the same 32-bit ABI and the same flags. Its .text symbols are
        # what a XIP delta is made of, and keying them `code::` keeps them apart from the harness's copies (which are
        # dropped when the whole-firmware object is available, so a function is never listed twice).
        o_cref = compile_whole_firmware(ref_tree)
        o_cnew = compile_whole_firmware(ROOT)
        if o_cref and o_cnew:
            cref, cnew = symbol_sizes(o_cref), symbol_sizes(o_cnew)
            for k, v in cref.items():
                if v[1] == "code":
                    ref["code::" + k] = v
            for k, v in cnew.items():
                if v[1] == "code":
                    new["code::" + k] = v
            for d in (ref, new):
                for k in [k for k, v in d.items() if v[1] == "code" and "::" not in k]:
                    del d[k]
            print("mem_delta: code measured on %s (the whole firmware, -m32 -Oz): %d functions"
                  % (CODE_UNIT, sum(1 for v in cnew.values() if v[1] == "code")))
        else:
            print("mem_delta: %s did not compile for -m32 here: the XIP line covers only the harness's own code"
                  % CODE_UNIT)

        # ---- the ABI check: does a 32-bit object reproduce the target's own symbol sizes?
        data_only = lambda s: base_map.get(plain(s), ("", ""))[1] in ("ram", "lowbuf", "pool", "noinit")
        common = [s for s in ref if "::" not in s and s in base_map and base_map[s][0] and data_only(s)]
        bad = [(abs(ref[s][0] - base_map[s][0]), s, ref[s][0], base_map[s][0]) for s in common
               if ref[s][0] != base_map[s][0]]
        bad.sort(reverse=True)
        agree = len(common) - len(bad)
        print("mem_delta: %d symbols in the target map, %d compared with the 32-bit object, %d agree"
              % (len(base_map), len(common), agree))
        hidden = [s for s in base_map if data_only(s) and s not in new]
        if bad:
            print("mem_delta: THE ABI CHECK IS NOT CLEAN -- %d symbol(s) differ; the byte numbers below are not"
                  " trustworthy until that is understood:" % len(bad))
            for d, s, got, want in bad[:5]:
                print("    %-28s object %7d B, map %7d B  (%+d)" % (s, got, want, got - want))
        else:
            print("mem_delta: the ABI check is clean: every data symbol both sides know has the same size")
        print("mem_delta: the harness compiles %d of the %d data symbols in the map; a change to one of the other"
              " %d is invisible here" % (len(common), len([s for s in base_map if data_only(s)]), len(hidden)))

        # ---- deltas, code included. A symbol both sides compile is compared byte for byte; a symbol only ONE side
        # has is a change too (a new function, or one deleted) and is attributed by its own section -- that is what
        # makes a change that only adds code show a number instead of a flat +0. The map still decides the window of
        # the data symbols it carries, because COFF merges .lowbuf and .pool into .bss and the object cannot tell
        # them apart; a data symbol it does not carry is reported as unattributed rather than guessed.
        moved = []
        for s in new:
            if s in ref:
                d = new[s][0] - ref[s][0]
                if d:
                    moved.append((s, ref[s][0], new[s][0], d, window_of(plain(s), base_map, new[s][1])))
            else:
                moved.append((s, 0, new[s][0], new[s][0], window_of(plain(s), base_map, new[s][1])))
        for s in ref:
            if s not in new:
                moved.append((s, ref[s][0], 0, -ref[s][0], window_of(plain(s), base_map, ref[s][1])))
        moved.sort(key=lambda t: -abs(t[3]))

        rep = resources()
        base_used = {"ram": rep.get("ram", {}).get("data_bss", 0),
                     "lowbuf": rep.get("lowbuf", {}).get("used", 0),
                     "pool": rep.get("pool", {}).get("used", 0),
                     "xip": rep.get("regions", {}).get("XIP", {}).get("used", 0)
                            or rep.get("flash", {}).get("image", 0)}
        covered = used(base_map, ref)                      # bytes of each window the harness itself compiles
        delta = {}
        for _, _, _, d, w in moved:
            delta[w or "unattributed"] = delta.get(w or "unattributed", 0) + d
        lim = limits()

        print()
        print("  %-8s %10s %10s %10s %10s %8s  %s" %
              ("window", "base", "delta", "new", "window", "floor", "verdict"))
        rc = 0
        for w in ("ram", "lowbuf", "pool", "xip", "unattributed"):
            if w not in delta and w not in covered:
                continue
            d = delta.get(w, 0)
            if w == "unattributed":
                if d:
                    print("  %-8s %10s %+10d %10s %10s %8s  the map does not carry these symbols (static, or new):"
                          " the total is right, the window is not" % (w, "-", d, "-", "-", "-"))
                continue
            if w == "xip":                                 # code: measured on the change, estimated for the target
                b4 = base_used.get("xip", 0)
                nw = b4 + d
                size, floor = lim.get("xip", (0, 0))
                if size and b4:
                    free = size - nw
                    if free < floor:
                        rc = 2
                    print("  %-8s %10d %+10d %10d %10d %8d  ESTIMATE (host codegen) -- %d free; the CI ELF is the"
                          " number%s" % (w, b4, d, nw, size, floor, free,
                                         " -- UNDER THE FLOOR" if free < floor else ""))
                else:
                    print("  %-8s %10s %+10d %10s %10s %8s  ESTIMATE (host codegen): the CI ELF is the number" %
                          (w, "-", d, "-", "-", "-"))
                continue
            b4 = base_used.get(w, 0)
            nw = b4 + d
            size, floor = lim.get(w, (0, 0))
            if size:
                free = size - nw
                ok = free >= floor
                if not ok:
                    rc = 2
                print("  %-8s %10d %+10d %10d %10d %8d  %s -- %d free" %
                      (w, b4, d, nw, size, floor, "ok" if ok else "OVER THE FLOOR", free))
            else:
                print("  %-8s %10d %+10d %10d %10s %8s  exact (32-bit ABI) -- window size unknown" %
                      (w, b4, d, nw, "-", floor))
        print("  (deltas are bytes of the static objects that changed; RAM/LOWBUF/POOL are exact for the 32-bit"
              " ABI, XIP is an estimate -- confirm it with tools/resource_map.py on the CI ELF)")
        print("  (these are the windows' own numbers from build/resources.json; the app-slot ceiling is a"
              " different limit, see docs/RELEASE_POLICY.md)")

        if moved:
            print()
            print("  the symbols that moved (largest first):")
            for sym, old, nw, d, w in moved[:a.top]:
                print("    %-30s %8d -> %8d  %+7d  %s" % (sym, old, nw, d, w or "?"))
            if len(moved) > a.top:
                print("    ... %d more" % (len(moved) - a.top))
        else:
            print("\n  mem_delta: nothing moved: this tree and %s have the same static footprint" % a.ref)
        return rc
    finally:
        subprocess.run(["git", "worktree", "remove", "--force", ref_tree], cwd=ROOT,
                       capture_output=True, text=True)
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
