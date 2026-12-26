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
    python3 tools/fm1_winusb.py --ident --raw fm1_ident.hex
    python3 tools/fm1_winusb.py --read-crash --save fm1_crash.json

(FASE 2/6 2026-12-25) WHAT IT REPORTS NOW, AND WHY EACH ANSWER IS ITS OWN EXIT CODE. The unit's interface on this PC is
bound to `usbaudio.sys` (service `usbaudio`, INF `wdma_usb.inf`): the class is right, and the MIDI ports open (both
return 0) but **no byte crosses either way** -- a 0x11 and a 0x12 sent through winmm, two seconds each, produced zero
input bytes. So the two paths are measured separately and neither is inferred from the other:

    0  the request was answered and checked (identity, or a record)
    1  the unit answered 0x14 with status 1: no record (never a record of zeroes), or no device present
    2  the interface is present and WinUSB cannot open it (not bound to WinUSB): the measurement, not a crash
    3  the write failed      4  no reply before the timeout, and the raw bytes seen are saved
    5  the reply was rejected (checksum, length, wrong command)      6  the nonce is not this request's

`--raw FILE` writes the reply frame as hex (default `<save>.hex`), so a capture is the bytes the unit sent plus the
fields they mean; a timeout saves the bytes seen too, even when they are none. Nothing here writes to the unit.

(FASE 1/6 2026-12-26) TWO CARRIERS, ONE SET OF FRAMES -- and the driver switch is in the tree, not in a chat log.
Windows' MIDI layer is one carrier of the update channel (EP1 through wdmaud); WinUSB on the same EP1 pair is the
other. `--via auto` (the default) asks WinUSB and falls back to the MIDI port, so one command reads the record by
whichever path this PC has working, and the JSON's `source` says which one answered. The binding the WinUSB carrier
needs is a driver choice for one interface:

    python3 tools/fm1_winusb.py --bind --dry-run     # print the command, change nothing
    python3 tools/fm1_winusb.py --bind               # tools/winusb/fm1winusb.inf (needs administrator rights)
    python3 tools/fm1_winusb.py --unbind             # tools/winusb/rollback.ps1: usbaudio comes back

