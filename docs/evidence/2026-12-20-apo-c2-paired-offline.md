# C2.3 — paired render stages and single-pass ownership, offline only

2026-12-20, local working tree on `research/apo-c0-offline`, base
`756ac6bf3b7a458665dddd34d3d78a6ab207e600`, Issue #17. Follows the
[selector research](2026-12-19-apo-c2-placement.md),
[single-child contract](2026-12-20-apo-c2-child-offline.md) and
[native JBL SFX-only control](2026-12-20-apo-c2-jbl-native.md).

**Confirmed offline:** three independently locked objects of the phase 6
sibling DLL processed two simulated streams and their sum. Each original ran
before its stage's test correction. One plan selected either a pass on each
stream or a pass on the mix, not both. The six cases passed. This is not a
native paired installation, real device selection, product EQ or latency test.
No device, registry, service, ASIO, scheduling or Voicemeeter operation was
needed. No C2.2 binary was replaced and no one-shot script was replayed.

## Graph contract

`C2RenderPlan.h` describes one render route and one active mode, with two
required original classes and distinct test-only pre/post identities. The
controller specifies a single owner slot. Unknown ownership elsewhere on the
same route, a known other correction, a missing owner, an incompatible family,
a repeated class/metadata identity or a self-reference cannot be accepted by
this experiment. Two streams may use the same pre-mix class, but cannot reuse
the same child COM object. The three instances are not inferred from a PID.

`C2CreateStage` exists only in `INLINEEQ_APO_C2_OFFLINE`. The wrapper checks
its stage CLSID at initialization and reports it in its own registration copy.
No stage is registered. The DLL validates the entire requested pair and binds
one expected original per object. Only the resolved role and owner flag are
needed by a constructed instance. The existing neutral and single-child paths
remain controls. No DSP or processing policy is loaded in the audio callback.

`C2TestGraph.h` is **probe-side** setup, mixing and teardown, not a component
of a Windows transport. It takes the plan by value before querying a child,
checks canonical COM identities, then locks A, B and post. It publishes the
usable capacity only after all locks succeed. Failed setup unwinds in reverse,
including after an unlock error; no partially initialized graph becomes usable.
This is object/lock cleanup, not installer or registry rollback. The caller must
keep the referenced COM inputs alive through startup. The test models a
synchronous reentrant selection change, not concurrent writes to shared memory.

The reference defaults to post-mix if installed (`C:\dev\mixomo`,
`filters/StageFilterFactory.cpp:29–42`). These tests exercise both explicit
owners. They do not select a shipping default or discover other corrections.

| Slot pair | Synthetic initialization | Owner cases |
|---|---|---|
| LFX/GFX | v1 | LFX or GFX |
| SFX/MFX | v2 | SFX or MFX |
| SFX/EFX | v2 | SFX or EFX |

Only one mode was mixed, so this cannot test the distinction between mixing
one mode (MFX) and processing the whole endpoint (EFX). It does not imply the
real WM child supports v2 effect discovery; C2.2 used v3. Distinct test IDs
are not deployment CLSIDs. Same-class original pairs, unknown routes, multiple
modes, offload and composite chain handling are outside this model.

## Evidence from samples, not setup messages

The fixture uses 44.1 kHz stereo float32 with an in-place half-gain marker in
the owning wrapper. Each valid pre child computes `x/2 + 1/8`; the host sums
the two outputs; the post child computes `mix/2 - 1/16`. The biases make
processing order observable. For A=1/2 and B=1/4, the expected first sample is:

| Marker location | Result |
|---|---:|
| Neither (incorrect) | 1/4 |
| Both pre streams only | 3/32 |
| Mixed stage only | 1/8 |
| Both pre streams and mixed stage (incorrect) | 3/64 |

All four valid stereo samples and both upstream outputs are compared with
independent exact expected values. Also checked: actual initialization sizes,
one lock per node, call counts and per-node latency, no processing-time child
reference changes, silent and invalid flags, a post-child tail from a silent
mix, buffer sentinels, and rejecting a malformed pre output before the post
call. Invalid output is not a dry fallback; a child may already have written
samples before its return is rejected. Mono float and stereo PCM16 are rejected
by the paired fixture at negotiation and lock, not by the general neutral APO.

Eight injected setup/cleanup failures cover first init, second lock, missing
post RT, post init, format, lock, post-lock latency and a rollback unlock error.
Missing and reused child objects fail before initialization. After a successful
start the expected unlock sequence is post → B → A. The probe checks release,
no calls after teardown and no retry of a partial graph.

## Failure history and corrections

* Before the new export existed, the single-child gate passed, then
  `C2ChildTests.cpp:600: stage` failed as expected. Adding the opt-in paired
  entry point and marker passed the first six cases.
