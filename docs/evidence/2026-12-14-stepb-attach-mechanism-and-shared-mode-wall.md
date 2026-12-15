# Step B evidence - attach mechanism confirmed; shared-mode wall blocks the load question

Date: 2026-12-14 (session ~21:00 2026-12-13 through ~04:30 2026-12-14 local)
Governing issue: #17. Plan: `docs/windows-apo-roadmap-v1.md`.
Target: JBL Charge 3 render endpoint `{a241e400-aaa6-4120-8bb8-d67542198560}`,
SFX slot 5, neutral pass-through APO CLSID
`{9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}`.

This session resumed from the previous agent's stop point recorded in
`C:\dev\apply.log`: the FxProperties write failed with "Requested registry
access is not allowed" and the session ended while experimenting with
ownership mechanisms. Per owner direction, the Equalizer APO mechanism was
followed rather than a new invention: `helpers/RegistryHelper.cpp`
(`takeOwnership`, `makeWritable`, `writeValue`) and
`DeviceAPOInfo.cpp` (`install()`, `mergeProcessingMode`, offload-slot rules,
`testAPOInstallation`, `ServiceHelper::restartService`) from the mixomo
reference.

## Confirmed - the previous blocker was the .NET registry provider, not the key security

- The endpoint key and its `FxProperties` child are owned by **SYSTEM**
  (`O:SY` in the captured SDDL). The DACL gives service SIDs broad access on
  the key itself; the Administrators (BA) entries are inherit-only or narrow.
- The previous session's failure came from `New-ItemProperty` (the .NET
  registry provider). Raw Win32 from the same elevated context works directly:
  `RegOpenKeyExW(KEY_SET_VALUE | KEY_WOW64_64KEY)` + `RegSetValueExW` wrote
  slot 5 on the **first attempt**, `rc=0x00000000`. The EQAPO
  `takeOwnership`/`makeWritable` pair was therefore not needed here; it is
  ported exactly and retained in the tooling as the fail-closed fallback
  (attempt write -> on ACCESS_DENIED -> takeOwnership+makeWritable on the
  endpoint key -> retry -> on ACCESS_DENIED again -> same pair on
  FxProperties itself -> retry).
- `reg.exe add` to the same key fails with "Access is denied": reg.exe opens
  with `KEY_WRITE`, which the DACL denies, while `KEY_SET_VALUE` alone is
  granted. The access check is mask-specific; this is further evidence the
  EQAPO raw-Win32 path is the correct one to keep.

## Confirmed - the attach is persistent, saved and reversible

- Slot 5 `{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},5` now holds the InlineEQ
  CLSID, replacing the driver's `{C9453E73-8C5C-4463-9984-AF8BAB2F5447}`.
  The original is preserved in the snapshot and in
  `C:\dev\jbl-apo-snapshot.json` (previous session) and
  `C:\dev\jbl-apo-stepb-snapshot.json` (this session).
- This session's snapshot is **byte-exact**: every FxProperties value as
  name + registry type + raw bytes (base64), plus owner+DACL **SDDL** for
  both the endpoint key and the FxProperties key, captured with raw
  `RegGetKeySecurity` +
  `ConvertSecurityDescriptorToStringSecurityDescriptorW`. The previous
  session's snapshot could not capture security (owner "<unreadable>",
  0 ACL entries) because the .NET `RegistryKey.GetOwner` path threw
  `PropertyNotFoundException`. That gap is closed.
- Restore path implemented and not yet exercised: values byte-exact, extra
  values deleted, SDDL restored (FxProperties first, then the endpoint key),
  conditional unregister, service restart, then re-capture and compare
  (`POSTROLLBACK_STATE_MATCH`).
- An A/B test detached (restored `{C9453E73}`) and re-attached
  (`{9F2C5D73}`) via the same raw write; both `rc=0x00000000`.

## Confirmed - Equalizer APO precondition handling on this endpoint (computed, not assumed)

