#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Decode the four `TR` words (and `PV`) of a crash page against one exact ELF.

WHAT THE PAGE SHOWS. `ui_dxb_crash.c` prints, on page 2, `etm[0..3]` as `TR %08X` and then, when
`fm1_cr_prev[0]` is not zero, `PV <count decimal> <pc hex>`. The four `etm` words mean two different things
and the page does not say which:

  * a FAULT record: `fm1_irq.h`'s tail writes the branch trace there -- return addresses;
  * a HANG record: `main.c`'s watchdog block writes WHO STOPPED there instead --
    `etm[0]` = `felucca_dbg.loop_ms` (the loop's millisecond clock at its last pass, also printed as `LOOP n ms`),
    `etm[1]` = the audio halves the loop had then, `etm[2]` = the halves found at the reset,
    `etm[3]` = `prev_in_audio` (0 or 1).

So a hang's `TR` words are NOT addresses and must not be symbolized. This tool decides per word: it reads the
record (`--record`, the JSON `tools/fm1_crash.py` writes), uses `vec == 0xFFFFFFFF` as the hang test, and for a
hang it prints the counters and the `AUD+n` verdict instead of pretending the words are code. For a fault it
resolves each return address in the image the ELF describes, by symbol and offset, and prints the instructions
around it from the build's own disassembly.

THE BASE. The AC791N's XIP image is based at 0x02000000; the branch trace stores the bare offset (a word like
`0002C470` is `0x0202C470` in the image), which is why a fault's `TR` needs the base added before it resolves.
Only a word below the image's own span is treated as an offset; anything else is reported as not code.

    python3 tools/fm1_tr.py --record artifacts/forensics/v3.5.100-watchdog/fm1_crash_after_watchdog.json
    python3 tools/fm1_tr.py --elf firmware/build/felucca.elf --words 0202C470,020757BB
    python3 tools/fm1_tr.py --record r.json --dis firmware/build/felucca.dis --context 4

