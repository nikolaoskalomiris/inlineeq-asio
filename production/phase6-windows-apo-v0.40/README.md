# InlineEQ ASIO - Windows Audio APO phase 6 (v0.40)

Status: **Step B CLOSED (2026-12-15). Registered, attached to the JBL Charge 3
SFX slot, loaded by `audiodg` in live sessions (AUDIODG_LOAD=PASS),
NEUTRAL_AUDIO confirmed by the owner (attached and driver-original baselines
sound identical), and the first formal POSTROLLBACK_STATE_MATCH=PASS restore
proof completed. The machine is left attached. Next: Step C (placement and
mode gating).**

Canonical plan: `../../docs/windows-apo-roadmap-v1.md`
Governing issue: GitHub Issue #17.

## What this phase is

The native Windows Audio endpoint EQ mode. It is a **second processing
personality**, not a replacement for the ASIO path.

The accepted v1.0.3 ASIO runtime is untouched by this phase.

## What exists today

A **neutral pass-through** APO. It applies no filtering at all. Its only job is
to occupy a real position in the endpoint effect graph so Step B can answer the
make-or-break question:

> Does the Windows audio engine load an unsigned InlineEQ APO at all?

Follow-on questions for the same step: does audio pass through unchanged, and
does Bluetooth or hardware offload bypass it.

## Building

~~~powershell
cd production\phase6-windows-apo-v0.40
.\build.ps1
~~~

The script runs a PowerShell parser gate, configures CMake, builds, prints the
artifact identities and runs the deterministic probe.

**It does not register the APO, change endpoint state, or restart the audio
service.**

### Requirements

- Windows x64;
- Windows PowerShell 5.1 or later;
- CMake and the Visual Studio 2022 MSVC x64 toolchain;
- a Windows SDK `um` directory containing `audioenginebaseapo.h`,
  `baseaudioprocessingobject.h` and `audiomediatype.h`.

The SDK path is auto-detected from
`C:\Program Files (x86)\Windows Kits\10\Include\<latest>\um`, or supplied with
`-WindowsSdkUmDir`.

**No Windows Driver Kit installation is required.** See the implementation note
below.

## Why the APO interfaces are implemented directly

The Windows SDK ships `baseaudioprocessingobject.h`, which **declares**
`CBaseAudioProcessingObject`. An earlier note in this README claimed the
implementations live only in the WDK; that was wrong. The SDK also ships
`audiobaseprocessingobject.lib` (next to the headers, under
`Lib\<ver>\um\x64`), a static library that **contains** the
`CBaseAudioProcessingObject` implementation plus `RegisterAPO` /
`UnregisterAPO` / `RegisterAPONotification`. The earlier "13 unresolved
externals" came from not linking that library.

This phase implements `IAudioProcessingObject` (7 methods) and
`IAudioProcessingObjectRT` (3 methods) directly on the APO class - matching
how the project already handles Steinberg's `IASIO`, declared by hand for the
same reason - and links `audiobaseprocessingobject.lib` for the registration
functions, exactly as Equalizer APO's `DllRegisterServer` uses them. Deriving
from `CBaseAudioProcessingObject` (which also provides
`IAudioProcessingObjectConfiguration`) remains a Step E option now that the
library is linked.

`aporegistration.obj` inside that library references the legacy `_vsnwprintf`;
the build therefore also links `legacy_stdio_definitions`, the UCRT import
library that provides it.

## Registration (the Equalizer APO way)

`DllRegisterServer` calls `RegisterAPO(&properties)`, which writes the
canonical value set under
`HKCR\AudioEngine\AudioProcessingObjects\{CLSID}` - the same 12-value
structure Microsoft's own system APOs and Equalizer APO publish:
FriendlyName, Copyright, MajorVersion, MinorVersion, Flags, connection limits,
MaxInstances, NumAPOInterfaces, APOInterface0.

The registered properties copy Equalizer APO and Microsoft exactly:
declared interface `IAudioProcessingObject`
(`{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}`) and
`Flags = APO_FLAG_INPLACE | APO_FLAG_FRAMESPERSECOND_MUST_MATCH |
APO_FLAG_BITSPERSAMPLE_MUST_MATCH` (= 13).

