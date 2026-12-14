# Session handoff - post-reboot resume

Purpose: let a fresh agent session resume InlineEQ work **from the repository
alone**, without depending on chat history.

Read this before anything else if you are continuing after a gap.

## Where things stand

~~~text
Repository    https://github.com/nikolaoskalomiris/inlineeq-asio
Branch        main
Published     v1.0.3, tag and installer identity frozen
Open issues   #17 only
Open PRs      none
~~~

Verify the last two yourself rather than trusting this file:

~~~powershell
gh pr list --state open
gh issue list --state open
~~~

## Accepted state you must not disturb

The published v1.0.3 release is the frozen identity:

~~~text
release source/tag commit 5b541d1792faf6603d8086a273a87a69852ccf67
installer                 InlineEQ-ASIO-Setup-1.0.3-x64.exe
installer bytes           525772
installer SHA256          78517AB704F7AE897EAD87BC1471760B8FEB90462CC95C9B6AA5D8254334B584
signed                    NO
~~~

The accepted realtime behaviour baseline is **v1.0.2**. Read `AGENTS.md` for the
full contract, the realtime invariants and the source-of-truth hierarchy.

## Local reference environment

Confirmed working on the owner's machine at the time of writing:

~~~text
OS                    Windows 11 Pro, build 26300, x64
toolchain             Visual Studio 2022 Build Tools, CMake, Git on PATH
Steinberg ASIO SDK    C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
repository clone      C:\dev\inlineeq-asio
Mixomo reference clone C:\dev\mixomo   (EqAPO64_with_VST3_support, branch v3-exp)
~~~

The ASIO SDK is **not** downloaded automatically. Pass it explicitly:

~~~powershell
# Full verified release build. Requires a clean tree and every ASIO host closed.
.\build.ps1 -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
~~~

**The build fails closed while Voicemeeter is running**, because it holds
`Local\InlineEQBackendInstanceOwner_v1`. Close every ASIO host first, or use the
offline subset below.

## Helper scripts kept outside the repository

These live in `C:\dev` and are **not** version-controlled:

| File | Purpose |
| --- | --- |
| `verify-inlineeq.ps1` | CMake-builds the production tree and runs the offline deterministic probes. Works while an ASIO host holds the ownership mutex. |
| `check-source-gates.ps1` | Re-checks every `build.ps1` source-gate assertion without a full build. |
| `inspect-endpoints.ps1` | Read-only MMDevices endpoint and FX registry audit. Used for Issue #17. |
| `MmDeviceProbe.cs` | COM endpoint enumeration with default-role resolution. |
| `MeterProbe.cs` | `IAudioMeterInformation` peak probe. **Known unreliable on VB-Audio software endpoints** - see the caveat below. |

If `C:\dev` is gone, `verify-inlineeq.ps1` and `check-source-gates.ps1` are the
two worth recreating first; both are short and their logic is documented in
their headers.

## Two measurement traps

Recorded so the same wrong conclusions are not drawn twice.

1. **`IAudioMeterInformation::GetPeakValue` is unreliable on VB-Audio
   software-device endpoints.** It fluctuated correctly on the UR22mkII hardware
   endpoint but returned a constant value on the VB-Audio endpoints across more
   than three minutes, even while a known tone played. Do not infer silence from
   a zero peak on those endpoints.

2. **The callback deadline metric is a symptom detector, not a limit.** A miss
   only increments a counter. Roughly 95 percent of the measured whole callback
   is **host** time, not InlineEQ; InlineEQ's own commit averaged 4.7 us of
   about 111 us at 96 kHz / 64 samples.

## Closed work - do not redo

### Voicemeeter endpoint stall

`docs/voicemeeter-endpoint-stall-investigation-v1.md` is **CLOSED, UNRESOLVED,
not InlineEQ related.**

Read it before touching this topic. It records the complete exclusion list, the
reason only a reboot recovers it, and the two measurement traps above.

`tools\Recover-VoicemeeterEndpoints.ps1` refreshes endpoint PnP state but does
**not** restore audio.

### Windows audio endpoint attachment inspection

`docs/windows-audio-endpoint-attachment-inspection-v1.md` records the read-only
inspection that produced the endpoint FX registry contract used by Issue #17.

## Active frontier

**Issue #17 - native Windows Audio endpoint EQ mode while preserving the ASIO
path.**

The active plan is **`docs/windows-apo-roadmap-v1.md`**. Read it first -
including the progress section appended at the end on 2026-12-14. It records
the completed research, the verified system prerequisites,
`DisableProtectedAudioDG`, the IFEO audiodg priority mechanism and the
extension caveat, the Step B-H sequence, the explicit out-of-scope list, and the
current machine state.

