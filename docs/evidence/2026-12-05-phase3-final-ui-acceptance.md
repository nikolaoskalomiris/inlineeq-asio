# Phase 3 final UI acceptance evidence

Date: 2026-12-05

Status: **PASS**

## Frozen accepted runtime

```text
InlineEqAsioProxy.dll
bytes 252928
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
```

The post-acceptance UI work did not rebuild or replace this proxy.

## Final UI build

Repository HEAD used for the final isolated UI build:

```text
ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
```

Build gates:

```text
UI_BUILD_SCRIPT_PARSER_GATE=PASS
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
MOUSE_WHEEL_Q_TESTS=PASS
EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS
PLOT_RANGE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
UI_ONLY_BUILD=PASS
```

Artifacts:

```text
InlineEqControlPanel.exe
bytes 349184
SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325

InlineEqControlPanelStateProbe.exe
bytes 27648
SHA256 C4549455333441CA1150AA0E542C2F6D5DCCE268BDE66BD3599FA3A1F34FB257

InlineEqPresetEditorModelProbe.exe
bytes 158208
SHA256 95095C56D440CE06CCC588B4A688B731461E9D761A38074F45BEB161ACD0AB66
```

Preset fixtures retained the expected hashes:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

Warnings were limited to the already-known C4324 alignment padding class and
the existing C4100 unused panel parameter. No compile, link or probe failure
occurred.

## Owner live acceptance

Owner report after launching the final panel:

- both Light and Dark modes tested;
- every UI element tested;
- every implementation completed so far tested;
- behavior stable;
- final visual micro-adjustments accepted;
- panel considered stable.

## Result

**Confirmed:** Phase 3 native control panel, including post-acceptance UI
refinement, is complete.

The accepted runtime and stable UI are deliberately pinned as separate
artifacts until Phase 4 defines the packaging/upgrade lifecycle.

## Next frontier

Phase 4 - Installer / lifecycle design and acceptance matrix.
