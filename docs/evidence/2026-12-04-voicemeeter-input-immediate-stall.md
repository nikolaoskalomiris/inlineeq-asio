# Windows playback-endpoint immediate stall reproduction - 2026-12-04

Status: **Strong target evidence; root cause unresolved**

## Reproduction

The owner performed two consecutive captures without restarting Windows,
`audiodg.exe`, or Voicemeeter Potato.

Run 1:

- Windows playback endpoint selected: Steinberg UR22mkII;
- YouTube/audio path was healthy;
- `audiodg.exe` PID 5688;
- `voicemeeter8x64.exe` PID 6208.

Run 2:

- Windows playback endpoint selected: `Voicemeeter Input (VB-Audio Voicemeeter VAIO)`;
- YouTube immediately stopped progressing and remained loading;
- the Voicemeeter Input path was stalled;
- `audiodg.exe` remained PID 5688;
- `voicemeeter8x64.exe` remained PID 6208.

Across both runs, Windows audio services remained Running, the same
Voicemeeter/Yamaha signed driver identities were present, and the same PnP
media/endpoint inventory was reported.

## Confirmed

The failure can be reproduced by selecting the Windows render endpoint
`Voicemeeter Input` while the direct Windows UR22mkII render endpoint is
playable, without process replacement of either `audiodg.exe` or Potato.

This reproduction is distinct from changing Potato A1 after a stall. It changes
the Windows application render path feeding Voicemeeter VAIO.

## Strongly supported

The immediate trigger boundary is now the Windows render-client ->
Voicemeeter VAIO render-endpoint path or its interaction with the running
Voicemeeter engine.

The fact that A1 remains a separate downstream choice means this evidence does
not by itself distinguish a pure VAIO/Voicemeeter defect from an indirect
interaction between the VAIO input side and the currently selected A1 backend.

## Required causal A/B

A useful InlineEQ involvement test must start from a healthy Windows render
state and compare the same `Voicemeeter Input` endpoint under two A1
configurations:

A:
```text
Windows app -> Voicemeeter Input
Potato A1 -> InlineEQ -> Yamaha
```

B:
```text
Windows app -> Voicemeeter Input
Potato A1 -> Yamaha directly
```

The A1 choice must be changed while the system is healthy, before selecting
`Voicemeeter Input`. Changing A1 after the stall is already active is not a
valid recovery test because prior owner evidence shows it does not recover the
fault.

## Capture-tool correction

The first committed direct-MMDevice capture script failed before MMDevice state
enumeration with `E_NOINTERFACE`.

Cause: the script used an incorrect `IMMDeviceCollection` IID:

```text
incorrect:
{0BD7A1BE-7A1A-44DB-8397-C0A9BF04B12A}

correct:
{0BD7A1BE-7A1A-44DB-8397-CC5392387B5E}
```

The script has been corrected. The two failed runs remain valid for the
evidence printed before the MMDevice capture point, but they contain no valid
IMMDevice state/default-role result and must not be used for that purpose.


## Direct-MMDevice capture second failure and correction

Two consecutive stalled-state captures reached the corrected
`IMMDeviceCollection` interface but aborted while enumerating endpoint state
with:

```text
0xE000020B
```

Microsoft documents the corresponding SetupAPI error as
`SPAPI_E_NO_SUCH_DEVINST`: the device instance does not exist in the hardware
tree. This is consistent with at least one stale/unresolvable endpoint record,
but the failed capture did not identify which endpoint operation returned it.

The probe has therefore been changed again:

- embedded type version advanced to `InlineEqAudioV3`;
- endpoint enumeration no longer throws on an individual endpoint failure;
- per-endpoint failures are retained in a `CaptureError` field;
- the script continues to default-endpoint reporting, InlineEQ runtime status
  and recent System audio/PnP events;
- no PowerShell `else` clause is used.

The two failed runs remain useful only for the process/service/driver/PnP output
printed before direct MMDevice enumeration.


## Successful stalled-versus-healthy MMDevice comparison

The hardened V3 capture completed successfully in both states.

### Stalled: Windows default render = Voicemeeter Input

```text
Voicemeeter Input
  State=ACTIVE
  DefaultConsole=True
  DefaultMultimedia=True
  DefaultCommunications=False
  endpoint={0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}

Line (Steinberg UR22mkII)
  State=ACTIVE
  DefaultConsole=False
  DefaultMultimedia=False
  DefaultCommunications=True
  endpoint={0.0.0.00000000}.{a201b490-a69c-4994-9e9a-2943757b7e56}
```

At the same time the validated InlineEQ/Yamaha stream remained:

```text
streamActive=1
sampleRate=96000
bufferSize=64
callbackCount=1081009
callbackMaximumUs=472.000
callbackDeadlineMisses=0
```

### Healthy: Windows default render = Steinberg UR22mkII

```text
Line (Steinberg UR22mkII)
  State=ACTIVE
  DefaultConsole=True
  DefaultMultimedia=True
  DefaultCommunications=True
  endpoint={0.0.0.00000000}.{a201b490-a69c-4994-9e9a-2943757b7e56}

Voicemeeter Input
  State=ACTIVE
  DefaultConsole=False
  DefaultMultimedia=False
  DefaultCommunications=False
  endpoint={0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}
```

The same `audiodg.exe` PID 5688 and `voicemeeter8x64.exe` PID 6208 remained
alive. The same driver/PnP identities remained present. The validated
InlineEQ/Yamaha stream remained active:

```text
streamActive=1
sampleRate=96000
bufferSize=64
callbackCount=1132475
callbackMaximumUs=472.000
callbackDeadlineMisses=0
```

No matching recent System audio/PnP event was emitted by the capture filter in
either state.

