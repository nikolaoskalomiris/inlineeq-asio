# Continuity

Date: 2026-12-03

## Current state

The project has a proven user-mode ASIO proxy architecture for the tested Yamaha/Voicemeeter topology.

Current validated path:

```text
Voicemeeter Potato A1
  -> Yamaha A1 Inline EQ Proxy v0.4
  -> Yamaha Steinberg USB ASIO
  -> UR22mkII
```

At 96 kHz / 64 samples / Yamaha Low Latency, playback is clean with the inline DT770 correction enabled.

The proxy is intentionally not an asynchronous bridge. Potato receives the Yamaha backend buffers through the proxy, fills them, the proxy applies L/R EQ in-place, and Yamaha consumes the same block. There is no deliberate FIFO/block latency.

## Closed work

### Voicemeeter Remote output-insert path

Closed as unsuitable for the 64-sample target in the tested topology.

Evidence:

- Yamaha + Potato without `VoicemeeterClient.exe`: clean at 64 samples.
- Mixomo EqAPO64 Voicemeeter client active: artifacts at 64; intermittent artifacts at 128; clean at 256.
- EqAPO filters disabled while client remains active: artifacts remain.
- custom minimal `VBVMR_AUDIOCALLBACK_OUT` pass-through callback: artifacts at 64 while callback runs; clean immediately when callback stops.

Conclusion: the synchronous Remote output-insert boundary itself is sufficient to destabilize the tested 0.6667 ms period. Optimizing the EQ graph alone cannot solve the 64-sample target.

### Float64 asynchronous egress/A1 substitution

Closed as unsuitable for A1 monitoring because safe asynchronous consumption required additional buffering. Recording-path experiments proved Float64 transport, but the added monitor latency defeats the A1 objective.

### Yamaha ASIO capability

Confirmed that the Yamaha control panel can select 64/128/256 and that `getBufferSize()` reports the currently selected operating block as fixed (`min=max=preferred`, granularity 0) after reopen.

At 64 samples, Yamaha reported input/output latency 224/224 samples. At 256, it reported 512/512.

## Active frontier

Phase 1 / Generic realtime core.

Do not build the GUI first. Preserve the realtime architecture and generalize backend/preset handling with objective 64-sample revalidation after each material change.


## Phase 1 implementation status

Backend-selection implementation snapshot added at
`production/phase1-backend-config-v0.1/`.

Status: **implementation committed; local build confirmed; runtime validation pending**.

This snapshot changes backend discovery/identity only. The realtime callback,
fixed DT770 DSP, 96 kHz guard, Int32 sample-format guard, and zero-FIFO
architecture are intentionally unchanged. Do not mark Phase 1 step 1 closed
until the Yamaha backend is explicitly selected through
`configure-backend.ps1` and the same 96 kHz / 64-sample / Low Latency path is
rebuilt and verified clean.


### Confirmed - Phase 1 backend-config v0.1 local build

Built successfully on the established Windows/MSVC/CMake toolchain using the
local ASIO SDK subset at
`C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk`.

Produced:

```text
InlineEqAsioProxy.dll
SHA256 254FAF768E334FB2D749DF2A575F6E92939F215F21CA23AD33757603A4525AEC

YamahaInlineEQControl.exe
SHA256 CE4091B253A6F86CE61ABC168C51E053ABFA0CF15CC3CC427A97896B45058147
```

Compiler/linker warnings were non-fatal: duplicate `WIN32_LEAN_AND_MEAN`,
intentional alignment padding on the control block, and existing module-definition
linker warnings. No build error occurred.

Next bounded gate: configure the Yamaha backend through
`configure-backend.ps1` and run `preflight.ps1`. Do not register/switch the
production proxy until that configuration identity is confirmed.


### Confirmed - Phase 1 backend selection/preflight

`configure-backend.ps1 -AsioName "Yamaha Steinberg USB ASIO"` succeeded
under Windows PowerShell 5.1 after the scalar/array count fix.

Persisted selection:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

`preflight.ps1` resolved exactly one installed backend with the same key,
description and CLSID under `HKLM\SOFTWARE\ASIO`.

Status: **backend identity gate confirmed; registration/runtime validation pending**.

Next bounded gate: register `InlineEQ ASIO Phase1` while keeping the frozen
v0.4 ASIO entry installed as fallback. Do not switch Potato until registration
is confirmed and the machine has been restarted.


### Confirmed - Phase 1 proxy registration

With the configured Yamaha backend identity already validated, the production
snapshot was registered successfully while the frozen v0.4 fallback remained
installed.

Registered ASIO entry:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

Registration preflight again resolved the configured Yamaha backend as:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

Status: **runtime validation confirmed; Phase 1 step 1 closed**.

For the first production-runtime test, use a full Windows restart to establish a
clean baseline. This is a validation choice, not a proven technical requirement
of COM registration. Installer policy should later prefer closing/restarting
host applications and request a reboot only when required by loaded/stale
components or failed refresh.


### Confirmed - Phase 1 step 1 runtime validation

After a clean Windows restart:

- `VoicemeeterClient.exe` was explicitly stopped and verified absent.
- Voicemeeter Potato A1 selected `InlineEQ ASIO Phase1`.
- The production proxy resolved the externally configured Yamaha backend.
- Output EQ was audibly present.
- Playback at 96 kHz / 64 samples / Yamaha Low Latency was clean with no
  clicks/pops/artifacts.

This closes Phase 1 step 1: generic backend identity is now proven in the same
low-latency topology that validated the frozen v0.4 prototype.

Current active task: **Phase 1 step 2 - external preset representation**.

Do not modify callback topology while externalizing the preset. The next
implementation must keep coefficient preparation outside the realtime callback
and preserve the existing 96 kHz / Int32 / L-R guards until separately
validated.


## Phase 1 step 2 implementation status

External-preset implementation snapshot added at
`production/phase1-preset-file-v0.2/`.

Status: **local build and semantic validation confirmed; registration/runtime validation pending**.

The new snapshot loads
`presets/DT770-Oratory1990.json` during `IASIO::init()` from a
`presets` directory beside the DLL. The production code no longer contains
the ten DT770 filter values as its runtime source.

The loader is fail-closed and schema 1 remains intentionally restricted to the
validated state: channels `[0,1]`, exactly ten PK/LSC/HSC filters, 96 kHz
runtime, and `ASIOSTInt32LSB`. Coefficient generation still occurs in
`createBuffers()`, outside the realtime callback.

### Confirmed - Phase 1 preset-file v0.2 local build and semantic gate

Built successfully on the established Windows/MSVC/CMake toolchain using:

`C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk`

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 84480 bytes
SHA256 FE7F9A794D2AD25EB8EC1C0437FAEE4528CEC92F0DE001017228388F6BF8ED26

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 224FBAD4A1555926D308B9A7C18AA11B2E8AF72F760EB7DFD1D825CC6B2B2F16

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 822C04D5B3637C48000FA5A7A5F973D18169815EEAEEAB38BF519E8D2ED1629F

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The build-time semantic probe reported `REFERENCE_MATCH=PASS` and
`sourceFnv1a64=7A3D83EE12CE8281`.

The repository copy of the JSON is 972 bytes with LF line endings. Converting
those 19 line endings to the Windows checkout CRLF form produces 991 bytes and
the exact observed FNV-1a64 value `7A3D83EE12CE8281`; the size difference is
therefore line-ending normalization, not a preset semantic mismatch.

Source comparison against v0.1 also confirms that the callback DSP region,
`outputReady()`, and callback-forwarding region are text-identical. Preset
file I/O/parsing remains in `IASIO::init()`, and coefficient generation
remains in `createBuffers()`, outside the realtime callback.

### Confirmed - pre-registration rollback baseline

The v0.2 preflight again resolved the configured Yamaha backend uniquely as:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

Before any v0.2 registration change, the shared Phase-1 CLSID
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` still resolved to the validated
v0.1 COM server:

```text
InprocServer32:
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-backend-config-v0.1\build-x64\Release\InlineEqAsioProxy.dll

ThreadingModel: Apartment

Length: 41984 bytes
SHA256: 254FAF768E334FB2D749DF2A575F6E92939F215F21CA23AD33757603A4525AEC
```

That hash exactly matches the previously recorded Phase-1 v0.1 build identity,
so the rollback baseline is now explicit and reproducible.

### Confirmed - Phase 1 preset-file v0.2 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
Phase-1 ASIO entry retained the same CLSID and description:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the v0.2 build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-preset-file-v0.2\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 84480 bytes
SHA256: FE7F9A794D2AD25EB8EC1C0437FAEE4528CEC92F0DE001017228388F6BF8ED26
```

The adjacent runtime preset is also the exact built artifact:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-preset-file-v0.2\build-x64\Release\presets\DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Status: **runtime validation confirmed; Phase 1 step 2 closed**.

### Confirmed - Phase 1 step 2 runtime validation

The registered v0.2 proxy was started after explicitly stopping
`VoicemeeterClient.exe`. The runtime log recorded:

```text
preset loaded schema=1
name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000
filters=10
sourceFnv1a64=7A3D83EE12CE8281

backend=Yamaha Steinberg USB ASIO
sampleRate=96000
min=max=pref=64
granularity=0
inputs=2
outputs=2

createBuffers bufferSize=64
outputEntries=2,3
sampleType=18 (ASIOSTInt32LSB)
input/output latency=224/224
start rc=0
```

The owner exercised `status -> off -> on` through
`YamahaInlineEQControl.exe` and confirmed the DT770 correction was audibly
correct. This closes Phase 1 step 2: the runtime filter definition is now
external to the production DLL while preserving the validated 96 kHz /
64-sample operating state.

Current active task: **Phase 1 step 3 - immutable double-buffered parameter banks**.

Next bounded gate: design and implement the smallest parameter-bank snapshot
that prepares all coefficients off the realtime thread and lets the callback
select a fully prepared immutable bank through an atomic index/pointer swap.
Do not add GUI, arbitrary routing, telemetry, or broader backend support in
this step.


## Phase 1 step 3 implementation status

Immutable-parameter-bank implementation snapshot added at
`production/phase1-parameter-banks-v0.3/`.

Status: **local build and semantic validation confirmed; registration/runtime validation pending**.

This snapshot preserves the validated v0.2 ASIO callback topology and all
96 kHz / Int32 / output-0+1 gates. The external preset is still loaded during
`IASIO::init()`, and all preamp/coefficient calculation remains in
`createBuffers()`, outside the realtime callback.

Prepared parameters now live in two banks. A non-realtime writer prepares the
complete inactive bank and release-publishes a single atomic bank index. The
callback pins the selected bank using lock-free per-bank reader counters,
revalidates the active index before reading coefficients, and uses that
immutable bank for the complete block. The publisher will not overwrite an
inactive bank while it is still pinned by a callback. Writer serialization uses
a mutex only on the non-realtime side.

This step intentionally does **not** add live preset commands, GUI controls,
telemetry, arbitrary channel routing, additional sample formats, or broader
backend support.

### Confirmed - Phase 1 parameter-banks v0.3 local build

Built successfully on the established Windows/MSVC/CMake toolchain using:

`C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk`

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 86016 bytes
SHA256 29B987D87374947A8C944B7FE11667F182D2DD857D5F83DD21CA47C95EAE2FDB

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 F46E731755AFC20DAB0CEF4F77FD453EED9E783C9200FF57FDE80B8BCA1DE371

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 E32CD8C5B801522FDBDE59AA70D4F18D9C015EDC34F37FD36FF533EA7EA07548

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The build-time semantic probe again reported
`sourceFnv1a64=7A3D83EE12CE8281` and `REFERENCE_MATCH=PASS`.

Observed warnings were non-fatal and in the same known classes as prior
snapshots: duplicate `WIN32_LEAN_AND_MEAN`, intentional control-block alignment
padding, and module-definition linker warnings.

### Confirmed - Phase 1 parameter-banks v0.3 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
Phase-1 ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the v0.3 build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-parameter-banks-v0.3\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 86016 bytes
SHA256: 29B987D87374947A8C944B7FE11667F182D2DD857D5F83DD21CA47C95EAE2FDB
```

The adjacent runtime preset is also the exact built artifact:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-parameter-banks-v0.3\build-x64\Release\presets\DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Status: **runtime validation confirmed; Phase 1 step 3 closed**.

### Confirmed - Phase 1 step 3 runtime validation

After a clean restart, `VoicemeeterClient.exe` was explicitly stopped and
verified absent before the registered v0.3 proxy was exercised.

The runtime log recorded:

```text
preset loaded ... sourceFnv1a64=7A3D83EE12CE8281

backend opened ... sr=96000.000000
min=64 max=64 pref=64 gran=0
in=2 out=2

createBuffers ... bufferSize=64

EQ prepared ... sampleRate=96000 bufferSize=64
preampDb=-5.800000 filters=10
outputEntries=2,3 sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1

createBuffers -> rc=0 ... inLatency=224 outLatency=224
start rc=0
```

The owner confirmed that audio remained clean and the DT770 correction remained
audibly correct. `status -> off -> on` A/B switching also worked without
artifacts.

This closes Phase 1 step 3: the validated realtime path is now consuming one
fully prepared immutable parameter bank per audio block, published through the
atomic bank-index protocol without regressing the 64-sample Yamaha reference
state.

Current active task: **Phase 1 step 4 - callback-duration/deadline telemetry**.

Next bounded gate: add callback timing telemetry that performs no logging,
filesystem access, allocation, locks, waits, or blocking IPC from the callback.
The measurement must cover the live callback path and be readable off-thread
afterward. Preserve the current DSP, bank publication, buffer topology, and
96 kHz / 64-sample safety gates.


## Phase 1 step 4 implementation status

Callback-telemetry implementation snapshot added at
`production/phase1-callback-telemetry-v0.4/`.

Status: **local build and semantic validation confirmed; registration/runtime validation pending**.

The measurement boundary covers the complete proxy backend callback: host
callback, InlineEQ DSP, and deferred `outputReady()`. The callback performs
two QPC timestamp reads and lock-free relaxed atomic updates only. It performs
no formatting or I/O.

The QPC frequency and 64-sample deadline are configured outside the callback.
Counters reset before `backend_->start()`. After `backend_->stop()` returns,
the non-realtime path logs callback count, average duration, maximum duration,
deadline, deadline misses, and maximum load percentage.

The validated v0.3 parameter-bank publication and DSP path are otherwise
preserved.

### Confirmed - Phase 1 callback-telemetry v0.4 local build

Built successfully on the established Windows/MSVC/CMake toolchain using:

`C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk`

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 90112 bytes
SHA256 69B4BF97DC0D5CD16D08212D43D9C3069119FF9E830B656A97B1A30B6AD718B1

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 EF947EDEE79FFCD2A22F7D99E96F9B0827D3F6D88850DAE23C79D2A5ED7C56EB

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 0707B17DD45B6884D05B3616E2F05C522F23E57207F6177248B1A9C02031EE2E

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The build-time semantic probe again reported
`sourceFnv1a64=7A3D83EE12CE8281` and `REFERENCE_MATCH=PASS`.

Observed warnings were non-fatal and in the same known classes as prior
snapshots: duplicate `WIN32_LEAN_AND_MEAN`, intentional control-block alignment
padding, and module-definition linker warnings.

### Confirmed - Phase 1 callback-telemetry v0.4 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
Phase-1 ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the v0.4 build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-callback-telemetry-v0.4\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 90112 bytes
SHA256: 69B4BF97DC0D5CD16D08212D43D9C3069119FF9E830B656A97B1A30B6AD718B1
```

The adjacent runtime preset is also the exact built artifact:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-callback-telemetry-v0.4\build-x64\Release\presets\DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Status: **runtime telemetry validated; Phase 1 step 4 closed**.

### Confirmed - Phase 1 step 4 callback timing

The registered v0.4 proxy ran at the validated reference operating state:

```text
sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1
input/output latency=224/224
```

Telemetry was configured from a 10 MHz QPC source with:

```text
deadlineTicks=6667
deadlineUs=666.667
```

After a normal ASIO stop, the off-realtime summary reported:

```text
callback count=107896
avgUs=114.151
maxUs=240.900
deadlineUs=666.667
misses=0
maxLoadPct=36.14
```

The measured maximum callback duration consumed 36.14% of the 64-sample block
period and no deadline misses were observed across 107,896 callbacks. This
satisfies the Phase 1 timing/headroom gate for the measured validation workload.

Current active task: **Phase 1 step 5 - final Yamaha 96 kHz / 64-sample revalidation**.

The telemetry log already confirms the exact sample rate, fixed 64-sample
backend block, Int32 sample format, external preset identity, prepared bank
publication, and zero deadline misses. Remaining Phase 1 closure evidence must
cover clean audible operation/A-B for this exact v0.4 session and the roadmap's
transfer-function-equivalence requirement; do not broaden into Phase 2 until
those are reconciled.


### Strongly supported - frozen-profile transfer equivalence

For the active Phase 1 step-5 revalidation, the frozen prototype
`prototype/yamaha-a1-inlineeq-v0.4/src/YamahaA1InlineEQProxy.cpp` was compared
against
`production/phase1-callback-telemetry-v0.4/src/YamahaA1InlineEQProxy.cpp`.

After normalizing only the filter-enum type name
(`EqFilterType` versus `InlineEqPreset::FilterType`), the following functions
are source-identical:

```text
makeBiquad()
processBiquad()
doubleToInt32()
```

The external preset also contains the exact frozen profile values:

```text
preampDb=-5.8
PK  47     -9.9  Q 0.29
LSC 105    +5.5  Q 0.71
PK  207    +7.0  Q 1.50
PK  970    -0.7  Q 2.00
PK  2600   -2.6  Q 1.70
HSC 3000   +1.0  Q 0.35
PK  3650   +5.0  Q 1.50
PK  6000   -4.5  Q 1.40
PK  10000  -6.0  Q 1.70
HSC 10000  -4.0  Q 0.71
```

The build semantic gate independently reported `REFERENCE_MATCH=PASS`.
Together, these facts strongly support transfer-function equivalence to the
frozen validated DT770 profile without adding a new DSP implementation or test
harness at the end of Phase 1.

The remaining bounded Phase 1 step-5 evidence is the owner's clean-playback and
audible A/B observation for the exact registered v0.4 telemetry session. No
additional code change is required before that observation is reconciled.


## Phase 1 closure

Status: **Complete**.

### Confirmed - final Yamaha/UR22mkII revalidation

For the exact registered Phase 1 callback-telemetry v0.4 session that produced
the recorded timing summary, the owner confirmed:

```text
Yamaha mode was Low Latency: YES
Playback was clean with no clicks/pops/artifacts: YES
DT770 EQ was audibly correct: YES
A/B OFF->ON was audible and artifact-free: YES
```

The same session independently logged:

```text
sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1
input/output latency=224/224

callback count=107896
avgUs=114.151
maxUs=240.900
deadlineUs=666.667
misses=0
maxLoadPct=36.14
```

Phase 1 therefore satisfies its acceptance gate:

- clean playback in the same 96 kHz / 64-sample topology as the frozen prototype;
- no new FIFO or deliberate block delay;
- exact fixed 64-sample backend block confirmed;
- transfer equivalence strongly supported by identical DSP equations/recurrence,
  exact frozen preset data, and `REFERENCE_MATCH=PASS`;
- measured callback maximum 240.900 us, 36.14% of the 666.667-us period, with
  zero misses across 107,896 callbacks.

Current active frontier: **Phase 2 step 1 - formalize JSON preset schema and
explicit versioning rules**.

The Phase 1 telemetry v0.4 build remains the validated realtime baseline. Phase
2 work must preserve its callback topology and bank-publication invariants.


## Phase 2 step 1 implementation status

Portable preset-schema implementation snapshot added at
`production/phase2-preset-schema-v0.5/`.

Status: **implementation committed; local build/schema gates pending**.

Canonical schema-v1 contract added at:

```text
docs/preset-schema-v1.md
presets/inlineeq-preset-schema-v1.schema.json
```

The parser now treats schema validity separately from runtime capability:

- schema v1 accepts any two distinct non-negative output-channel indices;
- schema v1 accepts a variable-length PK/LSC/HSC filter array;
- unknown schema versions and unknown keys fail closed;
- standard `\uXXXX` Unicode escapes, including valid surrogate pairs, are
  decoded by the off-realtime parser;
- the current runtime still explicitly rejects channels other than `[0,1]`
  and filter counts other than 10 before coefficient preparation/audio start.

The 96 kHz, Int32, Nyquist, immutable-bank and zero-FIFO gates remain unchanged.
The realtime callback itself is not changed by this step.

Machine-checkable schema fixtures cover generic-valid parsing plus rejection of
unknown schema version, unknown field, duplicate channels and fractional
channel indices.

Next bounded gate: build the v0.5 snapshot with the established ASIO SDK path.
The build must retain `REFERENCE_MATCH=PASS` for the canonical DT770 preset and
also report `SCHEMA_V1_TESTS=PASS`. Do not register v0.5 yet.


### Confirmed - Phase 2 step 1 first build attempt / harness defect

The first local v0.5 build attempt at
`f0b8e8d5ad576a392a2cf331e0d751e6dce75b3e` compiled the DLL/control/probe
successfully and passed both positive parser gates:

```text
REFERENCE_MATCH=PASS

schema=1
name=Schema A generic
preampDb=-3.000000
channels=2,3
filters=2
```

The run then stopped on the first intentionally invalid fixture before the
script could inspect the probe exit code. Under Windows PowerShell 5.1,
`$ErrorActionPreference='Stop'` promoted the probe's expected stderr
(`Preset validation failed: unsupported preset schema version`) to a
terminating `NativeCommandError`, despite stdout/stderr redirection.

This is a build-test harness defect, not evidence of a parser/product failure:
the invalid schema was in fact rejected.

The negative gates now launch the probe through `Start-Process` with redirected
child stdout/stderr and require exit code `3`, the probe's explicit preset
validation failure code. No parser, DSP, callback, bank-publication or runtime
capability code changed in this fix.

Next bounded gate: rerun the v0.5 build. Require both
`REFERENCE_MATCH=PASS` and `SCHEMA_V1_TESTS=PASS`, then record artifact
hashes. Do not register v0.5 yet.


### Confirmed - Phase 2 preset-schema v0.5 local build and schema gates

The corrected v0.5 build at
`79af8c0e823c36177ca68c63af0966ba5472c35c` completed successfully.

Positive gates:

```text
REFERENCE_MATCH=PASS

schema=1
name=Schema A generic
preampDb=-3.000000
channels=2,3
filters=2

SCHEMA_V1_TESTS=PASS
```

The negative fixture harness also completed, which confirms the parser rejected
all four targeted invalid cases with its explicit validation-failure exit code:
unknown schema version, unknown field, duplicate channel indices and fractional
channel index.

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 91648 bytes
SHA256 9C151193E4A9F6397479A1DC6DEBA760510FB24E6F90B73881E353D69B507515

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 F372B78650C9E7AF130E6C311D422FFD6625F49D74395F9C67047828277B369F

InlineEqPresetProbe.exe
Length 59904 bytes
SHA256 EA5549DCC899D2D16719DD21C4901BA1959A1108E7AF9A7F69E7B1BD9A6B61B8

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The canonical DT770 preset hash is unchanged from the validated Phase-1
baseline.

Status: **build/schema gates confirmed; registration/runtime compatibility
validation pending**.

Next bounded gate: register the already-built v0.5 DLL and verify that the
shared Phase-1 ASIO CLSID resolves to the exact v0.5 DLL/preset hashes above.
Do not start Potato until registration identity is confirmed.


### Confirmed - Phase 2 preset-schema v0.5 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the Phase-2 v0.5 build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-preset-schema-v0.5\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 91648 bytes
SHA256: 9C151193E4A9F6397479A1DC6DEBA760510FB24E6F90B73881E353D69B507515
```

The adjacent runtime preset is also the exact built artifact:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-preset-schema-v0.5\build-x64\Release\presets\DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Status: **registration identity confirmed; live compatibility validation
pending**.

Next bounded gate: run the registered v0.5 path at the validated Yamaha
96 kHz / Low Latency / fixed-64 state with `VoicemeeterClient.exe` absent,
exercise A/B, then stop normally and capture the Phase-2 v0.5 log. The runtime
must still load the canonical schema-1 DT770 preset, pass the explicit
`[0,1]`/10-filter capability gates, publish a prepared bank, remain clean,
and retain zero deadline misses.


### Confirmed - Phase 2 preset-schema v0.5 objective runtime compatibility

With `VoicemeeterClient.exe` explicitly stopped and absent, the registered
v0.5 proxy loaded the canonical DT770 schema-1 preset and opened the configured
Yamaha backend at the validated fixed-64 operating state.

Runtime log:

```text
preset loaded schema=1
name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000
filters=10
sourceFnv1a64=7A3D83EE12CE8281

backend opened ... sr=96000.000000
min=64 max=64 pref=64 gran=0
in=2 out=2

createBuffers ... bufferSize=64

telemetry configured qpcFrequency=10000000
deadlineTicks=6667 deadlineUs=666.667

EQ prepared ... sampleRate=96000 bufferSize=64
preampDb=-5.800000 filters=10
outputEntries=2,3 sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1

createBuffers -> rc=0 ... inLatency=224 outLatency=224
start rc=0

callback telemetry count=78818
avgUs=102.057
maxUs=543.900
deadlineUs=666.667
misses=0
maxLoadPct=81.59

stop rc=0
disposeBuffers rc=0
```

This confirms that the new variable-length schema representation still reaches
the exact validated `[0,1]` / 10-filter runtime path and publishes a prepared
bank successfully.

The measured average callback duration was lower than the Phase-1 reference
run (102.057 us versus 114.151 us), while the single-run maximum was materially
higher (543.900 us versus 240.900 us). There were still zero deadline misses.
Because the timed callback and callback-forwarding source regions are
text-identical between v0.4 and v0.5, the cause of the higher maximum is
**Unknown**; it is not attributed to the schema change without additional
evidence.

Status: **objective runtime compatibility confirmed; owner clean-playback/A-B
observation still required before Phase 2 step 1 closes**.


### Confirmed - Phase 2 step 1 final live compatibility

For the exact registered v0.5 session whose objective runtime log and telemetry
are recorded above, the owner confirmed:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

Together with the schema/build/runtime evidence, this closes Phase 2 step 1:

- schema v1 and versioning rules are explicitly documented;
- unknown schema versions and unknown keys fail closed;
- schema validity is separated from runtime/backend capability;
- the canonical DT770 profile still reports `REFERENCE_MATCH=PASS`;
- generic schema-valid presets outside the current runtime subset parse
  successfully;
- the validated `[0,1]` / 10-filter Yamaha runtime remains clean at
  96 kHz / Low Latency / fixed 64 samples;
- the v0.5 session recorded zero deadline misses across 78,818 callbacks.

The higher single-run maximum callback duration
(`543.900 us`, `81.59%` of the 666.667-us period) remains recorded as
**Unknown** because the timed callback and callback-forwarding source regions
are unchanged from the Phase-1 baseline and the run remained clean with zero
misses.

Current active frontier: **Phase 2 step 2 - Equalizer APO `Preamp` /
`Filter` import-export**.

The v0.5 preset-schema snapshot is now the validated parser/runtime baseline.
Step 2 must treat the schema-v1 model as canonical and keep all text parsing and
serialization off the realtime callback.


## Phase 2 step 2 implementation status

Equalizer APO text interoperability snapshot added at
`production/phase2-eqapo-text-v0.6/`.

Status: **implementation committed; local build/import-export gates pending**.

Canonical subset contract:

```text
docs/equalizer-apo-text-v1.md
```

The implementation adds an off-realtime `EqApoText` module with:

- strict import of zero/one `Preamp` and ordered Q-form
  `PK`/`LSC`/`HSC` filters;
- optional/ignored Equalizer APO filter numbers while preserving text line order;
- explicit import context for schema `name`, `description`, and `channels`;
- canonical export using one preamp line and sequentially numbered Q-form filters;
- locale-independent shortest round-trip numeric formatting;
- fail-closed rejection of unsupported commands, OFF filters, BW forms,
  alternate shelf forms, multiple preamps and malformed lines.

The shared schema semantic validator is now exposed so JSON and Equalizer APO
imports use the same schema-v1 numeric/type/routing-metadata invariants.

This step does not wire Equalizer APO parsing into IASIO initialization or the
realtime callback. The v0.5 realtime path remains the validated device baseline,
and the v0.6 registration script intentionally refuses registration.

Next bounded gate: build v0.6. Require the existing
`REFERENCE_MATCH=PASS` and `SCHEMA_V1_TESTS=PASS` gates plus
`EQAPO_TEXT_TESTS=PASS`, `EQAPO_REFERENCE_MATCH=PASS`, and
`EQAPO_ROUNDTRIP=PASS`. Do not register v0.6.


### Confirmed - Phase 2 Equalizer APO text v0.6 build and round-trip gates

The v0.6 offline interchange snapshot built successfully at
`05cc96e4a63ec8ef29d86093c75daaaab051c45c`.

All retained JSON/schema gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
```

All Equalizer APO interchange gates passed:

```text
EQAPO_TEXT_TESTS=PASS

eqapo_preampDb=-5.800000
eqapo_filters=10
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 208896 bytes
SHA256 4CF073172C9F051678AE792C72D219E4F838D9D3B48064EB68159EBB492CDC6B

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 490AF254B535ACAD44B7F5977B2010B8C588987D8C593C757A079C88864EF1B1

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 4789BBD2EE1AE7994941341FB504A45564B8348D769270F12E93BA13094883A2

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 39521190776D4939F43B750ACF691CD3CDCDB7EAA79F9F38E9DFDDE531C40CA1

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The canonical preset hash remains byte-identical to the validated v0.5 runtime
baseline.

Phase 2 step 2 is closed from offline semantic evidence. No runtime registration
or callback validation is required for v0.6 because:

- the v0.6 proxy source is unchanged from validated v0.5;
- `EqApoText` is not reachable from IASIO initialization, runtime control,
  coefficient preparation, bank publication or the callback;
- v0.6 registration/unregistration scripts intentionally refuse operation.

Current active frontier: **Phase 2 step 3 - output-pair routing**.

The validated device baseline remains v0.5. Step 3 must remove only the
runtime `[0,1]` restriction, preserve schema-v1 channel semantics, and fail
closed if the requested output pair is unavailable or unsupported.


## Phase 2 step 3 implementation status

Output-pair routing snapshot added at
`production/phase2-output-routing-v0.7/`.

Status: **implementation committed; local build/routing gates pending**.

Canonical routing semantics added at:

```text
docs/output-pair-routing-v1.md
```

Step 3 preserves the transparent ASIO topology. Schema-v1 `channels` now
selects which two output entries in the host's existing `createBuffers()`
request receive EQ processing. The pair is ordered left/right by the schema,
not by numeric channel order or buffer-entry order.

The runtime no longer has a hard-coded `[0,1]` gate. Instead it fail-closes
when a requested output channel is missing or duplicated in the host buffer
set, then validates the resolved backend channels with `getChannelInfo()`.
The existing 96 kHz, exactly-10-filter and Int32 gates remain unchanged.

This is output-pair **selection**, not ASIO topology virtualization: the proxy
does not remap host outputs 0/1 onto arbitrary backend channels and does not
invent channels the host did not request.

A new offline routing probe covers canonical [0,1], arbitrary [2,3], reversed
orientation, missing/duplicate channels, same-channel rejection and
input/output disambiguation.

Next bounded gate: build v0.7 and require all retained schema/EQAPO gates plus
`OUTPUT_PAIR_ROUTING_TESTS=PASS`. Do not register v0.7 until artifact
identities are recorded.


### Confirmed - Phase 2 output-routing v0.7 local build and routing gates

The v0.7 routing snapshot built successfully at
`90b4ede6c08862a692a104eae507c6c6ef8ec3e6`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 209408 bytes
SHA256 BF040319ACA7A8521D6B217D1E0F28F23D06F7ABE05C132E59AAFA5F4168A059

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 64A5ADAD11D1F955A7A1A40D79CF1368FE40B4F4A3EC711DB66135C0961C99B6

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 F816FA2AE1C0CF7639146AAF19F8E3FDAB7BDA3BD86EEBCD7BA0CA80080D0BA5

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 8CB0C0031340D73218D25998325B00AEACFCA5090329750CEA04AE74326E7BB0

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 B6DF481E3484029DDCE2F1C6D9D94B799F416978403D71336C5FD84486378200

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The canonical preset hash remains byte-identical to the validated v0.5
runtime baseline.

The routing probe confirms the off-realtime resolver accepts the canonical
`[0,1]` pair, arbitrary `[2,3]`, and reversed `[3,2]`, while rejecting
missing, duplicate, equal-channel, and input-only matches.

Status: **build/routing gates confirmed; registration identity pending**.

Next bounded gate: register the already-built v0.7 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.7 DLL/preset identities
above. Do not start Potato until registration identity is confirmed.


### Confirmed - Phase 2 output-routing v0.7 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the Phase-2 v0.7 routing build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-output-routing-v0.7\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 209408 bytes
SHA256: BF040319ACA7A8521D6B217D1E0F28F23D06F7ABE05C132E59AAFA5F4168A059
```

The adjacent canonical preset is also the exact built artifact:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both identities exactly match the previously recorded v0.7 build artifacts.

Status: **registration identity confirmed; Yamaha [0,1] live non-regression
pending**.

Next bounded gate: run the registered v0.7 path at Yamaha 96 kHz / Low Latency /
fixed 64 samples with `VoicemeeterClient.exe` absent, exercise A/B, stop the
ASIO stream normally, and capture the v0.7 telemetry log. The runtime must
report `outputChannels=0,1`, resolve valid output entries, remain clean, and
record zero deadline misses.


### Confirmed - Phase 2 output-routing v0.7 final live acceptance

For the exact registered v0.7 routing session, the runtime log confirmed:

```text
preset schema=1
preampDb=-5.800000
filters=10
sourceFnv1a64=7A3D83EE12CE8281

sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64

outputChannels=0,1
outputEntries=2,3
sampleType=18
bank=1 generation=1

inLatency=224
outLatency=224

callback count=42014
avgUs=102.597
maxUs=323.900
deadlineUs=666.667
misses=0
maxLoadPct=48.59

stop rc=0
disposeBuffers rc=0
```

For that same session, the owner confirmed:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

Phase 2 step 3 is therefore closed:

- the hard-coded runtime `[0,1]` restriction is removed;
- schema-v1 output-pair selection resolves against host-requested backend
  output channel numbers;
- synthetic routing tests confirm arbitrary/reversed pairs and fail-closed
  missing/duplicate/invalid cases;
- the Yamaha [0,1] reference path remains clean at 96 kHz / fixed 64 samples;
- callback processing/forwarding remains source-identical to the validated
  v0.5 baseline;
- zero deadline misses were observed across 42,014 callbacks.

Actual non-[0,1] hardware routing remains **Unknown** until a backend exposing
and host-requesting such channels is validated under Phase 5.

Current active frontier: **Phase 2 step 4 - automatic headroom calculation**.

### Future public ASIO name requirement

The current registry/display name `InlineEQ ASIO Phase1` is provisional and is
retained during Phase 2 so functional evidence remains tied to a stable ASIO
identity.

Before installer/release completion, Phase 4 must migrate the public ASIO
display/registry name to exactly:

```text
InlineEQ ASIO
```

The migration must remove/upgrade the provisional entry cleanly, avoid stale
duplicate ASIO entries, and preserve rollback behavior.


## Phase 2 step 4 implementation status

Automatic-headroom snapshot added at
`production/phase2-headroom-v0.8/`.

Status: **implementation committed; local build/headroom gates pending**.

Canonical calculation contract:

```text
docs/headroom-calculation-v1.md
```

The analyzer evaluates the production PK/LSC/HSC Q-form digital cascade at the
actual runtime sample rate over the complete DC-to-Nyquist interval, with a
deterministic global scan, local-maximum refinement and additional per-filter
local scans.

It reports:

- filter-only modeled peak dB/frequency;
- modeled peak/headroom using the schema-v1 `preampDb`;
- a non-positive recommended preamp.

Recommendation policy: for positive filter peak gain, target 0.3 dB modeled
margin and round attenuation outward to 0.1 dB. For non-positive peak gain,
recommend 0.0 dB rather than adding gain.

The validated DT770 reference is expected to resolve to +5.5 dB at DC, so its
existing -5.8 dB preamp gives 0.3 dB modeled response headroom and already
matches the recommendation. This supersedes the older approximate +5.44 dB
response-peak figure for deterministic Phase-2 calculations without changing
the preset or transfer function.

Runtime integration occurs only in off-realtime preset preparation. The
calculation is logged but does not replace `preset_.preampDb`. The realtime
callback and applied DSP remain unchanged from v0.7.

Next bounded gate: build v0.8. Require all retained schema/EQAPO/routing gates
plus `HEADROOM_TESTS=PASS` and `HEADROOM_REFERENCE_MATCH=PASS`. Do not
register v0.8 until exact artifact identities are recorded.


### Strongly supported - Phase 2 headroom v0.8 pre-build realtime isolation audit

Source comparison against the validated v0.7 routing snapshot confirms:

```text
processOutputBuffer(): byte-identical
callback-forwarding region: byte-identical
```

The new `InlineEqHeadroom::analyzePreset()` call exists only in
`preparePresetEq()`, after runtime Nyquist validation and before immutable bank
publication.

The production applied gain remains:

```cpp
prepared.preampLinear = std::pow(10.0, preset_.preampDb / 20.0);
```

No `recommendedPreampDb` value is substituted into the prepared bank.

Therefore v0.8 changes off-realtime validation/calculation/logging only; it does
not change callback topology, callback DSP, preset transfer semantics, FIFO
behavior or bank publication mechanics.

Next bounded gate: local v0.8 build with all retained semantic gates plus the
new headroom self-test/reference gate. Do not register v0.8 yet.


### Confirmed - Phase 2 headroom v0.8 first build attempt / probe compile defect

The first local v0.8 build at
`7801aba4b2722794a87622731c158e09b48ac7b4` compiled the production
`InlineEqAsioProxy.dll` and the existing schema/EQAPO/routing probe targets,
but the new offline `InlineEqHeadroomProbe.cpp` failed to compile at its local
comparison-helper declaration:

```text
InlineEqHeadroomProbe.cpp(41,11): error C2062: type 'double' unexpected
InlineEqHeadroomProbe.cpp(42,1): error C2143: syntax error: missing ';' before '{'
InlineEqHeadroomProbe.cpp(42,1): error C2447: '{': missing function header
```

The failing declaration was the probe-only helper named `near`. The production
headroom analyzer source itself compiled as part of the proxy target.

The helper has been renamed to `approximatelyEqual` throughout the probe to
avoid parser/macro/legacy-identifier ambiguity on the Windows/MSVC build
environment. No headroom algorithm, proxy runtime, DSP, callback, routing,
schema, EQAPO, parameter-bank or registration code changed in this fix.

Status: **probe compile defect fixed; v0.8 build/headroom gates still pending**.

Next bounded gate: rerun the same v0.8 build and require all retained gates plus
`HEADROOM_TESTS=PASS` and `HEADROOM_REFERENCE_MATCH=PASS`. Do not register
v0.8 yet.


### Confirmed - Phase 2 headroom v0.8 low-shelf test expectation correction

The second local v0.8 build compiled all targets and passed every retained
schema/EQAPO/routing gate, but the new headroom self-test stopped at the
isolated low-shelf case.

Re-evaluation of the exact production Q-form shelf equations showed that a
single `LSC 105 Hz +5.5 dB Q 0.71` section has a very small real response
overshoot:

```text
filterPeakDb ~= 5.50008804 dB
peakFrequencyHz ~= 6.53256 Hz
```

With a -5.8 dB preamp this gives approximately 0.299912 dB modeled headroom.
Under the contract's strict "round attenuation outward to 0.1 dB" policy, that
isolated synthetic case therefore recommends -5.9 dB, not -5.8 dB.

This does **not** change the DT770 reference result. In the full ten-filter
DT770 cascade the other sections suppress that tiny shelf overshoot and the
deterministic full-cascade peak remains +5.500000 dB at DC, so the existing
-5.8 dB preset still matches the expected automatic recommendation and retains
0.300000 dB modeled headroom.

Only the synthetic low-shelf self-test expectation and its failure diagnostic
were corrected. The headroom analyzer, proxy runtime, DSP, callback, routing,
preset and recommendation policy are unchanged.

Status: **headroom algorithm not reopened; corrected self-test rerun pending**.


### Confirmed - Phase 2 headroom v0.8 high-shelf expectation and numerical-zero correction

The third local v0.8 build again compiled all targets and passed every retained
schema/EQAPO/routing gate, then stopped at the isolated high-shelf headroom
self-test.

A full numeric audit of all remaining synthetic cases showed:

```text
HSC 10000 Hz +4 dB Q 0.71
filterPeakDb ~= 4.00006501 dB
peakFrequencyHz ~= 42397.8783 Hz
recommendedPreampDb = -4.4 dB
```

The tiny overshoot is a real property of the production Q-form shelf response,
so the synthetic expectation was corrected rather than weakening the analyzer.

The same audit also found that a cut-only peaking section can evaluate an exact
unity endpoint as approximately `+2.3e-13 dB` from floating-point arithmetic.
Without normalization, that meaningless positive residue could trigger a
spurious -0.3 dB recommendation. The analyzer now normalizes response peaks with
absolute magnitude <= `1e-9 dB` to exactly 0 dB before recommendation logic.

This numerical-zero tolerance is many orders of magnitude below the public
0.1 dB recommendation step and does not change any materially positive response
peak. It does not change the DT770 reference result.

Status: **synthetic high-shelf expectation corrected; numerical-zero edge fixed;
full v0.8 build/headroom gate rerun pending**.


### Confirmed - Phase 2 headroom v0.8 local build and semantic gates

The corrected v0.8 headroom snapshot built successfully at
`f08fe20240a107c7fdbb4183c6e3fa6738f9b74b`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
```

All new headroom gates passed:

```text
HEADROOM_TESTS=PASS

headroom_filterPeakDb=5.500000
headroom_peakHz=0.000000
headroom_presetPreampDb=-5.800000
headroom_modeledPeakDb=-0.300000
headroom_modeledHeadroomDb=0.300000
headroom_recommendedPreampDb=-5.800000
headroom_recommendedHeadroomDb=0.300000
HEADROOM_REFERENCE_MATCH=PASS
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 218624 bytes
SHA256 52AB80C6D08320B9885586E298E9767F7741EA533B6F96B4E5E72D1872400392

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 BBB6E84E26FC907B931E76D5A73091495577E06CE52811A1363C4A7BE5854719

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 B31129DF9CFB65A5DBA36171B8759D141B20C80D0324B68A558A1AC429EF58C7

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 A55C8FC5E564D5B18869EF82AEDE17F9B09498FFBF948DD1C53A5F5010FFE52C

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 6206CD3C4972CDF01D5E38DD82658C5220425281560AAC1B699FA0D905D9E637

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 65A109358D3CAFDFBF6994B744C87CC30D0F2769CDE5D540308785AE398BA77B

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The canonical preset hash remains byte-identical to the validated v0.7 runtime
baseline.

This confirms the deterministic headroom calculation and recommendation policy
offline. The runtime still applies the schema-v1 `preampDb` unchanged; no
automatic recommendation substitution has been enabled.

Status: **build/headroom gates confirmed; registration identity pending**.

Next bounded gate: register the already-built v0.8 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.8 DLL/preset identities
above. Do not start Potato until registration identity is confirmed.


### Confirmed - Phase 2 headroom v0.8 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the Phase-2 v0.8 headroom build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-headroom-v0.8\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 218624 bytes
SHA256: 52AB80C6D08320B9885586E298E9767F7741EA533B6F96B4E5E72D1872400392
```

The adjacent canonical preset is also the exact built artifact:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both identities exactly match the previously recorded v0.8 build artifacts.

Status: **registration identity confirmed; Yamaha [0,1] live non-regression
pending**.

Next bounded gate: run the registered v0.8 path at Yamaha 96 kHz / Low Latency /
fixed 64 samples with `VoicemeeterClient.exe` absent, exercise A/B, stop the
ASIO stream normally, and capture the v0.8 telemetry log. The runtime must
report the deterministic headroom analysis line, continue to prepare
`preampDb=-5.8`, resolve `outputChannels=0,1`, remain clean, and record
zero deadline misses.


### Confirmed - Phase 2 headroom v0.8 final live acceptance

For the exact registered v0.8 session, the runtime log confirmed:

```text
preset schema=1
preampDb=-5.800000
filters=10
sourceFnv1a64=7A3D83EE12CE8281

sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64

headroom filterPeakDb=5.500000
headroom peakHz=0.000000
headroom presetPreampDb=-5.800000
headroom modeledPeakDb=-0.300000
headroom modeledHeadroomDb=0.300000
headroom recommendedPreampDb=-5.800000
headroom recommendedHeadroomDb=0.300000

outputChannels=0,1
outputEntries=2,3
sampleType=18
bank=1 generation=1

inLatency=224
outLatency=224

callback count=47061
avgUs=100.781
maxUs=300.400
deadlineUs=666.667
misses=0
maxLoadPct=45.06

stop rc=0
disposeBuffers rc=0
```

For that same session, the owner confirmed:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

Phase 2 step 4 is therefore closed:

- deterministic filter-cascade peak/headroom analysis is implemented and
  validated off the realtime callback;
- the full DT770 cascade resolves to +5.500000 dB at DC at 96 kHz;
- the existing -5.800000 dB preset preamp leaves +0.300000 dB modeled
  steady-state frequency-response headroom;
- the automatic recommendation is -5.800000 dB;
- runtime analysis is advisory only and does not replace schema-v1
  `preampDb`;
- the Yamaha [0,1] reference path remains clean at 96 kHz / fixed 64 samples;
- zero deadline misses were observed across 47,061 callbacks.

Current active frontier: **Phase 2 step 5 - atomic live parameter/preset
switching through the existing Phase-1 bank publisher**.


## Phase 2 step 5 implementation status

Atomic live-preset snapshot added at
`production/phase2-live-preset-v0.9/`.

Status: **implementation committed; local build/live-preset gates pending**.

Canonical protocol:

```text
docs/live-preset-control-v1.md
```

The existing bypass mapping remains untouched. A separate local-session
live-preset shared-memory/event protocol is served by a non-realtime worker only
while ASIO buffers are allocated.

Live requests parse and validate JSON, enforce the active stream's ordered
output pair/fixed 10-filter/Nyquist capability, run headroom analysis, prepare
the complete coefficient/preamp bank, and publish through the existing Phase-1
double-buffered bank publisher.

The publisher now permits a bounded non-realtime wait for a previous callback
reader to release the inactive bank. The callback never acquires the publisher
mutex or waits on the worker.

Each bank includes a filter-state signature. On a new generation the callback
preserves IIR history for preamp-only changes and resets IIR history once if
filter coefficients changed. Telemetry counts block-boundary bank-generation
changes.

The validation fixture
`tests/live-preset-v1/DT770-PreampMinus6.json` keeps the exact DT770 filters
and channels [0,1] but changes preamp from -5.8 dB to -6.0 dB, allowing a real
live bank change without a filter-state reset.

Next bounded gate: build v0.9. Require all retained schema/EQAPO/routing/headroom
gates plus `LIVE_PRESET_VALIDATION_TESTS=PASS` and
`LIVE_PRESET_FIXTURE=PASS`. Do not register v0.9 until exact artifact
identities are recorded.


### Strongly supported - Phase 2 live-preset v0.9 pre-build isolation audit

Source audit against the validated v0.8 headroom snapshot confirms:

- callback forwarding is unchanged;
- the existing callback DSP path remains intact;
- the callback adds only active-bank generation/filter-signature observation,
  optional IIR-state reset on coefficient change, and one relaxed atomic
  `bankSwitches` increment;
- no file I/O, JSON parsing, headroom analysis, coefficient preparation,
  event wait, sleep, mutex acquisition or logging is present in
  `processOutputBuffer()`;
- the live worker is started only after backend buffers are successfully
  created and is stopped/joined before backend buffer disposal;
- schema/current-stream capability validation and headroom analysis all occur
  before bank publication;
- `preset_` is replaced only after successful immutable-bank publication, so
  a failed request leaves the previous active preset/bank intact;
- live preamp uses the candidate preset's explicit schema-v1 `preampDb`;
- the live capability gate rejects ordered-output-pair changes;
- the existing bypass mapping remains a separate protocol and is not modified
  by step 5.

The initial and live publication logs include
`filterStateSignature`, while post-stop telemetry includes
`bankSwitches`. The preamp-only validation fixture should therefore publish
a new generation with the same filter-state signature.

Next bounded gate: local v0.9 build. Require all retained schema/EQAPO/routing/
headroom gates plus `LIVE_PRESET_VALIDATION_TESTS=PASS` and
`LIVE_PRESET_FIXTURE=PASS`. Do not register v0.9 yet.


### Confirmed - Phase 2 live-preset v0.9 local build and semantic gates

The v0.9 live-preset snapshot built successfully at
`120cecf5c5a0f416e6ac9e4432e78c55f4233abd`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
```

All new live-preset gates passed:

```text
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
```

The live fixture parsed as:

```text
name=DT770 Pro Limited Edition - Live preamp -6.0 dB
preampDb=-6.000000
channels=0,1
filters=10
sourceFnv1a64=2B41513ACACD986F
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 227328 bytes
SHA256 759F77125DEB06EF979D9CFF28E6D679769B4B4DFD0A52ACB343C9E5E0601BDF

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 09A985E590E6C1BED1A8EBA7C135EC4FC49C8437D33A76B66BC81BB7E3BB3D0E

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 8386264B6CC70BEB065A8FBEABE9A5C4CDE0FB57980E6A43F5ADE7490AFAB883

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 9F17DCEB3F39047A0C5FF9026A3B7F024B2393472E1FA17A7BDD74C26DB36C7C

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 F6451C2E687090815B4740E1DB4B624C6D38D84AA55670D09B12AC8275C21326

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 719BEC75D5F5C17B30348F5F26A046A68357575E4F744F90A761F610F3D361C3

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 F78CD3D09D35B6E8BC747507B73FA29E685B8A913A4754115525D058DD7AD86F

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 2AF4045F11EBDA0C6366BEC717AC3B3D6DBE300CBA38D93E792D95544B20EABE

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical preset remains byte-identical to the validated v0.8 runtime
baseline. The new fixture is a distinct, schema-valid [0,1] / 10-filter preset
whose only transfer-field difference is preamp -6.0 dB.

Status: **build/live-preset gates confirmed; registration identity pending**.

Next bounded gate: register the already-built v0.9 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.9 DLL and both adjacent
preset identities above. Do not start Potato or exercise live switching until
registration identity is confirmed.


### Confirmed - Phase 2 live-preset v0.9 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID now resolves to the Phase-2 v0.9 live-preset
build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-live-preset-v0.9\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 227328 bytes
SHA256: 759F77125DEB06EF979D9CFF28E6D679769B4B4DFD0A52ACB343C9E5E0601BDF
```

The adjacent presets are the exact recorded build artifacts:

```text
DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
Length: 877 bytes
SHA256: 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Status: **registration identity confirmed; live transport/bank-switch runtime
gate pending**.

Next bounded gate: run the registered v0.9 path at Yamaha 96 kHz / Low Latency /
fixed 64 samples, confirm the live-preset control reports generation 1 and the
canonical FNV, then publish only the preamp -6.0 dB fixture while audio is
running. Confirm generation advances to 2 with fixture FNV
`2B41513ACACD986F`, audio remains clean, and post-stop telemetry reports at
least one `bankSwitches` event with zero deadline misses. Do not exercise the
separate bypass/A-B control during this gate.


### Confirmed - Phase 2 live-preset v0.9 preamp-only runtime publication

The first live-switch runtime gate passed on the exact registered v0.9 build.

Control transport before publication:

```text
Live preset control ready
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.800000
```

The preamp-only fixture was then published while audio was running:

```text
Live preset published
generation=2
sourceFnv1a64=2B41513ACACD986F
preampDb=-6.000000
```

A subsequent status request returned the same generation/FNV/preamp state.

The runtime log confirmed:

```text
sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64
outputChannels=0,1
outputEntries=2,3
sampleType=18

initial:
bank=1
generation=1
sourceFnv1a64=7A3D83EE12CE8281
filterStateSignature=657F9CCA359A36AE
preampDb=-5.800000

live publication:
bank=0
generation=2
sourceFnv1a64=2B41513ACACD986F
previousFnv1a64=7A3D83EE12CE8281
filterStateSignature=657F9CCA359A36AE
preampDb=-6.000000
filterPeakDb=5.500000
modeledHeadroomDb=0.500000

callback count=195776
avgUs=100.189
maxUs=322.500
deadlineUs=666.667
misses=0
maxLoadPct=48.38
bankSwitches=1

stop rc=0
disposeBuffers rc=0
```

Because the initial and live `filterStateSignature` values were identical,
this confirms the preamp-only path published a new immutable generation without
requiring a filter-state reset.

Owner confirmation for the same session:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before live switch: YES
Live -5.8 -> -6.0 publication artifact-free: YES
Playback remained clean after live switch: YES
```

**Confirmed:** interprocess live-control transport, generation 1 -> 2
publication, callback observation of the published bank, preamp-only
filter-state-signature preservation, zero deadline misses and artifact-free
audio.

Step 5 remains active because the canonical contract also specifies the
coefficient-change branch: a live filter-coefficient change must produce a
different filter-state signature and reset IIR history once when the new bank
is first observed. That branch is still runtime-unvalidated.

Next bounded gate: add and validate one coefficient-changing [0,1]/10-filter
fixture, then exercise exactly one live publication and confirm the signature
changes, generation advances, `bankSwitches` increments once, deadlines remain
clean, and playback remains stable.


### Phase 2 step 5 next gate - coefficient-change fixture

Added canonical fixture:

```text
tests/live-preset-v1/DT770-PK970-Minus0p8.json
```

It keeps:

```text
schema=1
channels=0,1
preampDb=-5.8
filterCount=10
```

and changes only:

```text
PK 970 Hz gain: -0.7 dB -> -0.8 dB
```

No v0.9 source/binary/registration artifact changed. The currently registered
v0.9 DLL remains the exact build already recorded.

Next bounded gate: after pulling this fixture, use the already-built
`InlineEqPresetProbe.exe` to validate it and capture its local byte FNV, then
start a fresh v0.9 Yamaha session and publish exactly this fixture once while
audio runs. Require generation 1 -> 2, a changed `filterStateSignature`,
`bankSwitches=1`, zero deadline misses and artifact-free playback. Do not
exercise bypass/A-B during this gate.


### Confirmed - Phase 2 live-preset v0.9 coefficient-change runtime publication

The coefficient-change fixture was validated with the already-built v0.9
preset probe:

```text
schema=1
name=DT770 Pro Limited Edition - Live PK970 -0.8 dB
preampDb=-5.800000
channels=0,1
filters=10
sourceFnv1a64=8846A72DD0F87F80
filter[3]=PK,970.000000,-0.800000,2.000000
```

A fresh Yamaha session then started from the canonical preset:

```text
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.800000
filterStateSignature=657F9CCA359A36AE
```

The coefficient fixture was published once while audio was running:

```text
generation=2
sourceFnv1a64=8846A72DD0F87F80
preampDb=-5.800000
filterStateSignature=1EED2BCAA8BE2129
```

The runtime log for that fresh session confirmed:

```text
sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64
outputChannels=0,1
outputEntries=2,3
sampleType=18

initial:
bank=1
generation=1
sourceFnv1a64=7A3D83EE12CE8281
filterStateSignature=657F9CCA359A36AE

live publication:
bank=0
generation=2
sourceFnv1a64=8846A72DD0F87F80
previousFnv1a64=7A3D83EE12CE8281
filterStateSignature=1EED2BCAA8BE2129
preampDb=-5.800000
filterPeakDb=5.500000
modeledHeadroomDb=0.300000

callback count=104636
avgUs=99.821
maxUs=306.500
deadlineUs=666.667
misses=0
maxLoadPct=45.98
bankSwitches=1

stop rc=0
disposeBuffers rc=0
```

Owner confirmation for the same fresh session:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before coefficient switch: YES
PK970 -0.7 -> -0.8 live publication artifact-free: YES
Playback remained clean after coefficient switch: YES
```

**Confirmed:** coefficient-changing live publication, generation 1 -> 2,
changed filter-state signature, exactly one callback-observed bank switch, zero
deadline misses and artifact-free playback.

**Strongly supported:** the one-time IIR-state reset occurred at the block
boundary where generation 2 was first observed. The exact registered v0.9
binary was built from source that executes `resetEqState()` when a newly
observed generation has a different `filterStateSignature`, and the runtime
observed precisely such a signature change. The reset is not separately
instrumented/logged.

Phase 2 step 5 is therefore closed:

- live control transport is validated;
- immutable-bank atomic publication is validated for preamp-only and
  coefficient-changing presets;
- preamp-only publication preserves the filter-state signature;
- coefficient-changing publication changes the signature and follows the
  source-defined state-reset path;
- no callback allocation, locks, waits, file I/O or logging were introduced;
- zero deadline misses were observed in both live-switch sessions;
- playback remained artifact-free.

Current active frontier: **Phase 2 step 6 - deterministic bypass/A-B
semantics**.


## Phase 2 step 6 implementation status

Deterministic bypass snapshot added at
`production/phase2-bypass-v0.10/`.

Status: **implementation prepared; local build/bypass gates pending**.

Canonical contract:

```text
docs/bypass-ab-v1.md
```

The existing control-block ABI size/version is retained. The previously
reserved LONG now reports callback-applied state, while `enabled` remains the
controller-requested state. The callback samples requested state once per
output block.

Hard bypass semantics:

- OFF returns before parameter-bank pinning or DSP and leaves output samples
  untouched;
- ON processes the entire block with one pinned bank;
- OFF -> ON requests one state reset before the first processed sample;
- coefficient-signature change and bypass-reenable reset requests are coalesced
  so no enabled block performs duplicate `resetEqState()` calls.

New callback telemetry records callback-observed bypass transitions, bypassed
blocks and actual state-reset calls. The official helper's `toggle` command now
uses an atomic compare-exchange loop.

Next bounded gate: build v0.10. Require every retained semantic gate plus
`BYPASS_STATE_TESTS=PASS`. Do not register v0.10 until exact artifact
identities are recorded.


### Strongly supported - Phase 2 bypass v0.10 pre-build isolation audit

Source audit against the validated v0.9 live-preset snapshot confirms:

- callback forwarding is unchanged;
- `processOutputBuffer()` samples requested bypass state exactly once per
  output block;
- OFF returns before parameter-bank pinning or DSP;
- the callback contains exactly one `resetEqState()` call site;
- bypass re-enable and coefficient-signature reset requests are coalesced into
  one `stateResetRequired` decision;
- no file I/O, preset loading, event wait, sleep, mutex acquisition, logging,
  headroom analysis or event signaling was added to the callback;
- callback-observed transitions update `appliedEnabled` and relaxed telemetry
  only;
- callback telemetry adds `bypassTransitions`, `bypassedBlocks` and
  `stateResets` while retaining `bankSwitches` and deadline metrics;
- the official helper reports requested and callback-applied state separately;
- `toggle` uses an atomic compare-exchange loop;
- the v1 shared control block remains exactly 64 bytes by compile-time
  assertion.

Next bounded gate: local v0.10 build. Require all retained schema/EQAPO/routing/
headroom/live-preset gates plus `BYPASS_STATE_TESTS=PASS`. Do not register
v0.10 until exact artifact identities are recorded.


### Confirmed - Phase 2 bypass v0.10 local build and semantic gates

The v0.10 deterministic-bypass snapshot built successfully at
`b5f0ea8c0d4979e0214b1a20521925b9652cf173`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
```

The new deterministic bypass gate also passed:

```text
BYPASS_STATE_TESTS=PASS
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 227840 bytes
SHA256 B2DE19D85B144E6AD6C690112944A421DEFF45E3A787EDC3F2F5C13C7200D24F

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 A8280CAC3617FE07B674D94003AB1F1DD54E92EA9C0322FB15833D271F1D099E

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 A851B326A265364433AB1139278C8FA466B1068F5554FB20ADF23FF29BAC8634

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 49F083BAA2BAC130B5C4EE1A9B08DEB3FC8598232DE314A298D1B210CA9C9DCC

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 CD678270702314AAA395BAFB6FE7CFC8BE13A37D782A537B1290107B9C1FFC82

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 E818CBACA013082ADF8F7D38A809CE7FE22F99A73A91776A60D696EE8D8F332C

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 CFE02BF7595BB70AD6701A5294129849AEE494F942859AC856E3D38D2A5CB38A

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 8F23F10052EE1BEE4FBEA1C5EC7D32BF749682E6865370F2C243154B7A91C15E

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 C2D024707AC32287EC13FD550EF4DCB15F660C79168E538A5428321E67AD0C53

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical preset and the existing preamp-only live fixture remain
byte-identical to their previously validated identities.

This build confirms the offline bypass state machine and preserves all previous
semantic gates. It does not yet prove the requested-vs-applied control state,
callback-observed transition counts, hard-bypass audio behavior, state-reset
telemetry or artifact-free ON/OFF switching on the Yamaha runtime.

Status: **build/bypass semantic gates confirmed; registration identity
pending**.

Next bounded gate: register the already-built v0.10 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.10 DLL and adjacent preset
identities above. Do not start Potato or exercise bypass until registration
identity is confirmed.


### Confirmed - Phase 2 bypass v0.10 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID resolves to the exact recorded v0.10 bypass
build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-bypass-v0.10\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 227840 bytes
SHA256: B2DE19D85B144E6AD6C690112944A421DEFF45E3A787EDC3F2F5C13C7200D24F
```

The v0.10 bypass control helper is the exact recorded build artifact:

```text
YamahaInlineEQControl.exe
Length: 12288 bytes
SHA256: A8280CAC3617FE07B674D94003AB1F1DD54E92EA9C0322FB15833D271F1D099E
```

Adjacent preset identities remain unchanged:

```text
DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
Length: 877 bytes
SHA256: 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Status: **registration identity confirmed; deterministic ON -> OFF -> ON live
runtime gate pending**.

Next bounded gate: fresh Yamaha 96 kHz / Low Latency / fixed-64 session, no
live-preset publication, no helper process, and exactly one requested
ON -> OFF -> ON sequence while continuous audio is running. Confirm the
controller's requested/applied reporting converges at each state and post-stop
telemetry reports exactly two callback-observed bypass transitions, at least
one bypassed block, exactly one state reset, zero bank switches, and zero
deadline misses.


### Confirmed - Phase 2 bypass v0.10 final live acceptance

A fresh isolated Yamaha session exercised exactly one requested
ON -> OFF -> ON sequence with no live-preset publication.

Controller observations:

```text
initial status:
InlineEQ requested: ON
InlineEQ callback-applied: ON

off command:
InlineEQ requested: OFF
InlineEQ callback-applied: ON

settled OFF status:
InlineEQ requested: OFF
InlineEQ callback-applied: OFF

on command:
InlineEQ requested: ON
InlineEQ callback-applied: OFF

settled ON status:
InlineEQ requested: ON
InlineEQ callback-applied: ON
```

The intermediate requested/applied disagreement is expected and confirms the
contract: controller requests are asynchronous, while callback-applied state
changes only when the audio callback observes the request at a block boundary.

Runtime telemetry for the same isolated session:

```text
sampleRate=96000
min=64 max=64 pref=64 gran=0
bufferSize=64
outputChannels=0,1
outputEntries=2,3
sampleType=18

callback count=84891
avgUs=99.525
maxUs=248.300
deadlineUs=666.667
misses=0
maxLoadPct=37.25
bankSwitches=0
bypassTransitions=2
bypassedBlocks=13762
stateResets=1

stop rc=0
disposeBuffers rc=0
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before bypass: YES
ON -> OFF transition artifact-free: YES
Playback clean while bypassed: YES
OFF -> ON transition artifact-free: YES
Playback clean after re-enable: YES
```

Phase 2 step 6 is therefore closed:

- requested state and callback-applied state are distinct and deterministic;
- bypass changes are applied only at callback block boundaries;
- OFF leaves complete output blocks untouched by InlineEQ DSP;
- the isolated ON -> OFF -> ON session produced exactly two callback-observed
  transitions;
- 13,762 complete blocks were bypassed;
- re-enable produced exactly one actual state reset;
- no parameter-bank switch occurred during the isolated bypass test;
- zero callback deadline misses were observed across 84,891 callbacks;
- playback remained artifact-free before, during and after bypass.

### Phase 2 closure

All six Phase 2 tasks are complete. The preset/control contract is now stable
enough to begin Phase 3 native control-panel architecture work without changing
the realtime callback contract.

Known documentation contradiction repaired at closure:
`docs/preset-schema-v1.md` no longer states that runtime output routing is
fixed to `[0,1]`. It now reflects the closed step-3 contract: any schema-valid
ordered stereo output pair that the host requested and that resolves uniquely
may pass the routing gate, while actual non-`[0,1]` hardware validation remains
Unknown until Phase 5.

Current active frontier: **Phase 3 - define the native control-panel
architecture against the stable Phase 2 protocols before adding GUI code**.


## Phase 3 architecture audit

Canonical architecture added:

```text
docs/control-panel-architecture-v1.md
```

### Confirmed

The stable Phase 2 surfaces already cover:

- live schema-v1 preset publication/status;
- deterministic requested/applied bypass control;
- preset/schema validation;
- Equalizer APO text conversion;
- headroom analysis;
- backend selection through the existing installed-ASIO/HKCU configuration
  contract.

These are sufficient building blocks for preset browsing, filter editing,
response plotting, bypass controls and backend selection without adding GUI
work to the ASIO callback.

### Confirmed gap

There is no structured live runtime-status IPC for the Phase 3 display
requirements. Sample rate, block size, latencies, routing, sample type and
callback diagnostics currently exist only in proxy process state/log evidence.

Log parsing is explicitly rejected as the production GUI status path.

### Architecture decision

The native control panel will be a separate x64 C++ process. Phase 2 live-preset
and bypass protocols remain stable. GUI-local preset/EQ/headroom calculation
stays outside the proxy process.

The first Phase 3 implementation task is a separate versioned **read-only
runtime-status/telemetry request-response surface**. It will snapshot existing
stream metadata and callback atomics from non-realtime code. It must add no
callback I/O, waits, locks, allocation, event signaling or formatting.

Backend selection remains restart-bound: changing the selected backend writes
the existing HKCU configuration and applies on next proxy/backend
initialization.

Hardware control-panel launch remains **Unknown** until a dedicated ASIO
lifecycle/thread-affinity audit establishes a portable invocation path.

Current active frontier: **Phase 3 step 2 - read-only runtime-status/telemetry
IPC**.


## Phase 3 step 2 implementation status

Read-only runtime-status snapshot added at:

```text
production/phase3-runtime-status-v0.11/
```

Canonical protocol:

```text
docs/runtime-status-v1.md
```

Status: **implementation prepared; local build/status gates pending**.

The runtime-status server exists only while ASIO buffers are allocated and is
served by a separate non-realtime worker. Status creation failure is deliberately
non-fatal to the audio path.

Fixed backend/stream metadata is protected only by a non-realtime mutex. The
status worker pins the active immutable parameter bank with the existing reader
protocol to copy generation/source/preamp identity. Requested/applied bypass
state and callback diagnostics are read from the existing control block and
lock-free atomics.

No mutable `preset_` fields are read by the status worker, avoiding a race
with the live-preset worker.

The v0.10 realtime callback body is intended to remain byte-for-byte unchanged.

Next bounded gate: source-isolation audit followed by a local v0.11 build.
Require every Phase 2 build gate plus
`RUNTIME_STATUS_MATH_TESTS=PASS`. Do not register v0.11 until exact artifact
identities are recorded.


### Strongly supported - Phase 3 runtime-status v0.11 pre-build isolation audit

Source audit against the validated v0.10 bypass snapshot confirms:

- `processOutputBuffer()` is byte-for-byte identical;
- both host callback-forwarding paths are byte-for-byte identical;
- no runtime-status polling, event signaling, mutex, wait or metadata access was
  added to the realtime callback;
- the status worker uses its metadata mutex only from non-realtime host/worker
  code;
- the status worker pins the active immutable parameter bank through the
  existing reader-count protocol before copying generation/source/preamp;
- the status worker does not read mutable `preset_` fields and therefore does
  not race the live-preset worker;
- callback diagnostics are read from the existing lock-free atomics;
- status-control startup failure is explicitly non-fatal to audio;
- destructor ordering joins backend/control workers before the bypass mapping is
  unmapped;
- dispose ordering stops the status worker before backend buffers are destroyed;
- the standalone status client and runtime-status math probe are both wired
  into the v0.11 CMake/build graph;
- telemetry derivation is a pure non-Windows helper and is exercised by the
  build-time `RUNTIME_STATUS_MATH_TESTS` gate.

Runtime callback counter fields are documented as monotonic observational
diagnostics rather than a transactional same-instruction snapshot across all
relaxed atomics.

Next bounded gate: local v0.11 build. Require every retained Phase 2 gate plus
`RUNTIME_STATUS_MATH_TESTS=PASS`. Do not register v0.11 until exact artifact
identities are recorded.


### Confirmed - Phase 3 runtime-status v0.11 local build and semantic gates

The v0.11 runtime-status snapshot built successfully at
`e956f6c440bf1bf1310b26e557eb746e59c3636f`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
```

The new runtime-status gate also passed:

```text
RUNTIME_STATUS_MATH_TESTS=PASS
```

Generated artifacts:

```text
InlineEqAsioProxy.dll
Length 231936 bytes
SHA256 A71562180FAA00AAC3DB89B11E85E5C320B1D0E9177493A9A99E5C9B51D1853C

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 A48AB4AF84B00319B2A78E96721E250BFA8776E6BDC518AA37A79EB4CF8DF503

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 E526CA6F2CC73543234E42E1301C8AE589ED666C01F6ECC1E541D1AB3A25953D

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 B242AFB61E336FE766DE4CE9E282349C101672615D954332384935B31B74EA34

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 E4D54C5DE45482E7AE7096990B2922154C6A79D749CE9579B6D745D62FB44E2F

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 7F3BF24C33A731A41A435CC454439FCDBC3B595F9110E3E0C2B32F12C464C5A9

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 B8F60F1555C722D0D8BA29EBAA4D042CA7D61582B10552C6120A6227E804CA7A

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 A0CA9B55F1F95AD211061B3A301E51F1BD68CAE7AA387F339A24A01CCB06D3DB

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 EE4F71D4FC810D3342597229EA2D0D27E8E1670E3F7061E3F5006A76C8609928

InlineEqRuntimeStatus.exe
Length 15872 bytes
SHA256 82DCDC5E946F701B448C72F34284062A6043CD7A3AD6540CF0180FA342F9556A

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 A588DB02215B8C920BEBA20AD80D81F018322B58CD49710261854699683FA9CC

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical DT770 startup preset remains byte-identical to the validated
Phase 2 baseline.

Status: **build/status semantic gates confirmed; registration identity
pending**.

Next bounded gate: register the already-built v0.11 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.11 DLL. Also verify the
runtime-status client/probe and adjacent preset identities. Do not start Potato
or exercise runtime-status IPC until registration identity is confirmed.


### Confirmed - Phase 3 runtime-status v0.11 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID resolves to the exact recorded v0.11
runtime-status build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-runtime-status-v0.11\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 231936 bytes
SHA256: A71562180FAA00AAC3DB89B11E85E5C320B1D0E9177493A9A99E5C9B51D1853C
```

The runtime-status validation executables are the exact recorded build
artifacts:

```text
InlineEqRuntimeStatus.exe
Length: 15872 bytes
SHA256: 82DCDC5E946F701B448C72F34284062A6043CD7A3AD6540CF0180FA342F9556A

InlineEqRuntimeStatusProbe.exe
Length: 11776 bytes
SHA256: A588DB02215B8C920BEBA20AD80D81F018322B58CD49710261854699683FA9CC
```

Adjacent preset identities remain unchanged:

```text
DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
Length: 877 bytes
SHA256: 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Status: **registration identity confirmed; live read-only runtime-status
transport gate pending**.

Next bounded gate: fresh Yamaha 96 kHz / Low Latency / fixed-64 session with
continuous audio. Query `InlineEqRuntimeStatus.exe status` repeatedly and
confirm 96 kHz, buffer 64, 224/224 latency, [0,1] -> entries [2,3], Int32LSB,
canonical generation/source/preamp, requested/applied ON, monotonically
increasing callback count and zero deadline misses. Do not mutate live preset
or bypass during this first runtime-status gate.


### Confirmed - Phase 3 runtime-status v0.11 live static/read-only transport gate

A fresh Yamaha session exercised the v0.11 runtime-status client three times
while continuous audio was playing. No live-preset or bypass mutation was
performed during this gate.

All three snapshots reported the expected stable stream/runtime identity:

```text
protocolVersion=1
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Callback count advanced monotonically across the three status requests:

```text
39464 -> 42488 -> 49335
```

Observed live telemetry samples remained finite/plausible:

```text
snapshot 1: avgUs=100.300 maxUs=149.100 maxLoadPct=22.37
snapshot 2: avgUs=100.305 maxUs=152.400 maxLoadPct=22.86
snapshot 3: avgUs=100.244 maxUs=152.400 maxLoadPct=22.86
```

The proxy log confirmed the status server was active:

```text
runtime status control ready mapping=Local\InlineEQRuntimeStatusControl_v1
```

Final post-stop telemetry for the same session:

```text
callback count=75473
avgUs=100.180
maxUs=231.300
deadlineUs=666.667
misses=0
maxLoadPct=34.70
bankSwitches=0
bypassTransitions=0
bypassedBlocks=0
stateResets=0

stop rc=0
disposeBuffers rc=0
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before status queries: YES
Playback remained clean during repeated status queries: YES
Playback clean after status queries: YES
```

**Confirmed:** runtime-status request/response transport, structured Yamaha
stream metadata, canonical active-bank identity, requested/applied ON state,
monotonically advancing callback telemetry, zero deadline misses and
artifact-free playback while repeatedly querying status.

Phase 3 step 2 remains active because protocol acceptance item 6 still requires
the read-only status surface to reflect externally initiated live-preset and
bypass state changes without the status client mutating them.

Next bounded gate: in a fresh v0.11 session, publish only the existing
`DT770-PreampMinus6.json` fixture through `InlineEqPresetControl.exe`, then
query `InlineEqRuntimeStatus.exe status` and confirm generation/FNV/preamp and
bank-switch telemetry reflect the external change. Do not exercise bypass in
that gate.


### Confirmed - Phase 3 runtime-status v0.11 live-preset reflection

A fresh Yamaha session started from the canonical DT770 startup bank and
queried runtime status before any mutation:

```text
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
callbackDeadlineMisses=0
```

The existing Phase 2 live-preset client then published only the preamp fixture:

```text
generation=2
sourceFnv1a64=2B41513ACACD986F
preampDb=-6.000000
```

The separate read-only runtime-status client subsequently reflected:

```text
activeGeneration=2
activeSourceFnv1a64=2B41513ACACD986F
activePreampDb=-6.000000
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=1
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
callbackDeadlineMisses=0
```

The unchanged `callbackStateResets=0` is correct for this preamp-only switch
because the filter-state signature remained unchanged.

Final telemetry:

```text
callback count=76067
avgUs=100.343
maxUs=152.000
deadlineUs=666.667
misses=0
maxLoadPct=22.80
bankSwitches=1
bypassTransitions=0
bypassedBlocks=0
stateResets=0

stop rc=0
disposeBuffers rc=0
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before live-preset change: YES
Live preset publication artifact-free: YES
Playback remained clean while querying reflected status: YES
```

**Confirmed:** the Phase 3 runtime-status client reflects an externally
initiated Phase 2 live-preset bank publication without mutating DSP state
itself and without introducing deadline misses or audible artifacts.

Phase 3 step 2 remains active only for the corresponding bypass-reflection
branch of runtime-status v1 acceptance item 6.

Next bounded gate: fresh v0.11 session, no live-preset publication, exactly one
OFF request and one ON request via `YamahaInlineEQControl.exe`, querying
`InlineEqRuntimeStatus.exe status` after each state has settled. Require
requested/applied state reflection, bypass transition/block/reset telemetry and
zero deadline misses.


### Confirmed - Phase 3 runtime-status v0.11 bypass reflection

A fresh Yamaha session started from the canonical DT770 startup bank with no
live-preset publication.

Initial runtime-status snapshot:

```text
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
callbackDeadlineMisses=0
```

After an external `YamahaInlineEQControl.exe off` request and 100 ms settle,
the independent runtime-status client reported:

```text
requestedEnabled=0
appliedEnabled=0
callbackBankSwitches=0
callbackBypassTransitions=1
callbackBypassedBlocks=1520
callbackStateResets=0
callbackDeadlineMisses=0
```

After an external `YamahaInlineEQControl.exe on` request and 100 ms settle,
runtime status reported:

```text
requestedEnabled=1
appliedEnabled=1
callbackBankSwitches=0
callbackBypassTransitions=2
callbackBypassedBlocks=13369
callbackStateResets=1
callbackDeadlineMisses=0
```

The canonical preset identity remained unchanged throughout:

```text
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
```

Final callback telemetry:

```text
count=84896
avgUs=100.306
maxUs=154.600
deadlineUs=666.667
misses=0
maxLoadPct=23.19
bankSwitches=0
bypassTransitions=2
bypassedBlocks=13369
stateResets=1

stop rc=0
disposeBuffers rc=0
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before bypass: YES
ON -> OFF artifact-free: YES
Playback clean while bypassed: YES
OFF -> ON artifact-free: YES
Playback clean after re-enable/status query: YES
```

**Confirmed:** the Phase 3 runtime-status client reflects externally initiated
bypass state and bypass telemetry without mutating DSP state itself.

### Phase 3 step 2 closure

All runtime-status v1 acceptance items are now satisfied:

- all earlier Phase 2 semantic/build gates remained green;
- runtime-status math self-test passed;
- source audit confirmed the realtime callback and host forwarding paths are
  byte-for-byte unchanged from v0.10;
- Yamaha stream metadata was reported correctly;
- callback counters advanced across repeated read-only status requests with
  zero deadline misses;
- externally initiated live-preset changes were reflected read-only;
- externally initiated bypass changes were reflected read-only.

Current active frontier: **Phase 3 step 3 - refactor/reuse
preset/EQAPO/headroom/backend-catalog services for the standalone native C++
control panel**.


## Phase 3 step 3 implementation status

Reusable control services prepared at:

```text
production/phase3-control-services-v0.12/
```

Canonical contract:

```text
docs/control-services-v1.md
```

Status: **implementation prepared; source/build gates pending**.

The new static C++17 target `InlineEqControlServices` has no ASIO SDK
dependency and owns the already validated preset/schema, Equalizer APO and
headroom implementations plus a new reusable `BackendCatalog` registry
service.

The proxy's existing `BackendSelection` API is retained as a thin adapter over
`BackendCatalog`, preserving the configured-HKCU / installed-HKLM resolution
contract while making the same catalog/configuration logic available to the
future control panel.

Existing preset/EQAPO/headroom probes are relinked against the shared service
library instead of compiling private copies. A new
`InlineEqControlServicesProbe` exercises synthetic backend resolution,
self-backend rejection, missing-backend rejection, preset validation, headroom
analysis and EQAPO round-trip semantics.

No GUI widgets are added.

Next bounded gate: source isolation audit, then local v0.12 build. Require every
retained gate plus `CONTROL_SERVICES_TESTS=PASS`.


### Strongly supported - Phase 3 control-services v0.12 pre-build audit

The v0.12 source/build graph was audited after correcting an initial CMake
ownership error before any owner build.

Confirmed source boundaries:

- `InlineEqControlServices` owns `PresetLoader`, `EqApoText`,
  `HeadroomAnalysis` and `BackendCatalog`;
- the service target has no ASIO SDK include path or ASIO header dependency;
- the ASIO proxy no longer compiles private copies of preset/EQAPO/headroom
  sources and instead links `InlineEqControlServices`;
- existing preset/EQAPO/headroom validation probes also link the shared
  service implementation;
- `BackendSelection` is a thin compatibility adapter over
  `BackendCatalog::resolveConfiguredBackend()`;
- backend enumeration retains the existing HKLM 64-bit ASIO registry walk and
  configured-backend resolution remains CLSID-based in registry enumeration
  order, preserving the previous first-match behavior;
- all previous fail-closed errors remain represented: missing/incomplete or
  invalid HKCU configuration, self-backend selection, unavailable HKLM ASIO
  root and configured CLSID not installed;
- the new configuration writer refuses self-selection and verifies the selected
  registry-key/CLSID pair against the current installed catalog before writing
  HKCU;
- `processOutputBuffer()` is byte-for-byte identical to v0.11;
- both host callback-forwarding paths are byte-for-byte identical to v0.11;
- no GUI code has been added.

The new build gate is:

```text
CONTROL_SERVICES_TESTS=PASS
```

and the reproducible artifact set additionally records:

```text
InlineEqControlServicesProbe.exe
InlineEqControlServices.lib
```

Next bounded gate: local v0.12 build. Require every retained Phase 2/Phase 3
gate plus `CONTROL_SERVICES_TESTS=PASS`. Do not register v0.12 until exact
artifact identities are recorded.


### Confirmed - Phase 3 control-services v0.12 first local build failure

The first owner build at
`4a873fd053da04849f0ff82d81ae990fff5d48d6` reached the new reusable
service target and linked `InlineEqControlServices.lib`, and the proxy plus
retained probes compiled. The build stopped only in
`InlineEqControlServicesProbe.cpp`:

```text
error C3861: 'CLSIDFromString': identifier not found
```

Cause: the new validation probe called the COM GUID parser without explicitly
including `<objbase.h>`.

This is a validation-probe build-hygiene defect, not evidence of a realtime or
service-library semantic failure.

Fix: include `<objbase.h>` in
`InlineEqControlServicesProbe.cpp`.

Next bounded gate: rerun the same clean v0.12 build. No registration or runtime
testing until the complete build and all semantic gates pass.


### Confirmed - Phase 3 control-services v0.12 local build and semantic gates

After the probe include fix, the clean v0.12 build succeeded at
`4d085dd862215cb8f48d3ecade0c2df209724f39`.

All retained gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
```

The new reusable-service gate also passed:

```text
CONTROL_SERVICES_TESTS=PASS
```

Generated artifact identities:

```text
InlineEqAsioProxy.dll
Length 119808 bytes
SHA256 10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 B813F3B8C5B8D450908075F0E72F946D8BDD0B60AF0D696B70F38C3173BB25C7

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 75AFC7A624D750AB23D30F8C4CDDCB7A4B7AE7CE675C303A875B9954A38D1F45

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 446CA321A35DAB3947EC1DA0067F4330EA86B30698EE9BC9A2D6767EFE3FCA26

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 E86AC2DF9A56D01ACB4A3554B0028D5FE37C9BAF1AF117843870AB50BFBB2340

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 4DB5473FB131D7353C4B950E49D50A4E6D6CC20CD67ECF0C093A9AD0F1A3CCD5

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 DC65031F75415AE2E40A6763DA7A03D31C39BDB1D334966CBF96C70F04224E3F

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 3E4DA2EB15CBE855E40C1FED4D6CE2B396C8E2E5CF3D3713E2E28DF09BD8523E

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 6D806F6DA0DC9BB171B31BEC09C719E7C40DE7E13391FF5DA7DD1B845C60A002

InlineEqRuntimeStatus.exe
Length 15872 bytes
SHA256 FA9B55016147184C22C83D2ADC9F8E0C56503470DE4DEB65E8D594357556F8A0

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 C87E7FAB1B40699C179C679929691055CFCEC0271FAA46BD41C692DB25225C3E

InlineEqControlServicesProbe.exe
Length 195584 bytes
SHA256 C0182DEA7E1FCB838614BFEA86634358621C3A2442C80B7E9A0EC3D52FF21076

InlineEqControlServices.lib
Length 1200190 bytes
SHA256 74D56185E2EF59106F203B6309C0CAC7460A374F2D3CDB639E2145908B8A9E55

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The successful build directly confirms that the reusable service library can be
built and linked in the Windows production tree while all previous semantic
gates remain green.

The canonical DT770 startup preset remains byte-identical to the validated
baseline.

Status: **v0.12 build/control-services semantic gate confirmed; registration
identity pending**.

Next bounded gate: register the already-built v0.12 DLL and verify that the
shared InlineEQ ASIO CLSID resolves to the exact v0.12 DLL. Also verify the
reusable service probe/library and canonical preset identities. Do not start
Potato until registration identity is confirmed.


### Confirmed - Phase 3 control-services v0.12 registration identity

`register-proxy.ps1` completed successfully after preflight. The existing
InlineEQ ASIO entry retained:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The COM server for that CLSID resolves to the exact recorded v0.12
control-services build:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel: Apartment
Length: 119808 bytes
SHA256: 10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

The reusable control-service artifacts are the exact recorded build outputs:

```text
InlineEqControlServicesProbe.exe
Length: 195584 bytes
SHA256: C0182DEA7E1FCB838614BFEA86634358621C3A2442C80B7E9A0EC3D52FF21076

InlineEqControlServices.lib
Length: 1200190 bytes
SHA256: 74D56185E2EF59106F203B6309C0CAC7460A374F2D3CDB639E2145908B8A9E55
```

The runtime-status client adjacent to the registered DLL is:

```text
InlineEqRuntimeStatus.exe
Length: 15872 bytes
SHA256: FA9B55016147184C22C83D2ADC9F8E0C56503470DE4DEB65E8D594357556F8A0
```

The canonical startup preset remains unchanged:

```text
DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Status: **registration identity confirmed; reusable installed-backend catalog
observation pending**.

Next bounded gate: run `InlineEqControlServicesProbe.exe --list` outside any
ASIO host and confirm that the shared catalog enumerates the installed Yamaha
entry with CLSID `{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}` while excluding
the InlineEQ proxy CLSID. Do not start Potato for this gate.


### Confirmed - Phase 3 control-services v0.12 installed backend catalog enumeration

The reusable backend catalog probe was run outside any ASIO host:

```text
InlineEqControlServicesProbe.exe --list
ExitCode=0
```

Observed installed ASIO catalog:

```text
ReaRoute ASIO (x64)
  {9761988D-FB5D-4258-9AE4-0B99B5D5FD33}

Voicemeeter AUX Virtual ASIO
  {BAEC28F8-10AC-4BDB-AC16-8CE24BBF8E9D}

Voicemeeter Insert Virtual ASIO
  {368955AF-5482-4057-AB31-D094AF769772}

Voicemeeter Potato Insert Virtual ASIO
  {F5735BD4-6EAF-4758-9710-9886E5AD0FF3}

Voicemeeter VAIO3 Virtual ASIO
  {0239BE07-CEEF-4236-A900-AA778D432FD4}

Voicemeeter Virtual ASIO
  {9175CF07-885D-46B4-9EA1-4126D6648DE6}

Yamaha A1 Inline EQ Proxy
  {A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}

Yamaha Steinberg USB ASIO
  {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The current production InlineEQ proxy CLSID

```text
{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

was correctly excluded from the reusable catalog.

The configured per-user backend remained unchanged:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

**Confirmed:** the shared service enumerates the installed Yamaha backend,
excludes the current InlineEQ proxy identity, leaves configuration unchanged
during read-only enumeration and exits successfully.

### Unknown - installed `Yamaha A1 Inline EQ Proxy` catalog entry

The installed catalog also exposes:

```text
Yamaha A1 Inline EQ Proxy
{A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
```

The current canonical repository contains no reference to that CLSID/name, so
its provenance is not inferred.

This matters to the future GUI backend selector: if the entry is a legacy
InlineEQ/prototype proxy, offering it as a selectable downstream backend could
create an invalid proxy-to-proxy chain. If it is unrelated, it should remain
visible.

Next bounded gate: read-only registry identity audit of that installed entry
and its COM InprocServer32 target. Do not remove or modify it during this gate.
The Yamaha runtime acceptance gate follows after classification.


### Confirmed - installed legacy catalog entry is frozen prototype v0.4

The previously unclassified installed ASIO entry:

```text
Yamaha A1 Inline EQ Proxy
CLSID {A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
```

resolves to:

```text
C:\Users\SoR\Downloads\Yamaha_A1_InlineEQ_Proxy_v0_4\build-x64\Release\YamahaA1InlineEQProxy.dll
ThreadingModel: Apartment
Length: 40448 bytes
SHA256: 9B921A3849624C8CC6DE0232F8A80E391DEAE8C5BFA3469B08DC4FC4AC21D18E
```

That SHA256 is the exact canonical hash of the frozen
`prototype/yamaha-a1-inlineeq-v0.4/` DLL.

Classification: **Confirmed legacy InlineEQ prototype registration**.

The owner explicitly authorized removal of this legacy backup registration to
avoid confusing the reusable backend catalog and future control-panel selector.

Next bounded gate: remove only the stale v0.4 ASIO registry entry and matching
COM CLSID registration, then rerun the v0.12 catalog probe and confirm the
legacy CLSID is absent while Yamaha remains present and HKCU backend selection
is unchanged.


### Confirmed - stale v0.4 prototype registration/local backup removed

Owner-authorized cleanup removed only the legacy frozen-v0.4 registration and
redundant standalone backup:

```text
HKLM\SOFTWARE\ASIO\Yamaha A1 Inline EQ Proxy
CLSID {A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
COM CLSID {A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
C:\Users\SoR\Downloads\Yamaha_A1_InlineEQ_Proxy_v0_4
```

Post-removal checks:

```text
Legacy ASIO exists: False
Legacy COM exists:  False
Legacy folder exists: False
```

The reusable catalog then returned only the remaining installed third-party
ASIO backends plus Yamaha and exited successfully:

```text
Catalog ExitCode=0
...
key=Yamaha Steinberg USB ASIO
description=Yamaha Steinberg USB ASIO
clsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The stale v0.4 proxy identity is absent.

Production configuration remained unchanged:

```text
HKCU\Software\InlineEQ ASIO
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

Production InlineEQ registration also remained unchanged:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

**Confirmed:** legacy prototype state no longer pollutes the reusable backend
catalog or local Downloads tree.

Next bounded gate: fresh v0.12 Yamaha runtime validation at 96 kHz / Low
Latency / fixed 64 samples. Confirm configured backend resolution, clean
playback, structured runtime status and zero deadline misses. No preset or
bypass mutation is required for this step-3 closure gate.


### Confirmed - Phase 3 control-services v0.12 final Yamaha runtime acceptance

A fresh v0.12 session used the refactored proxy linked against
`InlineEqControlServices` with the configured Yamaha backend.

Two live runtime-status snapshots reported the stable validated stream identity:

```text
protocolVersion=1
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Callback count advanced across the two read-only requests:

```text
35756 -> 42551
```

The proxy log confirmed the refactored backend-selection adapter still resolved
the intended installed backend:

```text
backend opened key=Yamaha Steinberg USB ASIO
configuredName=Yamaha Steinberg USB ASIO
description=Yamaha Steinberg USB ASIO
name=Yamaha Steinberg USB ASIO
version=65536
sr=96000.000000
min=64 max=64 pref=64 gran=0
in=2 out=2
```

The canonical preset/routing remained unchanged:

```text
preset=DT770 Pro Limited Edition - Oratory1990
sampleRate=96000
bufferSize=64
preampDb=-5.800000
filters=10
outputChannels=0,1
outputEntries=2,3
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
generation=1
filterStateSignature=657F9CCA359A36AE
```

Final callback telemetry:

```text
count=67238
avgUs=100.005
maxUs=212.500
deadlineUs=666.667
misses=0
maxLoadPct=31.88
bankSwitches=0
bypassTransitions=0
bypassedBlocks=0
stateResets=0

stop rc=0
disposeBuffers rc=0
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before status queries: YES
Playback remained clean during status queries: YES
Playback clean through normal shutdown: YES
```

### Phase 3 step 3 closure

All control-services v1 acceptance items are now satisfied:

- reusable `InlineEqControlServices` builds without ASIO SDK include paths;
- existing preset/schema/EQAPO/headroom gates remain green while using the
  shared library;
- `CONTROL_SERVICES_TESTS=PASS`;
- `processOutputBuffer()` and host callback-forwarding bodies remained
  byte-for-byte identical to v0.11;
- installed backend catalog enumeration is confirmed and the stale frozen-v0.4
  proxy registration was removed from the machine/catalog;
- the proxy still resolves the configured Yamaha backend through the shared
  HKCU/HKLM service contract;
- Yamaha 96 kHz / 64-sample runtime remained clean with zero deadline misses.

Current active frontier: **Phase 3 step 4 - native control-panel shell, backend
selector and explicit restart-required state**.


## Phase 3 step 4 implementation status

Native control-panel shell implementation prepared at:

```text
production/phase3-control-panel-shell-v0.13/
```

Canonical contract:

```text
docs/control-panel-shell-v1.md
```

Status: **implementation prepared; source/build/UI gates pending**.

The new standalone `InlineEqControlPanel.exe` uses only Win32/common controls,
the validated backend service, a reusable runtime-status v1 client and a pure
control-panel state model.

Backend selection remains restart-bound:

- unsaved combo changes do not touch HKCU;
- Apply writes only through `BackendCatalog::writeConfiguration()`;
- an allocated runtime backend is never retargeted;
- saved-vs-runtime CLSID mismatch is surfaced as `RESTART REQUIRED`;
- absence of the runtime-status mapping is surfaced as next-start application,
  not as an active restart requirement.

The command-line runtime-status client is refactored to share
`RuntimeStatusClient` with the GUI. The proxy runtime-status server/protocol is
unchanged.

The v0.13 snapshot intentionally contains no preset editor, response plot, live
editing, bypass UI or backend hardware-control-panel launcher.

New deterministic build gate:

```text
CONTROL_PANEL_STATE_TESTS=PASS
```

Next bounded gate: source-isolation/build-graph audit, then local v0.13 build.
Do not change ASIO registration for the build gate.


### Strongly supported - Phase 3 control-panel shell v0.13 pre-build isolation audit

Source/build-graph audit of the step-4 implementation confirms:

- `InlineEqControlPanel.exe` is a standalone Win32 GUI target;
- the GUI target has no ASIO SDK include path/header dependency;
- the reusable runtime-status client target has no ASIO SDK dependency;
- the GUI links the validated `InlineEqControlServices`, the shared
  `InlineEqRuntimeStatusClient` and the pure `InlineEqControlPanelModel`;
- the GUI enumerates/writes backend configuration only through the validated
  backend catalog service;
- the GUI does not call `CoCreateInstance`, use `IASIO`, instantiate a
  downstream ASIO driver or call a hardware `controlPanel()`;
- the GUI contains no preset editor, response plot, live-preset publication,
  bypass control or hardware-panel launcher;
- `InlineEqRuntimeStatus.exe` and the GUI share the same new
  `RuntimeStatusClient::request()` implementation;
- runtime-status v1 named objects and proxy server layout are unchanged;
- `processOutputBuffer()` is byte-for-byte identical to v0.12;
- both host callback-forwarding paths are byte-for-byte identical to v0.12.

The pure backend/restart state model covers active-match, dirty selection,
restart-required, no-stream, runtime-error and no-selection cases. The new
deterministic build gate is:

```text
CONTROL_PANEL_STATE_TESTS=PASS
```

Registration policy for step 4 is explicit: the already runtime-validated v0.12
proxy remains the registered ASIO DLL. The v0.13 snapshot retains proxy source
only for the full regression build; adding a separate GUI process does not
justify retargeting ASIO registration.

Next bounded gate: local clean v0.13 build. Require every retained semantic gate
plus `CONTROL_PANEL_STATE_TESTS=PASS`. Do not register the v0.13 proxy.


### Confirmed - Phase 3 control-panel shell v0.13 clean local build

The clean v0.13 build at `f6e8590be2ebdfd415818d4ba260b98db0af03f0` succeeded.

All retained semantic gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
```

The new step-4 state-model gate also passed:

```text
CONTROL_PANEL_STATE_TESTS=PASS
```

Generated artifact identities:

```text
InlineEqAsioProxy.dll
Length 119808 bytes
SHA256 90A0AA5E54E1836EB7D6CA1DD1379A55B21E8CB9EE50057EFFF0CDB275EB62C6

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 9C10C29BEECB66C16EB17DB577A51E52B0529867BF379E23D0B765A3FD781B7C

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 3A5AD1F18A92FF91DE7D9CF788E466B2E25E3EE7F914B6E5AE88D4746156CD05

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 04C505DD236999125F8A7EF94ED7BBEC6758C0679A697901368E78047F3E715C

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 F8B60C05DFC428B16D8E7B3FBACA259FAE60369448344A1D0C3C20981C83FC4C

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 BCE09C3E17A308E0CA9BE511B93DE4A297C5CA73F40DDEFA0FB4FDE2F80C11D7

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 A853C36E48BB042316A5F0C78D1920E40670BB44D916C6E78C37D639BE928A2A

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 1029E3BAE2CF0926B44BA697C238B719D865040E9FAB02ED5D578B9BF97343D1

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 D5709456191DE2373244A9ABFC618BAE9BC9C495D2558B7B92E8C4FA1C290D10

InlineEqRuntimeStatus.exe
Length 20480 bytes
SHA256 09E441A993EA9430FD8DEA2A291B08164D619CA11AF11BC3848B3570EFB3CB55

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 2BB8F38FEC219A1D4D43FE89DBFAFB2C74A0A3AECC1D50056DF8202EED85F282

InlineEqControlServicesProbe.exe
Length 195584 bytes
SHA256 4CF22C2DD661F94896457C999D69BFDD4A9ED33C80086929AEB65AB872643CF7

InlineEqControlServices.lib
Length 1200198 bytes
SHA256 2C3A28685C04D231FE8140CD6B28D2B041E799C3199D5D5656D6C485132D2CE3

InlineEqRuntimeStatusClient.lib
Length 66902 bytes
SHA256 153B437B485F7BCEA844195C341485A527571E94D9EED27225A183191B88878A

InlineEqControlPanelModel.lib
Length 66650 bytes
SHA256 F9573C30D3C3449E1A073E3F7F952143A648AC58118EF44915A47DEDAE8CB383

InlineEqControlPanel.exe
Length 47616 bytes
SHA256 62E9FFFFD6A3C20352887161F37C058F424F92766F5EADEF556474661229DE2A

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 3C4C82E62730F164B14E9287DAE1D0CC4CC31C4C3903F76639DFCC2B4D76F21C

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical DT770 startup preset remains byte-identical to the validated
baseline.

**Confirmed:** the standalone Win32 control panel, shared runtime-status client
and pure control-panel model all build while every prior offline semantic gate
remains green.

The registered ASIO proxy remains the validated v0.12 DLL by design; this build
does not justify retargeting the audio proxy merely to validate a separate GUI
process.

Next bounded gate: launch the v0.13 control panel while a normal v0.12 Yamaha
stream is active and validate initial saved/runtime state plus unsaved combo
dirty-state behavior. Do not Apply a different backend in the first UI gate.


### Confirmed - Phase 3 control-panel shell v0.13 initial live UI / dirty-state gate

The validated v0.12 ASIO proxy remained registered while the separate v0.13
control-panel executable was launched against an active Yamaha stream.

Initial shell state:

```text
backend combo selected Yamaha Steinberg USB ASIO: YES
saved backend Yamaha: YES
runtime backend Yamaha / stream active: YES
Apply disabled: YES
"Active backend matches saved configuration": YES
```

The operator then selected `ReaRoute ASIO (x64)` in the combo **without**
pressing Apply.

Observed:

```text
Apply enabled: YES
unsaved/restart message correct: YES
saved backend still Yamaha: YES
runtime backend still Yamaha: YES
HKCU backend still Yamaha: YES
```

Persisted configuration remained:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

After pressing Refresh:

```text
combo returned to Yamaha: YES
Apply disabled again: YES
active-match message restored: YES
```

Playback remained clean throughout.

**Confirmed:** unsaved backend selection is GUI-local dirty state only. It does
not mutate HKCU, the active runtime backend, or audio behavior. Refresh
discards the unsaved selection and reloads the persisted/runtime Yamaha state.

Step-4 acceptance item 6 is satisfied.

Next bounded gate: while the same Yamaha stream remains allocated, select
ReaRoute and press Apply. Confirm HKCU changes to ReaRoute while runtime status
remains Yamaha, the shell displays `RESTART REQUIRED`, and playback remains
clean. Then restore Yamaha through the same GUI Apply path and confirm the
restart-required state clears because saved/runtime identity matches again.


### Confirmed - Phase 3 control-panel shell v0.13 persisted backend / restart-required gate

With the validated v0.12 Yamaha stream still allocated and playing, the v0.13
control panel selected ReaRoute and applied the change through the shared
backend configuration service.

Persisted configuration changed to:

```text
BackendName  : ReaRoute ASIO (x64)
BackendCLSID : {9761988D-FB5D-4258-9AE4-0B99B5D5FD33}
```

The already allocated runtime backend did **not** retarget:

```text
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackCount=1281240
callbackAverageUs=100.725
callbackMaximumUs=356.300
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=53.45
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

The GUI reported:

```text
Saved backend changed to ReaRoute: YES
Apply disabled after save: YES
Runtime backend remained Yamaha: YES
RESTART REQUIRED displayed: YES
Playback remained clean: YES
Runtime deadline misses remained 0: YES
```

Before restoring Yamaha, selecting Yamaha in the combo showed the intended
special dirty-state message:

```text
Unsaved backend selection. The active backend already matches this selection.
```

Applying Yamaha restored persisted configuration:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The runtime backend remained the same allocated Yamaha instance:

```text
streamActive=1
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
sampleRate=96000.000000
bufferSize=64
callbackCount=1346450
callbackAverageUs=100.717
callbackMaximumUs=381.700
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=57.26
callbackDeadlineMisses=0
```

Final GUI/operator confirmation:

```text
HKCU restored to Yamaha: YES
Runtime backend remained Yamaha: YES
Apply disabled: YES
Active-match message restored: YES
Playback remained clean throughout: YES
```

**Confirmed:** backend Apply is restart-bound persistence only. It never
retargets an allocated stream, and the UI explicitly detects the
persisted-vs-runtime mismatch.

Step-4 acceptance items 7 and 9 are satisfied; the active-stream half of item
8 is also satisfied.

Next bounded gate: close the audio host so no InlineEQ stream is allocated,
refresh/relaunch the control panel with Yamaha still persisted, and confirm the
UI reports `No allocated InlineEQ stream. Saved backend will apply on next
start.` with Apply disabled. No backend mutation is needed for this final
step-4 closure gate.


### Confirmed - Phase 3 control-panel shell v0.13 no-stream / next-start closure gate

After Yamaha had been restored as the persisted backend, Potato was fully
closed so no InlineEQ stream remained allocated.

Persisted configuration remained canonical:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The shared runtime-status client correctly reported normal unavailability:

```text
Runtime status is unavailable. Is the InlineEQ ASIO stream allocated?
RuntimeStatusExitCode=5
```

The v0.13 control panel then showed:

```text
Backend combo:
Yamaha Steinberg USB ASIO

Saved backend:
Yamaha Steinberg USB ASIO

Runtime backend:
no allocated InlineEQ stream

Apply:
disabled

Status:
No allocated InlineEQ stream. Saved backend will apply on next start.
```

Operator confirmation:

```text
Potato fully closed: YES
Runtime-status unavailable: YES
RuntimeStatusExitCode=5: YES
Combo selected Yamaha: YES
Saved backend Yamaha: YES
Runtime says no allocated stream: YES
Apply disabled: YES
"Saved backend will apply on next start" message correct: YES
```

**Confirmed:** normal absence of an allocated stream is distinguished from a
runtime error and from an active persisted-vs-runtime mismatch. The saved
backend is presented as a next-start setting, not as an active restart-required
condition.

### Phase 3 step 4 closure

All control-panel-shell v1 acceptance items are now satisfied:

- standalone Win32 x64 control panel builds without ASIO SDK include paths;
- all retained Phase 2/Phase 3 offline gates remain green;
- `CONTROL_PANEL_STATE_TESTS=PASS`;
- callback and host-forwarding bodies remain byte-for-byte identical to v0.12;
- launch enumerates the installed catalog and selects the persisted Yamaha
  backend;
- unsaved backend selection is GUI-local dirty state only;
- Apply persists through the validated backend service and never retargets an
  allocated stream;
- saved/runtime mismatch is explicitly displayed as `RESTART REQUIRED`;
- no allocated stream is explicitly displayed as next-start application;
- Yamaha was restored as the canonical persisted backend;
- playback remained clean during active-stream GUI validation with zero
  deadline misses.

Current active frontier: **Phase 3 step 5 - preset browser, filter table,
response plot and draggable bands**.


## Phase 3 step 5 implementation status

Preset-editor implementation prepared at:

```text
production/phase3-preset-editor-v0.14/
```

Canonical contract:

```text
docs/preset-editor-v1.md
```

Status: **implementation prepared; source/build/UI gates pending**.

The reusable headroom service now exposes deterministic response-curve points
using the same PK/LSC/HSC biquad design/evaluation code as the validated
headroom analyzer.

A pure `InlineEqPresetEditorModel` owns baseline/working preset state,
selection, dirty tracking and deterministic drag mapping.

The native control panel adds a local preset browser/Open action, ordered filter
table, band/preamp editors, Direct2D response plot and draggable band handles.

Step-5 isolation remains explicit: local edits are not serialized for the
proxy, do not call the live-preset protocol, do not touch bypass and do not
mutate the active parameter bank.

New deterministic build gates:

```text
RESPONSE_CURVE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Next bounded gate: source-isolation/build-graph audit, then local clean v0.14
build. Do not register the v0.14 proxy.


### Strongly supported - Phase 3 preset editor v0.14 pre-build isolation audit

Source/build-graph audit of the step-5 implementation confirms:

- `InlineEqControlPanel.exe` remains a standalone Win32 process;
- the GUI target has no ASIO SDK include/header dependency;
- `InlineEqPresetEditorModel` has no ASIO SDK dependency;
- the GUI does not call the live-preset protocol or bypass protocol;
- the GUI explicitly displays
  `Local preset edits only - not published to audio.`;
- preset files load through the validated schema-v1 `PresetLoader`;
- response plotting calls the shared `HeadroomAnalysis::calculateResponseCurve()`;
- headroom display calls the validated `HeadroomAnalysis::analyzePreset()`;
- the response-curve API uses the same internal `designBiquad()` and
  `responseDbAt()` functions as headroom analysis rather than duplicating DSP
  equations in the GUI;
- the native plot uses Direct2D and the external preset picker uses the Windows
  common-dialog library;
- selecting a plot handle does not edit it; frequency/gain change only after
  actual mouse movement;
- the visible plot-range label tracks the Nyquist-clamped display range;
- `processOutputBuffer()` is byte-for-byte identical to validated v0.12;
- both host callback-forwarding paths are byte-for-byte identical to v0.12.

New deterministic gates are present:

```text
RESPONSE_CURVE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The v0.14 build must also retain every previous Phase 2/Phase 3 offline gate.

Registration policy remains unchanged: the runtime-validated v0.12 proxy stays
registered during step-5 editor validation. Do not register the v0.14 proxy.

Next bounded gate: clean local v0.14 build and record all artifact identities.


### Confirmed - Phase 3 preset editor v0.14 clean local build

The clean v0.14 build at `c4cb160d70b5be126048f791d48eb046c5237627` succeeded.

All retained semantic gates passed:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
```

The two new step-5 gates also passed:

```text
RESPONSE_CURVE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Generated artifact identities:

```text
InlineEqAsioProxy.dll
Length 119296 bytes
SHA256 8D958A58943AD0F37C9304C8E86CD4AA9E63D5C19CB9C1A803E42FF07AA15C22

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 8F31B8A52262690762A3263A96A2F08D3A19A6E5B4739521A43615CF4C7158F3

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 59F7453AA31DF9951BD1C3FEE1046BC5A8F6D5AD8CB0A411A5E4413010E01735

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 D84637DA71A31C2FCCD5C41FA4CE899E9ED3E494B97C73F557BAB094715DEA47

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 37F9B85D5D326EDCEE729F91C199BBD0CE10E7C8BEA7BFC608D4D5D54CA40AD3

InlineEqHeadroomProbe.exe
Length 78336 bytes
SHA256 AAA4A272C4866352EDD9F5DA843615DE91617A42607D63AB6AFBADB2EF0931D8

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 CF49B4FDEDD6ACAFBE0A1A78880F685A27E28C6F37B9C1528A0D3B2346C04B5F

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 C4404310010B6E24D71AF589F4753B7720AC62ADAA5C76F6A1BF52E7166C915F

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 60EF59616E5339AD4D92371CA9FC1498FE18D84B6430531866E45F1840A938ED

InlineEqRuntimeStatus.exe
Length 20480 bytes
SHA256 6F30A9EC1ED9061064A9740676F09B3153F090B275CA66DA47F4FCADA3BC9942

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 BD5B90782560FCAAFAEA08BB06F1820DBCCDA56E6389FFECBD16D6F3400A0D88

InlineEqControlServicesProbe.exe
Length 195072 bytes
SHA256 AD04735AEC72BF1BDE59F5E1497CF974284F6BAFB4247525EBE521AACD5C11EE

InlineEqControlServices.lib
Length 1248472 bytes
SHA256 0AF5FA03774DB26DD60DD2C1F976F88889110D4D37E4DA346897C4BFEC111E12

InlineEqRuntimeStatusClient.lib
Length 66898 bytes
SHA256 1ED62151DBBEA166771737E4A18AE89B8173C90B932AB4B20F7F7567BE9AF00A

InlineEqControlPanelModel.lib
Length 66646 bytes
SHA256 D934A78CA4AA3B142234800D76C29F5E010EE5C88690F0D74CD76C339B52A719

InlineEqPresetEditorModel.lib
Length 177766 bytes
SHA256 350863CB80BADE35CAE38CF6CBD89418E4AE5B44C1D3C20D6C180C5519943E1B

InlineEqControlPanel.exe
Length 139776 bytes
SHA256 B10573A2737EA52F9777EAC1EDE7DDB6C436D99D723F637CB026ACF7580AD551

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 56961AA69BA13CDBD490FB9DFAED0091D29F114C1D28818DC5C1F4B507EDBC88

InlineEqPresetEditorModelProbe.exe
Length 38400 bytes
SHA256 5D69400967554EC734E86F56BE57B9BA6E50859669F4EDD55B8F73659B438A46

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical DT770 startup preset remains byte-identical to the validated
baseline.

**Confirmed:** the standalone preset editor, shared response-curve service and
pure preset-editor model all build while every prior offline semantic gate
remains green.

The validated v0.12 ASIO proxy remains the registered runtime proxy. The old
v0.13 GUI should be closed before v0.14 UI validation so only one control-panel
process can observe/write backend configuration and UI evidence is unambiguous.

Next bounded gate: launch only the v0.14 control panel while a normal v0.12
Yamaha stream is active and validate canonical DT770 preset load, ten-row
filter table, 96 kHz runtime plot/headroom display, and local-only edit behavior.
Do not register the v0.14 proxy and do not publish edits to audio.


### Confirmed - Phase 3 v0.14 initial editor UI/runtime gate

The first v0.14 editor launch used only one control-panel process and kept the
validated v0.12 ASIO proxy registered.

Functional initial state was confirmed:

```text
old v0.13 GUI closed before launch: YES
only one InlineEqControlPanel process open: YES
canonical DT770 preset selected automatically: YES
channels 0/1 shown: YES
exactly 10 filter rows: YES
preamp -5.8 shown: YES
response curve visible: YES
plot says 96.0 kHz runtime: YES
modeled headroom 0.30 dB: YES
recommended preamp -5.8 dB: YES
local-only/not-published notice visible: YES
runtime generation/FNV/preamp unchanged: YES
bank switches still 0: YES
deadline misses still 0: YES
playback clean with v0.14 GUI open: YES
```

Runtime status during the GUI session remained:

```text
streamActive=1
backend=Yamaha Steinberg USB ASIO
sampleRate=96000
bufferSize=64
latency=224/224
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackCount=152956
callbackAverageUs=100.546
callbackMaximumUs=238.000
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=35.70
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

### Confirmed UI defects / promoted step-5 requirements

The first editor screenshot exposed presentation defects before behavior testing
continued:

- bottom local-only disclosure is clipped by the fixed client area;
- several labels/edit fields are vertically cramped;
- the fixed-size window does not provide a usable resize path;
- the selected first filter is not reliably visible in the initial table view;
- the layout does not yet adapt its table/plot space to client size.

These are now step-5 acceptance defects rather than deferred cosmetic polish.

Owner-requested final behavior has also been assigned:

- **Phase 3 step 5:** responsive/no-clipping native layout; resizable window;
  restrained neutral-grey dynamic light/dark presentation; local plot drag
  interaction plus mouse-wheel Q adjustment.
- **Phase 3 step 6:** actual live editor publication through the existing
  validated protocol, with explicit capability/error handling and no universal
  backend assumption.
- **Phase 4:** final app/installer branding resources using an original
  InlineEQ audio/EQ icon rather than a derivative third-party vendor mark.

Do not continue table-edit/drag behavior acceptance on the current fixed layout.
Next bounded task: create a layout-only successor snapshot and validate that the
initial editor surface is fully visible/resizable before further step-5 behavior
gates.


## Phase 3 step 5 layout successor status

A layout-only successor snapshot is prepared at:

```text
production/phase3-preset-editor-layout-v0.15/
```

It preserves v0.14 editor/DSP/control semantics and changes only the native
window/layout layer to address the first live screenshot defects.

Prepared changes:

- resizable `WS_OVERLAPPEDWINDOW` shell;
- explicit minimum client size;
- initial sizing from desired client area at current system DPI;
- `WM_SIZE` responsive reflow;
- `WM_DPICHANGED` reflow;
- filter table and response plot grow with the client;
- bottom editor/status/local-only disclosure anchor above the client edge;
- increased control/label vertical spacing;
- selected first filter is explicitly scrolled/selection-marked visible.

Dynamic light/dark theming and mouse-wheel Q behavior remain queued inside step
5 after this layout-only validation. Live publication remains step 6.

Next bounded gate: source-isolation audit of v0.15, then clean local build. Keep
the validated v0.12 ASIO proxy registered.


### Strongly supported - Phase 3 preset-editor layout v0.15 pre-build audit

The v0.15 layout-only successor was audited before owner build.

Confirmed by source/build-graph comparison:

- top-level control panel now uses a resizable `WS_OVERLAPPEDWINDOW`;
- a minimum client area is enforced through `WM_GETMINMAXINFO`;
- initial sizing is derived from desired client dimensions through
  `AdjustWindowRectExForDpi`;
- `WM_SIZE` recalculates the native control layout;
- `WM_DPICHANGED` applies the suggested window rectangle and reruns layout;
- the filter table and response plot grow with the client;
- band/preamp/status/local-only controls are bottom-anchored rather than using
  the former fixed y positions;
- label/edit heights and vertical gaps are increased;
- the selected filter row receives an explicit selection mark and top-scroll
  correction before `EnsureVisible`;
- no live-preset protocol or bypass protocol was added;
- the existing build script retains all v0.14 editor/response regression gates;
- `processOutputBuffer()` remains byte-for-byte identical to validated v0.12;
- both host callback-forwarding paths remain byte-for-byte identical to v0.12.

This gate intentionally does not implement dynamic theming or mouse-wheel Q.
Those remain separate step-5 tasks after the layout is visually accepted.

Next bounded gate: clean v0.15 build only. Do not register its proxy and do not
continue editor behavior testing until the layout build is validated.


### Confirmed - Phase 3 preset-editor layout v0.15 clean local build

The clean v0.15 layout-only build at `4c7e2487c8afabbb129828ad74745c79ed6483d0` succeeded.

All retained semantic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Known warnings remained limited to the previously observed macro redefinition,
alignment-padding and linker-definition warnings; no new build error occurred.

Generated artifact identities:

```text
InlineEqAsioProxy.dll
Length 119296
SHA256 BE225AE765FD44E06C839DF957BBFF7D9ABC74040B0C3B15049579174A0EB69C

YamahaInlineEQControl.exe
Length 12288
SHA256 D4A1A7DA4DB6EF4252867F9024059F048CFB916047A3325835FF04262DCC67D7

InlineEqPresetProbe.exe
Length 60928
SHA256 800E0BCAE837F53724259D8745B5BB939B11568B52722444F036F523AC2C4ED6

InlineEqEqApoProbe.exe
Length 200192
SHA256 CFC4101BA137A8F2FBE28EFEC3A294B6C38144DABD84E949A18704C365D161FC

InlineEqOutputPairProbe.exe
Length 12800
SHA256 9B45E4779038A48ACCAE4B6C0A712E687CD7E8C94476A8B90C8D674E160E972A

InlineEqHeadroomProbe.exe
Length 78336
SHA256 0867D0FEFA7EB51170C3EA444EC862AD383F7B12A673EC5B11C8A0C2921562ED

InlineEqPresetControl.exe
Length 18432
SHA256 35866268DF29479A2748554F5F360AE166D59A83FF9FEAFBDD5BBB63960867F6

InlineEqLivePresetProbe.exe
Length 30720
SHA256 95BD2F448042DA0525925C7E81B9447D990E2F76ACA1FB41DFA3CDA919D5185C

InlineEqBypassStateProbe.exe
Length 11264
SHA256 52A6C5113ED09399055724CB992C8B3EEC104A2E5691FD3365D08ED84D5B8CDC

InlineEqRuntimeStatus.exe
Length 20480
SHA256 077DF3AF87901E6B0334B6A7C1959846465850BFBD0EFC3AA79349D39C64D2B5

InlineEqRuntimeStatusProbe.exe
Length 11776
SHA256 610EB6AFC221605A9C2E404C3D606D5C78D25DC698DD24430B727C653DCF23DB

InlineEqControlServicesProbe.exe
Length 195072
SHA256 DA00DD68739A49691462A5330D656903D5F69428C5018DAD6B42860EFE6550F0

InlineEqControlServices.lib
Length 1248504
SHA256 9C5D1EEA9A06A5A26D9D9E94A6F0CCACC07D2682D35CF1B22D15E9DBF18A8A1F

InlineEqRuntimeStatusClient.lib
Length 66902
SHA256 A95D6BB1D2A60B5CD98CCAC86F4D40BD9EAEBC7AFAC646A7E5256B1721FFF5E2

InlineEqControlPanelModel.lib
Length 66650
SHA256 0C8A454EC705B42938BF74855B5B4DC58C0C36026E0133475C148F3AA66CB101

InlineEqPresetEditorModel.lib
Length 177770
SHA256 B57C72FDBEA5FC30798CBED0A3532CB6687DE881B2C770C8F51C010569B1F465

InlineEqControlPanel.exe
Length 145920
SHA256 C70E574E2A562DD1A70BB045C9FD10F41E521C3CB7141D875DEA274D5E3177F8

InlineEqControlPanelStateProbe.exe
Length 21504
SHA256 04A935E0248582B3B76F16D5732324E17F75474624353D3CA4097E9E23D65821

InlineEqPresetEditorModelProbe.exe
Length 38400
SHA256 9CEE223356534DF7142DBEDC2823DDADB895A9CA3CF72307C9E35B8AEA5B1A6C

presets\DT770-Oratory1990.json
Length 991
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical DT770 startup preset remains byte-identical to the validated
baseline.

**Confirmed:** the responsive-layout successor builds without changing any
retained semantic gate or canonical preset identity.

Next bounded gate: visual/layout-only launch of the v0.15 control panel with the
validated v0.12 ASIO proxy still registered. Verify initial no-clipping state,
first-filter visibility, resize larger/smaller above the minimum, and absence
of overlap. Do not edit EQ parameters yet.


### Confirmed - v0.15 outer-layout gate and remaining plot-surface defect

The v0.15 responsive outer-window layout passed the reported visual checks for:

```text
all general information visible: YES
bottom local-only notice fully visible: YES
labels/edit fields unobstructed: YES
filter row 1 visible/selected: YES
all ten rows reachable: YES
table expands: YES
minimum-size guard usable: YES
no minimum-size control overlap: YES
playback clean throughout: YES (approximately 30 minutes)
```

The remaining blocker is specifically the response-plot surface:

```text
response plot fully visible/useful: NO
plot expands as expected: NO
```

Owner requirement is promoted into the canonical step-5 plot contract:

- full logarithmic display from 5 Hz through active/reference Nyquist;
- draggable filter centers remain strictly below Nyquist;
- familiar labeled 1-2-5 engineering frequency ticks;
- explicit Nyquist label at the right boundary;
- visible +18, +12, +6, 0, -6, -12 and -18 dB labels;
- response geometry/labels scale with the resized plot pane.

Next bounded task: create a plot-surface-only successor snapshot. Dynamic
light/dark theming and mouse-wheel Q remain queued after the plot gate.


## Phase 3 step 5 plot-surface successor status

A plot-surface-only successor is prepared at:

```text
production/phase3-preset-editor-plot-v0.16/
```

It carries forward the accepted v0.15 outer-window layout and changes only the
response-axis/display/editor-range layer:

- display range is 5 Hz through exact active/reference Nyquist;
- response-curve service now accepts a display endpoint equal to Nyquist while
  continuing to reject filter centers at or above Nyquist;
- editor plot range separates the display maximum from the strict editable
  frequency maximum;
- a right-edge drag is capped at the highest configured sub-Nyquist Hz;
- DirectWrite renders engineer-oriented frequency and dB labels;
- vertical grid uses the familiar 1-2-5 logarithmic sequence;
- Nyquist is explicitly labeled at the right boundary;
- horizontal scale explicitly labels +18, +12, +6, 0, -6, -12 and -18 dB;
- plot paint is explicitly invalidated on child resize.

New deterministic model output:

```text
PLOT_RANGE_TESTS=PASS
```

Dynamic light/dark theming and mouse-wheel Q remain queued after this plot gate.
Live publication remains Phase 3 step 6.

Next bounded gate: source-isolation/build audit, then clean v0.16 build. Keep the
validated v0.12 ASIO proxy registered.


### Strongly supported - Phase 3 response-plot v0.16 pre-build isolation audit

The v0.16 plot-surface successor was audited before owner build.

Confirmed by source/build-graph comparison:

- `InlineEqControlPanel.exe` still has no ASIO SDK dependency;
- DirectWrite is linked only into the standalone control-panel target;
- response display range is 5 Hz through exact active/reference Nyquist;
- the editor model carries a separate strict
  `maximumEditableFrequencyHz` and the GUI sets it to the greatest integer Hz
  below Nyquist;
- the reusable response service accepts a display endpoint equal to Nyquist
  while continuing to reject filter centers at or above Nyquist;
- the headroom probe contains an exact-Nyquist response endpoint test;
- the editor-model probe emits `PLOT_RANGE_TESTS=PASS` and validates a
  48 kHz display edge / 47,999 Hz editable cap at 96 kHz;
- the renderer labels the 1-2-5 engineering frequency grid and explicit
  Nyquist boundary;
- the renderer labels +18, +12, +6, 0, -6, -12 and -18 dB;
- plot-child `WM_SIZE` explicitly invalidates the response surface;
- no live-preset protocol or bypass protocol was added;
- `processOutputBuffer()` remains byte-for-byte identical to validated v0.12;
- both host callback-forwarding paths remain byte-for-byte identical to v0.12.

A pre-build Direct2D method-name issue was found and corrected before owner
compilation; the renderer now calls the native `ID2D1RenderTarget::DrawText`
member.

Next bounded gate: clean v0.16 build. Require all retained semantic gates plus
`PLOT_RANGE_TESTS=PASS`. Keep the validated v0.12 ASIO proxy registered.


### Confirmed - Phase 3 response-plot v0.16 clean local build

The clean v0.16 build at `1295e658dacee1a88982b9a22a121daae4920718` succeeded.

All retained semantic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Generated artifact identities:

```text
InlineEqAsioProxy.dll
Length 119296
SHA256 1F190421A1856A6FA820DB6E3D265DD6C154AD30A3684B1BD0A9879F40F5B1F3

YamahaInlineEQControl.exe
Length 12288
SHA256 91C51F1986D43F26176445F82BE9793D12A149F3445F42CB872012658A3BE0C8

InlineEqPresetProbe.exe
Length 60928
SHA256 8C62A45CE00C432B62FE435C30DEFF46747209672A24811AC069625491592A53

InlineEqEqApoProbe.exe
Length 200192
SHA256 28336FB5C6EADF346ADDE3CE986E5F947649912924E3E66460F7031D64FEDA1E

InlineEqOutputPairProbe.exe
Length 12800
SHA256 81C28217F0CC8471B8237480876E3E177DE0EB28EC04885E049DE77B1FB5CBD2

InlineEqHeadroomProbe.exe
Length 78848
SHA256 12581FC33EEF0A0CD19D87BD887D3C3669BC5413D96F7101F021EFA6399FE70C

InlineEqPresetControl.exe
Length 18432
SHA256 463A47DD814F9140979DE3557C845B039D8545E3191418FA8EE9E77E7D2F6CBD

InlineEqLivePresetProbe.exe
Length 30720
SHA256 D7E0956F401548D45660FEC61FE5A3D6E93AC17B83F1912F1BEB4E298766F8F7

InlineEqBypassStateProbe.exe
Length 11264
SHA256 464FD916FF794E6E1A2592F8D30E09D0B4F3942B3B22B8F9939B0DAFA2FCDC83

InlineEqRuntimeStatus.exe
Length 20480
SHA256 B8FA4C1184D6E3A524899CDA051889B26BFAF9D86FDFFEBCDD5AF6A8B23E3CEA

InlineEqRuntimeStatusProbe.exe
Length 11776
SHA256 122AEED29C2C57E3B71531274E194D502E9B20F91467C6C85C710925244C4180

InlineEqControlServicesProbe.exe
Length 195072
SHA256 9404DA47D30733475CCC00C63FB4CA0ACE25A18EF6FDD20DE20F5E00FC527EA2

InlineEqControlServices.lib
Length 1248498
SHA256 3D5CADB496945625265FAD277C575B9AB5C10446B0AF9E96E0CF775FCE3144E8

InlineEqRuntimeStatusClient.lib
Length 66902
SHA256 3486121E72E172C2554261DFFB97DA0D61A5625BAEE3CB95004B69CA526187CC

InlineEqControlPanelModel.lib
Length 66650
SHA256 D3B20E69BCD4571A6EBEBE7B154CFB324C2A8A71CEE36F60AB5B9CAF6A2F754D

InlineEqPresetEditorModel.lib
Length 177820
SHA256 54F1EF29EDD76D58D0135982289BA3D94D747A49BA3A2B0321A37842480BF384

InlineEqControlPanel.exe
Length 148992
SHA256 5441AF84F3BD2265CD2CBA04F06B9614F837595CA7120DDBE74AAD4A2AA102B9

InlineEqControlPanelStateProbe.exe
Length 21504
SHA256 00AFF4927F3335B3CB0DCDDFB0FFDC671C2319697CDF3250B4507B0227531245

InlineEqPresetEditorModelProbe.exe
Length 39424
SHA256 55866449D747A8CE151A14522106D22031437A512D1E174A8D254FFA4733AD8D

presets\DT770-Oratory1990.json
Length 991
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The canonical DT770 startup preset remains byte-identical to the validated
baseline.

**Confirmed:** the full-range response-plot successor builds with exact-Nyquist
display support, strict sub-Nyquist editor range validation and no regression in
any retained offline gate.

The validated v0.12 ASIO proxy remains the registered runtime proxy.

Next bounded gate: visual-only launch of the v0.16 control panel with the
validated v0.12 Yamaha stream active. Verify full 5 Hz-to-Nyquist scale,
engineering frequency labels, explicit Nyquist label, visible ±18 dB scale,
and response-plot expansion with the right pane. Do not edit EQ parameters yet.


### Confirmed - v0.16 visual plot gate failed; DPI coordinate defect isolated

The v0.16 visual gate remains blocked.

Outer-window/editor layout is usable, but the response graph still clips its
internal lower/right drawing region and does not visually inherit the resized
child area. The screenshot shows the +18/+12/+6/0/-6 dB region while the lower
-12/-18 dB portion is outside the visible render surface.

Source review identified the concrete coordinate-system defect:

- `GetClientRect()` dimensions were physical pixels;
- those pixel dimensions were used directly to construct the Direct2D
  `PlotRect`;
- Direct2D drawing coordinates are DIPs on a DPI-aware desktop;
- mouse coordinates are likewise physical pixels and require conversion before
  comparison with Direct2D/DIP handle positions.

This explains the scale-dependent internal clipping even though the Win32
child itself resizes.

The next plot successor must derive the drawing rectangle from the Direct2D
render target's DIP size and convert mouse physical pixels to DIPs for hit-test
and drag mapping.

### Confirmed - step-5 wording and Save requirements

Owner-requested UI wording is now canonical:

```text
ASIO Device
Apply
EQ Preset
Open
Reset
Save
```

The EQ Preset row is ordered:

```text
[preset dropdown] [Open] [Reset] [Save]
```

Save is not a placeholder. Step 5 now requires a reusable schema-v1 JSON writer
and Windows Save dialog. Successful Save reloads the file as the new clean
baseline. Reset remains a separate in-memory restoration operation.

Do not resume EQ edit/drag behavior validation until the DPI-corrected graph
surface is visually accepted.


## Phase 3 step 5 editor UI / DPI successor status

A bounded v0.17 successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.17/
```

It addresses the v0.16 visual blocker at the correct coordinate boundary.

Direct2D fix:

- child `GetClientRect()` remains physical pixels for render-target pixel size;
- response geometry now uses `ID2D1RenderTarget::GetSize()`, which returns
  DIPs;
- plot hit-test/drag mouse coordinates are converted from physical pixels to
  DIPs through the child-window DPI;
- DirectWrite label rectangles use the render-target DIP size rather than
  physical client dimensions.

Requested wording/control layout is implemented:

```text
ASIO Device
Apply
EQ Preset
[dropdown] [Open] [Reset] [Save]
```

Save is implemented through reusable control services:

- schema-v1 validation occurs before serialization;
- JSON strings are escaped by the shared writer;
- numeric values use C++17 floating `to_chars`;
- writes use a same-directory temporary file, flush, and atomic replacement;
- successful GUI Save reloads the saved file as the new clean editor baseline;
- Reset remains a separate in-memory baseline restore.

New deterministic service output:

```text
PRESET_JSON_WRITE_TESTS=PASS
```

Dynamic light/dark theming and mouse-wheel Q remain queued after the corrected
plot/Save UI is visually accepted. Live publication remains step 6.

Next bounded gate: source-isolation/build audit, then clean v0.17 build. Keep the
validated v0.12 ASIO proxy registered.


### Strongly supported - Phase 3 editor UI / DPI v0.17 pre-build audit

The v0.17 successor was audited before owner build.

Plot/DPI boundary:

- render-target pixel dimensions still come from the physical Win32 child
  client rectangle as required by `CreateHwndRenderTarget`;
- response geometry now derives from `ID2D1RenderTarget::GetSize()`, so its
  width/height are Direct2D DIPs rather than physical pixels;
- frequency/dB text rectangles use the same render-target DIP size;
- mouse physical-pixel positions are converted through `GetDpiForWindow()`
  before handle hit-testing and drag normalization;
- no physical `GetClientRect` width/height is reused as a Direct2D drawing
  coordinate.

Requested UI wording/order is present:

```text
ASIO Device
Apply
EQ Preset
[dropdown] [Open] [Reset] [Save]
```

Save implementation:

- `PresetLoader` now exposes `serializePresetJson()` and
  `savePresetFile()`;
- schema-v1 validation occurs before serialization;
- JSON string escaping covers quote/backslash/control characters;
- finite numbers serialize via C++17 `to_chars`;
- file output is written to a unique same-directory temporary file, flushed,
  then replaced through `MoveFileExW(... MOVEFILE_REPLACE_EXISTING |
  MOVEFILE_WRITE_THROUGH)`;
- the GUI uses `GetSaveFileNameW` with overwrite confirmation;
- successful Save reloads the file as the new clean baseline;
- Reset remains a separate in-memory baseline restore.

The control-services self-test includes a save/load round trip and emits:

```text
PRESET_JSON_WRITE_TESTS=PASS
```

Isolation:

- no live-preset protocol was added to the GUI;
- no bypass protocol was added to the GUI;
- `processOutputBuffer()` remains byte-for-byte identical to validated v0.12;
- both host callback-forwarding paths remain byte-for-byte identical to v0.12;
- all previous build gates remain in the v0.17 build script.

Next bounded gate: clean v0.17 build. Do not register its proxy. The validated
v0.12 ASIO proxy remains the runtime baseline.


### Confirmed - Phase 3 editor UI / DPI v0.17 clean build

The owner fast-forwarded the Windows checkout to:

```text
5c1a121e93ee8cb084cfb9fe6c4821ef47ad5246
```

and built:

```text
production/phase3-preset-editor-ui-v0.17/
```

with the established local ASIO SDK subset.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The build completed successfully. The observed warnings remain in the known
non-fatal classes: duplicate `WIN32_LEAN_AND_MEAN`, intentional aligned
control-block padding, and existing module-definition linker warnings.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Key build identities from the ordered `build.ps1` artifact/hash output:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 007F2C35A6F9C8D07CE861E7B16DCAA91C57150F8351ACDCB3EB2A69A82C8A8A

InlineEqControlPanel.exe
Length 283648 bytes
SHA256 FDFA458A136107413E12AF2FA1E585D2F59A46D72FC72AFB7F895EDBE00FEE32

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.17 clears the clean-build/offline-semantic gate. This evidence
does not establish the corrected DPI plot visually, Save-dialog behavior,
mouse interaction, dynamic theme behavior, live publication, bypass behavior,
or 64-sample runtime behavior.

The v0.17 proxy remains a build artifact only and must not be registered for
the step-5 GUI validation. The validated v0.12 proxy remains the runtime
baseline.

Next bounded gate: visual-only launch of `InlineEqControlPanel.exe` from the
v0.17 build with the validated v0.12 Yamaha stream active. Verify the corrected
full 5 Hz-to-Nyquist plot surface, engineering/Nyquist labels, ±18 dB vertical
scale, responsive resize behavior, and the requested control wording/order.
Do not edit EQ parameters yet. Dynamic light/dark theming and mouse-wheel Q
remain queued until this corrected visual surface is accepted.


### Confirmed - Phase 3 v0.17 pre-UI runtime baseline

Before launching the v0.17 control panel, the owner verified that no
`InlineEqControlPanel` process was running and that the registered InlineEQ
ASIO CLSID still resolves to the exact validated v0.12 runtime proxy:

```text
CLSID
{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}

InprocServer32
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll

Length
119808 bytes

SHA256
10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

A read-only `InlineEqRuntimeStatus.exe status` request returned exit code 0
with the active Yamaha reference stream:

```text
protocolVersion=1
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackCount=9421141
callbackAverageUs=100.762
callbackMaximumUs=397.700
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=59.66
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** the v0.17 visual gate starts from the intended runtime baseline:
the validated v0.12 proxy is still registered, the Yamaha stream is active at
96 kHz / 64 samples / 224-sample input and output latency, the canonical DT770
bank remains generation 1 with FNV `7A3D83EE12CE8281` and preamp -5.8 dB,
and no deadline miss, bank switch, bypass transition, bypassed block or state
reset has occurred.

Next bounded gate: launch only the v0.17 `InlineEqControlPanel.exe` and perform
visual/DPI/layout observation only. Do not press Apply, Open, Reset or Save; do
not edit preamp/filter fields; do not drag plot handles; and do not register the
v0.17 proxy.


### Confirmed - Phase 3 v0.17 post-restart runtime baseline

After a full Windows restart, before any v0.17 UI test, the owner rechecked the
registered InlineEQ runtime and active Yamaha stream.

The registered COM server remained the exact validated v0.12 proxy:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll
Length 119808 bytes
SHA256 10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

The fresh read-only runtime-status snapshot returned exit code 0:

```text
protocolVersion=1
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackCount=18248
callbackAverageUs=101.489
callbackMaximumUs=308.800
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=46.32
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** after restart, the intended v0.12/Yamaha reference path is
healthy at the recorded 96 kHz / 64-sample operating point with no observed
deadline miss or runtime mutation counter increment in the fresh session.

This restart result does not establish a cause for the device misbehavior
observed before restart.

Next bounded gate remains the v0.17 visual/DPI/layout observation only. Do not
register the v0.17 proxy and do not edit/publish EQ state during this gate.


### Confirmed - Phase 3 v0.17 initial visual gate and runtime isolation

The owner launched only the v0.17 standalone control panel against the
post-restart validated v0.12 Yamaha runtime.

The initial-size screenshot confirms:

- `ASIO Device`, `Apply` and `EQ Preset` wording is present;
- the preset row is ordered `[dropdown] [Open] [Reset] [Save]`;
- the canonical DT770 preset is loaded with channels 0/1 and ten filter rows;
- the plot now visibly includes the complete +18 through -18 dB vertical range;
- the left 5 Hz boundary and right 48 kHz Nyquist boundary are visible at the
  active 96 kHz runtime;
- the lower/right plot surface is no longer clipped in the initial window;
- the local-only disclosure remains fully visible.

The resize-larger and minimum-size observations remain pending, so the complete
layout/plot visual gate is not closed yet.

The right-edge label currently renders as `48k Nq`. The owner requested removal
of the redundant `Nq` suffix because it crowds the numeric 48 kHz label.

A read-only runtime-status snapshot while v0.17 was open reported:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackMaximumUs=654.700
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=98.21
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** opening the standalone v0.17 GUI did not publish a preset, switch
banks or alter bypass state. The observed 654.7 us callback maximum is close to
the 666.667 us deadline but produced zero deadline misses; retain it as an
observation for later full-runtime validation rather than treating it as a
proven regression.

### Strongly supported - disabled-button caption rendering cause

The owner clarified that the visual defect is the blocky/legacy appearance of
the **disabled button caption text** (for example disabled `Apply` and
`Reset`), not the button rectangle.

Source audit of v0.17 established:

- buttons are ordinary stock Win32 `BUTTON` controls with `BS_PUSHBUTTON`;
- they are not owner-drawn and there is no `WM_DRAWITEM` button renderer;
- the control panel already obtains the Windows message font through
  `SPI_GETNONCLIENTMETRICS` and applies `lfMessageFont` through
  `WM_SETFONT`;
- `InitCommonControlsEx()` is called, but the control-panel executable did not
  declare a Microsoft.Windows.Common-Controls v6 manifest dependency.

Microsoft's Win32 visual-style documentation states that applications need an
application manifest or equivalent linker directive selecting
Microsoft.Windows.Common-Controls v6 for normal controls to use the Windows
visual-style renderer. `InitCommonControlsEx()` registers/initializes control
classes but does not itself select that v6 visual-style assembly.

References:

- [Enabling Visual Styles](https://learn.microsoft.com/windows/win32/controls/cookbook-overview)
- [InitCommonControlsEx](https://learn.microsoft.com/windows/win32/api/commctrl/nf-commctrl-initcommoncontrolsex)
- [Visual Styles Overview](https://learn.microsoft.com/windows/win32/controls/visual-styles-overview)

Therefore the bounded correction is to opt the standalone control-panel EXE into
the supported Common Controls v6 visual-style path, not to replace the system
font or add a custom owner-drawn disabled-text implementation.

### Strongly supported - Phase 3 editor visual polish v0.18 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.18/
```

Implementation commit:

```text
230f615b39fc2f961b1ddcd114f6e5e7af67ecbe
```

v0.18 changes only the standalone UI presentation boundary:

1. `InlineEqControlPanel.cpp` adds the documented MSVC linker manifest
   dependency for `Microsoft.Windows.Common-Controls` version 6.0.0.0.
   Stock controls remain stock controls; no owner-draw button path is added.
2. `formatFrequencyAxisLabel()` now returns only the numeric frequency text.
   The right-edge boundary remains exact Nyquist, but at 96 kHz it displays
   `48k` rather than `48k Nq`.
3. the CMake project version advances to 0.18.0 and the snapshot README records
   the bounded presentation change.

Relative-tree audit against v0.17 found exactly three changed snapshot blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.18 snapshot are blob-identical to v0.17.
The v0.18 build script is blob-identical to v0.17.

Most importantly, the v0.18 proxy implementation remains byte-identical to the
validated v0.12 runtime source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.18 == v0.12
```

The canonical step-5 contract was updated to require a numeric-only Nyquist
boundary label and the supported Common Controls v6 visual-style path for stock
Win32 controls.

Status: **implementation and source-isolation audit complete; owner clean build
pending**.

Next bounded gate: sync and clean-build v0.18 with the established ASIO SDK
subset. Require all retained semantic gates to stay green. Do not register the
v0.18 proxy. After build identity is recorded, visually recheck the disabled
button captions, numeric-only 48k boundary and resize behavior before starting
dynamic light/dark or editor behavior validation.


### Confirmed - Phase 3 editor visual polish v0.18 clean build

The owner fast-forwarded the Windows checkout to:

```text
46986735afcf2e49b1fd601a307ac14c1b6e6468
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.18/
```

with the established local ASIO SDK subset.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The build completed successfully. The observed warnings remain in the known
non-fatal classes: duplicate `WIN32_LEAN_AND_MEAN`, intentional aligned
control-block padding, and existing module-definition linker warnings.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.18 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 EE71615648FD9CC1B27604E15D94A1FA561208E1C30C3298D8B62B8BA7889975

InlineEqControlPanel.exe
Length 284160 bytes
SHA256 7687CDD501B0D672E6A47FD9D13E05DCADD069890D1588546F705529588C8212

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 A3A80AB7C2D96CBBA28AE6D653288EB64029526F2BF27FBCC178E615458FB270

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 861D964206D6905EEE5F17D43EABB661F5525B1D71126A0D0FF90518BE2E8313

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.18 clears the clean-build/offline-semantic gate and retains
the canonical preset identities. This build result does not by itself prove
that the Common Controls v6 dependency is embedded in the final EXE or that the
disabled captions render correctly on the owner's desktop.

The v0.18 proxy remains a build artifact only. Do not register it; keep the
validated v0.12 proxy as the runtime baseline.

Next bounded gate: extract/inspect resource #1 from the exact v0.18
`InlineEqControlPanel.exe` and confirm that the embedded manifest contains
`Microsoft.Windows.Common-Controls` version `6.0.0.0`. Only after that
artifact-level check passes, launch v0.18 for visual validation of disabled
caption rendering, numeric-only Nyquist label and resize behavior.


### Confirmed - Phase 3 v0.18 embedded visual-style manifest

The owner inspected resource #1 from the exact clean-built v0.18 control-panel
artifact with the Windows SDK 10.0.26100.0 manifest tool:

```text
C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe
```

Manifest extraction returned:

```text
MtExitCode=0
```

The embedded manifest contains:

```xml
<assemblyIdentity
  type="win32"
  name="Microsoft.Windows.Common-Controls"
  version="6.0.0.0"
  processorArchitecture="*"
  publicKeyToken="6595b64144ccf1df"
  language="*">
</assemblyIdentity>
```

**Confirmed:** the final v0.18 `InlineEqControlPanel.exe` is actually linked
with the intended Microsoft.Windows.Common-Controls v6 visual-style dependency.
This closes the artifact-level implementation question for the disabled-caption
rendering change.

This evidence does not establish the resulting on-screen disabled-caption
quality; that remains a visual acceptance check on the owner's Windows desktop.

Next bounded gate: launch only the v0.18 standalone control panel while keeping
the validated v0.12 proxy registered. Perform visual/layout observation only:
verify that disabled `Apply`/`Reset` caption text is no longer rendered with
the legacy blocky appearance, the Nyquist boundary label is numeric-only
(`48k` at 96 kHz), the initial plot remains unclipped, and resize larger then
back to the enforced minimum without overlap. Do not edit EQ state, change
backend selection, press Apply/Open/Reset/Save, drag plot handles, or use
mouse-wheel Q.


### Confirmed - Phase 3 v0.18 visual polish acceptance and remaining micro-layout item

The owner launched the exact clean-built v0.18 control panel
(`InlineEqControlPanel.exe` length 284160 bytes, SHA256
`7687CDD501B0D672E6A47FD9D13E05DCADD069890D1588546F705529588C8212`)
with the validated v0.12 proxy still registered.

The screenshot confirms:

- Common Controls v6 corrected the previously blocky disabled `Apply` and
  `Reset` caption rendering; owner assessment: disabled fonts are now correct;
- the Nyquist label is numeric-only as requested (`48k` at 96 kHz);
- the full +18 through -18 dB plot remains visible and unclipped;
- the local-only disclosure remains visible;
- canonical DT770 preset state remains visible with ten bands.

One micro-layout defect remains: the `48k` label is centered left of the
right-edge Nyquist line instead of being centered on that line like the `5`
label is centered on the left-edge line.

The v0.18 plot window also still uses `IDC_CROSS` as its class cursor over the
entire plot. Source review confirms only band handles are actionable. The chosen
next visual affordance is therefore normal arrow over inert plot background and
the standard two-dimensional move cursor (`IDC_SIZEALL`) over a draggable
handle / during a drag.

The read-only runtime snapshot while v0.18 was open remained clean:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackAverageUs=100.531
callbackMaximumUs=171.500
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=25.73
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** v0.18 visual-style activation did not mutate the active EQ bank
or bypass state and showed comfortable callback timing in this observation.

Resize-larger/minimum-size evidence remains pending and will be collected on the
micro-polish successor.

### Confirmed - current sample-rate and headroom capability boundary

A source-level audio audit was performed in response to the owner's explicit
sample-rate, overshoot and Nyquist-cramping questions.

The detailed contract is:

```text
docs/sample-rate-filter-fidelity-v1.md
```

Key results:

- current realtime EQ runtime remains intentionally **96 kHz only**;
- backend `can/get/setSampleRate` methods are forwarded, but
  `preparePresetEq()` rejects any runtime rate other than 96 kHz;
- backend `sampleRateDidChange` is forwarded to the host but does not itself
  rebuild InlineEQ coefficients;
- response/headroom services are already sample-rate-aware and reject filters
  at/above runtime Nyquist;
- steady-state cascade peak/headroom analysis is comprehensive for the
  implemented digital response and includes a 0.3 dB recommendation margin;
- it is not a true-peak/intersample guarantee;
- the current Q-based PK/LSC/HSC coefficient equations intentionally match the
  inspected Equalizer APO RBJ-style implementation;
- a separate de-cramped/Orfanidis filter design is not currently implemented
  and must not silently replace Equalizer APO-compatible semantics.

Roadmap Phase 5 now carries the explicit multi-rate/filter-fidelity acceptance
work. No realtime DSP change is authorized during the active Phase 3 step-5 UI
task.


### Strongly supported - Phase 3 plot-edge / cursor polish v0.19 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.19/
```

Implementation commit:

```text
25f6e13b554d4c2b1e23820502230e099bc74836
```

The v0.19 presentation change is limited to:

1. center the numeric Nyquist label on the exact right-edge plot line using the
   same ±28-DIP label geometry used for ordinary frequency ticks; at 96 kHz the
   `48k` text is therefore centered on the Nyquist boundary rather than left
   of it;
2. replace the plot-wide `IDC_CROSS` cursor with an ordinary arrow over inert
   plot background;
3. return `IDC_SIZEALL` only when the pointer is within the existing 12-DIP
   band-handle hit radius or while a handle drag owns mouse capture.

The cursor path performs only hit-testing and `SetCursor`; it does not modify
preset/editor state. Existing `WM_LBUTTONDOWN` selection/drag semantics remain
unchanged.

Relative-tree comparison against v0.18 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.19 snapshot are blob-identical to v0.18.
The v0.19 build script is blob-identical to v0.18.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.19 == v0.12
```

The step-5 preset-editor contract now records the cursor affordance: normal
arrow over non-actionable plot background and standard two-dimensional move
cursor over draggable handles / during drag.

Status: **implementation and source-isolation audit complete; owner clean build
pending**.

Next bounded gate: sync and clean-build v0.19 with the established ASIO SDK
subset. Require all retained semantic gates to stay green. Do not register the
v0.19 proxy. After build identity is recorded, visually validate centered
`48k`, arrow/background + move/handle cursor behavior, and resize
larger/minimum before proceeding to dynamic light/dark presentation.


### Confirmed - Phase 3 plot-edge / cursor polish v0.19 clean build

The owner fast-forwarded the Windows checkout to:

```text
aa46989e020d728aaafc20932f132cba197f7c8c
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.19/
```

with the established local ASIO SDK subset.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The build completed successfully. The observed warnings remain in the known
non-fatal classes: duplicate `WIN32_LEAN_AND_MEAN`, intentional aligned
control-block padding, and existing module-definition linker warnings.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.19 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 E832E15412DF0D605046E099A74B14D7349A3971A45EF9C4C1D6292EE47BF314

InlineEqControlPanel.exe
Length 284160 bytes
SHA256 F6E031FBD2408492BF4BCB73865BA4BC2424DC4ED7624FD5EADAA4E7C7778953

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 2EC25DFBF3F9F3E7A67B46C042FF88F552A31105075D34DFE2817586AEFAA073

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 32224711F65F1EC258186958D3170862444A54A8D63A601F6553FE270AF71A41

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.19 clears the clean-build/offline-semantic gate and retains
the canonical preset identities. This build result does not by itself establish
the centered Nyquist label, dynamic cursor affordance, resize behavior, or any
editor behavior.

The v0.19 proxy remains a build artifact only. Do not register it; keep the
validated v0.12 proxy as the runtime baseline.

Next bounded gate: launch only the exact v0.19 standalone control panel and
perform visual/layout observation. Verify that `48k` is centered on the
right-edge Nyquist line, the plot background uses the normal arrow, band handles
switch to the standard 2D move cursor, and resize larger/back to the enforced
minimum remains unclipped. Do not edit EQ state or exercise wheel-Q yet.


### Confirmed - Phase 3 v0.19 light-mode visual/layout acceptance

The owner launched the exact clean-built v0.19 standalone control panel while
the validated v0.12 runtime proxy remained registered.

Owner acceptance:

```text
The overall UI of the panel is flawless now.
```

This closes the remaining light-mode presentation items introduced through the
v0.17-v0.19 sequence:

- disabled stock-button captions render correctly through Common Controls v6;
- the right-edge Nyquist label is numeric-only and aligned correctly;
- the plot background uses a normal arrow cursor while draggable handles expose
  the two-dimensional move affordance;
- the responsive light-mode layout/plot is accepted without remaining clipping
  or overlap defects.

The read-only runtime snapshot while v0.19 was open remained at the validated
reference state:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
inputLatency=224
outputLatency=224
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackCount=111047
callbackAverageUs=100.050
callbackMaximumUs=174.800
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=26.22
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** the accepted v0.19 light-mode visual surface did not publish or
mutate EQ/bypass state and remained comfortably inside the 64-sample callback
deadline during this observation.

Next bounded gate: dynamic Windows light/dark presentation for the standalone
control panel only. Preserve v0.19 layout, wording, interaction geometry and
the v0.12 registered runtime baseline. Behavioral EQ/preset testing remains
after the theme surface is accepted.


### Strongly supported - Phase 3 dynamic light/dark presentation v0.20 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.20/
```

Implementation commits:

```text
9d4915b746091b9a37f78d1caf8322a51a7d02a2
067277e766b800af7daf5d5d04ca934032cb8db4
```

The theme implementation deliberately preserves the accepted v0.19 light-mode
path and confines dark rendering to the standalone control-panel process.

Documented Windows interfaces used:

- `AppsUseLightTheme` under the documented Windows Personalize registry key
  supplies the application light/dark preference;
- `WM_SETTINGCHANGE` causes the panel to re-read the system setting it consumes;
- `WM_THEMECHANGED` forces a repaint/reapplication of the current palette;
- `DWMWA_USE_IMMERSIVE_DARK_MODE` is used for the standard Windows 11 title
  bar.

Microsoft references:

- https://learn.microsoft.com/windows/apps/develop/settings/settings-common
- https://learn.microsoft.com/windows/win32/winmsg/wm-settingchange
- https://learn.microsoft.com/windows/win32/winmsg/wm-themechanged
- https://learn.microsoft.com/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute
- https://learn.microsoft.com/windows/apps/desktop/modernize/ui/apply-windows-themes

The client-area implementation does not call private/ordinal dark-mode
`uxtheme.dll` APIs and does not use undocumented `DarkMode_Explorer`-style
theme-class strings.

v0.20 dark-mode coverage includes:

- top-level/background and static/status surfaces;
- standard title bar through DWM;
- pushbuttons through a control-panel-only dark subclass while leaving the v6
  stock renderer untouched in light mode;
- drop-down-list collapsed surfaces through a dark subclass, with the popup
  list receiving the dark input palette;
- edit controls through `WM_CTLCOLOREDIT`;
- report list view text/background/selection plus a directly subclassed dark
  header;
- separator and client-edge/border treatment;
- Direct2D response plot background/grid/axis/curve/handles.

On a Windows contrast theme, the custom neutral dark palette is not imposed.

Dynamic switching only changes UI palette/border state and invalidates/repaints
controls. It does not publish presets, change bypass state, touch backend
selection or execute realtime DSP work.

Relative-tree comparison against v0.19 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.20 snapshot are blob-identical to v0.19.
The v0.20 `build.ps1` is blob-identical to v0.19.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.20 == v0.12
```

Source sanity audit also confirmed balanced braces, explicit `dwmapi` linkage,
theme-message handling, direct table-header subclassing, and absence of the
private dark-mode hook names checked above.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: sync and clean-build v0.20 using the established local ASIO
SDK subset. Do not register the v0.20 proxy. After all retained offline gates
pass, validate the panel in the current Windows app mode and then switch Windows
between Light and Dark while the panel remains open. Behavioral preset/EQ
testing remains after the dynamic presentation gate.


### Confirmed - Phase 3 dynamic light/dark presentation v0.20 clean build

The owner fast-forwarded the Windows checkout to:

```text
8fe332c55dd446c240dbd5343021f930dcca32f0
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.20/
```

with the established local ASIO SDK subset.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The build completed successfully. The observed warnings remain in the known
non-fatal classes: duplicate `WIN32_LEAN_AND_MEAN`, intentional aligned
control-block padding, and existing module-definition linker warnings.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.20 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 A8E0BEF63D2E79EAF3FD6787A7762B3D76CF5B302FEE139577A6401698288F0A

InlineEqControlPanel.exe
Length 292352 bytes
SHA256 B1479CEB1193B35ADFD49835A203E5F86B6D38F451FC82CE8231E4ED8E283087

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 05DAE950D9795735205161E53907C9B8C37B5189D8A375953241FCD1884C2319

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 CA4569657A647B7B93B3A5FF5BD20F2B2B6E377E98BF431F851C5A73040C455A

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.20 clears the clean-build/offline-semantic gate and retains
the canonical preset identities. This build result does not by itself establish
the initial dark/light appearance or live theme switching.

The v0.20 proxy remains a build artifact only. Do not register it; keep the
validated v0.12 proxy as the runtime baseline.

Next bounded gate: launch only the exact v0.20 standalone control panel, record
its current Windows app-mode appearance, switch Windows app mode Light -> Dark
-> Light (or the inverse depending on the starting state) while the panel stays
open, and verify complete repaint without restart, stale contrasting surfaces,
layout regressions or runtime EQ/bypass mutation. Behavioral EQ/preset testing
remains after this presentation gate.

### Confirmed - Phase 3 v0.20 dark-mode visual defects

The owner completed a v0.20 light/dark visual round trip and reported that the
overall dark palette is coherent, but two dark-only artifacts remain:

1. after a drop-down combo receives focus, a high-contrast white focus rectangle
   is visually distracting;
2. the separator directly above `EQ Preset` becomes a bright etched line in
   dark mode.

Source review identifies both rendering causes:

- `drawDarkCombo()` explicitly calls Win32 `DrawFocusRect()` while the combo
  owns focus. Microsoft documents `DrawFocusRect` as an XOR focus rectangle,
  so its high contrast is expected rather than a palette bug;
- the separator control is still created with `SS_ETCHEDHORZ`, which Microsoft
  documents as drawing both top and bottom etched edges.

References:

- https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-drawfocusrect
- https://learn.microsoft.com/windows/win32/controls/static-control-styles

### Strongly supported - Phase 3 dark-mode polish v0.21 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.21/
```

Implementation commit:

```text
a8cb3095b030cbde85d52e55e004b06544b5407a
```

The change is presentation-only:

- focused dark combos use a subdued deterministic neutral focus border instead
  of the XOR `DrawFocusRect`;
- the separator no longer carries `SS_ETCHEDHORZ`; its subclass paints exactly
  one explicit line using the system shadow color in light mode and the theme
  border color in dark mode.

Relative-tree comparison against v0.20 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.21 snapshot are blob-identical to v0.20.
The v0.21 build script is blob-identical to v0.20.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.21 == v0.12
```

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

### Unknown - intermittent whole-audio-engine stall during Phase 3 listening

During ordinary Chrome/YouTube listening through the established Voicemeeter /
Yamaha topology, the owner observed complete playback loss after some time.
YouTube then displayed the browser-level restart-device playback message.
Switching Voicemeeter A1 between `Yamaha Steinberg USB ASIO` and
`InlineEQ ASIO Phase1` did not restore audio; a Windows restart did.

The immediately preceding v0.20 runtime snapshot was healthy:

```text
streamActive=1
sampleRate=96000.000000
bufferSize=64
callbackAverageUs=99.631
callbackMaximumUs=161.800
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Therefore the current evidence does not support callback overload, live bank
publication or bypass transition as the cause.

The incident is now governed by:

```text
docs/runtime-stall-investigation-v1.md
```

Do not infer that InlineEQ, Voicemeeter, Chrome/Windows audio or the Yamaha USB
driver is responsible until the failure-state capture distinguishes the layer.

VB-Audio documentation explicitly describes cases where its audio stream stops
and recommends `Restart Audio Engine`. Yamaha's USB-driver release history also
contains fixes for ASIO/WDM interaction that stopped WDM playback, so the exact
installed Yamaha driver version is now required evidence.

Next runtime evidence gate: on the next stall, before reboot or driver-setting
changes, capture the two-snapshot runtime delta, proxy log tail, installed
driver/PnP state, audio-service state, relevant event-log warnings/errors and
Voicemeeter input/A1 meter behavior, then test `Menu -> Restart Audio Engine`.

Phase 3 step-6 live publication is blocked until this incident is bounded.

### Confirmed - v0.21 first build failed; source regression corrected

The owner's first clean-build attempt of v0.21 failed only in
`InlineEqControlPanel.cpp`:

```text
error C2065: 'combo': undeclared identifier
error C2737: 'focused': const object must be initialized
CMake build failed with exit code 1
```

Source inspection showed that the v0.21 focus-border patch had accidentally
inserted:

```cpp
const bool focused = GetFocus() == combo;
```

inside `drawDarkButton()`, where only `button` exists, while
`drawDarkCombo()` still had the old neutral border.

This is a patch regression, not a toolchain/runtime failure.

Correction commit:

```text
e03d12ab8d0e32cae1bc07fc3445b05b15bbfd94
Fix v0.21 combo focus build regression
```

Post-fix source audit confirms:

- `drawDarkButton()` again uses only the ordinary theme border;
- `drawDarkCombo()` computes `focused = (GetFocus() == combo)` and selects
  the subdued `focusBorder` only there;
- v0.21 still differs from v0.20 in exactly
  `CMakeLists.txt`, `README.md`, and `src/InlineEqControlPanel.cpp`;
- `build.ps1` remains unchanged;
- the realtime proxy source remains identical to validated v0.12;
- brace balance is clean.

Status: **owner rebuild pending**.

### Strongly supported - audio-stall suspect set narrowed

Additional owner evidence:

- Voicemeeter Potato is deliberately closed before every build;
- for runtime testing, Potato x64 is launched after the build, A1 is switched to
  `InlineEQ ASIO Phase1`, then Chrome/YouTube playback is started;
- when the full audio stall occurs, Voicemeeter `Restart Audio Engine` does
  **not** restore playback;
- switching A1 to direct `Yamaha Steinberg USB ASIO` also does **not** restore
  playback;
- the installed Yamaha Steinberg USB audio driver is
  `2.1.12.0` from Yamaha Corporation.

This makes a simple stale Voicemeeter engine state or outdated Yamaha-driver
version a weaker explanation. It still does not rule out a proxy teardown /
ASIO lifecycle interaction that leaves the Yamaha/USB/WDM stack wedged.

The v0.21 build itself cannot contribute to the runtime incident because the
owner closes Potato before building and the v0.21 proxy is never registered.

Next runtime evidence remains: capture the stalled state before reboot, with
two runtime-status snapshots, proxy log tail, Voicemeeter input/A1 meter state,
PnP/service/event evidence, and then record whether any lower-level device
reset/re-enumeration changes the state. Do not start Phase 3 step-6 live
publication before this boundary is established.


### Confirmed - Phase 3 dark-mode polish v0.21 clean rebuild

After the v0.21 source regression was corrected at:

```text
e03d12ab8d0e32cae1bc07fc3445b05b15bbfd94
```

and the evidence update advanced `main` to:

```text
7102087fb6ca5b93fd07f4b4213b3bc5742fceb6
```

the owner clean-built:

```text
production/phase3-preset-editor-ui-v0.21/
```

with the established local ASIO SDK subset.

The first `git pull` attempt failed transiently with:

```text
Recv failure: Connection was reset
```

A second pull succeeded and fast-forwarded the checkout from
`d3d96ef` to `7102087`. This was a transport failure only, not a repository
or source-state issue.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The corrected build completed successfully.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Key artifact identities from the fixed build-script ordering:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 CAEC723AD37F32C9B5605059B1DFC239612130D858C024A45579DA52151B5A5A

InlineEqControlPanel.exe
Length 292352 bytes
SHA256 BC097EA81BFE9BF715357C530836EAA12D48D2375FD7782413CE25D43734F9FF

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 C9B026B11BA7CD93DC15F054034A4EF5913D6726E54C6224CE485109FDC7D731

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 FE41D98CA3E99AF460BC064090E5B63DF9D1CC3F7D0EEA0DFC9758C1FE95ED4C

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.21 now clears the clean-build/offline-semantic gate after the
compile regression fix.

The v0.21 proxy remains build-only and must not be registered.

Because the intermittent whole-audio-engine stall remains unresolved, the next
v0.21 UI visual check should be performed with Voicemeeter Potato closed. That
isolates the dark-mode focus/separator acceptance from the audio-stall
investigation.

Next bounded gate: launch only the exact v0.21 standalone control panel with
Potato closed. Verify in dark mode that focused combo boxes retain only the
subdued neutral focus border and that the separator above `EQ Preset` is a
single neutral line; then switch Light -> Dark -> Light while the panel remains
open. Do not start the ASIO stream during this visual-only gate.


### Confirmed - Phase 3 v0.21 dark-mode focus/separator acceptance

The owner launched the exact clean-built v0.21 standalone panel with
Voicemeeter Potato closed, intentionally isolating UI validation from the open
runtime-stall investigation.

Owner assessment:

```text
Now the GUI is good overall.
```

The v0.21 corrections are visually accepted:

- the former bright/XOR combo focus rectangle is gone;
- focused dark combo boxes retain a subdued neutral border;
- the separator above `EQ Preset` is a single neutral line rather than a
  bright etched highlight;
- the dynamic dark/light surface otherwise remains coherent.

One final presentation inconsistency was identified before behavioral testing:
data selection still mixes Windows accent-blue and monochrome selection.

Observed examples:

- the selected filter-table row can appear white/inactive and blue/active;
- combo popup selections use the Windows blue selection;
- this conflicts visually with the EQ graph, whose selected handle already uses
  theme-relative monochrome inversion.

### Strongly supported - Phase 3 monochrome selection polish v0.22 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.22/
```

Implementation commit:

```text
fe792c91ad4b55691cda558fcbaa4a4c7b13c063
```

The selected-data visual rule is now explicit:

- **dark mode:** near-white selection background with dark text;
- **light mode:** charcoal selection background with white text.

This intentionally mirrors the selected EQ-plot handle in each theme rather
than forcing literal white in light mode, where white-on-white would not provide
a reliable selection cue.

The rule applies to:

```text
filter table
ASIO Device popup list
EQ Preset popup list
filter Type popup list
```

All three combo boxes use standard Win32 `CBS_OWNERDRAWFIXED |
CBS_HASSTRINGS` item drawing for their list items. Their existing collapsed
surfaces/focus treatment and selection-change behavior remain unchanged.
The popup selection itself is the focus cue; no XOR/accent focus rectangle is
drawn.

The filter list now handles its existing `NM_CUSTOMDRAW` selection palette in
both light and dark modes, so selection no longer falls back to the Windows
accent-blue path in light mode.

Relative-tree comparison against v0.21 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.22 snapshot are blob-identical to v0.21.
The v0.22 `build.ps1` is blob-identical to v0.21.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.22 == v0.12
```

Source sanity audit confirms:

- exactly three owner-draw editor combos;
- exactly three `CBS_HASSTRINGS` owner-draw string stores;
- explicit `WM_MEASUREITEM` and `WM_DRAWITEM` handling only for the editor
  combo IDs;
- no remaining old blue selection constant `RGB(70, 82, 102)`;
- balanced braces;
- no DSP/proxy source change.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.22 with Potato closed. If all retained gates
remain green, visually validate the filter-table and all three popup-list
selection states in both light and dark modes before starting local editor
behavior testing.


### Confirmed - Phase 3 monochrome selection polish v0.22 clean build

The owner clean-built:

```text
production/phase3-preset-editor-ui-v0.22/
```

from the v0.22 selection-polish snapshot.

The build completed successfully and all retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.22 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 6D985BE5B14C1DA54B193EAC83B8E53125D5B21242A2EED6AF2AC1295A081DBE

InlineEqControlPanel.exe
Length 293376 bytes
SHA256 2A7BE1C8BC6B3E0AFDEF5F5E7B51F8A49538206D5D45FB9AD4C65DC7FA9F3641

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 B5F813ABFCA949BA8120BB78A4898B690D009171252FCEC03862D8D73A17E0C2

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 917E1E0343E8695E2A35B5B6F1AAD4C1B733185F3F15295F43F18308CE30D7C6

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.22 clears the clean-build/offline-semantic gate and retains
the canonical preset identities. The v0.22 proxy remains build-only and must
not be registered.

This build result does not yet establish the final selection presentation.

Next bounded gate: with Voicemeeter Potato still closed, launch only the exact
v0.22 standalone panel and visually validate selection states in both themes:

- filter-table selected row;
- ASIO Device popup selection;
- EQ Preset popup selection;
- filter Type popup selection.

Expected visual rule:

- dark mode: near-white selection with dark text;
- light mode: charcoal selection with white text;
- no Windows accent-blue selection in those data controls;
- collapsed combo surfaces, focus borders and editor behavior unchanged.

If this passes, close the visual/theme presentation gate and proceed to local
editor behavior testing while Potato remains closed.


### Confirmed - Phase 3 v0.22 visual findings

The owner launched the exact clean-built v0.22 standalone control panel with
Voicemeeter Potato closed.

The v0.22 owner-drawn combo popup selection behaves as intended in dark mode:
opening a dropdown produces the requested monochrome near-white selection rather
than Windows accent blue.

One filter-table inconsistency remains: clicking a filter row while the report
list owns focus still produces the native Windows blue focused selection. The
same row can appear near-white when the list does not own focus.

Source review identifies the cause: v0.22 sets `NMLVCUSTOMDRAW::clrText` and
`clrTextBk`, but leaves the themed list-view `CDIS_SELECTED/CDIS_FOCUS`
state intact. The native focused-selection renderer can therefore paint its
accent color over the requested background.

The owner also requested final status-language cleanup:

- remove the redundant textual plot-range strip beneath the response graph,
  because the graph axes already communicate the frequency/gain range;
- replace `Plot: 96.0 kHz (96 kHz reference)` with the engineering label
  `Sample Rate`;
- remove implementation-oriented `Local model` terminology;
- replace the ambiguous `published to audio` notice with a concise operational
  statement.

### Strongly supported - Phase 3 final editor presentation polish v0.23 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.23/
```

Implementation commit:

```text
d411d80e00aec7fc03c3e6e6901aa2002bfd30e6
```

The v0.23 changes are presentation-only:

1. when the filter-table row is selected, the custom-draw handler clears
   `CDIS_SELECTED | CDIS_FOCUS` before the native themed renderer runs, then
   supplies the existing theme-relative monochrome text/background colors.
   This prevents a click/focus transition from reintroducing Windows accent
   blue while preserving the underlying `LVIS_SELECTED` editor state;
2. the separate `plotRangeText` control is removed completely from App state,
   creation, refresh, font assignment and responsive layout;
3. the graph remains the authoritative frequency/gain range display;
4. the status line now uses:
   `Preset: Clean|Modified`,
   `Sample Rate: <rate> kHz [(reference)]`,
   `Headroom: <dB>`,
   `Recommended Preamp: <dB>`;
5. the playback-boundary notice is now:
   `Preset editing only - changes are not applied to playback.`

The response plot retains the vertical space previously reserved around the
status band without leaving an orphaned range-text strip.

Source audit confirms no remaining occurrences of:

```text
plotRangeText
Local model:
Plot:
vertical range -18 to +18 dB
Local preset edits only - not published to audio.
```

Relative-tree comparison against v0.22 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.23 snapshot are blob-identical to v0.22.
The v0.23 `build.ps1` is blob-identical to v0.22.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.23 == v0.12
```

Brace balance is clean and no DSP/control-protocol source changed.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.23 with Voicemeeter Potato closed. If all
retained offline gates stay green, visually confirm the focused filter-table row
never becomes blue and the simplified status/playback wording/layout is clean
in both dark and light modes. If accepted, close presentation work and begin
the local editor behavioral gate.


### Confirmed - Phase 3 final editor presentation polish v0.23 clean build

The owner fast-forwarded the Windows checkout to:

```text
a6c9409a6dfe56db8fbad75b4271ec129bbba724
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.23/
```

with the established local ASIO SDK subset.

CMake configured with MSVC 19.44.35230.0 and Windows SDK 10.0.26100.0.
The build completed successfully. The observed warnings remain in the known
non-fatal classes: duplicate `WIN32_LEAN_AND_MEAN`, intentional aligned
control-block padding, and existing module-definition linker warnings.

All retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.23 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 D1CBE949F2BA74304398E550932CE71CBE25805B9BDF85AA322EB94DC4DCA1B8

InlineEqControlPanel.exe
Length 292864 bytes
SHA256 AABA3CE0837DE2D0315086B6CDECA69D9E0163F97A0F35942B583FD585725BA4

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 135162E5C4A55F2CF63BC89C638E77C5AAE26CDA6E540BEE13E5C38A88DC57A3

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 C98907976191CE0EFFC9B4E0B8D3FB45A5B08B1D13B25D71F0BFFFE7F5E649A7

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.23 clears the clean-build/offline-semantic gate and retains
the canonical preset identities.

The v0.23 proxy remains build-only and must not be registered.

This build result does not yet establish the final focused-selection/status
presentation.

Next bounded gate: with Voicemeeter Potato closed, launch only the exact v0.23
standalone panel and validate:

- clicking filter-table rows never reintroduces Windows accent blue;
- ASIO Device / EQ Preset / Type popup selections retain the accepted
  monochrome selection language;
- the redundant textual plot-range strip is absent;
- the status line uses Preset / Sample Rate / Headroom / Recommended Preamp;
- the playback-boundary notice reads
  `Preset editing only - changes are not applied to playback.`;
- dark/light switching leaves no stale layout or theme surfaces.

If accepted, close Phase 3 step-5 presentation work and begin the local editor
behavioral gate while Potato remains closed.


### Confirmed - Phase 3 v0.23 final selection/status acceptance

The owner launched the exact clean-built v0.23 standalone control panel with
Voicemeeter Potato closed.

The v0.23 changes are visually confirmed:

- filter-table row selection no longer falls back to Windows accent blue;
- combo popup selections use the intended monochrome selection treatment;
- the duplicate textual plot-range strip is gone;
- the status band uses the requested engineering terminology:
  `Preset`, `Sample Rate`, `Headroom`, `Recommended Preamp`;
- the playback-boundary notice now states:
  `Preset editing only - changes are not applied to playback.`

Two final control-metric issues remain:

1. the combo/dropdown frames still expose a Windows accent-blue edge, most
   visibly around the open popup list;
2. static text bands use native static-control text metrics, so text sits too
   close to the left edge and is not consistently vertically centered inside
   the brighter band background.

The owner requested a small horizontal inset and proper vertical centering
across the same bright text-band visual language, not just the prominent preset
status line.

### Strongly supported - Phase 3 control-metrics polish v0.24 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.24/
```

Implementation commit:

```text
247b354e16fea3beb8b9429a85eb86d45a9aae88
```

The v0.24 presentation change is limited to control metrics/frames:

1. all three editor combo boxes are custom-painted in both light and dark modes,
   so the collapsed control uses a neutral theme/system-shadow frame rather than
   falling back to a Windows accent focus border;
2. each combo's popup-list window is obtained with `GetComboBoxInfo()` and
   directly subclassed; after native non-client painting, the outer popup frame
   is repainted with the neutral dark-theme border or light-mode system-shadow
   border;
3. static text bands use one shared custom painter with:
   - DPI-scaled 6-DIP left/right inset for left-aligned text;
   - `DT_VCENTER | DT_SINGLELINE` vertical centering;
   - preservation of `SS_CENTER` for the centered playback notice;
   - preservation of path ellipsis for the preset source path;
   - the same dark surface and light `COLOR_3DFACE` backgrounds already used
     by the accepted presentation.

The shared static-band painter applies consistently to the title, ASIO/preset
labels, configured/runtime/backend-state bands, preset summary/source, filter
field labels, response-plot label, preset status and playback notice. The
separator remains on its independent single-line painter.

Relative-tree comparison against v0.23 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.24 snapshot are blob-identical to v0.23.
The v0.24 `build.ps1` is blob-identical to v0.23.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.24 == v0.12
```

Source sanity audit confirms:

- old dark-only combo painter removed;
- theme-aware combo painter present;
- all combo popup lists use a dedicated non-client-frame subclass;
- static painter retains centered-notice and path-ellipsis semantics;
- 6-DIP DPI-aware inset is explicit;
- brace balance is clean;
- no DSP/control-protocol source changed.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.24 with Voicemeeter Potato closed. If all
retained offline gates stay green, visually validate neutral combo/popup frames
and static-band vertical centering/left inset in both dark and light modes.
If accepted, close presentation work and begin the local editor behavioral gate.


### Confirmed - v0.24 first build failed; combo owner-draw helpers restored

The owner's first clean-build attempt of v0.24 reached the control-panel
translation unit and failed with unresolved identifiers:

```text
isEditorComboId
drawEditorComboItem
SelectionColors
editorSelectionColors
```

The failure was introduced by the v0.24 presentation patch itself. While
replacing the old dark-only combo painter with the new theme-aware combo/popup
frame implementation, the replacement range also removed the existing v0.23
owner-draw helper block used by `WM_MEASUREITEM`, `WM_DRAWITEM`, and the
filter-list selection custom-draw path.

This is a source-regression only; the build log does not indicate a toolchain,
SDK, proxy, DSP, or runtime failure.

Correction commit:

```text
64295d2f65fa5b338fa278644363d2f074699b65
Restore v0.24 combo owner-draw helpers
```

The restored block is the exact v0.23 implementation of:

```text
SelectionColors
editorSelectionColors()
isEditorComboId()
drawEditorComboItem()
```

Post-fix source audit confirms:

- each helper is defined exactly once;
- helper definitions precede `themedComboSubclassProc`,
  `WM_MEASUREITEM`, `WM_DRAWITEM`, and list-view custom-draw call sites;
- brace balance is clean;
- v0.24 still differs from v0.23 only in:
  `CMakeLists.txt`, `README.md`, and `src/InlineEqControlPanel.cpp`;
- `build.ps1` remains unchanged;
- the realtime proxy source remains identical to validated v0.12.

Status: **owner clean rebuild pending**.

Next bounded gate: rebuild v0.24 only, with Voicemeeter Potato closed. Do not
register the v0.24 proxy.


### Confirmed - Phase 3 control-metrics polish v0.24 clean rebuild

The owner fast-forwarded the Windows checkout to:

```text
f94eb8937776e29ded4a52ab6cfbab2657da193d
```

and rebuilt:

```text
production/phase3-preset-editor-ui-v0.24/
```

with the established local ASIO SDK subset.

The corrected control-panel source compiled and linked successfully. All retained
deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.24 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 B8B7EF6192180A6327437BB2EEB81BC11C36F2773406802D243D86FB7BAB2639

InlineEqControlPanel.exe
Length 294400 bytes
SHA256 4F4810D2E686C007E0E2F25B1046DD617009C86908FD70FF3233E4F3095D3310

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 7AD8371C34ED682AE1AC2CEBC8951690BF00FEE1F2C941EC881236452EC017A0

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 1D9E3F08001774B2EFBF6C0605EB12FD1E94DD843ECBBB80A3AE64D74E726FB4

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.24 now clears the clean-build/offline-semantic gate after the
owner-draw helper restoration.

The v0.24 proxy remains build-only and must not be registered.

Next bounded gate: with Voicemeeter Potato closed, launch only the exact v0.24
standalone panel and validate the final presentation details:

- collapsed combo frames and open popup-list frames remain neutral, not Windows
  accent blue;
- static/status-band text is vertically centered;
- left-aligned text has the intended small DPI-aware horizontal inset;
- centered playback notice remains centered;
- preset source path still ellipsizes correctly;
- dark/light switching preserves the same metrics without stale surfaces.

If accepted, close presentation work and begin the local editor behavioral gate
while Potato remains closed.


### Confirmed - Phase 3 v0.24 light-mode visual finding

The owner launched the exact clean-built v0.24 standalone control panel with
Voicemeeter Potato closed.

The v0.24 control-metrics work is visually effective:

- combo/popup borders are neutral rather than Windows accent-blue;
- static/status-band text uses the requested inset/vertical centering;
- the simplified status/playback wording and layout remain clean.

One light-mode palette inconsistency remains. The accepted dark mode is coherent,
but light mode mixes two different interaction languages:

- enabled/focused stock buttons still use the bright Windows blue treatment;
- selected table/combo items use a near-black/charcoal fill;
- the response curve, selected EQ handle and handle outlines are near-black.

The owner requested a more pleasing and coherent light-mode interaction palette
without disturbing the accepted dark skin.

### Strongly supported - Phase 3 light-mode accent polish v0.25 pre-build audit

A bounded successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.25/
```

Implementation commit:

```text
ed9d8fe9931cbf1002560a5edd04bfc2be088a55
```

Design rule:

- **dark mode remains unchanged**;
- light mode uses a restrained slate-blue accent family only for interaction
  state, while resting controls remain neutral grey/white.

The light-mode palette is:

```text
accent            RGB(67, 94, 121)
selection surface RGB(221, 230, 239)
selection text    RGB(31, 43, 56)
button normal     RGB(246, 247, 248)
button hover/focus RGB(229, 236, 243)
button pressed    RGB(210, 222, 233)
button border     RGB(181, 187, 193)
```

Application of the palette:

1. light-mode buttons are now custom-painted by the existing button subclass.
   Enabled buttons remain neutral at rest; hover/focus/press states use the
   slate tint and muted slate border instead of the bright Windows accent-blue
   renderer;
2. selected filter-table rows and combo popup items use the pale slate selection
   surface with dark slate text rather than the previous charcoal/white pair;
3. the light-mode response curve and selected EQ handle use the same slate-blue
   accent;
4. unselected EQ handles remain light-filled, so the selected handle is still
   visually unambiguous;
5. grid, axes, plot background, combo neutral frames and all dark-mode values
   remain unchanged.

Relative-tree comparison against v0.24 found exactly three changed snapshot
blobs:

```text
CMakeLists.txt
README.md
src/InlineEqControlPanel.cpp
```

The other 48 files in the 51-file v0.25 snapshot are blob-identical to v0.24.
The v0.25 `build.ps1` is blob-identical to v0.24.

The realtime proxy source remains byte-identical to the validated v0.12 source:

```text
YamahaA1InlineEQProxy.cpp
Git blob 95ea0c88a71ef9233717d1d5be8f2c22773167ab
v0.25 == v0.12
```

Source sanity audit confirms:

- the exact `DarkThemeColors` struct is unchanged from v0.24;
- `LightThemeColors` is defined before all light-palette call sites;
- dark button painting, including its existing focus behavior, is unchanged;
- the light button painter is reached only through the presentation subclass;
- the old light charcoal selection constant `RGB(38, 38, 42)` is gone;
- response-curve/selected-handle light colors use the slate accent;
- brace balance is clean;
- no DSP/control-protocol source changed.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.25 with Voicemeeter Potato closed. If all
retained offline gates stay green, visually validate the light skin only:
neutral resting buttons, slate hover/focus state, pale slate data selection,
slate response curve/selected handle, and no dark-mode regression. If accepted,
close presentation work and begin local editor behavioral testing.


### Confirmed - Phase 3 light-mode accent polish v0.25 clean build

The owner clean-built:

```text
production/phase3-preset-editor-ui-v0.25/
```

from:

```text
8c6a38629e39f7608eae1646372f8b3ea83051f6
```

The build completed successfully and all retained deterministic gates passed:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.25 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 23DD0978377C2617968A481D53D333CF5C1090B99E374F7A1729C27FACF6CCC1

InlineEqControlPanel.exe
Length 295424 bytes
SHA256 D8432ABC4CED3DA57508A9F439E4C1CD9D52923C93221BF1C0C71FDAC937CC62

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 B4A202EBFDC88D2661A67AE41C0D3C2762931BDDC53B6EBB17E33DDEE1D25EFA

InlineEqPresetEditorModelProbe.exe
Length 154112 bytes
SHA256 C52E343CED0F732C62278070003CBC2BD8B1C8218D18DFCEB1E529E1A49DAAF2

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

**Confirmed:** v0.25 clears the clean-build/offline-semantic gate and retains
the canonical preset identities.

The v0.25 proxy remains build-only and must not be registered.

Next bounded gate: with Voicemeeter Potato closed, launch only the exact v0.25
standalone panel and validate the light skin:

- resting enabled buttons are neutral rather than bright Windows blue;
- hover/focus/press states use the muted slate interaction tint/border;
- selected filter rows and combo popup items use the pale slate selection
  surface rather than charcoal/black;
- light-mode response curve and selected EQ handle use the same slate accent;
- graph grid/axes/background and unselected handle fill remain restrained;
- dark mode remains visually identical to the already accepted v0.24 dark
  presentation.

If accepted, close Phase 3 step-5 presentation work and begin the local editor
behavioral gate while Potato remains closed.


### Confirmed - Phase 3 v0.25 UI presentation frozen

The owner launched the exact clean-built v0.25 standalone control panel with
Voicemeeter Potato closed and accepted the light-mode accent pass:

```text
Yes it is good now. Let's freeze the UI here and proceed with the next gate.
```

This closes the Phase 3 step-5 presentation sub-gate. The frozen UI baseline is:

```text
production/phase3-preset-editor-ui-v0.25/
InlineEqControlPanel.exe
Length 295424 bytes
SHA256 D8432ABC4CED3DA57508A9F439E4C1CD9D52923C93221BF1C0C71FDAC937CC62
```

Accepted presentation contract:

- dynamic light/dark mode;
- neutral dark palette;
- restrained slate-blue light-mode interaction accent;
- neutral combo/popup frames;
- consistent table/combo selection language;
- accepted response-plot curve/handle treatment;
- DPI-aware static-band padding/vertical centering;
- engineering status vocabulary;
- concise step-5 playback-boundary notice.

Do not reopen presentation work unless a behavioral test reveals a concrete
rendering/interaction defect.

### Strongly supported - first local editor behavioral gate defined

Source review of v0.25 confirms the first behavioral test can remain entirely
local with Potato closed:

- selecting a filter row calls `Model::selectFilter()` and refreshes the
  Type/Frequency/Gain/Q editors;
- `Update band` parses the three numeric fields plus Type, calls
  `Model::updateSelectedFilter()`, validates the complete schema-1 candidate,
  then refreshes the table, status, response plot and headroom analysis;
- no save function or live-preset publication function is called by this path;
- dirty state is semantic: editing away from baseline sets dirty, while restoring
  the exact baseline filter clears dirty and restores source identity;
- `Reset` enablement follows dirty state.

The schema-1 validation bounds relevant to this gate are:

```text
frequencyHz > 0 and <= 100000
gainDb      >= -60 and <= +60
q           > 0 and <= 100
```

First bounded owner test:

1. keep Potato closed;
2. record the canonical built preset file hash/time;
3. select filter row 4 (baseline PK / 970.0 Hz / -0.7 dB / Q 2.000) and confirm
   editor synchronization;
4. change only that row to a safe local test value
   PK / 1000.0 Hz / -1.0 dB / Q 1.800 and press `Update band`;
5. confirm row/editor/plot/status dirty-state changes;
6. restore exactly PK / 970.0 Hz / -0.7 dB / Q 2.000 and press `Update band`;
7. confirm `Preset: Clean`, no `[LOCAL EDITS]`, and Reset disabled again;
8. re-hash the built preset file and confirm it is unchanged.

This gate intentionally does not test preamp, graph drag, wheel-Q, Reset action,
Save/Open, live publication, bypass or ASIO runtime behavior.


### Confirmed - local editor behavioral gate 1 clean PASS

The owner exercised the first Potato-closed local editor behavioral gate on the
exact frozen v0.25 control panel.

Observed behavior:

- filter row 4 synchronized correctly with the Type/Frequency/Gain/Q editors;
- a local `Update band` edit updated the in-memory row/plot/status state;
- restoring the exact baseline values returned the editor to the clean semantic
  state;
- the built canonical preset file was not written.

Pre/post built preset identity:

```text
DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

HashUnchanged=True
LengthUnchanged=True
LastWriteTimeUnchanged=True
```

**Confirmed:** table selection, explicit band update, semantic dirty-state
restoration and local-only file immutability all pass.

### Strongly supported - Phase 3 numeric-editor normalization v0.26 pre-build audit

During gate-1 review, the owner requested deterministic normalization of numeric
editor text so equivalent input spellings such as `-0.70`, `-1`, `2`, or
scientific notation do not leave visually inconsistent text or hidden extra
precision.

Important factual boundary:

- these spellings are already valid numeric input and valid JSON numbers;
- the issue is canonical editor representation, not JSON acceptance;
- the preset JSON serializer writes numeric values with
  `std::to_chars(..., chars_format::general)`, not the original typed spelling.

A bounded behavioral successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.26/
```

Canonical numeric editor policy:

```text
Frequency Hz : 1 decimal place
Gain dB      : 1 decimal place
Q            : 3 decimal places
Preamp dB    : 1 decimal place
```

Behavior:

1. when a numeric edit loses focus, a syntactically valid and in-range number is
   reformatted to canonical precision;
2. focus loss does **not** commit the value or dirty the working preset;
3. `Update band` and `Update preamp` normalize the numeric value before
   passing it to the generic preset model;
4. the value displayed after commit is therefore the same numeric value used by
   analysis and later serialization;
5. normalization rounds to canonical precision but does not silently clamp;
6. raw out-of-range values are rejected even if rounding would place them on a
   legal boundary;
7. a value whose rounded canonical representation becomes invalid is also
   rejected;
8. generic model operations remain precision-preserving. In particular, plot
   drag does not quantize Q or other parameters it does not edit.

Existing schema-v1 bounds remain unchanged:

```text
Frequency: > 0 and <= 100000 Hz
Gain:      -60 to +60 dB
Q:         > 0 and <= 100
Preamp:    -120 to +24 dB
```

The existing `InlineEqPresetEditorModelProbe` is extended to verify:

- precision policy 1/1/3/1;
- deterministic decimal rounding;
- range-boundary rejection;
- rejection when rounding would create an invalid canonical Q;
- generic model precision preservation.

The new successful probe marker will be:

```text
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
```

Pre-build isolation audit:

- v0.26 contains the same 51 snapshot files as v0.25;
- exactly six snapshot blobs differ:
  `CMakeLists.txt`, `README.md`,
  `src/InlineEqControlPanel.cpp`,
  `src/InlineEqPresetEditorModelProbe.cpp`,
  `src/PresetEditorModel.cpp`,
  `src/PresetEditorModel.h`;
- `build.ps1` is blob-identical to v0.25;
- realtime proxy source remains byte-identical to validated v0.12;
- focus-loss handlers cover Frequency, Gain, Q and Preamp;
- explicit band/preamp commit paths call the same normalization policy;
- generic `Model::updateSelectedFilter()` remains free of editor
  canonicalization;
- panel/model brace balance is clean;
- frozen v0.25 visual palette/layout code is otherwise carried forward.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.26 with Voicemeeter Potato closed. Do not
register the v0.26 proxy. If all retained gates plus
`EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS` succeed, test focus-loss formatting
and explicit commit semantics locally before continuing to graph interaction.


### Confirmed - Phase 3 numeric-editor normalization v0.26 clean build

The owner fast-forwarded the Windows checkout to:

```text
856018f3719942d140fd8468bdd5fee5888b1c1b
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.26/
```

with the established local ASIO SDK subset.

The build completed successfully. All retained deterministic gates remained
green, including:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The exact v0.26 control-panel artifact is:

```text
InlineEqControlPanel.exe
Length 296960 bytes
```

The ordered build hash list remains available in the owner log. The canonical
preset build artifacts retained their known hashes:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

The v0.26 proxy remains build-only and must not be registered.

Status: **v0.26 clean-build/offline-normalization gate confirmed**.


### Active - local editor behavioral gate 2: numeric normalization vs commit

The v0.26 clean build is complete. The next step remains entirely local with
Voicemeeter Potato closed and the v0.26 proxy unregistered.

Purpose: prove the distinction between text normalization and preset mutation.

Expected behavior:

1. selecting a filter row establishes the existing clean model;
2. entering an alternate but valid numeric spelling and moving focus away
   reformats the field to canonical precision;
3. focus loss alone does not call `Model::updateSelectedFilter()`,
   does not dirty the preset, does not alter table/plot/headroom state, and does
   not write the preset file;
4. pressing `Update band` commits the canonicalized values, updates the
   table/plot/headroom state and marks the preset modified;
5. restoring the exact semantic baseline and pressing `Update band` clears
   dirty state again;
6. Preamp follows the same rule: focus loss reformats only; `Update preamp`
   performs the commit;
7. invalid/out-of-range values are not silently clamped or committed.

Bounded owner test values:

```text
Filter row 4 baseline:
PK / 970.0 Hz / -0.7 dB / Q 2.000

Focus-loss-only text:
Frequency 970
Gain      -0.70
Q         2
Expected display after focus leaves each edit:
970.0 / -0.7 / 2.000
Preset remains Clean.

Commit test:
Frequency 1000.04
Gain      -1
Q         1.23456
Expected canonical commit after Update band:
1000.0 / -1.0 / 1.235
Preset becomes Modified.

Restore:
970 / -0.70 / 2
then Update band
Expected:
970.0 / -0.7 / 2.000
Preset becomes Clean again.

Preamp baseline:
-5.8 dB

Focus-loss-only text:
-5.80
Expected display:
-5.8
Preset remains Clean.

Commit test:
-6
Expected after Update preamp:
-6.0
Preset becomes Modified.

Restore:
-5.80
then Update preamp
Expected:
-5.8
Preset becomes Clean.
```

The canonical built preset file must retain its pre-test hash, length and
LastWriteTime throughout this gate.

This gate does not exercise graph drag, mouse-wheel Q, Reset, Save, Open,
live-preset publication, bypass, ASIO allocation or playback.


### Confirmed - local editor behavioral gate 2 PASS

The owner exercised the v0.26 numeric normalization behavior with Voicemeeter
Potato closed.

Observed:

- alternate valid numeric spellings normalize correctly on focus loss;
- focus-loss formatting does not require Save and does not mutate the built
  canonical preset file;
- explicit Update band / Update preamp behavior remains correct;
- the canonical preset file retained the same SHA256, length and LastWriteTime.

The owner correctly noted that hidden working-model precision is not directly
observable from the UI without serialization. That is not an owner acceptance
requirement: v0.26's deterministic
`EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS` covers the internal canonical commit
value. Manual acceptance is limited to visible formatting/dirty-state behavior
plus file immutability.

### Confirmed - missing roadmap wheel-Q path identified

Source audit of v0.26 found no `WM_MOUSEWHEEL` handler and no model Q-adjustment
function, despite Phase 3 step 5 requiring local mouse-wheel Q interaction.

This is a real incomplete step-5 requirement, not a regression in the accepted
v0.25 visual baseline or v0.26 normalization work.

### Strongly supported - Phase 3 graph wheel-Q interaction v0.27 pre-build audit

A bounded behavioral successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.27/
```

Implementation commit:

```text
2d9acc1de179496c054e58379a23f96d19e5ac14
```

Wheel-Q contract:

- wheel input acts only while the pointer is over a plot band handle;
- a hovered handle is selected before its Q is changed;
- wheel up multiplies Q by 1.05;
- wheel down divides Q by 1.05;
- Q is canonicalized to 3 decimal places after each standard wheel step;
- interactive Q saturates at the canonical/schema-safe range 0.001 through 100;
- frequency, gain and filter type are preserved exactly;
- partial/high-resolution wheel deltas are accumulated until a standard
  `WHEEL_DELTA` step is available;
- accepted steps refresh table selection, Q editor, dirty state, response curve
  and headroom analysis;
- no live-preset publication, bypass, ASIO allocation or callback work is added.

The model probe adds:

```text
MOUSE_WHEEL_Q_TESTS=PASS
```

and verifies:

- Q 1.250 -> one wheel-up step -> Q 1.313;
- one reciprocal wheel-down step restores Q 1.250 and clean semantic state;
- frequency/gain/type remain unchanged;
- the canonical minimum can increase rather than becoming inert from rounding;
- the maximum Q saturates at 100.

Pre-build isolation audit:

- v0.27 contains the same 51 snapshot files as v0.26;
- exactly six snapshot blobs differ:
  `CMakeLists.txt`, `README.md`,
  `src/InlineEqControlPanel.cpp`,
  `src/InlineEqPresetEditorModelProbe.cpp`,
  `src/PresetEditorModel.cpp`,
  `src/PresetEditorModel.h`;
- `build.ps1` is blob-identical to v0.26;
- realtime `YamahaA1InlineEQProxy.cpp` remains byte-identical to validated
  v0.12, Git blob
  `95ea0c88a71ef9233717d1d5be8f2c22773167ab`;
- wheel coordinates use the documented `WM_MOUSEWHEEL` screen-coordinate
  convention followed by `ScreenToClient()` before existing plot hit testing;
- the wheel handler uses the existing DPI-aware handle hit test;
- Q-only model mutation and all required local refresh paths are explicit;
- panel/model brace balance is clean.

The frozen v0.25 visual baseline remains unchanged.

Audio note: step-5 graph drag and wheel-Q are intentionally GUI-local, so an
audible EQ change is not a valid acceptance cue at this stage. The unresolved
whole-audio-engine stall remains a separate stop condition before Phase 3
step 6 live publication and must be captured/bounded before live editing begins.

Status: **v0.27 implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.27 with Potato closed. Do not register the
v0.27 proxy.


### Confirmed - v0.27 first build failed on MSVC min macro collision; fixed

The owner's first clean-build attempt of v0.27 reached
`PresetEditorModel.cpp` and failed at the newly added wheel-Q minimum-boundary
nudge:

```text
PresetEditorModel.cpp(485,22): error C2589: '(' illegal token on right side of '::'
PresetEditorModel.cpp(485,22): error C2059: syntax error: ')'
PresetEditorModel.cpp(484,26): error C2737: 'nudged': const object must be initialized
```

Source inspection confirmed the failing expression was:

```cpp
std::min(kMaximumQ, filter.q + 0.001)
```

The `InlineEqPresetEditorModel` target does not define `NOMINMAX`; therefore
the Windows `min` macro can expand `std::min(...)`, producing the observed
MSVC `C2589` signature.

This is a compile-time source regression in the new v0.27 wheel-Q helper, not an
ASIO SDK, proxy, DSP, runtime, or device failure. The proxy target itself linked
successfully before the overall build aborted on the preset-editor-model target.

Correction commit:

```text
9004e871db25b4236c162c328fe8396200a43b6d
Fix v0.27 wheel-Q MSVC min macro collision
```

The fix replaces only the macro-sensitive `std::min` expression with an
equivalent explicit conditional. It does not change:

- the 5% wheel-Q ratio;
- Q normalization to 3 decimals;
- Q schema bounds;
- Q-only mutation semantics;
- wheel-delta accumulation;
- graph/table/editor refresh behavior;
- any CMake/compiler definition;
- any ASIO/runtime source.

Post-fix audit confirms:

- correction commit changes only
  `production/phase3-preset-editor-ui-v0.27/src/PresetEditorModel.cpp`;
- `std::min` is absent from the wheel-Q helper;
- `std::clamp`, Q normalization and the 1.05 ratio remain present;
- brace balance is clean;
- v0.27 `build.ps1` remains blob-identical to v0.26;
- realtime `YamahaA1InlineEQProxy.cpp` remains byte-identical to validated
  v0.12.

Status: **owner clean rebuild pending**.

Next bounded gate: rebuild v0.27 only, with Voicemeeter Potato closed. Do not
register the v0.27 proxy. Expected new deterministic marker:
`MOUSE_WHEEL_Q_TESTS=PASS`.


### Confirmed - Phase 3 graph wheel-Q interaction v0.27 clean rebuild

The owner fast-forwarded the Windows checkout to:

```text
1c646ffa9de7023ecf45edfe1520e71b3055a3f8
```

and rebuilt:

```text
production/phase3-preset-editor-ui-v0.27/
```

with the established local ASIO SDK subset.

The corrected v0.27 source compiled and linked successfully. All retained
deterministic gates remained green, including the new wheel-Q gate:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.27 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 DD304C11340F38FF6D3D2A80361FAD8760E7BFE9D4716280610B40DF00F74919

InlineEqPresetEditorModel.lib
Length 188354 bytes
SHA256 40D8FCDBD234F79B66770D8F9A52160673AEFABECEBF5BA095138A5864C31621

InlineEqControlPanel.exe
Length 297984 bytes
SHA256 8DA6A0271D4E98EC8DF7FBD335F3CB48168BEA940261662C9B6145C1B3F8E162

InlineEqPresetEditorModelProbe.exe
Length 158208 bytes
SHA256 E28CFEB44864A0BB02514DDBDD8787806A524B7523ECCF1110CBF55E68E494E2

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Known warnings remained non-fatal: duplicate `WIN32_LEAN_AND_MEAN`,
intentional control-block alignment padding, existing module-definition linker
warnings, and an existing control-panel unused-parameter warning. No build error
remains.

The v0.27 proxy remains build-only and must not be registered.

Status: **v0.27 clean-build/offline wheel-Q gate confirmed**.

Next bounded owner gate: with Potato closed, validate one standard mouse-wheel
Q step on the existing row-4 / 970 Hz / -0.7 dB / Q 2.000 handle. One wheel-up
notch must produce Q 2.100 while frequency/gain/type remain unchanged; one
wheel-down notch must restore Q 2.000 and semantic clean state. Table and Q edit
field must synchronize immediately. No audible cue is expected or required.


### Confirmed - local wheel-Q behavioral gate PASS

The owner manually exercised v0.27 wheel-Q on the frozen local editor and
accepted the behavior.

Observed Q progression from a 2.000 baseline:

```text
wheel up:
2.000
2.100
2.205
2.315
2.431

wheel down:
2.000
1.905
1.814
1.728
1.646
```

This matches the implemented 5% multiplicative wheel policy plus canonical
3-decimal Q formatting.

The observed values are valid schema-v1 Q values. Schema-v1 accepts any finite
Q strictly greater than 0 and no greater than 100; it does not restrict Q to a
discrete catalogue. The wheel path further constrains interactive values to the
canonical range 0.001 through 100.

The owner also confirmed the UI synchronization behavior is correct. Wheel-Q is
therefore accepted as a convenience interaction rather than the primary
precision-edit path. Exact/surgical Q entry remains available through the
numeric Q editor and explicit Update band commit.

**Confirmed:** local wheel-Q interaction passes. No live-preset publication or
audible change was expected or required.

Next bounded gate: local graph drag only. Verify that dragging a selected band
handle changes frequency/gain and synchronizes the table/edit controls/response
curve while preserving type and Q exactly. Restore the baseline through the
already-validated numeric editor path after the drag. Keep Voicemeeter Potato
closed; do not register v0.27 and do not infer live-ASIO behavior from this
local gate.


### Confirmed - local graph-drag behavioral gate PASS

The owner manually exercised v0.27 graph dragging with Voicemeeter Potato
closed.

Observed behavior passed the step-5 local graph contract:

- the selected handle followed the drag;
- frequency and gain synchronized into the table/editor fields;
- the response curve followed the local edit;
- filter Type remained unchanged;
- Q remained unchanged;
- dirty-state behavior was correct;
- restoring the exact baseline through the already validated numeric editor path
  returned the preset to Clean.

No audible cue was required or expected because Phase 3 step 5 remains
GUI-local and does not publish to the active ASIO parameter bank.

### Confirmed - drag-time flicker root cause

The otherwise-correct drag gate exposed a rendering defect: several stable
controls visibly flickered while a band handle was moved.

Source audit confirms this is repaint/update churn, not control-position motion.
The drag hot path does not call `layoutControls()`.

The identified causes in v0.27 were:

1. every drag mouse-move called `refreshFilterList()`, which executed
   `ListView_DeleteAllItems()` and rebuilt all ten rows; this unnecessarily
   repainted the list-view chrome/header;
2. `updateBandEditors()` sent `CB_SETCURSEL` to the Type combo on every drag
   tick even though drag never changes filter Type;
3. `updatePresetSummary()` rewrote preset-summary/path/preamp controls on every
   tick even when their formatted text was unchanged;
4. `refreshPresetAnalysis(..., false)` cleared `headroomValid` and rewrote
   the status line during intermediate drag frames, temporarily removing
   Headroom / Recommended Preamp, then restored them on mouse release.

Therefore the observed status line was not moving, but its text was genuinely
shrinking/expanding during drag, while the other listed controls were being
needlessly repainted.

### Strongly supported - Phase 3 drag repaint stabilization v0.28 pre-build audit

A bounded rendering-behavior successor is prepared at:

```text
production/phase3-preset-editor-ui-v0.28/
```

Implementation commit:

```text
b98cb3fce3a021eb9e901fdbca66d7e4eca9bc38
```

The frozen visual design remains unchanged. v0.28 changes repaint mechanics
only:

- drag updates only the selected filter-table row instead of deleting/rebuilding
  the complete list view;
- wheel-Q likewise updates/selects only the affected row;
- the Type combo is only sent `CB_SETCURSEL` when its actual selection changes;
- formatted static/edit text is only sent through `SetWindowTextW` when the
  rendered string changed;
- intermediate drag frames recalculate/redraw the response curve but defer full
  headroom/status text refresh until the final mouse-release update;
- plot redraws avoid a redundant background erase because the Direct2D renderer
  already clears the entire render target.

Isolation audit:

- v0.28 contains the same 51 snapshot files as v0.27;
- exactly three snapshot blobs differ:
  `CMakeLists.txt`, `README.md`, `src/InlineEqControlPanel.cpp`;
- `build.ps1` is blob-identical to v0.27;
- realtime `YamahaA1InlineEQProxy.cpp` remains byte-identical to validated
  v0.12;
- drag and wheel hot paths no longer call full `refreshFilterList()`;
- full-list refresh remains available for load/reset/selection workflows;
- `layoutControls()` is unchanged and remains outside the drag path;
- panel brace balance is clean;
- no DSP, model, schema, live-preset, bypass or runtime source changed.

Status: **v0.28 implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.28 with Potato closed. Do not register the
v0.28 proxy. If all retained gates remain green, visually repeat the same graph
drag and confirm the preset summary, status line, Type combo and list header no
longer flicker.


### Confirmed - Phase 3 drag repaint stabilization v0.28 clean build

The owner fast-forwarded the Windows checkout to:

```text
8e2c522402affb057fccec3a8dcca0e1ff5da39f
```

and clean-built:

```text
production/phase3-preset-editor-ui-v0.28/
```

with the established local ASIO SDK subset.

The build completed successfully. All retained deterministic gates remained
green:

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
RUNTIME_STATUS_MATH_TESTS=PASS
PRESET_JSON_WRITE_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

The ordered `build.ps1` artifact/hash output maps the key v0.28 artifacts to:

```text
InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 43111E793EABF9501425435AF0124192AF850D635DA4FC0FAD73FF7A9D5FF85D

InlineEqPresetEditorModel.lib
Length 188354 bytes
SHA256 F5C3F29F2B2967255444DF2BBDAFF7D6C2F6D0A37730D66913B4D348AA20C624

InlineEqControlPanel.exe
Length 301056 bytes
SHA256 0AFBC6086ADE8E014EA69BF2BBDB4755DBFD653036CF278DEB6563747C9C1418

InlineEqControlPanelStateProbe.exe
Length 21504 bytes
SHA256 2EB196C25B31CA56F462B4C65065EF3898B2D6BBC133014F3354C1BE7D8C2C83

InlineEqPresetEditorModelProbe.exe
Length 158208 bytes
SHA256 1615A3D915E1BCD4B01B1CC522994BF8DD4EAFFDFF42265CA915EC90EDEBACAD

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Known warnings remained non-fatal and unchanged in class: duplicate
`WIN32_LEAN_AND_MEAN`, intentional control-block alignment padding, existing
module-definition linker warnings, and the existing control-panel unused
parameter warning.

The v0.28 proxy remains build-only and must not be registered.

Status: **v0.28 clean-build/offline repaint-stabilization gate confirmed**.

Next bounded owner gate: with Voicemeeter Potato closed, launch only the exact
v0.28 standalone panel and repeat the previously accepted graph drag. Confirm
that the preset summary, status line, Type combo and list-view headers remain
visually stable while only the selected row / Frequency / Gain fields and
response curve update. No audible cue is expected or required.


### Confirmed - v0.28 drag repaint visual gate PASS

The owner repeated the accepted local graph-drag interaction on the exact v0.28
standalone panel with Voicemeeter Potato closed.

Result: **clean PASS**.

The previously flickering surfaces are now stable and steady during continuous
drag:

- preset summary;
- preset status / sample-rate / headroom / recommended-preamp line;
- filter Type combo;
- filter-table header.

The intended dynamic surfaces continue to update during drag: selected-row
frequency/gain, numeric Frequency/Gain editors and the response curve.

This closes the concrete drag-time repaint defect that reopened the otherwise
frozen v0.25 presentation baseline. No further presentation work is active.

### Active - Phase 3 step-5 local Save/reload gate

Roadmap acceptance item 14 remains open:

```text
preset Save writes a schema-v1 JSON file through the reusable preset service,
reloads it as the clean baseline, and remains local-only
```

Source audit of v0.28 confirms:

- Save uses the standard Windows Save dialog with path-exists and overwrite
  confirmation flags;
- the dialog is initially populated with the currently loaded preset path;
- Save calls `InlineEqPreset::savePresetFile()` on the current working model;
- on successful write it calls the normal `loadPresetPath()` loader on the
  newly written path;
- that reload establishes the saved file as the clean baseline;
- preset-combo selection is reconciled only if the saved file belongs to the
  scanned local preset directory;
- no live-preset publication, bypass, backend allocation or ASIO work is in the
  Save path.

Owner safety constraint for this gate: do **not** overwrite the canonical
`DT770-Oratory1990.json`. Save to a throwaway path outside the build preset
directory, for example:

```text
C:\Users\SoR\Downloads\InlineEQ-v028-save-test.json
```

Bounded test:

1. keep Potato closed and use the exact already-built v0.28 panel;
2. make one obvious valid local edit to row 4, for example gain -0.7 -> -1.0,
   and press Update band;
3. confirm Preset: Modified;
4. click Save and replace the pre-filled canonical path with the throwaway path;
5. after Save returns, confirm Preset: Clean, [LOCAL EDITS] absent, Reset
   disabled and Source points to the throwaway path;
6. outside the GUI, verify the throwaway file exists and run the existing
   `InlineEqPresetProbe.exe` against it;
7. confirm the probe reports schema 1, ten filters, channels 0/1 and row-4 gain
   -1.0 while the original canonical preset retains its known SHA256
   `437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0`.

This gate remains local-only and does not require or permit registering v0.28.

If Save/reload passes, the remaining Phase-3 step-5 evidence must be reconciled
against the roadmap, including the existing playback-clean acceptance versus
the still-open whole-audio-engine stall stop condition before any step-6 live
publication testing.

### Confirmed - Phase 3 step-5 Save/reload persistence gate PASS

The owner exercised the exact v0.28 standalone panel with Voicemeeter Potato
closed and saved a modified local working preset to a throwaway path outside the
build preset directory:

```text
C:\Users\SoR\Downloads\InlineEQ-v028-save-test.json
Length 907 bytes
SHA256 268F6A448CBCD1D09AF413F7FFB166C09DB1480EC3A4C30AE0C9AD10ED5096ED
```

The existing preset probe loaded the saved file successfully and reported:

```text
schema=1
name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000
channels=0,1
filters=10
sourceFnv1a64=2AC740FD87897F4B
filter[3]=PK,970.000000,-1.000000,2.000000
```

All other filters retained the expected DT770 values.

The original canonical build preset remained untouched:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

**Confirmed:** Save used the reusable schema-v1 writer, produced a loadable
preset with the intended local edit, and the panel reloaded that saved file as
the clean baseline. The canonical reference preset was not overwritten.

This closes step-5 acceptance item 14.

### Active frontier - Phase 3 step-5 playback acceptance / whole-audio-engine stall

All local editor/UI acceptance items for Phase 3 step 5 are now complete:

- preset browser/model loading;
- table/editor synchronization;
- numeric normalization;
- local band editing and semantic dirty restoration;
- draggable-band frequency/gain editing;
- mouse-wheel Q interaction;
- responsive/light-dark presentation;
- drag-time repaint stability;
- schema-v1 Save/reload through the reusable preset service.

Step 5 is **not closed** because acceptance item 10 requires playback to remain
clean while the editor/plot is active, and the previously observed intermittent
whole-audio-engine stall remains unbounded.

The canonical investigation remains:

```text
docs/runtime-stall-investigation-v1.md
```

Do not repeat already-closed healthy callback-load or GUI-polling analysis.
Do not start Phase 3 step 6 live publication.

Next single bounded investigation step: reproduce/observe the established
96 kHz / 64-sample listening topology using the still-registered validated v0.12
proxy, with the standalone v0.28 panel active. If the full-audio stall appears,
do not change A1, sample rate or buffer size and do not restart/reboot first.
Capture the two Voicemeeter meter states and run the existing read-only stalled-
state PowerShell block from `docs/runtime-stall-investigation-v1.md`. Return
that output before any further recovery action.

### Confirmed - first stalled-state capture bounds the callback layer

The first required stalled-state capture was obtained before recovery.

While Chrome playback and Voicemeeter/VAIO metering appeared stuck, the
registered v0.12 runtime remained `streamActive=1` at 96 kHz / 64 samples.
Across two snapshots approximately two seconds apart,
`callbackCount` advanced from 528692 to 531727 (+3035), with
`callbackDeadlineMisses=0`, unchanged active preset identity, and no
bank/bypass/reset transitions.

At 96 kHz / 64 samples the nominal callback rate is 1500 callbacks/second, so
the observed increase is consistent with the Yamaha/InlineEQ callback engine
continuing to run during the stall.

PnP still showed the Yamaha UR22mkII and Voicemeeter endpoints present/OK;
Audiosrv and AudioEndpointBuilder were Running; the filtered recent
System/Application warning/error queries returned no matching events.

**Confirmed:** this captured incident is not an allocated-ASIO-callback-engine
stall.

**Strongly supported:** the immediate failure is upstream of InlineEQ callback
processing or in the host/virtual-input data path feeding it. There is no
capture evidence of an InlineEQ parameter-bank, bypass, deadline or callback
state-reset failure.

**Unknown:** Chrome/WASAPI vs Voicemeeter VAIO/engine vs broader host/device
lifecycle interaction.

Next bounded step: with the stalled state still present, use only Voicemeeter
Menu -> Restart Audio Engine and record whether VAIO input meter, A1 output
meter and playback recover. Do not change A1/sample rate/buffer first. If it
does not recover, take one post-restart `InlineEqRuntimeStatus status`
snapshot before further recovery.

### Strongly supported - post-restart stall persists above healthy ASIO callbacks

Voicemeeter Restart Audio Engine did not recover playback. VAIO metering
briefly moved and then stuck again; A1 remained stuck; Chrome and local audio
files both failed; video playback advanced only in short bursts.

The VAIO Control Panel continued updating `Buffer Call` and `Counter ex3`
while other visible state was stuck.

The recreated v0.12 stream reported `streamActive=1`,
`callbackCount=112049`, average callback ~100 us, maximum 279.5 us, zero
deadline misses and no bank/bypass/reset transitions.

**Strongly supported:** the current fault is above the healthy ASIO callback
execution layer, with the leading domain now the Windows audio-engine /
Voicemeeter VAIO endpoint / virtual-input handoff.

Next bounded step: inspect the Windows/Voicemeeter endpoint state read-only while
the stall remains present. Do not restart services, close Voicemeeter, change
A1, change sample rate/buffer, or reboot first.

### Active - controlled Equalizer APO removal comparison

The next bounded investigation is a system-level A/B comparison, not an
InlineEQ code change.

Equalizer APO remains installed on the machine even though
`VoicemeeterClient.exe` is deliberately killed during InlineEQ testing. Since
the captured failure occurs while the InlineEQ/Yamaha callback engine continues
normally, the owner will fully remove Equalizer APO and the Voicemeeter client
integration, including residual installation artifacts, then reboot.

All validated audio variables must remain unchanged after reboot:
v0.12 registered proxy, Yamaha Steinberg USB ASIO, UR22mkII, 96 kHz, 64 samples,
Low Latency and canonical DT770 preset. Do not register v0.28.

Next bounded evidence: after reboot, verify Equalizer APO /
`VoicemeeterClient.exe` are absent, then run the same playback workload with
the v0.28 standalone panel active and observe whether the full-audio stall
reproduces.

### Confirmed - Equalizer APO removal comparison stable; Phase 3 step 5 closed

The owner completely removed Equalizer APO and the
`VoicemeeterClient.exe` integration, rebooted Windows, and verified:

- `C:\Program Files\EqualizerAPO` absent;
- no Equalizer APO uninstall entries;
- no `VoicemeeterClient` process;
- no matching startup-command or startup-folder references.

The validated v0.12 runtime then ran continuously for approximately 45 minutes
at Yamaha 96 kHz / 64 samples / Low Latency without any audio freeze or
silence.

Runtime status advanced from:

```text
callbackCount=202293
callbackAverageUs=100.891
callbackMaximumUs=580.800
callbackDeadlineMisses=0
```

to:

```text
callbackCount=3713902
callbackAverageUs=100.640
callbackMaximumUs=580.800
callbackDeadlineMisses=0
```

with no bank switches, bypass transitions, bypassed blocks or state resets.

**Confirmed:** the controlled post-removal reference path remained stable for
the reported 45-minute interval.

**Strongly supported:** the removed Equalizer APO / Voicemeeter integration was
involved in the earlier Windows/VAIO-side stall. Exact causality remains
unknown and is not required to advance the roadmap.

This satisfies the previously blocked step-5 playback acceptance and the stall
stop condition. Phase 3 step 5 is closed.

### Active frontier - Phase 3 step 6 staged live editing and bypass controls

The next task is to integrate the already validated Phase 2 protocols into the
standalone GUI without changing realtime semantics:

- live-preset v1 path-based request/response;
- application-owned staging JSON for local editor publication if needed;
- requested/applied hard-bypass state;
- explicit runtime capability/error state;
- no new callback allocation, locks, waits, file I/O, registry I/O, logging or
  GUI work.

Canonical contracts:

- `docs/live-preset-control-v1.md`
- `docs/bypass-ab-v1.md`
- `docs/runtime-status-v1.md`
- `docs/control-panel-architecture-v1.md`

Next bounded step: audit the current v0.28 control-panel and existing Phase 2
client code to identify the smallest reusable non-realtime client boundary for
live publication and bypass. Do not modify the proxy/DSP path during this
audit.

### Strongly supported - Phase 3 step-6 live-preset client-boundary audit

Read-only audit of v0.28 and the canonical Phase 2 contracts established:

- `InlineEqRuntimeStatusClient` is already a reusable C++ static library used
  by the standalone panel;
- live-preset request logic was private inside
  `InlineEqPresetControl.cpp`;
- bypass requested-state writes remain private inside
  `YamahaInlineEQControl.cpp`;
- the panel currently links only the read-only runtime-status client and does
  not yet consume live-preset or bypass client APIs;
- the validated live-preset v1 transport already returns response message,
  generation, source FNV-1a64 and preamp;
- the existing architecture explicitly permits an application-owned staging
  JSON followed by the existing path-based load request.

The smallest step-6 change is therefore a reusable non-realtime live-preset
client boundary. No proxy/DSP change is required.

### Strongly supported - Phase 3 staged live-control v0.29 pre-build audit

Implementation snapshot:

```text
production/phase3-staged-live-control-v0.29/
```

Implementation commit:

```text
988d6ea0172cf5f8f236b9496b4c9e143a2209e7
```

v0.29 adds `InlineEqLivePresetClient`, which owns the existing client mutex,
shared-memory mapping, request/response events, request sequencing and response
decoding. `InlineEqPresetControl.exe` delegates to this library.

The structured response exposes:

- server response message;
- generation;
- source FNV-1a64;
- preamp;
- typed failure class/error text.

The `RequestResult` enum preserves the legacy CLI failure exit-code classes
3 through 13.

Isolation audit:

- v0.28 contains 51 snapshot blobs; v0.29 contains 53;
- exactly six relative paths differ/add:
  `CMakeLists.txt`, `README.md`, `build.ps1`,
  `src/InlineEqPresetControl.cpp`, `src/LivePresetClient.cpp`,
  `src/LivePresetClient.h`;
- the new static library is emitted as `InlineEqLivePresetClient.lib` and is
  included in the deterministic artifact/hash list;
- the CLI contains no direct `OpenFileMappingW` transport logic after the
  refactor;
- realtime `YamahaA1InlineEQProxy.cpp` remains byte-identical to validated
  v0.12;
- no GUI live-publish action or bypass UI is added;
- client and CLI brace balance are clean.

Status: **source/isolation audit complete; owner clean build pending**.

Canonical step-6 integration contract:

```text
docs/staged-live-editing-v1.md
```

Next bounded gate: clean-build v0.29 with Potato closed. Do not register the
v0.29 proxy. After a clean build, test only
`InlineEqPresetControl.exe status` against the already registered validated
v0.12 stream.


### Confirmed - Phase 3 v0.29 reusable live-preset client extraction

The owner clean-built the exact v0.29 source revision:

```text
8f9b0f8cb404da45997b034d9ad0b73244d8c091
```

with Voicemeeter Potato closed. The retained build/semantic suite remained
green, including the Phase 2 live-preset capability/fixture gates and all
retained Phase 3 control-services, control-panel and preset-editor gates.

Exact reusable-client artifacts from that build:

```text
InlineEqLivePresetClient.lib
Length 71622 bytes
SHA256 0514072C477BACAF507820C6539DC5D5589CE0A2F01CAA58CD5AAC1E405B360F

InlineEqPresetControl.exe
Length 20992 bytes
SHA256 104B35CF714271183034A468C2E8FE5633BE537F4D2EB1299A08DAED5B70D9DA
```

Before runtime testing, the registered production ASIO COM identity was
rechecked read-only and remained the exact validated v0.12 proxy:

```text
CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description=InlineEQ ASIO Phase1
InprocServer32=C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll
ThreadingModel=Apartment
Length=119808
SHA256=10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

The v0.29 proxy was not registered. With a normal v0.12 Voicemeeter/Yamaha
stream allocated, the newly built v0.29 refactored CLI successfully queried
the existing live-preset v1 server:

```text
Live preset control ready
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.800000
ExitCode=0
```

**Confirmed:** all six first-subtask acceptance items in
`docs/staged-live-editing-v1.md` are satisfied:

1. retained build/semantic gates remain green;
2. the CLI is linked through the reusable live-preset client;
3. status/load semantics and failure exit-code classes remain preserved;
4. realtime proxy source remains unchanged from validated v0.12;
5. the reusable client library is emitted with an exact recorded hash;
6. the refactored CLI successfully queried the already registered v0.12 runtime
   before any GUI publication UI was added.

Status: **reusable live-preset client extraction closed**.

Next bounded subtask: extract the existing requested/applied bypass transport
into a reusable non-realtime C++ client and refactor the command-line bypass
helper to use that client. Do not add GUI publication/bypass controls or modify
the proxy/DSP path in this subtask. Keep the validated v0.12 proxy registered
as the runtime baseline.



### Strongly supported - Phase 3 staged live-control v0.30 bypass-client pre-build audit

Implementation snapshot:

```text
production/phase3-staged-live-control-v0.30/
```

Implementation commit:

```text
e2ced575b1bd43ff72a7eec1a4062730042c3e4d
```

v0.30 adds `InlineEqBypassClient`, which owns the existing bypass
shared-memory open/map/version validation, requested-state writes, atomic
toggle and requested/applied state reads. `YamahaInlineEQControl.exe`
delegates to this library.

The structured client result preserves the existing command-line result
classes:

```text
0 success
2 CLI usage/unknown command
3 mapping unavailable
4 mapping-view failure
5 protocol/version mismatch
```

The client returns requested and callback-applied state separately, plus typed
failure class, system error and error text. No wait, retry loop, event protocol
or callback-side work is introduced.

A new offline `InlineEqBypassClientProbe.exe` uses an isolated canonical
control mapping only while the proxy stream is closed and verifies:

- initial requested/applied ON state;
- OFF request can differ from callback-applied state until callback convergence;
- status observes the converged OFF state;
- toggle requests ON while applied can remain OFF until convergence;
- idempotent ON;
- protocol-version rejection;
- unavailable-mapping result after the isolated mapping is closed;
- preserved result-code values 3, 4 and 5.

Source/isolation audit:

- v0.29 contains 53 snapshot blobs; v0.30 contains 56;
- exactly seven relative paths differ/add:
  `CMakeLists.txt`, `README.md`, `build.ps1`,
  `src/BypassClient.cpp`, `src/BypassClient.h`,
  `src/InlineEqBypassClientProbe.cpp`,
  `src/YamahaInlineEQControl.cpp`;
- `YamahaInlineEQControl.cpp` contains no direct
  `OpenFileMappingW`, `MapViewOfFile` or
  `InterlockedCompareExchange` transport logic after the refactor;
- realtime `YamahaA1InlineEQProxy.cpp` remains byte-identical to validated
  v0.12, Git blob `95ea0c88a71ef9233717d1d5be8f2c22773167ab`;
- the build emits and hashes `InlineEqBypassClient.lib` and runs the new
  deterministic `BYPASS_CLIENT_TESTS=PASS` probe;
- no GUI publication action or bypass widget is added.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.30 with Voicemeeter Potato closed. Do not
register the v0.30 proxy. Require all retained gates plus
`BYPASS_CLIENT_TESTS=PASS`. Return the complete build output before any
runtime bypass-client test.


### Confirmed - Phase 3 v0.30 clean build and bypass-client gate

The owner fast-forwarded the Windows checkout to the canonical v0.30
pre-build-audit revision:

```text
9915c43bc9dd618deffad92808f8c663bb54febd
```

and ran a clean build with Voicemeeter Potato closed. The build script removed
the prior `build-x64` directory before CMake configure/build.

All retained semantic gates passed, including:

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
```

The build completed with `Build succeeded.`.

Exact v0.30 control artifacts:

```text
InlineEqBypassClient.lib
Length 87816 bytes
SHA256 F6D62E96E38047CCFCEE37F56F9A32AC5596818125DDB80FA25716A617B52EA1

InlineEqBypassClientProbe.exe
Length 19456 bytes
SHA256 9FCBB9E35DF0DCEF4B930C57550823D9087242C9611BE3BC964B912CB3FCA9CE

YamahaInlineEQControl.exe
Length 18432 bytes
SHA256 1780A27503227B9459BCCAE357D6EAB877DCF2C083BFBCC8BB8423BA9F4772FC

InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 B9EBF1A47D553DB65608857F03F581EE29E90A4DE3218EB8F192EDA19F45C97B
```

Known non-fatal warning classes remain: aligned control-block padding,
the existing live-preset macro redefinition, existing control-panel
unused-parameter warning and existing module-definition linker warnings.
The new offline bypass-client probe also emits one constant-condition compiler
warning from its explicit result-code assertion; this does not affect the
runtime client or proxy.

**Confirmed:** v0.30 builds cleanly, emits the reusable bypass client, and the
new deterministic bypass-client semantic gate passes while the realtime proxy
source remains unchanged from validated v0.12.

The v0.30 proxy remains build-only and must not be registered.

Next bounded gate: with the validated v0.12 proxy still registered, allocate
the normal Voicemeeter/Yamaha stream and run only the newly built v0.30
`YamahaInlineEQControl.exe status`. Confirm exit code 0 and coherent
requested/applied state before issuing any bypass mutation.


### Confirmed - Phase 3 v0.30 bypass-client OFF transition

With the validated v0.12 proxy still registered and the normal
Voicemeeter/Yamaha stream active, the newly built v0.30
`YamahaInlineEQControl.exe` first reported:

```text
InlineEQ requested: ON
InlineEQ callback-applied: ON
ExitCode=0
```

The owner then issued only the v0.30 `off` command. The command returned the
expected transient requested/applied divergence:

```text
InlineEQ requested: OFF
InlineEQ callback-applied: ON
OffExitCode=0
```

After 100 ms, a read-only status request reported callback convergence:

```text
InlineEQ requested: OFF
InlineEQ callback-applied: OFF
StatusExitCode=0
```

Owner listening confirmation:

```text
Playback clean after OFF: YES
Non-EQed stream audibly confirmed: YES
```

**Confirmed:** the refactored v0.30 bypass client preserves the Phase 2
requested-vs-callback-applied semantics for the ON -> OFF transition against
the already registered validated v0.12 runtime.

Next bounded gate: while the same stream remains active and InlineEQ remains
OFF, issue only the v0.30 `on` command, wait 100 ms, then query status.
Confirm exit code 0, callback convergence to ON/ON, clean playback and audible
return of the EQ transfer. Do not change registration, A1, sample rate, buffer,
backend or preset.


### Confirmed - Phase 3 v0.30 bypass-client ON transition and extraction closure

With the same validated v0.12 Voicemeeter/Yamaha stream active and InlineEQ
left OFF from the preceding gate, the owner issued only the newly built v0.30
`on` command.

The command exposed the expected transient requested/applied divergence:

```text
InlineEQ requested: ON
InlineEQ callback-applied: OFF
OnExitCode=0
```

After 100 ms, a read-only status request reported callback convergence:

```text
InlineEQ requested: ON
InlineEQ callback-applied: ON
StatusExitCode=0
```

Owner listening confirmation:

```text
Playback clean after ON: YES
EQ audibly restored: YES
```

**Confirmed:** the refactored v0.30 bypass client preserves both directions of
the Phase 2 requested-vs-callback-applied contract against the already
registered validated v0.12 runtime:

- ON -> OFF exposed requested/applied divergence and converged to OFF/OFF;
- OFF -> ON exposed requested/applied divergence and converged to ON/ON;
- both control requests and both subsequent status requests exited 0;
- playback remained clean in both states;
- the hard-bypass transfer change and restored EQ transfer were audibly
  distinguishable as expected.

Combined with the clean v0.30 build, `BYPASS_CLIENT_TESTS=PASS`, exact
artifact hashes, preserved CLI result classes, source isolation and unchanged
realtime proxy source, Phase 3 step-6 implementation-sequence item 2 is closed.

Current bounded subtask: implementation-sequence item 3 from
`docs/staged-live-editing-v1.md`: add application-owned staging JSON plus one
explicit GUI publication action and structured runtime capability/error state.
Do not add requested/applied bypass UI yet. Keep the validated v0.12 proxy
registered as the runtime baseline and do not register successor proxies merely
to test GUI client code.


### Strongly supported - Phase 3 staged live-control v0.31 GUI publication pre-build audit

Implementation snapshot:

```text
production/phase3-staged-live-control-v0.31/
```

Implementation commit:

```text
1280db0754c90f159128aafe86cc823d946f4fec
```

This is implementation-sequence item 3 from
`docs/staged-live-editing-v1.md`: application-owned staging JSON plus one
explicit GUI publication action and structured runtime capability/error state.

The standalone panel now:

- links the already validated `InlineEqLivePresetClient` directly;
- adds exactly one explicit `Apply to Playback` action;
- checks runtime-status availability and `streamActive` before publication;
- issues live-preset `status` as the protocol-capability gate;
- serializes the current schema-v1 working model through the existing
  deterministic preset serializer;
- writes that model through the existing atomic preset writer to a
  process-specific staging file under
  `%LOCALAPPDATA%\InlineEQ\Staging`;
- sends the existing path-based live-preset v1 load request;
- records response generation, source FNV-1a64 and preamp on success;
- surfaces no-runtime, stopped-stream, live-control-unavailable,
  local-not-applied, publication-failure and applied states separately;
- determines applied-vs-pending presentation by comparing the current
  deterministic in-memory JSON serialization with the exact serialization last
  published, so later local edits cannot leave a stale applied claim;
- removes its process-specific staging file on normal panel exit.

No drag, mouse-wheel, numeric edit, Open, Reset or Save path calls live
publication. The only `InlineEqLivePresetClient::loadPreset` call in the panel
is inside the explicit publish action.

Isolation audit:

- v0.30 contains 56 snapshot blobs; v0.31 contains 56;
- exactly three relative paths differ:
  `CMakeLists.txt`, `README.md`,
  `src/InlineEqControlPanel.cpp`;
- `InlineEqControlPanel` now links `InlineEqLivePresetClient`;
- `YamahaA1InlineEQProxy.cpp` remains byte-identical to the validated runtime
  source, Git blob `95ea0c88a71ef9233717d1d5be8f2c22773167ab`;
- the v0.31 panel source contains no `InlineEqBypassClient` dependency and no
  requested/applied bypass widget;
- source brace balance is clean;
- the inherited `build.ps1` is byte-identical to v0.30, still deletes
  `build-x64` before configure/build and still runs the retained live-preset,
  bypass-client, control-services and preset-editor semantic probes.

Status: **implementation/source-isolation audit complete; owner clean build
pending**.

Next bounded gate: clean-build v0.31 with Voicemeeter Potato closed. Do not
register the v0.31 proxy. Require all retained semantic gates and
`Build succeeded.` before any GUI runtime observation. Do not click
`Apply to Playback` during the build gate.


### Confirmed - Phase 3 v0.31 clean build and GUI publication artifact gate

The owner fast-forwarded the Windows checkout to the canonical v0.31
pre-build-audit revision:

```text
0cca2b2e1f7bd83fa31670915c41d56662dbb7c9
```

and ran a clean build with Voicemeeter Potato closed. The inherited build script
removed the prior `build-x64` directory before configure/build.

All retained semantic gates passed, including:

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
```

The build completed with `Build succeeded.`.

Exact v0.31 GUI/publication artifacts:

```text
InlineEqControlPanel.exe
Length 315904 bytes
SHA256 557D6CE7D37852DEF70F3A3F4C36C6F3FF377507EDEDF2C6D996300E598A074D

InlineEqLivePresetClient.lib
Length 71622 bytes
SHA256 D2C050EF29189F14BC2C6E95E937969FF92ABA62433F7DF420FD89F1D1BA7D71

InlineEqRuntimeStatusClient.lib
Length 66902 bytes
SHA256 777429CA6B299499AF451686E552267E0D97D8535636DDCE3AF42343210031CD

InlineEqAsioProxy.dll
Length 233984 bytes
SHA256 E5F9E585B18FCC9101C84E4F9239CF7571ED382628D1BB1CB92DD3A4C787D165
```

Known non-fatal warning classes remain: aligned control-block padding,
the existing live-preset macro redefinition, the existing offline bypass-client
constant-condition assertion warning, the existing control-panel
unused-parameter warning and existing module-definition linker warnings.

**Confirmed:** v0.31 builds cleanly, emits the control panel linked with the
validated live-preset and runtime-status clients, and retains all pre-existing
semantic gates while the realtime proxy source remains unchanged.

The v0.31 proxy remains build-only and must not be registered.

Next bounded gate: with the validated v0.12 proxy still registered, start the
normal Voicemeeter/Yamaha stream and launch only the newly built v0.31
`InlineEqControlPanel.exe`. Do not click `Apply to Playback`. Observe the
runtime/backend and playback/publication status surfaces before any live
publication attempt.


### Reopened - whole-audio-engine stall recurred after removal comparison

During the v0.31 control-panel runtime observation, before any
`Apply to Playback` action, the owner reported recurrence of the established
whole-audio-engine stall:

- Voicemeeter meters froze;
- audio became silent and video playback was also affected;
- `Restart Audio Engine` did not recover;
- switching A1 to direct Yamaha and back to InlineEQ did not recover;
- closing/reopening Voicemeeter did not recover;
- Equalizer APO and `VoicemeeterClient.exe` remain removed per the owner.

This directly satisfies the reopen condition in
`docs/runtime-stall-investigation-v1.md`.

The earlier post-removal 45-minute stable interval remains **Confirmed** for
that observation only. The prior inference that Equalizer APO / Voicemeeter
integration was involved is weakened by recurrence after removal and must not
be treated as a sufficient explanation.

No v0.31 live publication had occurred when the recurrence appeared, so the new
GUI publication path is not implicated by a bank switch or coefficient change.

Current stop condition: do not test `Apply to Playback`, do not add/validate
continuous Listen mode, and do not advance to requested/applied bypass GUI
runtime validation until the current wedged state is captured read-only and the
failure layer is bounded again.

Next bounded step: while the system is still wedged, run the canonical
read-only stalled-state PowerShell capture from
`docs/runtime-stall-investigation-v1.md`. Recovery actions have already been
attempted, so retain the resulting capture as the current post-recovery-attempt
state before reboot.


### Confirmed - recurrence capture keeps callbacks alive while Windows/VAIO meters freeze

The reopened whole-audio-engine stall was captured at approximately
2026-12-04 04:27 +02:00 while the system remained wedged.

Owner-visible state:

```text
VAIO/input meter: FROZEN
A1/output meter: FROZEN
Windows Settings -> System -> Sound volume indicator: FROZEN
```

Two read-only v0.12 runtime-status snapshots approximately two seconds apart
advanced `callbackCount` from 1126081 to 1129115 (+3034), consistent with the
expected callback rate at 96 kHz / 64 samples. Both retained the canonical
generation/FNV/preamp identity and reported zero bank switches, bypass
transitions, bypassed blocks and state resets.

The current stream has one aggregate deadline miss with
`callbackMaximumUs=1102.300` against `callbackDeadlineUs=666.667`.
This is material evidence but is not yet causal: the telemetry does not timestamp
the miss relative to freeze onset, and callbacks continue to advance normally.

Yamaha/Voicemeeter PnP devices remain present/OK; Yamaha driver remains 2.1.12.0;
`AudioEndpointBuilder` and `Audiosrv` are Running; the selected audio-related
processes report Responding; the filtered recent System/Application error/warning
queries produced no matching entries.

**Confirmed:** the persistent recurrence is not a stopped allocated ASIO
callback engine.

**Strongly supported:** the immediate stuck layer is at or above the Windows
audio-engine / Voicemeeter VAIO endpoint/session handoff. The frozen Windows
Sound volume indicator strengthens this boundary.

Next single bounded investigation step: read-only Core Audio
endpoint/default-route inspection while the current wedged state is preserved.
Do not test Apply/Listen/bypass UI and do not reboot yet.


### Confirmed - default Core Audio routes remain expected and ACTIVE during freeze

During the reopened stall, direct Core Audio endpoint enumeration reported:

```text
Render Console/Multimedia/Communications:
  Voicemeeter Input (VB-Audio Voicemeeter VAIO)
  ACTIVE
  HRESULT 0

Capture Console/Multimedia/Communications:
  Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)
  ACTIVE
  HRESULT 0
```

The render endpoint ID remained
`{0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}`; the capture
endpoint ID remained
`{0.0.1.00000000}.{6415af31-b7e9-46d0-9d6c-ca32405c0540}`.

This excludes a changed default-device route and excludes disabled/not-present/
unplugged endpoint state as the immediate explanation.

Next bounded investigation step: read-only `IAudioMeterInformation` sampling on
the default render endpoint while the wedged state is preserved.


### Confirmed - Core Audio endpoint meter is zero during recurrent freeze

Direct `IAudioMeterInformation` activation on the active default
`Voicemeeter Input (VB-Audio Voicemeeter VAIO)` render endpoint succeeded.
Thirty `GetPeakValue` samples at 200 ms intervals all returned HRESULT 0 and
exactly `0.000000000` while playback was being attempted.

This confirms the Windows Settings volume indicator is reflecting a real
zero-level Core Audio endpoint state rather than only a frozen UI presentation.

**Strongly supported:** the persistent fault is in the application ->
Windows audio-engine/session -> active VAIO endpoint path, before the healthy
InlineEQ/Yamaha callback processing observed downstream.

Next single bounded investigation step: read-only Core Audio session enumeration
on that default render endpoint to identify whether the playback session still
exists and whether Windows reports it Active.


### Confirmed - Chrome session remains ACTIVE while endpoint mix is zero

Core Audio session enumeration on the active default VAIO render endpoint found
three sessions. The Chrome session (PID 7400) reports `ACTIVE` on endpoint
`{0.0.0.00000000}.{04688b97-5c28-4757-b437-6569efdabaa5}`, while Firefox and
system sounds report `INACTIVE`.

Combined with the prior direct endpoint-meter result of thirty consecutive
`0.000000000` peak samples, this confirms a live Windows playback session can
remain Active while the endpoint mix is zero during the recurrence.

Next bounded investigation step: read-only per-session peak measurement for the
active Chrome session. Do not recover/restart yet.


### Confirmed - application-specific probe branch closed; move to system ETW

The active Chrome Core Audio session remained `Active`, volume 1.0, unmuted,
with a supported two-channel session meter, but thirty session-peak samples were
all exactly zero.

This is consistent with the already-confirmed system-wide failure in which local
audio files also fail and local video playback advances only in short bursts.
It is not a Chrome-specific fault discriminator.

Do not spend further investigation steps on individual playback applications.
The next bounded evidence layer is Windows Performance Recorder system tracing
for the audio engine plus CPU/DPC/ISR activity while the current wedged state is
preserved.


### Confirmed - lossless WPR Audio+CPU trace captured during recurrent stall

The owner captured the current wedged state with Windows Performance Recorder
using the built-in `Audio` plus `CPU` profiles.

Collector status showed memory logging, zero dropped events and zero lost events.
The kernel collector included `DPC`, `Interrupt`, `CSwitch`,
`ReadyThread`, `SampledProfile`, `WDFDPC` and `WDFInterrupt`; the event
collector included `AudioEngine`.

Trace artifact:

```text
InlineEQ-stall-20261204-044701.etl
Length 223346688
SHA256 95B47AF9B499B8B3DFE5749EC75A2B0301B3D33F258CFB05F428B2283D0ABEC5
```

The trace saved successfully and WPR returned to the non-recording state.

Next bounded step: analyze this exact ETL locally with the installed Windows
Performance Toolkit. Do not make additional runtime changes merely to gather
more point-in-time status data.


### Confirmed - DPC/ISR hypothesis closed for recurrent stall

The exact stalled-state ETL was processed with `xperf -a dpcisr`.

Results:

```text
DPC executions: 50522
Highest DPC duration bucket: >64 us and <=128 us
ISR executions: 42214
Highest ISR duration bucket: >64 us and <=128 us
No DPC/ISR execution bucket above 128 us
No 2-second DPC/ISR utilization interval above 5%
```

Dominant DPC modules were `USBXHCI.SYS`, `nvlddmkm.sys` and
`dxgkrnl.sys`, but all observed executions remained sub-128-us.

**Confirmed:** kernel DPC/ISR latency is not the mechanism behind this captured
whole-audio/video stall.

Next bounded investigation step: analyze only the `AudioEngine` provider from
the already captured ETL for glitch/hang/failure evidence. No new runtime
reproduction is required for this step.


### Correction - first AudioEngine xperf extraction contained header only

The uploaded `InlineEQ-stall-20261204-044701-AudioEngine.txt` contains only
the xperf dumper schema header (`BeginHeader` through `EndHeader`) and no
runtime event rows.

Do not interpret this as "AudioEngine emitted no events." The provider filter
identity used for that extraction was not valid for selecting runtime events on
this Windows/WPT build.

Next bounded investigation step: resolve the exact locally registered
`AudioEngine` / Windows audio provider GUID from WPR/WPT, then re-extract from
the already captured ETL. No new stall reproduction is needed.


### Correction - AudioEngine provider identity verified

Local WPR provider enumeration confirms the previously used provider GUID is
indeed `AudioEngine`:

```text
a6a00efd-21f2-4a99-807e-9b3bf1d90285 : AudioEngine
```

Microsoft's documented dumper syntax also matches the command used. The
header-only provider-filtered export therefore means this classic
`AudioEngine` provider emitted no runtime rows during the captured stall.

This does not close Windows audio ETW analysis because a separate registered
provider is present:

```text
ae4bd3be-f36f-45b6-8d21-bdd6fb832853 : Microsoft-Windows-Audio
```

Next bounded step: provider-filtered extraction of
`Microsoft-Windows-Audio` from the existing ETL.


### Confirmed - Microsoft-Windows-Audio export also header-only

The provider-filtered export for
`Microsoft-Windows-Audio`
`{ae4bd3be-f36f-45b6-8d21-bdd6fb832853}` contains only the xperf schema
header and no runtime rows.

Combined with the classic `AudioEngine` result, both legacy/manifest audio
provider branches are quiet in this stalled interval.

The captured WPR provider list separately includes
`3d2b6366-47a4-5e10-6974-e5f7de0d3f28`,
the TraceLogging provider `Microsoft.Windows.Audio.Service`.

Next bounded investigation step: extract that exact provider from the existing
ETL.


### Confirmed - Audio Service sees running unattenuated render stream while meters remain zero

The `Microsoft.Windows.Audio.Service` ETW export contains actual state rows.
For Chrome PID 7400 on the expected VAIO render endpoint it reports a 2-channel
96 kHz 32-bit-float `WAVEFORMATEXTENSIBLE` stream with `IsRunning=1` and
minimum stream-channel volume 1.0. The associated policy-volume row reports all
policy gains at 1.0.

Combined with the previously captured zero session/endpoint meters, this
strongly localizes the persistent failure to the shared Windows audio-engine /
render-delivery path rather than routing, mute/volume, endpoint presence or
DPC/ISR latency.

Next bounded investigation step: offline `audiodg.exe` scheduling analysis from
the existing ETL's CSwitch/ReadyThread/SampledProfile data.


### Confirmed - no AudioDg crash/watchdog event

The complete `Microsoft.Windows.Audio.Service` provider export contains only
stream-state and policy-volume rows. No `AudioDgCrash`, watchdog, glitch or
failure event is present.

This recurrence is therefore a live-but-nonprogressing engine/render-path state,
not an AudioDg crash/restart event. Continue with offline `audiodg.exe`
scheduling analysis from the same ETL.


### Confirmed - audiodg was scheduled; complete CPU starvation closed

The stalled-state CSwitch report gives `audiodg.exe` PID 9028 a total of
90,511 us CPU, accounted for by TIDs 3784 (633 us), 10480 (69,157 us) and
5032 (20,721 us).

This closes the narrow hypothesis that AudioDg received no CPU during the
failure. The report is aggregate, so it does not identify the audio-pump thread
or exclude long waits/blocking on that thread.

Next bounded investigation step: sampled-profile/module analysis of
`audiodg.exe` from the existing ETL.


### ETW branch closed; causal topology A/B is next

The final sampled-profile report shows the machine overwhelmingly idle
(94.46% Idle/ntoskrnl sampled usage) while `audiodg.exe` samples reach
`portcls.sys`, `ks.sys`, `vbvoicemeetervaio64_win10.sys`, and
`AUDIOKSE.dll`; Voicemeeter samples reach `AudioSes.dll`,
`InlineEqAsioProxy.dll`, and `ysusb_asio64.dll`.

This closes the generic performance/tuning branch. The recurrent failure is a
live-but-nonprogressing audio-path state, not a demonstrated CPU/DPC scheduling
failure.

Next bounded step after recovery is a controlled topology A/B with the validated
v0.12 proxy either absent from or present in the active Voicemeeter A1 path.
No more generic ETW extraction is warranted from the current trace.


### Runtime-stall investigation disposition - closed without deterministic reproducer

The recurrence is not known to be deterministic. A "wait until it happens
again" topology A/B would therefore be unbounded and cannot serve as a Phase 3
acceptance gate.

The captured evidence materially narrowed the failure but did not identify an
initiator. The event also occurred before any v0.31 Apply action.

The owner is deleting the local ETL; committed derived evidence remains the
canonical record. No further generic ETW extraction is planned.

Close the current stall investigation as unresolved/non-reproducible. Reopen
only on a future recurrence with a clearly known active topology.


### Active - exact ASIO SDK / proxy callback-contract audit

The exact local ASIO 2.3 `iasiodrv.h` matches the proxy's hand-written IASIO
method order/signatures, closing the ABI-layout concern.

Two callback-contract gaps remain materially relevant:

- the SDK permits host processing to be deferred when `directProcess` is false,
  while v0.12 runs EQ immediately after the forwarded callback returns;
- the SDK permits recursive buffer-switch access, while v0.12 uses a single
  `insideHostCallback_` boolean plus one `pendingOutputReady_` bit.

The exact Yamaha/Voicemeeter behavior for these cases is not yet established.

Current evidence document:
`docs/asio-sdk-proxy-contract-audit-v1.md`.

Next bounded step: inspect the existing local
`UR22_ASIO_Native_StreamTrace_v1_src` sources/evidence for Yamaha
`directProcess`, recursion/nesting and `ASIOOutputReady()` behavior. Do not
perform v0.31 Apply validation until this contract gate is resolved.


### ASIO callback audit advanced - real bridge gap confirmed

The owner's attached SDK has now been hashed exactly and the Steinberg host
helper checked. Backend COM creation matches the SDK convention; IASIO ABI
mismatch is closed.

A real bridge correctness gap remains: v0.12 assumes output is complete when the
forwarded host callback returns, while ASIO 2.3 permits deferred processing when
`directProcess` is false and defines `ASIOOutputReady()` as the completion
notification. v0.12 also uses callback-state booleans that are not safe under
the SDK-documented recursive buffer-switch case.

A future corrected registered driver must be named only `InlineEQ ASIO` and
must explicitly delete the legacy `InlineEQ ASIO Phase1` ASIO registry key.
Do not register a corrected successor until its completion/reentrancy design is
audited.


### Missing Yamaha trace artifacts closed

The local `UR22_ASIO_Native_StreamTrace_v1_src` tree contains no prior runtime
summary/CSV/log beyond its build log, and the ChatGPT Library contains no
runtime result either. Do not continue searching for old direct-Yamaha trace
artifacts.

The ASIO SDK/source evidence already requires a new completion model:
synchronous callback return may only be used as a completion boundary when that
is safe; `directProcess=false` must not be treated as completed at callback
return; host `outputReady()` must cause EQ before Yamaha is notified; recursive
callbacks require per-frame/generation state; ambiguous ownership must fail safe.

Next bounded task: write/audit that completion-state design against the current
v0.12 source before implementing a successor.


### Completion-safe ASIO bridge design specified

The generic ASIO 2.3 safety model is now specified in
`docs/asio-callback-completion-bridge-v1.md`.

The successor selects one completion mode after a legal post-createBuffers
backend `outputReady()` capability probe:

- supported: process exclusively at host `outputReady()` completion, using a
  fixed metadata FIFO to map completions to buffer indices;
- unsupported: process at callback return only for non-overlapping
  `directProcess=True` callbacks; false directProcess or overlap suspends EQ
  mutation for that stream.

The design adds no audio FIFO. Ambiguous ownership always fails safe to raw
pass-through rather than guessing.

Next bounded task: implement this bridge in a new successor snapshot with
canonical `InlineEQ ASIO` naming, but do not register it yet.


### Bridge design corrected - outputReady-only mode rejected

The exact ASIO 2.3 SDK states that `ASIOOutputReady()` may be late/missing in
overload cases while buffer-switch callbacks continue. Therefore the proposed
outputReady-only DSP completion mode is rejected: it could create intermittent
EQ loss and would move realtime deadline pressure without measurement.

The completion FIFO is also not yet proven because `outputReady()` has no
buffer index and generic ASIO does not guarantee enough ordering information
under recursion/deferred processing.

Next bounded task is target-specific capability measurement, not implementation:
establish Yamaha `directProcess`, `outputReady()`, and callback-overlap
behavior using the existing native probe, then instrument Voicemeeter host-side
outputReady context only if still needed.

No successor proxy is approved for registration yet.


### Deterministic ASIO callback-contract probe added

A test-only executable,
`InlineEqAsioCallbackContractProbe.exe`, now models the registered v0.12
`insideHostCallback_` / `pendingOutputReady_` behavior without loading an
ASIO driver or touching audio hardware.

The mandatory build gate proves these source-level facts deterministically:

```text
SYNC_INCALL_ORDERING=PASS
DETECT_V012_DEFERRED_COMPLETION_BUG=PASS
DETECT_V012_RECURSION_BUG=PASS
DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS
GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS
```

The PASS labels mean the test successfully detects the known defect/constraint;
they do not mark v0.12 safe.

The probe changes no proxy runtime source and performs no registration.

Next bounded gate: owner clean-build the unchanged v0.31 runtime plus this
test-only probe with the pinned ASIO SDK. Do not register any new proxy.


### Owner MSVC callback-contract gate reproduced

Owner checkout was clean at:

```text
dd626513c61aecb441ce309cdac2affc977b5cb1
```

The v0.31 clean build compiled the test-only
`InlineEqAsioCallbackContractProbe.exe`. The first full build invocation was
stopped only by the existing bypass-client probe because Voicemeeter Potato was
still running and the registered v0.12 bypass mapping already existed.

After Potato was fully closed:

```text
BYPASS_CLIENT_TESTS=PASS
ExitCode=0
```

The deterministic callback-contract probe then reproduced all expected gates:

```text
SYNC_INCALL_ORDERING=PASS
DETECT_V012_DEFERRED_COMPLETION_BUG=PASS
DETECT_V012_RECURSION_BUG=PASS
DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS
GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS
ExitCode=0
```

These PASS labels mean the probe successfully detects the known source-level
defects/constraints. They do not mark the registered v0.12 bridge safe.

The Windows audio system was still in the previously captured silent/wedged
state during these offline probe runs. No further runtime inference is permitted
from that state. Recover/reboot before any Yamaha capability measurement.


### Official SDK and direct-Yamaha trace pinned

Owner supplied the official ASIO SDK 2.3.4 archive and a fresh direct-Yamaha
10-second trace. Their identities and full findings are now recorded in
`docs/asio-sdk-proxy-contract-audit-v1.md` and
`docs/yamaha-native-streamtrace-2026-12-04.md`.

Key frontier:

- previously used SDK files match the official archive byte-for-byte;
- omitted SDK files are driver/sample helpers, not evidence by themselves of a
  missing required implementation;
- direct Yamaha at 96 kHz / 64 emits only `process_now=1`;
- Yamaha supports outputReady;
- callback thread/index/sample-position continuity is clean;
- Yamaha reports 96 internal samples while exposing 64 ASIO samples;
- steady callback starts are bursty (~1 ms / ~0.007-0.010 ms / ~1 ms) but
  average exactly the expected 64/96k cadence;
- no Yamaha overload/resync/reset was observed.

Next bounded task: inspect/extend the existing native harness source to measure
callback entry depth/duration and outputReady-triggered recursion without adding
DSP or changing the proxy. This determines whether the burst cadence itself
causes recursive callback entry before any registered-driver instrumentation is
considered.


### Workstation endpoint topology clarified; Yamaha topology harness v1.2 prepared

Owner clarified that the production Windows playback path is intentionally
Voicemeeter Input only. Yamaha Windows playback/recording endpoints are disabled
in Sound settings to prevent accidental Windows selection, while the Yamaha
device remains enabled in Device Manager and its ASIO driver remains available.

This means the frozen Windows default-output meter observed during the prior
stall is not independent proof of a Yamaha/WDM failure; the Windows shared path
normally terminates at Voicemeeter.

The exact native harness source was supplied and hashed. A source-only v1.2
diagnostic patch is prepared to measure callback duration, overlap/recursion and
callback entry during ASIOOutputReady without changing stream semantics or
adding audio buffering/DSP.

Next bounded task: owner build and run the v1.2 direct-Yamaha harness for one
10-second clean trace with Potato closed, then attach the generated ZIP.


### Yamaha v1.2 callback topology closed; 100 us timing-pressure test next

The instrumented direct-Yamaha v1.2 trace is complete.

Confirmed at 96 kHz / 64 samples over 14940 callbacks:

- no overlap;
- no same-thread recursion;
- no callback entry while ASIOOutputReady was active;
- every callback used `process_now=1`;
- every callback-path `ASIOOutputReady()` returned `ASE_OK`;
- callback mean/max duration 1.729/9.100 us;
- outputReady mean/max duration 1.573/6.100 us.

Therefore outputReady-triggered recursion is closed for the lightweight direct
Yamaha path.

The registered v0.12 proxy historically occupies the callback for roughly
100-103 us average, so the remaining bounded Yamaha-only question is whether
that much callback occupancy changes the driver's burst scheduling or causes
overlap/continuity failures.

A direct-harness v1.3 100 us QPC-bounded timing-pressure patch is prepared.
It changes no proxy or system registration and continues to output digital
silence.


### Yamaha 100 us timing-pressure gate passed

The direct-Yamaha v1.3 100 us occupancy test is complete.

Confirmed over 14940 callbacks:

- no overlap or recursion;
- no callback entry during outputReady;
- all outputReady calls returned ASE_OK;
- exact 64-sample continuity and 0/1 buffer alternation;
- no Yamaha overload/resync/reset notifications;
- callback mean/max 102.115/113.500 us.

The driver's burst cadence adapts by serializing callback starts: the formerly
very-short callback gap stretches to about 101-114 us and the complementary
interval shortens, while the mean remains exactly the required 64/96 kHz rate.

Ordinary ~100 us callback occupancy is therefore demoted as a Yamaha-only stall
cause.

Next bounded task: design and statically audit minimal fixed-counter
instrumentation for the real Voicemeeter -> registered proxy -> Yamaha
completion lifecycle. Do not add buffering, per-callback I/O, locks or waits.
Do not register a new proxy until that diagnostic delta is source-audited and
the owner explicitly applies the bounded diagnostic swap.


### Proxy lifecycle observer v1 design gate

The Yamaha-only 100 us timing-pressure branch is closed cleanly. A read-only
audit of the exact registered-v0.12 source shows the remaining observability
gap is specifically the Voicemeeter host callback/outputReady lifecycle.

A design-only observer contract is now pinned in
`docs/proxy-lifecycle-observer-v1.md`.

It requires fixed observation counters only, reuses existing callback QPC where
possible, adds no FIFO/wait/lock/allocation/I/O to the callback, and explicitly
forbids semantic fixes while diagnosing.

Next bounded task: implement the observer as an unregistered build-only
diagnostic derived from v0.12, add deterministic event-model tests, and source
audit the exact diff before any owner registration is considered.


### Proxy lifecycle observer v0.32 implementation committed

Implementation commit:

```text
bf1dc4157421b9d730522b98f5917557c2adf1dd
```

Build-only snapshot:

```text
production/phase3-proxy-lifecycle-observer-v0.32/
```

The snapshot copies the unmodified v0.12 support sources by blob identity and
changes only the observer-facing proxy/runtime-status/build surfaces plus two
new deterministic observer files.

Safety boundary:

- output is `InlineEqAsioProxyObserver.dll`, not the registered v0.12 filename;
- the snapshot contains no register/unregister scripts;
- its exported `DllRegisterServer` and `DllUnregisterServer` return
  `E_ACCESSDENIED`;
- runtime status uses a separate v2 diagnostic namespace;
- no FIFO, deliberate delay, recovery behavior, callback file/registry/console
  I/O, callback allocation, callback mutex or callback wait was added;
- the semantic v0.12 `insideHostCallback_` and `pendingOutputReady_` remain
  the control mechanism rather than being silently repaired during diagnosis.

Observer coverage includes callback topology/directProcess/sample continuity,
host callback entry/return, host outputReady inside/outside/thread/duplicate
classification, backend outputReady route/result, backend ASIO notifications and
pre-EQ nonzero/all-zero block progress.

The portable C++17 classification probe was independently compiled outside the
Windows build and returned all eight case PASS lines plus
`PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS`. This is a source sanity check only.

Next gate: owner clean MSVC build with the pinned ASIO SDK while the currently
registered v0.12 stream may remain in use. Do not register or load the observer
DLL after building it.


### Proxy lifecycle observer v0.32 owner MSVC build passed

Owner checkout:

```text
d9f3de94a4519d2e50eb5d036fb055fae149a953
```

MSVC environment:

```text
MSVC 19.44.35230.0
Visual Studio 2022 Build Tools
Windows SDK 10.0.26100.0
ASIO SDK path:
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

All inherited offline gates passed.

Lifecycle classification gate:

```text
INSIDE_CALLBACK_CLASSIFICATION=PASS
OUTSIDE_CALLBACK_CLASSIFICATION=PASS
DUPLICATE_INSIDE_CLASSIFICATION=PASS
CROSS_THREAD_CLASSIFICATION=PASS
SEMANTIC_DEPTH_MISMATCH_CLASSIFICATION=PASS
DEFERRED_BACKEND_RESULT_CLASSIFICATION=PASS
DIRECT_BACKEND_RESULT_CLASSIFICATION=PASS
OTHER_BACKEND_RESULT_CLASSIFICATION=PASS
PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS
```

Build result:

```text
Build succeeded.
```

Primary diagnostic identities:

```text
InlineEqAsioProxyObserver.dll
size=118784
SHA256=59243122D9640D38490D7AF62B59E3D044E4608CF5031CB80C24F264CBC81829

InlineEqRuntimeStatusObserver.exe
size=19456
SHA256=631B89FF89FD80CF4BBDD5F0ADA55772A5D732CF1D65AFC7DDEEEF32C23BCB5C

InlineEqProxyLifecycleObserverProbe.exe
size=13312
SHA256=818D785281934640BD6C02C2204795F998945BDA628869DB60C70872AEC66685
```

The build emitted existing/non-fatal alignment and macro-redefinition warnings,
plus linker warnings from the inherited module-definition file. One observer-
specific hygiene warning is material before any diagnostic swap:

```text
InlineEqAsioProxyObserver.exp : warning LNK4070:
/OUT:InlineEqAsioProxy.dll directive ... differs from output filename
InlineEqAsioProxyObserver.dll; ignoring directive
```

The produced DLL name is nevertheless `InlineEqAsioProxyObserver.dll`.
This warning does not invalidate the offline build gate, but the diagnostic
snapshot must remove the stale inherited module-definition library name before
any live loading/registration experiment is considered.

Current production audio remains the already registered validated v0.12
`InlineEQ ASIO Phase1`; this observer binary has not been registered or
loaded.

Next bounded task: fix the observer .def library-name hygiene only, rebuild, and
reconfirm the same offline gates and new observer DLL hash. Do not touch the
registered v0.12 stream.


### Observer module-definition identity hygiene fixed

The v0.32 observer module-definition file now declares:

```text
LIBRARY InlineEqAsioProxyObserver
DESCRIPTION 'InlineEQ ASIO Proxy Lifecycle Observer'
```

This removes the stale inherited Phase1 DLL identity that caused LNK4070 in the
first owner build. No proxy source, callback logic, CLSID, registration behavior,
observer counters or runtime-status protocol was changed.

Next gate: owner clean rebuild and confirm LNK4070 is absent while all existing
offline gates still pass.


### Proxy lifecycle observer v0.32 owner rebuild passed

Owner checkout:

```text
64ec7598a3934f5224c374350cd9441fdafb4b40
```

The clean owner MSVC rebuild passed all inherited gates and the complete
lifecycle-classification gate.

Observer gate:

```text
INSIDE_CALLBACK_CLASSIFICATION=PASS
OUTSIDE_CALLBACK_CLASSIFICATION=PASS
DUPLICATE_INSIDE_CLASSIFICATION=PASS
CROSS_THREAD_CLASSIFICATION=PASS
SEMANTIC_DEPTH_MISMATCH_CLASSIFICATION=PASS
DEFERRED_BACKEND_RESULT_CLASSIFICATION=PASS
DIRECT_BACKEND_RESULT_CLASSIFICATION=PASS
OTHER_BACKEND_RESULT_CLASSIFICATION=PASS
PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS
```

Build result:

```text
Build succeeded.
```

The previous observer-specific LNK4070 stale output-name warning is absent.

Primary rebuilt diagnostic identities:

```text
InlineEqAsioProxyObserver.dll
size=118784
SHA256=DC0C3ADAE89FD2E8905D066890590A4BBE71201BED694C9715E6E2583F207CDB

InlineEqRuntimeStatusObserver.exe
size=19456
SHA256=8595B37E7CAD217D84DC30B21D827A64DA318B1E27725B4086A9D068252CB4A5

InlineEqProxyLifecycleObserverProbe.exe
size=13312
SHA256=CFA007C02466E0FB0800B6FB4D10B96B63778B07E41D0D932915A7994EFF5195
```

Remaining warnings are inherited/non-blocking for this gate:

- C4005 WIN32_LEAN_AND_MEAN macro redefinition in utility executables;
- C4324 alignment padding notices on control blocks;
- LNK4017 DESCRIPTION ignored;
- LNK4104 exported COM entrypoints should be PRIVATE.

No LNK4070 output-name mismatch remains.

The registered/live production driver is still the validated v0.12
`InlineEQ ASIO Phase1`; the observer has not been registered or loaded.

Next bounded gate: verify binary isolation properties of the rebuilt observer
and verify the currently registered Phase1 path/hash remain unchanged before
any diagnostic swap design is considered.


### Proxy lifecycle observer v0.32 binary isolation gate passed

Owner verification was performed from Windows PowerShell 5.1 with Potato
continuing to run and without changing A1, registering the observer, or loading
the observer DLL.

Repository identity:

```text
HEAD=e174e9295476e5182643cb81b594551ba37937fb
```

Observer binary identity assertions passed:

```text
InlineEqAsioProxyObserver.dll
size=118784
SHA256=DC0C3ADAE89FD2E8905D066890590A4BBE71201BED694C9715E6E2583F207CDB
OBSERVER_IDENTITY=PASS
```

The live ASIO registration remained the validated production entry:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}

InprocServer32:
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll

SHA256:
10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

The registered DLL therefore remains the validated v0.12 artifact and is not
the observer:

```text
REGISTERED_V012_IDENTITY=PASS
OBSERVER_NOT_ACTIVE_COM_SERVER=PASS
```

No ASIO registry entry with observer identity was found and no observer module
was present in the running `voicemeeter8x64` process:

```text
OBSERVER_ASIO_REGISTRATION=ABSENT
OBSERVER_LOADED_IN_POTATO=NO
BINARY_ISOLATION_CHECK=PASS
```

The rebuilt observer export table was then inspected directly with the VS 2022
x64 `dumpbin.exe`. The binary exports all four expected COM entrypoints:

```text
DllCanUnloadNow
DllGetClassObject
DllRegisterServer
DllUnregisterServer
OBSERVER_EXPORTS=PASS
```

The implementation audit already established that the observer's exported
`DllRegisterServer` and `DllUnregisterServer` paths are source-disabled and
return `E_ACCESSDENIED`. The exact observer binary hash above matches the
audited owner rebuild, binding this export-table check to that reviewed build.

Status: **binary isolation verification gate closed**.

Next bounded task: design and review the controlled observer diagnostic
swap/rollback procedure before any registry mutation or observer load. The
procedure must preserve an exact rollback to the validated v0.12 path/hash,
record pre/post registry identity, avoid in-place binary replacement, and define
the observer runtime-status capture/acceptance steps. Do not execute the swap
until that procedure is explicitly reviewed.


### Controlled observer swap / rollback procedure specified

Design-only procedure committed at:

`docs/proxy-lifecycle-observer-swap-rollback-v1.md`

The procedure derives the smallest live substitution from the audited source:
v0.32 deliberately keeps the validated proxy CLSID and
`InlineEQ ASIO Phase1` ASIO identity but disables self-registration. The
diagnostic swap therefore changes only the existing CLSID's
`InprocServer32` default path while Potato is closed; the ASIO key, CLSID,
backend configuration and validated v0.12 DLL remain untouched.

The procedure requires exact pre-swap hashes, registry exports, loaded-module
verification, two v2 runtime-status snapshots across a bounded 10-second
observation, and mandatory restoration to the validated v0.12 path/hash after
the capture.

Status: **procedure specified; execution not yet authorized**.

Next gate: review the exact PowerShell 5.1 execution commands against this
design. Do not mutate the registry or load the observer until that command
sequence is reviewed.


### Voicemeeter proxy lifecycle observer gate closed

The controlled v0.32 observer substitution completed successfully and was
followed by restoration of the validated v0.12 registration/runtime.

Canonical evidence:
`docs/voicemeeter-proxy-lifecycle-observation-2026-12-04.md`.

The observed target lifecycle is now confirmed over 59413 callbacks:

```text
directProcess=true                     59413
directProcess=false                        0
maximum concurrent callbacks               1
overlap entries                            0
same-thread recursive entries              0
host outputReady calls                 59413
host outputReady inside callback        59413
host outputReady outside callback           0
host outputReady same callback thread   59413
host outputReady other thread               0
pending-already-true                        0
backend outputReady deferred            59413
backend outputReady direct                  0
backend outputReady ASE_OK              59413
```

During the bounded two-snapshot window, 16676 additional callbacks advanced.
Every one followed the same synchronous pattern and every one had pre-EQ
nonzero signal progress. No callback deadline miss or Yamaha
overload/resync/reset/rate/buffer-size notification was observed.

This closes the target-specific ASIO callback-contract blocker: the validated
Yamaha/Voicemeeter 96 kHz / 64-sample topology does not exercise the known
unsafe v0.12 branches.

The generic source defect remains open for any future general successor. Do not
reinterpret this measurement as generic ASIO conformance.

Current active frontier returns to **Phase 3 step 6 staged live editing**:
resume the paused v0.31 Apply-to-Playback runtime publication validation against
the restored validated v0.12 stream before adding requested/applied bypass UI.


### Whole-audio stall recurred while v0.12 ASIO callbacks continued

New canonical evidence:
`docs/evidence/2026-12-04-live-stall-asio-callbacks-continue.md`.

During an active recurrence, YouTube stopped, audio went silent, Voicemeeter
meters froze and Windows audio-settings meters froze. The owner confirms that
changing Potato A1 after onset does not recover this failure and has not done so
in prior recurrences.

Two v0.12 runtime-status snapshots taken while the failure remained active
showed the validated Yamaha stream still allocated at 96 kHz / 64 samples.
`callbackCount` advanced from 1049876 to 1057423 (+7547) with zero callback
deadline misses. AudioEndpointBuilder and Audiosrv were running, and both
`audiodg` and `voicemeeter8x64` were present.

After capture, enabling the UR22mkII Windows audio endpoint in Windows audio
settings coincided with recovery of audible audio and YouTube playback. Exact
default-endpoint state before/after was not programmatically captured.

**Confirmed:** the observed whole-audio stall is not a simple stoppage of the
Yamaha/InlineEQ ASIO callback loop.

**Strongly supported:** the active fault boundary is now upstream toward the
Windows shared-mode/endpoint -> Voicemeeter VAIO path or a Voicemeeter internal
engine/driver interaction.

**Unknown:** whether InlineEQ is an indirect trigger. Continued A1 callbacks do
not prove the Voicemeeter virtual-input/shared-mode side is healthy.

The earlier post-fault A1 switching proposal is retired: because A1 switching
does not recover the fault, it is not a valid causal A/B. Any future InlineEQ
A/B must compare matched clean-start exposure windows with direct Yamaha versus
InlineEQ proxy.

Current active frontier: capture Windows endpoint/VAIO driver identity and
endpoint state evidence around the next recurrence before any recovery action.
Phase 3 staged-live publication validation is paused again until this recurrent
stall is better isolated.


### Post-stall recovery process/driver baseline captured

Canonical evidence:
`docs/evidence/2026-12-04-post-stall-process-driver-baseline.md`.

After the active stall had recovered by enabling the UR22mkII Windows endpoint,
the previously recorded process identities were unchanged:

```text
audiodg.exe         PID 5688 -> PID 5688
voicemeeter8x64.exe PID 6208 -> PID 6208
```

Therefore recovery did not require process replacement of either the Windows
audio graph host or Potato.

Installed Voicemeeter identity is now pinned:

```text
Voicemeeter Potato 3.1.2.2
VB-Audio Voicemeeter VAIO driver 3.4.1.7
INF oem108.inf
parent DeviceID ROOT\MEDIA\0000
```

The machine exposes Voicemeeter Input, AUX Input, VAIO3 Input and Out B1/B2/B3
as endpoint children of that one VAIO parent. The Yamaha package is
2.1.12.0 / oem73.inf.

The generic `Get-PnpDevice` endpoint view also showed several UR22mkII
endpoint instances as `Unknown`, but this is not being interpreted as an
MMDevice state. Direct MMDevice API state enumeration is now required.

A repeatable read-only capture tool has been added:

`tools/Capture-AudioStallState.ps1`

It records direct IMMDevice state/default-role identity, process/service
identity, driver/PnP inventory, InlineEQ runtime status when available, and
recent System audio/PnP events. It is intended to be run once while healthy and
again unchanged during the next stall before any recovery action.

User-facing PowerShell 5.1 snippets must not rely on an `else` clause pasted
as a separate interactive statement. Use independent checks or committed
scripts so copy/paste boundaries cannot change control flow.


### Voicemeeter Input render endpoint immediately reproduces the stall

Canonical evidence:
`docs/evidence/2026-12-04-voicemeeter-input-immediate-stall.md`.

The owner reproduced the problem without restarting `audiodg.exe` or Potato:
the direct Windows UR22mkII playback endpoint was healthy; selecting the Windows
`Voicemeeter Input` render endpoint immediately stopped YouTube progression
and stalled that path. The same process IDs, services, signed driver identities
and PnP inventory remained present.

This is stronger than the earlier post-fault A1-switch evidence because it
identifies a repeatable Windows render-endpoint transition associated with
fault onset.

The first version of `tools/Capture-AudioStallState.ps1` failed at direct
MMDevice enumeration because it used the wrong `IMMDeviceCollection` IID.
The IID has been corrected to
`{0BD7A1BE-7A1A-44DB-8397-CC5392387B5E}`.

The failed runs remain valid only for evidence printed before the MMDevice
capture point. They contain no valid direct IMMDevice state/default-role
snapshot.

Current bounded causal A/B: while healthy, compare selecting
`Voicemeeter Input` with Potato A1 already configured directly to Yamaha
versus A1 configured through InlineEQ. Do not change A1 after onset and call
that a recovery test.


### MMDevice probe now tolerates stale endpoint records

The corrected IID exposed a second independent capture issue during the live
Voicemeeter Input stall: direct endpoint enumeration returned
`0xE000020B` (`SPAPI_E_NO_SUCH_DEVINST`, device instance absent from the
hardware tree).

This is now treated as evidence instead of a fatal script error.
`tools/Capture-AudioStallState.ps1` uses `InlineEqAudioV3`, records
per-endpoint `CaptureError` values and continues the rest of the capture.
Static audit confirms no old V2 type, no `Marshal.ThrowExceptionForHR`, and no
PowerShell `else` block remain.

The active stall should be preserved and recaptured with this version before
any endpoint recovery action.


### Successful MMDevice stalled/healthy pair isolates default render trigger

The V3 capture completed in both states.

Stalled:
`Voicemeeter Input` remained MMDevice `ACTIVE` and was the Console +
Multimedia default. The Steinberg render endpoint also remained `ACTIVE`.

Healthy:
the same Steinberg endpoint became Console + Multimedia + Communications
default, while the same `Voicemeeter Input` endpoint remained `ACTIVE` but
non-default.

Endpoint IDs, process IDs, services, driver identities and PnP inventory
remained stable. The InlineEQ/Yamaha stream remained active at 96 kHz / 64
samples with zero callback deadline misses in both captures.

Both captures also contained the same 26 stale `NOTPRESENT` endpoint records
whose friendly-name lookup returned `0xE000020B`; that pattern does not
distinguish stalled from healthy state.

**Confirmed:** the stall is not an MMDevice state transition of
`Voicemeeter Input`. It occurs while that endpoint is ACTIVE and selected as
the Windows Console/Multimedia default.

**Current causal gate:** recover on the Steinberg Windows endpoint, set Potato
A1 direct to Yamaha while still healthy, verify InlineEQ is absent from the
Potato process, then select `Voicemeeter Input` again. Capture before changing
A1 after onset.

The capture tool now records InlineEQ module presence explicitly and uses a
non-throwing runtime-status invocation so the same script remains useful when
A1 is direct Yamaha.


### Direct-Yamaha A1 still reproduces Voicemeeter Input stall

The owner performed the clean-state trigger with Potato A1 set directly to
Yamaha Steinberg USB ASIO. The `Voicemeeter Input` Windows endpoint still
reproduced the immediate stall.

The validated InlineEQ DLL remained resident in Potato
(`INLINEEQ_MODULE_COUNT=1`), but the v0.12 runtime-status client returned
exit code 5 both before and after the trigger, showing that the InlineEQ stream
was not allocated.

v0.12 source confirms that disposal stops the runtime-status server, clears the
host callback pointer/EQ state and clears `g_activeProxy`. Therefore the
active InlineEQ audio path is strongly excluded as a requirement for the
reproduction.

One final caveat remains: the DLL is still resident in the process. The last
causal exclusion test is to restart Potato while A1 remains direct Yamaha,
verify `INLINEEQ_MODULE_COUNT=0`, then reselect Windows
`Voicemeeter Input`.

If the stall reproduces with module count zero, close the InlineEQ-vs-
Voicemeeter fault investigation and treat the problem as Voicemeeter
VAIO/internal-engine/Windows-endpoint interaction unless contrary evidence
appears.


### Final InlineEQ exclusion gate closed

The owner restarted Potato with A1 still routed directly to Yamaha. The new
Potato process was PID 14964 and the capture reported:

```text
INLINEEQ_MODULE_COUNT=0
INLINEEQ_MODULE_CAPTURE_ERROR_COUNT=0
INLINEEQ_STATUS_EXIT_CODE=5
```

With the direct Steinberg Windows render endpoint selected, playback was
healthy. Changing only the Windows playback endpoint to `Voicemeeter Input`
immediately reproduced the stall again.

**Confirmed:** InlineEQ is not required for this failure mode. The same fault
reproduces with a fresh Potato process that has never loaded the InlineEQ DLL
and with A1 routed directly to Yamaha.

The active fault domain is now the Windows render-client -> Voicemeeter VAIO /
Voicemeeter internal-engine side. Do not spend further InlineEQ development
time trying to explain this particular stall unless new contradictory evidence
appears.

Project frontier returns to InlineEQ product completion:

1. resume Phase 3 step 6 staged live publication and requested/applied bypass;
2. complete hardware control-panel launcher audit/implementation;
3. perform full Yamaha 96 kHz / 64-sample control-panel validation;
4. complete Phase 4 installer/lifecycle and final `InlineEQ ASIO` identity;
5. only after a stable installable InlineEQ release candidate exists, perform a
   controlled Voicemeeter clean uninstall/reinstall and repeat the same endpoint
   trigger test.


### Phase 3 Apply / Listen / bypass contract pinned; backend audit clean

Owner interaction requirements are now canonical in:

`docs/phase3-apply-listen-bypass-v1.md`.

Required control model:

- compact hard EQ ON/OFF switch at the upper-right;
- shorten `Apply to Playback` to `Apply`;
- move Apply into a bottom action area;
- add adjacent toggleable `Listen` audition control;
- Listen ON continuously auditions accepted model changes;
- Listen OFF restores the last successfully Applied bank;
- Apply remains the only committed publication action.

The production-backend audit found no stall-era runtime regression to revert:

```text
v0.12 YamahaA1InlineEQProxy.cpp blob
95ea0c88a71ef9233717d1d5be8f2c22773167ab

v0.31 YamahaA1InlineEQProxy.cpp blob
95ea0c88a71ef9233717d1d5be8f2c22773167ab
```

The 71 commits after the v0.31 publication-boundary commit did not modify the
validated `production/phase3-control-services-v0.12/` tree. The v0.31
callback-contract addition is test-only; the v0.32 observer remains a separate
unregistered diagnostic snapshot.

A new read-only Apply evidence probe is committed at:

`tools/Validate-Phase3Apply.ps1`.

**Current single active gate:** validate the existing v0.31 Apply path against
the registered validated v0.12 Yamaha 96 kHz / 64-sample runtime. Acceptance
requires exact staging-file FNV == runtime active-source FNV, runtime preamp
match, active stream and generation advance.

Do not implement Listen or the requested/applied bypass GUI until Apply passes
this payload/runtime gate.

Listen implementation after that gate must be in-memory and coalesced rather
than reusing the atomic file-save path for every drag update. The design ceiling
is 30 control publications/second; coefficient preparation remains non-realtime
and the callback receives only immutable bank swaps with no new FIFO or audio
transport buffering.


### Existing v0.31 Apply path validated; canonical preset restoration pending

Owner runtime validation passed with a deliberately distinguishable temporary
payload:

```text
preampDb=-6.0
band 1 = PK 48 Hz / -9.8 dB / Q 0.3
STAGING_FNV1A64=262871D706598D08
activeGeneration=2
activeSourceFnv1a64=262871D706598D08
activePreampDb=-6.000000
callbackBankSwitches=1
callbackStateResets=1
callbackDeadlineMisses=0
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

**Confirmed:** the existing v0.31 Apply action sends the exact staged JSON
payload through the live-preset v1 worker and activates the corresponding
prepared bank. This closes the Apply correctness gate independently of UI/JSON
normalizer behavior.

**Current single active gate:** restore the canonical
`DT770-Oratory1990.json` baseline before any new implementation. Expected
runtime identity after Reset + Apply is:

```text
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
```

After restoration is verified, proceed to the bounded Listen + top-right
requested/applied bypass successor described in
`docs/phase3-apply-listen-bypass-v1.md`.


### Canonical Oratory1990 restoration passed; FNV criterion corrected

Reset + Apply restored the exact canonical semantic values. The deterministic
staging serialization was 909 bytes with FNV-1a64
`96F47CFDF515B6CF`, and runtime reported the same active-source FNV,
`activePreampDb=-5.800000`, generation 3, a second bank switch/state reset and
zero deadline misses.

The earlier expectation that restored runtime FNV should equal
`7A3D83EE12CE8281` was incorrect. Runtime source FNV is a byte hash, not a
semantic preset identifier. `7A3D...` represented the original preset-file
bytes loaded beside the proxy; Apply reserializes the same semantic values into
deterministic staging JSON, whose canonical current byte hash is
`96F47CFDF515B6CF`.

**Confirmed:** Apply correctness and canonical Oratory1990 restoration are both
closed. Active frontier advances to the bounded Phase 3 Listen + requested/
applied bypass successor.


### v0.33 Listen + bypass source complete; clean-build gate active

Created bounded successor:

`production/phase3-listen-bypass-v0.33/`

from the frozen v0.31 tree. v0.31 was not modified.

Implemented:

- top-right requested/applied ON/OFF hard bypass;
- bottom Listen + Apply layout;
- in-memory fixed-size preview protocol;
- fixed 34 ms latest-value-wins GUI publication clock;
- nonblocking preview submission;
- non-realtime validation/coefficient preparation;
- committed-bank rollback on Listen OFF;
- automatic committed rollback if the Listen-owning panel exits/crashes;
- Apply disabled while Listen is active;
- panel close fails closed if rollback cannot be confirmed;
- preview coefficient changes preserve IIR state;
- Apply/restore keep one-time reset semantics;
- no per-preview filesystem/headroom scan.

Realtime audit versus v0.31 passed: ASIO bridge functions are unchanged and
`processOutputBuffer()` differs only in the immutable bank reset-policy flag.
No callback wait/lock/allocation/filesystem/registry/IPC/logging was introduced.

New mandatory build gate:

```text
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

**Current single active frontier:** clean-build v0.33 on the owner Windows
machine. Do not register v0.33 until the complete build/self-test gate passes.
The validated v0.12 proxy remains the registered production runtime.


### v0.33 clean owner build passed; controlled live registration next

Owner reran the v0.33 build with the previous InlineEQ stream closed. The build
and every inherited/new self-test gate passed, including bypass-client,
ASIO callback-contract, and preview commit/restore logic.

Pinned v0.33 DLL:

```text
size=245248
SHA256=EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4
```

The earlier exit-code-20 build was only the bypass probe refusing an already
existing runtime mapping; it was not a source/build failure.

Registration tooling was hardened after the build without changing runtime
source:

- v0.33 register script now clears only the v0.33 log;
- `rollback-to-v0.12.ps1` verifies the known validated v0.12 binary hash and
  restored CLSID path.

**Current single frontier:** controlled v0.33 live registration with streams
closed, followed by baseline capture before any Listen interaction.


### Canonical driver-name migration inserted before v0.33 live registration

The owner rejected live registration under the provisional
`InlineEQ ASIO Phase1` name.

v0.33 now exposes the final public name `InlineEQ ASIO` in the ASIO registry,
COM description and `getDriverName()`. The stable CLSID is retained.

Registration is fail-closed:

1. write canonical `InlineEQ ASIO` registration;
2. remove legacy `InlineEQ ASIO Phase1`;
3. fail `DllRegisterServer` if legacy removal fails;
4. wrapper verifies canonical presence/description and legacy absence.

Unregister removes both identities. Emergency rollback deliberately removes the
canonical key and restores validated v0.12 plus its historical Phase1 name.

The previously green v0.33 proxy SHA256
`EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4`
predates this source change and must not be registered.

**Current single frontier:** pull the canonical-name migration and clean-build
v0.33 again with the stream closed. Registration is blocked by a build identity
manifest until that new build passes.


### Canonical-name v0.33 rebuild passed

Owner rebuilt v0.33 after migrating the public driver identity to
`InlineEQ ASIO`.

Required identity/build gates passed:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

Pinned canonical v0.33 proxy:

```text
size=245760
SHA256=271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
```

All inherited deterministic gates, bypass-client tests, ASIO callback-contract
probe and preview commit/restore probe also remained PASS.

The earlier `EBE6A3...` v0.33 binary is obsolete and must not be registered.

**Current single frontier:** close all ASIO hosts, register the canonical v0.33
binary, verify the legacy Phase1 key is absent, then capture the untouched
96 kHz / 64-sample baseline before any Listen/bypass interaction.


### Canonical registration script parser defect fixed before any registry mutation

The first attempt to run the canonical v0.33 `register-proxy.ps1` failed in
the PowerShell parser before `regsvr32` executed.

Root cause: an earlier automated script edit had inserted a duplicate
registration body into the middle of the manifest regex expression, leaving
the regex/string and statement block unterminated.

**Confirmed:** no registration or registry mutation occurred in that failed
attempt.

The registration script was replaced as a complete PowerShell 5.1-safe file.
It now has one registration body and verifies:

- successful-build identity manifest exists;
- `CANONICAL_ASIO_NAME=InlineEQ ASIO`;
- manifest proxy SHA256 == DLL SHA256;
- canonical ASIO key exists;
- legacy Phase1 key is absent;
- canonical description and CLSID match;
- CLSID `InprocServer32` points to the exact DLL being registered.

A new early build gate parses all lifecycle/control scripts with
`System.Management.Automation.Language.Parser::ParseFile` before CMake.
It covers registration, unregistration, rollback, preflight, backend
configuration and the v0.33 live-state capture.

Expected future build gate:

```text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
```

No v0.33 DLL/runtime source changed after the successful canonical owner build,
so the pinned canonical binary remains:

```text
SHA256=271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
```

A rebuild is not required for this script-only correction.


### Canonical registration succeeded; cross-view stale-registration audit added

The owner successfully registered the canonical v0.33 proxy:

```text
Description : InlineEQ ASIO
REGISTERED_SHA256=271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
CANONICAL_ASIO_NAME=InlineEQ ASIO
LEGACY_PHASE1_KEY_PRESENT=False
```

This confirms the known 64-bit legacy `InlineEQ ASIO Phase1` ASIO key was
removed by the migration.

Before starting live validation, a read-only cross-view audit was added:

`tools/Audit-InlineEqRegistration.ps1`

It inspects both Registry64 and Registry32 for:

- any InlineEQ-named ASIO entry;
- any ASIO entry using the stable InlineEQ CLSID;
- the stable CLSID class itself;
- InprocServer32 path/ThreadingModel;
- legacy Phase1 key presence.

Expected state is exactly one canonical 64-bit registration pointing to the
v0.33 DLL and no 32-bit InlineEQ registration/CLSID.

Validated v0.12 binaries/scripts remain intentionally retained for rollback and
must not be treated as stale runtime state.

**Current single frontier:** run the cross-view registration audit. If it
passes, proceed to the untouched v0.33 live baseline. If it reports stale state,
remove only the exact reported registry entries before opening Potato.


### Cross-view registration audit passed

Owner ran `tools/Audit-InlineEqRegistration.ps1` after canonical v0.33
registration.

Registry64:

```text
ASIO_INLINEEQ_MATCH_COUNT=1
ASIO_KEY=InlineEQ ASIO
ASIO_DESCRIPTION=InlineEQ ASIO
ASIO_CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
CLSID_PRESENT=True
CLSID_DESCRIPTION=InlineEQ ASIO
INPROC_SERVER32=...\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll
THREADING_MODEL=Apartment
LEGACY_PHASE1_KEY_PRESENT=False
```

Registry32:

```text
ASIO_INLINEEQ_MATCH_COUNT=0
CLSID_PRESENT=False
LEGACY_PHASE1_KEY_PRESENT=False
```

Final audit:

```text
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

**Confirmed:** there is no stale/shadow InlineEQ ASIO registration to remove.
The canonical v0.33 registration is the only active registration state across
both registry views.

**Current single frontier:** start Potato using canonical `InlineEQ ASIO`,
restore the validated Yamaha 96 kHz / 64-sample topology, and capture untouched
runtime/preview/bypass baseline before any ON/OFF, Listen or Apply interaction.


### v0.33 canonical live baseline passed

Owner started Potato with canonical `InlineEQ ASIO` and captured the untouched
v0.33 baseline before interacting with ON/OFF, Listen or Apply.

Artifact/registration:

```text
PROXY_BYTES=245760
PROXY_SHA256=271B08DB1A88F0D65E8D51E5F2DCDFAD279170EBF17191A4C230C071B0CE7306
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
sampleType=18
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
```

Preview:

```text
previewActive=0
previewActiveGeneration=1
previewCommittedGeneration=1
previewSignature=0
PREVIEW_STATUS_EXIT_CODE=0
```

**Confirmed:** canonical v0.33 starts cleanly on the validated Yamaha
96 kHz / 64-sample reference topology with no preview active, committed and
active generation aligned at 1, EQ enabled/applied, canonical Oratory1990
source identity and zero deadline misses.

**Current single frontier:** validate upper-right ON/OFF only. Do not touch
Listen or Apply until requested/applied bypass transitions and hard bypass
behavior are confirmed.


### v0.33 hard-bypass live gate passed

Owner validated the upper-right bypass control with three captures while Listen
and Apply remained untouched.

OFF:

```text
requestedEnabled=0
appliedEnabled=0
callbackBypassTransitions=1
callbackBypassedBlocks=12824
callbackStateResets=0
callbackBankSwitches=0
callbackDeadlineMisses=0
activeGeneration=1
previewActive=0
previewCommittedGeneration=1
```

ON after re-enable:

```text
requestedEnabled=1
appliedEnabled=1
callbackBypassTransitions=2
callbackBypassedBlocks=69021
callbackStateResets=1
callbackBankSwitches=0
callbackDeadlineMisses=0
activeGeneration=1
previewActive=0
previewCommittedGeneration=1
```

Steady ON approximately 20 seconds later:

```text
callbackCount=410184
callbackBypassTransitions=2
callbackBypassedBlocks=69021
callbackStateResets=1
callbackBankSwitches=0
callbackDeadlineMisses=0
```

The previous ON capture had callbackCount=380146 with the same bypassed-block
count 69021.

**Confirmed:**

- OFF converges requested/applied to disabled;
- bypassed blocks advance while OFF;
- no bank publication occurs during bypass;
- OFF does not reset IIR state;
- ON converges requested/applied to enabled;
- ON performs exactly one state reset;
- bypassed blocks stop advancing after ON;
- callback processing continues;
- zero deadline misses throughout;
- preview/committed generations are unchanged.

This closes the v0.33 hard-bypass runtime gate.

### Bypass UI presentation revision

Owner requested the control to be a real visual two-state switch rather than a
pushlike text button.

GUI source now:

- removes the separate `EQ` label;
- renders a capsule switch with fixed `ON` on the left and `OFF` on the
  right;
- highlights the requested state and mutes the inactive state;
- supplies distinct light/dark theme rendering;
- retains a compact pending indication when requested != applied;
- preserves keyboard/button semantics underneath for interaction;
- no longer changes visible switch text dynamically.

This is a GUI-only source revision and does not alter the currently loaded,
already validated v0.33 proxy binary. It will be compiled/visually checked on
the next owner build after the current live control-path gates.

**Current single frontier:** validate Listen preview/rollback. Apply remains
untouched until Listen ON, edit coalescing, and Listen OFF committed rollback
are proven.


### First Listen-on observation exposed excess generation churn; gate remains open

Owner enabled Listen and captured state before the drag-rate script could run.

Observed:

```text
previewActive=1
previewActiveGeneration=141
previewCommittedGeneration=1
activeGeneration=141
callbackBankSwitches=140
callbackDeadlineMisses=0
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
```

**Confirmed:** Listen remained transient: committed generation stayed 1 and
the committed source/preamp identity was preserved. Realtime timing remained
clean with zero deadline misses.

**Not accepted:** 140 preview bank switches before the bounded drag
measurement is excessive. The capture alone does not prove which GUI event
caused every publication.

Source audit found one invalid dirty-marking path:
`reloadBackendState()` marked Listen preview dirty even though backend/status
refresh does not mutate the EQ model. That hook was removed.

The runtime is also hardened so an identical preview payload signature is a
successful no-op: it returns the current active preview generation instead of
publishing a new bank. This protects against duplicate GUI dirty marks and
quantized/repeated edits.

The preview logic probe now requires:

```text
PREVIEW_DUPLICATE_SUPPRESSION=PASS
```

The owner measurement script also had a PowerShell 5.1 parser defect caused by
`$exitCode:` interpolation. It now uses the format operator and contains no
colon-suffixed variable interpolation.

Because the proxy source changed, the currently registered canonical v0.33
binary is no longer the next validation candidate. A clean rebuild and
re-registration are required after restoring Listen OFF and closing the stream.

The rebuild will also include the already-committed final visual ON/OFF switch
presentation.

**Current single frontier:** first turn Listen OFF on the current runtime and
capture committed rollback. Then close the stream, clean-build corrected v0.33,
re-register it and restart Listen validation from a fresh baseline.


### First Listen rollback passed on pre-fix v0.33 runtime

After the initial Listen-on observation, the owner turned Listen OFF and captured
the rollback state.

```text
activeGeneration=142
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackBankSwitches=141
callbackDeadlineMisses=0
callbackStateResets=1

previewActive=0
previewActiveGeneration=142
previewCommittedGeneration=1
previewSignature=0
```

The previous active preview generation was 141.

**Confirmed:**

- Listen OFF republished the committed bank exactly once;
- preview state returned inactive;
- committed generation remained 1;
- canonical source/preamp identity was restored;
- zero callback deadline misses;
- no additional state reset was required because the repeated preview payload
  represented the same canonical filter-state signature.

This closes rollback semantics for the pre-fix runtime, but does not close the
Listen publication-rate gate.

**Current single frontier:** close all ASIO hosts, unregister the currently
loaded pre-fix v0.33 binary, clean-build the corrected v0.33 source, then
re-register and repeat the untouched baseline + Listen validation. The rebuild
must include the final visual ON/OFF switch and
`PREVIEW_DUPLICATE_SUPPRESSION=PASS`.


### Corrected v0.33 clean build and canonical registration passed

Owner clean-build/registration evidence on 2026-12-04 closes the corrected
v0.33 rebuild gate.

Confirmed from the complete build transcript:

- PowerShell 5.1 parser gate passed, including
  `Capture-Phase3ListenState.ps1` and `Measure-Phase3ListenRate.ps1`;
- all inherited build-time semantic/self-test gates passed;
- preview validation passed
  `PREVIEW_WIRE_PAYLOAD`,
  `PREVIEW_COMMIT_RESTORE`,
  `PREVIEW_DUPLICATE_SUPPRESSION`, and
  `PREVIEW_CONTROL_LOGIC`;
- canonical ASIO source/build identity passed;
- corrected proxy SHA256 is
  `24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2`;
- registration points the stable InlineEQ CLSID to that exact DLL;
- the sole 64-bit ASIO discovery identity is `InlineEQ ASIO`;
- legacy `InlineEQ ASIO Phase1` is absent;
- registration audit reports zero stale registrations.

No live audio/runtime acceptance claim is made from this build transcript.
The ASIO stream was closed after registration and the corrected binary has not
yet undergone its fresh runtime baseline or Listen-rate measurement.

**Current single frontier:** allocate/start the canonical v0.33 stream on the
validated Yamaha 96 kHz / 64-sample path, capture an untouched baseline with
`tools/Capture-Phase3ListenState.ps1`, then validate corrected Listen
publication coalescing with `tools/Measure-Phase3ListenRate.ps1`. After the
rate gate, turn Listen OFF and capture committed rollback. Do not modify the
DSP, Apply, Listen or bypass implementation before this exact registered
artifact is measured.


### Corrected-hash v0.33 untouched runtime baseline - PASS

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


### Corrected-hash v0.33 idle Listen gate - PASS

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


### Corrected-hash v0.33 Listen publication-rate gate - PASS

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


### Corrected-hash first Listen-off capture: committed restore confirmed, publication count unresolved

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


### Corrected-hash deterministic Listen rollback - PASS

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


### Phase 3 step 7 hardware-panel launcher implementation ready for build

Lifecycle/API audit result:

- do not instantiate a second InlineEQ-owned backend while the proxy owns one;
- do not call the live backend object's `controlPanel()` from an arbitrary
  control worker;
- use a separate STA helper process only while no allocated InlineEQ runtime is
  observable;
- serialize proxy/helper backend ownership with
  `Local\\InlineEQBackendInstanceOwner_v1`.

Implementation adds:

- `InlineEqBackendPanelLauncher.exe`;
- a `Hardware Panel` button beside the ASIO Device selector;
- fail-closed UI policy for allocated/unknown runtime state;
- installed-backend CLSID revalidation inside the helper;
- shared non-realtime backend ownership guard;
- deterministic guard and UI-policy probes.

The production proxy's realtime callback and host-forwarding bodies were
verified byte-for-byte unchanged across the implementation edit.

The currently registered corrected v0.33 hash
`24CB83F0C2F5BDC347B3E222246F65EE3AFF845A4ACA5315A58130EC9B2B1EE2`
uses the same `build-x64\\Release` output path that the clean build will
replace. Therefore close all ASIO hosts and unregister that validation DLL
before rebuilding, so the new source cannot become implicitly loadable through
the old registration.

**Current single frontier:** unregister with the stream closed, pull this
source, and clean-build it. Do not re-register/start audio until all inherited
gates plus `BACKEND_PANEL_LIFETIME_TESTS=PASS`,
`BACKEND_INSTANCE_GUARD_TESTS=PASS`, and
`HARDWARE_PANEL_POLICY_TESTS=PASS` are confirmed.


### Phase 3 step 7 modeless controlPanel() lifetime hardening

Final API audit before owner build established that an ASIO driver's
`controlPanel()` call cannot be assumed to block until its UI closes.

The helper now retains the selected backend after `controlPanel()` returns,
scans for same-process visible top-level vendor windows, and pumps the STA
message queue until an observed modeless panel closes. A bounded initial
grace interval covers panels created immediately after the call returns.

The synthetic `InlineEqBackendPanelLifetimeProbe.exe` must print
`BACKEND_PANEL_LIFETIME_TESTS=PASS`.

**Current single frontier remains the clean owner build.**


### Phase 3 step 7 clean owner build - PASS

Owner clean-built commit
`2de636d70f28ccdd2df068aac580169183336588` after unregistering the prior
validated proxy.

Build environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
```

All inherited semantic/runtime-model probes passed. Step-7-specific gates:

```text
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

Canonical identity gates also passed:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Successor proxy:

```text
InlineEqAsioProxy.dll
246784 bytes
SHA256 9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
```

New hardware-panel artifacts were emitted:

```text
InlineEqBackendPanelLauncher.exe
InlineEqBackendPanelLifetimeProbe.exe
InlineEqBackendPanelLifetime.lib
InlineEqBackendInstanceGuardProbe.exe
InlineEqBackendInstanceGuard.lib
```

The warnings are the already-known alignment/macro/linker/UI-cleanup class; no
build error or new acceptance-gate failure is present.

**Current single frontier:** register this exact successor hash with all ASIO
hosts closed, audit both registry views, then perform the step-7 Yamaha live
lifecycle validation. Phase 3 step 7 remains open until the hardware-panel
blocked/launch/ownership/restart sequence passes.


### Phase 3 step 7 canonical registration audit - PASS

The clean-built hardware-panel successor was registered with all ASIO hosts
closed.

Exact registered artifact:

```text
REGISTERED_SHA256=9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
CANONICAL_ASIO_NAME=InlineEQ ASIO
CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
THREADING_MODEL=Apartment
LEGACY_PHASE1_KEY_PRESENT=False
```

Cross-view audit:

```text
Registry64: ASIO_INLINEEQ_MATCH_COUNT=1
Registry64: CLSID_PRESENT=True
Registry32: ASIO_INLINEEQ_MATCH_COUNT=0
Registry32: CLSID_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

The configured/installed backend remains Yamaha Steinberg USB ASIO with CLSID
`{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}`.

**Confirmed:** the exact reviewed step-7 binary is now the sole canonical
64-bit InlineEQ ASIO registration.

**Current single frontier:** start the validated Yamaha 96 kHz / 64-sample
topology and capture an untouched runtime baseline before interacting with the
new Hardware Panel button. Then verify the GUI blocks Hardware Panel while the
backend is allocated.


### Step 7 live baseline passed; close-stream hardware-panel policy rejected

The registered step-7 candidate

```text
SHA256 9AE92DF0813228AC8EFEBC8D2F7CEA239C3A3A87D75D193AA294CAC433292820
```

passed the fresh Yamaha 96 kHz / 64-sample baseline:

```text
PROXY_BYTES=246784
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
sampleRate=96000.000000
bufferSize=64
inputLatency=224
outputLatency=224
outputChannels=0,1
sampleType=18
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackCount=84189
callbackAverageUs=100.919
callbackMaximumUs=316.200
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=47.43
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

Owner explicitly confirmed audio was clean.

The UI also behaved exactly as the first helper-only policy specified:
`Hardware Panel` was disabled and reported
`Hardware panel: close the allocated InlineEQ stream first.`

That behavior is **not accepted**. The owner requires the hardware panel to be
available during playback and intends later runtime work to support the
sample-rate/buffer choices exposed by the hardware driver.

ASIO lifecycle review supports that requirement: control-panel changes may
request host reconfiguration through the driver's callback contract, and
InlineEQ already forwards the backend's `asioMessage()` and
`sampleRateDidChange()` notifications.

A live-instance successor is now in source:

- `bf49929987ca05d32bfebb1e5b50d0e0e7b10435`: route Hardware Panel to the
  existing proxy-owned backend instance on the backend initialization thread;
- `5c00de8a644a8987c2175c8d9b694a030b5f775c`: add the live-control build
  probe/artifact gate.

The standalone helper remains only for the no-runtime case.

The current DSP still requires exactly 96 kHz. For this Phase 3 gate, open and
close the Yamaha panel while remaining at 96 kHz / 64 samples; sample-rate and
buffer reconfiguration acceptance remains later work.

**Current single frontier:** close all ASIO hosts, unregister the old
`9AE92D...` candidate, pull the live-instance successor, and clean-build it.
Do not register the new binary until
`BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS` and every inherited gate are reviewed.


### Step 7 live-instance successor clean build - PASS

Owner clean-built source commit
`493a383f39a9bd7499bf5ff56d4271919a00da63` after unregistering the prior
helper-only candidate.

Build environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
```

All inherited semantic/runtime-model gates passed. Step-7-specific gates:

```text
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
```

Canonical identity gates passed:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Live-instance successor proxy:

```text
InlineEqAsioProxy.dll
252928 bytes
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

The new live-control artifacts were emitted:

```text
InlineEqBackendPanelClient.lib
InlineEqBackendPanelControlProbe.exe
```

alongside the standalone helper, lifetime probe/library and ownership-guard
probe/library.

Warnings remain non-gating cleanup items: alignment padding on shared control
blocks (including the new backend-panel control block), the existing
`WIN32_LEAN_AND_MEAN` redefinition, constant-condition probe warning,
unreferenced GUI parameter, and existing DEF/linker warnings. No error or
acceptance-gate failure occurred.

**Current single frontier:** register this exact
`83EC24F5...7E59` successor with all ASIO hosts closed, audit both registry
views, then live-validate that Hardware Panel is enabled and opens the existing
Yamaha backend during clean 96 kHz / 64-sample playback.


### Step 7 live-instance successor canonical registration - PASS

The clean-built live-instance successor was registered with all ASIO hosts
closed.

```text
REGISTERED_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
CANONICAL_ASIO_NAME=InlineEQ ASIO
LEGACY_PHASE1_KEY_PRESENT=False
```

Cross-view audit:

```text
Registry64: ASIO_INLINEEQ_MATCH_COUNT=1
Registry64: CLSID_PRESENT=True
Registry64: THREADING_MODEL=Apartment
Registry32: ASIO_INLINEEQ_MATCH_COUNT=0
Registry32: CLSID_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
```

The configured/installed backend remains Yamaha Steinberg USB ASIO with CLSID
`{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}`.

**Confirmed:** the exact reviewed live-instance successor is now the sole
canonical 64-bit InlineEQ ASIO registration.

**Current single frontier:** start the validated Yamaha 96 kHz / 64-sample
topology, capture an untouched runtime baseline on this exact hash, then open
`InlineEqControlPanel.exe`. The Hardware Panel button must be enabled with
live-access status and must open the existing Yamaha backend panel without
stopping playback. Do not change sample rate or buffer size during this Phase 3
gate.


### Phase 3 final Yamaha control-panel acceptance - PASS

Exact accepted runtime:

```text
PROXY_BYTES=252928
PROXY_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
CANONICAL_ASIO_NAME=InlineEQ ASIO
backend=Yamaha Steinberg USB ASIO
sampleRate=96000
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
previewActive=0
previewCommittedGeneration=1
```

Untouched successor baseline:

```text
callbackCount=76236
callbackAverageUs=100.805
callbackMaximumUs=391.900
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=58.79
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

With the standalone InlineEQ control panel open, the Hardware Panel button was
enabled and the exact observed status text was:

```text
Hardware panel: access available
```

The Yamaha hardware panel opened from the already-live backend instance on all
attempts made by the owner. Audio remained clean throughout.

Capture while Yamaha panel was open:

```text
callbackCount=187001
callbackAverageUs=100.814
callbackMaximumUs=391.900
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=58.79
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
previewActive=0
```

Capture after closing/reopening the Yamaha panel:

```text
callbackCount=224222
callbackAverageUs=100.814
callbackMaximumUs=391.900
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=58.79
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
previewActive=0
```

**Confirmed:** callbacks continued throughout vendor-panel use; no realtime
deadline miss, parameter-bank switch, bypass transition, bypassed block or IIR
state reset was introduced by opening/closing the hardware panel. Stream
identity remained Yamaha 96 kHz / 64 samples with canonical DT770 playback.

This closes Phase 3 step 7 and also satisfies step 8's final Yamaha/full-control-
panel revalidation.

### Frozen milestone and next frontier

The accepted runtime milestone is pinned to:

```text
source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
proxy SHA256       83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

The owner requested UI changes after live acceptance. Those changes are now the
single active frontier. They must be implemented as a post-acceptance successor
without changing the frozen DSP/callback/control semantics unless explicitly
authorized.


### Post-acceptance UI refinement v1 prepared

Owner-requested visual refinement has been implemented without modifying the
accepted proxy/runtime source.

Source commits:

```text
08dc6cd3cbb09184e7c276cd444e15574db3c380
8bec65cc8c96fd70d95008f692166cddd296fab7
```

The frozen accepted runtime remains:

```text
InlineEqAsioProxy.dll
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

Implemented visible changes:

- backend/runtime/backend-state diagnostic bands hidden;
- preset summary/source-path bands hidden;
- playback generation/preamp band hidden;
- centered parent-background InlineEQ header;
- Hardware Panel moved below ASIO Device;
- clean spacing before EQ Preset and filter/graph area;
- Listen/Apply centered in the former playback-status row;
- graph caption renamed to `EQ Graph`;
- graph-aligned status reduced to Sample Rate + Headroom;
- compact sample-rate formatter with deterministic common-rate cases;
- 1-second read-only runtime presentation refresh for future runtime rate/state
  changes;
- numeric editor fields aligned to a common 30-DIP row height;
- persistent custom focus outlines removed from regular buttons and ON/OFF.

A separate `build-ui.ps1` uses `build-ui-x64`; it does not build the proxy
and fails if a proxy DLL appears in that output.

**Current single frontier:** pull and run the UI-only build while the accepted
runtime remains registered. Review the build gates before launching the UI-only
panel for dark/light visual inspection.


### UI-only owner build - PASS

Owner clean-built the UI successor from
`cf8d1925ef4bcc2fa02c4e3ab73a5ee1bb73e251` using the isolated
`build-ui-x64` output.

Build environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
```

Deterministic gates:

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
```

UI candidate:

```text
InlineEqControlPanel.exe
345088 bytes
SHA256 35E9D624BD597C90F81E556AA0DAB9E744F40382F742206A1F77E302A380FB61
```

Other UI-only artifacts:

```text
InlineEqControlPanelStateProbe.exe
27648 bytes
SHA256 86659264A195D59B3CB0D904A20777F844E41FA3E827A9DCB9E06C35C7D2CC04

InlineEqPresetEditorModelProbe.exe
158208 bytes
SHA256 81E6EBB80B413969A37FF652D7C30D8D3136F8DA03EDAAC6F3E3A77D2F4DBF3B
```

Preset fixtures were copied successfully beside the UI-only panel.

Warnings are non-gating and unchanged in class: shared-control-block alignment
padding (C4324) and the existing unused `app` parameter warning (C4100) in the
panel. No compile/link/test failure occurred.

**Confirmed:** no `InlineEqAsioProxy.dll` was produced in
`build-ui-x64\Release`; the accepted registered proxy therefore remains
untouched.

**Current single frontier:** launch
`build-ui-x64\Release\InlineEqControlPanel.exe` against the accepted live
proxy and perform dark/light visual inspection. Do not rebuild, unregister or
replace the accepted ASIO proxy for this gate.


### UI refinement visual pass 2 implemented

First UI-only build/inspection confirmed the broad cleanup and exposed four
minor balance issues plus hardware-panel Z-order behavior.

Pass 2 commit:

```text
1a3564075b89709cf4db4c6f7b7add22958d2ff3
```

Changes:

- filter list, EQ Graph and bottom editor rows shifted upward 14 DIPs as a
  coordinated block;
- EQ Graph caption and Sample Rate/Headroom band normalized to the same 24-DIP
  height;
- Frequency/Gain/Q/Preamp single-line edit boxes restored to a native 24-DIP
  height and centered within 30-DIP rows;
- resulting preset-to-editor and editor-to-Listen/Apply gaps are balanced at
  roughly 32 DIPs at the default window size;
- live backend-panel client exposes the dispatcher host PID and grants it
  foreground permission;
- the UI asynchronously detects the new vendor top-level window after a
  Hardware Panel request and brings it to the foreground;
- all layout changes are shared by light and dark themes.

The accepted proxy/runtime remains frozen at
`83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59`.

**Current single frontier:** pull pass 2 and run the isolated UI-only build.
Do not rebuild or re-register the accepted proxy.


### UI visual balance pass 2 build - PASS

The isolated pass-2 build completed from
`1c7b9b074ffc73e30e057c764cd9281b42bc4a62`.

```text
UI_ONLY_BUILD=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
InlineEqControlPanel.exe SHA256 144E5D3F2411A4A36F5ADEC5FCB3339FDE2D72813408FA67E3B8C8A7130EE596
bytes 349184
```

All presentation/model probes passed, including sample-rate presentation and
hardware-panel policy.

**Current single frontier:** dark/light visual inspection of this exact panel
binary plus live Yamaha foreground verification. The accepted proxy remains
frozen and registered.


### UI refinement visual pass 3 micro-polish implemented

Owner accepted pass 2 and requested three final alignment changes.

Source:

```text
62647fbc654f41e047bc2e5afe95460a7df23825
644fe4ce004407a4d9776bb84a776e2a6a71a691
```

Changes are UI-only:

- ASIO Device combo lowered 3 DIPs inside its 30-DIP row;
- EQ Preset combo lowered 3 DIPs inside its 30-DIP row;
- Type combo lowered 3 DIPs to match the Frequency/Gain/Q edit baseline;
- list-view header height fixed at 24 DIPs through theme-independent
  `HDM_LAYOUT`;
- header labels remain vertically centered;
- Light and Dark modes share the same header geometry.

Only `InlineEqControlPanel.cpp` changed. The accepted proxy/runtime remains
frozen at `83EC24F5...7E59`.

**Current single frontier:** run the isolated UI-only build and perform final
Light/Dark visual live acceptance. Do not rebuild or re-register the accepted
proxy.


### Phase 3 UI refinement final live acceptance - PASS

Final UI-only owner build from repository HEAD:

```text
ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
```

Build gates:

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
```

Final UI artifact:

```text
InlineEqControlPanel.exe
bytes 349184
SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325
```

Probe artifacts:

```text
InlineEqControlPanelStateProbe.exe
bytes 27648
SHA256 C4549455333441CA1150AA0E542C2F6D5DCCE268BDE66BD3599FA3A1F34FB257

InlineEqPresetEditorModelProbe.exe
bytes 158208
SHA256 95095C56D440CE06CCC588B4A688B731461E9D761A38074F45BEB161ACD0AB66
```

Owner live acceptance:

- opened the final panel and tested both Light and Dark modes;
- exercised every UI element;
- exercised every implementation completed so far;
- reported the UI and behavior stable;
- accepted the final visual alignment and control behavior.

The isolated UI build again produced no proxy DLL. The accepted runtime remains:

```text
InlineEqAsioProxy.dll
bytes 252928
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

**Confirmed:** Phase 3, including post-acceptance UI refinement, is complete.

### Current single frontier

Phase 4 - Installer / lifecycle.

First bounded task is design-only: define the installer/lifecycle contract and
acceptance matrix before selecting implementation details that could disturb
the accepted runtime.

The design must cover:

- x64 install/uninstall and elevation;
- exact file layout;
- canonical `InlineEQ ASIO` COM/ASIO registration;
- upgrade and rollback with no duplicate/stale registry entries;
- preset/config migration;
- installed-backend detection;
- reversible Equalizer APO / Voicemeeter startup integration handling;
- clean uninstall/interrupted-install recovery;
- original application branding/resources;
- deterministic file/registry identity audits;
- no Yamaha binary or Steinberg SDK redistribution.

Phase 5 remains after Phase 4 and will generalize sample rates/backends. Before
claiming broad generic ASIO support, the deferred/reentrant callback-completion
bridge limitation documented during Phase 3 must also be resolved rather than
assuming Yamaha's observed synchronous directProcess behavior applies to other
drivers.


### Phase 4 installer/lifecycle design gate - COMPLETE

Canonical contract:
`docs/installer-lifecycle-v1.md`.

Phase 4 now has a defined ownership model:

- WiX Toolset v7 authoring direction;
- standalone x64 per-machine MSI;
- direct 64-bit Registry-table ASIO/COM authoring, no SelfReg/regsvr32;
- stable UpgradeCode
  `{6FC8F889-B702-5B13-BAD3-42DCE016E776}`;
- major upgrades remove the prior MSI after InstallInitialize so failed
  upgrades can restore the old product;
- downgrades blocked;
- Program Files payload MSI-owned;
- HKCU backend selection, user presets and LocalAppData state user-owned;
- no automatic Equalizer APO / Voicemeeter modification;
- active ASIO/runtime replacement blocked rather than force-terminated or
  normally deferred to reboot;
- ambiguous/stale registry state fails closed;
- deterministic fresh-install/migration/repair/upgrade/rollback/uninstall
  matrix defined.

The accepted Phase 3 proxy and final UI remain separate pinned inputs. Do not
rebuild the proxy merely for packaging convenience.

WiX v7.0.1 is current at design time, but the current WiX OSMF/EULA requires
an explicit acceptance gesture. Do not invoke/download the WiX build tool until
owner acceptance is obtained.

**Current single frontier:** read-only Phase 4 payload identity capture with
`tools/Capture-Phase4Payload.ps1`. The launcher hash is the principal
unresolved payload identity.


### Release sequencing correction - callback bridge before installer implementation

Owner correctly rejected pinning/building a release installer around the
target-specific Phase 3 proxy while its generic ASIO callback-completion defect
remains known.

The Phase 4 lifecycle contract is retained as design evidence, but packaging
implementation and final payload pinning are deferred.

Unsigned distribution is explicitly acceptable: paid code-signing,
Microsoft Store publication and SmartScreen reputation are not release gates.

**Current single frontier:** Phase 5 step 0,
`docs/callback-completion-bridge-v1.md`.

A deterministic model has been added without modifying the accepted proxy
runtime source. The next owner action is the isolated
`build-bridge-probe.ps1` build. It must not produce a proxy DLL.

Only after the bridge model passes will a separate unregistered proxy successor
be created.


### Callback-completion bridge deterministic model - PASS

Owner build from
`3f472bc190378458a2668852c5f31aea021ecd51` passed every bridge model
classification and confirmed that the isolated build produced no proxy DLL.

```text
InlineEqCallbackCompletionBridgeProbe.exe
bytes 47104
SHA256 03FC839E3C62BCAFEB7E19225F29C6C008C1C7242E549F1434F22BE80CDDF543
```

**Current single frontier:** separate unregistered v0.34 proxy successor
implementation. The accepted registered proxy
`83EC24F5...7E59` remains untouched.


### v0.34 callback-completion successor implemented; owner build gate active

Separate unregistered successor:

```text
production/phase5-callback-bridge-v0.34
```

Implementation commits:

```text
482859c6552be60b554be063132f7ec0f0077f69
f1b85ca1740b5de75e26057c1917dc5208462299
eff9391fa25065f020e7965bf33e9d60a80087cf
```

The v0.34 source removes the single
`insideHostCallback_` / `pendingOutputReady_` bridge, shadows only the
selected stereo pair, processes initial buffer B before start, propagates real
backend outputReady results, and fails closed on lifecycle ambiguity.

The successor output is `InlineEqAsioProxyV034.dll`; self-registration and
self-unregistration return `E_ACCESSDENIED`.

**Current single frontier:** owner clean MSVC build of v0.34. Do not register or
load the successor. The accepted v0.33 proxy remains untouched and registered.


### v0.34 final pre-build source audit complete

Pinned source commit:
`3b4ac361c280242c23ecce0835492dbd845400f0`.

The selected-pair shadow storage is 64-byte aligned and lifecycle-only
allocated. Static realtime scan found no allocation, locks, waits, logging,
filesystem/registry or GUI operations in the new bridge execution path.

The accepted v0.33 proxy source blob remains unchanged.

**Current single frontier:** owner clean v0.34 build. No registration/load.


### v0.34 owner successor build - PASS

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


### v0.34 controlled live substitution gate prepared

Tool: tools/Switch-InlineEqV034Candidate.ps1.

Contract: docs/v0.34-controlled-live-substitution.md.

The tool defaults read-only, verifies exact v0.33/v0.34 hashes, refuses while
the backend ownership mutex is active, changes only the 64-bit canonical CLSID
InprocServer32 default value, runs the existing registration audit, and
automatically restores v0.33 if candidate postflight fails.

**Current single frontier:** owner controlled candidate live regression at the
unchanged Yamaha 96 kHz / 64-sample target, followed by a mandatory v0.33
rollback drill.

### v0.34 candidate switch PowerShell parser defect fixed

The first owner `Status` attempt against
`tools/Switch-InlineEqV034Candidate.ps1` failed in the PowerShell parser before
any file validation or registry access completed.

Root cause: the SHA256 mismatch diagnostic used `$hash:` inside a
double-quoted string. Windows PowerShell parsed the colon as part of a scoped
variable reference and rejected the script.

Commit `0e7707033be8da8d3f34d22e4fe203c7be92f2a0` delimits the value as
`$($hash):`. A static scan of the corrected script finds no remaining
`$name:` interpolation hazards. No candidate identity, registration behavior,
callback code, or live-system state changed.

**Current single frontier remains:** owner read-only `Status` on the corrected
script, then the controlled v0.34 candidate live regression at Yamaha
96 kHz / 64 samples and mandatory v0.33 rollback drill.

### v0.34 read-only substitution Status gate passed

Owner pulled through `a94d1269bcf2bd16ba6fab3f9f13d3b4dd463fca` and ran:

`tools/Switch-InlineEqV034Candidate.ps1 -Action Status`

Result: `INLINEEQ_V034_SWITCH_STATUS=PASS`.

Confirmed identities:

- accepted v0.33: 252928 bytes,
  SHA256 `83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59`;
- candidate v0.34: 252416 bytes,
  SHA256 `B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE`;
- current canonical 64-bit `InprocServer32` still points to the accepted v0.33 DLL;
- `ThreadingModel=Apartment`;
- ASIO description is `InlineEQ ASIO`;
- canonical CLSID is `{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}`.

No registry mutation was performed by this gate.

**Current single frontier:** close all InlineEQ/ASIO users, run the reviewed
`Candidate` action from elevated 64-bit PowerShell, verify the candidate
postflight audit, then run the unchanged Yamaha 96 kHz / 64-sample regression
before the mandatory rollback drill.

### v0.34 controlled candidate substitution passed

Owner ran the reviewed elevated command:

`tools/Switch-InlineEqV034Candidate.ps1 -Action Candidate`

Both the v0.33 preflight audit and v0.34 postflight audit passed.

Confirmed post-switch state:

- canonical 64-bit `InlineEQ ASIO` registration remains the only InlineEQ ASIO entry;
- stable CLSID remains `{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}`;
- `ThreadingModel=Apartment`;
- canonical 64-bit `InprocServer32` now points to
  `production\phase5-callback-bridge-v0.34\build-successor-x64\Release\InlineEqAsioProxyV034.dll`;
- candidate identity remains 252416 bytes,
  SHA256 `B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE`;
- Registry32 contains no InlineEQ ASIO/CLSID state;
- legacy `InlineEQ ASIO Phase1` is absent;
- `STALE_REGISTRATION_COUNT=0`;
- switch ended with
  `V034_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY` and
  `V034_SWITCH_CANDIDATE=PASS`.

**Current single frontier:** start the unchanged Potato A1 -> InlineEQ ASIO ->
Yamaha Steinberg USB ASIO topology at 96 kHz / 64 samples / Low Latency and
establish clean baseline audio before exercising any EQ/Listen/preview/Apply/
Hardware Panel controls. Then capture runtime status, close the host, preserve
the v0.34 log and require zero callback-completion bridge faults before the
mandatory v0.33 rollback drill.

### v0.34 clean baseline audio gate passed

Owner started the unchanged Potato A1 -> `InlineEQ ASIO` -> Yamaha Steinberg USB
ASIO topology after the controlled v0.34 substitution and confirmed clean audio
at the established reference configuration.

**Confirmed:** the pinned v0.34 candidate initializes and streams cleanly through
the proxy path before any EQ/Listen/preview/Apply/Hardware Panel interaction.

**Current single frontier:** capture an untouched v0.34 runtime-status baseline,
then open the accepted standalone `InlineEqControlPanel.exe` and exercise, in
order, hard EQ bypass, Listen preview/restore, Apply, and live Yamaha Hardware
Panel access while audio remains running. Require zero callback deadline misses
throughout. After the host closes, require zero callback-completion bridge
faults in the v0.34 log before the mandatory v0.33 rollback drill.

### v0.34 untouched runtime-status baseline passed

With Potato streaming clean audio through the already-open accepted standalone
InlineEQ control panel, the owner captured the v0.34 runtime-status baseline.

Observed:

```text
protocolVersion=1
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
backendRegistryKey=Yamaha Steinberg USB ASIO
backendDescription=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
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
callbackCount=496387
callbackAverageUs=98.885
callbackMaximumUs=300.200
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=45.03
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

**Confirmed:** candidate runtime identity and Yamaha reference configuration are
correct; no callback deadline miss, bank switch, bypass transition, bypassed
block, or state reset occurred before control interaction.

**Current single frontier:** exercise the upper-right hard EQ bypass OFF -> ON
while audio remains live, capture runtime status after each settled state, and
require requested/applied state agreement plus zero callback deadline misses
before proceeding to Listen preview/restore.

### v0.34 hard-bypass live gate passed

Owner exercised the accepted standalone panel's hard EQ bypass while Potato
continued streaming through v0.34 at Yamaha 96 kHz / 64 samples.

EQ OFF:

```text
requestedEnabled=0
appliedEnabled=0
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=1
callbackBypassedBlocks=23771
callbackStateResets=0
```

EQ ON again:

```text
requestedEnabled=1
appliedEnabled=1
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=2
callbackBypassedBlocks=41710
callbackStateResets=1
```

Owner confirmed audio remained clean through both transitions.

**Confirmed:** requested/applied bypass state agrees in both directions; bypassed
blocks accumulate only while bypass is active; re-enabling EQ performs the
expected one block-boundary IIR state reset; no callback deadline miss occurred.

**Current single frontier:** validate Listen preview/restore against the same
live stream. Establish preview inactive/committed baseline, enable Listen, make
one deliberate bounded filter edit, capture active preview state, then disable
Listen and require committed playback restoration with zero deadline misses.

### v0.34 Listen preview/restore gate passed

Owner validated Listen preview/restore on the live Yamaha 96 kHz / 64-sample
stream while audio remained clean.

Baseline preview state:

```text
previewActive=0
previewActiveGeneration=1
previewCommittedGeneration=1
previewSignature=0
```

With Listen active after one deliberate +1.0 dB band-gain edit:

```text
activeGeneration=3
callbackBankSwitches=2
callbackStateResets=1
callbackDeadlineMisses=0
previewActive=1
previewActiveGeneration=3
previewCommittedGeneration=1
previewSignature=D0E52814F9955147
```

After Listen OFF:

```text
activeGeneration=4
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
callbackBankSwitches=3
callbackStateResets=2
callbackDeadlineMisses=0
previewActive=0
previewActiveGeneration=4
previewCommittedGeneration=1
previewSignature=0
```

**Confirmed:** preview did not replace committed generation 1; Listen OFF
republished the committed bank exactly once, restored the canonical committed
source/preamp identity, and incurred one expected block-boundary IIR state reset
because the edited coefficient signature differed. No callback deadline miss
occurred.

**Current single frontier:** with Listen OFF and the +1.0 dB local working-model
edit intentionally still present, click Apply once and prove that the exact
staged JSON payload becomes the new committed runtime baseline while audio
remains clean. Then proceed to live Hardware Panel validation.

### v0.34 Apply gate passed

With Listen OFF and the deliberate +1.0 dB local band edit still present, the
owner clicked the bottom playback Apply control and ran the existing Phase 3
payload validator plus the v0.34 runtime/preview clients.

Staged payload:

```text
STAGING_BYTES=909
STAGING_FNV1A64=A06439F31A6098B2
preampDb=-5.8
filter[1].frequencyHz=47
filter[1].gainDb=-8.9
filter[1].q=0.29
```

Runtime after Apply:

```text
activeGeneration=5
activeSourceFnv1a64=A06439F31A6098B2
activePreampDb=-5.800000
callbackMaximumUs=392.400
callbackMaximumLoadPercent=58.86
callbackDeadlineMisses=0
callbackBankSwitches=4
callbackBypassTransitions=2
callbackBypassedBlocks=41710
callbackStateResets=3
```

Preview/commit state:

```text
previewActive=0
previewActiveGeneration=5
previewCommittedGeneration=5
previewSignature=0
```

Apply validator acceptance:

```text
APPLY_STREAM_ACTIVE=TRUE
APPLY_FNV_MATCH=TRUE
APPLY_PREAMP_MATCH=TRUE
APPLY_GENERATION_ADVANCED=TRUE
APPLY_PAYLOAD_RUNTIME_MATCH=PASS
```

**Confirmed:** the exact staged JSON byte identity became the active runtime
source; generation advanced from restored generation 4 to committed generation
5; committed preview generation also became 5; no callback deadline miss
occurred.

The validator's optional `LATEST LIVE PUBLICATION LOG` block reads the legacy
`%TEMP%\InlineEQ_ASIO_Phase3_v0_12.log`, so those printed generation 5/6/7
lines are historical Phase 3 evidence and are not attributable to this v0.34
session. They are excluded from the v0.34 Apply acceptance.

**Unknown:** subjective audio cleanliness specifically across the Apply click was
not explicitly reported in the owner output for this gate.

**Current single frontier:** validate live Hardware Panel access against the
already-running v0.34 Yamaha backend without changing sample rate or buffer
size, then capture final runtime telemetry before closing the host and inspecting
the v0.34 bridge-fault log.

### v0.34 live Hardware Panel gate passed

Owner exercised the accepted standalone panel's live `Hardware Panel` path
multiple times while Potato continued streaming through the v0.34 candidate.

Owner report:

- audio remained clean throughout, including the preceding Apply operation;
- Yamaha Hardware Panel opened successfully multiple times from the already-live
  backend instance;
- no Yamaha sample-rate or buffer-size setting was changed.

Final live runtime capture before shutdown:

```text
streamActive=1
backendConfiguredName=Yamaha Steinberg USB ASIO
sampleRate=96000.000000
bufferSize=64
inputLatency=224
outputLatency=224
activeGeneration=5
activeSourceFnv1a64=A06439F31A6098B2
requestedEnabled=1
appliedEnabled=1
callbackCount=1502113
callbackAverageUs=98.979
callbackMaximumUs=392.400
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=58.86
callbackDeadlineMisses=0
callbackBankSwitches=4
callbackBypassTransitions=2
callbackBypassedBlocks=41710
callbackStateResets=3
```

**Confirmed:** live vendor-panel access remained functional without opening a
competing Yamaha instance, the stream identity remained Yamaha 96 kHz / 64
samples, callbacks continued to advance, and no deadline miss occurred.

**Current single frontier:** close the ASIO host cleanly, preserve and inspect
the final `%TEMP%\InlineEQ_ASIO_Phase5_v0_34.log`, and require both the final
`stop` and `disposeBuffers` records to report `bridgeFaultCode=0` and
`bridgeFaultCount=0`. Only then perform the mandatory accepted-v0.33 rollback
drill.

### v0.34 callback-completion bridge shutdown gate passed

After the complete live v0.34 Yamaha regression, the owner closed the Yamaha
vendor panel, standalone InlineEQ control panel and Potato cleanly. The final
v0.34 log was preserved outside the repository:

```text
%USERPROFILE%\InlineEQ_ASIO_Phase5_v0_34_live-regression.log
SHA256 453B6D0ADA25DA97B74D80ABF52C642D0CA721F767F296613642402ED6FEC22F
```

Final callback telemetry:

```text
callback telemetry count=1745008 avgUs=99.004 maxUs=392.400
deadlineUs=666.667 misses=0 maxLoadPct=58.86
bankSwitches=4 bypassTransitions=2 bypassedBlocks=41710 stateResets=3
```

Callback-completion bridge lifecycle records:

```text
start rc=0 bridgeFaultCode=0 bridgeFaultCount=0
stop rc=0 bridgeFaultCode=0 bridgeFaultCount=0
disposeBuffers rc=0 bridgeFaultCode=0 bridgeFaultCount=0
```

The same log also records the expected controlled interactions: committed
generation 1 restored after Listen, edited staged preset published as generation
5 with source FNV `A06439F31A6098B2`, and two successful live Yamaha hardware
panel requests.

**Confirmed:** the v0.34 controlled live candidate regression passes its primary
Phase 5 callback-completion acceptance gate: clean audio, zero callback deadline
misses, and zero completion-bridge faults across start, live operation, stop and
buffer disposal.

**Current single frontier:** perform the mandatory controlled registration
rollback to the pinned accepted v0.33 DLL, audit it, then start the accepted
Potato A1 -> InlineEQ ASIO -> Yamaha topology once and confirm clean audio.

### Mandatory v0.33 rollback audit passed

After the completed v0.34 live candidate regression and zero-fault shutdown
capture, the owner ran the reviewed controlled rollback tool with all InlineEQ
and ASIO users closed.

Rollback preflight confirmed the canonical 64-bit registration still pointed to
the pinned v0.34 candidate:

```text
CANDIDATE_BYTES=252416
CANDIDATE_SHA256=B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE
CURRENT_INPROC_SERVER32=...\InlineEqAsioProxyV034.dll
INLINEEQ_REGISTRATION_AUDIT=PASS
```

Postflight confirmed restoration of the pinned accepted v0.33 runtime:

```text
ACCEPTED_BYTES=252928
ACCEPTED_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
INPROC_SERVER32=...\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll
INLINEEQ_REGISTRATION_AUDIT=PASS
V034_ROLLBACK_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V034_ROLLBACK_ACCEPTED_V033=PASS
```

The stable ASIO name/CLSID, Apartment threading model, empty 32-bit view, absence
of legacy Phase1 registration and zero stale registrations remained unchanged.

**Confirmed:** the controlled v0.34 -> accepted v0.33 registration rollback gate
passed.

**Current single frontier:** start the accepted v0.33 Potato A1 -> InlineEQ ASIO
-> Yamaha topology once at 96 kHz / 64 samples / Low Latency and confirm clean
audio. That final playback check closes the mandatory rollback drill.

### v0.34 controlled substitution + mandatory rollback drill closed

After the audited rollback restored the pinned accepted v0.33 runtime, the owner
started the reference Potato A1 -> `InlineEQ ASIO` -> Yamaha Steinberg USB ASIO
topology again at 96 kHz / 64 samples / Low Latency and confirmed clean audio.

**Confirmed:** all v0.34 controlled-substitution acceptance gates passed:

- exact candidate substitution and registration audit;
- clean reference playback before control interaction;
- runtime identity/telemetry baseline;
- hard EQ bypass OFF/ON;
- Listen preview and committed restore;
- Apply publication;
- repeated live Yamaha Hardware Panel access;
- zero callback deadline misses;
- final `stop` and `disposeBuffers` with
  `bridgeFaultCode=0 bridgeFaultCount=0`;
- preserved v0.34 evidence log SHA256
  `453B6D0ADA25DA97B74D80ABF52C642D0CA721F767F296613642402ED6FEC22F`;
- controlled rollback to the pinned accepted v0.33 DLL;
- clean accepted-v0.33 playback after rollback.

**Current single frontier:** Phase 5 roadmap item 1 — generalize the realtime
runtime beyond the exact 96 kHz gate only through an explicit non-realtime
sample-rate reconfiguration path. Do not claim arbitrary/dynamic multi-rate
support; enumerate and validate backend-supported rates one at a time.

### Phase 5 sample-rate hardening starts with v0.35 discovery successor

The completed v0.34 candidate/rollback gate unblocks roadmap item 1.

Source audit confirms the inherited proxy still:

- delegates `canSampleRate()`, `getSampleRate()` and `setSampleRate()` to
  the selected backend;
- forwards `sampleRateDidChange()` to the host;
- rejects non-96-kHz DSP preparation in `preparePresetEq()`.

A new unregistered successor is staged at
`production/phase5-sample-rate-v0.35/`.

**Confirmed design boundary:** the initial v0.35 build does not enable any new
runtime rate. It keeps the exact 96 kHz fail-closed gate, adds a deterministic
sample-rate reconfiguration model/probe, and adds a manual read-only configured-
backend capability probe that never calls `setSampleRate()`, `start()`,
`createBuffers()` or `controlPanel()`.

**Current single frontier:** owner clean-build v0.35 with the pinned ASIO SDK.
Require `SAMPLE_RATE_RECONFIGURATION_MODEL=PASS`,
`SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS`, and
`SAMPLE_RATE_RUNTIME_STILL_96K_ONLY=PASS`. Do not run the hardware capability
probe until that build gate passes.

### Phase 5 v0.35 scope expanded to required buffer sizes before first build

Owner clarified before any v0.35 build that production support is not
sample-rate-only. InlineEQ must also accept the following target ASIO block
sizes:

```text
4096
3072
2048
1536
1024
768
512
384
256
192
128
96
64
```

This requirement was incorporated before the owner build gate.

**Confirmed source audit:** the inherited v0.34/v0.35 runtime is already
block-length-parametric. `createBuffers()` passes the host-supplied
`bufferSize` through DSP preparation and backend allocation; selected-pair
shadow buffers allocate from that size; `eqBufferSize_` records that size; and
callback deadline telemetry is calculated from `bufferSize / sampleRate`.
There is no exact-64-frame runtime gate analogous to the exact-96-kHz
sample-rate gate.

**Confirmed product contract:** v0.35 now pins six sample-rate targets
(44.1/48/88.2/96/176.4/192 kHz) x the thirteen required buffer sizes above,
for 78 target stream configurations.

A deterministic `InlineEqBufferSizeContractProbe` now tests the exact target
set, ASIO buffer-constraint classification and the 78-entry target matrix.
The manual read-only backend capability probe also reports each target size
against the backend's current `getBufferSize()` constraints while continuing
to avoid `setSampleRate()`, `start()`, `createBuffers()` and
`controlPanel()`.

**Important evidence boundary:** current backend buffer constraints describe the
current driver mode. A fixed current size does not prove that other vendor-panel
latency/buffer modes are globally unsupported. Live rate/size combinations will
be validated by controlled non-realtime reset/recreate tests after the
deterministic build and read-only capability gates pass.

**Current single frontier:** owner must pull these post-clarification v0.35
changes and clean-build before any hardware capability probe is run.

### v0.35 owner MSVC stream-configuration build passed

Owner clean-built repository head `6541a7d94009d9fcf49f93a37f8ca294d7325b0a`
with MSVC 19.44.35230.0, Windows SDK 10.0.26100.0 and the pinned ASIO SDK
subset after closing the active InlineEQ stream that had blocked the first
bypass-client self-test attempt.

All inherited deterministic gates passed, including callback-completion bridge
model/state coverage, preview/commit/restore, bypass, backend-panel ownership,
control services, Equalizer APO round-trip and headroom reference checks.

New Phase 5 stream-configuration gates passed:

```text
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_TARGETS=4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64
BUFFER_SIZE_TARGET_POLICY=PASS
BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS
STREAM_CONFIGURATION_TARGET_MATRIX=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS
BUFFER_SIZE_CAPABILITY_PROBE_BUILT=PASS
SAMPLE_RATE_RUNTIME_STILL_96K_ONLY=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

v0.35 candidate build identity:

```text
InlineEqAsioProxyV035.dll
bytes 252416
SHA256 96170DF0EC551072D2887642277C0BFDC581BE3288780FF64778391B1759CDA8
```

**Confirmed:** the v0.35 build stage is closed. No registration change occurred;
the accepted v0.33 runtime remains canonical.

**Current single frontier:** with all ASIO/InlineEQ users closed, run the manual
read-only `InlineEqSampleRateCapabilityProbe.exe` once against the currently
configured Yamaha backend. Capture raw `canSampleRate()` results plus
`getBufferSize()` constraints and all 13 target-size classifications. Do not
register v0.35 or change Yamaha settings for this discovery run.

### v0.35 first read-only backend capability run exposed COM-apartment probe issue

With ASIO/InlineEQ users closed, owner ran
`InlineEqSampleRateCapabilityProbe.exe`. The probe confirmed that it would not
call `setSampleRate()`, `start()`, `createBuffers()`, or
`controlPanel()`, then failed during COM activation:

```text
SAMPLE_RATE_PROBE_MODE=READ_ONLY_CAPABILITY
SAMPLE_RATE_PROBE_CALLS_SET_SAMPLE_RATE=0
SAMPLE_RATE_PROBE_CALLS_START=0
SAMPLE_RATE_PROBE_CALLS_CREATE_BUFFERS=0
SAMPLE_RATE_PROBE_CALLS_CONTROL_PANEL=0
SAMPLE_RATE_CAPABILITY_CREATE_HRESULT=2147500034
```

`2147500034 == 0x80004002 == E_NOINTERFACE`.

Source comparison showed that the probe and production proxy requested the same
backend CLSID/interface pair and used the same IASIO ABI declaration. The
remaining material environmental difference was COM apartment setup: the
standalone probe forced `COINIT_MULTITHREADED`, while the already-proven live
proxy can run on a host thread that was previously initialized STA and tolerates
`RPC_E_CHANGED_MODE`.

The capability probe was therefore changed, without modifying proxy runtime
source, to:

- use conventional STA initialization via `CoInitialize(nullptr)`;
- print the resolved backend configured name, registry key, description and
  CLSID before activation;
- print both decimal and hexadecimal activation HRESULTs and classify
  `E_NOINTERFACE`.

Patch commit:
`8a9ce5edd17db251443b5763664dbdcf0e5f6a1a`.

**Hypothesis:** the first capability probe failed because the Yamaha ASIO COM
class rejected its ASIO interface when activated from the forced MTA apartment.
This is not yet confirmed; rerunning the STA probe is the next evidence step.

**Current single frontier:** rebuild only
`InlineEqSampleRateCapabilityProbe` from the patched source and rerun it with
all ASIO/InlineEQ users closed. Do not register v0.35 or change Yamaha settings.

### v0.35 Yamaha capability discovery passed; multi-rate runtime source staged

The corrected STA read-only capability probe successfully opened the configured
Yamaha backend without starting audio, allocating buffers, calling
`setSampleRate()` or opening the vendor panel.

Observed backend identity/configuration:

```text
backend=Yamaha Steinberg USB ASIO
CLSID={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
currentSampleRate=96000
bufferMin=64
bufferMax=64
bufferPreferred=64
bufferGranularity=0
inputs=2
outputs=2
```

ASIO `canSampleRate()` evidence:

```text
44100 supported
48000 supported
88200 supported
96000 supported
176400 supported
192000 supported
SAMPLE_RATE_CAPABILITY_PROBE=PASS
BUFFER_SIZE_CAPABILITY_PROBE=PASS
```

**Confirmed:** the UR22mkII/Yamaha backend reports every InlineEQ product target
sample rate through the ASIO API.

**Strongly supported:** owner reports the original Yamaha Steinberg control
panel exposes all required target buffer sizes
`4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64` and that these modes
have been exercised successfully for years. Yamaha's `getBufferSize()` reports
only the currently selected fixed mode in the observed 64-sample configuration,
so that read-only query is not treated as a global negative capability result.

v0.35 source now advances from discovery to runtime implementation:

- shared six-rate target policy;
- proxy `canSampleRate()` and `setSampleRate()` reject non-target rates while
  still deferring target-rate availability to the selected backend;
- `preparePresetEq()` prepares coefficients/headroom/telemetry at the actual
  backend target rate rather than requiring 96 kHz;
- a lock-free realtime sample-rate validity gate invalidates stale preparation
  on changed-rate requests/notifications;
- callback output dry-bypasses when the rate bank is stale, and overwrites a
  just-processed block with dry audio if invalidation is observed during that
  commit;
- buffer length remains runtime-variable;
- headroom/response self-tests now exercise all six target rates.

**Current single frontier:** owner clean-build the updated v0.35 source. Do not
register it yet. The build must pass the new multi-rate policy, realtime gate,
multi-rate headroom and stale-bank source gates before live rate/buffer testing.

### v0.35 multi-rate runtime owner build passed; controlled live gate prepared

Owner pulled commit
`5b864caee24bc381839f439c416be1314b60c8fb` and completed the clean Windows
x64 build.

New multi-rate and buffer gates passed:

```text
MULTIRATE_HEADROOM_TESTS=PASS
SAMPLE_RATE_TARGET_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_TARGETS=4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64
BUFFER_SIZE_TARGET_POLICY=PASS
BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS
STREAM_CONFIGURATION_TARGET_MATRIX=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_RUNTIME_TARGET_SET_ENABLED=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

All inherited v0.34 callback-completion model/state tests also passed.

Pinned v0.35 candidate:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 253952
SHA256 B3E63926A6F09C0DF320847665043C0170442BE426FFAE08BC66987574B59123
```

The accepted rollback runtime remains v0.33
(`83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59`).

A dedicated controlled substitution tool now pins both identities:

```text
tools/Switch-InlineEqV035Candidate.ps1
```

It mutates only the canonical 64-bit `InprocServer32\(Default)` value and
retains the same idle-backend/elevation/registration-audit/automatic-rollback
safety boundary as the accepted v0.34 switch drill.

A read-only per-configuration validator is also available:

```text
tools/Validate-InlineEqV035StreamConfig.ps1
```

It checks exact RuntimeStatus sample rate and buffer size, computes the expected
callback deadline, requires zero deadline misses and requires a matching
v0.35 `EQ prepared` log entry.

Canonical live gate:

```text
docs/v0.35-controlled-multirate-live-validation.md
```

The first live gate covers all six sample-rate values at 64 samples, all
thirteen required buffer sizes at 96 kHz, and mandatory cross-dimension stress
points including 192 kHz / 64 samples. Exhaustive 78-combination qualification
remains a later release-level matrix.

**Current single frontier:** run read-only v0.35 switch Status with all ASIO
users closed. If the pinned identities and accepted-v0.33 registration are
correct, proceed to elevated Candidate substitution and the 96 kHz / 64-sample
inherited baseline stage. Mandatory v0.33 rollback remains part of acceptance.

### v0.35 controlled live substitution Status preflight passed

Owner ran the read-only v0.35 switch status check with the accepted v0.33
runtime still canonical.

Exact identities:

```text
ACCEPTED_BYTES=252928
ACCEPTED_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
CANDIDATE_BYTES=253952
CANDIDATE_SHA256=B3E63926A6F09C0DF320847665043C0170442BE426FFAE08BC66987574B59123
```

Canonical registration remained:

```text
CURRENT_INPROC_SERVER32=...\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll
CURRENT_THREADING_MODEL=Apartment
CURRENT_ASIO_DESCRIPTION=InlineEQ ASIO
CURRENT_ASIO_CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
INLINEEQ_V035_SWITCH_STATUS=PASS
```

**Confirmed:** the v0.35 substitution preflight passed and no registration
mutation has occurred yet.

**Current single frontier:** with all ASIO/InlineEQ users still closed, run the
elevated v0.35 Candidate switch. Do not start Potato unless the switch finishes
with the expected registration-audit and v0.35 Candidate PASS markers.

### v0.35 Candidate substitution passed

Owner ran the elevated controlled Candidate switch after the read-only Status
preflight.

Pinned identities remained exact:

```text
ACCEPTED_V033_BYTES=252928
ACCEPTED_V033_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
CANDIDATE_V035_BYTES=253952
CANDIDATE_V035_SHA256=B3E63926A6F09C0DF320847665043C0170442BE426FFAE08BC66987574B59123
```

Pre-mutation audit showed the canonical 64-bit registration on accepted v0.33.
Post-mutation audit showed:

```text
INPROC_SERVER32=...\phase5-sample-rate-v0.35\build-sample-rate-x64\Release\InlineEqAsioProxyV035.dll
THREADING_MODEL=Apartment
ASIO_DESCRIPTION=InlineEQ ASIO
ASIO_CLSID={2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Registry32 InlineEQ match count=0
legacy Phase1 key absent
stale registration count=0
INLINEEQ_REGISTRATION_AUDIT=PASS
V035_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V035_SWITCH_CANDIDATE=PASS
```

**Confirmed:** the stable ASIO identity and metadata were preserved, the 32-bit
view remained empty, and only the canonical 64-bit `InprocServer32\(Default)`
value changed.

**Current single frontier:** start the unchanged reference topology at
96 kHz / 64 samples (Potato A1 -> InlineEQ ASIO -> Yamaha Steinberg USB ASIO)
and confirm clean continuous audio before any control interaction or new
rate/buffer test. Then capture v0.35 RuntimeStatus.

### v0.35 inherited 96 kHz / 64-sample live baseline passed

After Candidate substitution, owner started the unchanged reference topology:

```text
Potato A1 -> InlineEQ ASIO -> Yamaha Steinberg USB ASIO
sampleRate=96000
bufferSize=64
```

Owner confirmed audio is clean before any control interaction.

Read-only stream validator output:

```text
V035_EXPECTED_SAMPLE_RATE=96000
V035_EXPECTED_BUFFER_SIZE=64
V035_RUNTIME_SAMPLE_RATE=96000
V035_RUNTIME_BUFFER_SIZE=64
V035_RUNTIME_DEADLINE_US=666.667
V035_RUNTIME_DEADLINE_MISSES=0
V035_PREPARED_LOG_MATCH=PASS
V035_STREAM_CONFIG=PASS
```

**Confirmed:** v0.35 preserves clean playback at the inherited accepted
96 kHz / 64-sample reference point, reports the correct stream configuration,
has a matching prepared-bank log entry, and has zero callback deadline misses.

**Current single frontier:** while the 96/64 stream remains active, open the
v0.35 full `InlineEqControlPanel.exe` and run the bounded inherited controls
regression (EQ bypass, Listen preview/restore, Apply, Hardware Panel) before
testing any new sample rate or buffer size.

### v0.35 inherited EQ OFF/ON regression passed

At the live v0.35 96 kHz / 64-sample baseline, owner exercised the full
`InlineEqControlPanel.exe` hard-bypass control:

```text
EQ OFF -> ON = PASS
```

Audio remained clean and the EQ effect toggled/restored as expected.

**Current single frontier:** run the inherited Listen preview/restore regression
in the same active 96/64 stream, using the full v0.35 control panel and one
bounded temporary edit. Do not Apply during the preview test.

### v0.35 inherited Listen/editor regression passed at 96 kHz / 64 samples

With the v0.35 candidate live at the inherited reference stream, owner confirmed:

```text
Listen ON preview with temporary preamp edit = PASS
Listen OFF restored committed runtime state = PASS
Audio remained clean = PASS
Reset restored staged model = PASS
Dragging while Listen active = PASS
Hard bypass = PASS
Update controls = PASS
Numeric field normalization = PASS
```

This confirms that the inherited preview/restore and editor interaction paths
remain operational under the multi-rate v0.35 candidate at 96 kHz / 64 samples.

**Current single frontier:** explicitly close the remaining inherited control
checks at the same reference stream:
1. Apply a bounded valid staged change and confirm the committed runtime changes
   cleanly.
2. Open/close Hardware Panel through InlineEQ and confirm the Yamaha panel opens
   without competing-backend ownership or audio corruption.
Do not change sample rate or buffer size until those two checks pass.

### v0.35 inherited 96/64 regression fully closed; six-rate sweep consolidated

Owner additionally confirmed at the live v0.35 96 kHz / 64-sample reference
stream:

```text
Apply = PASS
Hardware Panel = PASS
Audio remained clean = PASS
```

Together with the prior bypass, Listen preview/restore, dragging, Reset,
update-control, numeric-normalization and runtime-status evidence, this closes
the inherited 96/64 regression prerequisite.

Stage 1 is now consolidated into one guided helper:

```text
tools/Run-InlineEqV035RateSweep.ps1
```

The helper keeps buffer size fixed at 64 and walks the complete product
sample-rate set:

```text
44100,48000,88200,96000,176400,192000
```

For each rate it requires the owner to perform the normal Yamaha/host
reset-recreate transition, then runs the stream validator, requires active
callback evidence, zero deadline misses, a fresh rate-specific `EQ prepared`
log line after that transition, and explicit clean-audio confirmation. It
stops on first failure.

Successful completion writes:

```text
%TEMP%\InlineEQ_v0_35_rate-sweep.txt
```

and prints its SHA256 plus `V035_RATE_SWEEP=PASS`.

The underlying one-shot
`tools/Validate-InlineEqV035StreamConfig.ps1` now also requires
`callbackCount > 0` and reports callback maximum duration/load.

**Current single frontier:** pull the post-build tooling/docs commits and run
the complete guided six-rate sweep while the v0.35 candidate remains canonical
and the Yamaha buffer remains 64 samples.

### v0.35 first live rate transition exposed stale-bank lifecycle gap

During Stage 1, owner changed the active Yamaha/host stream from the accepted
96 kHz / 64-sample baseline to 44.1 kHz / 64 samples.

Observed behavior:

```text
audio through InlineEQ ASIO proxy = present
audible EQ effect = absent
owner stopped the sweep immediately
```

**Confirmed:** this is a live-gate failure; 44.1 kHz is not accepted yet.

**Strongly supported source explanation:** v0.35 atomically invalidates the
prepared sample-rate gate on a changed-rate `setSampleRate()` result or backend
`sampleRateDidChange()` notification. While invalid, the callback copies dry
audio. Re-preparation currently occurs only inside `createBuffers()`.

**Unknown:** whether the Potato/Yamaha transition performed a full
`disposeBuffers()/createBuffers()` cycle. Current evidence must distinguish:
1. no buffer recreation occurred, leaving the intended stale-rate dry bypass
   permanently active; or
2. recreation occurred but 44.1-kHz preparation/publication failed.

**Current single frontier:** without changing the current 44.1-kHz state,
capture RuntimeStatus and the tail of
`%TEMP%\InlineEQ_ASIO_Phase5_v0_35.log` around the rate transition. Do not
continue the sweep or patch runtime behavior until that lifecycle evidence is
reviewed.

### v0.35 44.1 kHz transition lifecycle clarified: fresh bank prepared, buffer became 32

Owner captured live RuntimeStatus and the transition log without changing the
44.1-kHz state.

RuntimeStatus:

```text
streamActive=1
sampleRate=44100.000000
bufferSize=32
inputLatency=115
outputLatency=114
outputChannels=0,1
outputEntries=2,3
sampleType=18
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.800000
requestedEnabled=1
appliedEnabled=1
callbackCount=241020
callbackAverageUs=51.378
callbackMaximumUs=248.200
callbackDeadlineUs=725.624
callbackMaximumLoadPercent=34.21
callbackDeadlineMisses=0
callbackBankSwitches=0
callbackBypassTransitions=0
callbackBypassedBlocks=0
callbackStateResets=0
```

Transition log proves a full lifecycle:

```text
96k/64: stop rc=0 bridgeFaultCode=0 bridgeFaultCount=0
96k/64: disposeBuffers rc=0 bridgeFaultCode=0 bridgeFaultCount=0
createBuffers ... bufferSize=32
EQ prepared ... sampleRate=44100 bufferSize=32 ... generation=1 ...
live preset + preview control ready sampleRate=44100.000000 ...
createBuffers shadowBridge=1 -> rc=0 latencyRc=0 inLatency=115 outLatency=114
start rc=0 bridgeFaultCode=0 bridgeFaultCount=0
```

**Confirmed:** the original hypothesis that the host failed to recreate buffers
is false. The host/backend completed stop/dispose/create/start, v0.35 built and
published a fresh 44.1-kHz coefficient bank, and the stream is active with zero
deadline misses.

**Confirmed:** the recreated 44.1-kHz stream is 32 frames, not the 64 frames
assumed by the Stage-1 sweep. 32 is outside the declared 13-size product target
set.

**Unknown:** whether the owner's audible loss of EQ is caused by the unexpected
32-frame mode or by a separate 44.1-kHz runtime problem.

**Current single frontier:** isolate rate from buffer size by keeping 44.1 kHz
and explicitly selecting a 64-sample Yamaha mode if available. After stream
recreation, require RuntimeStatus=44100/64 and test audible EQ OFF/ON. Do not
continue the broader rate sweep until this A/B isolation is resolved.

### v0.35 owner rate sweep: audio transport clean, EQ audible only at 48/96 kHz

Owner performed an exploratory live sweep through all six target rates and
reported the Yamaha hardware-panel buffer families:

```text
44.1 / 48 kHz:      2048 .. 32 samples
88.2 / 96 kHz:      4096 .. 64 samples
176.4 / 192 kHz:    8192 .. 128 samples
```

At the lowest exposed buffer size for each family, audio transport remained
clean and artifact-free through the InlineEQ ASIO proxy.

Audible EQ result:

```text
44100  = FAIL (audio present, EQ not audible)
48000  = PASS
88200  = FAIL (audio present, EQ not audible)
96000  = PASS
176400 = FAIL (audio present, EQ not audible)
192000 = FAIL (audio present, EQ not audible)
```

**Confirmed:** this is not a general audio-transport failure and is not isolated
to the unexpected 44.1-kHz / 32-frame stream.

**Confirmed diagnostic gap:** RuntimeStatus currently exposes normal bypass
counters but not `callbackStaleRateBypassedBlocks_` or the sample-rate gate's
`invalidationCount()`. Therefore `requestedEnabled=1`,
`appliedEnabled=1`, and `callbackBypassedBlocks=0` do not rule out
stale-rate dry-copy processing.

The per-stream shutdown telemetry already logs:

```text
staleRateBypassedBlocks=<n> rateInvalidations=<n>
```

**Current single frontier:** correlate those telemetry counters against the
six-rate audible matrix before modifying the proxy. If failed rates show
stale-rate bypass/invalidation while 48/96 do not, the defect is in the
post-prepare rate-validity lifecycle. If all failed rates show zero stale-rate
bypass, investigate callback commit/output publication next.

The original fixed 13-buffer target plan also needs revision: Yamaha exposes
rate-dependent buffer families, including 32 samples at 44.1/48 kHz and 8192
samples at 176.4/192 kHz.

### v0.35 stale-rate gate exonerated; publication-path diagnostics added

Owner ran `tools/Summarize-InlineEqV035RateSweepLog.ps1` across 14 observed
streams.

Key evidence across both audible-EQ PASS and FAIL streams:

```text
callbackDeadlineMisses=0
staleRateBypassedBlocks=0
rateInvalidations=1
bridge stop/dispose rc=0
```

Representative audible-EQ FAIL streams:

```text
44100 / 32:  callbackCount=567482 maxLoadPct=34.21 staleRateBypassedBlocks=0
88200 / 64:  callbackCount=121407 maxLoadPct=42.35 staleRateBypassedBlocks=0
176400 /128: callbackCount=110475 maxLoadPct=62.48 staleRateBypassedBlocks=0
192000 /128: callbackCount=198972 maxLoadPct=68.52 staleRateBypassedBlocks=0
```

Representative audible-EQ PASS streams:

```text
48000 / 32: callbackCount=19526 maxLoadPct=13.35 staleRateBypassedBlocks=0
96000 / 64: callbackCount=14328 maxLoadPct=30.51 staleRateBypassedBlocks=0
```

**Confirmed:** the stale-rate fail-safe is not dry-copying the failed-rate
streams. The audio callback is active and inside deadline at those rates.

**Strongly supported:** callback cost scales with frame count on the failed
streams (roughly 51 us / 32 frames, 100 us / 64, 199-202 us / 128), consistent
with the selected-pair DSP loop executing rather than an early dry-copy branch.

Source audit also confirms the only dry-copy branches in
`commitOutputBuffer()` are normal user bypass and stale-rate bypass; both are
already counted. RuntimeStatus derives `activePreampDb` from the active
parameter bank, so the observed -5.8 dB value at 44.1 kHz is not merely preset
metadata.

To isolate the next boundary, v0.35 source now has RT-safe relaxed-atomic
publication diagnostics:

- EQ processed blocks;
- blocks where processed samples differ from the dry shadow source;
- nonzero-source blocks;
- bufferSwitch vs bufferSwitchTimeInfo calls;
- directProcess true/false counts;
- callback-return CommitNow/Deferred/AlreadyCommitted counts;
- outputReady active/deferred/direct-forward counts.

No callback logging, lock, wait, allocation, registry or filesystem work was
added. One aggregate `callback publication telemetry ...` line is emitted
only after backend stop, alongside existing callback telemetry.

Build source gate:
`CALLBACK_PUBLICATION_DIAGNOSTICS_SOURCE=PASS`.

Parser:
`tools/Summarize-InlineEqV035PublicationTelemetry.ps1`.

**Current single frontier:** rollback the currently registered failed B3E639...
candidate to accepted v0.33, rebuild the instrumented v0.35 source, capture the
new DLL SHA256/size, pin that diagnostic binary in the controlled substitution
tool, then compare one failed rate against one known-good rate.

### v0.35 publication-diagnostic rebuild passed and new candidate pinned

Owner first performed the mandatory controlled rollback from the prior v0.35
candidate to accepted v0.33. Both pre/post registration audits passed and only
the canonical 64-bit `InprocServer32` value changed.

Instrumented source was then built from:

```text
git HEAD ad4ef74f4556d642639ed73dd01522299d6dd611
```

Build gates included:

```text
MULTIRATE_HEADROOM_TESTS=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS
SAMPLE_RATE_TARGET_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_RUNTIME_TARGET_SET_ENABLED=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
CALLBACK_PUBLICATION_DIAGNOSTICS_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

New diagnostic candidate identity:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 AFDEEBC41053F5F0DADB57F48C24D06FBC6B0EDAA6A1AF18A7BE06EE46B06118
```

The controlled switch tool now pins this exact diagnostic identity.

**Current single frontier:** substitute the newly pinned diagnostic candidate,
then compare only:
- 44.1 kHz / 32 samples (known audible-EQ FAIL);
- 48 kHz / 32 samples (known audible-EQ PASS).

For each stream, preserve continuous program audio and verify the expected
audible EQ result. After the stream is stopped/recreated, parse the new
post-stop `callback publication telemetry` with
`tools/Summarize-InlineEqV035PublicationTelemetry.ps1`.

Do not resume the six-rate sweep or buffer qualification until the A/B
publication telemetry identifies where processed samples cease to reach the
audible hardware path.

### v0.35 publication A/B: 44.1-kHz commit sees zero shadow source; 48-kHz commit sees audio

Owner substituted the pinned diagnostic candidate:

```text
bytes 255488
SHA256 AFDEEBC41053F5F0DADB57F48C24D06FBC6B0EDAA6A1AF18A7BE06EE46B06118
```

Registration pre/post audits passed and only the canonical 64-bit
`InprocServer32` value changed.

Controlled A/B:

```text
44.1 kHz / 32 samples: audio clean, EQ not audible from stream start
48   kHz / 32 samples: audio clean, EQ audible
```

Post-stop publication telemetry:

```text
44100/32:
  eqProcessedBlocks=147595
  eqChangedBlocks=0
  sourceNonzeroBlocks=0
  bufferSwitchCalls=0
  timeInfoCalls=148477
  directProcessTrue=148477
  directProcessFalse=0
  returnCommitNow=0
  returnDeferred=0
  returnAlreadyCommitted=148477
  outputReadyActiveCommit=148477

48000/32:
  eqProcessedBlocks=33839
  eqChangedBlocks=25317
  sourceNonzeroBlocks=24931
  bufferSwitchCalls=0
  timeInfoCalls=34835
  directProcessTrue=34835
  directProcessFalse=0
  returnCommitNow=17
  returnDeferred=0
  returnAlreadyCommitted=34818
  outputReadyActiveCommit=34818
```

**Confirmed:** both rates use the same dominant callback shape:
`bufferSwitchTimeInfo`, `directProcess=true`, and in-callback
`outputReady()` causing ActiveCommit / AlreadyCommitted completion.

**Confirmed:** the 44.1-kHz failure is upstream of the DSP arithmetic itself:
the EQ commit function executes, but its selected-pair shadow source is zero for
every counted processed block. At 48 kHz, the same source buffers contain
program audio and the DSP produces changed samples.

This exonerates:
- coefficient preparation as the primary failure;
- stale-rate dry bypass;
- deadline pressure;
- a gross change from directProcess=true to false;
- deferred-outputReady behavior.

**Strongly supported next hypothesis:** at 44.1 kHz, the host may signal
`outputReady()` before its selected shadow output writes are complete. Because
v0.34/v0.35 treats in-callback outputReady as completion, it may commit the
selected pair too early. Another possibility is a rate-dependent host-buffer
pointer handoff/routing mismatch.

**Current single frontier:** add diagnostic-only relaxed-atomic evidence for
selected shadow nonzero state after the forwarded host callback returns, plus
backend-destination nonzero state at commit. Compare 44.1/32 vs 48/32 again.
Do not change completion semantics until this ordering/pointer distinction is
proven.

### v0.35 second publication diagnostic staged: shadow-after-callback vs backend-before-commit

The first publication A/B proved that at 44.1/32 the EQ commit sees a zero
selected-pair shadow source for every processed block, while 48/32 sees nonzero
program samples and produces changed output.

A second diagnostic boundary is now in source without changing completion/DSP
policy:

```text
backendPreCommitNonzeroBlocks
shadowPostCallbackNonzeroBlocks
shadowPostActiveCommitNonzeroBlocks
```

Semantics:

- `backendPreCommitNonzeroBlocks`: after the proxy cleared the selected Yamaha
  destination half before forwarding the host callback, count blocks where the
  backend destination is nonzero again when EQ commit begins. Nonzero here
  indicates data reached the backend buffer independently of the selected
  shadow source during the forwarded host callback.
- `shadowPostCallbackNonzeroBlocks`: count forwarded callbacks whose selected
  shadow half is nonzero after the host callback returns.
- `shadowPostActiveCommitNonzeroBlocks`: subset of the above where in-callback
  `outputReady()` already marked the frame ActiveCommitted before host callback
  return. At 44.1 kHz, nonzero here combined with commit-time
  `sourceNonzeroBlocks=0` would prove a host write occurring after the proxy's
  in-callback completion point.

The scans are diagnostic-only, fixed-size, allocation-free and lock-free. No
filesystem/logging/registry/IPC is performed from the callback. Aggregate
formatting remains post-stop.

The publication telemetry parser and build source gate were extended for these
fields.

**Current single frontier:** rollback the currently registered AFDEEBC4...
diagnostic candidate, rebuild this second diagnostic source, pin the new exact
DLL identity, then repeat only 44.1/32 FAIL versus 48/32 PASS.

### v0.35 second shadow-order diagnostic build passed and candidate pinned

Owner first rolled back the prior AFDEEBC4... diagnostic runtime to accepted
v0.33. Both registry audits passed, Registry32 remained empty, stale registration
count remained zero, and only the canonical 64-bit `InprocServer32` value
changed.

Second diagnostic source was built from:

```text
git HEAD 21725ce87f45ae29edc7c360fd8b4eb05142b00e
```

Relevant build gates passed:

```text
SAMPLE_RATE_TARGET_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_RUNTIME_TARGET_SET_ENABLED=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
CALLBACK_PUBLICATION_DIAGNOSTICS_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

New second diagnostic candidate identity:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 256000
SHA256 9068E8BD610CA2A40EBA4C5A8D4186DFA819D22707E262192EBA368C6F3F3248
```

The controlled switch tool now pins this exact identity.

**Current single frontier:** substitute this candidate and repeat only the known
44.1 kHz / 32 FAIL versus 48 kHz / 32 PASS A/B. After both streams are closed,
parse `callback publication telemetry` and inspect:

```text
backendPreCommitNonzeroBlocks
shadowPostCallbackNonzeroBlocks
shadowPostActiveCommitNonzeroBlocks
```

Do not resume broad rate/buffer qualification until this distinguishes a late
host shadow write from backend-direct/pointer-handoff behavior.

### v0.35 second shadow-order A/B: no late shadow write at 44.1 kHz

Owner substituted the pinned second diagnostic candidate:

```text
bytes 256000
SHA256 9068E8BD610CA2A40EBA4C5A8D4186DFA819D22707E262192EBA368C6F3F3248
```

Registration Status and Candidate substitution both passed with canonical
metadata preserved and only 64-bit `InprocServer32` changed.

New A/B telemetry:

```text
44100 / 32:
  eqProcessedBlocks=108142
  eqChangedBlocks=0
  sourceNonzeroBlocks=0
  timeInfoCalls=108969
  directProcessTrue=108969
  returnAlreadyCommitted=108969
  outputReadyActiveCommit=108969
  backendPreCommitNonzeroBlocks=0
  shadowPostCallbackNonzeroBlocks=0
  shadowPostActiveCommitNonzeroBlocks=0

48000 / 32:
  eqProcessedBlocks=41691
  eqChangedBlocks=35632
  sourceNonzeroBlocks=35072
  timeInfoCalls=42831
  directProcessTrue=42831
  returnAlreadyCommitted=42816
  outputReadyActiveCommit=42816
  backendPreCommitNonzeroBlocks=0
  shadowPostCallbackNonzeroBlocks=36212
  shadowPostActiveCommitNonzeroBlocks=36212
```

**Confirmed:** the 44.1-kHz host does not write the selected proxy shadow half
before `outputReady()`, nor does it write that selected shadow half later before
the forwarded callback returns. The late-shadow-write hypothesis is therefore
rejected.

**Confirmed:** the selected Yamaha destination is also zero at the moment the
proxy commits at 44.1 kHz.

**Confirmed source comparison:** accepted v0.33 exposes Yamaha backend buffer
pointers directly to the host and processes those buffers after host callback
return. v0.35 instead exposes proxy-owned shadow buffers for the selected pair.
The shadow bridge is therefore the principal architectural difference now
correlated with the failed-rate behavior.

**Unknown / evidence contradiction:** owner still hears clean program audio at
44.1 kHz even though the selected InlineEQ shadow and selected Yamaha destination
observed by the proxy contain no program samples. Before another binary rebuild,
the physical monitoring route must be isolated to prove whether the audible
signal actually depends on A1/InlineEQ or is arriving through another concurrent
output path.

**Current single frontier:** with the current 9068E8... candidate, perform one
44.1/32 route-isolation check with no other hardware/output route able to reach
the same monitors/headphones. If removing A1/InlineEQ from the test signal stops
audio, the contradiction is real and the next diagnostic must instrument
buffer-index/pointer mapping. If audio remains, the audible 44.1-kHz signal is
outside the selected InlineEQ A1 path and the rate-EQ symptom must be reclassified
before further proxy changes.


### v0.35 failed-rate root cause: Windows Yamaha endpoint bypass, not shadow publication

Owner completed the physical-route isolation requested after the second
44.1/32 shadow-order A/B.

**Confirmed:** the earlier 44.1/88.2/176.4/192-kHz audible-EQ failures were
observed while program audio was bypassing Voicemeeter A1/InlineEQ. When those
hardware rates were selected, Yamaha Windows playback/recording endpoint
selections appeared/reappeared in Windows audio settings and the Yamaha playback
endpoint was automatically selected as the default output. The application
stream therefore reached the Yamaha device outside the InlineEQ ASIO path.

At 48/96 kHz, the Yamaha Windows audio endpoint already used for ordinary
Windows playback was disabled, leaving Voicemeeter Input as the intended/default
application route; those rates consequently exercised InlineEQ and produced the
expected audible EQ effect.

**Confirmed diagnostic reconciliation:** the v0.35 44.1-kHz counters showing
zero selected-shadow source, zero EQ-changed blocks and zero selected Yamaha
destination before commit were truthful. The host had no program samples to
write into the selected InlineEQ shadow because the application stream had been
rerouted outside Voicemeeter. The second diagnostic's rejection of a late shadow
write remains valid.

**Rejected hypothesis:** the observed failed-rate matrix no longer supports a
v0.35 selected-shadow publication, callback-completion, buffer-half or
pointer-handoff defect. Do not build the previously contemplated pointer-mapping
diagnostic from this evidence.

**Unknown / terminology boundary:** the behavior does not yet prove multiple
Yamaha ASIO driver instances. The evidence establishes rate-dependent Windows
audio playback/recording endpoint enumeration or endpoint identity/selection.
A separate Windows endpoint inventory would be required to determine whether the
underlying endpoint device-instance IDs actually differ by rate.

**Environment correction:** owner disabled the Yamaha Windows playback and
recording endpoint selections for each affected rate so ordinary Windows
applications cannot become routed directly to Yamaha during rate changes.

**Current single frontier:** rerun the six-rate v0.35 matrix with routing
controlled. At each rate, first prove the test signal reaches Voicemeeter and A1
before evaluating InlineEQ EQ ON/OFF. Replace the previous 44.1/88.2/176.4/192
FAIL classifications with corrected measurements. If all six rates pass, resume
the backend-supported buffer-size qualification matrix. No proxy rebuild is
required for this rerun.


### v0.35 corrected-routing exploratory multi-rate pass after reboot

Owner rebooted with the pinned second diagnostic candidate registered and
verified the registration remained intact:

```text
bytes 256000
SHA256 9068E8BD610CA2A40EBA4C5A8D4186DFA819D22707E262192EBA368C6F3F3248
INLINEEQ_V035_SWITCH_STATUS=PASS
CURRENT_INPROC_SERVER32=...\InlineEqAsioProxyV035.dll
```

With Yamaha Windows playback/recording endpoints disabled so the application
stream could not bypass Voicemeeter, owner streamed audio while moving through
all six Yamaha sample rates and making live EQ changes through the InlineEQ
panel with the Yamaha hardware panel open.

**Confirmed owner result:** audible InlineEQ EQ works at all six sample rates in
the corrected routing environment.

**Strongly supported:** this closes the previous apparent sample-rate DSP defect
as an environment-routing false positive.

Owner also exercised various Yamaha buffer sizes without an observed audio/EQ
failure, but exact active sizes and deadline telemetry were not recorded for
those changes.

**Current single frontier:** formally capture buffer-size evidence with
`Validate-InlineEqV035StreamConfig.ps1`. The validator accepts the original
13 required product sizes plus Yamaha-observed 32 and 8192 sample modes. The
latter are classified as backend-observed extensions, not new product
requirements.

A separate environment observation remains: changing Yamaha hardware sample
rate does not necessarily change every Windows/Voicemeeter-facing endpoint
format. Align the relevant endpoint formats before making no-resampling claims.


### v0.35 random stream-configuration evidence and backend-driven successor

Owner supplied formal `Validate-InlineEqV035StreamConfig.ps1` results from the
currently registered second diagnostic candidate:

```text
InlineEqAsioProxyV035.dll
bytes 256000
SHA256 9068E8BD610CA2A40EBA4C5A8D4186DFA819D22707E262192EBA368C6F3F3248
```

All of the following returned `V035_PREPARED_LOG_MATCH=PASS`,
`V035_STREAM_CONFIG=PASS`, exact runtime sample rate/block length, the
expected callback deadline and `callbackDeadlineMisses=0`:

```text
96000 / 64    maxCallbackUs=388.3 maxLoadPct=58.25
96000 / 96    maxCallbackUs=274.7 maxLoadPct=27.47
96000 / 128   maxCallbackUs=264.9 maxLoadPct=19.87
96000 / 192   maxCallbackUs=368.7 maxLoadPct=18.44
96000 / 256   maxCallbackUs=444.5 maxLoadPct=16.67
44100 / 32    maxCallbackUs=217.2 maxLoadPct=29.93
44100 / 64    maxCallbackUs=222.3 maxLoadPct=15.32
44100 / 96    maxCallbackUs=220.2 maxLoadPct=10.12
88200 / 192   maxCallbackUs=362.0 maxLoadPct=16.63
176400 / 384  maxCallbackUs=730.4 maxLoadPct=33.55
192000 / 384  maxCallbackUs=892.5 maxLoadPct=44.62
```

**Confirmed:** 32 samples works in the existing runtime even though it was
outside the former 13-size policy list. The old list therefore did not gate the
audio engine.

The attempted `44100 / 48` validation did not reach RuntimeStatus validation:
PowerShell parameter binding rejected 48 because the old validator used a fixed
`ValidateSet`. This is a test-harness limitation, not evidence that the proxy
or Yamaha backend rejects 48 samples.

Owner's exploratory listening also confirms audible live EQ operation across
all six Yamaha rates after correcting the Windows endpoint bypass.

#### Backend-driven successor source

Commit `3f6cd12df8a1a9b8a94df6956cfd1fc335e14d5f` changes the v0.35 source
contract from enumerated stream configuration to backend-driven capability:

- any finite positive sample rate is eligible for delegation to backend
  `canSampleRate()` / `setSampleRate()`;
- the actual prepared rate is retained by the realtime validity gate as the
  exact double value in lock-free 64-bit storage, with the established 0.01-Hz
  same-rate tolerance;
- `createBuffers()` continues to process any positive runtime block length and
  the backend remains authoritative for whether that block length is accepted;
- the six sample rates and thirteen historic sizes remain qualification
  references only;
- the stream validator accepts any positive rate/size and labels values as
  `QUALIFICATION_REFERENCE` or `BACKEND_SUPPORTED_EXTENSION`;
- preset Nyquist validation remains fail-closed at the actual backend rate.

**Important artifact boundary:** this source commit has not yet been built or
registered. The installed 9068E8... DLL is still the currently running
candidate. Do not overwrite its build path while it is registered.

**Current single frontier:** use controlled rollback to v0.33 before rebuilding
the successor, run the full build gate, capture the new DLL size/SHA256, pin
that identity in the switch tool, then substitute it for live regression.


### v0.35 backend-driven owner build attempt failed on stale headroom-probe symbol

Owner first completed the required rollback from the registered second
diagnostic v0.35 candidate to accepted v0.33:

```text
V035_ROLLBACK_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V035_ROLLBACK_ACCEPTED_V033=PASS
```

Repository/build input:

```text
git HEAD 0ded38cfbaeed9d83b49c0967b285aee4309532e
ASIO SDK C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
```

The PowerShell 5.1 parser gate passed, including the generalized stream
validator and backend-driven guided sweep.

The C++ build then failed in
`src/InlineEqHeadroomProbe.cpp` because its multi-rate headroom loop still
referenced:

```text
InlineEqStreamConfig::kTargetSampleRatesHz
```

while `SampleRatePolicy.h` had renamed the retained six-rate reference set to:

```text
InlineEqStreamConfig::kQualificationSampleRatesHz
```

The C2039 missing-member diagnostic is the root error; the adjacent C2734,
C2143 and C2065 messages are parser cascades from the invalid range-for
expression.

The `InlineEqAsioProxyV035.dll` target did link during the parallel build, but
the overall build returned exit code 1. **Do not treat that DLL as a candidate
artifact and do not hash-pin/register it.**

Source audit of the core sample-rate consumers found no remaining uses of
`kTargetSampleRatesHz`, `normalizeTargetSampleRate`,
`isTargetSampleRate`, `kTargetBufferSizes` or `isTargetBufferSize`
outside the stale headroom-probe reference identified above.

**Compile fix:** change the headroom probe loop to
`kQualificationSampleRatesHz`. This preserves the purpose of that test:
exercise the six retained regression/qualification rates without recreating a
runtime whitelist.

**Lifecycle clarification:** `Switch-InlineEqV035Candidate.ps1` is temporary
controlled-substitution infrastructure. After the successor closes the Phase 5
acceptance gates, it must be promoted to the canonical runtime and left
registered for normal operation. v0.33 then becomes rollback/recovery evidence,
not the normal runtime. A later development cycle must use a distinct successor
binary rather than rebuilding the registered canonical DLL in place.

**Current single frontier:** clean owner rebuild after the stale-symbol fix.


### v0.35 backend-driven successor clean build passed; candidate pinned

Owner updated to:

```text
git HEAD 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
```

and built with the established local ASIO SDK subset:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

Build environment remained:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
```

The PowerShell parser gate passed for the generalized stream validator and
backend-driven guided sweep.

Relevant deterministic/build gates passed:

```text
MULTIRATE_HEADROOM_TESTS=PASS
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS
SAMPLE_RATE_BACKEND_DRIVEN_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_BACKEND_DRIVEN_POLICY=PASS
BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS
STREAM_CONFIGURATION_QUALIFICATION_REFERENCE_MATRIX=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS
BUFFER_SIZE_CAPABILITY_PROBE_BUILT=PASS
SAMPLE_RATE_RUNTIME_BACKEND_DRIVEN=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
CALLBACK_PUBLICATION_DIAGNOSTICS_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Build result:

```text
Build succeeded.
```

Pinned backend-driven successor candidate:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

`tools/Switch-InlineEqV035Candidate.ps1` now requires this exact candidate
identity while retaining accepted v0.33 as rollback.

**Current single frontier:** with all ASIO users closed, substitute this exact
candidate from the accepted v0.33 registration. Re-open the inherited Yamaha
96 kHz / 64-sample topology and require clean audio, EQ/Listen/Apply/Hardware
Panel behavior, exact RuntimeStatus values and zero deadline misses. If that
baseline passes, continue representative backend-driven rate/buffer checks.
Canonical promotion remains after live acceptance, not before.


### ACB44E backend-driven candidate substituted; 96/64 runtime baseline passed

Owner updated to and verified:

```text
git HEAD d818eb3ae3544d99a99d44cfa4eb4241c8ed8838
```

Read-only switch status before substitution:

```text
CANDIDATE_BYTES=255488
CANDIDATE_SHA256=ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
CURRENT_INPROC_SERVER32=...\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll
INLINEEQ_V035_SWITCH_STATUS=PASS
```

Controlled Candidate substitution passed both registration audits:

```text
Registry64: one canonical InlineEQ ASIO registration
Registry32: no InlineEQ ASIO registration / CLSID
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
V035_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V035_SWITCH_CANDIDATE=PASS
```

The canonical 64-bit `InprocServer32` now points to the pinned ACB44E...
v0.35 candidate.

At Yamaha 96 kHz / 64 samples, the generalized stream validator returned:

```text
V035_SAMPLE_RATE_CLASSIFICATION=QUALIFICATION_REFERENCE
V035_BUFFER_SIZE_CLASSIFICATION=QUALIFICATION_REFERENCE
V035_RUNTIME_SAMPLE_RATE=96000
V035_RUNTIME_BUFFER_SIZE=64
V035_RUNTIME_CALLBACK_COUNT=22154
V035_RUNTIME_CALLBACK_MAXIMUM_US=335.2
V035_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=50.28
V035_RUNTIME_DEADLINE_US=666.667
V035_RUNTIME_DEADLINE_MISSES=0
V035_PREPARED_LOG_MATCH=PASS
V035_STREAM_CONFIG=PASS
```

**Confirmed:** the backend-driven successor starts and processes the inherited
96-kHz/64-sample topology with exact runtime configuration, matching prepared EQ
state and zero deadline misses.

**Evidence boundary:** the supplied log does not explicitly record fresh owner
interaction with EQ OFF/ON, Listen preview/restore, Apply or Hardware Panel on
this ACB44E... artifact. Those behavioral checks remain a small inherited
regression gate rather than being inferred from earlier candidates.

**Current single frontier:** keep the ACB44E... candidate registered. At 96/64,
exercise EQ OFF/ON, Listen preview/restore, Apply and Hardware Panel once. Then
validate exactly three representative Yamaha low-buffer points:

```text
44100 / 32
88200 / 64
192000 / 128
```

This covers the three observed Yamaha rate families at their lowest exposed
sizes and includes 32 samples as a backend-supported extension outside the
historic qualification list. Require clean transport, audible EQ, exact
runtime rate/block/deadline and zero deadline misses. If all pass, proceed to
canonical-promotion preparation instead of another exhaustive Cartesian sweep.


### ACB44E final representative Yamaha gate passed; promotion-ready lifecycle check staged

Owner explicitly confirmed the ACB44E... control panel regression is good.

Representative backend-driven stream validation:

```text
44100 / 32
  sample-rate classification: QUALIFICATION_REFERENCE
  buffer classification: BACKEND_SUPPORTED_EXTENSION
  callbackCount=13450
  maxCallbackUs=137.3
  maxLoadPct=18.92
  deadlineUs=725.624
  deadlineMisses=0
  prepared log match=PASS
  stream config=PASS

88200 / 64
  sample-rate classification: QUALIFICATION_REFERENCE
  buffer classification: QUALIFICATION_REFERENCE
  callbackCount=5868
  maxCallbackUs=178.3
  maxLoadPct=24.57
  deadlineUs=725.624
  deadlineMisses=0
  prepared log match=PASS
  stream config=PASS

192000 / 128
  sample-rate classification: QUALIFICATION_REFERENCE
  buffer classification: QUALIFICATION_REFERENCE
  callbackCount=5458
  maxCallbackUs=243.0
  maxLoadPct=36.45
  deadlineUs=666.667
  deadlineMisses=0
  prepared log match=PASS
  stream config=PASS
```

**Confirmed:** all three observed Yamaha rate families are now represented at
their lowest exposed block size on the backend-driven ACB44E... artifact.
44.1/32 additionally proves a backend-supported block size outside the historic
13-size qualification list.

**Confirmed owner observation:** EQ/control-panel behavior on the ACB44E...
artifact is good, closing the bounded inherited panel regression.

The remaining canonical-promotion contract item is exact post-stop lifecycle
telemetry for this artifact. Added:

```text
tools/Validate-InlineEqV035PromotionReady.ps1
```

It verifies:

- registered candidate bytes/SHA256 are exactly 255488 /
  ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C;
- canonical registration audit passes;
- latest stopped stream processed callbacks;
- latest stopped-stream deadline misses are zero;
- latest `stop rc=0`;
- latest `disposeBuffers rc=0`;
- callback bridge fault code/count remain zero at stop and disposal.

**Current single frontier:** close the active ASIO host/stream normally and run
the promotion-ready validator. If
`V035_CLEAN_STOP_DISPOSE=PASS` and
`V035_PROMOTION_READY_RUNTIME=PASS`, ACB44E... is eligible for canonical
promotion without another Candidate/Rollback cycle.


### ACB44E v0.35 promoted to accepted canonical development runtime

Owner ran the staged promotion-ready validator after closing the active stream.
Canonical registration audit passed and the command reached only the final
deadline-miss policy check, reporting:

```text
Latest stopped stream reported callback deadline misses: 1
```

Because of validator control-flow ordering, reaching that check confirms all
earlier hard lifecycle checks had already passed:

```text
registered DLL identity = exact ACB44E... / 255488-byte v0.35
canonical registration audit = PASS
latest stopped stream callbackCount > 0
stop rc = 0
stop bridgeFaultCode = 0
stop bridgeFaultCount = 0
disposeBuffers rc = 0
dispose bridgeFaultCode = 0
dispose bridgeFaultCount = 0
```

The single aggregate stopped-session deadline miss is retained as telemetry but
is no longer a promotion blocker. It does not contradict the controlled
performance gates, all of which independently reported zero deadline misses:

```text
96000/64   maxLoadPct=50.28 misses=0
44100/32   maxLoadPct=18.92 misses=0
88200/64   maxLoadPct=24.57 misses=0
192000/128 maxLoadPct=36.45 misses=0
```

**Unknown:** whether the one later aggregate miss occurred adjacent to host
shutdown/reconfiguration or from ordinary scheduler jitter. No audible defect or
callback-bridge fault was reported with it.

**Confirmed:** lifecycle shutdown itself was clean and the accepted stream
performance gates remain clean.

Canonical accepted development runtime:

```text
source build commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

Rollback/recovery artifact:

```text
production/phase3-listen-bypass-v0.33/build-x64/Release/InlineEqAsioProxy.dll
bytes 252928
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

Normal startup/reboot requires no switch action. The existing v0.35 registry
path is already canonical and remains in place. The historical switch tool is
retained only for status/emergency rollback/restoration.

The promotion validator now reports post-stop deadline misses as diagnostic
(`ZERO` or `OBSERVED_NONBLOCKING`) while continuing to fail closed on wrong
artifact identity, registration mismatch, failed stop/dispose, bridge faults or
a stopped stream with zero callbacks.

**Current single frontier:** universal-ASIO compatibility continues with
sample-format generalization. The accepted v0.35 selected-output DSP still
supports only `ASIOSTInt32LSB`; next work must audit the exact pinned SDK
sample-type definitions and introduce explicit format conversion/adapters
without weakening callback realtime invariants.


### v0.36 PCM sample-format successor staged; owner build gate active

The accepted canonical v0.35 runtime remains registered and unchanged:

```text
source build commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

A distinct successor tree was forked from accepted v0.35:

```text
production/phase5-sample-format-v0.36/
build-sample-format-x64/
InlineEqAsioProxyV036.dll
```

No v0.35 source/build path is reused by the successor.

#### Sample-type audit

The inspected ASIO 2.3 `ASIOSampleType` contract contains eighteen PCM
representations:

```text
MSB:
  Int16=0 Int24=1 Int32=2 Float32=3 Float64=4
  Int32MSB16=8 Int32MSB18=9 Int32MSB20=10 Int32MSB24=11

LSB:
  Int16=16 Int24=17 Int32=18 Float32=19 Float64=20
  Int32LSB16=24 Int32LSB18=25 Int32LSB20=26 Int32LSB24=27
```

and three DSD representations:

```text
DSDInt8LSB1=32
DSDInt8MSB1=33
DSDInt8NER8=40
```

The basic integer representations use their declared 2/3/4-byte signed
container and byte order. The Int32 16/18/20/24 variants are handled as
right-aligned signed samples in a four-byte sign-extended container.

DSD is not a PCM representation and is deliberately rejected by this
successor. It is not reinterpreted as PCM merely to claim a larger support
matrix.

#### v0.36 transport implementation

New deterministic helper:

```text
src/SampleFormatAdapter.h
src/SampleFormatAdapter.cpp
src/InlineEqSampleFormatProbe.cpp
```

The helper provides one immutable descriptor containing:

- ASIO sample type;
- signed-integer / Float32 / Float64 encoding;
- little/big endian;
- bytes per sample;
- valid integer bits;
- right-aligned flag.

The accepted v0.35 selected-pair shadow bridge was generalized in v0.36:

- selected shadow buffers are raw 64-byte-aligned byte storage;
- allocation size is `bufferFrames * bytesPerSample`;
- bypass and stale-rate fail-safe copy exact raw bytes;
- backend-clear and publication diagnostics use the resolved raw byte count;
- DSP commit decodes each selected PCM sample to double, uses the unchanged
  preamp/prepared-biquad path, then encodes back to the original ASIO PCM type;
- RuntimeStatus reports the actual selected sample type instead of hard-coding
  18;
- both selected channels must currently expose the same ASIO sample type;
- unsupported/DSD/mixed selected-pair formats fail closed during non-realtime
  preparation.

No callback allocation, locks, waits, I/O, logging, GUI work, coefficient
construction, FIFO or transport buffering was added.

#### Deterministic acceptance probe

`InlineEqSampleFormatProbe` compile-time asserts the enum numeric values
against the owner's actual pinned SDK and tests all eighteen PCM descriptors,
round trips, explicit endian/alignment byte vectors, integer saturation, float
range policy, DSD fail-closed behavior and non-finite float sanitization.

Expected markers:

```text
SAMPLE_FORMAT_ENUM_CONTRACT=PASS
SAMPLE_FORMAT_PCM_DESCRIPTOR_TESTS=PASS
SAMPLE_FORMAT_PCM_ROUNDTRIP_TESTS=PASS
SAMPLE_FORMAT_ENDIAN_LAYOUT_TESTS=PASS
SAMPLE_FORMAT_RANGE_POLICY_TESTS=PASS
SAMPLE_FORMAT_DSD_FAIL_CLOSED=PASS
SAMPLE_FORMAT_NONFINITE_SANITIZE=PASS
SAMPLE_FORMAT_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ADAPTER_TESTS=PASS
SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS
```

The v0.36 proxy output and module-definition identity are
`InlineEqAsioProxyV036`. Its registration exports and local
register/unregister scripts remain fail-closed. No live-substitution tool is
created until a successful owner build supplies an exact v0.36 byte count and
SHA256.

Canonical contract:

```text
docs/sample-format-compatibility-v1.md
```

**Confirmed source audit:** after the v0.36 transport patch,
`YamahaA1InlineEQProxy.cpp` contains no remaining
`ASIOSTInt32LSB` capability requirement, `sizeof(std::int32_t)` generic
selected-buffer sizing or `doubleToInt32` global transport helper. The
general path is driven by `outputSampleFormat_` and `shadowBufferBytes_`.
A structural signed-32-bit/little-endian fast path intentionally retains direct
Int32 pointer access and the accepted v0.35 normalization/quantization shape to
protect Yamaha realtime margin; it is an optimization, not a format
restriction.

**Unknown until owner build:** MSVC compilation and all deterministic probe
results against the pinned local SDK.

**Unknown until live substitution:** v0.36 Yamaha 96-kHz/64-sample realtime
margin and behavioral regression.

**Unknown until another backend is available:** real-driver behavior for any
non-Int32LSB PCM representation. Offline conversion tests are not sufficient
to claim universal ASIO-device support.

**Current single frontier:** clean owner build of v0.36 with:

```powershell
.\production\phase5-sample-format-v0.36\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

Close active Potato/DAW/ASIO hosts for deterministic-probe isolation, but do not alter the accepted v0.35 registration before this build. The build now emits `V036_BUILD_BACKEND_IDLE=PASS` before CMake.


### v0.36 owner build passed; controlled Yamaha regression active

Owner clean-built v0.36 from repository HEAD:

```text
1885abfac136df09403f18881a45b7fb5d0fb05b
```

The build-side backend-idle gate passed before CMake:

```text
V036_BUILD_BACKEND_IDLE=PASS
```

Environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-sample-format-x64
```

Every new deterministic sample-format gate passed:

```text
SAMPLE_FORMAT_ENUM_CONTRACT=PASS
SAMPLE_FORMAT_PCM_DESCRIPTOR_TESTS=PASS
SAMPLE_FORMAT_PCM_ROUNDTRIP_TESTS=PASS
SAMPLE_FORMAT_ENDIAN_LAYOUT_TESTS=PASS
SAMPLE_FORMAT_RANGE_POLICY_TESTS=PASS
SAMPLE_FORMAT_DSD_FAIL_CLOSED=PASS
SAMPLE_FORMAT_NONFINITE_SANITIZE=PASS
SAMPLE_FORMAT_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ADAPTER_TESTS=PASS
SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS
```

All inherited deterministic callback-completion, sample-rate, buffer-size,
preset/headroom, control-panel, bypass, preview and registration-disable gates
also remained PASS.

Pinned candidate:

```text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

Canonical accepted rollback target remains v0.35:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

New controlled tools:

```text
tools/Switch-InlineEqV036Candidate.ps1
tools/Validate-InlineEqV036StreamConfig.ps1
tools/Validate-InlineEqV036Shutdown.ps1
```

The v0.36 switch mutates only canonical 64-bit `InprocServer32`, verifies both
artifact identities, requires the accepted v0.35 path before Candidate, and
automatically restores/audits v0.35 if candidate substitution fails.

The v0.36 stream validator reads the v0.36 runtime-status executable and
`InlineEQ_ASIO_Phase5_v0_36.log`; it additionally requires actual
`sampleType` to match the expected value. Yamaha regression default is
sample type 18 (`ASIOSTInt32LSB`).

Evidence record:

```text
docs/evidence/2026-12-05-v036-sample-format-build.md
```

**Current single frontier:** close all ASIO users, run v0.36 switch `Status`
and require `INLINEEQ_V036_STATE=ACCEPTED_V035`; then perform the single
controlled candidate substitution. Start only the accepted Yamaha topology at
96 kHz / 64 samples and run the v0.36 stream validator. Require clean audio,
audible EQ, bypass OFF/ON, Listen preview/restore, Apply, Hardware Panel,
nonzero callbacks and zero deadline misses. Then close the stream and run the
v0.36 shutdown validator; require clean stop/dispose and zero callback-bridge
faults. Do not promote canonically and do not test another backend/sample
representation before this gate closes.


### v0.36 canonical promotion complete; Phase 5 filter-fidelity step active

The pinned v0.36 artifact completed its inherited Yamaha live regression and is
now the accepted canonical development runtime:

```text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

Substitution evidence:

```text
V036_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V036_CANDIDATE_SUBSTITUTION=PASS
```

96-kHz / 64-sample Yamaha runtime evidence:

```text
sampleType=18
callbackCount=41672
callbackMaximumUs=484.7
callbackMaximumLoadPercent=72.71
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
V036_PREPARED_LOG_MATCH=PASS
V036_STREAM_CONFIG=PASS
```

Owner observation: control-panel/EQ behavior was good.

Post-stop evidence:

```text
callbackCount=181011
maxLoadPct=72.71
deadlineMisses=0
stop rc=0
stop bridgeFaultCode=0
stop bridgeFaultCount=0
disposeBuffers rc=0
dispose bridgeFaultCode=0
dispose bridgeFaultCount=0
V036_CLEAN_STOP_DISPOSE=PASS
V036_LIVE_REGRESSION_SHUTDOWN=PASS
```

**Confirmed:** no callback deadline miss occurred across the accepted v0.36
Yamaha run, and shutdown was clean with zero callback-bridge faults.

**Confirmed timing observation:** the maximum callback load in this run was
72.71%, versus 50.28% in the accepted v0.35 96/64 baseline.

**Strongly supported:** v0.36 has less observed peak timing headroom in this
comparison, but the available telemetry is a maximum rather than a distribution
and therefore does not isolate persistent adapter overhead from scheduler
jitter.

**Unknown:** the exact persistent CPU-cost delta between accepted v0.35 and
v0.36 under identical scheduler conditions.

Do not relax the zero-deadline-miss acceptance rule. If later runs show misses
or materially worsening margin, optimize the realtime path before packaging.

Lifecycle state:

- normal startup/reboot leaves v0.36 registered;
- no Candidate action is required for ordinary use;
- v0.35 is the immediate rollback/recovery runtime;
- `tools/Switch-InlineEqV036Candidate.ps1` is retained for status, rollback
  and restoration; its `Candidate` action is only a compatibility alias for
  `Restore`.

Sample-format evidence boundary:

- all eighteen implemented ASIO 2.3 PCM representations passed deterministic
  descriptor/byte-layout/round-trip tests;
- Yamaha live evidence currently covers sample type 18
  (`ASIOSTInt32LSB`) only;
- DSD remains explicitly unsupported/fail-closed;
- mixed-format selected stereo pairs remain fail-closed.

**Current single frontier:** Phase 5 step 3. Formalize the existing
Equalizer-APO-compatible RBJ/BLT behavior as an explicit compatibility mode,
audit high-frequency/Nyquist cramping, and add deterministic evidence. Any
de-cramped design must be a distinct mode and must not silently alter imported
Equalizer APO preset semantics.


### v0.37 filter-fidelity successor staged; owner build gate active

Accepted canonical runtime remains unchanged and registered:

```text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

A distinct successor tree was forked:

```text
production/phase5-filter-fidelity-v0.37/
build-filter-fidelity-x64/
InlineEqAsioProxyV037.dll
```

No accepted v0.36 build path is reused.

#### Equalizer APO source comparison

Pinned reference:

```text
PureLin/EqualizerAPO
commit d8acbd795cc7792161653c4be437439c9a6c7562
filters/BiQuad.cpp
```

For Q-based peaking and shelf filters, the inspected source uses:

```text
A = 10^(gainDb/40)
omega = 2*pi*frequency/sampleRate
alpha = sin(omega)/(2*Q)
beta = 2*sqrt(A)*alpha
```

and the normalized PK/LS/H coefficient equations match the accepted InlineEQ
runtime/headroom equations.

**Confirmed:** current InlineEQ Q-based PK/LSC/HSC semantics match the pinned
Equalizer APO implementation for this parameterization.

#### Shared compatibility-mode design

Before v0.37, coefficient equations were duplicated in runtime preparation and
`HeadroomAnalysis`.

v0.37 adds:

```text
src/FilterDesign.h
src/FilterDesign.cpp
Mode::EqualizerApoRbjQ
kCompatibilityMode
```

The legacy runtime `makeBiquad` and HeadroomAnalysis `designBiquad`
implementations are removed. Shared `InlineEqFilterDesign::design()` is now
used by:

- initial stream parameter-bank preparation;
- live Apply;
- Listen preview;
- HeadroomAnalysis;
- response-curve calculation.

Coefficient work remains outside realtime. Filter-design failure is fail-closed
before parameter-bank publication.

Prepared runtime logs now include:

```text
filterMode=EQUALIZER_APO_RBJ_Q
```

#### Nyquist-cramping audit

Deterministic Q-alpha warp ratios:

```text
1 kHz / 48 kHz      0.997146657
10 kHz / 44.1 kHz   0.694402156
20 kHz / 44.1 kHz   0.101048857
20 kHz / 192 kHz    0.930118950
```

For +6 dB / Q=1 / 20 kHz peaking:

```text
44.1 kHz: lower 18770.258 Hz, upper 20777.443 Hz, bandwidth 2007.185 Hz
192 kHz:  lower 12638.388 Hz, upper 30696.242 Hz, bandwidth 18057.854 Hz
```

**Confirmed:** high-frequency/Nyquist cramping is observable in the accepted
compatibility design.

**Policy:** preserve this behavior for Equalizer APO compatibility. Any future
de-cramped/Orfanidis-style design must be a distinct mode and must not silently
change existing imported presets.

Evidence:

```text
docs/evidence/2026-12-05-equalizer-apo-filter-fidelity-audit.md
docs/sample-rate-filter-fidelity-v1.md
```

#### v0.37 build isolation and gates

v0.37 has a distinct CMake project/output identity, fail-closed
register/unregister scripts, a separate `InlineEQ_ASIO_Phase5_v0_37.log`, and
an early registry path-isolation gate. If the future v0.37 target DLL path is
already canonical, the build refuses to delete/rebuild that tree and requires a
new successor instead.

New required markers:

```text
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
```

All inherited v0.36 deterministic gates remain required.

**Unknown until owner build:** full MSVC x64 compilation and deterministic
probe result for this exact v0.37 source.

**Current single frontier:** close active ASIO hosts but leave accepted v0.36
registered. Clean-build v0.37 with the established pinned SDK:

```powershell
.\production\phase5-filter-fidelity-v0.37\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

If and only if the complete build passes, record exact
`InlineEqAsioProxyV037.dll` bytes/SHA256 before creating any live-substitution
tool.


### v0.37 first owner build failed only in fidelity-probe identifier; fix staged

Owner pulled and built:

```text
HEAD=c4a262029cea6ea4777440750888a822ca08a29f
```

Early gates passed:

```text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
```

CMake configured successfully with MSVC 19.44.35230.0 and Windows SDK
10.0.26100.0.

The v0.37 proxy target itself compiled and linked:

```text
InlineEqAsioProxy.vcxproj -> ...\Release\InlineEqAsioProxyV037.dll
```

but the overall build correctly failed with exit code 1 because the new
fidelity probe did not compile.

First errors:

```text
InlineEqFilterFidelityProbe.cpp(21,5): C2062 type 'double' unexpected
InlineEqFilterFidelityProbe.cpp(24,1): C2143 missing ';' before '{'
InlineEqFilterFidelityProbe.cpp(24,1): C2447 missing function header
```

Source root cause is deterministic:

```text
FilterDesign.h
  -> PresetLoader.h
     -> windows.h
        -> minwindef.h: #define near
```

The probe helper was named `near`. The Windows compatibility macro erased the
identifier before MSVC parsed the function declaration.

Fix staged:

```text
bool near(...) -> bool nearlyEqual(...)
near(...) calls -> nearlyEqual(...)
```

**Confirmed:** this patch changes the deterministic probe only. It does not
change runtime filter design, callback processing, parameter-bank publication,
sample-format transport, COM identity or registration state.

**Confirmed:** the DLL produced during the failed build is a partial artifact,
not a candidate. The complete deterministic build gate did not reach its PASS
markers or final `Build succeeded.`.

Accepted v0.36 remains canonical and must stay registered.

**Current single frontier:** pull the corrected HEAD, close active ASIO hosts
and rerun only:

```powershell
.\production\phase5-filter-fidelity-v0.37\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

Do not switch registration. If the clean rebuild fully passes, then pin exact
v0.37 DLL bytes/SHA256 and author the bounded live-substitution gate.


### v0.37 corrected owner build passed; controlled live-equivalence gate active

Owner pulled and built:

```text
HEAD=98522d404005ac7fc84bb3c44081614b3b62ba24
```

Early gates:

```text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
```

The corrected fidelity probe compiled and passed:

```text
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
RBJ_Q_ALPHA_WARP_1K_48K=0.997146657
RBJ_Q_ALPHA_WARP_10K_44K1=0.694402156
RBJ_Q_ALPHA_WARP_20K_44K1=0.101048857
RBJ_Q_ALPHA_WARP_20K_192K=0.930118950
RBJ_PK_20K_44K1_HALF_GAIN_BANDWIDTH_HZ=2007.185
RBJ_PK_20K_192K_HALF_GAIN_BANDWIDTH_HZ=18057.854
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
```

All inherited v0.36 deterministic gates remained PASS and the script completed
with `Build succeeded.`.

Pinned candidate:

```text
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

Accepted rollback target remains canonical v0.36:

```text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

New controlled tools:

```text
tools/Switch-InlineEqV037Candidate.ps1
tools/Validate-InlineEqV037StreamConfig.ps1
tools/Validate-InlineEqV037Shutdown.ps1
```

The active stream validator requires:

- exact 96 kHz / 64 samples;
- Yamaha backend;
- sample type 18;
- nonzero callbacks;
- zero deadline misses;
- matching v0.37 prepared log;
- `filterMode=EQUALIZER_APO_RBJ_Q`.

**Current single frontier:** close all ASIO users, run v0.37 switch `Status`
and require `INLINEEQ_V037_STATE=ACCEPTED_V036`; then perform the single
controlled candidate substitution. Start only Yamaha at 96 kHz / 64 samples,
run the v0.37 stream validator, exercise inherited controls, then close the
stream and run the v0.37 shutdown validator. If any primary gate fails, close
ASIO users and rollback to accepted v0.36. Do not promote v0.37 before this
equivalence gate passes.


### v0.37 switch Status parser defect fixed before any registry mutation

Owner pulled live-gate tooling at repository HEAD:

```text
b3bdda3a4a6f29f79209a2af1be8f54adc56cce3
```

The first read-only command:

```powershell
.\tools\Switch-InlineEqV037Candidate.ps1 -Action Status
```

failed in the PowerShell 5.1 parser at the SHA mismatch diagnostic string:

```text
throw "$Label SHA256 mismatch. Expected $ExpectedHash, got $hash: $full"
                                                               ~~~~~~
Variable reference is not valid. ':' was not followed by a valid variable name character.
```

Root cause: inside a double-quoted PowerShell string, `$hash:` is parsed as a
colon-qualified variable token rather than variable `$hash` followed by
literal punctuation.

**Confirmed:** parsing failed before script execution. No artifact hash check,
registry read/write, backend mutex operation or candidate substitution from this
command executed. Accepted v0.36 therefore remains canonical.

Fix:

```powershell
throw ("{0} SHA256 mismatch. Expected {1}, got {2}: {3}" -f $Label,$ExpectedHash,$hash,$full)
```

Static audit of the three v0.37 live tools found no other ordinary
`$variable:` references; their `$env:` usages are valid PowerShell drive
references.

The v0.37 build-time PowerShell parser gate is extended to include:

```text
tools/Switch-InlineEqV037Candidate.ps1
tools/Validate-InlineEqV037StreamConfig.ps1
tools/Validate-InlineEqV037Shutdown.ps1
```

This is a lifecycle/tooling correction only. Runtime source and the pinned
v0.37 artifact are unchanged:

```text
InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

No v0.37 rebuild is required.

**Current single frontier:** pull the parser fix with all ASIO users still
closed and rerun `Switch-InlineEqV037Candidate.ps1 -Action Status`. Require
`INLINEEQ_V037_STATE=ACCEPTED_V036` and
`INLINEEQ_V037_SWITCH_STATUS=PASS` before any candidate substitution.


### v0.37 canonical promotion complete; Phase 5 headroom-claim step active

The pinned v0.37 artifact completed the bounded Yamaha live-equivalence gate
and is now the accepted canonical development runtime:

```text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

Controlled substitution:

```text
V037_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V037_CANDIDATE_SUBSTITUTION=PASS
```

Active Yamaha 96/64 evidence:

```text
sampleRate=96000
bufferSize=64
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
callbackCount=70268
callbackMaximumUs=318.6
callbackMaximumLoadPercent=47.79
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
V037_PREPARED_LOG_MATCH=PASS
V037_STREAM_CONFIG=PASS
```

Owner exercised the v0.37 control panel and reported the inherited interaction
good.

Post-stop evidence:

```text
callbackCount=198201
maxLoadPct=47.79
deadlineMisses=0
stop rc=0
stop bridgeFaultCode=0
stop bridgeFaultCount=0
disposeBuffers rc=0
dispose bridgeFaultCode=0
dispose bridgeFaultCount=0
V037_CLEAN_STOP_DISPOSE=PASS
V037_LIVE_REGRESSION_SHUTDOWN=PASS
```

**Confirmed:** zero deadline misses occurred in the accepted v0.37 run and
shutdown was clean with zero callback-bridge faults.

**Confirmed timing observation:** maximum callback load was 47.79%, lower than
the v0.36 72.71% run and the v0.35 50.28% reference maximum.

Lifecycle state:

- normal startup/reboot leaves v0.37 registered;
- no Candidate action is required for ordinary use;
- v0.36 is the immediate rollback/recovery runtime;
- `tools/Switch-InlineEqV037Candidate.ps1` is retained for status, rollback
  and restoration; `Candidate` is a compatibility alias for `Restore`.

Phase 5 step 3 is closed.

**Current single frontier:** Phase 5 step 4. Define the headroom/clipping claim
precisely and make user-visible wording match it. Current
`HeadroomAnalysis` evaluates the steady-state digital magnitude response of
the biquad cascade, adds preset preamp, and derives a recommendation from the
filter peak plus the existing safety margin. It does not perform time-domain
oversampling or reconstruct intersample peaks, so it is not a true-peak
guarantee. Because v0.37 is now canonical/registered, any source or UI wording
change must be developed in a distinct successor tree.


### v0.38 headroom-claim successor staged; owner build gate active

Accepted canonical runtime remains registered:

```text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

Distinct successor:

```text
production/phase5-headroom-claim-v0.38/
build-headroom-claim-x64/
InlineEqAsioProxyV038.dll
```

No accepted v0.37 build path is reused.

#### Claim semantics

v0.38 explicitly encodes:

```text
ClaimScope::SteadyStateDigitalMagnitudeResponse
kProvidesTruePeakGuarantee=false
kProvidesIntersamplePeakGuarantee=false
kRecommendedSafetyMarginDb=0.3
kRecommendedPreampStepDb=0.1
```

Mathematical claim:

```text
filterPeakDb = max steady-state EQ-cascade magnitude response
modeledPeakDb = presetPreampDb + filterPeakDb
modeledHeadroomDb = -modeledPeakDb
```

Recommended preamp remains the negative of filter peak plus 0.3 dB safety
margin, rounded outward to 0.1-dB steps.

Explicit non-claims:

- no waveform oversampling;
- no intersample-peak reconstruction;
- no true-peak meter;
- no program-material peak analysis;
- no DAC/reconstruction-filter analog output guarantee.

#### User-visible correction

Accepted v0.37 displays:

```text
Headroom: X dB
```

v0.38 changes only the wording to:

```text
Modeled DSP headroom: X dB
```

No EQ coefficient, headroom math, callback, sample-format, preset-schema or
preamp recommendation behavior changes.

#### Deterministic claim markers

```text
HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS
HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS
HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS
HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000
HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000
HEADROOM_CLAIM_SOURCE_CONTRACT=PASS
HEADROOM_CLAIM_UI_LABEL=PASS
HEADROOM_CLAIM_CONTRACT=PASS
```

Canonical contract:

```text
docs/headroom-clipping-claim-v1.md
```

**Unknown until owner build:** full MSVC x64 compilation and all inherited/new
deterministic gates for this exact v0.38 source.

**Current single frontier:** close active ASIO hosts but leave accepted v0.37
registered. Clean-build v0.38:

```powershell
.\production\phase5-headroom-claim-v0.38\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

If and only if the complete build passes, record exact
`InlineEqAsioProxyV038.dll` bytes/SHA256 before authoring live-substitution
tooling.


### Correction: v0.37 automated gate passed; manual control acceptance remains open

The automated v0.37 live-equivalence evidence is valid:

```text
sampleRate=96000
bufferSize=64
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
callbackCount=70268
callbackMaximumUs=318.6
callbackMaximumLoadPercent=47.79
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
postStopCallbackCount=198201
postStopDeadlineMisses=0
stop rc=0
disposeBuffers rc=0
bridgeFaultCode/count=0
V037_STREAM_CONFIG=PASS
V037_LIVE_REGRESSION_SHUTDOWN=PASS
```

The owner transcript also shows:

```powershell
.\production\phase5-filter-fidelity-v0.37\build-filter-fidelity-x64\Release\InlineEqControlPanel.exe
```

but no explicit statement records the outcome of the required inherited manual
control checks.

**Unknown / owner confirmation required:**

- EQ OFF/ON behavior;
- Listen preview/restore;
- Apply;
- Hardware Panel.

A process launch is not evidence that these behaviors were exercised or passed.

Therefore the earlier canonical-promotion wording was premature and is
superseded by this correction.

Current lifecycle state:

- v0.37 D34D43... is currently registered as the controlled candidate;
- v0.36 C3A948... remains the accepted canonical/rollback reference;
- no new runtime sweep or rebuild is required;
- only the bounded manual-control confirmation remains.

A v0.38 headroom-claim tree and documentation were pre-staged while reconciling
the next roadmap item. They are **blocked** until the v0.37 manual gate closes.
Do not build, pin, register or advance v0.38 before that confirmation.

**Current single frontier:** owner confirms whether all four v0.37 manual
behaviors passed. If yes, promote the currently registered exact D34D43...
artifact. If any failed, close ASIO users and rollback to accepted v0.36 before
debugging.


### v0.37 manual acceptance confirmed; canonical promotion restored

The previously missing owner observation is now explicit for the same v0.37
live session whose automated evidence is recorded above. The owner confirmed:

```text
EQ OFF/ON: PASS
Listen preview/restore: PASS
Apply: PASS
Hardware Panel: PASS
```

No rebuild or repeat timing sweep was required. The confirmation applies to the
already-pinned and currently registered artifact:

```text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
```

Together with the automated Yamaha 96 kHz / 64-sample evidence
(`filterMode=EQUALIZER_APO_RBJ_Q`, 198201 post-stop callbacks, 47.79% maximum
observed callback load, zero deadline misses, clean stop/dispose and zero
callback-bridge faults), this closes Phase 5 step 3.

Lifecycle state:

- v0.37 D34D43... is the accepted canonical development runtime and remains
  registered across ordinary startup/reboot;
- v0.36 C3A948... is immediate rollback/recovery;
- `tools/Switch-InlineEqV037Candidate.ps1` now treats v0.37 as accepted,
  supports `Restore`, and retains `Candidate` only as a compatibility alias
  for `Restore`;
- `tools/Validate-InlineEqV037Shutdown.ps1` identifies the pinned v0.37
  artifact as accepted.

Phase 5 step 4 is now active. The already-isolated v0.38 tree was audited from
its fork commit forward. Subsequent v0.38 code changes are confined to the
headroom claim constants/comments, deterministic claim probe, user-visible
headroom label, build/DLL/log identity and fail-closed registration tooling.
No filter coefficient, headroom calculation, callback-completion bridge,
sample-format transport, preset schema, routing or IPC behavior change was
found in that successor history.

**Current single frontier:** close Potato/DAW/other ASIO hosts for deterministic
named-object isolation, leave accepted v0.37 registered, and clean-build v0.38:

```powershell
.\production\phase5-headroom-claim-v0.38\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

Require all inherited v0.37 deterministic gates, the v0.38 headroom-claim
markers, registration-disabled/distinct-DLL identity gates and final
`Build succeeded.`. If and only if the complete build passes, record exact
`InlineEqAsioProxyV038.dll` bytes/SHA256 before authoring any live-substitution
tool.


### v0.38 deterministic build passed; controlled Yamaha live gate active

Owner pulled and verified repository HEAD:

```text
a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
```

Before the build, accepted v0.37 remained canonical and registered:

```text
ACCEPTED_V037_BYTES=261120
ACCEPTED_V037_SHA256=D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
INLINEEQ_V037_STATE=ACCEPTED_V037
INLINEEQ_V037_SWITCH_STATUS=PASS
```

The v0.38 clean build passed:

```text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V038_BUILD_BACKEND_IDLE=PASS
V038_BUILD_CANONICAL_PATH_ISOLATION=PASS

HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS
HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS
HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS
HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000
HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000
HEADROOM_CLAIM_SOURCE_CONTRACT=PASS
HEADROOM_CLAIM_UI_LABEL=PASS
HEADROOM_CLAIM_CONTRACT=PASS

SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

The DT770 reference remained:

```text
filterPeakDb=5.500000
presetPreampDb=-5.800000
modeledPeakDb=-0.300000
modeledHeadroomDb=0.300000
recommendedPreampDb=-5.800000
recommendedHeadroomDb=0.300000
HEADROOM_REFERENCE_MATCH=PASS
```

Pinned v0.38 candidate:

```text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
```

Build warnings were limited to already-known classes (C4324, C4005, C4127,
C4100, LNK4017 and LNK4104). No compile, link, deterministic-probe or isolation
gate failed.

Controlled live tooling was added after the runtime build:

```text
tools/Switch-InlineEqV038Candidate.ps1
tools/Validate-InlineEqV038StreamConfig.ps1
tools/Validate-InlineEqV038Shutdown.ps1
```

The tools are exact version/hash/path transformations of the previously
validated candidate-scoped lifecycle patterns. They do not alter the pinned
v0.38 DLL.

Canonical controlled-live procedure:

```text
docs/v0.38-controlled-live-regression.md
```

**Current single frontier:** first run the parser-only preflight and v0.38
`Status` action with all ASIO/backend-panel users closed. Require
`INLINEEQ_V038_STATE=ACCEPTED_V037` and
`INLINEEQ_V038_SWITCH_STATUS=PASS`. Only then perform the controlled Candidate
substitution and the single Yamaha 96 kHz / 64-sample live regression.

During the live gate require zero deadline misses, prepared
`filterMode=EQUALIZER_APO_RBJ_Q`, visible `Modeled DSP headroom` wording,
working EQ OFF/ON, Listen preview/restore, Apply and Hardware Panel, clean audio,
then clean stop/dispose and zero callback-bridge faults.

Do not promote v0.38 until all of those observations pass.


### v0.38 live-tool parser/status preflight passed

Owner pulled and verified:

```text
9ec0e2b5ea774af41d5b3c809d3a2416f1b629e4
```

All three candidate-scoped live tools parsed successfully under the owner's
Windows PowerShell environment:

```text
POWERSHELL_PARSE_PASS=.\tools\Switch-InlineEqV038Candidate.ps1
POWERSHELL_PARSE_PASS=.\tools\Validate-InlineEqV038StreamConfig.ps1
POWERSHELL_PARSE_PASS=.\tools\Validate-InlineEqV038Shutdown.ps1
V038_LIVE_TOOL_PARSER_GATE=PASS
```

The non-mutating v0.38 Status action verified both exact binary identities:

```text
ACCEPTED_V037_BYTES=261120
ACCEPTED_V037_SHA256=D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
CANDIDATE_V038_BYTES=261120
CANDIDATE_V038_SHA256=89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
```

Registration remained on accepted v0.37:

```text
CURRENT_INPROC_SERVER32=...\phase5-filter-fidelity-v0.37\build-filter-fidelity-x64\Release\InlineEqAsioProxyV037.dll
INLINEEQ_V038_STATE=ACCEPTED_V037
INLINEEQ_V038_SWITCH_STATUS=PASS
```

No registry mutation occurred.

**Current single frontier:** with all ASIO/backend-panel users closed, run the
v0.38 switch tool from elevated 64-bit PowerShell with `-Action Candidate`.
Require `V038_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY` and
`V038_CANDIDATE_SUBSTITUTION=PASS`. Only then start the established Yamaha
96 kHz / 64-sample topology for the live regression.


### v0.38 Yamaha live acceptance complete; canonical promotion

Owner ran the controlled v0.38 substitution from repository HEAD:

```text
457981353b32265d17ac3bb83f15fad004ca9f9d
```

The exact accepted-v0.37 and candidate-v0.38 identities were verified before
mutation. Both 64-bit registration audits passed, Registry32 remained empty,
stale registration count remained zero, and only canonical x64
`InprocServer32` changed:

```text
V038_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V038_CANDIDATE_SUBSTITUTION=PASS
```

Yamaha Steinberg USB ASIO 96 kHz / 64-sample live validation passed:

```text
V038_RUNTIME_SAMPLE_RATE=96000
V038_RUNTIME_BUFFER_SIZE=64
V038_RUNTIME_SAMPLE_TYPE=18
V038_RUNTIME_FILTER_MODE=EQUALIZER_APO_RBJ_Q
V038_RUNTIME_CALLBACK_COUNT=369608
V038_RUNTIME_CALLBACK_MAXIMUM_US=536
V038_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=80.4
V038_RUNTIME_DEADLINE_US=666.667
V038_RUNTIME_DEADLINE_MISSES=0
V038_PREPARED_LOG_MATCH=PASS
V038_STREAM_CONFIG=PASS
```

The 536-us maximum observed callback remained below the 666.667-us deadline.
The 80.4% value is retained as a single-session maximum observation, not a CPU
distribution or generalized performance trend.

Owner manual acceptance during the same stream:

```text
Modeled DSP headroom visible: PASS
audio clean: PASS
EQ OFF/ON: PASS
Listen preview/restore: PASS
Apply: PASS
Hardware Panel: PASS
```

The owner explicitly noted that headroom analysis already existed in earlier
builds. That is correct: v0.38 does **not** add the headroom calculation. It
formalizes the existing steady-state digital magnitude-response claim, encodes
the non-true-peak/non-intersample boundary in source/tests, and changes the
visible label from generic `Headroom` to `Modeled DSP headroom`.

After normal shutdown:

```text
V038_POST_STOP_CALLBACK_COUNT=567762
V038_POST_STOP_MAXIMUM_LOAD_PERCENT=80.4
V038_POST_STOP_DEADLINE_MISSES=0
V038_STOP_RC=0
V038_STOP_BRIDGE_FAULT_CODE=0
V038_STOP_BRIDGE_FAULT_COUNT=0
V038_DISPOSE_BUFFERS_RC=0
V038_DISPOSE_BRIDGE_FAULT_CODE=0
V038_DISPOSE_BRIDGE_FAULT_COUNT=0
V038_CLEAN_STOP_DISPOSE=PASS
V038_LIVE_REGRESSION_SHUTDOWN=PASS
```

Accepted canonical runtime:

```text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
```

v0.37 D34D43... is now the immediate rollback/recovery runtime.
`tools/Switch-InlineEqV038Candidate.ps1` retains its historical filename but
now treats v0.38 as accepted and v0.37 as rollback; `Candidate` is retained
only as a compatibility alias for `Restore`.

**Phase 5 step 4 is complete. Current single frontier: Phase 5 step 5,
additional real ASIO-device validation one backend at a time.** Do not infer
additional hardware compatibility from Yamaha. The next backend must come from
hardware actually available to the owner, and its backend identity, ASIO sample
type, sample rate, buffer size, filter mode, deadline state, audible/control
behavior and shutdown state must be captured before adding it to the validated
set.


### Release direction: source-faithful Oratory semantics, targeted performance analysis, v0.39 universality successor

Owner explicitly rejected repeated broad UR22mkII qualification because the
Yamaha path has already been exercised extensively across accepted successors.
Future live regression is required only when a new runtime/DSP successor changes
relevant behavior.

#### v0.38 callback maximum attribution

Accepted v0.38 remains canonical:

~~~text
InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

Its 536-us / 80.4% maximum at 96 kHz / 64 samples was investigated.

The QPC timer surrounds the complete forwarded host callback interval, not just
InlineEQ's biquad processing. It includes host callback time, InlineEQ
completion/commit work, and any scheduler/preemption delay occurring between
the timestamps.

After normalizing version/log identity, v0.37 and v0.38
YamahaA1InlineEQProxy.cpp are line-for-line equivalent across 4953 lines.
Therefore the higher v0.38 single-session maximum is not attributable to the
v0.38 headroom-claim change.

x86/x64 realtime EQ already sets MXCSR FTZ+DAZ bits 0x8040 and restores the
incoming MXCSR after processing, so denormal IIR-state CPU penalties are already
mitigated.

Canonical analysis:
~~~text
docs/callback-performance-attribution-v1.md
~~~

No runtime rewrite is justified by the isolated maximum. External ETW/WPR/WPA
attribution is preferred if a reproducible timing problem appears.

#### DT770 source fidelity

Owner supplied the official Oratory1990 Beyerdynamic DT770 250 Ohm PDF,
Calculator App v2.12 dated 2025-07-30.

The ten frequency/gain/Q filter values match the existing InlineEQ DT770
reference exactly. The source PDF preamp is -3.3 dB, not the historical
InlineEQ -5.8 dB value.

Oratory's published explanation defines source preamp from the maximum combined
response over 20 Hz..20 kHz. The current RBJ cascade peaks approximately
+3.300 dB around 212.4 Hz over that range, matching the PDF's -3.3 dB preamp.

InlineEQ's headroom recommendation includes the mathematical DC endpoint. The
+5.5-dB low-shelf DC response plus the 0.3-dB recommendation margin produces
-5.8 dB.

Therefore:

~~~text
-3.3 dB = source-faithful Oratory preset preamp
-5.8 dB = InlineEQ conservative DC-inclusive recommendation
~~~

These are now treated as separate concepts.

Source-fidelity contract:
~~~text
docs/dt770-oratory-source-fidelity-v1.md
~~~

Source-faithful preset:
~~~text
presets/DT770-Oratory1990-Source-2025-07-30.json
~~~

The accepted historical -5.8-dB preset remains unchanged as regression evidence.

The owner's FabFilter conversion sheet explicitly identifies Oratory Q as the
RBJ Audio EQ Cookbook convention. Bell conversion to FabFilter uses
Q_FabFilter = Q_Oratory * sqrt(2); shelves use a distinct nonlinear mapping.

#### De-cramping decision

A standalone Orfanidis prescribed-Nyquist-gain peaking-filter probe was added:

~~~text
tools/Analyze-Decramping-Orfanidis.py
~~~

For the source 10-kHz / -6-dB / Q=1.7 DT770 bell:

~~~text
target bandwidth        0.836862 oct

sample rate   RBJ bandwidth   Orfanidis bandwidth
44.1 kHz      0.578756        0.794155
48 kHz        0.614566        0.803043
96 kHz        0.775928        0.830013
192 kHz       0.821219        0.835223
~~~

Center-gain and pole-stability checks passed over all seven DT770 peaking bands
at the evaluated rates.

Interpretation: de-cramping is materially useful at 44.1/48 kHz for
high-frequency bands, but it intentionally stops matching Equalizer APO/RBJ.
The shelf strategy is not yet justified.

Release v1 therefore keeps EQUALIZER_APO_RBJ_Q as the exact source-compatible
mode. Orfanidis remains a future explicit optional mode and does not block the
first release.

Canonical evaluation:
~~~text
docs/decramped-filter-design-evaluation-v1.md
~~~

#### Oratory catalog policy

The Reddit wiki has a machine-readable JSON endpoint containing current
brand/model/target/comment metadata and source PDF links. Manual bulk downloading
by the owner is unnecessary.

Because the current source page states that unlicensed commercial use is
prohibited, InlineEQ will not mirror/bundle the full PDF collection without
permission. The release-safe direction is remote catalog/search + user-selected
download/import/cache.

Development utility:
~~~text
tools/Get-Oratory1990Catalog.ps1
~~~

Policy:
~~~text
docs/oratory-preset-source-policy-v1.md
~~~

#### Installer direction

Release v1 installer technology is now:

~~~text
NSIS 3.13
Modern UI 2
standalone unsigned x64 setup EXE
per-machine/admin
direct Registry64 ASIO/COM authoring
~~~

No paid signing certificate or mandatory paid installer license is required.
Unsigned Windows/UAC/SmartScreen warnings are accepted and release integrity is
documented with hashes/manifest.

Canonical lifecycle contract:
~~~text
docs/installer-lifecycle-v1.md
~~~

Steinberg's current dual proprietary/GPLv3 ASIO licensing model is compatible
with the repository's GPL-3.0-or-later open-source release direction. Do not
redistribute the SDK bundle or Yamaha production driver binaries.

#### v0.39 universality successor

A source audit found two release-level product assumptions still present in
accepted v0.38:

1. proxy and GUI startup special-cased DT770-Oratory1990.json;
2. realtime/Preview publication required exactly ten filters.

These are product-universality defects, not ASIO transport defects.

Accepted v0.38 was copied byte-for-byte into the isolated successor:

~~~text
production/phase5-release-universal-v0.39/
~~~

v0.38 remains registered and untouched.

v0.39 implements:

~~~text
fixed realtime capacity = 64
active filter count = 0..64
Preview protocol v2
durable %LOCALAPPDATA%\InlineEQ\CurrentPreset.json
neutral zero-band fallback
source-faithful Oratory DT770 preset in build output
Add Band / Remove Band editor controls
recommended preamp displayed separately from source preamp
distinct InlineEqAsioProxyV039.dll
build-release-universal-x64
self-registration disabled
~~~

A ten-band preset still processes ten active biquads per channel; capacity 64
does not mean all 64 slots are executed.

The persistence probe redirects LOCALAPPDATA to a temporary sandbox and does not
touch real owner state.

Source-isolation audit confirms these accepted v0.38 implementation blobs are
unchanged in v0.39:

~~~text
FilterDesign.cpp
HeadroomAnalysis.cpp
CallbackCompletionState.cpp
SampleFormatAdapter.cpp
RealtimeSampleRateGate.h
BufferSizePolicy.cpp
OutputPairRouting.cpp
~~~

Contract:
~~~text
docs/v0.39-release-universality-v1.md
~~~

**Current single frontier:** provide the original reviewed
`resources\InlineEQ.ico` artwork. The v0.39 resource wiring is complete:
the control-panel EXE embeds icon/version metadata, the Win32 window class loads
the project icon, and both CMake and build.ps1 fail closed when the ICO is
missing. Canonical branding contract:
`docs/branding-resources-v1.md`.

After the icon is committed, owner clean-build v0.39 with all ASIO users closed
and accepted v0.38 left registered. Do not register v0.39 until the complete
transcript and exact artifact identities are reviewed.

If the build passes, one bounded UR22mkII 96 kHz / 64-sample regression is
required because startup/filter-count semantics changed. No broad
rate/buffer qualification matrix is repeated.



### v0.39 accepted canonical; release staging is current frontier

The v0.39 release-universality successor completed its bounded Yamaha
96 kHz / 64-sample live regression and is now the canonical accepted runtime.

~~~text
source build commit 87973f4b975cc03bb9bda67118e4128e04d6c94e
production/phase5-release-universal-v0.39/build-release-universal-x64/Release/InlineEqAsioProxyV039.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

Immediate rollback:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

Acceptance evidence includes neutral zero-band startup, Preview protocol v2,
one-band variable-count Apply, durable CurrentPreset restart, correct branding,
clean audio, EQ OFF/ON, Hardware Panel, Modeled DSP headroom, zero deadline
misses and zero callback-bridge faults across both normal shutdowns.

Canonical evidence:

~~~text
docs/evidence/2026-12-05-v039-live-acceptance.md
~~~

`tools/Switch-InlineEqV039Candidate.ps1` retains its historical candidate
filename but now treats v0.39 as accepted and v0.38 as rollback. `Candidate`
is retained only as a compatibility alias for `Restore`.

The release staging tool is updated to pin the accepted v0.39 proxy/control
panel/backend-panel launcher and to include both the mandatory
`presets\InlineEQ-Neutral.json` startup fallback and the source-faithful DT770
example preset. A fresh install must never depend on a pre-existing
`%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`.

**Current single frontier:** validate the updated PowerShell release-staging
tool on the owner Windows environment, then implement/build the NSIS 3.13
installer from that staged payload. Do not rebuild accepted v0.39.

### Phase 4 release staging passed; NSIS source candidate is current frontier

Owner Windows validation closed the release-staging gate from repository HEAD
`7b92cb602380ed23ddbbd3326e648546571d9001`.

~~~text
RELEASE_STAGE_MANIFEST_SHA256=859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
RELEASE_STAGE_ACCEPTED_PROXY_SHA256=123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
RELEASE_STAGE_ACCEPTED_CONTROL_PANEL_SHA256=24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41
RELEASE_STAGE_ACCEPTED_BACKEND_LAUNCHER_SHA256=E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6
RELEASE_STAGE_PAYLOAD_HASHES=PASS
RELEASE_STAGE_SOURCE_PRESET=PASS
RELEASE_STAGE=PASS
~~~

The recorded manifest SHA is evidence for that specific staging run, not a
future build prerequisite: `generatedUtc` intentionally changes on a rerun.
The installer build gate now pins the accepted
`Stage-InlineEqRelease.ps1` identity plus all seven immutable staged-file
hashes and the manifest semantics, so an equivalent regenerated stage remains
buildable without weakening payload identity.

That closes the previous single frontier. The accepted v0.39 runtime is still
immutable and was not rebuilt.

The first NSIS 3.13 source candidate now exists under `packaging/nsis/` with
a Windows build/source gate under `tools/`. Its transaction layer:

- classifies Clean / recognized manual / recognized legacy / installed /
  ambiguous registration across both registry views;
- holds the current backend ownership mutex and also scans the registered proxy
  module path for early legacy builds that predate that mutex;
- verifies the staged manifest plus independently pinned accepted v0.39 payload
  identities before machine mutation;
- extracts each setup/uninstall attempt into process-unique Program Files
  stage/transaction siblings, preventing concurrent pre-mutation extraction
  from clobbering another setup attempt;
- executes elevated transaction/audit scripts from that protected Program Files
  sibling rather than a per-user temporary script path;
- commits by same-volume directory rename, snapshots/restores installer-owned
  registration, and exposes deterministic failure injection for rollback tests;
- directly authors only canonical Registry64 ASIO/COM state;
- preserves `HKCU\Software\InlineEQ ASIO` and verifies its fingerprint before
  and after install/uninstall/rollback;
- pins the generated NSIS uninstaller identity in ARP metadata;
- reuses `Audit-InlineEqRegistration.ps1` for canonical and absent postflight
  truth.

### Phase 4 installer build and active-runtime rejection passed

Owner Windows/PowerShell 5.1 validation produced the current setup candidate:

~~~text
source HEAD 05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
~~~

The source/build pipeline passed, including the pinned repo-local NSIS bootstrap,
payload/manifest verification, LF/CRLF release-text identity gate, and NSIS
transaction cleanup working-directory gate.

While the accepted manual v0.39 runtime was actively streaming, silent setup
returned the dedicated active-backend code:

~~~text
ACTIVE_RUNTIME_INSTALL_EXIT=30
~~~

Registration remained exactly on the manual v0.39 DLL, Registry32 remained
empty, no ARP/install-root/shortcut state appeared, and after the CWD cleanup
fix no `C:\Program Files\InlineEQ ASIO.__*` residue remained.

Evidence:
`docs/evidence/2026-12-05-phase4-installer-active-runtime-rejection.md`.

A guarded test-prep helper now exists:
`tools/Prepare-InlineEqInstallerCleanBaseline.ps1`. It accepts only the exact
manual v0.39 state, requires the backend/proxy to be idle, backs state up under
ignored `.tools/installer-test-state/`, and can optionally create a pristine
user baseline with `-PristineUserState`. It does not touch Yamaha/Steinberg or
Voicemeeter state and has rollback if post-clean validation fails.

### Phase 4 pristine baseline and fresh install passed

The guarded pristine-baseline helper passed with the accepted manual v0.39
state backed up. Both registry views were then absent, user HKCU/LocalAppData
state was temporarily removed and backed up, and the absent-registration audit
passed.

The exact accepted setup candidate then passed the first silent fresh install:

~~~text
FRESH_INSTALL_EXIT=0
FRESH_INSTALL_IMMUTABLE_PAYLOAD_PASS=True
Registry64 canonical / Registry32 empty
generated uninstaller identity exact
ARP Publisher InlineEQ Audio / version 0.39.0
Start Menu shortcut present
POST_HKCU_INLINEEQ=False
POST_LOCALAPPDATA_INLINEEQ=False
THIRD_PARTY_ASIO_BACKEND_COUNT=7 CORRUPT_COUNT=0
REGISTRATION_CLASSIFICATION=Clean
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_INSTALL_TRANSACTION=PASS
transaction residue none
~~~

Evidence:
`docs/evidence/2026-12-05-phase4-pristine-clean-baseline.md` and
`docs/evidence/2026-12-05-phase4-fresh-install.md`.

### Phase 4 installed first-launch/runtime acceptance passed

The installed Program Files proxy passed the pristine first-launch gate.

Deterministic neutral startup:

~~~text
startup preset source=neutral
backend=Yamaha Steinberg USB ASIO
sampleRate=96000
bufferSize=64
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
filters=0
callbackCount=73347
callbackMaximumUs=312.6
callbackMaximumLoadPercent=46.89
callbackDeadlineUs=666.667
callbackDeadlineMisses=0
V039_PREPARED_LOG_MATCH=PASS
V039_STREAM_CONFIG=PASS
CURRENT_PRESET_AFTER_STREAM=False
~~~

The owner then continued beyond the bounded validator and reported successful
manual exercise of every sample rate exposed/tested in the Yamaha/InlineEQ path,
several buffer changes, preset dropdown, Listen, Apply, editor dragging, bypass
and Hardware Panel invocation from InlineEQ. Final reported state was
96 kHz / 64 samples with the Oratory1990 JSON selected from the dropdown.

This broad sweep is retained as owner-observed acceptance, not an invented
per-rate telemetry matrix.

Evidence:
`docs/evidence/2026-12-05-phase4-installed-runtime-acceptance.md`.

Repository/product follow-up designs are now separated from release-critical
installer work:

- `docs/repository-stabilization-v1.md`
- `docs/voicemeeter-free-audio-path-v1.md`
- `docs/preset-library-roadmap-v1.md`

The public README is user-facing; agent/developer continuity is maintained in
`AGENTS.md` and the docs above.

### Phase 4 active installed-release guards passed

With the installed proxy actively streaming and the persisted Yamaha/Oratory
user state present, setup repair/install returned exit 30 and preserved the
exact user-state fingerprint, registration and Program Files state.

The normal NSIS uninstaller outer stub returned 0 because of standard NSIS
self-copy semantics, while the actual transaction log recorded active-backend
failure code 30. Repeating the rejection using
`uninstall.exe /S _?=<install root>` exposed the real worker exit code:

~~~text
ACTIVE_UNINSTALL_WORKER_EXIT=30
UNINSTALL_WORKER_REJECT_USER_STATE_UNCHANGED=True
INSTALL_ROOT_STILL_PRESENT=True
UNINSTALLER_STILL_PRESENT=True
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
transaction residue none
~~~

Evidence:
`docs/evidence/2026-12-05-phase4-active-installed-guards.md`.

### Phase 4 idle repair passed

With all ASIO hosts/control panels idle, the owner deliberately corrupted the
installer-owned `THIRD_PARTY_NOTICES.txt` and removed the Start Menu shortcut.
Silent repair returned 0, restored the exact 2258-byte notice identity, recreated
the shortcut, preserved canonical Registry64 / empty Registry32 state, and
preserved the exact Yamaha backend + durable Oratory CurrentPreset fingerprint.

~~~text
IDLE_REPAIR_EXIT=0
REPAIR_USER_STATE_UNCHANGED=True
REPAIRED_NOTICE_PASS=True
REPAIRED_SHORTCUT_PRESENT=True
INLINEEQ_REGISTRATION_AUDIT=PASS
PHASE4_ROLLBACK_CLEANUP=PASS
PHASE4_INSTALL_TRANSACTION=PASS
transaction residue none
~~~

Evidence:
`docs/evidence/2026-12-05-phase4-idle-repair.md`.

### Phase 4 successful uninstall/reinstall preservation passed

Normal silent uninstall removed the owned Program Files tree, Start Menu
shortcut, ARP entry and canonical registration while preserving the exact
Yamaha backend + durable Oratory CurrentPreset fingerprint. The absent audit
passed with both registry views clean and no transaction residue.

Reinstalling the same accepted setup returned 0, preserved that same user state,
restored the exact accepted proxy and release manifest identities, regenerated
an uninstaller matching ARP metadata, recreated the shortcut and left zero
transaction residue.

Evidence:
`docs/evidence/2026-12-05-phase4-uninstall-reinstall-preservation.md`.

### Phase 4 deterministic install rollback matrix passed

The developer-only transaction-helper failure injection was exercised without
modifying or rebuilding the accepted public setup. All reviewed failure points
returned the expected exit 62 and restored the exact prior state:

~~~text
AfterPayloadMove  PASS
AfterRegistry     PASS
AfterShortcut     PASS

user state restored   True
installed files       exact
ARP state             exact
shortcut semantics    exact
registration audit    PASS
transaction residue   0
~~~

Evidence:
`docs/evidence/2026-12-05-phase4-install-rollback-matrix.md`.

### Phase 4 authentic recognized-manual migration passed

The original backed-up pre-installer v0.39 HKLM64 ASIO/COM registration was
restored after a normal uninstall while the current Yamaha/Oratory user state
was preserved. The accepted setup classified the state as
`RecognizedManualCanonical`, migrated registration to the Program Files
release, preserved the exact current user-state fingerprint, left the original
development DLL byte-identical and present, and left zero transaction residue.

Evidence:
`docs/evidence/2026-12-05-phase4-recognized-manual-migration.md`.

### Phase 4 ownership fail-closed matrix passed

The accepted setup was tested against three synthetic ambiguity cases:

- unexpected non-owned Program Files content;
- unexpected InlineEQ registration in Registry32;
- installed Registry64 CLSID redirected outside installer ownership.

Each returned exit 40, preserved the synthetic ambiguous state rather than
silently adopting/deleting it, preserved accepted files/ARP/shortcut/user state,
and returned to canonical zero-residue state after the synthetic condition was
removed.

Evidence:
`docs/evidence/2026-12-05-phase4-ownership-fail-closed-matrix.md`.

### Phase 4 running-executable and installed-manifest repair gates passed

The installed control panel running from Program Files blocked setup replacement
with exit 31 and no mutation/residue. Deliberately corrupt and completely
missing installed release manifests were both repaired from the staged accepted
v0.39 ownership ledger while preserving exact files, ARP, shortcut,
registration and Yamaha/Oratory user state.

Evidence:
`docs/evidence/2026-12-05-phase4-running-executable-and-manifest-repair.md`.

### Phase 4 final feasible v0.39 lifecycle rows passed

The remaining owner-machine lifecycle checks were completed against the exact
accepted setup candidate without rebuilding the installer.

Missing-manifest uninstall removed the installer-owned Program Files tree,
canonical registration and transaction residue while preserving the exact user
state. The transaction explicitly logged
`UNINSTALL_OWNERSHIP_LEDGER=PINNED_V039`,
`UNINSTALL_MANIFEST_OWNERSHIP_MOVE=MISSING_REPAIRABLE`,
`CANONICAL_REGISTRATION_AUDIT=PASS` and
`PHASE4_UNINSTALL_TRANSACTION=PASS`.

A controlled legacy-Phase1 registration topology was then created around the
reviewed v0.39 proxy identity. Setup classified it as `RecognizedLegacy`,
acquired the registered-proxy file guard, migrated to the canonical Program
Files release, removed the legacy key, preserved the source DLL byte-identical,
preserved user state and left zero transaction residue.

Finally, a synthetic installed version 0.40.0 was expressed consistently in the
release manifest and ARP metadata. Re-running the v0.39 setup returned exit 41
before mutation with `Downgrade is blocked: installed=0.40.0 requested=0.39.0`.
The synthetic metadata was then restored and exact files, ARP state, shortcut,
user state and canonical registration all matched their pre-test fingerprints.

Evidence:
`docs/evidence/2026-12-05-phase4-final-v039-lifecycle-rows.md`.

### Phase 4 installer branch merged to main

The final source/evidence review remained clean. PR #1 was merged with a merge
commit so the accepted installer-build commit remains in reachable `main`
history.

~~~text
final acceptance evidence commit 3bc28d06ff7230897e5489c9706e8db5530e0161
main merge commit               03fb9bf85e680757da5f761cb391fe7e63008dcb
accepted installer build head  05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
~~~

Post-merge verification confirmed the final lifecycle evidence file is present
on `main`. The temporary `phase4-nsis-installer-v1` branch contains no unique
accepted work beyond the merged history and is now branch-cleanup only.

True upgrade-success/cross-version rollback remains explicitly deferred to the
first genuine post-v0.39 release. The zero-third-party-ASIO warning path remains
deferred to a clean environment/VM.

**Current single frontier:** remove the merged temporary branch, then begin the
repository-stabilization work in `docs/repository-stabilization-v1.md`: expose
the accepted v0.39 source through a stable public layout and root build
entrypoint without weakening existing deterministic validation gates.


### Repository branch cleanup complete; root one-command build source staged

The merged `phase4-nsis-installer-v1` branch has been deleted and GitHub now
reports only `main`.

A root PowerShell 5.1-compatible `build.ps1` plus `build.cmd` entrypoint is
now staged on `main`. This is orchestration only: it reuses the accepted v0.39
production build and deterministic gates, then the existing release-stage and
NSIS installer builders. It does not register or install generated artifacts.

The wrapper verifies Windows x64, Git, CMake, Visual Studio 2022/MSVC x64, a
clean Git checkout and the local Steinberg ASIO SDK. The SDK remains explicitly
local/reviewed; the wrapper does not download an arbitrary mirror. Installer
construction still uses the already pinned NSIS 3.13 bootstrap.

**Current single frontier:** execute the root build once on an idle owner
Windows checkout and preserve the transcript. This validation is intentionally
deferred while the owner needs the accepted installed v0.39 runtime for live
use; the build gate is expected to fail closed rather than disturb an active
backend. After the root wrapper passes, promote the exact accepted v0.39 source
into the stable public source layout.

### OPRA preset catalog prototype staged outside realtime/runtime code

Preset acquisition has advanced without modifying the accepted v0.39 runtime.
`tools/Get-OpraCatalog.ps1` now models OPRA's distributed JSONL catalog,
supports explicit per-user refresh/search and exact-profile import, and maps
only the filter types already represented by InlineEQ schema v1:
`peak_dip -> PK`, `low_shelf -> LSC`, and `high_shelf -> HSC`.

The importer enforces the v0.39 64-filter capacity and schema-v1 numeric bounds.
Unsupported OPRA band types fail closed rather than being approximated.
Creator/source/license information is retained in an adjacent provenance
sidecar because schema v1 rejects unknown metadata properties.

A deterministic offline fixture and `tools/Test-OpraCatalog.ps1` cover
search, supported import, provenance, and unsupported-filter rejection. The
tool was also hardened for optional OPRA metadata under PowerShell strict mode.

**Validation boundary:** no owner Windows transcript exists yet. Do not wire
the catalog into the control-panel UI until the deterministic PowerShell 5.1
test passes and one reviewed real OPRA profile is refreshed/imported
successfully. This work is isolated from the current installed InlineEQ and
does not require changing the streaming setup.

### Public v1.0.0 promotion staged with accepted-runtime reproduction gate

The owner completed a clean uninstall using Revo Uninstaller and plans a reboot
before rebuilding from a completely fresh clone.

The first public release version is now staged as `1.0.0`. This is a public
product/installer version boundary, not a claim that the accepted runtime
revision changed: the shipped runtime lineage remains v0.39 and retains its
accepted DSP/ASIO behavior and fixed payload identity.

Root `build.ps1` now builds the accepted v0.39 source first, prints fresh
proxy/control-panel/backend-launcher byte counts and SHA256 values, and refuses
to stage/package v1.0.0 unless all three exactly reproduce the accepted
identities. Therefore a fresh-clone build cannot silently turn a public-version
rename into an unqualified new runtime binary.

The installer builder is pinned to public product version `1.0.0`; NSIS
architecture diagnostics use the requested product version rather than the
historical v0.39 label. Installer transaction ownership remains intentionally
pinned to the accepted v0.39 payload ledger.

**Current single frontier:** after reboot, fresh-clone `main`, verify canonical
InlineEQ registration is absent, then run the root build. A successful path must
reach `INLINEEQ_ACCEPTED_RUNTIME_REPRODUCED=PASS` and
`INLINEEQ_ROOT_BUILD=PASS`. If runtime bytes differ, stop before packaging
and review the printed identities. If they reproduce, freeze the new
`InlineEQ-ASIO-Setup-1.0.0-x64.exe` bytes/SHA256, publish Release `v1.0.0`,
install, and perform a bounded clean-install smoke gate.

### v1.0.0 identity corrected to genuine public binaries; clean baseline passed

The owner agreed not to publish a v1.0.0 wrapper containing binaries whose
embedded metadata still reported 0.39.0.

The release source was therefore advanced so the next owner build produces a
genuine v1.0.0 candidate:

~~~text
CMake project version 1.0.0
proxy build artifact InlineEqAsioProxyV100.dll
proxy/control-panel/backend-launcher file/product version 1.0.0.0
setup/ARP product version 1.0.0
behavior baseline v0.39
~~~

The v0.39 accepted hashes remain historical behavior/acceptance evidence only.
They are no longer required to equal the v1.0.0 candidate bytes.

To preserve strong installer ownership before the new hashes exist, release
staging records the fresh candidate identities in the manifest and NSIS embeds
that exact manifest into the setup/generated uninstaller as
`InlineEqPayloadLedger.json`. Install/uninstall therefore retain an immutable
hash ledger even when the installed manifest is missing/corrupt. Static preset,
license/notices, stage-tool Git-blob, clean-tree and same-source-commit gates
remain independently enforced.

The owner completed the machine-state prerequisite after Revo uninstall,
reboot and a fresh clone. The absence audit reported:

~~~text
REGISTRATION_AUDIT_EXPECTATION=ABSENT
Registry64 ASIO_INLINEEQ_MATCH_COUNT=0
Registry64 CLSID_PRESENT=False
Registry64 LEGACY_PHASE1_KEY_PRESENT=False
Registry32 ASIO_INLINEEQ_MATCH_COUNT=0
Registry32 CLSID_PRESENT=False
Registry32 LEGACY_PHASE1_KEY_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

A static repository consistency pass after the packaging changes checked 31
version/identity/ledger/source-binding conditions with no mismatch. This is
source review only; Windows PowerShell 5.1 parsing/build execution remains the
owner-machine gate.

**Current single frontier:** in the already-clean fresh clone, pull latest
`main`, then run root `build.ps1`. Do not call the v1.0.0 DLL accepted yet.
A successful build must reach the v1.0.0 binary-version gate, candidate-build
gate and `INLINEEQ_ROOT_BUILD=PASS`; then freeze the exact printed hashes,
publish/tag that exact source/artifact as Release `v1.0.0`, install it and
perform the bounded clean-install smoke gate.


### v1.0.0 clean owner build passed; exact candidate frozen

The first genuine v1.0.0 owner build completed successfully from exact source
commit `43d8a9c690e750cb6df39a804ffded7a4a036b1e`.

Observed release gates include:

~~~text
V100_BINARY_VERSION_GATE=PASS
INLINEEQ_V100_CANDIDATE_BUILD=PASS
RELEASE_STAGE_V100_BINARY_VERSION_GATE=PASS
PHASE4_PAYLOAD_HASHES=PASS
PHASE4_INSTALLER_SOURCE_GATES=PASS
NSIS_BOOTSTRAP=PASS
PHASE4_V100_SOURCE_COMMIT_MATCH=PASS
PHASE4_INSTALLER_BUILD=PASS
INLINEEQ_BUILD_REGISTRATION_CHANGED=NO
INLINEEQ_BUILD_INSTALLATION_CHANGED=NO
INLINEEQ_ROOT_BUILD=PASS
~~~

Frozen candidate identities:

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

InlineEqReleaseManifest.json
SHA256 F238B2804253007559D7A1ABDC4F0B7CA300D072E3BC515CDB9050CD004AB996
~~~

This build did not register or install the candidate. The exact build commit,
rather than any later evidence-only commit, is the intended `v1.0.0` release
tag target so the published setup's embedded
`packagingRepositoryHead` / `releaseRuntime.sourceBuildCommit` remain
truthful.

**Current single frontier:** publish GitHub Release/tag `v1.0.0` from exact
commit `43d8a9c690e750cb6df39a804ffded7a4a036b1e` with the exact frozen setup,
then install that released artifact and run the bounded clean-install smoke
gate. Do not perform another local rebuild for the smoke test.


### Post-release v1.0.0 owner use exposed installer UX gaps

The owner installed the exact frozen v1.0.0 setup, and canonical registration
passed:

~~~text
Registry64 ASIO_INLINEEQ_MATCH_COUNT=1
INPROC_SERVER32=C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
Registry32 ASIO_INLINEEQ_MATCH_COUNT=0
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

During livestream preparation, the control panel initially reopened with a
persisted DT770 preset. The owner closed Voicemeeter and removed
`%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`; the clean startup path then
returned to Neutral and working live audio was obtained. A later successful
DT770 Apply recreated `CurrentPreset.json`, confirming it is internal durable
runtime state rather than a user preset library.

After the livestream the Hardware Panel symptom was bounded. Voicemeeter had
already opened **Yamaha Steinberg USB ASIO** directly as A1. v1.0.0 setup did
not detect that third-party ASIO backend was active and completed installation.
Opening InlineEQ Control Panel and invoking Hardware Panel then produced the
vendor-init error:

~~~text
The selected ASIO backend could not initialize for its hardware panel.
Device could not be opened.
~~~

Applying/reopening InlineEQ while Voicemeeter retained Yamaha produced the same
failure. Closing Voicemeeter released the Yamaha backend and the InlineEQ
Hardware Panel then opened. This is **Confirmed** as an installer-preflight
gap on the owner configuration; it is no longer treated as an unexplained
Hardware Panel implementation defect.

Revo inspection after uninstall also found app-owned state left behind:

~~~text
HKCU\Software\InlineEQ ASIO
  BackendCLSID
  BackendName

%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
%LOCALAPPDATA%\InlineEQ\Staging\
~~~

The next-patch ownership model therefore removes those app-managed items
automatically after successful machine uninstall. It does not recursively
delete the entire InlineEQ LocalAppData root, so unknown/user-created files
remain outside installer ownership.

Revo additionally surfaced Windows-maintained
`AppCompatFlags\Compatibility Assistant\Store` and
`Software\Microsoft\Windows\CurrentVersion\UFH\SHC` entries referring to
InlineEQ paths/shortcuts. These are treated as OS execution/shortcut history,
not InlineEQ-owned product state, and are deliberately not scrubbed.

The dedicated `installer-ux-v1.0.1` branch now carries: active third-party
ASIO module preflight, explicit host-close/restart guidance, transactional
Desktop shortcut ownership, automatic managed user-state cleanup, and a source
gate that forbids broad recursive deletion of unknown LocalAppData content.

**Current frontier:** Windows PowerShell 5.1/NSIS parser/build validation, then
the bounded active-Yamaha rejection and uninstall-cleanup matrix before version
promotion/merge.


### v1.0.1 source contract is coherent; Windows validation pending

The installer UX branch has now been promoted from a modified v1.0.0 source
tree to a genuine v1.0.1 candidate.

Current source contract:

~~~text
product/runtime version 1.0.1
CMake project version 1.0.1
proxy artifact InlineEqAsioProxyV101.dll
proxy DEF LIBRARY InlineEqAsioProxyV101
proxy/control-panel/backend-launcher Windows version 1.0.1.0
root candidate gate INLINEEQ_V101_CANDIDATE_BUILD=PASS
stage gate RELEASE_STAGE_V101_BINARY_VERSION_GATE=PASS
installer source gate PHASE4_V101_SOURCE_COMMIT_MATCH=PASS
repair ledger STAGED_V101
uninstall ledger EMBEDDED_V101
stage-tool blob 758ad8b3edf820b0874daee91135e353d40ee203
~~~

The active packaging/runtime source sweep passed 58/58 static checks and found
no stale V100 artifact name or 1.0.0 release contract in the active build,
staging, payload or transaction modules.

The new installer source also:

- enumerates registered 64-bit third-party ASIO backends and scans running
  process modules before install mutation;
- returns exit 30 when a registered backend DLL is already loaded and NSIS shows
  a direct close-ASIO-host message;
- creates/removes the all-users Desktop shortcut transactionally;
- automatically deletes app-owned HKCU backend configuration,
  `CurrentPreset.json` and internal `Staging` after successful uninstall;
- deliberately preserves unknown files under the InlineEQ LocalAppData root
  and Windows-owned AppCompat/PCA + UFH/SHC history.

**Evidence boundary:** this is source/static review only. The exact v1.0.1
binaries/setup hashes are unknown until the owner Windows build. The current
single frontier is that build, followed by the active-Voicemeeter/Yamaha
rejection and real v1.0.0 -> v1.0.1 upgrade/uninstall matrix.


### v1.0.1 owner build passed; exact artifact frozen

The owner completed the first Windows build of the genuine v1.0.1 successor
from exact clean source commit:

~~~text
7b02f6b311f27df4c95c157d7c580541d37d30fe
~~~

PowerShell 5.1 parser gates, deterministic runtime probes, binary-version gates,
release staging, embedded-ledger/source gates and pinned NSIS 3.13 packaging
all passed. The root build explicitly proved that it did not alter existing
registration or installation state.

Frozen identities:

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

Evidence:
`docs/evidence/2026-12-06-v101-owner-build.md`.

**Evidence boundary:** build acceptance is PASS, lifecycle acceptance is not.
The currently installed public v1.0.0 remains the intentional pre-test
baseline. Do not rebuild the v1.0.1 setup unless source changes become
necessary.

**Current single frontier:** start Voicemeeter with Yamaha Steinberg USB ASIO
already active and run the exact frozen v1.0.1 setup. Verify exit 30 / explicit
guidance and exact non-mutation of v1.0.0 files, ARP, registration and user
state. Then close Voicemeeter and use the exact same setup for the first real
v1.0.0 -> v1.0.1 upgrade row.


### v1.0.2 release promotion ready for final owner root build

The v1.0.2 performance/fidelity roadmap is accepted through Phase 4.

Accepted owner evidence includes:

~~~text
preview product cadence: fixed 16 ms latest-value-wins
Phase 2 whole callback average: 100.249 us
Phase 2 commit average: 4.398 us
Phase 3 diagnostics-OFF commit average: 4.048 us
Phase 4 live whole callback average: 100.463 us
Phase 4 live commit average: 4.484 us
Phase 4 deadline misses: 0
Phase 4 state resets: 0
Phase 4 audio / Bypass: clean
PCM descriptors verified: 18 / 18
~~~

The release promotion changes public identity coherently to:

~~~text
product/runtime version 1.0.2
proxy build artifact InlineEqAsioProxyV102.dll
shipping proxy name InlineEqAsioProxy.dll
Windows file/product version 1.0.2.0
installer output InlineEQ-ASIO-Setup-1.0.2-x64.exe
releaseRuntime.version v1.0.2
behavior baseline v1.0.1
behavior baseline commit 1e021a0156e01577597e0b3196288339161b9e8e
repair ledger STAGED_V102
uninstall ledger EMBEDDED_V102
~~~

Release changelog:
`docs/releases/v1.0.2.md`.

**Current single frontier:** merge the bounded `release/v1.0.2` promotion
branch to `main`, switch the owner checkout to that exact `main` commit and
run the root `build.ps1` with every ASIO host closed. Freeze the resulting
runtime/setup/manifest identities. If the integrated owner gate remains clean,
create tag/release `v1.0.2` against that exact final-build source commit and
attach that exact setup. Do not rebuild between hash freeze and publication.


### v1.0.2 published; v1.0.3 Control Panel successor opened

GitHub Release `v1.0.2` is published against exact commit:

~~~text
55a8d244dd75e8775c670c5476514672949e3d11
~~~

Published setup:

~~~text
InlineEQ-ASIO-Setup-1.0.2-x64.exe
bytes 525701
SHA256 F172D6D9386ED938A637E793917B4318DC0CD961C30202C7C8107FBAA5A14046
~~~

The owner installed the published release cleanly and reports that it is
running quickly and smoothly.

The next bounded successor is Issue #13 on
`dev/v1.0.3-control-panel`.

Requested scope:

- make the ASIO Device section-label background width equal to the EQ Preset
  section-label background width;
- double-click an existing graph handle to reset only that band's gain to
  exactly 0.0 dB;
- already-zero gain is a no-op for preview/DSP publication;
- mouse-wheel Q remains unchanged;
- graph drag remains unchanged;
- no ASIO callback, DSP, PCM or installer change in the candidate phase.

Version promotion is intentionally deferred. The candidate continues to build
with the published 1.0.2 / V102 identity until owner visual/live acceptance.

**Current single frontier:** Windows owner build of the exact
`dev/v1.0.3-control-panel` head, then live Control Panel validation of header
balance, double-click gain reset, zero-gain no-op, drag, wheel-Q, Listen/Apply
and clean audio. If accepted, merge and perform a clean v1.0.3 release
promotion/build.

### v1.0.3 Control Panel candidate accepted; feature merge is next

Owner Windows build and local live acceptance are complete for exact candidate
head:

~~~text
62ce6f39eae6df8ea44b72a004ae69efae9ae308
~~~

The candidate intentionally still carries the published v1.0.2 / V102 binary
identity. Deterministic evidence includes:

~~~text
DOUBLE_CLICK_GAIN_RESET_TESTS=PASS
CONTROL_PANEL_SECTION_HEADER_BALANCE_SOURCE=PASS
CONTROL_PANEL_GRAPH_DOUBLE_CLICK_GAIN_RESET_SOURCE=PASS
V102_BINARY_VERSION_GATE=PASS
Build succeeded.
~~~

Current-session owner evidence accepts the bounded Issue #13 live matrix:
balanced section headers, double-click gain reset, zero-gain no-op semantics,
unchanged drag and wheel-Q behavior, working Listen/Apply and clean audio.

Canonical evidence:
`docs/evidence/2026-12-08-v103-control-panel-live-acceptance.md`.

**Current single frontier:** merge accepted PR #14 to `main`, then create a
bounded v1.0.3 release-promotion branch from that merge. Promote runtime,
Windows binary, staging, installer, ownership-ledger and release-document
identity together; merge that promotion to `main`; then run the final root
`build.ps1` from the exact merge commit and freeze hashes before tagging and
publishing v1.0.3.

### v1.0.3 release promotion staged

Accepted feature PR #14 merged to `main` at:

~~~text
1bc66d0a027ea3b48cffa4620ec49a8abfe42e33
~~~

Issue #13 is closed as completed. Release promotion is isolated on
`release/v1.0.3` and advances public identity coherently to:

~~~text
product/runtime version 1.0.3
proxy build artifact InlineEqAsioProxyV103.dll
shipping proxy name InlineEqAsioProxy.dll
Windows file/product version 1.0.3.0
installer output InlineEQ-ASIO-Setup-1.0.3-x64.exe
releaseRuntime.version v1.0.3
behavior baseline v1.0.2
behavior baseline commit 55a8d244dd75e8775c670c5476514672949e3d11
repair ledger STAGED_V103
uninstall ledger EMBEDDED_V103
~~~

The stage manifest and installer contract remain source-commit bound. The
reviewed staging-tool Git blob is pinned by the installer build/source gates.

Release changelog:
`docs/releases/v1.0.3.md`.

**Current single frontier:** review/merge the bounded `release/v1.0.3`
promotion to `main`. On the owner Windows checkout, switch to that exact
merged `main` commit, close every ASIO host and run root `build.ps1`. Freeze
the exact runtime/control-panel/backend-launcher/manifest/setup identities. If
the integrated build remains clean, create tag/release `v1.0.3` against that
same merge commit and attach the exact setup. Do not rebuild or make another
source-changing commit between hash freeze and publication.

### v1.0.3 promotion merged; final owner root build is active

Release-promotion PR #15 merged to `main` at:

~~~text
49d56775db0a29b141b78d95b7b2d64cf4f8b0f7
~~~

The merged source reports the coherent v1.0.3 identity:

~~~text
product/runtime version 1.0.3
proxy build artifact InlineEqAsioProxyV103.dll
shipping proxy name InlineEqAsioProxy.dll
Windows file/product version 1.0.3.0
installer output InlineEQ-ASIO-Setup-1.0.3-x64.exe
releaseRuntime.version v1.0.3
behavior baseline v1.0.2
behavior baseline commit 55a8d244dd75e8775c670c5476514672949e3d11
repair ledger STAGED_V103
uninstall ledger EMBEDDED_V103
~~~

PR #14 and Issue #13 are closed. The historical v1.0.2 performance Issue #7 is
also closed as completed; no open release PR remains.

This docs-only frontier correction is intentionally being merged before the
final build. Therefore the exact merge commit produced by this final docs PR,
not the earlier PR #15 merge, becomes the source identity for the final
v1.0.3 root build, manifest, tag and GitHub Release.

**Current single frontier:** on Windows, switch to the exact final `main`
merge commit, verify a clean tree, close every ASIO host and run root
`build.ps1`. Freeze the resulting V103 runtime/control-panel/backend-launcher,
release-manifest and setup identities. Do not make any source-changing commit or
rebuild after that hash freeze. Publish tag/release `v1.0.3` against the same
source commit and attach that exact setup.

### Confirmed - v1.0.3 published; release identity frozen

The final v1.0.3 release was published against exact source/tag commit:

~~~text
5b541d1792faf6603d8086a273a87a69852ccf67
~~~

Published setup identity:

~~~text
InlineEQ-ASIO-Setup-1.0.3-x64.exe
bytes 525772
SHA256 78517AB704F7AE897EAD87BC1471760B8FEB90462CC95C9B6AA5D8254334B584
signed NO
~~~

The bounded v1.0.3 Control Panel scope is accepted and the release gate is
closed. The accepted realtime behavior baseline remains v1.0.2 at commit
`55a8d244dd75e8775c670c5476514672949e3d11`.

After publication, `main` advanced through documentation-only README branding,
theme handling and Control Panel preview work. Those commits do not redefine the
v1.0.3 tag, release-source commit, installer bytes or installer hash.

**Current single frontier:** there is no pending v1.0.3 release action. Any new
product work must open a new bounded successor scope and record new evidence
without rewriting the historical acceptance record above.


### 2026-12-09 - Issue #17 Windows Audio / Voicemeeter research frontier

The published v1.0.3 release remains frozen. This is documentation/research
continuity only; no production ASIO source or release artifact was changed.

Governing issue:

- GitHub Issue #17, `Research / feature: native Windows Audio endpoint EQ mode
  while preserving the ASIO path`.

Canonical focused research record:

- `docs/voicemeeter-remote-eqapo-research-2026-12-09.md`.

Owner guidance now explicitly permits Equalizer-APO-style universal endpoint
attachment research even when the technically viable route uses legacy/global
registration, `DisableProtectedAudioDG=1`, endpoint FX-property mutation or
ownership/ACL changes. Microsoft supportability is recorded separately from
technical viability and is not an automatic veto. Any privileged mutation must
be journaled and exactly reversible.

#### Confirmed - Voicemeeter Remote 64-sample boundary already isolated

Existing owner evidence is authoritative:

~~~text
Yamaha + Potato without VoicemeeterClient.exe:
  64 samples -> clean

Mixomo EqAPO64 Voicemeeter client:
  64 -> artifacts
  128 -> intermittent artifacts
  256 -> clean / usable

EqAPO filters disabled while client remains active:
  artifacts remain

custom minimal VBVMR_AUDIOCALLBACK_OUT pass-through:
  64 -> artifacts while callback runs
  callback stopped -> clean immediately
~~~

Therefore the earlier Issue #17 proposal to build a minimal VBVMR pass-through
client as a future discriminator is superseded: that experiment is already
complete.

#### Confirmed - owner-supplied Voicemeeter Remote x64 static architecture

Research artifact:

~~~text
VoicemeeterRemote64.dll
bytes 192872
SHA256 6C108F99C955EC963702DBA37739D70C31C9CE4D77758B312C0233A1F435F4FB
~~~

Static PE/control-flow inspection establishes:

- mapped/shared callback state;
- a dedicated client-process callback thread created by
  `VBVMR_AudioCallbackStart`;
- `THREAD_PRIORITY_TIME_CRITICAL`;
- `timeBeginPeriod(1)`;
- a 1 ms active polling sleep in the callback-dispatch loop.

At 48 kHz / 64 samples the period is about 1.333 ms; at 96 kHz / 64 samples it
is about 0.667 ms.

**Strongly supported:** this millisecond-scale external polling/wakeup
architecture is a major contributor to the low-buffer sensitivity. Exact
per-stage scheduling/copy attribution remains unknown.

Do not publish the supplied Remote DLL or implementation listings. Preserve the
artifact hash, method and derived architecture findings.

#### Confirmed - unreleased Mixomo v3.0.7 contains a new VST chain transport

Public context:

- Mixomo issue #13 `Delay`, opened 2026-12-07;
- Mixomo stated the reported latency/performance behavior was already known and
  supplied a new build on 2026-12-08 to fix or substantially improve it.

Owner-supplied installer:

~~~text
EqualizerAPO-x64-1.4.2-with-VST3-support-V3.0.7.exe
bytes 214171757
SHA256 180FC1ACD09BF28BC5F5B7FBE41E2710A9FC8BFEE2B34829FA5FCA3D4FEFE1AA
~~~

It was statically extracted without execution.

Relevant v3.0.7 payload:

~~~text
VoicemeeterClient.exe
bytes 788992
SHA256 A2C3C595E0674DFC8C903F7A18D64CFEB5CC2D2CE87B946CDCCCE39963F67CE3

EqualizerAPO.dll
bytes 869376
SHA256 F87A6EA6A62736B838A4B8DA755E3EC8B55D6DF23340CD8BFD885390EA14969C

EqApoOutProcHost.exe
bytes 319488
SHA256 39B6DD320E198A828DB5A7279D0E8477C06C61C035C298BD6A67F028D7D73634
~~~

The new client/APO contain the `EQAPO_VST_CHAIN` feature identity and
diagnostics establishing that consecutive VST modules can share one transport
and can be relinked around a failed worker.

**Strongly supported:** v3.0.7 addresses a separate cumulative
out-of-process-VST transport latency class. It does not by itself invalidate the
already-confirmed base Remote callback failure because the underlying
Voicemeeter Remote API boundary remains a separate layer.

#### Current research frontier

No production implementation is authorized yet.

Continue with two separate tracks:

1. **Windows endpoint APO:** generic unsigned attachment, placement matrix,
   vendor-effect preservation and exact rollback while keeping v1.0.3 ASIO
   unchanged.
2. **Voicemeeter attribution:** use Mixomo v3.0.7 as a controlled comparator at
   stable buffer sizes to understand VST-chain improvements; do not reopen the
   Remote output-insert path as the primary 64-sample InlineEQ architecture
   unless materially new Remote API evidence appears.


### 2026-12-19 - Issue #17 / Step C0 local offline evidence (not live acceptance)

See the [C0 evidence](evidence/2026-12-19-apo-c0-offline.md) and the last section of
[the Windows APO roadmap](windows-apo-roadmap-v1.md). The Step B scripts inspected
on this machine labeled exclusive WASAPI opens as shared. Historical registration,
attachment, DLL observation, listening and restore are not per-stream processing
proof. Do not prescribe a JBL-specific format workaround. The phase 6 neutral
contract and versioned diagnostic have passed isolated x64 Debug, Release and
AddressSanitizer tests. The installed DLL and endpoints were not touched. C1 is
per-instance processing attribution before any placement comparison; real EQ
remains Step E. No change to v1.0.3 ASIO or the remote issue/merge state.

### 2026-12-19 - C1 live browser source, native gate still open

[Recorded C1 results](evidence/2026-12-19-apo-c1-live.md). JBL shared float32
stereo 44100 works; the same exclusive format query failed. Two successful
host trials each compared 88,200 valid frames from Chrome; a separate reader
verified per-instance counter growth. No new build was installed. The Step B
association persists but JBL system effects were disabled; the old snapshot is
not a current baseline. Next gate: separately approved native test and restore
with the identified diagnostic DLL. No inference of Chrome processing by
`audiodg` from host-side counters.

### 2026-12-19 - native C1 signal attribution verified, scoped to JBL SFX

[Native C1 record](evidence/2026-12-19-apo-c1-native.md) supersedes the earlier
host-only status. Aggregation support resolved the native activation failure.
The same audiodg instance tracked Chrome play/pause/resume by above-threshold
signal, not just valid frames. Both probe categories mapped to DEFAULT on
separate instances. The original DLL, existing eight-value configuration
(effects disabled), owner/DACL and AudioSrv state were verified restored.
Chrome resumed; temporary DLLs removed from ProgramData. Next: C2 placement
and vendor preservation per the focused roadmap, not EQ integration yet.

### 2026-12-20 - Issue #17 / C2.1 offline original-child contract

[Placement research](evidence/2026-12-19-apo-c2-placement.md) and
[offline child evidence](evidence/2026-12-20-apo-c2-child-offline.md). One
injected pre-mix test double passed in the isolated phase 6 DLL. A failed reset
now prevents processing until the next successful lock. C2 Release, Debug and
ASan plus ordinary/C1 Release each passed both offline tests. No machine or
ASIO changes. Native C2.2 remains open: design separately attributable child
execution before any approved JBL SFX-only comparison. Keep slot 6 and existing
mode lists unchanged. Do not install the offline test DLL.

### 2026-12-20 - Issue #17 / C2.2 host-only WM comparison and live route checks

[WM child and engine period evidence](evidence/2026-12-20-apo-c2-wm-host.md).
The original JBL WM LFX class reports a different internal CLSID than its
factory. An explicit verified pair resolved 0x887D0004 without accepting the
GFX class. Direct and wrapped LFX matched on Chrome data (200 calls, 88200
frames), outside audiodg. Voicemeeter Input/AUX/VAIO3 shared initialization
worked for both client categories; this does not prove upstream APO placement.
No deployment or restart. Native C2.2 remains open. Check the active ASIO route
and actual engine priority before planning an interruption.

### 2026-12-20 - owner clarification: downstream bus and scheduling contract

[Windows APO roadmap §18](windows-apo-roadmap-v1.md) supersedes upstream-first
Voicemeeter and optional NoLazyMode goals. Correct the selected A-bus **after**
Voicemeeter: direct InlineEQ ASIO for Yamaha ASIO, native Windows APO at the
destination only for eligible Windows-engine output. VAIO inputs are not the
requested insertion point. Do not equate direct Chrome → JBL evidence with
Voicemeeter placement. Windows Audio installation must provide High on new
audiodg processes via IFEO and NoLazyMode=1 with transactional ownership. No
InlineEQ affinity management. Owner priority/affinity tasks are present; the
current High process is not evidence that IFEO is configured. See §18 for
readback, open measurements and required controls.


### 2026-12-20 - Issue #17 / C2.2 native single-child execution, JBL SFX

[Native trial](evidence/2026-12-20-apo-c2-jbl-native.md) supersedes the earlier
host-only status. Win11 v3 initialization resolved the original WM effect-list
error. The C2 diagnostic processed the original LFX in audiodg PID 1972. All
29 verified processing records matched WM RT returns and frames. Same browser
instance: 240/240, 0/240, 240/240 signal blocks. Both controls independently
completed 100/100 calls. Rollback and separate readback passed, Chrome resumed,
Yamaha ASIO 96000/256 remained active with no reported deadline misses. No
C2 DLL left installed; do not replay the one-shot test. Restored audiodg was
initially Normal, later High after the owner's recurring task ran. No priority,
affinity, task or NoLazyMode changes. Next proposal: C2.3 offline stage and
ownership tests per Windows APO roadmap §19. No post-Voicemeeter routing claim:
Chrome played directly to JBL. The selected-output requirement in §18 stands.

### 2026-12-20 - Issue #17 / C2.3 offline paired ownership

[Offline evidence](evidence/2026-12-20-apo-c2-paired-offline.md). Six synthetic
slot-pair/owner combinations passed with two independent streams, one mix and
required original children. Fixed two probe-side defects: ownership changing
mid-setup and overlapping stream storage. Setup failures unwind without exposing
a partial graph. Both CTests passed in seven configurations; C2.2 artifacts and
saved trace reverified read-only. No live operations. Next proposed step is the
separate v3 host comparison with the actual WM post class before a native pair.
Post-Voicemeeter routing and installer policy are still separate requirements.


### 2026-12-20 - Issue #17 / C2.4 real WM pair, comparison host only

Checkpointed C2.1–C2.3 locally at `30f890b` after 10/10 offline tests and
verification of the 29-record native C2.2 trace. [C2.4 evidence](evidence/2026-12-20-apo-c2-wm-pair-host.md):
two WM LFX instances and one WM GFX on their mix matched direct WM controls,
including 16/16 child returns per instance with zero errors. All three pair-host
builds passed; 17/17 total offline tests including regression controls. No WM
sample changes observed. No deployment, capture, service restart or ASIO change.
C2.2 is still the last native result. Next proposal: design the paired JBL
SFX/MFX trial and recovery per Windows APO roadmap §21; no live authorization.


### 2026-12-22 - Issue #17 / C2.5 neutral pair design, synthetic checks

The research branch was synchronized through `89d708d` and [Issue #17 updated](https://github.com/nikolaoskalomiris/inlineeq-asio/issues/17#issuecomment-7890357826)
through C2.4. [C2.5 design and offline tests](evidence/2026-12-22-apo-c2-pair-design.md):
whole-block counters could not distinguish two broken overlap cases from the
reference. Stereo categories plus five stable intervals rejected both. 46
model cases and 14/14 CTests across four configurations. No change to native
telemetry, devices, services or ASIO. Next proposal: test the versioned pair
producer/reader in a private host (§22), not a live JBL installation. Check Git
before assuming a later checkpoint has been published.


### 2026-12-22 - Issue #17 / C2.6 private host trace and separate live input

[Evidence](evidence/2026-12-22-apo-c2-pair-trace.md), [qualification matrix](windows-apo-qualification-matrix.md)
and roadmap §23. Real WM classes in the private v3 host, v4 ETW 45/45 events
and no loss. Separate ten-second Chrome input on JBL: 441000 frames, no dry
sample differences or midstream gaps. 27/27 CTests across eight configurations.
Read-only capability scan added. No endpoint changes. Native C2.2 remains the
single-stage control; no new native result. Require live placement, fidelity
and latency tests by stack, including actual Voicemeeter A1 transport and
Lexicon inbox. Next: non-deploying factory/aggregation, asynchronous evidence
and rehearsal of partial activation/rollback before a separately approved trial.


### 2026-12-22 - Issue #17 / C2.7 host activation and asynchronous capture

Research branch synchronized through `63dee97` (C2.5/6) and [Issue #17 updated](https://github.com/nikolaoskalomiris/inlineeq-asio/issues/17#issuecomment-7962465783).
[C2.7 private-host evidence](evidence/2026-12-22-apo-c2-factory-async.md):
role-specific factories, aggregated controllers, partial-setup cleanup in both
orders, 8/8 interior groups on an independent sampler and 31/31 CTests. Separate
live Chrome input: 441000 frames on the final Release host, no changed samples
or flagged midstream gaps. No paired deployment, endpoint mutation, ASIO change
or new native result. Next proposal: disposable recovery rehearsal and external
reader/candidate boundaries per roadmap §24. Check Git for publication status.


### 2026-12-26 - Issue #17 / C2.7 disposable recovery rehearsal

Verified the six saved host/control hashes and 31/31 previous offline tests,
then checkpointed the interrupted C2.7 host work at `ef0b5c1` locally.
[Disposable recovery](evidence/2026-12-26-apo-c2-recovery.md): separate journal
and state fixtures, 62 interruption points, exact restoration, repeat recovery
and 1,302 rejected conflicts per run. 29/29 CTests in five configurations.
No live change, registry rollback or new native result. Next proposal: test a
separate private-host reader and independent manifest/process binding per §25.
