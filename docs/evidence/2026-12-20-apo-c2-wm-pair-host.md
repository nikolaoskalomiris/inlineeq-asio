# C2.4 — two real WM LFX streams and the original WM GFX in a v3 host

2026-12-20, local working tree on `research/apo-c0-offline`, starting from
`30f890b4a623349ce90473222dd22002d3bdfd60`, Issue #17. Follows the
[original WM identities](2026-12-20-apo-c2-wm-host.md),
[native SFX-only control](2026-12-20-apo-c2-jbl-native.md) and
[synthetic ownership model](2026-12-20-apo-c2-paired-offline.md).

**Confirmed in a separate process:** the original slot-6 WM GFX class passed
v3 discovery, format negotiation, lock and actual processing of the sum of two
streams. At both LFX instances and at GFX, independent direct WM controls and
InlineEQ-wrapped WM instances agreed on flags and on every valid output byte.
All three wrapped originals returned once per block. The direct originals
changed no blocks here. This is a neutral comparison, not active enhancement
fidelity, paired deployment, an EQ pass or a Voicemeeter routing result.

## Boundary and inputs

Only the new `InlineEqC2PairHost.exe` compiles the two lab roles and the
synchronous observation accessors. It links the wrapper, child and observer
sources into the executable. It does **not** load or test a deployable InlineEQ
DLL, use the C2.3 half-gain marker or infer Windows graph behavior. The regular
DLL in the same build tree is only the ordinary offline CTest control.
The C2.2 JBL DLL configuration still binds only slot 5. Neither the new host
nor any CTest installs an effect. No capture, render, audio-service restart,
ASIO change, priority change, new ETW session or one-shot script replay.

* Windows x64, MSVC 19.44.35230, SDK 10.0.26100.0. System32
  `WMALFXGFXDSP.dll` signature Valid, SHA256
  `3975B4C97C2C44CC19771F7B0B1DBEDB44356B07BAE4F9F38502196F3512806F`.
  Both original x64 COM paths pointed there, ThreadingModel Both, APO flags 13.
* Read the specific active JBL render endpoint
  `{0.0.0.00000000}.{a241e400-aaa6-4120-8bb8-d67542198560}`, its read-only
  property store and mix format (extensible float32, stereo mask 3, 44100 Hz).
  No client stream initialized. DEFAULT is **supplied** to the host, not
  inferred from an engine session. Synthetic single-device collection,
  no optional services. Effect configuration is not the native graph's.
* Use a System32 factory for direct controls and the existing v3 JBL binder
  with explicit pre/post roles for wrapped controls. Require the independently
  established factory → registration metadata mapping, not a DLL-name match:

| Original | Requested factory | Expected registration ID |
|---|---|---|
| LFX, slot 5 | `{C9453E73-8C5C-4463-9984-AF8BAB2F5447}` | `{62DC1A93-AE24-464C-A43E-452F824C4250}` |
| GFX, slot 6 | `{13AB3EBD-137E-4903-9D89-60BE8277FD17}` | `{637C490D-EEE3-4C0A-973F-371958802DA2}` |

## Checks and results

Rejected a factory ID as a wrapper role and a pre-role init on a post wrapper.
Used separate discovery objects. Both list APIs returned S_OK and zero entries
on both paths for both classes, with and without a change event. Discovery
wrappers refused locking. For processing, checked six distinct canonical WM
IUnknown identities, three distinct wrapper instance IDs, exact input/output
format support, identity frame mapping at capacity, and matched locked latency.
The wrappers use the original effect before returning output. Synchronous
post-call reads of existing C1 counters check **actual WM returns**, child
frames, errors, signal and valid/silent output totals against the direct
results after each block. This does not add work to the native RT loop.

For each of 64, 128, 256 and 441 frames: A+B, A only, B only, both silent.
Both pre paths used independent buffers. Compute the control sum from direct
LFX output with double addition rounded to float; separately sum the wrapped
outputs in float. Ignore silent storage. Require both sums to agree before
GFX processing. For A+B require nonzero signal, a sum distinguishable from
each stream individually, and signal after GFX. Compare valid output from each
stage byte for byte and reject non-finite data. Stop mixed stage, B, then A.

All three host builds produced the following results:

