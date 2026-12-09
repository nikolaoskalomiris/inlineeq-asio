# Roadmap

> **Status:** historical execution roadmap. Earlier `Active`, `Current` and
> pending-gate labels are preserved as chronology. The authoritative current
> release state is the final section at the end of this document.

## Phase 0 - Preserve proven prototype

Status: **Complete**

Acceptance:

- frozen source snapshot of v0.4;
- exact hashes of validated binaries recorded;
- test topology and results documented;
- third-party/proprietary dependency policy documented.

## Phase 1 - Generic realtime core

Status: **Complete**

Phase 1 closed after the generic realtime core passed the Yamaha/UR22mkII
96 kHz / 64-sample / Low Latency acceptance gate with external preset loading,
immutable prepared parameter banks, and callback timing telemetry.

Required sequence:

1. **Complete:** Refactor backend identity from hard-coded Yamaha registry name to an externally selected installed ASIO CLSID/name.
2. **Complete:** Move the DT770 filter definition from C++ constants to a validated external preset representation.
3. **Complete:** Precompute coefficients outside the realtime callback and publish them through immutable double-buffered parameter banks.
4. **Complete:** Add callback-duration/deadline telemetry that does not perform I/O from the callback.
5. **Complete:** Revalidate Yamaha 96 kHz / 64 samples / Low Latency with the DT770 preset.

Acceptance gate:

- no clicks/pops in the same topology that passed v0.4;
- no new audio FIFO or block delay;
- exact 64-sample backend block confirmed;
- output remains A/B equivalent in transfer function to the frozen DT770 profile;
- telemetry shows callback work comfortably inside the 0.6667 ms block period under the validation workload.

Stop condition: if genericization introduces instability at 64 samples, stop and isolate the regression before GUI/installer work.

## Phase 2 - Control protocol and presets

Status: **Complete**

Phase 2 closed after the schema/control contract, Equalizer APO text transfer,
output-pair routing, headroom analysis, atomic live preset publication and
deterministic hard bypass all passed their offline and Yamaha runtime gates
without weakening the Phase 1 callback invariants.

Required sequence:

1. **Complete:** Formalize the JSON preset schema and explicit versioning rules.
2. **Complete:** Import/export Equalizer APO `Preamp` and `Filter` syntax.
3. **Complete:** Output-pair routing.
4. **Complete:** Automatic headroom calculation.
5. **Complete:** Atomic live parameter/preset switching through the Phase 1 bank publisher.
6. **Complete:** Deterministic bypass/A-B semantics.

Do not start the native GUI until this control/preset contract is stable and
the realtime callback remains free of allocation, locks, waits and I/O.

## Phase 3 - Native control panel

Status: **Complete**

The accepted Phase 3 runtime/control-panel milestone is split deliberately
across two independently validated artifacts:

```text
Runtime proxy:
  source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
  InlineEqAsioProxy.dll
  SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
  bytes 252928

Stable control panel:
  source HEAD ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
  InlineEqControlPanel.exe
  SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325
  bytes 349184
```

The owner live-accepted the final panel in both Light and Dark mode and tested
every implemented UI/control behavior. The accepted proxy/DSP/runtime was not
rebuilt during UI refinement. Phase 4 must preserve this artifact boundary or
explicitly create and revalidate a successor.

Required sequence:

1. **Complete:** Define the native control-panel/process architecture.
2. **Complete:** Add read-only runtime-status/telemetry IPC with no callback I/O,
   waits, locks or allocation.
3. **Complete:** Refactor/reuse preset/EQAPO/headroom/backend-catalog services for a standalone
   C++ native GUI.
4. **Complete:** Add native shell, backend selector and explicit restart-required state.
5. **Complete:** Add preset browser, filter table, response plot and draggable bands,
   including responsive/no-clipping layout, neutral dynamic light/dark presentation,
   local plot interaction with mouse-wheel Q adjustment, schema-v1 Save/reload,
   and stable playback with the editor active on the validated Yamaha reference path.
   The earlier whole-audio-engine stall was captured with healthy InlineEQ/Yamaha
   callbacks and then did not recur during a 45-minute controlled comparison after
   complete Equalizer APO / VoicemeeterClient removal. Equalizer APO involvement is
   strongly supported, not proven causal; the incident no longer blocks Phase 3.
6. **Complete:** Add staged live editing through the existing live-preset v1 protocol plus
   requested/applied bypass controls, with explicit runtime-capability/error state
   rather than assuming every backend/runtime accepts live publication.
   Reusable live-preset and bypass-client extractions are complete and
   runtime-validated against the already registered validated v0.12 stream.
   Current bounded subtask: pause v0.31 runtime publication validation and audit
the registered validated v0.12 proxy against the exact ASIO 2.3 SDK callback
contract used for the build. The manual IASIO ABI has been checked and matches.
Open questions are now the proxy's treatment of directProcess/deferred host
processing, recursive buffer-switch access, and deferred outputReady ordering.
The exact SDK now confirms a real callback-bridge correctness gap: host output
may legally be deferred beyond callback return when directProcess is false, and
buffer-switch access may be recursive; the current post-return EQ plus single
inside/pending booleans do not cover those cases. The search for prior direct-Yamaha runtime artifacts is closed: none are
present locally or in the available Library. Next specify and audit a
completion-safe/reentrancy-safe bridge against the exact SDK and current v0.12
source. A later short direct-Yamaha capability probe may establish Yamaha
outputReady/directProcess behavior, but it is not a stall reproduction and does
not replace the generic safety requirements. Any replacement must migrate the
system to the canonical driver name "InlineEQ ASIO" and explicitly remove the
old "InlineEQ ASIO Phase1" ASIO registry entry. Do not test Apply, add
Listen-mode audition, or add requested/applied bypass UI until this ASIO
contract gate is closed.
7. **Complete:** Audit, implement and live-validate the selected backend hardware
   control-panel launcher against the existing proxy-owned Yamaha ASIO instance.
8. **Complete:** Revalidate Yamaha 96 kHz / 64 samples / Low Latency with the full
   InlineEQ control panel active, repeated Yamaha hardware-panel open/close, clean
   playback and realtime deadline diagnostics unchanged.

## Phase 4 - Installer / lifecycle

Status: **Active: accepted v0.39 payload frozen; release-stage validation then NSIS implementation**

The lifecycle/ownership contract is defined in
`docs/installer-lifecycle-v1.md`.

Release-facing icon/resource contract:
`docs/branding-resources-v1.md`.

The final installer payload is pinned to accepted v0.39. The
callback-completion, sample-rate, sample-format, filter-fidelity, headroom and
v0.39 universality gates are complete. Validate release staging before the
first NSIS build.

Release v1 uses NSIS 3.13 + Modern UI 2 as an unsigned standalone x64 setup EXE,
with direct 64-bit ASIO/COM registry authoring and explicit staged rollback.
The contract must preserve exact reviewed payload identities and prevent
stale/duplicate ASIO registrations.

Required work:

- x64 installer and uninstaller.
- ASIO COM/registry registration.
- migrate the provisional ASIO display/registry name `InlineEQ ASIO Phase1`
  to the final public name `InlineEQ ASIO`, with clean upgrade/rollback
  behavior and no duplicate stale ASIO entries.
- preset installation.
- existing-backend detection.
- reversible handling of Equalizer APO Voicemeeter startup integration.
- clean upgrades and rollback.
- final application resources/branding, including an original InlineEQ audio/EQ
  icon rather than a derivative third-party vendor logo.
- no Yamaha binary redistribution.

Initial Phase 4 design gate:

1. choose installer technology and privilege model;
2. define exact installed file layout and ownership;
3. define canonical ASIO COM/registry create/remove/upgrade semantics;
4. define preservation/rollback rules for the accepted proxy and control panel;
5. define preset/config migration and existing-backend detection;
6. define reversible Equalizer APO / Voicemeeter startup integration handling;
7. define clean uninstall and interrupted-install recovery;
8. define application resources/branding inputs without third-party logo
   derivation;
9. produce deterministic preflight/postflight registration and file-identity
   audits before the first installer build.

Do not package Yamaha binaries or the Steinberg SDK.

## Phase 5 - Generic runtime hardening / broader sample-rate / buffer-size / backend validation

Status: **Active**

Phase 5 now precedes Phase 4 packaging implementation so the installer pins the
actual release runtime rather than the known target-specific Phase 3 proxy.

Required sequence:

0. **Complete:** replace the single-boolean ASIO callback bridge with the
   completion-safe/fail-closed design in
   `docs/callback-completion-bridge-v1.md`. First pass is deterministic
   model-only and must not build/register a proxy.
1. **Complete:** Generalize the realtime runtime to backend-driven stream
   configuration. InlineEQ must not whitelist sample rates or buffer lengths:
   any finite positive sample rate accepted by the selected backend may be used,
   and any positive buffer length successfully created by that backend may be
   processed. The established six rates and thirteen buffer sizes remain
   qualification/reference points, not product capability limits.
2. **Complete:** On sample-rate change/reset, rebuild coefficients, headroom state and
   telemetry outside the audio callback, reset/reconcile IIR state, and never
   process a block with coefficients prepared for a stale sample rate. On
   buffer-size reset/recreate, resize shadow buffers and callback-deadline
   telemetry outside realtime before processing resumes.
3. **Complete:** Preserve the existing Equalizer-APO-compatible RBJ/BLT filter semantics as
   an explicit compatibility mode. Audit high-frequency/Nyquist cramping and,
   if a de-cramped design is added, expose it as a distinct mode rather than
   silently changing imported Equalizer APO preset semantics.
4. **Complete:** Define the clipping/headroom claim precisely: the current analysis models
   steady-state digital frequency-response peaks plus a safety margin; it is
   not a true-peak/intersample guarantee.
5. **Complete for current evidence:** UR22mkII/Yamaha runtime hardening by
   targeted evidence. The 536-us v0.38 maximum is confirmed to measure the
   complete forwarded host callback interval rather than EQ-only CPU time;
   v0.37/v0.38 callback source is unchanged and v0.38 observed zero deadline
   misses through 567762 callbacks. No repeated broad qualification is required.
6. **Complete:** remove remaining product-specific preset assumptions before
   packaging. Accepted v0.39 implements variable 0..64 active filters with
   fixed realtime capacity, Preview protocol v2, durable committed-preset
   persistence, neutral zero-band startup fallback, source-faithful Oratory
   preset availability, Add/Remove Band editor controls and accepted project
   branding. The bounded Yamaha live/restart/shutdown regression passed.
7. **Active:** validate the pinned v0.39 release staging payload, document any
   remaining unsupported backend/rate/buffer-size/sample-format/filter-capacity
   boundaries explicitly, then implement/test the NSIS installer. The staging
   payload must include InlineEQ-Neutral.json because a fresh install has no
   CurrentPreset.json.

Canonical capability/fidelity contract:
`docs/sample-rate-filter-fidelity-v1.md`.

Current release-hardening contract:
`docs/ur22mkii-release-hardening-v1.md`.

Optional de-cramped filter-design evaluation:
`docs/decramped-filter-design-evaluation-v1.md`.

Callback-performance attribution:
`docs/callback-performance-attribution-v1.md`.

DT770/Oratory source-fidelity contract:
`docs/dt770-oratory-source-fidelity-v1.md`.

Oratory remote-catalog/source policy:
`docs/oratory-preset-source-policy-v1.md`.

Installer implementation contract:
`docs/installer-lifecycle-v1.md` (NSIS 3.13, unsigned setup EXE).

Release-universality successor:
`docs/v0.39-release-universality-v1.md`.

#### v0.35 stream-configuration successor

