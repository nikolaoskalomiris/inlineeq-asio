# InlineEQ ASIO v0.35 stream-configuration discovery successor

Status: **unregistered successor; multi-rate runtime implementation active**

This directory inherits the live-accepted v0.34 callback-completion bridge and
starts Phase 5 sample-rate and buffer-size hardening without changing the registered runtime.

Accepted rollback runtime remains:

~~~text
production/phase3-listen-bypass-v0.33
InlineEqAsioProxy.dll
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
~~~

Accepted v0.34 candidate evidence remains documented separately. v0.35 does not
modify that snapshot.

Initial v0.35 boundary:

- output DLL name is `InlineEqAsioProxyV035.dll`;
- `DllRegisterServer` and `DllUnregisterServer` remain source-disabled and
  return `E_ACCESSDENIED`;
- build output uses `build-sample-rate-x64`;
- the runtime now accepts the validated target set
  `44.1/48/88.2/96/176.4/192 kHz`, while `canSampleRate()` still requires the
  selected backend to report support; all other rates fail closed;
- buffer length remains runtime-variable in the inherited DSP path; v0.35 now
  pins the required product target set:
  `4096, 3072, 2048, 1536, 1024, 768, 512, 384, 256, 192, 128, 96, 64`;
- `InlineEqSampleRateReconfigurationProbe.exe` verifies the target-rate policy,
  lifecycle model and lock-free realtime stale-rate gate;
- `InlineEqBufferSizeContractProbe.exe` verifies the 13 required block sizes
  and the 6-rate x 13-size target matrix without loading a driver;
- `InlineEqSampleRateCapabilityProbe.exe` is a manual read-only backend probe:
  it queries `canSampleRate()` plus `getBufferSize()` constraints and never
  calls `setSampleRate()`, `start()`, `createBuffers()`, or
  `controlPanel()`.

Canonical contract:
`../../docs/sample-rate-reconfiguration-v1.md`.

Build:

~~~powershell
.\build.ps1 -AsioSdkDir "<ASIO SDK root>"
~~~

The build must pass every inherited deterministic gate plus:

~~~text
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
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

Successful backend `setSampleRate()` calls and backend
`sampleRateDidChange()` notifications invalidate the currently prepared EQ
bank when the rate changes. Subsequent callback commits dry-bypass until the
host performs its normal reset/dispose/recreate lifecycle and InlineEQ prepares
coefficients/headroom/telemetry at the new actual rate.

No registration action is part of this build.
