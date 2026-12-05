# Sample-rate / buffer-size reconfiguration contract v1

Status: **capability discovery passed; v0.35 multi-rate runtime implementation active**

Date: 2026-12-05

## Purpose

Phase 5 item 1 generalizes InlineEQ beyond the exact 96 kHz runtime gate and validates the required buffer-size range without
ever allowing the realtime callback to calculate coefficients, query hardware,
wait for control work, or process audio with coefficients prepared for a stale
sample rate.

The live-accepted v0.34 callback-completion snapshot is not modified in place.
The first successor is
`production/phase5-sample-rate-v0.35/`.

## Confirmed baseline

**Confirmed:** v0.34 passed the complete controlled Yamaha 96 kHz / 64-sample
regression with zero callback deadline misses and zero completion-bridge faults,
then the canonical registration was rolled back to the accepted v0.33 DLL and
clean playback was reconfirmed.

**Confirmed:** the inherited runtime already parameterizes coefficient design,
headroom analysis, callback deadline telemetry and preset Nyquist validation by
sample rate. The former exact-96-kHz gate has now been replaced in v0.35 source by the validated six-rate target policy.

**Confirmed:** v0.35 now gates `canSampleRate()` and `setSampleRate()`
through the six-rate InlineEQ target policy before delegating to the backend.
A changed-rate `setSampleRate()` result or backend
`sampleRateDidChange()` notification atomically invalidates the prepared EQ
rate gate; coefficient/headroom/telemetry rebuilding remains confined to the
non-realtime `createBuffers()` lifecycle boundary.

## Safety invariants

1. No coefficient calculation, headroom scan, allocation, registry access,
   filesystem access, mutex, wait or blocking IPC is added to the audio callback.
2. A prepared parameter bank is valid only for the sample rate at which it was
   created.
3. A detected rate change away from the prepared rate invalidates processing
   until a non-realtime lifecycle path has prepared a bank for the new rate.
4. Rate changes are not treated as in-place callback mutations. Buffer
   stop/dispose/recreate and coefficient preparation form the explicit
   reconfiguration boundary.
5. The proxy never claims support merely because a numeric rate is conventional.
   Backend capability is queried and owner validation is performed one rate at
   a time.
6. Equalizer-APO-compatible RBJ/BLT filter semantics remain unchanged.
7. A preset is rejected if any filter center is at or above the candidate
   Nyquist frequency.
8. The 96 kHz / 64-sample Yamaha path remains the accepted baseline until a new
   rate has independently passed the same transfer/headroom/realtime gates.

## Required stream-configuration target matrix

InlineEQ's product target is the following six sample rates:

~~~text
44100
48000
88200
96000
176400
192000
~~~

and the following thirteen ASIO block sizes:

~~~text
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
~~~

That is a 78-combination target matrix.

**Confirmed source property:** the inherited v0.34/v0.35 processing path does
not hard-code 64 frames. The requested `bufferSize` is used to size the
selected-pair shadow buffers, configure the callback deadline, set
`eqBufferSize_`, and call the backend's `createBuffers()`.

This source property is necessary but not sufficient evidence that every
backend/rate/size combination works. Each backend can advertise its own buffer
constraints and can change those constraints with device configuration.

## ASIO buffer-size capability semantics

ASIO has no `canBufferSize()` method. The backend reports
`minSize`, `maxSize`, `preferredSize`, and `granularity` through
`getBufferSize()`.

For stage-A classification:

- `minSize == maxSize` is treated as a fixed current buffer size;
- `granularity == -1` is classified as the ASIO power-of-two progression
  from minimum through maximum;
- positive granularity is classified as a regular step from minimum;
- a ranged result with `granularity == 0` is reported as `UNKNOWN` rather
  than guessed.

A current-mode constraint result is not a permanent capability claim. In
particular, a vendor driver may expose a single fixed size for the current
hardware-panel latency setting and a different fixed size after controlled
reconfiguration.

## v0.35 stage A — capability discovery

Stage A passed on the Yamaha Steinberg USB ASIO / UR22mkII test backend.

Read-only backend evidence:

~~~text
CURRENT_SAMPLE_RATE=96000
BUFFER_MIN=64
BUFFER_MAX=64
BUFFER_PREFERRED=64
BUFFER_GRANULARITY=0

RATE_44100_SUPPORTED=1
RATE_48000_SUPPORTED=1
RATE_88200_SUPPORTED=1
RATE_96000_SUPPORTED=1
RATE_176400_SUPPORTED=1
RATE_192000_SUPPORTED=1

SAMPLE_RATE_CAPABILITY_PROBE=PASS
BUFFER_SIZE_CAPABILITY_PROBE=PASS
~~~

**Confirmed:** all six target sample rates are reported supported through the
backend's ASIO `canSampleRate()` interface.

