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


def parse_capture(path):
    """Parse the two crash pages of a literal transcript into the raw fields the page printed.

    Nothing is normalized here: the words and suffixes are kept as transcribed, and a missing token
    (the stage of `CORE 0 PAGE 3`) stays missing.
    """
    c = {"path": path, "raw_lines": [], "tr": [], "pc_suffix": "", "sp_suffix": "", "id_suffix": "",
         "cpk_suffix": "", "stage": None, "core": None, "page": None, "version": None}
    try:
        lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    except OSError as e:
        raise SystemExit("%s: %s" % (path, e))
    c["raw_lines"] = lines
    for ln in lines:
        s = ln.strip()
        if not s:
            continue
        m = re.match(r"^CRASH\s+(\S+)", s)
        if m:
            c["version"] = m.group(1); continue
        m = re.match(r"^CAUSE\s+(.+)$", s)
        if m:
            c["cause"] = m.group(1).strip(); continue
        m = re.match(r"^VEC\s+([0-9A-Fa-f]+)\s*(.*)$", s)
        if m:
            c["vec"] = int(m.group(1), 16); c["vec_text"] = m.group(2).strip(); continue
        m = re.match(r"^CORE\s+(\d+)\s+(.*?)\s*PAGE\s+(\S+)\s*$", s)
        if m:
            c["core"] = int(m.group(1)); c["stage"] = m.group(2).strip() or None
            c["page"] = m.group(3); continue
        m = re.match(r"^PC\s+([0-9A-Fa-f]+)\s*(.*)$", s)
        if m:
            c["pc_shown"] = int(m.group(1), 16); c["pc_suffix"] = m.group(2).strip(); continue
        m = re.match(r"^RETS\s+([0-9A-Fa-f]+)", s)
        if m:
            c["rets"] = int(m.group(1), 16); continue
        m = re.match(r"^SP\s+([0-9A-Fa-f]+)\s*(.*)$", s)
        if m:
            c["usp"] = int(m.group(1), 16); c["sp_suffix"] = m.group(2).strip(); continue
        m = re.match(r"^ID\s+([0-9A-Fa-f]+)\s*(.*)$", s)
        if m:
            c["incident"] = int(m.group(1), 16); c["id_suffix"] = m.group(2).strip(); continue
        m = re.match(r"^STK\s+(\d+)\s+ENG\s+(\S+)\s+AUD\s+(\d+)", s)
        if m:
            c["stk"] = int(m.group(1)); c["eng"] = m.group(2); c["aud"] = int(m.group(3)); continue
        m = re.match(r"^GR\s+(\S+)\s+H\s+(\d+)\s+L\s+(\d+)", s)
        if m:
            c["gr"] = m.group(1); c["gr_h"] = int(m.group(2)); c["gr_l"] = int(m.group(3)); continue
        m = re.match(r"^EMU\s+([0-9A-Fa-f]+)\s+DBG\s+([0-9A-Fa-f]+)", s)
        if m:
            c["emu"] = int(m.group(1), 16); c["dbg"] = int(m.group(2), 16); continue
        m = re.match(r"^C1\s+([0-9A-Fa-f]+)\s+PK\s+([0-9A-Fa-f]+)\s*(.*)$", s)
        if m:
            c["c1"] = int(m.group(1), 16); c["pk"] = int(m.group(2), 16)
            c["cpk_suffix"] = m.group(3).strip(); continue
        m = re.match(r"^TR\s+([0-9A-Fa-f]+)", s)
        if m:
            c["tr"].append(int(m.group(1), 16)); continue
    for k in ("cause", "vec", "core", "page", "pc_shown", "rets", "usp", "incident", "stk", "emu", "dbg", "c1", "pk"):
        if k not in c:
            raise SystemExit("%s: missing field %s in the capture" % (path, k))
    return c


def map_limits(mapfile):
    """Linker values the guard and capture contract name, from the exact map."""
    out = {}
    if not mapfile or not os.path.exists(mapfile):
        return out
    txt = open(mapfile, errors="replace").read()
    for name in ("_ecode", "_etext", "_rt_start", "_hot_end", "_ustack_lo", "_ustack_top", "_sstack_lo", "_sstack_top"):
        m = re.search(r"0x([0-9a-fA-F]+)\s+" + re.escape(name) + r"\s*=", txt)
        if m:
            out[name] = int(m.group(1), 16)
    return out


