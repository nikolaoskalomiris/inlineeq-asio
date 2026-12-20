# C2.2 — native execution of the original JBL slot-5 effect, neutral SFX only

2026-12-20, owner machine, local time, Windows build 26300.10251. Issue #17,
local working tree on `research/apo-c0-offline`, base `756ac6bf3b7a458665dddd34d3d78a6ab207e600`.
Follows [C1 native](2026-12-19-apo-c1-native.md), [offline child tests](2026-12-20-apo-c2-child-offline.md)
and the [direct WM control](2026-12-20-apo-c2-wm-host.md).

**Confirmed:** the temporary instrumented InlineEQ SFX ran in audiodg, with
one completed call to the original WM LFX for each wrapper call in the observed
counts. Signal tracked Chrome play/pause/resume and two independent shared
controls. Restoration matched the fresh pre-test journal. No candidate remains
installed. This is not a Voicemeeter placement, EQ, active enhancement fidelity,
listening or end-to-end latency result. No production or release acceptance.

## Why discovery failed before the reboot

Both the unwrapped WM LFX and the wrapper returned `0x80070057` (E_INVALIDARG)
from GetEffectsList after otherwise successful v2 initialization. A real change
event versus null, a separate discovery object and a minimal device collection
did not fix it. After reboot, setting Disable_SysFx=0 in a private memory store
also failed. A temporary property-key-only trace saw no WM FX store GetValue
calls. A direct factory experiment testing v1 and v2 (including varying the
initialization CLSID separately from the factory) returned S_OK at Initialize
but E_INVALIDARG at list query. The newer controllable-list query failed too.

**Smallest working contract tested:** use `APOInitSystemEffects3` together
with `IAudioSystemEffects3`. The direct object requested the SDK logging service
`{8B8008AF-09F9-456E-A173-BDB58499BCE7}`; the host supplied no optional service
(E_NOINTERFACE). Both list APIs returned S_OK. This establishes that v3 worked
here, not which individual field inside WM was decisive. Do not retry on a
partially initialized child, suppress errors or convert E_INVALIDARG to an
empty successful list.

