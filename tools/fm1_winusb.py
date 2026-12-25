#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-26) THE FM-1 THROUGH WINUSB: 0x14 WITHOUT THE MIDI STACK.

`midiInOpen`/`midiOutOpen` on this host answer MMSYSERR_NOMEM, and the unit's descriptor and its capacity report say
the failure is inside Windows' MIDI layer (wMid/wPid 0xFFFF: the port was registered and never filled). Both MIDI pins
are visible to the kernel-streaming stack (KSCATEGORY_CAPTURE and _RENDER both list the unit), so the driver IS
there. What it will not do is create a stream.

This tool does not ask it. It talks to the device's bulk endpoint itself: the same three bytes the unit answers to
0x11/0x12/0x13/0x14 live on EP1 (OUT 0x01, IN 0x81), and the frames are the ones `tools/fm1_probe.py` already
builds and checks. Nothing is written to flash, no firmware is touched: 0x14 copies a struct out of .noinit.

**It needs the interface bound to WinUSB, and that is a change to this PC, not to the unit.** Windows ships
`winusb.dll`; the binding is a driver choice for the device, reversible by unplugging and uninstalling it. Ask before
doing it:

    pnputil /add-driver fm1winusb.inf /install        (an INF for USB\\VID_1209&PID_0001&MI_00, USB\\Class_01)

With usbaudio still bound (today's state) this tool finds the device, prints its path, and says the handle cannot be
opened -- which is itself the measurement that separates "the device answers" from "Windows' MIDI layer answers".

    python3 tools/fm1_winusb.py --list
    python3 tools/fm1_winusb.py --read-crash --save fm1_crash.json
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import json
import os
import secrets
import struct
import sys
from datetime import datetime, timezone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm1_crash
import fm1_probe

TOOL = "tools/fm1_winusb.py"
DIGCF_PRESENT, DIGCF_DEVICEINTERFACE = 0x02, 0x10
GUID_DEVINTERFACE_USB_DEVICE = "{A5DCBF10-6530-11D2-901F-00C04FB951ED}"
GENERIC_READ, GENERIC_WRITE = 0x80000000, 0x40000000
FILE_SHARE_READ, FILE_SHARE_WRITE = 0x1, 0x2
OPEN_EXISTING = 3
INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
PIPE_TRANSFER_TIMEOUT = 0x03
AUTO_CLEAR_STALL = 0x02


class SP_DEVICE_INTERFACE_DATA(ctypes.Structure):
    _fields_ = [("cbSize", wt.DWORD), ("InterfaceClassGuid", ctypes.c_byte * 16),
                ("Flags", wt.DWORD), ("Reserved", ctypes.c_size_t)]


class SP_DEVICE_INTERFACE_DETAIL_DATA_A(ctypes.Structure):
    _fields_ = [("cbSize", wt.DWORD), ("DevicePath", ctypes.c_char * 1)]


class USB_INTERFACE_DESCRIPTOR(ctypes.Structure):
    _fields_ = [("bLength", ctypes.c_ubyte), ("bDescriptorType", ctypes.c_ubyte),
                ("bInterfaceNumber", ctypes.c_ubyte), ("bAlternateSetting", ctypes.c_ubyte),
                ("bNumEndpoints", ctypes.c_ubyte), ("bInterfaceClass", ctypes.c_ubyte),
                ("bInterfaceSubClass", ctypes.c_ubyte), ("bInterfaceProtocol", ctypes.c_ubyte),
                ("iInterface", ctypes.c_ubyte)]


class WINUSB_PIPE_INFORMATION(ctypes.Structure):
    _fields_ = [("PipeType", ctypes.c_int), ("PipeId", ctypes.c_ubyte), ("MaximumPacketSize", wt.USHORT),
                ("Interval", ctypes.c_ubyte)]


setupapi = ctypes.WinDLL("setupapi")
winusb = ctypes.WinDLL("winusb")
kernel32 = ctypes.WinDLL("kernel32")

setupapi.SetupDiGetClassDevsA.restype = ctypes.c_void_p
setupapi.SetupDiEnumDeviceInterfaces.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, wt.DWORD,
                                                 ctypes.POINTER(SP_DEVICE_INTERFACE_DATA)]
