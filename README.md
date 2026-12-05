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

The current accepted manually registered runtime is the v0.39
release-universality runtime:

~~~text
source build commit 87973f4b975cc03bb9bda67118e4128e04d6c94e
production/phase5-release-universal-v0.39/build-release-universal-x64/Release/InlineEqAsioProxyV039.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

It is the canonical `InlineEQ ASIO` development runtime. v0.38 is the
immediate rollback/recovery runtime.

v0.39 removes the remaining DT770-specific startup and exact-ten-band
assumptions while preserving the accepted ASIO transport and
`EQUALIZER_APO_RBJ_Q` filter math:

- fixed realtime capacity 64 with active filter count 0..64;
- Preview protocol v2;
- durable `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`;
- neutral zero-band startup fallback;
- Add Band / Remove Band editor controls;
- source preset preamp kept separate from InlineEQ recommended preamp;
- project-owned Windows icon/version resources.

The bounded Yamaha Steinberg USB ASIO / UR22mkII acceptance regression passed at
96 kHz / 64 samples / sample type 18. Neutral startup, one-band Preview,
Listen restore, Apply, durable restart, EQ OFF/ON, Hardware Panel, branding,
Modeled DSP headroom and two clean shutdowns all passed with zero callback
deadline misses and zero callback-bridge faults.

Canonical live evidence:

~~~text
docs/evidence/2026-12-05-v039-live-acceptance.md
~~~

The accepted v0.39 build also preserves the reviewed v0.38 implementation blobs
for FilterDesign, HeadroomAnalysis, CallbackCompletionState,
SampleFormatAdapter, RealtimeSampleRateGate, BufferSizePolicy and
OutputPairRouting.

Future runtime changes must use a distinct successor artifact rather than
overwrite the accepted v0.39 output path.

## Repository layout

- `prototype/yamaha-a1-inlineeq-v0.4/` - frozen evidence-backed prototype source.
- `presets/` - portable preset examples/schema direction.
- `docs/roadmap.md` - development order and acceptance gates.
- `docs/continuity.md` - current state and closed work.
- `docs/evidence/` - reproducible measurements and binary hashes.
- `packaging/nsis/` - reviewed NSIS installer source; generated `packaging/stage/` and `packaging/out/` trees are local-only.
- `tools/Bootstrap-Nsis.ps1` - pinned repo-local NSIS 3.13 bootstrap; downloaded toolchain bytes live under ignored `.tools/`.
- `tools/Bootstrap-Nsis.ps1` - pinned repo-local NSIS 3.13 bootstrap; downloaded toolchain bytes live under ignored `.tools/`.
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

## Installer build toolchain

A machine-wide NSIS installation is not required. When `-MakeNsisPath` is not
supplied, `tools/Build-InlineEqInstaller.ps1` invokes the repo-local
`tools/Bootstrap-Nsis.ps1` bootstrap. The bootstrap downloads the official
NSIS 3.13 portable ZIP from the NSIS SourceForge project, verifies the pinned
archive SHA256
`BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8`,
and extracts it under ignored `.tools/nsis/nsis-3.13/`.

This keeps third-party compiler binaries out of Git while making the default
release build self-bootstrapping and version-pinned. An explicit
`-MakeNsisPath` remains a developer/offline override, but the reviewed release
path is the pinned bootstrap.

Example:

```powershell
.\tools\Build-InlineEqInstaller.ps1 -Version 0.39.0 -Publisher '<publisher>'
```

## Installer build toolchain

A machine-wide NSIS installation is not required. When `-MakeNsisPath` is not
supplied, `tools/Build-InlineEqInstaller.ps1` invokes the repo-local
`tools/Bootstrap-Nsis.ps1` bootstrap. The bootstrap downloads the official
NSIS 3.13 portable ZIP from the NSIS SourceForge project, verifies the pinned
archive SHA256
`BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8`,
and extracts it under ignored `.tools/nsis/nsis-3.13/`.

This keeps third-party compiler binaries out of Git while making the default
release build self-bootstrapping and version-pinned. An explicit
`-MakeNsisPath` remains a developer/offline override, but the reviewed release
path is the pinned bootstrap.

Example:

```powershell
.\tools\Build-InlineEqInstaller.ps1 -Version 0.39.0 -Publisher '<publisher>'
```

## License

Project-authored source in this repository is intended for distribution under GPL-3.0-or-later. Review `third_party/README.md` before adding third-party code or SDK files.
