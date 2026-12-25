/* SPDX-License-Identifier: GPL-3.0-only
 * (FASE 2/3 2026-12-26) HOW MANY PIN INSTANCES THE DRIVER SAYS IT HAS.
 *
 * `midiInOpen`/`midiOutOpen` on the FM-1 answer MMSYSERR_NOMEM while the GS Wavetable opens. SetupAPI shows the unit
 * IS registered as a kernel-streaming capture and render filter, so the failure is not "no filter": it is the driver
 * refusing, or failing, to create a PIN instance. KSPROPERTY_PIN_CINSTANCES is the driver's own answer to "how many
 * instances can this pin create": 0 possible means the filter exists and has nothing to open, and that is the
 * difference between a parse problem and an allocation problem.
 *
 * Read-only: it opens the filter, asks one property per pin, closes. Nothing is set, started or written.
 *
 *   clang -O1 -o ks_pins.exe tests/ks_pins.c -lsetupapi -luuid
 *   ks_pins.exe 1209 0001
 */
#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const GUID CAP = {0x65E8773D, 0x8F56, 0x11D0, {0xA3, 0xB9, 0x00, 0xA0, 0xC9, 0x22, 0x31, 0x96}};
static const GUID REN = {0x65E8773E, 0x8F56, 0x11D0, {0xA3, 0xB9, 0x00, 0xA0, 0xC9, 0x22, 0x31, 0x96}};
/* KSPROPSETID_Pin {9b00f101-1567-11d1-b3f1-00aa0039672d}, KSPROPERTY_PIN_CINSTANCES = 0 */
static const GUID PINSET = {0x9B00F101, 0x1567, 0x11D1, {0xB3, 0xF1, 0x00, 0xAA, 0x00, 0x39, 0x67, 0x2D}};

/* MinGW has no ks.h: FILE_DEVICE_KS and the property IOCTL are defined here, as ks.h does.
 * IOCTL_KS_PROPERTY is METHOD_NEITHER, so the addresses are handed to the driver as they are. */
#ifndef FILE_DEVICE_KS
#define FILE_DEVICE_KS 0x00000027
#endif
#define IOCTL_KS_PROPERTY CTL_CODE(FILE_DEVICE_KS, 0x000, METHOD_NEITHER, FILE_ANY_ACCESS)

#define KSPROPERTY_TYPE_GET 0x00000001UL

typedef struct { GUID set; ULONG id; ULONG flags; } KSID;
typedef struct { ULONG PossibleCount; ULONG CurrentCount; } KSPIN_CINSTANCES;

static void probe(const GUID *g, const char *nm, const char *vid, const char *pid)
{
    HDEVINFO d = SetupDiGetClassDevsA(g, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (d == INVALID_HANDLE_VALUE) {
        printf("%s: none\n", nm);
        return;
    }
    for (DWORD i = 0;; i++) {
        SP_DEVICE_INTERFACE_DATA id = {sizeof id};
        DWORD need = 0;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A det;
        char lower[512];
        if (!SetupDiEnumDeviceInterfaces(d, 0, g, i, &id))
            break;
        SetupDiGetDeviceInterfaceDetailA(d, &id, 0, 0, &need, 0);
        det = malloc(need);
        det->cbSize = sizeof *det;
        if (!SetupDiGetDeviceInterfaceDetailA(d, &id, det, need, 0, 0)) {
            free(det);
            continue;
        }
        strncpy(lower, det->DevicePath, sizeof lower - 1);
        lower[sizeof lower - 1] = 0;
        for (char *c = lower; *c; c++)
            if (*c >= 'A' && *c <= 'Z')
                *c = (char)(*c - 'A' + 'a');
        if (!strstr(lower, vid) || !strstr(lower, pid)) {
            free(det);
            continue;
        }
        {
            HANDLE h = CreateFileA(det->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   0, OPEN_EXISTING, 0, 0);
            DWORD err = GetLastError();
            printf("%s: %s\n  open -> %s (err %lu)\n", nm, det->DevicePath, h == INVALID_HANDLE_VALUE ? "failed" : "ok",
                   h == INVALID_HANDLE_VALUE ? err : 0);
            if (h != INVALID_HANDLE_VALUE) {
                for (ULONG pin = 0; pin < 4; pin++) {
                    KSID prop;
                    KSPIN_CINSTANCES ci;
                    DWORD ret = 0;
                    prop.set = PINSET;
                    prop.id = 0;                      /* KSPROPERTY_PIN_CINSTANCES */
                    prop.flags = KSPROPERTY_TYPE_GET | (pin << 16);   /* get, for this pin */
                    memset(&ci, 0, sizeof ci);
                    if (DeviceIoControl(h, IOCTL_KS_PROPERTY, &prop, sizeof prop, &ci, sizeof ci, &ret, 0))
                        printf("  pin %lu: possible %lu, current %lu\n", pin, ci.PossibleCount, ci.CurrentCount);
                    else
                        printf("  pin %lu: KSPROPERTY_PIN_CINSTANCES -> err %lu\n", pin, GetLastError());
                }
                CloseHandle(h);
            }
        }
        free(det);
    }
    SetupDiDestroyDeviceInfoList(d);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s VVVV PPPP\n", argv[0]);
        return 2;
    }
    probe(&CAP, "capture", argv[1], argv[2]);
    probe(&REN, "render", argv[1], argv[2]);
    return 0;
}
