# Phase 3 post-acceptance UI refinement v1

Status: **Complete - final UI-only build and Light/Dark live acceptance PASS**

## Frozen runtime boundary

The accepted runtime remains:

```text
source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
InlineEqAsioProxy.dll SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
bytes 252928
```

This UI refinement does not require replacing or re-registering that proxy.

The accepted proxy source, DSP callback, host forwarding, Apply/Listen/bypass,
backend routing and live hardware-panel protocol are not modified by this
successor.

## Requested presentation changes

The visible control panel removes the development/status bands for:

- saved backend / runtime backend / backend-state diagnostics;
- loaded preset summary and full preset source path;
- bottom playback generation/preamp status.

Their internal HWND/state plumbing remains present but hidden so existing
control logic does not lose its state/error surfaces.

The visible vertical hierarchy becomes:

```text
centered InlineEQ ASIO header
ASIO Device
  device selector / Apply / Refresh
  Hardware Panel

EQ Preset
  preset selector / Open / Reset / Save

filter list                         EQ Graph
band editors                        graph
preamp editor                       Sample Rate / Headroom

                    Listen   Apply
```

The layout intentionally leaves clean spacing between ASIO Device, EQ Preset
and the filter/graph editor area.

## Header and graph presentation

- `InlineEQ ASIO` is centered in the client area using the existing larger
  semibold title font.
- The title uses the parent window background rather than the static-band
  surface fill.
- The response caption is exactly `EQ Graph`.
- The compact graph status band starts at the same left edge and uses the same
  width as the graph.

The status band contains only:

```text
Sample Rate: <rate>   Headroom: <dB>
```

It no longer shows `Preset: Clean/Modified` or `Recommended Preamp`.

## Sample-rate presentation

The panel formats runtime sample rates without redundant trailing zeroes:

```text
44100  -> 44.1 kHz
48000  -> 48 kHz
88200  -> 88.2 kHz
96000  -> 96 kHz
176400 -> 176.4 kHz
192000 -> 192 kHz
```

A deterministic presentation probe covers those values and emits:

```text
SAMPLE_RATE_PRESENTATION_TESTS=PASS
```

The panel polls the existing read-only runtime-status surface once per second.
If runtime availability, active state or sample rate changes, it refreshes the
graph/headroom presentation from the new runtime sample rate. This is UI
presentation behavior only; it does not add sample-rate support to the current
DSP runtime.

## Editor alignment

The Frequency Hz, Gain dB, Q and Preamp dB edit controls use a common
30-DIP field height and share the same row baseline as their adjacent action
buttons.

## Button focus rendering

The custom painters no longer draw persistent focus rectangles or persistent
focus-only accent states after a mouse click.

Pressed, checked, hover, enabled/disabled and pending bypass states remain
visible. This removes the white click outline seen in dark mode and on the
ON/OFF switch in both themes.

## UI-only build isolation

Use:

```powershell
.\production\phase3-listen-bypass-v0.33\build-ui.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
```

The script uses a separate:

```text
build-ui-x64
```

directory and builds only:

- `InlineEqControlPanel.exe`;
- `InlineEqControlPanelStateProbe.exe`;
- `InlineEqPresetEditorModelProbe.exe`;
- their required static-library dependencies.

It copies the normal preset fixtures next to the UI-only panel.

Acceptance requires:

```text
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
UI_ONLY_BUILD=PASS
```

The script fails if `build-ui-x64\Release\InlineEqAsioProxy.dll` exists.

The live backend-panel collision probe is deliberately excluded from this
UI-only build because the accepted proxy may be streaming and owns the same
named control mapping.

## Live inspection

After a passing UI-only build, keep the accepted proxy registered and run:

```powershell
.\production\phase3-listen-bypass-v0.33\build-ui-x64\Release\InlineEqControlPanel.exe
```

No ASIO registration change is required.

The owner should inspect both dark and light mode for:

- section spacing and visual balance;
- centered title/no title surface band;
- Hardware Panel position;
- EQ Graph caption and aligned Sample Rate/Headroom strip;
- numeric edit-field vertical stability;
- centered bottom Listen/Apply buttons;
- absence of persistent click focus outlines.

Runtime behavior should remain the already accepted behavior. If desired after
visual acceptance, a short status capture can confirm the registered proxy hash
remains `83EC24F5...7E59` with zero callback deadline misses.


## UI-only owner build result

Built from repository HEAD
`cf8d1925ef4bcc2fa02c4e3ab73a5ee1bb73e251`.

```text
CONTROL_PANEL_STATE_TESTS=PASS
HARDWARE_PANEL_POLICY_TESTS=PASS
SAMPLE_RATE_PRESENTATION_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
UI_ONLY_BUILD=PASS
```

Panel artifact:

```text
InlineEqControlPanel.exe
345088 bytes
SHA256 35E9D624BD597C90F81E556AA0DAB9E744F40382F742206A1F77E302A380FB61
```

The build produced no proxy DLL, so the accepted registered runtime remains
`83EC24F5...7E59`.

**Next gate:** owner dark/light live visual inspection of this exact panel
binary against the already accepted proxy.


## Visual inspection pass 1 findings and pass 2 changes

Owner inspected the first UI-only candidate
`35E9D624BD597C90F81E556AA0DAB9E744F40382F742206A1F77E302A380FB61`
in dark mode and provided a screenshot.

The major cleanup was accepted, with these remaining issues:

- the `EQ Graph` caption band and the Sample Rate/Headroom band had different
  vertical thickness;
- Frequency Hz / Gain dB / Q / Preamp dB edit controls still looked vertically
  off-center;
- the filter-list/graph/editor block sat too low, crowding the centered
  Listen/Apply buttons;
