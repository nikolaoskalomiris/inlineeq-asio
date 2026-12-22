# C2.6 — paired v4 observation in a private host and a separate Chrome input check

2026-12-22 local, Issue #17, base `f118c19`, `research/apo-c0-offline`.
[Trial design](2026-12-22-apo-c2-pair-design.md) · [WM controls](2026-12-20-apo-c2-wm-pair-host.md) ·
[Native single SFX](2026-12-20-apo-c2-jbl-native.md) · [Placement matrix](../windows-apo-qualification-matrix.md).

**Confirmed in a private process:** instrumented pre and post wrappers around
the actual WM classes produced a complete ETW lifecycle and ten correlated
capture groups. **Separately**, ten seconds of active Chrome audio matched direct
WM controls through a pre and post wrapper. Neither test placed a pair inside
`audiodg`. **No native pair or stable live APO acceptance.** No new software
installed, endpoint/driver/policy changes, service interruption, audible test
signal, saved audio or Voicemeeter routing change.

## Context and controls

Windows 11 x64 build 26300.10251; active JBL Charge 3 render endpoint
`{0.0.0.00000000}.{a241e400-aaa6-4120-8bb8-d67542198560}`. PnP parent
`BthA2dp`, `microsoft_bluetooth_a2dp_src.inf` 10.0.26100.1. Both original
x64 registrations pointed to System32 `WMALFXGFXDSP.dll`, Both, flags 13,
signature Valid, SHA256 `3975B4C97C2C44CC19771F7B0B1DBEDB44356B07BAE4F9F38502196F3512806F`.
Same factory/metadata identities as C2.4. The manual host first runs C2.4's
v3 direct/discovery and processing checks with the actual read-only JBL
property store, synthetic services/topology, **supplied** DEFAULT mode and
44100 Hz stereo float32 mask 3. No inference of Chrome's processing mode.
Selected pre/post readbacks: eight JBL FX values, existing InlineEQ slot 5,
original WM slot 6, both DEFAULT lists, Disable_SysFx=1. These readbacks are
not a rollback test. No native test was attempted with effects disabled.

## Controlled two-stream run: `--check-trace`

Only the opt-in manual EXE includes `INLINEEQ_APO_C2_PAIR_TRACE`. The native
v3 event and single-role paths remain separate. The **APO initialization**
version is still 3. The **host telemetry** uses a distinct provider and version
4, not a fourth Windows APO API. C1's v3 counters remain the base; three
additional lock-free stereo counters classify L-only, R-only and both-channel
valid output blocks. Logical silence is not sampled. No calls to ETW, QPC,
allocation or locks were added to APOProcess. The extra diagnostic scan is
not part of any DLL. Host QPC measurements surround calls from the outside.

The controller starts a uniquely named real-time ETW session, not a file.
It expects its own PID, a fresh run GUID, fixed test plan and C2.4 lab roles.
The producer supplies the wrapper ID from construction and actual child IDs
from binding/lock. Each explicit quiescent capture carries one group ordinal
for the whole live list. No grouping by arrival adjacency. The bounded reader
copies 272-byte x64 records, checks header versus payload PID, run, plan,
version, size, unique instance lifecycle and terminal counts. It requires a
clean drain/stop and no loss. The C2.5 checks score the five intervals only
after the complete lifecycle is present. This is a private fixed-topology
contract, not a portable trace schema or independent build attestation.

Two real WM LFX instances and one GFX on their sum, each compared with its
own direct WM control. Five windows: quiet, A left, A+B, B right, quiet.
Each window has eight repetitions of 64/128/256/441 host frames. A continues
with valid zeros, B uses logical silence when inactive. The stream and mixed
outputs matched direct controls byte for byte for valid samples; flags and
frame counts matched. No WM transforms seen in this configuration.

```text
post calls=160 child=160 frames=35560 valid=35560 silent=0 signal=96 errors=0 latency100ns=0 changed=0
preB calls=160 child=160 frames=35560 valid=14224 silent=21336 signal=64 errors=0 latency100ns=0 changed=0
preA calls=160 child=160 frames=35560 valid=35560 silent=0 signal=64 errors=0 latency100ns=0 changed=0
PAIR_DIGITAL_QUIET frames=14224 peak=0
PAIR_OBSERVER host_pid=10464 version=4 events=45 control=0 read=0 flush=0 stop=0 lost=0
PAIR_V4_HOST=PASS groups=10 snapshots=30 lifecycle=15
```

The quiet result is an exact zero digital peak on this finite fixture, not a
physical noise-floor measurement. The stereo counts alone cannot prove a
sample-exact sum; the independent direct comparisons are important. Three
further runs (Release PID 5356, Debug 10784, ASan 3516) each reported the same
45-event clean observer, full groups, zero quiet peak and host pass. `logman
query -ets` confirmed no `InlineEQ-Pair-` session remained.

## Separate real-input run: `--chrome-pair 13236`

The owner supplied ongoing YouTube playback for live testing. The session
probe reported four active render endpoints, one active session (chrome.exe
PID 13236 on JBL), zero scan errors; the same session remained active after.
Process-tree loopback cannot identify a tab. No microphone, rerender or product
transport. The tap required exactly this one active JBL session before and
after. A single unsplit stereo stream went through the LFX wrapper and then
GFX; there was no invented second browser stream. Each was compared with
independent direct processing, not with a recording. This run uses synchronous
per-instance counters, **not** the controlled two-stream v4 ETW verdict.