- **Mode gating:** slot-5 mode list `{d3993a3f-99c2-4402-b5ec-a92a0367664b},5`
  holds `{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}` (DEFAULT) only. The Equalizer
  APO wanted list (driver original + every mode the driver declares anywhere +
  DEFAULT) equals the current list, so `mergeProcessingMode` is a **no-op**
  here. No mode value was written.
- **Offload slots 11/12:** absent. Equalizer APO fills them only over a
  driver-supplied legacy offload effect; none exists, so they stay untouched.
- **fxTitle** `{b725f130-47ef-101a-a5f1-02608c9eebac},10` = "Microsoft Audio
  Home Theater Effects": Equalizer APO writes this only when it creates
  FxProperties; the key exists, so it is left alone.
- **disable-enhancements** `{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5`:
  absent; nothing to delete.
- **Registration** verified current (Equalizer APO `checkAPORegistration`
  semantics): `HKCR\AudioEngine\AudioProcessingObjects\{CLSID}` present,
  `HKCR\CLSID\{CLSID}\InprocServer32` resolves to the built
  `InlineEqApoV040.dll` (138240 bytes). `DllRegisterServer` was not re-run.

## Confirmed - two interop defects found and fixed in the Step B tooling

1. **`[ComImport]` interfaces without
   `InterfaceType(ComInterfaceType.InterfaceIsIUnknown)`** return S_OK with
   degenerate out-marshalled pointers (null device / empty id). Isolated by
   `C:\dev\mincom-repro.ps1`: variant without the attribute -> NULL device;
   variant with it -> live device, state ACTIVE. This silently defeated the
   previous session's COM-based validation attempts and this session's first
   verification runs. All four interfaces in the tooling now carry the
   attribute.
2. **WAVEFORMATEXTENSIBLE layout:** SubFormat is at offset **24**
   (WAVEFORMATEX 18 bytes + Samples union 2 bytes @18 + dwChannelMask 4 bytes
   @20), and within the GUID: Data1@24, Data2@28, Data3@30, Data4@32. The
   first two parsing attempts read @18/@26/@28/@30 and produced a garbled
   GUID. The JBL mix format now parses correctly:
   `0xFFFE/2/44100/32 sub=00000003-0000-0010-8000-00aa00389b71`
   (IEEE float), validBits=32, channel mask 0x3.

Also confirmed by a standalone csc-built probe (`StepBComTest.exe`):
`GetDevice` with the constructed id returns the live device (state ACTIVE),
and the JBL held Console/Multimedia/Communications default roles at that
moment. `GetDefaultAudioEndpoint` can return S_OK with a null device while
the endpoint is transitioning; the tooling now fails closed with a clear
message instead of an NRE (the previous session's NRE had this exact cause).

## Confirmed - the shared-mode wall (current blocker for AUDIODG_LOAD)

`IAudioClient::Initialize(SHARED, ...)` and even
`IsFormatSupported(SHARED, mixFormat)` fail on **every** active render
endpoint with `0x88890008` = `AUDCLNT_E_UNSUPPORTED_FORMAT`, closest match
NULL:

| Endpoint | Effects in FxProperties | isFmt(SHARED) | init(SHARED) | init(EXCLUSIVE) |
| --- | --- | --- | --- | --- |
| Voicemeeter Input `{04688b97}` | 0 values | 0x88890008 | 0x88890008 | S_OK |
| Voicemeeter VAIO3 `{6006a426}` | 0 values | 0x88890008 | 0x88890008 | S_OK |
| Voicemeeter AUX `{7c5b5d94}` | 0 values | 0x88890008 | 0x88890008 | S_OK |
| JBL Charge 3 `{a241e400}` | driver+InlineEQ | 0x88890008 | 0x88890008 | 0x88890004 |

Exclusions established today (each by direct measurement):

- **Not the InlineEQ APO:** detach/reattach A/B, identical results.
- **Not endpoint effects:** the three Voicemeeter endpoints have zero effect
  values and fail identically.
- **Not `DisableProtectedAudioDG`:** probed with the value 0 and 1, each
  after a clean EQAPO-order restart of both audio services; identical.
- **Not the calling context:** elevated and scheduled-task contexts identical
  (the task also reported elevated, so this exclusion is weaker than the
  others).
- **Not a stale service state:** clean restart in Equalizer APO
  `ServiceHelper` order (stop dependents, stop Audiosrv, start Audiosrv,
  start AudioEndpointBuilder, 12 s settle) did not change anything.
- **Not a crash:** no audiodg/WER entries in the Application log, no System
  audio errors in the last hour. A `SoundPlayer.PlaySync()` tone completed
  without exception but **audiodg never started** - shared-session creation
  fails before audiodg exists.
- **Service health:** MMCSS RUNNING (kernel driver), Audiosrv RUNNING as
  NT AUTHORITY\LocalService depending on AudioEndpointBuilder, RpcSs
  RUNNING, no CBS/WU reboot pending.

Machine: Windows 11 Pro 10.0.26100.10068, booted 2026-12-13 14:46, uptime
~13.5 h at diagnosis time.

**Strongly supported:** the audio engine is in a degraded state that a reboot
clears. This matches the machine's documented audio-stack history (the
Voicemeeter endpoint stall was CLOSED only in the sense that "only a reboot
recovers"; see
`docs/voicemeeter-endpoint-stall-investigation-v1.md`).
**Not yet Confirmed:** the reboot fix - it is the next owner action.