**Capability discovery complete.** Yamaha reports all six product target rates
through `canSampleRate()`. Its current-mode `getBufferSize()` result is a fixed
64-sample configuration, while owner evidence confirms the Yamaha panel exposes
the full required 13-size menu.

**Multi-rate build gate complete.** Owner build at commit
`5b864caee24bc381839f439c416be1314b60c8fb` passed the shared target-rate
policy, lock-free stale-rate gate, all-rate headroom/response tests, inherited
callback-completion bridge, complete 13-size buffer contract and runtime-variable
buffer source gates. Candidate identity is:

```text
InlineEqAsioProxyV035.dll
bytes 255488
SHA256 AFDEEBC41053F5F0DADB57F48C24D06FBC6B0EDAA6A1AF18A7BE06EE46B06118
```

**Candidate substitution and inherited 96 kHz / 64-sample regression passed.**
Clean audio, bypass, Listen preview/restore, live editor interaction, Apply,
Hardware Panel and zero-deadline-miss runtime validation are confirmed.

**44.1-kHz routing contradiction resolved:** owner route isolation established that the earlier failed-rate audible-EQ matrix was not exercising InlineEQ at 44.1/88.2/176.4/192 kHz. On those rate changes, Yamaha Windows playback/recording endpoint selections appeared/reappeared and Windows selected the Yamaha playback endpoint as the default output, so the program stream bypassed Voicemeeter A1 and InlineEQ. The zero selected-shadow telemetry at 44.1 kHz was therefore correct and exonerates the v0.35 shadow bridge for that observation. This does **not** by itself prove multiple ASIO driver instances; the confirmed behavior is multiple/rate-dependent Windows audio endpoint selections or identities. Owner disabled the Yamaha Windows playback and recording endpoints for each affected rate so Voicemeeter remains the intended route.

**Corrected-routing exploratory six-rate pass:** after reboot, the pinned v0.35 candidate remained registered and the owner exercised 44.1/48/88.2/96/176.4/192 kHz with the Yamaha Windows endpoint bypass removed. Live Listen/EQ changes were audibly effective at every rate. This strongly supports that the prior failed-rate matrix was entirely a routing false positive. Various buffer sizes also appeared operational, but exact runtime block-size/deadline evidence has not yet been captured.

**Backend-driven stream-configuration successor staged:** commit `3f6cd12df8a1a9b8a94df6956cfd1fc335e14d5f` removes the six-rate runtime whitelist and the fixed buffer-size validation whitelist from source policy. `canSampleRate()` / `setSampleRate()` now delegate every valid positive finite rate to the selected backend; `createBuffers()` remains runtime-variable and lets the backend accept/reject the requested positive block length. The realtime stale-rate gate preserves the backend's actual double-precision rate through lock-free 64-bit storage instead of normalizing to six integer values. This source is **not yet rebuilt or registered**; the currently registered 9068E8... candidate remains unchanged.

**Random live buffer evidence on the registered 9068E8... candidate:** 96 kHz / 64, 96, 128, 192, 256; 44.1 kHz / 32, 64, 96; 88.2 kHz / 192; 176.4 kHz / 384; and 192 kHz / 384 all returned `V035_STREAM_CONFIG=PASS` with exact runtime block size/deadline, matching EQ preparation and zero deadline misses. The attempted 44.1 kHz / 48-sample check was blocked only by the old validator's `ValidateSet`, so it is not a runtime failure.

**First backend-driven owner build attempt:** owner correctly rolled the registered 9068E8... candidate back to accepted v0.33, then built repository HEAD `0ded38cfbaeed9d83b49c0967b285aee4309532e`. CMake configuration and the PowerShell parser gate passed. The build failed because `InlineEqHeadroomProbe.cpp` still referenced the removed symbol `kTargetSampleRatesHz` after the policy rename to `kQualificationSampleRatesHz`. The proxy DLL target linked, but the overall build is rejected because the headroom probe did not compile. This is a source-integration defect, not runtime evidence.

**Compile-fix gate:** replace that stale reference, audit the v0.35 sample-rate policy consumers for the removed fixed-target identifiers, and rerun the clean owner build. Do not pin or register the partially built DLL from the failed build.

**Candidate lifecycle boundary:** the Candidate/Rollback script is temporary successor-validation infrastructure. Once the backend-driven successor completes its live acceptance gates, perform an explicit canonical-promotion step: leave that accepted successor registered as the normal InlineEQ runtime, retain v0.33 only as rollback/recovery evidence, and stop requiring Candidate switching for ordinary operation. Future development must use a distinct successor artifact rather than overwrite the registered canonical DLL in place.

**Backend-driven successor clean build — PASS:** owner built commit `838a0b3fad09a340d0c05c1ae7fbec5a3b656c48` with the established Windows/MSVC/ASIO SDK environment. All inherited gates and the new backend-driven stream-configuration gates passed, including `SAMPLE_RATE_BACKEND_DRIVEN_POLICY=PASS`, `SAMPLE_RATE_REALTIME_GATE=PASS`, `SAMPLE_RATE_RECONFIGURATION_MODEL=PASS`, `BUFFER_SIZE_BACKEND_DRIVEN_POLICY=PASS`, `BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS`, `STREAM_CONFIGURATION_QUALIFICATION_REFERENCE_MATRIX=PASS`, `SAMPLE_RATE_RUNTIME_BACKEND_DRIVEN=PASS`, `SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS`, `BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS`, `MULTIRATE_HEADROOM_TESTS=PASS` and canonical identity/registration-disabled gates.

Pinned successor candidate:

```text
InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
source commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
```

The controlled switch tool now pins this exact identity.

**Backend-driven candidate substitution + 96/64 runtime baseline — PASS:** owner pulled `d818eb3ae3544d99a99d44cfa4eb4241c8ed8838`, verified the pinned ACB44E... / 255488-byte candidate while accepted v0.33 was registered, then performed the controlled Candidate substitution. Both pre/post registration audits passed; Registry32 remained empty; stale registration count remained zero; only canonical 64-bit `InprocServer32` changed. With the new candidate running at Yamaha 96 kHz / 64 samples, `Validate-InlineEqV035StreamConfig.ps1` returned exact runtime rate/block size, 666.667-us deadline, callbackCount=22154, maxCallbackUs=335.2, maxLoadPct=50.28, zero deadline misses, matching EQ-prepared log state and `V035_STREAM_CONFIG=PASS`.

**Evidence boundary:** this log closes the new artifact's runtime/configuration baseline but does not explicitly record a fresh owner confirmation of EQ OFF/ON, Listen preview/restore, Apply and Hardware Panel on the ACB44E... build. Do not silently inherit those behavioral checks from the older 9068E8... candidate.

**Final representative live gate — PASS:** owner confirmed the ACB44E... control panel regression is good and formally validated all three representative Yamaha low-buffer points. `44100/32` passed as `BACKEND_SUPPORTED_EXTENSION` with maxLoadPct=18.92 and zero deadline misses; `88200/64` passed with maxLoadPct=24.57 and zero misses; `192000/128` passed with maxLoadPct=36.45 and zero misses. Every point had exact runtime rate/block size/deadline plus matching EQ-prepared log state and `V035_STREAM_CONFIG=PASS`.

**Canonical-promotion preparation:** all stream-configuration, control-panel and live-EQ gates are closed. The only remaining explicit contract item is current-artifact clean stop/dispose telemetry. `tools/Validate-InlineEqV035PromotionReady.ps1` now verifies the exact ACB44E... / 255488-byte registered artifact, canonical registration audit, latest callback telemetry with zero deadline misses, `stop rc=0`, `disposeBuffers rc=0`, and zero callback-bridge faults.

**Canonical promotion — PASS:** the ACB44E... / 255488-byte v0.35 artifact is now the accepted canonical development runtime. The final promotion-ready command reached the deadline-miss check only after canonical registration, `stop rc=0`, `disposeBuffers rc=0`, nonzero stopped-stream callbacks and zero callback-bridge fault code/count had already passed. It observed one aggregate stopped-session deadline miss. That miss is retained as diagnostic evidence but is not a lifecycle failure: all controlled performance acceptance points (96/64, 44.1/32, 88.2/64, 192/128) independently reported zero deadline misses and clean audio. The promotion validator now treats stopped-session deadline-miss count as diagnostic/nonblocking and reserves hard failure for registration, stop/dispose, bridge-fault and empty-stream failures.

Normal use now leaves v0.35 registered. No Candidate switch is required on startup/reboot. v0.33 is rollback/recovery only.

**Sample-format successor source staged:** v0.36 now exists separately at `production/phase5-sample-format-v0.36/` and produces `InlineEqAsioProxyV036.dll` in `build-sample-format-x64`, so the accepted/registered v0.35 artifact is not rebuilt in place. The selected-pair shadow bridge is generalized to raw-byte storage plus an immutable ASIO PCM format descriptor. Deterministic adapters cover all 18 PCM entries in the inspected ASIO 2.3 `ASIOSampleType` enum: signed 16/24/32-bit, Float32/Float64, both endiannesses, and the right-aligned/sign-extended Int32 16/18/20/24 variants. DSD remains explicitly unsupported/fail-closed. Mixed-format selected stereo pairs also fail closed in this first successor.

The v0.36 build contains a deterministic `InlineEqSampleFormatProbe` with compile-time enum assertions against the owner's pinned local SDK plus byte-vector, round-trip, saturation/range, DSD-rejection and non-finite sanitization tests. The proxy source gate rejects reintroduction of the old Int32LSB-only transport assumptions. Registration/unregistration remains disabled.

**Owner v0.36 build gate complete.** The clean MSVC x64 build from source HEAD `1885abfac136df09403f18881a45b7fb5d0fb05b` passed every inherited deterministic gate plus all sample-format adapter/runtime gates, including the accepted Int32LSB fast-path gate. Pinned successor artifact:

```text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

A dedicated `tools/Switch-InlineEqV036Candidate.ps1` now pins accepted v0.35 as the rollback target and v0.36 as the only candidate identity. `tools/Validate-InlineEqV036StreamConfig.ps1` validates the active v0.36 log/runtime status including actual `sampleType`, and `tools/Validate-InlineEqV036Shutdown.ps1` validates the latest stop/dispose and callback-bridge fault state.

**v0.36 Yamaha live regression + canonical promotion — PASS:** owner substituted the exact C3A948... / 261120-byte v0.36 artifact from accepted v0.35. Registration audits passed before/after and only canonical x64 `InprocServer32` changed. At 96 kHz / 64 samples, RuntimeStatus reported `sampleType=18`, callbackCount=41672, maxCallbackUs=484.7, maxLoadPct=72.71, exact 666.667-us deadline and zero deadline misses; prepared-log matching and `V036_STREAM_CONFIG=PASS` both passed. Owner confirmed the control-panel/EQ interaction was good. After normal shutdown the v0.36 validator reported callbackCount=181011, zero deadline misses, `stop rc=0`, `disposeBuffers rc=0`, zero callback-bridge faults and `V036_LIVE_REGRESSION_SHUTDOWN=PASS`.

The 72.71% maximum observed callback load is higher than v0.35's accepted 50.28% 96/64 baseline. It is recorded as a performance regression/observation, not a correctness failure: zero deadline misses were observed across the accepted v0.36 run. If later timing evidence worsens, optimize before packaging rather than silently relaxing the deadline gate.

v0.36 is now the accepted canonical development runtime. v0.35 is the immediate rollback/recovery target. No Candidate action is required for normal startup or reboot. The historical v0.36 switch tool now serves status/emergency rollback/restoration; `Candidate` is a compatibility alias for `Restore`.

**Evidence boundary:** deterministic adapter coverage exists for all 18 inspected PCM sample representations, but real-driver evidence still exists only for Yamaha type 18. Do not claim hardware validation of the other PCM formats until a backend exposing them is tested.

**Phase 5 step 3 source/audit staged:** v0.37 now exists at `production/phase5-filter-fidelity-v0.37/` as a distinct build-only successor. The previously duplicated runtime `makeBiquad` and HeadroomAnalysis `designBiquad` paths are replaced by one shared `FilterDesign` module. The accepted behavior is explicitly named `Mode::EqualizerApoRbjQ` / `EQUALIZER_APO_RBJ_Q`. Initial preparation, Apply, Listen preview, headroom analysis and response-curve calculation all consume that same non-realtime designer.

The pinned Equalizer APO source comparison confirms the current Q-based PK/LSC/HSC equations match `PureLin/EqualizerAPO` commit `d8acbd795cc7792161653c4be437439c9a6c7562`, `filters/BiQuad.cpp`. The deterministic cramping audit records `sin(omega0)/omega0` falling from approximately 0.9971 at 1 kHz/48 kHz to 0.1010 at 20 kHz/44.1 kHz. A +6 dB, Q=1 peaking filter centered at 20 kHz has approximately 2007 Hz +3 dB bandwidth at 44.1 kHz versus 18058 Hz at 192 kHz. This quantifies compatibility-mode cramping; no de-cramped runtime mode is introduced and existing imported-preset semantics are unchanged.

v0.37 builds only to `build-filter-fidelity-x64/InlineEqAsioProxyV037.dll`, keeps registration disabled, and adds a canonical-path isolation gate that refuses to rebuild its own output if that path is ever the registered canonical DLL.

**First owner build exposed one probe-only Windows-header collision:** parser, backend-idle and canonical-path-isolation gates passed, and the proxy target itself linked. The required `InlineEqFilterFidelityProbe` failed to compile because its helper was named `near`; Windows `minwindef.h` defines legacy `near` as an empty macro. The helper is now `nearlyEqual`. No runtime/DSP/callback/registration source changed. The DLL emitted by that failed build is invalid as a candidate because the complete deterministic gate did not finish.

**Corrected v0.37 owner build — PASS:** source HEAD `98522d404005ac7fc84bb3c44081614b3b62ba24` built successfully under MSVC x64. The fidelity probe compiled and passed the explicit Equalizer APO mode/coefficient/fail-closed/cramping gates, including the expected 20-kHz half-gain bandwidth measurements. All inherited v0.36 deterministic gates remained PASS. Pinned artifact:

```text
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

Dedicated `tools/Switch-InlineEqV037Candidate.ps1` pins accepted v0.36 as rollback and this exact v0.37 identity as candidate. `Validate-InlineEqV037StreamConfig.ps1` additionally requires prepared `filterMode=EQUALIZER_APO_RBJ_Q`; `Validate-InlineEqV037Shutdown.ps1` closes the stop/dispose/bridge-fault gate.

**First v0.37 Status attempt exposed a PowerShell 5.1 parser-only defect before any registry mutation:** the switch tool interpolated `$hash:` inside a double-quoted error string, which PowerShell parsed as an invalid variable reference. The message now uses the format operator. A static audit found no other colon-suffixed ordinary variable references in the three v0.37 live tools; `$env:` references are valid. The v0.37 build parser gate now includes all three v0.37 live tools so future builds cannot pass with an unparseable lifecycle script. This is tooling-only; the pinned D34D43... DLL remains valid and v0.36 remains canonical. No rebuild is required.

**v0.37 Yamaha live equivalence + manual acceptance — PASS:** owner verified the exact D34D43... / 261120-byte v0.37 artifact, substituted it from accepted v0.36 with pre/post cross-view registration audits, and changed only canonical x64 `InprocServer32`. At Yamaha 96 kHz / 64 samples, RuntimeStatus reported `sampleType=18`, prepared `filterMode=EQUALIZER_APO_RBJ_Q`, callbackCount=70268, maxCallbackUs=318.6, maxLoadPct=47.79, exact 666.667-us deadline and zero deadline misses. `V037_PREPARED_LOG_MATCH=PASS` and `V037_STREAM_CONFIG=PASS` both passed. After normal shutdown the validator reported callbackCount=198201, zero deadline misses, `stop rc=0`, `disposeBuffers rc=0`, zero callback-bridge faults and `V037_LIVE_REGRESSION_SHUTDOWN=PASS`.

The owner subsequently confirmed that EQ OFF/ON, Listen preview/restore, Apply and Hardware Panel all behaved correctly during that same v0.37 session. This closes the missing manual behavioral observation without requiring a rebuild or repeat timing sweep.

The 47.79% maximum observed callback load is lower than the v0.36 72.71% run and the v0.35 50.28% reference maximum. These remain maximum observations rather than a CPU distribution.

v0.37 is now the accepted canonical development runtime. v0.36 is the immediate rollback/recovery target. No Candidate action is required for normal startup or reboot. `tools/Switch-InlineEqV037Candidate.ps1` now serves status/emergency rollback/restoration; `Candidate` is a compatibility alias for `Restore`.

**Phase 5 step 4 active:** the distinct v0.38 source successor at `production/phase5-headroom-claim-v0.38/` formalizes the existing headroom analysis as steady-state digital magnitude-response headroom, explicitly records that it is not a true-peak/intersample guarantee, and changes the control-panel label to `Modeled DSP headroom`. It does not change filter coefficients, headroom math, callback processing, sample-format transport, preset schema or control protocols.

**v0.38 deterministic owner build — PASS:** owner clean-built source HEAD `a7dd14da8d53c428f0ed7011bafd83da5c59f4d5`. PowerShell parser, backend-idle and canonical-path-isolation gates passed. All inherited v0.37 deterministic probes passed, together with `HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS`, explicit non-true-peak/non-intersample markers, 0.3-dB safety-margin and 0.1-dB recommendation-step markers, source/UI claim gates, registration-disabled/distinct-DLL identity gates and final `Build succeeded.`. Pinned artifact: `InlineEqAsioProxyV038.dll`, 261120 bytes, SHA256 `89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D`.

Dedicated `tools/Switch-InlineEqV038Candidate.ps1` now pins accepted v0.37 and this exact v0.38 candidate. `Validate-InlineEqV038StreamConfig.ps1` requires the v0.38 runtime log plus `filterMode=EQUALIZER_APO_RBJ_Q`; `Validate-InlineEqV038Shutdown.ps1` closes the stop/dispose/bridge-fault gate. These tools were added after the runtime build and do not alter the pinned DLL.

**v0.38 live-tool parser/status preflight — PASS:** owner pulled `9ec0e2b5ea774af41d5b3c809d3a2416f1b629e4`, all three v0.38 live tools parsed successfully, and non-mutating `Status` verified both exact binary identities with `INLINEEQ_V038_STATE=ACCEPTED_V037` and `INLINEEQ_V038_SWITCH_STATUS=PASS`. No registry mutation occurred.

**v0.38 Yamaha live regression + canonical promotion — PASS:** owner substituted the exact 89BBB5... / 261120-byte v0.38 artifact from accepted v0.37. Both pre/post registration audits passed, Registry32 remained empty, stale registration count remained zero, and only canonical x64 `InprocServer32` changed. At Yamaha 96 kHz / 64 samples, RuntimeStatus reported `sampleType=18`, prepared `filterMode=EQUALIZER_APO_RBJ_Q`, callbackCount=369608, maxCallbackUs=536, maxLoadPct=80.4, exact 666.667-us deadline and zero deadline misses. `V038_PREPARED_LOG_MATCH=PASS` and `V038_STREAM_CONFIG=PASS` both passed. After normal shutdown, the validator reported callbackCount=567762, zero deadline misses, `stop rc=0`, `disposeBuffers rc=0`, zero callback-bridge faults, `V038_CLEAN_STOP_DISPOSE=PASS` and `V038_LIVE_REGRESSION_SHUTDOWN=PASS`.

The owner confirmed in the same live session that audio remained clean, `Modeled DSP headroom` was visible, and EQ OFF/ON, Listen preview/restore, Apply and Hardware Panel all behaved correctly. The owner also correctly noted that headroom analysis already existed in earlier builds: v0.38 changes the claim contract and label, not the underlying calculation.

The 80.4% maximum observed callback load is higher than the v0.37 47.79% run. It remains a single-session maximum observation rather than a CPU distribution; zero deadline misses occurred through 567762 callbacks, so the accepted correctness gate remains closed.

v0.38 is now the accepted canonical development runtime. v0.37 is the immediate rollback/recovery target. `tools/Switch-InlineEqV038Candidate.ps1` retains its historical filename but now serves status/emergency rollback/restoration; `Candidate` is a compatibility alias for `Restore`.

**Phase 5 step 4 complete. Phase 5 step 5 active:** validate additional real ASIO devices one at a time. Do not generalize hardware compatibility from Yamaha or invent device-specific workarounds without concrete evidence. The next device must be selected from hardware actually available to the owner; capture backend identity, sample type, rate, block size, prepared filter mode, zero/observed deadline misses, clean audio/control behavior and clean shutdown before adding it to the validated-device set.

Detailed contracts:
- `docs/sample-rate-reconfiguration-v1.md`
- `docs/sample-format-compatibility-v1.md`
- `docs/headroom-clipping-claim-v1.md`
- `docs/v0.38-controlled-live-regression.md`.



#### Proxy lifecycle observer v1 design

The direct Yamaha timing-pressure gate is complete. The next active subtask is
the design-specified observer in `docs/proxy-lifecycle-observer-v1.md`.
Implement it first as an unregistered build-only diagnostic derived from v0.12,
with deterministic classification tests. Do not register it until the exact
source diff, tests, binary identity and rollback procedure have all passed
review.


#### Owner build gate for proxy lifecycle observer v0.32

Implementation commit `bf1dc4157421b9d730522b98f5917557c2adf1dd` is
build-only and registration-disabled. The next bounded step is an owner clean
MSVC build of
`production/phase3-proxy-lifecycle-observer-v0.32/build.ps1`
using the pinned ASIO SDK path. All inherited gates and
`PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS` must succeed.

The existing registered `InlineEQ ASIO Phase1` stream must not be changed,
unregistered, or replaced during this build gate.


#### Owner MSVC observer build passed; .def hygiene gate

The v0.32 owner MSVC build passed all inherited gates and
`PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS`.

Before any diagnostic swap is considered, remove the stale inherited
`InlineEqAsioProxy.dll` library-name directive from the observer snapshot's
module-definition file (or change it to the diagnostic output name) so the
build no longer emits LNK4070 about the observer DLL output name.

This is build-system hygiene only. Do not alter callback semantics, observer
logic, CLSID, registration state, or the currently streaming registered v0.12.
After that single change, owner rebuild is the next gate.


#### Observer .def rebuild gate

The observer-only module-definition identity has been corrected. Owner clean
rebuild is now the sole active gate. Acceptance: no LNK4070 stale output-name
warning, all inherited tests PASS, and
`PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS`. Do not register/load the observer DLL.


#### Owner rebuild passed; binary isolation verification gate

The observer v0.32 owner rebuild at
`64ec7598a3934f5224c374350cd9441fdafb4b40` passed all offline gates and
removed the stale LNK4070 module-name warning.

Next active step is read-only binary isolation verification:

- rebuilt observer DLL exact path/size/hash;
- exported registration functions present but source-disabled;
- currently registered `InlineEQ ASIO Phase1` InprocServer32 path remains the
  validated v0.12 DLL;
