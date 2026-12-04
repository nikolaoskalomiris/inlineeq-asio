# Phase 3 post-acceptance UI refinement v1

Status: **UI-only owner build PASS; live visual inspection pending**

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
