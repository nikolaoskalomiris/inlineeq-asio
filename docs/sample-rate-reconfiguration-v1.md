# Sample-rate / buffer-size reconfiguration contract v1

Status: **accepted; backend-driven v0.35 is canonical development runtime**

Date: 2026-12-05

## Purpose

InlineEQ must behave as a transparent ASIO proxy with respect to stream
configuration. It must not invent a private sample-rate or block-size whitelist.
The selected ASIO backend remains authoritative for which configurations exist.

The current successor source is
`production/phase5-sample-rate-v0.35/`.

## Capability contract

### Sample rate

For any finite positive ASIO sample rate:

1. `canSampleRate()` delegates to the selected backend.
2. `setSampleRate()` delegates to the selected backend.
3. A successful changed-rate request invalidates the currently prepared
   coefficient bank.
4. New coefficients/headroom/telemetry are prepared only at the non-realtime
   `createBuffers()` lifecycle boundary using the backend's actual rate.
5. The active preset still fails closed if any filter center is at or above
   Nyquist for that actual rate.

InlineEQ therefore does not claim that every numeric rate exists. It claims that
it does not reject a valid rate merely because that rate was absent from an
InlineEQ list.

The six established Yamaha/reference rates remain qualification points:

```text
44100, 48000, 88200, 96000, 176400, 192000
```

They are not a runtime whitelist.

### Buffer size

ASIO has no `canBufferSize()` call. The backend reports
`minSize`, `maxSize`, `preferredSize` and `granularity` through
`getBufferSize()`, while the host ultimately requests a concrete block length
through `createBuffers()`.

InlineEQ forwards the backend's `getBufferSize()` result unchanged and keeps
its DSP/shadow/deadline paths parameterized by the host-requested positive
`bufferSize`. The backend's `createBuffers()` result is authoritative for
whether that concrete size is accepted.

The historic thirteen sizes remain regression references:

```text
4096, 3072, 2048, 1536, 1024, 768, 512, 384, 256, 192, 128, 96, 64
```

Observed sizes outside that list, including 32 samples on Yamaha, are valid
backend extensions when the backend successfully creates them.

## Realtime safety invariants

1. No coefficient calculation, allocation, registry/filesystem I/O, mutex,
   wait, GUI work or blocking IPC is performed in the audio callback.
2. A prepared parameter bank is valid only for the sample rate at which it was
   created.
3. A changed/invalid sample-rate notification atomically invalidates processing
   until a new bank is prepared outside realtime.
4. If invalidation is detected during commit, the block is replaced by dry
   audio and IIR state is reset before completion.
5. Buffer storage is allocated/resized only outside realtime during
   `createBuffers()` / disposal.
6. Unsupported sample format/layout/preset-Nyquist combinations fail closed.

## Realtime sample-rate representation

The backend-driven successor stores the prepared ASIO sample rate as the exact
64-bit `double` bit representation in a lock-free `uint64_t` atomic. This
avoids normalizing the rate to a predefined integer list and supports rates such
as pull-up/pull-down values.

Same-rate notifications use the established 0.01-Hz tolerance. The callback
still sees only lock-free atomic state.

## ASIO buffer constraint classification

The offline capability helper classifies backend-reported constraints as:

- `min == max`: fixed current size;
- `granularity == -1`: powers of two from min through max;
- positive granularity: regular step from min;
- ranged `granularity == 0`: `UNKNOWN` rather than guessed.

This classifier is diagnostic only. It never substitutes its opinion for the
backend's actual `createBuffers()` result.

## Qualification strategy

Universal support cannot be proven by enumerating every rate/size Cartesian
pair. The acceptance model is:

- deterministic tests prove there is no InlineEQ numeric whitelist and that
  arbitrary positive rates/sizes flow through the generic paths;
- per-backend capability probing records backend constraints;
- live tests cover representative boundaries and irregular values;
- device-specific exceptions are added only when evidence shows a backend needs
  one.