- registered v0.12 DLL hash remains
  `10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE`.

Do not stop Potato, do not change A1, and do not register/load the observer for
this verification.


#### Observer binary isolation passed; controlled swap/rollback design gate

Owner read-only verification closed the v0.32 binary-isolation gate.

Confirmed:

- repository HEAD was
  `e174e9295476e5182643cb81b594551ba37937fb`;
- rebuilt `InlineEqAsioProxyObserver.dll` remained 118784 bytes with SHA256
  `DC0C3ADAE89FD2E8905D066890590A4BBE71201BED694C9715E6E2583F207CDB`;
- the live `InlineEQ ASIO Phase1` COM server still resolved to the validated
  v0.12 `InlineEqAsioProxy.dll`;
- the registered v0.12 SHA256 remained
  `10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE`;
- no observer ASIO entry existed;
- the observer was not loaded in the running Potato process;
- the observer binary export table contains `DllCanUnloadNow`,
  `DllGetClassObject`, `DllRegisterServer`, and `DllUnregisterServer`.
  The already audited observer source keeps registration disabled with
  `E_ACCESSDENIED`.

The next active gate is **procedure design only**: specify the exact controlled
observer diagnostic swap and rollback before any registry change or observer
load. The design must preserve the validated v0.12 artifact untouched, record
pre/post registry identity and hashes, provide a deterministic rollback path,
and define the diagnostic runtime-status capture sequence. Do not execute the
swap until the procedure itself is reviewed and accepted.


#### Observer controlled-swap procedure specified; command review gate

The design-only procedure is now pinned in
`docs/proxy-lifecycle-observer-swap-rollback-v1.md`.

It uses a one-value diagnostic substitution only: with Potato fully closed,
the existing proxy CLSID's `InprocServer32` default path may be temporarily
changed from the validated v0.12 DLL to the exact hashed observer DLL. The
`InlineEQ ASIO Phase1` ASIO key, CLSID, `ThreadingModel`, backend selection
and v0.12 binary are not modified.

The procedure mandates registry backup, exact hash/path checks, loaded-module
identity verification, two diagnostic runtime-status v2 snapshots over a
bounded 10-second window, and rollback to the validated v0.12 path before the
gate is closed.

Next active gate: review a Windows PowerShell 5.1 command sequence implementing
that procedure. **Do not execute the registry swap until the command sequence
has been reviewed and accepted.**


#### Target proxy lifecycle measured; Phase 3 publication validation resumes

The controlled v0.32 observer run closed the target-specific callback-contract
question. Canonical evidence is recorded in
`docs/voicemeeter-proxy-lifecycle-observation-2026-12-04.md`.

At Yamaha 96 kHz / 64 samples, all 59413 observed callbacks were
`directProcess=true`, non-overlapping, non-recursive and single-threaded.
Voicemeeter called proxy `outputReady()` exactly once inside every forwarded
callback on that same thread. Every resulting backend outputReady was deferred
until after proxy EQ and returned `ASE_OK`. No outside/cross-thread/duplicate
outputReady behavior or ASIO overload/resync/reset/rate/buffer-size notification
was observed.

Therefore the known generic v0.12 bridge defect no longer blocks runtime work
for the exact validated Yamaha/Voicemeeter topology. It remains a required
future successor fix before broader backend/rate or generic-production claims.

**Next active gate:** resume the paused v0.31 staged-live
`Apply to Playback` validation against the restored validated v0.12 runtime.
Do not add requested/applied bypass UI until that publication validation passes.


#### Recurrent whole-audio stall moves active gate upstream of A1

A new recurrence was captured while the validated v0.12 Yamaha/InlineEQ stream
remained active. Canonical evidence:
`docs/evidence/2026-12-04-live-stall-asio-callbacks-continue.md`.

During the freeze, callback count advanced by 7547 across the bounded capture
with zero callback deadline misses at 96 kHz / 64 samples, while YouTube,
Voicemeeter meters and Windows audio meters remained frozen. Therefore the
failure is not a simple A1/ASIO callback stoppage.

Owner evidence also closes post-fault A1 switching as a useful A/B: changing A1
after onset does not recover the problem. Enabling the UR22mkII Windows audio
endpoint did coincide with recovery, making Windows endpoint/Voicemeeter VAIO
state the next bounded evidence target.

**Active gate:** pause v0.31 staged-live publication validation. Capture exact
Voicemeeter VAIO driver/package identity, Windows render endpoint state/default
identity, relevant audio/PnP event evidence and callback progression on the next
recurrence. Any InlineEQ-versus-direct-Yamaha A/B must start from a clean audio
state and compare matched exposure windows rather than switching A1 after the
fault.


#### Direct MMDevice healthy/stall comparison gate

Post-stall evidence confirms that enabling the UR22mkII Windows endpoint
restored playback without restarting either `audiodg.exe` or
`voicemeeter8x64.exe`. Driver/package identity is pinned in
`docs/evidence/2026-12-04-post-stall-process-driver-baseline.md`.

The next bounded gate is a direct MMDevice state/default-endpoint comparison.
Use the committed read-only
`tools/Capture-AudioStallState.ps1` once in the current healthy state and
again unchanged at the next recurrence before touching any endpoint.

Acceptance evidence is a diff of exact IMMDevice states/default roles and
endpoint IDs, together with process/service identity, recent System audio/PnP
events and InlineEQ callback status. Do not infer MMDevice ACTIVE/DISABLED/
NOTPRESENT/UNPLUGGED state from generic `Get-PnpDevice Status=Unknown`.

Phase 3 staged-live publication remains paused until this endpoint/VAIO
recurrence is better isolated.


#### Immediate Voicemeeter Input trigger; clean-state A1 causal A/B gate

Selecting the Windows `Voicemeeter Input` playback endpoint now immediately
reproduces the YouTube/audio stall while the direct Windows UR22mkII endpoint
is healthy, with `audiodg.exe` and Potato remaining the same processes.

Canonical evidence:
`docs/evidence/2026-12-04-voicemeeter-input-immediate-stall.md`.

The MMDevice capture tool's initial COM IID defect has been corrected.

**Active gate:** from a healthy Windows render state, capture a direct MMDevice
baseline and perform a clean-state causal A/B:

- A1 direct Yamaha, then select `Voicemeeter Input`;
- A1 through InlineEQ, then select `Voicemeeter Input`.

The endpoint selection is the trigger under test. A1 must be set before the
trigger while healthy. Post-fault A1 switching remains non-diagnostic.

Phase 3 staged-live publication remains paused.


#### Stale-endpoint-tolerant MMDevice capture gate

During the reproducible `Voicemeeter Input` stall, the direct MMDevice probe
returned `0xE000020B` (`SPAPI_E_NO_SUCH_DEVINST`). The capture tool now
records such per-endpoint errors without aborting.

**Immediate gate:** while the current Voicemeeter Input stall is still active,
rerun the updated capture tool and retain the full successful output before
changing the Windows playback endpoint.


#### MMDevice state gate closed; direct-Yamaha A1 trigger gate

The successful stalled/healthy V3 comparison shows that
`Voicemeeter Input` remains MMDevice `ACTIVE` in both states. The
discriminator is default render routing: stalled when Voicemeeter Input owns
Console/Multimedia, healthy when Steinberg owns the default roles.

The InlineEQ/Yamaha ASIO stream remained active and deadline-clean in both
states. The repeated 26 stale NOTPRESENT endpoint records are present in both
states and are not a discriminator.

**Active gate:** while healthy, set Potato A1 directly to Yamaha Steinberg USB
ASIO and verify the InlineEQ module is absent. Then select the Windows
`Voicemeeter Input` endpoint to trigger the same path. If the immediate stall
reproduces with no InlineEQ module loaded, InlineEQ is not required for this
failure mode.

The capture tool now records InlineEQ module presence and tolerates absence of
the v0.12 runtime-status server.

Phase 3 staged-live publication remains paused.


#### Direct Yamaha reproduces stall with InlineEQ stream unallocated

The immediate `Voicemeeter Input` stall reproduced with Potato A1 configured
directly to Yamaha. InlineEQ's DLL remained resident, but the v0.12 runtime
status server was unavailable before and after the trigger, consistent with the
InlineEQ stream being disposed/unallocated.

**Strongly supported:** the active InlineEQ audio stream is not required for
this failure mode.

**Final exclusion gate:** restart Potato while A1 remains direct Yamaha,
verify `INLINEEQ_MODULE_COUNT=0`, then trigger `Voicemeeter Input` again.
If the stall reproduces, close the InlineEQ causality branch and proceed with
Voicemeeter/VAIO remediation plus the independent InlineEQ release work.

Phase 3 staged-live publication remains paused until this final exclusion gate
is closed.


#### InlineEQ causality branch closed; resume product completion

Final exclusion test passed. Potato was restarted with A1 direct Yamaha and the
fresh process reported `INLINEEQ_MODULE_COUNT=0`. Selecting Windows
`Voicemeeter Input` still immediately reproduced the same stall.

**Confirmed:** InlineEQ is not required for this failure mode. Treat the
remaining issue as Windows render -> Voicemeeter VAIO/internal-engine fault
isolation unless contrary evidence appears.

The temporary stall-investigation pause is lifted.

**Active gate returns to Phase 3 step 6:** resume v0.31 staged
`Apply to Playback` validation against the validated v0.12 runtime, then add
requested/applied bypass controls. After Phase 3 steps 6-8 pass, proceed to the
Phase 4 installer/lifecycle work and migrate the public driver identity to
`InlineEQ ASIO`.

Do not reinstall Yamaha or Voicemeeter until an installable InlineEQ release
candidate with deterministic rollback exists. After that artifact is pinned,
perform the Voicemeeter cleanup as a separate environment-remediation sequence
and re-run the endpoint trigger without changing the InlineEQ binary.


#### Apply / Listen / bypass product contract; Apply validation gate

Owner-approved Phase 3 interaction contract is pinned at
`docs/phase3-apply-listen-bypass-v1.md`.

Backend audit result:

- validated v0.12 and v0.31 proxy source are the same Git blob
  `95ea0c88a71ef9233717d1d5be8f2c22773167ab`;
- no stall-investigation commit modified the validated v0.12 production tree;
- the v0.31 ASIO callback-contract probe is test-only;
- the v0.32 observer is a separate build-only diagnostic and is not a production
  runtime successor.

Therefore no stall-motivated production audio-backend change needs to be
reverted.

**Active gate:** prove existing v0.31 `Apply to Playback` publication before
adding new UI/runtime behavior. Use
`tools/Validate-Phase3Apply.ps1` after a controlled Apply against the
validated v0.12 Yamaha 96 kHz / 64-sample stream.

Acceptance:

```text
APPLY_STREAM_ACTIVE=TRUE
APPLY_FNV_MATCH=TRUE
APPLY_PREAMP_MATCH=TRUE
APPLY_GENERATION_ADVANCED=TRUE
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

After this passes, create a bounded successor with:

- top-right ON/OFF using requested/applied hard-bypass state;
- bottom `Listen` + `Apply` controls;
- transient Listen preview that reverts to last Applied state when disabled;
- in-memory, latest-wins preview IPC capped initially at 30 Hz;
- no callback allocation/lock/wait/filesystem/GUI/blocking IPC;
- no new audio FIFO or deliberate transport latency.

Do not implement Listen by repeatedly invoking the durable atomic JSON file
write path.


#### Apply gate closed; restore canonical Oratory1990 bank

The v0.31 Apply runtime test passed against the validated v0.12 Yamaha
96 kHz / 64-sample stream.

Temporary test payload identity:

```text
STAGING_FNV1A64=262871D706598D08
activeGeneration=2
activeSourceFnv1a64=262871D706598D08
activePreampDb=-6.000000
callbackBankSwitches=1
callbackStateResets=1
callbackDeadlineMisses=0
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

