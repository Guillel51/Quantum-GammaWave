#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/10 2026-12-28) THE THREE STACK TOOLS MUST GIVE THE SAME NUMBER.

They answer one question -- how deep can the stack go on this image -- and on the AC791N listing of v3.6.10 they
answered 4 288 B and 7 632 B. The cause was where a function ends: `tools/stack_worst.py` split a body at every
`name:` line, and a jump table's label (`.GJTIL…`, `.GJTIE…`) sits in the middle of `edit_param`, a 7 040 B function.
That cut the function to 20 lines, lost the calls after the table, and the deepest chain of the image disappeared.

The fixture below is that shape in twenty lines: `alpha` has a jump table in the middle and the call that matters
comes after it. With the symbol table (what tools/stack_parse.py uses) the chain is `_start -> alpha -> beta` and the
number is 44 B. Splitting at every label -- the old rule -- loses the edge and reports 28 B, which is the negative
control this file keeps: a test that passes with both rules would not be measuring anything.

    python3 tests/stack_tools_agree_test.py

It runs the three tools as the release does (`--json`), on a listing written to a temporary directory, and fails if
their worst chain differs from each other, from the symbol-table answer, or if the label rule stops being the wrong
one. It uses no target build: the numbers are the fixture's, and the agreement is what is tested.
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))

DIS = """\
_start:
 1000: 11 22             \t[--sp] = {rets, r15}
 1002: 11 22             \tcall -10 <alpha : 2000 >
 1004: 11 22             \trets

alpha:
 2000: 11 22             \t[--sp] = {rets, r15}
 2002: 11 22             \tsp += -12
 2004: 11 22             \tif (r0) goto 1 <.GJTIE1_0_0_+2 : 2010 >
 2006: 11 22             \tr0 = 1

.GJTIL1_0_0_:
 2008: 11 22             \t< 1 : 0x1 >
 200a: 11 22             \t< 2 : 0x2 >

.GJTIE1_0_0_:
 2010: 11 22             \tcall -10 <beta : 3000 >
 2012: 11 22             \trets

beta:
 3000: 11 22             \t[--sp] = {rets, r15, r14, r13}
 3002: 11 22             \trets
"""

# the symbol table the build writes (`nm -S`: address, size, type, name)
SYMS = """\
00001000 00000006 t _start
00002000 00000014 t alpha
00003000 00000004 t beta
"""

EXPECT_BYTES = 8 + 20 + 16        # _start (2 regs) + alpha (2 regs + 12) + beta (4 regs)
LABEL_SPLIT_BYTES = 28            # the old rule: alpha ends at .GJTIL1_0_0_, its call to beta is outside it

fails = 0


def check(what, ok, detail=""):
    global fails
    print("stack agree: %-64s %s%s" % (what, "ok" if ok else "FAIL", ("  (" + detail + ")") if detail else ""))
    fails += not ok


def run(tool_args, env=None):
    out = subprocess.run([sys.executable] + tool_args, capture_output=True, text=True, cwd=str(ROOT), env=env)
    if out.returncode != 0:
        raise SystemExit("  %s failed (%d): %s%s" % (tool_args[0], out.returncode, out.stdout, out.stderr))
    return json.loads(out.stdout)


def main():
    tmp = Path(tempfile.mkdtemp(prefix="stackagree_"))
    dis, syms = tmp / "fixture.dis", tmp / "fixture.syms"
    dis.write_text(DIS, encoding="utf-8", newline="\n")
    syms.write_text(SYMS, encoding="utf-8", newline="\n")
    dummy_elf = tmp / "fixture.elf"                  # never read: --syms is the source when it is given
    dummy_elf.write_bytes(b"")

    runs = {
        "stack_worst": ["tools/stack_worst.py", str(dummy_elf), "--dis", str(dis), "--syms", str(syms), "--json"],
        "stack_depth": ["tools/stack_depth.py", str(dis), "--syms", str(syms), "--json"],
        "stack_scan": ["tools/stack_scan.py", str(dis), str(dummy_elf), "--syms", str(syms), "--json"],
    }
    got = {}
    for name, args in runs.items():
        try:
            got[name] = run(args)["worst"]
        except SystemExit as why:
            print(str(why))
            check("%s runs on the fixture" % name, False)
            return 1
    for name, w in got.items():
        check("%s: worst chain is the symbol table's answer" % name,
              w["bytes"] == EXPECT_BYTES and w["root"] == "_start" and w["chain"] == ["_start", "alpha", "beta"],
              "%d B from %s: %s" % (w["bytes"], w["root"], " -> ".join(w["chain"])))
    same = len({(w["bytes"], w["root"], tuple(w["chain"])) for w in got.values()}) == 1
    check("the three tools agree with each other (number, root and chain)", same,
          ", ".join("%s %d" % (k, v["bytes"]) for k, v in got.items()))

    # the negative control: the rule that caused the disagreement must still give a different number, or this fixture
    # is not the shape the bug had (a jump table inside a function with the call after it).
    import stack_parse
    split = [(0x1000, 0x0006, "_start"), (0x2000, 0x0008, "alpha"),
             (0x2008, 0x0008, ".GJTIL1_0_0_"), (0x2010, 0x0004, ".GJTIE1_0_0_"), (0x3000, 0x0004, "beta")]
    old = stack_parse.Image(str(dis), split).worst()
    check("the label-splitting rule still reports the WRONG number on this fixture", old[0] == LABEL_SPLIT_BYTES,
          "old rule %d B, symbol table %d B" % (old[0], EXPECT_BYTES))

    # and the real thing, when a build is present: the three must agree on it too (skipped, not failed, without one)
    real = Path("build/felucca.dis")
    real_elf = Path("build/felucca.elf")
    if real.exists() and real_elf.exists():
        vals = {}
        for name, key in (("stack_worst", "worst"), ("stack_scan", "worst")):
            vals[name] = got_real(name, real, real_elf)[key]["bytes"]
        vals["stack_depth"] = got_real("stack_depth", real, real_elf)["worst"]["bytes"]
        check("the three tools agree on build/felucca.dis as well", len(set(vals.values())) == 1,
              ", ".join("%s %d" % kv for kv in vals.items()))
    else:
        print("stack agree: %-64s skip (no build/felucca.dis on this host)" % "the real listing agrees too")

    for p in (dis, syms, dummy_elf):
        try:
            os.unlink(p)
        except OSError:
            pass
    try:
        os.rmdir(tmp)
    except OSError:
        pass
    if fails:
        print("stack agree: %d FAILED" % fails)
        return 1
    print("stack agree: all passed")
    return 0


def got_real(tool, dis, elf):
    if tool == "stack_worst":
        args = ["tools/stack_worst.py", str(elf), "--dis", str(dis), "--json"]
    elif tool == "stack_depth":
        args = ["tools/stack_depth.py", str(dis), "--elf", str(elf), "--json"]
    else:
        args = ["tools/stack_scan.py", str(dis), str(elf), "--json"]
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
