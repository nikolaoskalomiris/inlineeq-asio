# v1.0.2 phase 4A deterministic PCM fidelity evidence

Date: 2026-12-08

Status: **DETERMINISTIC WINDOWS PASS**

Source branch: `dev/v1.0.2-pcm-fidelity`

Source head:

```text
7e981c9a9228cde784d90acc9c281ec52688a50e
```

Owner Windows build used the pinned local Steinberg ASIO SDK path and completed
successfully with deep callback diagnostics OFF.

## Build mode

```text
INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS=OFF
-- InlineEQ deep callback diagnostics: OFF
PowerShell parser gate: PASS
Build succeeded.
```

## Existing sample-format contract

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
```

## Full deterministic fidelity matrix

```text
PCM_FIDELITY_DESCRIPTOR_MATRIX=PASS

PCM_FIDELITY_INTEGER_REFERENCE_CASES=115066
PCM_FIDELITY_INTEGER_REFERENCE=PASS

PCM_FIDELITY_INTEGER_IDENTITY_CASES=917602
PCM_FIDELITY_INTEGER_IDENTITY=PASS

PCM_FIDELITY_FLOAT_REFERENCE_CASES=32840
PCM_FIDELITY_FLOAT_REFERENCE=PASS

PCM_FIDELITY_FLOAT_IDENTITY_CASES=262196
PCM_FIDELITY_FLOAT_IDENTITY=PASS

PCM_FIDELITY_INT32_FAST_PATH_CASES=327701
PCM_FIDELITY_INT32_FAST_PATH_EQUIVALENCE=PASS

PCM_FIDELITY_ENDIAN_SYMMETRY_CASES=36864
PCM_FIDELITY_ENDIAN_SYMMETRY=PASS

PCM_FIDELITY_NONFINITE_POLICY=PASS
PCM_FIDELITY_DSD_FAIL_CLOSED=PASS
PCM_FIDELITY_ADAPTER_NOOP_GUARDS=PASS
PCM_FIDELITY_FULL_MATRIX=PASS
PCM_FIDELITY_REGRESSION=PASS
```

## Runtime/source fidelity gates

```text
SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS
PCM_RAW_COPY_BYPASS_FAILSAFE_SOURCE=PASS
SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS
PCM_FIDELITY_INT32_FAST_PATH_SHARED_CODEC=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
```

The raw-copy source gate proves that the selected-output bypass and stale-rate
fail-safe blocks use raw `memcpy` and do not route through PCM decode/encode.

## Candidate artifact

```text
InlineEqAsioProxyV101.dll
bytes: 275968
SHA256: 006520FC057075FE36B92F577C5F9BFD42DB5FD8315675A2072B101ADD77B053
```

## Interpretation

**Confirmed:** all eighteen accepted ASIO 2.3 PCM descriptors remain present.

**Confirmed:** the independent deterministic reference model agrees with the
adapter for dense signed-integer vectors across ordinary and right-aligned
integer representations.

**Confirmed:** canonical valid integer decode -> encode preserves PCM bytes for
the tested code-point sets.

**Confirmed:** finite Float32 / Float64 identity vectors preserve their exact
finite bit patterns, including signed zero and subnormal cases exercised by the
probe.

**Confirmed:** the exact realtime Int32LSB codec used by the callback is
equivalent to the generic PCM adapter across 327,701 deterministic decode /
encode cases.

**Confirmed:** non-finite PCM policy, DSD fail-closed behavior, endian symmetry
and invalid/no-op guards pass.

**Confirmed:** raw bypass and stale-rate fail-safe transport remain byte-copy
paths rather than decode/re-encode paths.

**Confirmed:** no PCM representation was intentionally removed or narrowed by
Phase 4A.

## Remaining gate

The deterministic matrix does not by itself prove a live backend has no
realtime regression.

Remaining owner gate:

- reversible candidate substitution;
- UR22mkII / Yamaha Steinberg USB ASIO;
- 96 kHz / 64 samples;
- working DT770 preset;
- clean audio;
- 10-second callback attribution;
- zero new deadline misses;
- zero state resets;
- no material commit-time regression relative to accepted Phase-3 baseline;
- exact installed-DLL restore PASS.

Real-driver behavior for non-Int32LSB sample types remains device-evidence
scoped.
