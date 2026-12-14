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