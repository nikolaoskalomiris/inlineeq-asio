# C2.5 — neutral JBL SFX/MFX trial design and offline evidence checks

2026-12-22, Issue #17, base `89d708d` on `research/apo-c0-offline`.
[Roadmap §21](../windows-apo-roadmap-v1.md) → [C2.2 native single SFX](2026-12-20-apo-c2-jbl-native.md),
[C2.3 synthetic ownership](2026-12-20-apo-c2-paired-offline.md),
[C2.4 direct versus wrapped WM controls](2026-12-20-apo-c2-wm-pair-host.md).
**Design, not deployment authority.** No native pair exists in this step.

## What the previous measurements cannot distinguish

`C1Observation.cpp` counts a block once if **any** output sample exceeds the
threshold. In an overlap, a mixer forwarding A alone can give exactly the same
signal, frame, call and child counts as one carrying both A and B. Sequential
Other/Media controls in `Verify-C2NativeTrace.ps1` do not require concurrent
streams. Its one-child, one-generation and 441-frame checks are specific to
C2.2. Keep that verifier and trace intact. Don't use it to certify a pair.

`C1Trace.cpp` filters by PID and event version, then prints independent events.
A v3 `C1::Record` has instance and lock generation, not activated wrapper CLSID,
shared plan identity or capture grouping. `Observation::Capture` can skip a
busy list. Its list order does not identify a client. Snapshots read independent
atomics, not a simultaneous image of the graph. The native reader would need
**new, explicitly versioned evidence**, not guessed columns on an old trace.

## Smallest proposed trial

* Only the recorded active JBL Charge 3 render endpoint, Windows 11 v3,
  DEFAULT, stereo float32/44100, mask 3. No mode-list edit, fallback, composite
  replacement, other endpoint, offload, exclusive or Voicemeeter experiment.
  Require a fresh hardware/driver/WM identity match; otherwise redesign.
* One temporary diagnostic binary, two **new** pre-reviewed native class IDs.
  Separate COM and canonical APO registration per class, aggregate correctly,
  bind a role in the factory before Initialize. Do not repoint the installed
  InlineEQ class. Never register the C2.3 fixture or C2.4 host roles. One
  immutable plan identifier in both classes, pinned to the approved candidate
  hash by the external manifest; new plan for each build. Distinguish run,
  engine lifetime, plan, wrapper, instance and per-instance lock generation.
* Each slot-5 SFX wraps the original WM LFX. The slot-6 MFX wraps WM GFX.
  Check actual factory **and** independent registration IDs from C2.4, not
  names, the displaced association or the shared WM module. Preserve v3 child
  discovery, notifications, state and errors. Reject wrong context, role,
  format, child, latency or partial setup. No synthetic gain or EQ anywhere,
  so no graph-wide ownership decision on the audio thread. No shared callback
  state between stages, waits, allocation, ETW calls or buffer transport.
* Windows owns activation order and teardown. No callback may wait for another
  instance to join. A partial graph is a **failed experiment** even if audio
  plays. Restore the entire trial, never convert a missing child to success.

## Controlled evidence protocol (not implemented on the endpoint)

Use two separately identifiable shared clients on the same endpoint, mode and
format. Keep both running, including valid zero periods, throughout. Record
independent successful opens, release counts and drain/stop, session inventory
and actual stream overlap. No other audible session. Bound levels and fade
transitions; this future test would be audible. No renderer in the offline test.

| Settled interval | A | B | Mixed output required per block |
|---|---|---|---|
| Quiet before | zero | zero | neither |
| A solo | L only | zero | L only |
| Overlap | L only | R only | L **and** R in the same block |
| B solo | zero | R only | R only |
| Quiet after | zero | zero | neither |

Use distinct low-level deterministic tones in the two channels. Evaluate only
steady intervals, not startup, fades, guard time or tails. Use the C1 finite
float32 magnitude threshold (> 0.00001). Count mutually exclusive L-only,
R-only and both-channel output blocks alongside C1's independent signal total.
Logical silence ignores storage. Valid zeros may count as valid, never as
signal. Require both solo responses, overlap and return to quiet with the
**same** three instances. A channel fold, crossfeed, tail in a settled window
or a quiet channel is not a pass; investigate before generalizing. This is
stronger than nonzero output, not proof of a sample-exact sum or gain. Retain
C2.4's direct byte comparison as a separate test.