Consequence for Step B: while shared mode is broken, no stream can open on
any endpoint, the endpoint effect graph cannot be built, and the
"does audiodg load the unsigned APO" question cannot be answered. The attach
itself is proven and inert (no shared sessions exist to trigger it). The
JBL currently holds the default roles again (observed mid-session), so the
post-reboot probe needs no owner setup beyond the reboot itself.

## Current machine state (end of this session)

~~~text
slot 5 {d04e05a6},5        = {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}  (attached)
APO registration           = current (CLSID + AudioProcessingObjects + InprocServer32)
DisableProtectedAudioDG    = 1   (restored after the DG=0 probe)
pre-attach snapshot        = C:\dev\jbl-apo-stepb-snapshot.json (byte-exact + SDDL)
JBL endpoint               = ACTIVE, default roles observed mid-session
audiodg                    = not running (no shared sessions possible)
shared-mode rendering      = broken system-wide (0x88890008 on all endpoints)
exclusive-mode rendering   = works on the three Voicemeeter endpoints
~~~

Step B tooling (all in `C:\dev`, outside version control, per the established
helper convention):

| File | Purpose |
| --- | --- |
| `apo-jbl-eqapo-attach.ps1` | snapshot / -Apply / -Verify / -Restore with the EQAPO mechanism; byte-exact + SDDL rollback |
| `apo-ab-diag.ps1` | detach/reattach A/B |
| `init-diag.ps1`, `init-diag2.ps1`, `init-diag3.ps1`, `init-diag4.ps1` | Initialize/IsFormatSupported probes, clean-restart test |
| `diag5-probe.ps1`, `diag5-battery.ps1` | DG-value and context battery |
| `mincom-repro.ps1` | InterfaceType isolation |
| `StepBComTest.cs/.exe`, `MmDeviceProbe.cs/.exe` | standalone COM probes |

## Next steps, in order

1. Owner reboots; confirm ordinary audio returns and note whether audio was
   working before the reboot (establishes when the degradation started).
2. Re-run `apo-jbl-eqapo-attach.ps1 -Verify`: endpoint validation plus the
   direct tone render answers **AUDIODG_LOAD** - the Step B make-or-break
   question.
3. Owner listens to the JBL during/after the tone: **NEUTRAL_AUDIO**.
4. Browser media observation for the hardware-offload question (Step B Q3).
5. `-Restore` and record **POSTROLLBACK_STATE_MATCH**.
6. Record the closed Step B result on Issue #17 and in `docs/`; only then
   decide Step C placement work per device family.

If the reboot does **not** restore shared mode, the next diagnostic is the
format matrix (hand-built PCM16/float EXTENSIBLE formats through
IsFormatSupported) before any deeper engine investigation.

---

