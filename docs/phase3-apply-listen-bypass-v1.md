# Phase 3 Apply / Listen / bypass interaction contract v1

Status: **design pinned; Apply runtime validation is the active gate**

## Purpose

This document pins the owner-approved control-panel interaction model before
further Phase 3 implementation.

The three playback actions are intentionally distinct:

1. **ON / OFF** - hard EQ bypass state, placed at the upper-right of the panel.
2. **Apply** - explicit committed publication of the current working preset.
3. **Listen** - opt-in transient live audition while editing.

The local preset model, UI numeric normalization and JSON normalization remain
separate concerns. A successful UI edit or deterministic JSON serialization is
not itself evidence that the ASIO runtime received and activated the intended
values.

## Production-backend audit after the stall investigation

### Confirmed

The validated production proxy was not modified during the stall investigation.

Current Git blob:

```text
production/phase3-control-services-v0.12/src/YamahaA1InlineEQProxy.cpp
95ea0c88a71ef9233717d1d5be8f2c22773167ab
```

The v0.31 staged-live snapshot carries the exact same proxy blob:

```text
production/phase3-staged-live-control-v0.31/src/YamahaA1InlineEQProxy.cpp
95ea0c88a71ef9233717d1d5be8f2c22773167ab
```

A repository comparison from the v0.31 publication-boundary commit
`1280db0754c90f159128aafe86cc823d946f4fec` through the final stall-causality
closure found no modification under
`production/phase3-control-services-v0.12/`.

The only v0.31 build-tree addition touching ASIO-contract work was
`InlineEqAsioCallbackContractProbe.cpp`, a test-only executable. It models
known v0.12 lifecycle limitations and does not load an ASIO driver or modify the
proxy DLL.

The v0.32 observer is a separate build-only diagnostic snapshot. It is not a
production successor and must not be merged into the release runtime merely
because it was useful during diagnosis.

Therefore there is currently **nothing to revert in the validated v0.12 audio
backend as a consequence of the Voicemeeter stall investigation**.

## Gate A - prove Apply before implementing Listen

v0.31 `Apply to Playback` currently:

1. serializes `presetModel.working()` with the deterministic schema-v1
   serializer;
2. writes that exact serialization to
   `%LOCALAPPDATA%\InlineEQ\Staging\live-preset-<pid>.json`;
3. uses the existing live-preset v1 path IPC to request `LoadPreset`;
4. the non-realtime proxy worker reads and validates the file;
5. the worker converts the candidate preamp and every candidate filter into a
   prepared parameter bank;
6. the worker atomically publishes the prepared bank;
7. the response returns generation, source FNV-1a64 and preamp;
8. runtime status exposes the active generation, active source FNV-1a64 and
   active preamp.

The source FNV is calculated from the exact staging-file bytes before parsing.
Therefore a match between the staging-file FNV and runtime
`activeSourceFnv1a64`, together with the generation change and runtime preamp
match, binds the active runtime bank to the exact staged JSON payload.

A read-only owner probe is provided at:

`tools/Validate-Phase3Apply.ps1`

Acceptance for Gate A:

