# InlineEQ ASIO - Windows Audio APO phase 6 (v0.40)

**2026-12-26: [C2.7 disposable recovery rehearsal](../../docs/evidence/2026-12-26-apo-c2-recovery.md).**
The opt-in pair-host build adds the `PairRecovery` CTest. Its runner creates
synthetic checkpoints in a fresh `c27-recovery-*` directory under the build
tree and checks them in separate processes. No actual endpoint, registry or
service access. Run via CTest, not as an installer or repair utility.

**2026-12-22: [C2.7 role factories and asynchronous preflight](../../docs/evidence/2026-12-22-apo-c2-factory-async.md).**
`PairFactories` (`--factory-test`) checks aggregated lab classes in the pair
EXE and confirms the ordinary sibling DLL rejects both. With tracing enabled,
manual `--check-async` uses the real WM controls and synthetic inputs with a
separate sampler. Verify the JBL and WM baseline first. This tests neither a
registered pair nor recovery of an interrupted Windows installation.

**2026-12-22: [C2.6 private ETW and live-input controls](../../docs/evidence/2026-12-22-apo-c2-pair-trace.md).**
`InlineEqWasapiProbe.exe --render-capabilities` surveys active render endpoints,
Media/Other offload capability and shared periods without initializing streams.
It cannot establish actual offload or APO execution. See the [matrix](../../docs/windows-apo-qualification-matrix.md).

Only with both `INLINEEQ_APO_C2_PAIR_HOST=ON` and `INLINEEQ_APO_C2_PAIR_TRACE=ON`:
`InlineEqC2PairHost.exe --check-trace` uses the real WM classes, synthetic input
and a transient host-only ETW session. `--chrome-pair <session-pid>` separately
uses ten seconds of authorized Chrome process-tree loopback as input to a
single pre/post chain. No saved audio or output playback. Manual only, verify
JBL and WM identities first. Neither command tests native insertion. The
pair-host-only build still rejects both commands. No deployment from this tree.

**2026-12-22: [C2.5 neutral SFX/MFX design and evidence model](../../docs/evidence/2026-12-22-apo-c2-pair-design.md).**
The opt-in pair-host build below also includes `PairEvidenceModel` in CTest.
It checks five synthetic stereo intervals, including faults that leave the v3
signal counters unchanged. No COM activation, trace collection, device access
or native acceptance. It is not a verifier for the saved single-SFX trace.

**2026-12-20: [C2.4 real WM LFX/GFX comparison host](../../docs/evidence/2026-12-20-apo-c2-wm-pair-host.md).**
Use `-DINLINEEQ_APO_C2_PAIR_HOST=ON` alone in a fresh non-registering build.
`InlineEqC2PairHost.exe --self-test` checks the mixer and comparison rules
without COM or device access. Only the manual `--check-pair` reads the JBL
context and processes synthetic inputs through the two Windows originals;
verify the exact WM and endpoint baseline first. The EXE embeds the v3 wrapper
sources. No capture, render, marker or native pair deployment. The ordinary
DLL in this tree is **not** a paired candidate. C2.2 remains the native control.

**2026-12-20: [C2.3 paired ownership and rollback, offline only](../../docs/evidence/2026-12-20-apo-c2-paired-offline.md).**
`INLINEEQ_APO_C2_OFFLINE=ON` now tests two synthetic stream instances and a
mixed stage through the sibling DLL. `NeutralContract` checks all three slot
pairs with either owner and rejects inconsistent plans and partial graphs.
The half-gain marker and stage IDs are test-only. Never deploy this DLL.
No device is exercised by these tests; C2.2 remains the native control.

**2026-12-20: [C2.2 native single-child execution verified on JBL SFX](../../docs/evidence/2026-12-20-apo-c2-jbl-native.md).**
The Windows 11 `INLINEEQ_APO_C2_JBL` experiment requires C1 diagnostics ON,
registration and C2 offline injection OFF. It uses one fixed endpoint and WM
class pair, not a generic selection rule. Adding `INLINEEQ_APO_C2_HOST` in
this configuration exercises the v3 factory path rather than injection. A
manual native experiment requires a separate deployment and rollback plan.
`Verify-C2NativeTrace.ps1 -Path <local-trace.log>` reads the resulting five
windows without playing audio or making system changes. The test DLL is not a
product installer input; the earlier host-only results follow for context.

