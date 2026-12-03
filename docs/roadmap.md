# Roadmap

## Phase 0 - Preserve proven prototype

Status: **Complete**

Acceptance:

- frozen source snapshot of v0.4;
- exact hashes of validated binaries recorded;
- test topology and results documented;
- third-party/proprietary dependency policy documented.

## Phase 1 - Generic realtime core

Status: **Active**

Single active task: replace the hard-coded Yamaha/DT770 assumptions with a generic but still minimal backend/preset model **without changing the proven realtime callback architecture**.

Required sequence:

1. **Complete:** Refactor backend identity from hard-coded Yamaha registry name to an externally selected installed ASIO CLSID/name.
2. **Complete:** Move the DT770 filter definition from C++ constants to a validated external preset representation.
3. **Complete:** Precompute coefficients outside the realtime callback and publish them through immutable double-buffered parameter banks.
4. **Complete:** Add callback-duration/deadline telemetry that does not perform I/O from the callback.
5. **Active:** Revalidate Yamaha 96 kHz / 64 samples / Low Latency with the DT770 preset.

Acceptance gate:

- no clicks/pops in the same topology that passed v0.4;
- no new audio FIFO or block delay;
- exact 64-sample backend block confirmed;
- output remains A/B equivalent in transfer function to the frozen DT770 profile;
- telemetry shows callback work comfortably inside the 0.6667 ms block period under the validation workload.

Stop condition: if genericization introduces instability at 64 samples, stop and isolate the regression before GUI/installer work.

## Phase 2 - Control protocol and presets

- JSON preset schema with versioning.
- import/export Equalizer APO `Preamp` and `Filter` syntax.
- output-pair routing.
- automatic headroom calculation.
- atomic live parameter/preset switching.
- deterministic bypass/A-B.

## Phase 3 - Native control panel

- C++ native GUI.
- response plot and draggable bands.
- backend selector and hardware control-panel launcher.
- filter table and preset browser.
- live sample-rate/block/latency display.
- realtime deadline diagnostics.

## Phase 4 - Installer / lifecycle

- x64 installer and uninstaller.
- ASIO COM/registry registration.
- preset installation.
- existing-backend detection.
- reversible handling of Equalizer APO Voicemeeter startup integration.
- clean upgrades and rollback.
- no Yamaha binary redistribution.

## Phase 5 - Broader backend validation

Only after Yamaha/UR22mkII remains stable:

- validate additional ASIO devices one at a time;
- add per-device presets/output-pair mappings;
- document unsupported backend behavior explicitly.