```text
APPLY_STREAM_ACTIVE=TRUE
APPLY_FNV_MATCH=TRUE
APPLY_PREAMP_MATCH=TRUE
APPLY_GENERATION_ADVANCED=TRUE
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

The probe also prints every exact staged filter value so the owner can verify
the payload independently of the UI-normalization presentation.

Do not implement Listen until this gate passes on the validated Yamaha
96 kHz / 64-sample v0.12 runtime.

## Gate B - control layout

After Gate A passes, create a bounded Phase 3 successor rather than changing the
validated v0.31 snapshot in place.

### Upper-right hard bypass

Add one compact ON/OFF switch at the upper-right of the main panel.

Semantics:

- ON requests EQ enabled;
- OFF requests hard bypass;
- use the existing validated bypass client;
- requested state and callback-applied state remain distinct;
- while requested and applied state differ, the UI must show a pending
  transition rather than falsely claiming the change is already active;
- OFF remains the existing hard block-boundary bypass: samples are untouched;
- ON after OFF preserves the existing one-time IIR-state reset behavior.

This control does not publish a preset.

### Bottom action area

Remove `Apply to Playback` from the EQ Preset row.

Add a compact bottom action group in the existing lower status/action area:

```text
[ Listen ]  [ Apply ]
```

The preset row remains concerned only with local preset operations:

```text
[preset] [Open] [Reset] [Save]
```

The shorter labels are authoritative:

- `Listen`
- `Apply`

## Gate C - Listen architecture

`Listen` is an audition mode, not a second Apply command.

### Required semantics

- Listen OFF: local graph/table/editor changes remain local.
- Listen ON: accepted working-model changes are auditioned continuously.
- Listen OFF again: playback returns to the last successfully Applied preset.
- Apply is the only action that changes the committed playback baseline.
- Apply is disabled while Listen is active; the owner turns Listen off before
  committing, matching the intended workflow.
- If no restorable Applied baseline is known for the current runtime session,
  Listen remains disabled rather than creating an unrecoverable preview state.

This transient/revert behavior is required to preserve a meaningful distinction
between Listen and Apply.

### Realtime boundary

Do **not** implement Listen by calling the existing disk-backed
`savePresetFile()` path for every graph mouse move.

That path deliberately performs:

- temporary-file creation;
- `WriteFile`;
- `FlushFileBuffers`;
- `MoveFileEx(..., MOVEFILE_WRITE_THROUGH)`.

Those durability semantics are correct for Apply/Save and undesirable for
continuous audition.

Listen instead uses a new in-memory preview control path:

- GUI-side changes mark a preview snapshot dirty;
- a non-realtime GUI publisher coalesces updates with latest-value-wins
  semantics;
- maximum preview publication rate is initially 30 Hz;
- the GUI publisher writes a fixed-size versioned parameter payload to shared
  memory and signals the existing/non-realtime control side;
- no filesystem access occurs for preview updates;
- the proxy control worker validates the candidate and calculates coefficients
  off the callback;
- only a fully prepared immutable parameter bank is atomically published;
- the callback performs no parsing, allocation, lock, wait, file I/O, GUI call
  or blocking IPC;
- no audio FIFO or additional audio transport buffer is added.

The initial 30 Hz control rate is a UI/control-rate ceiling, not an audio
buffering rate. Audio continues to use the existing Yamaha ASIO callback and
the bank becomes visible at a normal callback block boundary.

### Preview rollback

The runtime must preserve a non-realtime copy of the last committed prepared
parameter bank.

- Apply updates both the active bank and the committed baseline.
- Listen preview updates the active bank only.
- Listen OFF republishes the committed prepared bank through the same atomic
  bank-swap mechanism.
- repeated previews must never overwrite the only recoverable committed copy.

## Validation after implementation

Required evidence:

- no proxy callback allocations, locks, waits, file I/O or new transport FIFO;
- Apply still passes Gate A;
- Listen ON drag produces bounded/coalesced bank-generation changes;
- Listen OFF restores the committed source/preset state;
- Apply after Listen OFF commits the current local model;
- upper-right bypass reports requested/applied transitions accurately;
- callback deadline misses remain zero on the validated 96 kHz / 64-sample
  Yamaha reference path;
- no additional deliberate audio latency is introduced.


## Gate A runtime result - PASS

Owner validation completed on 2026-12-04 against the registered validated v0.12
runtime with Yamaha Steinberg USB ASIO at 96 kHz / 64 samples.

Deliberately modified staged payload:

```text
preampDb=-6.0
filter[1].type=PK
filter[1].frequencyHz=48
filter[1].gainDb=-9.8
filter[1].q=0.3
```

The remaining nine filters matched the canonical DT770 Oratory1990 baseline.

Exact staged-file identity:

```text
STAGING_BYTES=906
STAGING_FNV1A64=262871D706598D08
```

Runtime after Apply:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
activeGeneration=2
activeSourceFnv1a64=262871D706598D08
activePreampDb=-6.000000
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=1
callbackStateResets=1
callbackDeadlineMisses=0
```

Acceptance:

