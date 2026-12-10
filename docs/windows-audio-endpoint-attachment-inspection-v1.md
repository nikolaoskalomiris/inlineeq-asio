# Windows audio endpoint attachment inspection v1

Date: 2026-12-10
Status: **read-only inspection evidence. No production change authorized.**
Governing issue: GitHub Issue #17.
Reference research: `docs/voicemeeter-remote-eqapo-research-2026-12-09.md`.

This document records a direct, read-only inspection of the owner's Windows
audio endpoint state and of the published Equalizer APO source, in service of
Issue #17. It changes no source, no registry value, no service and no device.

Nothing was installed for this inspection.

## Evidence labels

- **Confirmed** - directly established by source, exact artifact identity,
  deterministic output, or owner runtime evidence.
- **Strongly supported** - multiple independent indicators agree, but the exact
  condition was not directly measured.
- **Hypothesis** - plausible explanation requiring a bounded test.
- **Unknown** - material fact not established.

## 1. Method

Two read-only probes were run on the owner's machine:

1. a registry audit of
   `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\{Render|Capture}`
   plus the protected-AudioDG and APO-registration locations;
2. a COM enumeration through `IMMDeviceEnumerator` listing every active render
   and capture endpoint, its state, its default role and its device identity.

The published Equalizer APO / Mixomo v3.0.7 source was cloned and read:

~~~text
https://github.com/Mixomo/EqAPO64_with_VST3_support
branch v3-exp
commit b3c6ef3d801e24141435eb455fe1817aa5a1e351
"## Changelog | 3.0.7 (08/12/2026)"
~~~

This supersedes the earlier conclusion in
`docs/voicemeeter-remote-eqapo-research-2026-12-09.md` that the v3.0.7
`EQAPO_VST_CHAIN` implementation was **binary-derived only** and could not be
found on any public Mixomo branch. It is now **Confirmed in public source** at
`FilterConfiguration.cpp:83` `FilterConfiguration::linkVSTChains()`, with an
`EQAPO_VST_CHAIN=0` opt-out at `FilterConfiguration.cpp:86`.

## 2. Environment (Confirmed)

~~~text
OS                    Microsoft Windows 11 Pro, build 26300, x64
Secure Boot (UEFI)    False
VBS status            2
HVCI / Memory Integ.  not running
DisableProtectedAudioDG   ABSENT (protected AudioDG at its default)
registered APO components  23 under HKCR\AudioEngine\AudioProcessingObjects
~~~

`DisableProtectedAudioDG` being absent matters: protected AudioDG is currently
**on**. Issue #17 already characterises setting it to `1` as an allowed but
consequential global change that must be transactional and reversible.

## 3. The endpoint FX state is directly reachable (Confirmed)

This is the most consequential finding of this inspection, because it lowers
the cost of Issue #17 Gates 1, 2 and 6.

Endpoint effect state is **not** buried in the `DeviceClasses` tree. It lives at:

~~~text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render\{endpoint-GUID}
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Capture\{endpoint-GUID}

    DeviceState        REG_DWORD
    FxProperties\      the effect slots
    Properties\        display metadata
~~~

Confirmed from `DeviceAPOInfo.cpp:40-42`, which defines exactly these paths, and
verified present on the owner's machine.

Consequences:

- endpoint discovery, snapshot, mutation and rollback can be done with plain
  registry access;
- the `{endpoint-GUID}` is the same identity `IMMDevice::GetId()` returns, minus
  the `{0.0.0.00000000}.` instance prefix;
- `DeviceState` bit `0x1` is `DEVICE_STATE_ACTIVE`. Equalizer APO additionally
  treats bit `0x10000000` as disabled, noting at `DeviceAPOInfo.cpp:438` that
  *"disabled devices do not actually use DEVICE_STATE_DISABLED in registry but
  0x10000000"*.

Related locations (Confirmed from `DeviceAPOInfo.cpp:36-43`):

~~~text
protected AudioDG   HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Audio
                    value DisableProtectedAudioDG
APO registration    HKCR\AudioEngine\AudioProcessingObjects
COM registration    HKCR\CLSID
~~~

## 4. Complete effect-slot contract (Confirmed)

Effect slots live under `FxProperties`, keyed by
FMTID `{d04e05a6-594b-4fb6-a80d-01af5eed7d1d}`:

| PropId | Slot |
| ---: | --- |
| 1 | LFX (legacy, pre-mix) |
| 2 | GFX (legacy, post-mix) |
| 3 | observed live on the owner's machine; not used by Equalizer APO |
| 5 | SFX (streaming effects) |
| 6 | MFX (module effects) |
| 7 | EFX (endpoint effects) |
| 11 | offload SFX |
| 12 | offload MFX |
| 13 | Multi-SFX (composite) |
| 14 | Multi-MFX (composite) |
| 15 | Multi-EFX (composite) |

