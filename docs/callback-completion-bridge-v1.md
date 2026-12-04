# ASIO callback-completion bridge v1

Status: **design + deterministic model implemented; owner build gate active**

Date: 2026-12-05

## Why this gate moved ahead of installer implementation

The accepted Yamaha/Voicemeeter runtime is valid for its measured lifecycle,
but it is not a sufficient generic release runtime.

Observed target lifecycle:

```text
directProcess=true
single callback thread
no overlap/recursion
host outputReady exactly once inside callback
backend outputReady after EQ
```

The current production proxy still uses:

```text
bool insideHostCallback_
bool pendingOutputReady_
```

and therefore cannot generically represent deferred completion or recursive
callback ownership.

Packaging that proxy as the final release artifact would prematurely freeze a
known-generic-defect runtime. Phase 4 installer **implementation** is therefore
deferred until this bridge is hardened and the successor runtime is accepted.

The Phase 4 lifecycle design remains valid and is retained.

## Contract evidence

Pinned public ASIO 2.1 header mirror:

```text
repository: kxproject/kx-audio-driver
path: asio_sdk/asio.h
last path commit:
c8a47f192aa8dfc60308489c6c50bf9c26b7925b
```

The contract states:

- `bufferSwitch(index)` identifies the double-buffer half the host should fill;
- `directProcess=false` allows host processing to be deferred;
- buffer-switch access may occur recursively;
- `ASIOOutputReady()` tells the driver that output processing is complete;
- `ASIOOutputReady()` carries no buffer index;
- before `ASIOStart()`, output buffer B/index 1 may already be filled.

These facts mean the existing post-callback-return EQ ordering cannot be used as
the sole completion signal.

## Design goals

The successor must:

- preserve the accepted selected stereo output-pair semantics;
- add no audio FIFO;
- add no intentional block of transport latency;
- allocate no memory in callback/outputReady paths;
- acquire no mutex/wait in callback/outputReady paths;
- never read an output buffer while the host may still be writing it;
- never expose an un-EQed selected-pair buffer to the backend as "ready";
- return the actual backend `outputReady()` result when that backend call is
  made;
- handle unambiguous deferred completion;
- handle safe recursive entry;
- fail closed on lifecycle shapes whose completed buffer cannot be identified;
- preserve the accepted Yamaha synchronous path as a regression target.

## Selected-pair shadow buffers

The successor presents proxy-owned double-buffer storage only for the selected
EQ output pair.

```text
host writes:
  shadow L[2][bufferSize]
  shadow R[2][bufferSize]

backend owns:
  existing backend L/R double-buffer halves
```

All shadow storage is allocated during `createBuffers()`, outside realtime.

Other host channels remain directly mapped to the backend buffers.

This is a mirror of the same two ASIO buffer halves, **not an audio FIFO**. It
does not queue an extra block.

For the selected pair, the backend half is cleared at callback entry. It is
filled from the shadow half only when completion is known. If completion becomes
ambiguous/unsupported, the selected pair therefore fails closed to silence
instead of replaying stale or partially written samples.

## Completion rules

### 1. outputReady inside the active forwarded callback

An `outputReady()` call on the active callback thread identifies the
innermost active callback frame.

At that point the host has explicitly declared output processing complete.

The proxy:

1. commits that frame's shadow half to the matching backend half;
2. applies bypass copy-through or EQ exactly once;
3. calls backend `outputReady()`;
4. returns the backend's actual ASIOError to the host;
5. marks that frame completed.

EQ may therefore execute inside the proxy's `outputReady()` call rather than
after the host callback returns.

### 2. directProcess=true with no outputReady call

When the forwarded host callback returns and no explicit completion was
signaled, the frame is treated as synchronously complete.

The proxy commits/EQs that buffer before returning the backend callback.

No backend `outputReady()` is fabricated because the host did not request it.

This preserves the ordinary synchronous ASIO path.

### 3. directProcess=false with no in-callback outputReady

Callback return is **not** treated as completion.

The frame becomes one deferred pending completion and the corresponding backend
selected-pair half remains cleared.

