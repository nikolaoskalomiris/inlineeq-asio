# De-cramped filter-design evaluation v1

Status: **Design evaluation only; no runtime change yet**

Date: 2026-12-05

## Why this exists

InlineEQ's accepted mode is intentionally compatible with Equalizer APO's
Q-based RBJ/BLT biquads:

~~~text
EQUALIZER_APO_RBJ_Q
~~~

That mode is correct for compatibility but exhibits the known bilinear-transform
high-frequency bandwidth cramping near Nyquist.

A second mode may be useful for presets whose intended meaning is an
analog-like center frequency, gain and bandwidth/Q rather than exact Equalizer
APO response compatibility.

## Orfanidis approach

Sophocles J. Orfanidis' 1996/1997 prescribed-Nyquist-gain parametric-EQ design
adds the digital filter's Nyquist-frequency gain as an extra design degree of
freedom.

The conventional BLT peak EQ constrains the response at Nyquist to the same
reference gain as DC. Orfanidis instead chooses the Nyquist gain to match the
corresponding unwarped analog equalizer at fs/2, then solves the second-order
digital coefficients so that the digital response matches the intended analog
response at DC, center frequency, Nyquist, and the specified bandwidth.

The resulting filter is still a second-order IIR biquad.

## Realtime consequences

A de-cramped Orfanidis peaking filter does not inherently require:

- oversampling;
- an additional audio block;
- lookahead;
- FIR interpolation;
- added sample latency.

Coefficient preparation is more complicated, but InlineEQ already prepares
coefficients outside the realtime callback. Once prepared, realtime processing
remains the same five-coefficient biquad recurrence.

Therefore the expected realtime cost per sample is effectively the same class
as the existing RBJ mode.

## Important schema issue

The Orfanidis design is specified by center frequency, bandwidth and a
bandwidth gain level, whereas InlineEQ schema v1 stores:

~~~text
frequencyHz
gainDb
q
~~~

A new mode therefore needs an explicit, tested mapping from InlineEQ's Q
semantics to Orfanidis bandwidth semantics. That mapping is part of the public
filter contract and must not be guessed implicitly.

For a first evaluation, the natural target is the analog/RBJ half-gain
bandwidth convention, but this must be validated numerically against reference
responses before becoming product behavior.

## Compatibility rule

Do not replace the current mode.

Recommended product model:

~~~text
Equalizer APO compatible
    -> existing/imported presets
    -> exact current EQUALIZER_APO_RBJ_Q semantics

De-cramped / analog-matched
    -> explicit opt-in mode
    -> separately versioned preset/filter-design semantics
~~~

An Equalizer APO text import should continue to select compatibility mode unless
the user explicitly converts it.

## Expected advantages

- better preservation of intended high-frequency bandwidth near Nyquist;
- more similar analog-target response across 44.1/48/96/192 kHz;
- no additional signal-path latency;
- no need to change the existing callback processing structure;
- useful for manually designed EQs where the parameter values are intended as
  analog-like EQ specifications rather than Equalizer APO compatibility data.

## Expected disadvantages / risks

- it intentionally produces a different response from Equalizer APO near
  Nyquist;
- "more accurate" depends on the reference: it is more accurate to an
  analog-like target, but less accurate to a preset whose reference behavior is
  Equalizer APO;
- Q-to-bandwidth mapping must be specified rigorously;
- the 1997 prescribed-Nyquist-gain formulation is primarily a parametric
  peaking-EQ design; low/high shelving requires a separately justified design
  rather than pretending the same equations directly cover every shelf;
- extreme high-frequency, broad-Q and large-gain combinations require numeric
  domain/stability guards and fail-closed tests;
- response and phase change relative to the compatibility mode, so existing
  preset output cannot silently migrate.

## Relevance to the current DT770 preset

The canonical DT770 reference contains a 10 kHz peaking filter and a 10 kHz
high shelf.

The accepted RBJ audit metric

~~~text
sin(omega0) / omega0
~~~

for a 10 kHz center is approximately:

~~~text
44.1 kHz: 0.694
48 kHz:   0.738
96 kHz:   0.930
192 kHz:  0.982
~~~

This ratio is an indicator of the RBJ Q-alpha high-frequency warping, not a
direct dB error measurement.

Therefore a de-cramped design would matter substantially more at 44.1/48 kHz
than at the owner's normal 96 kHz monitoring rate.