```text
APPLY_STREAM_ACTIVE=TRUE
APPLY_FNV_MATCH=TRUE
APPLY_PREAMP_MATCH=TRUE
APPLY_GENERATION_ADVANCED=TRUE
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

The proxy log independently recorded the same source FNV and generation 2, with
the previous active source FNV equal to the canonical baseline
`7A3D83EE12CE8281`.

**Confirmed:** v0.31 Apply publishes the exact intended staged JSON payload into
the v0.12 runtime preparation path. This is separate evidence from UI numeric
normalization and deterministic JSON serialization.

### Mandatory post-test restoration

The modified test bank is not a production listening preset. Before continuing
with Listen/bypass implementation, restore the canonical
`presets/DT770-Oratory1990.json` values.

When the canonical preset is the currently loaded baseline, v0.31 Reset restores
`working_ = baseline_`; Apply must then republish that restored model.

Expected canonical runtime identity after restoration:

```text
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
```

The canonical filter values are the repository preset values, including band 1
PK 47 Hz / -9.9 dB / Q 0.29.

Do not begin Listen implementation until this restoration is verified.


## Canonical restoration result - PASS; hash semantics corrected

The owner restored the exact Oratory1990 semantic values with Reset + Apply.

Restored staged payload:

```text
preampDb=-5.8
band 1 = PK 47 Hz / -9.9 dB / Q 0.29
all remaining bands = canonical repository Oratory1990 values
STAGING_BYTES=909
STAGING_FNV1A64=96F47CFDF515B6CF
```

Runtime:

```text
activeGeneration=3
activeSourceFnv1a64=96F47CFDF515B6CF
activePreampDb=-5.800000
callbackBankSwitches=2
callbackStateResets=2
callbackDeadlineMisses=0
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

The previous expectation that restoration should return
`activeSourceFnv1a64=7A3D83EE12CE8281` was incorrect.

`sourceFnv1a64` is a **byte identity**, not a semantic preset identity.
The initial runtime value `7A3D83EE12CE8281` described the preset file bytes
loaded beside the proxy. The v0.31 Apply path deterministically serializes the
same semantic preset into staging JSON before publication. That deterministic
serialization is 909 bytes and hashes to
`96F47CFDF515B6CF`.

Therefore canonical restoration is established by:

1. exact canonical schema/filter/preamp semantics;
2. staging-file FNV == runtime active-source FNV;
3. runtime preamp match;
4. generation/bank-switch advancement;
5. zero callback deadline misses.

The canonical post-Apply serialized runtime byte identity for the current
serializer is:

```text
96F47CFDF515B6CF
```

Gate A and canonical restoration are now closed.


## v0.33 bounded successor source implementation

A new snapshot was created from the frozen v0.31 Git tree:

`production/phase3-listen-bypass-v0.33/`

v0.31 remains unchanged.

Implemented source boundary:

- upper-right EQ ON/OFF using the existing bypass v1 mapping;
- requested/applied bypass transitions are rendered distinctly;
- bottom `Listen` and `Apply` controls;
- preset row contains only local preset operations;
- Listen is single-owner across panels through
  `Local\InlineEQPreviewListenOwner_v1`;
- fixed-size preview v1 shared-memory payload for 10 filters plus preamp/channels;
- odd/even payload-version copy validation on the non-realtime worker;
- one fixed 34 ms GUI timer while Listen is active;
- model edits only mark the latest preview state dirty;
- preview submission does not wait for coefficient preparation;
- synchronous Listen-off rollback ignores stale async preview responses and
  waits for its own request sequence;
- Apply updates the committed prepared-bank baseline;
- Listen preview updates only the active bank;
- Listen OFF republishes the committed bank;
- panel close is blocked if committed playback cannot be restored;
- proxy monitors the Listen-owner mutex and automatically restores committed
  playback if the owner process exits unexpectedly;
- preview updates preserve IIR state across coefficient changes;
- Apply/restore retain the established state-reset policy;
- full headroom scanning is omitted from the 30 Hz preview worker path; schema
  and current-stream validation remain authoritative and coefficient
  preparation stays off realtime;
- Apply remains the durable disk-backed publication path.

A deterministic build probe was added:

`InlineEqPreviewControlProbe.exe`

Expected:

