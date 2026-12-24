#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 2026-12-24) WHAT THE FM-1'S SCREEN SAYS, FROM THE UNIT ITSELF.

The instrument implements the FM-1 Screen Reader protocol over USB-MIDI (firmware/src/announce.c,
charlesvestal/fm1-reader PROTOCOL.md): SysEx `F0 7D 53 52 <cmd> <args..> F7`, all 7-bit. A reader says
HELLO every ~2 s and the device answers with its name and version, then says what its screen shows (SAY)
and answers WHERE with everything on screen now.

This tool is the reader: it opens the unit's own MIDI ports by name, sends HELLO and WHERE on a timer and
prints every frame with a timestamp. It is READ-ONLY: the frames it can send are HELLO, WHERE and BYE,
which change nothing in the instrument -- no note, no parameter, no flash address is touched. That is the
whole reason this channel exists here: a unit that is misbehaving can be watched without writing to it.

Why it matters for stability: the red crash page is a screen, so it is announced like any other. A unit
that reboots, that shows a crash the owner did not photograph, or that freezes on a page, leaves its last
words in the log this tool writes.

Windows only (WinMM through ctypes, no packages): this checkout has no python-rtmidi and no compiler for
it. On another host the port names come from mido/ALSA instead; the frames are the same.

  python3 tools/fm1_watch.py                 # 20 s, prints, and writes build/fm1_watch.log
  python3 tools/fm1_watch.py --seconds 300   # a longer watch
  python3 tools/fm1_watch.py --port Felucca --where-ms 500

Exit status: 0 when the unit answered at least one HELLO, 2 when no port of that name exists, 3 when the
port opened but the unit never answered.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import sys
import time
from pathlib import Path

CALLBACK_FUNCTION = 0x00030000
MIM_LONGDATA = 0x3C4
HELLO = bytes([0xF0, 0x7D, 0x53, 0x52, 0x01, 0x01, 0xF7])
WHERE = bytes([0xF0, 0x7D, 0x53, 0x52, 0x03, 0xF7])
BYE = bytes([0xF0, 0x7D, 0x53, 0x52, 0x02, 0xF7])
HDR = bytes([0xF0, 0x7D, 0x53, 0x52])


class MIDIHDR(ctypes.Structure):
    _fields_ = [("lpData", ctypes.c_void_p), ("dwBufferLength", wt.DWORD), ("dwBytesRecorded", wt.DWORD),
                ("dwUser", ctypes.c_void_p), ("dwFlags", wt.DWORD), ("lpNext", ctypes.c_void_p),
                ("reserved", ctypes.c_void_p), ("dwOffset", wt.DWORD), ("dwReserved", ctypes.c_void_p * 8)]


class MIDIOUTCAPS(ctypes.Structure):
    _fields_ = [("wMid", wt.WORD), ("wPid", wt.WORD), ("vDriverVersion", wt.UINT), ("szPname", wt.WCHAR * 32),
                ("wTechnology", wt.WORD), ("wVoices", wt.WORD), ("wNotes", wt.WORD), ("wChannelMask", wt.WORD),
                ("dwSupport", wt.DWORD)]


def _lib():
    if sys.platform != "win32":
        sys.exit("fm1_watch: this tool speaks WinMM; on another host use mido (same frames)")
    m = ctypes.WinDLL("winmm")
    P = ctypes.c_void_p
    m.midiInOpen.argtypes = [ctypes.POINTER(P), ctypes.c_uint, P, P, ctypes.c_uint]
    m.midiInPrepareHeader.argtypes = [P, P, ctypes.c_uint]
    m.midiInUnprepareHeader.argtypes = [P, P, ctypes.c_uint]
    m.midiInAddBuffer.argtypes = [P, P, ctypes.c_uint]
    for f in ("midiInStart", "midiInStop", "midiInReset", "midiInClose", "midiOutClose", "midiOutReset"):
        getattr(m, f).argtypes = [P]
    m.midiOutOpen.argtypes = [ctypes.POINTER(P), ctypes.c_uint, P, P, ctypes.c_uint]
    m.midiOutPrepareHeader.argtypes = [P, P, ctypes.c_uint]
    m.midiOutUnprepareHeader.argtypes = [P, P, ctypes.c_uint]
    m.midiOutLongMsg.argtypes = [P, P, ctypes.c_uint]
    return m


def _find(m, want, count, getcaps):
    for i in range(count):
        cap = MIDIOUTCAPS()
        if getcaps(ctypes.c_uint(i), ctypes.byref(cap), ctypes.sizeof(cap)) == 0 and want in cap.szPname:
            return i, cap.szPname
    return None, None


def _send(m, h_out, frame, keep):
    buf = ctypes.create_string_buffer(frame, len(frame))
    hdr = MIDIHDR()
    hdr.lpData = ctypes.cast(buf, ctypes.c_void_p)
    hdr.dwBufferLength = len(frame)
    keep.append((buf, hdr))
    m.midiOutPrepareHeader(h_out, ctypes.byref(hdr), ctypes.sizeof(hdr))
    return m.midiOutLongMsg(h_out, ctypes.byref(hdr), ctypes.sizeof(hdr))