Both print the INF and the service the interface has before and after, and neither touches any other device. The
audio/MIDI endpoints are gone from Windows while WinUSB is bound, so the unit must be unplugged and replugged after
either command; the alternative to all of it is `--via midi` on a PC where the port opens.
"""
import argparse
import ctypes
import json
import os
import secrets
import struct
import subprocess
import sys
from datetime import datetime, timezone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm1_crash
import fm1_probe

TOOL = "tools/fm1_winusb.py"
# (FASE 3/6) THE TOOL IS WINDOWS-ONLY, AND --help IS NOT. `ctypes.WinDLL("setupapi")` at import time made the CLI test
# fail on the Linux runner with a traceback before argparse ever ran -- a red gate that said nothing about the unit. The
# DLLs load only on Windows; elsewhere the sizes the SetupAPI call sites name come from a shim and every request prints
# one sentence and exits 2, the same code as "the interface is not bound to WinUSB" (it is not: there is no WinUSB).
WINDOWS = sys.platform.startswith("win")
if WINDOWS:
    import ctypes.wintypes as wt
else:
    class _WinTypes:                                # only the sizes, never a loaded library
        DWORD = ctypes.c_uint32
        USHORT = ctypes.c_uint16
    wt = _WinTypes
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


setupapi = winusb = kernel32 = None
if WINDOWS:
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
        self.pipes = []                 # (FASE 2/6) what --list prints: id, type, packet, interval
        self._pipes()

    def _pipes(self):
        for alt in (0,):
            desc = USB_INTERFACE_DESCRIPTOR()
            if not winusb.WinUsb_QueryInterfaceSettings(self.w, alt, ctypes.byref(desc)):
                continue
            self.alt = alt
            self.n_ep = desc.bNumEndpoints
            for k in range(desc.bNumEndpoints):
                pi = WINUSB_PIPE_INFORMATION()
                if not winusb.WinUsb_QueryPipe(self.w, alt, k, ctypes.byref(pi)):
                    continue
                self.set_timeout(1000)
                self.pipes.append((pi.PipeId, pi.PipeType, pi.MaximumPacketSize, pi.Interval))
                if pi.PipeId & 0x80:
                    self.inn = pi.PipeId
                else:
                    self.out = pi.PipeId
        if self.out is None or self.inn is None:
            raise RuntimeError("no bulk pair on the interface (OUT %r IN %r)" % (self.out, self.inn))

    def set_timeout(self, ms):
        """the read/write timeout WinUSB applies to every pipe, in ms"""
        to = wt.DWORD(int(ms))
        for pid in (self.out, self.inn):
            if pid is not None:
                winusb.WinUsb_SetPipePolicy(self.w, pid, PIPE_TRANSFER_TIMEOUT, ctypes.sizeof(to),
                                            ctypes.byref(to))

    def send(self, pkt):
        n = wt.DWORD(0)
        ok = winusb.WinUsb_WritePipe(self.w, self.out, pkt, len(pkt), ctypes.byref(n), None)
        return bool(ok) and n.value == len(pkt)

    def read(self, timeout):
        """None: no bytes before the pipe timeout. b'': a zero-length packet (the device said nothing)."""
        self.set_timeout(max(1.0, timeout * 1000.0))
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


def exchange(usb, cmd, body, timeout):
    """one request on the bulk pair -> (raw reply frame, decoded body) or (raw_prefix, None).

    (FASE 2/6) THE RAW FRAME IS KEPT. A decoded body cannot be re-checked by anyone else, and this is the only path
    that reads the unit without Windows' MIDI layer. The caller writes `raw` next to the JSON, so a capture is the
    bytes the unit sent plus the fields they mean -- and a reply that fails its own checksum is still evidence.
    """
    usb.drain()
    if not usb.send(fm1_probe.frame(cmd, body)):
        return b"", None
    chunks = b""
    while b"\xF7" not in chunks:
        got = usb.read(timeout)
        if got is None:
            break
        chunks += got
    if b"\xF7" in chunks:
        chunks = chunks[:chunks.index(b"\xF7") + 1]
    if not chunks.startswith(b"\xF0"):
        return chunks, None
    try:
        rcmd, rbody = fm1_probe.decode(chunks)
    except fm1_probe.ProbeError as e:
        return chunks, {"error": str(e)}
    if rcmd != cmd:
        return chunks, {"error": "reply for 0x%02X, not 0x%02X" % (rcmd, cmd)}
    return chunks, rbody


INF = os.path.join(os.path.dirname(os.path.abspath(__file__)), "winusb", "fm1winusb.inf")
ROLLBACK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "winusb", "rollback.ps1")


def elevated():
    """is this shell administrator? pnputil needs it; nothing else here does."""
    try:
        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except Exception:
        return False


def driver_info():
    """(INF, service) the FM-1's MI_00 interface has today, read through PowerShell + PnP; no driver is loaded"""
    ps = ("Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like '*VID_1209&PID_0001&MI_00*' } |"
          " ForEach-Object { $i = $_.InstanceId;"
          " $f = (Get-PnpDeviceProperty -InstanceId $i -KeyName DEVPKEY_Device_DriverInfPath).Data;"
          " $s = (Get-PnpDeviceProperty -InstanceId $i -KeyName DEVPKEY_Device_Service).Data;"
          " \"$i|$f|$s\" }")
    try:
        r = subprocess.run(["powershell.exe", "-NoProfile", "-Command", ps], capture_output=True, text=True,
                           timeout=60)
    except (OSError, subprocess.SubprocessError):
        return []
    out = []
    for line in r.stdout.splitlines():
        parts = line.strip().split("|")
        if len(parts) == 3 and "VID_1209" in parts[0]:
            out.append((parts[0], parts[1], parts[2]))
    return out


def bind_cmd(inf):
    return ["pnputil", "/add-driver", inf, "/install"]


