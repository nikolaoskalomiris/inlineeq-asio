# InlineEQ preset schema v1

Status: **Phase 2 canonical contract**

This document defines the portable InlineEQ preset format. It deliberately
separates **schema validity** from **runtime capability**.

A preset can be valid schema v1 and still be rejected by a particular InlineEQ
runtime/backend combination. Runtime rejection must be explicit and fail
closed; it must not reinterpret a valid preset.

Machine-readable companion:

`presets/inlineeq-preset-schema-v1.schema.json`

## Versioning

The root `schema` field is an integer wire-format version.

For schema v1:

- `schema` must equal `1`;
- readers must reject unknown schema versions;
- readers must reject unknown object keys rather than silently ignore unknown
  semantics;
- the meaning of an existing v1 field must not change;
- incompatible field additions/removals, new required semantics, or changed
  units require a new integer schema version;
- parser improvements that only accept additional equivalent JSON spellings
  (for example a valid Unicode escape) do not require a new schema version.

Schema versions are independent of application/DLL release versions.

## Root object

A schema-v1 preset contains exactly these keys:

| Key | Type | Rule |
| --- | --- | --- |
| `schema` | integer | exactly `1` |
| `name` | string | non-empty |
| `description` | string | non-empty |
| `channels` | array | exactly two distinct non-negative integer ASIO output-channel indices |
| `preampDb` | number | finite, -120.0 through +24.0 dB inclusive |
| `filters` | array | zero or more filter objects, applied in listed order |

Channel numbers are zero-based ASIO output-channel indices. They describe the
stereo output pair targeted by the preset; whether a specific runtime/backend
can route that pair is a separate capability decision.

## Filter object

Every filter contains exactly:

| Key | Type | Rule |
| --- | --- | --- |
| `type` | string | `PK`, `LSC`, or `HSC` |
| `frequencyHz` | number | finite, > 0 and <= 100000 |
| `gainDb` | number | finite, -60.0 through +60.0 dB inclusive |
| `q` | number | finite, > 0 and <= 100 |

Semantics:

- `PK`: peaking EQ;
- `LSC`: low-shelf, Equalizer APO `LSC`/Q semantics;
- `HSC`: high-shelf, Equalizer APO `HSC`/Q semantics;
- filter order is significant;
- `preampDb` is applied before the ordered filter cascade.

Runtime sample-rate/Nyquist validation is not part of the portable schema. A
schema-valid frequency can still be unsupported at a particular runtime sample
rate and must then be rejected by the runtime capability gate.

## JSON encoding

Files are JSON text. The current loader accepts an optional UTF-8 BOM, ordinary
UTF-8 text, standard JSON string escapes, and `\uXXXX` Unicode escapes
including valid surrogate pairs.

Duplicate object keys are rejected.

The production parser currently applies defensive implementation limits such as
a 1 MiB file-size cap and 32-level nesting cap. Those are parser resource
limits, not semantic schema fields.

## Current validated runtime subset

The current Phase-2 runtime capability is narrower than schema v1, but output
routing is no longer fixed to `[0,1]`.

Validated runtime rules:

```text
channels = any schema-valid ordered stereo output pair that the host requested
           and that resolves uniquely in createBuffers()
filters  = exactly 10
sample rate = exactly 96000 Hz
sample format = ASIOSTInt32LSB
each filter frequency = strictly below the active runtime Nyquist frequency
```

A schema-v1 preset outside that runtime capability may parse successfully but
must be rejected before audio starts or, for a live request, before bank
publication.

Actual hardware validation of a non-`[0,1]` output pair remains **Unknown**
until Phase 5 broader-backend/device validation; Phase 2 confirms the generic
selection/resolution contract and the Yamaha `[0,1]` reference path.

This distinction is intentional:

```text
JSON syntax
  -> schema-v1 semantic validation
  -> runtime/backend capability validation
  -> off-realtime coefficient preparation
  -> immutable parameter-bank publication
```

No schema parser or capability check is permitted in the realtime callback.