```text
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

### Realtime source audit

Compared against v0.31:

- `outputReady()`: unchanged;
- `forwardBufferSwitch()`: unchanged;
- `forwardBufferSwitchTimeInfo()`: unchanged;
- `processOutputBuffer()`: identical except for adding
  `bank.resetStateOnGenerationChange` to the existing
  coefficient-signature reset condition.

The v0.33 `processOutputBuffer()` source contains no:

- Sleep/wait;
- mutex/lock;
- file I/O;
- registry access;
- event/IPC creation/signaling;
- logging;
- allocation/free.

No new audio FIFO or audio transport buffer exists.

### Active gate

v0.33 is **not yet approved for registration**.

The next gate is a clean Windows x64 owner build with the pinned ASIO SDK and
all inherited/self-test gates, including the new preview probe. Only after that
build passes should a controlled v0.33 registration/live test replace v0.12
temporarily.


## v0.33 owner clean-build result - PASS

Owner clean-built v0.33 on Windows x64 after closing the active InlineEQ stream.

Toolchain:

```text
MSVC 19.44.35230.0
Windows SDK 10.0.26100.0
ASIO SDK:
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

All inherited deterministic gates passed, including:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
RESPONSE_CURVE_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
BYPASS_CLIENT_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
SYNC_INCALL_ORDERING=PASS
DETECT_V012_DEFERRED_COMPLETION_BUG=PASS
DETECT_V012_RECURSION_BUG=PASS
DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS
GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

Build completed successfully.

Built v0.33 proxy:

```text
InlineEqAsioProxy.dll
size=245248
SHA256=EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4
```

The first build attempt was non-diagnostic because the validated v0.12 stream
was still open and the bypass-client probe correctly refused to reuse the
existing mapping. No source correction was required for that attempt.

### Controlled live-swap tooling

Before live registration, v0.33 registration hygiene was corrected so it clears
only `InlineEQ_ASIO_Phase3_v0_33.log`, not the v0.12 log.

A guarded rollback helper now exists:

`production/phase3-listen-bypass-v0.33/rollback-to-v0.12.ps1`

It requires the validated v0.12 SHA256:

`10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE`

and verifies the restored CLSID InprocServer32 target.

### Active gate

With all streams closed, temporarily register the built v0.33 DLL, verify the
registered path/hash, then start the normal Yamaha 96 kHz / 64-sample topology
and take a baseline using `tools/Capture-Phase3ListenState.ps1`.

Do not begin Listen dragging until baseline stream/bypass/preview state is
captured and clean.


## Canonical public driver identity before live registration

Owner required the provisional `InlineEQ ASIO Phase1` identity to be retired
before any v0.33 registration.

v0.33 runtime source now uses exactly `InlineEQ ASIO` for the registry name,
description and `getDriverName()`. Registration writes the canonical entry
first and then deletes the legacy Phase1 ASIO key; inability to remove the
legacy key is a registration failure.

The stable CLSID remains unchanged.

The prior green v0.33 binary
`EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4`
is pre-migration and is no longer eligible for registration.

A fresh owner build must pass the additional source/build identity gates:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

The build produces `InlineEqBuildIdentity.txt`; the registration script
requires its proxy hash to match the DLL.

The v0.33 live capture also requires:

```text
CANONICAL_ASIO_KEY_PRESENT=True
LEGACY_PHASE1_KEY_PRESENT=False
CANONICAL_ASIO_DESCRIPTION=InlineEQ ASIO
```


## Canonical-name v0.33 owner rebuild - PASS

Owner rebuilt v0.33 after the final public identity migration.

All inherited DSP/control/runtime gates remained green, including the callback
contract and preview commit/restore probes.

The new identity gates also passed:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Canonical live-test candidate:

```text
InlineEqAsioProxy.dll
size=245760
SHA256=271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
```

The previous v0.33 DLL
`EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4`
is obsolete and must not be registered.

The successful build also emitted the canonical identity manifest used by
`register-proxy.ps1`.

**Next gate:** with all ASIO hosts closed, register this exact canonical DLL.
Registration must report `InlineEQ ASIO`, the SHA256 above, and
`LEGACY_PHASE1_KEY_PRESENT=False`. Then start the normal Yamaha 96 kHz /
64-sample topology and take a v0.33 baseline capture before exercising Listen
or bypass.


## Registration-script parser correction

The first live registration command did not reach `regsvr32`. PowerShell 5.1
rejected the wrapper during parsing because an automated edit had duplicated a
registration block inside the build-manifest regex.

The wrapper has been replaced completely and is now structurally bounded to a
single manifest-validation + preflight + registration + verification sequence.