* The expanded Release probe failed at `C2ChildTests.cpp:562`:
  `a.Run(first.graph) && a.z[0] == 0.125f && a.y[0] == 0.25f`.
  The controller originally passed the plan by reference. A child changing
  the next owner during A's initialization could give B and post a different
  decision. Snapshot the plan, child pointer array and context before any COM
  call. A second graph sees the new choice; its creation and teardown no
  longer change the first graph. Narrow Release probe and NeutralContract passed.
* A new Release test then failed at `C2ChildTests.cpp:595`:
  `!data.Run(f.graph) && !data.mix.u32ValidFrameCount && data.mix.u32BufferFlags == BUFFER_INVALID`.
  Aliasing across two in-place streams could reprocess the same samples. The
  probe mixer now checks disjoint spans, signatures, alignment, flags and frame
  bounds before dispatch. Seven malformed input batches were rejected without
  child calls, followed by a successful valid batch. Narrow Release retest passed.

## Validation and reproduction

Visual Studio 17 2022 x64, MSVC 19.44.35230.0, Windows SDK 10.0.26100.0.
From `production/phase6-windows-apo-v0.40` in PowerShell, use a separate tree:

```powershell
cmake -S . -B .\build-c23-pair-x64 -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_OFFLINE=ON -DINLINEEQ_APO_C2_HOST=OFF -DINLINEEQ_APO_C2_JBL=OFF -DINLINEEQ_APO_C1=OFF -DINLINEEQ_APO_REGISTER=OFF
if ($LASTEXITCODE) { throw 'configure failed' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c23-pair-x64 --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build failed' }
    ctest --test-dir .\build-c23-pair-x64 -C $cfg --timeout 40 --output-on-failure
    if ($LASTEXITCODE) { throw 'CTest failed' }
}
```

The paired tests are part of `NeutralContract`. `WasapiOffline` runs only the
self-test. Both passed in **seven configurations (14/14)**:

* `build-c23-pair-x64` Release and Debug, and `build-c23-asan-x64` Release
  with the [C2.1 ASan flags and per-process runtime PATH](2026-12-20-apo-c2-child-offline.md).
  `dumpbin /dependents` confirmed the x64 ASan runtime in DLL and both probes;
  no sanitizer diagnostics were reported.
* `build-c23-control-host` Release (offline + host ON); the manual host was
  compiled, not invoked. All four offline configurations passed paired tests.
* `build-c23-control-ordinary`, `build-c23-control-c1` and
  `build-c23-control-jbl` Release (defaults, C1, and C1 + JBL + host respectively).
  Each confirmed absence of the three injection exports. These three are
  regression controls, not additional paired passes. Registration OFF for all.

Existing 1820 extensible and two legacy neutral cases passed; this is not a
paired format matrix. The offline Release DLL import check found none of
RegCreate, RegSetValue, RegDelete, RegisterAPO or CoCreateInstance. The saved
C2.2 native trial's seven artifact hashes still matched its record and its
**existing** trace passed the read-only verifier (29 records).

```text
C2_STAGE_IDENTITIES_AND_ROUTE_GUARDS=PASS
C2_TWO_STREAMS_ONE_MIX=PASS (3 slot pairs x 2 owners)
C2_GRAPH_SNAPSHOT_AND_ISOLATION=PASS
C2_PAIRED_BUFFER_ISOLATION=PASS
C2_PARTIAL_GRAPH_REJECT_AND_UNWIND=PASS
C2_PAIRED_OWNERSHIP=PASS
```

Exact `build-c23-pair-x64/Release` identities for this run (bytes, SHA256):

```text
InlineEqApoV040.dll          141824 30AAAF9CC6F39E61AE7F501A90A85152BEEE564EF263CABB87557C85036D8007
InlineEqNeutralApoProbe.exe   90624 AC9A3CE39F0FADBA769C531C729591E4AD7256CEA0B26522C6A3613A20B6D75F
InlineEqWasapiProbe.exe       23552 99B7D6E16A60DF86BDE2EF2323C93C90A629EECF4EA4F3419456E6447C668DCE
```

## Next proposed comparison

First validate the actual original WM **post** class in a separate v3 host,
including its distinct factory/metadata identities, discovery, format, lock,
flags, child returns, latency and independent two-stream sum versus direct WM
controls. Do not send the synthetic marker to an endpoint. Windows owns graph
construction; a future native pair needs a consistent configuration generation
and independent per-stage evidence, not the probe's in-process coordinator.
Only then consider a separately approved paired JBL SFX/MFX trial with a new
rollback journal. The post-Voicemeeter requirement remains separate: an actual
shared output stream from the selected A bus is needed. Nothing here proves
native placement on that route, prevents double EQ across real backends or
changes the working Yamaha ASIO path.
