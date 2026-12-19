# Step C1 — native browser signal attribution, JBL Charge 3

2026-12-19 (owner machine, local time). Issue #17; local `research/apo-c0-offline`,
base `1a7b74397b5c74eee391d954496a0c9fc60862d5`. This follows the
[host-only C1 work](2026-12-19-apo-c1-live.md) and [C0 correction](2026-12-19-apo-c0-offline.md).

**Confirmed for this configuration:** the diagnostic neutral InlineEQ SFX ran in
`audiodg.exe`, on the JBL render endpoint, processing the signal associated with
Chrome playback. Both shared client controls used separate processing instances.
All three observed `DEFAULT`, stereo float32 at 44100 Hz. Adding `MEDIA` to the
endpoint's lists was not required. The machine was restored after the test.
This is not acceptance of another placement, device, EQ, or release.

## What the real engine exposed

1. With the original C1 candidate (`7FBC9160…` in the previous record), the
   exact DLL loaded in audiodg PID 12712 but shared media `IsFormatSupported`
   failed with `0x80040110` (`CLASS_E_NOAGGREGATION`). No active Chrome stream
   remained. Rollback matched; shared initialization recovered. Chrome did not
   immediately reappear. It was active again as PID 4236 before the next test.
2. The factory rejected any outer object. The new aggregation regression test
   failed at `CreateInstance(&outer, IID_IUnknown, …)` before the fix. Following
   the COM pattern in the **local** Equalizer APO reference, the factory now
   accepts only `IUnknown` at aggregated creation. An embedded nondelegating
   unknown owns the inner object; public interfaces delegate identity and
   lifetime to the controller. No controlling-unknown reference cycle.
3. With aggregation supported (DLL `A4E0F7AA…`), audiodg PID 10904 had the
   expected module and a locked instance on the correct endpoint. Chrome played,
   paused and resumed. Even with the paused session at peak 0, `BUFFER_VALID`
   advanced by 105840 frames over 240 calls. **Invocation was confirmed, but
   the first counters did not distinguish content from valid zeros.** No tone
   was counted in that run. Rollback and Chrome recovery were verified.

Reference: `C:\dev\mixomo`, `v3-exp` at `b3c6ef3d801e24141435eb455fe1817aa5a1e351`.
See `EqualizerAPO/ClassFactory.cpp:62–74`, `EqualizerAPO/EqualizerAPO.cpp:47–84,460–511,520–557`,
`DeviceAPOInfo.cpp:478–479,952–953,1107–1143`, `DeviceSelector/DeviceTestThread.cpp:68,105`
and `helpers/ServiceHelper.cpp:30–85`. Mixomo distinguishes buffer state from
sample magnitude. Our observer measures activity only, never changes sample
values or rewrites silence based on the threshold. For this test we set the
existing disable DWORD to zero rather than deleting it as the reference does.

## Final diagnostic build and method

Built using the [C1 build commands](2026-12-19-apo-c1-live.md) with the observer
explicitly enabled, registration OFF, x64 Release, MSVC 19.44.35230, SDK 10.0.26100.0.
Artifacts in `production/phase6-windows-apo-v0.40/build-c1-observe-x64/Release`
(bytes, SHA256):

```text
InlineEqApoV040.dll          145920  74354F3799F56BF0C25FE4CA73E8728267675F3BD37CD8BC41EB4594D63E932F
InlineEqNeutralApoProbe.exe   70144  EB2302E22781C0D0C7BE6BEED737231B3D9BDE22D3107553157ACDD658A55DC7
InlineEqWasapiProbe.exe       22528  80E3090559154DE65A8BCA1BEAB551AECEFA8A60E1798B3BFABC8CD18F9D3EBE
```

ETW payload v2 adds `signalBlocks`: one per completed valid float32 output
block with any finite sample of magnitude strictly greater than `0.00001f`
(-100 dBFS). Stop at the first qualifying sample. No samples retained or
exported. Other representations report `n/a`, not silent. The diagnostic scan
and counters are compiled out of the ordinary build. The manual counter test
covers a last-channel signal, all-zero data, threshold equality, NaN, infinity,
silence, invalid size, independent objects and re-lock. Ordinary Release,
C1 Release and C1 AddressSanitizer Release each passed CTest 2/2 (including
the 1820 + 2 format cases and aggregation). Both C1 builds passed the explicit
ETW isolation test with zero loss. The ordinary probe rejected the C1 CLI mode.
Only the non-sanitized diagnostic DLL was used for native measurement.

