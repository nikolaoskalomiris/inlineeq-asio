# Step C0 — measurement correction and neutral processing contract

Issue #17, Windows APO roadmap Step C. Local research based on `1a7b74397b5c74eee391d954496a0c9fc60862d5`. This qualifies, rather than replaces, the [Step B record](2026-12-14-stepb-attach-mechanism-and-shared-mode-wall.md). Do not use the historical scripts as proof of shared processing or as an automated pass/fail gate.

## Confirmed by inspection

* Windows SDK 10.0.26100.0 `um/AudioSessionTypes.h` defines SHARED=0 and EXCLUSIVE=1. The inspected external helpers pass 1 for the supposed shared opens. `init-diag3.ps1:119–128` labels both values backwards. `fmt-matrix.ps1:119–125` queries and opens exclusive. `apo-jbl-eqapo-attach.ps1:712,812,827` requests exclusive and retries on the same client. Its `:910–924` searches all audiodg processes for a module substring, not the tested stream. The verify and restore paths can exit zero on a printed failure; the rollback check also compares base64 using PowerShell's case-insensitive `-ne`.
* SHA256 of inspected external files (not versioned; historical run identity is not proven):

```text
1751ED09B0B03BC4F15650E9D96154041494696DC174C4BC3DC59D20AF3D9042  apo-jbl-eqapo-attach.ps1
AE8550426CE5C70FF834885792EEE575EACCC4CF72FB539056BC503F1DCA7FA0  fmt-matrix.ps1
2FCB7050A7627C1177F68447F8296C22412043AC0756C3DD714E85325C957ACB  init-diag3.ps1
03ABF0E05EE096C56BDE06FB0977126C403B8C2E42D4695E339D99FF04B76718  jbl-apo-stepb-snapshot.json
```

* Phase 6 previously lacked `IAudioProcessingObjectConfiguration` and `IAudioSystemEffects`, returned static registration memory to a caller responsible for freeing it, and did not publish output properties or transport separate buffers. The 14-check probe never called `APOProcess`. DLL residency cannot show whether Windows rejected an interface, initialized for discovery, or actually processed a stream.
* The original JBL snapshot has DEFAULT-only SFX/MFX lists, no offload/composite slots, and a driver SFX that the Step B experiment replaced, not wrapped. The owner listening observation, DLL observation, association and reported restore remain historical observations; they do not prove sample transparency, shared-mode coverage or offload status. The actual shared-mode format support of JBL and Voicemeeter and the browser graph remain **unknown**. Do not prescribe a PCM16/44100 workaround or add MEDIA based on these results.

## Placement implications

Mixomo reference `b3c6ef3d801e24141435eb455fe1817aa5a1e351`, `DeviceAPOInfo.cpp:167–211,665–679,847–948,1141`, `DeviceSelector/DeviceTestThread.cpp` and `EqualizerAPO/EqualizerAPO.cpp`: preserve driver declarations, select among legacy, combined-device and standard placements, test alternatives and preserve child effects. A successful child initialization is not a processing proof. Applications request categories, not a guaranteed mode; Windows may fall back. Do not generalize SFX gating to EFX: the documented endpoint streaming property takes DEFAULT only. Treat offload, composite effects and preservation of vendor processing during use as separate tests.