setupapi.SetupDiGetDeviceInterfaceDetailA.argtypes = [ctypes.c_void_p, ctypes.POINTER(SP_DEVICE_INTERFACE_DATA),
                                                      ctypes.c_void_p, wt.DWORD, ctypes.POINTER(wt.DWORD),
                                                      ctypes.c_void_p]
setupapi.SetupDiDestroyDeviceInfoList.argtypes = [ctypes.c_void_p]
kernel32.CreateFileA.restype = ctypes.c_void_p
kernel32.CreateFileA.argtypes = [ctypes.c_char_p, wt.DWORD, wt.DWORD, ctypes.c_void_p, wt.DWORD, wt.DWORD,
                                 ctypes.c_void_p]
kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
winusb.WinUsb_Initialize.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
winusb.WinUsb_Free.argtypes = [ctypes.c_void_p]
winusb.WinUsb_QueryInterfaceSettings.argtypes = [ctypes.c_void_p, ctypes.c_ubyte,
                                                 ctypes.POINTER(USB_INTERFACE_DESCRIPTOR)]
winusb.WinUsb_QueryPipe.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, ctypes.c_ubyte,
                                    ctypes.POINTER(WINUSB_PIPE_INFORMATION)]
winusb.WinUsb_SetPipePolicy.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, wt.DWORD, wt.DWORD, ctypes.c_void_p]
winusb.WinUsb_WritePipe.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, ctypes.c_char_p, wt.DWORD,
                                    ctypes.POINTER(wt.DWORD), ctypes.c_void_p]
winusb.WinUsb_ReadPipe.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, ctypes.c_char_p, wt.DWORD,
                                   ctypes.POINTER(wt.DWORD), ctypes.c_void_p]


def guid_bytes(s):
    """'{A5DCBF10-...}' -> the 16 bytes SetupAPI wants"""
    import uuid
    return (ctypes.c_byte * 16).from_buffer_copy(uuid.UUID(s).bytes_le)


def paths(vid="1209", pid="0001"):
    """every present USB device interface whose path names this VID/PID"""
    g = guid_bytes(GUID_DEVINTERFACE_USB_DEVICE)
    devs = setupapi.SetupDiGetClassDevsA(ctypes.byref(g), None, None, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE)
    if not devs or devs == INVALID_HANDLE_VALUE:
        return []
    out, i = [], 0
    while True:
        did = SP_DEVICE_INTERFACE_DATA()
        did.cbSize = ctypes.sizeof(did)
        if not setupapi.SetupDiEnumDeviceInterfaces(devs, None, ctypes.byref(g), i, ctypes.byref(did)):
            break
        need = wt.DWORD(0)
        setupapi.SetupDiGetDeviceInterfaceDetailA(devs, ctypes.byref(did), None, 0, ctypes.byref(need), None)
        buf = ctypes.create_string_buffer(need.value)
        ctypes.cast(buf, ctypes.POINTER(wt.DWORD))[0] = 8 if ctypes.sizeof(ctypes.c_void_p) == 8 else 6
        if setupapi.SetupDiGetDeviceInterfaceDetailA(devs, ctypes.byref(did), buf, need, None, None):
            p = ctypes.string_at(ctypes.addressof(buf) + ctypes.sizeof(wt.DWORD)).decode(errors="replace")
            low = p.lower()
            if ("vid_%s" % vid) in low and ("pid_%s" % pid) in low:
                out.append(p)
        i += 1
    setupapi.SetupDiDestroyDeviceInfoList(devs)
    return out


