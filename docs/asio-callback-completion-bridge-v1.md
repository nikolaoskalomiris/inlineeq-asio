# ASIO callback completion bridge design v1

Date: 2026-12-04

Status: design gate for the successor to the registered v0.12 proxy.

## Problem

The current v0.12 bridge assumes that host callback return means the current
output block is complete. ASIO 2.3 does not guarantee that:

- `directProcess == ASIOFalse` allows host processing to be deferred;
- `ASIOOutputReady()` is the explicit host-to-driver notification that output
  processing is complete when the driver supports that mechanism;
- buffer-switch access may overlap recursively.

The current single `insideHostCallback_` / `pendingOutputReady_` state is
therefore insufficient.

## Design rule: one completion mode per stream

The successor determines backend completion capability once, immediately after
successful backend `createBuffers()`.

Calling backend `outputReady()` at this point is a capability probe permitted
by the ASIO 2.3 contract: the SDK explicitly notes that a host may determine
support before the system is fully initialized.

The existing direct-Yamaha probe source uses the same post-createBuffers probe.

The result selects exactly one stream mode:

```text
OutputReady mode
    backend outputReady probe -> ASE_OK / supported

CallbackReturn mode
    backend outputReady probe -> unsupported / ASE_NotPresent
```

Unexpected probe failures fail closed for EQ capability while preserving raw
audio pass-through.

## OutputReady mode

When backend `outputReady()` is supported:

1. Each backend buffer-switch callback records the callback generation and
   double-buffer index in a fixed-size, allocation-free pending-completion FIFO.
2. The original host callback is forwarded with the backend-provided
   `directProcess` value unchanged.
3. No InlineEQ mutation occurs merely because the callback returned.
4. When the host calls proxy `outputReady()`, the oldest pending callback
   generation is the completion candidate.
5. InlineEQ processes that exact double-buffer index.
6. Only after DSP completes does the proxy call backend `outputReady()`.
7. The actual backend return code is returned to the host; it is not fabricated.

This makes the explicit ASIO completion notification the DSP boundary and
removes the current timing inversion.

The FIFO is metadata only; it is not an audio FIFO and contains no samples.

### Safety conditions

The completion FIFO is fixed-size and preallocated.

If the queue overflows, ordering becomes ambiguous, or an `outputReady()`
arrives with no pending completion candidate, the proxy:

- does not mutate an uncertain audio buffer;
- forwards the backend notification as required;
- marks EQ unsafe/suspended for the stream;
- increments lock-free diagnostics for later off-realtime reporting.

No waiting or allocation is permitted.

## CallbackReturn mode

When backend `outputReady()` is unsupported there is no explicit asynchronous
completion notification.

A block may be EQ-processed after callback return only when all of the following
are true:

- backend supplied `directProcess == ASIOTrue`;
- callback execution did not overlap another callback;
- stream EQ capability has not already been suspended.

An atomic active-callback count detects overlap/recursion without spinning.

If `directProcess == ASIOFalse` or callback overlap is observed, callback
return is not a safe completion boundary. InlineEQ therefore leaves that block
unmodified and suspends EQ mutation for the remainder of the stream.

This is intentional fail-safe behavior: raw audio remains owned by the
host/backend, while the proxy refuses to mutate a buffer at an unproven time.

## DSP state ordering

IIR state must never be advanced out of stream order.

Any completion ambiguity, skipped unsafe block, FIFO overflow or overlapping
CallbackReturn-mode callback marks the EQ sequence discontinuous. EQ remains
suspended until stream stop/recreate; no attempt is made to resume mid-stream
with stale biquad state.

The next stream starts with reset IIR state.

## Realtime constraints

Callback and `outputReady()` paths must remain:

- allocation-free;
- lock-free;
- wait-free in the sense that they never spin or block;
- free of file, registry, GUI and logging operations;
- limited to fixed metadata atomics plus the existing DSP when a completion is
  safely claimed.

All human-readable diagnostics are produced off the realtime path.

## Runtime capability/status additions

The successor should expose at least:

```text
completionMode
backendOutputReadyProbeResult
outputReadyCount
pendingCompletionDepth
maximumPendingCompletionDepth
directProcessFalseCount
callbackOverlapCount
completionAmbiguityCount
eqSuspendedUnsafeCompletion
```

These fields are diagnostic/capability state, not callback logging.

## Canonical registration migration

The corrected driver is user-visible only as:

```text
InlineEQ ASIO
```

The successor uses the established proxy CLSID unless a separate identity
requirement is discovered.

Registration must explicitly delete the legacy ASIO discovery key:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
```

and create only:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO
```

`getDriverName()`, ASIO Description and registration messages must all use
`InlineEQ ASIO`.

The migration must be auditable and idempotent. No side-by-side Phase1 entry is
allowed.

## Acceptance gate before registration

A successor may be built before runtime registration, but it must not replace
v0.12 until source/build inspection confirms:

- backend capability probe occurs only after successful backend createBuffers;
- host `directProcess` is forwarded unchanged;
- no callback-return EQ occurs in OutputReady mode;
- backend `outputReady()` is never notified before InlineEQ DSP for a claimed
  completion;
- CallbackReturn mode fails safe on false directProcess or callback overlap;
- no single callback boolean/pending bit remains as the ownership model;
- legacy Phase1 registration removal and canonical naming are present;
- all callback/outputReady code paths remain allocation/lock/wait/I/O free.


## Revision - outputReady-only completion mode rejected

The exact ASIO 2.3 SDK documentation states that a host may fail to call
`ASIOOutputReady()` in time under overload, while `bufferSwitch()` must
continue for every block.

Therefore the earlier proposal to make host `outputReady()` the sole DSP
completion trigger for supported backends is **rejected**.

Reason:

- it would make EQ application contingent on a notification the SDK does not
  guarantee for every block;
- a missed/late `outputReady()` could create intermittent un-EQed blocks or
  an ambiguous completion queue;
- moving all DSP into `outputReady()` would also shift deadline pressure to a
  different host/driver call site without measurement.

The metadata FIFO idea is likewise not approved as a completion authority:
`outputReady()` carries no buffer index, and the generic ASIO contract does not
establish enough ordering information to prove a FIFO maps every completion to
the correct double-buffer index under recursion/deferred processing.

### Revised acceptance requirement

Do not implement a generic completion model yet.

First characterize the exact target behavior at 96 kHz / 64 samples:

1. Yamaha callback `directProcess` values;
2. Yamaha `outputReady()` support/result;
3. whether callback entry overlaps/recurses in the direct-Yamaha probe;
4. subsequently, whether Voicemeeter calls proxy `outputReady()` inside the
   forwarded callback, outside it, or not at all.

The implementation should preserve the existing zero-audio-FIFO architecture
and should not introduce silent EQ suspension as normal behavior.

Any fail-safe EQ suspension remains an exceptional diagnostic/error state, not
an acceptable steady-state completion strategy.

### Performance gate

Before a corrected proxy can replace v0.12, measure rather than assume:

- per-block DSP duration;
- total callback critical-path duration;
- `outputReady()` call count and timing/context;
- callback overlap/recursion count;
- deadline misses at the validated 96 kHz / 64-sample condition.

The successor must not trade the current synchronization defect for measurable
audio misses, intermittent EQ loss or unexplained extra realtime overhead.
