# Post-stall recovery process and driver baseline - 2026-12-04

Status: **Confirmed post-recovery evidence; root cause unresolved**

## Context

This follows the active whole-audio stall captured in:

`docs/evidence/2026-12-04-live-stall-asio-callbacks-continue.md`.

During that stall, the Yamaha/InlineEQ callback loop continued advancing while
YouTube, Voicemeeter meters and Windows audio meters were frozen. After the
capture, the owner enabled the UR22mkII Windows audio endpoint in Windows audio
settings and playback recovered.

## Process identity before and after recovery

The process IDs recorded during the active stall were:

```text
audiodg.exe         PID 5688
voicemeeter8x64.exe PID 6208
```

After recovery, the same processes remained:

```text
CURRENT_AUDIODG_PIDS=5688
AUDIODG_RESTART_SINCE_STALL=NO

CURRENT_VOICEMEETER_PIDS=6208
VOICEMEETER_RESTART_SINCE_STALL=NO
```

Start times after recovery:

```text
audiodg.exe         2026-12-04 17:28:27 local
voicemeeter8x64.exe 2026-12-04 17:30:37 local
```

### Confirmed

Recovery after enabling the UR22mkII Windows endpoint did not require a restart
of either `audiodg.exe` or `voicemeeter8x64.exe`.

This makes a crash/restart explanation for the recovery unlikely. The recovery
is more consistent with an endpoint-state, device-enumeration, client-stream or
internal engine reconfiguration occurring inside still-running processes.

## Installed Voicemeeter identity

```text
Executable:
C:\Program Files (x86)\VB\Voicemeeter\voicemeeter8x64.exe

FileVersion=3.1.2.2
ProductVersion=3.1.2.2
CompanyName=VB-AUDIO Software
```

Installed signed virtual-audio driver:

```text
DeviceName=VB-Audio Voicemeeter VAIO
Manufacturer=VB-Audio Software
DriverVersion=3.4.1.7
DriverDate=2025-11-27
InfName=oem108.inf
DeviceID=ROOT\MEDIA\0000
```

The PnP media list showed one Voicemeeter parent media device:

```text
OK  MEDIA  VB-Audio Voicemeeter VAIO  ROOT\MEDIA\0000
```

The corresponding MMDevice/PnP endpoint children included:

```text
Voicemeeter Input
Voicemeeter AUX Input
Voicemeeter VAIO3 Input
Voicemeeter Out B1
Voicemeeter Out B2
Voicemeeter Out B3
```

All six listed Voicemeeter endpoints reported `Status=OK` after recovery.

### Confirmed

The machine is using the current single-parent Voicemeeter VAIO driver model,
not three independent legacy VAIO kernel driver packages.

## Yamaha/Windows endpoint identity

Installed signed Yamaha/Steinberg device:

```text
DeviceName=Yamaha Steinberg USB Audio
DriverVersion=2.1.12.0
DriverDate=2026-09-02
InfName=oem73.inf
DeviceID=USB\VID_0499&PID_170F\6&A802782&2&1
```

Media parent:

```text
OK  MEDIA  Steinberg UR22mkII
```

The endpoint list after recovery contained one UR22mkII endpoint with
`Status=OK` and several additional UR22mkII endpoint instances reported by
`Get-PnpDevice` as `Status=Unknown`.

### Unknown

`Get-PnpDevice`'s generic PnP status is not sufficient evidence to classify
those endpoint instances as MMDevice ACTIVE/DISABLED/NOTPRESENT/UNPLUGGED.
Direct MMDevice API state enumeration is required before assigning meaning to
the `Unknown` entries.

## Windows identity

```text
Microsoft Windows 11 Pro
Version=10.0.26300
BuildNumber=26300
64-bit
```

## Current fault boundary

### Confirmed

The following all survived the recovery event without process replacement:

- `audiodg.exe`;
- `voicemeeter8x64.exe`;
- the validated InlineEQ/Yamaha ASIO path had already been shown to remain
  callback-active during the fault.

### Strongly supported

The best current fault boundary is the Windows endpoint/client ->
Voicemeeter VAIO/internal-engine side, including endpoint state changes,
shared-mode stream invalidation/reinitialization, or a Voicemeeter internal
routing/driver interaction.

### Unknown

InlineEQ remains possible as an indirect trigger, but the available evidence
does not show the proxy callback loop stalling or the recovery requiring a
proxy/Yamaha restart.

## Next bounded evidence

Establish a direct MMDevice baseline while healthy, including:

- default render endpoint IDs for Console, Multimedia and Communications roles;
- every Voicemeeter and UR22mkII endpoint's IMMDevice state;
- friendly name, data-flow direction and endpoint ID;
- a timestamped snapshot that can be repeated unchanged during the next stall.

On the next recurrence, run the exact same read-only capture before enabling,
disabling, selecting or otherwise touching any endpoint.

PowerShell 5.1 user-facing interactive snippets must not rely on a separately
pasted `else` clause. Prefer independent checks or a committed script so
copy/paste boundaries cannot alter control flow.
