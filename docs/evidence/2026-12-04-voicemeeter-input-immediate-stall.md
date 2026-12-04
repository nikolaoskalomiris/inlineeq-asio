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
