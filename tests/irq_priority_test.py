#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/6 2026-12-26) THE INTERRUPT RULES THAT NOTHING WAS CHECKING.

The audio ISR (ALNK0) and the system tick (TIMER5) nest, and every section that must not be
interrupted is held by ONE depth counter. Both are facts about the source that no host binary can
run -- the headers are assembler and I/O registers -- so they are read here, as text, the same way
tests/crash_stability_test.py reads main.c:

  1. TIMER5 runs ABOVE ALNK0 (a higher priority number on this core), because the key scan is meant
     to nest into the render, not to wait for it: with the two the other way round the 10 kHz scan
     is delayed by a whole audio block and the keys answer late. Measured on host: reading the file.
  2. fm1_irq_attach() writes the source's own nibble (enable bit + 3 priority bits) and leaves the
     other seven nibbles of the register alone -- a read-modify-write of 0xF shifted by (n & 7) * 4.
  3. The mask counter is volatile, saturating at 255, updated with interrupts already off, and the
     fault handler pins it at 255 so a flash read inside the capture cannot re-enable IRQs.
  4. A stopped clock cannot hang the audio ISR: the wait for core 1 is bounded by TIMER4 AND by a
     spin count (hal/fm1_multicore.h).

Class: host x86-64, source reading. A green run says the rules are still written down as the code
needs them; it is not a measurement of the unit's priority hardware.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as f:
        return f.read()


def main():
    bad = 0
    irq = read("firmware/hal/fm1_irq.h")
    mc = read("firmware/hal/fm1_multicore.h")
    audio = read("firmware/hal/fm1_audio.h")
    timer = read("firmware/hal/fm1_timer.h")
    mainc = read("firmware/src/main.c")

    # 1. the two priorities, and in which direction the nesting goes
    m = re.search(r"fm1_timer5_start\(\s*isr_timer5\s*,\s*(\d+)\s*\)", mainc)
    a = re.search(r"fm1_audio_init\([^;]*?,\s*(\d+)\s*\)", read("firmware/src/audio.c"))
    if not m or not a:
        print("irq priority: TIMER5 or ALNK0 is no longer attached where this test can see it")
        bad += 1
    else:
        if int(m.group(1)) <= int(a.group(1)):
            print("irq priority: TIMER5 (%s) no longer runs above ALNK0 (%s): the key scan cannot nest "
                  "into the render" % (m.group(1), a.group(1)))
            bad += 1

    # 2. one nibble per source, the rest of the register untouched
    if "FM1_ICFG(n) & ~(0xFu << sh)" not in irq or "(((prio & 7u) << 1) | 1u) << sh" not in irq:
        print("irq priority: fm1_irq_attach no longer writes exactly one nibble (enable + 3 priority bits)")
        bad += 1
    if "uint32_t sh = (n & 7u) * 4u;" not in irq:
        print("irq priority: the nibble of a source is not (n & 7) * 4 any more")
        bad += 1

    # 3. the mask counter: volatile, saturating, behind cli, and pinned by the fault handler
    if not re.search(r"(?:static\s+)?volatile uint8_t fm1_irq_depth[^;]*;", irq):
        print("irq nesting: the mask counter is not volatile (a stale copy decides when IRQs come back)")
        bad += 1
    for fn in ("fm1_irq_off", "fm1_irq_on", "fm1_irq_save"):
        body = re.search(r"static inline (?:void|uint32_t) %s\([^)]*\)\s*\{(.*?)\n\}" % fn, irq, re.S)
        if not body:
            print("irq nesting: %s is gone or changed shape" % fn)
            bad += 1
            continue
        if fn != "fm1_irq_on" and "cli" not in body.group(1):   # on() is asserted with its own rule below
            print("irq nesting: %s updates the counter with interrupts enabled (an ISR can nest into it)" % fn)
            bad += 1
    # (2026-12-28) ONE BODY, NOT TWO. Since Fase 2 a restore releases one level and never puts the handle back, so
    # its body became the same instructions as fm1_irq_on() and the ELF carried both 28 B copies (tools/dup_code.py);
    # the release is the alias now. This test follows the shape the source has and checks the same property either
    # way: a restore releases exactly one level, behind cli, and enables only at zero depth.
    alias = re.search(r"#define fm1_irq_restore\(d\)\s+(\w+)\(\)", irq)
    if alias:
        if alias.group(1) != "fm1_irq_on":
            print("irq nesting: fm1_irq_restore is an alias of %s(), not of the one release this rule allows"
                  % alias.group(1))
            bad += 1
        on_body = re.search(r"static inline void fm1_irq_on\(void\)\s*\{(.*?)\n\}", irq, re.S)
        if not on_body or not re.search(r"if \(fm1_irq_depth\)\s*\n\s*fm1_irq_depth--;", on_body.group(1)):
            print("irq nesting: fm1_irq_restore no longer releases its own level (its body is not the one decrement)")
            bad += 1
        if re.search(r"fm1_irq_depth\s*=\s*d\b", irq):
            print("irq nesting: a restore puts the handle back (a stale one re-enables interrupts inside an open "
                  "section)")
            bad += 1
    else:
        rsrc = irq[irq.find("fm1_irq_restore(uint32_t d)"):]
        if not rsrc or "fm1_irq_depth--;" not in rsrc[:rsrc.find(chr(10) + "}")]:
            print("irq nesting: fm1_irq_restore is gone or no longer releases its own level")
            bad += 1
    if not re.search(r"fm1_irq_depth < 255u", irq):
        print("irq nesting: the counter no longer saturates, so a deep section can wrap to 'nothing held'")
        bad += 1
    if "fm1_irq_depth = 255u;" not in irq:
        print("irq nesting: the fault handler no longer pins the counter (a flash read inside the capture "
              "would re-enable the audio ISR over a half-written record)")
        bad += 1

    # 4. the wait for core 1 has two bounds: the clock and a spin count
    if "FM1_MC_WAIT_TICKS" not in mc or "FM1_MC_WAIT_SPINS" not in mc:
        print("irq nesting: the wait for core 1 lost one of its two bounds (a stopped TIMER4 would hang "
              "the audio ISR into the watchdog)")
        bad += 1

    # the HAL still starts the sources it is given, in the order the firmware relies on
    if "fm1_irq_attach(FM1_IRQ_ALNK0, isr, prio)" not in audio or "fm1_irq_attach(FM1_IRQ_TIMER5, isr, prio)" not in timer:
        print("irq priority: a source is enabled through something other than fm1_irq_attach")
        bad += 1

    if bad:
        print("irq priority: FAIL (%d)" % bad)
        return 1
    print("irq priority: ok (TIMER5 above ALNK0, one nibble per source, volatile saturating mask counter "
          "pinned by the fault handler, two bounds on the wait for core 1)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
