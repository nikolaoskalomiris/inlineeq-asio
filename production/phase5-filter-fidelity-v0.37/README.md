# InlineEQ ASIO v0.37 filter-fidelity successor

Status: **controlled candidate; automated live gates PASS, owner control-behavior confirmation pending**

v0.37 is forked from the accepted canonical v0.36 PCM runtime. It exists in a
distinct tree, build directory and DLL identity so the registered v0.36
artifact is not rebuilt or overwritten in place.

Accepted canonical runtime, unchanged:

~~~text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
~~~

Pinned owner-built v0.37 candidate:

~~~text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
registration disabled except controlled InprocServer32 substitution
~~~

## Scope

This successor implements Phase 5 step 3 without changing preset semantics.

The accepted runtime and HeadroomAnalysis previously duplicated the same
Q-based RBJ/BLT coefficient equations. v0.37 replaces those two implementations
with one shared module:

~~~text
src/FilterDesign.h
src/FilterDesign.cpp
~~~

The accepted behavior is now named explicitly:

~~~text
InlineEqFilterDesign::Mode::EqualizerApoRbjQ
InlineEqFilterDesign::kCompatibilityMode
modeName = EQUALIZER_APO_RBJ_Q
~~~

No de-cramped mode is introduced in v0.37.

## Equalizer APO compatibility contract

Pinned reference already established by the repository:

~~~text
repository: PureLin/EqualizerAPO
commit: d8acbd795cc7792161653c4be437439c9a6c7562
path: filters/BiQuad.cpp
~~~

For InlineEQ's PK/LSC/HSC schema, parameters are Q-based rather than BW/S:

~~~text
A = 10^(gainDb / 40)
omega = 2*pi*frequency/sampleRate
alpha = sin(omega)/(2*Q)
beta = 2*sqrt(A)*alpha
~~~

The normalized PK, low-shelf and high-shelf coefficient equations match the
pinned Equalizer APO implementation.

The same shared designer is now used by:

- initial runtime parameter-bank preparation;
- live Apply;
- Listen preview;
- HeadroomAnalysis steady-state peak analysis;
- response-curve calculation.

Coefficient work remains outside the audio callback.

## Nyquist-cramping audit

The compatibility mode deliberately retains BLT/Q high-frequency cramping.

The deterministic audit uses:

~~~text
alpha warp ratio = sin(omega0)/omega0
~~~

Representative expected values:

~~~text
1 kHz / 48 kHz      ~0.997146657
10 kHz / 44.1 kHz   ~0.694402156
20 kHz / 44.1 kHz   ~0.101048857
20 kHz / 192 kHz    ~0.930118950
~~~

For a +6 dB / Q=1 peaking filter centered at 20 kHz, the +3 dB crossing
bandwidth is approximately:

~~~text
44.1 kHz sample rate:  2007.185 Hz
192 kHz sample rate:  18057.854 Hz
~~~

This is evidence of cramping, not a request to alter compatibility behavior.

Any future de-cramped/Orfanidis-style implementation must use a distinct mode
and must not silently change Equalizer APO imports.

Detailed evidence:

~~~text
../../docs/evidence/2026-12-05-equalizer-apo-filter-fidelity-audit.md
~~~

## Deterministic probe

`InlineEqFilterFidelityProbe.exe` checks:

- explicit compatibility-mode identity;
- pinned PK/LSC/HSC normalized coefficient vectors;
- invalid input/mode fail-closed behavior;
- Q-alpha warp ratios;
- high-frequency half-gain bandwidth compression.

Expected markers:

~~~text
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
~~~

All inherited v0.36 deterministic gates remain required.

## Artifact isolation

v0.37 builds only to:

~~~text
build-filter-fidelity-x64
InlineEqAsioProxyV037.dll
~~~

The build script verifies:

~~~text
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
~~~

The second gate refuses to rebuild if the v0.37 output path is ever the
currently registered canonical DLL. Future development after v0.37 acceptance
must therefore fork another successor artifact.

Self-registration and local register/unregister scripts remain fail-closed.

## First owner build result

Owner built source HEAD:

~~~text
c4a262029cea6ea4777440750888a822ca08a29f
~~~

Pre-build isolation gates passed:

~~~text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
~~~

MSVC compiled and linked the v0.37 proxy itself, but the overall build failed
because `InlineEqFilterFidelityProbe.cpp` used a helper named `near`.

Windows `minwindef.h` defines the legacy pseudo-modifier macro:

~~~text
#define near
~~~

so the declaration `bool near(double actual, ...)` was preprocessed into
invalid C++ and MSVC reported C2062/C2143/C2447 at the first parameter/body.

The fix renames that probe-only helper to `nearlyEqual`. No runtime,
coefficient, callback, registration, DSP or ABI logic changes.

The linked DLL from the failed build is **not** a candidate and must not be
pinned or substituted because the complete deterministic build gate did not
finish.

## Successful owner rebuild

The corrected clean rebuild from
`98522d404005ac7fc84bb3c44081614b3b62ba24` passed every inherited v0.36
gate plus every filter-fidelity gate and completed with `Build succeeded.`.

Pinned identity:

~~~text
InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

Controlled live tooling:

~~~text
../../tools/Switch-InlineEqV037Candidate.ps1
../../tools/Validate-InlineEqV037StreamConfig.ps1
../../tools/Validate-InlineEqV037Shutdown.ps1
~~~

## Acceptance status

The automated Yamaha inherited-equivalence gate passed at 96 kHz / 64 samples:

~~~text
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
callbackCount=70268
maxCallbackUs=318.6
maxLoadPct=47.79
deadlineMisses=0
postStopCallbackCount=198201
stop rc=0
disposeBuffers rc=0
bridgeFaultCode/count=0
~~~

The owner transcript shows the v0.37 control panel executable was launched, but
does not explicitly confirm the required manual behaviors:

~~~text
EQ OFF/ON
Listen preview/restore
Apply
Hardware Panel
~~~

Until the owner confirms those behaviors, v0.37 remains a controlled candidate.
v0.36 remains the accepted canonical/rollback runtime.

No de-cramped runtime mode exists in v0.37. `EQUALIZER_APO_RBJ_Q` remains
the explicit compatibility behavior.
