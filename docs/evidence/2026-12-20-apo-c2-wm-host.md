# C2.2 preflight — original WM LFX in a comparison host, not native insertion

2026-12-20 (owner machine, local time), Issue #17. Local working tree on
`research/apo-c0-offline`, base `756ac6bf3b7a458665dddd34d3d78a6ab207e600`.
Follows [C2.1 offline](2026-12-20-apo-c2-child-offline.md),
[C2 selection research](2026-12-19-apo-c2-placement.md) and
[C1 native SFX control](2026-12-19-apo-c1-native.md).

**Confirmed in a separate process:** the original Windows pre-mix class ran
once per block under the neutral wrapper and matched an independent direct
instance on synthetic and live Chrome input. **Not tested:** native C2 in
`audiodg`, preservation of a non-neutral WM configuration, audible behavior,
end-to-end latency, paired placements or a native Voicemeeter effect. No
service restart, deployment, registry edits, routing change or ASIO code change.

## Identity correction

Checked the historical driver-original snapshot against SHA256
`03ABF0E05EE096C56BDE06FB0977126C403B8C2E42D4695E339D99FF04B76718` and JBL
render `{0.0.0.00000000}.{a241e400-aaa6-4120-8bb8-d67542198560}`. This is
**not** the current rollback snapshot. Resolved both original REG_SZ values in
the x64 machine COM and AudioProcessingObjects keys. Both registered Flags=13,
1:1, ThreadingModel=Both, `C:\Windows\System32\WMALFXGFXDSP.dll`, version
10.0.26100.9818, 1908080 bytes, Authenticode Valid, SHA256
`3975B4C97C2C44CC19771F7B0B1DBEDB44356B07BAE4F9F38502196F3512806F`.

| Original | Driver association / requested factory | GetRegistrationProperties().clsid |
|---|---|---|
| 5, WM audio LFX APO | `{C9453E73-8C5C-4463-9984-AF8BAB2F5447}` | `{62DC1A93-AE24-464C-A43E-452F824C4250}` |
| 6, WM audio GFX APO | `{13AB3EBD-137E-4903-9D89-60BE8277FD17}` | `{637C490D-EEE3-4C0A-973F-371958802DA2}` |

Initial `--check`: the direct LFX locked and reported zero latency, then
`inject(lfx, test.child.Get(), &test.wrapped.apo)` failed with `0x887D0004`
(APOERR_INVALID_APO_CLSID). The C2.1 fixture assumed that the registration
metadata CLSID must be the factory CLSID. The direct LFX reported the distinct
ID above before initialization and after lock; the second instance agreed.
The metadata ID was not itself registered in either machine location checked.
Do not replace the original activation ID with that value or infer a general
mapping from a DLL name.

The original strict entry point still requires equality. A separate C2-only
entry point accepts a **pre-established pair**. Both IDs must be non-null and
non-InlineEQ; the metadata match is still mandatory. The host chooses the
fixed system DLL and factory itself, checks the independently measured IDs,
passes the factory identity in the child's private init data, and rejects a
real GFX object substituted for LFX. No GFX initialization or processing.
Never treat an arbitrary candidate's own report as its expected ID. This is
one measured pairing, not a generic production exception or endpoint policy.

## Comparison and timing

`InlineEqC2Host.exe` loads its sibling non-registering test DLL and the Windows
class factory from System32. It uses two independent WM LFX objects with the
JBL mix, stereo float32/44100, synthetic v2 DEFAULT init, read-only endpoint
property store, empty in-memory FX store and a host media-type adapter. There
is no engine-supplied device collection, actual enhancement configuration or
engine aggregation. The forwarding counter lives in the host, immediately
after the second WM RT call. Each block checks counts, flags, buffer identity,
valid sample bytes and finite output. The same source is copied into independent
host scratch buffers for the A/B, not for product transport. No renderer,
microphone, recording, saved samples or sample output.

* `--check` (no capture): valid and silent blocks at 64/128/256/441 frames;
  8/8 calls, 1778/1778 frames, four signal blocks. These are synthetic block
  sizes, not backend buffer changes or a 64-sample listening test.
* `--chrome 4348` (03:45:47–03:45:50): Core Audio reported Chrome as the
  only active session on the JBL before/after. The PID and executable were
  checked; the two-second tap includes the process tree, may convert, and
  cannot identify a tab or constrain that process to one device. Same bounded
  capture mechanism as C1. 200 packets, zero midstream discontinuities, 200
  wrapped calls, 200 completed WM child calls, 88200 frames on both paths,
  197 input and 197 output blocks above 0.00001 magnitude. Direct and wrapped
  output matched. **The direct WM effect changed zero blocks** in both tests;
  counter evidence matters. This is not a test of audible DSP by WM.

Both paths reported 0 in 100 ns units. QPC surrounded each host `APOProcess`
call, alternating direct/wrapped order; 200 observations each, 441 frames:

| Host path | p50 us | p99 us | max us |
|---|---:|---:|---:|
| Direct WM | 0.400 | 1.400 | 7.100 |
| InlineEQ + measured WM | 0.800 | 1.900 | 2.200 |

This is one short run including measurement overhead, not a stable overhead
estimate, engine jitter measurement, timing limit or evidence of lower worst-case
latency. Do not equate reported algorithmic delay with processing duration.

## Placement and low latency

Read `IAudioClient3` periods before the probe's own shared initialization;
never requested a new period. `--check-shared` did not call Start, submit a
tone or set defaults. All three VB inputs had existing empty FxProperties keys.

