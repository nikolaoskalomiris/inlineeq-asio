# v1.0.2 phase 2A QPC observer-cost evidence

Date: 2026-12-08

Status: **PASS**

Source branch: `dev/v1.0.2-dsp-attribution`

## Owner Windows build

The owner pulled the phase-2A fix and completed the production runtime build
successfully.

Relevant build result:

```text
V101_BINARY_VERSION_GATE=PASS
...
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
```

The phase-2A build did not yet modify callback/DSP/runtime attribution source;
it only added and executed the non-realtime QPC observer-cost probe.

## QPC observer result

```text
QPC_OBSERVER_FREQUENCY=10000000
QPC_OBSERVER_ITERATIONS=250000
QPC_OBSERVER_NON_MONOTONIC=0
QPC_OBSERVER_MIN_US=0.000000
QPC_OBSERVER_MEDIAN_US=0.000000
QPC_OBSERVER_P95_US=0.100000
QPC_OBSERVER_P99_US=0.100000
QPC_OBSERVER_AVERAGE_US=0.000000
QPC_OBSERVER_MAX_US=5.500000
QPC_OBSERVER_ESTIMATED_4_EXTRA_READS_MEDIAN_US=0.000000
QPC_OBSERVER_ESTIMATED_4_EXTRA_READS_P99_US=0.400000
QPC_OBSERVER_PROBE=PASS
```

Reference callback budget:

```text
96 kHz / 64 samples = 666.667 us
```

The conservative four-extra-read p99 estimate is therefore approximately
0.06% of the reference callback deadline.

## Interpretation

**Confirmed:** QPC was monotonic across the 250,000 measured iterations.

**Confirmed:** measured p99 back-to-back QPC interval was 0.1 us.

**Confirmed:** the conservative four-extra-read p99 estimate was 0.4 us.

**Confirmed:** the complete owner build passed.

**Strongly supported:** four additional QPC reads per normal attributed callback
are negligible relative to the 666.667 us reference deadline and are suitable
for a bounded diagnostic successor.

The isolated 5.5 us maximum is retained as observed evidence but is not used as
the representative observer cost because the distribution is explicitly
available and p99 is 0.1 us.

## Phase-2B consequence

Proceed with bounded live callback attribution:

- whole callback;
- pre-host callback work;
- host callback inclusive;
- post-host callback work;
- selected-output `commitOutputBuffer()` duration measured independently.

The non-overlapping whole-callback decomposition is:

```text
pre-host + host-inclusive + post-host ~= whole callback
```

Commit timing is independent and may overlap host-inclusive or post-host,
depending on the callback-completion path.

No timing value may influence DSP, completion, bypass, bank selection, or buffer
ownership decisions.
