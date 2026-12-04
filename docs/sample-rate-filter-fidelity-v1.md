# Sample-rate / filter-fidelity contract v1

Status: **future production capability contract; current runtime remains
validated only at 96 kHz**

This document records the current supported boundary and the requirements for
future sample-rate generalization. It does not authorize changing the validated
Phase 3 realtime runtime while the native control-panel step is active.

## Current runtime sample-rate boundary

**Confirmed:** the current production proxy delegates ASIO
`canSampleRate()`, `getSampleRate()` and `setSampleRate()` to the selected
backend, but EQ processing itself remains explicitly gated to exactly 96 kHz.

At `createBuffers()`, the proxy reads the backend's current sample rate and
passes it to `preparePresetEq()`. That function rejects any rate differing
from 96000 Hz by more than 0.01 Hz with:

```text
InlineEQ validated runtime requires exactly 96 kHz
```

Filter centers are also required to be strictly below the runtime Nyquist
frequency.

**Confirmed:** the backend `sampleRateDidChange` callback is currently
forwarded to the ASIO host. InlineEQ does not rebuild or publish a new
coefficient bank inside that callback.

Therefore:

- 96 kHz is the only currently supported/validated EQ runtime rate;
- changing the Yamaha rate to a different value must not be described as
  dynamically supported today;
- the current implementation fails closed when buffers are recreated at a
  non-96-kHz rate rather than silently processing with knowingly unsupported
  coefficients.

The ASIO 2.1 callback contract describes `sampleRateDidChange` as notification
of a detected rate change and `kAsioResetRequest` as the normal mechanism for
driver reconfiguration such as sample-rate changes. Future InlineEQ support
must follow a non-realtime reset/recreate/reprepare path rather than perform
coefficient work in the audio callback.

Reference:
https://github.com/kxproject/kx-audio-driver/blob/master/asio_sdk/asio.h

## Sample-rate-aware services already present

**Confirmed:** the reusable response/headroom service is parameterized by
sample rate rather than hard-coded to 96 kHz.

For a requested rate it:

- computes Nyquist as `sampleRate / 2`;
- rejects any filter center at or above Nyquist;
- designs coefficients at that sample rate;
- evaluates the response through exact Nyquist.

This is useful groundwork but does not itself make the realtime proxy
multi-rate.

## Required buffer-size target

InlineEQ must validate the following block sizes in addition to its sample-rate
work:

~~~text
4096, 3072, 2048, 1536, 1024, 768, 512, 384, 256, 192, 128, 96, 64
~~~

**Confirmed:** the current callback/DSP implementation is already parameterized
by the `bufferSize` passed to `createBuffers()`: selected-pair shadow
allocation, processing length, runtime-status buffer size and callback deadline
all derive from that runtime value. There is no exact-64-frame DSP gate.

This does not prove that every backend exposes every target size. ASIO
`getBufferSize()` constraints and controlled buffer recreation must be
validated per backend/mode. Buffer-size changes must use a non-realtime
dispose/recreate boundary; no audio callback may allocate or resize storage.

## Steady-state EQ peak / headroom analysis

**Confirmed:** `HeadroomAnalysis` evaluates the implemented digital cascade,
not merely the sum of user-entered positive gains.

The current algorithm includes:

- DC and exact-Nyquist endpoint evaluation;
- a 32768-interval global logarithmic response scan;
- direct evaluation at every filter center;
- 128-interval local log scans around every filter;
- iterative local peak refinement;
- recommended preamp rounded in 0.1 dB steps;
- a 0.3 dB recommendation safety margin.

The runtime then uses the preset preamp before the biquad cascade. Final
floating-point output is explicitly saturated when converted back to signed
Int32.

**Confirmed claim:** this accounts for steady-state digital magnitude-response
peaks/interaction ("EQ overshoot" in the frequency-response sense) and provides
a modeled digital sample headroom recommendation.

**Not claimed:** this is not a time-domain transient-peak or reconstructed
intersample/true-peak guarantee. The 0.3 dB safety margin must not be described
as true-peak protection without a separate measurement/model.

## Equalizer APO compatibility and Nyquist cramping

**Strongly supported:** InlineEQ's Q-based PK/LSC/HSC coefficient equations are
the same RBJ-style equations used by the inspected public Equalizer APO source
mirror.

Pinned inspected mirror:

```text
repository: PureLin/EqualizerAPO
commit: d8acbd795cc7792161653c4be437439c9a6c7562
filters/BiQuad.cpp blob:
733a718d142f828fa1a37ba385632e8de1758aa1
```

InlineEQ and that source both use, for Q-based filters:

```text
omega = 2*pi*Fc/Fs
alpha = sin(omega)/(2*Q)
```

with the corresponding RBJ peaking and shelf coefficient equations.

This compatibility is intentional: an imported Equalizer APO-style preset
should not silently acquire a different transfer function.

The W3C Audio EQ Cookbook documents these filters as bilinear-transform
designs and discusses BLT frequency warping/bandwidth mapping:
https://www.w3.org/TR/audio-eq-cookbook/

Sophocles Orfanidis' AES work documents the remaining high-frequency limitation
of conventional bilinear-transform parametric EQs: the response can fall off
faster than the corresponding analog equalizer near Nyquist, especially for
high center frequencies/widths, and proposes a prescribed-Nyquist-gain design
to avoid that behavior:
https://aes.org/publications/elibrary-page/?id=7418

Therefore:

- **Confirmed:** InlineEQ currently preserves the Equalizer-APO-compatible
  RBJ/BLT digital response.
- **Strongly supported:** it does not contain a separate Orfanidis-style
  de-cramping stage/design.
- **Important:** "de-cramping" is not a transparent bug fix for APO-imported
  presets; it changes filter semantics. If added, it must be an explicit
  alternate design mode with its own validation and UI/preset identity.

## Future multi-rate acceptance

Before InlineEQ may claim dynamic sample-rate support:

1. enumerate and test only rates actually reported/accepted by the selected
   ASIO backend;
2. treat a rate change as a non-realtime engine reconfiguration event;
3. stop/recreate or otherwise establish a proven safe buffer lifecycle before
   new-rate processing;
4. recompute the full immutable parameter bank at the new sample rate outside
   the realtime callback;
5. reset/reconcile biquad state when coefficient identity changes;
6. update runtime-status sample rate, callback deadline and plot/headroom state;
7. reject a preset if any filter center is at/above the new Nyquist;
8. validate transfer functions and headroom independently at every supported
   rate;
9. verify no block is processed using a stale-rate coefficient bank;
10. re-run deadline/no-click/no-pop acceptance at the relevant backend block
    sizes;
11. validate the required InlineEQ block-size target set
    (4096, 3072, 2048, 1536, 1024, 768, 512, 384, 256, 192, 128, 96, 64)
    wherever the selected backend/mode advertises or accepts those sizes.

The existing 96 kHz / 64-sample Yamaha path remains the runtime baseline until
those gates are explicitly passed.
