# Voicemeeter proxy lifecycle observation - 2026-12-04

Status: **Confirmed target-topology lifecycle measurement**

## Scope

This record covers the bounded v0.32 observer substitution in the validated
target topology:

```text
Voicemeeter Potato A1
  -> InlineEQ proxy lifecycle observer v0.32
  -> Yamaha Steinberg USB ASIO
  -> UR22mkII
```

Runtime configuration remained:

```text
sampleRate=96000
bufferSize=64
inputLatency=224
outputLatency=224
outputChannels=0,1
outputEntries=2,3
sampleType=18  (ASIOSTInt32LSB)
```

The observer run was followed by mandatory restoration of the validated v0.12
registration/runtime.

## Snapshot 1

```text
callbackCount=42737
callbackAverageUs=101.149
callbackMaximumUs=298.700
callbackDeadlineMisses=0

observerCallbackEntries=42737
observerDirectProcessTrue=42737
observerDirectProcessFalse=0
observerMaximumConcurrentCallbacks=1
observerOverlapEntries=0
observerSameThreadRecursiveEntries=0
observerCallbackThreadChanges=0
observerTimeInfoCallbacks=42737
observerLegacyCallbacks=0
observerNonAlternatingBufferTransitions=0
observerSamplePositionDeltaMismatches=0

observerHostCallbackEntries=42737
observerHostCallbackReturns=42737
observerMaximumHostCallbackDepth=1

observerHostOutputReadyCalls=42737
observerHostOutputReadySemanticInside=42737
observerHostOutputReadySemanticOutside=0
observerHostOutputReadyWhileHostCallbackActive=42737
observerHostOutputReadySameCallbackThread=42737
observerHostOutputReadyOtherThread=0
observerHostOutputReadyPendingAlreadyTrue=0

observerBackendOutputReadyDeferredCalls=42737
observerBackendOutputReadyDirectCalls=0
observerBackendOutputReadyAseOk=42737
observerBackendOutputReadyNotPresent=0
observerBackendOutputReadyOther=0

observerAsioOverloadMessages=0
observerAsioResyncRequests=0
observerAsioResetRequests=0
observerAsioLatencyChanges=0
observerAsioBufferSizeChanges=0
observerSampleRateDidChangeCallbacks=0

observerPreEqNonZeroBlocks=39099
observerPreEqAllZeroBlocks=3638
observerLastNonZeroCallbackSequence=42737
```

## Snapshot 2

After the bounded observation window:

```text
callbackCount=59413
callbackAverageUs=100.964
callbackMaximumUs=298.700
callbackDeadlineMisses=0

observerCallbackEntries=59413
observerDirectProcessTrue=59413
observerDirectProcessFalse=0
observerMaximumConcurrentCallbacks=1
observerOverlapEntries=0
observerSameThreadRecursiveEntries=0
observerCallbackThreadChanges=0
observerTimeInfoCallbacks=59413
observerLegacyCallbacks=0
observerNonAlternatingBufferTransitions=0
observerSamplePositionDeltaMismatches=0

observerHostCallbackEntries=59413
observerHostCallbackReturns=59413
observerMaximumHostCallbackDepth=1

observerHostOutputReadyCalls=59413
observerHostOutputReadySemanticInside=59413
observerHostOutputReadySemanticOutside=0
observerHostOutputReadyWhileHostCallbackActive=59413
observerHostOutputReadySameCallbackThread=59413
observerHostOutputReadyOtherThread=0
observerHostOutputReadyPendingAlreadyTrue=0

observerBackendOutputReadyDeferredCalls=59413
observerBackendOutputReadyDirectCalls=0
observerBackendOutputReadyAseOk=59413
observerBackendOutputReadyNotPresent=0
observerBackendOutputReadyOther=0

observerAsioOverloadMessages=0
observerAsioResyncRequests=0
observerAsioResetRequests=0
observerAsioLatencyChanges=0
observerAsioBufferSizeChanges=0
observerSampleRateDidChangeCallbacks=0

observerPreEqNonZeroBlocks=55775
observerPreEqAllZeroBlocks=3638
observerLastNonZeroCallbackSequence=59413
```