**C2.2 preflight (2026-12-20): [real WM LFX comparison in an isolated host](../../docs/evidence/2026-12-20-apo-c2-wm-host.md).**
`INLINEEQ_APO_C2_HOST=ON` additionally builds a manual, JBL-specific comparison
executable in the non-registering C2 tree. `--check` runs synthetic input only;
`--chrome <pid>` requires an authorized active Chrome process-tree source and
compares two seconds in memory without replay. Neither is run by the build or
CTest. Neither demonstrates native insertion. The WASAPI `--check-shared`
diagnostic also reports current and supported engine periods when available;
it does not request a period change or start playback.

**C2.1 (2026-12-20): [required pre-mix child verified offline](../../docs/evidence/2026-12-20-apo-c2-child-offline.md).**
Use `-DINLINEEQ_APO_C2_OFFLINE=ON` in a separate CMake build directory with
C1 and registration OFF. `NeutralContract` then also exercises an injected
child through the sibling DLL. This DLL is for tests only; never deploy it.
Ordinary builds do not contain the child injection path. Native preservation
of the original JBL slot-5 effect remains unverified.

**Step C1 (2026-12-19): [native processing verified on the JBL](../../docs/evidence/2026-12-19-apo-c1-native.md).** The neutral SFX ran inside `audiodg` for Chrome and two shared clients in DEFAULT mode. The test restored the previous DLL and disabled-effects state. This is not a permanent installation or an EQ test.

Earlier C1: [browser input in a separate host](../../docs/evidence/2026-12-19-apo-c1-live.md). The host-only test did not exercise the engine's COM aggregation requirement.

**Step C0 (2026-12-19): offline checks pass; no live acceptance yet.**
Read the [measurement correction and test matrix](../../docs/evidence/2026-12-19-apo-c0-offline.md)
before using historical Step B observations. The old diagnostic scripts requested
exclusive mode where they claimed shared. Module residency and a neutral listening
comparison do not establish per-stream processing or rule out offload. The new
build has not replaced the deployed DLL.

Historical status: **Step B CLOSED (2026-12-15). Registered, attached to the JBL Charge 3
SFX slot, loaded by `audiodg` in live sessions (AUDIODG_LOAD=PASS),
NEUTRAL_AUDIO confirmed by the owner (attached and driver-original baselines
sound identical), and the first formal POSTROLLBACK_STATE_MATCH=PASS restore
proof completed. The machine is left attached. Next: Step C (placement and
mode gating).**

Canonical plan: `../../docs/windows-apo-roadmap-v1.md`
Governing issue: GitHub Issue #17.

## What this phase is

The native Windows Audio endpoint EQ mode. It is a **second processing
personality**, not a replacement for the ASIO path.

The accepted v1.0.3 ASIO runtime is untouched by this phase.

## What exists today

A **neutral pass-through** APO with one matching input/output connection. No EQ,
resampling or remixing. It accepts validated PCM (8/16/24/32-bit containers,
including narrower valid precision) and IEEE float32/64, in legacy and extensible
headers. It preserves the entire frame regardless of channel count. Unknown,
compressed and inconsistent descriptors fail negotiation; for two different
supported formats it suggests the opposite format and refuses a mismatched lock.
The mix format is not a hardware capability list or a DSP support promise.

## Building

~~~powershell
cd production\phase6-windows-apo-v0.40
.\build.ps1 -Isolated
ctest --test-dir .\build-c0-offline-x64 -C Release --output-on-failure
~~~

`-Isolated` avoids the old Step B helper's source directory. The script runs a
PowerShell parser gate, configures CMake with registration disabled, builds,
prints the artifact identities and runs both offline probes.

**It does not register the APO, change endpoint state, or restart the audio
service.**

### Requirements

- Windows x64;
- Windows PowerShell 5.1 or later;
- CMake and the Visual Studio 2022 MSVC x64 toolchain;
- a Windows SDK `um` directory containing `audioenginebaseapo.h`,
  `baseaudioprocessingobject.h` and `audiomediatype.h`.

The SDK path is auto-detected from
`C:\Program Files (x86)\Windows Kits\10\Include\<latest>\um`, or supplied with
`-WindowsSdkUmDir`.

**No Windows Driver Kit installation is required.** See the implementation note
below.

## Why the APO interfaces are implemented directly

The Windows SDK ships `baseaudioprocessingobject.h`, which **declares**
`CBaseAudioProcessingObject`. An earlier note in this README claimed the
implementations live only in the WDK; that was wrong. The SDK also ships
`audiobaseprocessingobject.lib` (next to the headers, under
`Lib\<ver>\um\x64`), a static library that **contains** the
`CBaseAudioProcessingObject` implementation plus `RegisterAPO` /
`UnregisterAPO` / `RegisterAPONotification`. The earlier "13 unresolved
externals" came from not linking that library.

