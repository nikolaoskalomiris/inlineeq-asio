# InlineEQ ASIO v0.35 backend-driven stream-configuration runtime

Status: **accepted canonical development runtime**

Accepted canonical runtime:

~~~text
source build commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
~~~

Rollback/recovery runtime:

~~~text
production/phase3-listen-bypass-v0.33/build-x64/Release/InlineEqAsioProxy.dll
bytes 252928
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
~~~

The accepted v0.35 artifact passed the complete deterministic build gates,
96-kHz/64-sample inherited regression, owner-confirmed control-panel/EQ
regression, and representative backend-driven Yamaha validation at 44.1/32,
88.2/64 and 192/128. It remains registered as the normal `InlineEQ ASIO`
runtime; no Candidate switch is required for ordinary use or reboot.

The historical `tools/Switch-InlineEqV035Candidate.ps1` file is retained only
for status, emergency rollback to v0.33, or restoration of accepted v0.35 after
such a rollback. `Candidate` is a compatibility alias for `Restore`.

## Current source contract

- output DLL name remains `InlineEqAsioProxyV035.dll`;
- `DllRegisterServer` and `DllUnregisterServer` remain source-disabled and
  return `E_ACCESSDENIED`;
- build output uses `build-sample-rate-x64`;
- sample-rate capability is backend-driven: every finite positive rate is
  delegated to the selected backend's `canSampleRate()` / `setSampleRate()`;
- the six established rates
  `44.1/48/88.2/96/176.4/192 kHz` are qualification references, not a
  runtime whitelist;
- buffer length is runtime-variable; any positive block length successfully
  created by the selected backend may be processed;
- the thirteen historical sizes
  `4096, 3072, 2048, 1536, 1024, 768, 512, 384, 256, 192, 128, 96, 64`
  remain qualification references, not product capability limits;
- the realtime stale-rate guard stores the backend's actual sample rate in
  lock-free 64-bit state and fails closed on a changed/stale prepared bank;
- preset Nyquist validation remains fail-closed at the actual stream rate;
- the selected output pair still requires the currently implemented
  `ASIOSTInt32LSB` sample representation.

`InlineEqSampleRateReconfigurationProbe.exe` verifies backend-driven
sample-rate policy, lifecycle state and realtime stale-rate behavior.

`InlineEqBufferSizeContractProbe.exe` verifies generic positive-size policy,
ASIO constraint classification and the retained qualification reference matrix.

`InlineEqSampleRateCapabilityProbe.exe` is a read-only backend probe. It
queries `getSampleRate()`, `getBufferSize()`, `getChannels()` and
`canSampleRate()` for qualification reference rates; it does not call
`setSampleRate()`, `start()`, `createBuffers()` or `controlPanel()`.

Canonical contract:
`../../docs/sample-rate-reconfiguration-v1.md`.

## Owner build

Established local ASIO SDK subset:

~~~text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
~~~

From the repository root:

~~~powershell
.\production\phase5-sample-rate-v0.35\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
~~~

The build must pass every inherited deterministic gate plus the current
stream-configuration gates:

~~~text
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
BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS
MULTIRATE_HEADROOM_TESTS=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

No registration action is part of the build.

## Accepted lifecycle

The accepted v0.35 runtime is the steady-state development runtime. The historical switch tool is not part of normal startup or reboot.

For each unaccepted successor artifact:

1. keep the accepted canonical runtime registered;
2. build the successor while it is unregistered;
3. capture and pin the successor DLL byte count/SHA256;
4. use the controlled Candidate/Rollback harness only for bounded live
   validation.

After a successor closes its Phase 5 acceptance gates, perform a distinct
**canonical promotion** step. The accepted successor then remains the canonical
registered runtime; normal startup/reboot does not require a Candidate switch.
The old accepted runtime is retained only as rollback/recovery evidence. Future
development proceeds in a new distinct successor artifact rather than
repeatedly rebuilding the canonical registered DLL in place.

Final installed-file ownership and upgrade/uninstall automation remain Phase 4
installer/lifecycle work.
