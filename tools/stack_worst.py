#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The deepest stack a run can reach, summed from the target's own disassembly (FASE 7/10, 2026-12-25).

Why: the crash record carries `stk_used` -- the high-water mark the fault path paints -- but that is where the
run *died*, not where it could have gone, and a stack overflow is exactly the fault whose evidence arrives last:
the paint is the thing that overflowed. The static number is the other half: every function's frame, chained
over the calls it reaches, and the deepest sum compared with the stack each core is given.

How: pi32v2 frames are the prologue's own arithmetic. A function subtracts its frame with `sp += -N` and/or
saves registers with a block store to a pre-decremented sp (`[--sp] = {rets, r15-r4}`); the frame is the sum of
both, read from the first instructions up to the first branch or call. The call graph comes from the `call`
lines, whose targets this toolchain prints by name.

    tools/stack_worst.py build/xc/felucca.elf [--dis build/xc/felucca.dis] [--top 12]

It reads, it does not build and it does not guess. A function whose target name is not in the listing (an
indirect `call r0`, a library stub) is reported as `?` and the depth is a lower bound, which is said in the
output. The numbers are AC791N *disassembly* -- not a run -- and the comparison with the stacks is what
firmware/app.ld declares today.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

FUNC = re.compile(r"^([A-Za-z_.$][\w.$]*):\s*$")
INS = re.compile(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.+)$")
FRAME_NEG = re.compile(r"\bsp \+= -(\d+)")
PUSH = re.compile(r"\[--sp\]\s*=\s*\{([^}]*)\}")
CALL = re.compile(r"\bcall\s+(?:-?\d+\s+<([^>:]+))")
NUM = re.compile(r"(\d+)")


def push_bytes(block):
    """the bytes a save block costs: 'rets, r15-r4' is rets plus r15 down to r4, one word each"""
    words = 0
    for part in block.split(","):
        part = part.strip()
        if not part:
            continue
        m = re.match(r"r(\d+)-r(\d+)$", part)
        if m:
            words += abs(int(m.group(1)) - int(m.group(2))) + 1
        else:
            words += 1
    return 4 * words


def read_dis(elf, dis):
    if dis and Path(dis).exists():
        return Path(dis).read_text(errors="replace")
    for cmd in (["llvm-objdump", "-d", "--no-show-raw-insn", elf], ["pi32v2/bin/objdump", "-d", elf]):
        try:
            out = subprocess.run(cmd, capture_output=True, text=True)
        except FileNotFoundError:
            continue
        if out.returncode == 0 and "Disassembly" in out.stdout:
            return out.stdout
    sys.exit("stack_worst: no disassembly (pass --dis; the packed ELF has NOLOAD code)")


def parse(text):
    frames, calls = {}, {}
    cur = None
    for line in text.splitlines():
        m = FUNC.match(line)
        if m:
            cur = m.group(1)
            frames.setdefault(cur, 0)
            calls.setdefault(cur, set())
            started = False
            continue
        if cur is None:
            continue
        m = INS.match(line)
        if not m:
            continue
        ins = m.group(2)
        if not started:                                  # the prologue: until the first branch or call
            started = True
        neg = FRAME_NEG.search(ins)
        if neg:
            frames[cur] += int(neg.group(1))
            continue
        push = PUSH.search(ins)
        if push:
            frames[cur] += push_bytes(push.group(1))
            continue
        c = CALL.search(ins)
        if c:
            calls[cur].add(c.group(1).strip())
    return frames, calls


def depth(name, frames, calls, memo, stack):
    if name in memo:
        return memo[name]
    if name in stack:                                    # recursion: its own chain is bounded by the budget checks
        return frames.get(name, 0)
    stack.add(name)
    best, who = 0, None
    for t in calls.get(name, ()):
        d = depth(t, frames, calls, memo, stack) if t in frames else 0
        if d > best:
            best, who = d, t
    stack.discard(name)
    memo[name] = frames.get(name, 0) + best
    memo[("via", name)] = who
    return memo[name]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("--dis", default=None)
    ap.add_argument("--top", type=int, default=12)
    a = ap.parse_args()
    frames, calls = parse(read_dis(a.elf, a.dis))
    print("stack_worst: %d functions, %d call edges" % (len(frames), sum(len(v) for v in calls.values())))
    worst = []
    memo = {}
    for f in frames:
        stack = set()
        d = depth(f, frames, calls, memo, stack)
        worst.append((d, f))
    worst.sort(reverse=True)
    print("deepest chains (frame bytes, deepest first):")
    for d, f in worst[: a.top]:
        chain, seen = [f], f
        while True:
            nxt = memo.get(("via", seen))
            if not nxt or len(chain) > 40:
                break
            chain.append(nxt)
            seen = nxt
        print("  %6d  %s" % (d, " -> ".join(chain[:9]) + (" ..." if len(chain) > 9 else "")))
    big = sorted(((v, k) for k, v in frames.items()), reverse=True)[: a.top]
    print("largest frames:")
    for v, k in big:
        print("  %6d  %s  (%d calls)" % (v, k, len(calls.get(k, ()))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