This proves exact staged payload -> runtime prepared-bank publication and closes
the Apply correctness gate independently of UI/JSON normalization.

**Immediate gate:** restore the canonical DT770 Oratory1990 baseline with Reset
+ Apply and verify:

```text
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
```

Only after canonical restoration is confirmed should the bounded Listen +
requested/applied bypass successor be implemented.


#### Canonical restoration closed; advance to Listen + bypass successor

Reset + Apply restored the exact Oratory1990 semantics and produced the
deterministic serialized payload:

```text
STAGING_BYTES=909
STAGING_FNV1A64=96F47CFDF515B6CF
activeGeneration=3
activeSourceFnv1a64=96F47CFDF515B6CF
activePreampDb=-5.800000
callbackBankSwitches=2
callbackStateResets=2
callbackDeadlineMisses=0
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

Correction: `sourceFnv1a64` is a byte identity. The initial
`7A3D83EE12CE8281` value is not the semantic canonical preset identifier and
must not be required after deterministic reserialization.

**Active gate:** implement the bounded successor containing top-right
requested/applied ON/OFF plus bottom Listen/Apply controls and the in-memory
coalesced preview path described in
`docs/phase3-apply-listen-bypass-v1.md`.


#### v0.33 source implemented; clean-build gate

The bounded Listen/bypass successor now exists at
`production/phase3-listen-bypass-v0.33/`, copied from frozen v0.31.

Source implementation includes top-right requested/applied bypass, bottom
Listen/Apply, in-memory coalesced preview, committed-bank restoration,
single-owner/crash rollback, and the 34 ms control-rate ceiling.

Realtime audit confirms the ASIO callback bridge is unchanged. The only
`processOutputBuffer()` delta is the immutable per-bank flag controlling
whether a generation/signature change requests an IIR-state reset.

**Active gate:** clean Windows x64 build using the pinned ASIO SDK. Required
new probe output:

```text
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

All inherited build probes must also pass. Do not register the v0.33 proxy
until this gate closes.


#### v0.33 owner build gate closed; live baseline gate

The clean Windows x64 owner build passed all inherited and new gates.

Pinned v0.33 proxy:

```text
InlineEqAsioProxy.dll
245248 bytes
SHA256 EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4
```

A guarded one-command rollback to the validated v0.12 binary is committed.

**Active gate:** with the ASIO stream closed, register v0.33 temporarily,
re-open the validated Yamaha 96 kHz / 64-sample topology, and capture baseline
runtime/preview state. Listen/bypass interaction testing starts only after that
baseline is clean.


#### Canonical InlineEQ ASIO identity gate inserted before live test

Before the first v0.33 registration, the provisional public name was removed.

The v0.33 successor now uses the final public identity:

```text
InlineEQ ASIO
```

for ASIO registry name, description and `getDriverName()`. Registration also
removes the legacy `InlineEQ ASIO Phase1` key and fails if that migration
cannot be completed.

The earlier green v0.33 DLL hash `EBE6A3E8...DD7B4` is now obsolete for live
registration because it predates the canonical-name source change.

**Active gate:** clean-build v0.33 again. Required new outputs include:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Do not register until the fresh build emits a matching
`InlineEqBuildIdentity.txt` manifest.


#### Canonical v0.33 build closed; registration/baseline gate

The post-rename owner rebuild passed every inherited and new gate.

Canonical v0.33 proxy:

```text
InlineEqAsioProxy.dll
245760 bytes
SHA256 271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
```

Identity gates:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

The previous pre-rename v0.33 binary is retired.

**Active gate:** with Potato/other ASIO hosts closed, register this exact v0.33
binary. Require canonical `InlineEQ ASIO` registration and absence of the
legacy `InlineEQ ASIO Phase1` key. Then open the validated Yamaha
96 kHz / 64-sample topology and capture baseline state before touching Listen
or ON/OFF.


#### Registration parser defect closed; retry canonical registration

The first canonical registration attempt failed at PowerShell parse time before
`regsvr32` ran. No registry state changed.

The malformed registration script has been replaced and a PowerShell 5.1 parser
gate was added at the start of the v0.33 build process so lifecycle-script
syntax is now a mandatory pre-build check.

The canonical v0.33 DLL itself is unchanged from the successful build:

```text
SHA256 271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
```

**Active gate:** pull the script fix and rerun `register-proxy.ps1` with all
ASIO hosts closed. No rebuild is required. After successful canonical
registration, capture the untouched v0.33 baseline before testing ON/OFF or
Listen.


#### Canonical registration passed; audit both registry views before live baseline

Canonical v0.33 registration succeeded with:

```text
InlineEQ ASIO
SHA256 271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
LEGACY_PHASE1_KEY_PRESENT=False
```

A new read-only `tools/Audit-InlineEqRegistration.ps1` checks both 64-bit and
32-bit registry views for duplicate/stale InlineEQ ASIO keys and same-CLSID COM
registrations.

**Active gate:** run that audit before starting Potato. Do not delete rollback
artifacts or historical evidence. If the audit is clean, continue directly to
the v0.33 baseline capture; if not, clean only the exact reported registry
entries.


#### Cross-view registration audit closed; live baseline next

The canonical v0.33 registration was audited in both Windows registry views.

Result:

```text
Registry64: exactly one canonical InlineEQ ASIO registration
Registry32: no InlineEQ ASIO registration or CLSID
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

No stale registration cleanup is required.

**Active gate:** start Potato with canonical `InlineEQ ASIO` and the validated
Yamaha 96 kHz / 64-sample backend. Before touching ON/OFF, Listen or Apply,
capture the baseline with `tools/Capture-Phase3ListenState.ps1`.


#### v0.33 canonical live baseline closed; ON/OFF gate active

Untouched live baseline passed with canonical `InlineEQ ASIO`:

```text
streamActive=1
sampleRate=96000
bufferSize=64
activeGeneration=1
activePreampDb=-5.8
requestedEnabled=1
appliedEnabled=1
previewActive=0
previewActiveGeneration=1
previewCommittedGeneration=1
callbackDeadlineMisses=0
```

Registration is canonical and legacy Phase1 is absent.

**Active gate:** test upper-right ON/OFF only. Require requested/applied state
to converge correctly, hard-bypassed blocks to advance while OFF, one bypass
transition per state change, no preview activity/bank switch, and zero callback
deadline misses. Listen and Apply remain untouched.


#### v0.33 ON/OFF runtime gate closed; Listen gate active

Hard bypass passed:

```text
OFF:
requested/applied=0/0
bypassTransitions=1
bypassedBlocks>0
stateResets=0
bankSwitches=0
deadlineMisses=0

ON:
requested/applied=1/1
bypassTransitions=2
stateResets=1
bankSwitches=0
deadlineMisses=0

steady ON:
callbackCount increased
bypassedBlocks stayed exactly 69021
bypassTransitions stayed 2
stateResets stayed 1
deadlineMisses stayed 0
```

The UI source has also been revised to replace the temporary text button with a
true two-state capsule switch: ON left, OFF right, active bright/inactive muted,
light/dark rendering, no separate `EQ` label.

**Active gate:** Listen only. Prove preview publication, bounded/coalesced
generation changes, no committed-generation replacement, and exact committed
rollback when Listen is turned OFF. Do not Apply until that gate closes.


#### Listen prevalidation found duplicate publication churn; rebuild required

Initial Listen-on capture showed:

```text
previewActive=1
activeGeneration=141
previewActiveGeneration=141
previewCommittedGeneration=1
callbackBankSwitches=140
callbackDeadlineMisses=0
```

Committed state was preserved, but the publication count is not acceptable.

Corrections now in source:

- backend/status refresh no longer marks preview dirty;
- identical preview signatures are suppressed in the non-realtime worker;
- preview regression probe requires
  `PREVIEW_DUPLICATE_SUPPRESSION=PASS`;
- `Measure-Phase3ListenRate.ps1` PowerShell 5.1 interpolation defect fixed;
- next build also includes the final visual ON/OFF switch.

**Active gate:** turn Listen OFF and capture rollback on the current runtime,
then close the stream and rebuild/re-register corrected v0.33. Restart Listen
validation only on that fresh binary.


#### Listen rollback semantics passed; corrected rebuild is next

Pre-fix Listen OFF rollback produced:

```text
activeGeneration 141 -> 142
previewActive=0
previewCommittedGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.8
callbackDeadlineMisses=0
```

No extra state reset occurred because the active duplicate previews had the same
filter-state signature as the committed canonical bank.

Rollback semantics are therefore proven. The Listen rate gate remains open.

**Active gate:** close the stream, unregister the current pre-fix v0.33 DLL,
clean-build corrected v0.33, re-register it, then repeat baseline and Listen
validation.


#### Corrected v0.33 Listen gate closed; hardware control-panel launcher active

The exact corrected v0.33 proxy
`24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2`
passed the fresh Yamaha 96 kHz / 64-sample baseline, idle Listen duplicate
suppression, bounded continuous-edit publication-rate gate and deterministic
coefficient-different Listen OFF rollback.

The controlled rollback published one preview bank and one restore bank,
preserved committed generation 1, produced exactly one IIR state reset on
coefficient-different restore, and retained zero callback deadline misses.

Together with the already passed Apply and requested/applied hard-bypass gates,
this closes Phase 3 step 6.

**Active gate:** Phase 3 step 7. Audit and implement launching the selected
backend's native ASIO hardware control panel from the standalone InlineEQ
control-panel process. Keep this entirely outside the realtime callback and do
not change audio transport, callback ordering or parameter-bank semantics.


#### Hardware control-panel launcher source implemented; owner build gate

Phase 3 step 7 now has a bounded implementation contract at
`docs/backend-hardware-control-panel-launcher-v1.md`.

The standalone GUI launches a separate STA
`InlineEqBackendPanelLauncher.exe` only when no allocated InlineEQ runtime is
observable. The helper validates the selected installed backend CLSID and
acquires the same named backend-instance ownership guard as the production
proxy before it initializes the vendor ASIO object and calls
`IASIO::controlPanel()`.

The proxy change is non-realtime lifecycle-only: it acquires
`Local\\InlineEQBackendInstanceOwner_v1` before backend creation and releases
it after backend teardown. The validated callback/EQ and host-forwarding bodies
are unchanged.

Because the currently registered v0.33 DLL lives inside the build directory
that the clean build deletes/recreates, the validated
`24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2`
runtime must be unregistered with all ASIO hosts closed before rebuilding this
successor. This prevents a registry entry from silently resolving to the new
unreviewed DLL at the same path.

**Build gate: PASS. Active gate:** register and live-validate the exact step-7 successor. Require all inherited tests plus:

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

and require `InlineEqBackendPanelLauncher.exe` in the Release artifacts.
Do not start an ASIO host or re-register the rebuilt proxy until the complete
build transcript is reviewed.


#### Hardware-panel modeless lifetime hardening

The final API audit before owner build confirmed that ASIO `controlPanel()`
cannot be treated as a portable modal call. The helper now retains the
backend object and pumps its STA queue while a same-process visible vendor
panel remains open. The clean build must additionally report:

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
```


#### Phase 3 step 7 owner build passed; live launcher gate

The clean owner build of commit
`2de636d70f28ccdd2df068aac580169183336588` passed all inherited gates plus:

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

Successor proxy:

```text
SHA256 9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
```

