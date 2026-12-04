# InlineEQ ASIO v0.35 sample-rate discovery successor

Status: **unregistered build-only successor; capability discovery active**

This directory inherits the live-accepted v0.34 callback-completion bridge and
starts Phase 5 sample-rate hardening without changing the registered runtime.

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
- the realtime DSP runtime intentionally remains gated to exactly 96 kHz until
  backend capability evidence is captured and one additional rate is selected;
- `InlineEqSampleRateReconfigurationProbe.exe` is deterministic/model-only;
- `InlineEqSampleRateCapabilityProbe.exe` is a manual read-only backend probe:
  it queries `canSampleRate()` only and never calls `setSampleRate()`,
  `start()`, `createBuffers()`, or `controlPanel()`.

Canonical contract:
`../../docs/sample-rate-reconfiguration-v1.md`.

Build:

~~~powershell
.\build.ps1 -AsioSdkDir "<ASIO SDK root>"
~~~

The build must pass every inherited deterministic gate plus:

~~~text
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS
SAMPLE_RATE_RUNTIME_STILL_96K_ONLY=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

No registration action is part of this build.