The opt-in JBL candidate advertises the v3 interface, validates endpoint and
context, and passes a private v3 copy to the child with its factory CLSID. The
service-provider pointer is not a v2 effects store. It forwards list calls,
state requests and supported notifications outside the processing loop. This
build rejects legacy device contexts, retaining deviceless v1/v2 neutral tests.
It is not a Windows 10 fallback. Ordinary, C1 and injected offline builds do not
advertise the new native research path. No injection export in this candidate.
See Microsoft [IAudioSystemEffects3](https://learn.microsoft.com/windows/win32/api/audioengineextensionapo/nn-audioengineextensionapo-iaudiosystemeffects3),
[APOInitSystemEffects3](https://learn.microsoft.com/windows/win32/api/audioengineextensionapo/ns-audioengineextensionapo-apoinitsystemeffects3)
and [GetEffectsList](https://learn.microsoft.com/windows/win32/api/audioenginebaseapo/nf-audioenginebaseapo-iaudiosystemeffects2-geteffectslist).

In the v3 host the original direct factory and the InlineEQ class factory used
the same read-only endpoint and minimal synthetic topology and services. With
and without an event, both list APIs succeeded on both objects, returning zero
entries. Missing identity, missing services, missing collection, v2 device data
and locking a discovery object were rejected. Synthetic comparisons matched for
64/128/256/441-frame valid and silent buffers. External reader for host PID 2228:
8 wrapper calls, 8 child returns, 1778 child frames (889 valid, 889 silent), 4
signal blocks, 0 child errors, 16 events, no losses. This was the preflight,
not the native evidence below. Changes to live enhancements and notifications
were not exercised.

## Native test and limits

The owner authorized temporary JBL testing with audio interruptions. A fresh
check found only one InlineEQ association across render and capture, only
Chrome on the default JBL, AudioSrv running without active dependents, and no
loaded candidate. The existing eight-value configuration had system effects
disabled. The original WM class was identified by the historical driver record,
**not** the current slot-5 value. The checked system DLL had a Valid signature
and SHA256 `3975B4C97C2C44CC19771F7B0B1DBEDB44356B07BAE4F9F38502196F3512806F`.
The candidate file's hash and ACL matched the expected build and installed ACL
respectively. The original installed binary was not overwritten.

The one-shot trial temporarily switched only the existing InlineEQ InprocServer32
path and JBL Disable_SysFx 1 → 0. No slot 6, modes, driver, permissions, policy,
priority, affinity, task or Voicemeeter changes. AudioSrv stopped 12:04:20.282,
running 12:04:20.586. The exact candidate and WM DLL were observed in the new
**audiodg PID 1972**. The C1-derived reader filtered by PID and event version 3;
per-instance atomics count wrapper attempts, returns immediately after the
original RT call, validated child frames, child processing errors, output flags
and above-threshold signal. No ETW logging from APOProcess. The wrapper remains
neutral. No sample recording.

Common observed graph, all 27 snapshots and two control unlock records:

```text
endpoint       {A241E400-AAA6-4120-8BB8-D67542198560} JBL Charge 3 render
mode           {C18E2F7E-933D-4965-B7D1-1EEF228D2AF3} DEFAULT
class          {C9453E73-8C5C-4463-9984-AF8BAB2F5447} WM audio LFX
metadata       {62DC1A93-AE24-464C-A43E-452F824C4250}
format         44100 Hz stereo float32 mask 3, 441 frames per observed call
init           v3, discovery=0, generation=1
latency100ns   0 (reported by the locked child; no deliberate wrapper delay)
childErrors    0
```

Chrome PID 2464 was the only observed active render session before the test.
The same processing instance `{B2E30FD2-421E-44FC-A086-8CEE6C265A66}` tracked
playback. These are first-to-last deltas within five snapshots per window, not
whole-session totals. The process attribution is by correlation, not an engine
PID-to-tab mapping.

| Window | Wrapper = child calls, cumulative | Signal blocks, cumulative | Signal / calls, delta |
|---|---:|---:|---:|
| Playing | 192 → 432 | 190 → 430 | 240/240 |
| Paused | 629 → 869 | 487 → 487 | 0/240 |
| Paused + Other | 931 → 1171 | 487 → 487 | 0/240 |
| Paused + Media | 1232 → 1473 | 487 → 487 | 0/241 |
| Resumed | 1653 → 1893 | 662 → 902 | 240/240 |

While paused, valid frames continued without above-threshold signal. Both
one-second shared controls released 44100/44100 frames and drained with S_OK:

| Category | Independent instance | Unlock wrapper / child calls | Child frames | Signal blocks |
|---|---|---:|---:|---:|
| Other | `{BB630BE5-0EA6-4992-B0EF-E69D585881C1}` | 100 / 100 | 44100 | 100 |
| Media | `{CC9DC12B-9F43-4F4D-9086-1E05B8C26516}` | 100 / 100 | 44100 | 100 |

All five ETW windows closed without loss (5/5/14/14/5 events). The independent
read-only verifier requires the correct graph, the same browser instance,
separate controls, complete observer summaries, matched frames, call counts
and signal changes. It rejected nine in-memory changes: child count, child
error, loss, pause signal, wrong child, wrong frames, incomplete render,
window order and wrong mode. Snapshots read independent atomics: a mismatch
is inconclusive, not permission to repair or round counts. Unlock totals for
the two controls are stronger than live snapshots. No final browser unlock was
observed. Neither module residency nor wrapper counts alone prove preservation.

## Recovery and scheduler observation

AudioSrv stopped for rollback at 12:04:39.674, running 12:04:39.939. Both
`POSTROLLBACK_STATE_MATCH=PASS` and a separate readback matched the **fresh**
journal: all eight FX values, two COM path/threading values and twelve APO
registration values including exact types/bytes and owner/DACL on each key,
original installed DLL hash and service state. Existing InlineEQ SFX attached,
Disable_SysFx=1. Original installed SHA256
`E792B4780521B9673D07634249402A8033D109E8081A7F9B460A8D0C26B0BD0F`.
The candidate was unloaded and moved back to the ignored build directory;
only the original DLL remained under ProgramData/InlineEQ. No C1 trace session
remained. Chrome resumed with nonzero signal. Voicemeeter PID 7384, active
Yamaha ASIO 96000/256 enabled; 551055 → 559361 callbacks, zero reported
misses at both reads. No 64-sample backend test, listening verdict or evidence
of glitch-free playback during intentional service interruptions.

The post-restore audiodg PID 12736 was Normal on initial read and at 12:05:16,
then High at 12:05:31. The owner's recurring task last ran 12:05:21 with result
0. That timing is consistent with the task; priority was not changed by the
trial. The IFEO PerfOptions key remained absent and NoLazyMode DWORD 1. This
is not an IFEO test. Keep the installer requirements in roadmap section 18.

## Reproduction and identities

Visual Studio 17 2022 x64, MSVC 19.44.35230.0, Windows SDK 10.0.26100.0.
Build and verify in the phase 6 directory with a fresh build tree; never
register or deploy the result as part of an ordinary build. The host command
requires this specific JBL endpoint and WM baseline. The trace verifier runs
without an endpoint if supplied the local transcript.

```powershell
cmake -S . -B .\build-c22-native-x64 -G 'Visual Studio 17 2022' -A x64 -DINLINEEQ_APO_C2_OFFLINE=OFF -DINLINEEQ_APO_C2_JBL=ON -DINLINEEQ_APO_C2_HOST=ON -DINLINEEQ_APO_C1=ON -DINLINEEQ_APO_REGISTER=OFF
cmake --build .\build-c22-native-x64 --config Release --parallel 1
ctest --test-dir .\build-c22-native-x64 -C Release --timeout 40 --output-on-failure
.\build-c22-native-x64\Release\InlineEqC2Host.exe --check
.\Verify-C2NativeTrace.ps1 -Path .\build-c22-native-x64\jbl-c22-v3-trace.log
```

NeutralContract and WasapiOffline passed in six builds: native Release and
Debug, injected host Release, injected offline ASan Release, C1 Release and
ordinary Release. Neutral matrix: 1820 extensible plus 2 legacy cases, not a
WM-child format matrix. Native counter self-test: 18 events, no losses. No
claim of native ASan, uninstrumented runtime or universal endpoint support.

Exact native Release artifacts (bytes, SHA256) and local evidence. The script,
journal and log are machine-specific and ignored. **Do not replay the one-shot
experiment or use an old journal to restore a later state.**

```text
InlineEqApoV040.dll           144384 2D0DF81585795D77271DFAC878D76A42453285B3DFCA7DBBF8126656B067F2FA
InlineEqC2Host.exe             72192 E0781C9761EDA8258FE9F8E4A4A27F0B5DA4B3A8C5E097932FEDABFDDC703357
InlineEqNeutralApoProbe.exe    71680 293655C2B3A1BD1BD53C9B73B48704C289F8B6870AC613029F268484FCD44FA1
InlineEqWasapiProbe.exe        23552 92CB59A4010EB4ACDFB04E6DAB09AA7D95F2FE81CCB70D0EBA27A7324EB6BCDD
jbl-c22-v3.ps1                 15199 4F84F4133838BBC0BED38326789D84865136FC1A31D27D9209E65A421727B897
jbl-c22-v3-baseline.json        4316 A47B91FC42DAA288FD46039B9705CF8B9096CBE1A053D09773E61772FE932FF6
jbl-c22-v3-trace.log           20349 A8BE5AFBBAC869971419FE59423EFAF30F2A4A92F48BD33B79890B2DEC7FEE80
```

## Remaining gates

Use this as the single-stage control. Before paired placement, distinguish
stage identity, preserved children, per-stream vs mixed ownership and exactly
one intended EQ pass offline. Do not repurpose the JBL-specific candidate on
another device. The owner wants post-Voicemeeter processing on the selected
output; that requires an actual shared-mode Voicemeeter render stream on the
destination and controlled A-bus evidence, not this direct Chrome → JBL route.
The existing Yamaha A1 ASIO route remains separate. No IFEO or NoLazyMode
installer implementation, new priority policy, or product EQ is implied.
