# InlineEQ ASIO Phase 2 preset-schema v0.5

This snapshot implements **Phase 2 step 1 only**: schema-1 preset validity and
schema versioning are separated from the currently validated runtime
capabilities.

## Portable schema contract

Canonical contract:

- `docs/preset-schema-v1.md`
- `presets/inlineeq-preset-schema-v1.schema.json`

Schema 1 keeps the existing wire shape:

- `schema`
- `name`
- `description`
- `channels`
- `preampDb`
- `filters`

A schema-valid preset may use any two distinct non-negative output indices and
any number of PK/LSC/HSC filters within the documented numeric ranges.

Unknown schema versions and unknown object keys are rejected.

## Runtime capability remains fail-closed

This snapshot does **not** implement output-pair routing or variable-band live
DSP. After schema parsing, the runtime still requires:

- channels exactly `[0,1]`;
- exactly 10 filters;
- exactly 96 kHz;
- `ASIOSTInt32LSB`.

Those are runtime capability gates, not schema-v1 format rules.

The validated Phase-1 realtime callback, immutable bank publication, telemetry,
direct backend buffers, and zero-FIFO topology are unchanged.

## Build gates

`build.ps1` requires all of the following:

1. canonical DT770 preset still reports `REFERENCE_MATCH=PASS`;
2. a schema-valid fixture with channels `[2,3]`, two filters and a JSON
   Unicode escape parses successfully;
3. unknown schema version, unknown field, duplicate channels and fractional
   channel index fixtures are rejected;
4. `SCHEMA_V1_TESTS=PASS` is printed.

Do not register this snapshot until the local build and all schema gates pass.