# Post-reboot update (same day, evening session)

## Confirmed - the reboot did NOT clear the shared-mode failure, and the
## "wall" was largely a probe artifact

After the reboot the same probes failed identically (0x88890008 on every
endpoint for the mix format). Owner evidence: before the reboot, audio had
worked and stopped during the previous session's test sequence; after the
reboot, music plays through Voicemeeter Input while the JBL stays silent.
The owner did not change the default device; the JBL remains the Windows
default.

The format matrix (`C:\dev\fmt-matrix.ps1`) then showed the shared-mode
failure is **format-specific, not endpoint-wide**:

| Format tested | JBL Charge 3 | Voicemeeter Input |
| --- | --- | --- |
| PCM16 44100 | **S_OK, session renders** | 0x88890008 |
| PCM16 48000 | 0x88890008 | 0x88890008 |
| EXTENSIBLE float 44100 | 0x88890008 | 0x88890008 |
| EXTENSIBLE float 48000 | 0x88890008 | 0x88890008 |
| the endpoint's own mix format | 0x88890008 | 0x88890008 |

Exclusive-mode Initialize succeeds on the three Voicemeeter endpoints and
fails on the JBL (0x88890004). The owner's music path through Voicemeeter
Input therefore cannot be a shared-mode session with these formats; its
exact API path (exclusive vs legacy) is owner evidence still outstanding.

## Confirmed - the JBL shared-format list is NOT narrowed by the InlineEQ APO

Format A/B (`C:\dev\format-ab.ps1`): slot 5 detached (driver's `{C9453E73}`
restored, Audiosrv restarted) and re-attached (`{9F2C5D73}`, restarted).
The per-format matrix is **identical in both states**: only PCM16-44100 is
accepted in shared mode; closest match is NULL for everything else. The
narrow list is this endpoint's normal state on this machine.

**Consequence for the owner's JBL silence:** any app that cannot negotiate
44.1 kHz 16-bit PCM on this endpoint gets no session. This is independent of
the InlineEQ attach and predates it.

## Confirmed - two defects kept the engine from loading the APO; both fixed

1. **Incomplete registration metadata.** The hand-written
   `AudioProcessingObjects\{CLSID}` key carried only `(Default)` +
   `FriendlyName`. Microsoft's own system APOs (e.g. `{C9453E73}` "WM audio
   LFX APO") and Equalizer APO publish a canonical 12-value set there:
   FriendlyName, Copyright, MajorVersion, MinorVersion, Flags (=13 for both
   MS and EQAPO = INPLACE | FRAMESPERSECOND_MUST_MATCH | BITSPERSAMPLE_MUST_MATCH),
   Min/MaxInputConnections, Min/MaxOutputConnections (=1), MaxInstances
   (=-1), NumAPOInterfaces (=1), APOInterface0 (=`{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}`
   = IAudioProcessingObject - the same IID both publish). The engine reads
   this metadata from the registry; without the interface list it silently
   skips the APO. Observed directly: during a live shared session the
   neighbouring slot's WM effect loaded (`WMALFXGFXDSP.dll` in audiodg) while
   the InlineEQ DLL never did.

   **Fix (the Equalizer APO way):** `EqualizerAPO/DllMain.cpp` calls
   `RegisterAPO(properties)` / `UnregisterAPO`. Those are declared extern in
   `audioenginebaseapo.h` and **implemented in the SDK's
   `audiobaseprocessingobject.lib`** - a static library that ships with the
   Windows SDK next to the headers (55 sections, real code, defines
   RegisterAPO/UnregisterAPO/CBaseAudioProcessingObject). The earlier phase 6
   note that the implementation "lives in the WDK" was wrong; phase 6 simply
   never linked the library. The phase 6 tree now links it (plus
   `legacy_stdio_definitions`, which provides the `_vsnwprintf` that
   `aporegistration.obj` references), declares `IAudioProcessingObject` with
   Flags=13 exactly as Equalizer APO and Microsoft do, and
   `DllRegisterServer`/`DllUnregisterServer` call `RegisterAPO`/`UnregisterAPO`.
   After `regsvr32`, the registered key matches the canonical structure value
   for value.