### Confirmed

`Voicemeeter Input` does **not** transition to MMDevice DISABLED,
NOTPRESENT or UNPLUGGED when the user-visible stall occurs. It remains
`ACTIVE`.

The direct Steinberg render endpoint also remains `ACTIVE` in the stalled
state.

The reproducible state difference is default-role routing:

- stalled: `Voicemeeter Input` owns Console + Multimedia default roles;
- healthy: Steinberg owns Console + Multimedia + Communications roles.

The endpoint IDs themselves do not change between the two captures.

The Yamaha/InlineEQ ASIO stream remains alive and deadline-clean across both
states.

### Stale endpoint records

Both captures reported `MMDEVICE_CAPTURE_ERROR_COUNT=26`. The failures were
on endpoint records already classified `NOTPRESENT`, with friendly-name
lookup returning `0xE000020B`. The same count and pattern occurred in both
stalled and healthy states.

Therefore these stale endpoint records are not a discriminator for this
particular stall/recovery pair.

### Current fault boundary

The evidence now places the immediate failure at, or after, application
activation/rendering of the active `Voicemeeter Input` MMDevice endpoint.
The endpoint exists and is ACTIVE, but selecting it as the Windows
Console/Multimedia default immediately reproduces the browser/audio stall.

This does not yet prove whether the failure is intrinsic to the Voicemeeter VAIO
render endpoint or depends on its interaction with the currently running A1
backend.

## Next causal gate

Perform the trigger while InlineEQ is absent from A1:

1. recover to the working Steinberg Windows render endpoint;
2. while healthy, configure Potato A1 directly to Yamaha Steinberg USB ASIO;
3. verify InlineEQ is not loaded in Potato;
4. select Windows render default back to `Voicemeeter Input`;
5. observe whether the immediate stall reproduces;
6. capture the resulting state without changing A1 after onset.

If the same immediate stall occurs with A1 direct Yamaha and no InlineEQ module
loaded, InlineEQ is not required for this failure mode.


## Direct-Yamaha A1 trigger reproduced with InlineEQ stream unallocated

The owner recovered to the direct Steinberg Windows render endpoint, changed
Potato A1 to Yamaha Steinberg USB ASIO directly, then captured before
re-triggering the Windows `Voicemeeter Input` endpoint.

Before trigger:

```text
Windows default render: Steinberg UR22mkII
Potato process: PID 6208
audiodg.exe: PID 5688
INLINEEQ_MODULE_COUNT=1
INLINEEQ_STATUS_EXIT_CODE=5
Runtime status is unavailable. Is the InlineEQ ASIO stream allocated?
```

The resident module was the validated v0.12
`InlineEqAsioProxy.dll`, but its runtime-status server was absent.

The owner then selected Windows `Voicemeeter Input` while keeping A1 direct
to Yamaha. The same immediate stall reproduced. Post-trigger capture again
reported:

```text
Windows default Console/Multimedia: Voicemeeter Input
Potato A1: direct Yamaha
INLINEEQ_MODULE_COUNT=1
INLINEEQ_STATUS_EXIT_CODE=5
Runtime status is unavailable. Is the InlineEQ ASIO stream allocated?
```

The same `audiodg.exe` and Potato PIDs remained alive.

### Source interpretation

In v0.12, `disposeBuffers()` stops live-preset control, stops the runtime
status server, clears host callback pointers and EQ state, marks
`streamActive=false`, and clears `g_activeProxy`. Therefore the absent
runtime-status server is consistent with the InlineEQ ASIO stream no longer
being allocated even though Windows has not unloaded the DLL from Potato.

### Strongly supported

The active InlineEQ audio stream is **not required** for this failure mode.
The same immediate `Voicemeeter Input` stall occurs with Potato A1 routed
directly to Yamaha and with the InlineEQ runtime stream unallocated.

### Remaining caveat

The InlineEQ DLL remains resident in the Potato process, so this is not yet a
strict proof that no loaded InlineEQ code can contribute indirectly.

The final clean exclusion test is:

1. keep A1 configured directly to Yamaha;
2. close Potato normally;
3. restart Potato;
4. verify `INLINEEQ_MODULE_COUNT=0`;
5. with Windows direct Steinberg output healthy, select
   `Voicemeeter Input`;
6. observe whether the immediate stall reproduces.

If it does, InlineEQ can be excluded from this failure mode to a very strong
practical standard.


## Fresh-process final InlineEQ exclusion

The owner restarted Potato while A1 remained configured directly to Yamaha.
The new Potato process was PID 14964 and had never loaded InlineEQ:

```text
INLINEEQ_MODULE_COUNT=0
INLINEEQ_MODULE_CAPTURE_ERROR_COUNT=0
```

The Windows default render endpoint at baseline was the working Steinberg
UR22mkII endpoint. The InlineEQ runtime-status client returned exit code 5,
consistent with no InlineEQ stream being allocated.

The owner then changed only the Windows playback endpoint back to
`Voicemeeter Input`. The same immediate stall reproduced.

### Confirmed for this failure mode

The stall reproduces in a fresh Potato process with:

- A1 routed directly to Yamaha Steinberg USB ASIO;
- no InlineEQ module loaded in Potato;
- no InlineEQ runtime stream allocated.

Therefore InlineEQ is not required for this failure mode and can be excluded
from the causal path to a strong practical standard.

The remaining fault domain is the Windows render-client -> Voicemeeter VAIO /
Voicemeeter internal-engine path, including any interaction with current
Windows endpoint state or the installed Voicemeeter VAIO driver.

This finding does not prove a specific Voicemeeter implementation defect; it
closes only the InlineEQ/Yamaha causality branch.
