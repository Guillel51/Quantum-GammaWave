#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-24) TWO CORES, ONE SOUND: the join, compared across two processes.

fx.c renders some parts on the second core each block (mc_split -> mc_job), core 1 writes them into c1_mix and core 0
adds that back (mc_join). The claim in that code is "the same sum, the same sound as one core"; mc_six_test.c records
in its own header that the render was never proven, and nothing compared the two modes.

`mc_join_test` renders the same six-part scene in one mode and prints its fold. This driver runs it twice -- mode 1
is every part on core 0, mode 2 hands parts to the host's core-1 stand-in -- and requires the same hash and the same
peak. Two processes, not two renders: the sources keep the leveler, the FX lines and the per-part smoothing in file
statics, so a second scene() in the same process compares a warm run against a cold one, which is a harness
difference and not the firmware's.

It also holds what makes the comparison mean something: mode 2 must really have handed parts over (mask != 0) and
mode 1 must have handed none (mask == 0). A run where the split moved nothing would compare silence with silence.

    python3 tests/mc_join_test.py <path to mc_join_test>
"""
import re
import subprocess
import sys

LINE = re.compile(r"^mc join (?P<mode>one core|two cores): hash (?P<hash>[0-9A-F]{8}) peak (?P<peak>\d+) "
                  r"parts-on-core1 0x(?P<mask>[0-9A-F]{2})$")


def run(binary, mode):
    # (FASE 3/3 2026-12-25) A RUN THAT DOES NOT COME BACK MUST NOT HOLD THE SUITE FOR TEN MINUTES. 120 s is forty
    # times what this render takes on the slowest runner seen (~1 s); a binary that hangs is reported as a failure of
    # this group instead of a suite that looks slow. The host tests step went from 18 min to nearly an hour on
    # 2026-12-25, and a 600 s wait per mode is the shape that turns a hang into that.
    p = subprocess.run([binary, mode], capture_output=True, text=True, timeout=120)
    print(p.stdout.rstrip())
    if p.returncode != 0:
        print("mc join: the %s run failed on its own checks (exit %d)" % (mode, p.returncode))
        return None
    for line in p.stdout.splitlines():
        m = LINE.match(line.strip())
        if m:
            return m.groupdict()
    print("mc join: the %s run printed no fold to compare" % mode)
    return None


def main():
    if len(sys.argv) < 2:
        print("usage: mc_join_test.py <mc_join_test binary>")
        return 2
    one = run(sys.argv[1], "1")
    two = run(sys.argv[1], "2")
    if not one or not two:
        return 1
    bad = 0
    if one["mask"] != "00":
        print("mc join: FAIL with one core, parts were handed to it (0x%s)" % one["mask"])
        bad += 1
    if two["mask"] == "00":
        print("mc join: FAIL with two cores, the split handed nothing over -- nothing was compared")
        bad += 1
    if one["hash"] != two["hash"] or one["peak"] != two["peak"]:
        print("mc join: FAIL one core %s/%s, two cores %s/%s -- the join is not the same sum"
              % (one["hash"], one["peak"], two["hash"], two["peak"]))
        bad += 1
    if not bad:
        print("mc join: ok (one core and two cores render the same %s samples, peak %s; core 1 took 0x%s)"
              % ("fold", one["peak"], two["mask"]))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
