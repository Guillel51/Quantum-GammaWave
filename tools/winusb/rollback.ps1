# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
#
# (FASE 1/6 2026-12-26) UNDO tools/winusb/fm1winusb.inf: give the FM-1's MI_00 interface back to usbaudio.
#
# What it does, in order: prints the INF and the service bound to the interface today, removes ONLY the driver package
# this repository's INF added (if it is the one bound), asks Windows to rescan, and prints the result so the reader can
# see whether usbaudio came back. It does not touch any other device, any other audio endpoint, or the unit itself.
#
#   elevated:  powershell -NoProfile -ExecutionPolicy Bypass -File tools\winusb\rollback.ps1
#
# Nothing here writes to the FM-1: the binding is a choice of the host's driver, and unplugging the unit is enough to
# make the next plug-in go through Windows' own INF again.

$ErrorActionPreference = 'Stop'
$match = '*VID_1209&PID_0001&MI_00*'

if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host 'this needs administrator rights for pnputil; nothing was changed'
    exit 2
}

$dev = Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like $match }
if (-not $dev) {
    Write-Host 'no FM-1 interface (VID_1209&PID_0001&MI_00) is present: nothing to undo'
} else {
    foreach ($d in $dev) {
        $inf = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_DriverInfPath -ErrorAction SilentlyContinue).Data
        $svc = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_Service -ErrorAction SilentlyContinue).Data
        "{0}`n  INF {1}`n  service {2}" -f $d.InstanceId, $inf, $svc
        if ($inf -and $inf -notlike 'usbaudio.inf' -and $inf -ne 'winusb.inf') {
            Write-Host "removing driver package $inf"
            pnputil /delete-driver $inf /uninstall /force
        } else {
            Write-Host "the interface is on $inf, which this repository did not add: leaving it alone"
        }
    }
}

pnputil /scan-devices | Out-Null
Write-Host 'after the rescan:'
Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like '*VID_1209*' } |
    ForEach-Object {
        $s = (Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName DEVPKEY_Device_Service -ErrorAction SilentlyContinue).Data
        "{0} -> {1}" -f $_.InstanceId, $s
    }