No proxy source/binary changed. The canonical build hash remains
`271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306`.

Future v0.33 builds now parse all lifecycle PowerShell scripts before CMake and
must report `POWERSHELL_SCRIPT_PARSER_GATE=PASS`.


## Registration stale-state audit

Canonical v0.33 registration succeeded and the known Phase1 ASIO key is absent.

A cross-view audit now checks Registry64 and Registry32 for shadow ASIO entries,
same-CLSID duplicates, stale InprocServer32 paths and legacy Phase1 state.

Expected:

```text
Registry64: exactly one InlineEQ ASIO entry -> canonical v0.33 DLL
Registry32: no InlineEQ ASIO entry and no InlineEQ CLSID
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

Rollback binaries/scripts are intentionally preserved and are not stale
registration state.


## Cross-view registration audit result - PASS

The post-registration audit found exactly one canonical 64-bit InlineEQ ASIO
registration and no 32-bit shadow registration/CLSID.

```text
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

No registry cleanup is required before live testing.


## v0.33 untouched live baseline - PASS

The canonical v0.33 proxy starts successfully on the validated Yamaha
96 kHz / 64-sample topology.

Baseline:

```text
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0

previewActive=0
previewActiveGeneration=1
previewCommittedGeneration=1
previewSignature=0
```

This closes the baseline gate. Next validation is hard bypass only.


## v0.33 hard bypass result - PASS

The ON/OFF runtime behavior is now validated on the canonical Yamaha 96 kHz /
64-sample stream.

OFF produced one bypass transition, increasing bypassed-block telemetry, no
state reset, no bank switch, no preview activity and zero deadline misses.

Re-enable produced the second bypass transition and exactly one state reset.
A later steady-ON capture showed callback count continuing to advance while
`callbackBypassedBlocks` remained fixed at 69021.

### Final switch presentation contract

The temporary pushlike presentation is retired in source.

The final upper-right switch presentation is:

```text
[ ON | OFF ]
```

- ON is the left state;
- OFF is the right state;
- selected/requested side is visually bright;
- inactive side is visually muted/dark;
- both system light and dark themes have dedicated rendering;
- requested/applied mismatch receives a compact pending indication;
- the separate `EQ` label is removed.

This is presentation-only; the already validated bypass protocol/semantics are
unchanged.


## First Listen-on observation: transient semantics pass, publication rate not accepted

Observed before the drag-rate measurement:

```text
previewActive=1
previewActiveGeneration=141
previewCommittedGeneration=1
activeGeneration=141
callbackBankSwitches=140
callbackDeadlineMisses=0
```

This proves preview did not replace the committed generation, but the number of
preview publications is excessive and the Listen rate gate remains open.

Corrections:

1. backend/status refresh cannot mark the preview dirty;
2. identical preview payload signatures do not publish a new prepared bank;
3. regression probe requires `PREVIEW_DUPLICATE_SUPPRESSION=PASS`;
4. the Listen-rate PowerShell script parser defect is fixed.

The corrected proxy must be rebuilt before further Listen-rate validation.


## First Listen rollback - PASS

Turning Listen OFF after the initial pre-fix Listen-on run republished the
committed bank once:

```text
activeGeneration=142
previewActive=0
previewCommittedGeneration=1
previewSignature=0
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackDeadlineMisses=0
```

The prior preview generation was 141. This proves committed rollback semantics.
Because the repeated preview payload was semantically the same canonical EQ,
the filter-state signature did not change and no additional state reset was
required.

Further Listen-rate validation requires the corrected rebuild.


## Corrected v0.33 rebuild/registration gate - PASS

The post-duplicate-suppression clean owner build passed on 2026-12-04.

Corrected proxy identity:

```text
CANONICAL_ASIO_NAME=InlineEQ ASIO
PROXY_SHA256=24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2
```

The build-time preview probe includes:

```text
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_DUPLICATE_SUPPRESSION=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

The canonical x64 registration audit also passed: one `InlineEQ ASIO` entry,
the stable InlineEQ CLSID points to the exact corrected v0.33 DLL, the legacy
Phase1 ASIO key is absent, and no stale registration was reported.

This closes only the corrected build/identity/registration gate. The stream was
closed and no runtime/audio validation of this exact hash had yet been
performed when the transcript ended.

### Next runtime gate

1. Start the canonical v0.33 stream at the validated Yamaha 96 kHz / 64-sample
   condition.
2. Before touching Listen, capture:
   `tools\Capture-Phase3ListenState.ps1 -Label corrected-v0.33-baseline`.
3. Require the untouched baseline to show committed/active generation 1,
   preview inactive, EQ requested/applied ON, advancing callbacks and zero
   deadline misses.
4. Turn Listen ON without editing and capture the Listen-on state.
5. Run `tools\Measure-Phase3ListenRate.ps1` and perform continuous EQ-graph
   editing only inside its printed drag window.
6. Require committed generation unchanged,
   `LISTEN_RATE_WITHIN_34MS_BOUND=TRUE`, and zero callback deadline misses.
7. Turn Listen OFF and capture rollback. Require preview inactive and the
   committed source/preamp identity restored.

Do not change source before this registered binary completes that gate.


## Corrected-hash v0.33 untouched runtime baseline - PASS

Owner started the freshly rebuilt and registered corrected v0.33 proxy and
captured the untouched runtime state before Listen, Apply, bypass, or EQ edits.

Exact artifact and registration:

```text
PROXY_BYTES=245760
PROXY_SHA256=24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2
REGISTERED_THREADING_MODEL=Apartment
CANONICAL_ASIO_KEY_PRESENT=True
LEGACY_PHASE1_KEY_PRESENT=False
CANONICAL_ASIO_DESCRIPTION=InlineEQ ASIO
CANONICAL_ASIO_CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

Runtime:

```text
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
sampleRate=96000.000000
bufferSize=64
inputLatency=224
outputLatency=224
outputChannels=0,1
outputEntries=2,3
sampleType=18
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackCount=89539
callbackAverageUs=102.220
callbackMaximumUs=404.900
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=60.74
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Preview:

```text
previewActive=0
previewActiveGeneration=1
previewCommittedGeneration=1
previewSignature=0
previewMessage=Preview control ready
```

**Confirmed:** the exact corrected v0.33 SHA is loaded through the canonical
registration, the Yamaha 96 kHz / 64-sample stream is active, committed and
active generation are aligned at 1, preview is inactive, EQ requested/applied
state is ON, and 89,539 callbacks completed with zero deadline misses and no
bank switches, bypass transitions, bypassed blocks, or state resets.

This capture is a runtime/telemetry acceptance point only. It does not by
itself establish subjective audio quality.

**Current single frontier:** turn Listen ON without editing and capture state.
The corrected implementation should publish at most the initial preview needed
to enter Listen, keep committed generation at 1, and then remain stable until
an actual EQ-model edit occurs. If that capture is clean, run the bounded
`Measure-Phase3ListenRate.ps1` drag test.


## Corrected-hash v0.33 idle Listen gate - PASS

Owner enabled Listen on the exact corrected v0.33 runtime and left the EQ model
untouched before capturing state.

```text
activeGeneration=2
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackCount=422136
callbackAverageUs=101.208
callbackMaximumUs=595.400
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=89.31
callbackDeadlineMisses=0
callbackBankSwitches=1
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0