2. **Path ACL: audiodg runs as LOCAL SERVICE and could not reach the DLL.**
   `audiodg.exe` runs in session 0 as `NT AUTHORITY\LOCAL SERVICE`. The dev
   tree `C:\dev\inlineeq-asio` grants only SYSTEM/Administrators/SoR - the
   inherited `Users:(RX)` stops at `C:\dev`. LoadLibrary from audiodg therefore
   failed and the engine silently continued without the effect (the neighbouring
   slot's effect lives in System32 and loads fine).

   **Fix for the research run:** the built DLL was copied to
   `C:\ProgramData\InlineEQ\InlineEqApoV040.dll` (inherits `Users:(RX)`) and
   `InprocServer32` repointed there via `regsvr32` on the copy. The shipping
   NSIS layout (`C:\Program Files\InlineEQ`) already satisfies this; the step
   is recorded in the phase 6 README. A product decision for Step D/H: the
   install location must be readable by LOCAL SERVICE, and any future
   dev-tree live testing must keep that in mind.

## Confirmed - AUDIODG_LOAD=PASS (Step B make-or-break question answered)

With the canonical registration and the readable DLL location, a shared
PCM16-44100 session on the JBL produced:

~~~text
getDevice=0x00000000 state=1 activate=0x00000000
init(SHARED,PCM16-44100)=0x00000000 getService=0x00000000 bufferFrames=4410
start=0x00000000 framesWritten=132300 stop=0x00000000
inlineEqLoaded=True pid=12300 C:\ProgramData\InlineEQ\InlineEqApoV040.dll
  (at 1024/132300 frames)
audiodg module list includes InlineEqApoV040.dll
~~~

**The Windows audio engine loads the unsigned InlineEQ APO attached to the
JBL Charge 3 SFX slot and processes the live session through it.** Build
gate: phase 6 rebuild clean, offline contract probe 14/14 PASS,
new DLL SHA256 E792B4780521B9673D07634249402A8033D109E8081A7F9B460A8D0C26B0BD0F
(before the ProgramData copy; the copy is byte-identical).

## Still open for Step B

- **NEUTRAL_AUDIO:** owner listening test - the 3 s 1 kHz tone was rendered
  through the session; whether it was audible from the JBL and transparent
  needs the owner's ears.
- **Hardware offload / browser media:** the browser's shared-session format
  on this endpoint must be observed; the narrow shared list suggests browser
  audio may not open a session at all on the JBL regardless of offload.
- **Owner audio-path evidence:** which app/mode plays "music through
  Voicemeeter Input" (exclusive vs shared vs legacy), and whether YouTube
  audio ever came out of the JBL speaker itself before the previous session.
- `-Restore` + POSTROLLBACK_STATE_MATCH once the listening test closes.

## Current machine state (end of this session)

~~~text
slot 5 {d04e05a6},5        = {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}  (attached)
InprocServer32             = C:\ProgramData\InlineEQ\InlineEqApoV040.dll
AudioProcessingObjects     = canonical 12-value set (RegisterAPO)
DisableProtectedAudioDG    = 1
pre-attach snapshot        = C:\dev\jbl-apo-stepb-snapshot.json
JBL shared-format list     = PCM16-44100 only (unchanged by the attach)
repo working tree          = phase 6 CMakeLists.txt + InlineEqNeutralApo.cpp
                             modified, uncommitted pending this record
~~~

---

# Owner clarifications and live verification (2026-12-15, early morning)

## Owner-provided evidence (highest in the source-of-truth hierarchy)

1. **"Potato" in the historical notes is the Voicemeeter app itself** -
   "Voicemeeter Potato x64". It is not a separate application. Older
   records such as "stop Potato" mean restarting Voicemeeter.
2. **The owner's working audio chain after the reboot:**
   `browser -> Voicemeeter Input -> InlineEQ ASIO -> Yamaha Steinberg ASIO
   -> UR22mkII output`. Voicemeeter operates in Swift engine mode with
   exclusive WASAPI, but audio still passes through ASIO. The JBL and the
   UR22mkII are two separate hardware devices; the music was audible
   through the UR22mkII path, not the JBL.
3. **The probe tone was heard:** the owner heard an audio/video cut that
   changed to the JBL and a test tone afterwards, during the tone/A-B test
   window. The JBL output path therefore works end to end.
4. **A local .mp3 played correctly through the actual JBL Charge 3.**
5. **The browser needed its own restart:** after closing and reopening the
   browser, its audio also played correctly through "Speakers (JBL Charge
   3)". Owner reasoning: the browser had held the old Voicemeeter Input
   path and needed a restart to rebind.
