# Equalizer APO text interoperability v1

Status: **Phase 2 canonical subset**

This contract defines the Equalizer APO text subset that InlineEQ imports and
exports in Phase 2 step 2.

Primary external reference:

- Equalizer APO Configuration reference:
  https://sourceforge.net/p/equalizerapo/wiki/Configuration%20reference/

Equalizer APO supports a much larger configuration language. InlineEQ does not
attempt to interpret the entire language in this step.

## Scope

The supported transfer-function subset is:

```text
Preamp: <value> dB

Filter: ON PK  Fc <frequency> Hz Gain <gain> dB Q <q>
Filter: ON LSC Fc <frequency> Hz Gain <gain> dB Q <q>
Filter: ON HSC Fc <frequency> Hz Gain <gain> dB Q <q>
```

A filter number may appear between `Filter` and the colon:

```text
Filter 7: ON PK Fc 1000 Hz Gain -2 dB Q 1.2
```

Equalizer APO documents that the number is not interpreted and may be omitted.
InlineEQ therefore preserves **text line order**, not filter-number order.

## Import rules

The importer:

- accepts LF or CRLF line endings;
- accepts an optional UTF-8 BOM;
- ignores blank lines;
- ignores full-line comments whose first non-whitespace character is `#`;
- accepts zero or one `Preamp` command; no preamp means `0 dB`;
- accepts `Filter:` or `Filter <unsigned integer>:`;
- accepts only enabled Q-form `PK`, `LSC`, and `HSC` filters;
- accepts finite decimal/scientific numbers, including an explicit leading
  `+`;
- applies the schema-v1 numeric ranges after parsing;
- rejects every unsupported/nonconforming non-comment line.

The importer is intentionally stricter than Equalizer APO itself. Equalizer APO
silently ignores unsupported command names and malformed lines; InlineEQ rejects
them so an import cannot silently discard transfer-function semantics.

The following are deliberately **not** accepted in this version:

- `OFF` filters;
- `PEQ`, `LS`, `HS`, pass/notch/all-pass or other filter types;
- `BW Oct` filter parameterization;
- slope-form `LSC <x> dB` / `HSC <x> dB`;
- `Channel`, `Device`, `Include`, expressions, conditionals, or other
  Equalizer APO commands;
- multiple `Preamp` commands.

Unsupported input fails closed with a line-numbered error.

## Mapping to schema v1

Equalizer APO text carries only the EQ transfer parameters represented by:

```text
preampDb
filters[].type
filters[].frequencyHz
filters[].gainDb
filters[].q
```

The schema-v1 fields `name`, `description`, and `channels` are **not**
encoded in this text subset. They must be supplied explicitly by the import
caller and are never guessed from the file.

Mapping:

| Equalizer APO | schema v1 |
| --- | --- |
| `Preamp` dB value | `preampDb` |
| `PK` | `Peaking` / JSON `PK` |
| `LSC` Q form | `LowShelf` / JSON `LSC` |
| `HSC` Q form | `HighShelf` / JSON `HSC` |
| `Fc` Hz | `frequencyHz` |
| `Gain` dB | `gainDb` |
| `Q` | `q` |

Filter order is the order of accepted `Filter` lines.

## Export rules

The exporter validates the schema-v1 model first and emits one canonical
transfer-function representation:

```text
Preamp: <shortest round-trip number> dB
Filter 1: ON <type> Fc <number> Hz Gain <number> dB Q <number>
Filter 2: ...
```

- one `Preamp` line is always emitted, including for 0 dB;
- filters are numbered sequentially from 1;
- only `PK`, `LSC`, and `HSC` Q form is emitted;
- numbers use locale-independent shortest round-trip decimal formatting;
- output uses LF and ends with a newline.

Export deliberately does not encode preset name, description, or output
channels because those fields are outside this Equalizer APO subset.

## Round-trip invariant

For any schema-v1 preset containing only the supported filter kinds:

```text
preset transfer fields
  -> export Equalizer APO text
  -> import with explicit metadata/routing context
  -> same preamp and ordered filter transfer fields
```

The offline probe tests this invariant. No Equalizer APO parsing or
serialization occurs in the realtime callback.
