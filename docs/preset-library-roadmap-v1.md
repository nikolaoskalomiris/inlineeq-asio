# Preset library roadmap v1

Date: 2026-12-05

## Existing InlineEQ preset infrastructure

The project already has a usable generic preset system.

Current schema-v1 supports:

- JSON presets;
- output channel pair;
- preamp;
- PK / LSC / HSC filters;
- 0..64 active filters in the v0.39 runtime;
- Equalizer APO-compatible RBJ/Q semantics.

Current repository examples include:

~~~text
presets/InlineEQ-Neutral.json
presets/DT770-Oratory1990.json
presets/DT770-Oratory1990-Source-2025-07-30.json
presets/inlineeq-preset-schema-v1.schema.json
~~~

The control panel can also import/export Equalizer APO-compatible text.

## Goal

Users should eventually be able to choose a headphone/device profile without
manually finding and transcribing filter values.

The preset library must remain provenance-aware. Convenience is not a reason to
copy an unreviewed third-party database into the installer.

## Candidate sources

### AutoEq

AutoEq is an established open-source project with precomputed headphone EQ
results and an MIT-licensed repository.

References:

- https://github.com/jaakkopasanen/AutoEq
- https://github.com/jaakkopasanen/AutoEq/blob/master/LICENSE

AutoEq is a strong candidate for either:

- an optional preset downloader/importer; or
- a generated curated catalog with retained attribution.

Before bulk redistribution, verify the exact licensing/provenance of the
specific result/measurement material being shipped, not only the Python code.

### OPRA

OPRA is explicitly designed as a consumable open profile database.

References:

- https://github.com/opra-project/OPRA
- https://github.com/opra-project/OPRA/blob/main/LICENSE.md

OPRA currently states:

- repository code: MIT;
- manufacturer/product/EQ dataset: CC BY-SA 4.0;
- creator/source attribution required.

Its structured consumption model makes it a strong long-term candidate, but
bundling transformed OPRA profiles would require correct CC BY-SA attribution
and share-alike handling for the dataset material.

### Hand-authored Oratory1990 presets

The repository already contains a source-faithful owner-provided transcription
used for validation.

Do not assume that a public list of PDFs or third-party scraped conversions can
be bulk-redistributed without reviewing the exact rights/provenance.

Keep individual source-faithful examples with explicit origin/date evidence,
and prefer a licensed catalog such as AutoEq/OPRA for automated scale.

## Recommended product model

Do not put thousands of preset JSON files directly into the main source tree by
default.

Prefer a catalog layer:

~~~text
preset source
  -> catalog/import adapter
  -> normalized InlineEQ schema
  -> validation/headroom analysis
  -> user preview
  -> optional local save
~~~

Possible UI:

- Source: Built-in / OPRA / AutoEq / Local file
- Manufacturer
- Model
- Variant / pads / target
- Creator/source attribution
- Last updated
- Preview / Apply / Save locally

## Metadata

Schema v1 intentionally rejects unknown properties, so third-party catalog
metadata should initially live in a catalog index/sidecar rather than being
silently added to preset JSON.

If provenance needs to travel inside every preset, define a schema-v2 contract
instead of weakening schema-v1 validation.

Useful future metadata:

- source project;
- source profile ID/URL;
- creator;
- measurement source;
- target curve;
- headphone variant/pads;
- source date;
- imported/generated date;
- dataset license;
- attribution text;
- transformation description.

## Network / privacy behavior

If online catalog acquisition is implemented:

- make it explicit and user initiated;
- do not require an account;
- do not add analytics;
- cache profiles locally;
- display source/license attribution;
- provide an offline/local-file path;
- fail clearly when the catalog is unavailable.

## Acceptance gates

Before shipping a catalog integration:

- deterministic parser/converter tests;
- exact schema validation;
- filter-count capacity validation;
- Nyquist/rate validation;
- Equalizer APO semantic comparison where applicable;
- attribution/license rendering tests;
- duplicate/model-variant disambiguation;
- offline-cache behavior;
- no network access from the realtime callback;
- no network access required for already-saved CurrentPreset playback.

## Near-term recommendation

Keep the existing Neutral and validated DT770 examples in the installer.

The first **OPRA importer prototype is now source-complete outside the realtime
path**:

- `tools/Get-OpraCatalog.ps1` can explicitly refresh a per-user OPRA JSONL
  cache, search vendor/product/author/details, and import one exact profile;
- the converter accepts only OPRA `parametric_eq` records composed of
  `peak_dip`, `low_shelf`, and `high_shelf`, mapping them to InlineEQ
  `PK`, `LSC`, and `HSC`;
- all other OPRA filter types fail closed rather than being approximated;
- the v0.39 64-band capacity and schema-v1 numeric bounds are enforced before
  writing a preset;
- provenance is written to a sidecar because schema v1 intentionally rejects
  unknown metadata fields;
- `tests/opra-catalog/mini-database_v1.jsonl` plus
  `tools/Test-OpraCatalog.ps1` provide a deterministic offline search/import/
  unsupported-filter fixture.

The prototype follows OPRA's documented JSONL distribution model and records
the dataset as CC BY-SA 4.0. During development its explicit Refresh action
defaults to the HTTPS GitHub raw database so the exact current source is
inspectable; before native product integration, switch normal-user refreshes to
OPRA's documented distribution mirror/cache policy after validating that
endpoint on the owner machine. It is not yet wired into the control-panel UI
and has not yet received an owner Windows execution transcript.

Next preset gate: run the deterministic offline test under Windows PowerShell
5.1, then exercise `Refresh` against the current OPRA distribution and import
one reviewed real profile. Only after that evidence should catalog browsing be
integrated into the native control panel.