6. Current state per the owner: listening through the JBL Charge 3; Chrome
   appears not to reflect endpoint/APO state without a browser restart.

## Confirmed by live verification (same session)

While the owner was listening through the JBL:

~~~text
audiodg pid=12168 (started 01:11:40, cpu 294 s) modules include:
  InlineEqApoV040.dll  C:\ProgramData\InlineEQ\InlineEqApoV040.dll
  WMALFXGFXDSP.dll     (the slot-6 WM effect)
default render roles: Console / Multimedia / Communications
  = {a241e400-aaa6-4120-8bb8-d67542198560} (JBL), state=1 all three
slot 5 = {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}, DeviceState=1
~~~

**The engine instantiates the InlineEQ APO in the JBL effect graph during
the owner's live listening session.**

## Cause of the browser sticking - established from the Equalizer APO source

- EQAPO's apply/verify model is: write the registry, then
  `ServiceHelper::restartService("AudioSrv")`, then a per-device test with
  install-mode fallback (`DeviceTestThread::run` restarts the service at the
  start and again after every install-mode retry). A source-wide grep found
  **no** WM_SETTINGCHANGE, broadcast, or IAudioPolicyConfig notification
  mechanism anywhere in EQAPO. EQAPO does nothing beyond the service restart
  to make running apps notice a change.
- The service restart invalidates existing sessions - that is the "cut" the
  owner heard. Apps then rebind on their own schedule. Chrome's audio
  service caches its output device; when it rebinds while the Bluetooth
  endpoint is still reconnecting after the restart, it fails over to another
  device (Voicemeeter Input) and keeps it until Chrome itself restarts. That
  is the sticking. Equalizer APO's model has the same property; the browser
  restart is Chrome's own re-enumeration, not a defect of the attach.
- **Mitigation now built into the attach tooling** (the EQAPO device-test
  model applied to the settle window): after the service restart, the tool
  polls until the target endpoint reports ACTIVE (up to 30 s) before the
  change is considered settled, so apps rebindng during the window see a
  healthy default device instead of failing over.
- **Mode-gating caveat for Chrome specifically:** whether a given stream
  calls our APO's `APOProcess` depends on the stream's processing mode
  versus the slot's declared mode list; the JBL slot-5 list declares
  DEFAULT only. LFX/GFX are not mode-gated (Equalizer APO prior art). Per
  stream applicability is Step C placement work; the neutral APO is
  audibly identical either way in the meantime.

## NEUTRAL_AUDIO status

- Preliminary positive: the probe tone was audible from the JBL (owner), and
  the owner's .mp3/music playback through the JBL with the APO loaded is
  reported clean.
- Formal gate still pending: an A/B listening test (attached versus the
  restored driver-original state), the browser/hardware-offload observation,
  and the proven `-Restore` (POSTROLLBACK_STATE_MATCH).

---

# Owner Q&A - install-time semantics and research vs product deployment
# (2026-12-15, before the owner's work day)

## Q1: does an endpoint report ACTIVE only while audio plays / audiodg runs?

