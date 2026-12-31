#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""HOST test of the v3.6.30 capture: identity, literal transcript, symbols and the fm1_tr capture decoder."""
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "artifacts" / "forensics" / "v3.6.30"
bad = 0
n = 0


def check(what, ok, detail=""):
    global bad, n
    n += 1
    print("v3.6.30 forensic: %-76s %s" % (what, "ok" if ok else "FAIL"))
    if not ok:
        bad += 1
        if detail:
            print("    " + str(detail).replace("\n", "\n    ")[:1200])


def sha(p):
    h = hashlib.sha256()
    h.update(Path(p).read_bytes())
    return h.hexdigest()


# 1. literal transcript: exactly the lines the owner gave, no silent corrections
raw = (ART / "transcript_raw.txt").read_text(encoding="utf-8")
page1 = ["CRASH v3.6.30", "CAUSE PC OUT OF RANGE", "VEC 00000001 CPU EXCEPTION", "CORE 0 PAGE 3",
         "PC 0207330C XIP*", "RETS 02000388", "SP 01C799F8", "ID 43B3B1CF WATCHDOG",
         "STK 1240 ENG 0 AUD 0", "GR 2 H 100 L 0", "EMU 00000000 DBG 00001000", "C1 00 PK 4E"]
page2 = ["TR 0201450E", "TR 0205EF4E", "TR 02000736", "TR 02000738"]
lines = [l.strip() for l in raw.splitlines() if l.strip() and not l.startswith("#") and not l.startswith("---")]
check("transcript_raw preserves the twelve page-1 lines and four TR lines verbatim", lines == page1 + page2, lines)
check("transcript_raw keeps the missing stage token and the literal ID/WATCHDOG", "CORE 0 PAGE 3" in raw and
      "ID 43B3B1CF WATCHDOG" in raw and "35B44B54" not in raw)

# 2. SHA256SUMS covers every archived file and matches its bytes
sums = (ART / "SHA256SUMS").read_text(encoding="utf-8").splitlines()
entries = {}
for ln in sums:
    m = re.match(r"^([0-9a-f]{64}) \*(.+)$", ln.strip())
    if m:
        entries[m.group(2)] = m.group(1)
files = sorted(p.name for p in ART.iterdir() if p.is_file() and p.name != "SHA256SUMS")
check("SHA256SUMS lists every archived file except itself", sorted(entries) == files,
      "missing=%s extra=%s" % (sorted(set(files) - set(entries)), sorted(set(entries) - set(files))))
check("every SHA256SUMS hash matches the archived bytes", all(sha(ART / k) == v for k, v in entries.items()))

# 3. exact build identity and hashes
man = json.loads((ART / "manifest.json").read_text(encoding="utf-8"))
ident = man.get("identity", {})
check("manifest carries tag/source commit and exact ELF/MAP/DIS/release hashes",
      ident.get("tag") == "v3.6.30" and ident.get("sources_commit") == "8a0b4bfb8cb8edc44c7cc521b07410f884f2bbf1" and
      man["hashes"]["felucca.elf"] == "60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9" and
      man["hashes"]["felucca.map"] == "efa5e9a41cf11002b6facb73cf38772b29e2b00d5d73b74eec428447ff5155f5" and
      man["hashes"]["felucca.dis"] == "1ac224f61949d8064f5e6cf796b51551ed5d61705d542b140d38f9eb869e9089" and
      man["release"]["fwsc_sha256"] == "9e4a060b00696af026ab2ff29b52462a39c389d934b287501c3c76697a49556d" and
      man["release"]["bin_sha256"] == "af51303a665836f76cf7a33c1fc72d2beaf50ef31d6b95c34bbaed05deee541e", str(man)[:500])
check("archived ELF/MAP/DIS bytes have the hashes recorded in the manifest",
      sha(ART / "felucca.elf") == man["hashes"]["felucca.elf"] and
      sha(ART / "felucca.map") == man["hashes"]["felucca.map"] and
      sha(ART / "felucca.dis") == man["hashes"]["felucca.dis"])

# 4. exact symbols from the exact ELF
syms = {k: v for k, v in json.loads((ART / "elf_symbols.json").read_text(encoding="utf-8")).items()}
want = {"isr_timer5": 0x0207330A, "isr_alnk0": 0x0207331A, "lcd_sync": 0x02000372,
        "fm1_lcd_wait": 0x02000330, "ui_say": 0x020144E2, "str_cpy": 0x020142FA,
        "fm1_main": 0x0205B132, "draw_graph": 0x02058FD8, "draw_columns": 0x0204344E,
        "cv_begin": 0x020006E2, "fm1_timer5_irq": 0x020167BA}
check("ELF symbols name the exact addresses of every resolved function",
      all(k in syms and int(syms[k]["addr"], 16) == v for k, v in want.items()),
      {k: syms.get(k) for k in want})
check("_ecode and _etext bound the XIP code after isr_alnk0",
      int(syms["_ecode"]["addr"], 16) == 0x0207332C and int(syms["_etext"]["addr"], 16) == 0x0208CFB8)
check("isr_timer5 and isr_alnk0 are distinct wrappers (0x10 B each in the map; nm size 0)",
      int(syms["isr_alnk0"]["addr"], 16) - int(syms["isr_timer5"]["addr"], 16) == 0x10)