**Step B status (2026-12-14).** The neutral pass-through APO exists
(phase 6, PR #26; the DllMain module-handle fix is PR #27). The JBL Charge 3
attach is **proven** with the Equalizer APO mechanism:
`C:\dev\apo-jbl-eqapo-attach.ps1` provides snapshot / `-Apply` / `-Verify` /
`-Restore` with byte-exact values and owner+DACL SDDL rollback. Slot 5
(`{d04e05a6},5`) currently holds the InlineEQ CLSID; the driver's original
effect is preserved in `C:\dev\jbl-apo-stepb-snapshot.json`. The previous
session's "access denied" was the **.NET registry provider**, not the key
security: raw Win32 `KEY_SET_VALUE` writes succeed from the elevated context,
while `reg.exe` (KEY_WRITE) is denied. The EQAPO takeOwnership/makeWritable
mechanism is ported and retained as the fail-closed fallback.

**The AUDIODG_LOAD question is blocked pending a reboot.** Shared-mode
`IsFormatSupported`/`Initialize` fail with AUDCLNT_E_UNSUPPORTED_FORMAT
(0x88890008) on every active render endpoint - including the three
zero-effect Voicemeeter endpoints - regardless of the InlineEQ APO (A/B
tested), the `DisableProtectedAudioDG` value (0 and 1 probed), and clean
EQAPO-order restarts of both audio services. Exclusive mode works on the
Voicemeeter endpoints; audiodg never starts for a WaveOut tone; no crashes in
the logs. Full evidence:
`docs/evidence/2026-12-14-stepb-attach-mechanism-and-shared-mode-wall.md`.
**Strongly supported:** degraded engine state cleared by a reboot, matching
this machine's audio-stack history.

Next bounded gate, after the owner reboots:

1. Re-run `apo-jbl-eqapo-attach.ps1 -Verify` - endpoint validation plus the
   direct tone render answers **AUDIODG_LOAD** (the make-or-break question).
2. Owner listens to the JBL during/after the tone - **NEUTRAL_AUDIO**.
3. Browser media observation - the hardware-offload bypass question.
4. `-Restore` - **POSTROLLBACK_STATE_MATCH** (values byte-exact, owner SID,
   DACL).

If the reboot does not restore shared mode, the next diagnostic is a format
matrix (hand-built PCM16 / float EXTENSIBLE formats through
IsFormatSupported) before deeper engine investigation.

The accepted v1.0.3 ASIO path stays untouched, and the UR22mkII is **not** the
first mutation target.

### Key facts already established for Issue #17

Endpoint effect state is directly reachable with plain registry access - it is
**not** in the `DeviceClasses` tree:

~~~text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\
    {Render|Capture}\{endpoint-GUID}\
        DeviceState      REG_DWORD
        FxProperties\    the effect slots
        Properties\      display metadata
~~~

Two prior-art constraints from Equalizer APO that must shape any design:

- **Streaming effects are mode-gated.** The owner's endpoints declare only
  `DEFAULT`, so a MEDIA-mode stream such as browser audio can be silently
  unprocessed by an EFX-only design. LFX/GFX are not mode-gated.
- **Hardware offload bypasses SFX/MFX/EFX entirely.**

Also confirmed: the VB-Audio endpoints are a **legacy PortCls miniport** behind
the Windows audio bridge, not native AVRT software devices.

## Owner preferences worth preserving

- `EngineMode = 257` and `TimerResolution = 0` are **deliberate**, not
  accidents. Do not "correct" them.
- The development machine is deliberately left with **audiodg at Normal priority
  and no IFEO key**, so the effect of InlineEQ's own implementation is clearly
  observable once development starts. Do not "tidy" it back up.
- `C:\Users\SoR\set-audiodg-affinity.ps1` is the owner's own tweak and is kept,
  but its scheduled tasks were removed. InlineEQ must not duplicate it.
- Do not set CPU **affinity**. Priority is acceptable; core layout is the user's
  choice.
- The owner prefers evidence-based decisions over conformance to Microsoft's
  preferred deployment model.
- The owner wants Equalizer APO's **mode-selection ability** preserved and
  modernised: user can choose LFX/GFX, SFX/MFX or SFX/EFX, or the tool picks
  what the device supports and reports it.
- Research comes before source changes and pull requests.

## Workflow contract

1. Research lands in the issue and in `docs/`.
2. A decision produces a pull request from a separate branch.
3. `main` is merged only after a passing build **and** a live test on the
   owner's system. Compiling is not acceptance.
4. Delete the merged branch and close the record.

`AGENTS.md` carries the authoritative version of this.