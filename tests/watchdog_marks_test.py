#!/usr/bin/env python3
"""(FASE 2/4 2026-12-27) THE TWO WITNESSES A WATCHDOG RECORD READS, AND WHY THEY WERE BOTH SILENT.

Both defects are invisible in a build and in every other test, and both were read off the unit's own capture of
v3.6.0 (docs/FASE2_WATCHDOG_ROOT_CAUSE.md):

1. `fm1_c1_beat` -- core 1's mailbox pass count, the only witness that says whether the second core was still
   alive when core 0 stopped -- lived in `.bss`, which crt0 clears before main.c reads it to fill a hang record.
   Every hang record therefore carried DBG 00000000 whatever core 1 had done. It must be in `.noinit`, and the
   boot must clear it AFTER the record block, or the value would be lost by the run it describes.

2. `FM1_CR_IROFF` was raised only by `fl_enter` (the flash window). A run that died with interrupts masked
   anywhere else left no mark, so its record could not be told from one where the whole chip stopped -- which is
   exactly the question the v3.6.0 capture left open (loop and 10 kHz tick died together, no /XIP, no /IRQ).
   The mark is raised by the mask itself now: the outermost `fm1_irq_off`/`fm1_irq_save` sets it, the pair that
   reaches zero clears it.
"""
import re
import sys

ROOT = "firmware"
fails = []


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


audio = read(ROOT + "/src/audio.c")
irq = read(ROOT + "/hal/fm1_irq.h")
main_c = read(ROOT + "/src/main.c")

# 1. the beat is a word to keep, and the live counter is not confused with the record's
if not re.search(r"volatile uint32_t fm1_c1_beat\s+__attribute__\(\(section\(\"\.noinit\"\)\)\);", audio):
    fails.append("fm1_c1_beat is not in .noinit: the .bss clear makes the hang record's DBG a zero by construction")

# 2. it is cleared after the record block, so this run counts its own passes
i_record = main_c.find("h->dbg = fm1_c1_beat;")
i_clear = main_c.find("fm1_c1_beat = 0;")
if i_record < 0:
    fails.append("main.c no longer puts core 1's beat into the hang record")
elif i_clear < 0:
    fails.append("main.c never clears fm1_c1_beat: the next boot would read this run's count as the crash's")
elif i_clear < i_record:
    fails.append("main.c clears fm1_c1_beat BEFORE the record is written: the witness is lost")

# 3. the mask carries its own mark, outside the flash window
if "extern uint8_t fm1_cr_marks;" not in irq:
    fails.append("fm1_irq.h does not see fm1_cr_marks: the mask cannot raise its own witness")
off = irq[irq.find("static inline void fm1_irq_off(void)"):]
off = off[:off.find("\n}\n")]
save = irq[irq.find("static inline uint32_t fm1_irq_save(void)"):]
save = save[:save.find("\n}\n")]
for name, body in (("fm1_irq_off", off), ("fm1_irq_save", save)):
    if "fm1_cr_marks |= 0x20u" not in body:
        fails.append("%s does not raise FM1_CR_IROFF: a masked hang leaves no mark again" % name)
    # the mask is taken first: the counter and the mark are written with interrupts off
    if body.find("cli") < 0 or body.find("cli") > body.find("fm1_cr_marks"):
        fails.append("%s raises the mark outside the masked section" % name)
for name in ("on", "restore"):
    body = irq[irq.find("static inline void fm1_irq_%s(" % name):]
    body = body[:body.find("\n}\n")]
    if "fm1_cr_marks &= (uint8_t)~0x20u" not in body:
        fails.append("fm1_irq_%s does not lower FM1_CR_IROFF: a clean run would read as masked" % name)

# 4. the fault block's pin to 255 keeps interrupts off; it must not be undone by the mark's own logic
if "fm1_irq_depth = 255u;" not in irq:
    fails.append("the fault handler no longer pins the mask counter")

if fails:
    for f in fails:
        print("FAIL ", f)
    print("watchdog marks: FAIL (%d)" % len(fails))
    sys.exit(1)
print("watchdog marks: ok (core 1's beat survives the .bss clear, and the mask carries its own witness)")