**Strongly supported:** the owner reports that the original Yamaha Steinberg
control panel exposes all thirteen required buffer sizes and that those modes
have been used successfully with this UR22mkII for years. The read-only ASIO
query cannot enumerate those alternate panel modes because Yamaha reports the
currently selected fixed size only (`min=max=preferred=64, granularity=0`) in
the observed mode.



The initial discovery build kept the realtime runtime 96-kHz-only. That gate
has now served its purpose and has been replaced in current v0.35 source by the
six-rate target policy.

Stage A added:

- `InlineEqSampleRateReconfigurationProbe.exe`: deterministic lifecycle,
  target-policy and realtime-rate-gate tests;
- `InlineEqSampleRateCapabilityProbe.exe`: manual read-only backend capability
  query.

The capability probe requires all ASIO/InlineEQ backend users to be closed so it
can acquire `Local\InlineEQBackendInstanceOwner_v1`.

It initializes the currently configured backend and queries only:

- `getSampleRate()`;
- `getBufferSize()`;
- `getChannels()`;
- `canSampleRate()` for 44.1, 48, 88.2, 96, 176.4 and 192 kHz.

The raw `getBufferSize()` values are preserved and each of the 13 required
product target sizes is classified against those **current** constraints.

It does **not** call:

- `setSampleRate()`;
- `start()`;
- `createBuffers()`;
- `controlPanel()`.

The fixed candidate list is a bounded discovery list, not a declaration that all
six rates are supported and not an exhaustive ASIO capability model.

## v0.35 stage B — validated multi-rate runtime

Stage-A evidence permits all six product target sample rates to be implemented
in the proxy, conditionally on the selected backend's own `canSampleRate()`
result. Buffer-size validation proceeds against the required 13-size product
set; live claims remain limited to sizes actually exercised on the backend.

The subsequent runtime change must:

1. keep the accepted 96 kHz / 64-sample path supported;
2. accept the validated target rates 44.1/48/88.2/96/176.4/192 kHz only when
   the selected backend also reports support;
3. preserve runtime-variable block processing and explicitly validate the
   required buffer sizes supported by the backend;
4. reject non-target sample rates even if a backend accepts them;
5. prepare coefficients/headroom/telemetry at the actual backend rate during
   non-realtime buffer creation;
6. require the selected preset to pass Nyquist validation at that rate;
7. reset IIR state at the new prepared-generation boundary;
8. expose the actual rate and buffer size through runtime status;
9. pass deterministic transfer/headroom tests before any live substitution;
10. use a reviewed controlled substitution and rollback drill equivalent to the
   v0.34 procedure.

## Rate-change/reset semantics

A `sampleRateDidChange()` notification that differs from the currently
prepared rate makes the existing bank stale.

Current v0.35 source uses a lock-free callback-visible rate-validity gate.
Once stale, EQ output dry-bypasses until the host completes the required
non-realtime reset/recreate path and InlineEQ publishes a bank prepared for the
new rate. If invalidation is observed during a block commit, that block is
overwritten with dry audio and IIR state is reset before completion.

The notification path performs only atomic state transitions plus the existing
host callback forward. It does not calculate coefficients, allocate, log, wait,
or perform lifecycle work.

`setSampleRate()` rejects non-target rates with `ASE_NoClock`. For target
rates it delegates to the backend; a successful changed-rate request
invalidates the current prepared gate, while a same-rate request leaves it
valid. Re-preparation occurs only through the normal buffer recreation path.

## Current v0.35 build acceptance

Clean Windows x64 build must report:

~~~text
SAMPLE_RATE_RECONFIGURATION_INITIAL_CLOSED=PASS
SAMPLE_RATE_RECONFIGURATION_PREPARE=PASS
SAMPLE_RATE_RECONFIGURATION_SAME_RATE_STABLE=PASS
SAMPLE_RATE_RECONFIGURATION_CHANGE_INVALIDATES=PASS
SAMPLE_RATE_RECONFIGURATION_PENDING_STABLE=PASS
SAMPLE_RATE_RECONFIGURATION_REPREPARE=PASS
SAMPLE_RATE_RECONFIGURATION_INVALID_NOTIFICATION_CLOSED=PASS
SAMPLE_RATE_RECONFIGURATION_DISPOSE=PASS
SAMPLE_RATE_RECONFIGURATION_INVALID_PREPARE_REJECTED=PASS
SAMPLE_RATE_TARGET_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_TARGET_POLICY=PASS
BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS
STREAM_CONFIGURATION_TARGET_MATRIX=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS
BUFFER_SIZE_CAPABILITY_PROBE_BUILT=PASS
SAMPLE_RATE_RUNTIME_TARGET_SET_ENABLED=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
MULTIRATE_HEADROOM_TESTS=PASS
~~~

Only after that build passes should the manual read-only capability probe be run.