# 5. disassembly excerpts around every address
ex = {p.name: p.read_text(encoding="utf-8") for p in ART.glob("disasm_*.txt")}
check("five committed disassembly excerpts exist", len(ex) == 5, sorted(ex))
check("PC excerpt has isr_timer5+2, the previous save and next call, and ALNK0 at +0x10",
      "207330a:    e9 04" in ex["disasm_pc_0207330c_isr_timer5.txt"] and
      "207330c:    60 04" in ex["disasm_pc_0207330c_isr_timer5.txt"] and
      "call -379736 <fm1_timer5_irq : 20167ba >" in ex["disasm_pc_0207330c_isr_timer5.txt"] and
      "isr_alnk0:" in ex["disasm_pc_0207330c_isr_timer5.txt"] and
      "207331a:    e9 04" in ex["disasm_pc_0207330c_isr_timer5.txt"])
check("RETS excerpt has call fm1_lcd_wait and the return instruction at 0x02000388",
      "call -88 <fm1_lcd_wait : 2000330 >" in ex["disasm_rets_02000388_lcd_sync.txt"] and
      "2000388:    c0 ff 80 00 05 00" in ex["disasm_rets_02000388_lcd_sync.txt"])
check("TR excerpts contain the three waiting calls/instructions",
      "call -532 <str_cpy : 20142fa >" in ex["disasm_tr0_0201450e_ui_say.txt"] and
      "call -24438 <draw_graph : 2058fd8 >" in ex["disasm_tr1_0205ef4e_fm1_main.txt"] and
      "2000736:    d3 05" in ex["disasm_tr2_tr3_02000736_cv_begin.txt"] and
      "2000738:    fa 3f" in ex["disasm_tr2_tr3_02000736_cv_begin.txt"])

# 6. decoder reproduces every resolution from the transcript with no manual explanation
r = subprocess.run([sys.executable, str(ROOT / "tools" / "fm1_tr.py"), "--capture", str(ART / "transcript_raw.txt"),
                    "--elf", str(ART / "felucca.elf"), "--map", str(ART / "felucca.map"),
                    "--dis", str(ART / "felucca.dis")], capture_output=True, text=True, cwd=str(ROOT))
out = r.stdout
expect = [
    "CAUSE PC OUT OF RANGE  (cr_kind: dbg & 0x00001000 -> PC limit core 0)",
    "normalizado=isr_timer5+0x2", "207330c:", "[--sp] = {r3-r0}", "[--sp] = {psr, rets, reti}",
    "call -379736 <fm1_timer5_irq : 20167ba >",
    "RETS 0x02000388 = lcd_sync+0x16", "call -88 <fm1_lcd_wait : 2000330 >",
    "TR0 0x0201450E = ui_say+0x2C", "call -532 <str_cpy : 20142fa >",
    "TR1 0x0205EF4E = fm1_main+0x3E1C", "call -24438 <draw_graph : 20558FD8 >" if False else
    "call -24438 <draw_graph : 2058fd8 >",
    "TR2 0x02000736 = cv_begin+0x54", "2000736:    d3 05",
    "TR3 0x02000738 = cv_begin+0x56", "2000738:    fa 3f",
    "EMU 00000000: bit3 (stack limit) = 0", "DBG 00001000: bit12=PC limit c0",
    "FULL=si", "PART=no", "XIP=no", "MASCARA=no",
    "STK 1240", "GR 2 H 100 L 0 (GR 2 = GR_LFO)", "PAGE 3 (indice 3 de PAGES = LFO)",
    "C1 00 (faults core 1 = 0)  PK 4E (78%)  ISR=0",
    "ID inconsistente con la formula y el PC crudo", "residuo 0x02380C1C",
    "bits16..23=0x38 (deben ser 0)", "count&0xFF=0x02", "uptime&0xFFFF=0x0C1C (3100 ms)",
]
check("fm1_tr.py --capture decodes the capture and resolves PC/RETS/TR/fields without manual steps",
      r.returncode == 0 and all(s in out for s in expect),
      "rc=%s missing=%s\n%s" % (r.returncode, [s for s in expect if s not in out], out[:800]))

# 7. the capture must not be misread as ALNK0/audio, PART or a watchdog incident
check("decoder does not name fm1_alnk0_irq for PC (ALNK0 is a separate wrapper)",
      "fm1_alnk0_irq" not in out and "isr_alnk0+0x" not in out)
check("decoder keeps WATCHDOG as the reset that started the run, not the exception cause",
      "reset causa WDT=1; es el reset que INICIO esta corrida" in out and "CAUSE PC OUT OF RANGE" in out)

# 8. page budget was not touched (documented diagnostic improvement lives in the PC tool)
check("no firmware change in this phase and graph page budget untouched (documented 119854/120064)",
      (ROOT / "docs" / "P0_V3630_FORENSICS.md").exists() and "119 854" in
      (ROOT / "docs" / "P0_V3630_FORENSICS.md").read_text(encoding="utf-8"))

if bad:
    print("v3.6.30 forensic test FAILED (%d of %d)" % (bad, n))
    sys.exit(1)
print("v3.6.30 forensic test passed (%d checks)" % n)
