# Automatic headroom calculation v1

Status: **Phase 2 canonical contract**

This document defines the Phase 2 step-4 headroom calculation for the
schema-v1 EQ model.

The calculation is intentionally separate from preset parsing and from the
realtime callback.

## What is calculated

For an actual runtime sample rate, InlineEQ evaluates the magnitude response of
the ordered PK / LSC / HSC cascade using the same Q-form biquad equations as
the production DSP.

The analyzed interval is the complete digital band:

```text
0 Hz through Nyquist, inclusive
```

The result contains:

- `filterPeakDb`: maximum modeled magnitude of the filter cascade without
  preamp;
- `peakFrequencyHz`: frequency at that maximum;
- `presetPreampDb`: schema-v1 `preampDb` exactly as supplied;
- `modeledPeakDb = filterPeakDb + presetPreampDb`;
- `modeledHeadroomDb = -modeledPeakDb`;
- `recommendedPreampDb`: automatic attenuation recommendation;
- `recommendedHeadroomDb`: modeled headroom if that recommendation were used.

Positive `modeledHeadroomDb` means the modeled steady-state magnitude response
stays below 0 dBFS by that amount. Negative means the modeled response exceeds
0 dBFS.

## Recommendation policy

The automatic recommendation does **not** add gain.

If the filter-only peak is not positive:

```text
recommendedPreampDb = 0.0 dB
```

If the filter-only peak is positive, the recommendation targets an additional
0.3 dB modeled safety margin:

```text
required attenuation = filterPeakDb + 0.3 dB
```

The attenuation is rounded outward to the next 0.1 dB step so rounding cannot
reduce the target margin.

Sub-nanodB response residues (absolute value <= 1e-9 dB) are normalized to
0 dB before recommendation logic. This prevents floating-point noise around an
exact unity response from creating a false attenuation recommendation; it is
many orders of magnitude below the public 0.1 dB recommendation resolution.

Example:

```text
filterPeakDb = +5.50 dB
recommendedPreampDb = -5.8 dB
recommendedHeadroomDb = +0.30 dB
```

The existing schema-v1 `preampDb` remains authoritative. Phase 2 step 4
calculates and reports the recommendation; it does not silently replace the
preset value.

## Numerical method

The analyzer:

1. validates the schema-v1 preset and actual runtime sample rate;
2. rejects any filter whose center frequency is at or above runtime Nyquist;
3. designs each biquad with the production PK / LSC / HSC Q equations;
4. evaluates DC and Nyquist explicitly;
5. scans a deterministic logarithmic full-band grid;
6. refines sampled local maxima in log-frequency;
7. additionally scans/refines a local window around every filter center,
   including extremely low center frequencies outside the global grid floor.

The calculation runs off the realtime thread. No response scan, allocation,
complex arithmetic, logarithm, or recommendation rounding is permitted in the
audio callback.

## Interpretation boundary

This is a **modeled frequency-response headroom** calculation. It is not a
mathematical proof that every possible full-scale time-domain waveform can
never create a larger intermediate/sample peak. IIR phase and transient
behavior can produce sample-domain peaks not captured by a steady-state
magnitude-response maximum.

The final Int32 saturation boundary therefore remains a safety guard.

## DT770 reference

The earlier prototype evidence described the combined filter peak as "about
+5.44 dB". That was an approximate response result.

For the actual production biquad equations at 96 kHz, evaluating the complete
digital interval including DC yields:

```text
filterPeakDb = +5.500000 dB
peakFrequencyHz = 0
presetPreampDb = -5.800000 dB
modeledPeakDb = -0.300000 dB
modeledHeadroomDb = +0.300000 dB
recommendedPreampDb = -5.800000 dB
```

The +5.5 dB DC value is consistent with the positive 5.5 dB low-shelf
asymptote. It supersedes the older approximate +5.44 dB figure for deterministic
Phase-2 headroom calculations; it does not change the validated preset or audio
transfer function.