The current DT770 preset is also an Equalizer-APO-compatible reference, so its
existing mode must remain available even if a de-cramped alternative is added.

## Evaluation gate

Before runtime implementation:

1. implement a standalone coefficient/reference probe only;
2. define the exact Q-to-bandwidth mapping;
3. compare RBJ and Orfanidis magnitude/phase responses over the six reference
   sample rates;
4. include the current DT770 10 kHz peak as a concrete case;
5. test boost/cut symmetry, finite coefficients and pole stability over bounded
   parameter sweeps;
6. identify a justified shelf strategy separately;
7. decide whether the first release benefits enough to justify a new runtime
   mode.

Only after those gates pass should a distinct successor runtime be created.

## True-peak is a separate problem

De-cramping concerns EQ coefficient design and does not require signal
oversampling.

True-peak metering estimates intersample waveform peaks and does require an
interpolation/oversampling analysis path. It should not be conflated with
de-cramped EQ design.

For InlineEQ monitoring, the current recommendation is:

- keep the audio path zero-additional-latency;
- keep the existing modeled DSP headroom calculation;
- do not add true-peak limiting/protection to the monitoring path;
- if true-peak metering is added later, run it as a side-channel telemetry
  feature whose display may lag without delaying audio.


## First offline peaking-filter probe

A standard-library-only reference tool now exists:

~~~text
tools/Analyze-Decramping-Orfanidis.py
~~~

It does not build or modify an ASIO proxy.

For each peaking filter it:

- converts RBJ Q to the corresponding analog/log-symmetric octave width;
- uses geometric-mean bandwidth gain (halfway in dB);
- evaluates Orfanidis Eq. (21) for prescribed Nyquist gain;
- uses Eq. (40) for the physical octave bandwidth;
- uses Eq. (41) for the prewarped octave-bandwidth approximation;
- evaluates the direct-form coefficients from Eqs. (16-20);
- checks requested center gain and digital pole stability.

The shelving filters remain explicitly out of scope.

### DT770 10 kHz case

For the source:

~~~text
PK 10000 Hz -6.0 dB Q 1.7
~~~

the analog/log-symmetric Q bandwidth is:

~~~text
target = 0.836862 octaves
~~~

Measured at the geometric-mean gain level (-3 dB):

| sample rate | current RBJ bandwidth | Orfanidis bandwidth |
| ---: | ---: | ---: |
| 44.1 kHz | 0.578756 oct | 0.794155 oct |
| 48 kHz | 0.614566 oct | 0.803043 oct |
| 96 kHz | 0.775928 oct | 0.830013 oct |
| 192 kHz | 0.821219 oct | 0.835223 oct |

The prescribed Orfanidis Nyquist gains for this -6 dB filter are approximately:

~~~text
44.1 kHz  -0.642733 dB
48 kHz    -0.514910 dB
96 kHz    -0.104360 dB
192 kHz   -0.024781 dB
~~~

The accepted RBJ peaking design returns to 0 dB at Nyquist.

Probe invariants over all seven DT770 peaking bands and the four rates above:

~~~text
ORFANIDIS_MAX_CENTER_GAIN_ERROR_DB < 1e-8
ORFANIDIS_MAX_POLE_MAGNITUDE < 1
ORFANIDIS_CENTER_GAIN=PASS
ORFANIDIS_STABILITY=PASS
ORFANIDIS_PEAK_PROBE=PASS
~~~

### Interpretation

**Confirmed:** prescribed-Nyquist de-cramping substantially preserves the
intended 10-kHz bandwidth better at 44.1/48 kHz.

**Confirmed:** at 96/192 kHz the accepted RBJ design is already much closer to
the analog/log-symmetric target.

**Confirmed:** adopting this design would intentionally change the response of
an Oratory/Equalizer-APO compatibility preset. It is not a bug fix for
\`EQUALIZER_APO_RBJ_Q\`.

**Unknown:** the correct product shelf design remains unresolved. Do not ship a
mode described as fully de-cramped while the high/low shelves still use an
unreviewed or inconsistent strategy.

## Release recommendation

Do not block release v1 on de-cramping.

Release v1 should preserve exact source-compatible RBJ semantics.

Continue the Orfanidis work as an explicit optional mode after a shelf design
and preset-mode/schema semantics are specified. The peaking-filter results are
strong enough to justify the future mode, but not strong enough to silently
change existing Oratory presets.