For a new backend, cover at minimum the lowest exposed stable size, highest
exposed size, one irregular/non-power-of-two size when available, representative
rates across its range, live EQ, exact RuntimeStatus values, and zero deadline
misses.

## Current Yamaha evidence

The accepted canonical development runtime is:

```text
source build commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

After correcting the Windows-endpoint bypass, owner listening confirms live EQ
at all six Yamaha rates.

Formal validator PASS results with zero deadline misses include:

```text
96000/64, 96000/96, 96000/128, 96000/192, 96000/256
44100/32, 44100/64, 44100/96
88200/192
176400/384
192000/384
```

The attempted 44100/48 check was blocked by the old PowerShell validator list
before RuntimeStatus was read; it is not evidence of runtime rejection.

## Successor source state

Commit `3f6cd12df8a1a9b8a94df6956cfd1fc335e14d5f` stages:

- backend-driven sample-rate delegation;
- arbitrary positive buffer-size validation tooling;
- exact-rate lock-free realtime gate storage;
- qualification/reference classifications instead of capability whitelists;
- build-source gates that reject reintroduction of a fixed sample-rate list.

That staged source was subsequently clean-built and accepted as the ACB44E... canonical v0.35 runtime described above.

## Controlled rollout

Before building the successor, rollback the currently registered candidate to
accepted v0.33 so the registered DLL path is not overwritten in place.

Then:

1. clean-build v0.35 with the pinned ASIO SDK;
2. require all deterministic/build gates to pass;
3. capture the new DLL byte count and SHA256;
4. update the controlled switch tool to pin that exact identity;
5. substitute the candidate through the audited `InprocServer32` switch;
6. rerun the inherited 96-kHz/64 baseline;
7. run representative Yamaha boundary/irregular configurations;
8. preserve clean stop/dispose telemetry;
9. rollback if any failure-policy condition occurs.

Expected successor build markers include:

```text
SAMPLE_RATE_BACKEND_DRIVEN_POLICY=PASS
SAMPLE_RATE_REALTIME_GATE=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_BACKEND_DRIVEN_POLICY=PASS
BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS
STREAM_CONFIGURATION_QUALIFICATION_REFERENCE_MATRIX=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_RATE_RUNTIME_BACKEND_DRIVEN=PASS
SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
```


## Post-acceptance canonical promotion

The Candidate/Rollback switch is a development validation mechanism, not a
permanent runtime requirement.

When the backend-driven successor has:

- passed the complete clean build gate;
- been hash/size pinned;
- passed inherited 96-kHz/64 regression;
- passed representative backend-driven rate/buffer validation;
- passed live EQ/control-panel and clean stop/dispose checks;

then perform an explicit canonical promotion. The accepted successor remains
the registered `InlineEQ ASIO` runtime across normal restarts and reboots.
The previously accepted runtime is retained only as a rollback/recovery
artifact.

After promotion, ordinary use must not require
`Switch-InlineEqV035Candidate.ps1 -Action Candidate`. Further development
must occur in a new distinct successor artifact so an in-use canonical DLL is
never rebuilt/overwritten in place. Phase 4 later formalizes this promotion,
upgrade and rollback model in the installer.


## Current promotion frontier

The ACB44E... / 255488-byte backend-driven successor has now passed:

- complete deterministic/build gates;
- inherited 96-kHz/64-sample runtime baseline;
- owner-confirmed panel/EQ regression;
- representative 44.1-kHz/32-sample backend-extension validation;
- representative 88.2-kHz/64-sample validation;
- representative 192-kHz/128-sample high-rate/low-buffer validation;
- zero callback deadline misses at every formal live point.

Canonical promotion is complete. The final stopped session had clean
`stop rc=0`, clean `disposeBuffers rc=0`, zero callback-bridge faults and a
nonzero callback count. It accumulated one deadline miss after the controlled
performance checks; this is retained as diagnostic telemetry rather than a
lifecycle failure. Controlled acceptance points independently required and
reported zero deadline misses.

The next compatibility frontier is sample-format generalization beyond the
currently accepted `ASIOSTInt32LSB` selected-output path.
