# ASIO SDK / proxy contract audit v1

Date: 2026-12-04

Scope: registered validated v0.12 proxy source
`production/phase3-control-services-v0.12/src/YamahaA1InlineEQProxy.cpp`
(blob `95ea0c88a71ef9233717d1d5be8f2c22773167ab`) and the exact local
Steinberg ASIO SDK subset used to build the runtime.

## Exact SDK identity available

Owner-local SDK root:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

Present files include `common/asio.h`, `common/asiosys.h`,
`common/iasiodrv.h` and `common/asio.cpp`. The SDK identifies itself as
ASIO Interface Specification v2.3.

The owner's first PowerShell hash table truncated the displayed SHA-256 values,
so exact full hashes are not yet canonicalized here.

## Confirmed - hand-written IASIO ABI order matches exact SDK

The proxy header manually declares `IASIO : public IUnknown` rather than
including `iasiodrv.h`.

Comparison against the owner's exact local `common/iasiodrv.h` shows the same
method order and signatures from `init()` through `outputReady()`.

Therefore no IASIO vtable-order/signature mismatch is presently supported.

## Confirmed - directProcess permits deferred host processing

The exact SDK documents `ASIOCallbacks::bufferSwitch(..., directProcess)` such
that `directProcess == ASIOTrue` suggests immediate processing, while false
permits the host to defer processing when the callback originates at a low
level/interrupt-sensitive context.

The registered v0.12 proxy currently does:

```text
backend callback
  -> host callback
  -> host callback returns
  -> processOutputBuffer(doubleBufferIndex)
  -> if pendingOutputReady_: backend_->outputReady()
```

This ordering is only guaranteed to process the host's freshly written output
when the host actually completes that output before returning from the forwarded
callback.

**Strongly supported contract gap:** the proxy currently has no synchronization
with a host that legally defers output work after returning from a
`directProcess == ASIOFalse` callback.

Whether Voicemeeter exercises that legal deferred mode in this topology is
currently **Unknown**.

## Confirmed - SDK permits recursive buffer-switch access

The exact SDK notes that the host expects `bufferSwitch()` access for every
time slice to retain sync, "possibly recursively", and describes suspension /
recovery behavior after missed processing deadlines.

The proxy uses one per-instance:

```text
bool insideHostCallback_;
bool pendingOutputReady_;
```

Each forwarded callback clears `pendingOutputReady_`, sets
`insideHostCallback_=true`, invokes the host, then sets it false.

**Strongly supported contract gap:** this bookkeeping is not recursion-depth
safe. A nested callback can overwrite the outer callback's
`insideHostCallback_` / `pendingOutputReady_` state and therefore change the
ordering or presence of a deferred backend `outputReady()` notification.

Whether Yamaha actually issues nested callbacks in the observed topology is
currently **Unknown**.

## Confirmed - outputReady marks completed host output

The exact SDK states that `ASIOOutputReady()` tells the driver the host has
completed processing the output buffers. When supported, the host calls it
whenever output processing is complete so the driver may prepare the next DMA
buffer.

The SDK's `asio.cpp` wrapper simply forwards `ASIOOutputReady()` directly to
the driver's `outputReady()`.

The proxy intentionally delays an `outputReady()` call made while
`insideHostCallback_` until after InlineEQ DSP. This preserves the desired
"host writes -> InlineEQ modifies -> Yamaha consumes" order only for synchronous,
non-recursive host completion.

The proxy also returns `ASE_OK` immediately for the in-callback host call,
before observing the backend driver's actual `outputReady()` return value.
Whether Yamaha supports `outputReady()` and what it returns in this exact
topology is **Unknown** until the prior direct-Yamaha trace source/evidence is
checked.

## Disposition

Do not treat prior clean playback as proof that the callback bridge fully
implements the ASIO 2.3 synchronization contract.

Do not run v0.31 Apply publication validation yet.

Next bounded read-only step: inspect the already existing
`UR22_ASIO_Native_StreamTrace_v1_src` source/output for
`directProcess`, callback reentrancy/nesting and `ASIOOutputReady()` return
behavior on the Yamaha driver. No new runtime reproduction is required.
