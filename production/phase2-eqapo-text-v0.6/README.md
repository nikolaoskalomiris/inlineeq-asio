# InlineEQ ASIO Phase 2 Equalizer APO text v0.6

This snapshot implements **Phase 2 step 2 only**: deterministic offline
import/export of the supported Equalizer APO `Preamp` / `Filter` subset.

Canonical contract:

- `docs/equalizer-apo-text-v1.md`

## Supported import/export subset

- `Preamp: <value> dB`
- `Filter [n]: ON PK  Fc <Hz> Hz Gain <dB> dB Q <Q>`
- `Filter [n]: ON LSC Fc <Hz> Hz Gain <dB> dB Q <Q>`
- `Filter [n]: ON HSC Fc <Hz> Hz Gain <dB> dB Q <Q>`

Filter numbers are accepted but ignored; line order is authoritative.

The importer rejects unsupported Equalizer APO commands/filter forms rather
than silently dropping them.

Name, description and output-channel routing are explicit import context because
they are not encoded by this text subset.

## Realtime isolation

`EqApoText.cpp` is compiled into the production target for integration
coverage but is not called by IASIO initialization, control IPC, coefficient
preparation or the realtime callback in this step.

The v0.5 ASIO runtime/callback sources are otherwise carried forward unchanged.

Do not register this v0.6 snapshot. Phase 2 step 2 is an offline
import/export gate; the currently registered and validated v0.5 runtime remains
the device baseline.

## Build gates

The build retains all v0.5 JSON/schema gates and additionally requires:

```text
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
```

The reference fixture is
`tests/eqapo-text-v1/DT770-Oratory1990.txt`.