The endpoint was `{0.0.0.00000000}.{a241e400-aaa6-4120-8bb8-d67542198560}`.
Only this endpoint used the InlineEQ CLSID. For each trial a fresh snapshot
captured FX, InprocServer32 and APO registration values (names, kinds, raw
bytes), owner+DACL, old DLL hash and AudioSrv status. While AudioSrv was
stopped, the existing CLSID's InprocServer32 default temporarily pointed to a
hash-checked sibling DLL in `C:\ProgramData\InlineEQ`; the JBL's existing
`PKEY_AudioEndpoint_Disable_SysFx` changed `1 → 0`. No change to owner, ACL,
association, mode lists, other slots, global protected-audio policy or ASIO.
Only AudioSrv was cycled; preflight excluded active dependents.

The observer used `--observe-pid` on the **engine**, not `--live-chrome` or a
loopback host. The exact diagnostic path was visible in audiodg. Core Audio
reported only Chrome on the JBL before controls. Chrome-specific media control
paused/resumed the supplied playback. `other` and `media` are explicit WASAPI
client categories, not inferred browser categories. Each control played one
second at the existing shared mix while Chrome was paused but still had a
session. Require distinct instances, not silence of every other session by fiat.

## Native observations (19:21:57–19:22:18)

Windows host PID 13164, Chrome PID 4236, browser-associated instance
`{E6142B3E-6F3F-41DE-99D6-9E6BA7FDFF07}`, generation 1 throughout. Non-discovery,
locked, initialization v2. Each phase below compares the **first and last** of
five snapshots within the phase, excluding playback transitions.

| Chrome state | Session peak | Calls | Valid frames (delta) | Signal blocks | Signal delta |
|---|---:|---|---:|---|---:|
| Playing | 0.646779 | 198 → 438 | 105840 | 196 → 436 | 240/240 |
| Paused | 0.000000 | 738 → 978 | 105840 | 491 → 491 | 0/240 |
| Resumed | 0.179563 | 1836 → 2077 | 106281 | 763 → 1004 | 241/241 |

While paused, signalBlocks remained 491 across all 15 browser snapshots,
including both control windows. Browser silent-flagged frames later increased
to 31752 and calls eventually plateaued. A short pause does not imply immediate
stream teardown or even an immediate `BUFFER_SILENT` flag.

| Category | Separate locked instance | APO mode | Calls / frames / signal blocks at unlock |
|---|---|---|---|
| Other | `{36C91C81-8023-4B93-90C5-7F6D16C7194D}` | DEFAULT | 100 / 44100 / 100 |
| Media | `{5CB96676-8863-4876-B5A8-4217DC15E3D3}` | DEFAULT | 100 / 44100 / 100 |

Both clients released 44100/44100 frames and completed render/drain with S_OK.
Only locked processing instances counted, not extra initialization events.
The five ETW windows reported zero losses. A separate transcript check matched
all 29 snapshots + two unlock totals to the target, generation, mode, format and
441 frames per observed call. These are counts, **not** an end-to-end latency
measurement, listening verdict or a guarantee of other stream paths. The browser
attribution is by controlled correlation, not an engine-supplied tab or PID.

## Restoration and boundaries

All three journals had identical baseline SHA256 and all three restoration
comparisons passed. Local-only final run artifacts (under the ignored C1 build
directory; machine-specific, not installer inputs):

```text
c1-native.ps1                   E95BE6A5939A06E6095672918A7F2D90B2AF5B26E5F0FB85832CFE803F7E5BAC
c1-native-signal-baseline.json  A47B91FC42DAA288FD46039B9705CF8B9096CBE1A053D09773E61772FE932FF6
c1-native-signal.log            F42C47EFC47449007C530B6883A94666AE0E7706B4E7339434B17F5D317033CB
```

Independent readback: eight FX values, existing SFX slot 5, `Disable_SysFx=1`,
original InprocServer32 and DLL SHA256 `E792B4780521B9673D07634249402A8033D109E8081A7F9B460A8D0C26B0BD0F`,
AudioSrv running, no C1 module or trace session, Chrome again active with nonzero
peak on the JBL. All temporary DLLs were moved out of ProgramData. **The new APO
is not left enabled.** The current baseline is not the earlier seven-value
pre-attachment snapshot. The origin of the disabled flag remains unknown.

**Next (C2):** compare placement and vendor preservation, not another loading
test. This is SFX-only with the existing MFX retained, not an InlineEQ SFX/MFX
pair. The original slot-5 effect was displaced by the historical attachment;
restoring the attached state does not establish runtime child-effect fidelity.
No claim about EFX, legacy, other devices, universal offload coverage, active
EQ or the noninstrumented DLL in a live graph follows from this test.
