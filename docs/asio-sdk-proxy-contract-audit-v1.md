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


## Exact attached SDK hashes

The owner supplied the complete SDK subset used by this work. Exact SHA-256:

```text
common/asio.h       93D2F80D49B4AC9C963514E7C1307AB5111D8104246192233745BEB058534EA1
common/asiosys.h    F44A1ED0FD7C056FF047AEEBC4C05A8C185F0585A24D8DEBC55C70107777DBEF
common/iasiodrv.h   86AD4788452C74823653CF57D4BD557C48BB6542D7E6EB7FFF80102C705A066D
common/asio.cpp     4ECEE2BFAEBD8B0777DB96175D2B2EA8D0CD684DFAF9651480C44B0EBEC0FD61
host/asiodrivers.h  23F78334ED9AFF7F9DB4B0D36B228595005C6F6A3AD842E9D0AD33EDFB041A8F
host/asiodrivers.cpp 6F5C7529047C482998201DF4B9C9E6BCDEEE782ED764E6324D49B3BCA4340601
host/pc/asiolist.h  DAAB5066BCB9CA79552541BC2981CF43CDE7AC72BD4572286764097C9CC92010
host/pc/asiolist.cpp D3F7D83F561EAAFED17393C3C95BA077F2EC109E2F7C762DCDF905F0E5C17F02
```

The Steinberg Windows host helper confirms the standard ASIO COM convention
used by the proxy: the host calls `CoCreateInstance` with the ASIO driver's
CLSID both as class ID and requested interface IID. The proxy's Yamaha backend
instantiation therefore matches the SDK helper pattern.

## Confirmed callback-bridge correctness gap

The exact SDK makes the meaning of `ASIOOutputReady()` explicit: it is the
host's notification that output processing has completed. It also permits
`directProcess == ASIOFalse`, in which case host processing may be deferred.

The current proxy processes EQ unconditionally immediately after the forwarded
host callback returns. Therefore:

- if the host defers output work after a false `directProcess`, InlineEQ can
  process the buffer before the host has finished writing it;
- if the host later calls `outputReady()` outside the callback, the proxy
  forwards it directly to Yamaha and performs no EQ at that completion point.

This is a real contract gap independent of whether it is the initiator of the
observed nondeterministic stall.

The SDK also explicitly allows buffer-switch access "possibly recursively".
The single `insideHostCallback_` boolean and single
`pendingOutputReady_` bit are not nesting-safe. A nested callback can clear or
overwrite outer state and can cause an outer `outputReady()` to reach Yamaha
before outer-buffer EQ has executed.

## Canonical driver-name migration requirement

If a corrected proxy is built and registered, its canonical user-visible ASIO
name is:

```text
InlineEQ ASIO
```

Do not install a second "Phase1" successor beside it.

Because the current DLL's unregister logic only removes its compiled registry
name, a rename alone would leave the legacy key behind. The replacement
registration/unregistration path must explicitly remove:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
```

and register only:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO
```

The driver's `getDriverName()`, ASIO registry Description and registration
status text must likewise use `InlineEQ ASIO`.

No corrected binary is approved for registration until the callback completion
strategy is specified and build-audited.


## Existing Yamaha trace artifact search closed

Owner inspection of
`C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src`
found only:

```text
STEINBERG_ASIO_SDK_LICENSE.txt
README.txt
build.log
```

No prior runtime summary, CSV or trace log is present. A ChatGPT Library search
likewise recovered only source excerpts, not a prior runtime result.

**Confirmed:** no existing direct-Yamaha runtime artifact is available to answer
the Yamaha `ASIOOutputReady()` / `directProcess` questions. Do not repeat
searches for those missing artifacts.

## Corrected bridge design direction

The source/SDK evidence is sufficient to require a corrected completion model
before any successor proxy is registered.

A completion-safe bridge must distinguish at least these cases:

1. `directProcess == ASIOTrue`: callback-return processing may be used only
   when no earlier host `outputReady()` completion has already identified the
   buffer as complete.
2. `directProcess == ASIOFalse`: callback return is not a valid completion
   boundary. EQ must not touch the buffer until a host completion signal is
   established.
3. host `outputReady()`: when the completed buffer can be identified, EQ must
   run before forwarding `outputReady()` to Yamaha.
4. recursive callback entry: completion state must be per callback frame /
   generation, not one process-wide boolean plus one pending bit.
5. ambiguous completion (for example a deferred block with no unambiguous
   completion mapping): fail safe by ceasing EQ mutation rather than touching
   a buffer whose ownership is unknown. Surface the condition through runtime
   capability/error state off the realtime path.

