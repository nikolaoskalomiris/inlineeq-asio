# Voicemeeter endpoint stall investigation v1

Date: 2026-12-11

Status: **CLOSED, UNRESOLVED. Not InlineEQ related.**

- The characterisation is complete.
- The root cause is **not** established.
- No InlineEQ source, callback, DSP, protocol, registration or preset behaviour
  is implicated. The accepted v1.0.3 ASIO path is unaffected.
- The only known complete recovery is a full unload/reload of the VB-Audio
  kernel driver, which in practice means a reboot.

Investigation is closed so that effort can move to the Windows Audio endpoint
work tracked by Issue #17. Reopen only on materially new evidence.

Owner machine is the test subject throughout.

This document records a live investigation of a reproducible whole-system
audio stall on the owner's Voicemeeter / InlineEQ / Yamaha Steinberg ASIO
system. It is engineering evidence, not a compatibility promise.

No InlineEQ source, callback, DSP, protocol, registration or preset behaviour
was changed by this investigation.

## 1. Symptom

With Voicemeeter's audio engine running:

- browser video stops loading and never plays;
- locally played audio is silent, or plays with no sound;
- the Voicemeeter VAIO panel meters, the fader meters and the Windows meters
  all freeze;
- the ASIO side keeps running normally.

Recovery requires either closing Voicemeeter or reloading the VB-Audio driver.
A full Windows reboot has always been sufficient.

## 2. What is Confirmed

### 2.1 The ASIO path is healthy throughout the stall

Read from the running proxy through `Local\InlineEQRuntimeStatusControl_v1`
while the stall was active:

~~~text
streamActive            1
sampleRate              96000.000000
bufferSize              64
callbackCount           advancing at ~1500 Hz
callbackDeadlineMisses  0 or single digits across millions of callbacks
~~~

Measured callback rate during a stalled window: 7542 callbacks over 5.015 s =
1503.9 Hz against an expected 1500 Hz at 96 kHz / 64 samples.

**Confirmed:** InlineEQ, the Yamaha Steinberg ASIO backend and Voicemeeter's
ASIO output side are all alive and clocking correctly while no audio is heard.
The break is not in the ASIO transport.

### 2.2 The trigger is Voicemeeter's engine starting

The owner ran a controlled A/B with A1 bound to a **WDM** device rather than
InlineEQ ASIO, removing InlineEQ from the audio path entirely:

~~~text
endpoint cycle, Voicemeeter closed   -> meters moving
open Voicemeeter (A1 = WDM UR22mkII) -> meters freeze
close Voicemeeter again              -> meters moving
~~~

**Confirmed:** the freeze is not specific to InlineEQ, to the ASIO backend, or
to which device A1 points at.

### 2.3 Everything excluded by direct experiment

| Variable changed | Effect on the freeze |
| --- | --- |
| A1 = InlineEQ ASIO vs WDM UR22mkII | none |
| AutoHotKey Remote API client quit | none |
| VB-Audio per-fader latency levers, 6144 to the 7168 default | none |
| VB-Audio internal sample rate, 96000 to 48000 | none |
| `EngineMode` 257 to 0, plus WDM exclusive mode | none |
| Voicemeeter restart | none |
| Voicemeeter "Restart Audio Engine" | none |
| `Audiosrv` + `AudioEndpointBuilder` restart | none |
| Voicemeeter factory defaults, then the owner's saved XML restored | none |
| **Closing Voicemeeter** | **recovers** |
| **Cycling the six VB-Audio software endpoints** | **recovers temporarily** |

### 2.4 The parent device cannot be reloaded without a reboot

~~~text
pnputil /disable-device "ROOT\MEDIA\0000"

Failed to disable device:  ROOT\MEDIA\0000
Device is pending system reboot to complete a previous operation.
~~~

`Disable-PnpDevice` returns the same result, and
`Stop-Service VBVoicemeeterVAIOMME` fails with
*"Cannot stop VBVoicemeeterVAIOMME service"*.

The individual `SWD\MMDEVAPI` child endpoints **do** accept the cycle. That is
what `tools/Recover-VoicemeeterEndpoints.ps1` uses.