**No.** `IMMDevice::GetState` reports the endpoint's activation state
(connected + enabled), owned by the device stack and AudioEndpointBuilder.
It is independent of playback and of audiodg's lifecycle. Record evidence
from this machine: state=1 was read for the JBL while audiodg was not
running (the `-Verify` runs printed `<audiodg not running>` next to
successful state reads; the diag4 sequence printed "audiodg NOT running
after tone" and the immediately following COM probes succeeded on every
endpoint). audiodg is on-demand: it starts with the first session and exits
when idle, and it loads APOs when the effect graph is built - AUDIODG_LOAD=
PASS was observed with freshly started audiodg instances (the pid changed
across restarts and the load was seen inside the new instance).

**Install-time consequence for a new user (everything closed at install):**
registration, endpoint attachment and the audio-service restart are the
durable preconditions; the APO takes effect when the first session is built
on that endpoint - i.e. at the first playback. No playback is required at
install time, and an idle machine does not make the APO "silently fail".
Silent failure occurs only on the defects proven here (registration
metadata, path ACL). If the target device is absent or powered off at
install time, the settle-wait reports a WARNING by design (non-fatal) and
the attachment still takes effect when the device returns and a session is
built.

## Q2: does the self-deploying registration mirror the final product?

**The mechanism is identical; only the directory differs.**