A later outside-callback `outputReady()` may bind to that frame only when it
is the sole deferred outstanding frame. The proxy then commits/EQs it, calls
backend `outputReady()`, and returns the actual backend result.

### 4. outside-callback outputReady with no pending frame

This is treated as a capability/direct backend call and is forwarded to the
backend unchanged.

This covers a host probing `outputReady()` when no audio-frame completion is
pending.

### 5. recursion/re-entry

A recursive callback is safe only when every older active frame that precedes
it in audio order has already been completed/committed.

Example supported shape:

```text
outer callback
  host finishes outer output
  host calls outputReady -> outer committed
  recursive next callback
    host processes next buffer
    next buffer committed
  return to outer callback
```

If recursion occurs while the older frame is still uncommitted, chronological
IIR state and buffer ownership are ambiguous. The bridge fails closed rather
than processing buffers out of order.

### 6. multiple deferred frames

Because `ASIOOutputReady()` has no buffer index, two simultaneously
outstanding deferred frames cannot be mapped generically without an additional
contract that ASIO does not provide.

The successor does not guess FIFO/LIFO ownership.

A new callback arriving while a deferred frame remains unresolved is an
unsupported lifecycle fault. The selected-pair destination halves stay cleared
and the bridge enters fail-closed state.

### 7. duplicate outputReady

A second `outputReady()` for an already completed active frame is a lifecycle
fault. The backend call is not duplicated.

## Initial output buffer B

ASIO permits the host to prefill output buffer B/index 1 before
`ASIOStart()`.

With selected-pair shadow buffers, the proxy must therefore commit/EQ shadow
index 1 to backend index 1 **before** calling backend `start()`.

This also establishes the correct first-block IIR history.

## Bypass semantics

With shadow output buffers, bypass can no longer simply "return" from EQ
processing.

On completion while bypassed, the selected-pair shadow samples are copied
bit-for-bit to the backend selected-pair half.

When enabled, shadow samples are converted/processed through the existing EQ
cascade into the backend half.

No additional buffer traversal is required beyond the selected pair.

## Realtime state requirements

Production implementation may use:

- exactly two fixed per-buffer slot records;
- fixed-size callback-frame bookkeeping;
- lock-free atomics where cross-thread observation is required;
- thread-local/fixed callback-frame context for same-thread recursion;
- preallocated selected-pair shadow samples.

It must not use:

- `std::vector` growth or any allocation from callback/outputReady paths;
- locks;
- waits/spins;
- filesystem/registry/logging/GUI calls.

Cross-thread callback overlap that would require serializing IIR processing is
not processed speculatively; it fails closed.

## Fault behavior

A lifecycle fault means:

- no partially written selected-pair data is committed;
- selected-pair backend halves remain/are cleared to silence;
- no duplicate backend outputReady is fabricated;
- an atomic diagnostic fault code/counter is recorded;
- the stream requires dispose/recreate before normal EQ resumes.

A later implementation may request a host reset from a safe non-realtime
context, but reset/recovery behavior is not part of bridge v1.

## Deterministic model gate

Test-only source:

```text
production/phase3-listen-bypass-v0.33/src/
  InlineEqCallbackCompletionBridgeProbe.cpp
```

Isolated build:

```powershell
.\production\phase3-listen-bypass-v0.33\build-bridge-probe.ps1 `
    -AsioSdkDir "<local ASIO SDK root>"