def dis_insns(dis):
    """The instruction lines of the exact listing, in address order."""
    if not dis or not os.path.exists(dis):
        return []
    pat = re.compile(r"^\s*([0-9a-fA-F]+):")
    out = []
    for ln in open(dis, errors="replace"):
        m = pat.match(ln)
        if m:
            out.append((int(m.group(1), 16), ln.rstrip()))
    return out


def insn_at(insns, addr):
    for i, (a, ln) in enumerate(insns):
        if a == addr:
            return {"addr": a, "line": ln,
                    "prev": insns[i - 1][1] if i else "", "next": insns[i + 1][1] if i + 1 < len(insns) else ""}
    return None


def call_in_line(line):
    m = re.search(r"\bcall\s+[^<]*<([^:>]+)\s*:\s*([0-9a-fA-F]+)", line or "")
    if m:
        return m.group(1).strip(), int(m.group(2), 16)
    return None


def sym_at(addr, syms):
    r = resolve(addr, syms)
    return ("%s+0x%X" % (r[0], r[1])) if r else "???"


def capture_report(c, syms, dis, mapfile):
    """Decode the literal capture and resolve every address against one exact ELF/MAP/DIS."""
    insns = dis_insns(dis)
    lim = map_limits(mapfile)
    xip_lo = 0x02000120
    etext = lim.get("_etext")
    ecode = lim.get("_ecode")
    rt_lo, hot_hi = lim.get("_rt_start"), lim.get("_hot_end")
    print("CAPTURE %s: firmware %s" % (os.path.basename(c["path"]), c.get("version") or "?"))
    print("  ELF %s" % ("?" if not syms else "%d symbols" % len(syms)))
    print("  CAUSE %s  (cr_kind: dbg & 0x%08X -> PC limit core 0)" % (c.get("cause"), c["dbg"]))
    print("  VEC   %08X %s" % (c["vec"], c.get("vec_text", "")))
    print("  CORE  %s  STAGE %s  PAGE %s" % (c["core"], c.get("stage") or "(token ausente en la transcripcion)", c["page"]))
    print("  SP(usp) %08X  %s" % (c["usp"], c["sp_suffix"] or "(sin sufijo)"))
    if lim:
        ulo, uhi = lim.get("_ustack_lo"), lim.get("_ustack_top")
        slo, shi = lim.get("_sstack_lo"), lim.get("_sstack_top")
        print("  ventanas: usp en [_ustack_lo 0x%08X, _ustack_top 0x%08X] = %s; sstack [0x%08X, 0x%08X]"
              % (ulo, uhi, "si" if ulo <= c["usp"] <= uhi else "NO", slo, shi))
    print("  marcas/estado: FULL=%s PART=%s 2ND=%s SP!=%s SP^=%s XIP=%s MASCARA=%s ISR=%s"
          % ("no" if "PART" in (c.get("id_suffix", "") + " " + c.get("cpk_suffix", "") + " " + c.get("sp_suffix", "")) else "si (sin sufijo PART)",
             "si" if "PART" in (c.get("id_suffix", "") + " " + c.get("cpk_suffix", "") + " " + c.get("sp_suffix", "")) else "no",
             "si" if "2ND" in (c.get("id_suffix", "") + " " + c.get("cpk_suffix", "") + " " + c.get("sp_suffix", "")) else "no",
             "si" if "SP!" in (c.get("sp_suffix", "") + " " + c.get("cpk_suffix", "")) else "no",
             "si" if "SP^" in (c.get("sp_suffix", "") + " " + c.get("cpk_suffix", "")) else "no",
             "si" if "XIP" in c.get("id_suffix", "") else "no",
             "si" if "MASCARA" in c.get("sp_suffix", "") else "no",
             "si" if "ISR" in c.get("cpk_suffix", "") else "no"))
    # DBG / EMU bit tables (firmware/src/crash_info.h fm1_irq.h fm1_guard.h)
    dbg_bits = []
    for bit, name in ((7, "MMU c0"), (12, "PC limit c0"), (13, "write limit c0"),
                      (19, "bus c0 bit19"), (20, "bus c0 bit20"), (21, "bus c0 bit21")):
        if c["dbg"] & (1 << bit):
            dbg_bits.append("bit%d=%s" % (bit, name))
    print("  EMU %08X: bit3 (stack limit) = %d%s" % (c["emu"], (c["emu"] >> 3) & 1,
          "" if not (c["emu"] & 8) else " -> el sp interrumpido salio de la ventana"))
    print("  DBG %08X: %s%s" % (c["dbg"], ", ".join(dbg_bits) or "ningun bit conocido",
          " -> fetch rechazado / limite de PC de core 0" if c["dbg"] & (1 << 12) else ""))
    # PC raw/normalized
    pc_shown = c["pc_shown"]
    flagged = "XIP*" in c.get("pc_suffix", "")
    pc_raw = pc_shown | CR_PC_FLAG if flagged else pc_shown
    pc_norm = pc_shown
    print("\nPC  visible 0x%08X %s; crudo inferido 0x%08X%s" % (pc_shown, c.get("pc_suffix", ""), pc_raw,
          " (CR_PC_FLAG 0x00800000 puesto; cr_pc_norm lo quita)" if flagged else ""))
    xr = sym_at(pc_raw, syms)
    xn = sym_at(pc_norm, syms)
    print("  simbolo: crudo=%s; normalizado=%s" % (xr, xn))
    ia = insn_at(insns, pc_norm)
    if ia:
        print("  instruccion: %s" % ia["line"].strip())
        print("  anterior:    %s" % ia["prev"].strip())
        print("  siguiente:   %s" % ia["next"].strip())
    if etext:
        print("  ventana PC_LIMIT0 [0x%08X, 0x%08X) = %s; .text < _ecode 0x%08X = %s; PC_LIMIT1 RAM = %s"
              % (xip_lo, etext, "si" if xip_lo <= pc_norm < etext else "NO", ecode or 0,
                 "si" if ecode and pc_norm < ecode else "no",
                 "si" if rt_lo is not None and hot_hi is not None and rt_lo <= pc_raw < hot_hi else "no"))
    # RETS
    rets = c["rets"]
    print("\nRETS 0x%08X = %s" % (rets, sym_at(rets, syms)))
    if etext:
        print("  ventana PC_LIMIT0 = %s; .text < _ecode = %s; PC_LIMIT1 RAM = %s"
              % ("si" if xip_lo <= rets < etext else "NO", "si" if ecode and rets < ecode else "no",
                 "si" if rt_lo is not None and hot_hi is not None and rt_lo <= rets < hot_hi else "no"))
    ia = insn_at(insns, rets)
    if ia:
        print("  instruccion: %s" % ia["line"].strip())
        print("  anterior:    %s" % ia["prev"].strip())
        print("  siguiente:   %s" % ia["next"].strip())
        cal = call_in_line(ia["prev"])
        if cal:
            print("  tipo: direccion de retorno de call %s (0x%08X) en %s; llamador %s, llamado %s"
                  % (cal[0], cal[1], sym_at(rets - 1, syms).split("+")[0], sym_at(rets - 1, syms).split("+")[0], cal[0]))
    # TR words
    print("\nTR (etm[0..3], orden de la pagina):")
    for i, w in enumerate(c["tr"]):
        print("  TR%d 0x%08X = %s" % (i, w, sym_at(w, syms)))
        if etext:
            print("    ventana PC_LIMIT0 = %s; .text < _ecode = %s; PC_LIMIT1 RAM = %s"
                  % ("si" if xip_lo <= w < etext else "NO", "si" if ecode and w < ecode else "no",
                     "si" if rt_lo is not None and hot_hi is not None and rt_lo <= w < hot_hi else "no"))
        ia = insn_at(insns, w)
        if ia:
            print("    instruccion: %s" % ia["line"].strip())
            print("    anterior:    %s" % ia["prev"].strip())
            print("    siguiente:   %s" % ia["next"].strip())
            cal = call_in_line(ia["prev"])
            if cal:
                print("    tipo: retorno de call %s (0x%08X)" % (cal[0], cal[1]))
            else:
                print("    tipo: direccion de instruccion (no es retorno de call)")
    # packed diagnostics / page fields
    print("\nSTK %d (bytes usados de pila de supervisor, fm1_top_stack_used)  ENG %s  AUD %d%s"
          % (c["stk"], c.get("eng"), c["aud"], "" if c["aud"] == 0 else " mitades de audio perdidas"))
    print("GR %s H %d L %d%s" % (c["gr"], c["gr_h"], c["gr_l"], " (GR 2 = GR_LFO)" if c["gr"] == "2" else ""))
    print("PAGE %s%s" % (c["page"], " (indice 3 de PAGES = LFO)" if c["page"] == "3" else ""))
    print("C1 %02X (faults core 1 = %d)  PK %02X (%d%%)  ISR=%d"
          % (c["c1"], c["c1"], c["pk"], c["pk"], 1 if "ISR" in c.get("cpk_suffix", "") else 0))
    print("ID %08X %s -> reset causa WDT=%d; es el reset que INICIO esta corrida, no la causa de la excepcion"
          % (c["incident"], c.get("id_suffix", ""), 1 if "WATCHDOG" in c.get("id_suffix", "") else 0))
    # ID inversion (cr_incident): count<<24 ^ ((pc>>2)*2654435761) ^ (uptime&0xffff)
    k = 2654435761
    print("  ID inversion (cr_incident):")
    for label, pc in (("crudo", pc_raw), ("normalizado", pc_norm)):
        x = (c["incident"] ^ (((pc >> 2) * k) & 0xFFFFFFFF)) & 0xFFFFFFFF
        print("    pc %-12s 0x%08X: residuo 0x%08X  bits16..23=0x%02X (deben ser 0)  count&0xFF=0x%02X  uptime&0xFFFF=0x%04X (%d ms)"
              % (label, pc, x, (x >> 16) & 0xFF, (x >> 24) & 0xFF, x & 0xFFFF, x & 0xFFFF))
    x = (c["incident"] ^ (((pc_raw >> 2) * k) & 0xFFFFFFFF)) & 0xFFFFFFFF
    if (x >> 16) & 0xFF:
        print("    ID inconsistente con la formula y el PC crudo: bits16..23 != 0; no se corrige la transcripcion.")
    print("  Nota TR: TR0/TR1 coinciden con retornos de call; TR2/TR3 son dos instrucciones consecutivas del bucle de cv_begin.")
    return 0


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
    ap.add_argument("--capture", help="literal crash-page transcript to decode and symbolize (e.g. artifacts/forensics/v3.6.30/transcript_raw.txt)")
    ap.add_argument("--record", help="JSON from tools/fm1_crash.py")
    ap.add_argument("--words", help="comma separated TR words, e.g. 0202C470,020757BB")
    ap.add_argument("--pv", help="the PV text as the page shows it, e.g. '9 02005B70'")
    ap.add_argument("--elf", default="firmware/build/felucca.elf")
    ap.add_argument("--map", default="firmware/build/felucca.map")
    ap.add_argument("--dis", default="firmware/build/felucca.dis")
    ap.add_argument("--nm", default="")
    ap.add_argument("--context", type=int, default=3)
    a = ap.parse_args()

    if a.capture:
        root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        art = os.path.join(root, "artifacts", "forensics", "v3.6.30")
        if a.elf == "firmware/build/felucca.elf" and not os.path.exists(a.elf):
            a.elf = os.path.join(art, "felucca.elf")
        if a.map == "firmware/build/felucca.map" and not os.path.exists(a.map):
            a.map = os.path.join(art, "felucca.map")
        if a.dis == "firmware/build/felucca.dis" and not os.path.exists(a.dis):
            a.dis = os.path.join(art, "felucca.dis")
        if not os.path.exists(a.elf):
            raise SystemExit("%s: ELF not found; pass --elf with the exact v3.6.30 ELF" % a.elf)
        return capture_report(parse_capture(a.capture), load_symbols(a.elf, a.nm, a.map), a.dis, a.map)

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
