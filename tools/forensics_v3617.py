#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 P0 2026-12-30) Reproduce the committed v3.6.17 artifacts from the exact ELF and its disassembly.

    python3 tools/forensics_v3617.py --elf felucca.elf --dis felucca.dis

Writes into artifacts/forensics/v3.6.17/ (or --out):
  - the four disassembly excerpts the tests read (disasm_pc_02071310.txt, disasm_rets_0201407a.txt,
    disasm_isr_alnk0_wrapper.txt, disasm_fm1_ticks.txt), cut from the `llvm-objdump -d` listing of the v3.6.17 ELF
    (tag v3.6.17 -> 2c10bfb7, firmware c5312882, artifact ac791n-c5312882, run 52602937379);
  - symbols.txt and elf_symbols.json: the selected symbols from `llvm-nm -S --numeric-sort`.
Same inputs, same bytes as the committed files. The ELF, MAP and transcript are inputs, not produced here.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUT = ROOT / "artifacts" / "forensics" / "v3.6.17"

# The source line every excerpt carries, and the ELF identity it belongs to.
SOURCE = ("source: felucca.dis of tag v3.6.17 (commit 2c10bfb7), firmware c5312882, "
          "artifact ac791n-c5312882 (run 52602937379)")
ELF_SHA = "ELF SHA-256 0a8bca3e5ca8fa80544953b6ce0b361432e5117948e1c4a542fc2dea4024fe11"

# name, first address, last address, note (kept verbatim: the tests read the headers too)
WINDOWS = (
    ("disasm_pc_02071310.txt", 0x020711e8, 0x020713c0,
     "PC normalizado 0x02071310 = graph_slicer+0x128 (graph_slicer 0x020711e8, tam 0x412). Ventana: inicio de "
     "graph_slicer hasta 0x020713c0 (>=32 instrucciones antes y despues)."),
    ("disasm_rets_0201407a.txt", 0x0201400e, 0x02014288,
     "RETS 0x0201407A = fm1_alnk0_irq+0x18 (fm1_alnk0_irq 0x02014062, tam 0x226): instruccion siguiente a call "
     "fm1_ticks (0x02014076). Ventana: audio_diag (0x0201400e) y fm1_alnk0_irq completa (hasta 0x02014288)."),
    ("disasm_isr_alnk0_wrapper.txt", 0x0207331e, 0x0207332c,
     "isr_alnk0 0x0207331e (wrapper asm, fm1_isr.S): guarda {psr, rets, reti} y {r3-r0}, llama a fm1_alnk0_irq y "
     "restaura; rti. Vector 11 (ALNK0) apunta aqui."),
    ("disasm_fm1_ticks.txt", 0x02001b76, 0x02001b7e,
     "fm1_ticks 0x02001b76 (hoja, 10 B): lee TIMER4 (0x10804) y vuelve con rts; no toca rets."),
)

# The symbols the report and the tests name.
WANT = (
    "graph_slicer", "draw_graph", "fm1_alnk0_irq", "isr_alnk0", "fm1_ticks", "isr_timer5", "fm1_timer5_irq",
    "fm1_fault_c", "fm1_fault_tail", "fm1_fatal_stubs", "fm1_fatal_other", "fm1_fatal_common",
    "fm1_crash", "fm1_cr_prev.0", "fm1_cr_prev.1", "fm1_cr_marks", "fm1_irq_depth", "fm1_crash_in_fault",
    "felucca_dbg", "_etext", "_ecode", "_rt_start", "_rf_start", "_rf_end", "_rt_end", "_c1t_start", "_c1t_end",
    "_hot_start", "_hot_end", "_ustack_lo", "_ustack_top", "_sstack_lo", "_sstack_top",
    "fm1_core1_fault", "fm1_c1_main", "audio_diag", "shed_voice", "mix_block", "bg_col", "cv_rect",
)

ADDR = re.compile(r"^\s*([0-9a-f]+):")


def excerpt(lines, start, end):
    """The listing from the instruction at or after `start` to the first one at or after `end`, with the label
    line right before its first instruction."""
    out, on = [], False
    for i, l in enumerate(lines):
        m = ADDR.match(l)
        if not m:
            if on:
                out.append(l)
            continue
        a = int(m.group(1), 16)
        if not on and a >= start:
            j = i - 1
            pre = []
            while j >= 0 and not ADDR.match(lines[j]) and (lines[j].strip().endswith(":") or not lines[j].strip()):
                pre.append(lines[j])
                j -= 1
            out.extend(p for p in reversed(pre) if p.strip())
            on = True
        if on:
            out.append(l)
            if a >= end:
                break
    return out


def read_syms(nm, elf):
    r = subprocess.run([nm, "-S", "--numeric-sort", str(elf)], capture_output=True, text=True, check=True)
    syms = {}
    for l in r.stdout.splitlines():
        p = l.split()
        if len(p) == 4 and p[3] in WANT:
            syms[p[3]] = {"addr": "0x" + p[0], "size": int(p[1], 16), "type": p[2]}
    return syms


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--elf", required=True, type=Path, help="felucca.elf of tag v3.6.17")
    ap.add_argument("--dis", required=True, type=Path, help="its llvm-objdump -d listing (felucca.dis)")
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT, help="output directory (default: the committed one)")
    ap.add_argument("--nm", default="llvm-nm", help="nm that reads the AC791N ELF (default: llvm-nm)")
    a = ap.parse_args(argv)
    a.out.mkdir(parents=True, exist_ok=True)

    lines = a.dis.read_text(errors="replace").splitlines()
    for name, start, end, note in WINDOWS:
        body = excerpt(lines, start, end)
        head = ["# " + name, "# " + note, "# " + SOURCE, "# " + ELF_SHA, ""]
        (a.out / name).write_text("\n".join(head + body) + "\n", encoding="utf-8", newline="\n")
        print("%s: %d lines" % (name, len(body)))

    syms = read_syms(a.nm, a.elf)
    keys = sorted(syms, key=lambda k: int(syms[k]["addr"], 16))
    sym_txt = ["# Simbolos del ELF exacto de v3.6.17 (ac791n-c5312882..., run 52602937379)",
               "# ELF sha256 0a8bca3e5ca8fa80544953b6ce0b361432e5117948e1c4a542fc2dea4024fe11",
               "# fuente: llvm-nm -S --numeric-sort felucca.elf",
               "%-24s %-10s %-8s %s" % ("simbolo", "addr", "tam", "tipo")]
    for k in keys:
        s = syms[k]
        sym_txt.append("%-24s %-10s 0x%-6x %s" % (k, s["addr"], s["size"], s["type"]))
    (a.out / "symbols.txt").write_text("\n".join(sym_txt) + "\n", encoding="utf-8", newline="\n")
    (a.out / "elf_symbols.json").write_text(json.dumps(syms, indent=1, sort_keys=True) + "\n",
                                            encoding="utf-8", newline="\n")
    print("%d symbols" % len(syms))


if __name__ == "__main__":
    main()
