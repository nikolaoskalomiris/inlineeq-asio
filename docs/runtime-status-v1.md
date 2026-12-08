# Runtime status / telemetry protocol v1

Status: **Phase 3 step 2 canonical contract — runtime validated**

This protocol is a read-only non-realtime status surface for the standalone
native control panel. It does not replace or redefine the validated Phase 2
live-preset or bypass protocols.

## Lifetime

The runtime-status server exists while ASIO buffers are allocated.

If the mapping is unavailable, the client reports that no active allocated
InlineEQ stream is available for status.

The snapshot includes `streamActive` so clients can distinguish an allocated
but stopped stream from a started stream during the server lifetime.

## Transport

Local-session named objects:

```text
Local\InlineEQRuntimeStatusControl_v1
Local\InlineEQRuntimeStatusRequest_v1
Local\InlineEQRuntimeStatusResponse_v1
Local\InlineEQRuntimeStatusServer_v1
Local\InlineEQRuntimeStatusClient_v1
```

A non-realtime worker handles status requests. Only one official client request
is serialized at a time by the client mutex.

The command-line validation client is:

```text
InlineEqRuntimeStatus.exe status
```

The production Control Panel speaks the same C++ protocol directly through
`RuntimeStatusClient`; the command-line validation helper remains available for
bounded diagnostics.

## Snapshot fields

Protocol v1 reports:

- protocol version;
- stream active state;
- configured backend name;
- installed backend registry key/description/CLSID;
- sample rate;
- ASIO buffer size;
- backend input/output latency;
- selected ordered output channels;
- resolved host buffer entries;
- sample type;
- active parameter-bank generation;
- active preset source FNV-1a identity;
- active preamp in dB;
- requested and callback-applied bypass state;
- callback count;
- average/max callback time;
- callback deadline and maximum load;
- deadline misses;
- bank switches;
- bypass transitions;
- bypassed blocks;
- state resets.

## Coherence and ownership

Fixed stream metadata is copied under a mutex used only by non-realtime host
and status-worker code.

The active parameter bank is pinned with the existing reader-count protocol
while its immutable identity/preamp fields are copied.

Callback counters remain the existing lock-free atomics. The worker samples
them off realtime. They are monotonic observational diagnostics; because the
audio callback can advance between individual relaxed loads, the snapshot does
not claim a transactional same-instruction instant across all counters.

No status request mutates DSP state.

## Realtime boundary

The runtime-status feature adds **no work to the audio callback**.

Specifically, the callback does not:

- poll for status requests;
- signal status events;
- acquire the status metadata mutex;
- allocate;
- format strings;
- perform file/registry I/O;
- wait or block.

The worker derives display units such as average microseconds and maximum load
from the already existing raw callback counters.

## Failure semantics

Failure to create or serve the runtime-status surface is non-fatal to audio.
The proxy logs the non-realtime status-control failure and continues using the
validated realtime path.

A client timeout or protocol mismatch returns an error and does not change
audio state.

## Acceptance

Before GUI code is added:

1. all Phase 2 semantic/build gates remain green;
2. runtime-status math self-test passes;
3. source isolation audit confirms the callback is byte-for-byte unchanged
   from v0.10;
4. registered runtime validation on Yamaha reports the expected 96 kHz / 64 /
   224+224 / [0,1] / Int32LSB stream values;
5. live callback counters increase across repeated status requests with zero
   deadline misses under the validation workload;
6. live preset and bypass state changes are reflected read-only without the
   status client mutating them.