Proposed collector: independently pin the new audiodg PID, start time, module
identities, plan and wrapper pair before accepting data. Observe one complete,
loss-free bounded session. Tag each requested capture at the producer, outside
processing; never reconstruct groups from event adjacency. Require one start
and one end capture per settled interval, each with exactly two SFX and one
MFX processing records. Correlate by instance, not enumeration order. Check
lock/teardown events separately: exclude only independently identified discovery
objects; reject extra processing, relock, resets, unexpected lifecycle, PID
reuse, incomplete observer drain or transport loss. Do not ignore a mismatched
record to recover a pass. Include measured lock capacity, stable child identity,
return/error/frame totals, output counters and the new stereo counts. Never
emit samples. Check clock alignment and enough interior guard time against the
client timeline. A torn or missing capture is inconclusive; never round it.

Compare cumulative counters **and deltas** per object, including monotonicity
through transitions. Require liveness in each interval. Do not sum two stream
callback counts to predict MFX cadence or require a universal 441-frame period.
A complete interval check is necessary, not sufficient for native acceptance.
Independent final unlock totals where available, successful client teardown,
owner listening and verified recovery remain separate checks.

## Deployment review and recovery requirements

1. First prove a non-deploying two-factory build and v4 producer/reader in a
   private host with the actual WM controls and synthetic inputs. Exercise
   aggregation, role mismatch, one child missing, torn captures, failure after
   each transaction step and crash recovery on disposable state. Compare an
   uninstrumented control separately for overhead. No live operation yet.
2. Obtain **new owner approval** for the exact JBL endpoint, candidate/IDs,
   audible controls, all temporary state and an interruption window covering
   AudioSrv, affected applications, Voicemeeter and ASIO recovery. The old
   single-SFX approval and scripts are not reusable. Stop on baseline drift.
3. Fresh independently readable journal before mutation: all FX values with
   names/types/raw bytes, key owner/DACL, both registry views where relevant,
   existing COM/APO registrations, absence of both candidate IDs and file,
   installed file hashes/ACLs, endpoint associations across render/capture,
   services/dependents, active sessions, route, priority and backend progress.
   Check the historical eight-value state (InlineEQ SFX, original WM slot 6,
   DEFAULT lists, Disable_SysFx=1), do not restore a seven-value driver snapshot.
4. Review the exact allowlist: stage a separate ACL-checked binary without
   replacing the installed DLL; temporary new registrations, JBL slots 5/6,
   Disable_SysFx and the agreed service interruption only. Revalidate before
   each write. Journal intent and completion durably. No security descriptor,
   protected-audio policy, scheduler, task, affinity, driver or routing edits.
   If more is required, stop. Verify both associations together before making
   the graph active. Require both candidate roles, never just module presence.
5. On success, timeout, failed activation, crash or abort, recover from that
   journal. Quiesce the trial, restore both associations and original flag
   before retiring candidate registrations. Only undo exact trial-owned state;
   halt and surface conflicts rather than overwriting third-party changes.
   Confirm unload, original service state and an independent comparison of
   values, types, ACLs, files, no candidate references or leftover trace session.
   Check playback and actual route recovery, advancing ASIO callbacks and miss
   deltas. A recovery mismatch is a failed trial even if all audio checks pass.

No Step E EQ, scheduler or installer work. A direct shared-client JBL result
would still not prove post-Voicemeeter processing on the selected A bus (§18).

## Implemented offline, 2026-12-22

[Model](../../production/phase6-windows-apo-v0.40/src/C2PairEvidence.h) and
[fixtures](../../production/phase6-windows-apo-v0.40/src/C2PairEvidenceTests.cpp).
Only the opt-in pair-host build adds `InlineEqPairEvidenceTests.exe`. No
changes to any DLL, native payload, trace reader, real-time path or ASIO source.
The executable uses the existing `C1::Record` data type, not the observer or
COM class. It tests a **normalized in-memory model**, not an ETW decoder.