Mode-gating lists use FMTID `{d3993a3f-99c2-4402-b5ec-a92a0367664b}` with the
same property ids `5/6/7/11/12`.

Enhancement state uses `{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5`
(`DeviceAPOInfo.cpp:314`).

Stream category GUIDs are taken from `ksmedia.h` and listed at
`DeviceAPOInfo.cpp:97-105`: DEFAULT, MEDIA, MOVIE, COMMUNICATIONS, SPEECH,
NOTIFICATION, FAR_FIELD_SPEECH. RAW is deliberately excluded because an app
requests it to get no effects.

## 5. Two findings that bear directly on the owner's artifact problem

Both come from Equalizer APO source comments and are therefore strong prior art
rather than InlineEQ measurements.

### 5.1 Streaming effects are mode-gated

`DeviceAPOInfo.cpp:107-115`:

> Streaming effects are mode-gated: the engine only activates an APO whose slot
> declares the mode the stream is running in. With only DEFAULT declared, a
> stream in MEDIA or COMMUNICATIONS mode (on drivers that support those modes)
> gets no effect in SFX/MFX/EFX, while LFX/GFX, which are not mode-gated, still
> process it.

It also records a failure mode worth preserving:

> declaring a mode the driver does not support can make the endpoint fail to
> start (seen on a Realtek driver with composite effects: GetMixFormat failed
> with AUDCLNT_E_UNSUPPORTED_FORMAT and the device played nothing).

**Relevance:** the owner's primary use case is browser/YouTube audio, which runs
in MEDIA mode. An EFX-only InlineEQ installation that declares only DEFAULT
could therefore be silently inaudible for exactly the workload that motivated
the feature.

The owner's live endpoints currently declare only `DEFAULT` in their SFX/MFX
mode lists.

### 5.2 Hardware offload bypasses SFX/MFX/EFX

`DeviceAPOInfo.cpp:80-85`:

> Offloaded streams (hardware offload, as Chrome requests for media playback on
> capable devices) do not pass through SFX/MFX/EFX: they run the offload stream
> and mode effects instead. Without Equalizer APO in these slots an offloaded
> stream plays without processing. LFX/GFX installations are not affected
> because legacy effects keep the endpoint from offloading.

**Relevance:** this is a second, independent reason an EFX-only design could be
bypassed for browser media. Any InlineEQ Windows placement decision must decide
explicitly whether to fill the offload slots, and must record the consequence.

## 6. Owner endpoint configuration (owner-confirmed, 2026-12-10)

Enabled render endpoints:

- **Voicemeeter Input** - default output and default PC audio
- Voicemeeter AUX - occasional browser/Twitch-alert routing
- Voicemeeter VAIO3 Input - occasional communication apps
- Speakers - JBL Charge 3 - enabled but disconnected; offered as a Bluetooth
  device for later universal-coverage testing

Disabled render endpoints: Voicemeeter In 1..5 (Extension), Line - Steinberg
UR22mkII, LU28R55 - NVIDIA High Definition Audio.

Enabled capture endpoints: Voicemeeter Out B1 (default), B2, B3, and the JBL
Charge 3 headset microphone.

Disabled capture endpoints: Voicemeeter Out A1..A5 (Extension), Line -
Steinberg UR22mkII.

**Confirmed:** the UR22mkII Windows render endpoint is **intentionally
disabled**, because Voicemeeter supplies the routing. This explains the earlier
idle-machine observation that the Yamaha had no active Windows render endpoint;
it is not a fault.

## 7. Measured live topology (Confirmed)

With YouTube playing through the accepted path:

~~~text
Browser/YouTube
  -> Windows audio engine (audiodg.exe) hosting the "Voicemeeter Input" endpoint
  -> Voicemeeter engine (voicemeeter8x64.exe)
  -> Voicemeeter mix, VAIO -> A1
  -> A1 = InlineEQ ASIO (InlineEqAsioProxy.dll, in-process)
  -> Yamaha Steinberg USB ASIO
  -> UR22mkII hardware
~~~

Owner-stated configuration: 96 kHz / 64 samples, no intermediate resampling from
the VAIO panel.

Measured and confirmed at runtime:

~~~text
voicemeeter8x64.exe            PID 3208
loaded module                  C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
backend                        Yamaha Steinberg USB ASIO
backend CLSID                  {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
backend version                65536
backend getBufferSize          min=64 max=64 pref=64 gran=0
createBuffers                  numChannels=4 bufferSize=64
EQ prepared                    96000 Hz, 64 samples, preamp -3.3 dB, 10 filters
outputChannels / entries       0,1 / 2,3
sampleType                     18 (ASIOSTInt32LSB), 4 bytes
filterMode                     EQUALIZER_APO_RBJ_Q
startup preset source          current (%LOCALAPPDATA%\InlineEQ\CurrentPreset.json)
backend latency                inLatency=224 outLatency=224 samples
~~~

`IMMDeviceEnumerator` active endpoints at the same time:

~~~text
RENDER (3)
  {0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}  Voicemeeter Input
  {0.0.0.00000000}.{6006a426-ce98-4518-a98a-09da4a3bcd7a}  Voicemeeter VAIO3 Input
  {0.0.0.00000000}.{7c5b5d94-3e30-4100-9e88-fbcdc82de2fc}  Voicemeeter AUX Input

CAPTURE (3)
  {0.0.1.00000000}.{6415af31-b7e9-46d0-9d6c-ca32405c0540}  Voicemeeter Out B1
  {0.0.1.00000000}.{6e4c6d2f-fb32-4555-b427-37455951b0b0}  Voicemeeter Out B3
  {0.0.1.00000000}.{6f99796a-1699-4ef3-a8e9-e282439d54e8}  Voicemeeter Out B2
~~~

**Confirmed:** all three active render endpoints already possess an
`FxProperties` key, currently holding **zero** effect-slot values. A store to
attach to therefore exists; whether the audio engine will instantiate an effect
APO for it is a separate question (see section 10).

**Confirmed:** the Voicemeeter endpoints are exposed as `AudioEndpoint`
class **software devices** (`SWD\MMDEVAPI\...`) with an empty PnP `Service`,
backed by a single kernel driver:

~~~text
VB-Audio Voicemeeter VAIO     PNPClass=MEDIA   Service=VBVoicemeeterVAIOMME
vbvoicemeetervaio64_win10.sys version 3.4.1.7
~~~

The many `vbaudio_*_*.sys` files in the same folder all report version
`6.1.7600.16385` and are legacy carry-over, not the active driver.

## 8. Corrected component placement for the two products

The owner asked for the exact placement of each Equalizer APO component. It is
now established from source rather than inference.

### Equalizer APO with Voicemeeter

~~~text
Browser/YouTube
  -> audiodg.exe hosts the "Voicemeeter Input" endpoint
       (Equalizer APO installs NO APO here for the VAIO path)
  -> Voicemeeter engine mixes and routes VAIO -> A1
  -> A1 output-insert callback across the Voicemeeter Remote API
  -> VoicemeeterClient.exe        (separate process)
  -> Equalizer APO FilterEngine
  -> callback return into Voicemeeter
  -> Yamaha Steinberg ASIO (A1)
~~~

Confirmed from `VoicemeeterClient/VoicemeeterClient.cpp`: the client
`LoadLibrary`s `VoicemeeterRemote64.dll` from the Voicemeeter install directory,
resolves `VBVMR_*` by name, registers `VBVMR_AUDIOCALLBACK_OUT`, and processes
inside `VBVMR_CBCOMMAND_BUFFER_OUT`. `DeviceAPOInfo.cpp:337` shows Voicemeeter
outputs are handled by a synthetic `VoicemeeterAPOInfo::prependInfos()` path,
not by the ordinary device-APO attach.

So **`audiodg.exe` is in the chain, but Equalizer APO's processing is not there.**
It happens downstream of Voicemeeter's mix, at the A1 insert.

Additional per-callback cost confirmed in that source: with Potato
(`vmType == 3`) the client creates up to **five** `FilterEngine` instances;
`isBufferSilent()` scans all eight channels of a bus every callback; and every
unselected bus still receives eight `memcpy` operations. With only A1 selected
that is 32 full-bus copies per callback of pure overhead.

### InlineEQ

~~~text
Browser/YouTube
  -> audiodg.exe hosts the "Voicemeeter Input" endpoint
       (InlineEQ has no APO here today)
  -> Voicemeeter engine mixes and routes VAIO -> A1
  -> A1 = InlineEQ ASIO          (in-process, no process boundary)
  -> Yamaha Steinberg ASIO
~~~

**Confirmed:** InlineEQ removes the `VoicemeeterClient.exe` process hop
entirely. That is the structural difference behind the owner's observation that
the InlineEQ path is clean at 64 samples where the Equalizer APO path was not.

An InlineEQ Windows APO would sit at the **endpoint**, upstream of Voicemeeter's
mix - a semantically different placement from Equalizer APO's A1 insert.

## 9. Live InlineEQ runtime telemetry (Confirmed)

Read from the running proxy through
`Local\InlineEQRuntimeStatusControl_v1`:

~~~text
streamActive            1
requestedEnabled        1
appliedEnabled          1
callbackCount           5180406
callbackAverageUs       106.593
callbackMaximumUs       666.400
callbackDeadlineUs      666.667
callbackMaximumLoadPercent 99.96
callbackDeadlineMisses  0
callbackBankSwitches    0
callbackStateResets     0

callbackPreHostAverageUs    0.322   max 325.700
callbackHostAverageUs     106.204   max 665.800
callbackPostHostAverageUs   0.068   max 150.800
callbackCommitAverageUs     4.688   max 320.000

callbackOutputReadyActiveCommit  5180406
callbackReturnAlreadyCommitted   5180406
callbackReturnCommitNow                0
callbackReturnDeferred                 0
~~~

Two observations worth recording, neither of which is a defect:

1. **The dominant cost is the forwarded host callback, not InlineEQ.**
   Host-inclusive time averages 106.204 us of the 106.593 us whole callback;
   InlineEQ's own commit averages 4.688 us, about 4.4 percent. This is consistent
   with the v1.0.2 attribution roadmap and confirms the accepted baseline still
   holds on this machine.

2. **The observed maximum is close to the deadline.** One callback reached
   666.400 us against a 666.667 us deadline, a maximum load of 99.96 percent,
   with zero misses across 5,180,406 callbacks. The maximum is dominated by
   host-inclusive time (665.800 us). This is a single-session maximum
   observation, not a distribution, and it does not contradict any accepted
   gate. It is recorded because it bounds how much additional realtime work an
   InlineEQ Windows path could absorb on this topology.

## 10. What remains Unknown

These must not be promoted to conclusions by this inspection.

- **Unknown:** whether the Windows audio engine will instantiate an unsigned
  effect APO for a `SWD\MMDEVAPI` software-device endpoint at all. The presence
  of an `FxProperties` key is necessary but not sufficient.
- **Unknown:** whether browser media on this machine is hardware-offloaded, and
  therefore whether SFX/MFX/EFX slots would be bypassed in practice.
- **Unknown:** which processing modes the Voicemeeter endpoints' driver
  declares, since their mode lists are currently empty.
- **Unknown:** whether an APO on the VAIO input endpoint is the correct
  *product* semantic for the owner, given Voicemeeter's internal routing and the
  owner's pre-fader/insert observations. This is a placement question, not a
  feasibility question.
- **Unknown:** the protected-content consequences of setting
  `DisableProtectedAudioDG=1` on this machine.

## 11. Proposed next bounded gate

Consistent with Issue #17 pass 6, the next step should be the cheapest
measurement that can falsify the placement idea, on one endpoint, reversible.

1. Snapshot the full pre-change state of one **disposable, non-ASIO** endpoint
   - the JBL Charge 3 is the natural candidate, being a different device family
   from the accepted Yamaha path and currently disconnected.
2. Build a **neutral pass-through** InlineEQ APO with `GetLatency() == 0`.
   No EQ yet.
3. Attach it to that one endpoint and determine whether the engine loads it.
4. Record whether it is bypassed by hardware offload for browser media.
5. Restore exact state, including key existence, values, types, owner and DACL.

The accepted v1.0.3 ASIO path stays untouched throughout, and the UR22mkII is
not used as the first mutation target.

Only after that gate reports a load result should the placement semantic
(VAIO input versus another placement) be decided.

## 12. Third-party artifact identities recorded

Per the repository's third-party evidence policy, identities are recorded
without redistributing the binaries.

~~~text
Voicemeeter Potato            version 3.1.2.2
voicemeeter8x64.exe           FileVersion 3.1.2.2
VoicemeeterRemote64.dll       FileVersion 1.1.2.2
                              bytes 192872
                              SHA256 6C108F99C955EC963702DBA37739D70C31C9CE4D77758B312C0233A1F435F4FB
~~~

The `VoicemeeterRemote64.dll` identity matches the one already recorded in
`docs/voicemeeter-remote-eqapo-research-2026-12-09.md`, confirming the same
artifact is under test.

~~~text
VB-Audio Voicemeeter VAIO     PNPClass MEDIA, Service VBVoicemeeterVAIOMME
vbvoicemeetervaio64_win10.sys version 3.4.1.7
~~~

~~~text
Mixomo EqAPO64_with_VST3_support
branch v3-exp
commit b3c6ef3d801e24141435eb455fe1817aa5a1e351
~~~