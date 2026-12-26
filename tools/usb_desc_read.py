#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 2026-12-26, extendida 2026-12-26) WHAT THE UNIT SENDS, AGAINST WHAT THE CLASS ASKS FOR.

`tests/usb_desc_dump.c` reads the raw configuration descriptor from the hub (SetupAPI + USB IOCTLs, nothing
installed). This walks it the way a host driver does and reports every rule of USB MIDIStreaming 1.0 that the block
breaks -- the length rules, the jack graph, and the one field a driver walks with and cannot recover from.

    python3 tools/usb_desc_read.py /c/tmp/cfg.hex

Why the jack graph and not only the lengths. Windows creates the MIDI pin from the jack map it builds out of this
block; a map with a jack that nothing feeds, or a reference to a jack that does not exist, fails where the stream is
created -- MMSYSERR_NOMEM, not an enumeration error. So the checks are:

  table 6-2  the MS header's wTotalLength is the header plus its jacks, never the endpoints;
  6.3.1      the MS header's bLength is 7 (a driver reads wTotalLength from offset 5 and bNumEmbMIDIJack does not
             exist in this descriptor);
  5.2.1      every jack id is unique, every OUT jack names an existing pin source, that source is an IN jack, and a
             source pin is 1 (an IN jack has one output);
  6.4        every CS endpoint's embedded jack exists and its direction matches the endpoint: an OUT endpoint (host
             writes) carries an Embedded IN jack, an IN endpoint carries an Embedded OUT jack;
  5.2        no jack is left dangling: every jack is reachable in one hop from an external jack.
