# Headroom / clipping claim contract v1

Status: **v0.38 accepted canonical; Phase 5 step 4 complete**

Date: 2026-12-05

Phase 5 step 3 is closed. The v0.38 clean build and bounded Yamaha live
regression both passed, and the exact 89BBB5... artifact is now the accepted
canonical development runtime. v0.37 is the immediate rollback target.

## Purpose

InlineEQ exposes headroom analysis in the control panel and uses the same
analysis to derive a recommended preamp value. This contract defines exactly
what those values mean and, equally important, what they do not mean.

The accepted canonical runtime before this successor is:

~~~text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

v0.38 is isolated and pinned at:

~~~text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

## Claim scope

The headroom model is:

~~~text
STEADY_STATE_DIGITAL_MAGNITUDE_RESPONSE
~~~

It evaluates the steady-state complex frequency response of the prepared EQ
biquad cascade at the active/reference sample rate.

For the filter cascade:

~~~text
filterPeakDb = max_f 20*log10(|H_total(e^jw)|)
~~~

The preset preamp is then added:

~~~text
modeledPeakDb = presetPreampDb + filterPeakDb
modeledHeadroomDb = -modeledPeakDb
~~~

The result is a digital sample-domain frequency-response margin relative to
0 dBFS.

## Recommended preamp

If the filter cascade has no positive steady-state gain peak:

~~~text
recommendedPreampDb = 0 dB
~~~

Otherwise InlineEQ uses:

~~~text
requiredAttenuationDb =
    filterPeakDb + 0.3 dB safety margin

recommendedPreampDb =
    negative attenuation rounded outward to 0.1 dB steps
~~~

Current public constants:

~~~text
kRecommendedSafetyMarginDb = 0.3
kRecommendedPreampStepDb = 0.1
~~~

The resulting:

~~~text
recommendedHeadroomDb =
    -(recommendedPreampDb + filterPeakDb)
~~~

is still a steady-state digital magnitude-response margin.

## Explicit non-claims

InlineEQ's current headroom analysis does **not**:

- oversample an audio waveform;
- reconstruct a band-limited continuous-time waveform;
- estimate intersample peaks;
- implement ITU-R BS.1770 / EBU-style true-peak measurement;
- inspect actual program material;
- predict DAC/reconstruction-filter analog output peak;
- guarantee that arbitrary program material cannot clip after reconstruction.

Therefore:

~~~text
kProvidesTruePeakGuarantee = false
kProvidesIntersamplePeakGuarantee = false
~~~

A positive modeled DSP headroom value is **not** a true-peak guarantee.

## Why the current model is still useful

For a linear time-invariant EQ cascade, the model accurately characterizes the
steady-state sinusoidal magnitude gain of the implemented digital filters at
the selected sample rate.

It is useful for:

- detecting positive gain introduced by filter interactions;
- quantifying the preset's sample-domain steady-state margin;
- recommending conservative preamp attenuation for those filter-response
  peaks;
- keeping the UI/headroom recommendation consistent with the exact prepared
  filter design.

It must not be presented as stronger than that.

## UI wording

The accepted v0.37 control panel used:

~~~text
Headroom: X dB
~~~

That wording is too broad for the actual model.

v0.38 changes the user-visible label to:

~~~text
Modeled DSP headroom: X dB
~~~

This is a terminology correction only. It does not change headroom math,
filter coefficients, preamp calculation, callback processing or preset schema.

## Source contract

v0.38 encodes the scope in `HeadroomAnalysis.h`:

~~~text
ClaimScope::SteadyStateDigitalMagnitudeResponse
kClaimScope
kProvidesTruePeakGuarantee = false
kProvidesIntersamplePeakGuarantee = false
kRecommendedSafetyMarginDb = 0.3
kRecommendedPreampStepDb = 0.1
~~~

`AnalysisResult` field comments explicitly define:

- `filterPeakDb`;
- `modeledPeakDb`;
- `modeledHeadroomDb`;
- `recommendedPreampDb`;
- `recommendedHeadroomDb`.

## Deterministic acceptance

The inherited headroom self-test must emit:

~~~text
HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS
HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS
HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS
HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000
HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000
~~~

Existing headroom/reference gates remain required:

~~~text
MULTIRATE_HEADROOM_TESTS=PASS
RESPONSE_CURVE_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
~~~

The v0.38 build source gates must additionally emit:

~~~text
HEADROOM_CLAIM_SOURCE_CONTRACT=PASS
HEADROOM_CLAIM_UI_LABEL=PASS
HEADROOM_CLAIM_CONTRACT=PASS
V038_BUILD_BACKEND_IDLE=PASS
V038_BUILD_CANONICAL_PATH_ISOLATION=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

All inherited v0.37 deterministic gates remain required.

## Artifact isolation

v0.38 builds only to:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/
InlineEqAsioProxyV038.dll
~~~

Accepted v0.37 remained registered during the build. After the bounded live
regression passed, the exact pinned v0.38 artifact became canonical.

Subsequent source development must fork a new successor rather than rebuild the
registered v0.38 output path.

## Acceptance boundary

The clean v0.38 build proved the claim constants, probe markers and UI wording
are coherent while inherited DSP behavior remained covered by the existing
deterministic gates.

The bounded Yamaha Steinberg USB ASIO regression at 96 kHz / 64 samples then
passed with sample type 18, `EQUALIZER_APO_RBJ_Q`, zero deadline misses,
clean audio, correct control-panel behavior, clean stop/dispose and zero
callback-bridge faults.

The owner explicitly confirmed that the headroom display already existed in
earlier builds. v0.38 therefore represents a claim/terminology correction, not
a new headroom feature or DSP algorithm.

The accepted canonical artifact is:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

No true-peak implementation is added in v0.38.
