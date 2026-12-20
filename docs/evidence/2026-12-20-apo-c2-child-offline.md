# C2.1 — one required pre-mix child, offline only

2026-12-20 (owner machine, local time). Issue #17; local working tree on
`research/apo-c0-offline`, base `756ac6bf3b7a458665dddd34d3d78a6ab207e600`.
Follows [C1 native JBL control](2026-12-19-apo-c1-native.md) and the
[C2 placement research](2026-12-19-apo-c2-placement.md).

**Confirmed offline:** the actual phase 6 DLL can preserve one injected test
APO's output, including a tail on silent input. The probe verifies execution,
not just initialization. **Unknown:** whether the JBL's original slot-5 effect
will negotiate, lock, execute and sound correct in this chain. No Windows
endpoint, effect association, installed DLL, registry, AudioSrv, ASIO or
Mixomo change was part of this test. No native C2 acceptance or EQ test.

## Decision and boundary

Read `C:\dev\mixomo`, `v3-exp` at `b3c6ef3d801e24141435eb455fe1817aa5a1e351`,
`EqualizerAPO/EqualizerAPO.cpp:87–100,184–232,265–282,347–359,396–428,460–515`.
Use the original's RT and configuration interfaces; process it first, then
consume its result in place. Unlike a compatibility fallback that can drop a
failing child, a **required** child must succeed. An unpreserved effect cannot
be scored as a successful placement. See also the SDK contracts for
[format negotiation](https://learn.microsoft.com/windows/win32/api/audioenginebaseapo/nf-audioenginebaseapo-iaudioprocessingobject-isinputformatsupported)
and [reset](https://learn.microsoft.com/windows/win32/api/audioenginebaseapo/nf-audioenginebaseapo-iaudioprocessingobject-reset).

`INLINEEQ_APO_C2_OFFLINE` defaults OFF. Only the opt-in DLL contains
`C2CreateWithChild`, an unaggregated offline construction seam accepting an
already constructed object and its expected CLSID. The standard class factory
still creates the neutral control. C2 excludes C1 and build-time registration;
the C2 DLL's self-registration and removal entry points return `E_ACCESSDENIED`
by construction. Neither entry point was called. `dumpbin /imports` showed no
matches for RegCreate, RegSetValue, RegDelete, RegisterAPO or CoCreateInstance
in this Release C2 DLL. It is not a deployment candidate.

* Check registration identity, reject null and both InlineEQ classes, require
  in-place capability and one compatible input/output. Acquire RT and config
  interfaces before exposing the wrapper. Forward v1/v2 initialization in a
  private copy with the child's CLSID, retaining the supplied mode/discovery
  metadata. Do not retry a failed child initialization on that object.
* The wrapper owns the matching linear-format contract. Require exact child
  support, including on a direct lock; do not adopt closest-only formats.
  Check frame mapping at the lock capacity, validate actual frame counts per
  block, and cache the locked child's nonnegative latency. InlineEQ adds none.
  Roll back a successful child lock if subsequent checks fail. Do not publish
  a parent lock on a partial setup. An unlock failure prevents re-lock.
* One child RT call per accepted block. The wrapper separates property metadata
  for aliased calls, not the audio. The child writes to the final output buffer.
  Pass logical silence to the child and trust only validated output flags,
  counts and buffer identity. A failed block becomes `BUFFER_INVALID`, zero
  frames, never a dry substitute. Invalidating metadata cannot undo samples a
  child has already written. No RT format calls, reference changes, audio FIFO,
  added worker, locks, logging or allocation in the wrapper's processing path.

## Test and failure evidence

`C2ChildTests.cpp` drives the sibling DLL through the existing offline probe.
The child fixture is a synthetic stereo float32 / 44100 Hz effect, capacity four
frames. It halves valid samples once, can emit 0.125 on logical silence, mark
valid input silent or return deliberately bad metadata. This is not a filter
or a simulation of WM audio internals.

* The first test build exposed MSVC C3312 (missing `<initializer_list>` in the
  fixture). Once corrected, the pre-implementation probe failed at
  `C2ChildTests.cpp:328: create` (missing test export), after the neutral matrix
  passed. The first implementation passed the initial suite.
* An expanded test then failed at `C2ChildTests.cpp:276: r.RejectsProcessing()`:
  the child returned `E_FAIL` from `Reset` but the next block still dispatched.
  A lock-free failure flag now rejects further processing in that lock interval
  without losing the obligation to unlock. The narrow Release retest passed.
* The final probe also checks rejected identities and missing interfaces,
  discovery, private init data, input and output negotiation failures, lock
  refusal, post-lock frame/latency failures and failed rollback, re-lock,
  destruction while locked, balanced references and DLL unload. Audio checks
  include two independent instances, separate and aliased properties, no dry
  pre-copy, no RT child refcount calls, zero/full capacity, v2 timestamps,
  silent tails, invalid counts/flags, redirection, bad signatures and overlap.

| x64 build | NeutralContract | WasapiOffline |
|---|---|---|
| C2 Release | PASS | PASS |
| C2 Debug | PASS | PASS |
| C2 AddressSanitizer Release | PASS | PASS |
| Ordinary Release, C2 default OFF | PASS | PASS |
| C1 Release, C2 default OFF | PASS | PASS |

All include the existing 1,820 extensible + two legacy neutral cases (not a
child format matrix). The ordinary and C1 probes confirmed the injection export
was absent. No live CLI or manual trace was run. The C2 probe reported:

```text
C2_IDENTITY_INITIALIZATION_AND_RELEASE=PASS
C2_NEGOTIATION_LATENCY_AND_LOCK_ROLLBACK=PASS
C2_CHILD_ONCE_OUTPUT_FLAGS_BOUNDS_AND_ISOLATION=PASS
C2_OFFLINE_CHILD_CONTRACT=PASS
NEUTRAL_APO_CONTRACT=PASS
```

## Reproduction

Visual Studio 2022 x64, MSVC 19.44.35230, SDK 10.0.26100.0. From
`production/phase6-windows-apo-v0.40` in PowerShell:

```powershell
cmake -S . -B .\build-c2-offline-x64 -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_OFFLINE=ON -DINLINEEQ_APO_C1=OFF -DINLINEEQ_APO_REGISTER=OFF
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c2-offline-x64 --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build failed' }
    ctest --test-dir .\build-c2-offline-x64 -C $cfg --timeout 40 --output-on-failure
    if ($LASTEXITCODE) { throw 'CTest failed' }
}
```

For ASan use a separate `build-c2-asan-x64` tree with the same options plus
`'-DCMAKE_CXX_FLAGS_RELEASE=/O2 /DNDEBUG /fsanitize=address /Zi'`,
`'-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /DEBUG'` and
`'-DCMAKE_SHARED_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /DEBUG'`. The post-build
probe passed but the first standalone CTest reported `0xc0000135` for both
executables. `dumpbin /dependents` confirmed `clang_rt.asan_dynamic-x86_64.dll`
in the DLL and both probes. Prepending MSVC's `14.44.35207\bin\Hostx64\x64`
directory to the **test process** PATH fixed CTest without rebuilding (2/2,
no ASan diagnostics). For the ordinary/C1 Release controls use separate fresh
trees with C2 omitted, registration OFF and C1 OFF/ON respectively.

C2 offline Release identities for this run only (bytes and SHA256; relinks vary):

```text
InlineEqApoV040.dll          140288  87B283E7C647C7A78322CBC348FB09E22D7825DCEA6C20688BEF558638D7BBA0
InlineEqNeutralApoProbe.exe   66560  A391F59CF0D79B75A5DF7600CEE1909A3995C21187498C541DE734A8F5820741
InlineEqWasapiProbe.exe       22528  F9B1D7FDDA60764B13C3D9DFE7BB82A2217B4B274A13D793F31C115785A71757
```

## Next: C2.2, not authorized by these results

Design a separately instrumented native candidate, not an installation of this
fixture. Confirm original class identity from the driver baseline, not the
currently attached InlineEQ slot. Validate live activation/aggregation,
initialization and effect-list requirements. Instrument child execution and
failures independently of wrapper activity. A shared module name cannot
identify the two WM classes. No claim about non-in-place children, transforms,
other endpoints, actual latency or artifact behavior follows from this gate.

Before any live trial obtain explicit approval and a fresh preflight/snapshot.
Use C1 SFX-only as control, leave slot 6 and DEFAULT lists alone, require
correlated playback, one child pass, and independently verified exact restoration.
Do not confuse the historical seven-value pre-attach snapshot with the last
observed eight-value rollback state. Paired placements and Step E EQ remain later.
