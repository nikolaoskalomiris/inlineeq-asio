# v0.37 filter-fidelity successor owner build

Date: 2026-12-05

Status: **accepted canonical runtime; automated and manual Yamaha acceptance PASS**

## Source/build identity

Owner source HEAD used for the successful clean rebuild:

~~~text
98522d404005ac7fc84bb3c44081614b3b62ba24
~~~

Build command:

~~~powershell
.\production\phase5-filter-fidelity-v0.37\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
~~~

Environment reported by CMake/MSBuild:

~~~text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-filter-fidelity-x64
~~~

Pre-build isolation gates:

~~~text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
~~~

## Filter-fidelity gates

The corrected owner rebuild compiled the new fidelity probe and passed:

~~~text
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
RBJ_Q_ALPHA_WARP_1K_48K=0.997146657
RBJ_Q_ALPHA_WARP_10K_44K1=0.694402156
RBJ_Q_ALPHA_WARP_20K_44K1=0.101048857
RBJ_Q_ALPHA_WARP_20K_192K=0.930118950
RBJ_PK_20K_44K1_HALF_GAIN_LOWER_HZ=18770.258
RBJ_PK_20K_44K1_HALF_GAIN_UPPER_HZ=20777.443
RBJ_PK_20K_44K1_HALF_GAIN_BANDWIDTH_HZ=2007.185
RBJ_PK_20K_192K_HALF_GAIN_LOWER_HZ=12638.388
RBJ_PK_20K_192K_HALF_GAIN_UPPER_HZ=30696.242
RBJ_PK_20K_192K_HALF_GAIN_BANDWIDTH_HZ=18057.854
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
~~~

All inherited v0.36 deterministic gates also remained PASS, including callback
completion, backend-driven sample rate and buffer policy, sample-format
adapters, accepted Int32LSB fast path, preview/bypass/control services and
registration-disable/distinct-DLL identity gates.

Final build markers:

~~~text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
PROXY_SHA256=D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
~~~

## Pinned v0.37 DLL

~~~text
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

This identity is pinned by:

~~~text
tools/Switch-InlineEqV037Candidate.ps1
~~~

The accepted rollback target remains canonical v0.36:

~~~text
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
~~~

## Build warnings

The build retained existing/non-fatal MSVC alignment and macro warnings plus
module-definition DESCRIPTION/PRIVATE export hints. The proxy and fidelity
probe both linked, all deterministic gates ran, and the script completed with
`Build succeeded.`.

No warning is currently linked to a correctness failure in this bounded step.

## Acceptance boundary

This successful build proves:

- the runtime and HeadroomAnalysis now consume the same named
  `EqualizerApoRbjQ` coefficient designer;
- pinned coefficient vectors remain stable;
- the documented Nyquist-cramping audit is deterministic;
- no de-cramped mode is introduced;
- all inherited v0.36 deterministic/runtime-source gates still pass;
- registration remains disabled and the DLL has a distinct identity.

It does **not** yet prove realtime equivalence with accepted v0.36.

## Next controlled gate

With all ASIO users closed:

1. run `tools/Switch-InlineEqV037Candidate.ps1 -Action Status`;
2. require `INLINEEQ_V037_STATE=ACCEPTED_V036`;
3. from elevated 64-bit PowerShell run `-Action Candidate`;
4. require the registration audit to point exactly to the pinned v0.37 DLL;
5. start only the accepted Yamaha topology at 96 kHz / 64 samples;
6. run `tools/Validate-InlineEqV037StreamConfig.ps1`;
7. require runtime sample type 18, zero deadline misses and prepared
   `filterMode=EQUALIZER_APO_RBJ_Q`;
8. verify clean playback, audible EQ, EQ OFF/ON, Listen preview/restore, Apply
   and Hardware Panel;
9. close the ASIO host/stream and run
   `tools/Validate-InlineEqV037Shutdown.ps1`;
10. require clean stop/dispose and zero callback-bridge faults;
11. if any primary gate fails, close ASIO users and run
    `Switch-InlineEqV037Candidate.ps1 -Action Rollback` to accepted v0.36.

Do not promote v0.37 canonically before this live-equivalence gate passes.


## Yamaha 96/64 live-equivalence and promotion result

The exact pinned v0.37 artifact was substituted from accepted v0.36 after a
read-only status check confirmed the expected starting state.

Registration:

~~~text
V037_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V037_CANDIDATE_SUBSTITUTION=PASS
~~~

Active stream:

~~~text
V037_RUNTIME_SAMPLE_RATE=96000
V037_RUNTIME_BUFFER_SIZE=64
V037_RUNTIME_SAMPLE_TYPE=18
V037_RUNTIME_FILTER_MODE=EQUALIZER_APO_RBJ_Q
V037_RUNTIME_CALLBACK_COUNT=70268
V037_RUNTIME_CALLBACK_MAXIMUM_US=318.6
V037_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=47.79
V037_RUNTIME_DEADLINE_US=666.667
V037_RUNTIME_DEADLINE_MISSES=0
V037_PREPARED_LOG_MATCH=PASS
V037_STREAM_CONFIG=PASS
~~~

Owner exercised the v0.37 control panel and reported the inherited controls
good.

Post-stop:

~~~text
V037_POST_STOP_CALLBACK_COUNT=198201
V037_POST_STOP_MAXIMUM_LOAD_PERCENT=47.79
V037_POST_STOP_DEADLINE_MISSES=0
V037_POST_STOP_DEADLINE_MISS_CLASSIFICATION=ZERO
V037_STOP_RC=0
V037_STOP_BRIDGE_FAULT_CODE=0
V037_STOP_BRIDGE_FAULT_COUNT=0
V037_DISPOSE_BUFFERS_RC=0
V037_DISPOSE_BRIDGE_FAULT_CODE=0
V037_DISPOSE_BRIDGE_FAULT_COUNT=0
V037_CLEAN_STOP_DISPOSE=PASS
V037_LIVE_REGRESSION_SHUTDOWN=PASS
~~~

### Timing comparison

~~~text
v0.35 accepted 96/64 maximum load: 50.28%
v0.36 accepted 96/64 maximum load: 72.71%
v0.37 accepted 96/64 maximum load: 47.79%
~~~

These are maximum observed callback loads, not distributions. The v0.37 gate
shows no timing regression under the acceptance criterion: zero deadline misses
through 198201 callbacks.

## Promotion

The exact D34D43... / 261120-byte v0.37 artifact is accepted as the canonical
development runtime. v0.36 is retained as immediate rollback/recovery.

Phase 5 step 3 is closed. The next ordered item is precise clipping/headroom
claim definition.


## Manual-control acceptance closure

The earlier correction above was appropriate while the owner observation was
missing. The owner has now explicitly confirmed that the already-recorded v0.37
live session passed all four required inherited behaviors:

~~~text
EQ OFF/ON: PASS
Listen preview/restore: PASS
Apply: PASS
Hardware Panel: PASS
~~~

No rebuild or repeat timing sweep was required because this confirmation applies
to the same exact D34D43... / 261120-byte v0.37 artifact and live session whose
automated runtime/lifecycle evidence is recorded above.

Current state:

~~~text
registered runtime: v0.37 accepted canonical
rollback/recovery runtime: v0.36
automated runtime/lifecycle gate: PASS
manual control-behavior gate: PASS
Phase 5 step 3: CLOSED
~~~

The next ordered item is Phase 5 step 4, the isolated v0.38 headroom-claim
successor.