Nothing here guesses: a word that does not land inside a known symbol is reported as `???` with the numbers
that were tried, never given a name from a different build.
"""
import argparse
import json
import os
import re
import subprocess
import sys

XIP_BASE = 0x02000000
TOOL = "tools/fm1_tr.py"
# fm1_crash.h / crash_info.h constants the record carries (v3.6.19 and later for the PART ones)
CR_MAGIC = 0x43525348             # FM1_CRASH_MAGIC ("CRSH")
CR_NESTED = 1                     # FM1_CR_NESTED: a second fault was kept out (2ND)
CR_FULL = 2                       # FM1_CR_FULL: the XIP tail ran and wrote the branch trace
CR_INISR = 0x80                   # FM1_CR_INISR: ssp was below the supervisor top (an ISR was running)
CR_STKT = 0x53544B54              # etm[3] sentinel of a PART capture of v3.6.19+
CR_PC_FLAG = 0x00800000           # CR_PC_FLAG: bit 23 marks a PC in the XIP window (cr_pc_norm)


def norm_pc(w):
    """(value, note): clear the XIP PC flag the way cr_pc_norm() does; anything else is left as it is."""
    if w & CR_PC_FLAG:
        n = w & ~CR_PC_FLAG
        if XIP_BASE <= n < XIP_BASE + 0x100000:
            return n, "PC flag bit 23 cleared"
    return w, ""


def pv_line(pv):
    """the page's `PV <count decimal> <pc hex>` pair: previous incident, not this record's."""
    m = re.match(r"^\s*(\d+)\s+([0-9A-Fa-f]{1,8})\s*$", pv)
    if not m:
        print("\nPV %r: does not parse as `<count> <pc>`; the page prints the pair that way." % pv)
        return
    print("\nPV: previous incident count %s, its pc 0x%08X (the previous record, not this incident's pc)"
          % (m.group(1), int(m.group(2), 16)))


def run(cmd):
    try:
        r = subprocess.run(cmd, capture_output=True, text=True)
        return r.stdout
    except FileNotFoundError:
        return ""


def load_symbols(elf, nm, mapfile):
    """{addr: (size, name)} from the map first (it is the link's own table), then nm, then readelf."""
    syms = {}
    if mapfile and os.path.exists(mapfile):
        lines = open(mapfile, errors="replace").read().splitlines()
        for i, line in enumerate(lines):
            head = re.match(r"^ \.(?:text|rodata|data)\.(\S+)", line)
            if not head:
                continue
            name, body = head.group(1), line[head.end():]
            if not body.strip():                      # a long name: its address is on the next line
                body = lines[i + 1] if i + 1 < len(lines) else ""
            m = re.match(r"\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)", body)
            if m:
                addr, size = int(m.group(1), 16), int(m.group(2), 16)
                if addr and size:
                    syms[addr] = (size, name)
    if syms:
        return syms
    out = run([nm, "-S", "--defined-only", elf]) if nm else ""
    for line in out.splitlines():
        p = line.split()
        if len(p) >= 4:
            try:
                addr, size = int(p[0], 16), int(p[1], 16)
            except ValueError:
                continue
            if p[2].lower() in ("t", "w") and size:
                syms[addr] = (size, p[3])
    if not syms:
        out = run(["readelf", "-sW", elf])
        for line in out.splitlines():
            p = line.split()
            if len(p) >= 8 and p[3] in ("FUNC", "OBJECT"):
                try:
                    addr, size = int(p[1], 16), int(p[2], 0)
                except ValueError:
                    continue
                if size:
                    syms[addr] = (size, p[7].split("@")[0])
    return syms


def image_span(mapfile):
    """The .text span the image covers, from the map, so `is this word an offset` has a real answer."""
    txt = open(mapfile, errors="replace").read() if mapfile and os.path.exists(mapfile) else ""
    lo, hi = None, 0
    for m in re.finditer(r"^ \.text(?:\.\S+)?\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)", txt, re.M):
        a, n = int(m.group(1), 16), int(m.group(2), 16)
        lo = a if lo is None else min(lo, a)
        hi = max(hi, a + n)
    return lo, hi


def resolve(word, syms):
    """Longest symbol that contains the address, with its offset."""
    best = None
    for a, (size, name) in syms.items():
        if a <= word < a + size and (best is None or size < best[0]):
            best = (size, name, a)
    if best is None:
        return None
    size, name, a = best
    return name, word - a


def dis_context(dis, addr, count):
    """The `count` instructions before and after `addr` in the build's own disassembly."""
    if not dis or not os.path.exists(dis):
        return []
    pat = re.compile(r"^\s*([0-9a-fA-F]+):")
    lines, hit = [], []
    for ln in open(dis, errors="replace"):
        m = pat.match(ln)
        if m:
            a = int(m.group(1), 16)
            lines.append((a, ln.rstrip()))
    idx = min(range(len(lines)), key=lambda i: abs(lines[i][0] - addr)) if lines else None
    if idx is None:
        return []
    lo = max(0, idx - count)
    return [t for _, t in lines[lo:idx + count + 1]]


def aud_verdict(etm):
    """`AUD+n TOGETHER` from the record's own two half counters (crash_info.h's rule, threshold 64)."""
    after = (etm[2] - etm[1]) & 0xFFFFFFFF
    kept = after >= 64
    word = "IN ISR" if kept and etm[3] else ("" if kept else " TOGETHER")
    return after, kept, word


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--record", help="JSON from tools/fm1_crash.py")
    ap.add_argument("--words", help="comma separated TR words, e.g. 0202C470,020757BB")
    ap.add_argument("--pv", help="the PV text as the page shows it, e.g. '9 02005B70'")
    ap.add_argument("--elf", default="firmware/build/felucca.elf")
    ap.add_argument("--map", default="firmware/build/felucca.map")
    ap.add_argument("--dis", default="firmware/build/felucca.dis")
    ap.add_argument("--nm", default="")
    ap.add_argument("--context", type=int, default=3)
    a = ap.parse_args()

    rec, words, pv = None, [], a.pv
    if a.record:
        j = json.load(open(a.record))
        rec = j.get("record", j)

        def val(k):
            v = rec.get(k)
            return v["dec"] if isinstance(v, dict) else v
        etm = rec.get("etm", [])
        words = [(e["dec"] if isinstance(e, dict) else int(e)) for e in etm]
    if a.words:
        words = [int(w, 16) for w in a.words.split(",") if w.strip()]

    hang = None
    nested = 0
    if rec is not None:
        # a cold .noinit is 0xFF everywhere: no magic, and vec/nested would read as a hang with every flag set
        magic = rec.get("magic")
        magic = magic["dec"] if isinstance(magic, dict) else magic
        if magic is not None and (magic & 0xFFFFFFFF) != CR_MAGIC:
            print("%s: magic 0x%08X is not FM1_CRASH_MAGIC (0x%08X): not a record of this firmware (cold .noinit "
                  "or other RAM data). No class, no symbolization." % (os.path.basename(a.record), magic & 0xFFFFFFFF,
                                                                         CR_MAGIC))
            return 0
        vec = rec.get("vec")
        vec = vec["dec"] if isinstance(vec, dict) else vec
        hang = (vec & 0xFFFFFFFF) == 0xFFFFFFFF
        nested = rec.get("nested")
        nested = nested["dec"] if isinstance(nested, dict) else nested
        print("%s: vec 0x%08X -> %s; record %s" % (
            os.path.basename(a.record), vec & 0xFFFFFFFF,
            "HANG (no vector taken)" if hang else "fault",
            "complete (FM1_CR_FULL set)" if nested & CR_FULL else "PARTIAL (no FM1_CR_FULL)"))
        print("  marks: %s" % (", ".join(
            [n for b, n in ((CR_NESTED, "2ND (second fault kept out)"), (0x10, "/XIP flash window"),
                            (0x20, "/IRQ masked"), (0x40, "STALL"), (CR_INISR, "INISR (exception in an ISR)"))
             if nested & b]) or "none"))

    if hang:
        after, kept, word = aud_verdict(words)
        print("\nHANG RECORD: the TR row is WHO STOPPED (main.c), not a branch trace. No symbolization.")
        print("  ETM[0] loop_ms      %10d ms   = the `LOOP %dms` of page 1" % (words[0], words[0]))
        print("  ETM[1] loop halves  %10d" % words[1])
        print("  ETM[2] halves@reset %10d      -> AUD+%d%s" % (words[2], after, word))
        print("  ETM[3] prev_in_audio %9d" % words[3])
        frames = rec.get("uptime_ms")
        frames = frames["dec"] if isinstance(frames, dict) else frames
        if frames:
            print("  uptime_ms (frames the last run drew) %d" % frames)
        if pv:
            pv_line(pv)
        return 0

    # (FASE 3/3 2026-12-30) A PART RECORD IS NOT A TRACE. The v3.6.19 PART block writes etm[1]=rete, etm[2]=retx,
    # etm[3]=STKT and leaves etm[0] as the word at usp; an older PART has no sentinel and its etm words are the
    # previous run's. The tool used to symbolize all four as branch trace words in both cases.
    full = bool(rec is not None and (nested & CR_FULL))
    stkt = len(words) >= 4 and words[3] == CR_STKT
    if rec is not None and not full:
        if not stkt:
            print("\nPART CAPTURE WITHOUT STKT: the sentinel of this build is absent, so etm and icfg are the previous")
            print("  run's or the block is torn. They are not this incident's and are NOT symbolized as trace:")
            print("  raw etm: " + " ".join("0x%08X" % w for w in words))
            if pv:
                pv_line(pv)
            return 0
        print("\nPART CAPTURE WITH STKT (etm[3] = 0x%08X): the XIP tail did not run, there is NO branch trace." % CR_STKT)
        print("  etm[0] 0x%08X = *(usp), the word on the interrupted user stack (not a return address by itself)" % words[0])
        print("  etm[1] = rete, etm[2] = retx: the exception frame's two PC registers (compared against this ELF)")
        if not nested & CR_INISR:
            print("  CAUTION: INISR=0. STKT alone does not prove the build: an older PART (v3.6.17/18) with usp inside")
            print("  the user stack also wrote STKT and then etm[1]/etm[2] are the previous run's, not rete/retx.")
            print("  Confirm the unit's version (0x15) before reading these two words as this incident's.")
        print("  icfg in a PART is raw SFC_CON (0 = XIP off, bit 31 = busy), not a trace word")
        rows = [(words[1], "etm[1] rete"), (words[2], "etm[2] retx")]
    else:
        rows = [(w, "") for w in words]

    syms = load_symbols(a.elf, a.nm, a.map)
    lo = min(syms) if syms else None
    hi = max(syms[k][0] + k for k in syms) if syms else 0
    print("\nELF %s: %d text symbols; .text 0x%08X..0x%08X" % (a.elf, len(syms), lo or 0, hi))
    print("\n%-12s %-10s %-34s %s" % ("word", "as address", "symbol", "offset / note"))
    seen = {}
    for w, slot in rows:
        if w == 0:
            print("%-12s %-10s %-34s %s" % ("0x%08X" % w, "-", "-", (slot + ": nothing written") if slot else "nothing"))
            continue
        v, note = norm_pc(w)
        addr = v
        if lo is not None and v < (hi - lo):
            addr = XIP_BASE + v
            note = (note + "; " if note else "") + "bare offset + 0x02000000"
        if slot:
            note = (note + "; " if note else "") + slot
        r = resolve(addr, syms)
        seen.setdefault(addr, []).append(slot or "etm")
        if r:
            name, off = r
            print("%-12s %-10s %-34s +0x%X%s" % ("0x%08X" % w, "0x%08X" % addr, name, off,
                                                "  (%s)" % note if note else ""))
            for ln in dis_context(a.dis, addr, a.context):
                print("      %s" % ln)
        else:
            print("%-12s %-10s %-34s outside every symbol%s" % ("0x%08X" % w, "0x%08X" % addr, "???",
                                                               "  (%s)" % note if note else ""))
    rep = {k: v for k, v in seen.items() if len(v) > 1}
    if rep:
        print("\nrepeated: " + ", ".join("0x%08X at %s" % (k, v) for k, v in rep.items()))
    if pv:
        pv_line(pv)
    return 0


if __name__ == "__main__":
    sys.exit(main())
