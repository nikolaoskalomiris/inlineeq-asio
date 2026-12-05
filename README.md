# InlineEQ ASIO

InlineEQ ASIO is a Windows x64 user-mode ASIO proxy and low-latency output EQ project.

The project exists because the tested Voicemeeter Remote output-insert callback becomes unstable at a 96 kHz / 64-sample Yamaha ASIO block even with an almost empty pass-through callback, while a direct ASIO proxy between Voicemeeter Potato A1 and Yamaha Steinberg USB ASIO remains clean at the same 64-sample setting.

The current proven prototype applies a DT770 headphone correction directly to Yamaha output channels 1/2 inside the existing ASIO callback, with no added FIFO, worker thread, or audio transport buffer.

## Proven prototype state

- Windows 11 x64.
- Backend: Yamaha Steinberg USB ASIO / UR22mkII.
- Sample rate: 96,000 Hz.
- Yamaha mode: Low Latency.
- ASIO block: 64 samples.
- Yamaha-reported input/output latency at 64: 224 / 224 samples.
- Voicemeeter Potato A1 -> InlineEQ proxy -> Yamaha: clean at 64 samples.
- Fixed DT770 profile: audible and A/B verified through the v0.4 control utility.
- No deliberate audio buffering is introduced by the proxy.

See `docs/continuity.md` and `docs/evidence/2026-12-03-prototype-validation.md` before changing the realtime path.

## Current accepted production-development runtime

The current accepted manually registered runtime is the v0.38 headroom-claim
runtime:

```text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
```

It is the canonical `InlineEQ ASIO` development runtime and remains registered
across normal restart/reboot. v0.37 is the immediate rollback/recovery runtime.

The Yamaha 96 kHz / 64-sample regression passed with `sampleType=18`,
prepared `filterMode=EQUALIZER_APO_RBJ_Q`, 369608 callbacks at the live
validation point, 536 us maximum callback time, 80.4% maximum observed callback
load, exact 666.667-us deadline and zero deadline misses. After normal shutdown
the session had 567762 callbacks, zero deadline misses, `stop rc=0`,
`disposeBuffers rc=0`, and zero callback-bridge faults.

The owner also confirmed during the same v0.38 session that audio remained
clean, `Modeled DSP headroom` was visible, and EQ OFF/ON, Listen
preview/restore, Apply and Hardware Panel all behaved correctly.

The headroom feature itself predates v0.38. This release does not add a new
headroom algorithm. It formalizes the existing analysis as steady-state digital
magnitude-response headroom, explicitly records that it is not a true-peak or
intersample-peak guarantee, and changes the visible label from generic
`Headroom` to `Modeled DSP headroom`. The filter coefficients, headroom
math, recommended-preamp calculation and realtime callback behavior are
unchanged.

v0.37 remains the immediate rollback runtime and retains the accepted
Equalizer-APO-compatible Q/RBJ filter-fidelity semantics
`EQUALIZER_APO_RBJ_Q`.

Future accepted-runtime development must use a distinct successor artifact
rather than overwrite the registered canonical v0.38 DLL in place.

The active release successor is
`production/phase5-release-universal-v0.39/`. It removes the remaining
DT770-specific startup and exact-ten-band assumptions: fixed realtime capacity
64 with variable active count, Preview protocol v2, durable
`%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`, neutral zero-band fallback,
and Add/Remove Band editor controls. Accepted filter math, callback completion,
sample-format transport and backend-driven stream policy remain unchanged.

v0.39 is build-only/unregistered until its complete deterministic owner build
passes. No Candidate swap is required or permitted before that review.

## Repository layout

- `prototype/yamaha-a1-inlineeq-v0.4/` - frozen evidence-backed prototype source.
- `presets/` - portable preset examples/schema direction.
- `docs/roadmap.md` - development order and acceptance gates.
- `docs/continuity.md` - current state and closed work.
- `docs/evidence/` - reproducible measurements and binary hashes.
- `third_party/README.md` - external dependency policy.

## Production direction

The production implementation should become a generic ASIO inline-EQ layer with:

- selectable installed ASIO backend;
- selectable output pair;
- lock-free realtime-safe parameter-bank swapping;
- PK / LSC / HSC filters and preamp;
- automatic headroom calculation;
- JSON presets plus Equalizer APO text import/export;
- native Windows control panel with response plot;
- callback timing/deadline telemetry;
- installer/uninstaller with clean ASIO registration and rollback;
- optional management of the Equalizer APO Voicemeeter startup client.

The official Yamaha driver remains an external dependency. Do not patch, redistribute, or derive from Yamaha proprietary binaries.

## Build prerequisites for the prototype

- Visual Studio 2022 Build Tools, MSVC x64.
- CMake.
- Steinberg ASIO SDK headers available locally.

Example:

```powershell
cd prototype\yamaha-a1-inlineeq-v0.4
.\build.ps1 -AsioSdkDir "C:\path\to\ASIO-SDK"
```

The ASIO SDK is intentionally not committed here.

## License

Project-authored source in this repository is intended for distribution under GPL-3.0-or-later. Review `third_party/README.md` before adding third-party code or SDK files.