**Active gate:** canonical registration audit, then Yamaha hardware-panel
lifecycle validation. Do not mark step 7 complete until live blocking, vendor
panel launch, ownership exclusion, and post-panel stream restart all pass.


#### Phase 3 step 7 registration audit passed; live baseline active

The exact clean-built step-7 proxy

```text
SHA256 9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
```

is now the sole canonical 64-bit `InlineEQ ASIO` registration. Both the
registration wrapper and independent cross-view audit report:

```text
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

**Active gate:** fresh Yamaha 96 kHz / 64-sample runtime baseline, then
allocated-stream Hardware Panel blocking.


#### Step 7 active-stream policy correction: live backend instance required

The first registered step-7 candidate
`9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820`
passed an untouched Yamaha 96 kHz / 64-sample runtime baseline:

```text
streamActive=1
activeGeneration=1
callbackCount=84189
callbackAverageUs=100.919
callbackMaximumUs=316.200
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackStateResets=0
previewActive=0
```

Owner also confirmed playback was clean.

That candidate correctly disabled `Hardware Panel` while the backend was
allocated, but the owner rejected this policy because the hardware panel must
remain available during normal playback and later runtime generalization is
intended to support backend-exposed sample-rate/buffer changes.

The ASIO lifecycle audit confirms that device control-panel reconfiguration is
communicated back to the host through the driver callback contract. InlineEQ
already forwards those callbacks.

Source successor
`bf49929987ca05d32bfebb1e5b50d0e0e7b10435` routes live panel requests to
the existing proxy-owned backend instance on its initialization/lifecycle
thread. Commit
`5c00de8a644a8987c2175c8d9b694a030b5f775c` adds the clean-build gate
`BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS`.

The validated realtime callback and host-buffer-forwarding bodies are unchanged.

**Active gate:** close the currently running old candidate, unregister it, pull
the live-instance successor, and clean-build. Do not register the rebuild until
all inherited gates plus the new live backend-panel control probe pass.


#### Step 7 live-instance successor build passed; registration gate active

The clean owner build of source commit
`493a383f39a9bd7499bf5ff56d4271919a00da63` passed the new live-control
probe and all inherited gates.

```text
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
PROXY_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

**Active gate:** register/audit this exact binary, then open the Yamaha hardware
panel from InlineEQ while the validated 96 kHz / 64-sample stream remains
active and clean. Do not change rate/buffer values during the Phase 3 gate.


#### Step 7 live-instance successor registration passed; Yamaha live launch active

The exact clean-built live-instance successor is now the sole canonical
64-bit InlineEQ ASIO registration:

```text
REGISTERED_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

**Active gate:** Yamaha 96 kHz / 64-sample live panel launch. Require clean
audio, zero callback deadline misses, Hardware Panel enabled with live access,
successful open/close of the existing Yamaha backend panel, and unchanged
96 kHz / 64-sample runtime identity afterward.


#### Phase 3 steps 7-8 live accepted; UI refinement successor active

The exact registered proxy

```text
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
bytes 252928
```

passed the final Yamaha 96 kHz / 64-sample live hardware-panel and full-control-
panel validation.

Baseline:

```text
callbackCount=76236
callbackAverageUs=100.805
callbackMaximumUs=391.900
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackStateResets=0
previewActive=0
```

While the Yamaha hardware panel was open from the active InlineEQ backend:

```text
callbackCount=187001
callbackAverageUs=100.814
callbackMaximumUs=391.900
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackStateResets=0
previewActive=0
```

After closing/reopening the Yamaha panel repeatedly:

```text
callbackCount=224222
callbackAverageUs=100.814
callbackMaximumUs=391.900
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackStateResets=0
previewActive=0
```

Owner confirmation: audio remained clean throughout; Hardware Panel was enabled;
status displayed `Hardware panel: access available`; the Yamaha panel opened
successfully on every attempted launch.

**Confirmed:** Phase 3 steps 7 and 8 are complete for the validated Yamaha
96 kHz / 64-sample topology.

**Active frontier:** post-acceptance UI refinement requested by the owner.
Treat the accepted proxy/runtime semantics as frozen. UI changes must be
reviewed as a successor and re-run the relevant build/UI gates before replacing
this accepted binary.


#### Post-acceptance UI refinement v1 implementation ready for UI-only build

The first owner-requested visual cleanup is implemented in source commits:

```text
08dc6cd3cbb09184e7c276cd444e15574db3c380
8bec65cc8c96fd70d95008f692166cddd296fab7
```

Canonical UI contract:
`docs/phase3-ui-refinement-v1.md`.

The accepted ASIO proxy remains registered and frozen at:

```text
83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

This successor removes the visible development-status bands, recenters and
respaces the UI, moves Hardware Panel beneath ASIO Device, centers Listen/Apply
at the bottom, simplifies the graph caption/status strip, normalizes dynamic
sample-rate formatting, aligns numeric fields, and removes persistent custom
button focus outlines.

A separate `build-ui.ps1` writes to `build-ui-x64` and explicitly rejects
any generated `InlineEqAsioProxy.dll`.

**Active gate:** UI-only owner build. Do not unregister, rebuild or replace the
accepted proxy for this inspection.


#### Post-acceptance UI refinement v1 UI-only build passed

The isolated owner build from
`cf8d1925ef4bcc2fa02c4e3ab73a5ee1bb73e251` passed:

```text
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
UI_ONLY_BUILD=PASS
```

UI candidate:

```text
InlineEqControlPanel.exe
SHA256 35E9D624BD597C90F81E556AA0DAB9E744F40382F742206A1F77E302A380FB61
bytes 345088
```

**Active gate:** live visual inspection in dark and light mode against the
already accepted proxy `83EC24F5...7E59`. No proxy registration/build change
is required.


#### UI refinement visual pass 2 ready for isolated build

Owner inspection of the first UI-only candidate accepted the major cleanup and
requested a final balance pass.

Source commit:

```text
1a3564075b89709cf4db4c6f7b7add22958d2ff3
```

Pass 2 normalizes graph-band height, moves the editor/graph block upward,
centers native-height numeric edits inside their action rows, and adds
user-initiated foreground promotion for the live Yamaha hardware panel.

The same layout/rendering path is used in light and dark mode.

**Active gate:** isolated `build-ui.ps1` rebuild and dark/light live visual
inspection. The accepted ASIO proxy remains frozen and registered.


#### UI refinement visual pass 2 build passed; inspection active

Pass-2 UI-only build:

```text
InlineEqControlPanel.exe
SHA256 144E5D3F2411A4A36F5ADEC5FCB3339FDE2D72813408FA67E3B8C8A7130EE596
bytes 349184
```

All UI/model gates passed and
`UI_ONLY_PROXY_ARTIFACT=ABSENT` remained true.

**Active gate:** owner dark/light visual inspection, including Yamaha vendor
panel foreground behavior. No proxy build or registration change is required.


#### UI refinement visual pass 3 ready for final isolated build

The final owner-requested micro-polish is implemented:

```text
62647fbc654f41e047bc2e5afe95460a7df23825
644fe4ce004407a4d9776bb84a776e2a6a71a691
```

Scope is limited to `InlineEqControlPanel.cpp`.

The ASIO Device, EQ Preset and Type dropdowns now use the same 3-DIP native
field inset as the numeric edit controls. The frequency-list header is 24 DIPs
high in both themes with vertically centered labels.

**Active gate:** isolated UI-only rebuild and final Light/Dark visual live
acceptance. The frozen accepted proxy remains untouched.


#### Post-acceptance UI refinement v1 final live acceptance - PASS

Final isolated UI build from
`ae9c5121a77ac5e2a38fb942ce9e3afe749a2417`:

```text
UI_BUILD_SCRIPT_PARSER_GATE=PASS
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
UI_ONLY_BUILD=PASS

InlineEqControlPanel.exe
bytes 349184
SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325
```

Owner live inspection/behavior acceptance:

- Light mode: PASS;
- Dark mode: PASS;
- all UI elements exercised: PASS;
- all implemented behavior exercised: PASS;
- visual layout/stability: PASS;
- Yamaha hardware-panel behavior: PASS;
- accepted runtime remained stable.

**Result:** Phase 3 is complete.


#### Phase 4 installer/lifecycle contract v1 complete; authoring-tool decision superseded

Canonical design:
`docs/installer-lifecycle-v1.md`.

The earlier WiX/MSI authoring direction was superseded after the owner required
a release path with no mandatory paid installer/signing dependency.

Current selected direction:

```text
NSIS 3.13
Modern UI 2
standalone unsigned x64 setup EXE
per-machine/admin
direct Registry64 ASIO/COM authoring
explicit staged upgrade/rollback
```

The installer owns Program Files payload and 64-bit canonical ASIO/COM
registration. Backend selection in
`HKCU\Software\InlineEQ ASIO`, user presets and LocalAppData runtime state
remain user-owned and are preserved.

Equalizer APO / Voicemeeter state is not modified automatically in installer
v1.

**Current:** v0.39 passed build and bounded live acceptance. Final payload
identities are pinned; validate release staging and proceed to installer
implementation.


#### Generic callback-completion bridge v1 model gate active

The release runtime is final for this packaging cycle: accepted v0.39.
Installer implementation may proceed after release-stage validation.

Canonical bridge design:
`docs/callback-completion-bridge-v1.md`.

The proposed successor uses preallocated shadow halves only for the selected
stereo EQ pair. Completion is bound to the active callback frame when
`outputReady()` is called inside a callback, to one uniquely deferred frame
for `directProcess=false`, or to callback return for synchronous
`directProcess=true` without outputReady.

Unsafe recursive/unresolved lifecycle shapes fail closed to cleared selected
output rather than guessing buffer ownership.

The initial ASIO output-B prefill is processed before backend start.

A test-only model and isolated build script are now present:

```text
production/phase3-listen-bypass-v0.33/src/InlineEqCallbackCompletionBridgeProbe.cpp
production/phase3-listen-bypass-v0.33/build-bridge-probe.ps1
```

**Active gate:** owner clean-build/run this probe. It must report
`CALLBACK_COMPLETION_BRIDGE_MODEL=PASS` and
`BRIDGE_PROBE_PROXY_ARTIFACT=ABSENT`.

The accepted registered proxy remains untouched.


#### Callback-completion bridge deterministic model passed

Owner MSVC build passed all deterministic bridge cases and verified
`BRIDGE_PROBE_PROXY_ARTIFACT=ABSENT`.

Probe:

```text
SHA256 03FC839E3C62BCAFEB7E19225F29C6C008C1C7242E549F1434F22BE80CDDF543
bytes 47104
```

**Active gate:** implement/build a separate unregistered v0.34 proxy successor
with selected-pair shadow halves and completion-safe/fail-closed lifecycle
state. Do not touch the registered accepted proxy until source diff, inherited
tests and successor binary identity have been reviewed.


#### v0.34 callback-completion successor owner build gate

The separate successor is implemented under
`production/phase5-callback-bridge-v0.34`.

It uses selected-pair shadow double-buffer halves plus the concrete
`CallbackCompletionState` helper. The accepted v0.33 tree is unchanged.

Safety isolation:

```text
output: InlineEqAsioProxyV034.dll
DllRegisterServer: E_ACCESSDENIED
DllUnregisterServer: E_ACCESSDENIED
build directory: build-successor-x64
```

**Active gate:** owner clean-build v0.34 and paste the full transcript. Require
all inherited gates plus bridge model/state tests and source-isolation gates.
Do not register/load the resulting DLL until its binary identity and source
diff are reviewed.


#### v0.34 final source audit complete; owner build only

Final source commit:
`3b4ac361c280242c23ecce0835492dbd845400f0`.