**Note on the pending-reboot message:** it did not survive a Voicemeeter
factory reset, and the owner reports no pending Windows update. It is recorded
as an observation, not as an established cause.

## 3. Confirmed component architecture

### 3.1 The VB-Audio driver is a legacy PortCls miniport

Static inspection of the installed driver:

~~~text
vbvoicemeetervaio64_win10.sys
bytes    296392
sha256   12EE8D2BC7309B519E967D48894028B2A4BF44857AEB3FD18236BA24D6463BAA
version  3.4.1.7   VB-Audio Software
built    2025-11-26 16:18:52Z   x64, PE32+

imports  portcls.sys, ntoskrnl.exe, HAL.dll, WDFLDR.SYS
symbol   PcNewMiniport
~~~

The `MME` in the service name `VBVoicemeeterVAIOMME` is literal. The six
`SWD\MMDEVAPI` endpoints the owner sees are therefore the **Windows audio
bridge wrapping a legacy PortCls miniport**, not native software-device
(AVRT) endpoints.

PnP topology, confirmed:

~~~text
VB-Audio Voicemeeter VAIO        ROOT\MEDIA\0000   Class=MEDIA
  service  VBVoicemeeterVAIOMME
  driver   oem108.inf  version 3.4.1.7

  children (exactly six):
    SWD\MMDEVAPI\{0.0.0.00000000}.{04688b97-...}  Voicemeeter Input
    SWD\MMDEVAPI\{0.0.0.00000000}.{6006a426-...}  Voicemeeter VAIO3 Input
    SWD\MMDEVAPI\{0.0.0.00000000}.{7c5b5d94-...}  Voicemeeter AUX Input
    SWD\MMDEVAPI\{0.0.1.00000000}.{6415af31-...}  Voicemeeter Out B1
    SWD\MMDEVAPI\{0.0.1.00000000}.{6e4c6d2f-...}  Voicemeeter Out B3
    SWD\MMDEVAPI\{0.0.1.00000000}.{6f99796a-...}  Voicemeeter Out B2
~~~

### 3.2 Endpoint format is not a differentiator

The `PKEY_AudioEngine_DeviceFormat` blobs decode identically for the stalled
VB-Audio endpoints and for the working UR22mkII endpoint:

~~~text
WAVE_FORMAT_EXTENSIBLE, 2 channels, 96000 Hz
nBlockAlign 6 (24-bit packed), nAvgBytesPerSec 576000
dwChannelMask 3 (front L|R)
SubFormat {00000001-0000-0010-8000-00AA00389B71} = KSDATAFORMAT_SUBTYPE_PCM
~~~

**Confirmed:** there is no format mismatch between a working and a stalled
endpoint.

### 3.3 Owner configuration at the time of investigation

~~~text
HKLM\SOFTWARE\VB-Audio\MultiCable
  VBVoicemeeterVAIO_SR       = 96000
  VBVoicemeeterVAIO_LoopBack = 1
  VBVoicemeeterVAIO_VolCtl   = 1
  VBVoicemeeterVAIO_Latency1..6 = 7168
  VBVoicemeeterVAIO_Latency7,8  = 6144

HKCU\VB-Audio\VoiceMeeter
  EngineMode          = 257   (0x101 = MODE_SWIFT | INPUT_EXCLUSIVE)
  TimerResolution     = 0     (0.5 ms, deliberate; the Steinberg driver sets it)
  preferredSR         = 96000
  preferredResolution = 24
  DelayedStartS       = 5
  MaxMonDelayMS       = 500
  BufferingASIO       = 0     (Default)
  SRASIO              = 0     (Default)
  VMP_UseStartupFile  = 1
  VMP_StartupFile     = E:\Voicemeeter UR22 MKII routing.xml
~~~

The manual documents `EngineMode` as *"Must be ZERO per default. These historic
modes are not tested anymore in our dev cycle."* The owner's value of 257 was
restored after testing showed no effect either way.

### 3.4 Voicemeeter bus semantics

From the official VB-Audio Potato user manual and Quick Tips:

| Name | Meaning |
| --- | --- |
| Voicemeeter Input / AUX / VAIO3 Input | Virtual **input** strips (#6/#7/#8); apps render to these |
| Voicemeeter Out B1 / B2 / B3 | The B-bus **mixes**, exposed as Windows recording devices |
| A1..A5 | Physical / hardware output buses |
| In 1..5 and Out A1..A5 "(Extension)" | The optional **VAIO Extension** licence feature |

`srasio` in `OptionDev` is the **Monitoring Synchro Delay** setting. VB-Audio
historically wrote it with a missing closing quote (forums t=1211, t=1198); the
owner's file is correctly quoted.

## 4. A confirmed Voicemeeter defect

`E:\Voicemeeter UR22 MKII routing.xml` contains an unbalanced element:

~~~text
line   21: <VoiceMeeterParameters>     open
line   22: <VoiceMeeterParameters>     open again
line 2691: </VoiceMeeterParameters>    one close only
~~~

Strict XML parsing fails:

~~~text
The 'VoiceMeeterParameters' start tag on line 21 position 2
does not match the end tag of 'VBAudioVoicemeeterSettings'.
~~~

The owner deleted line 21, re-saved through the Voicemeeter UI, and the
duplicate reappeared. **Confirmed:** Voicemeeter writes it.

It is cosmetic - settings load correctly - but it is a genuine defect worth
reporting to VB-Audio.

## 5. What remains Unknown

- the precise mechanism by which Voicemeeter's engine stops the VB-Audio
  endpoints advancing while its ASIO side keeps clocking;
- whether the wedge is inside the PortCls miniport, inside the Windows audio
  bridge, or in the interaction between them;
- why the parent device reports a pending reboot when no update is pending;
- why closing Voicemeeter reliably restores endpoint advancement.

**Hypothesis, not established:** Voicemeeter's engine stops consuming the
VB-Audio endpoint shared buffer, the buffer fills, `audiodg`'s render blocks,
and client applications block with it. This is consistent with every
observation but has not been measured directly.

## 6. Measurement caveats

Two instruments failed during this investigation and are recorded so a later
investigator does not repeat the mistake.

### 6.1 `IAudioMeterInformation` is unreliable for these endpoints

`GetPeakValue` on the UR22mkII hardware endpoint fluctuated correctly
(0.44 to 0.90 while playing). On the VB-Audio software endpoints it returned a
**constant** value across more than three minutes, including while a known
96 kHz test tone was being played into the default endpoint.

**Confirmed:** the peak meter does not track these endpoints. An earlier
conclusion drawn from it - that a zero peak proved "nothing is arriving" - was
unsound and has been withdrawn.

### 6.2 The deadline metric is a symptom detector, not a limit

From `configureCallbackTelemetry`:

~~~text
deadlineTicks = ceil(qpcFrequency * bufferSize / sampleRate)
deadlineUs    = (bufferSize / sampleRate) * 1e6
~~~

At 96 kHz / 64 samples with a 10 MHz QPC this is exactly 666.667 us. A "miss"
does nothing but increment a counter:

~~~text
if (callbackDeadlineTicks_ != 0 && ticks > callbackDeadlineTicks_)
    callbackDeadlineMisses_.fetch_add(1, std::memory_order_relaxed);
~~~

The measured whole callback is roughly 95 percent **host** time. InlineEQ's own
commit averaged 4.7 us of about 111 us. So a rising miss count during a stall
reflects Voicemeeter degrading, not InlineEQ.

## 7. Partial recovery tool

### 7.1 What the tool does and does not fix

**Confirmed by the owner: the endpoint cycle does NOT restore audio.**

`tools/Recover-VoicemeeterEndpoints.ps1` disables and re-enables each of the
six VB-Audio software endpoints. That reliably refreshes the endpoint PnP state,
but the stall itself survives it.

The earlier wording in this section implied the cycle recovered the stall. That
was **wrong** and is corrected here. The tool was verified to cycle 6 of 6
endpoints and report `RECOVERY_CYCLE=PASS`; it was never verified to restore
audible audio, and the owner has now confirmed it does not.

So the tool is useful for endpoint state hygiene and for diagnosis, but it is
**not** a fix for this stall.

~~~powershell
# Report state only, change nothing:
.\tools\Recover-VoicemeeterEndpoints.ps1 -CheckOnly

# Recover:
.\tools\Recover-VoicemeeterEndpoints.ps1

# Recover and restart Voicemeeter around the cycle:
.\tools\Recover-VoicemeeterEndpoints.ps1 -RestartVoicemeeter

# Recover and additionally copy the installed VB-Audio driver for evidence:
.\tools\Recover-VoicemeeterEndpoints.ps1 -CopyDriver
~~~

`-CopyDriver` locates the driver through the installed PnP device's
`DEVPKEY_Device_DriverInfPath` rather than a hard-coded DriverStore folder hash,
which changes on reinstall, and falls back to a `vbvoicemeeter*.sys` name search.
It reports the exact artifact identity and emits `DRIVER_COPY=PASS`.
Per the repository's third-party binary policy the copied binary is evidence for
inspection and is **not** committed; only its identity and the derived findings
are recorded.

Verified on the owner's machine: 6 of 6 endpoints cycled, `RECOVERY_CYCLE=PASS`,
**with Voicemeeter left running**, and `DRIVER_COPY=PASS` reproducing
`vbvoicemeetervaio64_win10.sys`, 296392 bytes,
SHA256 `12EE8D2BC7309B519E967D48894028B2A4BF44857AEB3FD18236BA24D6463BAA`.

The script writes no registry value, restarts no service and reloads no driver.
It requires elevation for the `pnputil` device operations.

### 7.2 Why only a reboot works

A complete recovery requires unloading and reloading the VB-Audio kernel driver.
The partial reload that a reboot performs is not available through the normal
APIs on this system:

~~~text
pnputil /disable-device "ROOT\MEDIA\0000"
  -> "Device is pending system reboot to complete a previous operation."

Disable-PnpDevice -InstanceId 'ROOT\MEDIA\0000'
  -> Generic failure

Stop-Service VBVoicemeeterVAIOMME
  -> "Cannot stop VBVoicemeeterVAIOMME service on computer '.'"
~~~

The individual `SWD\MMDEVAPI` child endpoints accept disable/enable, but they
are children of the parent device and cycling them does not reload the parent
miniport.

This is consistent with VB-Audio labelling several VAIO Control Panel options
*"requires REBOOT"*: the driver only fully reinitialises on reboot.

**Conclusion:** for this stall, a reboot is currently the only complete recovery.

## 8. Closed, and what would reopen it

The remaining untried option was a clean uninstall and reinstall of Voicemeeter
followed by re-applying the owner's saved XML and registry customisation. It
needs two sequential reboots and is **not** scheduled.

Reopen this investigation only if one of these becomes true:

- VB-Audio supplies a driver or engine change that removes the stall;
- a new reproduction path appears that does not involve Voicemeeter's engine;
- the stall starts affecting the direct ASIO path, which it currently does not;
- the owner chooses to spend the two reboots on the reinstall experiment.

If it is reopened, sections 2, 3 and 5 are a complete bounded report for
VB-Audio support: exact artifact identities, an exact trigger, and an explicit
list of everything already excluded.

## 8.1 Value retained

Even unresolved, this investigation produced three durable results:

1. **A confirmed exclusion boundary.** InlineEQ, the Yamaha ASIO backend and
   Voicemeeter's ASIO output side are demonstrably healthy during the stall.
   Future InlineEQ work does not need to re-litigate this.
2. **Two failed instruments recorded** in section 6, so the same wrong
   conclusions are not drawn twice.
3. **Field evidence for the "do not add another transport" rule** in section 9.

## 9. Product relevance to InlineEQ

Independent of the outcome, this investigation produced field evidence for an
existing InlineEQ rule.

Every additional audio hop introduced a component that can stall **silently**:

- the Voicemeeter Remote output-insert path adds a process boundary;
- the VB-Audio endpoint adds a legacy PortCls miniport behind the Windows audio
  bridge.

Neither reported an error anywhere. Both stopped producing audio while their
clocks kept running.

That reinforces the accepted architecture rule that InlineEQ must not add
another transport when the platform already provides one, and it is an argument
for preferring native software-device endpoints over legacy PortCls wrapping in
any future InlineEQ virtual-device work.