```text
WM_PAIR_ORACLE=PASS
WM_PAIR_DISCOVERY_AND_DISTINCT_INSTANCES=PASS
post calls=16 child=16 frames=3556 valid=2667 silent=889 signal=12 errors=0 latency100ns=0 changed=0
preB calls=16 child=16 frames=3556 valid=1778 silent=1778 signal=8 errors=0 latency100ns=0 changed=0
preA calls=16 child=16 frames=3556 valid=1778 silent=1778 signal=8 errors=0 latency100ns=0 changed=0
WM_PAIR_TWO_STREAM_SIGNAL=4/4
C2_WM_PAIR_HOST=PASS
```

`changed` compares direct WM output to its own input. Zero reported algorithmic
latency is not zero CPU time or an end-to-end latency measurement. The sizes are
synthetic host blocks, not negotiated engine periods or ASIO buffer settings.
The first run checked valid flags and post signal; the final runs above also
require both streams to contribute. A valid silent stream alone is not proof.

## Validation and reproduction

From `production/phase6-windows-apo-v0.40`, in fresh trees, PowerShell:

```powershell
cmake -S . -B .\build-c24-wm-pair -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_REGISTER=OFF -DINLINEEQ_APO_C2_PAIR_HOST=ON
if ($LASTEXITCODE) { throw 'configure failed' }
foreach ($cfg in 'Release','Debug') {
    cmake --build .\build-c24-wm-pair --config $cfg --parallel 1
    if ($LASTEXITCODE) { throw 'build failed' }
    ctest --test-dir .\build-c24-wm-pair -C $cfg --timeout 40 --output-on-failure
    if ($LASTEXITCODE) { throw 'offline tests failed' }
}
# Manual only, after independently checking the WM registrations, DLL and JBL baseline above:
.\build-c24-wm-pair\Release\InlineEqC2PairHost.exe --check-pair
```

* Release, Debug and ASan Release each passed NeutralContract, WasapiOffline
  and WmPairOracle (9/9) plus separate manual `--check-pair`. ASan used
  `build-c24-asan` with the [C2.1 flags and process PATH](2026-12-20-apo-c2-child-offline.md).
  The EXE depended on `clang_rt.asan_dynamic-x86_64.dll`; no ASan errors reported.
* Only `--self-test` runs in WmPairOracle, before COM setup or WM loading.
  It checks the sum, missing contribution, silent storage, invalid flags,
  frame bounds, output mismatches and rejection of incorrect stage, latency,
  counts and errors. Release and Debug rejected `--chrome 123` with exit 2.
  No RegSet/RegCreate/RegDelete, RegisterAPO, ActivateAudioInterfaceAsync,
  OpenSCManager or StartService matches in the EXE import scan.
* Fresh ordinary, C1, C2 offline+host and C1+JBL+host Release controls passed
  both offline tests (8/8). No pair EXE in those builds. Both single-stage
  hosts also passed `--check` (synthetic only). The original saved C2.2
  trace still passed its verifier (29 records); not a new native trial.
  Configurations combining the pair option with registration, offline injection
  or C1 were separately rejected at configure time.

Exact EXE identities (bytes, SHA256; relinks vary):

```text
Release       58880 CCBDBF3C1084D5C3A29D289C0384DA7A35E9589E7AE1EC7226F202C5947F009C
Debug        204800 DBE4F3F934533BE5871C72E67E61D33822A0739531745E155185118DB9030F94
ASan Release 197632 3A7FBB8E6F4960F257204F147DB6DBD65251A9E22D744E2E44D3955EEC1BFF01
```

Before/after readback: JBL registry state 1, eight FX values, slot 5 InlineEQ,
slot 6 WM GFX, both lists DEFAULT, Disable_SysFx=1. Post-check COM path
`C:\ProgramData\InlineEQ\InlineEqApoV040.dll` still resolved to the Step B
hash `E792B4780521B9673D07634249402A8033D109E8081A7F9B460A8D0C26B0BD0F`.
These are selected readbacks, not a rollback test.

## Next proposed gate — design before any installation

Retain C2.2 native SFX as the control. Design the smallest neutral JBL SFX/MFX
comparison with separately attributable stage/child identities, consistent
configuration generation, stream and mix controls, explicit failure criteria
and an independently verifiable recovery plan. Do not equate aggregate calls
at one mixed stage with the sum of two stream call counts. Windows controls
activation and teardown. No host role, marker or offline injection belongs in
a deployment. Require new explicit authorization for the exact endpoint and
interruption window, fresh journal and route checks before any native change.
Roadmap §18's post-Voicemeeter routing and installer requirements remain separate.
