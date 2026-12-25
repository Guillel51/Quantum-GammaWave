/* SPDX-License-Identifier: GPL-3.0-only
 * (FASE 1/3 2026-12-26) THE DESCRIPTORS THE UNIT ACTUALLY SENDS, READ FROM THE HUB WITH SETUPAPI.
 *
 * Asking SetupAPI who the parent hub is and then IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION gives the raw
 * configuration descriptor the device answered with -- no filter driver, no vendor tool, nothing downloaded.
 * `tests/usb_desc_dump.py` parses it against the length rules the USB MIDI 1.0 spec sets and compares it with the
 * block `firmware/src/usb.c` compiles.
 *
 *   clang -O1 -o usb_desc_dump.exe tests/usb_desc_dump.c -lsetupapi -lcfgmgr32
 *   usb_desc_dump.exe 1209 0001  > config.bin
 *
 * stdout is the raw descriptor as hex, one byte per line value in hex; the VID/PID it looked for goes to stderr.
 */
#include <windows.h>
#include <setupapi.h>
#include <usbiodef.h>
#include <usbioctl.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s VVVV PPPP > cfg.hex\n", argv[0]);
        return 2;
    }
    unsigned vid = (unsigned)strtoul(argv[1], 0, 16), pid = (unsigned)strtoul(argv[2], 0, 16);
    HDEVINFO devs = SetupDiGetClassDevsA(&GUID_DEVINTERFACE_USB_HUB, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devs == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "no hubs\n");
        return 1;
    }
    int found = 0;
    for (DWORD i = 0; !found; i++) {
        SP_DEVICE_INTERFACE_DATA ifd = {sizeof ifd};
        if (!SetupDiEnumDeviceInterfaces(devs, 0, &GUID_DEVINTERFACE_USB_HUB, i, &ifd))
            break;
        DWORD need = 0;
        SetupDiGetDeviceInterfaceDetailA(devs, &ifd, 0, 0, &need, 0);
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A det = malloc(need);
        det->cbSize = sizeof *det;
        if (!SetupDiGetDeviceInterfaceDetailA(devs, &ifd, det, need, 0, 0)) {
            free(det);
            continue;
        }
        HANDLE hub = CreateFileA(det->DevicePath, GENERIC_WRITE, FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
        free(det);
        if (hub == INVALID_HANDLE_VALUE)
            continue;
        USB_NODE_INFORMATION ni;
        DWORD got = 0;
        if (DeviceIoControl(hub, IOCTL_USB_GET_NODE_INFORMATION, &ni, sizeof ni, &ni, sizeof ni, &got, 0)) {
            for (ULONG port = 1; port <= ni.u.HubInformation.HubDescriptor.bNumberOfPorts; port++) {
                USB_NODE_CONNECTION_INFORMATION_EX ci;
                memset(&ci, 0, sizeof ci);
                ci.ConnectionIndex = port;
                if (!DeviceIoControl(hub, IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX, &ci, sizeof ci, &ci,
                                     sizeof ci, &got, 0))
                    continue;
                if (ci.ConnectionStatus != DeviceConnected || !ci.DeviceIsHub)
                    ;
                if (ci.ConnectionStatus != DeviceConnected)
                    continue;
                if (ci.DeviceDescriptor.idVendor != vid || ci.DeviceDescriptor.idProduct != pid)
                    continue;
                /* (FASE 2/3 2026-12-26) THE DEVICE DESCRIPTOR TOO: bcdDevice names the layout the unit runs
                 * (0x10 x (UAC + 48 kHz) + 1 + 2 x layout, firmware/src/usb.c BCD_LO), and bcdUSB says whether the
                 * console is presented. These are [UNIT] facts read without a driver. */
                fprintf(stderr, "device: bcdUSB %04X class %02X/%02X/%02X bcdDevice %04X maxpkt0 %u\n",
                        ci.DeviceDescriptor.bcdUSB, ci.DeviceDescriptor.bDeviceClass,
                        ci.DeviceDescriptor.bDeviceSubClass, ci.DeviceDescriptor.bDeviceProtocol,
                        ci.DeviceDescriptor.bcdDevice, ci.DeviceDescriptor.bMaxPacketSize0);
                /* the configuration: one byte count first, then the descriptor */
                USB_DESCRIPTOR_REQUEST *req;
                ULONG sz = sizeof(USB_DESCRIPTOR_REQUEST) + sizeof(USB_CONFIGURATION_DESCRIPTOR);
                req = calloc(1, sz);
                req->ConnectionIndex = port;
                req->SetupPacket.wValue = (USB_CONFIGURATION_DESCRIPTOR_TYPE << 8);
                req->SetupPacket.wLength = sizeof(USB_CONFIGURATION_DESCRIPTOR);
                if (!DeviceIoControl(hub, IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION, req, sz, req, sz, &got, 0)) {
                    fprintf(stderr, "config head failed on port %lu\n", port);
                    free(req);
                    continue;
                }
                USB_CONFIGURATION_DESCRIPTOR *cd = (USB_CONFIGURATION_DESCRIPTOR *)&req->Data;
                ULONG full = cd->wTotalLength;
                free(req);
                sz = sizeof(USB_DESCRIPTOR_REQUEST) + full;
                req = calloc(1, sz);
                req->ConnectionIndex = port;
                req->SetupPacket.wValue = (USB_CONFIGURATION_DESCRIPTOR_TYPE << 8);
                req->SetupPacket.wLength = (USHORT)full;
                if (!DeviceIoControl(hub, IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION, req, sz, req, sz, &got, 0)) {
                    fprintf(stderr, "config failed on port %lu\n", port);
                    free(req);
                    continue;
                }
                fprintf(stderr, "port %lu: %lu bytes of configuration\n", port, full);
                unsigned char *b = (unsigned char *)&req->Data;
                for (ULONG k = 0; k < full; k++)
                    printf("%02X\n", b[k]);
                found = 1;
                free(req);
                break;
            }
        }
        CloseHandle(hub);
    }
    SetupDiDestroyDeviceInfoList(devs);
    if (!found) {
        fprintf(stderr, "VID %04X PID %04X not found on any hub port\n", vid, pid);
        return 1;
    }
    return 0;
}
