# InlineEQ ASIO Phase 3 runtime status v0.11

This snapshot implements **Phase 3 step 2 only**: structured read-only runtime
status/telemetry IPC for the future native control panel.

Canonical contract:

- `docs/runtime-status-v1.md`

## Status client

While ASIO buffers are allocated:

```text
InlineEqRuntimeStatus.exe status
```

reports backend identity, stream format/routing/latency, active parameter-bank
identity/preamp, requested/applied bypass state and live callback diagnostics.

The status worker is non-realtime. It uses a mutex only for non-realtime fixed
metadata, pins the immutable active parameter bank through the existing reader
protocol, and reads the existing callback atomics.

Failure of the status server is non-fatal to audio.

## Realtime isolation

The v0.10 audio callback is intentionally unchanged. Status requests add no
callback polling, event signaling, I/O, allocation, mutexes, waits or string
formatting.

## Build gates

All Phase 2 gates remain, plus:

```text
RUNTIME_STATUS_MATH_TESTS=PASS
```

Do not register v0.11 until build identities and the callback-isolation audit
are recorded.
