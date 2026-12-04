# Runtime audio-stall investigation v1

Status: **reopened; recurrence blocks Phase 3 live-publication runtime validation**

The exact root cause is not proven. The captured failure showed healthy
InlineEQ/Yamaha callback execution while the Windows/Voicemeeter path was
stalled. A controlled comparison after complete Equalizer APO /
`VoicemeeterClient.exe` removal remained stable for 45 minutes under the same
validated runtime conditions. This strongly supports an Equalizer APO /
Voicemeeter integration interaction as a trigger, but does not establish
causality.

This document records the intermittent full-playback stall observed during the
Phase 3 step-5 control-panel/theme work and defines the read-only capture needed
before changing realtime code or blaming a particular component.

## Observed incident

The owner additionally confirmed the test discipline:

- Voicemeeter Potato is closed before every build;
- after the build, Potato x64 is launched, A1 is switched to
  `InlineEQ ASIO Phase1`, and then the Chrome/YouTube test is started.

Therefore the act of compiling a new unregistered snapshot is not concurrent
with the failing ASIO stream.

During ordinary listening from Google Chrome / YouTube through the established
Voicemeeter + Yamaha topology, audio stopped completely after some time. The
browser subsequently displayed:

```text
If playback doesn't begin shortly, try restarting your device.
```

Trying both Voicemeeter A1 choices:

```text
Yamaha Steinberg USB ASIO
InlineEQ ASIO Phase1
```

did not restore playback. Voicemeeter `Menu -> Restart Audio Engine` also did
not restore playback. A full Windows restart restored audio.

Installed Yamaha audio driver identity captured from
`Win32_PnPSignedDriver`:

```text
DeviceName         : Yamaha Steinberg USB Audio
FriendlyName       : Steinberg UR22mkII
DriverProviderName : Yamaha Corporation.
DriverVersion      : 2.1.12.0
DriverDate         : 2026-09-02
InfName            : oem73.inf
IsSigned           : True
```

Yamaha's current Windows download page identifies V2.1.12 as the current
Yamaha Steinberg USB Driver package. Its V2.1.11 -> V2.1.12 notes only "Added
supported models"; relevant ASIO/WDM playback-stop fixes were already shipped
earlier in the 2.1.x line. Therefore an obviously outdated Yamaha driver is no
longer the leading explanation, although a current-driver defect or a
proxy/host interaction with the driver remains possible.

This observation is important but does **not** by itself identify the failing
component. In particular, failure to recover when selecting Yamaha directly
means the symptom is broader than "the EQ output samples are wrong", but a bad
ASIO teardown/lifecycle interaction could still have contributed to a wedged
driver/host state.

## Healthy pre-incident evidence

Immediately before the v0.20 theme test the validated v0.12 runtime reported:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackAverageUs=99.631
callbackMaximumUs=161.800
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=24.27
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Therefore there is currently no evidence that callback execution time or a live
EQ/bypass state transition caused the later stall.

## Current code boundary

The Phase 3 control panel is a separate process. The v0.20/v0.21 GUI snapshots
do not replace the registered runtime proxy.

Source audit also confirms that the control panel has no timer-based runtime
status polling. `refreshRuntime()` is reached through backend-state reload
(initial population / explicit Refresh), not a periodic `WM_TIMER` loop.
Dynamic theme switching only changes client/non-client presentation and
invalidates controls. Therefore a delayed stall is not currently explained by
continuous control-panel IPC.

The registered v0.12 proxy writes non-realtime lifecycle diagnostics to:

```text
%TEMP%\InlineEQ_ASIO_Phase3_v0_12.log
```

It also exposes callback count/timing and stream state through
`InlineEqRuntimeStatus.exe`.

The proxy forwards Yamaha buffer callbacks synchronously and forwards backend
`sampleRateDidChange` / `asioMessage` notifications to the ASIO host.
There is no current evidence of a callback-deadline failure in the reported
incident.

## External platform evidence

VB-Audio's Voicemeeter documentation explicitly notes that the audio stream can
stop with no sound and no meter activity after audio-system/device changes, and
documents **Menu -> Restart Audio Engine** as the normal recovery/diagnostic
action.

References:

- https://vb-audio.com/Voicemeeter/VoicemeeterPotato_UserManual.pdf
- https://vb-audio.com/Voicemeeter/Voicemeeter_UserManual.pdf

Yamaha's published Yamaha Steinberg USB Driver history also contains fixes for
WDM playback stopping when ASIO applications are launched or driver settings
are changed. This makes the installed Yamaha driver version a required datum,
not an assumption.

Reference:

- https://www.yamaha.com/2/yamahasteinbergusbdriver/

## Required capture on the next stall

**Do not reboot first. Do not change buffer size/sample rate first.**

1. Observe the Voicemeeter meters before changing A1:
   - does the Chrome/VAIO virtual-input meter still move?
   - does the A1 output meter still move?
2. With InlineEQ still selected if it was selected when the failure occurred,
   run two runtime-status snapshots about two seconds apart and retain both.
3. Retain the tail of
   `%TEMP%\InlineEQ_ASIO_Phase3_v0_12.log`.
4. Record the installed Yamaha/Steinberg PnP driver version and current PnP
   status.
5. Record Windows Audio service state and recent System/Application warning/error
   events that mention Yamaha, Steinberg, UR22, USB, audio, Voicemeeter or
   VB-Audio.
6. Only after steps 1-5, use Voicemeeter **Menu -> Restart Audio Engine** and
   record whether audio returns without reboot.
