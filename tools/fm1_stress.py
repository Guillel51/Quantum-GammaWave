#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-24) A LOAD TEST THAT WATCHES THE UNIT IT IS LOADING.

tools/fm1_watch.py listens; this one plays. Both need the same MIDI ports, and WinMM gives one process one
port at a time (measured: a second midiOutOpen on "Felucca" fails with MMSYSERR_ALLOCATED), so the load and
the listening happen in ONE process here: it opens the output for notes and the input for the screen reader,
then pushes chords, CC sweeps and clock while printing every word the instrument says.

What it sends is what a DAW sends -- notes, CC1 (mod), CC74 (cutoff), CC123 (all notes off) and MIDI clock.
No flash, no SysEx beyond the reader's HELLO/WHERE/BYE, no parameter write outside the two CCs the panel
itself maps. Its job is to make the instrument work hard and to keep its last words if it stops.

  python3 tools/fm1_stress.py --seconds 60 --chords 1..6

A run that ends with the unit still answering HELLO is a run where nothing crashed *under this load*. It is
not a stability proof: the faults in the reports come from loading saved projects and from hours of use.

Exit status: 0 all the way, 3 the unit stopped answering (a reboot, a freeze or a red page: the log says
which), 2 no port.
"""
import argparse
import ctypes
import importlib.util
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("fm1_watch", HERE / "fm1_watch.py")
fw = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fw)


def main():
    ap = argparse.ArgumentParser(description="play the FM-1 hard and log what it says")
    ap.add_argument("--port", default="Felucca")
    ap.add_argument("--seconds", type=float, default=30.0)
    ap.add_argument("--chords", default="1,2,3,4,5,6", help="MIDI channels (1-based) to take turns on")
    ap.add_argument("--notes", type=int, default=4, help="notes per chord")
    ap.add_argument("--log", default="build/fm1_stress.log")
    a = ap.parse_args()

    chans = [max(0, min(15, int(c) - 1)) for c in a.chords.split(",") if c.strip()]
    m = fw._lib()
    out_i, out_name = fw._find(m, a.port, m.midiOutGetNumDevs(), m.midiOutGetDevCapsW)
    in_i, in_name = fw._find(m, a.port, m.midiInGetNumDevs(), m.midiInGetDevCapsW)
    if out_i is None or in_i is None:
        sys.exit("fm1_stress: no MIDI port whose name contains %r" % a.port)

    log = Path(a.log)
    log.parent.mkdir(parents=True, exist_ok=True)
    fh = log.open("a", encoding="utf-8", newline="\n")
    t0 = time.monotonic()

    def note(line):
        stamp = "%.2f" % (time.monotonic() - t0)
        print("%8s  %s" % (stamp, line), flush=True)
        fh.write("%8s  %s\n" % (stamp, line))
        fh.flush()

    note("port %r: out %d, in %d; channels %s" % (in_name, out_i, in_i, [c + 1 for c in chans]))
    frames = []
    h_in = ctypes.c_void_p()
    h_out = ctypes.c_void_p()
    PROC = ctypes.WINFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint, ctypes.c_void_p,
                              ctypes.c_void_p, ctypes.c_void_p)

    def on_msg(h, msg, inst, p1, p2):
        if msg != fw.MIM_LONGDATA:
            return
        hdr = ctypes.cast(p1, ctypes.POINTER(fw.MIDIHDR)).contents
        if hdr.dwBytesRecorded:
            frames.append((time.monotonic() - t0, ctypes.string_at(hdr.lpData, hdr.dwBytesRecorded)))
        hdr.dwBytesRecorded = 0
        m.midiInAddBuffer(h, p1, ctypes.sizeof(fw.MIDIHDR))

    cb = PROC(on_msg)
    if m.midiInOpen(ctypes.byref(h_in), ctypes.c_uint(in_i), cb, 0, fw.CALLBACK_FUNCTION) != 0:
        sys.exit("fm1_stress: midiInOpen failed")
    keep = []
    for _ in range(32):
        buf = ctypes.create_string_buffer(1024)
        hdr = fw.MIDIHDR()
        hdr.lpData = ctypes.cast(buf, ctypes.c_void_p)
        hdr.dwBufferLength = 1024
        keep.append((buf, hdr))
        m.midiInPrepareHeader(h_in, ctypes.byref(hdr), ctypes.sizeof(hdr))
        m.midiInAddBuffer(h_in, ctypes.byref(hdr), ctypes.sizeof(hdr))
    m.midiInStart(h_in)
    if m.midiOutOpen(ctypes.byref(h_out), ctypes.c_uint(out_i), 0, 0, 0) != 0:
        sys.exit("fm1_stress: midiOutOpen failed")

    def short(msg):
        m.midiOutShortMsg(h_out, ctypes.c_uint(msg))

    heard = 0
    last_hello = last_where = -1e9
    end = time.monotonic() + a.seconds
    n = 0
    try:
        while time.monotonic() < end:
            now = time.monotonic()
            ch = chans[n % len(chans)]
            base = 48 + 12 * (n % 3)
            for k in range(a.notes):
                short(0x90 | ch | (((base + 3 * k) & 127) << 8) | (100 << 16))
            el = now - t0
            short(0xB0 | ch | (1 << 8) | ((int(el * 40) % 128) << 16))
            short(0xB0 | ch | (74 << 8) | ((int(el * 70) % 128) << 16))
            if n % 7 == 0:
                short(0xF8)                                  # clock, as a DAW sends
            if n % 20 == 19:                                 # release, then again
                for c in chans:
                    short(0xB0 | c | (123 << 8))
            n += 1
            if now - last_hello >= 2.0:
                fw._send(m, h_out, fw.HELLO, keep)
                last_hello = now
            if now - last_where >= 1.5:
                fw._send(m, h_out, fw.WHERE, keep)
                last_where = now
            while frames:
                t, data = frames.pop(0)
                said = fw.decode(data)
                if said is None:
                    note("raw %s" % data.hex(" "))
                elif said[0] == "HELLO":
                    heard += 1
                    note("HELLO from %r" % said[1])
                elif said[0] in ("WARN", "NOW", "SAY"):
                    note("%s %r" % said)
                else:
                    note("frame %s" % said[1])
            time.sleep(0.025)
    finally:
        for c in chans:
            short(0xB0 | c | (123 << 8))
        fw._send(m, h_out, fw.BYE, keep)
        m.midiInStop(h_in)
        m.midiInReset(h_in)
        m.midiInClose(h_in)
        m.midiOutClose(h_out)
        note("done: %d messages played, %d HELLO answer(s); log %s" % (n, heard, log))
        fh.close()
    return 0 if heard else 3


if __name__ == "__main__":
    sys.exit(main())
