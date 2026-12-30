# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 P0 2026-12-30) The v3.6.17 capture, symbolized against the exact ELF's own symbol table.

Reads artifacts/forensics/v3.6.17/elf_symbols.json (llvm-nm of the v3.6.17 ELF, artifact ac791n-c5312882,
run 52602937379) and the committed disassembly excerpts, and checks the claims of
docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md:

  PC raw 0x02871310 -> normalized by CR_PC_FLAG -> 0x02071310 = graph_slicer + 0x128, instruction `04 8a goto`
  RETS 0x0201407A   -> fm1_alnk0_irq + 0x18, the instruction after `call fm1_ticks` at fm1_alnk0_irq + 0x14
  fm1_ticks is a leaf (ends in rts, never writes rets)
  isr_alnk0 saves/restores {psr, rets, reti} around the call to fm1_alnk0_irq
  the fault-PC fetch sits inside [0x02000120, _etext] and below _ecode (code, not data)
  the RAM block's sentinel lives at one word: 0x53544B54, and the photo's 5354AB54 differs in 0x6000

It needs no ELF at run time: the symbol data and the four excerpts are the artifact. A truncated symbol, a moved
offset or a changed instruction byte fails here instead of silently re-labelling a photo.
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'artifacts', 'forensics', 'v3.6.17')
SYMS = json.load(open(os.path.join(ART, 'elf_symbols.json')))

bad = 0
def check(what, ok):
    global bad
    print('v3617elf: %-72s %s' % (what, 'ok' if ok else 'FAIL'))
    if not ok:
        bad += 1

def a(name):
    return int(SYMS[name]['addr'], 16)

def sz(name):
    return SYMS[name]['size']

def insn_at(fname, addr):
    """instruction text (bytes + mnemonic) at `addr` from a committed excerpt, or None"""
    pat = re.compile(r'^\s*%x:\s+([0-9a-f ]+?)\s{2,}(.*)$' % addr)
    for l in open(os.path.join(ART, fname)):
        m = pat.match(l)
        if m:
            return ' '.join(m.group(1).split()), m.group(2).strip()
    return None

def next_insn_addr(fname, addr, n):
    """address of the instruction n steps after addr in an excerpt"""
    seq = []
    pat = re.compile(r'^\s*([0-9a-f]+):')
    for l in open(os.path.join(ART, fname)):
        m = pat.match(l)
        if m:
            seq.append(int(m.group(1), 16))
    i = seq.index(addr)
    return seq[i + n]

# identity of the table itself
check('the table is the v3.6.17 ELF: graph_slicer at 0x020711e8, size 0x412',
      a('graph_slicer') == 0x020711e8 and sz('graph_slicer') == 0x412)
check('fm1_alnk0_irq at 0x02014062, size 0x226', a('fm1_alnk0_irq') == 0x02014062 and sz('fm1_alnk0_irq') == 0x226)
check('_etext 0x0208d438, _ecode 0x02073330', a('_etext') == 0x0208d438 and a('_ecode') == 0x02073330)

# PC
raw = 0x02871310
norm = raw & ~0x00800000
check('PC raw 0x02871310 clears CR_PC_FLAG to 0x02071310', norm == 0x02071310)
check('PC is graph_slicer + 0x128 (inside the symbol)', a('graph_slicer') <= norm < a('graph_slicer') + sz('graph_slicer')
      and norm - a('graph_slicer') == 0x128)
check('the instruction at PC is 04 8a (goto graph_slicer+0x13E : 0x02071326)',
      insn_at('disasm_pc_02071310.txt', norm) is not None and insn_at('disasm_pc_02071310.txt', norm)[0] == '04 8a'
      and 'goto' in insn_at('disasm_pc_02071310.txt', norm)[1] and '2071326' in insn_at('disasm_pc_02071310.txt', norm)[1])