**Confirmed on synthetic data:** across all 30 records (10 captures × 3
instances), the reference and both faulty alternatives have identical v3
wrapper calls, valid frames, silent frames, signal blocks, child returns,
child frames and child errors. The first fault drops B only during overlap;
the second replaces all four overlap post blocks with two L-only and two
R-only blocks. Both are rejected by the new per-block categories. This does
not invalidate the single-SFX C2.2 result or the direct samples in C2.4.

`Check` requires the plan supplied separately from the records. Test identities
are synthetic, never class registrations. The model enforces ten ordered
three-record captures with arbitrary ordering within each, stable roles,
instances, lock generations and capacities, exact endpoint, mode, v3 init,
format, zero reported latency, expected originals and consistent counters.
The A/B assignment must be the same across all five intervals. The fixture
uses 384 frames per interval, in 6 × 64, 3 × 128 and 4 × 96 frame calls for
A, B and mix respectively. Nonempty calls and at most UINT32_MAX calls per
lock are trial constraints, not Windows guarantees. The model also checks
counter conservation through unscored transition gaps. The activity test
uses finite IEEE float32 magnitudes as in C1; it is not a sample integrity test.

46 model cases: 3 expected consistent (including reversed enumeration and an
unscored transition) and 43 expected rejections. Separate checks cover the
stereo threshold, invalid/silent storage and the v3 counter comparison. These
tests **do not** establish time alignment, minimum dwell, PID lifetime, plan
provenance, observer completion, errors outside the supplied records, actual
routing, registration or recovery. Those require independent controller,
reader, lifecycle and rollback evidence. In particular a matching stereo mask
alone cannot identify a tone or rule out crosstalk at arbitrary gains.

### Reproduction and bounded results

From the phase 6 directory in a fresh tree (VS 17 2022 x64, MSVC 19.44.35230,
Windows SDK 10.0.26100.0):

```powershell
cmake -S . -B .\build-c25-evidence -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_PAIR_HOST=ON -DINLINEEQ_APO_REGISTER=OFF
if ($LASTEXITCODE) { throw 'configure' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c25-evidence --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build' }
    ctest --test-dir .\build-c25-evidence -C $cfg --no-tests=error --timeout 40 -V
    if ($LASTEXITCODE) { throw 'ctest' }
}
```

ASan Release used `build-c25-ASan`, the x64 MSVC ASan runtime directory
on process PATH, CMAKE_CXX_FLAGS_RELEASE `/O2 /DNDEBUG /fsanitize=address /Zi`,
EXE and SHARED linker flags for Release `/INCREMENTAL:NO /DEBUG`. Confirmed
`clang_rt.asan_dynamic-x86_64.dll` dependency. Ordinary Release used a fresh
`build-c25-ordinary` without pair-host. Release, Debug and ASan each passed
NeutralContract, WasapiOffline, WmPairOracle and PairEvidenceModel. Ordinary
passed the first two, with no model executable. **14/14 CTests.** No manual
WM host, renderer, browser tap, live trace, installation or service operation.

```text
V3_COUNTER_AMBIGUITY=REPRODUCED captures=10 instances=3 alternatives=2
C2_PAIR_EVIDENCE_MODEL=PASS cases=46 failed=0 NATIVE_PAIR=NOT_TESTED
```

Local `InlineEqPairEvidenceTests.exe` identities (bytes, SHA256; relinks vary):

```text
Release       27648 D9EB2521D5FB8D270302AC166F5318C31DA66F7D2236560D4B03288D4CCEE5F4
Debug        144384 5D625ECCD1E12D3294951D9C18001D367617709285631EDD382939B091D796E2
ASan Release 141824 0CFA7845BFD7914267CC49DEA4151F355125E894401622220B686C06285FAFC5
```

**Next proposed gate:** exercise producer → reader → interval checks in a
non-deploying private host. Prove capture correlation, loss rejection, role
and plan provenance, lifecycle and failure behavior before preparing any live
candidate. The current model must not emit a native acceptance verdict.
