# C2.7 host preflight — factory roles, aggregation and asynchronous observation

2026-12-22 local, Issue #17, base `63dee97` on `research/apo-c0-offline`.
[Trial design](2026-12-22-apo-c2-pair-design.md) · [C2.6 controls](2026-12-22-apo-c2-pair-trace.md) ·
[Qualification matrix](../windows-apo-qualification-matrix.md).

**Confirmed in a private host only:** the two lab classes can be activated
through separate COM factories, aggregated and observed from another thread.
Both original WM effects ran. This is not a paired DLL installation, an
`audiodg` result, or a test of machine-state recovery. The native control is
still [C2.2, single JBL SFX](2026-12-20-apo-c2-jbl-native.md).

## Activation boundary

C2.6's pair EXE constructed wrappers directly, so it did not test the class
selection used by `DllGetClassObject`. The EXE now exposes only the two lab
roles through that **in-process function**. No class registration, CoCreate of
an InlineEQ class or endpoint mutation. The factory copies its role before the
caller can reuse the GUID storage and assigns the role before handing out a
pointer. DLL builds still resolve only the existing neutral class. No test
class or private inspection IID is a supported deployment identity.

* `PairFactories` keeps both factories alive and requests pre/post/pre. Check
  registration identity, private inner IUnknown, the controller's public
  identity via configuration, RT, effects v3, notifications and inspection,
  rejected non-IUnknown aggregate construction and mismatched init roles,
  independent instances, reference balance and final unload eligibility.
  The sibling ordinary DLL accepts neutral and rejects both lab classes and
  the inspection interface. This CTest never activates WM or opens an endpoint.
* Manual host discovery is standalone. Streaming objects use a controller per
  instance, with the original child bound by the v3 JBL binder. Factory lifetime
  is shorter than streaming lifetime. The independent direct WM controls remain.
* Before any successful graph test, lock a real child in the first role, then
  supply a missing endpoint property store to the other. Require `E_INVALIDARG`,
  no bound child or processing lock on the failed stage, and explicitly unlock
  the good stage before releasing it. Repeat in reverse role order. Require zero
  processing calls and `DllCanUnloadNow == S_OK` after each scope. This is host
  cleanup, not proof that Windows will tear down a partial graph correctly.

## Asynchronous test

`--check-async` uses the C2.6 five stereo windows and v4 reader. Initial and
terminal snapshots bracket the run; groups 2–9 are collected by a separate
controller thread. The host publishes progress after each 64/128/256/441-frame
sequence. The sampler requests interior observations at 1/4 or 3/4 of each
window and rejects late collection. The host paces the fixture outside all
processing calls; it does not wait for a capture acknowledgement. Reader join
precedes unlock/destruction. This is deliberately not a timing benchmark.

The trace EXE alone adds a single-writer per-instance sequence stamp around
`APOProcess`, including early returns. The counters stay atomic; the observer
list gate guards lifetime and configuration outside the callback. A read
spanning a change or an odd stamp invalidates the group (ordinal zero), with
no retry or rounding. The reader test forces both overlaps deterministically
and rejects an invalid group. The positive host run does **not** show that a
particular sample happened during a callback. Three independently coherent
records are not one atomic graph snapshot. Native external capture correlation,
real event ordering, process lifetime and open-ended teardown still need work.

```text
PAIR_FACTORY_ISOLATION=PASS
PAIR_AGGREGATION_AND_PARTIAL_UNWIND=PASS orders=2
PAIR_ASYNC interior_groups=8/8 repeats=160
post calls=640 child=640 frames=142240 valid=142240 silent=0 signal=384 errors=0 latency100ns=0 changed=0
preB calls=640 child=640 frames=142240 valid=56896 silent=85344 signal=256 errors=0 latency100ns=0 changed=0
preA calls=640 child=640 frames=142240 valid=142240 silent=0 signal=256 errors=0 latency100ns=0 changed=0
PAIR_DIGITAL_QUIET frames=56896 peak=0
PAIR_OBSERVER host_pid=12116 version=4 events=45 control=0 read=0 flush=0 stop=0 lost=0
PAIR_V4_HOST=PASS groups=10 snapshots=30 lifecycle=15
```

Release PID 12116, Debug 4996 and ASan 13648 each passed both activation orders,
8/8 interior groups, zero quiet peak and 45 events with zero reported loss.
The synchronous Release control PID 3684 also passed with 45 events. No
`InlineEQ-Pair-` session remained in the `logman query -ets` check.

## Separate live-input control

