# v1.0.2 phase 4A live PCM fidelity qualification

Date: 2026-12-08

Status: **PASS / COMPLETE**

Reference configuration:

```text
host: Voicemeeter
proxy: InlineEQ ASIO Phase-4 candidate
backend: Yamaha Steinberg USB ASIO / UR22mkII
sample rate: 96 kHz
buffer size: 64 samples
window: 10 s
```

Candidate identity:

```text
source head: 7e981c9a9228cde784d90acc9c281ec52688a50e
bytes: 275968
SHA256: 006520FC057075FE36B92F577C5F9BFD42DB5FD8315675A2072B101ADD77B053
```

Candidate substitution changed only canonical 64-bit `InprocServer32` and
passed the repository registration audit.

## Exact-window attribution

```text
V102_ATTR_CALLBACK_COUNT_DELTA=15011
V102_ATTR_CALLBACK_RATE_HZ=1501.100

V102_ATTR_WHOLE_AVG_US=100.463
V102_ATTR_PRE_HOST_AVG_US=0.151
V102_ATTR_HOST_INCLUSIVE_AVG_US=100.267
V102_ATTR_POST_HOST_AVG_US=0.045

V102_ATTR_COMMIT_COUNT_DELTA=15012
V102_ATTR_COMMIT_AVG_US=4.484

V102_ATTR_PHASE_COUNT_MATCH=TRUE
V102_ATTR_DECOMPOSITION_RESIDUAL_TICKS=0
V102_ATTR_DECOMPOSITION_RESIDUAL_US=0.000

V102_ATTR_RETURN_COMMIT_NOW_DELTA=0
V102_ATTR_RETURN_DEFERRED_DELTA=0
V102_ATTR_RETURN_ALREADY_COMMITTED_DELTA=15011
V102_ATTR_OUTPUTREADY_ACTIVE_COMMIT_DELTA=15012
V102_ATTR_OUTPUTREADY_DEFERRED_COMMIT_DELTA=0

V102_ATTR_CALLBACK_DEADLINE_US=666.667
V102_ATTR_DEADLINE_MISS_DELTA=0
V102_ATTR_STATE_RESET_DELTA=0
V102_CALLBACK_ATTRIBUTION=PASS
```

## Timing comparison

Accepted Phase-3 diagnostics-OFF baseline:

```text
whole average: 99.767 us
commit average: 4.048 us
```

Earlier accepted Phase-2 attribution:

```text
whole average: 100.249 us
commit average: 4.398 us
```

Phase-4 live candidate:

```text
whole average: 100.463 us
commit average: 4.484 us
```

Relative to the Phase-3 best observed run, commit average increased by
0.436 us. That is approximately 10.8% of the small commit interval but only
approximately 0.065% of the 666.667 us block deadline.

Relative to the earlier accepted Phase-2 run, Phase-4 commit average differs by
only 0.086 us, approximately 2%.

**Strongly supported:** the Phase-4 candidate introduces no material realtime
regression. The available accepted runs show sub-microsecond run-to-run
variation in commit average while whole-callback behavior remains host-dominated.

Do not attribute the 0.436 us Phase-3-to-Phase-4 difference specifically to the
new non-finite guard without a controlled repeated benchmark. That cause remains
a hypothesis.

## Counter-skew note

The exact-window output reported one more commit than whole callbacks
(15012 vs 15011).

Runtime status loads callback and commit counters independently from relaxed
atomics rather than from a transactional snapshot. At approximately 1500
callbacks/s, a callback can occur between those individual loads.

**Strongly supported:** the one-count skew is snapshot-observation timing, not a
callback-completion topology change.

Supporting evidence:

- phase decomposition count match remained TRUE;
- decomposition residual was zero;
- all callback-return completions were already committed;
- all observed commits were active `outputReady()` commits;
- no deferred completion occurred;
- deadline misses remained zero;
- state resets remained zero.

## Cumulative maxima

```text
whole max: 201.500 us
pre-host max: 26.500 us
host max: 196.700 us
post-host max: 4.300 us
commit max: 41.000 us
```

These remain cumulative-stream maxima, not exact-window maxima. They are not
used for direct A/B comparison.

## Restore

The exact installed DLL was restored successfully:

```text
C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll
bytes: 274944
SHA256: 6D3D747DF2ABBCD41F49DFC9C41359175D4C05D5FB1038DB3F6FE46CC5AF2B58
registration audit: PASS
```

## Acceptance status

Programmatic Phase-4A live gate: **PASS**.

Owner subjective gate:

- audio remained clean during this specific Phase-4 candidate run;
- Bypass toggles remained clean;
- no clicks, glitches, level anomalies, corruption, or other audible artifacts
  were observed.

**Phase 4A status: PASS / COMPLETE.**
