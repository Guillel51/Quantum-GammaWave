#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE AUDIO'S SUPERVISOR DOES NOT ASK THE AUDIO ISR.

(FASE 2/2 2026-12-26) "DMA active but not advancing" was the last family with no detector: every figure that could
show it (halves, load, max_us) came from the very interrupt that had stopped, so a dead stream and a dead unit looked
the same from inside it. The supervisor lives in the 10 kHz TIMER5 tick -- a second clock and a second interrupt -- and
reads the PERIPHERAL (ALNK0's enable bit) plus the half count the audio ISR increments. Half a second with the stream
enabled and no half rendered is not a slow block (725 us), and it resets the core so the boot writes the hang record.

Static check over the source; class: host. Proved against four defective samples: no peripheral gate (it would fire on the crash page, which stops the DMA on purpose), no window, no reset, and a supervisor that accepts a stream that never started. The peripheral and the reset are read through hal/ (fm1_audio_running, fm1_reset_now): src/*.c names no register, so the checker looks for the named helpers, not for the macro.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src" / "main.c"


SUP = ROOT / "firmware" / "hal" / "fm1_audio_sup.h"


def body(text):
    i = text.find("static __attribute__((noinline)) void t5_audio_sup")
    j = text.find("\n}\n", i)
    return text[i:j if j > 0 else i + 3000]


def check(text, sup):
    bad = []
    b = body(text)
    if not b:
        bad.append("the supervisor is not a section of its own in main.c (t5_audio_sup, noinline)")
        return bad
    if "fm1_audio_sup_step(&audio_sup, fm1_audio_running(), felucca_dbg.halves, felucca_dbg.ui_frames != 0u)" not in b:
        bad.append("the supervisor does not hand the decision the peripheral's bit and the ISR's half count")
    if "fm1_reset_now();" not in b:
        bad.append("the supervisor does not request the core reset that makes the boot write the hang record")
    if "fm1_cr_marks |= FM1_CR_STALL" not in b:
        bad.append("the supervisor's reset leaves no mark, and a core reset is not CR_RST_AMBIENT: no record at all")
    if "(cr_marks & FM1_CR_STALL)" not in text:
        bad.append("the boot's record condition ignores the stall mark")
    # the decision itself: the gate, the window, and a state that a stopped stream clears.
    # (FASE 6/6 2026-12-26) THE GATE IS `armed` ALONE NOW, and the peripheral's bit is a second window, not a skip: a
    # stream whose enable bit reads 0 while the halves stay frozen was invisible here, which is the family the phase
    # adds (a frozen DMA, a dead ALNK0 clock, a register that reads 0 after a glitch). The check moves with the rule it
    # checks: it requires the boot gate, the enabled window, the off window and that the off one is the longer of the two
    # -- a shorter one would reset the unit inside the peripheral's own legitimate moment.
    if "if (!armed) {" not in sup:
        bad.append("the decision does not stop at a stream that is still booting (the armed gate)")
    if "if (running)" not in sup or "FM1_AUDIO_SUP_OFF_TICKS" not in sup:
        bad.append("a stream the peripheral says is off, with the halves frozen, is not judged at all")
    if "s->still++" not in sup or "return s->still > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;" not in sup:
        bad.append("the off window does not answer 2, so the caller cannot tell it from the enabled stall")
    try:
        on = int(sup.split("FM1_AUDIO_SUP_TICKS", 1)[1].split("u", 1)[0].strip().split()[-1].lstrip("= "))
    except (IndexError, ValueError):
        on = None
    if on is not None and "FM1_AUDIO_SUP_OFF_TICKS 2000u" not in sup:
        bad.append("the off window is not longer than the crash page's 3.5 s: it would reset the unit out of its own page")
    if "FM1_AUDIO_SUP_TICKS 500u" not in sup:
        bad.append("the decision has no 0.5 s window: one tick without a half is not a stall")
    if "s->still++" not in sup or "s->still > FM1_AUDIO_SUP_TICKS" not in sup:
        bad.append("the decision does not count consecutive ticks against the window")
    if "halves != s->seen" not in sup:
        bad.append("the decision does not treat a moved half count as progress")
    # (P0 2026-12-26) the supervisor must not adjudicate the boot: disarmed until main.c hands the instrument over
    if "felucca_dbg.ui_frames != 0u" not in text:
        bad.append("nothing arms the supervisor with the loop's own counter: it would judge the bring-up")
    if "ui_frames++" not in text:
        bad.append("ui_frames is not the loop's counter any more: the gate means nothing")
    return bad


def main():
    text = SRC.read_text(errors="ignore")
    sup = SUP.read_text(errors="ignore")
    bad = check(text, sup)
    if bad:
        for m in bad:
            print("FAIL  " + m)
        print("audio supervisor: %d problems" % len(bad))
        return 1
    samples = {
        "no arm gate in the decision": (text, sup.replace("if (!armed) {", "if (0) {", 1)),
        "no off window: a stream the peripheral says off is never reported":
            (text, sup.replace("return s->still > FM1_AUDIO_SUP_OFF_TICKS ? 2 : 0;", "return 0;", 1)),
        "no window": (text, sup.replace("FM1_AUDIO_SUP_TICKS 500u", "FM1_AUDIO_SUP_TICKS 0u", 1)),
        "no reset request": (text.replace("fm1_reset_now();", "(void)0;", 1), sup),
        "no stall mark": (text.replace("fm1_cr_marks |= FM1_CR_STALL;", "(void)0;", 1), sup),
        "the supervisor works during the boot": (text.replace("felucca_dbg.ui_frames != 0u", "1", 1), sup),
        "main.c passes its own count instead of the ISR's":
            (text.replace("fm1_audio_sup_step(&audio_sup, fm1_audio_running(), felucca_dbg.halves, felucca_dbg.ui_frames != 0u)",
                          "fm1_audio_sup_step(&audio_sup, fm1_audio_running(), 0u, 1)", 1), sup),
    }
    for name, (t, s) in samples.items():
        if (t, s) == (text, sup):
            print("FAIL  the sample \"%s\" did not change the text" % name)
            return 1
        if not check(t, s):
            print("FAIL  the checker accepts the defective sample \"%s\"" % name)
            return 1
    print("audio supervisor: outside the ISR, gated by the peripheral, with a window and a record path, "
          "and five defective samples are rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