def driver_switch(a):
    """--bind / --unbind: print what it will run, and run it only when this shell is elevated and not --dry-run"""
    if a.unbind:
        cmd = ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ROLLBACK]
    else:
        if not os.path.exists(a.inf):
            print("the INF is not in the tree: %s" % a.inf)
            return 1
        cmd = bind_cmd(a.inf)
    print("command: " + " ".join(cmd))
    for inst, inf, svc in driver_info():
        print("  now: %s  INF %s  service %s" % (inst, inf, svc))
    if a.dry_run:
        print("dry run: nothing was run (it needs administrator rights and it changes this PC's driver choice)")
        return 0
    if not elevated():
        print("this needs administrator rights; run the command above in an elevated shell, or approve the")
        print("elevation this tool asks for, and unplug/replug the unit afterwards")
        return 2
    r = subprocess.run(cmd, capture_output=True, text=True)
    print((r.stdout or "").strip())
    if r.returncode:
        print((r.stderr or "").strip())
        return 3
    subprocess.run(["pnputil", "/scan-devices"], capture_output=True, text=True)
    print("after the scan (unplug and replug the unit if the service did not change):")
    for inst, inf, svc in driver_info():
        print("  %s  INF %s  service %s" % (inst, inf, svc))
    return 0


def midi_link():
    """the WinMM route: same frames, through the MIDI port Windows already registered"""
    import fm1_midi
    return fm1_midi.Link("Felucca")


