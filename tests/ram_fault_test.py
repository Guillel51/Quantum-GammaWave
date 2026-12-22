#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE EXCEPTION HANDLER MUST RUN FROM RAM, AND IT MUST RECORD BEFORE IT CALLS.

The vector table (hal/fm1_irq.h FM1_VEC) is in RAM, but the code it pointed at was not: with SFC_CON at zero
(fl_enter) an exception jumped into the image nobody was serving, the fetch faulted on the same vector again, and
the unit reset by watchdog with nothing written. That is the shape of every crash that leaves no report.

The rule this test enforces, from the source only:
  1. the stubs and the common path are in `.ram_text.fault*` (fm1_vec.S) and fm1_fault_c is FM1_RAMFAULT;
  2. app.ld picks that block FIRST inside .ram_text and bounds it with _rf_start/_rf_end, so the boot copy that
     already carries .ram_text carries it too (no second copy step to forget);
  3. tools/build.py allows calls only inside that block, and still fails the rest of the RAM code;
  4. fm1_fault_c writes the record with plain stores before its first call out (fm1_fault_tail), so a second fault
     during the report keeps a usable record in .noinit;
  5. the first-fault guard (fm1_crash_take/fm1_crash_release, hal/fm1_crash.h) is tested before the record is
     touched, so a second crash cannot overwrite the first, and both helpers are always_inline so the RAM block
     cannot call into XIP (the rule caught fm1_crash_take emitted out of line, as it caught fm1_irq_off before).

It is a source rule. The ELF side is measured by ./build.sh (map, caps, the .ram_text disassembly the rule reads);
this catches the regression where someone moves a piece back into .text and nothing else complains.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HAL = ROOT / "firmware" / "hal"
VEC = HAL / "fm1_vec.S"
IRQ = HAL / "fm1_irq.h"
LD = ROOT / "firmware" / "app.ld"
BUILD = ROOT / "tools" / "build.py"


