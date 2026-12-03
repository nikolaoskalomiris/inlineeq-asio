# InlineEQ ASIO Phase 2 live preset switching v0.9

This snapshot implements **Phase 2 step 5 only**: atomic live parameter/preset
switching through the existing Phase-1 immutable parameter-bank publisher.

Canonical contract:

- `docs/live-preset-control-v1.md`

## Control protocol

While ASIO buffers are allocated, the proxy owns a non-realtime live-preset
worker. The controller supports:

```text
InlineEqPresetControl.exe status
InlineEqPresetControl.exe load <preset.json>
```

The existing `YamahaInlineEQControl.exe` bypass mapping is unchanged and remains
the separate Phase-2 step-6 subject.

## Live capability

A live preset must keep:

- schema v1;
- the active ordered output pair;
- exactly 10 filters in the current runtime;
- all frequencies below active Nyquist.

Routing/sample-format/sample-rate topology changes are not performed live.

The fixture copied beside the DLL is:

```text
presets\DT770-PreampMinus6.json
```

It keeps all canonical DT770 filters and changes only preamp from -5.8 to
-6.0 dB.

## Realtime behavior

File I/O, JSON parsing, headroom analysis, coefficient preparation, bank
publication waits, and control events remain off the callback.

The callback still pins one immutable bank for the complete block. It adds only
a generation/filter-signature check at block boundaries:

- preamp-only bank changes preserve IIR state;
- coefficient changes reset IIR state once when the new generation is first
  observed.

Post-stop telemetry reports `bankSwitches`.

## Build gates

All previous schema/EQAPO/routing/headroom gates remain, plus:

```text
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
```

Do not register v0.9 until build identities and these gates are recorded.