previewActive=1
previewActiveGeneration=2
previewCommittedGeneration=1
previewSignature=D1E8A7D0DF00EE5D
```

**Confirmed:** entering Listen published exactly one preview bank from the
untouched generation-1 baseline, committed generation remained 1, the
canonical source/preamp identity remained unchanged, no IIR state reset
occurred, and no further idle publication churn appeared during the observation.

The callback maximum reached 595.400 us (89.31% of the 666.667 us block
deadline) but recorded zero deadline misses. Continue to watch this during the
bounded edit-rate test; this single maximum is not by itself a failure.

**Current single frontier:** keep Listen ON and run
`tools/Measure-Phase3ListenRate.ps1`. Perform continuous EQ-graph editing only
inside the script's printed drag window. Require committed generation unchanged,
the 34 ms publication-rate bound to pass, and zero callback deadline misses.


## Corrected-hash v0.33 Listen publication-rate gate - PASS

Owner kept Listen ON and ran the committed 5-second bounded drag measurement
against the exact corrected v0.33 runtime.

```text
LISTEN_RATE_INITIAL_GENERATION=2
LISTEN_RATE_INITIAL_COMMITTED_GENERATION=1
LISTEN_RATE_FINAL_GENERATION=29
LISTEN_RATE_FINAL_COMMITTED_GENERATION=1
LISTEN_RATE_GENERATION_DELTA=27
LISTEN_RATE_GENERATIONS_PER_SECOND=5.400
LISTEN_RATE_MAX_EXPECTED_DELTA=150
LISTEN_COMMITTED_UNCHANGED=TRUE
LISTEN_RATE_WITHIN_34MS_BOUND=TRUE
RUNTIME_ACTIVE_GENERATION=29
RUNTIME_CALLBACK_BANK_SWITCHES=28
RUNTIME_CALLBACK_STATE_RESETS=0
RUNTIME_CALLBACK_DEADLINE_MISSES=0
LISTEN_RATE_MEASUREMENT=PASS
```

**Confirmed:** committed generation remained unchanged at 1; continuous graph
editing produced 27 preview publications over five seconds (5.4 Hz), well
inside the fixed 34 ms publication ceiling; preview bank switches tracked the
expected generation progression; no IIR state reset occurred during preview;
and the callback recorded zero deadline misses.

This closes the corrected Listen duplicate-suppression/publication-rate gate.

**Current single frontier:** turn Listen OFF and capture committed rollback on
the same running stream. Require preview inactive, committed generation still
1, source/preamp identity restored to the canonical committed preset, exactly
one rollback publication relative to generation 29, and zero deadline misses.


## Corrected-hash first Listen-off capture: committed restore confirmed, publication count unresolved

After the bounded drag-rate pass (final sampled generation 29), owner turned
Listen OFF and captured:

```text
activeGeneration=78
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackDeadlineMisses=0
callbackBankSwitches=77
callbackStateResets=0
previewActive=0
previewActiveGeneration=78
previewCommittedGeneration=1
previewSignature=0
```

**Confirmed:** committed playback is restored, preview is inactive, committed
generation remains 1, canonical source/preamp identity is present, and realtime
telemetry still reports zero deadline misses.

**Not yet attributable:** generation advanced from the rate tool's final sample
29 to 78 before this capture. Source inspection shows the Listen-OFF path first
kills the 34 ms timer, clears `previewDirty`, and then performs one synchronous
`restoreCommitted()`; therefore OFF itself cannot account for 49
publications. Additional preview publications occurred while Listen was still
active between the rate sample and the OFF restore.

Because `callbackStateResets=0`, this capture also does not establish a
coefficient-different rollback. A deterministic single-band mutation is needed
to close that semantic gate.

**Next gate:** with Listen OFF, Reset the local preset model to its baseline.
Turn Listen ON, change only the 970 Hz PK gain from -0.7 dB to -0.8 dB, commit
that local editor change, capture the active preview, then turn Listen OFF and
capture rollback. The restored committed bank must return to the canonical
preset and, because the coefficient signature is deliberately different,
produce exactly one callback state reset.


## Corrected-hash deterministic Listen rollback - PASS

A controlled coefficient-different rollback closed the remaining Listen
semantics ambiguity.

Starting from the restored generation-78 committed state, the local editor was
reset to baseline, Listen was enabled, and only the 970 Hz PK gain was changed
from -0.7 dB to -0.8 dB.

Active preview:

```text
activeGeneration=79
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackBankSwitches=78
callbackStateResets=0
callbackDeadlineMisses=0
previewActive=1
previewActiveGeneration=79
previewCommittedGeneration=1
previewSignature=793E767FE53FF803
```

After Listen OFF:

```text
activeGeneration=80
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackBankSwitches=79
callbackStateResets=1
callbackDeadlineMisses=0
previewActive=0
previewActiveGeneration=80
previewCommittedGeneration=1
previewSignature=0
```

**Confirmed:** the deliberate preview mutation published exactly one bank,
did not replace committed generation 1 and did not reset IIR state. Listen OFF
then published exactly one committed bank, restored canonical source/preamp
identity, cleared preview state, and performed exactly one block-boundary IIR
state reset because the coefficient signature changed. Realtime deadline misses
remained zero.

This closes corrected v0.33 Listen publication/coalescing/rollback validation.
