# Live whole-audio stall with continuing ASIO callbacks - 2026-12-04

Status: **Active fault evidence; root cause unresolved**

## Owner-observed failure

While Voicemeeter Potato remained open with A1 routed through the validated
InlineEQ v0.12 proxy, the previously observed whole-audio/video failure
recurred:

- YouTube stopped progressing and remained loading;
- audible output was silent;
- Voicemeeter input/output meters froze;
- Windows audio-settings meters froze;
- changing Potato A1 among available devices did not recover the failure.

The owner reports that A1-device changes have repeatedly failed to recover this
fault in prior occurrences as well. Therefore post-fault A1 switching is not a
valid causal A/B for InlineEQ.

## InlineEQ/Yamaha status captured during the active stall

The validated v0.12 registration was still active:

```text
Description=InlineEQ ASIO Phase1
CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
InprocServer32=production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel=Apartment
```

Windows audio services were reported running:

```text
AudioEndpointBuilder=Running
Audiosrv=Running
```

Both `audiodg` and `voicemeeter8x64` processes were present.

Two v0.12 runtime-status snapshots taken around a bounded five-second sleep
while the user-visible fault remained active reported:

Snapshot 1:

```text
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
sampleRate=96000
bufferSize=64
inputLatency=224
outputLatency=224
outputChannels=0,1
outputEntries=2,3
sampleType=18
callbackCount=1049876
callbackAverageUs=101.055
callbackMaximumUs=398.500
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=59.78
callbackDeadlineMisses=0
```

Snapshot 2:

```text
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
sampleRate=96000
bufferSize=64
inputLatency=224
outputLatency=224
outputChannels=0,1
outputEntries=2,3
sampleType=18
callbackCount=1057423
callbackAverageUs=101.052
callbackMaximumUs=398.500
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=59.78
callbackDeadlineMisses=0
```

The callback counter advanced by 7547 while the fault remained active.

### Confirmed

The Yamaha/InlineEQ ASIO callback loop did **not** stop during the observed
whole-audio/video stall. The stream remained allocated at the validated
96 kHz / 64-sample configuration, callbacks continued to return, and no
InlineEQ callback deadline miss was recorded.

This materially moves the observed fault boundary upstream from a simple
Yamaha/InlineEQ callback stoppage.

The status snapshot does not report whether the buffers contained useful
non-zero signal, so it does not prove that Voicemeeter's virtual-input path or
internal engine was healthy.

## Recovery event

After the above capture, the owner deliberately enabled the UR22mkII Windows
audio endpoint in Windows audio settings. The owner reports that audio became
audible again and YouTube resumed playback, and remained working afterward.

The exact Windows default-endpoint identity/state immediately before and after
that action was not programmatically captured, so the recovery mechanism is not
yet proven.

### Strongly supported

Because the ASIO callback loop was still progressing during the fault, while
Windows/Voicemeeter meters and browser media were frozen, the failure is more
consistent with the Windows shared-mode/endpoint -> Voicemeeter virtual-I/O
side, or a Voicemeeter internal engine/driver interaction, than with a stopped
Yamaha ASIO callback loop.

### Hypothesis

Enabling the UR22mkII Windows endpoint may have caused Windows audio endpoint
re-enumeration/state notification or audio-client reinitialization that
unwedged the affected shared-mode/Voicemeeter path. This is not yet a proven
root cause.

InlineEQ is not exonerated as an indirect trigger: an interaction in Voicemeeter
could conceivably leave its VAIO/shared-mode side wedged while its A1 callback
continues to execute. The current evidence only excludes a simple
InlineEQ/Yamaha callback stoppage.

## Correct A/B framing

Because changing A1 after the stall has already occurred does not recover the
fault, post-fault A1 switching cannot distinguish causal involvement.

A valid InlineEQ A/B must compare **clean-start exposure windows**:

```text
A: Windows default playback -> Voicemeeter virtual input
   Potato A1 -> InlineEQ proxy -> Yamaha

B: Windows default playback -> Voicemeeter virtual input
   Potato A1 -> Yamaha directly
```

All other endpoint, sample-rate, latency and workload conditions should remain
matched. The relevant outcome is incidence/time-to-stall from a clean audio
state, not whether changing A1 after a stall clears it.

## Next bounded evidence

Before another destructive recovery action on the next recurrence, capture:

- exact Voicemeeter/VAIO driver package identity and version;
- Windows render endpoint list/state and default endpoint identity;
- Voicemeeter VAIO control-panel statistics if available read-only;
- recent Windows audio/PnP event-log entries;
- v0.12 callback progression;
- whether the Windows default Voicemeeter endpoint and UR22mkII endpoint change
  state during the recovery action.

Do not resume staged-live publication validation until this recurrent
whole-audio stall is better isolated.
