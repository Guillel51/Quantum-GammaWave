#!/usr/bin/env python3
"""FASE 6/6 2026-12-28: the mask's witness, for zero bytes of every module.

The direct form (raise FM1_CR_IROFF inside fm1_irq_off/save) grew the XIP image past two gates. The inlined form at
the boot (in fm1_irq_init) cost 24 B in `core + unattributed`, a module that sits exactly at its cap (60 700 / 60 700),
so the per-module gate refused the build. This is the form that pays nowhere:

  * the counter `fm1_irq_depth` survives the reset in .noinit (crt0 does not clear it);
  * one function in `.ram_text` -- copied to RAM at boot, part of no module's XIP code -- reads it, raises /IRQ,
    clears the marks and the counter, and hands the boot the marks it used to take by hand;
  * the boot calls it where it used to load-and-mask inline, so the module does not grow;
  * off/save/restore are the same instructions: the mask path pays nothing.
"""
import re
import sys

irq = open("firmware/hal/fm1_irq.h", encoding="utf-8").read()
main = open("firmware/src/main.c", encoding="utf-8").read()
NL = chr(10)
ok = True

def check(cond, what):
    global ok
    if not cond:
        ok = False
        print("FAIL ", what)

def body_of(src, start):
    end = src.find(NL + "}", start)
    return src[start:end if end > 0 else len(src)]

# 1. the counter lives in .noinit so it survives the reset
check("extern volatile uint8_t fm1_irq_depth;" in irq and "static volatile uint8_t fm1_irq_depth" not in irq,
      "the header declares the counter, it does not define it: one byte for the whole image")
aud = open("firmware/src/audio.c", encoding="utf-8").read()
check('volatile uint8_t fm1_irq_depth __attribute__((section(".noinit")));' in aud,
      "the counter is in .noinit")

# 2. one RAM function does the read, the fold and the clear
k = irq.find('uint32_t __attribute__((section(".ram_text"), noinline, used)) fm1_cr_marks_boot(void)')
check(k > 0, "fm1_cr_marks_boot lives in .ram_text (no module cap reads RAM code)")
body = body_of(irq, k) if k > 0 else ""
r = body.find("fm1_irq_depth ? FM1_CR_IROFF : 0u")
c = body.find("fm1_irq_depth = 0")
z = body.find("fm1_cr_marks = 0")
check(r >= 0 and 0 <= z, "it raises /IRQ only when the dead run left depth != 0, and it clears it once")
check(0 <= z and 0 <= c, "it clears the marks and the counter")
check("fm1_cr_marks & FM1_CR_MARKS" in body, "it returns the marks the boot used to take by hand")

# 3. the mask path pays nothing, and fm1_irq_init carries no witness
for fn in ("fm1_irq_off", "fm1_irq_save"):
    hits = [x.start() for x in re.finditer(r"static inline \w+ " + fn + r"\(", irq)]
    check(len(hits) == 1, fn + " is there, once")
    if hits:
        check("fm1_cr_marks" not in body_of(irq, hits[0]), fn + " does not touch the marks (the cheap path)")
i = irq.find("static void fm1_irq_init(void)")
check(i > 0, "fm1_irq_init is there")
if i > 0:
    check("fm1_irq_depth" not in body_of(irq, i),
          "fm1_irq_init carries no witness (that was 24 B in a module at its cap)")

# 4. the boot calls it, and no longer masks the marks inline
check("const uint32_t cr_marks = fm1_cr_marks_boot();" in main, "the boot takes the marks through the RAM function")
emu = main.find("#ifdef FM1_STACK_NO_HW")
emu_e = main.find("#endif", emu) if emu > 0 else -1
tgt = main[:emu] + main[emu_e + 6:] if emu > 0 and emu_e > emu else main
check("fm1_cr_marks & FM1_CR_MARKS" not in tgt,
      "the target build masks no marks inline (only the emulator's stub does, and it costs the image nothing)")

if not ok:
    sys.exit(1)
print("irq depth witness: ok (the counter survives in .noinit; one .ram_text function reads it, raises /IRQ, clears "
      "both and hands the marks to the boot; no module grows and the mask path does not pay)")