A short direct-Yamaha capability probe may still be useful to establish whether
the Yamaha driver returns `ASE_OK` for `outputReady()` and which
`directProcess` values it emits, but that is a capability measurement, not a
stall reproduction and not a prerequisite for specifying the generic safety
rules above.


## Official ASIO SDK 2.3.4 full-archive comparison

Owner supplied the official Steinberg archive:

```text
ASIO-SDK_2.3.4_2025-10-15.zip
size=8910208
SHA256=D5EBF0C20DD2C5F43771FD0C1418F4B361BF52434EE670097CFA6B3A335E2ECA
```

The eight files previously pinned from the local native-trace SDK subset match
the official archive byte-for-byte, including all recorded SHA-256 values:

```text
common/asio.h
common/asiosys.h
common/iasiodrv.h
common/asio.cpp
host/asiodrivers.h
host/asiodrivers.cpp
host/pc/asiolist.h
host/pc/asiolist.cpp
```

So the local subset was incomplete as an SDK distribution, but the files it
contained were not modified or stale relative to this official 2.3.4 archive.

The full archive additionally contains Steinberg's driver-side/sample support:
`asiodrvr.h`, `asiodrvr.cpp`, `combase.*`, `dllentry.cpp`,
`register.cpp`, the sample driver and the sample host.

This does **not** establish that the current proxy failed to link a required
Windows implementation. In particular, official `common/asiodrvr.cpp`
contains `#error do not use this` on Windows. The official Windows sample
driver instead supplies its ASIO implementation and uses the COM/class-factory
and registration helpers.

Static comparison so far:

- official sample driver uses the driver CLSID itself as the ASIO interface IID;
  current proxy does the same;
- official sample registration uses `ThreadingModel=Apartment`; current proxy
  does the same;
- official sample host calls `CoInitialize(0)` before ASIO COM instantiation;
- current proxy's inner Yamaha loader calls
  `CoInitializeEx(..., COINIT_MULTITHREADED)`, tolerating
  `RPC_E_CHANGED_MODE`.

The COM-apartment difference is not yet a supported stall cause. Historical
proxy logs show constructor/init/start/stop/destructor on the same host control
thread in the inspected sessions, reducing concern about mismatched
`CoUninitialize` thread affinity. The exact Yamaha COM registration/apartment
and the host thread's prior COM state remain target-specific facts to check only
if the callback lifecycle evidence does not explain the stall.

The official sample host performs output processing inside
`bufferSwitchTimeInfo()` and then calls `ASIOOutputReady()` after the output
bytes are in place when the backend reports support. This supports the intended
ordering of the InlineEQ zero-FIFO shim for a synchronous host: host writes ->
InlineEQ modifies -> backend outputReady.


## Target-topology observer result - 2026-12-04

The bounded v0.32 observer run now resolves the real Voicemeeter/Yamaha lifecycle
for the validated 96 kHz / 64-sample target path.

Canonical evidence:
`docs/voicemeeter-proxy-lifecycle-observation-2026-12-04.md`.

Across 59413 observed callbacks:

- every callback used `bufferSwitchTimeInfo`;
- every callback had `directProcess=true`;
- no callback overlap or same-thread recursion was observed;
- the callback thread did not change;
- Voicemeeter called proxy `outputReady()` exactly once per callback;
- every host outputReady call occurred while the forwarded host callback was
  active and on that same callback thread;
- no outside/cross-thread/duplicate-pending host outputReady behavior occurred;
- every backend outputReady used the proxy's deferred-after-EQ route;
- every backend outputReady returned `ASE_OK`;
- no overload/resync/reset/latency/buffer-size/sample-rate notification occurred.

Between the two bounded snapshots, 16676 additional callbacks advanced and all
16676 were directProcess=true, same-thread in-callback outputReady cases with
successful deferred Yamaha outputReady. Pre-EQ nonzero blocks also advanced by
exactly 16676 while all-zero blocks did not advance.

**Confirmed target-specific disposition:** the validated Yamaha/Voicemeeter
96 kHz / 64-sample path stays entirely inside the synchronous lifecycle subset
for which the current v0.12 post-host-return EQ ordering is valid. The callback
contract investigation therefore no longer blocks Phase 3 runtime validation
for this exact topology.

**Confirmed generic disposition:** the source-level ASIO defect remains. v0.12
is not generically safe for a host that supplies directProcess=false, recursive
or overlapping callback ownership, outside/cross-thread outputReady, or a
backend outputReady result that differs from the early fabricated ASE_OK.
A future generic successor must still implement guarded completion semantics
that either handles or fail-closes on unsupported lifecycle shapes before
broader backend/rate claims or final production release.
