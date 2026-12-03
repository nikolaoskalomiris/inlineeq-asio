# InlineEQ ASIO Phase 2 automatic headroom v0.8

This snapshot implements **Phase 2 step 4 only**: deterministic off-realtime
frequency-response headroom calculation.

Canonical contract:

- `docs/headroom-calculation-v1.md`

## Calculation

At the actual runtime sample rate, InlineEQ calculates:

- filter-only modeled peak gain and its frequency;
- modeled peak/headroom after the preset's existing `preampDb`;
- a recommended automatic preamp value.

The recommendation never adds gain. For positive filter peak gain it targets a
0.3 dB modeled safety margin and rounds attenuation outward to 0.1 dB.

For the validated DT770 preset at 96 kHz the deterministic reference is:

```text
filterPeakDb=5.500000
peakHz=0.000000
presetPreampDb=-5.800000
modeledPeakDb=-0.300000
modeledHeadroomDb=0.300000
recommendedPreampDb=-5.800000
recommendedHeadroomDb=0.300000
```

The previous evidence value "about +5.44 dB" was approximate. The complete
digital response including DC reaches +5.5 dB at the low-shelf asymptote.

## Runtime behavior

The analyzer runs during preset preparation in `createBuffers()`, before bank
publication and outside the realtime callback.

It only validates/calculates/logs. It **does not override** schema-v1
`preampDb`; the applied audio transfer remains the preset transfer.

No analysis scan, allocation, complex arithmetic, logarithm, file I/O, lock or
new buffer is added to the realtime callback.

The final Int32 saturation boundary remains a safety guard because
frequency-response headroom is not a proof against every possible time-domain
transient/sample peak.

## Build gates

All prior schema/EQAPO/routing gates remain. New gates:

```text
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
```

Do not register v0.8 until its build identities and headroom gates are recorded.