7. If it does not recover, record the same meter/runtime state again before any
   full process or Windows restart.

### Read-only PowerShell capture

Run this from ordinary PowerShell when the failure is present:

```powershell
$runtimeStatus = "C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqRuntimeStatus.exe"
$proxyLog = Join-Path $env:TEMP "InlineEQ_ASIO_Phase3_v0_12.log"

"=== TIME ==="
Get-Date -Format o

"=== RUNTIME STATUS #1 ==="
& $runtimeStatus status
"RuntimeStatusExitCode1=$LASTEXITCODE"

Start-Sleep -Seconds 2

"=== RUNTIME STATUS #2 ==="
& $runtimeStatus status
"RuntimeStatusExitCode2=$LASTEXITCODE"

"=== INLINEEQ LOG TAIL ==="
if (Test-Path -LiteralPath $proxyLog) {
    Get-Content -LiteralPath $proxyLog -Tail 160
} else {
    "Proxy log not found: $proxyLog"
}

"=== YAMAHA / STEINBERG SIGNED DRIVERS ==="
Get-CimInstance Win32_PnPSignedDriver |
    Where-Object {
        $_.DeviceName -match 'Yamaha|Steinberg|UR22' -or
        $_.FriendlyName -match 'Yamaha|Steinberg|UR22'
    } |
    Select-Object DeviceName,FriendlyName,DriverProviderName,DriverVersion,DriverDate,InfName,IsSigned,Status |
    Format-List

"=== RELEVANT PRESENT PNP DEVICES ==="
Get-PnpDevice -PresentOnly |
    Where-Object {
        $_.FriendlyName -match 'Yamaha|Steinberg|UR22|Voicemeeter|VB-Audio'
    } |
    Select-Object Status,Class,FriendlyName,InstanceId |
    Format-Table -AutoSize

"=== WINDOWS AUDIO SERVICES ==="
Get-Service Audiosrv,AudioEndpointBuilder |
    Select-Object Name,Status,StartType |
    Format-Table -AutoSize

"=== AUDIO-RELATED PROCESSES ==="
Get-Process -ErrorAction SilentlyContinue |
    Where-Object {
        $_.ProcessName -match 'voice|audiodg|chrome'
    } |
    Select-Object Id,ProcessName,StartTime,CPU,Responding |
    Sort-Object ProcessName,Id |
    Format-Table -AutoSize

$since = (Get-Date).AddMinutes(-20)

"=== RECENT SYSTEM WARNINGS/ERRORS ==="
Get-WinEvent -FilterHashtable @{
    LogName='System'
    StartTime=$since
    Level=2,3
} -ErrorAction SilentlyContinue |
    Where-Object {
        $_.ProviderName -match 'Audio|USB|Kernel-PnP|Yamaha|Steinberg' -or
        $_.Message -match 'audio|USB|Yamaha|Steinberg|UR22|Voicemeeter|VB-Audio'
    } |
    Select-Object TimeCreated,Id,LevelDisplayName,ProviderName,Message |
    Format-List

"=== RECENT APPLICATION WARNINGS/ERRORS ==="
Get-WinEvent -FilterHashtable @{
    LogName='Application'
    StartTime=$since
    Level=2,3
} -ErrorAction SilentlyContinue |
    Where-Object {
        $_.ProviderName -match 'Audio|Yamaha|Steinberg|Voicemeeter|VB-Audio' -or
        $_.Message -match 'audio|Yamaha|Steinberg|UR22|Voicemeeter|VB-Audio'
    } |
    Select-Object TimeCreated,Id,LevelDisplayName,ProviderName,Message |
    Format-List
```

## Interpretation

- **Runtime callback count continues increasing:** Yamaha is still delivering
  callbacks to InlineEQ. If sound is absent, distinguish upstream zero-data from
  downstream/output failure using the Voicemeeter meters.
- **`streamActive=1` but callback count is unchanged between the two
  snapshots:** strong evidence that the allocated ASIO callback engine stalled.
- **Runtime status becomes unavailable:** the InlineEQ stream/control server is
  no longer allocated; inspect lifecycle log and Voicemeeter A1 state.
- **Chrome/VAIO meter does not move while A1 remains alive:** investigate the
  Windows/Chrome/Voicemeeter virtual-input side before the Yamaha output path.
- **Chrome/VAIO meter moves, A1 meter moves, callback count advances, but no
  hardware sound:** investigate Yamaha USB/hardware/output state.
- **Voicemeeter Restart Audio Engine restores playback:** strongly supports an
  audio-engine/driver lifecycle failure; it still does not by itself distinguish
  Voicemeeter from Yamaha or a proxy teardown interaction.
- **Observed here: Restart Audio Engine does not recover.** This weakens a
  Voicemeeter-engine-only explanation and raises the value of Yamaha/USB/WDM
  state capture.
- **Observed here: direct Yamaha also remains dead after the InlineEQ path is
  deallocated.** The immediate failure state is not confined to InlineEQ sample
  processing. A proxy teardown/lifecycle interaction can still be causal if it
  leaves the lower stack wedged.

## Stop condition

Do not start Phase 3 step-6 live publication testing until at least one stalled
state is captured or the problem is otherwise reproduced in a controlled
comparison that bounds the responsible layer.

## Confirmed stalled-state capture - 2026-12-04 01:35 +02:00

A stalled playback state was captured before recovery/reconfiguration.

Owner observation:

- Chrome behaved as though the audio device/path was unavailable or stalled;
- the Voicemeeter/VAIO input and output indicators appeared stuck rather than
  actively metering audio.

The registered validated v0.12 runtime remained allocated and reported:

```text
streamActive=1
sampleRate=96000
bufferSize=64
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.8
requestedEnabled=1
appliedEnabled=1
```

Two runtime snapshots separated by approximately two seconds reported:

```text
snapshot 1:
callbackCount=528692
callbackAverageUs=100.566
callbackMaximumUs=406.300
callbackDeadlineUs=666.667
callbackDeadlineMisses=0

snapshot 2:
callbackCount=531727
callbackAverageUs=100.564
callbackMaximumUs=406.300
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
```

The callback count increased by 3035 over the capture interval. At 96 kHz with
64-sample blocks, the nominal callback rate is 1500 callbacks/second, so this is
consistent with the Yamaha/InlineEQ callback engine continuing to run during the
audible stall.

No bank switches, bypass transitions, bypassed blocks or callback state resets
were reported in either snapshot.

PnP enumeration reported the Yamaha UR22mkII media device and relevant
Voicemeeter endpoints as present/OK. Windows AudioEndpointBuilder and Audiosrv
were both Running. The filtered recent System/Application warning/error queries
returned no matching events.

The lifecycle log showed the current stream had opened the Yamaha backend,
prepared the canonical DT770 bank, created buffers, exposed live/status control
mappings and returned `start rc=0`. No stop/dispose/destructor was present for
the current stream before the capture.

### Interpretation

**Confirmed:** this incident is not an allocated-ASIO-callback-engine stall.
Callbacks continued at the expected rate while playback/UI metering was stuck.

**Strongly supported:** the immediate failure is upstream of the InlineEQ
callback processing or in the host/virtual-input data path feeding the ASIO
buffers. A callback can continue while receiving silence/unchanged host output,
so continued callbacks do not by themselves prove the Yamaha hardware output
path is healthy.

**Strongly supported:** no evidence in this capture points to parameter-bank,
bypass-transition, realtime-deadline or callback-state-reset failure in InlineEQ.

**Unknown:** whether the stuck source is specifically Chrome/WASAPI, the
Voicemeeter VAIO virtual endpoint/engine, or a host/device lifecycle interaction
between Voicemeeter and the lower audio stack.

The next bounded recovery discriminator is now permitted because the pre-recovery
capture is complete: use Voicemeeter **Menu -> Restart Audio Engine** without
changing A1, sample rate or buffer size. Record whether the VAIO input meter,
A1 output meter and audible playback recover. If recovery fails, capture one
post-restart runtime-status snapshot before any process or Windows restart.

## Confirmed post-Restart-Audio-Engine state - 2026-12-04 ~01:43 +02:00

After the first stalled-state capture, the owner used only Voicemeeter
`Menu -> Restart Audio Engine` as prescribed.

Observed immediately after restart:

- VAIO input meter: briefly/rapidly updated, then became stuck again;
- A1 output meter: remained stuck;
- Chrome playback: not restored;
- local audio files also did not play;
- video playback advanced only in short bursts (approximately a few frames),
  then stalled, repeatedly;
- in the VAIO Control Panel, `Buffer Call` and `Counter ex3` continued
  updating while the other visible state remained stuck.

A post-restart v0.12 runtime-status snapshot reported:

```text
streamActive=1
sampleRate=96000
bufferSize=64
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.8
requestedEnabled=1
appliedEnabled=1
callbackCount=112049
callbackAverageUs=100.184
callbackMaximumUs=279.500
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=41.93
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

The callback counter is lower than the pre-restart count because Restart Audio
Engine tears down/recreates the host ASIO stream; the important fact is that the
newly allocated stream had already accumulated 112049 callbacks with zero
deadline misses.

### Interpretation

**Confirmed:** Restart Audio Engine did not restore the failure.

**Confirmed:** the failure is not Chrome-specific; ordinary local-file playback
through the same Windows/Voicemeeter path also fails.

**Strongly supported:** the ASIO side can be torn down/recreated while the
Windows/VAIO-side fault persists. The newly created InlineEQ/Yamaha stream is
active and has processed a large number of callbacks with healthy timing.

**Strongly supported:** the VAIO virtual driver is not completely dead at the
lowest callback/interrupt accounting level because its control panel continues
to update at least `Buffer Call` and `Counter ex3`.

**Unknown:** the exact semantics of `Counter ex3` are not documented in the
public Voicemeeter manual, so its increment must not be interpreted as proof
that valid application audio samples are progressing.

**Leading fault domain:** Windows audio-engine / Voicemeeter VAIO endpoint /
Voicemeeter virtual-input handoff, rather than InlineEQ EQ processing or Yamaha
ASIO callback execution.

The next investigation should remain read-only and inspect the Windows endpoint
state/routing while the fault is present before any service/device/process
restart.

## Controlled comparison plan - remove Equalizer APO / VoicemeeterClient integration

The owner identified an external-system confounder that remains installed during
the failing topology:

- Equalizer APO is installed on the Windows system;
- its Voicemeeter integration had previously used `VoicemeeterClient.exe`;
- `VoicemeeterClient.exe` is deliberately killed during InlineEQ tests, but the
  Equalizer APO installation and its device/APO registration remain present;
- Equalizer APO had been configured for the A1/Yamaha path.

Because the captured failure is strongly supported to be above healthy ASIO
callback execution, a clean removal comparison is justified before modifying
InlineEQ realtime code.

The owner will use Revo Uninstaller Pro to remove Equalizer APO and the
Voicemeeter client/integration completely, including residual installation
artifacts, then reboot Windows.

This comparison must keep all InlineEQ/Yamaha/Voicemeeter variables unchanged:

```text
Registered runtime: validated phase3-control-services-v0.12
ASIO display name:  InlineEQ ASIO Phase1
Backend:            Yamaha Steinberg USB ASIO
Interface:          Steinberg UR22mkII
Sample rate:        96 kHz
ASIO block:         64 samples
Yamaha mode:        Low Latency
Preset:             canonical DT770-Oratory1990
Standalone panel:   v0.28 may be open for step-5 playback acceptance
```

No v0.28 proxy registration, no InlineEQ realtime-code change, no Yamaha driver
change and no sample-rate/buffer change belong to this comparison.

Interpretation:

- if the stall no longer reproduces under the same workload for a materially
  longer interval than the previously observed failure window, that strongly
  supports an Equalizer APO / Voicemeeter integration interaction as the trigger;
- if the stall reproduces after complete removal, Equalizer APO becomes a weak
  candidate and the investigation remains focused on Windows audio / Voicemeeter
  VAIO / host-device lifecycle;
- absence of a stall in one short run is not proof of causality; this is a
  comparative stability test, not a single-pass exoneration.

After reboot, first verify that Equalizer APO / VoicemeeterClient processes and
installation entries are absent before starting the listening comparison.

### External Equalizer APO / Voicemeeter integration evidence

Equalizer APO's official documentation describes it as a Windows system-effect
APO and documents device installation through its Configurator/Device Selector.
Maintainer guidance states that normal Equalizer APO uninstallation undoes the
audio-device changes made during installation/configuration.

Current Equalizer APO maintainer guidance also states that its Voicemeeter
A1/A2/A3 integration depends on `VoicemeeterClient.exe`; if that client is not
running, the Equalizer APO connection to those Voicemeeter outputs does not
operate normally.

Therefore the installed-but-client-killed state is a legitimate external
confounder for the captured Windows/VAIO-side stall. The controlled comparison
must use Equalizer APO's own uninstall path first so device/APO registration is
restored, then residual-file cleanup may follow before reboot.

## Controlled removal comparison result - 2026-12-04

After Equalizer APO and its Voicemeeter client/integration were fully removed
and Windows rebooted, the owner verified:

```text
C:\Program Files\EqualizerAPO exists: False
Equalizer APO uninstall entries: none
VoicemeeterClient process: absent
Equalizer APO / VoicemeeterClient startup references: none
startup-folder references: none
```

The same validated listening topology was then exercised continuously for
approximately 45 minutes:

```text
Registered runtime: InlineEQ ASIO Phase1 / validated v0.12
Backend: Yamaha Steinberg USB ASIO
Interface: Steinberg UR22mkII
Sample rate: 96000 Hz
ASIO block: 64 samples
Yamaha mode: Low Latency
Active preset FNV1a64: 7A3D83EE12CE8281
Preamp: -5.8 dB
```

No audio freeze or silence occurred during that interval.

Runtime status near the beginning of the comparison:

```text
callbackCount=202293
callbackAverageUs=100.891
callbackMaximumUs=580.800
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=87.12
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Runtime status near the end:

```text
callbackCount=3713902
callbackAverageUs=100.640
callbackMaximumUs=580.800
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=87.12
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

The callback counter advanced by 3511609 with zero deadline misses.

### Final interpretation for the Phase 3 gate

**Confirmed:** the previously captured stall occurred while InlineEQ/Yamaha
callbacks continued at the expected rate and was not an allocated-ASIO-callback
stall.

**Confirmed:** after complete Equalizer APO / VoicemeeterClient removal and
reboot, the validated 96 kHz / 64-sample path remained stable for the owner's
45-minute comparison interval.

**Strongly supported:** Equalizer APO / Voicemeeter integration was involved in
triggering the earlier Windows/VAIO-side stall.

**Unknown:** exact causal mechanism. A single controlled stable interval does
not prove exclusivity or permanent absence of the fault.

For roadmap purposes the incident is sufficiently bounded and no longer blocks
Phase 3 step 6. Reopen this investigation only if the same failure mode recurs
with Equalizer APO / VoicemeeterClient still absent.



## Recurrence after Equalizer APO / VoicemeeterClient removal - 2026-12-04

The same whole-audio-engine failure mode recurred after the prior controlled
removal comparison had completed and Phase 3 step 6 had begun.

Owner observation during the v0.31 GUI publication-boundary runtime observation:

- the v0.31 standalone control panel had been opened;
- `Apply to Playback` had **not** been clicked, so no v0.31 live-preset
  publication had been requested;
- Voicemeeter indicators froze;
- audio became silent and video playback also stopped/progressed abnormally;
- Voicemeeter `Restart Audio Engine` did not recover playback;
- switching A1 to direct `Yamaha Steinberg USB ASIO` and back to
  `InlineEQ ASIO Phase1` did not recover playback;
- closing and reopening Voicemeeter also did not recover playback;
- the owner reports Equalizer APO and `VoicemeeterClient.exe` remain removed.

This recurrence satisfies the document's explicit reopen condition. The earlier
45-minute stable post-removal interval remains valid evidence for that interval,
but removal is no longer sufficient evidence that the stall trigger was
eliminated.

**Confirmed:** this recurrence occurred before any v0.31 explicit live-preset
publication, so no v0.31 bank switch caused the incident.

**Strongly supported:** Equalizer APO / `VoicemeeterClient.exe` is no longer a
sufficient leading explanation for this failure mode.

**Unknown:** whether the initiating fault is Windows audio/VAIO, Voicemeeter
host/virtual-input lifecycle, Yamaha USB/WDM/ASIO lifecycle, or an interaction
involving InlineEQ proxy allocation/teardown.

Because recovery actions were already attempted before this recurrence was
reported, the original pristine pre-recovery state cannot be reconstructed.
While the machine remains wedged, capture the same read-only runtime/log/PnP/
service/event evidence defined above before rebooting. Do not start live-preset
publication validation until the recurrence is bounded.


## Confirmed recurrence capture - 2026-12-04 04:27 +02:00

The reopened stall was captured while the machine remained wedged after recovery
attempts.

Owner-visible state:

- Voicemeeter VAIO/input meter: frozen;
- Voicemeeter A1/output meter: frozen;
- Windows Settings -> System -> Sound volume indicator: frozen;
- audio silent; video/audio progression affected as in the established failure
  mode.

The registered validated v0.12 runtime remained active at the canonical Yamaha
96 kHz / 64-sample operating point. Two status snapshots about two seconds apart
reported:

```text
snapshot 1:
callbackCount=1126081
callbackAverageUs=100.541
callbackMaximumUs=1102.300
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=165.34
callbackDeadlineMisses=1

