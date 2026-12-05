# InlineEQ ASIO v0.38 headroom-claim successor

Status: **accepted canonical development runtime**

Phase 5 step 3 is closed. The deterministic v0.38 build and bounded Yamaha
96/64 live regression both passed. The exact artifact below is now canonical;
v0.37 is the immediate rollback/recovery runtime.

v0.38 is forked from accepted canonical v0.37. It changes claim semantics and
user-visible wording only; it does not change EQ mathematics or callback
processing.

Previous accepted runtime / current rollback:

~~~text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

Accepted owner-built v0.38 runtime:

~~~text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
registration disabled except controlled InprocServer32 substitution
~~~

## Scope

The current headroom model is explicitly defined as:

~~~text
STEADY_STATE_DIGITAL_MAGNITUDE_RESPONSE
~~~

It is not a true-peak or intersample-peak guarantee.

Source constants:

~~~text
ClaimScope::SteadyStateDigitalMagnitudeResponse
kProvidesTruePeakGuarantee = false
kProvidesIntersamplePeakGuarantee = false
kRecommendedSafetyMarginDb = 0.3
kRecommendedPreampStepDb = 0.1
~~~

The control-panel label changes from:

~~~text
Headroom:
~~~

to:

~~~text
Modeled DSP headroom:
~~~

No filter coefficient, headroom calculation, recommended-preamp calculation,
sample-format path, callback bridge, preset schema or realtime behavior is
changed.

Detailed contract:

~~~text
../../docs/headroom-clipping-claim-v1.md
~~~

## Deterministic markers

The existing headroom probe now additionally emits:

~~~text
HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS
HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS
HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS
HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000
HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000
~~~

Build-time source/UI gates:

~~~text
HEADROOM_CLAIM_SOURCE_CONTRACT=PASS
HEADROOM_CLAIM_UI_LABEL=PASS
HEADROOM_CLAIM_CONTRACT=PASS
~~~

All inherited v0.37 deterministic gates remain required.

## Artifact isolation

~~~text
build-headroom-claim-x64
InlineEqAsioProxyV038.dll
InlineEQ_ASIO_Phase5_v0_38.log
~~~

Registration/unregistration scripts remain fail-closed.

The build refuses to rebuild its own V038 path if that path is ever canonical.

## Owner build result

The clean owner build from
`a7dd14da8d53c428f0ed7011bafd83da5c59f4d5` passed every inherited
v0.37 deterministic gate plus all headroom-claim gates and completed with
`Build succeeded.`.

Pinned identity:

~~~text
InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

Detailed evidence:

~~~text
../../docs/evidence/2026-12-05-v038-headroom-claim-build.md
~~~

Controlled live tooling:

~~~text
../../tools/Switch-InlineEqV038Candidate.ps1
../../tools/Validate-InlineEqV038StreamConfig.ps1
../../tools/Validate-InlineEqV038Shutdown.ps1
~~~

v0.38 is now canonical. `tools/Switch-InlineEqV038Candidate.ps1` retains its
historical filename but now treats v0.38 as accepted, v0.37 as rollback, and
supports controlled Restore/Rollback transitions that mutate only canonical x64
`InprocServer32`.

## Acceptance boundary

This successor makes the claim precise; it does not implement a true-peak
meter.

The required Yamaha 96 kHz / 64-sample regression passed. Live validation
reported 369608 callbacks, 536 us maximum callback time, 80.4% maximum observed
load and zero deadline misses. After normal shutdown, 567762 callbacks had been
processed with zero misses, clean stop/dispose and zero bridge faults.

The owner confirmed clean audio, visible `Modeled DSP headroom`, correct EQ
OFF/ON, Listen preview/restore, Apply and Hardware Panel behavior.

The headroom calculation itself already existed before v0.38; this successor
makes its claim precise and changes the UI wording. It does not introduce a new
headroom algorithm or true-peak meter.
