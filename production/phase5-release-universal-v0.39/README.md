# InlineEQ ASIO v0.39 release-universality successor

Status: **runtime/resource wiring ready; original InlineEQ.ico artwork pending before owner build; v0.38 remains canonical**

v0.39 is a distinct, unregistered successor of the accepted v0.38 runtime.
It removes the remaining DT770/ten-band product assumptions without changing
the accepted ASIO transport, callback-completion bridge, sample-format adapter,
Equalizer-APO-compatible RBJ equations or headroom model.

Canonical contract:

~~~text
../../docs/v0.39-release-universality-v1.md
~~~

## Accepted baseline

The currently registered runtime remains:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

Do not rebuild or overwrite that output path.

## v0.39 isolation

~~~text
build directory: build-release-universal-x64
proxy output:    InlineEqAsioProxyV039.dll
runtime log:     InlineEQ_ASIO_Phase5_v0_39.log
registration:    disabled / fail closed
~~~

DllRegisterServer() and DllUnregisterServer() remain disabled. A successful
build does not alter canonical registration.

## Universality changes

### Variable active filter count

Realtime storage has a fixed preallocated capacity:

~~~text
kMaxFilterCount = 64
~~~

Every prepared bank carries an active filterCount. Initial preparation,
Apply, Listen preview, filter-state signatures and callback processing use only
that active count.

Therefore:

- zero-band neutral presets are valid;
- presets with 1..64 bands are supported;
- presets over 64 bands fail clearly;
- a normal 10-band preset still executes 10 biquads per channel rather than 64;
- callback-side allocation/resize is not introduced.

### Preview protocol v2

The v0.38 preview ABI embedded exactly ten filter slots.

v0.39 uses a distinct v2 mapping/event namespace and 64-slot capacity with an
explicit active filter count. Old and new Preview clients cannot accidentally
interpret each other's shared-memory payload.

The Apply file-path protocol remains v1 because it does not embed filter-array
storage.

### Universal startup preset

The proxy no longer hard-codes DT770-Oratory1990.json.

Startup policy:

1. load %LOCALAPPDATA%\InlineEQ\CurrentPreset.json when valid and within
   runtime capacity;
2. otherwise load presets\InlineEQ-Neutral.json;
3. invalid/oversized durable state logs a diagnostic and falls back neutral.

The neutral preset has 0 dB preamp and zero bands.

### Durable Apply

After a runtime Apply succeeds, the control panel atomically saves the same
working preset to:

~~~text
%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
~~~

A failed runtime Apply never replaces the durable preset. A persistence write
failure after successful Apply is reported as an applied-with-persistence-error
condition rather than misreported as an audio/DSP Apply failure.

### Generic editor band count

The editor model and panel now support Add Band / Remove Band.

- Add creates a neutral PK 1000 Hz / 0 dB / Q 1 band.
- Remove can reduce a preset to zero filters.
- Add is disabled at the 64-band runtime capacity.
- imported presets above capacity are rejected by the editor model.

## Preserved DSP/runtime semantics

v0.39 intentionally does **not** change:

- EQUALIZER_APO_RBJ_Q coefficient equations;
- Oratory/Equalizer-APO compatibility semantics;
- headroom analysis equations;
- callback-completion ordering/fail-closed behavior;
- backend-driven sample-rate/buffer policy;
- PCM conversion;
- output-pair routing;
- bypass behavior;
- FTZ/DAZ protection;
- true-peak policy.

The Orfanidis/de-cramped work remains offline evaluation for a future explicit
mode; it is not part of v0.39.

## New deterministic gates

The build adds/extends tests for:

~~~text
UNIVERSAL_FILTER_CAPACITY=64
UNIVERSAL_ZERO_FILTER_PRESET=PASS
UNIVERSAL_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_FILTER_STATE_SIGNATURE=PASS
UNIVERSAL_PREVIEW_PROTOCOL_V2=PASS
UNIVERSAL_PREVIEW_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_EDITOR_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_EDITOR_BAND_CONTROLS=PASS
UNIVERSAL_STARTUP_DT770_HARDCODE_ABSENT=PASS
UNIVERSAL_NEUTRAL_FALLBACK=PASS
UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

The persistence probe redirects LOCALAPPDATA to a temporary process-specific
sandbox, verifies save/load/corrupt/missing behavior, restores the environment
and removes the sandbox. It does not touch the owner's real current preset.

All inherited v0.38 deterministic probes remain required.

## Build gate

Do not run the owner build yet. First integrate the original InlineEQ
application/control-panel icon and Windows version resources so the first
reviewed v0.39 binary identities are also the intended packaging identities.

After those resources are committed, the owner build uses
`build.ps1` from this successor with the pinned local ASIO SDK path.

The resulting DLL remains unregistered until the full transcript and exact
binary identity are reviewed.

If the complete build passes, record the v0.39 proxy/control-panel/launcher
hashes and byte counts before authoring any live substitution tool.

## Live boundary after a successful build

Only one bounded UR22mkII 96 kHz / 64-sample regression is required because
this successor changes runtime preset/count semantics.

It is **not** another broad rate/buffer qualification pass.

Require:

- neutral startup without a DT770 hard-code;
- one variable-count preset exercise;
- Apply/Listen/bypass remain correct;
- successful Apply persists across normal host restart;
- EQUALIZER_APO_RBJ_Q;
- zero deadline misses;
- clean audio;
- clean stop/dispose;
- zero callback-bridge faults.

Until that passes, v0.38 remains canonical.