def main():
    asm = VEC.read_text(encoding="utf-8", errors="replace")
    irq = IRQ.read_text(encoding="utf-8", errors="replace")
    crash_h = (HAL / "fm1_crash.h").read_text(encoding="utf-8", errors="replace")
    ld = LD.read_text(encoding="utf-8", errors="replace")
    py = BUILD.read_text(encoding="utf-8", errors="replace")
    fails = []

    # 1. the handler's own code
    for sec in (".ram_text.fault_vec", ".ram_text.fault_common"):
        if ".section %s" % sec not in asm:
            fails.append("fm1_vec.S: %s is not a .ram_text.fault section" % sec)
    if not re.search(r"FM1_RAMFAULT\s+void\s+fm1_fault_c", irq):
        fails.append("fm1_irq.h: fm1_fault_c is not FM1_RAMFAULT")
    # (v3.5.14) the core-1 check ran before the record and lived in the image: its call was the one XIP dependency
    # the block still had before the stores. It is in the block now, and the build's allowed list is the tail only.
    if not re.search(r"FM1_RAMFAULT\s+int\s+fm1_core1_fault_c", irq):
        fails.append("fm1_irq.h: fm1_core1_fault_c is not FM1_RAMFAULT, so the guard path calls the image before "
                     "the record")
    # (v3.5.14) THE HELPERS THE BLOCK USES STAY IN IT. -Oz emitted fm1_cnum and fm1_core1_stop out of line in
    # .text and the build caught the block calling them; the inline attribute is what keeps them in the caller.
    sysh = (ROOT / "firmware/hal/fm1_sys.h").read_text(errors="ignore")
    for src, name in ((irq, "fm1_cnum"), (sysh, "fm1_core1_stop")):
        if not re.search(r"static inline __attribute__\(\(always_inline\)\) \w+ " + name + r"\(void\)", src):
            fails.append("%s is not always_inline, so the fault block can call the image" % name)
    if 'allowed = {"fm1_fault_tail"}' not in py:
        fails.append("tools/build.py: the fault block still names a call that runs before the record")
    if not re.search(r'#define FM1_RAMFAULT\s+__attribute__\(\(section\("\.ram_text\.fault"\)', irq):
        fails.append("fm1_irq.h: FM1_RAMFAULT does not place the handler in .ram_text.fault")

    # 2. the linker picks it first, inside the copied window, and bounds it
    m = re.search(r"\.ram_text\s*:\s*\{(.*?)\}\s*>\s*RAMTEXT", ld, re.S)
    if not m:
        fails.append("app.ld: .ram_text is gone or its shape changed")
    else:
        body = m.group(1)
        if "KEEP(*(.ram_text.fault*))" not in body:
            fails.append("app.ld: .ram_text does not pick .ram_text.fault*")
        elif body.index("KEEP(*(.ram_text.fault*))") > body.index("KEEP(*(.ram_text*))"):
            fails.append("app.ld: the fault block is picked after the wildcard, so it has no bounds")
        for sym in ("_rf_start", "_rf_end"):
            if sym not in body:
                fails.append("app.ld: %s is not defined around the fault block" % sym)

    # 3. the build rule: calls allowed only inside the block
    if "_rf_start" not in py or "_rf_end" not in py:
        fails.append("tools/build.py: the no-call rule does not read _rf_start/_rf_end")
    if "not in_fault(ln)" not in py:
        fails.append("tools/build.py: the call filter no longer exempts the fault block by address")
    # (v3.5.11) the rule is "no call that LEAVES RAM", not "no call at all": the flash writer calls fl_enter and
    # fl_exit, which are in the same section. And the listing has to come from the raw link, or the rule reads
    # nothing at all (the packed section is NOLOAD).
    if "calls out of RAM" not in py or "target_in_ram" not in py:
        fails.append("tools/build.py: the rest of the RAM code is no longer checked for calls")
    if "felucca_pass1.elf" not in py or "the disassembly is empty" not in py:
        fails.append("tools/build.py: the .ram_text listing can go empty again without failing")

    # 4. the record is written before the first call out
    body = irq[irq.index("FM1_RAMFAULT void fm1_fault_c"):]
    body = body[:body.index("\n}\n")]
    call = body.find("fm1_fault_tail(")
    def write_at(name):                                      # the store, not the "==" read above it
        at = 0
        for l2 in body.splitlines(True):
            s = l2.strip()
            eq = s.find("=")
            if s.startswith(name + " ") and eq > 0 and (eq + 1 >= len(s) or s[eq + 1] != "="):
                return at
            at += len(l2)
        return -1
    first_store = write_at("fm1_crash.magic")
    if call < 0 or first_store < 0:
        fails.append("fm1_fault_c: the record or the first call is gone; the order cannot be read")
    else:
        for field in ("fm1_crash.magic", "fm1_crash.count", "fm1_crash.vec", "fm1_crash.pc",
                      "fm1_crash.rets", "fm1_crash.sp", "fm1_crash.psr"):
            at = write_at(field)
            if at < 0:
                fails.append("fm1_fault_c: %s is not written" % field)
            elif at > call:
                fails.append("fm1_fault_c: %s is written after the first call out (fm1_fault_tail)" % field)

    # 5. a second crash keeps the first record
    # (v3.5.11) the guard is read and plain-stored before the first call, not incremented after it: a fault
    # inside the core-1 helper used to find the flag clear and run it again
    # (v3.5.12) the guard is fm1_crash_take() (hal/fm1_crash.h): one call reads the flag and arms it in RAM, so
    # the policy runs in tests/crash_record_test.c on the host, and a fault inside the core-1 helper finds it armed
    guard = body.find("if (fm1_crash_take())")
    first_call = body.find("fm1_fault_tail(")          # (v3.5.14) the only call that leaves the block now
    if guard < 0:
        fails.append("fm1_fault_c: the first-fault guard is gone")
    elif first_store >= 0 and guard > first_store:
        fails.append("fm1_fault_c: the record is touched before the guard")
    elif first_call >= 0 and guard > first_call:
        fails.append("fm1_fault_c: the guard runs after the first call out")
    if "fm1_crash_release()" not in body:
        fails.append("fm1_fault_c: the core-1 path does not release the guard")
    # (v3.5.12) the guard must be inlined: at -Oz the compiler emitted fm1_irq_off() -- a one-line helper -- out of
    # line in .text, and the build's rule caught the RAM block calling XIP. Same hazard, same requirement.
    for fn in ("fm1_crash_take", "fm1_crash_release"):
        m2 = re.search(r"static inline __attribute__\(\(always_inline\)\) \w+ " + fn + r"\(", crash_h)
        if not m2:
            fails.append("fm1_crash.h: %s is not always_inline, so it can end up in XIP and be called from RAM" % fn)

    for f in fails:
        print("FAIL  " + f)
    print("ram_fault: stubs + common + fm1_fault_c in .ram_text.fault, bounded and picked first; "
          "%d mismatch(es)" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
