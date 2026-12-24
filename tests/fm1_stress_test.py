#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-24) WHAT THE LOAD TEST IS ALLOWED TO SEND.

tools/fm1_stress.py plays the instrument to make it work hard. It is the one tool in the tree that sends notes
rather than only reading, so what it can send has to be checked and not trusted: this reads its source and holds
every message it builds to a list -- notes on the test channels, CC1, CC74, CC123, clock, and the reader's
HELLO/WHERE/BYE. No SysEx of its own, no parameter write, no note-off surprise, nothing that touches flash.

The check reads the source, so it is also a check that the source stays readable: one helper, one place per
message kind. Two defects are fed to the same checker at the end, so a green run is a checker that can see a
fault and not a regex that matches everything.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT / "tools" / "fm1_stress.py"

ALLOWED = [
    (r"0x90 \| ch", "note on, on a test channel"),
    (r"0xB0 \| ch \| \(1 << 8\)", "CC1 mod, on a test channel"),
    (r"0xB0 \| ch \| \(74 << 8\)", "CC74 cutoff, on a test channel"),
    (r"0xB0 \| c \| \(123 << 8\)", "CC123 all notes off"),
    (r"0xF8", "MIDI clock"),
    (r"fw\._send\(m, h_out, fw\.(HELLO|WHERE|BYE)", "the reader's three commands"),
]
FORBIDDEN = [
    (r"0xF0", "a SysEx the tool builds itself"),
    (r"\bfw\._send\([^)]*fw\.SAY", "SAY: the test does not talk to the screen"),
    (r"0x80 \|", "note off by hand: CC123 and the note-off pairing are the release path"),
    (r"0xE0|0xF0|0xF7|0xF1|0xF2|0xF3|0xF6|0xFA|0xFB|0xFC|0xFE|0xFF", "a message outside the list"),
    (r"0xB0 \| ch \| \((?!1 << 8|74 << 8)[0-9]+ << 8\)", "a CC the panel does not take from the test"),
    (r"midiOutLongMsg|fl_write|fl_erase|st_erase|st_read|proj_import|project_save", "a long message or flash"),
]


def scan(text):
    """Return (ok, problems). ok means every message built is on the list."""
    problems = []
    for pat, why in FORBIDDEN:
        for m in re.finditer(pat, text):
            line = text[:m.start()].count("\n") + 1
            problems.append("line %d: %r is %s" % (line, m.group(0)[:28], why))
    return (not problems, problems)


def must_send(tool_text, thought):
    missing = [why for pat, why in ALLOWED if not re.search(pat, tool_text)]
    for why in missing:
        thought.append("the tool never builds %s" % why)
    return not missing


def main():
    fails, checks = [], 0
    text = TOOL.read_text(encoding="utf-8")

    ok, problems = scan(text)
    checks += 1
    if not ok:
        fails += ["the tool may send something off the list: " + "; ".join(problems)]

    checks += 1
    thought = []
    if not must_send(text, thought):
        fails += thought

    # the port and the channels are named, not implied
    for needle, why in [("--port", "the port is an option"), ("--chords", "the channels are an option"),
                        ("--seconds", "the duration is an option"), ("--log", "the log path is an option")]:
        checks += 1
        if needle not in text:
            fails.append("%s is missing (%s)" % (needle, why))

    # one process opens both ports, because WinMM gives one process one port (measured on the unit)
    checks += 1
    if not re.search(r"midiOutOpen[\s\S]{0,4000}midiInOpen|midiInOpen[\s\S]{0,4000}midiOutOpen", text):
        fails.append("the tool does not open the input and the output in one process")
    checks += 1
    if "midiInOpen failed" in text and "midiOutOpen failed" not in text:
        fails.append("only one of the two opens reports its failure")

    # it must ask the unit for HELLO at least once, or a silent freeze looks like a calm run
    checks += 1
    if not re.search(r"last_hello[\s\S]{0,400}fw\._send", text):
        fails.append("the tool never sends HELLO while it plays, so a frozen unit would look fine")

    # exit status: 0 all the way, 3 the unit stopped answering
    checks += 1
    if "return 0 if heard else 3" not in text:
        fails.append("the exit status does not separate 'no answer' from 'ran fine'")

    # SELF-CHECK: two defective samples the same checker must reject
    bad = [
        ("note on, plus a SysEx", text.replace("short(0xF8)", "short(0xF8)\n                short(0xF0)")),
        ("a CC the panel does not take", text.replace("0xB0 | ch | (74 << 8)", "0xB0 | ch | (7 << 8)")),
    ]
    for name, sample in bad:
        checks += 1
        ok_s, _ = scan(sample)
        if ok_s:
            fails.append("the checker accepted a defective sample: %s" % name)

    for f in fails:
        print("FAIL  " + f)
    print("fm1_stress: %d checks, %s" % (checks, "all passed" if not fails else "%d FAILED" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