snapshot 2:
callbackCount=1129115
callbackAverageUs=100.539
callbackMaximumUs=1102.300
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=165.34
callbackDeadlineMisses=1
```

The callback count increased by 3034 over the capture interval, consistent with
the expected approximately 1500 callbacks/second at 96 kHz with 64-sample
buffers.

Both snapshots retained:

```text
streamActive=1
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.8
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

The current session therefore contains one observed callback deadline miss and a
1102.3 us historical maximum against the 666.667 us block deadline. This datum
must be retained. Its timestamp relative to the onset of the persistent
Windows/VAIO freeze is not established by the current aggregate telemetry, so
causality is **Unknown**. Continued callback progression after the recorded miss
means the miss is not evidence that the allocated callback engine itself
remained stalled.

The lifecycle log tail shows repeated successful stop/dispose/destructor and
subsequent reopen/create/start sequences from the owner's recovery attempts. The
current stream ends with successful backend open, buffer creation and
`start rc=0`; no live-preset bank publication occurred.

PnP still reported the Yamaha UR22mkII media device and Voicemeeter endpoints as
present/OK. Yamaha Steinberg USB Audio driver remained 2.1.12.0. Windows
`AudioEndpointBuilder` and `Audiosrv` were both Running. `audiodg`,
Voicemeeter, Chrome and the standalone InlineEQ control panel processes all
reported Responding. The filtered 20-minute System/Application warning/error
queries returned no matching entries.

**Confirmed:** this recurrence is again not an allocated-ASIO-callback-engine
stall. Callbacks continue at the expected rate while Windows/Voicemeeter
metering is frozen.

**Strongly supported:** the immediate persistent failure is at or above the
Windows audio-engine / Voicemeeter VAIO endpoint/session handoff. The frozen
Windows Sound volume indicator narrows the symptom beyond the Voicemeeter GUI
alone.

**Unknown:** whether the initiating event is a Windows audio-engine/session
failure, Voicemeeter VAIO virtual-driver/host lifecycle fault, Yamaha
ASIO/WDM/USB interaction, or an interaction initiated by InlineEQ proxy
allocation/teardown.

**Unknown:** whether the single recorded callback deadline miss is causal,
correlated, or incidental. Aggregate telemetry cannot time-correlate the miss
with the freeze onset.

Next bounded step: inspect the Windows Core Audio endpoint/default-route state
read-only while the machine remains wedged. Do not restart services, disable or
re-enable endpoints, change A1/sample rate/buffer, or reboot before that
capture.


## Confirmed Core Audio default-route state during recurrence

While the recurrent failure remained wedged, the owner queried the Windows Core
Audio default endpoint selection and endpoint state directly through
`IMMDeviceEnumerator::GetDefaultAudioEndpoint` and `IMMDevice::GetState`.

All three render roles returned the same expected endpoint:

```text
Voicemeeter Input (VB-Audio Voicemeeter VAIO)
EndpointId {0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}
State ACTIVE
HRESULT 0x00000000
```

All three capture roles returned:

```text
Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)
EndpointId {0.0.1.00000000}.{6415af31-b7e9-46d0-9d6c-ca32405c0540}
State ACTIVE
HRESULT 0x00000000
```

**Confirmed:** the recurrent freeze is not explained by Windows changing the
default Core Audio render/capture route.

**Confirmed:** the expected VAIO endpoints remain present and report ACTIVE
through the Core Audio endpoint API while the Windows Sound meter and
Voicemeeter meters are frozen.

**Strongly supported:** the fault is now below the policy/default-route
selection layer and within, or downstream of, the Windows audio-engine/session
path feeding the active VAIO endpoint.

Next bounded step: query `IAudioMeterInformation` on the default render endpoint
repeatedly while playback is being attempted. This is read-only and will
distinguish a frozen/zero Core Audio engine meter from a UI-only meter defect.
Do not restart services, change endpoints/A1, or reboot before that capture.


## Confirmed zero Core Audio endpoint peak during recurrence

While playback was being attempted and the recurrent system remained wedged, the
owner queried `IAudioMeterInformation` directly on the default Core Audio
Multimedia render endpoint.

