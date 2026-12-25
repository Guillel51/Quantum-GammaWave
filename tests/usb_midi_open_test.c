/* SPDX-License-Identifier: GPL-3.0-only
 * (FASE 1/3 2026-12-26) A NATIVE OPENER, TO SEPARATE THE PYTHON LAYER FROM THE DRIVER.
 *
 * `fm1_midi.py` declared no argtypes for winmm: on x64 a Python int argument is passed as a 32-bit int, and the
 * callback goes to midiInOpen as a truncated pointer. Before blaming the unit, this does the same five opens in C,
 * where the prototype is the SDK's own, and prints the exact MMRESULT of each. Same machine, same port names.
 *
 *   clang -O1 -o usb_midi_open_test.exe tests/usb_midi_open_test.c -lwinmm
 */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>

static const char *err(MMRESULT r)
{
    switch (r) {
    case MMSYSERR_NOERROR: return "NOERROR";
    case MMSYSERR_ERROR: return "ERROR";
    case MMSYSERR_BADDEVICEID: return "BADDEVICEID";
    case MMSYSERR_NOTENABLED: return "NOTENABLED";
    case MMSYSERR_ALLOCATED: return "ALLOCATED";
    case MMSYSERR_INVALHANDLE: return "INVALHANDLE";
    case MMSYSERR_NODRIVER: return "NODRIVER";
    case MMSYSERR_NOMEM: return "NOMEM";
    case MMSYSERR_NOTSUPPORTED: return "NOTSUPPORTED";
    case MMSYSERR_BADERRNUM: return "BADERRNUM";
    case MMSYSERR_INVALFLAG: return "INVALFLAG";
    case MMSYSERR_INVALPARAM: return "INVALPARAM";
    case MMSYSERR_HANDLEBUSY: return "HANDLEBUSY";
    case MMSYSERR_INVALIDALIAS: return "INVALIDALIAS";
    case MMSYSERR_BADDB: return "BADDB";
    case MMSYSERR_KEYNOTFOUND: return "KEYNOTFOUND";
    case MMSYSERR_READERROR: return "READERROR";
    case MMSYSERR_WRITEERROR: return "WRITEERROR";
    case MMSYSERR_DELETEERROR: return "DELETEERROR";
    case MMSYSERR_VALNOTFOUND: return "VALNOTFOUND";
    case MMSYSERR_NODRIVERCB: return "NODRIVERCB";
    default: return "?";
    }
}

static void in_proc(HMIDIIN h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2)
{
    (void)h; (void)msg; (void)inst; (void)p1; (void)p2;
}

int main(void)
{
    UINT ni = midiInGetNumDevs(), no = midiOutGetNumDevs(), i;
    wchar_t name[64];
    printf("in devs %u, out devs %u\n", ni, no);
    for (i = 0; i < ni; i++) {
        MIDIINCAPSW c;
        if (midiInGetDevCapsW(i, &c, sizeof c) == MMSYSERR_NOERROR)
            printf("  in[%u] %ls\n", i, c.szPname);
    }
    for (i = 0; i < no; i++) {
        MIDIOUTCAPSW c;
        if (midiOutGetDevCapsW(i, &c, sizeof c) == MMSYSERR_NOERROR)
            printf("  out[%u] %ls\n", i, c.szPname);
    }
    (void)name;
    HMIDIIN hin = NULL;
    HMIDIOUT hout = NULL;
    MMRESULT r;
    r = midiInOpen(&hin, 0, 0, 0, CALLBACK_NULL);
    printf("midiInOpen  idx0 CALLBACK_NULL     -> %u %s\n", (unsigned)r, err(r));
    if (r == MMSYSERR_NOERROR) midiInClose(hin);
    r = midiInOpen(&hin, 0, (DWORD_PTR)in_proc, 0, CALLBACK_FUNCTION);
    printf("midiInOpen  idx0 CALLBACK_FUNCTION -> %u %s\n", (unsigned)r, err(r));
    if (r == MMSYSERR_NOERROR) {
        r = midiInStart(hin);
        printf("midiInStart                        -> %u %s\n", (unsigned)r, err(r));
        midiInStop(hin);
        midiInClose(hin);
    }
    r = midiInOpen(&hin, MIDI_MAPPER, 0, 0, CALLBACK_NULL);
    printf("midiInOpen  MIDI_MAPPER            -> %u %s\n", (unsigned)r, err(r));
    if (r == MMSYSERR_NOERROR) midiInClose(hin);
    r = midiOutOpen(&hout, 0, 0, 0, CALLBACK_NULL);
    printf("midiOutOpen idx0 CALLBACK_NULL     -> %u %s\n", (unsigned)r, err(r));
    if (r == MMSYSERR_NOERROR) midiOutClose(hout);
    r = midiOutOpen(&hout, MIDI_MAPPER, 0, 0, CALLBACK_NULL);
    printf("midiOutOpen MIDI_MAPPER            -> %u %s\n", (unsigned)r, err(r));
    if (r == MMSYSERR_NOERROR) midiOutClose(hout);
    return 0;
}