This phase directly implements `IAudioProcessingObject`, `IAudioProcessingObjectRT`,
`IAudioProcessingObjectConfiguration` and `IAudioSystemEffects2` (including v1).
Aggregated creation returns a private `IUnknown`. Public interfaces use the
engine's controlling unknown when present. Rejecting aggregation broke native
shared format negotiation even though ordinary COM creation worked.
`LockForProcess`
validates format and capacity once; the callback propagates flags and frame counts
and copies only valid bytes if the buffers differ. Discovery-only instances cannot
lock. There are no active effects to enumerate. The SDK library is used for
registration, not for format negotiation.

`aporegistration.obj` inside that library references the legacy `_vsnwprintf`;
the build therefore also links `legacy_stdio_definitions`, the UCRT import
library that provides it.

## Registration (the Equalizer APO way)

`DllRegisterServer` calls `RegisterAPO(&properties)`, which writes the
canonical value set under
`HKCR\AudioEngine\AudioProcessingObjects\{CLSID}` - the same 12-value
structure Microsoft's own system APOs and Equalizer APO publish:
FriendlyName, Copyright, MajorVersion, MinorVersion, Flags, connection limits,
MaxInstances, NumAPOInterfaces, APOInterface0.

The registered properties copy Equalizer APO and Microsoft exactly:
declared interface `IAudioProcessingObject`
(`{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}`) and
`Flags = APO_FLAG_INPLACE | APO_FLAG_FRAMESPERSECOND_MUST_MATCH |
APO_FLAG_BITSPERSAMPLE_MUST_MATCH` (= 13).

This matters because the engine reads this metadata from the registry and
**silently skips** an APO whose interface list is missing. A hand-written
`(Default)` + `FriendlyName`-only key was observed to be skipped entirely
while the neighbouring slot's Microsoft effect loaded in the same session.

## Live testing: audiodg runs as LOCAL SERVICE

`audiodg.exe` runs in session 0 as `NT AUTHORITY\LOCAL SERVICE`. It must be
able to read the registered DLL path. The dev tree `C:\dev\inlineeq-asio`
grants only SYSTEM/Administrators/SoR, so a DLL registered from there is
**not loadable by audiodg** and the engine silently continues without it.

