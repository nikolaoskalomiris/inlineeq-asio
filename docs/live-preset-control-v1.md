# Live preset control protocol v1

Status: **Phase 2 step 5 canonical contract**

This contract adds live preset publication without changing the ASIO buffer
topology or the realtime safety rules.

## Atomicity boundary

A live request is prepared entirely off the realtime callback:

```text
control request
  -> JSON file read/parse
  -> schema-v1 validation
  -> active-stream capability validation
  -> headroom analysis
  -> biquad/preamp preparation
  -> immutable inactive-bank publication
```

The audio callback pins one active bank for a complete ASIO block. Therefore a
block uses either the complete old bank or the complete new bank; coefficients
and preamp are never mixed within one block.

## Protocol transport

Phase 2 v1 uses a separate Local-session shared-memory control block plus named
request/response events. A non-realtime proxy worker waits for requests.

The existing bypass mapping
`Local\YamahaA1InlineEQControl_v1` is intentionally unchanged. Bypass/A-B
semantics remain the separate Phase 2 step-6 task.

Client commands:

```text
InlineEqPresetControl.exe status
InlineEqPresetControl.exe load <preset.json>
```

Only one client request is serialized at a time through a named client mutex.

## Live-load capability gate

A live preset must:

- be valid schema v1;
- keep the currently allocated ordered output-channel pair unchanged;
- contain exactly the current runtime's 10 filters;
- keep every filter frequency strictly below the active runtime Nyquist;
- remain compatible with the already validated active sample format.

Changing routing, channel allocation, sample rate, filter count or sample
format requires stream reconfiguration and is rejected as a live request.

## Publication and callback state

The existing Phase-1 double-buffered parameter-bank publisher remains the only
coefficient/preamp publication path.

The non-realtime publisher may wait briefly for the inactive bank's previous
callback reader to release it; the callback never waits on the publisher
mutex.

Each bank has a generation. At the next block boundary the callback observes
the new generation.

A filter-state signature excludes preamp. Therefore:

- a preamp-only live switch preserves IIR history;
- a switch whose filter coefficients change resets IIR history once, at the
  block boundary where the new bank first becomes active.

No file I/O, JSON parsing, allocation, coefficient calculation, response scan,
mutex acquisition, event wait or logging is added to the realtime callback.

## Failure semantics

Parsing, schema, capability, headroom, coefficient preparation, bank-publication
or control-protocol failure leaves the previously active bank unchanged.

The controller reports success only after the new immutable bank has been
published.

## Validation fixture

`tests/live-preset-v1/DT770-PreampMinus6.json` keeps the canonical DT770
filters and output pair but changes preamp from -5.8 dB to -6.0 dB.

This fixture exercises a real live parameter/preset change while preserving the
filter-state signature, so the callback can validate atomic bank generation
switching without introducing a filter-state reset as a confounding variable.


## Coefficient-change validation fixture

`tests/live-preset-v1/DT770-PK970-Minus0p8.json` keeps the canonical output
pair and preamp but changes only the 970 Hz peaking filter gain from -0.7 dB to
-0.8 dB.

This fixture is intentionally not copied beside the DLL and does not change the
v0.9 binary identity. It exists only to validate the coefficient-change branch
of the already-registered v0.9 control protocol.

Acceptance for that gate:

- schema/current-stream validation succeeds;
- generation advances by exactly one;
- the published `filterStateSignature` differs from the initial signature;
- callback telemetry records exactly one additional `bankSwitches` event;
- zero callback deadline misses;
- playback remains clean through the publication.

Because the v0.9 callback source resets IIR state when a newly observed bank
generation has a different filter-state signature, a changed signature plus
the registered source identity provides evidence for the state-reset branch.
