# InlineEQ ASIO Phase 3 preset editor v0.14

This snapshot implements **Phase 3 step 5 only**: preset browsing, a filter
table, a modeled response plot and draggable bands inside the standalone native
control panel.

Canonical contract:

- `docs/preset-editor-v1.md`

## New editor surface

`InlineEqControlPanel.exe` now adds:

- a browser for schema-v1 JSON presets beside the executable;
- an Open action for external schema-v1 JSON presets;
- the ordered filter table;
- PK / LSC / HSC, frequency, gain and Q editors;
- a preamp editor;
- a Direct2D modeled-response plot;
- draggable filter handles;
- modeled headroom and recommended-preamp readouts.

All edits are GUI-local in this snapshot.

The UI explicitly states:

```text
Local preset edits only - not published to audio.
```

Live publication and bypass remain Phase 3 step 6.

## Shared response math

`HeadroomAnalysis` now exports deterministic logarithmic response-curve
evaluation using the same project-owned biquad design/evaluation functions as
the validated headroom analyzer.

The build emits:

```text
RESPONSE_CURVE_TESTS=PASS
```

## Pure preset-editor model

`InlineEqPresetEditorModel.lib` owns:

- loaded baseline and working preset;
- dirty state;
- selected band;
- schema-valid local edits;
- deterministic logarithmic frequency/linear gain drag mapping.

The build emits:

```text
PRESET_EDITOR_MODEL_TESTS=PASS
```

## Audio proxy

The validated v0.12 ASIO DLL remains the registered runtime proxy during step-5
GUI validation. The v0.14 proxy source is retained only for regression builds.

Do not add live publication, bypass UI or hardware control-panel launch in this
snapshot.
