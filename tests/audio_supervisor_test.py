#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE AUDIO'S SUPERVISOR DOES NOT ASK THE AUDIO ISR.

(FASE 2/2 2026-12-26) "DMA active but not advancing" was the last family with no detector: every figure that could
show it (halves, load, max_us) came from the very interrupt that had stopped, so a dead stream and a dead unit looked
the same from inside it. The supervisor lives in the 10 kHz TIMER5 tick -- a second clock and a second interrupt -- and
reads the PERIPHERAL (ALNK0's enable bit) plus the half count the audio ISR increments. Half a second with the stream
enabled and no half rendered is not a slow block (725 us), and it resets the core so the boot writes the hang record.

Static check over the source; class: host. Proved against four defective samples: no peripheral gate (it would fire on
the crash page, which stops the DMA on purpose), no window, no reset, and a supervisor that accepts a stream that never
started.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src" / "main.c"


def body(text):
    i = text.find("static __attribute__((noinline)) void t5_ms_account")
    j = text.find("\n}\n", i)
    return text[i:j if j > 0 else i + 3000]


def check(text):
    bad = []
    b = body(text)
    if "felucca_dbg.halves" not in b:
        bad.append("the supervisor does not read the render count the audio ISR increments")
    if "FM1_ALNK_CON0 & 0x800u" not in b:
        bad.append("the supervisor does not ask the peripheral: a stream stopped on purpose would read as a stall")
    if "> 500u" not in b:
        bad.append("the supervisor has no window: one tick without a half is not a stall")
    if "0x10000u |= 1u << 4" not in b:
        bad.append("the supervisor does not request the core reset that makes the boot write the hang record")
    if "seen && ++still" not in b:
        bad.append("the supervisor does not wait for the stream to have rendered once: a stream that never started "
                   "would reset the unit")
    return bad


def main():
    text = SRC.read_text(errors="ignore")
    bad = check(text)
    if bad:
        for m in bad:
            print("FAIL  " + m)
        print("audio supervisor: %d problems" % len(bad))
        return 1
    samples = {
        "no peripheral gate": text.replace("if (!(FM1_ALNK_CON0 & 0x800u))\n                seen = still = 0;",
                                           "if (0)", 1),
        "no window": text.replace("++still > 500u", "++still > 0u", 1),
        "no reset request": text.replace("*(volatile uint32_t *)0x10000u |= 1u << 4;\n                for (;;)",
                                         "for (;;)", 1),
        "accepts a stream that never started": text.replace("seen && ++still", "++still", 1),
    }
    for name, sample in samples.items():
        if sample == text:
            print("FAIL  the sample \"%s\" did not change the text" % name)
            return 1
        if not check(sample):
            print("FAIL  the checker accepts the defective sample \"%s\"" % name)
            return 1
    print("audio supervisor: outside the ISR, gated by the peripheral, with a window and a record path, "
          "and four defective samples are rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
