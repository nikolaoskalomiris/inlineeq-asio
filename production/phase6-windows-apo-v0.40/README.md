# InlineEQ ASIO - Windows Audio APO phase 6 (v0.40)

Status: **Step B in progress. The APO builds and its offline contract passes.
It is NOT yet registered, attached to an endpoint, or loaded by `audiodg`.**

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
`CBaseAudioProcessingObject` but does **not** provide its implementations -
those live in the WDK. Linking against it produced 13 unresolved externals.

Rather than take a WDK dependency for a research step, this phase implements
`IAudioProcessingObject` (7 methods) and `IAudioProcessingObjectRT` (3 methods)
directly. That also matches how the project already handles Steinberg's `IASIO`,
which the ASIO proxy declares by hand for the same reason.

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

- registration under `HKCR\AudioEngine\AudioProcessingObjects`;
- association with an endpoint's `FxProperties`;
- verification that `audiodg` loads it;
- the bit-transparency and offload questions;
- the real EQ.

Those are Step B and Step C in the roadmap.