def do_requests(link, route, a, path):
    """--list, --ident and --read-crash over whatever link answers: the frames and the checks do not change"""
    if a.list or not (a.read_crash or a.ident):
        if route == "winusb":
            print("WinUSB handle open, interface alt %d, %d endpoint(s)" % (link.alt, link.n_ep))
            for pid, ptype, packet, interval in link.pipes:
                print("  pipe 0x%02X: type %d, max packet %d, interval %d" % (pid, ptype, packet, interval))
            print("  bulk OUT 0x%02X, bulk IN 0x%02X, timeout %.0f ms" % (link.out, link.inn, a.timeout * 1000.0))
        else:
            print("MIDI port open through WinMM: the same EP1 pair, without WinUSB")
        return 0
    if a.ident:
        nonce = secrets.randbits(32)
        body = struct.pack("<BI", 1, nonce) + struct.pack("<H", fm1_probe.crc16(struct.pack("<BI", 1, nonce)))
        raw, rbody = exchange(link, 0x12, body, a.timeout)
        if a.raw:
            open(a.raw, "w").write(raw.hex() + "\n")
        if rbody is None:
            print("no reply to 0x12 on the %s route (%d bytes seen)" % (route, len(raw)))
            return 4
        if "error" in rbody:
            print("0x12 reply rejected: %s" % rbody["error"])
            return 5
        try:
            fields = fm1_probe.ident_fields(rbody)
        except fm1_probe.ProbeError as e:
            print("0x12 reply rejected: %s (raw in %s)" % (e, a.raw or "not saved"))
            return 5
        print("0x12 over %s: %s" % (route, json.dumps(fields, sort_keys=True)))
        return 0
    nonce = secrets.randbits(32)
    body = struct.pack("<BI", fm1_crash.PROTO, nonce)
    body += struct.pack("<H", fm1_probe.crc16(body))
    raw, rbody = exchange(link, fm1_crash.CMD_CRASH, body, a.timeout)
    rawf = a.raw or (a.save + ".hex")
    if raw:
        open(rawf, "w").write(raw.hex() + "\n")
    if rbody is None:
        # (FASE 2/6) A TIMEOUT IS NOT 'no-record'. They are different facts and the exit code says which.
        print("no reply to 0x14 on the %s route: %d bytes seen, saved to %s" % (route, len(raw), rawf))
        return 4
    if "error" in rbody:
        print("0x14 reply rejected: %s (raw in %s)" % (rbody["error"], rawf))
        return 5
    r = fm1_crash.decode(rbody)
    if r["nonce"] != nonce:
        print("nonce %08x, sent %08x (raw in %s)" % (r["nonce"], nonce, rawf))
        return 6
    meta = fm1_crash.papers(route, path)
    out = fm1_crash.as_json(r, meta)
    out["raw_hex"] = raw.hex()
    json.dump(out, open(a.save, "w"), indent=2)
    if r["status"] == 1 or r["record"] is None:
        print("0x14 over %s: status %s (not a record of zeroes), nonce %s, raw in %s"
              % (route, r["status_name"], out["nonce"], rawf))
        return 1
    print("0x14 over %s: status %s, nonce %s, crc %04x, %d bytes of record"
          % (route, r["status_name"], out["nonce"], r["crc"], fm1_crash.RECORD_SIZE))
    print("saved", a.save, "and", rawf)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--list", action="store_true", help="print the unit's USB interface path and whether WinUSB can open it")
    ap.add_argument("--ident", action="store_true", help="ask 0x12 (part, geometry, protocol) over the bulk endpoint")
    ap.add_argument("--read-crash", action="store_true", help="ask 0x14 over the bulk endpoint and save the record")
    ap.add_argument("--save", default="fm1_crash.json")
    ap.add_argument("--raw", default=None, help="write the reply frame as hex here (default: <save>.hex)")
    ap.add_argument("--timeout", type=float, default=1.5)
    ap.add_argument("--path", default=None,
                    help="the interface device path (default: the first USB interface for VID 1209 / PID 0001)")
    # (FASE 1/6 2026-12-26) THE ALTERNATIVE ROUTE, IN THE TOOL AND NOT IN A DOCUMENT. Windows' MIDI layer is one
    # carrier of the update channel; WinUSB on the same EP1 pair is another. `--via auto` asks WinUSB first and falls
    # back to the MIDI port, so one command reads the record by whichever path this PC has working, and the JSON says
    # which one answered.
    ap.add_argument("--via", choices=("auto", "winusb", "midi"), default="auto",
                    help="carrier for 0x12/0x14: auto = WinUSB, then the MIDI port (default auto)")
    ap.add_argument("--bind", action="store_true",
                    help="bind the MI_00 interface to WinUSB with tools/winusb/fm1winusb.inf (needs administrator)")
    ap.add_argument("--unbind", action="store_true", help="undo --bind (tools/winusb/rollback.ps1, needs administrator)")
    ap.add_argument("--inf", default=INF, help="the INF --bind installs (default tools/winusb/fm1winusb.inf)")
    ap.add_argument("--dry-run", action="store_true", help="with --bind/--unbind: print the command and change nothing")
    a = ap.parse_args()
    if a.bind or a.unbind:
        if not WINDOWS:
            print("binding a driver is a Windows operation; this host is not Windows")
            return 2
        return driver_switch(a)
    if not WINDOWS:
        print("this tool reads the unit through WinUSB (winusb.dll), which only Windows has: "
              "on this host the interface is not bound to WinUSB")
        return 2
    # (FASE 1/6 2026-12-26) TWO CARRIERS, ONE SET OF FRAMES. WinUSB is asked first when it is available; the MIDI port
    # Windows already registered is the second, because a PC where usbaudio created the stream needs no binding at all.
    route = a.via
    if route in ("auto", "winusb"):
        ps = [a.path] if a.path else paths()
        if not ps:
            print("no USB device interface for VID 1209 / PID 0001 is present: the WinUSB carrier has nothing to open")
            if route == "winusb":
                return 1
        else:
            print("device interface: %s" % ps[0])
            try:
                usb = Usb(ps[0])
            except RuntimeError as e:
                print("%s" % e)
                print("this is the measurement, not a crash: with usbaudio bound the interface cannot be opened by WinUSB")
                if route == "winusb":
                    return 2
            else:
                try:
                    return do_requests(usb, "winusb", a, ps[0])
                finally:
                    usb.close()
    if route == "winusb":
        return 2
    try:
        link = midi_link()
    except SystemExit as e:                          # fm1_midi.Link raises with BOTH open codes, not a traceback
        print("%s" % e)
        print("the MIDI route is blocked on this PC; --bind gives the same EP1 pair to WinUSB instead")
        return 2
    except Exception as e:                           # no WinMM at all (not Windows)
        print("the MIDI route is not available here: %s" % e)
        return 2
    try:
        return do_requests(link, "midi", a, "Felucca")
    finally:
        link.close()


if __name__ == "__main__":
    sys.exit(main())