"""
import sys

# (2026-12-26) the tool printed `bNumEmbMIDIJack` for the MS header, reading the length byte of the NEXT descriptor:
# an MS header is 7 bytes and has no such field. The row was wrong in the evidence for the unit's capture, so the
# parse is now explicit instead of by offset arithmetic.
MS_HEADER_LEN = 7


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
    ifaces = []                    # (offset, bNumEndpoints, endpoints seen)
    jacks = {}                     # id -> (kind 'in'/'out', embedded bool)
    cs_eps = []                    # (endpoint address, [embedded jack ids], offset)
    external = []                  # jack ids that are physical connectors
    srcs = []                      # (out jack id, source jack id, source pin, offset)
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
            ifaces.append([i, b[i + 4], 0])
            if b[i + 5] == 1 and b[i + 6] == 3:          # AUDIO / MIDISTREAMING
                ms_start = i
                ms_first = i + ln                        # where its class descriptors begin
        elif tp == 0x24:
            sub = b[i + 2]
            if sub == 1 and ms_first is not None and i == ms_first:
                # MS header: bLength(7) type subtype bcdMSC(2) wTotalLength(2)
                total, hlen = u16(b, i + 5), b[i]
                rows.append("    MS HEADER %2d  bcdMSC %04X  wTotalLength %d" % (i, u16(b, i + 3), total))
                if hlen != MS_HEADER_LEN:
                    probs.append("offset %d: MS header bLength %d, the class says %d"
                                 % (i, hlen, MS_HEADER_LEN))
                probs.extend(check_ms(b, i, total))
            elif sub == 1:
                rows.append("    AC HEADER %2d  bcdADC %04X  wTotalLength %d  bInCollection %d  interfaces %s" %
                            (i, u16(b, i + 3), u16(b, i + 5), b[i + 7],
                             list(b[i + 8:i + 8 + b[i + 7]])))
                if u16(b, i + 5) != ln:
                    probs.append("AC header wTotalLength %d, the interface's class block is %d bytes" %
                                 (u16(b, i + 5), ln))
            elif sub == 2:                               # MIDI IN jack
                jid, kind, emb = b[i + 4], "in", b[i + 3] == 1
                rows.append("    MIDI IN  JACK %2d  type %d  id %d" % (i, b[i + 3], jid))
                probs.extend(add_jack(jacks, jid, kind, emb, i))
                if not emb:
                    external.append(jid)
            elif sub == 3:                               # MIDI OUT jack
                jid, kind, emb = b[i + 4], "out", b[i + 3] == 1
                npin = b[i + 5]
                rows.append("    MIDI OUT JACK %2d  type %d  id %d  pins %d  src %s" %
                            (i, b[i + 3], jid, npin, list(b[i + 6:i + 6 + npin])))
                probs.extend(add_jack(jacks, jid, kind, emb, i))
                if not emb:
                    external.append(jid)
                if npin == 0 or npin > 1:
                    probs.append("offset %d: MIDI OUT jack %d has %d input pins, an OUT jack has exactly one"
                                 % (i, jid, npin))
                for k in range(npin):
                    if i + 7 + k < len(b):
                        srcs.append((jid, b[i + 6 + k], b[i + 6 + npin + k], i))
        elif tp == 5:
            kind = "bulk" if (b[i + 3] & 3) == 2 else "iso/int"
            packet = u16(b, i + 4) & 0x7FF
            rows.append("  EP 0x%02X   %2d  %s  maxpkt %d  interval %d" %
                        (b[i + 2], i, kind, packet, b[i + 6]))
            if ifaces:
                ifaces[-1][2] += 1
            if kind == "bulk" and packet not in (8, 16, 32, 64, 512):
                # USB 2.0 5.8.3: a bulk endpoint's payload at full speed is 8, 16, 32 or 64 B, at high speed 512.
                probs.append("offset %d: bulk endpoint 0x%02X declares max packet %d (8/16/32/64 B, or 512 at high "
                             "speed): a host refuses the pipe" % (i, b[i + 2], packet))
        elif tp == 0x25:
            # table 6-4: bLength(4 + n) type subtype(0x01) bNumEmbMIDIJack(n) BaAssocJackID[n]. There is no iJack:
            # the fifth byte of a one-jack descriptor IS the jack id (the FM-1 sends 05 25 01 01 03 -> jack 3).
            n = b[i + 3]
            ids = list(b[i + 4:i + 4 + n])
            rows.append("    CS ENDPOINT %2d  nEmbJacks %d  jacks %s" % (i, n, ids))
            ep = None
            for j in range(i - 1, -1, -1):               # the endpoint this CS descriptor belongs to
                if b[j + 1] == 0x05 and j + b[j] == i:
                    ep = b[j + 2]
                    break
            cs_eps.append((ep, ids, i))
        else:
            rows.append("  desc type 0x%02X %2d" % (tp, i))
        i += ln
    for off, want, seen in ifaces:                   # USB 2.0 9.6.3: the count is the interface's own endpoints
        if want != seen:
            probs.append("interface at offset %d declares bNumEndpoints %d and carries %d" % (off, want, seen))
    probs.extend(check_graph(jacks, cs_eps, srcs, external))
    return rows, probs


def add_jack(jacks, jid, kind, embedded, off):
    if jid in jacks:
        return ["offset %d: jack id %d is declared twice (a driver keys the map by id)" % (off, jid)]
    if jid == 0:
        return ["offset %d: jack id 0 (ids start at 1)" % off]
    jacks[jid] = (kind, embedded)
    return []


def check_graph(jacks, cs_eps, srcs, external):
    """everything a driver needs to build the map: ids that resolve, directions that hold, nothing dangling"""
    probs = []
    for out_id, src, pin, off in srcs:
        if src not in jacks:
            probs.append("offset %d: OUT jack %d names source jack %d, which is not declared" % (off, out_id, src))
        elif jacks[src][0] != "in":
            probs.append("offset %d: OUT jack %d takes its data from jack %d, which is an OUT jack"
                         % (off, out_id, src))
        if pin != 1:
            probs.append("offset %d: OUT jack %d names source pin %d, an IN jack has one" % (off, out_id, pin))
    for ep, ids, off in cs_eps:
        if ep is None:
            probs.append("offset %d: CS endpoint descriptor with no endpoint before it" % off)
            continue
        for jid in ids:
            if jid not in jacks:
                probs.append("offset %d: endpoint 0x%02X names embedded jack %d, which is not declared" % (off, ep, jid))
                continue
            kind, embedded = jacks[jid]
            want = "in" if (ep & 0x80) == 0 else "out"      # OUT EP (host writes) carries an Embedded IN jack
            if kind != want:
                probs.append("offset %d: endpoint 0x%02X carries jack %d, an %s jack; the endpoint is %s"
                             % (off, ep, jid, kind.upper(), "IN" if (ep & 0x80) else "OUT"))
            if not embedded:
                probs.append("offset %d: endpoint 0x%02X carries jack %d, which is an external jack"
                             % (off, ep, jid))
    # reachability: a jack nothing feeds and nothing takes is a jack a driver reports and cannot bind
    fed = {src for _, src, _, _ in srcs}
    for jid, (kind, embedded) in sorted(jacks.items()):
        if not embedded:
            continue
        if kind == "out" and jid not in {o for o, _, _, _ in srcs}:
            pass                                        # unreferenced here: it must come from an endpoint
        reachable = jid in fed or any(jid in ids for _, ids, _ in cs_eps) or jid in external
        if not reachable:
            probs.append("jack %d (%s, embedded) is not connected to a source or an endpoint" % (jid, kind.upper()))
    return probs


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
            ep_jacks.extend(b[i + 4:i + 4 + b[i + 3]])
        i += ln
    if total != b[hdr] + jacks:
        probs.append("MS header wTotalLength %d, the header and its jacks are %d bytes (table 6-2: the endpoints "
                     "are not part of it; a driver walks with this field)" % (total, b[hdr] + jacks))
    if not ep_jacks:
        probs.append("MS header wTotalLength %d, but the endpoints carry no embedded MIDI jack" % total)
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
    print("the descriptor follows the length rules and the jack graph of the USB MIDIStreaming 1.0 class")
    return 0


if __name__ == "__main__":
    sys.exit(main())
