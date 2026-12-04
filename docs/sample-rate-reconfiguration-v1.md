# Sample-rate reconfiguration contract v1

Status: **design pinned; v0.35 capability discovery active**

Date: 2026-12-05

## Purpose

Phase 5 item 1 generalizes InlineEQ beyond the exact 96 kHz runtime gate without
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
sample rate. The remaining explicit production gate is the exact 96 kHz check
inside `preparePresetEq()`.

**Confirmed:** the inherited proxy currently delegates `canSampleRate()`,
`getSampleRate()` and `setSampleRate()` directly to the backend and merely
forwards `sampleRateDidChange()` to the host. It does not rebuild a prepared
parameter bank from that notification.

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

## v0.35 stage A — capability discovery

The first v0.35 build deliberately keeps the realtime runtime 96-kHz-only.

It adds:

- `InlineEqSampleRateReconfigurationProbe.exe`: deterministic model-only tests
  for prepared / invalidated / re-prepared lifecycle state;
- `InlineEqSampleRateCapabilityProbe.exe`: manual read-only backend capability
  query.

The capability probe requires all ASIO/InlineEQ backend users to be closed so it
can acquire `Local\InlineEQBackendInstanceOwner_v1`.

It initializes the currently configured backend and queries only:

- `getSampleRate()`;
- `getBufferSize()`;
- `getChannels()`;
- `canSampleRate()` for 44.1, 48, 88.2, 96, 176.4 and 192 kHz.

It does **not** call:

- `setSampleRate()`;
- `start()`;
- `createBuffers()`;
- `controlPanel()`.

The fixed candidate list is a bounded discovery list, not a declaration that all
six rates are supported and not an exhaustive ASIO capability model.

## v0.35 stage B — first additional rate

Only after stage-A owner evidence is captured will one additional backend-
reported rate be selected.

The subsequent runtime change must:

1. keep 96 kHz supported;
2. add only the selected evidence-backed rate;
3. reject all other unvalidated rates;
4. prepare coefficients/headroom/telemetry at the actual backend rate during
   non-realtime buffer creation;
5. require the selected preset to pass Nyquist validation at that rate;
6. reset IIR state at the new prepared-generation boundary;
7. expose the actual rate through runtime status;
8. pass deterministic transfer/headroom tests before any live substitution;
9. use a reviewed controlled substitution and rollback drill equivalent to the
   v0.34 procedure.

## Rate-change/reset semantics

A `sampleRateDidChange()` notification that differs from the currently
prepared rate makes the existing bank stale.

The production implementation for roadmap item 2 must use a lock-free callback-
visible validity state. Once stale, EQ processing must fail closed until the
host completes the required non-realtime reset/recreate path and InlineEQ
publishes a bank prepared for the new rate.

The notification path may record/forward a small atomic state transition, but it
must not calculate coefficients or perform lifecycle work itself.

`setSampleRate()` must not silently retarget an already allocated/started
stream. The exact return/host-reset policy will be pinned and tested before that
method is changed.

## Stage-A acceptance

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
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS
SAMPLE_RATE_RUNTIME_STILL_96K_ONLY=PASS
~~~

Only after that build passes should the manual read-only capability probe be run.
