# v0.36 PCM sample-format successor owner build

Date: 2026-12-05

Status: **owner clean build PASS; controlled live regression pending**

## Source/build identity

Owner source HEAD used for the successful build:

```text
1885abfac136df09403f18881a45b7fb5d0fb05b
```

Build command:

```powershell
.\production\phase5-sample-format-v0.36\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

Environment reported by CMake/MSBuild:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-sample-format-x64
```

The build-side backend-idle gate passed before CMake:

```text
V036_BUILD_BACKEND_IDLE=PASS
```

## New sample-format gates

All deterministic v0.36 sample-format gates passed:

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

Inherited callback-completion, sample-rate, buffer-size, preset/headroom,
control-panel, bypass, preview and registration-disable gates also passed.

Canonical source/build identity gates:

```text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

## Pinned v0.36 DLL

```text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

This identity is pinned by:

```text
tools/Switch-InlineEqV036Candidate.ps1
```

The accepted rollback target for this controlled experiment is the canonical
v0.35 runtime, not v0.33:

```text
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
```

## Build warnings

The build emitted inherited/non-fatal MSVC alignment/macro warnings and the
existing module-definition warnings for DESCRIPTION/PRIVATE export hints.
No compile or link error occurred and the v0.36 proxy DLL linked successfully.

These warnings are not evidence of sample-format acceptance failure; they remain
ordinary build hygiene unless later evidence connects one to runtime behavior.

## Acceptance boundary

This build proves:

- MSVC compilation against the owner's pinned ASIO SDK;
- exact ASIO sample-type enum assertions;
- deterministic conversion/byte-layout tests for all eighteen implemented PCM
  representations;
- DSD fail-closed behavior;
- source integration of the generic PCM path;
- preservation of the accepted Int32LSB fast path;
- inherited deterministic/runtime-source gates.

It does **not** yet prove:

- live Yamaha 96 kHz / 64-sample regression;
- callback timing margin of v0.36 on the accepted Yamaha topology;
- real-driver operation for any non-Int32LSB PCM representation.

## Next controlled gate

With all ASIO users closed:

1. run `tools/Switch-InlineEqV036Candidate.ps1 -Action Status`;
2. require state `ACCEPTED_V035`;
3. from elevated 64-bit PowerShell run `-Action Candidate`;
4. audit exact v0.36 registration;
5. start only the accepted Yamaha topology at 96 kHz / 64 samples;
6. require RuntimeStatus `sampleType=18`, nonzero callbacks and zero deadline
   misses using `tools/Validate-InlineEqV036StreamConfig.ps1`;
7. verify audible EQ, bypass OFF/ON, Listen preview/restore, Apply and Hardware
   Panel;
8. close the ASIO host/stream and run
   `tools/Validate-InlineEqV036Shutdown.ps1`; require clean stop/dispose and
   zero callback-bridge faults;
9. if any primary gate fails, close ASIO users and run `-Action Rollback` to
   the pinned accepted v0.35 runtime.

Do not promote v0.36 canonically before this live gate passes.


## Yamaha 96/64 live regression and promotion result

Controlled substitution from accepted v0.35 to the pinned v0.36 artifact passed:

```text
V036_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V036_CANDIDATE_SUBSTITUTION=PASS
```

The canonical x64 `InprocServer32` changed to:

```text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

Active Yamaha regression at 96 kHz / 64 samples:

```text
V036_RUNTIME_SAMPLE_RATE=96000
V036_RUNTIME_BUFFER_SIZE=64
V036_RUNTIME_SAMPLE_TYPE=18
V036_RUNTIME_CALLBACK_COUNT=41672
V036_RUNTIME_CALLBACK_MAXIMUM_US=484.7
V036_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=72.71
V036_RUNTIME_DEADLINE_US=666.667
V036_RUNTIME_DEADLINE_MISSES=0
V036_PREPARED_LOG_MATCH=PASS
V036_STREAM_CONFIG=PASS
```

Owner reported the panel/EQ interaction as good, including the inherited
control surface exercised against the v0.36 runtime.

Post-stop lifecycle validation:

```text
V036_POST_STOP_CALLBACK_COUNT=181011
V036_POST_STOP_MAXIMUM_LOAD_PERCENT=72.71
V036_POST_STOP_DEADLINE_MISSES=0
V036_POST_STOP_DEADLINE_MISS_CLASSIFICATION=ZERO
V036_STOP_RC=0
V036_STOP_BRIDGE_FAULT_CODE=0
V036_STOP_BRIDGE_FAULT_COUNT=0
V036_DISPOSE_BUFFERS_RC=0
V036_DISPOSE_BRIDGE_FAULT_CODE=0
V036_DISPOSE_BRIDGE_FAULT_COUNT=0
V036_CLEAN_STOP_DISPOSE=PASS
V036_LIVE_REGRESSION_SHUTDOWN=PASS
```

### Timing observation

The accepted v0.35 96/64 baseline previously measured a maximum callback load
of 50.28%. The v0.36 run measured 72.71%.

**Confirmed:** v0.36 completed 181011 callbacks with zero deadline misses and
clean stop/dispose.

**Strongly supported:** the higher maximum is a real observed loss of peak
timing headroom for this run, but does not establish a steady-state CPU-cost
increase by itself because the telemetry is a maximum, not a distribution.

**Unknown:** how much of the 50.28% -> 72.71% maximum difference is persistent
v0.36 processing overhead versus ordinary Windows scheduling/jitter.

The release deadline requirement remains unchanged. Any later evidence of
misses or worsening margin must trigger optimization rather than acceptance
threshold relaxation.

## Promotion

The exact C3A948... v0.36 artifact is accepted as the canonical development
runtime. Normal startup/reboot leaves it registered. v0.35 remains the
immediate rollback/recovery artifact.

Deterministic conversion evidence covers all eighteen implemented PCM formats.
Real-driver evidence in this acceptance event covers Yamaha sample type 18
(`ASIOSTInt32LSB`) only.