The default endpoint lookup, endpoint-state query and meter activation all
succeeded:

```text
GetDefaultAudioEndpoint HRESULT=0x00000000
EndpointState=0x00000001
Activate(IAudioMeterInformation) HRESULT=0x00000000
MeteringChannels=8
HardwareSupportMask=0x00000007
```

Thirty peak samples were taken at 200 ms intervals over approximately six
seconds. Every call returned HRESULT 0 and every peak value was exactly:

```text
0.000000000
```

**Confirmed:** the frozen Windows Settings meter is not merely a presentation
defect. Core Audio's endpoint metering API itself observes zero render level on
the active default Voicemeeter VAIO endpoint during attempted playback.

**Strongly supported:** non-zero application audio is not reaching the default
VAIO render endpoint through the Windows audio-engine/session path during the
persistent failure.

This does not yet distinguish whether the application audio session is absent,
inactive/stopped, or active but producing/being rendered as zero. It also does
not by itself establish the initiating component.

Next bounded step: enumerate Core Audio audio sessions on the same default render
endpoint read-only, including session state and owning process identity. Preserve
the wedged state; do not restart services, endpoints, Voicemeeter or Windows.


## Confirmed active Chrome session with zero endpoint mix during recurrence

While the recurrent system remained wedged and the default VAIO render endpoint
continued to report zero peak, the owner enumerated Core Audio sessions through
`IAudioSessionManager2::GetSessionEnumerator`.

The default render endpoint exposed three sessions. The relevant application
session was:

```text
PID=7400
Process=chrome
State=ACTIVE
Session endpoint={0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}
```

Firefox and the system-sounds session were INACTIVE.

**Confirmed:** Windows still considers Chrome's playback session active on the
expected default Voicemeeter VAIO render endpoint while the endpoint-level Core
Audio peak remains exactly zero.

**Strongly supported:** the fault is not simply session disappearance or a
default-route change.

**Unknown:** whether Chrome's own session is producing zero/blocked samples, or
whether non-zero session audio is being lost/muted/stalled between the session
and the endpoint mix.

Next bounded step: obtain the supported per-session Core Audio peak for the
active Chrome session, read-only, while preserving the wedged state.


## Confirmed session-level zero is system-wide evidence, not a Chrome lead

The owner additionally probed the already-active Chrome Core Audio session while
the persistent recurrent failure remained present.

The session reported:

```text
State=Active
MasterVolume=1.000000000
Mute=False
IAudioMeterInformation=SUPPORTED
MeteringChannels=2
```

Thirty 200 ms session-peak samples all returned HRESULT 0 and exactly
`0.000000000`.

This result must not be interpreted as a Chrome-specific lead. Earlier canonical
stall evidence had already established that ordinary local audio files also fail
and local video playback advances only in brief bursts / very low frame rate in
the same failure mode.

**Confirmed:** an application Core Audio session can remain Active, unmuted and
at full session volume while its own meter and the endpoint meter both remain
zero during the system-wide stall.

**Confirmed:** the fault is broader than Chrome and should no longer be pursued
through application-specific session probes.

**Strongly supported:** the next useful evidence layer is system-wide Windows
audio-engine scheduling/ETW state (including DPC/ISR/CPU correlation), not
another individual playback application.

Next bounded step: verify the locally available Windows Performance Recorder
profiles and current WPR state, then capture the ongoing stalled state with the
built-in Audio and CPU profiles if available. Preserve the wedged state until
that trace is obtained.


## Confirmed WPR Audio+CPU stalled-state trace captured

While the recurrent failure remained active, the owner captured a Windows
Performance Recorder trace using the locally available built-in `Audio` and
`CPU` profiles.

WPR preflight reported no recording already in progress. The combined trace
started successfully and ran for approximately 17 seconds in memory logging
mode. Collector status during the wedged state reported:

```text
Dropped event: 0
System collector Events Lost: 0
Event collector Events Lost: 0
```

The system collector explicitly included:

```text
CSwitch
DPC
Interrupt
ReadyThread
SampledProfile
ThreadPriority
WDFDPC
WDFInterrupt
```

The event collector explicitly included the `AudioEngine` provider along with
the built-in multimedia/graphics providers from the Audio profile.

The trace stopped and saved successfully:

```text
Path:
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-staged-live-control-v0.31\InlineEQ-stall-20261204-044701.etl

Length:
223346688 bytes

SHA256:
95B47AF9B499B8B3DFE5749EC75A2B0301B3D33F258CFB05F428B2283D0ABEC5
```

**Confirmed:** a lossless ETW capture now exists for the actual recurrent
system-wide stall with kernel scheduling, DPC/ISR and Windows AudioEngine events
enabled.

This trace becomes the primary artifact for the next investigation step. Do not
infer a DPC/ISR or audiodg scheduling cause from the one aggregate ASIO deadline
miss until the ETL is analyzed.


## Confirmed DPC/ISR latency is not the stall mechanism

The owner analyzed the exact stalled-state ETL:

```text
InlineEQ-stall-20261204-044701.etl
SHA256 95B47AF9B499B8B3DFE5749EC75A2B0301B3D33F258CFB05F428B2283D0ABEC5
```

with `xperf -a dpcisr`.

The complete DPC report contained 50,522 DPC executions. The highest duration
bucket present was:

```text
>64 us and <=128 us
```

with 767 executions (1.52%). No DPC bucket above 128 us was present.

Major DPC contributors were:

```text
USBXHCI.SYS  35188
nvlddmkm.sys  8569
dxgkrnl.sys   4632
```