def decode(data):
    """One complete F0..F7 frame of this protocol -> (kind, text), or None when it is not one.

    kind is "HELLO" (text = the device's name as it said it), "NOW" / "WARN" / "SAY" (text = the words),
    or "OTHER" for a well-formed frame of a command this reader does not speak. Nothing here touches a
    port: tests/fm1_watch_test.py builds frames by hand and calls this, so the parser is checked on any
    host, Windows or not."""
    if len(data) < 6 or not data.startswith(HDR) or data[-1] != 0xF7:
        return None
    body = data[4:-1]
    if not body:
        return None
    if body[0] == 1:                                    # the answer to HELLO: ver, name, 0, words link
        rest = bytes(b for b in body[2:] if b < 0x80)
        return "HELLO", rest.split(b"\x00")[0].decode("latin-1", "replace")
    if body[0] == 16:                                   # SAY flags, text
        if len(body) < 2:
            return None
        flags = body[1]
        text = bytes(b for b in body[2:] if b < 0x80).decode("latin-1", "replace")
        return ("WARN" if flags & 2 else "NOW" if flags & 1 else "SAY"), text
    return "OTHER", body.hex(" ")


def main():
    ap = argparse.ArgumentParser(description="watch what the FM-1 says it is showing (read-only)")
    ap.add_argument("--port", default="Felucca", help="the MIDI port name to look for (default: Felucca)")
    ap.add_argument("--seconds", type=float, default=20.0, help="how long to watch (default 20 s)")
    ap.add_argument("--where-ms", type=int, default=1000, help="ask for the whole screen every N ms (0 = never)")
    ap.add_argument("--log", default="build/fm1_watch.log", help="where the words go (default build/fm1_watch.log)")
    a = ap.parse_args()

    m = _lib()
    out_i, out_name = _find(m, a.port, m.midiOutGetNumDevs(), m.midiOutGetDevCapsW)
    in_i, in_name = _find(m, a.port, m.midiInGetNumDevs(), m.midiInGetDevCapsW)
    if out_i is None or in_i is None:
        sys.exit("fm1_watch: no MIDI port whose name contains %r (out %s, in %s)"
                 % (a.port, out_name, in_name))
    log = Path(a.log)
    log.parent.mkdir(parents=True, exist_ok=True)
    fh = log.open("a", encoding="utf-8", newline="\n")
    t0 = time.monotonic()

    def note(line):
        stamp = "%.2f" % (time.monotonic() - t0)
        print("%8s  %s" % (stamp, line), flush=True)
        fh.write("%8s  %s\n" % (stamp, line))
        fh.flush()

    note("port %r: out %d, in %d" % (in_name, out_i, in_i))
    frames = []
    h_in = wt.HANDLE()
    h_out = wt.HANDLE()

    PROC = ctypes.WINFUNCTYPE(None, wt.HANDLE, wt.UINT, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)

    def on_msg(h, msg, inst, p1, p2):
        if msg != MIM_LONGDATA:
            return
        hdr = ctypes.cast(p1, ctypes.POINTER(MIDIHDR)).contents
        if hdr.dwBytesRecorded:
            frames.append((time.monotonic() - t0, ctypes.string_at(hdr.lpData, hdr.dwBytesRecorded)))
        hdr.dwBytesRecorded = 0
        m.midiInAddBuffer(h, p1, ctypes.sizeof(MIDIHDR))       # back to the driver, cleared

    cb = PROC(on_msg)
    if m.midiInOpen(ctypes.byref(h_in), ctypes.c_uint(in_i), cb, 0, CALLBACK_FUNCTION) != 0:
        sys.exit("fm1_watch: midiInOpen failed")
    keep = []
    for _ in range(32):
        buf = ctypes.create_string_buffer(1024)
        hdr = MIDIHDR()
        hdr.lpData = ctypes.cast(buf, ctypes.c_void_p)
        hdr.dwBufferLength = 1024
        keep.append((buf, hdr))
        m.midiInPrepareHeader(h_in, ctypes.byref(hdr), ctypes.sizeof(hdr))
        m.midiInAddBuffer(h_in, ctypes.byref(hdr), ctypes.sizeof(hdr))
    m.midiInStart(h_in)
    if m.midiOutOpen(ctypes.byref(h_out), ctypes.c_uint(out_i), 0, 0, 0) != 0:
        sys.exit("fm1_watch: midiOutOpen failed")

    heard = 0
    last_hello = last_where = -1e9
    end = time.monotonic() + a.seconds
    try:
        while time.monotonic() < end:
            now = time.monotonic()
            if now - last_hello >= 2.0:
                _send(m, h_out, HELLO, keep)
                last_hello = now
            if a.where_ms and now - last_where >= a.where_ms / 1000.0:
                _send(m, h_out, WHERE, keep)
                last_where = now
            while frames:
                t, data = frames.pop(0)
                if len(data) < 6 or not data.startswith(HDR) or data[-1] != 0xF7:
                    note("%.2f  raw %s" % (t, data.hex(" ")))
                    continue
                said = decode(data)
                if said is None:
                    note("%.2f  raw %s" % (t, data.hex(" ")))
                elif said[0] == "HELLO":
                    heard += 1
                    note("HELLO from %r" % said[1])
                else:
                    note("%s %r" % said)
            time.sleep(0.02)
    finally:
        _send(m, h_out, BYE, keep)
        m.midiInStop(h_in)
        m.midiInReset(h_in)
        m.midiInClose(h_in)
        m.midiOutClose(h_out)
        note("done: %d HELLO answer(s); log %s" % (heard, log))
        fh.close()
    return 0 if heard else 3


if __name__ == "__main__":
    sys.exit(main())
