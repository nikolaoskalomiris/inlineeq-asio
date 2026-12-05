# Sample-rate / filter-fidelity contract v1

Status: **v0.38 accepted canonical runtime; UR22mkII release hardening active**

Date: 2026-12-05

## Current accepted runtime

The accepted canonical runtime is:

~~~text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

v0.38 has accepted Yamaha Steinberg USB ASIO / UR22mkII live evidence at
96 kHz / 64 samples with sample type 18, explicit
`EQUALIZER_APO_RBJ_Q`, zero deadline misses, clean controls and clean
stop/dispose. v0.37 is immediate rollback/recovery.

The deterministic sample-format adapters remain broader than the available
real-driver evidence: all implemented PCM representations are covered by
probes, while real hardware evidence currently remains Yamaha type 18.

## Backend-driven stream configuration

InlineEQ product capability is not defined by a fixed sample-rate or buffer-size
whitelist.

For every stream:

- any finite positive sample rate is delegated to the selected backend;
- any positive buffer length accepted by backend buffer creation may be
  processed;
- the established six Yamaha rates and historical buffer sizes remain
  qualification references, not product capability limits;
- callback deadline telemetry is calculated from the actual
  `bufferSize/sampleRate`;
- stream recreation prepares new shadow storage and telemetry outside realtime.

## Sample-rate reconfiguration

Coefficient design, headroom analysis and stale-bank protection use the actual
backend rate.

For every prepared stream:

- Nyquist is `sampleRate / 2`;
- every filter center must be strictly below Nyquist;
- coefficients are prepared at the actual stream rate;
- the immutable parameter bank is published outside realtime;
- changed-rate notification invalidates the stale bank until recreation;
- stale-rate callback blocks fail dry rather than run mismatched coefficients.

## Explicit Equalizer APO compatibility mode

Phase 5 step 3 preserves the existing filter semantics rather than silently
changing them.

Pinned compatibility reference:

~~~text
repository: PureLin/EqualizerAPO
commit: d8acbd795cc7792161653c4be437439c9a6c7562
path: filters/BiQuad.cpp
project-pinned blob: 733a718d142f828fa1a37ba385632e8de1758aa1
~~~

For InlineEQ schema PK/LSC/HSC filters, the accepted parameterization is
Q-based:

~~~text
A = 10^(gainDb / 40)
omega = 2*pi*frequency/sampleRate
alpha = sin(omega)/(2*Q)
beta = 2*sqrt(A)*alpha
~~~

The normalized peaking, low-shelf and high-shelf coefficient equations match
the pinned Equalizer APO source.

v0.37 names this behavior:

~~~text
InlineEqFilterDesign::Mode::EqualizerApoRbjQ
InlineEqFilterDesign::kCompatibilityMode
~~~

Existing presets/imports continue to mean this compatibility mode.

## Single-source coefficient design

Before v0.37, runtime preparation and HeadroomAnalysis had separate copies of
the same coefficient formulas.

v0.37 centralizes them in:

~~~text
production/phase5-filter-fidelity-v0.37/src/FilterDesign.h
production/phase5-filter-fidelity-v0.37/src/FilterDesign.cpp
~~~

The shared designer is consumed by:

- initial runtime preparation;
- live Apply;
- Listen preview;
- headroom analysis;
- response-curve calculation.

This keeps the UI/headroom model and realtime prepared coefficients on the same
mode/equations.

No coefficient calculation occurs in the audio callback.

## Nyquist cramping

The Equalizer-APO-compatible Q/RBJ/BLT mode exhibits high-frequency cramping.

For the Q alpha term:

~~~text
alpha = sin(omega0)/(2Q)
~~~

the ratio relative to its low-frequency small-angle approximation is:

~~~text
sin(omega0)/omega0
~~~

Representative deterministic values:

~~~text
1 kHz / 48 kHz      ~0.997146657
10 kHz / 44.1 kHz   ~0.694402156
20 kHz / 44.1 kHz   ~0.101048857
20 kHz / 192 kHz    ~0.930118950
~~~

For a +6 dB / Q=1 peaking filter centered at 20 kHz, the +3 dB crossing
bandwidth is approximately:

~~~text
44.1 kHz sample rate: ~2007.185 Hz
192 kHz sample rate: ~18057.854 Hz
~~~

**Confirmed:** cramping is an observable property of the compatibility mode.

**Policy:** preserve it for Equalizer APO compatibility. A future
de-cramped/Orfanidis-style design must be exposed as a distinct mode and must
not silently change imported preset semantics.

Detailed source/evidence record:

~~~text
docs/evidence/2026-12-05-equalizer-apo-filter-fidelity-audit.md
~~~

## Steady-state EQ peak / headroom analysis

HeadroomAnalysis evaluates the implemented digital cascade, including:

- DC and exact-Nyquist endpoints;
- a 32768-interval global logarithmic response scan;
- direct evaluation at filter centers;
- local log scans and iterative peak refinement;
- recommended preamp rounded in 0.1-dB steps;
- a 0.3-dB recommendation safety margin.

The runtime applies preset preamp before the biquad cascade.

**Confirmed claim:** this models steady-state digital magnitude-response
peaks/interactions and gives a digital sample-headroom recommendation.

**Not claimed:** this is not reconstructed intersample/true-peak protection.


Accepted v0.37 live equivalence:

~~~text
96 kHz / 64 samples
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
maxLoadPct=47.79
deadlineMisses=0
postStopCallbackCount=198201
stop/dispose rc=0
bridgeFaultCount=0
~~~

The headroom terms in this contract are explicitly **modeled steady-state
digital sample headroom** terms. They must not be presented as a true-peak,
intersample-peak or DAC-output guarantee.

Phase 5 step 4 is implemented in the separate v0.38 source successor. The
normative claim contract is:

~~~text
docs/headroom-clipping-claim-v1.md
~~~

v0.38 changes the user-visible label to `Modeled DSP headroom` and encodes
the non-true-peak/non-intersample claim in `HeadroomAnalysis.h` without
changing the analysis mathematics.

## v0.37 build gate

v0.37 is a distinct build-only successor:

~~~text
production/phase5-filter-fidelity-v0.37/
build-filter-fidelity-x64/
InlineEqAsioProxyV037.dll
~~~

It must emit:

~~~text
FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS
FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS
FILTER_DESIGN_FAIL_CLOSED=PASS
FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS
FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS
FILTER_FIDELITY_PROBE_TESTS=PASS
FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS
V037_BUILD_CANONICAL_PATH_ISOLATION=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

All inherited v0.36 deterministic gates remain required.

v0.37 self-registration remains disabled. The successful owner build is pinned:

~~~text
source build commit 98522d404005ac7fc84bb3c44081614b3b62ba24
production/phase5-filter-fidelity-v0.37/build-filter-fidelity-x64/Release/InlineEqAsioProxyV037.dll
bytes 261120
SHA256 D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE
~~~

Controlled substitution/validation tooling pins accepted v0.36 as rollback and
requires prepared runtime `filterMode=EQUALIZER_APO_RBJ_Q`.

## Universal-ASIO scope boundary

Backend-driven rate/block handling and deterministic PCM format adapters are
necessary but not sufficient for a universal-ASIO claim.

Current real-driver evidence:

~~~text
Yamaha Steinberg USB ASIO
sample type 18 / ASIOSTInt32LSB
~~~

Additional devices/sample representations must be validated one backend at a
time.

Do not add device-specific workarounds without concrete evidence of a backend
incompatibility.


## v0.37 acceptance boundary closed

Automated Yamaha 96/64 validation passed with
`filterMode=EQUALIZER_APO_RBJ_Q`, zero deadline misses and clean shutdown.

The owner subsequently confirmed that EQ OFF/ON, Listen preview/restore, Apply
and Hardware Panel all behaved correctly during the same v0.37 live session.
The exact D34D43... / 261120-byte artifact is therefore the accepted canonical
development runtime, with v0.36 retained as immediate rollback/recovery.

Phase 5 step 3 is closed. The separate v0.38 headroom-claim successor
completed its deterministic owner build and bounded Yamaha 96/64 live
regression. The exact 261120-byte artifact with SHA256
`89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D`
is now the accepted canonical development runtime, with v0.37 retained as
immediate rollback/recovery. Phase 5 step 4 is complete.
