# v0.38 headroom-claim successor build evidence

Status: **accepted canonical; build and Yamaha 96/64 live regression PASS**

Date: 2026-12-05

## Source and environment

Owner clean-built the isolated v0.38 successor from repository HEAD:

~~~text
a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
~~~

Environment reported by the build:

~~~text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-headroom-claim-x64
~~~

Accepted canonical v0.37 remained registered before the build:

~~~text
InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
INLINEEQ_V037_STATE=ACCEPTED_V037
INLINEEQ_V037_SWITCH_STATUS=PASS
~~~

## Build isolation

Pre-build isolation gates passed:

~~~text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V038_BUILD_BACKEND_IDLE=PASS
V038_BUILD_CANONICAL_PATH_ISOLATION=PASS
~~~

Self-registration remained disabled and the successor DLL name remained
distinct:

~~~text
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_NAME=InlineEQ ASIO
CANONICAL_ASIO_IDENTITY_BUILD=PASS
~~~

## Headroom-claim gates

The new semantic claim gates passed:

~~~text
HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS
HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS
HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS
HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000
HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000
HEADROOM_CLAIM_SOURCE_CONTRACT=PASS
HEADROOM_CLAIM_UI_LABEL=PASS
HEADROOM_CLAIM_CONTRACT=PASS
~~~

The DT770 reference remained unchanged:

~~~text
headroom_filterPeakDb=5.500000
headroom_presetPreampDb=-5.800000
headroom_modeledPeakDb=-0.300000
headroom_modeledHeadroomDb=0.300000
headroom_recommendedPreampDb=-5.800000
headroom_recommendedHeadroomDb=0.300000
HEADROOM_REFERENCE_MATCH=PASS
~~~

Therefore v0.38 changes the claim/wording boundary, not the existing headroom
mathematics.

## Inherited deterministic gates

All inherited gates completed successfully, including:

~~~text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
MULTIRATE_HEADROOM_TESTS=PASS
RESPONSE_CURVE_TESTS=PASS
HEADROOM_TESTS=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
BYPASS_CLIENT_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
BACKEND_PANEL_LIFETIME_TESTS=PASS
BACKEND_INSTANCE_GUARD_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS
SAMPLE_RATE_RECONFIGURATION_MODEL=PASS
BUFFER_SIZE_CONTRACT_TESTS=PASS
SAMPLE_FORMAT_ADAPTER_TESTS=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
PREVIEW_CONTROL_LOGIC=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
~~~

## Build warnings

The build completed with warning classes already present in prior accepted
successor builds, including aligned-structure padding (C4324), duplicate
`WIN32_LEAN_AND_MEAN` definition (C4005), constant probe condition (C4127),
unused control-panel parameter (C4100), DEF DESCRIPTION ignored (LNK4017), and
COM export PRIVATE suggestions (LNK4104).

No compile, link, deterministic-probe or isolation gate failed.

## Pinned candidate identity

The complete build ended with `Build succeeded.`.

Pinned candidate:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

This exact binary is the only v0.38 live candidate.

## Controlled live tooling

Tooling added after the runtime build does not alter the pinned DLL:

~~~text
tools/Switch-InlineEqV038Candidate.ps1
tools/Validate-InlineEqV038StreamConfig.ps1
tools/Validate-InlineEqV038Shutdown.ps1
~~~

The switch tool pins accepted v0.37 and candidate v0.38 by exact byte count and
SHA-256, changes only canonical x64 `InprocServer32`, audits registration
before/after mutation, requires the backend ownership mutex to be idle, and
automatically restores accepted v0.37 if candidate substitution fails.

## Live-tool preflight — PASS

Owner pulled repository HEAD
`9ec0e2b5ea774af41d5b3c809d3a2416f1b629e4` and parsed all three
candidate-scoped PowerShell tools successfully:

~~~text
POWERSHELL_PARSE_PASS=.\tools\Switch-InlineEqV038Candidate.ps1
POWERSHELL_PARSE_PASS=.\tools\Validate-InlineEqV038StreamConfig.ps1
POWERSHELL_PARSE_PASS=.\tools\Validate-InlineEqV038Shutdown.ps1
V038_LIVE_TOOL_PARSER_GATE=PASS
~~~

The non-mutating Status action verified the exact accepted/candidate identities
and the current registration state:

~~~text
ACCEPTED_V037_BYTES=261120
ACCEPTED_V037_SHA256=D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
CANDIDATE_V038_BYTES=261120
CANDIDATE_V038_SHA256=89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
INLINEEQ_V038_STATE=ACCEPTED_V037
INLINEEQ_V038_SWITCH_STATUS=PASS
~~~

This closes the parser/status preflight. No registry mutation occurred.

## Controlled Yamaha live regression — PASS

Owner pulled repository HEAD
`457981353b32265d17ac3bb83f15fad004ca9f9d` before the live run.

Controlled substitution from accepted v0.37 passed both registration audits:

~~~text
V038_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V038_CANDIDATE_SUBSTITUTION=PASS
~~~

Registry64 pointed to the exact v0.38 candidate; Registry32 remained empty and
`STALE_REGISTRATION_COUNT=0`.

At Yamaha Steinberg USB ASIO 96 kHz / 64 samples:

~~~text
V038_RUNTIME_SAMPLE_RATE=96000
V038_RUNTIME_BUFFER_SIZE=64
V038_RUNTIME_SAMPLE_TYPE=18
V038_RUNTIME_FILTER_MODE=EQUALIZER_APO_RBJ_Q
V038_RUNTIME_CALLBACK_COUNT=369608
V038_RUNTIME_CALLBACK_MAXIMUM_US=536
V038_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=80.4
V038_RUNTIME_DEADLINE_US=666.667
V038_RUNTIME_DEADLINE_MISSES=0
V038_PREPARED_LOG_MATCH=PASS
V038_STREAM_CONFIG=PASS
~~~

The maximum 536-us callback remained below the 666.667-us block deadline.
The 80.4% maximum observed load is retained as a single-session maximum
observation, not a CPU distribution.

Owner manual confirmation during the same stream:

~~~text
Modeled DSP headroom visible: PASS
audio clean: PASS
EQ OFF/ON: PASS
Listen preview/restore: PASS
Apply: PASS
Hardware Panel: PASS
~~~

The owner explicitly noted that headroom analysis was already present in prior
builds. v0.38 therefore changes claim precision and user-visible terminology,
not the underlying headroom calculation.

After normal host shutdown:

~~~text
V038_POST_STOP_CALLBACK_COUNT=567762
V038_POST_STOP_MAXIMUM_LOAD_PERCENT=80.4
V038_POST_STOP_DEADLINE_MISSES=0
V038_STOP_RC=0
V038_STOP_BRIDGE_FAULT_CODE=0
V038_STOP_BRIDGE_FAULT_COUNT=0
V038_DISPOSE_BUFFERS_RC=0
V038_DISPOSE_BRIDGE_FAULT_CODE=0
V038_DISPOSE_BRIDGE_FAULT_COUNT=0
V038_CLEAN_STOP_DISPOSE=PASS
V038_LIVE_REGRESSION_SHUTDOWN=PASS
~~~

## Result

Phase 5 step 4 is complete. The exact v0.38 artifact is accepted canonical:

~~~text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

v0.37 is immediate rollback/recovery. Phase 5 step 5, additional real-ASIO
device validation, is now active.