References: [Initialize and client lifetime](https://learn.microsoft.com/windows/win32/api/audioclient/nf-audioclient-iaudioclient-initialize), [system effect interfaces](https://learn.microsoft.com/windows-hardware/drivers/audio/implementing-audio-processing-objects), [caller-owned registration](https://learn.microsoft.com/windows/win32/api/audioenginebaseapo/nf-audioenginebaseapo-iaudioprocessingobject-getregistrationproperties), [output properties](https://learn.microsoft.com/windows/win32/api/audioenginebaseapo/nf-audioenginebaseapo-iaudioprocessingobjectrt-apoprocess), [category mapping](https://learn.microsoft.com/windows-hardware/drivers/audio/audio-signal-processing-modes), [EFX mode](https://learn.microsoft.com/windows-hardware/drivers/audio/pkey-efx-processingmodes-supported-for-streaming).

## Bounded decision

Before any placement changes, test the DLL offline with one input and one output of identical format. Keep the existing direct COM implementation and SDK registration approach: the SDK base defaults are float-oriented, whereas the neutral identity must transport PCM containers without interpreting, rescaling, truncating or converting samples. App format, engine connection format, device format and future DSP precision are different boundaries. No new EQ implementation. Unknown or transforming formats must not be accepted as identity. C1 must subsequently distinguish discovery, initialization, lock and actual valid frames on an isolated stream before drawing conclusions about any device.

## Confirmed — local offline results (2026-12-19)

Branch `research/apo-c0-offline`, phase `production/phase6-windows-apo-v0.40`. **Not deployed, not a live acceptance record.** The new test against the old source first failed at `f.apo.As(&f.config) == S_OK`. After implementation the same factory path exposes configuration, RT, base APO and system effects v1/v2 with consistent IUnknown identity. The neutral effect list is empty. The probe loads only its sibling DLL; it verifies registration exports without invoking them.

The `IAudioMediaType` inputs are synthetic COM fixtures, **not** audio engine objects. The SDK's `audiomediatypecrt.lib` required the unavailable `atls.lib`; the fixture also permits deliberate malformed headers. No ATL installation or driver change. The tests exercise the **actual DLL's** negotiation, lock, frame processing, reset and unlock methods.

| Matrix axis | Values exercised |
|---|---|
| PCM valid/container bits | 8/8; 12/16, 16/16; 18/24, 20/24, 24/24; 16/32, 18/32, 20/32, 24/32, 32/32 |
| IEEE float | 32/32 and 64/64 |
| Channels | mono, stereo, 3.0, quad, 5.1 back, 5.1 side, 7.1, 12/16/32 discrete (mask 0) |
| Rates in Hz | 8000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000 |
| Valid frame counts | 0, 1, 63, 64, 128 and capacity (257 extensible, 4096 legacy) |

13 encodings × 10 layouts × 14 rates = 1,820 WAVEFORMATEXTENSIBLE cases. Also two legacy stereo WAVEFORMATEX cases (16-bit PCM, float32 at 48 kHz). An independent legacy-initialized, mono packed 24-bit / 44.1 kHz object stayed locked across all those reconfigurations and transferred exactly three bytes. This tests instance separation, not concurrent scheduling.

Valid buffers were compared byte-for-byte, including padding and unusual float patterns. In-place processing, aliased property structures, out-of-place writes and untouched guard bytes, logical silence without reading samples, invalid/missing/oversized input, unlocked calls and re-lock were exercised. Tests rejected mismatched rates, channel counts/masks, subtypes, malformed precision, byte rate (including overflow), block alignment, truncated descriptions, compressed and encoded formats. The implementation uses one prepared frame stride and no callback logging, format queries, allocations, locks or FIFO. No timing or glitch claim follows.

### Reproduction and identities

From the phase directory with VS 2022 x64, MSVC 19.44.35230 and SDK 10.0.26100.0:

```powershell
.\build.ps1 -Isolated
ctest --test-dir .\build-c0-offline-x64 -C Release --timeout 40 --output-on-failure
cmake --build .\build-c0-offline-x64 --config Debug --parallel 1
ctest --test-dir .\build-c0-offline-x64 -C Debug --timeout 40 --output-on-failure
```

Release and Debug: `NeutralContract` and `WasapiOffline` both passed (2/2 each). A separate VS 2022 x64 Release tree `build-c0-asan-x64` used `/O2 /DNDEBUG /fsanitize=address /Zi`, `/INCREMENTAL:NO /DEBUG` for both executable and DLL links, and registration OFF. `dumpbin /dependents` confirmed the ASan runtime in all three binaries. CTest 2/2 passed without ASan diagnostics. No sanitizer build is a deployment candidate.

Selected output from the ordinary isolated Release build:

```text
WINDOWS_SDK_UM_GATE=PASS
POWERSHELL_SCRIPT_PARSER_GATE=PASS
REQUIRED_INTERFACES_AND_REGISTRATION_OWNERSHIP=PASS
INITIALIZATION_AND_NEGOTIATION_GUARDS=PASS
INDEPENDENT_STREAM_STATE=PASS
NEUTRAL_BIT_EXACT=PASS (1820 extensible + 2 legacy matrix cases; aliased, separate, silence, bounds, re-lock)
NEUTRAL_APO_CONTRACT=PASS
DIAGNOSTIC_SAMPLE_LAYOUT=PASS
WASAPI_OFFLINE_CONTRACT=PASS
ROOT_BUILD_INTEGRATION=DEFERRED
```

Ordinary isolated Release artifacts for this run only (bytes and SHA256; relinking may change identities):

```text
InlineEqApoV040.dll          143872  126059E4ED6AB02C3C37C1F0CCB2F1C57E04BC7A005734C2106C112AFE2142D3
InlineEqNeutralApoProbe.exe   41984  47088A550770C349BDFB7F1E5B69A63F36E1BE6A3A10951E8DE0EBF9D0880D2E
InlineEqWasapiProbe.exe       19968  E463DA77E9D01A75113891DFAC0F05DDF1D954885B6A942F72C0B1BF8D63D1D2
```

The diagnostic self-test uses a fake client/renderer. It checks named shared open vs exclusive query only, refusal of closest-only formats, failed release/stop, frame accounting, diagnostic sample bytes, split-buffer continuity and front-pair routing with digital silence elsewhere. Missing command or missing render arguments exit 2 without entering COM. No live diagnostic was run. The old external scripts and original snapshot hashes above were rechecked unchanged.

**Unknown:** real shared format support, browser category-to-mode mapping, actual effect graph participation, offload, vendor preservation, scheduler behavior, or EQ fidelity. No endpoint, ASIO runtime or installed DLL was changed. Passing C0 does not establish Step C acceptance.
