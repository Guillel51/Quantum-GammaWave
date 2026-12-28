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
    """The mask around an SFC entry point must remember how many times it was taken, and it must be the SAME mask
    every other part of the tree takes. `irq_save` used to return 0 and `irq_restore` to always enable, so a nested
    save threw the outer mask away; then fm1_flash.h kept a counter of its own, which nested against itself but not
    against `fm1_irq_off()` -- a storage read inside a project load's section re-enabled the audio interrupt in the
    middle of the load (v3.5.12). One counter, in hal/fm1_irq.h, and these two are that pair."""
    text = (SRC / "hal" / "fm1_flash.h").read_text(encoding="utf-8", errors="replace")
    irq = (SRC / "hal" / "fm1_irq.h").read_text(encoding="utf-8", errors="replace")
    ok = re.search(r"static inline uint32_t irq_save\(void\)\s*\{\s*return fm1_irq_save\(\);\s*\}", text) is not None
    ok = ok and re.search(r"static inline void irq_restore\(uint32_t f\)\s*\{\s*fm1_irq_restore\(f\);\s*\}", text) is not None
    ok = bool(ok) and re.search(r"static uint8_t fl_irq_depth;", text) is None
    # (FASE 2 2026-12-23) the counter is volatile now (a stale copy could keep interrupts off) and the "enable only when
    # it reaches zero" test is the shape this check is about; it survives the volatile and the saturating increment.
    # (FASE 9/10 2026-12-28) THE DEFINITION MOVED, THE INVARIANT DID NOT. This asked for
    # `static volatile uint8_t fm1_irq_depth` IN THE HEADER, which was the shape before Fase 1: a header static is one
    # counter per unit of compilation, and the two TUs that include it each got their own. The header declares it
    # `extern` now and the single definition lives in src/audio.c (tests/irq_cross_tu_test.py proves the count with
    # nm). The check is stronger than before, not weaker: the extern and one definition, and no static copy anywhere.
    ok = ok and re.search(r"extern volatile uint8_t fm1_irq_depth;", irq) is not None
    defs = []
    for f in sorted((SRC / "src").glob("*.c")):
        body = f.read_text(encoding="utf-8", errors="replace")
        if re.search(r"^volatile uint8_t fm1_irq_depth[ ;]", body, re.M):
            defs.append(f.name)
    ok = bool(ok) and defs == ["audio.c"]
    ok = ok and re.search(r"static\s+volatile\s+uint8_t\s+fm1_irq_depth", irq) is None
    ok = ok and re.search(r"if\s*\(!fm1_irq_depth\)\s*\n?\s*__asm__ volatile\(\"csync", irq) is not None
    if not ok:
        print("FAIL  fm1_irq.h / fm1_flash.h: the mask does not count depth in one place, so a nested save unmask")
    return ok


def only_enter_touches_sfc():
    """(v3.5.7) THE SWITCH HAS TWO OWNERS. fl_enter clears SFC_CON and fl_exit puts it back; a third writer anywhere
    is a window nobody masks and nobody closes -- the shape of a silent reset, because the crash code itself is in
    XIP and cannot run with XIP off. The rule: the only functions that write SFC_CON in the whole firmware are
    those two. Reads (`s->sfc_con = SFC_CON`) are allowed."""
    write = re.compile(r"\bSFC_CON\s*(?:\|=|&=|=(?!=))")
    # (FASE 2/3 2026-12-24) PROSE IS NOT A WRITE. The bodies this scan compares are spans from one definition to the
    # next, and the marks' comment block between fl_wren and fl_enter spells the two writes out in words (`SFC_CON = 0`
    # in fl_enter, `SFC_CON = s->sfc_con` in fl_exit) to explain the window: that comment landed inside fl_wren's span
    # and the gate called fl_wren a third owner of the switch, which it never was. Comments are removed before the
    # scan; the rule it checks is unchanged and still fails on a real write.
    strip = lambda s: re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    owners, bad = set(), []
    for path in list((SRC / "src").rglob("*.c")) + list((SRC / "src").rglob("*.h")) + \
                list((SRC / "hal").rglob("*.h")) + list((SRC / "hal").rglob("*.c")):
        text = path.read_text(encoding="utf-8", errors="replace")
        if not write.search(text):
            continue
        for name, body in functions(strip(text)):
            if write.search(body):
                owners.add(name)
                if name not in ("fl_enter", "fl_exit"):
                    bad.append((path.relative_to(ROOT).as_posix(), name))
    for path, name in bad:
        print("FAIL  %s: %s() writes SFC_CON; only fl_enter and fl_exit may turn XIP off and on" % (path, name))
    if "fl_enter" not in owners or "fl_exit" not in owners:
        print("FAIL  fm1_flash.h: fl_enter / fl_exit no longer write SFC_CON (the window moved, say where)")
        bad.append(("hal/fm1_flash.h", "fl_enter/fl_exit"))
    return not bad, sorted(owners)


def spi_timeout_is_paid_once():
    """(v3.5.7) A DEAD SPI MUST NOT PAY ITS TIMEOUT ON EVERY BYTE. fl_spi_wait ran up to 50 000 000 iterations; a
    stuck bus is seconds with SFC_CON at zero and interrupts off, and fl_tx calls it for every byte of a page, so a
    256-byte program spent minutes there and the watchdog reset the unit in the middle of a flash operation. The
    bound is now ~6 ms and the set flag short-circuits the rest of the operation: this check pins both."""
    text = (SRC / "hal" / "fm1_flash.h").read_text(encoding="utf-8", errors="replace")
    m = re.search(r"RAMINL int fl_spi_wait\(void\)\s*\{(.*?)\n\}", text, re.S)
    if not m:
        print("FAIL  fm1_flash.h: fl_spi_wait is gone or its shape changed; the bound cannot be read")
        return False
    body = m.group(1)
    fails = []
    n = re.search(r"uint32_t n = (\d+)u;", body)
    if not n or int(n.group(1)) > 100000:
        fails.append("the iteration bound is %s; it must stay under the watchdog (100 000 at most)"
                     % (n.group(1) if n else "gone"))
    if "fl_io_err" not in body.split("while")[0]:
        fails.append("a dead bus is not short-circuited: fl_io_err is not tested before the loop")
    for f in fails:
        print("FAIL  fm1_flash.h: fl_spi_wait: " + f)
    return not fails


def main():
    if not self_check():
        return 1
    if not nesting_contract():
        return 1
    ok_sfc, owners = only_enter_touches_sfc()
    ok_spi = spi_timeout_is_paid_once()
    print("xip_off: SFC_CON is written only by %s; fl_spi_wait fails once per operation"
          % (" and ".join(owners) or "nobody"))
    if not (ok_sfc and ok_spi):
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
