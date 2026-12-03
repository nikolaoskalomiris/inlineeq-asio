# InlineEQ ASIO Phase 1 callback-telemetry v0.4

This snapshot implements **Phase 1 step 4 only**: callback-duration/deadline
telemetry is added without performing I/O from the realtime callback.

## Measurement boundary

Each backend callback is timed from immediately before the host's
`bufferSwitch` / `bufferSwitchTimeInfo` callback through:

- the host callback itself;
- InlineEQ in-place EQ processing;
- any deferred backend `outputReady()`.

This is the complete deadline-relevant proxy callback interval.

The callback performs only:

- one `QueryPerformanceCounter` read at entry;
- one `QueryPerformanceCounter` read at exit;
- lock-free relaxed atomic updates for count, total ticks, maximum ticks and
  deadline-miss count.

There is no callback logging, formatting, filesystem access, registry access,
allocation, mutex acquisition, wait, GUI call, preset parsing or coefficient
calculation.

## Reporting

`QueryPerformanceFrequency` and the block-period deadline are configured
outside the callback during `createBuffers()`.

Counters are reset immediately before `backend_->start()`.

After `backend_->stop()` returns, the non-realtime path writes one aggregate
summary to:

`%TEMP%\InlineEQ_ASIO_Phase1_v0_4.log`

The summary reports:

- callback count;
- average callback duration in microseconds;
- maximum callback duration in microseconds;
- block deadline in microseconds;
- deadline misses;
- maximum callback load as a percentage of the block period.

At the current 96 kHz / 64-sample reference state, the block period is
approximately 666.667 microseconds.

## Preserved behavior

The validated v0.3 parameter-bank publication, external preset semantics,
96 kHz gate, `ASIOSTInt32LSB` gate, output channels 0/1, direct backend
buffers, and zero-FIFO topology remain unchanged.

## Build and validation gate

Build with the established ASIO SDK path and require
`REFERENCE_MATCH=PASS`. Record artifact hashes before registration.

Runtime validation must then run cleanly at 96 kHz / 64 samples and collect the
telemetry summary after stopping the stream. Phase 1 step 4 is not closed until
the measured callback maximum is comfortably below the 666.667 microsecond
deadline under the reference workload.