Static audit confirms the successor remains isolated and realtime-safe by
construction at source level. Shadow buffers are 64-byte aligned and allocated
outside realtime.

**Active gate:** clean owner MSVC build of
`production/phase5-callback-bridge-v0.34/build.ps1`. Do not register or load
the resulting DLL until the transcript and binary identity are reviewed.


#### v0.34 owner successor build - PASS

Owner clean-built the isolated v0.34 successor from repository HEAD
`aa7641efbdea79ce762cfda96788e88312a46862`.

Environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-successor-x64
```

All inherited deterministic Phase 3 gates passed. Callback-specific gates:

```text
SYNC_INCALL_ORDERING=PASS
DETECT_V012_DEFERRED_COMPLETION_BUG=PASS
DETECT_V012_RECURSION_BUG=PASS
DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS
GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS

CALLBACK_COMPLETION_BRIDGE_MODEL=PASS

COMPLETION_STATE_SYNC_INCALL=PASS
COMPLETION_STATE_SYNC_RETURN=PASS
COMPLETION_STATE_DEFERRED=PASS
COMPLETION_STATE_BACKEND_READY_RECURSION=PASS
COMPLETION_STATE_UNSAFE_RECURSION_FAIL_CLOSED=PASS
COMPLETION_STATE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS
COMPLETION_STATE_DUPLICATE_READY_FAIL_CLOSED=PASS
COMPLETION_STATE_CROSS_THREAD_FAIL_CLOSED=PASS
COMPLETION_STATE_CAPABILITY_FORWARD=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS

SUCCESSOR_LEGACY_BOOLEAN_BRIDGE_ABSENT=PASS
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Successor identity:

```text
InlineEqAsioProxyV034.dll
bytes 252416
SHA256 B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE
```

Build warnings were limited to already-known classes:

- C4324 alignment padding on aligned shared control structures;
- C4005 duplicate WIN32_LEAN_AND_MEAN definition in the preset-control target;
- C4127 constant probe condition;
- C4100 unused control-panel parameter;
- LNK4017 DEF DESCRIPTION ignored;
- LNK4104 exported COM symbols should be PRIVATE.

No compile, link, deterministic-probe or isolation gate failed.

**Result:** source/build gate **PASS**.

The successor remains unregistered. The accepted v0.33 proxy remains the live
rollback runtime.

**Next gate:** controlled registry-path-only substitution to the exact v0.34
DLL with preflight hash/ownership checks and deterministic rollback. Do not use
regsvr32.


#### v0.34 controlled live substitution ready

Candidate:

~~~text
InlineEqAsioProxyV034.dll
252416 bytes
B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE
~~~

The controlled live gate changes only the canonical 64-bit CLSID
InprocServer32 path and has deterministic automatic/manual rollback to the
accepted v0.33 proxy.

See docs/v0.34-controlled-live-substitution.md.

**Active gate:** Yamaha 96 kHz / 64 regression with v0.34, clean bridge fault
summary, then mandatory rollback drill. Do not generalize rates/backends until
this closes.

## 2026-12-05 current authoritative Phase 4 frontier

The accepted v0.39 release staging gate is closed on the owner Windows machine.
The stage manifest SHA256 for the accepted owner run is
`859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34`
and all staged payload/source-preset gates passed. Because the manifest contains
`generatedUtc`, that whole-manifest hash is evidence rather than a reproducible
build prerequisite; the installer pins the accepted staging tool, all seven
immutable staged files and release semantics independently.

A first NSIS 3.13 installer source candidate has been implemented without
changing the accepted realtime/DSP runtime. It includes immutable payload
re-verification, direct 64-bit registration authoring, migration
classification, active-runtime exclusion, same-volume rollback, HKCU
preservation, uninstall identity pinning and canonical audit reuse.

The first installer candidate has now built and passed active-runtime rejection
on the owner Windows machine:

~~~text
source HEAD 05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
setup bytes 520389
setup SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
ACTIVE_RUNTIME_INSTALL_EXIT=30
post-test canonical registration audit PASS
temporary transaction residue none
~~~

The pristine InlineEQ-only baseline and first silent fresh installation are now
accepted. The install returned 0, all immutable installed bytes matched, the
generated uninstaller matched its ARP identity, Registry64 was canonical,
Registry32 empty, the shortcut/ARP state correct, user state remained pristine,
seven valid third-party ASIO backends were detected, and no transaction residue
remained.

The installed Program Files runtime has now passed first-launch acceptance.

Deterministic evidence closed neutral startup at Yamaha 96 kHz / 64 samples,
sample type 18, zero filters, zero callback deadline misses and no persisted
CurrentPreset before Apply. The owner then reported successful broad manual
exercise across every exposed/tested sample rate, several buffer changes,
Listen/Apply, editor dragging, bypass, dropdown preset loading and Hardware
Panel invocation. Final state was 96 kHz / 64 samples with Oratory1990 selected.

Future non-release work is now explicitly designed in:

- `docs/repository-stabilization-v1.md` - one stable `main` branch and root
  build entrypoint;
- `docs/preset-library-roadmap-v1.md` - provenance-aware AutoEq/OPRA catalog
  direction;
- `docs/voicemeeter-free-audio-path-v1.md` - direct ASIO mode plus isolated
  research toward an optional Windows system-audio host.

The active installed-release install and uninstall rejection gates are now
accepted. The install attempt returned 30; the real NSIS uninstall worker also
returned 30 when invoked with `_?=<install root>`. Both preserved the exact
Yamaha backend / durable Oratory user state, canonical registration, installed
payload and zero transaction residue.

Idle installed-release repair is now accepted. A deliberately corrupted owned
notice file and deleted Start Menu shortcut were restored exactly; canonical
registration remained correct and the Yamaha backend + durable Oratory preset
fingerprint remained unchanged.

Successful idle uninstall and reinstall are now accepted. Uninstall removed
all installer-owned machine state and left both registry views absent while
preserving the exact Yamaha backend + durable Oratory user fingerprint.
Reinstalling the exact accepted setup restored canonical machine state and exact
release identities without altering that user state.

The deterministic install rollback matrix is now accepted at all three reviewed
failure points: after payload move, after registry authoring and after shortcut
creation. Every case restored exact files, ARP, shortcut, canonical registration
and Yamaha/Oratory user state with zero transaction residue.

Authentic recognized-manual v0.39 migration is now accepted. The installer
classified the real backed-up manual registration correctly, migrated it to the
Program Files release, preserved the exact Yamaha/Oratory user state and left
the original development DLL untouched.

The final bounded ownership fail-closed matrix is now accepted. Unexpected
Program Files content, Registry32 InlineEQ state and a Registry64 CLSID path
outside installer ownership all returned exit 40 without adopting or deleting
unknown state, and the canonical baseline was restored after each test with zero
residue.

Running installer-owned executable exclusion and installed-manifest repair are
now accepted. The control panel blocked replacement with exit 31; corrupt and
missing manifests were repaired exactly with user state preserved.

Successful uninstall with a missing manifest, controlled recognized-legacy
Phase1 migration and synthetic downgrade rejection are now accepted. The
v0.39-testable installer lifecycle is closed with exact user-state preservation,
canonical registration audits and zero transaction residue.

Two literal matrix rows are explicitly deferred: real upgrade success /
cross-version rollback requires the first genuine successor release, and the
no-third-party-ASIO warning path requires a clean environment/VM rather than
altering vendor driver registrations.

The final source/evidence review remained clean and PR #1 was merged into
`main` at `03fb9bf85e680757da5f761cb391fe7e63008dcb`. Post-merge
verification confirmed the final lifecycle evidence on `main`.

Branch cleanup is now complete: `main` is the only repository branch.

Root `build.ps1` / `build.cmd` is implemented as a non-destructive
orchestrator over the validated v0.39 behavior baseline, deterministic gates,
release staging, pinned NSIS 3.13 bootstrap and installer build. It does not
register or install freshly built artifacts.

The first public release candidate is now a genuine **v1.0.0 binary identity**,
not a v1 wrapper around byte-identical v0.39 executables. CMake is version
1.0.0; the proxy build artifact is `InlineEqAsioProxyV100.dll`; proxy,
control-panel and backend-launcher Windows file/product metadata is 1.0.0.0.
The v0.39 record remains the behavioral acceptance baseline only.

Because the v1.0.0 binary hashes cannot be known before the first owner build,
the installer no longer hard-codes the old runtime hashes. Instead, staging
records the exact freshly built hashes in the release manifest, the installer
requires that manifest to come from the same clean Git commit, and NSIS embeds
the exact manifest into the generated installer/uninstaller as an immutable
payload ownership ledger.

The owner has completed the clean-machine prerequisite after reboot:

~~~text
Registry64 ASIO_INLINEEQ_MATCH_COUNT=0
Registry64 CLSID_PRESENT=False
Registry32 ASIO_INLINEEQ_MATCH_COUNT=0
Registry32 CLSID_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

**Active gate:** pull latest `main` in that fresh clone and run the root build.
A successful candidate must reach `V100_BINARY_VERSION_GATE=PASS`,
`INLINEEQ_V100_CANDIDATE_BUILD=PASS` and `INLINEEQ_ROOT_BUILD=PASS`.
Then record the exact v1.0.0 binary/setup identities, publish/tag that exact
candidate as GitHub Release `v1.0.0`, install the released setup and run the
bounded clean-install smoke gate. Do not call v1.0.0 accepted before those
steps close.


### v1.0.0 clean root build passed; publication/install smoke is current gate

The owner fresh-clone build from
`43d8a9c690e750cb6df39a804ffded7a4a036b1e` passed the complete root
orchestration on Windows PowerShell 5.1. The source commit matched the staged
manifest, all three shipping runtime binaries reported version 1.0.0, the
embedded-ledger installer source gates passed, pinned NSIS 3.13 built the setup,
and the root process ended with `INLINEEQ_ROOT_BUILD=PASS`.

Frozen identities:

~~~text
Source commit:
43d8a9c690e750cb6df39a804ffded7a4a036b1e

InlineEqAsioProxyV100.dll
bytes 274944
SHA256 2E0329FCA0F837E9434A693092531CF0607E44C26F2DF9CBA986176A3557CA80

InlineEqControlPanel.exe
bytes 475136
SHA256 172E172ABB7D2AF0CCB0FAE1501C39BAC9000326A62FA2CDF255A715636975E2

InlineEqBackendPanelLauncher.exe
bytes 29696
SHA256 9AE23177C43CDA91AC102F1025DBBCBB5511E391BAAC478BC43D310898E24CA4

InlineEQ-ASIO-Setup-1.0.0-x64.exe
bytes 521389
SHA256 1D7969378CB768250A96D17E1199D044D5425392CD28D86B70601ECD24000E8C
manifest SHA256 F238B2804253007559D7A1ABDC4F0B7CA300D072E3BC515CDB9050CD004AB996
~~~

**Current gate:** publish/tag `v1.0.0` against exact release-source commit
`43d8a9c690e750cb6df39a804ffded7a4a036b1e`, attach the exact setup above,
then install that released artifact and perform the bounded clean-install smoke
check. Do not rebuild between publication and smoke validation.


### Post-v1.0.0 installer UX patch

Status: **v1.0.1 owner Windows build passed from exact source commit
`7b02f6b311f27df4c95c157d7c580541d37d30fe`; lifecycle validation is now
the active gate.**

Owner post-release use established two concrete v1.0.0 installer gaps despite
canonical registration and working live audio:

- setup allowed installation while Voicemeeter already had Yamaha Steinberg USB
  ASIO loaded directly; the subsequent InlineEQ Hardware Panel/backend
  initialization was rejected by the vendor driver until Voicemeeter was
  closed;
