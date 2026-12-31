#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/5 P0 2026-12-31) Reproduce the committed v3.6.30 forensic extracts from the exact ELF/DIS.

    python3 tools/forensics_v3630.py --elf artifacts/forensics/v3.6.30/felucca.elf \
        --dis artifacts/forensics/v3.6.30/felucca.dis --nm llvm-nm

Writes into artifacts/forensics/v3.6.30/ (or --out):
  - the disassembly excerpts around PC 0x0207330C, RETS 0x02000388 and TR0..TR3;
  - symbols.txt and elf_symbols.json from `llvm-nm -S --numeric-sort`.
Same inputs, same bytes as the committed files. The ELF, MAP, DIS and transcript are inputs, not produced here.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUT = ROOT / "artifacts" / "forensics" / "v3.6.30"
SOURCE = ("source: felucca.dis of tag v3.6.30 (commit db36e455), firmware 8a0b4bfb, "
          "artifact ac791n-8a0b4bfb (run 52987442898)")
ELF_SHA = "ELF SHA-256 60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9"

WINDOWS = (
    ("disasm_pc_0207330c_isr_timer5.txt", 0x020732f6, 0x0207332c,
     "PC normalizado 0x0207330C = isr_timer5+0x2 (isr_timer5 0x0207330A, tam 0x10 B, wrapper fm1_isr.S). "
     "Ventana: cola de la funcion anterior, isr_timer5 completa e isr_alnk0 completa (0x0207331A..0x0207332C): "
     "ALNK0 NO empieza en 0x0207330C; empieza en 0x0207331A."),
    ("disasm_rets_02000388_lcd_sync.txt", 0x02000330, 0x0200039a,
     "RETS 0x02000388 = lcd_sync+0x16 (lcd_sync 0x02000372, tam 0x28 B): retorno de call fm1_lcd_wait en 0x02000384. "
     "Ventana: fm1_lcd_wait completa (0x02000330..0x02000372) y lcd_sync completa."),
    ("disasm_tr0_0201450e_ui_say.txt", 0x020144e2, 0x0201452c,
     "TR0 0x0201450E = ui_say+0x2C (ui_say 0x020144E2, tam 0x4a B): retorno de call str_cpy en 0x0201450A."),
    ("disasm_tr1_0205ef4e_fm1_main.txt", 0x0205eee0, 0x0205ef80,
     "TR1 0x0205EF4E = fm1_main+0x3E1C (fm1_main 0x0205B132, tam 0x46da B): retorno de call draw_graph en "
     "0x0205EF4A, precedido por call draw_columns en 0x0205EF46 (ruta de dibujo inlined de ui_draw en fm1_main)."),
    ("disasm_tr2_tr3_02000736_cv_begin.txt", 0x020006e2, 0x02000748,
     "TR2 0x02000736 = cv_begin+0x54 y TR3 0x02000738 = cv_begin+0x56 (cv_begin 0x020006E2, tam 0x66 B): "
     "dos instrucciones consecutivas del bucle de llenado 32-bit de cv_buf; 0x02000736 es el destino de goto -6."),
)

WANT = (
    "isr_timer5", "isr_alnk0", "fm1_timer5_irq", "fm1_alnk0_irq", "fm1_fatal_stubs", "fm1_fatal_other",
    "fm1_fatal_common", "fm1_fault_c", "fm1_fault_tail", "fm1_dbg_pack", "cr_trace_scan",
    "lcd_sync", "fm1_lcd_wait", "ui_say", "str_cpy", "fm1_main", "draw_graph", "draw_columns",
    "cv_begin", "fm1_top_stack_used", "fm1_stk_report", "fm1_crash", "fm1_cr_prev.0", "fm1_cr_prev.1",
    "fm1_cr_marks", "fm1_irq_depth", "fm1_crash_in_fault", "felucca_dbg", "_etext", "_ecode",
    "_rt_start", "_rt_end", "_c1t_start", "_c1t_end", "_hot_start", "_hot_end",
    "_ustack_lo", "_ustack_top", "_sstack_lo", "_sstack_top",
)

ADDR = re.compile(r"^\s*([0-9a-f]+):")


def excerpt(lines, start, end):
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
    for name in ("_ecode", "_etext", "_rt_start", "_hot_end", "_ustack_lo", "_ustack_top", "_sstack_lo", "_sstack_top"):
        if name not in syms:
            r2 = subprocess.run([nm, "--numeric-sort", str(elf)], capture_output=True, text=True)
            for l in r2.stdout.splitlines():
                p = l.split()
                if len(p) == 3 and p[2] == name:
                    syms[name] = {"addr": "0x" + p[0], "size": 0, "type": p[1]}
                    break
    return syms


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--elf", type=Path, default=DEFAULT_OUT / "felucca.elf")
    ap.add_argument("--dis", type=Path, default=DEFAULT_OUT / "felucca.dis")
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    ap.add_argument("--nm", default="llvm-nm")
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
    sym_txt = ["# Simbolos del ELF exacto de v3.6.30 (ac791n-8a0b4bfb, run 52987442898)",
               "# ELF sha256 60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9",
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
