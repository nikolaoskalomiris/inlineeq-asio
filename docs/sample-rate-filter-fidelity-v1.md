# Sample-rate / filter-fidelity contract v1

Status: **multi-rate Yamaha runtime validated; backend-driven successor source staged**

Date: 2026-12-05

## Current artifact boundary

The currently registered v0.35 diagnostic DLL is:

```text
bytes 256000
SHA256 9068E8BD610CA2A40EBA4C5A8D4186DFA819D22707E262192EBA368C6F3F3248
```

With Windows endpoint routing corrected, owner listening confirms InlineEQ EQ
operation at all six Yamaha rates: 44.1/48/88.2/96/176.4/192 kHz.

Commit `3f6cd12df8a1a9b8a94df6956cfd1fc335e14d5f` stages the next source
contract: valid positive sample rates are delegated to backend
`canSampleRate()` / `setSampleRate()` rather than rejected by an InlineEQ
whitelist. That source is not yet a built/registered artifact.

## Filter preparation at arbitrary backend rate

Coefficient design, headroom analysis, callback deadline telemetry and preset
validation are parameterized by the actual backend sample rate.

For every prepared stream:

- Nyquist is `sampleRate / 2`;
- each filter center must be strictly below Nyquist;
- coefficients are designed at the actual stream rate;
- the immutable parameter bank is published outside realtime;
- changed-rate notification invalidates the stale bank until recreation.

This makes backend-driven rates safe without claiming that every preset is
valid at every rate.

## Buffer-size independence

The DSP path has no exact-64-frame gate. The host-provided `bufferSize` drives
selected-pair shadow allocation, processing length, runtime-status block size
and callback deadline.

Backend support is authoritative. InlineEQ does not promise that a backend will
accept every numeric block length; it promises not to reject a positive block
length merely because it was absent from an InlineEQ list.

## Steady-state EQ peak / headroom analysis

`HeadroomAnalysis` evaluates the implemented digital cascade, including:

- DC and exact-Nyquist endpoints;
- a 32768-interval global logarithmic response scan;
- direct evaluation at filter centers;
- local log scans and iterative peak refinement;
- recommended preamp rounded in 0.1-dB steps;
- a 0.3-dB recommendation safety margin.

The runtime applies preset preamp before the biquad cascade and saturates final
floating-point output when converting to signed Int32.

**Confirmed claim:** this models steady-state digital magnitude-response
peaks/interactions and gives a digital sample-headroom recommendation.

**Not claimed:** this is not reconstructed intersample/true-peak protection.

## Equalizer APO compatibility and Nyquist cramping

InlineEQ intentionally retains the Equalizer-APO-compatible RBJ/BLT Q-based
peaking and shelf equations. This preserves imported preset semantics across
sample rates.

Pinned inspected Equalizer APO mirror:

```text
repository: PureLin/EqualizerAPO
commit: d8acbd795cc7792161653c4be437439c9a6c7562
filters/BiQuad.cpp blob: 733a718d142f828fa1a37ba385632e8de1758aa1
```

A future de-cramped/Orfanidis-style design would change filter semantics and
must therefore be exposed as a distinct mode rather than silently changing
Equalizer APO imports.

## Universal-ASIO scope boundary

Backend-driven rate and block length are necessary but not sufficient for a
future universal-ASIO claim.

The current selected-output DSP path is still validated for
`ASIOSTInt32LSB`. Additional ASIO sample representations require explicit
conversion/processing adapters and their own deterministic/live validation.

Therefore the current progression is:

1. finish backend-driven rate/block successor build and Yamaha regression;
2. generalize sample-format handling;
3. validate additional ASIO backends one at a time;
4. add device-specific exceptions only when evidence requires them.

No device-specific workaround should replace a generic ASIO behavior unless a
backend demonstrates a concrete incompatibility.