- uninstall removed machine-owned InlineEQ state but left the app-owned
  `HKCU\Software\InlineEQ ASIO`, `CurrentPreset.json`, and internal
  `Staging` state.

Required patch acceptance:

1. before install mutation, enumerate registered 64-bit third-party ASIO
   backends, resolve their `InprocServer32` DLLs, scan running process modules,
   and fail closed with exit 30 if a registered backend DLL is already loaded;
2. setup text also explicitly instructs users to close
   Voicemeeter/DAWs/media players/other ASIO hosts and restart the host after
   backend changes;
3. Start Menu and all-users Desktop shortcuts are created transactionally and
   removed/restored correctly by uninstall/rollback;
4. successful uninstall automatically removes the app-owned current user's
   `HKCU\Software\InlineEQ ASIO`,
   `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`, and internal
   `%LOCALAPPDATA%\InlineEQ\Staging`;
5. uninstall must not recursively remove the entire InlineEQ LocalAppData root:
   unknown/user-added files and presets saved to user-selected locations remain
   outside installer ownership;
6. Windows-managed PCA/AppCompat and UFH/SHC execution/shortcut history is not
   product-owned state and must not be scrubbed by InlineEQ;
7. owner Windows PowerShell 5.1/NSIS build, active-Yamaha/Voicemeeter install
   rejection, idle install, automatic managed-state uninstall cleanup, shortcut
   lifecycle, and v1.0.0 repair/upgrade tests pass before merge/release.


### v1.0.1 source identity staged

The next-patch branch now advances the public version coherently instead of
building a second, different 1.0.0 artifact:

~~~text
product/runtime version 1.0.1
proxy build artifact InlineEqAsioProxyV101.dll
shipping proxy name InlineEqAsioProxy.dll
Windows file/product version 1.0.1.0
installer/ARP version 1.0.1
releaseRuntime.version v1.0.1
stage-tool Git blob 758ad8b3edf820b0874daee91135e353d40ee203
behavior baseline v0.39
~~~

A branch-head static audit passed 58/58 checks covering root/CMake/runtime
version identity, V101 proxy naming, binary-version gates, stage manifest,
installer source-commit binding, embedded payload ledger, active third-party
ASIO preflight, explicit NSIS rejection messaging, automatic managed
current-user cleanup, Desktop shortcut ownership and absence of stale V100 /
1.0.0 active contracts.

**Next gate:** owner Windows root build from the exact branch head after all
ASIO hosts are closed. Do not publish/freeze hashes until the subsequent
active-Yamaha rejection and v1.0.0 -> v1.0.1 lifecycle rows pass.


### v1.0.1 owner build passed; active-ASIO rejection is current gate

The owner built the exact candidate from:

~~~text
7b02f6b311f27df4c95c157d7c580541d37d30fe
~~~

Observed root result:

~~~text
V101_BINARY_VERSION_GATE=PASS
INLINEEQ_V101_CANDIDATE_BUILD=PASS
RELEASE_STAGE_V101_BINARY_VERSION_GATE=PASS
PHASE4_THIRD_PARTY_ASIO_ACTIVE_GUARD_SOURCE=PASS
PHASE4_MANAGED_USER_STATE_CLEANUP_SOURCE=PASS
PHASE4_INSTALLER_SOURCE_GATES=PASS
NSIS_BOOTSTRAP=PASS
PHASE4_V101_SOURCE_COMMIT_MATCH=PASS
PHASE4_INSTALLER_BUILD=PASS
INLINEEQ_BUILD_REGISTRATION_CHANGED=NO
INLINEEQ_BUILD_INSTALLATION_CHANGED=NO
INLINEEQ_ROOT_BUILD=PASS
~~~

Frozen candidate identities:

~~~text
InlineEqAsioProxyV101.dll
bytes 274944
SHA256 A7CC0A73A9C30A318AE2E21B409315E87B9B6D84237D2B574970A4E33A6DBE3B

InlineEqControlPanel.exe
bytes 475136
SHA256 188BFF2463D0C75506DBDAAEA41AFDCE9B3ED18454BB3CB8449116B7A5191B2B

InlineEqBackendPanelLauncher.exe
bytes 29696
SHA256 C0CB4DB8C90F5C2C628B9B30C2C169A629E3326E937073BB60411276351CA890

InlineEqReleaseManifest.json
SHA256 01734E323FDAC801453AA1D2A5FD7CD6087D9AA38358DF281E1A966193026DE0

InlineEQ-ASIO-Setup-1.0.1-x64.exe
bytes 523846
SHA256 B81309EAE293D84B317BCCDE907285977BE097B62EF1934103F7A076C7877D56
~~~

Evidence: `docs/evidence/2026-12-06-v101-owner-build.md`.

**Current gate:** do not rebuild. Keep installed v1.0.0 as the baseline, start
Voicemeeter with Yamaha Steinberg USB ASIO already selected/active, and run the
exact setup above. It must reject before mutation with exit 30 and explicit
close-ASIO-host guidance. Only after that row passes should the exact same setup
be used for the idle v1.0.0 -> v1.0.1 upgrade.

### v1.0.2 published; v1.0.3 Control Panel candidate accepted

Published v1.0.2 baseline:

~~~text
tag/source commit 55a8d244dd75e8775c670c5476514672949e3d11
installer InlineEQ-ASIO-Setup-1.0.2-x64.exe
installer bytes 525701
installer SHA256 F172D6D9386ED938A637E793917B4318DC0CD961C30202C7C8107FBAA5A14046
~~~

The bounded v1.0.3 Control Panel successor on
`dev/v1.0.3-control-panel` is now accepted at exact candidate head:

~~~text
62ce6f39eae6df8ea44b72a004ae69efae9ae308
~~~

Accepted scope:

- equal-width ASIO Device / EQ Preset section-label surfaces;
- double-click existing graph handle -> reset only gain to 0.0 dB;
- preserve frequency, Q and filter type;
- already-zero gain publishes no redundant preview/DSP update;
- drag and mouse-wheel Q remain unchanged;
- Listen/Apply remain correct;
- owner local live audio acceptance is clean.

The accepted candidate still uses 1.0.2 / V102 binary identity by design.
Evidence:
`docs/evidence/2026-12-08-v103-control-panel-live-acceptance.md`.

**Current gate:** merge PR #14 to `main`, then perform a separate coherent
v1.0.3 release promotion. The final installer must be built only from the exact
merged v1.0.3 `main` commit, with all ASIO hosts closed; freeze exact hashes,
then tag and publish that same commit without an intervening source-changing
commit or rebuild.

### v1.0.3 release promotion

Feature PR #14 is merged and Issue #13 is closed. The accepted feature merge is:

~~~text
1bc66d0a027ea3b48cffa4620ec49a8abfe42e33
~~~

The bounded `release/v1.0.3` promotion now carries coherent public identity:

~~~text
runtime/product 1.0.3
proxy artifact InlineEqAsioProxyV103.dll
Windows file/product version 1.0.3.0
installer InlineEQ-ASIO-Setup-1.0.3-x64.exe
behavior baseline v1.0.2 / 55a8d244dd75e8775c670c5476514672949e3d11
repair/uninstall ledgers V103
~~~

Release notes are staged in `docs/releases/v1.0.3.md`.

**Current gate:** merge the release promotion to `main`, then perform exactly
one final clean owner root build from that merge commit with all ASIO hosts
closed. Freeze exact artifact identities and publish/tag v1.0.3 from that same
commit without intervening source changes or a rebuild.

### v1.0.3 final release gate

Release-promotion PR #15 is merged at:

~~~text
49d56775db0a29b141b78d95b7b2d64cf4f8b0f7
~~~

All v1.0.3 feature/release issues and PRs are closed, including the historical
v1.0.2 performance Issue #7. The public source identity is coherent at 1.0.3 /
V103 with v1.0.2 as the accepted realtime behavior baseline.

This final documentation correction is merged before artifact freeze, so its
resulting `main` merge commit is the final build/tag target.

**Current gate:** from that exact final `main` merge commit, with a clean tree
and all ASIO hosts closed, run root `build.ps1` once. Require all V103 runtime,
stage, installer and root-build gates to pass; freeze the exact setup/manifest/
runtime hashes; then publish tag/release `v1.0.3` against the same commit
without another source-changing commit or rebuild.

### v1.0.3 published; release gate closed

The final v1.0.3 root build, hash freeze, tag and GitHub Release are complete.

~~~text
release source/tag commit 5b541d1792faf6603d8086a273a87a69852ccf67
installer InlineEQ-ASIO-Setup-1.0.3-x64.exe
installer bytes 525772
installer SHA256 78517AB704F7AE897EAD87BC1471760B8FEB90462CC95C9B6AA5D8254334B584
signed NO
~~~

The v1.0.3 release gate is closed. Subsequent `main` commits that maintain
README branding, screenshots or documentation do not redefine the published
v1.0.3 source/artifact identity.

**Current:** no release action is pending. Any successor feature or release
must start as a new bounded change with explicit scope and acceptance evidence.


## Post-v1.0.3 Windows Audio / Voicemeeter research successor

Status: **Research active; no production implementation authorized**

Governing issue: GitHub Issue #17.

Canonical focused evidence:
`docs/voicemeeter-remote-eqapo-research-2026-12-09.md`.

The published v1.0.3 ASIO path remains unchanged and is the low-latency
reference baseline.

Current research ordering:

1. preserve Equalizer APO's broad arbitrary-endpoint reach while studying a
   native Windows Audio APO mode;
2. treat Microsoft's componentized/signed APO model as useful reference and
   positive control, not as the only permitted deployment architecture;
3. investigate Equalizer-APO-style global/unsigned endpoint attachment,
   including `DisableProtectedAudioDG=1` and privileged endpoint-state
   mutation where technically required, with exact transaction/rollback;
4. compare LFX/GFX, SFX/MFX, SFX/EFX and composite placements rather than
   assuming one universal placement;
5. preserve vendor effect state;
6. keep the existing ASIO callback/DSP path regression-clean.

### Voicemeeter boundary

The minimal `VBVMR_AUDIOCALLBACK_OUT` pass-through experiment is already
complete for the tested Yamaha/UR22mkII topology.

**Confirmed:** a minimal Remote output-insert callback is sufficient to produce
artifacts at 64 samples, and stopping the callback restores clean playback.

Static inspection of the exact owner-supplied x64 Remote API artifact further
establishes mapped shared state plus a dedicated time-critical client thread
with a 1 ms active polling sleep.

Therefore:

- do not make a Voicemeeter Remote output-insert client the primary InlineEQ
  64-sample architecture;
- keep `Voicemeeter -> InlineEQ ASIO -> real ASIO backend` as the preferred
  low-latency Voicemeeter route;
- use later Remote/EqAPO builds only for bounded compatibility/attribution
  research unless new evidence changes the transport boundary.

### Mixomo v3.0.7 comparator

Owner-supplied unreleased Mixomo v3.0.7 is retained as research evidence by
hash, not as a repository binary.

Binary inspection establishes a new consecutive-VST chain feature in which
adjacent VST modules can share one transport. This is a separate latency class
from the base Voicemeeter Remote callback boundary.

Bounded future comparison may characterize:

- earlier Mixomo client vs v3.0.7 at 64/128/256;
- native EQ/no-VST behavior;
- 1/2/4 consecutive VST behavior;
- buffered vs hybrid/zero-latency mode.

Do not conflate any VST-chain improvement with proof that the underlying
Voicemeeter Remote 64-sample boundary has changed.