All remained within the same <=128 us upper bucket.

The complete ISR report contained 42,214 interrupt executions. Its highest
duration bucket was also:

```text
>64 us and <=128 us
```

with 220 executions (0.52%). No ISR bucket above 128 us was present.

The per-2-second DPC/ISR utilization distribution showed no interval above 5%
on any CPU; all reported combined intervals were <=5%.

**Confirmed:** the recurrent system-wide stall is not explained by
millisecond-class DPC or ISR execution.

**Strongly supported:** the single aggregate InlineEQ callback overrun
(1102.3 us) is not attributable to a corresponding long-running DPC/ISR in this
captured stalled interval.

The DPC/ISR hypothesis is closed for this incident.

Next bounded step: inspect the AudioEngine ETW provider from the same ETL for
engine glitch/hang/failure events. Do not collect another live trace unless the
existing ETL proves insufficient.


## AudioEngine provider extraction attempt was empty

The first provider-filtered `xperf -a dumper` extraction attempt produced:

```text
InlineEQ-stall-20261204-044701-AudioEngine.txt
```

Inspection of the complete file shows it contains only the xperf dumper schema
header: it begins with `BeginHeader` and ends with `EndHeader`, with no
runtime event rows after the header.

Therefore this extraction is **not evidence** that the Windows AudioEngine
provider emitted no events. The provider GUID supplied for that extraction did
not select runtime events from this trace/build and must not be reused without
first resolving the provider identity from the local WPR/WPT installation.

Next bounded step: query WPR's locally registered provider identities for
`AudioEngine` / Windows audio providers, then re-run the existing ETL
extraction with the exact returned provider GUID. No new runtime reproduction is
required.


## Correction - AudioEngine GUID and extraction semantics verified

The local WPR provider registry reports:

```text
a6a00efd-21f2-4a99-807e-9b3bf1d90285 : AudioEngine
ae4bd3be-f36f-45b6-8d21-bdd6fb832853 : Microsoft-Windows-Audio
```

Microsoft's documented `xperf -a dumper -provider {GUID}` syntax matches the
command used for the first extraction.

Therefore the header-only
`InlineEQ-stall-20261204-044701-AudioEngine.txt` has a narrower valid
interpretation than previously recorded:

**Confirmed:** the registered classic `AudioEngine` provider
`{a6a00efd-21f2-4a99-807e-9b3bf1d90285}` emitted no runtime event rows in
this captured stalled interval.

This does **not** establish that the broader Windows audio stack emitted no
events. The same machine separately registers `Microsoft-Windows-Audio`
`{ae4bd3be-f36f-45b6-8d21-bdd6fb832853}`, and the ETL schema also contains
newer `Microsoft.Windows.Audio.*` event families.

The prior note that the AudioEngine GUID itself was invalid is superseded.

Next bounded step: extract only `Microsoft-Windows-Audio` from the existing
ETL. No new runtime reproduction is required.


## Microsoft-Windows-Audio provider export also contained header only

The owner extracted the separately registered manifest provider:

```text
ae4bd3be-f36f-45b6-8d21-bdd6fb832853 : Microsoft-Windows-Audio
```

from the exact stalled-state ETL with `xperf -a dumper -provider`.

The complete resulting file again contains only the xperf schema header and ends
at `EndHeader`, with no runtime event rows.

**Confirmed:** neither the classic `AudioEngine` provider nor the manifest
`Microsoft-Windows-Audio` provider emitted runtime rows in this captured
interval.

This does not close Windows audio ETW analysis. The WPR collector status from the
same trace explicitly enabled TraceLogging provider
`3d2b6366-47a4-5e10-6974-e5f7de0d3f28`, which corresponds to
`Microsoft.Windows.Audio.Service`. Microsoft documents this provider as the
source of AudioDg crash/watchdog-related events.

Next bounded step: extract only
`Microsoft.Windows.Audio.Service`
`{3d2b6366-47a4-5e10-6974-e5f7de0d3f28}` from the existing ETL. No new
runtime reproduction is required.


## Confirmed Audio Service reports render stream running while meters are zero

The provider-filtered export for
`Microsoft.Windows.Audio.Service`
`{3d2b6366-47a4-5e10-6974-e5f7de0d3f28}` contains six actual runtime/state
rows after the xperf header.

The relevant render-stream state row identifies Chrome PID 7400 on the expected
default Voicemeeter VAIO render endpoint
`{0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}` with:

```text
FormatType=WAVEFORMATEXTENSIBLE
NumberOfChannels=2
SampleRate=96000
AvgBytesPerSec=768000
SubFormat={00000003-0000-0010-8000-00aa00389b71}  # IEEE float
ValidBitsPerSample=32
IsRunning=1
MinStreamChannelVolume=1.000000
```

The immediately adjacent policy-volume row reports every policy gain as
`1.000000` for the same endpoint/process.

These service-side state rows must be interpreted together with the previously
captured facts that the Chrome Core Audio session was `Active`, unmuted and at
volume 1.0 while both its session meter and the endpoint meter returned exactly
zero.

**Confirmed:** Windows Audio Service considers the expected render stream
running and fully unattenuated while no measurable audio samples are reaching
the session/endpoint meters.

**Strongly supported:** the fault is inside the shared Windows audio-engine /
render-delivery path after session creation/state accounting and before valid
sample progression reaches the endpoint mix.

This further excludes default-route change, endpoint disappearance, session
disappearance, mute/volume policy and DPC/ISR latency as explanations for this
captured recurrence.

