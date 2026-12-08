# v1.0.2 phase 2B callback attribution evidence

Date: 2026-12-08

Status: **PASS / COMPLETE**

Reference live configuration:

```text
host: Voicemeeter
proxy: InlineEQ ASIO attribution candidate
backend: Yamaha Steinberg USB ASIO / UR22mkII
sample rate: 96 kHz
buffer size: 64 samples
measurement window: 10 s
```

Candidate registration was performed with the reviewed reversible
`Switch-InlineEqV102AttributionCandidate.ps1` path and restored successfully
after measurement.

## Candidate identity

```text
candidate bytes:
277504

candidate SHA256:
35FE862FCBE8CA88585121F368FA6486CE7FADC9E76F9B15133DF39BE84C0634

original installed DLL:
C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll

original installed bytes:
274944

original installed SHA256:
6D3D747DF2ABBCD41F49DFC9C41359175D4C05D5FB1038DB3F6FE46CC5AF2B58
```

Registration mutation was canonical 64-bit `InprocServer32` only. Both
candidate substitution and restore passed the repository registration audit.

## Measured callback attribution

```text
V102_ATTR_CALLBACK_COUNT_DELTA=15012
V102_ATTR_CALLBACK_RATE_HZ=1501.200

V102_ATTR_WHOLE_AVG_US=100.249

V102_ATTR_PRE_HOST_COUNT_DELTA=15012
V102_ATTR_PRE_HOST_AVG_US=0.142

V102_ATTR_HOST_COUNT_DELTA=15012
V102_ATTR_HOST_INCLUSIVE_AVG_US=100.017

V102_ATTR_POST_HOST_COUNT_DELTA=15012
V102_ATTR_POST_HOST_AVG_US=0.090

V102_ATTR_COMMIT_COUNT_DELTA=15012
V102_ATTR_COMMIT_AVG_US=4.398

V102_ATTR_PHASE_COUNT_MATCH=TRUE
V102_ATTR_DECOMPOSITION_RESIDUAL_TICKS=0
V102_ATTR_DECOMPOSITION_RESIDUAL_US=0.000
```

The measured non-overlapping decomposition is exact:

```text
0.142 us pre-host
+ 100.017 us host-inclusive
+ 0.090 us post-host
= 100.249 us whole callback
```

## Completion placement

```text
V102_ATTR_RETURN_COMMIT_NOW_DELTA=0
V102_ATTR_RETURN_DEFERRED_DELTA=0
V102_ATTR_RETURN_ALREADY_COMMITTED_DELTA=15012

V102_ATTR_OUTPUTREADY_ACTIVE_COMMIT_DELTA=15012
V102_ATTR_OUTPUTREADY_DEFERRED_COMMIT_DELTA=0
```

**Confirmed:** all 15,012 measured commits occurred through `outputReady()`
while the forwarded host callback was active.

Therefore `callbackCommitAverageUs=4.398` is nested inside the
`callbackHostInclusiveAverageUs=100.017` measurement and must not be added to
the whole callback.

A useful derived interpretation is:

```text
host-inclusive outside measured commit
~= 100.017 - 4.398
~= 95.619 us average
```

This derived value includes host/Voicemeeter execution plus any
scheduler/preemption/interrupt time occurring inside that host timing interval.
It is not a direct measurement of Voicemeeter DSP alone.

## Realtime safety result

```text
V102_ATTR_CALLBACK_DEADLINE_US=666.667
V102_ATTR_DEADLINE_MISS_DELTA=0
V102_ATTR_STATE_RESET_DELTA=0

V102_ATTR_CUMULATIVE_WHOLE_MAX_US=199.600
V102_ATTR_CUMULATIVE_PRE_HOST_MAX_US=7.600
V102_ATTR_CUMULATIVE_HOST_MAX_US=199.500
V102_ATTR_CUMULATIVE_POST_HOST_MAX_US=6.900
V102_ATTR_CUMULATIVE_COMMIT_MAX_US=14.700

V102_ATTR_NO_NEW_DEADLINE_MISSES=TRUE
V102_ATTR_NO_NEW_STATE_RESETS=TRUE
V102_CALLBACK_ATTRIBUTION=PASS
```

Whole-callback maximum load during the observed cumulative stream was
approximately 29.94% of the 666.667 us deadline.

Measured commit maximum was approximately 2.21% of the deadline.

## Interpretation

**Confirmed:** whole callback average was 100.249 us.

**Confirmed:** pre-host + post-host proxy work outside the forwarded host
callback averaged only 0.232 us combined.

**Confirmed:** selected-output `commitOutputBuffer()`, including current
format conversion, double-precision EQ and development-era commit diagnostics,
averaged 4.398 us and reached a cumulative maximum of 14.7 us.

**Confirmed:** the commit occurred inside host-inclusive timing for every
measured callback.

**Confirmed:** no callback deadline misses or filter state resets occurred
during the exact measurement window.

**Strongly supported:** the ~100 us whole-callback average is dominated by the
forwarded host/Voicemeeter interval rather than InlineEQ selected-output DSP /
commit work.

**Unknown:** exact subdivision of the remaining host-inclusive ~95.6 us among
Voicemeeter processing, scheduling/preemption, DPC/ISR and other host work.
This test does not attempt to distinguish those contributors.

## Phase-3 consequence

Development-only hot-path diagnostics should be treated as production cleanup,
not as a remedy for a realtime performance defect.

The next bounded A/B target is limited to diagnostics that do not participate
in correctness decisions:

- backend pre-commit nonzero scans;
- shadow post-callback nonzero scans;
- per-frame source-nonzero tracking;
- per-frame output-difference comparisons;
- their diagnostic-only counters.

Do **not** remove:

- backend output clearing required by callback-completion safety;
- callback-completion state/fault handling;
- deadline-miss visibility;
- bypass/state-reset/bank-publication safety;
- double-precision DSP;
- FTZ/DAZ protection;
- immutable parameter-bank publication.

Owner subjective acceptance:

- audio remained clean throughout the measured candidate;
- no audible artifact or dropout was observed.

**Phase 2 status: PASS / COMPLETE.**
