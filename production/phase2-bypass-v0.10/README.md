# InlineEQ ASIO Phase 2 deterministic bypass v0.10

This snapshot implements **Phase 2 step 6 only**: deterministic block-boundary
bypass/A-B semantics.

Canonical contract:

- `docs/bypass-ab-v1.md`

## Semantics

The callback samples requested ON/OFF once per output block.

- ON: process the complete block with one immutable bank.
- OFF: hard bypass; leave host/backend output samples untouched.
- OFF -> ON: reset IIR history once before the first re-enabled block.
- If a coefficient-changing live bank was published while bypassed, the
  re-enable reset and coefficient-change reset are coalesced into one reset.

The shared control block now reports both requested and callback-applied state
without changing its ABI size or mapping version.

`toggle` uses an atomic compare-exchange loop.

## Telemetry

Post-stop telemetry retains all prior values and adds:

```text
bypassTransitions=<count>
bypassedBlocks=<count>
stateResets=<count>
```

A simple ON -> OFF -> ON run with no live bank switch should produce:

```text
bypassTransitions=2
bypassedBlocks>0
stateResets=1
```

## Realtime boundary

No allocation, lock, wait, file/registry I/O, logging, event signaling or
control polling is added to the callback. Hard bypass adds no FIFO and no
crossfade.

## Build gates

All previous schema/EQAPO/routing/headroom/live-preset gates remain, plus:

```text
BYPASS_STATE_TESTS=PASS
```

Do not register v0.10 until exact build identities and the bypass state gate are
recorded.