## Observation-window deltas

The two snapshots differ by:

```text
callbacks                               +16676
directProcess=true                      +16676
directProcess=false                         +0
overlap entries                              +0
same-thread recursive entries                +0
host outputReady calls                  +16676
host outputReady semantic-inside        +16676
host outputReady semantic-outside            +0
host outputReady same callback thread   +16676
host outputReady other thread                +0
pending-already-true                         +0
backend outputReady deferred            +16676
backend outputReady direct                   +0
backend outputReady ASE_OK              +16676
pre-EQ nonzero blocks                   +16676
pre-EQ all-zero blocks                       +0
```

All callback continuity and backend-notification error counters remained zero.
The cumulative maximum callback-start gap was 31468 us in both snapshots, so
that maximum occurred before snapshot 1 and did not increase during the bounded
capture. This counter does not localize or explain that earlier gap.

## Confirmed target lifecycle

For all 59413 observed callbacks:

1. Yamaha entered through `bufferSwitchTimeInfo`.
2. `directProcess` was true.
3. No callback overlap or recursion occurred.
4. Voicemeeter processed synchronously on the callback thread.
5. Voicemeeter called proxy `outputReady()` exactly once while the forwarded
   host callback was still active.
6. That call was on the same callback thread.
7. No second in-callback outputReady arrived while the proxy pending bit was
   already set.
8. The observer/v0.12 semantics returned `ASE_OK` to Voicemeeter, allowed the
   forwarded callback to return, applied EQ, then called Yamaha
   `outputReady()`.
9. Every resulting Yamaha `outputReady()` returned `ASE_OK`.
10. No direct/outside-callback backend outputReady path was used.

The actual measured ordering is therefore:

```text
Yamaha callback
  -> proxy forwards Voicemeeter callback (directProcess=true)
     -> Voicemeeter fills output
     -> Voicemeeter calls proxy outputReady()
        -> proxy marks pending and returns ASE_OK
     -> Voicemeeter callback returns
  -> proxy EQs the known buffer
  -> proxy calls Yamaha outputReady()
     -> ASE_OK
```

## Contract disposition

### Confirmed - exact target topology

The observed Yamaha/Voicemeeter 96 kHz / 64-sample topology remains entirely
inside the synchronous subset in which v0.12's current post-host-return EQ
ordering is valid:

- `directProcess=true` on every observed callback;
- no deferred host processing beyond callback return was observed;
- no recursive/overlapping callback ownership was observed;
- host output completion was signaled once inside the forwarded callback;
- no outside/cross-thread/duplicate host outputReady behavior was observed;
- backend outputReady succeeded on every observed call.

Therefore the ASIO callback-contract investigation no longer blocks Phase 3
runtime validation **for this exact validated target topology**.

### Confirmed - generic defect remains

This result does not make v0.12 generically ASIO-safe. Its source still has the
previously proven generic defects:

- it treats callback return as completion even when a future host could supply
  `directProcess=false`;
- `insideHostCallback_` and `pendingOutputReady_` are not recursion-safe;
- an in-callback host outputReady receives fabricated `ASE_OK` before the
  actual backend result is known.

No observed target callback exercised those unsafe branches.

A future general successor must therefore replace the single boolean/pending
bridge with guarded completion semantics that either handles or fail-closes on
unsupported lifecycle shapes. This remains required before broader
backend/rate claims or final generic production release.

## Next bounded project step

Resume the paused Phase 3 v0.31 staged-live publication validation against the
restored validated v0.12 Yamaha/Voicemeeter 96 kHz / 64-sample path.

Do not infer safety for other hosts, backends, sample rates or callback
lifecycle shapes from this target-specific observation.
