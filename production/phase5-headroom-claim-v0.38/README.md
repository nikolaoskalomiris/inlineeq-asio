# InlineEQ ASIO v0.38 headroom-claim successor

Status: **build-only successor source; owner clean build pending**

Phase 5 step 3 is closed. This successor is now unblocked for the deterministic
owner build described below. Accepted v0.37 must remain registered during the
build.

v0.38 is forked from accepted canonical v0.37. It changes claim semantics and
user-visible wording only; it does not change EQ mathematics or callback
processing.

Accepted canonical runtime, unchanged:

~~~text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

v0.38 output before owner build:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes UNKNOWN
SHA256 UNKNOWN
registration disabled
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

## Owner build

Close Potato/DAWs/other ASIO hosts for deterministic named-object isolation.
Leave accepted v0.37 registered.

From repository root:

~~~powershell
.\production\phase5-headroom-claim-v0.38\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
~~~

Do not switch registration before a complete successful build.

If the build passes, record exact V038 DLL bytes/SHA256 before authoring the
single live-regression substitution.

## Acceptance boundary

This successor makes the claim precise; it does not implement a true-peak
meter.

A successful deterministic build is followed by one Yamaha 96 kHz / 64-sample
regression because the proxy DLL identity is new.
