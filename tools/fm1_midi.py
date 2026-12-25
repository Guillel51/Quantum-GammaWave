#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""A MIDI link for the FM-1 tools that needs no mido and no python-rtmidi.

`Link` gives `fm1_probe.py` and the other tools the four calls they ask a link
for -- send(pkt), read(timeout), drain() -- on top of Windows winmm through
ctypes, so a host without a C++ toolchain can still talk to a connected unit.
Nothing here invents a message: it moves SysEx bytes to and from the port.

    python3 tools/fm1_midi.py            # lists the ports this host exposes
    python3 -c "import fm1_midi, fm1_probe; l=fm1_midi.Link('Felucca'); \
                print(fm1_probe.probe(l))"
"""
import ctypes, ctypes.wintypes as wt, sys, threading, time

winmm = ctypes.WinDLL("winmm")
# (FASE 1/3 2026-12-26) EVERY PROTOTYPE, DECLARED. Without them ctypes passes a Python int as a 32-bit c_int: a
# function pointer reaches midiInOpen truncated on x64, and a DWORD_PTR the driver writes back is read from half a
# word. The native opener in tests/usb_midi_open_test.c answered exactly the same codes as this module on the same
# host, which is what says the port calls are not the bug -- but the layer was still wrong, and a wrong layer hides
# the next real result.
winmm.midiInGetNumDevs.restype = ctypes.c_uint
winmm.midiOutGetNumDevs.restype = ctypes.c_uint
winmm.midiInGetDevCapsW.argtypes = [ctypes.c_size_t, ctypes.c_void_p, ctypes.c_uint]
winmm.midiInGetDevCapsW.restype = ctypes.c_uint
winmm.midiOutGetDevCapsW.argtypes = [ctypes.c_size_t, ctypes.c_void_p, ctypes.c_uint]
winmm.midiOutGetDevCapsW.restype = ctypes.c_uint
winmm.midiInOpen.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_uint, ctypes.c_void_p,
                             ctypes.c_size_t, ctypes.c_uint]
winmm.midiInOpen.restype = ctypes.c_uint
winmm.midiOutOpen.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_uint, ctypes.c_void_p,
                              ctypes.c_size_t, ctypes.c_uint]
winmm.midiOutOpen.restype = ctypes.c_uint
for _f in ("midiInStart", "midiInStop", "midiInReset", "midiOutReset"):
    getattr(winmm, _f).argtypes = [ctypes.c_void_p]
    getattr(winmm, _f).restype = ctypes.c_uint
for _f in ("midiInClose", "midiOutClose"):
    getattr(winmm, _f).argtypes = [ctypes.c_void_p]
    getattr(winmm, _f).restype = ctypes.c_uint
for _f in ("midiInPrepareHeader", "midiInAddBuffer", "midiInUnprepareHeader", "midiOutPrepareHeader",
           "midiOutUnprepareHeader"):
    getattr(winmm, _f).argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint]
    getattr(winmm, _f).restype = ctypes.c_uint
winmm.midiOutLongMsg.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint]
winmm.midiOutLongMsg.restype = ctypes.c_uint
MMSYSERR_NOERROR = 0
CALLBACK_FUNCTION = 0x00030000
CALLBACK_NULL = 0x00000000
WOM_DONE = 0x3C5
MIM_DATA = 0x3C3
MIM_LONGDATA = 0x3C4
MAXPNAMELEN = 32
MMSYSERR = {0: "NOERROR", 2: "BADDEVICEID", 4: "ALLOCATED", 5: "INVALHANDLE", 6: "NODRIVER", 7: "NOMEM",
            8: "NOTSUPPORTED", 10: "BADERRNUM", 11: "INVALFLAG", 12: "INVALPARAM", 13: "HANDLEBUSY"}


class MIDIINCAPS(ctypes.Structure):
    _fields_ = [("wMid", wt.WORD), ("wPid", wt.WORD), ("vDriverVersion", ctypes.c_uint),
                ("szPname", ctypes.c_wchar * MAXPNAMELEN), ("dwSupport", wt.DWORD)]


class MIDIOUTCAPS(ctypes.Structure):
    _fields_ = [("wMid", wt.WORD), ("wPid", wt.WORD), ("vDriverVersion", ctypes.c_uint),
                ("szPname", ctypes.c_wchar * MAXPNAMELEN), ("wTechnology", wt.WORD),
                ("wVoices", wt.WORD), ("wNotes", wt.WORD), ("wChannelMask", wt.WORD), ("dwSupport", wt.DWORD)]


class MIDIHDR(ctypes.Structure):
    _fields_ = [("lpData", ctypes.c_void_p), ("dwBufferLength", wt.DWORD), ("dwBytesRecorded", wt.DWORD),
                ("dwUser", ctypes.c_size_t), ("dwFlags", wt.DWORD), ("dwOffset", wt.DWORD),
                ("dwReserved", ctypes.c_size_t * 8), ("lpNext", ctypes.c_void_p), ("reserved", ctypes.c_size_t)]


def out_names():
    n = winmm.midiOutGetNumDevs()
    caps = MIDIOUTCAPS()
    for i in range(n):
        if winmm.midiOutGetDevCapsW(i, ctypes.byref(caps), ctypes.sizeof(caps)) == 0:
            yield i, caps.szPname


def in_names():
    n = winmm.midiInGetNumDevs()
    caps = MIDIINCAPS()
    for i in range(n):
        if winmm.midiInGetDevCapsW(i, ctypes.byref(caps), ctypes.sizeof(caps)) == 0:
            yield i, caps.szPname


class Link:
    """the four calls fm1_probe.py asks a link for: send, read, drain, and a timeout the device honours"""

    def __init__(self, match, log=None):
        self.rx = b""
        self.cur = bytearray()
        self.lock = threading.Lock()
        self.log = log

        def cb(_, msg, inst, p1, p2):
            # midiInProc: (HMIDIIN, UINT msg, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR param2)
            if msg == MIM_LONGDATA:
                try:
                    hdr = ctypes.cast(p1, ctypes.POINTER(MIDIHDR)).contents
                    data = ctypes.string_at(hdr.lpData, hdr.dwBytesRecorded)
                except Exception:
                    data = b""
                with self.lock:
                    self.cur += data
                    while b"\xF7" in self.cur:                    # one message ends at F7
                        i = self.cur.index(b"\xF7") + 1
                        self.rx += bytes(self.cur[:i])
                        del self.cur[:i]
                    if self.log:
                        self.log.append(bytes(data))
                return
            return

        self.cb = ctypes.WINFUNCTYPE(None, ctypes.c_size_t, ctypes.c_uint, ctypes.c_size_t,
                                    ctypes.c_size_t, ctypes.c_size_t)(cb)
        self.hin = ctypes.c_void_p()
        self.hout = ctypes.c_void_p()
        ins = [i for i, nm in in_names() if match in nm]
        outs = [i for i, nm in out_names() if match in nm]
        if not ins or not outs:
            raise SystemExit("no MIDI device matching %r (in=%r out=%r)" % (match, ins, outs))
        # (FASE 1/3 2026-12-26) BOTH ENDS, BOTH CODES. Raising at the first failure hid that the second end fails
        # too, and a reader had to run the tool twice to learn it. The two calls are independent in winmm, so a
        # failure in one is reported with the other's result beside it, and a handle that did open is closed.
        rin = winmm.midiInOpen(ctypes.byref(self.hin), ins[0], ctypes.cast(self.cb, ctypes.c_void_p), 0,
                               CALLBACK_FUNCTION)
        rout = winmm.midiOutOpen(ctypes.byref(self.hout), outs[0], None, 0, 0)
        if rin or rout:
            if not rout:
                winmm.midiOutClose(self.hout)
            if not rin:
                winmm.midiInClose(self.hin)
            raise SystemExit("midiInOpen %d (MMSYSERR_%s), midiOutOpen %d (MMSYSERR_%s)"
                             % (rin, MMSYSERR.get(rin, "?"), rout, MMSYSERR.get(rout, "?")))
        self.hdr = MIDIHDR()
        self.buf = ctypes.create_string_buffer(4096)
        self.hdr.lpData = ctypes.cast(self.buf, ctypes.c_void_p)
        self.hdr.dwBufferLength = 4096
        winmm.midiInPrepareHeader(self.hin, ctypes.byref(self.hdr), ctypes.sizeof(MIDIHDR))
        winmm.midiInAddBuffer(self.hin, ctypes.byref(self.hdr), ctypes.sizeof(MIDIHDR))
        winmm.midiInStart(self.hin)

    def send(self, pkt):
        h = MIDIHDR()
        buf = ctypes.create_string_buffer(pkt, len(pkt))
        h.lpData = ctypes.cast(buf, ctypes.c_void_p)
        h.dwBufferLength = len(pkt)
        if winmm.midiOutPrepareHeader(self.hout, ctypes.byref(h), ctypes.sizeof(MIDIHDR)):
            return False
        ok = winmm.midiOutLongMsg(self.hout, ctypes.byref(h), ctypes.sizeof(MIDIHDR)) == 0
        t = time.monotonic() + 1.0
        while not (h.dwFlags & 1) and time.monotonic() < t:
            time.sleep(0.005)
        winmm.midiOutUnprepareHeader(self.hout, ctypes.byref(h), ctypes.sizeof(MIDIHDR))
        return ok

    def read(self, timeout):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            with self.lock:
                i = self.rx.find(b"\xF7")
                if i >= 0:
                    pkt, self.rx = self.rx[:i + 1], self.rx[i + 1:]
                    if pkt.startswith(b"\xF0"):
                        return pkt
                    continue
            time.sleep(0.01)
        return None

    def drain(self):
        with self.lock:
            self.rx = b""
            self.cur.clear()

    def close(self):
        try:
            winmm.midiInStop(self.hin)
            winmm.midiInUnprepareHeader(self.hin, ctypes.byref(self.hdr), ctypes.sizeof(MIDIHDR))
            winmm.midiInClose(self.hin)
            winmm.midiOutClose(self.hout)
        except Exception:
            pass


def probe_open():
    """(FASE 1/3) open every port each way, print its code, close it: the state of this host in one command"""
    for i, nm in in_names():
        h = ctypes.c_void_p()
        r = winmm.midiInOpen(ctypes.byref(h), i, None, 0, CALLBACK_NULL)
        if not r:
            winmm.midiInClose(h)
        print("in  [%d] %-28s midiInOpen  -> %d %s" % (i, nm, r, MMSYSERR.get(r, "?")))
    for i, nm in out_names():
        h = ctypes.c_void_p()
        r = winmm.midiOutOpen(ctypes.byref(h), i, None, 0, 0)
        if not r:
            winmm.midiOutClose(h)
        print("out [%d] %-28s midiOutOpen -> %d %s" % (i, nm, r, MMSYSERR.get(r, "?")))


if __name__ == "__main__":
    print("MIDI in :", list(in_names()))
    print("MIDI out:", list(out_names()))
    if "--check" in sys.argv:
        probe_open()