- the Yamaha hardware panel opened behind InlineEQ instead of foregrounding;
- spacing must remain visually balanced across ASIO Device, EQ Preset and the
  editor/graph block, consistently in light and dark modes.

Pass 2 source commit:

```text
1a3564075b89709cf4db4c6f7b7add22958d2ff3
```

### Geometry changes

The editor/graph block moves upward by 14 DIPs as one unit:

```text
editorTop: 278 -> 264
```

At the default client height this makes the gaps approximately balanced:

- Hardware Panel bottom -> EQ Preset heading: ~34 DIPs;
- preset-control row bottom -> filter list / EQ Graph heading: ~32 DIPs;
- graph status/preamp editor row -> Listen/Apply: ~32 DIPs.

The graph caption and graph status band now both use 24-DIP control heights.

Frequency/Gain/Q/Preamp edit controls use the native 24-DIP edit height,
vertically centered by 3 DIPs inside their 30-DIP action rows. This avoids
artificially stretching standard Win32 single-line edit controls, whose text
baseline does not vertically recenter when the outer control is made taller.

The layout is theme-independent, so dark and light mode use identical geometry.

### Yamaha hardware-panel foreground promotion

The UI client now records the process ID owning the live backend dispatcher.

When the user clicks `Hardware Panel`:

1. the UI snapshots visible top-level windows owned by that live ASIO host
   process;
2. it grants that process foreground permission for the user-initiated action;
3. it sends the existing live backend-panel request;
4. after request acceptance, a short asynchronous 25 ms poll detects a newly
   visible top-level window from the host process;
5. the new vendor window is brought to the top and requested as the foreground
   window;
6. the promotion poll stops immediately on success or after 1.5 seconds.

No audio callback, proxy DSP, backend callback-forwarding or registered ASIO
binary is modified by this foreground behavior.

### Pass 2 acceptance

Run the isolated `build-ui.ps1` again. The accepted proxy remains registered.

After build review, inspect both dark and light modes and require:

- matched EQ Graph/status band thickness;
- visually centered numeric input text/boxes;
- balanced vertical spacing around the moved editor/graph block;
- comfortable separation above centered Listen/Apply;
- Yamaha control panel foregrounded when Hardware Panel is clicked;
- no regression in Hardware Panel access or accepted audio behavior.


## UI visual balance pass 2 owner build result

Built from repository HEAD
`1c7b9b074ffc73e30e057c764cd9281b42bc4a62`.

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

Pass-2 UI candidate:

```text
InlineEqControlPanel.exe
349184 bytes
SHA256 144E5D3F2411A4A36F5ADEC5FCB3339FDE2D72813408FA67E3B8C8A7130EE596
```

UI probe artifacts:

```text
InlineEqControlPanelStateProbe.exe
27648 bytes
SHA256 3A61D58652C7865EB59F1ACD20A26494BB3B610D7BEE2F04BCC432C19E6ABF56

InlineEqPresetEditorModelProbe.exe
158208 bytes
SHA256 A4B338B381E3CE5B3189761BC66D4AE292D08D21CDAD8E4006D3CD4F1F9C6382
```

Preset fixtures retained their expected hashes.

Warnings remain the known non-gating classes: C4324 alignment padding on shared
control blocks and C4100 for the existing unused `app` parameter in the panel.
No compile, link or probe failure occurred.

**Confirmed:** the isolated build again produced no
`InlineEqAsioProxy.dll`, so the accepted runtime at
`83EC24F5...7E59` remains untouched.

**Next gate:** launch this exact panel binary in both dark and light mode and
inspect the pass-2 geometry, numeric-field alignment and Yamaha foreground
behavior.


## Visual inspection pass 2 findings and pass 3 micro-polish

Owner inspection of pass 2 accepted the prior fixes and requested three final
alignment adjustments.

Implementation commits:

```text
62647fbc654f41e047bc2e5afe95460a7df23825
644fe4ce004407a4d9776bb84a776e2a6a71a691
```

### Combo-field vertical centering

A shared `kNativeFieldInsetDip = 3` is now used for the native-height input
surfaces.

The following dropdowns are lowered by the same 3-DIP inset used by the
Frequency/Gain/Q/Preamp edit fields:

- ASIO Device;
- EQ Preset;
- Type (PK/LSC/HSC).

This aligns the closed dropdown field visually with the 30-DIP action buttons
beside it while preserving the existing section labels and overall section
spacing.

### Frequency-list header thickness

The native list-view header layout is overridden to a 24-DIP height through
`HDM_LAYOUT`.

This applies before the theme-specific paint path, so both Light and Dark mode
receive the same header geometry.

The dark custom header renderer continues to use `DT_VCENTER`; Light mode
retains native header rendering. The intended result is a thicker
`# | Type | Frequency Hz | Gain dB | Q` background band with vertically
centered labels and a visual thickness matching the 24-DIP `EQ Graph` title
band.

### Runtime boundary

Only `InlineEqControlPanel.cpp` changed in this pass. The accepted proxy,
DSP/callback path and ASIO registration remain frozen at:

```text
83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

**Next gate:** isolated `build-ui.ps1` rebuild, followed by final Light/Dark
visual live acceptance.


## Final pass 3 owner build and live acceptance

Final source HEAD:

```text
ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
```

Build result:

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

Final candidate:

```text
InlineEqControlPanel.exe
349184 bytes
SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325
```

Owner then opened this panel, tested both Light and Dark mode, exercised every
UI element and every implemented behavior, and reported the panel stable.

**Result:** post-acceptance UI refinement v1 **PASS**.

The accepted runtime proxy was not rebuilt or replaced and remains
`83EC24F5...7E59`.
