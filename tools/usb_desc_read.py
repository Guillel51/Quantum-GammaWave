#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 2026-12-26) WHAT THE UNIT SENDS, AGAINST WHAT THE SPEC ASKS FOR.

`tests/usb_desc_dump.c` reads the raw configuration descriptor from the hub (SetupAPI + USB IOCTLs, nothing
installed). This walks it the way a host driver does and reports every length rule the USB MIDIStreaming 1.0 class
sets, plus the one thing a driver cannot recover from: a `wTotalLength` that does not end where the class
descriptors end.

    python3 tools/usb_desc_read.py /c/tmp/cfg.hex
"""
import sys


def load(path):
    out = []
    for line in open(path):
        line = line.strip()
        if line:
            out.append(int(line, 16))
    return bytes(out)


def u16(b, i):
    return b[i] | (b[i + 1] << 8)


def walk(b):
    """a tree, and every problem a driver would trip on"""
    probs, rows, i = [], [], 0
    ms_start = ms_first = None
    while i + 2 <= len(b):
        ln, tp = b[i], b[i + 1]
        if ln == 0:
            probs.append("offset %d: zero-length descriptor (a driver loops or stops here)" % i)
            break
        if i + ln > len(b):
            probs.append("offset %d: descriptor says %d bytes, only %d left in the configuration" %
                         (i, ln, len(b) - i))
            break
        if tp == 2:
            rows.append("cfg          %2d  wTotalLength %d  bNumInterfaces %d" % (i, u16(b, i + 2), b[i + 4]))
            if u16(b, i + 2) != len(b):
                probs.append("configuration wTotalLength %d, the host sent/get %d" % (u16(b, i + 2), len(b)))
        elif tp == 4:
            rows.append("  IF %d      %2d  alt %d  nEP %d  class %d/%d/%d" %
                        (i, b[i + 2], b[i + 3], b[i + 4], b[i + 5], b[i + 6], b[i + 7]))
            if b[i + 5] == 1 and b[i + 6] == 3:          # AUDIO / MIDISTREAMING
                ms_start = i
                ms_first = i + ln                        # where its class descriptors begin
        elif tp == 0x24:
            sub = b[i + 2]
            if sub == 1 and ms_first is not None and i == ms_first:
                rows.append("    MS HEADER %2d  bcdMSC %04X  wTotalLength %d  bNumEmbMIDIJack %d" %
                            (i, u16(b, i + 3), u16(b, i + 5), b[i + 7]))
                probs.extend(check_ms(b, i, u16(b, i + 5)))
            elif sub == 1:
                rows.append("    AC HEADER %2d  bcdADC %04X  wTotalLength %d  bInCollection %d  interfaces %s" %
                            (i, u16(b, i + 3), u16(b, i + 5), b[i + 7],
                             list(b[i + 8:i + 8 + b[i + 7]])))
                if u16(b, i + 5) != ln:
                    probs.append("AC header wTotalLength %d, the interface's class block is %d bytes" %
                                 (u16(b, i + 5), ln))
            elif sub == 2:
                rows.append("    MIDI IN  JACK %2d  type %d  id %d" % (i, b[i + 3], b[i + 4]))
            elif sub == 3:
                rows.append("    MIDI OUT JACK %2d  type %d  id %d  pins %d  src %s" %
                            (i, b[i + 3], b[i + 4], b[i + 5], list(b[i + 6:i + 5 + b[i + 5]])))
        elif tp == 5:
            kind = "bulk" if (b[i + 3] & 3) == 2 else "iso/int"
            rows.append("  EP 0x%02X   %2d  %s  maxpkt %d  interval %d" %
                        (b[i + 2], i, kind, u16(b, i + 4) & 0x7FF, b[i + 6]))
        elif tp == 0x25:
            rows.append("    CS ENDPOINT %2d  nEmbJacks %d  jacks %s" %
                        (i, b[i + 2], list(b[i + 3:i + 2 + b[i + 2]])))
        else:
            rows.append("  desc type 0x%02X %2d" % (tp, i))
        i += ln
    return rows, probs


def check_ms(b, hdr, total):
    """the USB MIDIStreaming 1.0 rules: table 6-2 fixes wTotalLength as the header plus the jacks and elements"""
    probs = []
    jacks = 0
    ep_jacks = []
    i = hdr + b[hdr]
    while i + 2 <= len(b):
        ln, tp = b[i], b[i + 1]
        if tp == 4 or ln == 0:
            break                                    # the next interface: the function's jacks ended
        if tp == 0x24 and b[i + 2] in (2, 3):
            jacks += ln                               # one MIDI IN or OUT jack
        elif tp == 0x25:
            ep_jacks.extend(b[i + 3:i + 2 + b[i + 2]])
        i += ln
    if total != b[hdr] + jacks:
        probs.append("MS header wTotalLength %d, the header and its jacks are %d bytes (table 6-2: the endpoints "
                     "are not part of it; a driver walks with this field)" % (total, b[hdr] + jacks))
    for j in ep_jacks:
        if j < 1 or j > 16:
            probs.append("a CS endpoint names jack %d, outside 1..16" % j)
    return probs


def main():
    if len(sys.argv) < 2:
        print("usage: tools/usb_desc_read.py <hex dump>")
        return 2
    b = load(sys.argv[1])
    rows, probs = walk(b)
    for r in rows:
        print(r)
    print()
    if probs:
        for p in probs:
            print("PROBLEM  " + p)
        print("\n%d problems" % len(probs))
        return 1
    print("the descriptor follows the length rules of the USB MIDIStreaming 1.0 class")
    return 0


if __name__ == "__main__":
    sys.exit(main())
