#!/usr/bin/env python3
"""Find repeated instruction blocks across .text of a QG disassembly (evidence, not a guess).

Reads the `llvm-objdump` output the target build writes (build/felucca.dis), splits it per function, normalizes
every instruction (drop the address, keep the mnemonic, operands with the immediate/offset zeroed) and hashes
sliding windows. Two windows with the same hash in functions of different names are a candidate for a shared
helper: the printed size is 4 B per instruction (pi32v2), times the number of windows that repeat.
"""
import re
import sys
import collections

LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
WIN = int(sys.argv[2]) if len(sys.argv) > 2 else 15


def norm(text):
    out = []
    for tok in text.replace(",", " ").split():
        if re.fullmatch(r"-?(0x[0-9a-f]+|\d+)", tok):
            out.append("#")
        elif re.fullmatch(r"\.\+?-?(0x[0-9a-f]+|\d+)", tok):
            out.append("#")
        else:
            out.append(tok)
    return " ".join(out)


def main(path):
    funcs = collections.OrderedDict()
    cur = None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LABEL.match(line.strip())
        if m and "<" not in line:
            cur = m.group(1)
            funcs.setdefault(cur, [])
            continue
        m = INSN.match(line)
        if m and cur:
            mn = m.group(3).strip()
            if not mn or mn.startswith("."):
                continue
            funcs[cur].append(norm(mn))
    seen = collections.defaultdict(list)
    for name, ins in funcs.items():
        for i in range(0, len(ins) - WIN + 1):
            seen["\n".join(ins[i:i + WIN])].append((name, i))
    rows = []
    for body, where in seen.items():
        names = {w[0] for w in where}
        # a window inside ONE function counts too: two switch arms of ui_input_frame that do the same five steps
        # are as recoverable as two functions that do, and the cross-function scan cannot see them.
        far = len(where) > 1 and max(w[1] for w in where) - min(w[1] for w in where) >= 4 * WIN
        if len(names) < 2 and not far:
            continue
        rows.append((4 * WIN * (len(where) - 1), sorted(names), body.split("\n")[0]))
    rows.sort(reverse=True)
    total = 0
    for size, names, first in rows[:25]:
        total += size
        print("%6d B  %-40s  %s" % (size, ",".join(n[:19] for n in names[:4]), first[:52]))
    print("windows of %d insns: %d candidates, %d B in the first 25 (upper bound, overlaps counted once each)"
          % (WIN, len(rows), total))


main(sys.argv[1])
