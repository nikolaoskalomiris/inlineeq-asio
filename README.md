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

The current accepted manually registered runtime is the v0.36 PCM
sample-format successor:

```text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
```

It is the canonical `InlineEQ ASIO` development runtime and remains
registered across normal restart/reboot. The accepted v0.35 proxy is retained
as the immediate rollback/recovery runtime; v0.33 remains older recovery
evidence.

The v0.36 Yamaha regression passed at 96 kHz / 64 samples with runtime
`sampleType=18`, 181011 post-stop callbacks, zero deadline misses, clean
stop/dispose and zero callback-bridge faults. Owner interaction with EQ,
bypass, Listen, Apply and Hardware Panel was also confirmed good.

The observed worst callback load was 72.71%, versus 50.28% in the accepted
v0.35 96/64 baseline. This reduces measured peak headroom but remained below
the deadline with zero misses across the accepted run; it is retained as a
performance observation rather than hidden.

v0.36 deterministically supports all 18 inspected ASIO 2.3 PCM sample
representations and fails closed on DSD. Real-driver evidence currently exists
only for Yamaha's type-18 (`ASIOSTInt32LSB`) path; other PCM representations
remain implementation-tested rather than hardware-validated.

Future runtime development must use a distinct successor artifact rather than
overwrite the registered canonical DLL in place.

The current live-test successor is
`production/phase5-filter-fidelity-v0.37/`. It does not introduce a new EQ
sound. It single-sources the already accepted Equalizer-APO-compatible Q/RBJ
coefficient design for runtime preparation and headroom/response analysis,
names that behavior explicitly as `EQUALIZER_APO_RBJ_Q`, and adds a
deterministic Nyquist-cramping audit. The corrected owner build from source
HEAD `98522d404005ac7fc84bb3c44081614b3b62ba24` passed all inherited and
filter-fidelity gates. Pinned `InlineEqAsioProxyV037.dll`: 261120 bytes,
SHA256 `D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE`.
Accepted v0.36 remains canonical until the bounded Yamaha 96/64 live-equivalence
gate passes.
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
