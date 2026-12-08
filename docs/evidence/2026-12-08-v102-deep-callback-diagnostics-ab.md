# v1.0.2 phase 3A deep-callback-diagnostics A/B

Date: 2026-12-08

Status: **PASS / COMPLETE**

Reference configuration:

```text
host: Voicemeeter
proxy: InlineEQ ASIO phase-3 candidate
backend: Yamaha Steinberg USB ASIO / UR22mkII
sample rate: 96 kHz
buffer size: 64 samples
window: 10 s
deep callback diagnostics: OFF
```

## Build gate

The owner build explicitly reported:

```text
INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS=OFF
-- InlineEQ deep callback diagnostics: OFF
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

Candidate identity:

```text
bytes: 275968
SHA256: 7ADD1ADCE66ADF7FE57216DFCFD8B80E6BFBF686A4DF4050B3DC55796F764DE0
source head: fd5e7cb60c791c3a082a888e3984a119105e716b
```

## Phase-2 baseline

Accepted deep-diagnostic baseline:

```text
whole callback average: 100.249 us
host-inclusive average: 100.017 us
pre-host average: 0.142 us
post-host average: 0.090 us
commit average: 4.398 us
commit cumulative maximum: 14.700 us
deadline misses: 0
state resets: 0
```

## Phase-3A OFF candidate

```text
callbacks: 15011
callback rate: 1501.100 Hz
whole callback average: 99.767 us
pre-host average: 0.143 us
host-inclusive average: 99.563 us
post-host average: 0.061 us
commit average: 4.048 us
deadline misses: 0
state resets: 0
```

Completion placement remained unchanged:

```text
returnCommitNow: 0
returnDeferred: 0
returnAlreadyCommitted: 15011
outputReadyActiveCommit: 15011
outputReadyDeferredCommit: 0
```

The phase decomposition remained exact:

```text
phase count match: TRUE
decomposition residual: 0 ticks / 0.000 us
```

## A/B interpretation

Windowed average changes:

```text
commit:
4.398 us -> 4.048 us
delta: -0.350 us
relative change: approximately -8.0%

whole callback:
100.249 us -> 99.767 us
delta: -0.482 us
relative change: approximately -0.48%

host-inclusive:
100.017 us -> 99.563 us
delta: -0.454 us
relative change: approximately -0.45%
```

**Confirmed:** removing the deep diagnostic-only scans/comparisons reduced the
measured selected-output commit average by about 8% in this run.

**Confirmed:** the system-level callback average changed only slightly, which
matches phase-2 attribution showing that the callback is dominated by the
forwarded host interval rather than InlineEQ commit work.

**Confirmed:** no callback deadline misses or filter state resets occurred in
the exact 10-second measurement window.

**Confirmed:** callback-completion placement/topology was unchanged.

## Maximum timing caveat

The candidate status reported:

```text
cumulative whole max: 195.700 us
cumulative commit max: 51.700 us
```

These are cumulative-stream maxima, not exact-window maxima. They cannot be
compared as directly as the windowed averages because one preemption/scheduling
event before or during the measurement can permanently raise a cumulative max.

The 51.7 us commit maximum remains well below the 666.667 us block deadline and
the exact measurement window recorded zero deadline misses.

Do not infer that deep-diagnostics removal increased deterministic DSP cost from
this cumulative maximum alone.

## Restore

Candidate substitution used canonical 64-bit `InprocServer32` only.

After measurement, the original installed DLL was restored exactly:

```text
C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
bytes: 274944
SHA256: 6D3D747DF2ABBCD41F49DFC9C41359175D4C05D5FB1038DB3F6FE46CC5AF2B58
registration audit: PASS
```

## Acceptance status

Programmatic Phase-3A gate: **PASS**.

Owner subjective gate:

- audio remained clean during the deep-diagnostics-OFF candidate run;
- no clicks, glitches, or other audible artifacts were observed.

**Phase 3A status: PASS / COMPLETE.**

Keep deep callback diagnostics OFF by default and retain the explicit
`-DeepCallbackDiagnostics` development override for future investigations.
