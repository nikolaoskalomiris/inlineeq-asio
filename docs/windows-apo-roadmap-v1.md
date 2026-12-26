# Windows Audio APO roadmap v1

Date: 2026-12-12 (status header updated 2026-12-14; see the appended
progress section at the end - do not rewrite the body)
Status: **active plan. Step B in progress: the neutral pass-through APO
exists (phase 6, PR #26/#27), the JBL attach is proven with the Equalizer
APO mechanism, and the audiodg-load question is blocked by a system-wide
shared-mode failure pending a reboot.**
Governing issue: GitHub Issue #17.

This document is the working roadmap for the native Windows Audio endpoint EQ
mode. It is written so that development continuity survives between chat
sessions, machines and contributors.

## 1. Purpose

Add a second, explicitly separate **Windows Audio** processing mode while
leaving the accepted **InlineEQ ASIO** path and its realtime contract intact.

Priority ordering, as set by the owner:

1. artifact-free
2. universal across modern Windows endpoints
3. preserve existing legacy behaviour
4. do not touch the stable ASIO implementation

Research comes before source changes and pull requests.

## 2. Non-negotiable boundary

The published v1.0.3 ASIO path is frozen and must not be redefined by this work.

~~~text
release source/tag commit 5b541d1792faf6603d8086a273a87a69852ccf67
installer                 InlineEQ-ASIO-Setup-1.0.3-x64.exe
installer bytes           525772
installer SHA256          78517AB704F7AE897EAD87BC1471760B8FEB90462CC95C9B6AA5D8254334B584
signed                    NO
realtime behaviour base   v1.0.2
~~~

Preserve the accepted ASIO invariants:

- no allocation in the realtime audio callback;
- no locks, waits, filesystem, registry, logging, GUI or blocking IPC there;
- no audio FIFO, no worker audio thread, no deliberate block of added latency;
- coefficient design and preset parsing outside realtime;
- immutable prepared parameter banks published atomically;
- fixed preallocated filter capacity, active count 0..64;
- unsupported or ambiguous lifecycle, rate, format or routing fails closed.

The Windows Audio mode is a **second processing personality**, not a refactor
and not a replacement.

## 3. Research already completed

Read these before re-investigating anything:

- `docs/windows-audio-endpoint-attachment-inspection-v1.md`
- `docs/voicemeeter-remote-eqapo-research-2026-12-09.md`
- `docs/voicemeeter-endpoint-stall-investigation-v1.md` (closed, unresolved)
- the research passes recorded on Issue #17

### 3.1 Confirmed - endpoint effect state is directly reachable

~~~text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\
    {Render|Capture}\{endpoint-GUID}\
        DeviceState      REG_DWORD
        FxProperties\    the effect slots
        Properties\      display metadata
~~~

Confirmed from Equalizer APO `DeviceAPOInfo.cpp:40-42` and verified on the
owner's machine. Discovery, snapshot, mutation and rollback are reachable with
plain registry access. No COM is required for discovery.

The `{endpoint-GUID}` is the `IMMDevice::GetId()` identity minus its
`{0.0.0.00000000}.` instance prefix.

### 3.2 Confirmed - the complete effect-slot contract

`FxProperties`, FMTID `{d04e05a6-594b-4fb6-a80d-01af5eed7d1d}`:

| PropId | Slot |
| ---: | --- |
| 1 | LFX (legacy, pre-mix) |
| 2 | GFX (legacy, post-mix) |
| 5 | SFX (streaming effects) |
| 6 | MFX (module effects) |
| 7 | EFX (endpoint effects) |
| 11 / 12 | offload SFX / offload MFX |
| 13 / 14 / 15 | composite (Multi) SFX / MFX / EFX |

Mode-gating lists use FMTID `{d3993a3f-99c2-4402-b5ec-a92a0367664b}` with the
same ids `5/6/7/11/12`.

Enhancement state uses `{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5`.

### 3.3 Confirmed - two prior-art constraints that shape any design

**Mode gating.** Equalizer APO `DeviceAPOInfo.cpp:107-115`: the engine only
activates an APO whose slot declares the mode the stream runs in. With only
`DEFAULT` declared, a MEDIA-mode stream such as browser audio gets no effect in
SFX/MFX/EFX. LFX/GFX are not mode-gated.

The same source records that declaring a mode the driver does not support can
make the endpoint **fail to start** - `GetMixFormat` failed with
`AUDCLNT_E_UNSUPPORTED_FORMAT` on a Realtek driver with composite effects, and
the device played nothing.

**Hardware offload.** `DeviceAPOInfo.cpp:80-85`: offloaded streams, as Chrome
requests for media playback on capable devices, do not pass through SFX/MFX/EFX.
Without an entry in the offload slots an offloaded stream plays unprocessed.
LFX/GFX installations are unaffected because legacy effects keep the endpoint
from offloading.

**Both constraints apply directly to the owner's primary use case**, which is
browser media. An EFX-only design could be silently bypassed.

### 3.4 Confirmed - the Voicemeeter endpoints are a legacy PortCls miniport

~~~text
vbvoicemeetervaio64_win10.sys
bytes    296392
sha256   12EE8D2BC7309B519E967D48894028B2A4BF44857AEB3FD18236BA24D6463BAA
version  3.4.1.7
imports  portcls.sys, ntoskrnl.exe, HAL.dll, WDFLDR.SYS
symbol   PcNewMiniport
~~~

The six `SWD\MMDEVAPI` Voicemeeter endpoints are therefore the **Windows audio
bridge wrapping a legacy PortCls miniport**, not native software-device (AVRT)
endpoints.

Whether AudioDG attaches an unsigned effect APO to such an endpoint is
**Unknown** and is a Step B/C question.

### 3.5 Voicemeeter placement

Equalizer APO reaches Voicemeeter only through `VoicemeeterClient.exe` and the
Remote API, downstream of the Voicemeeter mix at the A1 insert. InlineEQ removes
that process hop entirely by being an ASIO driver.

A future InlineEQ APO would sit at the **endpoint**, upstream of Voicemeeter's
mix - a different semantic from Equalizer APO's placement.

## 4. Verified system prerequisites

### 4.1 Confirmed - `DisableProtectedAudioDG`

~~~text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Audio
    DisableProtectedAudioDG = 1   (REG_DWORD)
~~~

Required for an unsigned APO to load at all. It was **absent** before this work
and has been set to `1`.

**Two requirements follow:**

1. Windows feature updates and driver deliveries can reset it, so the
   installer must **re-assert and verify** it on every install, repair and
   upgrade.
2. The uninstaller should remove it only if InlineEQ was the reason it was set.

Documented cost, from Equalizer APO's own wiki: the protected audio path being
disabled makes *"some software using DRM refuse to output any sound"*. This does
not affect the ASIO path.

### 4.2 Confirmed by experiment - IFEO audiodg priority

~~~text
HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\
    Image File Execution Options\audiodg.exe\PerfOptions

    "CpuPriorityClass"=dword:00000003      ; 3 = High
~~~

`CpuPriorityClass`: `1` Idle, `2` Normal (default), `3` High, `4` Real-time,
`5` Below Normal, `6` Above Normal. All `REG_DWORD`.

Clean three-way A/B on the owner's machine, recording the audiodg PID each time
so a stale process could not fake a result:

| Condition | audiodg PID | Priority |
| --- | ---: | --- |
| key absent | 15276 | Normal |
| key present | 13440 | High |
| key removed again | 10308 | Normal |

**Confirmed: the mechanism is effective here, and the key name must include the
`.exe` extension.**

The extension-less form does **not** work on Windows 11 build 26300. Two
independent data points agree: `IFEO\audiodg\PerfOptions` left audiodg at
Normal, and `IFEO\notepad\PerfOptions` left notepad at Normal.

**This contradicts the widely cited documentation**, which states the key is the
executable filename with *"no file extension included"*. Record both facts. A
future implementer following the documentation alone will get it wrong.

**Why this mechanism was chosen.** The PE loader applies it at process creation,
so there is no polling, no resident process, no race, it survives reboot
natively, it is per-executable by design, and it is reversed by deleting one key.

| | Polling task | Event-driven | IFEO |
| --- | --- | --- | --- |
| Ongoing CPU cost | periodic burst | small | none |
| Resident process | no | yes | no |
| Correct from first instruction | up to 5 min late | ~ms | yes |
| Survives reboot | needs a task | needs a task | native |
| Reversibility | delete task | delete task | delete one key |

**Required mechanism:** the installer sets the key and then **restarts the audio
service**, because the setting only applies to processes started afterwards.

**Scope:** audiodg only. Do not set affinity. Affinity is the user's choice, and
a serious application should not dictate another process's core layout.

**The development machine is deliberately left at Normal priority** with no IFEO
key present, so that the effect of InlineEQ's own implementation is clearly
observable once development starts.

### 4.3 Confirmed - `NoLazyMode` is real but unmeasured

~~~text
HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile
    "NoLazyMode"=dword:00000001
~~~

Established by ETW analysis of the MMCSS provider plus strings extracted from
`mmcss.sys`. There is **no official Microsoft documentation**. Default is
absent/0.

Why it matters: MMCSS idle detection runs on ~10 ms periods and, when it sees no
activity, falls back to `IdleDetectionLazy` at 100 ms periods, which can chain
for **20 seconds or more**, leaving audio threads in a suboptimal state. That is
a mechanism for intermittent audio degradation that is genuinely hard to
reproduce.

The accepted ASIO path is immune, because it does not pass through audiodg.
**The APO path is not.**

**Status: candidate, unmeasured.** It must be measured against a working APO in
Step B or C, not adopted on documentation alone.

Related, same key: `LazyModeTimeout`, default 1,000,000 (100 ms), is the gentler
alternative.

Also confirmed on the owner's machine: `SystemResponsiveness = 20` (default).
Above 50, audiodg registers an MMCSS thread and leaves immediately. At 100,
MMCSS is effectively disabled.

### 4.4 Confirmed - `PerformanceIdleTime` is out of scope

It is **not** a global Audio-key setting. Microsoft places it per driver device:

~~~text
HKLM\SYSTEM\CurrentControlSet\Control\Class\
    {4d36e96c-e325-11ce-bfc1-08002be10318}\  (MEDIA class)
    \<subkey>\PowerSettings\PerformanceIdleTime
~~~

Of the 11 MEDIA-class subkeys on the owner's machine, only NVIDIA High
Definition Audio has a `PowerSettings` key, with `PerformanceIdleTime = 4 0 0 0`.
It is absent under the Audio key.

Two reasons it is excluded:

- being per-device it adds friction for every supported endpoint rather than one
  global switch, and can interfere with driver-supplied values;
- its value semantics are ambiguous. Microsoft describes these as *time-out
  intervals* and the commonly reported fix uses a large value such as
  `ff ff ff ff`, not zero. Whether `0` means "never idle" or "idle immediately"
  is unresolved.

## 5. Roadmap

### Step B - does the engine load an unsigned APO at all?

**This is the make-or-break question. Nothing downstream is meaningful until it
is answered.**

Target: the **JBL Charge 3**. It is a different device family from both the
UR22mkII and the Voicemeeter software devices, and it is an older Bluetooth
endpoint, so it is the hardest and most informative first target.

Build a **neutral pass-through** APO:

- implements `IAudioProcessingObject`;
- applies no filtering;
- `GetLatency() == 0`;
- compiled **unsigned**, to exercise exactly the shipping path;
- registered globally, attached to the JBL only.

Acceptance signals:

~~~text
APO_REGISTER=PASS
ENDPOINT_ASSOCIATION=PASS
AUDIODG_LOAD=PASS
NEUTRAL_AUDIO=PASS
GETLATENCY_ZERO=PASS
NO_INLINEEQ_AUDIO_FIFO=PASS
ROLLBACK=PASS
POSTROLLBACK_STATE_MATCH=PASS
~~~

Three questions to answer with evidence:

1. Does the audio engine load it at all?
2. Does audio pass through unchanged, bit-transparent?
3. Does Bluetooth or hardware offload bypass it?

The UR22mkII and the Voicemeeter path stay untouched throughout.

### Step C - placement and mode gating

Determine which of LFX/GFX, SFX/MFX and SFX/EFX actually works on each device
family, and which modes must be declared for MEDIA-mode browser audio.

Record whether the offload slots are required, and the consequence of declaring
a mode the driver does not support.

The owner wants Equalizer APO's mode-selection ability preserved and modernised:
the user can choose, or the tool selects what the device supports and reports it.

### Step D - transactional mutation and rollback

Prove exact snapshot and restore for:

- endpoint FX state, including key existence, value names, types and raw data;
- `DisableProtectedAudioDG`, including the absent-versus-zero distinction;
- the IFEO key;
- owner SID and DACL where touched.

Include the re-assert logic, since Windows updates can reset the global flag.

Rollback must not depend on the Control Panel working.

### Step E - shared DSP

Reuse the existing modules. **Do not write a second EQ implementation.**

- `FilterDesign` - the single `EQUALIZER_APO_RBJ_Q` designer;
- `PresetLoader` - schema v1 definitions and validation;
- the prepared immutable parameter bank discipline;
- deterministic bypass semantics;
- `HeadroomAnalysis` if the claim scope is reused.

First DSP scope: preamp, 0..64 PK/LSC/HSC, the intended stereo pair,
deterministic bypass.

### Step F - audiodg and scheduler tuning

Implement, then measure:

- `DisableProtectedAudioDG = 1`, re-asserted and verified by the installer;
- IFEO `audiodg.exe\PerfOptions\CpuPriorityClass = 3`, followed by an audio
  service restart;
- `NoLazyMode`, **only if measured to help** in Step B or C.

The installer must verify its own effect at runtime rather than assume it, given
the documentation discrepancy in section 4.2.

### Step G - second device family

**Lexicon Alpha** with the **inbox Windows driver**, no vendor driver and no
vendor ASIO. This is the cleanest universal-coverage test available, because the
device family ships no vendor APO at all.

### Step H - product integration and release

- Control Panel mode switch, per the design already agreed in Issue #17;
- endpoint and placement matrix bounded to what was actually tested;
- upgrade, repair and uninstall behaviour for every machine change;
- release decision.

## 6. Explicitly out of scope

- `PerformanceIdleTime` - per-device friction, unresolved value semantics;
- CPU **affinity** - the user's choice, not an application decision;
- the Mixomo `EQAPO_VST_CHAIN` latency comparison - the owner's artifacts came
  from Equalizer APO's **built-in filters, not a VST**, so the VST transport is
  not on the critical path;
- a virtual playback endpoint, unless native endpoint processing proves
  technically unworkable;
- loopback capture plus renderer, which would add a transport;
- paid signing or certification as a mandatory condition;
- any change to the accepted ASIO runtime.

## 7. Measurement traps

Two instruments failed during earlier investigation. Do not repeat the mistakes.

### 7.1 `IAudioMeterInformation` is unreliable on VB-Audio software endpoints

`GetPeakValue` fluctuated correctly on the UR22mkII hardware endpoint but
returned a constant value on the VB-Audio software endpoints across more than
three minutes, even while a known 96 kHz tone was being played into the default
endpoint.

Do not infer silence from a zero peak on those endpoints.

### 7.2 The callback deadline metric is a symptom detector, not a limit

~~~text
deadlineTicks = ceil(qpcFrequency * bufferSize / sampleRate)
~~~

A miss only increments a counter. Roughly 95 percent of the measured whole
callback is **host** time, not InlineEQ; InlineEQ's own commit averaged 4.7 us
of about 111 us at 96 kHz / 64 samples.

A rising miss count therefore reflects the host degrading, not InlineEQ.

### 7.3 Runtime artifact hashes are link-time dependent

The project does not pass `/Brepro`. Three clean relinks of unchanged source
produced three different SHA256 values at identical size. A hash change alone
never proves a source change.

## 8. Current machine state

Recorded so the next session can tell what InlineEQ itself changed.

~~~text
OS                    Windows 11 Pro, build 26300, x64
CPU                   Intel Core i5-11400, 6 cores / 12 logical processors
Secure Boot           False
HVCI / Memory Integ.  not running
power scheme          Ultimate Performance

DisableProtectedAudioDG   1        (set by this work; required, intended to stay)
IFEO PerfOptions keys     0        (deliberately clean)
audiodg priority          Normal   (deliberately clean)
audiodg scheduled tasks   0        (removed)
C:\Users\SoR\set-audiodg-affinity.ps1   kept, untouched, not used by InlineEQ

default render output     JBL Charge 3
reference hardware        Steinberg UR22mkII, kept untouched as the reference
~~~

The development machine is **deliberately left at Normal audiodg priority with
no IFEO key**, so that the effect of InlineEQ's own implementation is clearly
observable once development starts.

## 9. Continuity rules

- Use the evidence labels **Confirmed**, **Strongly supported**, **Hypothesis**
  and **Unknown** exactly as `AGENTS.md` defines them.
- Append newer accepted state; do not silently rewrite older evidence.
- Verify the repository state rather than trusting this document:

~~~powershell
gh pr list --state open
gh issue list --state open
git log --oneline -3
~~~

- Research lands in the issue and in `docs/`. A decision produces a pull request
  from a separate branch. `main` is merged only after a passing build **and** a
  live test on the owner's system. Then delete the branch.

## 10. Appended progress - 2026-12-14 (Step B)

Full record: `docs/evidence/2026-12-14-stepb-attach-mechanism-and-shared-mode-wall.md`.

- The section 5 status line "No APO production code exists yet" is superseded:
  PR #26 added the phase 6 neutral pass-through APO and PR #27 fixed the
  DllMain module-handle capture (both merged to `main`).
- The Step B attach is **proven on the JBL Charge 3** using the Equalizer APO
  mechanism ported from the mixomo reference (`takeOwnership`/`makeWritable`
  fallback chain, raw Win32 `RegSetValueExW` slot write, mode-list merge
  computed as a no-op on this endpoint, offload slots untouched, fxTitle
  untouched). Slot 5 holds the InlineEQ CLSID; the driver's original effect
  is preserved in a byte-exact snapshot including owner+DACL SDDL.
- The previous session's "access denied" was the **.NET registry provider**,
  not the key security: raw Win32 `KEY_SET_VALUE` writes succeed directly
  from the elevated context; `reg.exe` (KEY_WRITE) is still denied. The EQAPO
  mechanism is retained as the fail-closed fallback.
- Two tooling defects were found and fixed (both would silently corrupt
  results): `[ComImport]` interfaces need explicit
  `InterfaceType(ComInterfaceType.InterfaceIsIUnknown)` or out-marshalled
  pointers arrive degenerate (S_OK + null); and the WAVEFORMATEXTENSIBLE
  SubFormat sits at offset 24, not 18.
- **The AUDIODG_LOAD question is currently blocked**, not answered: shared-mode
  `IsFormatSupported`/`Initialize` fail with AUDCLNT_E_UNSUPPORTED_FORMAT
  (0x88890008) on every active render endpoint, including the three
  effect-free Voicemeeter endpoints, regardless of the InlineEQ APO, the
  `DisableProtectedAudioDG` value (0 and 1 probed) and clean EQAPO-order
  service restarts. Exclusive mode works on the Voicemeeter endpoints. No
  audiodg crashes; a WaveOut tone completes but audiodg never starts.
  **Strongly supported:** degraded engine state cleared by a reboot, matching
  this machine's audio-stack history. Pending the owner's reboot.
- Current machine state: JBL slot 5 attached (inert while shared mode is
  broken), registration current, `DisableProtectedAudioDG=1` restored,
  pre-attach snapshot at `C:\dev\jbl-apo-stepb-snapshot.json`.
- Next after reboot: `-Verify` (endpoint validation + direct tone render)
  answers AUDIODG_LOAD; then owner NEUTRAL_AUDIO listening, the browser
  offload observation, `-Restore` with POSTROLLBACK_STATE_MATCH, and only
  then Step C.

## 11. Appended progress - 2026-12-15: STEP B CLOSED

Full record: the "Step B CLOSED" section of
`docs/evidence/2026-12-14-stepb-attach-mechanism-and-shared-mode-wall.md`.

- **NEUTRAL_AUDIO=PASS** - owner A/B on YouTube through Chrome to the JBL
  Charge 3: State A (attached) and State B (driver-original baseline) sound
  identical. State A was additionally observed with the APO live in the
  audiodg effect graph during playback.
- **POSTROLLBACK_STATE_MATCH=PASS** - first formal rollback proof: all 7
  FxProperties values byte-exact + owner SID + DACL verified against the
  snapshot. A restore tool defect (SD write denied under the untouched
  original DACL) was found and fixed: skip-if-already-matching, with the
  EQAPO takeOwnership/makeWritable mechanism only when the SD genuinely
  differs. The Step D/H installer inherits this semantic.
- **AUDIODG_LOAD=PASS re-verified after re-attach** - the engine loaded the
  APO into the fresh audiodg for the owner's still-playing browser session
  before the tone probe ran, and the fixed tone probe (mix format ->
  PCM16-44100 fallback, negotiating like a real app) rendered a full 3 s
  tone with the module observed at frame 1024/132300.
- **Browser media is not hardware-offloaded on this endpoint** - the APO was
  live in the effect graph during browser playback; offloaded streams do not
  traverse SFX/MFX/EFX. Per-stream `APOProcess` invocation remains subject
  to mode gating (JBL slot 5 declares DEFAULT only) - a Step C input.
- All Step B acceptance signals are closed; the machine is left attached
  (slot 5 = InlineEQ CLSID, canonical registration, ProgramData deployment).
- **Next: Step C** - placement and mode gating per device family, preserving
  Equalizer APO's mode-selection ability; the "APO upstream of Voicemeeter"
  semantic stays a stated owner goal for the placement decision.

## 12. Appended progress - 2026-12-19: Step C research, offline only

[Step C0 measurement correction and evidence](evidence/2026-12-19-apo-c0-offline.md)
qualifies sections 10–11. The inspected Step B probes requested exclusive mode
while reporting shared. Do not infer the shared mix format, browser offload or
per-stream processing from those labels or DLL residency. The original owner
listening observation and rollback record stand. No machine state update here.

**C0 — confirmed offline.** The phase 6 neutral DLL's COM lifecycle and byte
identity matrix and the new diagnostic's fake-client tests passed in x64
Release, Debug and ASan. This does not establish support on any device.

**C1 — next proposed experiment, not yet run.** Before changing placement,
prove actual execution at the original research placement. First validate a
research-only observer offline: separate discovery, initialization, lock,
valid frames, silent frames and unlock per instance. Associate the endpoint,
instance generation, format and mode when supplied; mark unknown mode explicitly.
Use preallocated lock-free counters, no logging, waits, allocation, file access,
COM calls or IPC in the callback. Collect results outside processing. Test with
simultaneous instances so one cannot satisfy the other's acceptance check.

Only after an authorized deployment/restore plan and a quiet playback window:

1. Verify the selected endpoint ID, current FX state, DLL identity and rollback
   baseline. Do not assume the previous JBL attachment is still present.
2. Compare idle → isolated shared `other` → idle → isolated shared `media` →
   idle with the same format, placement and declarations. Require successful
   render/drain **and** attributable valid frames. Do not count discovery,
   unrelated clients or silence as proof. Ambiguous attribution is inconclusive.
3. Test isolated browser start/stop separately. Neither the category name nor a
   module listing establishes actual processing mode or hardware offload.
4. Verify restoration independently of the old helper's exit status. Only then
   compare placements and vendor preservation across device families (C2).

**DSP boundary (Step E).** Neutral byte coverage is not active EQ coverage.
Reuse shared preset/filter semantics; separately verify live precision and
alignment, clipping/headroom and non-finite handling, per-channel state, tails
on silent input, bypass, rate changes and exact preservation of unselected
channels. Do not assume ASIO buffer layout or bit alignment at the Windows
interleaved boundary. Require a supported routing policy before applying EQ.

## 13. Appended progress - 2026-12-19: C1 host verification vs native processing

[Live evidence and observer controls](evidence/2026-12-19-apo-c1-live.md).
The JBL's actual shared float32 stereo/44100 mix worked for `other` and `media`;
only the exclusive query rejected that format. Chrome supplied nonzero audio to
the test host, which verified byte equality and matching DLL counters. External
observation of that host worked. This is diagnostic only; no loopback path in
InlineEQ. **Native C1 is still open.** Windows was pointing to the Step B DLL
with JBL system effects disabled. The disabled flag is an eighth FX value absent
from the old snapshot. Before native testing, require an approved, reversible
side-by-side deployment and preserve the current state independently of Step B.
Do not change placement, driver modes or vendor effects to solve this blocker.

## 14. Appended progress - 2026-12-19: native C1 verified on one placement

[Native JBL evidence, exact builds and rollback](evidence/2026-12-19-apo-c1-native.md).
The first native run exposed `CLASS_E_NOAGGREGATION` after the DLL loaded. The
local Mixomo factory/inner-unknown model informed a targeted fix and regression
test. With that fix the JBL SFX in audiodg processed Chrome and both shared
client categories in DEFAULT mode. Over the play/pause/resume windows the same
instance had 240/240, 0/240 and 241/241 signal-bearing blocks. Independent
client instances each saw all 44100 submitted frames; Chrome's signal count
stayed flat during the controls. No mode-list edit was necessary. The previous
installed DLL, eight-value JBL state (effects disabled) and service state were
restored. No diagnostic DLL remains in ProgramData.

**Next: C2 — placement and preservation.** Use this SFX-only result as the
control, not as evidence for SFX/MFX, SFX/EFX or LFX/GFX pairs. Start with the
local `C:\dev\mixomo` selection and original-child rules and a read-only
inventory. Keep the two original effects and the combined-device marker in
scope. Compare one variable at a time; require per-instance processing proof,
no double application and a verified return to baseline. Do not broaden mode
declarations or mutate other devices based on this single endpoint.

## 15. Appended progress - 2026-12-19: C2 placement research (not acceptance)

[Local Mixomo selector and original-effect audit](evidence/2026-12-19-apo-c2-placement.md).
Automatic adjustment is a bounded install/test search. Test the selected
configuration before alternatives and stop at first full success; the reference
scores incomplete attempts, not the sound quality of working ones. Preserve
manual pinning and separate stage attachment from ownership of the EQ pass.
The JBL combined marker suggests SFX/MFX first, not an already proven pair.

Next: verify a single original pre-mix child with a test double before a live
SFX-only preservation comparison. Keep the existing MFX slot and DEFAULT lists
unchanged. Check that the child executes once, report any degradation, and do
not accept wrapper initialization as child processing proof. No C2 placement
or child has yet been installed or tested by InlineEQ.

## 16. Appended progress - 2026-12-20: C2.1 offline child contract

[Offline C2.1 evidence and reproduction](evidence/2026-12-20-apo-c2-child-offline.md).
The opt-in sibling DLL passed one required pre-mix **test double** through
initialization, negotiation, lock/rollback, exactly-once processing, latency,
reset and release. The wrapper consumes the child's output in place, including
valid tails on silent input. Required-child failures do not select dry bypass.
Release, Debug, ASan and ordinary/C1 offline regression gates passed. No live
activation, installation, placement change or paired-stage evidence.

**Next: C2.2 — native preservation design and separately authorized trial.**
Use the C1 JBL SFX-only result as control. Identify the actual original slot-5
class, distinguish its execution from wrapper counts and the slot-6 class, and
leave MFX and DEFAULT declarations unchanged. Recheck live state and plan exact
rollback before any test. The C2 offline DLL is not a deployment candidate.

## 17. Appended progress - 2026-12-20: C2.2 host comparison, not native acceptance

[Actual WM LFX class, Chrome input and period results](evidence/2026-12-20-apo-c2-wm-host.md).
Factory and reported registration IDs differ for both WM classes. Validate the
known pair separately; reject the wrong stage. Direct and wrapped WM LFX matched
on 88200 Chrome frames in a separate process, one child call per block. The
empty host FX store yielded no changes to the dry signal; do not infer native
preservation of configured enhancements. No diagnostic DLL was deployed.

All three Voicemeeter input endpoints accepted shared Other and Media at
96000 Hz stereo. Their reported shared engine period was 10 ms, minimum 2 ms
(not exercised). Native upstream placement is **not** proven; keep direct ASIO
for low-latency output and avoid two EQ passes. The observed Yamaha stream was
at 96000/256, not a 64-sample test. Keep engine period, processing duration,
algorithmic delay and end-to-end latency distinct.

Next: separately instrumented JBL native SFX-only preservation within C2.2.
Plan a fresh restoration and an approved AudioSrv interruption window including
Voicemeeter recovery; no placement or global policy changes from host evidence.

## 18. 2026-12-20 owner decision — post-Voicemeeter output and installer policy

**This supersedes the upstream-first goal in §§3.5, 11 and 17 and the optional
NoLazyMode product decision in §§4.3/5.** The owner wants correction of the
selected **already routed A-bus mix**, not an insert on Voicemeeter Input.
The product goal is one pass after mixing, no Remote callback/client, capture
and replay, bridge FIFO or forced rerouting. The transport determines the hook:

| Actual route out of Voicemeeter | Post-mixer target |
|---|---|
| A1 → InlineEQ ASIO → Yamaha | Existing synchronous ASIO proxy, not a Windows APO. Preserve this low-latency path. |
| A bus → shared Windows render endpoint with an active effects graph | Native InlineEQ APO on that **destination** endpoint. Validate actual mode, stream and original effects. No change to VAIO input slots. |
| Direct ASIO bypassing InlineEQ, exclusive WASAPI or direct KS | No normal Windows software endpoint APO on this path. Report the limitation; do not silently substitute an input effect. |

Windows and Voicemeeter have **different mixers**. SFX at the destination is
before its Windows mix but after Voicemeeter. EFX/global is after the Windows
mix and can affect unrelated clients sharing that destination. Neither provides
an arbitrary private A-bus insert; endpoint selection alone does not isolate a
single application. SFX/MFX/EFX on a VAIO **input** remains upstream regardless
of which slot is used. B-bus capture or VAIO-out monitoring is not an inline
hardware insert. WDM alone is not proof of shared operation. Check the real
route; do not convert the owner's ASIO or exclusive mode to shared for a test.
See [VB-Audio's routing manual](https://vb-audio.com/Voicemeeter/VoicemeeterPotato_UserManual.pdf),
[Windows APO placement](https://learn.microsoft.com/windows-hardware/drivers/audio/audio-processing-object-architecture)
and [exclusive and ASIO paths](https://learn.microsoft.com/windows-hardware/drivers/audio/low-latency-audio).

Acceptance needs a Voicemeeter-originated stream on the selected destination,
controlled A-bus routing/mute correlation, one EQ owner, other-client and
unselected-bus controls, preservation and restore, and a matched latency and
artifact comparison. Chrome directly on JBL does **not** close this gate.
Lower latency and freedom from artifacts are goals, not consequences of slot
choice. Keep the separately bounded JBL native child experiment as a Windows
compatibility gate, not evidence of Voicemeeter routing.

**Required future Windows Audio installer postconditions** (not shipped in the
frozen ASIO release and not instructions to change a development machine):

* Registry64 `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\audiodg.exe\PerfOptions`, `CpuPriorityClass` REG_DWORD 3 (High, not Real-time). Use the `.exe` name. §4.2 records Normal → High → Normal on distinct processes. Applies to new processes, not the current PID. Not a watchdog against later overrides. Verify on fresh creation, idle exit/recreation and reboot, without a competing script masking the result. No recurring tasks, resident helper, PowerShell dependency or InlineEQ-set affinity.
* Registry64 `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile`, `NoLazyMode` REG_DWORD 1. This is system-wide, not per endpoint or per audiodg. Required by owner; actual benefit, activation timing and side effects remain unmeasured. Keep an independent A/B and reboot validation gate; do not equate value readback with a latency result.
* Include both in the Step D transaction before Step F/H integration. Journal pre-existing key/value presence, type and bytes, preserve unrelated values, distinguish missing from zero and already-correct settings, verify after install/repair/upgrade, and undo only changes owned by InlineEQ on failure/removal. Do not remove a pre-existing 1 or overwrite later third-party changes. Coordinate any service restart with playback; do not assume it also refreshes MMCSS. No changes to owner scripts or scheduled tasks.

Read-only recheck (04:10 local): audiodg PID 16312 High, IFEO audiodg.exe key
absent, NoLazyMode already DWORD 1. The owner manages priority and affinity via
`C:\Users\SoR\set-audiodg-affinity.ps1`; matching tasks were enabled with
logon and one-minute repetition triggers. Historical task-removal and Normal
priority notes are not current. Do not use this as an IFEO validation setup.


## 19. 2026-12-20 — C2.2 native original WM child verified on JBL SFX

[Native evidence, discovery correction and rollback](evidence/2026-12-20-apo-c2-jbl-native.md).
Both direct and wrapped WM returned E_INVALIDARG at effect-list discovery after
v2 initialization. The Windows 11 v3 initialization contract worked. On this
JBL, the v3 diagnostic SFX processed the original slot-5 WM child once per
observed block in audiodg. Chrome play/pause/resume and Other/Media controls
matched; 29 processing records, no child errors or observer losses. Slot 6
and mode lists were left alone. Rollback and independent readback matched the
fresh eight-value, attached but effects-disabled baseline. No trial DLL remains
installed. This is not active enhancement fidelity, paired placement, EQ,
universal compatibility, low-latency acceptance or a Voicemeeter routing test.

**Next bounded gate: C2.3 offline stage identity and ownership.** Preserve this
SFX-only result as control. Model two distinct stage identities and two original
children before any paired live comparison. Prove child order and cardinality,
that the intended stream or mixed signal receives one correction rather than two,
and rejection/rollback of a partial graph. Do not equate one process with one
stream. Keep §18's post-Voicemeeter destination requirement separate: prove
actual shared output and A-bus attribution before claiming that placement.

## 20. 2026-12-20 — C2.3 paired ownership verified offline only

[Stage model, failures, fixes and validation](evidence/2026-12-20-apo-c2-paired-offline.md).
The opt-in test DLL and probe verified two independent pre streams feeding one
mixed stage for LFX/GFX, SFX/MFX and SFX/EFX, with either pre or post owning
one synthetic gain pass. Child setup can reenter the controller: a graph must
use one immutable selection throughout construction. In-place processing within
a stage does not permit the probe to reuse the same samples as two independent
streams. Partial setup unwinds in reverse. No native pair or active EQ tested.

**Next proposed gate:** compare the original WM post class directly and wrapped
in a separate v3 host before any paired JBL SFX/MFX deployment. Verify both
originals, distinct role identities, and the actual mix, not just initialization.
The offline controller does not establish how Windows activates or tears down
its graph. Keep §19 as the native single-stage control, §18 as the downstream
Voicemeeter and scheduler contract. Do not deploy the synthetic gain marker or
reuse an old trial journal. A new endpoint trial requires separate approval.


## 21. 2026-12-20 — C2.4 real WM pre/post comparison passed in a v3 host

[Host evidence, boundaries and reproduction](evidence/2026-12-20-apo-c2-wm-pair-host.md).
Direct and wrapped WM LFX (two streams) and WM GFX (one sum) matched through
discovery, lock and synthetic processing. Six independent original instances,
16 calls and 3556 frames per path, every wrapper call matched a child return.
The mix contained both signals at all four sizes. Direct WM changed zero blocks.
This verifies the host comparison proposed in §20, **not** a native pair,
non-neutral enhancement fidelity, EQ, latency or post-Voicemeeter routing.
The executable embeds the v3 wrapper sources, not a deployment DLL.

**Next proposed gate: neutral native SFX/MFX trial design, not execution.**
Use §19 as the native single-stage control. Specify distinct role identities,
configuration consistency, original binding, per-stream and mixed evidence,
partial-activation rejection and recovery. Windows, not the host, builds the
graph. Require a reviewed plan, explicit approval for a new JBL interruption,
fresh journal and independent readback before/after any endpoint trial. Never
deploy host roles or the C2.3 marker. Keep §18's downstream and installer
requirements separate. No new ASIO or deployment work is implied.


## 22. 2026-12-22 — C2.5 neutral SFX/MFX trial design, offline evidence only

[Trial design, recovery constraints and model results](evidence/2026-12-22-apo-c2-pair-design.md).
In the synthetic comparison, dropping stream B during overlap or alternating
channels instead of mixing left all seven C2.2 processing counters unchanged.
The proposed stereo block counts rejected both. Require quiet → A left →
A+B → B right → quiet on the same two streams and mix. Check original child,
wrapper, plan, capture and lock identities separately. Do not equate aggregate
signal with simultaneous contributions. The model is not a trace reader.

**Next proposed gate:** test versioned paired observation and capture grouping
end-to-end in a private host without deployment. Exercise lifecycle, missing
stages, torn data, loss and wrong-role cases. Keep C2.2 as the native SFX-only
control. No live pair, new approval, route result or production EQ. The §18
routing and installer boundaries and §21 recovery requirements still apply.


## 23. 2026-12-22 — C2.6 host observation and owner qualification requirements

[C2.6 evidence](evidence/2026-12-22-apo-c2-pair-trace.md) and the
[Step C qualification matrix](windows-apo-qualification-matrix.md) govern the
next comparison. In a separate process, two original WM pre effects and one
post effect passed the v4 observer/reader checks (45 events, no loss). A
separate ten-second Chrome input comparison had zero changed samples and no
midstream capture gaps. **Neither is a native pair.** C2.2 remains the last
native result. No new endpoint attachment, DSP, ASIO or installer policy work.

Owner direction: preserve both manual and automatic placement, report the
verified choice and test LFX/GFX, SFX/MFX and SFX/EFX by device/driver/Windows
version. Distinguish application category from observed mode. Record actual
MEDIA requirements, offload-slot necessity and unsupported-mode consequences;
unknowns stay open. Do not turn JBL-specific results into global restrictions.
Require live Voicemeeter and UR22mkII A1 qualification on the actual output
route per §18, plus Lexicon Alpha on the inbox driver. Require pristine audio,
no added noise, and the lowest stable latency where supported. Ongoing owner
browser playback is available for non-disruptive testing without repeated
prompts. No synthetic test replaces sustained live native acceptance.

**Next proposed gate:** prove dual factory/aggregation, asynchronous capture
correlation and recovery rehearsal without deployment, then separately approve
a reversible native comparison. Do not deploy research host identities or
assume that detecting Voicemeeter makes an ASIO output an APO endpoint.


## 24. 2026-12-22 — C2.7 host preflight, recovery gate still open

[Factory, aggregation and asynchronous host evidence](evidence/2026-12-22-apo-c2-factory-async.md).
The private EXE now resolves both lab classes through separate factories. The
ordinary DLL rejects both. Standalone discovery, aggregated processing, two
partial-activation cleanup orders and asynchronous observation passed. A
separate ten-second Chrome input comparison passed on the final Release host.
These are not native graph or installation results. C2.2 remains the last
native result; the [qualification matrix](windows-apo-qualification-matrix.md)
and all §23 owner requirements still stand.

**Next proposed gate:** rehearse interrupted transactions and independent
recovery on disposable state, including third-party drift. Separate the native
candidate and reader from host assumptions (manifest, capture correlation,
process and graph lifetime). No lab registration, live endpoint or service
change without separate review, fresh authorization and an exact new journal.


## 25. 2026-12-26 — C2.7 disposable recovery rehearsal

[Recovery evidence](evidence/2026-12-26-apo-c2-recovery.md). Separate processes
saved, recovered and audited 62 synthetic interruption points. All restored
exactly; 1,302 drift and identity conflicts per run were rejected. The fixture
models ownership and ordering. It does not implement Windows deployment,
prove journal durability on power loss or establish native recovery. No change
to the [device matrix](windows-apo-qualification-matrix.md) or §23 requirements.

**Next proposed gate:** separate reader and private-host process, independent
manifest and run binding, asynchronous capture correlation and variable graph
lifetime. Reject missing or extra processing, loss and PID reuse. Do not require
exactly 45 events or assume a long-lived mix unlocks on observer shutdown.
Keep native journal, controller and endpoint approval separate. C2.2 remains
the last native result.