class Usb(object):
    """WinUSB handle on the unit, its two bulk pipes and the SysEx frames on them"""

    def __init__(self, path):
        self.h = kernel32.CreateFileA(path.encode(), GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, None, OPEN_EXISTING, 0, None)
        if not self.h or self.h == INVALID_HANDLE_VALUE:
            err = kernel32.GetLastError()
            raise RuntimeError("CreateFile on %s failed (error %d): the interface is not bound to WinUSB"
                               % (path, err))
        self.w = ctypes.c_void_p()
        if not winusb.WinUsb_Initialize(self.h, ctypes.byref(self.w)):
            kernel32.CloseHandle(self.h)
            raise RuntimeError("WinUsb_Initialize failed: the interface is not bound to WinUSB")
        self.out = self.inn = None
        self._pipes()

    def _pipes(self):
        for alt in (0,):
            desc = USB_INTERFACE_DESCRIPTOR()
            if not winusb.WinUsb_QueryInterfaceSettings(self.w, alt, ctypes.byref(desc)):
                continue
            for k in range(desc.bNumEndpoints):
                pi = WINUSB_PIPE_INFORMATION()
                if not winusb.WinUsb_QueryPipe(self.w, alt, k, ctypes.byref(pi)):
                    continue
                to = wt.DWORD(1000)
                winusb.WinUsb_SetPipePolicy(self.w, pi.PipeId, PIPE_TRANSFER_TIMEOUT, ctypes.sizeof(to),
                                            ctypes.byref(to))
                if pi.PipeId & 0x80:
                    self.inn = pi.PipeId
                else:
                    self.out = pi.PipeId
        if self.out is None or self.inn is None:
            raise RuntimeError("no bulk pair on the interface (OUT %r IN %r)" % (self.out, self.inn))

    def send(self, pkt):
        n = wt.DWORD(0)
        ok = winusb.WinUsb_WritePipe(self.w, self.out, pkt, len(pkt), ctypes.byref(n), None)
        return bool(ok) and n.value == len(pkt)

    def read(self, timeout):
        buf = ctypes.create_string_buffer(512)
        n = wt.DWORD(0)
        if not winusb.WinUsb_ReadPipe(self.w, self.inn, buf, 512, ctypes.byref(n), None):
            return None
        return ctypes.string_at(buf, n.value)

    def drain(self):
        for _ in range(32):
            if self.read(0.01) is None:
                return

    def close(self):
        try:
            winusb.WinUsb_Free(self.w)
        finally:
            kernel32.CloseHandle(self.h)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--list", action="store_true", help="print the unit's USB interface path and whether WinUSB can open it")
    ap.add_argument("--read-crash", action="store_true", help="ask 0x14 over the bulk endpoint and save the record")
    ap.add_argument("--save", default="fm1_crash.json")
    ap.add_argument("--timeout", type=float, default=1.5)
    ap.add_argument("--path", default=None,
                    help="the interface device path (default: the first USB interface for VID 1209 / PID 0001)")
    a = ap.parse_args()
    ps = [a.path] if a.path else paths()
    if not ps:
        print("no USB device interface for VID 1209 / PID 0001 is present")
        return 1
    print("device interface: %s" % ps[0])
    try:
        usb = Usb(ps[0])
    except RuntimeError as e:
        print("%s" % e)
        print("this is expected while usbaudio is bound: it is the measurement, not a crash")
        return 2
    try:
        if a.list or not a.read_crash:
            print("WinUSB handle open, bulk OUT 0x%02X, bulk IN 0x%02X" % (usb.out, usb.inn))
            return 0
        nonce = secrets.randbits(32)
        body = struct.pack("<BI", fm1_crash.PROTO, nonce)
        body += struct.pack("<H", fm1_probe.crc16(body))
        usb.drain()
        if not usb.send(fm1_probe.frame(fm1_crash.CMD_CRASH, body)):
            print("the write failed")
            return 3
        chunks = b""
        while b"\xF7" not in chunks:
            got = usb.read(a.timeout)
            if got is None:
                break
            chunks += got
            if b"\xF7" in chunks:
                chunks = chunks[:chunks.index(b"\xF7") + 1]
        if not chunks.startswith(b"\xF0"):
            print("no reply: the unit did not answer 0x14 on the bulk endpoint")
            return 4
        cmd, rbody = fm1_probe.decode(chunks)
        if cmd != fm1_crash.CMD_CRASH:
            print("reply for 0x%02X, not 0x14" % cmd)
            return 5
        r = fm1_crash.decode(rbody)
        if r["nonce"] != nonce:
            print("nonce %08x, sent %08x" % (r["nonce"], nonce))
            return 6
        meta = fm1_crash.papers("winusb", ps[0])
        out = fm1_crash.as_json(r, meta)
        json.dump(out, open(a.save, "w"), indent=2)
        print("0x14 over WinUSB: status %s, nonce %s, crc %04x" % (r["status_name"], out["nonce"], r["crc"]))
        print("saved", a.save)
        return 0 if r["record"] is not None else 1
    finally:
        usb.close()


if __name__ == "__main__":
    sys.exit(main())