This matters because the engine reads this metadata from the registry and
**silently skips** an APO whose interface list is missing. A hand-written
`(Default)` + `FriendlyName`-only key was observed to be skipped entirely
while the neighbouring slot's Microsoft effect loaded in the same session.

## Live testing: audiodg runs as LOCAL SERVICE

`audiodg.exe` runs in session 0 as `NT AUTHORITY\LOCAL SERVICE`. It must be
able to read the registered DLL path. The dev tree `C:\dev\inlineeq-asio`
grants only SYSTEM/Administrators/SoR, so a DLL registered from there is
**not loadable by audiodg** and the engine silently continues without it.

For research runs, copy the built DLL to a location that inherits
`Users:(RX)` - `C:\ProgramData\InlineEQ\` is used for this - and run
`regsvr32` on the copy so `InprocServer32` points at the readable path.
The shipping NSIS layout (`C:\Program Files\InlineEQ`) already satisfies the
requirement; Step D/H must keep it that way.

## Verified by the deterministic probe

`InlineEqNeutralApoProbe` runs offline. It does not load `audiodg`, touch the
registry or restart a service.

~~~text
PASS  dll loads
PASS  exports DllGetClassObject
PASS  exports DllCanUnloadNow
PASS  DllGetClassObject resolves the neutral CLSID
PASS  class factory returned
PASS  an unknown CLSID is rejected
PASS  CreateInstance yields IAudioProcessingObjectRT
PASS  APO object returned
PASS  the object also answers IAudioProcessingObject
PASS  GetLatency succeeds
PASS  GetLatency returns exactly zero
PASS  Reset succeeds
PASS  CalcInputFrames and CalcOutputFrames are the identity function
PASS  DllCanUnloadNow reports S_OK once released

NEUTRAL_APO_CONTRACT=PASS
~~~

## Realtime contract preserved from the first commit

- `GetLatency()` returns exactly zero;
- `CalcInputFrames()` and `CalcOutputFrames()` are the identity function, so
  there is no lookahead, no buffering and no deliberate block delay;
- no allocation and no locks in the processing path;
- no coefficient state yet, because there is no EQ yet.

Step E will replace the neutral `APOProcess` body with prepared-coefficient
processing over the same connection properties. The frame accounting, the
absence of allocation and the absence of locks must survive that change.

## Frozen identities

~~~text
neutral APO CLSID   {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}
display name        InlineEQ Neutral Pass-Through
registration key    HKCR\AudioEngine\AudioProcessingObjects\{CLSID}
~~~

These are declared in `src/InlineEqApoIdentifiers.h`. Changing a CLSID changes
the registry identity that endpoint FX state refers to.

## Root build integration is deferred

The root `build.ps1` still produces the v1.0.3 ASIO payload unchanged and does
**not** build this phase. The APO joins the shipping installer in a later step,
once Step B has proven the engine loads it.

`ROOT_BUILD_INTEGRATION=DEFERRED`

## Not yet done

- ~~registration under `HKCR\AudioEngine\AudioProcessingObjects`~~ - done via
  `RegisterAPO`, canonical 12-value structure verified in the registry;
- ~~association with an endpoint's `FxProperties`~~ - done on the JBL Charge 3
  SFX slot (`{d04e05a6},5`) with the Equalizer APO mechanism;
- ~~verification that `audiodg` loads it~~ - done: AUDIODG_LOAD=PASS during a
  live shared PCM16-44100 session and again after the A/B re-attach;
- ~~the bit-transparency (NEUTRAL_AUDIO) owner listening test~~ - done:
  attached and driver-original baselines sound identical (owner A/B on
  YouTube, 2026-12-15);
- ~~the browser / hardware-offload question~~ - answered: browser media on
  this Bluetooth endpoint is not hardware-offloaded; the APO was live in the
  effect graph during browser playback. Per-stream `APOProcess` invocation
  remains mode-gated (Step C);
- ~~the proven restore~~ - done: POSTROLLBACK_STATE_MATCH=PASS (values
  byte-exact, owner SID, DACL);
- the real EQ (Step E).

Step C (placement and mode gating) is the next roadmap step.