```

Required output:

```text
BRIDGE_SYNC_INCALL_RESULT=PASS
BRIDGE_SYNC_RETURN_COMPLETION=PASS
BRIDGE_DEFERRED_FALSE_COMPLETION=PASS
BRIDGE_REENTRANT_AFTER_COMPLETION=PASS
BRIDGE_REENTRANT_BEFORE_COMPLETION_FAIL_CLOSED=PASS
BRIDGE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS
BRIDGE_DUPLICATE_READY_FAIL_CLOSED=PASS
BRIDGE_CAPABILITY_FORWARD=PASS
BRIDGE_INITIAL_PREFILL_B=PASS
BRIDGE_BYPASS_COPY=PASS
BRIDGE_FIXED_TWO_SLOT_MODEL=PASS
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
BRIDGE_PROBE_PROXY_ARTIFACT=ABSENT
BRIDGE_PROBE_BUILD=PASS
```

The model build must not produce or replace `InlineEqAsioProxy.dll`.

## Production successor gate after model PASS

Only after the deterministic model passes:

1. create a separate unregistered proxy successor tree;
2. implement selected-pair shadow halves and the completion state machine;
3. extend deterministic tests to the concrete helper/state implementation;
4. clean-build without touching the registered accepted proxy;
5. record exact source diff and binary hash;
6. controlled Yamaha registration swap with deterministic rollback;
7. re-run 96 kHz / 64-sample full runtime/UI/hardware-panel acceptance;
8. then implement sample-rate reconfiguration and broader backend validation.

The accepted Phase 3 proxy remains the rollback artifact until those gates
close.


## Owner deterministic model build - PASS

Owner clean-built the isolated callback-completion bridge model from repository
HEAD `3f472bc190378458a2668852c5f31aea021ecd51`.

Environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
```

Required gates:

```text
BRIDGE_PROBE_BUILD_SCRIPT_PARSER_GATE=PASS
BRIDGE_SYNC_INCALL_RESULT=PASS
BRIDGE_SYNC_RETURN_COMPLETION=PASS
BRIDGE_DEFERRED_FALSE_COMPLETION=PASS
BRIDGE_REENTRANT_AFTER_COMPLETION=PASS
BRIDGE_REENTRANT_BEFORE_COMPLETION_FAIL_CLOSED=PASS
BRIDGE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS
BRIDGE_DUPLICATE_READY_FAIL_CLOSED=PASS
BRIDGE_CAPABILITY_FORWARD=PASS
BRIDGE_INITIAL_PREFILL_B=PASS
BRIDGE_BYPASS_COPY=PASS
BRIDGE_FIXED_TWO_SLOT_MODEL=PASS
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
BRIDGE_PROBE_PROXY_ARTIFACT=ABSENT
BRIDGE_PROBE_BUILD=PASS
```

Probe artifact:

```text
InlineEqCallbackCompletionBridgeProbe.exe
bytes 47104
SHA256 03FC839E3C62BCAFEB7E19225F29C6C008C1C7242E549F1434F22BE80CDDF543
```

**Result:** deterministic model gate **PASS**.

**Next gate:** implement a separate unregistered v0.34 proxy successor using the
reviewed selected-pair shadow-buffer/completion-state design. Do not modify,
unregister or replace the accepted Phase 3 proxy during the source/build gate.


## v0.34 unregistered successor implementation

Successor tree:

```text
production/phase5-callback-bridge-v0.34
```

Source commits:

```text
482859c6552be60b554be063132f7ec0f0077f69
  isolated v0.34 snapshot, distinct DLL identity, concrete state helper/probe

f1b85ca1740b5de75e26057c1917dc5208462299
  selected-pair shadow buffers and completion-state audio path

eff9391fa25065f020e7965bf33e9d60a80087cf
  rejected-callback destination clearing hardening
```

The successor currently retains the accepted Phase 3 capabilities other than
the callback bridge: exact 96 kHz runtime gate, Int32LSB stereo selected pair,
existing parameter-bank/Listen/Apply/bypass/UI/backend-panel protocols.

Implementation boundaries:

- selected output pair only is redirected to two proxy-owned shadow halves;
- shadow storage is allocated in `createBuffers()`, never in realtime;
- other channels remain direct backend mappings;
- backend selected-pair destination is cleared after callback ownership is
  accepted, before forwarding the host callback;
- `directProcess=true` without host outputReady commits on callback return;
- in-callback outputReady commits first, then calls backend outputReady and
  propagates its actual result;
- one unambiguous `directProcess=false` deferred frame may complete from a
  later outputReady call;
- backend outputReady recursion is supported after the older frame is marked
  committed;
- cross-thread overlap, unsafe recursion, duplicate/ambiguous completion and
  unresolved deferred overlap fail closed;
- buffer B/index 1 is committed from shadow storage before backend start;
- bypass copies the selected shadow pair bit-for-bit to backend storage;
- bridge fault code/count are logged only outside callback execution at
  start/stop/dispose boundaries.

Self-registration is disabled:

```text
DllRegisterServer   -> E_ACCESSDENIED
DllUnregisterServer -> E_ACCESSDENIED
```

Successor DLL filename:

```text
InlineEqAsioProxyV034.dll
```

The accepted v0.33 proxy remains the registered rollback runtime.

### v0.34 owner build gate

Run only the successor build:

```powershell
.\production\phase5-callback-bridge-v0.34\build.ps1 `
    -AsioSdkDir "<local ASIO SDK root>"
```

Required additional gates:

```text
CALLBACK_COMPLETION_BRIDGE_MODEL=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS
SUCCESSOR_LEGACY_BOOLEAN_BRIDGE_ABSENT=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
```

All inherited deterministic Phase 3 probes must also pass.

Do not register/load the successor after build. First review the complete
transcript, warnings, exact DLL hash/size, and binary isolation.


### Shadow-buffer alignment hardening

Before the v0.34 owner build gate, the selected-pair shadow halves were changed
from ordinary vector storage to explicit 64-byte-aligned fixed allocations.

Allocation/free remains strictly outside realtime in
`createBuffers()` / `disposeBuffers()`.

Reason: the ASIO contract exposes raw sample pointers and a host may vectorize
buffer access. Using explicit 64-byte alignment avoids imposing only
`alignof(int32_t)` on a proxy-owned replacement for a backend-provided
buffer.


## v0.34 owner successor build - PASS

Owner clean-built the isolated v0.34 successor from repository HEAD
`aa7641efbdea79ce762cfda96788e88312a46862`.

Environment:

```text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
x64 Release
build-successor-x64
```

All inherited deterministic Phase 3 gates passed. Callback-specific gates:

```text
SYNC_INCALL_ORDERING=PASS
DETECT_V012_DEFERRED_COMPLETION_BUG=PASS
DETECT_V012_RECURSION_BUG=PASS
DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS
GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS
ASIO_CALLBACK_CONTRACT_PROBE=PASS

CALLBACK_COMPLETION_BRIDGE_MODEL=PASS

COMPLETION_STATE_SYNC_INCALL=PASS
COMPLETION_STATE_SYNC_RETURN=PASS
COMPLETION_STATE_DEFERRED=PASS
COMPLETION_STATE_BACKEND_READY_RECURSION=PASS
COMPLETION_STATE_UNSAFE_RECURSION_FAIL_CLOSED=PASS
COMPLETION_STATE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS
COMPLETION_STATE_DUPLICATE_READY_FAIL_CLOSED=PASS
COMPLETION_STATE_CROSS_THREAD_FAIL_CLOSED=PASS
COMPLETION_STATE_CAPABILITY_FORWARD=PASS
CALLBACK_COMPLETION_STATE_TESTS=PASS

SUCCESSOR_LEGACY_BOOLEAN_BRIDGE_ABSENT=PASS
CANONICAL_ASIO_IDENTITY_SOURCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
```

Successor identity:

```text
InlineEqAsioProxyV034.dll
bytes 252416
SHA256 B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE
```

Build warnings were limited to already-known classes:

- C4324 alignment padding on aligned shared control structures;
- C4005 duplicate WIN32_LEAN_AND_MEAN definition in the preset-control target;
- C4127 constant probe condition;
- C4100 unused control-panel parameter;
- LNK4017 DEF DESCRIPTION ignored;
- LNK4104 exported COM symbols should be PRIVATE.

No compile, link, deterministic-probe or isolation gate failed.

**Result:** source/build gate **PASS**.

The successor remains unregistered. The accepted v0.33 proxy remains the live
rollback runtime.

**Next gate:** controlled registry-path-only substitution to the exact v0.34
DLL with preflight hash/ownership checks and deterministic rollback. Do not use
regsvr32.


## Controlled live substitution gate ready

The source/build gate passed for InlineEqAsioProxyV034.dll:

~~~text
bytes 252416
SHA256 B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE
~~~

The next gate is defined in docs/v0.34-controlled-live-substitution.md.

Only the 64-bit canonical CLSID InprocServer32 default value is substituted;
no regsvr32/self-registration is used. A mandatory rollback drill to the
accepted v0.33 hash is part of acceptance.