- Research: `C:\ProgramData\InlineEQ\` stands in for the install directory
  because the build tree lives under `C:\dev\inlineeq-asio`, whose ACLs
  (SYSTEM/Administrators/SoR only) block audiodg's LOCAL SERVICE. `C:\dev`
  is this research checkout and does not exist in the product.
- Product: `%ProgramFiles%\InlineEQ ASIO\`
  (`docs/installer-lifecycle-v1.md`). Program Files inherits `Users:(RX)`,
  so audiodg can read the registered DLL there without any special handling.

What the shipping installer (Step D/H) must do - every piece already proven
here:

1. place the APO DLL in the product install directory (LOCAL SERVICE
   readable);
2. author `InprocServer32`/`ThreadingModel` and the canonical 12-value
   `AudioProcessingObjects` set via `RegisterAPO`, transactionally and in
   the reviewed direct-registry style (not via a runtime regsvr32);
3. attach the endpoint `FxProperties` slot with the Equalizer APO mechanism
   (saved originals, mode-list merge, offload-slot rules);
4. restart the audio service and wait for the endpoint to report ACTIVE
   (the settle-wait);
5. re-assert and verify `DisableProtectedAudioDG` on every install, repair
   and upgrade (roadmap section 4.1).

The research tool's ProgramData path is a stand-in for the installer's own
directory variable. A deterministic Step H gate should assert that the
registered `InprocServer32` path is readable by LOCAL SERVICE, so the ACL
defect proven here can never regress silently.

---

# Step B CLOSED - 2026-12-15 evening (owner present)

## NEUTRAL_AUDIO=PASS (owner's ears)

Protocol: State A = attached (InlineEQ neutral APO in slot 5). The owner
played YouTube through Chrome to the JBL Charge 3 and noted the audio.
State A observability captured during playback: audiodg pid 12168 actively
processing (CPU 382 s -> 807 s) with `InlineEqApoV040.dll` and the slot-6
`WMALFXGFXDSP.dll` loaded in the live effect graph; all three default render
roles = the JBL, ACTIVE.

State B = `-Restore` (driver-original `{C9453E73}` back in slot 5, endpoint
security verified at snapshot state). The owner played the same video and
reported: **"It sounds identical. No difference. Audio and video still
playing on YouTube after rollback through JBL Charge 3."**

The neutral pass-through APO is transparent in its position relative to the
pre-InlineEQ baseline. Chrome rebound to the JBL after the restore's service
restart without sticking (the settle-wait saw the endpoint ACTIVE in ~1 s).

## POSTROLLBACK_STATE_MATCH=PASS (first formal rollback proof)

The `-Restore` run restored all 7 FxProperties values byte-exact and verified
owner SID + DACL against the snapshot: `POSTROLLBACK_STATE_MATCH=PASS`.

Tool defect found and fixed during this run: the first `-Restore` attempt
died at `SetSddl` with ACCESS_DENIED (0x5) opening FxProperties for
WRITE_OWNER|WRITE_DAC - the original narrow DACL permits KEY_SET_VALUE (so
the attach's raw write succeeded and never modified the SD) but not the SD
write. The restore now **skips a key whose current SDDL already equals the
snapshot** and applies the Equalizer APO `takeOwnership`+`makeWritable`
mechanism only when the SD genuinely differs. The Step D/H installer must
inherit this semantic: saving the original SD is only writable back through
the ownership/DACL mechanism when the attach actually changed it.

## Re-attach and AUDIODG_LOAD re-verification

`-Apply` re-attached (slot 5 = `{9F2C5D73}`, fail-closed snapshot check
passed, registration current, deployed copy hash-identical to the build
tree). The re-attach's service restart invalidated the owner's still-playing
session; Chrome rebound and the fresh audiodg (pid 7904) loaded
`InlineEqApoV040.dll` + the slot-6 WM effect into the live graph **before
the tone probe ran** - the engine instantiates the APO for real playback,
not only for synthetic probes.

The attach tool's tone probe initially reported a false negative because it
negotiated the endpoint's EXTENSIBLE float mix format, which this JBL
rejects in shared mode (0x88890008). Fixed: the probe now negotiates like a
real app - mix format first, then hand-built PCM16-44100/48000. The fixed
probe rendered a full 3 s tone (132300 frames) and reported
**AUDIODG_LOAD=PASS** (module observed at frame 1024/132300 and resident
after). Known artifact: `Test-EndpointStart`'s mix-format Initialize still
reports ENDPOINT_START=FAIL on this endpoint; the authoritative load
verification is the tone probe. Give Test-EndpointStart the same fallback in
the Step C tooling pass.

## Browser media / hardware offload (Step B question 3) - answered

The APO was loaded in the live effect graph during the owner's YouTube
(browser media) playback on this Bluetooth endpoint. An offloaded stream
does not traverse SFX/MFX/EFX (Equalizer APO prior art), so the observed
instantiation means browser media on the JBL Charge 3 is **not**
hardware-offloaded on this machine and passes through the endpoint effect
path where the InlineEQ APO sits. Caveat carried to Step C: per-stream
`APOProcess` invocation remains subject to mode gating (the JBL slot-5 list
declares DEFAULT only); LFX/GFX are not mode-gated.

## Step B acceptance signals - all closed

~~~text
APO_REGISTER=PASS              canonical 12-value registration via RegisterAPO
ENDPOINT_ASSOCIATION=PASS      slot 5 write + read-back + re-attach cycle
AUDIODG_LOAD=PASS              engine loads the unsigned APO; live playback +
                               fixed tone probe after re-attach
NEUTRAL_AUDIO=PASS             owner: State A and State B identical
GETLATENCY_ZERO=PASS           offline contract probe 14/14
NO_INLINEEQ_AUDIO_FIFO=PASS    identity frame accounting, no FIFO by design
ROLLBACK=PASS                  -Restore executed
POSTROLLBACK_STATE_MATCH=PASS  values byte-exact + owner SID + DACL verified
BROWSER_MEDIA=NOT_OFFLOADED    APO live in the graph during browser playback
~~~

## Current machine state (Step B closed)

~~~text
slot 5 {d04e05a6},5        = {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}  (attached)
InprocServer32             = C:\ProgramData\InlineEQ\InlineEqApoV040.dll
AudioProcessingObjects     = canonical 12-value set
DisableProtectedAudioDG    = 1
audiodg                    = pid 7904, APO + WM effect loaded (owner listening)
snapshot                   = C:\dev\jbl-apo-stepb-snapshot.json (pre-attach)
~~~

## Next: Step C - placement and mode gating

Determine which of LFX/GFX, SFX/MFX and SFX/EFX works per device family and
which modes must be declared for MEDIA-mode browser audio, preserving
Equalizer APO's mode-selection ability (user chooses, or the tool picks what
the device supports and reports it). The JBL evidence above (DEFAULT-only
mode list, not mode-gated LFX/GFX, offload behaviour) is the first input;
the "APO upstream of Voicemeeter" placement semantic stays a stated owner
goal for a later placement decision.