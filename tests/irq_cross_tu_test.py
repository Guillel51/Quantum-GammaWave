#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FASE 1/3 2026-12-29: the counter is one byte for the image, and the linker -- not the preprocessor -- owns that.

The hazard, in the owner's words: `static volatile uint8_t fm1_irq_depth;` inside a header has internal linkage, so
every translation unit that includes the header gets its own copy. An `off` in one object and an `on` in another then
count in two different bytes, the nest never reaches zero, and interrupts stay off -- a silent unit with a live loop.
That is not a theory: it is the C rule, and this test shows the rule on two shapes of the same pair of functions.

  A. the DEFECT shape: the byte `static` in the shared header. Two translation units, two copies in the objects.
  B. the FIXED shape: `extern` in the header, the byte defined once in a .c. Two translation units, no copy in
     either object, one symbol in the definition object, and the link of the three succeeds.

The real header cannot be compiled here: it masks with `cli`/`sti`, which the host cannot assemble, and that is why
every existing IRQ test reads it as text. tests/irq_guard_test.py and tests/irq_depth_boot_test.py hold the firmware
side: no definition in the header, exactly one in audio.c, in .noinit. This file holds the mechanism, compiled and
read with `nm`.

Class of the evidence: HOST COMPILE + SYMBOL TABLE. Nothing runs: the functions would execute `cli` on a host.
"""
import os
import shlex
import shutil
import subprocess
import sys
import tempfile

# (FASE 9/10) tests/run_tests.sh EXPORTS CC AS A WHOLE COMMAND, FLAGS INCLUDED
# ("cc -O1 -Wall -Wno-unused-function -include tests/host_clock.h"). Passed as argv[0] it is not a program: every
# subprocess here died with FileNotFoundError and the group went red naming the shape instead of the tree. Split it.
CC = shlex.split(os.environ.get("CC", "clang"))
NM = os.environ.get("NM", "llvm-nm")

bad = 0


def check(ok, what):
    global bad
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        bad += 1


def symbols(path):
    for tool in (NM, "llvm-nm", "nm"):
        if shutil.which(tool):
            out = subprocess.run([tool, path], capture_output=True, text=True).stdout
            return [l.split() for l in out.splitlines() if l.strip()]
    return []


def byte_symbols(path):
    """the `b`/`d`/`s` symbols: a byte (or word) the object itself defines."""
    return [s for s in symbols(path) if len(s) >= 2 and s[-1].endswith("irq_depth") and s[-2].lower() in ("b", "d", "s")]


def undef_symbols(path):
    return [s for s in symbols(path) if len(s) >= 2 and s[-1].endswith("irq_depth") and s[-2].upper() == "U"]


HEADER_STATIC = 'static volatile unsigned char irq_depth;\n' \
                'static void irq_off(void) { if (irq_depth < 255u) irq_depth++; }\n' \
                'static void irq_on(void) { if (irq_depth) irq_depth--; }\n'
HEADER_EXTERN = 'extern volatile unsigned char irq_depth;\n' \
                'static void irq_off(void) { if (irq_depth < 255u) irq_depth++; }\n' \
                'static void irq_on(void) { if (irq_depth) irq_depth--; }\n'
DEF_ONCE = 'volatile unsigned char irq_depth;\n'
MAIN = 'void tu_a_off(void);\nvoid tu_b_on(void);\nint main(void) { tu_a_off(); tu_b_on(); return 0; }\n'


def build(tmp, name, src):
    path = os.path.join(tmp, name + ".c")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    obj = os.path.join(tmp, name + ".o")
    r = subprocess.run(CC + [ "-O2", "-w", "-c", path, "-o", obj], capture_output=True, text=True)
    return obj, r


def main():
    tmp = tempfile.mkdtemp(prefix="qg-tu-")
    try:
        # A. the defect: one header, two objects, two bytes
        with open(os.path.join(tmp, "hdr.h"), "w", encoding="utf-8", newline="\n") as f:
            f.write(HEADER_STATIC)
        a, ra = build(tmp, "a_def", '#include "hdr.h"\nvoid tu_a_off(void) { irq_off(); irq_off(); }\n')
        b, rb = build(tmp, "b_def", '#include "hdr.h"\nvoid tu_b_on(void) { irq_on(); }\n')
        if ra.returncode or rb.returncode:
            check(False, "the defect shape does not compile: %s" % (ra.stderr or rb.stderr)[:160])
            return 1
        check(len(byte_symbols(a)) == 1 and len(byte_symbols(b)) == 1,
              "static in a header: each translation unit carries its own byte (the defect this phase removes)")

        # B. the fix: extern in the header, one definition, no copy in either object
        with open(os.path.join(tmp, "hdr.h"), "w", encoding="utf-8", newline="\n") as f:
            f.write(HEADER_EXTERN)
        a2, ra2 = build(tmp, "a_fix", '#include "hdr.h"\nvoid tu_a_off(void) { irq_off(); irq_off(); }\n')
        b2, rb2 = build(tmp, "b_fix", '#include "hdr.h"\nvoid tu_b_on(void) { irq_on(); }\n')
        d2, rd2 = build(tmp, "def", DEF_ONCE)
        if ra2.returncode or rb2.returncode or rd2.returncode:
            check(False, "the fixed shape does not compile")
            return 1
        check(not byte_symbols(a2) and not byte_symbols(b2),
              "extern in the header: neither translation unit defines the byte")
        check(len(undef_symbols(a2)) == 1 and len(undef_symbols(b2)) == 1,
              "both reference one external, resolved at link time")
        check(len(byte_symbols(d2)) == 1, "the definition object carries the one byte")

        main_c = os.path.join(tmp, "m.c")
        with open(main_c, "w", encoding="utf-8", newline="\n") as f:
            f.write(MAIN)
        exe = os.path.join(tmp, "tu.exe" if os.name == "nt" else "tu")
        r = subprocess.run(CC + [ "-O2", "-w", main_c, a2, b2, d2, "-o", exe], capture_output=True, text=True)
        check(r.returncode == 0, "the two units link against one definition%s"
              % ("" if r.returncode == 0 else ": " + r.stderr.strip()[:160]))

        d3, _ = build(tmp, "def2", DEF_ONCE)          # the same definition compiled again: two real definitions
        r = subprocess.run(CC + [ "-O2", "-w", main_c, a2, b2, d2, d3, "-o", exe + "2"],
                           capture_output=True, text=True)
        check(r.returncode != 0, "a second definition is a link error: the one-counter rule is enforced, not promised")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    if bad:
        print("irq cross translation unit: %d failed" % bad)
        return 1
    print("irq cross translation unit: ok (a header `static` gives one byte per object -- the defect; extern plus one "
          "definition gives one byte for the image, and a second definition does not link)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