```text
LIVE_PAIR frames=441000 packets=1000 midstream_gaps=0 input_signal_samples=879210 dry_changed_samples=0 dry_peak_difference=0
live_post calls=1000 child=1000 frames=441000 valid=441000 silent=0 signal=997 errors=0 latency100ns=0 changed=0
live_pre calls=1000 child=1000 frames=441000 valid=441000 silent=0 signal=997 errors=0 latency100ns=0 changed=0
```

QPC time per 441-frame **host** call in this one Release run, microseconds:

| Path | n | p50 | p99 | max |
|---|---:|---:|---:|---:|
| Direct LFX | 1000 | 0.600 | 1.800 | 2.500 |
| Wrapped LFX | 1000 | 0.600 | 1.700 | 10.600 |
| Direct GFX | 1000 | 0.300 | 0.900 | 1.200 |
| Wrapped GFX | 1000 | 0.400 | 1.200 | 1.900 |

Dry comparison is numerical, relative to the tapped float32 after any capture
conversion. The wrapper/direct valid comparison is byte-exact. No detected
midstream discontinuity means no such WASAPI packet flag after packet one,
not an underrun/glitch verdict for the speaker. Do not subtract quantiles,
extrapolate to 64 samples or infer end-to-end delay, acoustic noise, active
enhancement fidelity, long-running stability or Voicemeeter output behavior.

## Reproduction and validation

From `production/phase6-windows-apo-v0.40`, VS 17 2022 x64, MSVC 19.44.35230,
SDK 10.0.26100.0. New non-registering build trees only:

```powershell
cmake -S . -B .\build-c26-trace -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_PAIR_HOST=ON -DINLINEEQ_APO_C2_PAIR_TRACE=ON -DINLINEEQ_APO_REGISTER=OFF
if ($LASTEXITCODE) { throw 'configure' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c26-trace --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build' }
    ctest --test-dir .\build-c26-trace -C $cfg --no-tests=error --timeout 40 -V
    if ($LASTEXITCODE) { throw 'ctest' }
}
```

Manual only: check WM binary/registration, endpoint and source anew. Run
`InlineEqWasapiProbe.exe --render-capabilities`, `--active-sessions`, then
`InlineEqC2PairHost.exe --check-trace` for the real WM synthetic-input check.
Use `--chrome-pair <current-confirmed-Chrome-session-PID>` only for authorized
input, not a stale PID. Never register host identities or deploy this tree.

First host compile: MSVC C2065 (`GUID_NULL` unavailable under the observer's
GUID include order) and C4459 (`pre` hides the host role). Replaced shared
sentinels with `GUID{}` and renamed the local to `isPre`. Focused host/reader
build and tests passed. One combined control command timed out at the tool
boundary while MSBuild continued. Checked processes and per-tree CTest logs
before proceeding. Final results after adding the capability query:

* Trace Release, Debug and ASan Release each 5/5: NeutralContract,
  WasapiOffline, WmPairOracle, PairEvidenceModel and PairSnapshotReader.
  46 model cases; reader one positive and 24 rejections including wrong
  envelope, PID, role, group, generation, counters, loss and lifecycle.
  `build-c26-ASan` used the [C2.5 ASan flags](2026-12-22-apo-c2-pair-design.md),
  x64 ASan runtime dependency verified. No reported ASan error.
* Release controls: ordinary, C1, C2 offline+host and C1+JBL+host each 2/2;
  C2.4 pair-host-only 4/4. **27/27 CTests** in the final matrix. No automatic
  hardware test. Nontrace pair EXE rejects both new commands. Trace EXE rejects
  PID 0, overflow and trailing letters. Trace without host rejected by CMake.
  Saved native C2.2 trace still verifies (29 records); not a new native result.

Exact local identities, bytes and SHA256 (relinks vary):

```text
InlineEqC2PairHost.exe Release 100352 439D752B0CC11EA0926E1B95BC492A027CCE00E70FBD55FD2DEECD84BDFA716A
InlineEqC2PairHost.exe Debug 753152 7670FD0DE3913C32FDC8F5AB717A3FAF2E4371B4F465F4528A6CF41B1C9F689C
InlineEqC2PairHost.exe ASan 458240 AE9B5C31580F938AE3A0141451A9F2DBD0F8F33F161D50BD2E4C9CF884E7E4CB
InlineEqWasapiProbe.exe Release 25088 F96C56238587488FD1114F57382F41668C31F16F2C06AAD0E15912D06A84A531
```

## Remaining difference from native acceptance

The host calls its own constructors and can pause between blocks. It does not
exercise two registered COM factories, engine aggregation, asynchronous sampling
or an independently pinned deployment manifest. A native reader must not assume
it sees exactly 45 events or a final unlock from a long-lived mix. Next proposed
gate: prove two-role factory/aggregation, independently bound run and capture
identity, loss/partial-activation rejection and recovery rehearsal on disposable
state. Then separately authorize a reversible native trial with real playback,
controlled overlap, stable running, independent restoration and owner listening.
