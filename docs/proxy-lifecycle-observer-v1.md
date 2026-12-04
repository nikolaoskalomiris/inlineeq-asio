# Proxy lifecycle observer v1

Status: design gate only; not implemented or registered.

## Purpose

Diagnose the real long-run Voicemeeter -> InlineEQ -> Yamaha lifecycle without
changing audio buffering, callback ordering, EQ coefficients, output samples or
driver registration semantics.

The observer is intended for a deliberately bounded diagnostic build derived
from the validated registered v0.12 proxy. It is not a successor driver design
and it does not attempt to fix the known generic callback-contract defects.

## Evidence driving this observer

The direct Yamaha investigations establish at the exact 96 kHz / 64-sample
target:

- Yamaha emits `process_now=1`;
- Yamaha supports `ASIOOutputReady()`;
- lightweight outputReady does not recursively re-enter the host callback;
- approximately 100 us callback occupancy still produces no overlap, recursion,
  continuity error, overload, resync or reset;
- Yamaha serializes its 96-internal/64-ASIO burst cadence under that occupancy.

Historical registered-v0.12 stall evidence simultaneously shows the proxy's
end-of-callback counter continuing to advance while audio is silent.

Therefore the missing boundary is not "are callbacks happening?". It is:

```text
Yamaha callback
  -> proxy enters forwarded callback
  -> Voicemeeter host callback enters/returns
  -> Voicemeeter calls proxy outputReady() or does not
  -> proxy processes the output buffer
  -> proxy calls Yamaha outputReady() or does not
  -> proxy callback completes
```

## Current v0.12 observability gap

The current proxy has only:

```text
bool insideHostCallback_
bool pendingOutputReady_
```

and aggregate callback duration/count telemetry.

It cannot currently distinguish:

- host outputReady calls inside the callback;
- host outputReady calls outside the callback;
- outputReady from a thread other than the callback thread;
- two or more host outputReady calls collapsed into one pending bit;
- callback recursion/overlap in the real Voicemeeter path;
- backend outputReady call/return counts;
- directProcess true/false counts;
- backend ASIO resync/reset/overload notifications;
- whether Voicemeeter supplied non-zero output data before EQ.

## Observer constraints

The diagnostic delta MUST NOT:

- add an audio FIFO or extra audio block;
- delay a callback deliberately;
- sleep or wait in the realtime path;
- allocate/free memory in the realtime path;
- acquire a mutex in the realtime path;
- write files, registry, console or GUI from the realtime path;
- change EQ coefficients, state transitions or sample values;
- change the semantic use of `insideHostCallback_` or
  `pendingOutputReady_`;
- add recovery behavior;
- silently suppress or fabricate host/backend calls beyond existing v0.12
  behavior.

All counters are observation-only and use fixed state allocated with the proxy.
Realtime counters use relaxed atomics unless stronger ordering is required only
for a documented observation invariant.

Existing QPC callback-start/end reads are reused where possible. The first
observer stage must not add per-callback QPC reads merely for convenience.

## Required counters

### Callback topology

Record:

- callback entries;
- directProcess true count;
- directProcess false count;
- callback active depth;
- maximum callback concurrency;
- recursive/overlap entry count;
- callback thread ID and count of callback-thread changes;
- TimeInfo versus legacy callback counts;
- buffer index 0/1 counts and non-alternating transitions;
- valid TimeInfo sample-position delta mismatches against 64 samples;
- maximum callback-start gap using the already captured callback-start QPC.

### Host callback boundary

Record:

- forwarded host callback entries;
- forwarded host callback returns;
- observer host-callback-active depth.

These are separate from the existing semantic boolean
`insideHostCallback_`; the observer must not make that boolean atomic or
otherwise "fix" the running design while diagnosing it.

### Host calls to proxy outputReady

Every call to the proxy's `outputReady()` records:

- total host outputReady calls;
- calls for which existing v0.12 semantics saw `insideHostCallback_ == true`;
- calls for which existing v0.12 semantics saw it false;
- calls while observer host-callback depth was nonzero;
- calls from the current callback thread;
- calls from another thread;
- calls where `pendingOutputReady_` was already true before v0.12 sets it
  true again.

The last counter directly detects duplicate host calls collapsed by the current
single pending bit without altering that behavior.

### Calls from proxy to Yamaha outputReady

Record separately:

- backend outputReady calls made by the deferred-after-EQ path;
- backend outputReady calls made by the current outside-host-callback direct
  forwarding path;
- backend ASE_OK returns;
- backend ASE_NotPresent returns;
- other backend return values.

The observer records the actual backend result but does not change what v0.12
returns to Voicemeeter.

### Backend notifications

Count before forwarding:

- kAsioOverload;
- kAsioResyncRequest;
- kAsioResetRequest;
- kAsioLatenciesChanged;
- kAsioBufferSizeChange;
- sampleRateDidChange callbacks.

### Output-data progress

The existing EQ loop already reads every L/R sample. Accumulate a per-block
integer OR of the original Int32 L/R samples before conversion/EQ.

Record:

- blocks with any non-zero pre-EQ output sample;
- all-zero pre-EQ blocks;
- callback sequence number of the most recent non-zero block.

This adds no second buffer traversal and does not modify samples.

Interpretation must account for legitimate digital silence. A frozen
last-nonzero sequence is evidence of host-output stoppage only when the owner
knows an active source was playing.

## Runtime exposure

Extend the existing non-realtime runtime-status snapshot for the diagnostic
build. The runtime-status worker may read these counters on request and format
them in the existing client process.

Do not perform formatting or logging from the callback.

Use a distinct diagnostic protocol version/mapping names so the validated v0.12
runtime-status client cannot silently misinterpret a larger snapshot.

## Acceptance gate before any diagnostic registration

Before the owner is asked to replace the registered DLL:

1. exact diff against registered-v0.12 source must contain only observer state,
   counter updates and diagnostic runtime-status exposure;
2. offline tests must verify counter classification for synchronous,
   outside-callback, duplicate-inside and cross-thread outputReady event models;
3. clean owner MSVC build must pass all existing tests;
4. binary identity and registration target must be recorded;
5. the replacement/rollback procedure must preserve the validated v0.12 binary
   byte-for-byte and make rollback immediate;
6. no automatic recovery or audio-path behavior change is allowed.

Only after these gates pass may the roadmap consider a bounded diagnostic
registration experiment.