For research runs, copy the built DLL to a location that inherits
`Users:(RX)` - `C:\ProgramData\InlineEQ\` is used for this - and run
`regsvr32` on the copy so `InprocServer32` points at the readable path.
The shipping NSIS layout (`C:\Program Files\InlineEQ`) already satisfies the
requirement; Step D/H must keep it that way.

## Step C0 probes

`InlineEqNeutralApoProbe` loads only the adjacent DLL. It checks interface and
memory ownership, lifetime across multiple objects, initialization, negotiation,
configuration, bit-exact processing, silence and invalid buffers with synthetic
media descriptors. `InlineEqWasapiProbe --self-test` uses a fake client and
renderer. These are the only paths exercised by the build and CTest.

`InlineEqWasapiProbe --active-sessions` lists active render sessions with PID,
image name, endpoint ID and a short peak sample where available. It starts no
stream. Meter readings are supporting evidence only, not a bypass test.

**Live client options (not part of the build):** each requires the full
render endpoint ID. No default endpoint is selected. Use only in a planned live
test; even opening a stream can instantiate the graph.

- `--check-shared <endpoint-id> other|media`: initialize once at the exact shared
  mix format, without starting playback. No silent fallback or client reuse.
- `--exclusive-query <endpoint-id>`: query that format only, never open exclusive.
- `--render-shared <endpoint-id> other|media`: **audible** one-second 997 Hz tone
  (nominal -42 dBFS with fades). Mono or front L/R; other channels stay silent.
  No guessed pair for unlabeled multichannel, no tone below 8 kHz or 8 valid bits.

Check the exit status, stage and HRESULT; `S_FALSE` is not an exact match.
`APO_PROCESS=NOT_MEASURED` is intentional: successful submission/drain does not
prove invocation. An application category is not an observed processing mode.

## C1 observer (explicit research build only)

See the [C1 evidence and build instructions](../../docs/evidence/2026-12-19-apo-c1-live.md).
`INLINEEQ_APO_C1` is OFF by default. Use a separate build directory with a
recent SDK. The opt-in DLL keeps lock-free per-instance counts. Only lifecycle
and ETW control callbacks emit metadata. Snapshots can skip busy lifecycle
transitions; each counter is sampled independently. Compare the same PID,
instance and lock generation only. Zero events is inconclusive. Use a matching
v2 reader and DLL: `signalBlocks` counts valid float32 blocks containing a finite
sample above -100 dBFS in absolute magnitude, and is `n/a` for other formats.
Compare deltas, not totals. A paused application may still send valid zeros.
No sample data is exported. There is no signal scan in the ordinary build.

Additional `InlineEqNeutralApoProbe` modes, never run automatically:

- `--counter-test` exercises discovery, two active instances, invalid input and
  re-lock via a temporary metadata-only ETW session. Trace control may require elevation.
- `--observe-pid <pid>` requests five snapshots from the C1 provider and filters
  by host PID. This does not load the DLL, attach to the process or start audio.
- `--live-chrome <pid> <full-render-endpoint-id>` is only for an explicitly
  supplied test stream. Checks the active session before and after the run. Uses
  process-tree loopback, not a tab selector or endpoint capture. In memory only,
  compares about two seconds of float32 audio through the sibling DLL without
  re-rendering. It **cannot** establish engine insertion, actual processing mode,
  effect order or browser offload. This is diagnostic code, not a product path.

## Historical Step B deterministic probe output

`InlineEqNeutralApoProbe` runs offline. It does not load `audiodg`, touch the
registry or restart a service.

~~~text
PASS  dll loads
PASS  exports DllGetClassObject
PASS  exports DllCanUnloadNow
PASS  DllGetClassObject resolves the neutral CLSID
PASS  class factory returned
PASS  an unknown CLSID is rejected
PASS  CreateInstance yields IAudioProcessingObjectRT
PASS  APO object returned
PASS  the object also answers IAudioProcessingObject
PASS  GetLatency succeeds
PASS  GetLatency returns exactly zero
PASS  Reset succeeds
PASS  CalcInputFrames and CalcOutputFrames are the identity function
PASS  DllCanUnloadNow reports S_OK once released

NEUTRAL_APO_CONTRACT=PASS
~~~

## Realtime contract preserved from the first commit

- `GetLatency()` returns exactly zero;
- `CalcInputFrames()` and `CalcOutputFrames()` are the identity function, so
  there is no lookahead, no buffering and no deliberate block delay;
- no allocation and no locks in the processing path;
- no coefficient state yet, because there is no EQ yet.

Step E will replace the neutral `APOProcess` body with prepared-coefficient
processing over the same connection properties. The frame accounting, the
absence of allocation and the absence of locks must survive that change.

## Frozen identities

~~~text
neutral APO CLSID   {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}
display name        InlineEQ Neutral Pass-Through
registration key    HKCR\AudioEngine\AudioProcessingObjects\{CLSID}
~~~

These are declared in `src/InlineEqApoIdentifiers.h`. Changing a CLSID changes
the registry identity that endpoint FX state refers to.

## Root build integration is deferred

The root `build.ps1` still produces the v1.0.3 ASIO payload unchanged and does
**not** build this phase. The APO joins the shipping installer in a later step,
once Step B has proven the engine loads it.

`ROOT_BUILD_INTEGRATION=DEFERRED`

## Historical Step B checklist (see C0 correction above)

- ~~registration under `HKCR\AudioEngine\AudioProcessingObjects`~~ - done via
  `RegisterAPO`, canonical 12-value structure verified in the registry;
- ~~association with an endpoint's `FxProperties`~~ - done on the JBL Charge 3
  SFX slot (`{d04e05a6},5`) with the Equalizer APO mechanism;
- ~~verification that `audiodg` loads it~~ - done: AUDIODG_LOAD=PASS during a
  live shared PCM16-44100 session and again after the A/B re-attach;
- ~~the bit-transparency (NEUTRAL_AUDIO) owner listening test~~ - done:
  attached and driver-original baselines sound identical (owner A/B on
  YouTube, 2026-12-15);
- ~~the browser / hardware-offload question~~ - answered: browser media on
  this Bluetooth endpoint is not hardware-offloaded; the APO was live in the
  effect graph during browser playback. Per-stream `APOProcess` invocation
  remains mode-gated (Step C);
- ~~the proven restore~~ - done: POSTROLLBACK_STATE_MATCH=PASS (values
  byte-exact, owner SID, DACL);
- the real EQ (Step E).

Step C (placement and mode gating) is the next roadmap step.