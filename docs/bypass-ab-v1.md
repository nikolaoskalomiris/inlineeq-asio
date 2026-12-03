# Deterministic bypass / A-B semantics v1

Status: **Phase 2 step 6 canonical contract**

This contract defines the realtime meaning of InlineEQ ON/OFF control. It does
not add a fade, FIFO, delayed comparison path or alternate DSP graph.

## Requested and callback-applied state

The shared control block contains:

- `enabled`: controller-requested state;
- `appliedEnabled`: most recent state observed by the audio callback.

A controller command changes only the requested state. The callback samples
that requested state exactly once at the beginning of each output block.

Therefore a complete ASIO block is either:

- **ON**: processed by one pinned immutable parameter bank; or
- **OFF**: hard bypass, with the host/backend output buffer left untouched.

There is no within-block mixture of bypassed and processed samples.

The control executable may show requested and callback-applied states
separately. They can differ briefly until the next callback block.

## Startup

A newly created control mapping starts in ON state:

```text
enabled=1
appliedEnabled=1
```

The previous process/session does not persist bypass state after the named
mapping is destroyed.

## ON / OFF / toggle

`on` and `off` are idempotent requested-state assignments.

`toggle` uses an atomic compare-exchange loop. Concurrent official helper
instances therefore cannot lose a toggle through a read-then-unconditional-
write race.

The actual callback-observed order is the sequence of requested states sampled
at block boundaries. Multiple controller changes occurring entirely between
two block-boundary observations may collapse to the final requested state.

## IIR state

While OFF:

- no preamp/filter processing occurs;
- no IIR history is advanced;
- live preset publication may still occur on the non-realtime worker;
- the callback does not need to pin a parameter bank for bypassed blocks.

On the first callback block that observes OFF -> ON:

- the current active parameter bank is pinned;
- IIR state is reset before any sample is processed;
- the first enabled block uses the complete current bank.

If the active bank also changed while bypassed, the bypass re-enable reset and
coefficient-change reset request are coalesced into **one actual state reset**
for that block.

A coefficient-changing bank switch while continuously ON also requests one
state reset, as defined by the live-preset contract.

## Telemetry

Post-stop callback telemetry additionally reports:

- `bypassTransitions`: callback-observed ON<->OFF state changes;
- `bypassedBlocks`: blocks returned untouched because OFF;
- `stateResets`: actual `resetEqState()` executions caused by bypass
  re-enable and/or coefficient-signature change.

For a simple ON -> OFF -> ON validation with no live bank change:

```text
bypassTransitions=2
bypassedBlocks>0
stateResets=1
```

Repeated `off` while already OFF and repeated `on` while already ON do not
create extra callback-observed transitions or resets.

## Realtime boundary

The callback additions are limited to:

- one requested-state read per block;
- branch/state bookkeeping;
- relaxed atomic telemetry increments;
- a shared applied-state atomic write only on observed transition;
- the already existing state reset when required.

No allocation, lock, wait, file/registry I/O, logging, event signaling, JSON
work or control polling is permitted in the callback.

## A-B interpretation

This is a **hard, block-boundary bypass**. It is intended for exact A/B transfer
comparison:

- OFF means unchanged host output samples;
- ON means the current InlineEQ transfer.

No crossfade is performed. A hard switch can theoretically expose a waveform
discontinuity for adversarial content; runtime acceptance therefore separately
requires clean switching on the validated Yamaha workload.


## Yamaha runtime validation

The isolated v0.10 ON -> OFF -> ON acceptance session produced:

```text
bypassTransitions=2
bypassedBlocks=13762
stateResets=1
bankSwitches=0
misses=0
```

Requested and callback-applied states converged as specified at both
transitions, with transient mismatch visible immediately after each controller
request. Playback remained clean before bypass, while bypassed and after
re-enable.

Status: **runtime validated on Yamaha Steinberg USB ASIO / UR22mkII at
96 kHz, Low Latency, fixed 64-sample blocks, output pair [0,1]**.