Same JBL Charge 3 and WM preflight as C2.6. System32 `WMALFXGFXDSP.dll` Valid,
SHA256 `3975B4C97C2C44CC19771F7B0B1DBEDB44356B07BAE4F9F38502196F3512806F`,
both original registrations on that DLL, Both, flags 13. Selected JBL readbacks
before/after: 8 FX values, InlineEQ slot 5, WM slot 6, both DEFAULT lists,
Disable_SysFx=1. No service interruption, hardware reconfiguration or ASIO edits.

The only active render session was Chrome PID 13236 on JBL, with nonzero peak
before/after and no scan errors. Owner-provided playback, not tab attribution.
Two independent ten-second checks, one on the factory-only intermediate build
and one on the final Release build after adding the snapshot stamp. No saved
audio, new renderer or capture of microphone input. Each compared **one**
process-tree input against direct WM processing and dry samples through an
aggregated pre and post stage; neither used the two-stream ETW verdict.

Final Release result:

```text
LIVE_PAIR frames=441000 packets=1000 midstream_gaps=0 input_signal_samples=879188 dry_changed_samples=0 dry_peak_difference=0
live_post calls=1000 child=1000 frames=441000 valid=441000 silent=0 signal=997 errors=0 latency100ns=0 changed=0
live_pre calls=1000 child=1000 frames=441000 valid=441000 silent=0 signal=997 errors=0 latency100ns=0 changed=0
C2_WM_PAIR_HOST=PASS
```

No numerical dry difference, no midstream capture discontinuity flag, and
byte-exact valid output versus direct controls in these runs. This does not
establish active enhancement fidelity, physical noise, Voicemeeter routing,
sustained native stability or low-period performance.

## Reproduction and validation

From the phase 6 directory, VS 17 2022 x64, MSVC 19.44.35230, SDK 10.0.26100.0:

```powershell
cmake -S . -B .\build-c27-factories -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_REGISTER=OFF -DINLINEEQ_APO_C2_PAIR_HOST=ON -DINLINEEQ_APO_C2_PAIR_TRACE=ON
if ($LASTEXITCODE) { throw 'configure' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c27-factories --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build' }
    ctest --test-dir .\build-c27-factories -C $cfg --no-tests=error --timeout 40 -V
    if ($LASTEXITCODE) { throw 'ctest' }
}
```

Manual only after current endpoint/WM checks: `InlineEqC2PairHost.exe` with
`--check-trace` (synchronous) or `--check-async`. For owner-authorized live
input, use `InlineEqWasapiProbe.exe --active-sessions` and only then
`--chrome-pair <current-confirmed-Chrome-session-PID>` on the pair EXE.
Never reuse a historical PID. No live command in CTest.

* Trace Release, Debug, ASan Release each 6/6: NeutralContract, WasapiOffline,
  WmPairOracle, PairFactories, PairEvidenceModel (46 cases), PairSnapshotReader
  (1 positive and 25 rejections). ASan used [C2.5 flags](2026-12-22-apo-c2-pair-design.md)
  in `build-c27-ASan`; runtime dependency verified, no ASan errors reported.
* Ordinary, C1, C2 offline+host and C1+JBL+host Release controls each 2/2;
  nontrace pair Release 5/5, rejected `--check-async` and passed manual
  `--check-pair`. **31/31 CTests across eight configurations**. Original JBL
  single-role host `--check` and 29-record archived C2.2 verifier passed.

Exact test identities (bytes, SHA256; relinks vary):

```text
InlineEqC2PairHost.exe Release 118784 7B94D837EDE85D27CDA3066A01E6772C2339C9ADF88EF95C92330901141EEB0D
InlineEqC2PairHost.exe Debug 817152 0C6DC915AE17AAA117E5EFCE4FC866A9B94C9D88F261FEF54E5864AC1429AD0A
InlineEqC2PairHost.exe ASan 514048 F0F28720E8C3189070EA9F8C5DE0D747E84133BF3A2770B5130E77CB7714ED54
InlineEqApoV040.dll Release ordinary sibling 143872 B2A5806465CF8CE42DA11AB6CD0F55F396925CB06BD3992F3C86B8C57C29AB6A
InlineEqPairEvidenceTests.exe Release 37888 7F269E80D277F8B74720D6AAEAF837C52541DA0127F3C965D35374112EC986BF
InlineEqWasapiProbe.exe Release 25088 8466AC75C4AC75A4664A98A29BF593BFA18C5B3F2FA01258E4B4B0C97A7ACA32
```

**Still open before native testing:** rehearse interruption, independent recovery
and conflict handling on disposable state per C2.5. Prove an external reader and
approved deployment manifest for a separate, non-host candidate. Require fresh
approval and journal for any actual endpoint or service changes; never install
this EXE, its lab classes or the neutral sibling as a paired candidate.