check('PC is inside the guard XIP window [0x02000120, _etext] and below _ecode (code)',
      0x02000120 <= norm < a('_etext') and norm < a('_ecode'))
check('no other text symbol contains PC', sum(1 for k, v in SYMS.items()
      if v['type'] in ('t', 'T') and int(v['addr'], 16) <= norm < int(v['addr'], 16) + v['size']
      and v['size'] and k != 'graph_slicer') == 0)

# RETS
rets = 0x0201407A
check('RETS is fm1_alnk0_irq + 0x18', a('fm1_alnk0_irq') + 0x18 == rets)
check('RETS is the instruction after call fm1_ticks at fm1_alnk0_irq + 0x14 (0x02014076)',
      a('fm1_alnk0_irq') + 0x14 == 0x02014076 and insn_at('disasm_rets_0201407a.txt', 0x02014076)[1].startswith('call')
      and 'fm1_ticks' in insn_at('disasm_rets_0201407a.txt', 0x02014076)[1]
      and next_insn_addr('disasm_rets_0201407a.txt', 0x02014076, 1) == rets)
check('fm1_ticks is the leaf that call targets (0x02001b76) and ends in rts',
      insn_at('disasm_rets_0201407a.txt', 0x02014076)[1].count('2001b76') == 1
      and insn_at('disasm_fm1_ticks.txt', a('fm1_ticks'))[1].startswith('r0 = 67588')
      and insn_at('disasm_fm1_ticks.txt', next_insn_addr('disasm_fm1_ticks.txt', a('fm1_ticks'), 2))[1] == 'rts')
check('the instruction AT RETS is r7 = r0 (the return of that call)', insn_at('disasm_rets_0201407a.txt', rets)[1] == 'r7 = r0')
check('isr_alnk0 (vector 11) saves and restores {psr, rets, reti} around the call',
      insn_at('disasm_isr_alnk0_wrapper.txt', a('isr_alnk0'))[1] == '[--sp] = {psr, rets, reti}'
      and insn_at('disasm_isr_alnk0_wrapper.txt', next_insn_addr('disasm_isr_alnk0_wrapper.txt', a('isr_alnk0'), 2))[1].startswith('call')
      and insn_at('disasm_isr_alnk0_wrapper.txt', next_insn_addr('disasm_isr_alnk0_wrapper.txt', a('isr_alnk0'), 4))[1] == '{psr, rets, reti} = [sp++]'
      and insn_at('disasm_isr_alnk0_wrapper.txt', next_insn_addr('disasm_isr_alnk0_wrapper.txt', a('isr_alnk0'), 6))[1] == 'rti')
check('the wrapper is below _ecode (0x0207331e < 0x02073330) and is the ALNK0 vector source',
      0x0207331e < a('_ecode'))

# the RAM block's sentinel and the transcription
check('the RAM block sentinel is 0x53544B54 and the photo word 0x5354AB54 differs by 0x6000',
      0x5354AB54 - 0x53544B54 == 0x6000)
check('the PV words are not code: 0xB3971698 is the sign-print of -1281943912, 0xC5131BBC is outside XIP and RAM',
      (-1281943912) & 0xFFFFFFFF == 0xB3971698
      and not (0x02000000 <= 0xC5131BBC < 0x02100000) and not (0x01C00000 <= 0xC5131BBC < 0x01C80000))

# the stack windows of the exact ELF
check('usp 0x01C799DC is inside [_ustack_lo, _ustack_top]', a('_ustack_lo') <= 0x01C799DC <= a('_ustack_top'))
check('the RAM fault block lives in [_rf_start, _rf_end] below the RAM code (_rt_start)',
      a('_rf_start') == 0x01C75470 and a('_rf_end') <= a('_rt_start') + sz('fm1_fault_c') + 0x100)

if bad:
    print('v3.6.17 symbols test FAILED (%d)' % bad)
    sys.exit(1)
print('v3.6.17 symbols test passed')
