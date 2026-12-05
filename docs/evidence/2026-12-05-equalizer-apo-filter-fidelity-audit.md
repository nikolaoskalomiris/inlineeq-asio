# Equalizer APO RBJ/Q compatibility and Nyquist-cramping audit

Date: 2026-12-05

Status: **source audit complete; v0.37 deterministic owner build pending**

## Purpose

Phase 5 step 3 requires InlineEQ to preserve its established Equalizer
APO-compatible filter semantics explicitly and to audit high-frequency/Nyquist
cramping without silently changing imported-preset behavior.

The accepted canonical runtime before this successor is:

~~~text
InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
~~~

v0.37 is isolated at:

~~~text
production/phase5-filter-fidelity-v0.37/
build-filter-fidelity-x64/
InlineEqAsioProxyV037.dll
~~~

## Pinned Equalizer APO source

The project contract already pinned:

~~~text
repository: PureLin/EqualizerAPO
commit: d8acbd795cc7792161653c4be437439c9a6c7562
path: filters/BiQuad.cpp
blob noted by project: 733a718d142f828fa1a37ba385632e8de1758aa1
~~~

The inspected constructor selects the Q branch when
`isBandwidthOrS == false`:

~~~text
A = 10^(gainDb / 40)
omega = 2*pi*frequency/sampleRate
alpha = sin(omega) / (2*Q)
beta = 2*sqrt(A)*alpha
~~~

For PEAKING, LOW_SHELF and HIGH_SHELF, the numerator/denominator equations in
the pinned source match the equations that existed independently in both
accepted InlineEQ runtime coefficient preparation and HeadroomAnalysis.

**Confirmed:** the current InlineEQ PK/LSC/HSC Q-based coefficient semantics
match the pinned Equalizer APO implementation for this parameterization.

## Drift risk discovered

Before v0.37, the same equations existed in two separately maintained places:

~~~text
YamahaA1InlineEQProxy.cpp::makeBiquad
HeadroomAnalysis.cpp::designBiquad
~~~

This could allow the realtime filter and UI/headroom model to diverge even
without an intentional mode change.

v0.37 introduces:

~~~text
src/FilterDesign.h
src/FilterDesign.cpp
Mode::EqualizerApoRbjQ
kCompatibilityMode
~~~

Both runtime preparation and HeadroomAnalysis now call the same
`InlineEqFilterDesign::design()` implementation.

No coefficient calculation moves into the callback.

## Pinned coefficient vectors

The v0.37 probe checks normalized coefficient vectors for representative PK,
LSC and HSC filters. Expected values are pinned with 1e-12 absolute tolerance.

### PK +6 dB / 1 kHz / Q=1 / 48 kHz

~~~text
b0 =  1.0439530869903351
b1 = -1.8953207239365961
b2 =  0.86772228475985658
a1 = -1.8953207239365961
a2 =  0.91167537175019153
~~~

### LSC +5.5 dB / 105 Hz / Q=0.71 / 96 kHz

~~~text
b0 =  1.0015398851015138
b1 = -1.9917225349180483
b2 =  0.99024720114230536
a1 = -1.9917376759335808
a2 =  0.9917719452282866
~~~

### HSC -4 dB / 10 kHz / Q=0.71 / 44.1 kHz

~~~text
b0 =  0.77882124200675973
b1 = -0.028723408526251038
b2 =  0.13535383398734302
a1 = -0.30447086091517883
a2 =  0.18992252838303053
~~~

### PK +6 dB / 20 kHz / Q=1 / 44.1 kHz

~~~text
b0 = 1.0920574521135327
b1 = 1.7381399917074474
b2 = 0.72295121298113385
a1 = 1.7381399917074474
a2 = 0.81500866509466652
~~~

## Nyquist-cramping audit

For the Q-form RBJ design:

~~~text
alpha = sin(omega0)/(2Q)
~~~

Relative to the low-frequency small-angle term `omega0/(2Q)`, the audit
ratio is:

~~~text
sin(omega0)/omega0
~~~

It approaches 1 far below Nyquist and approaches 0 as the center approaches
Nyquist.

Expected deterministic values:

~~~text
1 kHz / 48 kHz      ~0.997146657
10 kHz / 44.1 kHz   ~0.694402156
20 kHz / 44.1 kHz   ~0.101048857
20 kHz / 192 kHz    ~0.930118950
~~~

The probe also measures the +3 dB crossing bandwidth of the same
+6 dB / Q=1 peaking filter centered at 20 kHz:

~~~text
44.1 kHz sample rate:
  lower ~18770.258 Hz
  upper ~20777.443 Hz
  bandwidth ~2007.185 Hz

192 kHz sample rate:
  lower ~12638.388 Hz
  upper ~30696.242 Hz
  bandwidth ~18057.854 Hz
~~~

The same nominal filter is therefore more than eight times narrower by this
half-gain bandwidth metric when its center is close to Nyquist at 44.1 kHz.

**Confirmed:** high-frequency/Nyquist cramping is an inherent observable
property of the accepted compatibility design.

**Policy:** this is not a defect to be silently corrected. Equalizer APO import
semantics remain bound to `EqualizerApoRbjQ`. Any future de-cramped design
must use a different explicit mode and must not change existing imported
presets implicitly.

## v0.37 deterministic acceptance

`InlineEqFilterFidelityProbe.exe` must emit:

~~~text
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
~~~

The build script must additionally emit:

~~~text
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

All inherited v0.36 deterministic gates remain required.

## Evidence boundary

**Confirmed source comparison:** current Q-based PK/LSC/HSC equations match the
pinned Equalizer APO implementation.

**Confirmed source architecture:** v0.37 single-sources runtime and
headroom/response coefficient design through the named compatibility mode.

**Unknown until owner build:** MSVC compilation and deterministic probe output
for the complete v0.37 successor.

No de-cramped runtime mode is implemented in this stage.


## First owner MSVC build: probe identifier collision

Owner built repository HEAD:

~~~text
c4a262029cea6ea4777440750888a822ca08a29f
~~~

The PowerShell parser, backend-idle and canonical-path-isolation gates passed
before CMake/MSVC:

~~~text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V037_BUILD_BACKEND_IDLE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
~~~

The runtime proxy compiled and linked to
`InlineEqAsioProxyV037.dll`, but the complete build failed before the
deterministic fidelity probe could run.

First compiler errors:

~~~text
InlineEqFilterFidelityProbe.cpp(21,5): error C2062: type 'double' unexpected
InlineEqFilterFidelityProbe.cpp(24,1): error C2143: missing ';' before '{'
InlineEqFilterFidelityProbe.cpp(24,1): error C2447: '{': missing function header
~~~

Root cause:

~~~text
FilterDesign.h -> PresetLoader.h -> windows.h -> minwindef.h
#define near
~~~

The probe declared:

~~~text
bool near(double actual, double expected, ...)
~~~

After Windows preprocessing, the function identifier disappeared.

**Confirmed:** this failure is probe-only source hygiene. The owner transcript
shows the v0.37 proxy target itself linked, while CMake returned exit code 1
because the required probe target failed.

Fix:

~~~text
near(...) -> nearlyEqual(...)
~~~

No runtime/DSP/filter coefficient/callback/registration behavior changed.

**Acceptance rule:** the DLL emitted by this failed build is discarded as a
partial artifact. Do not record its hash as a candidate and do not substitute
it live. A complete clean owner rebuild must pass every deterministic gate
before v0.37 identity is pinned.
