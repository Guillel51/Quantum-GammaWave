#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""EVERY CALL THAT TURNS XIP OFF MUST RUN WITH INTERRUPTS OFF.

hal/fm1_flash.h's entry points (fl_enter) clear SFC_CON: while one of them runs there is no XIP to fetch from.
The 10 kHz TIMER5 tick (main.c fm1_timer5_irq) fetches its own first instruction from the image, so an interrupt
that lands inside that window takes a fetch fault at the handler's entry -- which the debug unit reports as
"PC OUT OF RANGE" with the pc of the ISR. That is the shape of two real red screens of this project, and one
call (ota_hw.c ota_jedec) had no mask until v3.5.6.

The rule this test enforces: a call to any fl_*_ram() entry point outside hal/fm1_flash.h is inside a function
that masks interrupts (irq_save / fm1_irq_off / cli) before it. The wrappers in fm1_flash.h itself are the
definition of the mask, so they are exempt. It is a source rule, not a run: the exception path it protects
cannot be built on the host.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware"
EXEMPT = {SRC / "hal" / "fm1_flash.h"}

CALL = re.compile(r"\b(fl_\w+_ram|FL_FAR\s*\(\s*fl_\w+_ram\s*\))\s*\(")
MASK = re.compile(r"\b(irq_save|fm1_irq_off|cli)\b")
FUNC = re.compile(r"^[A-Za-z_][\w \*]*\b(\w+)\s*\([^;]*\)\s*(?:/\*.*?\*/\s*)?(?:\{|$)", re.M)


def functions(text):
    """(name, body) for each definition found at column 0; body = text up to the next such signature."""
    starts = []
    for m in FUNC.finditer(text):
        line = m.group(0)
        if line.rstrip().endswith(";"):
            continue
        starts.append((m.start(), m.group(1)))
    out = []
    for i, (pos, name) in enumerate(starts):
        end = starts[i + 1][0] if i + 1 < len(starts) else len(text)
        out.append((name, text[pos:end]))
    return out


def masked_at_callers(name, texts):
    """True when every call site of `name` sits in a body that masks before it (one level up is enough for the
    project.c shape: flash_identify is only reached from persist_boot, which takes the mask around it)."""
    call = re.compile(r"\b" + re.escape(name) + r"\s*\(")
    found = 0
    for text in texts.values():
        for fname, body in functions(text):
            if fname == name:
                continue
            m = call.search(body)
            if not m:
                continue
            found += 1
            masks = [x.start() for x in MASK.finditer(body)]
            if not masks or min(masks) > m.start():
                return False
    return found > 0


SELF = ('static uint32_t ota_jedec(void) { return FL_FAR(fl_jedec_ram)(); }\n'
        'static int st_read2(uint32_t o) { uint32_t f = irq_save(); int r = FL_FAR(fl_read_ram)(o, 0, 1); irq_restore(f); return r; }\n')


def self_check():
    """The guard the test itself must pass: the shape of the defect it was written for (a one-line body with no
    mask) is caught, and the same call with the mask is not. Without this, a regex that stopped matching would
    report 'ok' for a tree it never read."""
    flagged = set()
    for name, body in functions(SELF):
        m = CALL.search(body)
        if not m:
            continue
        masks = [x.start() for x in MASK.finditer(body)]
        if not masks or min(masks) > m.start():
            flagged.add(name)
    if flagged != {"ota_jedec"}:
        print("FAIL  self-check: the scan flagged %s, expected exactly the unmasked one" % sorted(flagged))
        return False
    return True


def nesting_contract():
    """The mask around an SFC entry point must remember how many times it was taken. `irq_save` used to return 0
    and `irq_restore` to always enable, so a nested save threw the outer mask away -- the failure this check
    exists for. Proof is textual and exact: a depth counter, and a restore that re-enables only at zero."""
    text = (SRC / "hal" / "fm1_flash.h").read_text(encoding="utf-8", errors="replace")
    ok = "fl_irq_depth" in text and re.search(r"if\s*\(\s*!\s*f\s*\)\s*\n?\s*__asm__ volatile\(\"csync", text)
    ok = bool(ok) and re.search(r"uint32_t d = fl_irq_depth\+\+;", text) is not None
    if not ok:
        print("FAIL  fm1_flash.h: irq_save/irq_restore do not count depth, so a nested save would unmask")
    return ok


def main():
    if not self_check():
        return 1
    if not nesting_contract():
        return 1
    bad = []
    seen = 0
    texts = {p: p.read_text(encoding="utf-8", errors="replace")
             for p in list((SRC / "src").glob("*.c")) + list((SRC / "src").glob("*.h"))}
    for path in sorted(list((SRC / "src").glob("*.c")) + list((SRC / "src").glob("*.h")) +
                       list((SRC / "hal").glob("*.h")) ):
        if path in EXEMPT:
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        if not CALL.search(text):
            continue
        for name, body in functions(text):
            calls = list(CALL.finditer(body))
            if not calls:
                continue
            seen += len(calls)
            first = CALL.search(body).start()
            masked = [m.start() for m in MASK.finditer(body)]
            if not masked or min(masked) > first:
                if masked_at_callers(name, texts):
                    continue        # the mask is one frame up, and every caller takes it
                bad.append((path.relative_to(ROOT).as_posix(), name,
                            body[first:first + 60].split("\n")[0].strip()))
    for path, fn, call in bad:
        print("FAIL  %s: %s() calls %s with interrupts on (XIP is off inside it)" % (path, fn, call))
    print("xip_off: %d call(s) cleared, %d unmasked; the mask counts its nesting" % (seen, len(bad)))
    if bad:
        print("xip_off: the SFC entry points clear SFC_CON; mask interrupts around them (ota_hw.c had one)")
        return 1
    print("xip_off: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