Next bounded step: use the same ETL's CSwitch/ReadyThread/SampledProfile data to
inspect `audiodg.exe` scheduling during the captured stall. No new runtime
reproduction is required.


## No AudioDg crash/watchdog event in captured stall

The complete `Microsoft.Windows.Audio.Service` provider export contains only six
runtime/state rows: three `AudioSrvStreamState` rows and three corresponding
`AudioSrvStreamState_PolicyVolume` rows.

No `AudioDgCrash`, watchdog, glitch, failure or equivalent runtime event is
present in that provider export.

**Confirmed:** the captured recurrence is not an AudioDg crash/watchdog recovery
case. Windows Audio Service remains alive and reports the affected render stream
as running and fully unattenuated while session/endpoint meters remain at zero.

**Strongly supported:** the failure mode is a live-but-nonprogressing shared
audio-engine/render path rather than a terminated/restarted AudioDg process.

Next bounded step remains offline scheduling analysis of `audiodg.exe` from the
existing ETL's CSwitch/ReadyThread/SampledProfile data.


## Confirmed audiodg remained scheduled during captured stall

The owner generated an `xperf -a cswitch -process -thread -exc_dpcisr` report
from the exact stalled-state ETL.

The process-level report records:

```text
audiodg.exe (9028): 90511 us CPU
```

The thread-level section accounts for the same total across three threads:

```text
TID 3784:    633 us
TID 10480: 69157 us
TID 5032:  20721 us
Total:     90511 us
```

**Confirmed:** `audiodg.exe` was not completely unscheduled or globally CPU
starved during the captured failure.

This aggregate context-switch report does not identify which TID is the audio
pump, nor does it provide the temporal distribution needed to exclude long
wait/block intervals on an individual audio-engine thread.

Therefore the broader `audiodg` pump-block/wait hypothesis remains open, while
the narrower "audiodg never got CPU" hypothesis is closed.

Next bounded step: inspect sampled CPU stacks/modules for `audiodg.exe` from
the same ETL to determine whether its observed CPU time is in the audio-engine
processing path or only unrelated/control activity. No new runtime reproduction
is required.


## ETW branch closed; pivot to causal topology A/B

The final sampled-profile report from the stalled-state ETL does not show a
system-wide CPU pressure or generic low-latency scheduling problem.

Relevant observations:

```text
Idle / ntoskrnl.exe: 94.46% sampled usage

audiodg.exe samples include:
  portcls.sys
  ks.sys
  vbvoicemeetervaio64_win10.sys
  audiodg.exe
  AUDIOKSE.dll

voicemeeter8x64.exe samples include:
  AudioSes.dll
  InlineEqAsioProxy.dll
  ysusb_asio64.dll
```

Together with the prior CSwitch data, this confirms that AudioDg and
Voicemeeter were receiving CPU and that sampled execution reached the relevant
Windows audio, Voicemeeter VAIO, InlineEQ proxy and Yamaha ASIO modules while
the failure was present.

**Confirmed:** this captured recurrence is not explained by aggregate CPU load,
DPC/ISR latency, total AudioDg starvation, endpoint/default-route loss,
mute/volume policy, or ASIO callback cessation.

**Unknown:** which component first enters the live-but-nonprogressing state.

The ETW branch is therefore closed as non-discriminating. Do not spend further
owner time on additional generic trace extraction from this incident.

The next investigation must be causal, not descriptive: after recovery, run a
controlled topology A/B that changes only whether the InlineEQ proxy is in the
active Voicemeeter A1 path. The validated v0.12 binary remains the only proxy
candidate; no successor may be registered for this test.


## Investigation disposition - unresolved initiator, no indefinite recurrence gate

The recurrent whole-audio/video stall is not known to be deterministic or
reliably reproducible. Therefore absence of recurrence during any finite
observation window cannot prove that a topology is safe, and waiting for another
occurrence is not a bounded development gate.

The existing stalled-state evidence has already excluded or strongly disfavored
the following mechanisms for the captured recurrence:

- ASIO callback cessation;
- aggregate CPU saturation;
- DPC/ISR latency;
- complete AudioDg CPU starvation;
- default endpoint loss or route change;
- mute/volume attenuation;
- AudioDg crash/watchdog restart.

The initiating component remains **Unknown**. The evidence does not establish
that InlineEQ initiated the failure, and the recurrence occurred before any
v0.31 Apply/publication action.

The owner may delete the local ETL after preserving the committed derived
evidence. No further generic ETW analysis is planned for this incident.

**Disposition:** close this incident as an unresolved, non-deterministic system
integration failure. Do not require indefinite direct-Yamaha or proxy-present
observation before continuing Phase 3. If the same failure recurs later under a
clearly known topology, treat that future occurrence as new evidence and reopen
only then.


## Reopened at ASIO proxy / SDK contract boundary

The owner requested a source-level audit of the registered v0.12 proxy against
the exact Steinberg ASIO SDK subset used for the build.

The audit is recorded in `docs/asio-sdk-proxy-contract-audit-v1.md`.

Key result: the manual `IASIO` vtable matches the exact SDK, but two callback
synchronization assumptions remain unproven: deferred host processing when
`directProcess == ASIOFalse`, and recursive buffer-switch access. Both interact
directly with the proxy's post-host-callback EQ placement and deferred
`outputReady()` mechanism.

The runtime-stall initiator remains Unknown. This source audit supersedes v0.31
Apply validation as the immediate bounded task.
