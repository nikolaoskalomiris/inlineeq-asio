# InlineEQ ASIO Phase 1 preset-file v0.2

This snapshot implements **Phase 1 step 2 only**: the validated DT770 filter
definition is no longer compiled into the ASIO DLL.

## External preset source

Canonical repository preset:

`presets/DT770-Oratory1990.json`

At build time CMake copies it to:

`build-x64\Release\presets\DT770-Oratory1990.json`

The DLL resolves that file relative to its own module directory and loads it
during `IASIO::init()`, before the backend is opened and before audio starts.

The production realtime callback performs no file I/O, JSON parsing, allocation,
registry access, or coefficient calculation.

## Schema-1 safety gates

This Phase-1 snapshot deliberately accepts only the already validated shape:

- `schema == 1`;
- exactly two channels: `[0,1]`;
- exactly 10 filters;
- filter types: `PK`, `LSC`, `HSC`;
- finite numeric values with conservative range checks;
- runtime remains exactly 96 kHz;
- output remains `ASIOSTInt32LSB`.

Output-pair generalization and arbitrary filter counts are later roadmap tasks.

## Build gate

`build.ps1` builds a separate `InlineEqPresetProbe.exe`. The build script
runs it against the copied JSON with `--reference`; the build is considered
failed unless the parsed values exactly match the frozen DT770 reference
semantics.

No registration or Potato switch should occur until that gate passes.