| Endpoint | float32 stereo mix | current | default / fundamental / min / max (frames) |
|---|---:|---:|---:|
| JBL Charge 3 | 44100 | 441 (10 ms) | 441 / 441 / 441 / 441 |
| Voicemeeter Input | 96000 | 960 (10 ms) | 960 / 1 / 192 / 960 |
| Voicemeeter AUX Input | 96000 | 960 (10 ms) | 960 / 1 / 192 / 960 |
| Voicemeeter VAIO3 Input | 96000 | 960 (10 ms) | 960 / 1 / 192 / 960 |

Media category period readback and initialization succeeded on all four.
Other and Media **both** initialized in shared mode on all three VB inputs.
This corrects the old inverted-probe conclusion for these endpoints and mixes.
192 frames at 96 kHz is a reported minimum of 2 ms, not an exercised operating
point. These Windows periods do not identify ASIO buffer size or total latency.
The VB inputs had no observed active playback session in the scan. Empty FX
keys predict a fresh SFX/EFX first attempt under the generic reference heuristic,
not working placement. Input processing would be upstream of Voicemeeter's mix;
it cannot stand in for an A1 insert. Keep one EQ owner per route, avoiding a
second pass when InlineEQ ASIO is already downstream. No automatic route
detection or double-EQ prevention has been implemented by this test.

Separately, Voicemeeter PID 13060 had the InlineEQ ASIO proxy and Yamaha driver
loaded. The existing v1.0.3 status client sources reported an active Yamaha
Steinberg USB ASIO stream at 96000/256, enabled, deadline 2666.667 us. Counter
6814842 → 6815622 across the C2 Chrome trial, zero deadline misses at both
ends. Final snapshot 6871813 callbacks, zero misses, 433.285 us whole average,
432.521 us forwarded host average, 18.514 us commit average (overlapping, not
additive). This is not proof of glitch-free listening or a new 64-sample result.
Chrome's Windows session was on JBL, not a Voicemeeter input.

Readback after testing: Chrome still active with nonzero peak on the JBL. All
eight displayed FX names, kinds and values matched the initial read, including
slot 5 InlineEQ, slot 6 WM, both DEFAULT lists and Disable_SysFx=1. The COM path
and installed Step B hash `E792B4780521B9673D07634249402A8033D109E8081A7F9B460A8D0C26B0BD0F`
were unchanged. This was not a rollback trial. `audiodg` PID 16312 and
Voicemeeter PID 13060 both remained High. The IFEO audiodg.exe PerfOptions key
was absent on preflight; do not assume Normal or that a restart preserves High.

## Reproduction and identities

VS 2022 x64, MSVC 19.44.35230, Windows SDK 10.0.26100.0. PowerShell from
`production/phase6-windows-apo-v0.40`:

```powershell
cmake -S . -B .\build-c22-host-x64 -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_OFFLINE=ON -DINLINEEQ_APO_C2_HOST=ON -DINLINEEQ_APO_C1=OFF -DINLINEEQ_APO_REGISTER=OFF
cmake --build .\build-c22-host-x64 --config Release --parallel 1
ctest --test-dir .\build-c22-host-x64 -C Release --timeout 40 --output-on-failure
# Manual only, after independently verifying the system DLL and JBL baseline:
.\build-c22-host-x64\Release\InlineEqC2Host.exe --check
.\build-c22-host-x64\Release\InlineEqWasapiProbe.exe --active-sessions
# With consent and a freshly checked active Chrome session:
# .\build-c22-host-x64\Release\InlineEqC2Host.exe --chrome <current-Chrome-PID>
```

Release identities after the period diagnostic addition (bytes, SHA256):

```text
InlineEqC2Host.exe          65536 84D6F72CE1E10D5C965A33C271740AAE96DE880F71301401B98E872395320197
InlineEqApoV040.dll        140288 699A9E6FB659DFF0DAA270742E00C37078A568AFB5556B50A4F9F79C7B724180
InlineEqNeutralApoProbe.exe 68096 B53EBD09734A88154B34D47DA798B79700EDDBC72DCFD857B1A5A988BD2EF992
InlineEqWasapiProbe.exe     23552 B4FCA67B6E68C5526FE8D3A41112D50D3494D92B8BE6B11C4C3D7E29FDF2E0D1
InlineEqRuntimeStatus.exe  160768 0BE9F8399DF822AD0D698CA1F1A3FBB92B8F2CA530F129532D622D066111B4B0
```

Status-only executable built separately under `build-c22-monitor-x64` from
`phase5-release-universal-v0.39/src/{InlineEqRuntimeStatus,RuntimeStatusClient}.cpp`
with MSVC x64 `/O2 /std:c++17 /EHsc /permissive- /W4`, WIN32_LEAN_AND_MEAN,
NOMINMAX, _WIN32_WINNT and WINVER 0x0A00. Existing C4324 alignment padding
warning in RuntimeStatusControl.h. No proxy build or replacement.

C2 host-enabled Release and Debug, isolated C2 ASan Release, ordinary Release
and C1 Release each passed NeutralContract and WasapiOffline (2/2). C2 checks
both strict and distinct expected IDs and excludes both self identities. The
ordinary and C1 builds confirmed neither injection export is present. C2 invalid
PID 0 rejected (exit 2). C1 regression with shared ChromeTap: counter isolation
18 events, process-loopback host 5 events, both zero losses. 88200 valid frames,
197/200 nonzero blocks, zero gaps. No native test was performed by either host.

## Next decision

Native C2.2 remains open. Use a separate diagnostic build, not the injection
DLL. Bind only the verified original WM LFX for the selected JBL SFX instance.
Attribute child dispatch, format, errors, signal and latency per instance and
lock generation; preserve slot 6 and mode lists. Before a live change require
an approved interruption window covering AudioSrv and all affected routes,
a fresh exact baseline and a recovery plan for the active Voicemeeter/ASIO
route and engine priority. A service restart invalidates other sessions. Do
not reuse the seven-value driver snapshot or replay the C1 harness.
